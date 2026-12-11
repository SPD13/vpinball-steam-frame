// license:GPLv3+

#include "core/stdafx.h"
#include "Rewind.h"

#include "core/player.h"
#include "core/VPApp.h"
#include "audio/AudioPlayer.h"
#include "parts/ball.h"
#include "parts/flipper.h"
#include "physics/hitball.h"
#include "physics/hitflipper.h"
#include "physics/PhysicsEngine.h"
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
   PLOGI << "[Rewind] " << rewind->m_flippers.size() << " flippers; " << (s_on ? "on" : "off");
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

bool Rewind::BallsChanged()
{
   const auto& balls = m_player->m_vball;
   bool changed = balls.size() != m_lastBalls.size();
   for (size_t i = 0; !changed && i < balls.size(); i++)
      changed = m_lastBalls[i].first != balls[i] || m_lastBalls[i].second != balls[i]->m_hitBall.m_d.m_lockedInKicker;
   if (changed)
   {
      m_lastBalls.clear();
      for (const Ball* ball : balls)
         m_lastBalls.emplace_back(ball, ball->m_hitBall.m_d.m_lockedInKicker);
   }
   return changed;
}

void Rewind::Record()
{
   Snapshot snapshot;
   snapshot.timeUs = m_timelineUs;
   for (Ball* ball : m_player->m_vball)
   {
      const HitBall& hb = ball->m_hitBall;
      if (hb.m_d.m_lockedInKicker)
         continue; // Never moved: the history starts again when it is released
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
      if (BallsChanged())
      {
         Abort("a ball was created, destroyed or caught by a kicker"); // By the script, while the game was frozen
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
   if (BallsChanged())
      m_history.clear(); // The table caught or released a ball: the balls cannot go back past this moment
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
   if (m_history.size() < 2 || m_history.back().timeUs - m_history.front().timeUs < MIN_HISTORY_US)
   {
      if (m_player->m_liveUI)
         m_notificationId = m_player->m_liveUI->PushNotification("Rewind: nothing to rewind since the ball was released"s, 2000, m_notificationId);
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
