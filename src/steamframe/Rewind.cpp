// license:GPLv3+

#include "core/stdafx.h"
#include "Rewind.h"

#include "core/player.h"
#include "core/VPApp.h"
#include "audio/AudioPlayer.h"
#include "parts/ball.h"
#include "parts/flipper.h"
#include "parts/plunger.h"
#include "parts/kicker.h"
#include "parts/trigger.h"
#include "physics/hitball.h"
#include "physics/hitflipper.h"
#include "physics/PhysicsEngine.h"
#include "steamframe/BottomFlippers.h"
#include "steamframe/OutlaneDeflectors.h"
#include "steamframe/SlowMotion.h"
#include "ui/live/LiveUI.h"

#include "miniaudio/miniaudio.h"

#include <cmath>
#include <filesystem>

namespace
{

constexpr double HISTORY_US = 10e6; // How far back the balls can go [game time]
constexpr double RECORD_PERIOD_US = 4000.; // A snapshot every 4 ms of game time
constexpr double MIN_HISTORY_US = 50000.; // Less than this recorded: nothing to rewind
constexpr double RATE_START = 1.; // Rewind speed when the button is pressed (1 = the game's own pace, backward)
constexpr double RATE_MAX = 3.; // reached after RATE_RAMP_US of holding
constexpr double RATE_RAMP_US = 2e6;
constexpr uint64_t NOTIFICATION_PERIOD_US = 100000;
constexpr int MAX_LOGGED = 200; // Log lines per table
constexpr float RESTING_SPEED = 0.5f; // A ball slower than this past the flippers' tips is resting [VPU/VPT]
constexpr double RESTED_US = 1e6; // Resting there this long: drained

std::atomic<bool> s_on { false };

}

// The rewind sound: a tape running backward (looped) while the button is held, a thump and a rising whoosh as the game goes on
// (assets/sounds/rewind-*.wav, made by steamframe/tools/slowmo-sounds.py). Played head-locked on the backglass output, outside the
// table's sounds
class RewindSound final
{
public:
   RewindSound(ma_engine* engine, float level)
   {
      const char* const names[2] = { "rewind-loop.wav", "rewind-end.wav" };
      ma_sound* const sounds[2] = { &m_loop, &m_end };
      for (int i = 0; i < 2; i++)
      {
         const std::string path = PathToUTF8(g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Assets, std::filesystem::path("sounds") / names[i]));
         m_ok[i] = ma_sound_init_from_file(engine, path.c_str(), MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, nullptr, sounds[i]) == MA_SUCCESS;
         if (!m_ok[i])
            PLOGE << "[Rewind] Cannot load the sound " << path;
         else
            ma_sound_set_volume(sounds[i], level);
      }
      if (m_ok[0])
         ma_sound_set_looping(&m_loop, MA_TRUE);
   }

   ~RewindSound()
   {
      ma_sound* const sounds[2] = { &m_loop, &m_end };
      for (int i = 0; i < 2; i++)
         if (m_ok[i])
         {
            ma_sound_stop(sounds[i]);
            ma_sound_uninit(sounds[i]);
         }
   }

   void Start()
   {
      if (!m_ok[0])
         return;
      ma_sound_stop(&m_loop);
      ma_sound_seek_to_pcm_frame(&m_loop, 0);
      ma_sound_set_fade_in_milliseconds(&m_loop, 0.f, 1.f, 40);
      ma_sound_set_pitch(&m_loop, 1.f);
      ma_sound_start(&m_loop);
   }

   void SetRate(float rate)
   {
      if (m_ok[0])
         ma_sound_set_pitch(&m_loop, 0.85f + 0.15f * rate); // Higher as the rewind speeds up
   }

   void End(bool resumed)
   {
      if (m_ok[0])
         ma_sound_stop(&m_loop);
      if (resumed && m_ok[1])
      {
         ma_sound_stop(&m_end);
         ma_sound_seek_to_pcm_frame(&m_end, 0);
         ma_sound_start(&m_end);
      }
   }

   void Pause(bool paused)
   {
      if (!m_ok[0])
         return;
      if (paused && ma_sound_is_playing(&m_loop))
         ma_sound_stop(&m_loop);
      else if (!paused && !ma_sound_is_playing(&m_loop))
         ma_sound_start(&m_loop);
   }

