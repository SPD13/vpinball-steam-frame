// license:GPLv3+

#pragma once

#include "BottomFlippers.h"

#include <atomic>
#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class Player;
class Ball;
class Flipper;
class Primitive;
class Material;
class HitObject;

// Steam Frame Edition: aim assist, a cheat (docs/steam-frame/Cheats - Slow Motion and Aim Assist.md).
//
// While a ball rolls on a lowered bottom flipper, a cyan line on the playfield shows where it would go if that flipper were fired now, up
// to the first thing it would hit (a ring there). The shot comes from a dry run of the physics: a copy of the flipper (HitFlipper with
// m_dryRun) and of the ball are simulated in 1 ms steps with the solenoid on until the ball leaves the flipper, then the ball's path is
// traced against the table's colliders (their HitTest) up to the first hit. Nothing of the game is touched.
//
// Tables change the shot in their script (flipper corrections of nFozzy/VPW physics), which the dry run does not see: each real flip of
// a ball shown on the line is measured (where the ball was on the flipper, the predicted direction, the direction it took), and the
// average error, per flipper and per position along it, turns the next lines; kept per table in aim-assist.json (preferences folder).
// A faint cone around the line shows the expected error, narrowing as the flips add up.
//
// The flip is delayed by a reaction time (Player.AimAssistDelay, 100 ms of real time by default, game time scaled by slow motion): the
// dry run first lets the ball roll on the lowered flipper for that time, then fires it. The calibration measures flips without delay.
//
// For all tables (Player.AimAssist), off by default, only while the cheats are on (Player.Cheats); switched from the menu or with the
// Toggle Aim Assist input action. Games played with it are marked as assisted in the scores.
class AimAssist final
{
public:
   static std::unique_ptr<AimAssist> Create(Player* player);
   ~AimAssist();

   // End of the session: calibration saved, parts and materials out of the table
   void Remove();

   // Per frame, before the frame is rendered: lines of the balls on the flippers, measure of the real flips
   void Update();

   static bool IsOn();
   static void SetOn(bool on);
   static float GetDelay(); // Reaction time the line accounts for [ms of real time]
   static void SetDelay(float ms);
   void Toggle(); // With a notification (input action); nothing while the cheats are off

   bool IsAvailable() const { return m_flippers.Found(); }
   std::string GetStatus() const;
   bool IsActive() const; // On, with the cheats on, on a table where it is available: the game is then marked as assisted
   bool WasActiveSince(std::chrono::steady_clock::time_point time) const;

private:
   static constexpr int BINS = 20; // Positions along the flipper, for the calibration
   static constexpr int PATH_POINTS = 48;
   static constexpr int RING_SEGMENTS = 24;

   struct Bin
   {
      int n = 0;
      double sum = 0., sumSq = 0.; // Errors in degrees (real - predicted)
   };
   struct Prediction
   {
      bool valid = false;
      const Ball* ball = nullptr;
      int bin = 0;
      float rawAngle = 0.f; // Direction of the ball leaving the flipper, from the dry run of the delayed flip [rad]
      bool measurable = false; // A flip now has a dry run, for the calibration (measureBin, measureRawAngle)
      int measureBin = 0;
      float measureRawAngle = 0.f; // Direction of a flip now, from the dry run [rad]
      float correction = 0.f; // Applied from the calibration [rad]
      float coneHalfAngle = 0.f; // [rad]
      std::vector<Vertex3Ds> path; // From where the ball leaves the flipper to its first hit (ball centers)
      bool hit = false;
   };
   struct Measure
   {
      const Ball* ball = nullptr; // nullptr: none pending
      int bin = 0;
      float rawAngle = 0.f;
      uint32_t startMs = 0; // Game time of the flip
   };
   struct Side
   {
      Flipper* flipper = nullptr;
      bool left = true;
      Primitive* line = nullptr;
      Primitive* cone = nullptr;
      bool shown = false;
      bool solenoid = false; // At the last frame
      Prediction prediction;
      Measure measure;
      std::array<Bin, BINS> bins {};
   };
   explicit AimAssist(Player* player);
   Primitive* AddPart(const std::string& name, Material* material, int vertexCount, std::vector<unsigned int>&& indices);
   bool Predict(Side& side, const Ball* ball, Prediction& out);
   bool DryFlip(const Side& side, const Ball* ball, int leadSteps, Vertex3Ds& releasePos, Vertex3Ds& releaseVel, int& bin) const;
   bool Trace(const Vertex3Ds& pos, const Vertex3Ds& vel, float radius, Prediction& out);
   void BuildColliderGrid();
   void Show(Side& side, const Prediction& prediction);
   void Hide(Side& side);
   void MeasureFlips(Side& side);
   void LoadCalibration();
   void SaveCalibration() const;

   Player* const m_player;
   VPX::SteamFrame::BottomFlippers m_flippers;
   std::string m_reason;
   Side m_sides[2];
   Material* m_lineMaterial = nullptr;
   Material* m_coneMaterial = nullptr;
   std::string m_tableKey; // Calibration key: the table's file name
   bool m_calibrationChanged = false;

   // Colliders the ball can hit at playfield level, by cells of the table (broad phase of the trace), built at first use
   bool m_gridBuilt = false;
   float m_gridX0 = 0.f, m_gridY0 = 0.f;
   int m_gridW = 0, m_gridH = 0;
   std::vector<std::vector<uint32_t>> m_grid; // Indices in m_colliders
   std::vector<uint32_t> m_stamp; // Per collider (index in m_colliders): last query that tested it
   std::vector<HitObject*> m_colliders;
   uint32_t m_query = 0;

   std::chrono::steady_clock::time_point m_lastActive {};
   unsigned int m_notificationId = 0;
};
