// license:GPLv3+

#pragma once

#include <string>

class Flipper;
class PinTable;

namespace VPX::SteamFrame
{

// Steam Frame Edition: the two bottom flippers of a table, the lowest mirrored pair in the lower half of the table, one on each side of
// the center pointing toward it at rest, at about the same height (tables may hide other flippers, e.g. under the apron). Used by the
// outlane deflectors, slow motion and the aim assist (docs/steam-frame/Cheats - Slow Motion and Aim Assist.md).
struct BottomFlippers
{
   Flipper* left = nullptr;
   Flipper* right = nullptr;
   bool Found() const { return left != nullptr && right != nullptr; }
};

// Finds them; reason: why none was found
BottomFlippers FindBottomFlippers(const PinTable* table, std::string& reason);

// The end of the flipper's rubber at the given angle (degrees, the flipper's convention: 0 points up the table)
struct FlipperPoint
{
   float x, y;
};
FlipperPoint GetFlipperTip(const Flipper* flipper, float angleDeg);

}
