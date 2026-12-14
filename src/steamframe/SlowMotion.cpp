// license:GPLv3+

#include "core/stdafx.h"
#include "SlowMotion.h"

#include "core/player.h"
#include "core/VPApp.h"
#include "audio/AudioPlayer.h"
#include "parts/ball.h"
#include "parts/flipper.h"
#include "parts/plunger.h"
#include "physics/PhysicsEngine.h"
#include "steamframe/OutlaneDeflectors.h"
#include "steamframe/Rewind.h"
#include "ui/live/LiveUI.h"

#include "miniaudio/miniaudio.h"

#include <cmath>
#include <filesystem>

namespace
{

constexpr float ZONE_MARGIN = 40.f; // Grown around the reach of the flippers, sideways and upward [VPU]
constexpr double LEAD_US = 350000.; // A ball expected to reach the zone within this game time slows the game
constexpr double RELEASE_US = 80000.; // Game time without a ball near the flippers before the game speeds back up (a ball bouncing on a rubber comes back within it)
constexpr float RAMP_IN_US = 120000.f; // Real time of the ramp from normal speed to the slow one
constexpr float RAMP_OUT_US = 250000.f; // and back
constexpr float LOOK_UP = 600.f; // Balls higher than this above the flippers are not considered [VPU]
constexpr float RESTING_SPEED = 0.5f; // A ball slower than this (50 VPU/s) for RESTING_US is resting, e.g. cradled [VPU/VPT]
constexpr double RESTING_US = 150000.;
constexpr int MAX_LOGGED_CHANGES = 200; // Changes of speed logged per table
constexpr float DRAIN_SPEED = 0.3f; // With the rewind on: a ball below the flipper pivots going down faster than this heads for the drain [VPU/VPT]

float Smoothstep(float t)
{
   t = clamp(t, 0.f, 1.f);
   return t * t * (3.f - 2.f * t);
}

std::atomic<bool> s_on { false };
std::atomic<float> s_slowSpeed { 0.5f };

}

// The slow-motion sound effect: a falling whoosh when the game slows down, a low drone with a slow heartbeat (looped) while slowed, a
// rising whoosh when it speeds back up (assets/sounds/slowmo-*.wav, made by steamframe/tools/slowmo-sounds.py). Played head-locked on the
// backglass output, outside the table's sounds (their volume does not touch it)
class SlowMotionSound final
{
public:
   SlowMotionSound(ma_engine* engine, float level)
      : m_level(level)
   {
      const char* const names[3] = { "slowmo-enter.wav", "slowmo-hold.wav", "slowmo-exit.wav" };
      ma_sound* const sounds[3] = { &m_enter, &m_hold, &m_exit };
      for (int i = 0; i < 3; i++)
      {
         const std::string path = PathToUTF8(g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Assets, std::filesystem::path("sounds") / names[i]));
         m_ok[i] = ma_sound_init_from_file(engine, path.c_str(), MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, nullptr, sounds[i]) == MA_SUCCESS;
         if (!m_ok[i])
            PLOGE << "[SlowMotion] Cannot load the sound " << path;
         else
            ma_sound_set_volume(sounds[i], m_level);
      }
      if (m_ok[1])
      {
         ma_sound_set_looping(&m_hold, MA_TRUE);
         ma_sound_set_fade_in_milliseconds(&m_hold, 0.f, 0.f, 0);
      }
   }

   ~SlowMotionSound()
   {
      ma_sound* const sounds[3] = { &m_enter, &m_hold, &m_exit };
      for (int i = 0; i < 3; i++)
         if (m_ok[i])
         {
            ma_sound_stop(sounds[i]);
            ma_sound_uninit(sounds[i]);
         }
   }

   void OnSlow(bool slow)
   {
      const auto now = std::chrono::steady_clock::now();
      m_slow = slow;
      if (slow)
      {
         // No whoosh when the game slows down again right after it sped up (a ball bouncing on the flippers): the drone only comes back
         if (m_ok[0] && (m_lastExit.time_since_epoch().count() == 0 || now - m_lastExit > std::chrono::milliseconds(400)))
         {
            ma_sound_stop(&m_enter);
            ma_sound_seek_to_pcm_frame(&m_enter, 0);
            ma_sound_set_fade_in_milliseconds(&m_enter, 1.f, 1.f, 0);
            ma_sound_start(&m_enter);
            m_enterStart = now;
         }
         StartHold();
      }
      else
      {
         if (m_ok[1])
            ma_sound_set_fade_in_milliseconds(&m_hold, -1.f, 0.f, 150);
         // A slow phase shorter than the falling whoosh: it fades, the rising one follows
         if (m_ok[0] && ma_sound_is_playing(&m_enter) && now - m_enterStart < std::chrono::milliseconds(300))
            ma_sound_set_fade_in_milliseconds(&m_enter, -1.f, 0.f, 80);
         if (m_ok[2])
         {
            ma_sound_stop(&m_exit);
            ma_sound_seek_to_pcm_frame(&m_exit, 0);
            ma_sound_start(&m_exit);
         }
         m_lastExit = now;
      }
   }

   // Per frame: the drone stops once faded out, and while the game is paused (menu)
   void Tick(bool playing)
   {
      if (!m_ok[1])
         return;
      if (!playing)
      {
         if (ma_sound_is_playing(&m_hold))
         {
            ma_sound_stop(&m_hold);
            m_holdPaused = m_slow;
         }
         return;
      }
      if (m_holdPaused)
      {
         m_holdPaused = false;
         if (m_slow)
            StartHold();
      }
      if (!m_slow && ma_sound_is_playing(&m_hold) && std::chrono::steady_clock::now() - m_lastExit > std::chrono::milliseconds(500))
         ma_sound_stop(&m_hold);
   }

