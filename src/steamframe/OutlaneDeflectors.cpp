// license:GPLv3+

#include "core/stdafx.h"
#include "OutlaneDeflectors.h"

#include "core/editablereg.h"
#include "core/player.h"
#include "core/ScriptInterpreter.h"
#include "core/VPApp.h"
#include "parts/ball.h"
#include "parts/flipper.h"
#include "parts/plunger.h"
#include "parts/primitive.h"
#include "physics/collideex.h"
#include "physics/PhysicsEngine.h"
#include "renderer/Renderer.h"
#include "ui/live/LiveUI.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>

namespace
{

constexpr float CELL = 2.f; // Grid step, in VPU
constexpr float MIN_OPEN_HEIGHT = 150.f; // An outlane opening on its inner side is only taken this far above the flippers
constexpr float SLOPE_DEG = 35.f; // Slope of the top edge of the wedges
constexpr float WEDGE_DEPTH = 12.f;
constexpr float WEDGE_HEIGHT = 40.f;
constexpr float WALL_OVERLAP = 8.f; // How far the wedges go into the outer wall
constexpr float MAX_LANE_LENGTH = 600.f; // From the pivot of the flipper to the top of the separator
constexpr float MAX_WEDGE_WIDTH = 160.f;

enum Cell : uint8_t
{
   FREE = 0,
   OBSTACLE = 1, // A collider of the table
   BLOCKER = 2, // Added by the detection: flippers, the line between their tips, the shooter lane
};

struct Grid
{
   float x0 = 0.f, y0 = 0.f;
   int w = 0, h = 0;
   std::vector<uint8_t> cells;
   std::vector<uint8_t> drain; // 1: reached from the drain, 2: lane followed by the detection (debug image)
   std::vector<const IEditable*> owners; // Debug: the part that closed each cell (only when the debug image is asked for)
   const IEditable* owner = nullptr; // Debug: the part being rasterized
   std::vector<size_t> path; // Debug: shortest way from the drain to the playfield above the flippers (it should go through an outlane)

   std::string OwnersOf(int i0, int i1, int j) const // Debug: names of the parts closing cells of a row
   {
      std::string names;
      if (owners.empty() || j < 0 || j >= h)
         return names;
      const IEditable* last = nullptr;
      for (int i = max(0, i0); i <= min(w - 1, i1); i++)
      {
         const IEditable* o = owners[static_cast<size_t>(j) * w + i];
         if (o != last && At(i, j) != FREE)
            names += (names.empty() ? "" : ", ") + (o ? std::string(o->GetName()) : "added blocker"s);
         last = o;
      }
      return names;
   }

   float X(int i) const { return x0 + (static_cast<float>(i) + 0.5f) * CELL; }
   float Y(int j) const { return y0 + (static_cast<float>(j) + 0.5f) * CELL; }
   int I(float x) const { return static_cast<int>(floorf((x - x0) / CELL)); }
   int J(float y) const { return static_cast<int>(floorf((y - y0) / CELL)); }
   bool In(int i, int j) const { return i >= 0 && j >= 0 && i < w && j < h; }
   uint8_t& At(int i, int j) { return cells[static_cast<size_t>(j) * w + i]; }
   uint8_t At(int i, int j) const { return cells[static_cast<size_t>(j) * w + i]; }
   bool Free(int i, int j) const { return In(i, j) && At(i, j) == FREE; }
   uint8_t& Drain(int i, int j) { return drain[static_cast<size_t>(j) * w + i]; }
   uint8_t Drain(int i, int j) const { return drain[static_cast<size_t>(j) * w + i]; }

