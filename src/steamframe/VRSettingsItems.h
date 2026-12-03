// license:GPLv3+

#pragma once

// Steam Frame Edition: the fork's items of upstream's VR settings page (VRSettingsPage), in the fork's files so that upstream's page only
// differs by a call: controllers shown, foveated rendering, render resolution and dynamic resolution, with their status lines.

namespace VPX::InGameUI
{

class InGameUIPage;

// Adds the items after upstream's refresh rate item (VR builds, ENABLE_XR, with a VR device)
void AddSteamFrameVRItems(InGameUIPage& page);

}
