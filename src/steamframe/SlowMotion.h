// license:GPLv3+

#pragma once

#include "BottomFlippers.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Player;
class Ball;
class Flipper;

// Steam Frame Edition: slow motion near the flippers, a cheat (docs/steam-frame/Cheats - Slow Motion and Aim Assist.md).
//
// The whole game slows down (to Player.SlowMotionSpeed, half by default) while a ball comes down to the two bottom flippers, and goes
// back to normal speed once it has left them. Only the game clock changes: at each frame, part of the real time since the last one is
// skipped (PhysicsEngine::SkipTime, as after a pause) before the physics catches up with the real clock, so the physics runs the same
// 1 ms steps, only fewer per real second. The script's timers run on game time, and the ROM too (core.vbs fences PinMAME on game time).
//
// A ball slows the game when it is in the zone the flippers can reach (or the gap between their tips), or is expected to reach it within
// a lead time, from its speed and the gravity; a ball held still on a raised flipper (cradled) does not. The speed ramps in and out. The
// table's sounds are muted while slowed (Player::UpdateVolume gives them back) and a slow-motion sound effect plays instead.
//
// For all tables (Player.SlowMotion), off by default, and only while the cheats are on (Player.Cheats); switched from the menu or with
// the Toggle Slow Motion input action. Games played with it are marked as assisted in the scores.
class SlowMotion final
{
public:
   // Finds the bottom flippers of the played table (none: slow motion is not available on it)
   static std::unique_ptr<SlowMotion> Create(Player* player);
   ~SlowMotion();

   // On the logic thread, right before PhysicsEngine::UpdatePhysics(now), while the game is played: skips the game time of the slow motion
   void Update(uint64_t nowUs);
   // Per frame (also while the game is paused): the sound effect, and the speed back to normal when it is not played
   void UpdateFrame(bool playing);
   // End of the session: sound effect stopped, the volume of the table given back
   void Stop();

   // Player.SlowMotion and Player.SlowMotionSpeed, for all tables, read at each table start and written by the menu
   static bool IsOn();
   static void SetOn(bool on);
   static float GetSlowSpeed();
   static void SetSlowSpeed(float speed);

   // Switches it with a notification (input action); nothing while the cheats are off
   void Toggle();

   bool IsAvailable() const { return m_flippers.Found(); }
   std::string GetStatus() const;
   bool IsActive() const; // On, with the cheats on, on a table where it is available: the game is then marked as assisted
   bool WasActiveSince(std::chrono::steady_clock::time_point time) const;
   float GetSpeed() const { return m_speed; } // Current speed of the game, 1 = normal

   // Whether a ball is in the reach of the bottom flippers or the gap between them (ball center, table coordinates)
   bool IsInZone(float x, float y) const;

private:
   explicit SlowMotion(Player* player);
   bool IsWanted(); // A ball near the flippers, not resting (cradled), with slow motion active
   bool IsDraining(float x, float y, float vy) const; // Below the flipper pivots, going down, outside the shooter lanes
   void ApplyVolume(float gain);

   Player* const m_player;
   VPX::SteamFrame::BottomFlippers m_flippers;
   std::string m_reason;
   float m_ballRadius = 25.f;
   std::vector<std::pair<float, float>> m_shooterLanes; // x ranges of the plungers
   float m_maxReach = 0.f; // Upper bound of the zone, for the balls considered

   uint64_t m_lastNowUs = 0;
   double m_skipCarryUs = 0.;
   double m_gameUs = 0.; // Game time since the start, as advanced by Update
   double m_lastWantedGameUs = -1e12;
   float m_ramp = 0.f; // 0 = normal speed, 1 = fully slowed, eased with a smoothstep
   float m_speed = 1.f;
   bool m_slowing = false; // Ramping in (or slowed), as opposed to ramping out (or normal)
   float m_gain = 1.f; // Gain applied to the table's sounds
   double m_restingSinceGameUs[8] {}; // Per ball (first 8): game time since which it has been still near the flippers (0: not)
   int m_changesLogged = 0;

   std::unique_ptr<class SlowMotionSound> m_sound;
   std::chrono::steady_clock::time_point m_lastActive {};
   unsigned int m_notificationId = 0;
};