   // Marks the cells of a box whose center passes the test
   template <class F> void Fill(float minX, float minY, float maxX, float maxY, uint8_t value, F inside)
   {
      const int i0 = max(0, I(minX)), i1 = min(w - 1, I(maxX));
      const int j0 = max(0, J(minY)), j1 = min(h - 1, J(maxY));
      for (int j = j0; j <= j1; j++)
         for (int i = i0; i <= i1; i++)
            if (At(i, j) == FREE && inside(X(i), Y(j)))
            {
               At(i, j) = value;
               if (!owners.empty())
                  owners[static_cast<size_t>(j) * w + i] = owner;
            }
   }
};

float SegmentDistance2D(float px, float py, float ax, float ay, float bx, float by, float* t = nullptr)
{
   const float dx = bx - ax, dy = by - ay;
   const float len2 = dx * dx + dy * dy;
   float u = len2 > 0.f ? ((px - ax) * dx + (py - ay) * dy) / len2 : 0.f;
   u = clamp(u, 0.f, 1.f);
   if (t)
      *t = u;
   const float qx = ax + u * dx - px, qy = ay + u * dy - py;
   return sqrtf(qx * qx + qy * qy);
}

// Closest point of a triangle to p (Ericson, Real-Time Collision Detection 5.1.5)
Vertex3Ds ClosestOnTriangle(const Vertex3Ds& p, const Vertex3Ds& a, const Vertex3Ds& b, const Vertex3Ds& c)
{
   const Vertex3Ds ab = b - a, ac = c - a, ap = p - a;
   const float d1 = ab.Dot(ap), d2 = ac.Dot(ap);
   if (d1 <= 0.f && d2 <= 0.f)
      return a;
   const Vertex3Ds bp = p - b;
   const float d3 = ab.Dot(bp), d4 = ac.Dot(bp);
   if (d3 >= 0.f && d4 <= d3)
      return b;
   const float vc = d1 * d4 - d3 * d2;
   if (vc <= 0.f && d1 >= 0.f && d3 <= 0.f)
      return a + ab * (d1 / (d1 - d3));
   const Vertex3Ds cp = p - c;
   const float d5 = ab.Dot(cp), d6 = ac.Dot(cp);
   if (d6 >= 0.f && d5 <= d6)
      return c;
   const float vb = d5 * d2 - d1 * d6;
   if (vb <= 0.f && d2 >= 0.f && d6 <= 0.f)
      return a + ac * (d2 / (d2 - d6));
   const float va = d3 * d6 - d5 * d4;
   if (va <= 0.f && (d4 - d3) >= 0.f && (d5 - d6) >= 0.f)
      return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
   const float denom = 1.f / (va + vb + vc);
   return a + ab * (vb * denom) + ac * (vc * denom);
}

// Height distance from the ball center to a vertical range
float HeightGap(float z, float zlow, float zhigh) { return max(0.f, max(zlow - z, z - zhigh)); }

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

// The colliders of the table, as the cells a ball center (at playfield level) cannot be in
void RasterizeColliders(Grid& grid, const std::vector<HitObject*>& colliders, float R)
{
   const float zc = R; // Ball center on the playfield
   const float r2 = R * R;
   for (const HitObject* ho : colliders)
   {
      if (ho == nullptr || !ho->m_enabled || PassesThrough(ho->m_editable))
         continue;
      grid.owner = ho->m_editable;
      switch (ho->GetType())
      {
      case eLineSeg:
      case eLineSegSlingshot:
      {
         const LineSeg* const seg = static_cast<const LineSeg*>(ho);
         const float dz = HeightGap(zc, seg->m_hitBBox.zlow, seg->m_hitBBox.zhigh);
         if (dz >= R)
            break;
         const float reach = sqrtf(r2 - dz * dz);
         grid.Fill(min(seg->v1.x, seg->v2.x) - reach, min(seg->v1.y, seg->v2.y) - reach, max(seg->v1.x, seg->v2.x) + reach, max(seg->v1.y, seg->v2.y) + reach, OBSTACLE,
            [&](float x, float y) { return SegmentDistance2D(x, y, seg->v1.x, seg->v1.y, seg->v2.x, seg->v2.y) < reach; });
         break;
      }
      case eCircle:
      {
         const HitCircle* const circle = static_cast<const HitCircle*>(ho);
         const float dz = HeightGap(zc, circle->m_hitBBox.zlow, circle->m_hitBBox.zhigh);
         if (dz >= R)
            break;
         const float reach = circle->radius + sqrtf(r2 - dz * dz);
         grid.Fill(circle->center.x - reach, circle->center.y - reach, circle->center.x + reach, circle->center.y + reach, OBSTACLE,
            [&](float x, float y) { return (x - circle->center.x) * (x - circle->center.x) + (y - circle->center.y) * (y - circle->center.y) < reach * reach; });
         break;
      }
      case eJoint:
      {
         const HitLineZ* const joint = static_cast<const HitLineZ*>(ho);
         const float dz = HeightGap(zc, joint->m_zlow, joint->m_zhigh);
         if (dz >= R)
            break;
         const float reach = sqrtf(r2 - dz * dz);
         grid.Fill(joint->m_xy.x - reach, joint->m_xy.y - reach, joint->m_xy.x + reach, joint->m_xy.y + reach, OBSTACLE,
            [&](float x, float y) { return (x - joint->m_xy.x) * (x - joint->m_xy.x) + (y - joint->m_xy.y) * (y - joint->m_xy.y) < reach * reach; });
         break;
      }
      case eTriangle:
      {
         // Floors and tops (near horizontal) are left out: the ball rolls on them. Edges and points of meshes are covered by their triangles.
         const HitTriangle* const tri = static_cast<const HitTriangle*>(ho);
         const float nlen = sqrtf(tri->m_normal.Dot(tri->m_normal));
         if (nlen <= 0.f || fabsf(tri->m_normal.z) > 0.7f * nlen)
            break;
         const Vertex3Ds& a = tri->m_rgv[0];
         const Vertex3Ds& b = tri->m_rgv[1];
         const Vertex3Ds& c = tri->m_rgv[2];
         if (min(a.z, min(b.z, c.z)) >= zc + R || max(a.z, max(b.z, c.z)) <= zc - R)
            break;
         grid.Fill(min(a.x, min(b.x, c.x)) - R, min(a.y, min(b.y, c.y)) - R, max(a.x, max(b.x, c.x)) + R, max(a.y, max(b.y, c.y)) + R, OBSTACLE,
            [&](float x, float y)
            {
               const Vertex3Ds p(x, y, zc);
               const Vertex3Ds q = ClosestOnTriangle(p, a, b, c) - p;
               return q.Dot(q) < r2;
            });
         break;
      }
      default: break; // Planes, polygons (tops of walls), 3D lines and points (covered by their triangles or segments)
      }
   }
}

// Capsule of a flipper at an angle, grown by the ball radius
void FillFlipper(Grid& grid, const Flipper* flipper, float angleDeg, float R)
{
   const FlipperData& d = flipper->m_d;
   const float a = ANGTORAD(angleDeg);
   const float cx = d.m_Center.x, cy = d.m_Center.y;
   const float tx = cx + d.m_FlipperRadius * sinf(a), ty = cy - d.m_FlipperRadius * cosf(a);
   const float reach = max(d.m_BaseRadius, d.m_EndRadius) + R;
   grid.Fill(min(cx, tx) - reach, min(cy, ty) - reach, max(cx, tx) + reach, max(cy, ty) + reach, BLOCKER,
      [&](float x, float y)
      {
         float t;
         const float dist = SegmentDistance2D(x, y, cx, cy, tx, ty, &t);
         return dist < d.m_BaseRadius + (d.m_EndRadius - d.m_BaseRadius) * t + R;
      });
}

Vertex2D FlipperTip(const Flipper* flipper, float angleDeg)
{
   const float a = ANGTORAD(angleDeg);
   return Vertex2D(flipper->m_d.m_Center.x + flipper->m_d.m_FlipperRadius * sinf(a), flipper->m_d.m_Center.y - flipper->m_d.m_FlipperRadius * cosf(a));
}

void WriteDebugImage(const Grid& grid, const std::vector<OutlaneDeflectors::Wedge>& wedges, const std::string& path)
{
   FILE* const f = fopen(path.c_str(), "wb");
   if (f == nullptr)
      return;
   fprintf(f, "P6\n%d %d\n255\n", grid.w, grid.h);
   std::vector<uint8_t> row(static_cast<size_t>(grid.w) * 3);
   std::vector<bool> onPath(grid.cells.size(), false);
   for (const size_t c : grid.path)
      onPath[c] = true;
   for (int j = 0; j < grid.h; j++)
   {
      for (int i = 0; i < grid.w; i++)
      {
         uint8_t r = 235, g = 235, b = 235;
         const uint8_t c = grid.At(i, j);
         if (c == OBSTACLE)
            r = g = b = 90;
         else if (c == BLOCKER)
         {
            r = 70; g = 110; b = 220;
         }
         else if (grid.Drain(i, j) == 2)
         {
            r = 240; g = 200; b = 30;
         }
         else if (grid.Drain(i, j) == 1)
         {
            r = 150; g = 215; b = 150;
         }
         const float x = grid.X(i), y = grid.Y(j);
         if (onPath[static_cast<size_t>(j) * grid.w + i])
         {
            r = 220; g = 0; b = 220;
         }
         for (const auto& w : wedges)
         {
            // Inside the quadrilateral A, B, B + depth, A + depth (convex, between the top edge and the same edge moved down)
            const float lo = min(w.ax, w.bx), hi = max(w.ax, w.bx);
            if (x < lo || x > hi)
               continue;
            const float t = (x - w.ax) / (w.bx - w.ax);
            const float top = w.ay + t * (w.by - w.ay);
            if (y >= top && y <= top + w.depth)
            {
               r = 230; g = 30; b = 30;
            }
         }
         row[i * 3] = r;
         row[i * 3 + 1] = g;
         row[i * 3 + 2] = b;
      }
      fwrite(row.data(), 1, row.size(), f);
   }
   fclose(f);
}

struct Run
{
   int s, e;
};

// The free runs of a row that are marked as reached from the drain
std::vector<Run> MarkedRuns(const Grid& grid, int j)
{
   std::vector<Run> runs;
   int i = 0;
   while (i < grid.w)
   {
      if (grid.Free(i, j) && grid.Drain(i, j))
      {
         const int s = i;
         while (i < grid.w && grid.Free(i, j) && grid.Drain(i, j))
            i++;
         runs.push_back({ s, i - 1 });
      }
      else
         i++;
   }
   return runs;
}

// Struct of a recipe of outlane-deflectors.json
struct Recipe
{
   std::string id;
   std::vector<std::string> files;
   bool detect = true;
   bool disabled = false;
   std::vector<OutlaneDeflectors::Wedge> wedges;
};

std::vector<Recipe> LoadRecipes(const std::filesystem::path& path)
{
   std::vector<Recipe> recipes;
   std::ifstream in(path);
   if (!in)
      return recipes;
   try
   {
      const nlohmann::json json = nlohmann::json::parse(in);
      for (const auto& entry : json.value("recipes", nlohmann::json::array()))
      {
         Recipe recipe;
         recipe.id = entry.value("id", ""s);
         recipe.detect = entry.value("detect", true);
         recipe.disabled = entry.value("disabled", false);
         if (const auto match = entry.find("match"); match != entry.end())
            for (const auto& file : match->value("files", nlohmann::json::array()))
               recipe.files.push_back(lowerCase(file.get<std::string>()));
         for (const auto& d : entry.value("deflectors", nlohmann::json::array()))
         {
            OutlaneDeflectors::Wedge w;
            w.left = d.value("side", "left"s) != "right";
            const auto a = d.at("a"), b = d.at("b");
            w.ax = a.at(0).get<float>();
            w.ay = a.at(1).get<float>();
            w.bx = b.at(0).get<float>();
            w.by = b.at(1).get<float>();
            w.depth = d.value("depth", WEDGE_DEPTH);
            recipe.wedges.push_back(w);
         }
         if (!recipe.id.empty())
            recipes.push_back(std::move(recipe));
      }
   }
   catch (const std::exception& e)
   {
      PLOGE << "[OutlaneDeflectors] Cannot read " << path << ": " << e.what();
   }
   return recipes;
}

// The recipe of the table: the local file adds recipes, or replaces or turns off the shipped ones of the same id
std::optional<Recipe> FindRecipe(const PinTable* table)
{
   std::vector<Recipe> recipes = LoadRecipes(g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Assets, std::filesystem::path("fixes") / "outlane-deflectors.json"));
   for (Recipe& local : LoadRecipes(g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "outlane-deflectors.json")))
   {
      std::erase_if(recipes, [&](const Recipe& r) { return r.id == local.id; });
      recipes.push_back(std::move(local));
   }
   const std::string name = lowerCase(PathToUTF8(std::filesystem::path(table->m_filename).filename()));
   for (const Recipe& recipe : recipes)
      if (!recipe.disabled && std::ranges::any_of(recipe.files, [&](const std::string& file) { return !file.empty() && name.find(file) != std::string::npos; }))
         return recipe;
   return std::nullopt;
}

} // namespace