private:
   ma_sound m_loop {}, m_end {};
   bool m_ok[2] {};
};

bool Rewind::IsOn() { return s_on; }

void Rewind::SetOn(bool on)
{
   s_on = on;
   Settings& settings = g_settingsService.GetAppSettings();
   settings.SetPlayer_Rewind(on, false);
   settings.Save();
   PLOGI << "[Rewind] " << (on ? "On" : "Off");
}

std::unique_ptr<Rewind> Rewind::Create(Player* player)
{
   if (player == nullptr || player->IsEditorMode() || player->m_isLobby)
      return nullptr;
   s_on = g_settingsService.GetAppSettings().GetPlayer_Rewind();
   std::unique_ptr<Rewind> rewind(new Rewind(player));
   // Drain: the triggers and kickers below the lower tip of the bottom flippers at rest, the shooter lanes left out (see IsDrained)
   std::string reason;
   const VPX::SteamFrame::BottomFlippers bottom = VPX::SteamFrame::FindBottomFlippers(player->m_ptable, reason);
   if (bottom.Found())
   {
      const float tipL = VPX::SteamFrame::GetFlipperTip(bottom.left, bottom.left->m_d.m_StartAngle).y;
      const float tipR = VPX::SteamFrame::GetFlipperTip(bottom.right, bottom.right->m_d.m_StartAngle).y;
      rewind->m_tipY = max(tipL, tipR);
   }
   for (IEditable* editable : player->m_ptable->GetParts())
      if (editable->GetItemType() == eItemPlunger)
      {
         const Plunger* const plunger = static_cast<const Plunger*>(editable);
         const float margin = plunger->m_d.m_width + DEFAULT_BALL_SIZE;
         rewind->m_shooterLanes.emplace_back(plunger->m_d.m_v.x - margin, plunger->m_d.m_v.x + margin);
      }
   const auto inShooterLane = [&](float x)
   {
      for (const auto& [x0, x1] : rewind->m_shooterLanes)
         if (x >= x0 && x <= x1)
            return true;
      return false;
   };
   std::string drainNames;
   for (IEditable* editable : player->m_ptable->GetParts())
   {
      Vertex2D c;
      const void* part = nullptr;
      if (editable->GetItemType() == eItemTrigger)
      {
         Trigger* const trigger = static_cast<Trigger*>(editable);
         c = trigger->m_d.m_vCenter;
         part = static_cast<const IFireEvents*>(trigger);
      }
      else if (editable->GetItemType() == eItemKicker)
      {
         Kicker* const kicker = static_cast<Kicker*>(editable);
         c = kicker->m_d.m_vCenter;
         part = static_cast<const IFireEvents*>(kicker);
      }
      if (part && c.y > rewind->m_tipY && !inShooterLane(c.x))
      {
         rewind->m_drainParts.push_back(part);
         drainNames += (drainNames.empty() ? "" : ", ") + editable->GetName();
      }
   }
   for (IEditable* editable : player->m_ptable->GetParts())
      if (editable->GetItemType() == eItemFlipper)
      {
         Flipper* const flipper = static_cast<Flipper*>(editable);
         if (HitFlipper* const hf = flipper->GetHitFlipper(); hf)
         {
            rewind->m_flipperParts.push_back(flipper);
            rewind->m_flippers.push_back(hf);
         }
      }
   if (player->m_audioPlayer)
   {
      ma_engine* engine = player->m_audioPlayer->GetEngine(VPX::SoundOutTypes::SNDOUT_BACKGLASS);
      if (engine == nullptr)
         engine = player->m_audioPlayer->GetEngine(VPX::SoundOutTypes::SNDOUT_TABLE);
      if (engine)
         rewind->m_sound = std::make_unique<RewindSound>(engine, 0.6f);
   }
   PLOGI << "[Rewind] " << rewind->m_flippers.size() << " flippers; drain " << (bottom.Found() ? "switches: "s + (drainNames.empty() ? "none, a ball resting past the flippers"s : drainNames) : "not watched ("s + reason + ')')
         << "; " << (s_on ? "on" : "off");
   return rewind;
}

Rewind::Rewind(Player* player)
   : m_player(player)
{
}

Rewind::~Rewind() { Stop(); }

