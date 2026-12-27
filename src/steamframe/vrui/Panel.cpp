// license:GPLv3+

// Steam Frame Edition: the in-game UI is displayed on a panel standing in the room, pointed at with the aim ray of a controller.
// VRDevice members, defined here to keep the upstream file close to upstream's. The panel is placed here (our layout: as wide as the view, in
// the table's forward direction, at the menu distance) and drawn by LiveUI with the scene; upstream's UI pointer (VRDevice::UpdateUIPointer)
// points at it: ray cast of the aim poses, trigger click, and the trigger of the pointing hand kept from the game (InputManager).
// Upstream's positioning of its UI quad applies to the panel too: while the menu is open, the view move actions nudge it and the center action
// places it again; the controller positioning sets the size of the menu window from the two controllers (menu positioning mode), kept.

#include "core/stdafx.h"
#include "renderer/VRDevice.h"
#include "ui/live/LiveUI.h"

#if defined(ENABLE_XR)

#ifdef _far
   #undef _far
#endif
#ifdef _near
   #undef _near
#endif
#include "bx/math.h"
#include "math/matrix.h"

// Same as the helper of VRDevice.cpp
inline static void XrPosef_ToMatrix3D(Matrix3D* result, const XrPosef* pose)
{
   const bx::Quaternion orientation(pose->orientation.x, pose->orientation.y, pose->orientation.z, pose->orientation.w);
   const bx::Quaternion invertOrientation = bx::conjugate(orientation);
   bx::mtxFromQuaternion(&result->m[0][0], invertOrientation);
   result->Transpose();
   const bx::Quaternion position(pose->position.x, pose->position.y, pose->position.z, 0.f);
   bx::Quaternion invertPosition = bx::conjugate(position);
   invertPosition = bx::mul(invertPosition, orientation);
   invertPosition = bx::mul(invertOrientation, invertPosition);
   result->m[3][0] += invertPosition.x;
   result->m[3][1] += invertPosition.y;
   result->m[3][2] += invertPosition.z;
}

