// license:GPLv3+

#include "core/stdafx.h"
#include "AimAssist.h"

#include "core/editablereg.h"
#include "core/player.h"
#include "core/ScriptInterpreter.h"
#include "core/VPApp.h"
#include "parts/ball.h"
#include "parts/flipper.h"
#include "parts/primitive.h"
#include "physics/collideex.h"
#include "physics/hitball.h"
#include "physics/hitflipper.h"
#include "physics/PhysicsEngine.h"
#include "renderer/Renderer.h"
#include "steamframe/OutlaneDeflectors.h"
#include "steamframe/SlowMotion.h"
#include "ui/live/LiveUI.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>

namespace
{

constexpr float NEAR_FLIPPER = 12.f; // A ball this close to the rubber of a lowered flipper gets a line [VPU]
constexpr int MAX_FLIP_STEPS = 300; // Dry run of the flip: 1 ms steps
constexpr float TRACE_STEP = 0.2f; // Trace of the path: 2 ms steps [VPT]
constexpr int MAX_TRACE_STEPS = 1000;
constexpr float MAX_TRACE_LENGTH = 2000.f; // [VPU]
constexpr float GRID_CELL = 64.f; // Broad phase of the trace [VPU]
constexpr float LINE_HALF_WIDTH = 3.5f; // [VPU]
constexpr float LINE_LIFT = 1.5f; // Above the playfield [VPU]
constexpr float RING_WIDTH = 3.f; // [VPU]
constexpr float DEFAULT_CONE_DEG = 4.f; // Expected error before a position along the flipper has its first flips measured
constexpr int CALIBRATED_FLIPS = 3;
constexpr float MAX_MEASURED_ERROR_DEG = 20.f; // A larger error is something else (the ball hit a post on its way): not measured
constexpr uint32_t MAX_MEASURE_MS = 300; // Game time after a flip to see the ball leave the flipper

std::atomic<bool> s_on { false };
std::atomic<float> s_delayMs { 100.f };

bool PassesThrough(const IEditable* editable)
{
   if (editable == nullptr)
      return true;
   switch (editable->GetItemType())
   {
   case eItemTrigger:
   case eItemKicker:
   case eItemGate:
   case eItemSpinner:
   case eItemFlipper:
   case eItemPlunger:
   case eItemBall: return true;
   default: return false;
   }
}

float WrapDegrees(float a)
{
   while (a > 180.f)
      a -= 360.f;
   while (a < -180.f)
      a += 360.f;
   return a;
}

std::filesystem::path CalibrationPath() { return g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "aim-assist.json"); }

}

bool AimAssist::IsOn() { return s_on; }

float AimAssist::GetDelay() { return s_delayMs; }

void AimAssist::SetDelay(float ms)
{
   s_delayMs = clamp(ms, 0.f, 200.f);
   Settings& settings = g_settingsService.GetAppSettings();
   settings.SetPlayer_AimAssistDelay(s_delayMs, false);
   settings.Save();
}

void AimAssist::SetOn(bool on)
{
   s_on = on;
   Settings& settings = g_settingsService.GetAppSettings();
   settings.SetPlayer_AimAssist(on, false);
   settings.Save();
   PLOGI << "[AimAssist] " << (on ? "On" : "Off");
}