private:
   void StartHold()
   {
      if (!m_ok[1])
         return;
      if (!ma_sound_is_playing(&m_hold))
      {
         ma_sound_set_fade_in_milliseconds(&m_hold, 0.f, 0.f, 0);
         ma_sound_start(&m_hold);
      }
      ma_sound_set_fade_in_milliseconds(&m_hold, -1.f, 1.f, 300);
   }

   const float m_level;
   ma_sound m_enter {}, m_hold {}, m_exit {};
   bool m_ok[3] { false, false, false };
   bool m_slow = false;
   bool m_holdPaused = false;
   std::chrono::steady_clock::time_point m_lastExit {}, m_enterStart {};
};

bool SlowMotion::IsOn() { return s_on; }

void SlowMotion::SetOn(bool on)
{
   s_on = on;
   Settings& settings = g_settingsService.GetAppSettings();
   settings.SetPlayer_SlowMotion(on, false);
   settings.Save();
   PLOGI << "[SlowMotion] " << (on ? "On" : "Off");
}

float SlowMotion::GetSlowSpeed() { return s_slowSpeed; }

void SlowMotion::SetSlowSpeed(float speed)
{
   s_slowSpeed = clamp(speed, 0.25f, 0.9f);
   Settings& settings = g_settingsService.GetAppSettings();
   settings.SetPlayer_SlowMotionSpeed(s_slowSpeed, false);
   settings.Save();
}