// The UI is displayed on a vertical panel standing in the room (the reference space, in meters), placed in front of the head, facing the
// table's forward direction, when it is first displayed. Upstream's UI pointer then intersects the aim ray of a controller with it.
void VRDevice::UpdateUIPanel(const std::vector<XrView>& views, XrTime time)
{
   (void)time;
   if (views.size() < 2)
      return;

   // Upstream anchors its UI quad in front of the head each time the UI becomes interactive (SetShowUILayer) and when the center action asks
   // for it (RecenterUILayer): ours is placed again then, and a menu positioning stops, as upstream's controller positioning does
   if (m_uiLayerInteractive && m_uiLayerReanchor.exchange(false))
   {
      m_uiPanelPlaced = false;
      m_menuPlacing = false;
   }
   // The menu of the lobby always stands at the same place of the room, wherever the player is when it opens: it is placed from the room, and again
   // each time the room moves (centering), so that both are right once the view is centered. In the tables, it is placed in front of the head.
   const bool inLobbyRoom = m_uiLayerInteractive && !m_placing && g_pplayer != nullptr && g_pplayer->m_isLobby;
   const vec4 room(m_roomOffset.x, m_roomOffset.y + m_tableOffset.y, m_roomOffset.z + m_tableOffset.z, m_roomYaw);
   if (inLobbyRoom && (room.x != m_uiPanelRoom.x || room.y != m_uiPanelRoom.y || room.z != m_uiPanelRoom.z || room.w != m_uiPanelRoom.w))
   {
      m_uiPanelRoom = room;
      m_uiPanelReplace = true;
      m_menuPlacing = false;
   }
   // The size of the menu (Standalone.VRMenuScale, 1 by default) scales the whole panel, so the UI layout, laid out for its default size, is kept
   const float scale = clamp(g_settingsService.GetAppSettings().GetStandalone_VRMenuScale(), 0.25f, 2.f);

   const auto rotate = [](const XrQuaternionf& q, const vec3& v)
   {
      const vec3 u(q.x, q.y, q.z);
      const vec3 t = CrossProduct(u, v) * 2.f;
      return v + t * q.w + CrossProduct(u, t);
   };

   const vec3 head = (vec3(views[0].pose.position.x, views[0].pose.position.y, views[0].pose.position.z) + vec3(views[1].pose.position.x, views[1].pose.position.y, views[1].pose.position.z)) * 0.5f;
   m_uiHeadPos = head;
   m_uiHeadForward = rotate(views[0].pose.orientation, vec3(0.f, 0.f, -1.f));
   const float horizontal = sqrtf(m_uiHeadForward.x * m_uiHeadForward.x + m_uiHeadForward.z * m_uiHeadForward.z);
   if (m_uiPanelFollowsHead && horizontal > 0.05f) // Looking straight up or down keeps the last placement
   {
      // Facing the head, without roll, its middle on the forward ray of the head
      const float width = 2.8f * scale;
      const float distance = clamp(g_settingsService.GetAppSettings().GetStandalone_VRMenuDistance(), 0.3f, 3.f);
      const float height = width * static_cast<float>(m_eyeHeight) / static_cast<float>(m_eyeWidth);
      const vec3 right(-m_uiHeadForward.z / horizontal, 0.f, m_uiHeadForward.x / horizontal);
      const vec3 up = CrossProduct(right, m_uiHeadForward);
      m_uiPanelRight = right * width;
      m_uiPanelDown = up * -height;
      m_uiPanelOrigin = head + m_uiHeadForward * distance - m_uiPanelRight * 0.5f - m_uiPanelDown * 0.5f;
      m_uiPanelPlaced = true;
      m_uiPanelReplace = false;
   }
   else if (!m_uiPanelPlaced || m_uiPanelReplace)
   {
      // The panel covers the whole UI display area, most of it being transparent. The UI windows are laid out for the full field of view
      // of the headset: at 1m, 2.8m wide gives about 109 degrees (86 at the default distance of 1.5m).
      // The player chooses the distance (Standalone.VRMenuDistance), keeping the size, so a closer window looks bigger, and the size.
      const float width = 2.8f * scale;
      constexpr float belowEyes = 0.1f; // meters
      const float distance = clamp(g_settingsService.GetAppSettings().GetStandalone_VRMenuDistance(), 0.3f, 3.f);
      const float height = width * static_cast<float>(m_eyeHeight) / static_cast<float>(m_eyeWidth);
      // Upright panel in the forward direction of the table (the way the player faces it at the lockbar), wherever the head looks, so that
      // the player turns to the table, or moves, to read the menu. The scene orientation is the yaw of that direction (see the table
      // centering in RenderFrame: looking along -Z gives 0, turned left towards -X gives +90 degrees). While the cabinet is placed, the table
      // turns with the controllers: the message of the cabinet positioning mode stands in the direction the table had when it started.
      const float orientation = ANGTORAD(m_placing ? m_placementBefore.orientation : m_roomYaw);
      const vec3 forward(-sinf(orientation), 0.f, -cosf(orientation));
      const vec3 up(0.f, 1.f, 0.f);
      const vec3 right = CrossProduct(forward, up);
      vec3 center = head + forward * distance - up * belowEyes;
      if (inLobbyRoom)
      {
         // From the place where the player stands in the lobby rooms, the origin of the room (see steamframe/lobby-room/README.md), placed in the
         // reference space as SceneLayout does, at a fixed height above the floor which suits a seated and a standing player
         constexpr float centerHeight = 1.2f; // meters
         const vec3 origin = right * (-0.01f * m_roomOffset.x) + forward * (0.01f * (kVRLockbarToPlayfield + room.y)) + up * (0.01f * room.z);
         center = origin + forward * distance + up * centerHeight;
         PLOGI << std::format("Lobby menu placed at {:.2f},{:.2f},{:.2f} (reference space), {:.0f} degrees, the head at {:.2f},{:.2f},{:.2f}", center.x, center.y, center.z, m_roomYaw, head.x, head.y, head.z);
      }
      m_uiPanelRight = right * width;
      m_uiPanelDown = up * -height;
      m_uiPanelOrigin = center - m_uiPanelRight * 0.5f - m_uiPanelDown * 0.5f;
      m_uiPanelPlaced = true;
      m_uiPanelReplace = false;
   }

   // Upstream's view move actions, while the menu is open (OffsetUILayer): along the panel, vertically, and along its normal (front is towards the
   // player), until the panel is placed again. Upstream consumes them in UpdateUIPointer, which runs after this, for its own quad
   float rightCm, frontCm, upCm;
   {
      const std::lock_guard lock(m_uiLayerAdjustmentMutex);
      rightCm = m_pendingUILayerOffsetRightCm;
      frontCm = m_pendingUILayerOffsetFrontCm;
      upCm = m_pendingUILayerOffsetUpCm;
      m_pendingUILayerOffsetRightCm = m_pendingUILayerOffsetFrontCm = m_pendingUILayerOffsetUpCm = 0.f;
   }
   if (m_uiPanelPlaced && m_uiLayerInteractive && !m_menuPlacing && (rightCm != 0.f || frontCm != 0.f || upCm != 0.f))
   {
      const float width = m_uiPanelRight.Length();
      if (width > 0.f)
      {
         const vec3 right = m_uiPanelRight * (1.f / width), up(0.f, 1.f, 0.f), towardsPlayer = CrossProduct(right, up);
         m_uiPanelOrigin = m_uiPanelOrigin + right * (rightCm * 0.01f) + towardsPlayer * (frontCm * 0.01f) + up * (upCm * 0.01f);
      }
   }

   // Menu positioning mode, from upstream's controller positioning of its quad (ComputeUILayerGeometryFromControllers) but setting the size only:
   // the menu window stays where it is (at the menu distance, which the placement does not change, owner's choice), and its width follows the
   // horizontal span of the two controllers as the player sees it: the edges of the window line up with the controllers (the span over its
   // distance from the head, along the panel's normal, is the window width over the menu distance). The panel is scaled around the center of
   // the window, keeping its orientation. While a controller is not tracked, or the controllers are not in front of the player, the size stays
   if (m_menuPlacing && m_uiLayerInteractive && m_uiPanelPlaced)
   {
      const auto locate = [this, time](XrSpace space, vec3& position)
      {
         XrSpaceLocation location { XR_TYPE_SPACE_LOCATION };
         if (space == XR_NULL_HANDLE || xrLocateSpace(space, m_referenceSpace, time, &location) != XR_SUCCESS || !(location.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT))
            return false;
         position = vec3(location.pose.position.x, location.pose.position.y, location.pose.position.z);
         return true;
      };
      vec4 menu;
      {
         const std::lock_guard lock(m_uiMenuRectMutex);
         menu = m_uiMenuRect;
      }
      const float panelWidth = m_uiPanelRight.Length(), panelHeight = m_uiPanelDown.Length();
      const float menuWidth = menu.z - menu.x; // Fraction of the panel width
      vec3 left(0.f, 0.f, 0.f), right(0.f, 0.f, 0.f);
      bool tracked = panelWidth > 0.f && panelHeight > 0.f && menuWidth > 0.01f && locate(m_leftControllerSpace, left) && locate(m_rightControllerSpace, right);
      if (tracked)
      {
         const vec3 rightDir = m_uiPanelRight * (1.f / panelWidth), downDir = m_uiPanelDown * (1.f / panelHeight);
         const vec3 towardsPlayer = CrossProduct(rightDir, vec3(0.f, 1.f, 0.f));
         const float span = fabsf((right - left).Dot(rightDir)); // Along the panel
         const float handsDistance = -(((left + right) * 0.5f) - head).Dot(towardsPlayer);
         tracked = span > 0.01f && handsDistance > 0.1f;
         if (tracked)
         {
            const float menuDistance = clamp(g_settingsService.GetAppSettings().GetStandalone_VRMenuDistance(), 0.3f, 3.f);
            const float scale = clamp(span * menuDistance / (handsDistance * 2.8f * menuWidth), 0.25f, 2.f);
            const float width = 2.8f * scale;
            const float height = width * static_cast<float>(m_eyeHeight) / static_cast<float>(m_eyeWidth);
            const float cx = 0.5f * (menu.x + menu.z), cy = 0.5f * (menu.y + menu.w);
            const vec3 menuCenter = m_uiPanelOrigin + m_uiPanelRight * cx + m_uiPanelDown * cy;
            m_uiPanelRight = rightDir * width;
            m_uiPanelDown = downDir * height;
            m_uiPanelOrigin = menuCenter - m_uiPanelRight * cx - m_uiPanelDown * cy;
            m_menuPlacedScale = scale; // Saved when the placement is fixed (FinishMenuPlacement), the panel staying as it is
         }
      }
      m_menuPlacementTracked = tracked;
   }

   // Depth is not used (the shader outputs a constant depth, the UI being drawn over the scene), so near and far planes do not matter
   for (int eye = 0; eye < 2; eye++)
   {
      Matrix3D view, proj;
      XrPosef_ToMatrix3D(&view, &views[eye].pose);
      proj.SetPerspectiveFovRH(views[eye].fov.angleLeft, views[eye].fov.angleRight, views[eye].fov.angleDown, views[eye].fov.angleUp, 0.05f, 100.f);
      m_uiPanelViewProj[eye] = view * proj;
   }
}