std::unique_ptr<AimAssist> AimAssist::Create(Player* player)
{
   if (player == nullptr || player->IsEditorMode() || player->m_isLobby || player->m_renderer == nullptr)
      return nullptr;
   s_on = g_settingsService.GetAppSettings().GetPlayer_AimAssist();
   s_delayMs = g_settingsService.GetAppSettings().GetPlayer_AimAssistDelay();
   std::unique_ptr<AimAssist> aim(new AimAssist(player));
   PinTable* const table = player->m_ptable;
   aim->m_flippers = VPX::SteamFrame::FindBottomFlippers(table, aim->m_reason);
   if (!aim->IsAvailable())
   {
      PLOGI << "[AimAssist] Not available on this table (" << aim->m_reason << ')';
      return aim;
   }
   aim->m_tableKey = lowerCase(PathToUTF8(std::filesystem::path(table->m_filename).filename()));
   aim->m_sides[0].flipper = aim->m_flippers.left;
   aim->m_sides[0].left = true;
   aim->m_sides[1].flipper = aim->m_flippers.right;
   aim->m_sides[1].left = false;
   aim->LoadCalibration();

   // Unlit cyan: not taken for a part of the table (the drain bumpers are red)
   const auto makeMaterial = [table](const std::string& name, float opacity)
   {
      Material* const mat = new Material();
      mat->m_name = name;
      mat->m_type = Material::BASIC;
      mat->m_cBase = RGB(40, 230, 255);
      mat->m_cGlossy = RGB(0, 0, 0);
      mat->m_cClearcoat = RGB(0, 0, 0);
      mat->m_fRoughness = 1.f;
      mat->m_fGlossyImageLerp = 1.f;
      mat->m_fWrapLighting = 0.5f;
      mat->m_fEdge = 1.f;
      mat->m_fEdgeAlpha = 1.f;
      mat->m_fThickness = 0.05f;
      mat->m_fOpacity = opacity;
      mat->m_bOpacityActive = opacity < 1.f;
      table->AddMaterial(mat);
      return mat;
   };
   aim->m_lineMaterial = makeMaterial("SF_AimAssistLine", 1.f);
   aim->m_coneMaterial = makeMaterial("SF_AimAssistCone", 0.18f);

   // Line: a ribbon of PATH_POINTS points, then a ring at the first hit
   std::vector<unsigned int> lineIndices;
   for (unsigned int i = 0; i + 1 < PATH_POINTS; i++)
      lineIndices.insert(lineIndices.end(), { 2 * i, 2 * i + 1, 2 * i + 2, 2 * i + 1, 2 * i + 3, 2 * i + 2 });
   const unsigned int ring = 2 * PATH_POINTS;
   for (unsigned int k = 0; k < RING_SEGMENTS; k++)
   {
      const unsigned int n = (k + 1) % RING_SEGMENTS;
      lineIndices.insert(lineIndices.end(), { ring + 2 * k, ring + 2 * k + 1, ring + 2 * n, ring + 2 * k + 1, ring + 2 * n + 1, ring + 2 * n });
   }
   for (Side& side : aim->m_sides)
   {
      const std::string suffix = side.left ? "L"s : "R"s;
      side.line = aim->AddPart("SF_AimAssistLine" + suffix, aim->m_lineMaterial, 2 * PATH_POINTS + 2 * RING_SEGMENTS, std::vector<unsigned int>(lineIndices));
      side.cone = aim->AddPart("SF_AimAssistCone" + suffix, aim->m_coneMaterial, 3, { 0, 1, 2 });
   }
   table->RemoveInvalidReferences();
   for (Side& side : aim->m_sides)
      for (Primitive* prim : { side.line, side.cone })
         if (prim)
            prim->RenderSetup(player->m_renderer.get());
   PLOGI << "[AimAssist] Bottom flippers '" << aim->m_flippers.left->GetName() << "' and '" << aim->m_flippers.right->GetName() << "'; " << (s_on ? "on" : "off");
   return aim;
}

AimAssist::AimAssist(Player* player)
   : m_player(player)
{
}

AimAssist::~AimAssist() = default;

Primitive* AimAssist::AddPart(const std::string& name, Material* material, int vertexCount, std::vector<unsigned int>&& indices)
{
   PinTable* const table = m_player->m_ptable;
   Primitive* const prim = static_cast<Primitive*>(EditableRegistry::CreateAndInit(eItemPrimitive, table, 0.f, 0.f));
   if (prim == nullptr)
      return nullptr;
   prim->SetName(table->GetUniqueName(name));
   prim->m_desktopBackdrop = false;
   PrimitiveData& d = prim->m_d;
   d.m_use3DMesh = true;
   d.m_vPosition = Vertex3Ds(0.f, 0.f, 0.f);
   d.m_vSize.Set(1.f, 1.f, 1.f);
   for (float& v : d.m_aRotAndTra)
      v = 0.f;
   d.m_staticRendering = false;
   d.m_toy = true; // No physics
   d.m_collidable = false;
   d.m_visible = false;
   d.m_backfacesEnabled = true;
   d.m_reflectionEnabled = false;
   d.m_hitEvent = false;
   d.m_szMaterial = material->m_name;
   d.m_szImage.clear();
   d.m_disableLightingTop = 1.f;
   d.m_disableLightingBelow = 1.f;
   Mesh& mesh = prim->m_mesh;
   mesh.m_vertices.assign(vertexCount, Vertex3D_NoTex2 { 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f });
   mesh.m_indices = std::move(indices);
   // One animation frame, never played (the part is drawn at frame -1, its m_vertices): the vertex buffer is then dynamic, and the
   // vertices are uploaded again after each change (Primitive::SetVerticesChanged)
   mesh.m_animationFrames.resize(1);
   mesh.m_animationFrames[0].m_frameVerts.assign(vertexCount, Mesh::VertData { 0.f, 0.f, 0.f, 0.f, 0.f, 1.f });
   mesh.m_validBounds = false;
   table->AddPart(prim);
   prim->Release();
   // Known to the script engine like the balls created during play (see OutlaneDeflectors::AddPart): it releases a reference on every
   // scriptable part when it stops
   if (m_player->m_scriptInterpreter)
      m_player->m_scriptInterpreter->AddItem(prim, false);
   return prim;
}