void Rewind::Stop()
{
   if (m_sound)
      m_sound->End(false);
   m_sound.reset();
   SetMuted(false);
   m_rewinding = false;
}

bool Rewind::IsActive() const { return s_on && OutlaneDeflectors::AreCheatsOn(); }

bool Rewind::WasActiveSince(std::chrono::steady_clock::time_point time) const
{
   return IsActive() || (m_lastActive.time_since_epoch().count() != 0 && m_lastActive >= time);
}

std::string Rewind::GetStatus() const
{
   const double recorded = m_history.size() >= 2 ? (m_history.back().timeUs - m_history.front().timeUs) / 1e6 : 0.;
   char buffer[64];
   snprintf(buffer, sizeof(buffer), "%.1f s recorded", recorded);
   return buffer;
}

void Rewind::OnButton(bool pressed)
{
   m_pressed = pressed;
}

bool Rewind::OwnsVolume() const { return !(m_player->m_slowMotion && m_player->m_slowMotion->IsAvailable()); }

void Rewind::SetMuted(bool muted)
{
   if (muted == m_muted)
      return;
   m_muted = muted;
   if (!muted)
      m_player->UpdateVolume();
   else if (m_player->m_audioPlayer)
      m_player->m_audioPlayer->SetMainVolume(0.f, 0.f, 0.f);
}

bool Rewind::IsDrained(const Ball* ball) const
{
   const BallS& d = ball->m_hitBall.m_d;
   if (d.m_lockedInKicker)
      return true;
   if (d.m_vpVolObjs)
      for (const IFireEvents* part : *d.m_vpVolObjs)
         if (std::find(m_drainParts.begin(), m_drainParts.end(), static_cast<const void*>(part)) != m_drainParts.end())
            return true;
   return std::find(m_restedPastTips.begin(), m_restedPastTips.end(), ball) != m_restedPastTips.end();
}

bool Rewind::IsTracked(const Ball* ball) const { return !IsDrained(ball); }

void Rewind::UpdateTracking()
{
   // Balls resting past the tips (outside the shooter lanes): drained after a second, for tables without a drain trigger or kicker
   std::vector<std::pair<const Ball*, double>> resting;
   for (const Ball* ball : m_player->m_vball)
   {
      const BallS& d = ball->m_hitBall.m_d;
      bool past = d.m_pos.y > m_tipY + DEFAULT_BALL_SIZE && d.m_vel.x * d.m_vel.x + d.m_vel.y * d.m_vel.y < RESTING_SPEED * RESTING_SPEED;
      for (const auto& [x0, x1] : m_shooterLanes)
         past = past && (d.m_pos.x < x0 || d.m_pos.x > x1);
      if (!past)
         continue;
      double since = m_timelineUs;
      for (const auto& [b, t] : m_restingPastTips)
         if (b == ball)
            since = t;
      resting.emplace_back(ball, since);
      if (m_timelineUs - since >= RESTED_US && std::find(m_restedPastTips.begin(), m_restedPastTips.end(), ball) == m_restedPastTips.end())
         m_restedPastTips.push_back(ball);
   }
   m_restingPastTips = std::move(resting);
   m_restedPastTips.erase(std::remove_if(m_restedPastTips.begin(), m_restedPastTips.end(), [this](const Ball* b)
      { return std::find_if(m_restingPastTips.begin(), m_restingPastTips.end(), [b](const auto& r) { return r.first == b; }) == m_restingPastTips.end(); }),
      m_restedPastTips.end());

   std::vector<const Ball*> tracked;
   for (const Ball* ball : m_player->m_vball)
      if (IsTracked(ball))
         tracked.push_back(ball);
   if (tracked == m_tracked)
      return;
   const auto contains = [](const std::vector<const Ball*>& v, const Ball* b) { return std::find(v.begin(), v.end(), b) != v.end(); };
   bool added = false;
   for (const Ball* ball : tracked)
      added |= !contains(m_tracked, ball);
   if (added)
   {
      // A ball released by the table (a new ball, a lock or scoop letting go, a multiball): the balls cannot go back past this moment
      m_history.clear();
      m_drained = false;
   }
   else
   {
      // A ball caught by the table or drained: it leaves the history, the others can still go back
      for (const Ball* ball : m_tracked)
         if (!contains(tracked, ball))
         {
            const auto& balls = m_player->m_vball;
            const bool present = std::find(balls.begin(), balls.end(), ball) != balls.end();
            if (present && ball->m_hitBall.m_d.m_pos.y > m_tipY)
            {
               m_drained = true;
               if (m_logged < MAX_LOGGED)
               {
                  m_logged++;
                  PLOGI << "[Rewind] A ball drained at (" << ball->m_hitBall.m_d.m_pos.x << ", " << ball->m_hitBall.m_d.m_pos.y << "): it cannot be rewound ("
                        << (ball->m_hitBall.m_d.m_lockedInKicker ? "caught by a kicker" : std::find(m_restedPastTips.begin(), m_restedPastTips.end(), ball) != m_restedPastTips.end() ? "resting past the flippers" : "drain switch") << ')';
               }
            }
            for (Snapshot& snapshot : m_history)
               snapshot.balls.erase(std::remove_if(snapshot.balls.begin(), snapshot.balls.end(), [ball](const BallState& b) { return b.ball == ball; }), snapshot.balls.end());
         }
   }
   m_tracked = std::move(tracked);
}