void VRDevice::StartMenuPlacement()
{
   m_menuPlacementTracked = false;
   m_menuPlacing = true;
   PLOGI << "Menu positioning mode: started";
}

bool VRDevice::FinishMenuPlacement(float& scale)
{
   if (!m_menuPlacing || !m_menuPlacementTracked)
      return false;
   scale = m_menuPlacedScale;
   m_menuPlacing = false; // The caller saves the size; the panel already has it, and stays where it is
   PLOGI << std::format("Menu positioning mode: fixed, size {:.2f}", scale);
   return true;
}

// The panel as upstream's UI quad: its center, X along its width, Y up, Z its normal towards the viewer (rotation from these axes)
bool VRDevice::GetUIPanelPose(XrPosef& pose, float& width, float& height) const
{
   if (!m_uiPanelPlaced)
      return false;
   width = m_uiPanelRight.Length();
   height = m_uiPanelDown.Length();
   if (width <= 0.f || height <= 0.f)
      return false;
   const vec3 x = m_uiPanelRight * (1.f / width), y = m_uiPanelDown * (-1.f / height), z = CrossProduct(x, y);
   const vec3 center = m_uiPanelOrigin + m_uiPanelRight * 0.5f + m_uiPanelDown * 0.5f;
   pose.position = { center.x, center.y, center.z };
   // Rotation matrix (columns x, y, z) to quaternion
   const float trace = x.x + y.y + z.z;
   XrQuaternionf& q = pose.orientation;
   if (trace > 0.f)
   {
      const float s = 0.5f / sqrtf(trace + 1.f);
      q = { (y.z - z.y) * s, (z.x - x.z) * s, (x.y - y.x) * s, 0.25f / s };
   }
   else if (x.x > y.y && x.x > z.z)
   {
      const float s = 2.f * sqrtf(1.f + x.x - y.y - z.z);
      q = { 0.25f * s, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s };
   }
   else if (y.y > z.z)
   {
      const float s = 2.f * sqrtf(1.f + y.y - x.x - z.z);
      q = { (y.x + x.y) / s, 0.25f * s, (z.y + y.z) / s, (z.x - x.z) / s };
   }
   else
   {
      const float s = 2.f * sqrtf(1.f + z.z - x.x - y.y);
      q = { (z.x + x.z) / s, (z.y + y.z) / s, 0.25f * s, (x.y - y.x) / s };
   }
   return true;
}