void AimAssist::Remove()
{
   SaveCalibration();
   PinTable* const table = m_player->m_ptable;
   for (Side& side : m_sides)
   {
      for (Primitive* prim : { side.line, side.cone })
         if (prim && FindIndexOf(table->GetParts(), static_cast<IEditable*>(prim)) != -1)
            table->RemovePart(prim);
      side.line = side.cone = nullptr;
   }
   bool removed = false;
   for (Material** mat : { &m_lineMaterial, &m_coneMaterial })
      if (*mat)
      {
         table->RemoveMaterial(*mat);
         *mat = nullptr;
         removed = true;
      }
   if (removed)
      table->RemoveInvalidReferences();
}

bool AimAssist::IsActive() const { return s_on && OutlaneDeflectors::AreCheatsOn() && IsAvailable(); }

bool AimAssist::WasActiveSince(std::chrono::steady_clock::time_point time) const
{
   return IsActive() || (m_lastActive.time_since_epoch().count() != 0 && m_lastActive >= time);
}

std::string AimAssist::GetStatus() const
{
   if (!IsAvailable())
      return "not available on this table (" + m_reason + ')';
   int flips = 0;
   for (const Side& side : m_sides)
      for (const Bin& bin : side.bins)
         flips += bin.n;
   return "the line of a ball on a lowered flipper is shown; " + std::to_string(flips) + (flips == 1 ? " flip" : " flips") + " measured on this table";
}

void AimAssist::Toggle()
{
   if (!OutlaneDeflectors::AreCheatsOn())
      return; // Only with the cheats on (menu)
   if (!IsAvailable())
   {
      if (m_player->m_liveUI)
         m_notificationId = m_player->m_liveUI->PushNotification("Aim assist: " + GetStatus(), 3000, m_notificationId);
      return;
   }
   SetOn(!s_on);
   if (m_player->m_liveUI)
      m_notificationId = m_player->m_liveUI->PushNotification(s_on ? "Aim assist on (games are marked as assisted)"s : "Aim assist off"s, 2500, m_notificationId);
}

void AimAssist::BuildColliderGrid()
{
   m_gridBuilt = true;
   PinTable* const table = m_player->m_ptable;
   const float R = DEFAULT_BALL_SIZE;
   m_gridX0 = table->m_left;
   m_gridY0 = table->m_top;
   m_gridW = max(1, static_cast<int>(ceilf((table->m_right - table->m_left) / GRID_CELL)));
   m_gridH = max(1, static_cast<int>(ceilf((table->m_bottom - table->m_top) / GRID_CELL)));
   m_grid.assign(static_cast<size_t>(m_gridW) * m_gridH, {});
   m_colliders.clear();
   for (HitObject* ho : m_player->m_physics->GetHitObjects())
   {
      if (ho == nullptr || PassesThrough(ho->m_editable))
         continue;
      const int type = ho->GetType();
      if (type == ePlane || type >= eTrigger)
         continue;
      if (type == eTriangle && fabsf(static_cast<const HitTriangle*>(ho)->m_normal.z) > 0.98f)
         continue; // Floors
      const FRect3D& b = ho->m_hitBBox;
      if (b.zhigh < -5.f || b.zlow > 3.f * R + 10.f)
         continue; // Not at the height of a ball on the playfield
      const int i0 = max(0, static_cast<int>(floorf((b.left - R - m_gridX0) / GRID_CELL))), i1 = min(m_gridW - 1, static_cast<int>(floorf((b.right + R - m_gridX0) / GRID_CELL)));
      const int j0 = max(0, static_cast<int>(floorf((b.top - R - m_gridY0) / GRID_CELL))), j1 = min(m_gridH - 1, static_cast<int>(floorf((b.bottom + R - m_gridY0) / GRID_CELL)));
      if (i0 > i1 || j0 > j1)
         continue;
      const uint32_t index = static_cast<uint32_t>(m_colliders.size());
      m_colliders.push_back(ho);
      for (int j = j0; j <= j1; j++)
         for (int i = i0; i <= i1; i++)
            m_grid[static_cast<size_t>(j) * m_gridW + i].push_back(index);
   }
   m_stamp.assign(m_colliders.size(), 0);
   PLOGI << "[AimAssist] " << m_colliders.size() << " colliders for the trace";
}