bool Rewind::HistoryBallsGone() const
{
   const auto& balls = m_player->m_vball;
   for (const BallState& b : m_history.back().balls)
      if (std::find(balls.begin(), balls.end(), b.ball) == balls.end() || b.ball->m_hitBall.m_d.m_lockedInKicker)
         return true;
   return false;
}

void Rewind::Record()
{
   Snapshot snapshot;
   snapshot.timeUs = m_timelineUs;
   for (const Ball* tracked : m_tracked)
   {
      Ball* const ball = const_cast<Ball*>(tracked);
      const HitBall& hb = ball->m_hitBall;
      BallState s;
      s.ball = ball;
      s.pos[0] = hb.m_d.m_pos.x, s.pos[1] = hb.m_d.m_pos.y, s.pos[2] = hb.m_d.m_pos.z;
      s.vel[0] = hb.m_d.m_vel.x, s.vel[1] = hb.m_d.m_vel.y, s.vel[2] = hb.m_d.m_vel.z;
      s.angularMomentum[0] = hb.m_angularmomentum.x, s.angularMomentum[1] = hb.m_angularmomentum.y, s.angularMomentum[2] = hb.m_angularmomentum.z;
      for (int r = 0; r < 3; r++)
         for (int c = 0; c < 3; c++)
            s.orientation[r][c] = hb.m_orientation.m_d[r][c];
      snapshot.balls.push_back(s);
   }
   for (const HitFlipper* hf : m_flippers)
      snapshot.flippers.push_back({ hf->m_flipperMover.m_angleCur, hf->m_flipperMover.m_angleSpeed, hf->m_flipperMover.m_angularMomentum });
   m_history.push_back(std::move(snapshot));
   while (m_history.size() > 2 && m_history.front().timeUs < m_timelineUs - HISTORY_US)
      m_history.pop_front();
}