std::vector<OutlaneDeflectors::Wedge> OutlaneDeflectors::Detect(PinTable* table, const std::vector<HitObject*>& colliders, std::string& reason, const std::string& debugImagePath)
{
   std::vector<Wedge> wedges;
   const float R = DEFAULT_BALL_SIZE; // Radius of the default ball

   // The two bottom flippers: the lowest pair in the lower half of the table, one on each side of the center pointing toward it at rest, at about the same
   // height (tables may hide other flippers, e.g. under the apron)
   const float midX = 0.5f * (table->m_left + table->m_right), midY = 0.5f * (table->m_top + table->m_bottom);
   std::vector<Flipper*> lefts, rights;
   for (IEditable* part : table->GetParts())
   {
      if (part->GetItemType() != eItemFlipper)
         continue;
      Flipper* const flipper = static_cast<Flipper*>(part);
      const Vertex2D& c = flipper->m_d.m_Center;
      if (c.y < midY || flipper->m_d.m_FlipperRadius < 40.f)
         continue;
      const Vertex2D tip = FlipperTip(flipper, flipper->m_d.m_StartAngle);
      if (c.x < midX && tip.x > c.x)
         lefts.push_back(flipper);
      else if (c.x >= midX && tip.x < c.x)
         rights.push_back(flipper);
   }
   Flipper* flippers[2] = { nullptr, nullptr };
   for (Flipper* l : lefts)
      for (Flipper* r : rights)
      {
         const Vertex2D& cl = l->m_d.m_Center;
         const Vertex2D& cr = r->m_d.m_Center;
         if (fabsf(cl.y - cr.y) > 100.f || fabsf((cl.x - midX) + (cr.x - midX)) > 150.f)
            continue; // Not a mirrored pair
         if (flippers[0] == nullptr || cl.y + cr.y > flippers[0]->m_d.m_Center.y + flippers[1]->m_d.m_Center.y)
         {
            flippers[0] = l;
            flippers[1] = r;
         }
      }
   if (flippers[0] == nullptr)
   {
      reason = "no pair of bottom flippers";
      return wedges;
   }
   PLOGI << "[OutlaneDeflectors] Bottom flippers '" << flippers[0]->GetName() << "' (" << flippers[0]->m_d.m_Center.x << ", " << flippers[0]->m_d.m_Center.y << ") and '"
         << flippers[1]->GetName() << "' (" << flippers[1]->m_d.m_Center.x << ", " << flippers[1]->m_d.m_Center.y << ')';
   const Vertex2D pivotL = flippers[0]->m_d.m_Center, pivotR = flippers[1]->m_d.m_Center;
   const float cutY = min(pivotL.y, pivotR.y);

   Grid grid;
   grid.x0 = table->m_left;
   grid.y0 = max(table->m_top, cutY - MAX_LANE_LENGTH - 200.f);
   grid.w = static_cast<int>(ceilf((table->m_right - table->m_left) / CELL));
   grid.h = static_cast<int>(ceilf((table->m_bottom - grid.y0) / CELL));
   if (grid.w <= 0 || grid.h <= 0)
   {
      reason = "empty table";
      return wedges;
   }
   grid.cells.assign(static_cast<size_t>(grid.w) * grid.h, FREE);
   grid.drain.assign(grid.cells.size(), 0);
   const bool debug = !debugImagePath.empty();
   if (debug)
      grid.owners.assign(grid.cells.size(), nullptr);

   // Closed: the flippers wherever they swing, the line between their tips at rest (the center drain), and the shooter lane
   for (Flipper* flipper : flippers)
   {
      const float a0 = flipper->m_d.m_StartAngle, a1 = flipper->m_d.m_EndAngle;
      const int steps = max(1, static_cast<int>(ceilf(fabsf(a1 - a0) / 1.5f)));
      for (int k = 0; k <= steps; k++)
         FillFlipper(grid, flipper, a0 + (a1 - a0) * static_cast<float>(k) / static_cast<float>(steps), R);
   }
   const Vertex2D tipL = FlipperTip(flippers[0], flippers[0]->m_d.m_StartAngle), tipR = FlipperTip(flippers[1], flippers[1]->m_d.m_StartAngle);
   const float sealReach = max(flippers[0]->m_d.m_EndRadius, flippers[1]->m_d.m_EndRadius) + R;
   grid.Fill(min(tipL.x, tipR.x) - sealReach, min(tipL.y, tipR.y) - sealReach, max(tipL.x, tipR.x) + sealReach, max(tipL.y, tipR.y) + sealReach, BLOCKER,
      [&](float x, float y) { return SegmentDistance2D(x, y, tipL.x, tipL.y, tipR.x, tipR.y) < sealReach; });
   // The shooter lane: the lowest plunger below the flipper pivots and right of the right flipper (others are kickbacks, at the bottom of an outlane), closed from
   // its tip down over its own width (wider, it would close the outlane next to the shooter lane when the wall between them is thin)
   Plunger* shooter = nullptr;
   for (IEditable* part : table->GetParts())
      if (part->GetItemType() == eItemPlunger && static_cast<Plunger*>(part)->m_d.m_v.y > max(pivotL.y, pivotR.y) && static_cast<Plunger*>(part)->m_d.m_v.x > pivotR.x
         && (shooter == nullptr || static_cast<Plunger*>(part)->m_d.m_v.y > shooter->m_d.m_v.y))
         shooter = static_cast<Plunger*>(part);
   if (shooter)
   {
      const PlungerData& d = shooter->m_d;
      grid.Fill(d.m_v.x - d.m_width, d.m_v.y - d.m_stroke - R, d.m_v.x + d.m_width, table->m_bottom, BLOCKER, [](float, float) { return true; });
   }

   // The parts of the table with a ball one cell smaller: outlanes are often barely wider than the ball, and the cells along a channel of the exact
   // ball size would close it here and there (the flippers keep the full radius: the gaps around them stay closed)
   const float Rg = R - CELL;
   RasterizeColliders(grid, colliders, Rg);

   // The drain: what is reached below the higher pivot from under the middle of the line between the tips
   const int cutRow = clamp(grid.J(cutY), 1, grid.h - 1);
   int seedI = grid.I(0.5f * (tipL.x + tipR.x)), seedJ = grid.J(max(tipL.y, tipR.y) + sealReach + CELL);
   while (seedJ < grid.h && !grid.Free(seedI, seedJ))
      seedJ++;
   if (!grid.Free(seedI, seedJ))
   {
      reason = "no drain found under the flippers";
      if (!debugImagePath.empty())
         WriteDebugImage(grid, wedges, debugImagePath);
      return wedges;
   }
   std::deque<std::pair<int, int>> queue;
   queue.emplace_back(seedI, seedJ);
   grid.Drain(seedI, seedJ) = 1;
   while (!queue.empty())
   {
      const auto [i, j] = queue.front();
      queue.pop_front();
      static constexpr int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
      for (const auto& d : dirs)
      {
         const int ni = i + d[0], nj = j + d[1];
         if (nj >= cutRow && grid.Free(ni, nj) && !grid.Drain(ni, nj))
         {
            grid.Drain(ni, nj) = 1;
            queue.emplace_back(ni, nj);
         }
      }
   }

   // Debug: the shortest way from the drain to the playfield above the flippers, without the limit of the cut (through an outlane, or a leak)
   if (debug)
   {
      std::vector<int> parent(grid.cells.size(), -1);
      std::deque<int> bfs;
      const int seed = seedJ * grid.w + seedI;
      parent[seed] = seed;
      bfs.push_back(seed);
      int target = -1;
      const int ti = grid.I(midX), tj = grid.J(cutY - 200.f);
      while (!bfs.empty() && target < 0)
      {
         const int c = bfs.front();
         bfs.pop_front();
         const int i = c % grid.w, j = c / grid.w;
         if (j <= tj && abs(i - ti) < 50)
            target = c;
         static constexpr int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
         for (const auto& d : dirs)
            if (grid.Free(i + d[0], j + d[1]) && parent[(j + d[1]) * grid.w + i + d[0]] < 0)
            {
               parent[(j + d[1]) * grid.w + i + d[0]] = c;
               bfs.push_back((j + d[1]) * grid.w + i + d[0]);
            }
      }
      for (int c = target; c >= 0 && c != seed; c = parent[c])
         grid.path.push_back(static_cast<size_t>(c));
      PLOGI << "[OutlaneDeflectors] Debug: way from the drain to the playfield " << (target < 0 ? "not found"s : std::to_string(grid.path.size() * 2) + " VPU long");
   }

   // Above the cut, row by row upward: the free runs reached from a marked cell of the row below
   for (int j = cutRow - 1; j >= 0; j--)
   {
      int i = 0;
      while (i < grid.w)
      {
         if (!grid.Free(i, j))
         {
            i++;
            continue;
         }
         const int s = i;
         bool reached = false;
         while (i < grid.w && grid.Free(i, j))
         {
            reached |= grid.Drain(i, j + 1) != 0;
            i++;
         }
         if (reached)
            for (int k = s; k < i; k++)
               grid.Drain(k, j) = 1;
      }
   }

   // The outlanes: marked runs outside the pivots, from the cut upward, where they first get narrow (lanes may run diagonally toward the drain
   // at the height of the flippers), followed upward to where they join a lane that is not reached from the drain
   std::vector<std::string> rejected;
   const auto follow = [&](const int startRow, const Run& start)
   {
      const bool left = grid.X(start.e) < pivotL.x;
      const char* const side = left ? "left" : "right";
      Run cur = start;
      int mergeRow = -1, mergeX = -1;
      for (int j = startRow - 1; j >= 0 && grid.Y(cutRow) - grid.Y(j) <= MAX_LANE_LENGTH; j--)
      {
         for (int k = cur.s; k <= cur.e; k++)
            grid.Drain(k, j + 1) = 2;
         std::optional<Run> next;
         for (const Run& run : MarkedRuns(grid, j))
            if (run.s <= cur.e && run.e >= cur.s && (!next || (min(run.e, cur.e) - max(run.s, cur.s)) > (min(next->e, cur.e) - max(next->s, cur.s))))
               next = run;
         if (!next)
         {
            if (debug)
               PLOGI << "[OutlaneDeflectors] Debug: lane closed at y " << grid.Y(j) << " by " << grid.OwnersOf(cur.s, cur.e, j);
            break; // Closed above (a dead end)
         }
         // Joined a lane that is not reached from the drain: free cells of the row below that are not marked
         for (int k = next->s; k <= next->e && mergeX < 0; k++)
            if (grid.Free(k, j + 1) && !grid.Drain(k, j + 1))
               mergeX = k;
         // Or opens on its inner side onto the playfield above the inlane (the inlane ends lower, below the area the other outlane marked):
         // the run there reaches at least half a ball beyond the lane toward the flippers. Not near the flippers, where a lane coming from the
         // drain may widen into a wide outlane (a wedge there would be at its bottom)
         const int open = static_cast<int>(ceilf(R / CELL));
         if (mergeX < 0 && grid.Y(cutRow) - grid.Y(j) >= MIN_OPEN_HEIGHT && (left ? next->e > cur.e + open : next->s < cur.s - open))
            mergeX = left ? cur.e + open : cur.s - open;
         if (mergeX >= 0)
         {
            mergeRow = j;
            break;
         }
         cur = *next;
         if (static_cast<float>(cur.e - cur.s + 1) * CELL > 4.f * R)
            break; // Opens on a wide area without a separator
      }
      if (debug)
         PLOGI << "[OutlaneDeflectors] Debug: " << side << " lane from y " << grid.Y(startRow) << " x " << grid.X(start.s) << ".." << grid.X(start.e) << " followed to y "
               << grid.Y(cur.s >= 0 ? max(mergeRow, 0) : 0) << " x " << grid.X(cur.s) << ".." << grid.X(cur.e) << (mergeRow >= 0 ? " merge at x "s + std::to_string(grid.X(mergeX)) : " no merge"s);
      if (mergeRow < 0)
      {
         rejected.push_back(std::string(side) + " lane does not join an inlane");
         return;
      }
      const bool inner = left ? mergeX > cur.e : mergeX < cur.s;
      if (!inner)
      {
         rejected.push_back(std::string(side) + " lane joins on its outer side");
         return;
      }
      // The top of the separator: the obstacle cells between the lane and what it joins, in the row below the merge
      const int sepRow = mergeRow + 1;
      int os, oe;
      if (left)
      {
         os = cur.e + 1;
         oe = os;
         while (oe + 1 < grid.w && !grid.Free(oe + 1, sepRow))
            oe++;
      }
      else
      {
         oe = cur.s - 1;
         os = oe;
         while (os - 1 >= 0 && !grid.Free(os - 1, sepRow))
            os--;
      }
      const int apexI = (os + oe) / 2;
      int topRow = sepRow;
      while (topRow - 1 >= 0 && !grid.Free(apexI, topRow - 1))
         topRow--;
      const float apexX = grid.X(apexI);
      const float sepTopY = grid.y0 + static_cast<float>(topRow) * CELL + Rg; // Real top of the separator (its cells are grown by the ball radius)

      Wedge w;
      w.left = left;
      w.bx = apexX;
      w.by = sepTopY - 2.f;
      w.depth = WEDGE_DEPTH;
      const float tanSlope = tanf(ANGTORAD(SLOPE_DEG));
      // The outer wall, at the height of the high end (looked for again as the high end moves up)
      float wallX = left ? grid.X(cur.s) - 0.5f * CELL - Rg : grid.X(cur.e) + 0.5f * CELL + Rg;
      bool found = true;
      for (int iter = 0; iter < 4; iter++)
      {
         w.ax = left ? wallX - WALL_OVERLAP : wallX + WALL_OVERLAP;
         w.ay = w.by - tanSlope * fabsf(w.bx - w.ax);
         const int rowA = grid.J(w.ay);
         if (rowA < 0)
         {
            found = false;
            break;
         }
         int k = grid.I(w.bx);
         const int step = left ? -1 : 1;
         while (grid.In(k, rowA) && grid.Free(k, rowA))
            k += step;
         const float wallAtA = left ? grid.X(k) + 0.5f * CELL - Rg : grid.X(k) - 0.5f * CELL + Rg;
         if (left ? wallAtA >= wallX - 0.5f : wallAtA <= wallX + 0.5f)
            break;
         wallX = wallAtA;
      }
      if (!found || fabsf(w.bx - w.ax) > MAX_WEDGE_WIDTH)
      {
         rejected.push_back(std::string(side) + " outer wall too far from the separator");
         return;
      }
      PLOGI << "[OutlaneDeflectors] " << side << " outlane: lane x " << grid.X(start.s) << ".." << grid.X(start.e) << " at y " << grid.Y(startRow) << ", separator top ("
            << apexX << ", " << sepTopY << "), wedge (" << w.ax << ", " << w.ay << ") -> (" << w.bx << ", " << w.by << ")";
      wedges.push_back(w);
   };
   for (int j = cutRow - 1; j >= 0 && grid.Y(cutRow) - grid.Y(j) <= MAX_LANE_LENGTH; j--)
      for (const Run& run : MarkedRuns(grid, j))
      {
         const bool left = grid.X(run.e) < pivotL.x;
         if (!left && grid.X(run.s) <= pivotR.x)
            continue; // Between the flippers
         if (static_cast<float>(run.e - run.s + 1) * CELL > 3.f * R)
            continue; // Not a lane, or one running diagonally here
         if (std::ranges::any_of(wedges, [&](const Wedge& w) { return w.left == left; }))
            continue; // One outlane per side: the lowest one (the marked parts above its top are the inlane's, joined from above)
         bool followed = false;
         for (int k = run.s; k <= run.e && !followed; k++)
            followed = grid.Drain(k, j) == 2;
         if (!followed)
            follow(j, run);
      }
   if (wedges.empty())
   {
      reason = rejected.empty() ? "no lane outside the flippers leads to the drain"s : rejected.front();
      for (size_t i = 1; i < rejected.size(); i++)
         reason += ", " + rejected[i];
   }
   else
      for (const std::string& r : rejected)
         PLOGI << "[OutlaneDeflectors] Left out: " << r;
   if (!debugImagePath.empty())
      WriteDebugImage(grid, wedges, debugImagePath);
   return wedges;
}