bool AimAssist::Trace(const Vertex3Ds& start, const Vertex3Ds& velocity, float radius, Prediction& out)
{
   if (!m_gridBuilt)
      BuildColliderGrid();
   const Vertex3Ds& g = m_player->m_physics->GetGravity();
   HitBall ball;
   ball.m_physics = m_player->m_physics;
   ball.m_d.m_radius = radius;
   ball.m_d.m_pos = start;
   ball.m_d.m_pos.z += LINE_LIFT; // Clear of the floor: the trace only looks for walls, posts and ramp entrances
   ball.m_d.m_vel = Vertex3Ds(velocity.x, velocity.y, 0.f);
   out.path.clear();
   out.path.push_back(ball.m_d.m_pos);
   out.hit = false;
   float length = 0.f;
   for (int step = 0; step < MAX_TRACE_STEPS && length < MAX_TRACE_LENGTH; step++)
   {
      Vertex3Ds& p = ball.m_d.m_pos;
      Vertex3Ds& v = ball.m_d.m_vel;
      v.x += g.x * TRACE_STEP;
      v.y += g.y * TRACE_STEP;
      const float x0 = min(p.x, p.x + v.x * TRACE_STEP) - radius, x1 = max(p.x, p.x + v.x * TRACE_STEP) + radius;
      const float y0 = min(p.y, p.y + v.y * TRACE_STEP) - radius, y1 = max(p.y, p.y + v.y * TRACE_STEP) + radius;
      const int i0 = max(0, static_cast<int>(floorf((x0 - m_gridX0) / GRID_CELL))), i1 = min(m_gridW - 1, static_cast<int>(floorf((x1 - m_gridX0) / GRID_CELL)));
      const int j0 = max(0, static_cast<int>(floorf((y0 - m_gridY0) / GRID_CELL))), j1 = min(m_gridH - 1, static_cast<int>(floorf((y1 - m_gridY0) / GRID_CELL)));
      if (i0 > i1 || j0 > j1)
         break; // Off the table
      m_query++;
      float best = TRACE_STEP + 1.f;
      for (int j = j0; j <= j1; j++)
         for (int i = i0; i <= i1; i++)
            for (const uint32_t index : m_grid[static_cast<size_t>(j) * m_gridW + i])
            {
               if (m_stamp[index] == m_query)
                  continue;
               m_stamp[index] = m_query;
               HitObject* const ho = m_colliders[index];
               if (!ho->m_enabled)
                  continue;
               CollisionEvent coll;
               coll.m_ball = &ball;
               coll.m_obj = ho;
               const float t = ho->HitTest(ball.m_d, TRACE_STEP, coll);
               if (t < 0.f || t > TRACE_STEP || t >= best || coll.m_isContact)
                  continue;
               if (fabsf(coll.m_hitnormal.z) > 0.98f || v.Dot(coll.m_hitnormal) >= 0.f)
                  continue; // A floor, or moving away
               best = t;
            }
      if (best <= TRACE_STEP)
      {
         p += v * best;
         out.path.push_back(p);
         out.hit = true;
         return true;
      }
      p += v * TRACE_STEP;
      length += sqrtf(v.x * v.x + v.y * v.y) * TRACE_STEP;
      if (step % 3 == 2)
         out.path.push_back(p);
   }
   out.path.push_back(ball.m_d.m_pos);
   return out.path.size() > 1;
}