void Rewind::Update(uint64_t nowUs)
{
   PhysicsEngine* const physics = m_player->m_physics;
   const uint64_t dtUs = (m_lastNowUs == 0 || nowUs < m_lastNowUs) ? 0 : min(nowUs - m_lastNowUs, static_cast<uint64_t>(100000));
   m_lastNowUs = nowUs;
   if (physics == nullptr || !physics->IsStarted())
      return;
   const bool active = IsActive();
   if (active)
      m_lastActive = std::chrono::steady_clock::now();
   const uint64_t gameUs = physics->GetCurrentTime();

   if (m_rewinding)
   {
      if (!active)
      {
         Abort("the cheats were turned off");
         return;
      }
      // The game clock stays where it is: the physics catches up to now with nothing to simulate
      if (nowUs > gameUs)
         physics->SkipTime(nowUs - gameUs);
      m_lastGameUs = physics->GetCurrentTime();
      if (HistoryBallsGone())
      {
         Abort("a ball was destroyed or caught by a kicker"); // By the script, while the game was frozen
         return;
      }
      if (m_pressed)
      {
         m_heldUs += static_cast<double>(dtUs);
         const double rate = RATE_START + (RATE_MAX - RATE_START) * min(1., m_heldUs / RATE_RAMP_US);
         m_cursorUs = max(m_history.front().timeUs, m_cursorUs - static_cast<double>(dtUs) * rate);
         ShowAt(m_cursorUs);
         if (m_sound)
            m_sound->SetRate(static_cast<float>(rate));
         if (m_player->m_liveUI && nowUs - m_lastNotificationUs >= NOTIFICATION_PERIOD_US)
         {
            m_lastNotificationUs = nowUs;
            char text[64];
            snprintf(text, sizeof(text), "<< Rewind  -%.1f s", (m_history.back().timeUs - m_cursorUs) / 1e6);
            m_notificationId = m_player->m_liveUI->PushNotification(text, 600, m_notificationId);
         }
      }
      else
         Resume();
      return;
   }

   // Timeline: the game time, without the time spent rewinding
   if (gameUs > m_lastGameUs && m_lastGameUs != 0)
      m_timelineUs += static_cast<double>(gameUs - m_lastGameUs);
   m_lastGameUs = gameUs;
   if (!active)
   {
      m_history.clear();
      m_pressHandled = false;
      return;
   }
   UpdateTracking();
   if (m_history.empty() || m_timelineUs - m_history.back().timeUs >= RECORD_PERIOD_US)
      Record();

   if (!m_pressed)
      m_pressHandled = false;
   else if (!m_pressHandled)
   {
      m_pressHandled = true;
      StartRewind();
   }
}

void Rewind::StartRewind()
{
   if (m_history.size() < 2 || m_history.back().timeUs - m_history.front().timeUs < MIN_HISTORY_US || m_history.back().balls.empty())
   {
      if (m_player->m_liveUI)
         m_notificationId = m_player->m_liveUI->PushNotification(m_drained && (m_history.empty() || m_history.back().balls.empty())
            ? "Rewind: the ball has drained, it cannot come back"s : "Rewind: nothing to rewind since the ball was released"s, 2000, m_notificationId);
      return;
   }
   Record(); // The present, as the first moment shown
   m_rewinding = true;
   m_cursorUs = m_history.back().timeUs;
   m_heldUs = 0.;
   m_lastNotificationUs = 0;
   if (OwnsVolume())
      SetMuted(true);
   if (m_sound)
      m_sound->Start();
   if (m_logged < MAX_LOGGED)
   {
      m_logged++;
      PLOGI << "[Rewind] Rewinding, " << GetStatus();
   }
}

void Rewind::ShowAt(double timeUs)
{
   // The two snapshots around the moment, blended
   size_t k = m_history.size() - 1;
   while (k > 0 && m_history[k].timeUs > timeUs)
      k--;
   const Snapshot& a = m_history[k];
   const Snapshot& b = m_history[min(k + 1, m_history.size() - 1)];
   const float w = b.timeUs > a.timeUs ? static_cast<float>(clamp((timeUs - a.timeUs) / (b.timeUs - a.timeUs), 0., 1.)) : 0.f;
   for (size_t i = 0; i < a.balls.size(); i++)
   {
      const BallState& sa = a.balls[i];
      const BallState& sb = i < b.balls.size() && b.balls[i].ball == sa.ball ? b.balls[i] : sa;
      HitBall& hb = sa.ball->m_hitBall;
      hb.m_d.m_pos = Vertex3Ds(sa.pos[0] + (sb.pos[0] - sa.pos[0]) * w, sa.pos[1] + (sb.pos[1] - sa.pos[1]) * w, sa.pos[2] + (sb.pos[2] - sa.pos[2]) * w);
      hb.m_d.m_vel = Vertex3Ds(0.f, 0.f, 0.f); // Still while the game is frozen (rolling sounds of the script, physics)
      hb.m_angularmomentum.SetZero();
      const BallState& so = w < 0.5f ? sa : sb;
      for (int r = 0; r < 3; r++)
         for (int c = 0; c < 3; c++)
            hb.m_orientation.m_d[r][c] = so.orientation[r][c];
   }
   for (size_t i = 0; i < m_flippers.size() && i < a.flippers.size(); i++)
   {
      const float angle = a.flippers[i].angle + (b.flippers[i].angle - a.flippers[i].angle) * w;
      m_flippers[i]->m_flipperMover.m_angleCur = angle;
      m_flippers[i]->m_flipperMover.m_angleSpeed = 0.f;
      // Tables that draw their flippers from the Animate event (as VPW tables do) get it, the game time not moving
      if (auto renderable = m_flipperParts[i]->GetIRenderable(); renderable)
         renderable->UpdateAnimation(0.f);
   }
}