// Player.Cheats of the application settings, read at each table start and written by the menu; read each frame on the logic thread
static std::atomic<bool> s_cheatsOn { false };

bool OutlaneDeflectors::AreCheatsOn() { return s_cheatsOn; }

void OutlaneDeflectors::SetCheatsOn(bool on)
{
   s_cheatsOn = on;
   Settings& settings = g_settingsService.GetAppSettings();
   settings.SetPlayer_Cheats(on, false);
   settings.Save();
   PLOGI << "[OutlaneDeflectors] Cheats " << (on ? "on" : "off");
}

std::unique_ptr<OutlaneDeflectors> OutlaneDeflectors::Create(Player* player, PhysicsEngine* physics)
{
   if (player == nullptr || physics == nullptr || player->IsEditorMode())
      return nullptr;
   s_cheatsOn = g_settingsService.GetAppSettings().GetPlayer_Cheats();
   PinTable* const table = player->m_ptable;
   std::unique_ptr<OutlaneDeflectors> deflectors(new OutlaneDeflectors(player));
   const auto start = std::chrono::steady_clock::now();

   std::string debugImage;
   if (const char* const dir = std::getenv("VPX_OUTLANE_DEBUG"); dir && *dir)
      debugImage = PathToUTF8(std::filesystem::path(dir) / (PathToUTF8(std::filesystem::path(table->m_filename).stem()) + ".ppm"));

   const std::optional<Recipe> recipe = FindRecipe(table);
   if (recipe && !recipe->wedges.empty())
   {
      deflectors->m_wedges = recipe->wedges;
      deflectors->m_source = recipe->id;
   }
   else if (recipe && !recipe->detect)
   {
      deflectors->m_source = recipe->id;
      deflectors->m_reason = "turned off for this table by recipe " + recipe->id;
   }
   else
   {
      deflectors->m_wedges = Detect(table, physics->GetHitObjects(), deflectors->m_reason, debugImage);
      deflectors->m_source = "detected";
   }
   const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
   if (deflectors->m_wedges.empty())
   {
      PLOGI << "[OutlaneDeflectors] None on this table (" << deflectors->m_reason << "), " << ms << " ms";
      return deflectors;
   }
   PLOGI << "[OutlaneDeflectors] " << deflectors->m_wedges.size() << " outlanes (" << deflectors->m_source << "), " << ms << " ms";

   Material* const mat = new Material();
   mat->m_name = "SF_OutlaneDeflector";
   mat->m_type = Material::BASIC;
   mat->m_cBase = RGB(220, 20, 20);
   mat->m_cGlossy = RGB(30, 30, 30);
   mat->m_cClearcoat = RGB(0, 0, 0);
   mat->m_fRoughness = 0.4f;
   mat->m_fGlossyImageLerp = 1.f;
   mat->m_fWrapLighting = 0.5f;
   mat->m_fEdge = 1.f;
   mat->m_fEdgeAlpha = 1.f;
   mat->m_fThickness = 0.05f;
   mat->m_fOpacity = 1.f;
   mat->m_bOpacityActive = false;
   table->AddMaterial(mat);
   deflectors->m_material = mat;
   for (const Wedge& w : deflectors->m_wedges)
      deflectors->AddPart(w);
   table->RemoveInvalidReferences();
   for (Primitive* prim : deflectors->m_parts)
   {
      prim->RenderSetup(player->m_renderer.get());
      physics->Add(prim);
   }

   deflectors->m_wanted = table->GetSettings().GetPlayer_OutlaneDeflectors();
   if (deflectors->m_wanted && s_cheatsOn)
      deflectors->Apply(true); // No ball yet
   return deflectors;
}