bool AimAssist::Predict(Side& side, const Ball* realBall, Prediction& out)
{
   out = Prediction();
   Flipper* const flipper = side.flipper;
   HitFlipper* const hf = flipper->GetHitFlipper();
   if (hf == nullptr || !hf->m_enabled)
      return false;
   const FlipperMoverObject& mover = hf->m_flipperMover;
   if (mover.m_solState || fabsf(mover.m_angleCur - mover.m_angleStart) > 0.05f)
      return false; // Raised, or on its way: firing it now does nothing
   const BallS& rb = realBall->m_hitBall.m_d;
   if (rb.m_lockedInKicker || rb.m_pos.z > 2.5f * rb.m_radius)
      return false;
   out.ball = realBall;

   // A flip now: what the calibration compares the real flips with
   Vertex3Ds pos, vel;
   int bin = 0;
   if (DryFlip(side, realBall, 0, pos, vel, bin))
   {
      out.measurable = true;
      out.measureBin = bin;
      out.measureRawAngle = atan2f(vel.y, vel.x);
   }

   // The flip shown: after the reaction time, in game time (slow motion stretches the real time the player has)
   const float speedOfGame = m_player->m_slowMotion ? m_player->m_slowMotion->GetSpeed() : 1.f;
   const int leadSteps = static_cast<int>(lroundf(s_delayMs * speedOfGame * 1000.f / static_cast<float>(PHYSICS_STEPTIME)));
   if (leadSteps > 0 && !DryFlip(side, realBall, leadSteps, pos, vel, bin))
      return out.measurable;
   if (leadSteps == 0 && !out.measurable)
      return false;

   // The direction, turned by the error measured on the real flips of this position along the flipper
   out.bin = bin;
   out.rawAngle = atan2f(vel.y, vel.x);
   const Bin& b = side.bins[out.bin];
   float coneDeg = DEFAULT_CONE_DEG;
   if (b.n > 0)
   {
      const double mean = b.sum / b.n;
      out.correction = ANGTORAD(static_cast<float>(mean * b.n / (b.n + 2.)));
      if (b.n >= CALIBRATED_FLIPS)
         coneDeg = clamp(static_cast<float>(sqrt(max(0., b.sumSq / b.n - mean * mean))) + 0.5f, 1.f, 6.f);
   }
   out.coneHalfAngle = ANGTORAD(coneDeg);
   const float speed = sqrtf(sqrf(vel.x) + sqrf(vel.y));
   const float angle = out.rawAngle + out.correction;
   const Vertex3Ds velocity(speed * cosf(angle), speed * sinf(angle), 0.f);
   if (!Trace(pos, velocity, rb.m_radius, out))
      return out.measurable;
   // The line starts at the ball, then where the flipper releases it
   out.path.insert(out.path.begin(), Vertex3Ds(rb.m_pos.x, rb.m_pos.y, rb.m_pos.z + LINE_LIFT));
   out.valid = true;
   return true;
}

