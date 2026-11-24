// license:GPLv3+

#include "core/stdafx.h"
#include "VRSettingsPage.h"

#include "audio/AudioPlayer.h"
#include "renderer/VRDevice.h"
#include "parts/flasher.h"
#include "parts/Sound.h"
#include "ui/live/LiveUI.h"
#include "utils/color.h"


namespace VPX::InGameUI
{

VRSettingsPage::VRSettingsPage()
   : InGameUIPage("Virtual Reality Settings"s, ""s, SaveMode::Both)
{
}

void VRSettingsPage::BuildPage()
{
   // Positioning and physical setup are defined for the user's rig, so these items are always saved to the application settings (never as table overrides)
   const auto addGlobalOnlyItem = [this](std::unique_ptr<InGameUIItem> item) { AddItem(std::move(item)).m_globalOnly = true; };
   // Table offsets compensate table specific geometry, so they are only saved as table overrides (and excluded from defaults reset)
   const auto addTableOnlyItem = [this](std::unique_ptr<InGameUIItem> item)
   {
      InGameUIItem& added = AddItem(std::move(item));
      added.m_tableOnly = true;
      added.m_excludeFromDefault = true;
   };

   AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Header, "Augmented Reality"s));

   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_UsePassthroughColor, //
      [this]() { return m_player->m_renderer->m_vrApplyColorKey; }, //
      [this](bool v) { m_player->m_renderer->m_vrApplyColorKey = v; }));

   AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Header, "Table Geometry (adjust table-specific dimensions)"s));

   addTableOnlyItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_TableOffsetY, 1.f, "%4.1f cm"s, //
      [this]() { return m_player->m_vrDevice->GetTableOffset().y; }, //
      [this](float, float v)
      {
         Vertex3Ds offset = m_player->m_vrDevice->GetTableOffset();
         offset.y = v;
         m_player->m_vrDevice->SetTableOffset(offset);
      }));

   addTableOnlyItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_TableOffsetZ, 1.f, "%4.1f cm"s, //
      [this]() { return m_player->m_vrDevice->GetTableOffset().z; }, //
      [this](float, float v)
      {
         Vertex3Ds offset = m_player->m_vrDevice->GetTableOffset();
         offset.z = v;
         m_player->m_vrDevice->SetTableOffset(offset);
      }));

   AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Header, "Room Positioning (adjust headset imprecision)"s));

   addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_RoomYaw, 1.f, "%4.1f deg"s, //
      [this]() { return m_player->m_vrDevice->GetRoomYaw(); }, //
      [this](float, float v) { m_player->m_vrDevice->SetRoomYaw(v); }));

   addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_RoomOffsetX, 1.f, "%4.1f cm"s, //
      [this]() { return m_player->m_vrDevice->GetRoomOffset().x; }, //
      [this](float, float v)
      {
         Vertex3Ds offset = m_player->m_vrDevice->GetRoomOffset();
         offset.x = v;
         m_player->m_vrDevice->SetRoomOffset(offset);
      }));

   addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_RoomOffsetY, 1.f, "%4.1f cm"s, //
      [this]() { return m_player->m_vrDevice->GetRoomOffset().y; }, //
      [this](float, float v)
      {
         Vertex3Ds offset = m_player->m_vrDevice->GetRoomOffset();
         offset.y = v;
         m_player->m_vrDevice->SetRoomOffset(offset);
      }));

   addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_RoomOffsetZ, 1.f, "%4.1f cm"s, //
      [this]() { return m_player->m_vrDevice->GetRoomOffset().z; }, //
      [this](float, float v)
      {
         Vertex3Ds offset = m_player->m_vrDevice->GetRoomOffset();
         offset.z = v;
         m_player->m_vrDevice->SetRoomOffset(offset);
      }));

   AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Header, "Cabinet Layout (fit real world cabinet)"s));

   addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_OverrideLockbarWidth, //
      [this]() { return m_player->m_vrDevice->IsOverridingLockbarWidth(); }, //
      [this](bool v)
      {
         m_player->m_vrDevice->SetOverrideLockbarWidth(v);
         RequestRebuild();
      }));

   if (m_player->m_vrDevice->IsOverridingLockbarWidth())
   {
      // While controller view centering measures the width every frame, the item shows it but does not edit it (the Cabinet Width Offset adjusts it)
      if (m_player->m_vrDevice->IsMeasuringLockbarWidth())
         AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Info, "Lockbar width is measured from the controllers while view centering is active"s));
      addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
         Settings::m_propPlayer_LockbarWidth, 1.f, "%4.1f cm"s, //
         [this]() { return m_player->m_vrDevice->GetCustomLockbarWidth(); }, //
         [this](float, float v)
         {
            if (!m_player->m_vrDevice->IsMeasuringLockbarWidth())
               m_player->m_vrDevice->SetCustomLockbarWidth(v);
         }));
   }

   addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_OverrideLockbarHeight, //
      [this]() { return m_player->m_vrDevice->IsOverridingLockbarHeight(); }, //
      [this](bool v)
      {
         m_player->m_vrDevice->SetOverrideLockbarHeight(v);
         RequestRebuild();
      }));

   if (m_player->m_vrDevice->IsOverridingLockbarHeight())
      addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
         Settings::m_propPlayer_LockbarHeight, 1.f, "%4.1f cm"s, //
         [this]() { return m_player->m_vrDevice->GetCustomLockbarHeight(); }, //
         [this](float, float v) { m_player->m_vrDevice->SetCustomLockbarHeight(v); }));

   auto& playerXItem = AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayer_ScreenPlayerX, 1.f, "%4.1f cm"s, //
      [this]() { return g_settingsService.GetActiveSettings().GetPlayer_ScreenPlayerX(); }, //
      [this](float, float v)
      {
         m_notifId = m_player->m_liveUI->PushNotification("This change is directly persisted and is used when centering view"s, 5000, m_notifId);
         g_settingsService.GetActiveSettings().SetPlayer_ScreenPlayerX(v, false);
      }));
   playerXItem.m_excludeFromDefault = true;
   playerXItem.m_globalOnly = true;

   auto& playerYItem = AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayer_ScreenPlayerY, 1.f, "%4.1f cm"s, //
      [this]() { return g_settingsService.GetActiveSettings().GetPlayer_ScreenPlayerY(); }, //
      [this](float, float v)
      {
         m_notifId = m_player->m_liveUI->PushNotification("This change is directly persisted and is used when centering view"s, 5000, m_notifId);
         g_settingsService.GetActiveSettings().SetPlayer_ScreenPlayerY(v, false);
      }));
   playerYItem.m_excludeFromDefault = true;
   playerYItem.m_globalOnly = true;

   AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Header, "Seated Play"s));

   addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_SeatedTilt, 1.f, "%4.1f deg"s, //
      [this]() { return m_player->m_vrDevice->GetSeatedTilt(); }, //
      [this](float, float v) { m_player->m_vrDevice->SetSeatedTilt(v); }));

   AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Header, "Spatial Audio"s));

   // Recreate the audio player on spatial mode change, preserving the live listener setup
   const auto recreateAudioPlayer = [this](const bool spatialBackglass, const bool spatialPlayfield)
   {
      m_player->m_audioPlayer = std::make_unique<VPX::AudioPlayer>(m_player->m_audioPlayer->GetBackglassDeviceName(), //
         m_player->m_audioPlayer->GetPlayfieldDeviceName(), //
         m_player->m_audioPlayer->GetSoundMode3D(), //
         m_player->m_audioPlayer->GetBackglassMode(), //
         m_player->m_audioPlayer->GetHapticDeviceName(), //
         m_player->m_audioPlayer->GetHapticMode());
      m_player->m_audioPlayer->SetTableDimensions(m_player->m_ptable->m_right - m_player->m_ptable->m_left, m_player->m_ptable->m_bottom - m_player->m_ptable->m_top);
      if (m_player->IsVR())
         m_player->m_audioPlayer->SetSpatialMode(spatialBackglass, spatialPlayfield);
      m_player->m_audioPlayer->SetMirrored(m_player->m_tblMirrorEnabled);
      m_player->UpdateVolume();
   };

   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_SpatialAudioBackglass, //
      [this]() { return m_player->m_audioPlayer->IsSpatialAudioEnabled(SoundOutTypes::SNDOUT_BACKGLASS); }, //
      [this, recreateAudioPlayer](bool v) { recreateAudioPlayer(v, m_player->m_audioPlayer->IsSpatialAudioEnabled(SoundOutTypes::SNDOUT_TABLE)); }));

   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_SpatialAudioPlayfield, //
      [this]() { return m_player->m_audioPlayer->IsSpatialAudioEnabled(SoundOutTypes::SNDOUT_TABLE); }, //
      [this, recreateAudioPlayer](bool v) { recreateAudioPlayer(m_player->m_audioPlayer->IsSpatialAudioEnabled(SoundOutTypes::SNDOUT_BACKGLASS), v); }));