void Rewind::Resume()
{
   // The recorded moment at or just before the cursor, exactly as it was
   size_t k = m_history.size() - 1;
   while (k > 0 && m_history[k].timeUs > m_cursorUs)
      k--;
   const Snapshot& s = m_history[k];
   for (const BallState& b : s.balls)
   {
      HitBall& hb = b.ball->m_hitBall;
      hb.m_d.m_pos = Vertex3Ds(b.pos[0], b.pos[1], b.pos[2]);
      hb.m_d.m_vel = Vertex3Ds(b.vel[0], b.vel[1], b.vel[2]);
      hb.m_angularmomentum = Vertex3Ds(b.angularMomentum[0], b.angularMomentum[1], b.angularMomentum[2]);
      for (int r = 0; r < 3; r++)
         for (int c = 0; c < 3; c++)
            hb.m_orientation.m_d[r][c] = b.orientation[r][c];
#ifdef C_DYNAMIC
      hb.m_dynamic = C_DYNAMIC;
      hb.m_drsq = 0.f;
#endif
   }
   for (size_t i = 0; i < m_flippers.size() && i < s.flippers.size(); i++)
   {
      FlipperMoverObject& mover = m_flippers[i]->m_flipperMover;
      mover.m_angleCur = s.flippers[i].angle;
      mover.m_angleSpeed = s.flippers[i].speed;
      mover.m_angularMomentum = s.flippers[i].angularMomentum;
      if (auto renderable = m_flipperParts[i]->GetIRenderable(); renderable)
         renderable->UpdateAnimation(0.f);
   }
   const double back = m_history.back().timeUs - s.timeUs;
   m_history.erase(m_history.begin() + static_cast<ptrdiff_t>(k) + 1, m_history.end());
   m_timelineUs = s.timeUs;
   m_lastGameUs = m_player->m_physics->GetCurrentTime();
   m_rewinding = false;
   SetMuted(false);
   if (m_sound)
      m_sound->End(true);
   if (m_player->m_liveUI)
   {
      char text[64];
      snprintf(text, sizeof(text), "Rewound %.1f s", back / 1e6);
      m_notificationId = m_player->m_liveUI->PushNotification(text, 1200, m_notificationId);
   }
   if (m_logged < MAX_LOGGED)
   {
      m_logged++;
      PLOGI << "[Rewind] Resumed " << back / 1e6 << " s back";
   }
}

void Rewind::Abort(const char* reason)
{
   // The balls that are still there take their state of the present back (the last snapshot, taken when the rewind started)
   if (!m_history.empty())
   {
      const auto& balls = m_player->m_vball;
      for (const BallState& b : m_history.back().balls)
         if (std::find(balls.begin(), balls.end(), b.ball) != balls.end() && !b.ball->m_hitBall.m_d.m_lockedInKicker)
         {
            HitBall& hb = b.ball->m_hitBall;
            hb.m_d.m_pos = Vertex3Ds(b.pos[0], b.pos[1], b.pos[2]);
            hb.m_d.m_vel = Vertex3Ds(b.vel[0], b.vel[1], b.vel[2]);
            hb.m_angularmomentum = Vertex3Ds(b.angularMomentum[0], b.angularMomentum[1], b.angularMomentum[2]);
         }
      for (size_t i = 0; i < m_flippers.size() && i < m_history.back().flippers.size(); i++)
         m_flippers[i]->m_flipperMover.m_angleCur = m_history.back().flippers[i].angle;
   }
   m_rewinding = false;
   m_history.clear();
   m_lastGameUs = m_player->m_physics ? m_player->m_physics->GetCurrentTime() : 0;
   SetMuted(false);
   if (m_sound)
      m_sound->End(false);
   PLOGI << "[Rewind] Stopped: " << reason;
}

void Rewind::UpdateFrame(bool playing)
{
   if (m_sound && m_rewinding)
      m_sound->Pause(!playing);
   if (!playing)
      m_lastNowUs = 0; // No rewind for the time of a pause
}