bool AimAssist::DryFlip(const Side& side, const Ball* realBall, int leadSteps, Vertex3Ds& releasePos, Vertex3Ds& releaseVel, int& bin) const
{
   Flipper* const flipper = side.flipper;
   HitFlipper* const hf = flipper->GetHitFlipper();
   const BallS& rb = realBall->m_hitBall.m_d;
   const Vertex2D& c = flipper->m_d.m_Center;
   const VPX::SteamFrame::FlipperPoint tip = VPX::SteamFrame::GetFlipperTip(flipper, flipper->m_d.m_StartAngle);
   const float ax = tip.x - c.x, ay = tip.y - c.y;
   // On the lowered flipper or close to it: where along it, or false
   const auto onFlipper = [&](const Vertex3Ds& p, int& b)
   {
      const float dx = p.x - c.x, dy = p.y - c.y;
      const float u = (dx * ax + dy * ay) / (ax * ax + ay * ay);
      if (u < -0.05f || u > 1.05f)
         return false;
      const float uc = clamp(u, 0.f, 1.f);
      const float rubber = flipper->m_d.m_BaseRadius + (flipper->m_d.m_EndRadius - flipper->m_d.m_BaseRadius) * uc;
      if (sqrtf(sqrf(dx - uc * ax) + sqrf(dy - uc * ay)) > rubber + rb.m_radius + NEAR_FLIPPER)
         return false;
      b = clamp(static_cast<int>(uc * BINS), 0, BINS - 1);
      return true;
   };
   if (!onFlipper(rb.m_pos, bin))
      return false;

   // Dry run on copies (no event, no rumble: HitFlipper::m_dryRun): the ball rolls on the lowered flipper for leadSteps, then it is fired
   HitFlipper sim(*hf);
   sim.m_dryRun = true;
   sim.m_flipperMover.m_enableRotateEvent = 0;
   sim.m_flipperMover.m_solState = leadSteps <= 0;
   HitBall ball;
   ball.m_physics = realBall->m_hitBall.m_physics;
   ball.m_d.m_pos = rb.m_pos;
   ball.m_d.m_vel = rb.m_vel;
   ball.m_d.m_vel.z = 0.f;
   ball.m_d.m_radius = rb.m_radius;
   ball.m_d.m_mass = rb.m_mass;
   ball.m_angularmomentum = realBall->m_hitBall.m_angularmomentum;
   const Vertex3Ds& g = m_player->m_physics->GetGravity();
   const float dt = static_cast<float>(PHYS_FACTOR);
   const float reach = flipper->m_d.m_FlipperRadius + max(flipper->m_d.m_BaseRadius, flipper->m_d.m_EndRadius) + rb.m_radius + 5.f;
   const auto advance = [&](float t)
   {
      ball.m_d.m_pos += ball.m_d.m_vel * t;
      sim.m_flipperMover.UpdateDisplacements(t);
   };
   int hits = 0;
   bool left = false;
   for (int step = 0; step < leadSteps + MAX_FLIP_STEPS && !left; step++)
   {
      if (step == leadSteps && leadSteps > 0)
      {
         // Fired: the ball must still be on the flipper (it may have rolled off its tip or away during the reaction time)
         if (!onFlipper(ball.m_d.m_pos, bin))
            return false;
         sim.m_flipperMover.m_solState = true;
         hits = 0;
      }
      sim.m_flipperMover.UpdateVelocities();
      ball.m_d.m_vel.x += g.x * dt; // No floor in the dry run: the ball stays at its height
      ball.m_d.m_vel.y += g.y * dt;
      float remaining = dt;
      for (int k = 0; k < 4 && remaining > 0.f; k++)
      {
         CollisionEvent coll;
         coll.m_ball = &ball;
         coll.m_obj = &sim;
         const float t = sim.HitTest(ball.m_d, remaining, coll);
         if (t < 0.f || t > remaining || coll.m_isContact)
            break;
         advance(t);
         remaining -= t;
         sim.Collide(coll);
         hits++;
      }
      advance(remaining);
      if (step >= leadSteps)
      {
         const float ex = ball.m_d.m_pos.x - c.x, ey = ball.m_d.m_pos.y - c.y;
         left = hits > 0 && ex * ex + ey * ey > reach * reach;
      }
   }
   if (!left || ball.m_d.m_vel.y > -1.f)
      return false; // Still on the flipper (a cradle), or not up the table
   releasePos = ball.m_d.m_pos;
   releaseVel = ball.m_d.m_vel;
   return true;
}

