// license:GPLv3+

#include "core/stdafx.h"
#include "VRSettingsItems.h"

#include "core/player.h"
#include "renderer/VRDevice.h"
#include "ui/live/LiveUI.h"
#include "ui/live/ingameui/InGameUIPage.h"

namespace VPX::InGameUI
{

void AddSteamFrameVRItems(InGameUIPage& page)
{
#ifdef ENABLE_XR
   Player* const player = page.m_player;
   static unsigned int s_notifId = 0; // The notification of the render resolution, replaced by the next change

   page.AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_ShowControllers, //
      [player]() { return player->m_vrDevice->IsShowControllers(); }, //
      [player](bool v) { player->m_vrDevice->SetShowControllers(v); }));

   // Foveated rendering, applied live through the runtime; the status line says what the runtime actually does with it
   page.AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_Foveation, //
      [player]() { return player->m_vrDevice->GetFoveationMode(); }, //
      [player](int, int v) { player->m_vrDevice->SetFoveationMode(v); }));
   page.AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_FoveationEyeTracked, //
      [player]() { return player->m_vrDevice->IsFoveationEyeTracked(); }, //
      [player](bool v) { player->m_vrDevice->SetFoveationEyeTracked(v); }));
   page.AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_FoveateTonemapping, //
      [player]() { return player->m_vrDevice->IsFoveateTonemapping(); }, //
      [player](bool v) { player->m_vrDevice->SetFoveateTonemapping(v); }));
   page.AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_FoveateAntialiasing, //
      [player]() { return player->m_vrDevice->GetFoveateAntialiasingMode(); }, //
      [player](int, int v) { player->m_vrDevice->SetFoveateAntialiasingMode(v); }));
   page.AddItem(std::make_unique<InGameUIItem>("Foveation status"s, "What the runtime does with the foveated rendering setting"s,
      [player](int, const InGameUIItem*)
      {
         ImGui::AlignTextToFramePadding();
         ImGui::TextUnformatted(("Foveation status: " + player->m_vrDevice->GetFoveationStatus()).c_str());
      }));
   page.AddItem(std::make_unique<InGameUIItem>("Foveated anti-aliasing status"s, "Whether the anti-aliasing pass is foveated, and why in automatic mode"s,
      [player](int, const InGameUIItem*)
      {
         ImGui::AlignTextToFramePadding();
         ImGui::TextUnformatted(("Anti-aliasing: " + player->m_vrDevice->GetFoveatedAntialiasingStatus()).c_str());
      }));

   // Rendering resolution (PlayerVR/RenderResolution): the headset's panels, or the size it recommends. The swapchains are created with the
   // session, so a change is used by the next table played; the status line shows the current size, the recommended and panel sizes, and the next size
   page.AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_RenderResolution, //
      [player]() { return player->m_vrDevice->GetRenderResolution(); }, // Live
      [player](int, int v)
      {
         player->m_vrDevice->SetRenderResolution(v);
         s_notifId = player->m_liveUI->PushNotification("Save the settings: the render resolution is used by the next table played"s, 3000, s_notifId);
      }));
   page.AddItem(std::make_unique<InGameUIItem>("Render resolution status"s, "Rendering size of the current table, the headset's recommended and panel sizes, and the next table's size when the setting changed"s,
      [player](int, const InGameUIItem*)
      {
         ImGui::AlignTextToFramePadding();
         ImGui::TextUnformatted(("Render resolution: " + player->m_vrDevice->GetResolutionStatus()).c_str());
      }));

   // Dynamic resolution, applied live; the status line shows the current size and the GPU time it follows
   page.AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DynamicResolution, //
      [player]() { return player->m_vrDevice->IsDynamicResolution(); }, //
      [player](bool v) { player->m_vrDevice->SetDynamicResolution(v); }));
   page.AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DynamicResolutionTarget, 100.f, "%4.0f %%"s, //
      [player]() { return player->m_vrDevice->GetDynamicResolutionTarget(); }, //
      [player](float, float v) { player->m_vrDevice->SetDynamicResolutionTarget(v); }));
   page.AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DynamicResolutionSensitivity, //
      [player]() { return player->m_vrDevice->GetDynamicResolutionSensitivity(); }, //
      [player](int, int v) { player->m_vrDevice->SetDynamicResolutionSensitivity(v); }));
   page.AddItem(std::make_unique<InGameUIItem>("Dynamic resolution sensitivity help"s, ""s,
      [](int, const InGameUIItem*)
      {
         ImGui::AlignTextToFramePadding();
         ImGui::TextDisabled("Low = more sensitive = will switch more often");
      }));
   page.AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DynamicResolutionLateFrames, //
      [player]() { return player->m_vrDevice->GetDynamicResolutionLateFrames(); }, //
      [player](bool v) { player->m_vrDevice->SetDynamicResolutionLateFrames(v); }));
   page.AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DynamicResolutionMinScale, 100.f, "%4.0f %%"s, //
      [player]() { return player->m_vrDevice->GetDynamicResolutionMinScale(); }, //
      [player](float, float v) { player->m_vrDevice->SetDynamicResolutionMinScale(v); }));
   page.AddItem(std::make_unique<InGameUIItem>("Dynamic resolution status"s, "Current rendering size, and the GPU time per frame against the frame budget"s,
      [player](int, const InGameUIItem*)
      {
         ImGui::AlignTextToFramePadding();
         ImGui::TextUnformatted(("Dynamic resolution: " + player->m_vrDevice->GetDynamicResolutionStatus()).c_str());
      }));
#endif
}

}