#ifdef VPX_STEAM_FRAME
   // Steam Frame: lighter binaural rendering (PlayerVR/SpatialAudioLowCpu), applied at once by rebuilding the audio player's mixers
   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_SpatialAudioLowCpu, //
      []() { return VPX::SpatialAudioMixer::IsLowCpuBinaural(); }, //
      [this, recreateAudioPlayer](bool v)
      {
         VPX::SpatialAudioMixer::SetLowCpuBinaural(v);
         recreateAudioPlayer(m_player->m_audioPlayer->IsSpatialAudioEnabled(SoundOutTypes::SNDOUT_BACKGLASS), m_player->m_audioPlayer->IsSpatialAudioEnabled(SoundOutTypes::SNDOUT_TABLE));
      }));
#endif

   AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Header, "Miscellaneous Settings"s));

   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_AddBackglass, //
      [this]() { return m_player->m_implicitVRBackglass->m_d.m_isVisible; }, //
      [this](bool v) { m_player->m_implicitVRBackglass->m_d.m_isVisible = v; }));

#ifdef ENABLE_XR
   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_ShowControllers, //
      [this]() { return m_player->m_vrDevice->IsShowControllers(); }, //
      [this](bool v) { m_player->m_vrDevice->SetShowControllers(v); }));

   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DisplayRefreshRate, //
      [this]() { return m_player->m_vrDevice->GetDisplayRefreshRateMode(); }, //
      [this](int, int v) { m_player->m_vrDevice->SetDisplayRefreshRateMode(v); }));

   // Foveated rendering, applied live through the runtime; the status line says what the runtime actually does with it
   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_Foveation, //
      [this]() { return m_player->m_vrDevice->GetFoveationMode(); }, //
      [this](int, int v) { m_player->m_vrDevice->SetFoveationMode(v); }));
   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_FoveationEyeTracked, //
      [this]() { return m_player->m_vrDevice->IsFoveationEyeTracked(); }, //
      [this](bool v) { m_player->m_vrDevice->SetFoveationEyeTracked(v); }));
   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_FoveateTonemapping, //
      [this]() { return m_player->m_vrDevice->IsFoveateTonemapping(); }, //
      [this](bool v) { m_player->m_vrDevice->SetFoveateTonemapping(v); }));
   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_FoveateAntialiasing, //
      [this]() { return m_player->m_vrDevice->GetFoveateAntialiasingMode(); }, //
      [this](int, int v) { m_player->m_vrDevice->SetFoveateAntialiasingMode(v); }));
   AddItem(std::make_unique<InGameUIItem>("Foveation status"s, "What the runtime does with the foveated rendering setting"s,
      [this](int, const InGameUIItem*)
      {
         ImGui::AlignTextToFramePadding();
         ImGui::TextUnformatted(("Foveation status: " + m_player->m_vrDevice->GetFoveationStatus()).c_str());
      }));
   AddItem(std::make_unique<InGameUIItem>("Foveated anti-aliasing status"s, "Whether the anti-aliasing pass is foveated, and why in automatic mode"s,
      [this](int, const InGameUIItem*)
      {
         ImGui::AlignTextToFramePadding();
         ImGui::TextUnformatted(("Anti-aliasing: " + m_player->m_vrDevice->GetFoveatedAntialiasingStatus()).c_str());
      }));

   // Rendering resolution (PlayerVR/ResFactor, a factor of the headset's recommended size, unset meaning 100 %, 125 % on the Steam Frame:
   // its native panel). The swapchains are created with the session, so a change is used by the next table played; the status line shows
   // the current size and the next one