float VRDevice::GetUIPointerThumbstickY(int hand) const
{
   if (m_xrInputHandler == nullptr || hand < 0 || hand > 1)
      return 0.f;
   return m_xrInputHandler->GetFloatState(hand == 0 ? "/user/hand/right/input/thumbstick/y" : "/user/hand/left/input/thumbstick/y");
}

bool VRDevice::GetUIPointerRayTransforms(Matrix3D (&quadToClip)[2]) const
{
   const UIPointer pointer = GetUIPointer();
   if (!pointer.valid || !pointer.onQuad)
      return false;
   // A flat ribbon from the controller to the pointed position, turned towards the head so that it is seen from its wide side
   constexpr float thickness = 0.006f; // meters, faded to the edges (Pointer.cpp)
   const vec3 rayStart(pointer.origin[0], pointer.origin[1], pointer.origin[2]);
   const vec3 along = vec3(pointer.hit[0], pointer.hit[1], pointer.hit[2]) - rayStart;
   vec3 across = CrossProduct(along, m_uiHeadPos - rayStart);
   if (across.LengthSquared() < 1e-10f)
      return false;
   across.Normalize();
   across = across * thickness;
   const vec3 start = rayStart - across * 0.5f;
   const Matrix3D quadToWorld(
      along.x, along.y, along.z, 0.f,
      across.x, across.y, across.z, 0.f,
      0.f, 0.f, 1.f, 0.f,
      start.x, start.y, start.z, 1.f);
   for (int eye = 0; eye < 2; eye++)
      quadToClip[eye] = quadToWorld * m_uiPanelViewProj[eye];
   return true;
}