OutlaneDeflectors::OutlaneDeflectors(Player* player)
   : m_player(player)
{
}

OutlaneDeflectors::~OutlaneDeflectors() = default;

void OutlaneDeflectors::AddPart(const Wedge& w)
{
   PinTable* const table = m_player->m_ptable;
   Primitive* const prim = static_cast<Primitive*>(EditableRegistry::CreateAndInit(eItemPrimitive, table, 0.f, 0.f));
   if (prim == nullptr)
      return;
   prim->SetName(table->GetUniqueName(w.left ? "SF_OutlaneDeflectorL"s : "SF_OutlaneDeflectorR"s));
   prim->m_desktopBackdrop = false;
   PrimitiveData& d = prim->m_d;
   d.m_use3DMesh = true;
   d.m_vPosition = Vertex3Ds(0.f, 0.f, 0.f);
   d.m_vSize.Set(1.f, 1.f, 1.f);
   for (float& v : d.m_aRotAndTra)
      v = 0.f;
   d.m_staticRendering = false;
   d.m_toy = false;
   d.m_collidable = false;
   d.m_visible = false;
   d.m_backfacesEnabled = true;
   d.m_reflectionEnabled = false;
   d.m_hitEvent = false;
   d.m_szMaterial = m_material->m_name;
   d.m_szPhysicsMaterial.clear();
   d.m_szImage.clear();
   d.m_overwritePhysics = true;
   d.m_elasticity = 0.6f;
   d.m_elasticityFalloff = 0.f;
   d.m_friction = 0.3f;
   d.m_scatter = 0.f;
   d.m_threshold = 2.f;
   d.m_disableLightingTop = 0.5f; // Half unlit: clearly red on dark tables too
   d.m_disableLightingBelow = 1.f;

   // Outline: the top edge A -> B, then the same edge moved down by the depth
   const Vertex2D outline[4] = { Vertex2D(w.ax, w.ay), Vertex2D(w.bx, w.by), Vertex2D(w.bx, w.by + w.depth), Vertex2D(w.ax, w.ay + w.depth) };
   float cx = 0.f, cy = 0.f;
   for (const Vertex2D& p : outline)
   {
      cx += 0.25f * p.x;
      cy += 0.25f * p.y;
   }
   vector<Vertex3D_NoTex2>& vertices = prim->m_mesh.m_vertices;
   vector<unsigned int>& indices = prim->m_mesh.m_indices;
   vertices.clear(); // The default mesh of a new primitive
   indices.clear();
   // Triangles with their normal (v1 - v0) x (v2 - v0) outward, as the collision of primitives expects (see Primitive::PhysicSetup)
   const auto addTriangle = [&](const Vertex3D_NoTex2& a, const Vertex3D_NoTex2& b, const Vertex3D_NoTex2& c, const Vertex3Ds& outward)
   {
      const Vertex3Ds e0(b.x - a.x, b.y - a.y, b.z - a.z), e1(c.x - a.x, c.y - a.y, c.z - a.z);
      const Vertex3Ds n = CrossProduct(e0, e1);
      const unsigned int o = static_cast<unsigned int>(vertices.size());
      vertices.push_back(a);
      vertices.push_back(b);
      vertices.push_back(c);
      if (n.Dot(outward) >= 0.f)
         indices.insert(indices.end(), { o, o + 1, o + 2 });
      else
         indices.insert(indices.end(), { o, o + 2, o + 1 });
   };
   // Sides
   for (int i = 0; i < 4; i++)
   {
      const Vertex2D& p = outline[i];
      const Vertex2D& q = outline[(i + 1) % 4];
      float nx = q.y - p.y, ny = -(q.x - p.x);
      const float len = sqrtf(nx * nx + ny * ny);
      if (len <= 0.f)
         continue;
      nx /= len;
      ny /= len;
      if (nx * (0.5f * (p.x + q.x) - cx) + ny * (0.5f * (p.y + q.y) - cy) < 0.f)
      {
         nx = -nx;
         ny = -ny;
      }
      const Vertex3D_NoTex2 p0 { p.x, p.y, 0.f, nx, ny, 0.f, 0.f, 1.f }, p1 { p.x, p.y, WEDGE_HEIGHT, nx, ny, 0.f, 0.f, 0.f };
      const Vertex3D_NoTex2 q0 { q.x, q.y, 0.f, nx, ny, 0.f, 1.f, 1.f }, q1 { q.x, q.y, WEDGE_HEIGHT, nx, ny, 0.f, 1.f, 0.f };
      addTriangle(p0, p1, q1, Vertex3Ds(nx, ny, 0.f));
      addTriangle(p0, q1, q0, Vertex3Ds(nx, ny, 0.f));
   }
   // Top
   Vertex3D_NoTex2 top[4];
   for (int i = 0; i < 4; i++)
      top[i] = { outline[i].x, outline[i].y, WEDGE_HEIGHT, 0.f, 0.f, 1.f, 0.f, 0.f };
   addTriangle(top[0], top[1], top[2], Vertex3Ds(0.f, 0.f, 1.f));
   addTriangle(top[0], top[2], top[3], Vertex3Ds(0.f, 0.f, 1.f));
   prim->m_mesh.m_validBounds = false;

   table->AddPart(prim);
   prim->Release();
   // Known to the script engine like the balls created during play (Player::CreateBall): when it stops, it releases a reference on every
   // scriptable part of the table, which it only took for the parts added to it; without this, the part was freed before the physics
   // engine released its colliders (crash when the table quits)
   if (m_player->m_scriptInterpreter)
      m_player->m_scriptInterpreter->AddItem(prim, false);
   m_parts.push_back(prim);
}