void AimAssist::Show(Side& side, const Prediction& prediction)
{
   if (side.line == nullptr || side.cone == nullptr || prediction.path.size() < 2)
   {
      Hide(side);
      return;
   }
   const float radius = prediction.ball ? prediction.ball->m_hitBall.m_d.m_radius : 25.f;
   const std::vector<Vertex3Ds>& path = prediction.path;
   const auto z = [&](const Vertex3Ds& p) { return p.z - radius; }; // The path is lifted by LINE_LIFT (Trace): just above the playfield

   // Ribbon: the path resampled to PATH_POINTS points
   std::vector<Vertex3D_NoTex2>& lv = side.line->m_mesh.m_vertices;
   const size_t m = path.size();
   float px = 0.f, py = -1.f; // Direction of the last segment, for the repeated points
   for (int i = 0; i < PATH_POINTS; i++)
   {
      const size_t k = static_cast<size_t>(lroundf(static_cast<float>(i) * static_cast<float>(m - 1) / static_cast<float>(PATH_POINTS - 1)));
      const Vertex3Ds& p = path[min(k, m - 1)];
      const Vertex3Ds& q = path[min(k + 1, m - 1)];
      const Vertex3Ds& o = path[k > 0 ? k - 1 : 0];
      float dx = q.x - o.x, dy = q.y - o.y;
      const float len = sqrtf(dx * dx + dy * dy);
      if (len > 1e-3f)
      {
         px = dx / len;
         py = dy / len;
      }
      const float nx = -py * LINE_HALF_WIDTH, ny = px * LINE_HALF_WIDTH;
      lv[2 * i] = { p.x + nx, p.y + ny, z(p), 0.f, 0.f, 1.f, 0.f, 0.f };
      lv[2 * i + 1] = { p.x - nx, p.y - ny, z(p), 0.f, 0.f, 1.f, 1.f, 0.f };
   }
   // Ring where the ball hits (collapsed when nothing is hit within the length of the trace)
   const Vertex3Ds& end = path.back();
   for (int k = 0; k < RING_SEGMENTS; k++)
   {
      const float a = static_cast<float>(k) * (2.f * static_cast<float>(M_PI) / RING_SEGMENTS);
      const float r0 = prediction.hit ? radius - RING_WIDTH : 0.f, r1 = prediction.hit ? radius : 0.f;
      lv[2 * PATH_POINTS + 2 * k] = { end.x + r0 * cosf(a), end.y + r0 * sinf(a), z(end), 0.f, 0.f, 1.f, 0.f, 0.f };
      lv[2 * PATH_POINTS + 2 * k + 1] = { end.x + r1 * cosf(a), end.y + r1 * sinf(a), z(end), 0.f, 0.f, 1.f, 1.f, 0.f };
   }
   side.line->SetVerticesChanged();
   side.line->m_d.m_visible = true;

   // Cone of the expected error, from where the ball leaves the flipper, as long as the line
   float length = 0.f;
   for (size_t k = 2; k < m; k++)
      length += sqrtf(sqrf(path[k].x - path[k - 1].x) + sqrf(path[k].y - path[k - 1].y));
   const Vertex3Ds& a = path[min<size_t>(1, m - 1)]; // Where the flipper releases the ball (path[0] is the ball)
   const float dir = atan2f(path[min<size_t>(2, m - 1)].y - a.y, path[min<size_t>(2, m - 1)].x - a.x);
   std::vector<Vertex3D_NoTex2>& cv = side.cone->m_mesh.m_vertices;
   cv[0] = { a.x, a.y, z(a), 0.f, 0.f, 1.f, 0.f, 0.f };
   for (int s = 0; s < 2; s++)
   {
      const float d = dir + (s == 0 ? -1.f : 1.f) * prediction.coneHalfAngle;
      cv[1 + s] = { a.x + length * cosf(d), a.y + length * sinf(d), z(a), 0.f, 0.f, 1.f, 0.f, 0.f };
   }
   side.cone->SetVerticesChanged();
   side.cone->m_d.m_visible = true;
   side.shown = true;
}

void AimAssist::Hide(Side& side)
{
   if (!side.shown)
      return;
   side.shown = false;
   if (side.line)
      side.line->m_d.m_visible = false;
   if (side.cone)
      side.cone->m_d.m_visible = false;
}

void AimAssist::MeasureFlips(Side& side)
{
   HitFlipper* const hf = side.flipper->GetHitFlipper();
   if (hf == nullptr)
      return;
   const bool solenoid = hf->m_flipperMover.m_solState;
   // Fired while a line was shown: its ball is followed until it leaves the flipper
   if (solenoid && !side.solenoid && side.prediction.measurable)
   {
      side.measure.ball = side.prediction.ball;
      side.measure.bin = side.prediction.measureBin;
      side.measure.rawAngle = side.prediction.measureRawAngle;
      side.measure.startMs = m_player->m_time_msec;
   }
   side.solenoid = solenoid;
   if (side.measure.ball == nullptr)
      return;
   const auto& balls = m_player->m_vball;
   if (std::find(balls.begin(), balls.end(), side.measure.ball) == balls.end() || m_player->m_time_msec - side.measure.startMs > MAX_MEASURE_MS)
   {
      side.measure.ball = nullptr;
      return;
   }
   const BallS& d = side.measure.ball->m_hitBall.m_d;
   const Vertex2D& c = side.flipper->m_d.m_Center;
   const float reach = side.flipper->m_d.m_FlipperRadius + max(side.flipper->m_d.m_BaseRadius, side.flipper->m_d.m_EndRadius) + d.m_radius + 15.f;
   if (sqrf(d.m_pos.x - c.x) + sqrf(d.m_pos.y - c.y) < reach * reach)
      return;
   const float speed = sqrtf(sqrf(d.m_vel.x) + sqrf(d.m_vel.y));
   if (speed > 3.f && d.m_vel.y < 0.f)
   {
      const float error = WrapDegrees(RADTOANG(atan2f(d.m_vel.y, d.m_vel.x) - side.measure.rawAngle));
      if (fabsf(error) < MAX_MEASURED_ERROR_DEG)
      {
         Bin& bin = side.bins[side.measure.bin];
         bin.n++;
         bin.sum += error;
         bin.sumSq += static_cast<double>(error) * error;
         m_calibrationChanged = true;
         PLOGI << "[AimAssist] " << (side.left ? "Left" : "Right") << " flip at " << (side.measure.bin * 100 / BINS) << "% of the flipper: " << error
               << " degrees from the dry run (" << bin.n << " flips there, mean " << bin.sum / bin.n << ')';
      }
   }
   side.measure.ball = nullptr;
}