std::unique_ptr<SlowMotion> SlowMotion::Create(Player* player)
{
   if (player == nullptr || player->IsEditorMode() || player->m_isLobby)
      return nullptr;
   s_on = g_settingsService.GetAppSettings().GetPlayer_SlowMotion();
   s_slowSpeed = clamp(g_settingsService.GetAppSettings().GetPlayer_SlowMotionSpeed(), 0.25f, 0.9f);
   std::unique_ptr<SlowMotion> slowMotion(new SlowMotion(player));
   slowMotion->m_flippers = VPX::SteamFrame::FindBottomFlippers(player->m_ptable, slowMotion->m_reason);
   slowMotion->m_ballRadius = DEFAULT_BALL_SIZE;
   // Shooter lanes, left out of the drain watch (a weak plunge falls back down them)
   for (IEditable* editable : player->m_ptable->GetParts())
      if (editable->GetItemType() == eItemPlunger)
      {
         const Plunger* const plunger = static_cast<const Plunger*>(editable);
         const float margin = plunger->m_d.m_width + slowMotion->m_ballRadius;
         slowMotion->m_shooterLanes.emplace_back(plunger->m_d.m_v.x - margin, plunger->m_d.m_v.x + margin);
      }
   if (!slowMotion->IsAvailable())
   {
      PLOGI << "[SlowMotion] Not available on this table (" << slowMotion->m_reason << ')';
      return slowMotion;
   }
   if (player->m_audioPlayer)
   {
      ma_engine* engine = player->m_audioPlayer->GetEngine(VPX::SoundOutTypes::SNDOUT_BACKGLASS);
      if (engine == nullptr)
         engine = player->m_audioPlayer->GetEngine(VPX::SoundOutTypes::SNDOUT_TABLE);
      if (engine)
         slowMotion->m_sound = std::make_unique<SlowMotionSound>(engine, 0.7f);
   }
   PLOGI << "[SlowMotion] Bottom flippers '" << slowMotion->m_flippers.left->GetName() << "' and '" << slowMotion->m_flippers.right->GetName() << "'; "
         << (s_on ? "on" : "off") << ", speed " << s_slowSpeed;
   return slowMotion;
}

SlowMotion::SlowMotion(Player* player)
   : m_player(player)
{
}

SlowMotion::~SlowMotion() { Stop(); }

void SlowMotion::Stop()
{
   m_sound.reset();
   if (m_gain != 1.f)
   {
      m_gain = 1.f;
      m_player->UpdateVolume();
   }
   m_speed = 1.f;
   m_ramp = 0.f;
}

bool SlowMotion::IsActive() const { return s_on && OutlaneDeflectors::AreCheatsOn() && IsAvailable(); }

bool SlowMotion::WasActiveSince(std::chrono::steady_clock::time_point time) const
{
   return IsActive() || (m_lastActive.time_since_epoch().count() != 0 && m_lastActive >= time);
}

std::string SlowMotion::GetStatus() const
{
   if (!IsAvailable())
      return "not available on this table (" + m_reason + ')';
   return "the game slows down to " + std::to_string(static_cast<int>(lroundf(s_slowSpeed * 100.f))) + "% near the flippers";
}

void SlowMotion::Toggle()
{
   if (!OutlaneDeflectors::AreCheatsOn())
      return; // Only with the cheats on (menu)
   if (!IsAvailable())
   {
      if (m_player->m_liveUI)
         m_notificationId = m_player->m_liveUI->PushNotification("Slow motion: " + GetStatus(), 3000, m_notificationId);
      return;
   }
   SetOn(!s_on);
   if (m_player->m_liveUI)
      m_notificationId = m_player->m_liveUI->PushNotification(s_on ? "Slow motion near the flippers on (games are marked as assisted)"s : "Slow motion near the flippers off"s, 2500, m_notificationId);
}