void OutlaneDeflectors::Remove()
{
   PinTable* const table = m_player->m_ptable;
   for (Primitive* prim : m_parts)
      if (FindIndexOf(table->GetParts(), static_cast<IEditable*>(prim)) != -1)
         table->RemovePart(prim);
   m_parts.clear();
   if (m_material)
   {
      table->RemoveMaterial(m_material);
      m_material = nullptr;
      table->RemoveInvalidReferences();
   }
}

void OutlaneDeflectors::Apply(bool active)
{
   for (Primitive* prim : m_parts)
   {
      prim->put_Collidable(active ? VARIANT_TRUE : VARIANT_FALSE);
      prim->m_d.m_visible = active;
   }
   if (m_active || active)
      m_lastActive = std::chrono::steady_clock::now();
   if (m_active != active)
      PLOGI << "[OutlaneDeflectors] " << (active ? "On" : "Off");
   m_active = active;
}

bool OutlaneDeflectors::IsBallInTheWay() const
{
   for (const Ball* ball : m_player->m_vball)
   {
      const vec3& p = ball->GetPosition();
      const float r = ball->GetRadius();
      for (const Wedge& w : m_wedges)
      {
         // Distance to the quadrilateral of the wedge (its top edge and the edge below)
         const float x0 = min(w.ax, w.bx) - r, x1 = max(w.ax, w.bx) + r;
         if (p.x < x0 || p.x > x1 || p.z > WEDGE_HEIGHT + r)
            continue;
         const float t = clamp((p.x - w.ax) / (w.bx - w.ax), 0.f, 1.f);
         const float top = w.ay + t * (w.by - w.ay);
         if (p.y > top - r && p.y < top + w.depth + r)
            return true;
      }
   }
   return false;
}