void AimAssist::Update()
{
   if (!IsAvailable() || m_player->m_physics == nullptr)
      return;
   const bool active = IsActive();
   if (active)
      m_lastActive = std::chrono::steady_clock::now();
   for (Side& side : m_sides)
   {
      if (!active)
      {
         Hide(side);
         side.prediction = Prediction();
         side.measure.ball = nullptr;
         side.solenoid = false;
         continue;
      }
      MeasureFlips(side);
      // The ball on this flipper with a shot (the first one found: two balls rarely sit on the same flipper)
      Prediction prediction;
      bool found = false;
      for (const Ball* ball : m_player->m_vball)
         if (Predict(side, ball, prediction))
         {
            found = true;
            break;
         }
      if (found)
      {
         if (prediction.valid)
            Show(side, prediction);
         else
            Hide(side); // A flip now has a dry run (measured), the delayed one has no shot
         side.prediction = std::move(prediction);
      }
      else
      {
         Hide(side);
         side.prediction = Prediction();
      }
   }
}

void AimAssist::LoadCalibration()
{
   const std::filesystem::path path = CalibrationPath();
   std::error_code ec;
   if (!std::filesystem::exists(path, ec))
      return;
   try
   {
      std::ifstream in(path);
      const nlohmann::json root = nlohmann::json::parse(in);
      if (!root.contains(m_tableKey))
         return;
      const nlohmann::json& entry = root[m_tableKey];
      for (Side& side : m_sides)
      {
         const char* const key = side.left ? "left" : "right";
         if (!entry.contains(key) || !entry[key].is_array())
            continue;
         const nlohmann::json& bins = entry[key];
         for (size_t i = 0; i < bins.size() && i < BINS; i++)
            if (bins[i].is_array() && bins[i].size() == 3)
            {
               side.bins[i].n = bins[i][0].get<int>();
               side.bins[i].sum = bins[i][1].get<double>();
               side.bins[i].sumSq = bins[i][2].get<double>();
            }
      }
      PLOGI << "[AimAssist] Calibration of the table loaded: " << GetStatus();
   }
   catch (const std::exception& e)
   {
      PLOGE << "[AimAssist] Cannot read " << path << ": " << e.what();
   }
}

void AimAssist::SaveCalibration() const
{
   if (!m_calibrationChanged || m_tableKey.empty())
      return;
   const std::filesystem::path path = CalibrationPath();
   nlohmann::json root = nlohmann::json::object();
   try
   {
      std::error_code ec;
      if (std::filesystem::exists(path, ec))
      {
         std::ifstream in(path);
         root = nlohmann::json::parse(in);
         if (!root.is_object())
            root = nlohmann::json::object();
      }
   }
   catch (const std::exception&)
   {
      root = nlohmann::json::object();
   }
   nlohmann::json entry = nlohmann::json::object();
   for (const Side& side : m_sides)
   {
      nlohmann::json bins = nlohmann::json::array();
      for (const Bin& bin : side.bins)
         bins.push_back({ bin.n, bin.sum, bin.sumSq });
      entry[side.left ? "left" : "right"] = std::move(bins);
   }
   root[m_tableKey] = std::move(entry);
   std::ofstream out(path);
   out << root.dump(1);
   PLOGI << "[AimAssist] Calibration saved: " << GetStatus();
}