#if defined(VPX_STEAM_FRAME_HEADSET)
   constexpr float defaultResFactor = 1.25f;
#else
   constexpr float defaultResFactor = 1.f;
#endif
   AddItem(std::make_unique<InGameUIItem>(
      VPX::Properties::FloatPropertyDef(""s, ""s, "Render resolution"s,
         "Rendering resolution of each eye, relative to the size recommended by the headset. Higher is sharper and costs more GPU time; dynamic resolution, when on, lowers it as needed.\nOnce saved, used by the next table played"s,
         false, 0.5f, 2.f, 0.05f, defaultResFactor),
      100.f, "%4.0f %%"s, //
      [this]() { return m_player->m_vrDevice->GetResolutionFactor(); }, // Live
      [](const Settings& settings)
      {
         const float resFactor = settings.GetPlayerVR_ResFactor();
         return (resFactor <= 0.1f || resFactor > 10.f) ? 1.f : resFactor;
      }, // Stored
      [this](float, float v)
      {
         m_player->m_vrDevice->SetResolutionFactor(v);
         m_notifId = m_player->m_liveUI->PushNotification("Save the settings: the render resolution is used by the next table played"s, 3000, m_notifId);
      },
      [](Settings& settings) { settings.ResetPlayerVR_ResFactor(); }, //
      [](float v, Settings& settings, bool asTableOverride) { settings.SetPlayerVR_ResFactor(v, asTableOverride); }));
   AddItem(std::make_unique<InGameUIItem>("Render resolution status"s, "Rendering size of the current table, and of the next one when the setting changed"s,
      [this](int, const InGameUIItem*)
      {
         ImGui::AlignTextToFramePadding();
         ImGui::TextUnformatted(("Render resolution: " + m_player->m_vrDevice->GetResolutionStatus()).c_str());
      }));

   // Dynamic resolution, applied live; the status line shows the current size and the GPU time it follows
   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DynamicResolution, //
      [this]() { return m_player->m_vrDevice->IsDynamicResolution(); }, //
      [this](bool v) { m_player->m_vrDevice->SetDynamicResolution(v); }));
   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DynamicResolutionTarget, 100.f, "%4.0f %%"s, //
      [this]() { return m_player->m_vrDevice->GetDynamicResolutionTarget(); }, //
      [this](float, float v) { m_player->m_vrDevice->SetDynamicResolutionTarget(v); }));
   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DynamicResolutionSensitivity, //
      [this]() { return m_player->m_vrDevice->GetDynamicResolutionSensitivity(); }, //
      [this](int, int v) { m_player->m_vrDevice->SetDynamicResolutionSensitivity(v); }));
   AddItem(std::make_unique<InGameUIItem>("Dynamic resolution sensitivity help"s, ""s,
      [](int, const InGameUIItem*)
      {
         ImGui::AlignTextToFramePadding();
         ImGui::TextDisabled("Low = more sensitive = will switch more often");
      }));