bool SlowMotion::IsInZone(float x, float y) const
{
   if (!IsAvailable())
      return false;
   const float margin = m_ballRadius + ZONE_MARGIN;
   for (const Flipper* f : { m_flippers.left, m_flippers.right })
   {
      const Vertex2D& c = f->m_d.m_Center;
      const float L = f->m_d.m_FlipperRadius, rubber = max(f->m_d.m_BaseRadius, f->m_d.m_EndRadius);
      const float dx = x - c.x, dy = y - c.y;
      if (dx * dx + dy * dy > sqrf(L + rubber + margin))
         continue;
      // Angle of the point in the convention of the flippers (0 up the table, the tip at c + L (sin a, -cos a)), clamped to the swing
      const float lo = min(f->m_d.m_StartAngle, f->m_d.m_EndAngle), hi = max(f->m_d.m_StartAngle, f->m_d.m_EndAngle), mid = 0.5f * (lo + hi);
      float rel = RADTOANG(atan2f(dx, -dy)) - mid;
      while (rel > 180.f)
         rel -= 360.f;
      while (rel < -180.f)
         rel += 360.f;
      const VPX::SteamFrame::FlipperPoint tip = VPX::SteamFrame::GetFlipperTip(f, clamp(mid + rel, lo, hi));
      // Distance to the flipper's axis at that angle
      const float ax = tip.x - c.x, ay = tip.y - c.y;
      const float u = clamp((dx * ax + dy * ay) / (ax * ax + ay * ay), 0.f, 1.f);
      if (sqrf(dx - u * ax) + sqrf(dy - u * ay) <= sqrf(rubber + margin))
         return true;
   }
   // The gap between the tips at rest: a ball going down the middle can still be saved
   const VPX::SteamFrame::FlipperPoint tipL = VPX::SteamFrame::GetFlipperTip(m_flippers.left, m_flippers.left->m_d.m_StartAngle);
   const VPX::SteamFrame::FlipperPoint tipR = VPX::SteamFrame::GetFlipperTip(m_flippers.right, m_flippers.right->m_d.m_StartAngle);
   const float top = min(m_flippers.left->m_d.m_Center.y, m_flippers.right->m_d.m_Center.y) - ZONE_MARGIN;
   const float bottom = max(tipL.y, tipR.y) + m_ballRadius;
   return x >= min(tipL.x, tipR.x) - m_ballRadius && x <= max(tipL.x, tipR.x) + m_ballRadius && y >= top && y <= bottom;
}

bool SlowMotion::IsDraining(float x, float y, float vy) const
{
   if (vy < DRAIN_SPEED || y < min(m_flippers.left->m_d.m_Center.y, m_flippers.right->m_d.m_Center.y))
      return false;
   for (const auto& [x0, x1] : m_shooterLanes)
      if (x >= x0 && x <= x1)
         return false;
   return true;
}

bool SlowMotion::IsWanted()
{
   if (!IsActive() || m_player->m_physics == nullptr)
      return false;
   const Vertex3Ds& g = m_player->m_physics->GetGravity(); // [VPU/VPT^2]
   const float topY = min(m_flippers.left->m_d.m_Center.y, m_flippers.right->m_d.m_Center.y) - LOOK_UP;
   // With the rewind on, the game also slows down as a ball heads for the drain, leaving time to rewind before the table catches it
   const bool drainWatch = m_player->m_rewind && m_player->m_rewind->IsActive();
   bool wanted = false;
   size_t index = 0;
   for (const Ball* ball : m_player->m_vball)
   {
      const size_t i = index++;
      const BallS& d = ball->m_hitBall.m_d;
      if (d.m_lockedInKicker || d.m_pos.y < topY || d.m_pos.z > 2.5f * d.m_radius)
      {
         if (i < std::size(m_restingSinceGameUs))
            m_restingSinceGameUs[i] = 0.;
         continue; // Held, too far up, or above the playfield (on a ramp)
      }
      // (until the table counts it as drained: it can no longer be rewound)
      bool inZone = IsInZone(d.m_pos.x, d.m_pos.y) || (drainWatch && IsDraining(d.m_pos.x, d.m_pos.y, d.m_vel.y) && !m_player->m_rewind->IsDrained(ball));
      // Where its speed and the gravity take it within the lead time, walls ignored (one deflected toward the flippers is caught by the
      // next frames)
      for (float t = 1.f; !inZone && t <= static_cast<float>(LEAD_US / DEFAULT_STEPTIME); t += 1.f) // VPT steps (10 ms)
         inZone = IsInZone(d.m_pos.x + d.m_vel.x * t + 0.5f * g.x * t * t, d.m_pos.y + d.m_vel.y * t + 0.5f * g.y * t * t);
      // Resting (cradled on a raised flipper, or stopped against something): it does not slow the game
      bool resting = false;
      if (i < std::size(m_restingSinceGameUs))
      {
         if (inZone && d.m_vel.x * d.m_vel.x + d.m_vel.y * d.m_vel.y < RESTING_SPEED * RESTING_SPEED)
         {
            if (m_restingSinceGameUs[i] == 0.)
               m_restingSinceGameUs[i] = max(m_gameUs, 1.);
            resting = m_gameUs - m_restingSinceGameUs[i] >= RESTING_US;
         }
         else
            m_restingSinceGameUs[i] = 0.;
      }
      if (inZone && !resting)
         wanted = true;
   }
   return wanted;
}