void OutlaneDeflectors::Update()
{
   if (m_parts.empty())
      return;
   if (m_active)
      m_lastActive = std::chrono::steady_clock::now();
   const bool wanted = m_wanted && s_cheatsOn; // Cheats off: never there, whatever the choice of the table
   if (wanted == m_active)
   {
      m_waitingNotified = false;
      return;
   }
   if (wanted && IsBallInTheWay())
   {
      if (!m_waitingNotified && m_player->m_liveUI)
         m_notificationId = m_player->m_liveUI->PushNotification("Outlane deflectors: waiting for the ball to leave"s, 2000, m_notificationId);
      m_waitingNotified = true;
      return;
   }
   Apply(wanted);
}

void OutlaneDeflectors::SetWanted(bool wanted)
{
   m_wanted = wanted;
   Settings& settings = g_settingsService.GetActiveSettings();
   settings.SetPlayer_OutlaneDeflectors(wanted, true);
   settings.Save();
}

void OutlaneDeflectors::Toggle()
{
   if (!s_cheatsOn)
      return; // Only with the cheats on (menu)
   if (m_parts.empty())
   {
      if (m_player->m_liveUI)
         m_notificationId = m_player->m_liveUI->PushNotification("Outlane deflectors: " + GetStatus(), 3000, m_notificationId);
      return;
   }
   SetWanted(!m_wanted);
   if (m_player->m_liveUI)
      m_notificationId = m_player->m_liveUI->PushNotification(m_wanted ? "Outlane deflectors on (games are marked as assisted)"s : "Outlane deflectors off"s, 2500, m_notificationId);
}

std::string OutlaneDeflectors::GetStatus() const
{
   if (m_parts.empty())
      return "no outlane found on this table" + (m_reason.empty() ? ""s : " (" + m_reason + ')');
   std::string status = std::to_string(m_parts.size()) + (m_parts.size() == 1 ? " outlane" : " outlanes");
   status += m_source == "detected" ? " found"s : " placed by recipe " + m_source;
   return status;
}

bool OutlaneDeflectors::WasActiveSince(std::chrono::steady_clock::time_point time) const
{
   return m_active || (m_lastActive.time_since_epoch().count() != 0 && m_lastActive >= time);
}
