// license:GPLv3+

#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

class Player;
class Ball;
class Flipper;
class HitFlipper;

// Steam Frame Edition: rewind, a cheat (docs/steam-frame/Cheats - Slow Motion and Aim Assist.md, section 7).
//
// The state of the balls on the playfield (position, speed, spin, orientation) and of the flippers is recorded every few milliseconds
// of game time, up to 10 seconds back. While the Rewind button is held, the game clock is frozen (the whole real time skipped, as in a
// pause: the physics, the script's timers and the ROM, fenced on game time by core.vbs, all stop) and the balls and flippers are shown
// going back along their recorded path, faster the longer the button is held. Let go, and they take the recorded state of that moment,
// speed included, and the game goes on from there: the later history is dropped.
//
// Only the balls and the flippers go back: the table keeps what happened meanwhile (points, lights, modes, dropped targets), since the
// ROM and the script cannot be restored. So the history only covers balls moving freely: a ball caught by a kicker (a lock, a scoop)
// or that reached the drain switch (IsDrained) leaves it, and it starts again when the table releases a ball (or creates one). A
// drained ball never comes back, even on tables whose trough does not catch it in a kicker; with
// slow motion on, the game slows down as a ball heads for the drain (SlowMotion), leaving time to press the button before it gets there.
//
// For all tables (Player.Rewind), off by default, only while the cheats are on (Player.Cheats); switched from the menu, held with the
// Rewind input action. Games played with it are marked as assisted in the scores. The table's sounds are muted while rewinding and a
// rewind sound plays instead.
class Rewind final
{
public:
   static std::unique_ptr<Rewind> Create(Player* player);
   ~Rewind();

   // On the logic thread, right before SlowMotion::Update and PhysicsEngine::UpdatePhysics(now), while the game is played: records the
   // balls, or while rewinding freezes the game clock and moves the balls back
   void Update(uint64_t nowUs);
   // Per frame (also while the game is paused): the rewind sound
   void UpdateFrame(bool playing);
   // End of the session: sound stopped, the volume of the table given back (when Rewind muted it)
   void Stop();

   // The Rewind input action: pressed, held, released
   void OnButton(bool pressed);

   // Player.Rewind, for all tables, read at each table start and written by the menu
   static bool IsOn();
   static void SetOn(bool on);

   bool IsActive() const; // On, with the cheats on: the game is then marked as assisted
   bool WasActiveSince(std::chrono::steady_clock::time_point time) const;
   bool IsRewinding() const { return m_rewinding; } // Game clock frozen, balls going back
   // The table has counted the ball as drained, so it never goes back: it entered a trigger or a kicker below the bottom flippers' tips
   // (the drain switch: its Hit event tells the script and the ROM), was caught by a kicker, or has rested past the tips for a second
   // (a table that reads its trough otherwise). A ball past the tips that has not reached the drain switch yet can still be rewound
   bool IsDrained(const Ball* ball) const;
   std::string GetStatus() const;

private:
   struct BallState
   {
      Ball* ball;
      float pos[3], vel[3], angularMomentum[3];
      float orientation[3][3];
   };
   struct FlipperState
   {
      float angle, speed, angularMomentum;
   };
   struct Snapshot
   {
      double timeUs; // On the rewind timeline (game time, without the time spent rewinding)
      std::vector<BallState> balls;
      std::vector<FlipperState> flippers;
   };

   explicit Rewind(Player* player);
   bool IsTracked(const Ball* ball) const; // Not held by a kicker, not drained: recorded
   void UpdateTracking(); // A ball no longer tracked leaves the history; a new one clears it
   bool HistoryBallsGone() const; // A ball of the history was destroyed or caught while rewinding (by the script)
   void Record();
   void StartRewind();
   void ShowAt(double timeUs);
   void Resume();
   void Abort(const char* reason);
   void SetMuted(bool muted);
   bool OwnsVolume() const; // Without slow motion on the table, the mute is done here (otherwise SlowMotion does it, see its Update)

   Player* const m_player;
   std::vector<Flipper*> m_flipperParts;
   std::vector<HitFlipper*> m_flippers;
   std::deque<Snapshot> m_history;
   std::vector<const Ball*> m_tracked; // Balls recorded at the last check
   bool m_drained = false; // A ball drained since the last one was released: a press says so
   float m_tipY = 1e30f; // Lower tip of the bottom flippers at rest (none found: only kickers end the history)
   std::vector<std::pair<float, float>> m_shooterLanes; // x ranges of the plungers
   std::vector<const void*> m_drainParts; // Triggers and kickers below the tips, as the IFireEvents* a ball's m_vpVolObjs holds
   std::vector<std::pair<const Ball*, double>> m_restingPastTips; // Balls still past the tips, since when (timeline)
   std::vector<const Ball*> m_restedPastTips; // Those resting there for a second: drained
   double m_timelineUs = 0.;
   uint64_t m_lastGameUs = 0; // Game time at the last Update
   uint64_t m_lastNowUs = 0;
   std::atomic<bool> m_pressed { false };
   bool m_pressHandled = false; // The current press already started a rewind or said there was nothing to rewind
   bool m_rewinding = false;
   double m_cursorUs = 0.; // Moment of the timeline shown while rewinding
   double m_heldUs = 0.; // Real time the button has been held while rewinding
   uint64_t m_lastNotificationUs = 0;
   bool m_muted = false;
   int m_logged = 0;
   std::unique_ptr<class RewindSound> m_sound;
   std::chrono::steady_clock::time_point m_lastActive {};
   unsigned int m_notificationId = 0;
};
