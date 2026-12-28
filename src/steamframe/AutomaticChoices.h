// license:GPLv3+

#pragma once

// Steam Frame Edition: what the settings on Automatic decided for a table, remembered for its next plays. In VR, each of them waits for the first minute of
// the table, then for 10 seconds below its full resolution (Reflections.h, VRDevice::UpdateAutoFoveatedAntialiasing), one after the other: without this, a
// heavy table spent its first 70 seconds and more at a lower resolution at each play. Extra mirrors, room reflection, reflection quality and foveated
// anti-aliasing. A table that goes on below its full resolution still takes its next step, remembered too.
//
// Kept in the cache folder of the table (automatic-choices.json) with what it was decided with: the file of the table, the performance settings and the
// options of the table (a lighter VR room). When any of it changed, the table decides again; so does a setting put back to Automatic in the menu.
// The scale and the target of the dynamic resolution are not kept: they follow the view, within seconds.

class Player;

namespace VPX::AutomaticChoices
{

void OnTableStart(Player* player); // Once its script has run, so that its options are known
void Update(const Player* player); // Main thread, each frame: saves the choices as soon as they change

}