#if defined(VPX_STEAM_FRAME)
   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DynamicResolutionLateFrames, //
      [this]() { return m_player->m_vrDevice->GetDynamicResolutionLateFrames(); }, //
      [this](bool v) { m_player->m_vrDevice->SetDynamicResolutionLateFrames(v); }));
#endif
   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DynamicResolutionMinScale, 100.f, "%4.0f %%"s, //
      [this]() { return m_player->m_vrDevice->GetDynamicResolutionMinScale(); }, //
      [this](float, float v) { m_player->m_vrDevice->SetDynamicResolutionMinScale(v); }));
   AddItem(std::make_unique<InGameUIItem>("Dynamic resolution status"s, "Current rendering size, and the GPU time per frame against the frame budget"s,
      [this](int, const InGameUIItem*)
      {
         ImGui::AlignTextToFramePadding();
         ImGui::TextUnformatted(("Dynamic resolution: " + m_player->m_vrDevice->GetDynamicResolutionStatus()).c_str());
      }));
#endif

#if !defined(VPX_STEAM_FRAME_HEADSET) // The Steam Frame has no desktop display to show (forced off, see Renderer::Renderer)
   AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Header, "Desktop Display"s));

   AddItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_DesktopDisplay, //
      [this]() { return static_cast<int>(m_player->m_renderer->m_vrDesktop); }, //
      [this](int, int v)
      {
         m_player->m_renderer->m_vrDesktop = static_cast<VRDesktopMode>(v);
         RequestRebuild(); // Rebuild the page to update the eye display related options
      }));

   // Shrinking only applies to the desktop displays which mirror a headset eye
   if (m_player->m_renderer->m_vrDesktop >= VRDesktopMode::Left)
      AddItem(std::make_unique<InGameUIItem>( //
         Settings::m_propPlayerVR_ShrinkDesktopDisplay, //
         [this]() { return m_player->m_renderer->m_vrDesktopShrink; }, //
         [this](bool v) { m_player->m_renderer->m_vrDesktopShrink = v; }));