void SlowMotion::ApplyVolume(float gain)
{
   if (gain >= 0.999f)
      gain = 1.f;
   if (gain == m_gain || (fabsf(gain - m_gain) < 0.02f && gain != 0.f && gain != 1.f))
      return;
   m_gain = gain;
   if (gain == 1.f)
      m_player->UpdateVolume();
   else if (m_player->m_audioPlayer)
      m_player->m_audioPlayer->SetMainVolume(m_player->m_backglassVolume * gain, m_player->m_playfieldVolume * gain, m_player->m_hapticVolume * gain);
}

void SlowMotion::Update(uint64_t nowUs)
{
   PhysicsEngine* const physics = m_player->m_physics;
   const uint64_t dtUs = (m_lastNowUs == 0 || nowUs < m_lastNowUs) ? 0 : min(nowUs - m_lastNowUs, static_cast<uint64_t>(100000));
   m_lastNowUs = nowUs;
   if (!IsAvailable() || physics == nullptr || !physics->IsStarted())
      return;
   const auto now = std::chrono::steady_clock::now();
   if (IsActive())
      m_lastActive = now;
   if (m_player->m_rewind && m_player->m_rewind->IsRewinding())
   {
      ApplyVolume(0.f); // The game clock is frozen by the rewind, which plays its own sound
      return;
   }

   if (IsWanted())
      m_lastWantedGameUs = m_gameUs;
   const bool slow = IsActive() && m_gameUs - m_lastWantedGameUs <= RELEASE_US;
   if (slow != m_slowing)
   {
      m_slowing = slow;
      if (m_sound)
         m_sound->OnSlow(slow);
      if (m_changesLogged < MAX_LOGGED_CHANGES)
      {
         m_changesLogged++;
         PLOGI << "[SlowMotion] " << (slow ? "Slow" : "Normal") << " at " << static_cast<int>(m_gameUs / 1000.) << " ms of game"
               << (m_changesLogged == MAX_LOGGED_CHANGES ? " (no more changes logged for this table)" : "");
      }
   }

   // Ramp (smoothstep), then the part of the real time since the last frame that the game does not live
   m_ramp = clamp(m_ramp + static_cast<float>(dtUs) / (slow ? RAMP_IN_US : -RAMP_OUT_US), 0.f, 1.f);
   m_speed = 1.f - (1.f - s_slowSpeed) * Smoothstep(m_ramp);
   const double skip = static_cast<double>(dtUs) * (1. - m_speed) + m_skipCarryUs;
   uint64_t skipUs = static_cast<uint64_t>(skip);
   m_skipCarryUs = skip - static_cast<double>(skipUs);
   // Never ahead of the real clock (the physics would then wait for it, a pause)
   const uint64_t gameNow = physics->GetCurrentTime();
   if (gameNow + skipUs > nowUs)
      skipUs = nowUs > gameNow ? nowUs - gameNow : 0;
   if (skipUs > 0)
      physics->SkipTime(skipUs);
   m_gameUs += static_cast<double>(dtUs) * m_speed;

   // The table's sounds fade out as the game slows down, and back
   ApplyVolume(Smoothstep(1.f - Smoothstep(m_ramp)));
}

void SlowMotion::UpdateFrame(bool playing)
{
   playing = playing && !(m_player->m_rewind && m_player->m_rewind->IsRewinding()); // The drone pauses while rewinding
   if (m_sound)
      m_sound->Tick(playing);
   if (!playing)
      m_lastNowUs = 0; // No skip for the time of a pause
}