bool VRDevice::GetUIPanelTransforms(float width, float height, Matrix3D (&pixelToClip)[2]) const
{
   if (!m_uiPanelPlaced)
      return false;
   // UI pixel to reference space: the panel origin, then its full width and height spread over the UI display size
   const vec3 dx = m_uiPanelRight * (1.f / width), dy = m_uiPanelDown * (1.f / height);
   const Matrix3D pixelToPanel(
      dx.x, dx.y, dx.z, 0.f,
      dy.x, dy.y, dy.z, 0.f,
      0.f, 0.f, 1.f, 0.f,
      m_uiPanelOrigin.x, m_uiPanelOrigin.y, m_uiPanelOrigin.z, 1.f);
   for (int eye = 0; eye < 2; eye++)
      pixelToClip[eye] = pixelToPanel * m_uiPanelViewProj[eye];
   return true;
}

// LiveUI member, called by LiveUI::EmitDrawListsOrtho: in VR, the UI is drawn on the panel, placed in front of the player each time the in-game
// UI opens. Sets the transforms of the panel when the UI is drawn on it.
bool LiveUI::PlaceOnVRPanel(Matrix3D (&matView)[2])
{
   const ImGuiIO &io = ImGui::GetIO();
   const float right = (m_rotate == 1 || m_rotate == 3) ? io.DisplaySize.y : io.DisplaySize.x;
   const float bottom = (m_rotate == 1 || m_rotate == 3) ? io.DisplaySize.x : io.DisplaySize.y;
   bool onVRPanel = false;
   if (m_player->m_vrDevice && m_rd->m_nEyes == 2)
   {
      // The panel is placed again when the menu opens, as upstream anchors its UI quad (VRDevice::SetShowUILayer, see UpdateUIPanel)
      if (m_inGameUI.IsOpened() && !m_vrInGameUIWasOpened)
         m_player->m_vrDevice->CancelCabinetPlacement(); // Opening the menu cancels the cabinet positioning mode (src/steamframe/CabinetPlacement.cpp)
      else if (!m_inGameUI.IsOpened() && m_vrInGameUIWasOpened)
         m_player->m_vrDevice->CancelMenuPlacement(); // and closing it the menu positioning mode (src/steamframe/vrui/Panel.cpp)
      m_vrInGameUIWasOpened = m_inGameUI.IsOpened();
      // With the in-game UI closed, the panel stays in front of the head, so that a new notification appears in the middle of the view; it then
      // stays there in the room until it disappears, the panel following the head again for the next one
      const unsigned int notification = m_notificationOverlay.GetNewestId();
      // While the cabinet is placed, the panel stands in the room as the loading message, in the table's forward direction, placed when it starts
      const bool placingCabinet = m_player->m_vrDevice->IsPlacingCabinet();
      if (placingCabinet && !m_vrPlacingCabinet)
         m_player->m_vrDevice->ReplaceUIPanel();
      m_vrPlacingCabinet = placingCabinet;
      m_player->m_vrDevice->SetUIPanelFollowsHead(!m_inGameUI.IsOpened() && !placingCabinet && (m_overlayOnGlass || notification == 0 || notification != m_vrNotificationPlaced));
      m_vrNotificationPlaced = notification;
      onVRPanel = m_player->m_vrDevice->GetUIPanelTransforms(right, bottom, matView);
   }
   m_drawnOnVRPanel = onVRPanel;
   return onVRPanel;
}

#endif