#endif

#ifdef ENABLE_XR
   AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Header, "Cabinet positioning using controllers"s));

   if (m_player->m_vrDevice->IsControllerRecenterEnabled() && m_player->m_vrDevice->IsUILayerInteractive())
      AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Info, "Controller positioning is currently adjusting the interactive UI panel; close the UI to adjust the cabinet"s));

   addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_ControllerCabYOffset, 1.f, "%4.1f cm"s, //
      [this]() { return m_player->m_vrDevice->GetControllerCabYOffset(); }, //
      [this](float, float v) { m_player->m_vrDevice->SetControllerCabYOffset(v); }));

   addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
      Settings::m_propPlayerVR_ControllerCabZOffset, 1.f, "%4.1f cm"s, //
      [this]() { return m_player->m_vrDevice->GetControllerCabZOffset(); }, //
      [this](float, float v) { m_player->m_vrDevice->SetControllerCabZOffset(v); }));

   // The controller span is only used to measure the lockbar width when it is overridden
   if (m_player->m_vrDevice->IsOverridingLockbarWidth())
      addGlobalOnlyItem(std::make_unique<InGameUIItem>( //
         Settings::m_propPlayerVR_ControllerCabWidthOffset, 1.f, "%4.1f cm"s, //
         [this]() { return m_player->m_vrDevice->GetControllerCabWidthOffset(); }, //
         [this](float, float v) { m_player->m_vrDevice->SetControllerCabWidthOffset(v); }));

   const auto& action = m_player->m_pininput.GetInputActions()[m_player->m_pininput.GetVRControllerViewCenteringActionId()];
   addGlobalOnlyItem(std::make_unique<InGameUIItem>(action->GetLabel(), "Select to add a new input binding which can be composed of multiple pressed button."s, action.get()));
#endif
}

void VRSettingsPage::ResetToDefaults()
{
#ifdef ENABLE_XR
   // Recentering the table is asynchronous so define defaults as the last acquired values (not perfect but fine enough for user feedback)
   Settings::SetPlayerVR_RoomYaw_Default(m_player->m_vrDevice->GetRoomYaw());
   Settings::SetPlayerVR_RoomOffsetX_Default(m_player->m_vrDevice->GetRoomOffset().x);
   Settings::SetPlayerVR_RoomOffsetY_Default(m_player->m_vrDevice->GetRoomOffset().y);
   Settings::SetPlayerVR_RoomOffsetZ_Default(m_player->m_vrDevice->GetRoomOffset().z);
#endif
   InGameUIPage::ResetToDefaults();
   m_player->m_vrDevice->RecenterRoom();
}

}
