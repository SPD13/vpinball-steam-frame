// license:GPLv3+

#pragma once

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <vector>

class Player;
class PhysicsEngine;
class PinTable;
class Primitive;
class Material;
class HitObject;

// Steam Frame Edition: outlane deflectors (docs/steam-frame/Outlane Deflectors.md).
//
// An optional aid, saved for each table: a small red wedge caps the top of each outer drain lane (outlane), sloped toward the inlane, so
// that a ball heading into the outlane rolls or bounces into the inlane instead of draining. Switched live from the menu of the table
// or with its input action (X of the right controller by default), only while the cheats are on (Player.Cheats, a switch of the menu,
// off by default, for all tables): with the cheats off, the action does nothing and the wedges never appear.
//
// The outlanes are found from the collision geometry once the script has initialized the table (its options may switch the outlane
// posts): a grid of where a ball center can be at playfield level, the two bottom flippers and the shooter lane closed, then the lanes
// outside the flippers that lead down to the drain are followed upward to where they join the inlane. A recipe of
// assets/fixes/outlane-deflectors.json (or of the file of the same name in the preferences folder) places them by hand on the tables the
// detection gets wrong. The wedges are table parts (primitives) of the session, always there: off, they are hidden and not collidable.
class OutlaneDeflectors final
{
public:
   struct Wedge
   {
      bool left = true;
      float ax = 0.f, ay = 0.f; // Top edge, high end, on the outer wall (table coordinates)
      float bx = 0.f, by = 0.f; // Top edge, low end, over the top of the post between the outlane and the inlane
      float depth = 12.f; // Thickness below the top edge
   };

   // Detects the outlanes of the played table and adds their (hidden) wedges. Called once the script has started, play suspended.
   static std::unique_ptr<OutlaneDeflectors> Create(Player* player, PhysicsEngine* physics);
   ~OutlaneDeflectors();

   // Removes the wedges and their material from the table (end of the session, after the physics is deleted)
   void Remove();

   // Per frame, on the logic thread: applies the wanted state (a wedge only appears once no ball is in its way)
   void Update();

   // Switches them for this table and saves it as the table's setting, with a notification (menu and input action)
   void Toggle();
   void SetWanted(bool wanted);
   bool IsWanted() const { return m_wanted; }
   bool IsActive() const { return m_active; }
   size_t Count() const { return m_wedges.size(); }
   std::string GetStatus() const;

   // Cheats, for all tables, off by default (menu): only when on does the input action switch the wedges, and can they appear
   static bool AreCheatsOn();
   static void SetCheatsOn(bool on);

   // Whether they were active at some time since the given time (games played with them are marked as assisted in the scores)
   bool WasActiveSince(std::chrono::steady_clock::time_point time) const;

   // Detection alone, for the tests and the recipes: wedges of the table from its static colliders. reason: why none was found
   static std::vector<Wedge> Detect(PinTable* table, const std::vector<HitObject*>& colliders, std::string& reason, const std::string& debugImagePath);

private:
   explicit OutlaneDeflectors(Player* player);
   void AddPart(const Wedge& wedge);
   void Apply(bool active);
   bool IsBallInTheWay() const;

   Player* const m_player;
   std::vector<Wedge> m_wedges;
   std::vector<Primitive*> m_parts;
   Material* m_material = nullptr;
   std::string m_source; // "detected" or the id of the recipe
   std::string m_reason; // Why none was found
   std::atomic<bool> m_wanted { false };
   bool m_active = false;
   bool m_waitingNotified = false;
   std::chrono::steady_clock::time_point m_lastActive {};
   unsigned int m_notificationId = 0;
};
