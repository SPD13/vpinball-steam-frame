// license:GPLv3+

#pragma once

#include "InputManager.h"

#include "input/PlungerHandler.h"
#include "physics/cabinet/GamepadNudge.h"

#include <vector>
#include <string>
#include <iostream>
#include <algorithm>

#include <openxr/openxr.h>

#if defined(VPX_STEAM_FRAME)
#include "steamframe/XRInputLabels.h"
#include "steamframe/Vibrations.h"
#endif


class XRInputHandler final : public InputManager::InputHandler
{
private:
   struct ActionTracker
   {
      std::string path;
      std::string label; // Human friendly name for the input mapping UI, registered by Bind
      std::string name; // Path sanitized as an OpenXR action name, also the name of the input in the input manager
      XrAction action;
      XrActionType type;
      bool isActive = false;
      uint16_t pinInputId;
   };

   template <size_t N> void CopyToXrBuffer(char (&dest)[N], const std::string_view& src)
   {
      size_t count = std::min(src.size(), N - 1);
      std::copy(src.begin(), src.begin() + count, dest);
      dest[count] = '\0';
   }

public:
   // eyeGaze: the runtime has XR_EXT_eye_gaze_interaction enabled, so the gaze pose is bound too (used by the foveated rendering)
   // The actions are attached to the session, which can only be done once per session: the handler lives as long as the session. When the
   // session is kept from one table to the next (see VRDevice::CreateSession), the handler is bound to the input manager of each table (Bind).
   XRInputHandler(XrInstance instance, XrSession session, bool eyeGaze = false)
      : m_instance(instance)
      , m_session(session)
   {
      XrActionSetCreateInfo actionSetInfo { XR_TYPE_ACTION_SET_CREATE_INFO };
      CopyToXrBuffer(actionSetInfo.actionSetName, "vpx_generic_input"s);
      CopyToXrBuffer(actionSetInfo.localizedActionSetName, "VPX Generic Input"s);
      xrCreateActionSet(m_instance, &actionSetInfo, &m_actionSet);

      // There is no way to enumerate and listen for change in OpenXR, so we do it the other way: we define all known input paths and listen for changes on all of them
      std::vector<std::pair<std::string, XrActionType>> allPaths = { // Common Buttons (Boolean)
         { "/user/hand/left/input/select/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/right/input/select/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT },
         { "/user/hand/left/input/menu/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/right/input/menu/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT },
         { "/user/hand/left/input/squeeze/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/right/input/squeeze/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT },
         { "/user/hand/left/input/trigger/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/right/input/trigger/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT },

         // Controller Specific Buttons
         { "/user/hand/left/input/x/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/left/input/y/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT },
         { "/user/hand/right/input/a/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/right/input/b/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT },
         { "/user/hand/left/input/thumbstick/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/right/input/thumbstick/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT },
         { "/user/hand/left/input/trackpad/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/right/input/trackpad/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT },

         // Analog Inputs (Float)
         { "/user/hand/left/input/trigger/value"s, XR_ACTION_TYPE_FLOAT_INPUT }, { "/user/hand/right/input/trigger/value"s, XR_ACTION_TYPE_FLOAT_INPUT },
         { "/user/hand/left/input/squeeze/value"s, XR_ACTION_TYPE_FLOAT_INPUT }, { "/user/hand/right/input/squeeze/value"s, XR_ACTION_TYPE_FLOAT_INPUT },
         { "/user/hand/left/input/thumbstick/x"s, XR_ACTION_TYPE_FLOAT_INPUT }, { "/user/hand/left/input/thumbstick/y"s, XR_ACTION_TYPE_FLOAT_INPUT },
         { "/user/hand/right/input/thumbstick/x"s, XR_ACTION_TYPE_FLOAT_INPUT }, { "/user/hand/right/input/thumbstick/y"s, XR_ACTION_TYPE_FLOAT_INPUT },
         { "/user/hand/left/input/trackpad/x"s, XR_ACTION_TYPE_FLOAT_INPUT }, { "/user/hand/left/input/trackpad/y"s, XR_ACTION_TYPE_FLOAT_INPUT },
         { "/user/hand/right/input/trackpad/x"s, XR_ACTION_TYPE_FLOAT_INPUT }, { "/user/hand/right/input/trackpad/y"s, XR_ACTION_TYPE_FLOAT_INPUT },

         // Poses
         { "/user/hand/left/input/grip/pose"s, XR_ACTION_TYPE_POSE_INPUT }, { "/user/hand/right/input/grip/pose"s, XR_ACTION_TYPE_POSE_INPUT },
#ifndef VPX_STEAM_FRAME // Steam Frame Edition: the aim poses are at the end of the list, after the inputs the fork adds, whose ids the saved mappings use
         { "/user/hand/left/input/aim/pose"s, XR_ACTION_TYPE_POSE_INPUT }, { "/user/hand/right/input/aim/pose"s, XR_ACTION_TYPE_POSE_INPUT },
#endif

         { "/user/hand/left/output/haptic"s, XR_ACTION_TYPE_VIBRATION_OUTPUT }, { "/user/hand/right/output/haptic"s, XR_ACTION_TYPE_VIBRATION_OUTPUT },

         // Valve Frame controller: all face buttons are on the right hand, the left hand has a d-pad and a view button, both have a bumper
         // Always add new paths at the end: the default and user mappings reference the inputs by their index in this list
         { "/user/hand/right/input/x/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/right/input/y/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, // 32, 33
         { "/user/hand/left/input/dpad_up/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/left/input/dpad_down/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, // 34, 35
         { "/user/hand/left/input/dpad_left/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/left/input/dpad_right/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, // 36, 37
         { "/user/hand/left/input/view/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, // 38
         { "/user/hand/left/input/bumper/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, { "/user/hand/right/input/bumper/click"s, XR_ACTION_TYPE_BOOLEAN_INPUT }, // 39, 40

         // Pointing poses (in-headset UI)
         { "/user/hand/left/input/aim/pose"s, XR_ACTION_TYPE_POSE_INPUT }, { "/user/hand/right/input/aim/pose"s, XR_ACTION_TYPE_POSE_INPUT }, // 41, 42

         // Eye gaze (XR_EXT_eye_gaze_interaction, foveated rendering)
         { "/user/eyes_ext/input/gaze_ext/pose"s, XR_ACTION_TYPE_POSE_INPUT } // 43
      };

      // Human friendly names for the input mapping UI ("/user/hand/left/input/trigger/click" -> "Left Trigger")
      const auto friendlyName = [](const string& path)
      {
         static const std::pair<const char*, const char*> names[] { //
            { "select/click", "Select" }, { "menu/click", "Menu" }, //
            { "squeeze/click", "Grip" }, { "squeeze/value", "Grip (Analog)" }, //
            { "trigger/click", "Trigger" }, { "trigger/value", "Trigger (Analog)" }, //
            { "x/click", "X" }, { "y/click", "Y" }, { "a/click", "A" }, { "b/click", "B" }, //
            { "thumbstick/click", "Thumbstick Click" }, { "thumbstick/x", "Thumbstick X" }, { "thumbstick/y", "Thumbstick Y" }, //
            { "trackpad/click", "Trackpad Click" }, { "trackpad/x", "Trackpad X" }, { "trackpad/y", "Trackpad Y" }, //
            { "grip/pose", "Grip Pose" }, { "aim/pose", "Aim Pose" }, { "haptic", "Haptics" }
         };
         string prefix;
         string name = path;
         if (name.starts_with("/user/hand/left/"s))
         {
            prefix = "Left "s;
            name = name.substr(16);
         }
         else if (name.starts_with("/user/hand/right/"s))
         {
            prefix = "Right "s;
            name = name.substr(17);
         }
         if (name.starts_with("input/"s))
            name = name.substr(6);
         else if (name.starts_with("output/"s))
            name = name.substr(7);
         for (const auto& [p, n] : names)
            if (name == p)
               return prefix + n;
         std::replace(name.begin(), name.end(), '/', ' ');
         return prefix + name;
      };

      // Bind them
      uint16_t actionId = 0;
      std::vector<XrActionSuggestedBinding> bindings;
      for (auto& [path, type] : allPaths)
      {
         ActionTracker tracker;
         tracker.path = path;
         tracker.type = type;
         tracker.pinInputId = actionId;
         actionId++;

         XrActionCreateInfo actionInfo { XR_TYPE_ACTION_CREATE_INFO };
         actionInfo.actionType = type;

         // Sanitize name for OpenXR (no slashes)
         std::string name = path;
         std::replace(name.begin(), name.end(), '/', '_');
         name.erase(0, 1); // remove leading underscore

         CopyToXrBuffer(actionInfo.actionName, name);
         CopyToXrBuffer(actionInfo.localizedActionName, friendlyName(path));

         xrCreateAction(m_actionSet, &actionInfo, &tracker.action);

         XrPath xrPath;
         xrStringToPath(m_instance, path.c_str(), &xrPath);
         bindings.push_back({ tracker.action, xrPath });
         tracker.name = name;
         tracker.label = friendlyName(path);
         m_trackers.push_back(tracker);

         if (type == XR_ACTION_TYPE_VIBRATION_OUTPUT)
            m_hapticActions.push_back(tracker.action);
      }

      // Register these bindings for major profiles
      std::vector<const char*> profiles { //
         "/interaction_profiles/valve/frame_controller_valve", // Needs XR_VALVE_frame_controller_interaction (enabled by VRDevice when available), otherwise the runtime emulates a Touch controller
         "/interaction_profiles/khr/simple_controller", //
         "/interaction_profiles/oculus/touch_controller", //
         "/interaction_profiles/valve/index_controller", //
         "/interaction_profiles/htc/vive_controller", //
         "/interaction_profiles/microsoft/motion_controller", //
         "/interaction_profiles/google/daydream_controller" };
      if (eyeGaze)
         profiles.push_back("/interaction_profiles/ext/eye_gaze_interaction"); // Only the gaze pose is accepted there (SuggestBindings keeps what the profile takes)
      for (const char* p : profiles)
      {
         SuggestBindings(p, bindings);
      }

      XrSessionActionSetsAttachInfo attachInfo { XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO };
      attachInfo.countActionSets = 1;
      attachInfo.actionSets = &m_actionSet;
      xrAttachSessionActionSets(m_session, &attachInfo);
   }

   // Registers the controllers as a device of the input manager of a table, with their inputs and default mapping. Bound to one input manager at a time:
   // the handler is given to it (InputManager::AddInputHandler) after this, and taken back (RemoveInputHandler) before Unbind.
   void Bind(InputManager& pininput)
   {
      m_pininput = &pininput;
      m_joyId = m_pininput->RegisterDevice("OpenXR", InputManager::DeviceType::VRController, "VR Controller");
      for (const ActionTracker& t : m_trackers)
         if (t.type == XR_ACTION_TYPE_BOOLEAN_INPUT || t.type == XR_ACTION_TYPE_FLOAT_INPUT)
            m_pininput->RegisterElementName(m_joyId, t.type == XR_ACTION_TYPE_FLOAT_INPUT, t.pinInputId, t.label);

      #if defined(VPX_STEAM_FRAME)
      // Steam Frame Edition: readable names of the inputs in the Controls page, instead of their OpenXR paths (src/steamframe/XRInputLabels.h)
      for (const ActionTracker& t : m_trackers)
         if (t.type == XR_ACTION_TYPE_BOOLEAN_INPUT || t.type == XR_ACTION_TYPE_FLOAT_INPUT)
            m_pininput->RegisterElementName(m_joyId, t.type == XR_ACTION_TYPE_FLOAT_INPUT, t.pinInputId, VPX::SteamFrame::GetXRInputLabel(t.path));
      #endif

      auto defaultMapping = [pininput = m_pininput, joyId = m_joyId](InputManager::MappingSetupHandler& map)
      {
         map.MapAction(ButtonMapping::Create(joyId, 16, 0.3f), pininput->GetLeftFlipperActionId()); // Trigger
         map.MapAction(ButtonMapping::Create(joyId, 17, 0.3f), pininput->GetRightFlipperActionId());
         map.MapAction(ButtonMapping::Create(joyId, 16, 0.6f), pininput->GetStagedLeftFlipperActionId());
         map.MapAction(ButtonMapping::Create(joyId, 17, 0.6f), pininput->GetStagedRightFlipperActionId());
         map.MapAction(ButtonMapping::Create(joyId, 12), pininput->GetVRControllerViewCenteringActionId()); // Left Thumbstick click
         map.MapAction(ButtonMapping::Create(joyId, 13), pininput->GetLaunchBallActionId()); // Right Thumbstick click
         map.MapAction(ButtonMapping::Create(joyId, 4), pininput->GetLeftMagnaActionId()); // Squeeze
         map.MapAction(ButtonMapping::Create(joyId, 5), pininput->GetRightMagnaActionId());
         map.MapAction(ButtonMapping::Create(joyId, 11), pininput->GetAddCreditActionId(0)); // Right buttons
         map.MapAction(ButtonMapping::Create(joyId, 10), pininput->GetStartActionId());
         map.MapAction(ButtonMapping::Create(joyId, 8), pininput->GetOpenInGameUIActionId()); // Left buttons
         map.MapAction(ButtonMapping::Create(joyId, 9), pininput->GetExitGameActionId());
         map.MapAction(ButtonMapping::Create(joyId, 20, -0.9f, true), pininput->GetUIUpActionId()); // Left stick navigation (up/left = previous)
         map.MapAction(ButtonMapping::Create(joyId, 20, 0.9f), pininput->GetUIDownActionId());
         map.MapAction(ButtonMapping::Create(joyId, 21, -0.9f, true), pininput->GetUIDownActionId());
         map.MapAction(ButtonMapping::Create(joyId, 21, 0.9f), pininput->GetUIUpActionId());
         map.MapAction(ButtonMapping::Create(joyId, 22, -0.9f, true), pininput->GetUILeftActionId()); // Right horizontal stick
         map.MapAction(ButtonMapping::Create(joyId, 22, 0.9f), pininput->GetUIRightActionId());
         // Valve Frame controller, which has no left hand face buttons
         map.MapAction(ButtonMapping::Create(joyId, 38), pininput->GetOpenInGameUIActionId()); // Left view button
         map.MapAction(ButtonMapping::Create(joyId, 3), pininput->GetExitGameActionId()); // Right menu button
         map.MapAction(ButtonMapping::Create(joyId, 34), pininput->GetUIUpActionId()); // D-pad
         map.MapAction(ButtonMapping::Create(joyId, 35), pininput->GetUIDownActionId());
         map.MapAction(ButtonMapping::Create(joyId, 36), pininput->GetUILeftActionId());
         map.MapAction(ButtonMapping::Create(joyId, 37), pininput->GetUIRightActionId());
         map.MapAction(ButtonMapping::Create(joyId, 39), pininput->GetLeftNudgeActionId()); // Bumpers
         map.MapAction(ButtonMapping::Create(joyId, 40), pininput->GetRightNudgeActionId());
         #if defined(VPX_STEAM_FRAME)
         // Steam Frame Edition: Y toggles the passthrough (src/steamframe/Passthrough.h). Left out of the check of the layout: a new entry there makes the
         // whole layout apply again, which drops the player's own mappings of the controllers. The action has Y as its own default mapping instead
         // (see InputManager::CheckPassthroughDefaultMapping), and the layout gives it when it is applied (first start, Defaults)
         // The cheats' buttons the same way (X: drain bumpers, left d-pad down/up/left: slow motion, aim assist, rewind; the d-pad also navigates the
         // menu): applying the layout clears every mapping of the controllers, theirs included, and their own default mapping is not given back
         if (!map.IsTestingMapping())
         {
            map.MapAction(ButtonMapping::Create(joyId, 33), pininput->GetPassthroughActionId()); // Right Y button
            map.MapAction(ButtonMapping::Create(joyId, 32), pininput->GetOutlaneDeflectorsActionId()); // Right X button
            map.MapAction(ButtonMapping::Create(joyId, 35), pininput->GetSlowMotionActionId()); // Left d-pad down
            map.MapAction(ButtonMapping::Create(joyId, 34), pininput->GetAimAssistActionId()); // Left d-pad up
            map.MapAction(ButtonMapping::Create(joyId, 36), pininput->GetRewindActionId()); // Left d-pad left
         }
         #endif
         std::unique_ptr<PlungerSensor> plunger = std::make_unique<PlungerSensor>(pininput);
         plunger->GetPositionSensor()->SetMapping(SensorMapping::Create(joyId, 23, SensorMapping::Type::Position)); // Right stick Y
         plunger->GetPositionSensor()->GetMapping().SetScale(-1.f);
         map.MapPlunger(std::move(plunger));
         std::unique_ptr<VPX::Physics::GamepadNudge> nudge = std::make_unique<VPX::Physics::GamepadNudge>(pininput);
         nudge->GetXSensor().SetMapping(SensorMapping::Create(joyId, 20, SensorMapping::Type::Position)); // Left stick X
         nudge->GetYSensor().SetMapping(SensorMapping::Create(joyId, 21, SensorMapping::Type::Position)); // Left stick Y
         map.MapNudge(std::move(nudge));
      };
      m_pininput->SetDeviceDefaultMapping(m_joyId, defaultMapping);
   }

   void Unbind() { m_pininput = nullptr; }

   ~XRInputHandler() override
   {
      for (auto& t : m_trackers)
         xrDestroyAction(t.action);
      xrDestroyActionSet(m_actionSet);
   }

   void Update() override
   {
      XrActiveActionSet activeSet { m_actionSet, XR_NULL_PATH };
      XrActionsSyncInfo syncInfo { XR_TYPE_ACTIONS_SYNC_INFO };
      syncInfo.countActiveActionSets = 1;
      syncInfo.activeActionSets = &activeSet;
      xrSyncActions(m_session, &syncInfo);

      for (auto& t : m_trackers)
      {
         XrActionStateGetInfo getInfo { XR_TYPE_ACTION_STATE_GET_INFO, nullptr, t.action };

         if (t.type == XR_ACTION_TYPE_BOOLEAN_INPUT)
         {
            XrActionStateBoolean state { XR_TYPE_ACTION_STATE_BOOLEAN };
            xrGetActionStateBoolean(m_session, &getInfo, &state);

            if (state.isActive && state.changedSinceLastSync)
            {
               //PLOGI << "[BTN] " << t.path << " -> " << (state.currentState ? "ON" : "OFF");
               m_pininput->PushButtonEvent(m_joyId, t.pinInputId, SDL_GetTicksNS(), state.currentState);
            }
         }
         else if (t.type == XR_ACTION_TYPE_FLOAT_INPUT)
         {
            XrActionStateFloat state { XR_TYPE_ACTION_STATE_FLOAT };
            xrGetActionStateFloat(m_session, &getInfo, &state);

            if (state.isActive && state.changedSinceLastSync)
            {
               // -1 .. 1 for sticks / 0 (unpressed) .. 1 (pressed) for triggers
               //PLOGI << "[ANA] " << t.path << " -> " << state.currentState;
               m_pininput->PushAxisEvent(m_joyId, t.pinInputId, SDL_GetTicksNS(), state.currentState);
            }
         }
      }
   }

   void PlayRumble(const float lowFrequencySpeed, const float highFrequencySpeed, const int ms_duration, const bool kickLow, const bool kickHigh) override
   {
      const float amplitude = saturate(max(lowFrequencySpeed, highFrequencySpeed));
      if (amplitude <= 0.f || ms_duration <= 0)
      {
         for (XrAction action : m_hapticActions)
         {
            XrHapticActionInfo hapticInfo { XR_TYPE_HAPTIC_ACTION_INFO };
            hapticInfo.action = action;
            hapticInfo.subactionPath = XR_NULL_PATH;
            xrStopHapticFeedback(m_session, &hapticInfo);
         }
         return;
      }
#if defined(VPX_STEAM_FRAME)
      if (!VPX::Vibrations::ShouldVibrate(m_joyId))
         return; // Only the controller that started the game vibrates (stopping is always sent, above)
#endif
      XrHapticVibration vibration { XR_TYPE_HAPTIC_VIBRATION };
      vibration.amplitude = amplitude;
      vibration.duration = static_cast<XrDuration>(ms_duration) * 1000000LL;
      vibration.frequency = XR_FREQUENCY_UNSPECIFIED;
      for (XrAction action : m_hapticActions)
      {
         XrHapticActionInfo hapticInfo { XR_TYPE_HAPTIC_ACTION_INFO };
         hapticInfo.action = action;
         hapticInfo.subactionPath = XR_NULL_PATH;
         xrApplyHapticFeedback(m_session, &hapticInfo, reinterpret_cast<const XrHapticBaseHeader*>(&vibration));
      }
   }

private:
   void SuggestBindings(const char* profile, std::vector<XrActionSuggestedBinding>& bindings)
   {
      XrPath profilePath;
      if (xrStringToPath(m_instance, profile, &profilePath) != XR_SUCCESS)
         return;

      vector<XrActionSuggestedBinding> acceptedBindings;
      for (XrActionSuggestedBinding& binding : bindings)
      {
         XrInteractionProfileSuggestedBinding suggested { XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING };
         suggested.interactionProfile = profilePath;
         suggested.suggestedBindings = &binding;
         suggested.countSuggestedBindings = 1;
         if (xrSuggestInteractionProfileBindings(m_instance, &suggested) == XR_SUCCESS)
            acceptedBindings.push_back(binding);
      }

      XrInteractionProfileSuggestedBinding suggested { XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING };
      suggested.interactionProfile = profilePath;
      suggested.suggestedBindings = acceptedBindings.data();
      suggested.countSuggestedBindings = (uint32_t)acceptedBindings.size();
      if (xrSuggestInteractionProfileBindings(m_instance, &suggested) != XR_SUCCESS)
      {
         PLOGE << "Failed to setup OpenXR controller bindings for profile " << profile;
      }
      else
      {
         PLOGI << "Successfully defined " << acceptedBindings.size() << " OpenXR controller bindings for profile " << profile;
      }
   }

public:
   float GetFloatState(const std::string& path) const
   {
      const XrAction action = GetAction(path);
      if (action == XR_NULL_HANDLE)
         return 0.f;
      XrActionStateGetInfo getInfo { XR_TYPE_ACTION_STATE_GET_INFO, nullptr, action };
      XrActionStateFloat state { XR_TYPE_ACTION_STATE_FLOAT };
      return (xrGetActionStateFloat(m_session, &getInfo, &state) == XR_SUCCESS && state.isActive) ? state.currentState : 0.f;
   }

   XrAction GetAction(const std::string& path) const
   {
      for (const auto& t : m_trackers)
         if (t.path == path)
            return t.action;
      return XR_NULL_HANDLE;
   }

private:

   InputManager* m_pininput = nullptr; // See Bind
   XrInstance m_instance;
   XrSession m_session;
   XrActionSet m_actionSet;
   std::vector<ActionTracker> m_trackers;
   std::vector<XrAction> m_hapticActions;

   uint16_t m_joyId = 0;
};
