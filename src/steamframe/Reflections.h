// license:GPLv3+

#pragma once

// Steam Frame Edition: what the reflections leave out, their size and their meshes, switched live in the Reflections section of the Steam Frame screen
// of the VR menu (Settings Player/ExtraMirrors and Player/RoomReflection: Off by default in the build of the Steam Frame, On elsewhere;
// Player/ReflectionSize: Half in the build of the Steam Frame, Full elsewhere; Player/SimplifiedReflections: on; docs/Performance on the Steam
// Frame.md, sections 8.6, 8.8 and 8.18).
//
// A reflection draws the scene again every frame. What it costs depends mostly on the parts drawn, on the GPU and on the render thread, so leaving parts out
// saves a lot on the tables where these parts are heavy. Its size counts too where the GPU is the limit: half size per axis saves 0.45 ms per frame on
// Darkest Dungeon at 2160 x 2160, and halves its frames over the frame period, for a softer reflection (0.2 to 0.5 ms on Addams and Ghostbusters).
// - Extra mirrors: the planar reflections other than the playfield's, usually on the walls of a cabinet. Robot Invasion spends 11 ms per frame on three of them,
//   2001 spends 5 ms on two. Horizontal ones stay, as they are the reflection of another playfield (Game of Thrones).
// - Room reflection: the parts that reach beyond the cabinet in a reflection, which on tables with large VR rooms are most of what it draws: 2.7 to 3.3 ms on WildWest,
//   5 ms on Maverick. The culling of the reflection (RenderProbe::IsBoxReflected) cannot leave them out, as the box of a mesh as large as the room reaches the playfield.
//
// Automatic leaves a table as it is while it holds its full resolution. Once it did not for 10 of the last 60 seconds, the first minute of the table not
// counted, the extra mirrors go, then after 10 more such seconds the room, then the reflection quality goes down to Balls Only, for the rest of the table
// (each only when set to Automatic and when the table has it). Remembered for the next plays of the table (AutomaticChoices.h).
//
// Reflection quality (Settings Player/PFReflection, upstream's setting with one more option, Automatic, the default): Balls Only costs no more than no
// reflection at all, and saves 3 ms per frame on Avengers Infinity Quest at 2160 x 2160. It applies to every plane reflection, as the other values do.

#include "math/matrix.h"

class PinTable;
class RenderProbe;
class Settings;

namespace VPX::Reflections
{

// The values of the settings, in the order of their options
enum Mode { On = 0, Off = 1, Automatic = 2 };

void Load(const Settings& settings); // Table start: the settings, and the automatic mode decides again
void Remember(bool extraMirrorsOff, bool roomReflectionOff, bool qualityReduced); // After Load: what it decided in an earlier play
int GetExtraMirrorsMode();
void SetExtraMirrorsMode(int mode); // From the menu, applied at once. A change makes the automatic mode decide again, as for the two others
bool IsExtraMirrorsAutoOff(); // Automatic: left out, the table did not hold its full resolution
int GetRoomReflectionMode();
void SetRoomReflectionMode(int mode); // From the menu, applied at once
bool IsRoomReflectionAutoOff();

// Reflection quality: the values of RenderProbe::ReflectionMode, then Automatic, which Renderer::GetMaxReflectionMode turns into Dynamic or Balls Only
constexpr int kQualityAutomatic = 6;
void SetQuality(int quality); // From Renderer::SetPFReflectionMode
bool IsQualityReduced(); // Automatic: the table did not hold its full resolution, only the balls are reflected

// Size of the plane reflections (Settings Player/ReflectionSize, in the order of its options)
enum Size { Full = 0, Half = 1 };
int GetReflectionSize();
void SetReflectionSize(int size); // From the menu: the render targets of the probes are made again at their next render
float GetProbeScale(); // Of the plane reflection probes, per axis
unsigned int GetSizeRevision(); // Changes with the size, for the probes to make their render targets again

// Parts drawn in the plane reflections at their most simplified mesh (Settings Player/SimplifiedReflections, on by default; read by
// MeshSimplifier::SelectRange). Medieval Madness reflects BM_Parts (337 k triangles) alone: one level picked for the whole part from its
// closest point gives the full mesh as soon as the eyes are over the playfield, though the reflection is half size and blurred. Measured on the
// Frame at 2160 x 2160, 10 cm above the middle of the playfield: 0.95 ms per frame (316 k triangles drawn in the reflection instead of about 30 k),
// half of what the whole reflection costs there; 0.61 ms over the rules card, 0.17 ms from the lockbar
bool IsSimplified();
void SetSimplified(bool simplified); // From the menu, applied at once

// Tells if a probe is to be rendered at all: false for an extra mirror left out, whose parts then show no reflection
bool IsProbeShown(const RenderProbe& probe);
// Tells if a part with this box, while it is drawn in a reflection, is left out as a part of the room
bool IsPartLeftOut(const Vertex3Ds& boxMin, const Vertex3Ds& boxMax, const Matrix3D& model, const PinTable& table);

// Each frame played in VR: decides the automatic mode. True while a part of it is still undecided (the foveated anti-aliasing, which is seen more, waits for it)
bool OnPlayedFrame(bool belowFullResolution, float frameMs);

// One line each for the menu
string GetQualityStatus();
string GetExtraMirrorsStatus();
string GetRoomReflectionStatus();

}
