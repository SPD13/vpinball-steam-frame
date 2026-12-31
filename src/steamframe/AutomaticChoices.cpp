// license:GPLv3+

#include "core/stdafx.h"
#include "AutomaticChoices.h"
#include "AutomaticChoicesFile.h"

#include "core/FileLocator.h"
#include "core/VPApp.h"
#include "core/player.h"
#include "parts/pintable.h"
#include "renderer/Renderer.h"
#include "renderer/VRDevice.h"
#include "Reflections.h"

namespace VPX::AutomaticChoices
{

#if defined(ENABLE_XR)

static const PinTable* s_table = nullptr; // The table followed, nullptr for none (outside VR, the lobby)
static Choices s_known; // As remembered at the start, then as last saved

static Choices GetCurrent(const Player* player)
{
   Choices choices;
   choices.extraMirrorsOff = Reflections::IsExtraMirrorsAutoOff();
   choices.roomReflectionOff = Reflections::IsRoomReflectionAutoOff();
   choices.reflectionQualityReduced = Reflections::IsQualityReduced();
   choices.foveatedAntialiasing = player->m_vrDevice->IsFoveateAntialiasingAutoOn();
   return choices;
}

static Conditions GetConditions(const Player* player)
{
   const PinTable* const table = player->m_ptable;
   Conditions conditions;
   std::error_code ec;
   const auto size = std::filesystem::file_size(table->m_filename, ec);
   const auto time = std::filesystem::last_write_time(table->m_filename, ec).time_since_epoch().count();
   conditions.emplace_back("table file", std::format("{} {}", size, time));
   conditions.emplace_back("eye size", std::format("{}x{}", player->m_vrDevice->GetEyeWidth(), player->m_vrDevice->GetEyeHeight()));

   // The settings the GPU time depends on, with the value this table uses
   const Settings& settings = table->GetSettings();
   const auto add = [&conditions](const char* name, auto value) { conditions.emplace_back(name, std::format("{}", value)); };
   #define ADD_SETTING(name) add(#name, settings.Get##name())
   ADD_SETTING(PlayerVR_RenderResolution);
   ADD_SETTING(PlayerVR_DisplayRefreshRate);
   ADD_SETTING(PlayerVR_DynamicResolution);
   ADD_SETTING(PlayerVR_DynamicResolutionTarget);
   ADD_SETTING(PlayerVR_Foveation);
   ADD_SETTING(PlayerVR_FoveationEyeTracked);
   ADD_SETTING(PlayerVR_FoveateTonemapping);
   ADD_SETTING(PlayerVR_FoveateAntialiasing);
   ADD_SETTING(Player_SimplifyMeshes);
   ADD_SETTING(Player_SimplifyMeshesError);
   ADD_SETTING(Player_TileLevels);
   ADD_SETTING(Player_LightMapPruning);
   ADD_SETTING(Player_CompactSceneBuffer);
   ADD_SETTING(Player_PFReflection);
   ADD_SETTING(Player_ExtraMirrors);
   ADD_SETTING(Player_RoomReflection);
   ADD_SETTING(Player_ReflectionSize);
   ADD_SETTING(Player_SimplifiedReflections);
   ADD_SETTING(Player_AAFactor);
   ADD_SETTING(Player_MSAASamples);
   ADD_SETTING(Player_FXAA);
   ADD_SETTING(Player_Sharpen);
   add("Player_SSRefl", Renderer::GetSSReflSetting(settings, true)); // Off in VR unless set, whatever the default of the setting
   ADD_SETTING(Player_DisableAO);
   ADD_SETTING(Player_DynamicAO);
   ADD_SETTING(Player_ForceBloomOff);
   #undef ADD_SETTING

   // The options of the table's script, at the value being played: one may choose the VR room
   for (const PinTable::TableOption& option : table->GetOptions())
      if (const auto* const property = Settings::GetRegistry().GetProperty(option.id); property)
         conditions.emplace_back("option " + property->m_propId, std::format("{}", option.value));
   return conditions;
}

static std::filesystem::path GetPath(const PinTable* table, bool forWriting)
{
   const std::filesystem::path folder = g_app->m_fileLocator.GetTablePath(table, FileLocator::TableSubFolder::Cache, forWriting);
   return folder.empty() ? folder : folder / "automatic-choices.json";
}

static string GetText(const Choices& choices)
{
   string text;
   const auto add = [&text](bool made, const char* name)
   {
      if (made)
         text += (text.empty() ? ""s : ", "s) + name;
   };
   add(choices.extraMirrorsOff, "extra mirrors off");
   add(choices.roomReflectionOff, "room reflection off");
   add(choices.reflectionQualityReduced, "reflection quality Balls Only");
   add(choices.foveatedAntialiasing, "foveated anti-aliasing on");
   return text.empty() ? "none"s : text;
}

void OnTableStart(Player* player)
{
   s_table = nullptr;
   s_known = {};
   if (player->m_isLobby || player->m_playMode != Player::PlayMode::Play || player->m_vrDevice == nullptr)
      return;
   s_table = player->m_ptable;
   s_known = GetCurrent(player); // Nothing yet
   string why;
   const std::optional<Choices> saved = Read(GetPath(s_table, false), GetConditions(player), why);
   if (!saved)
   {
      if (!why.empty())
         PLOGI << "Automatic settings: what they decided for this table is not used, as it changed since (" << why << ')';
      return;
   }
   Reflections::Remember(saved->extraMirrorsOff, saved->roomReflectionOff, saved->reflectionQualityReduced);
   if (saved->foveatedAntialiasing)
      player->m_vrDevice->RememberFoveateAntialiasingAutoOn();
   s_known = GetCurrent(player);
   PLOGI << "Automatic settings: remembered from an earlier play of this table: " << GetText(s_known);
}

void Update(const Player* player)
{
   if (s_table == nullptr || player->m_ptable != s_table)
      return;
   const Choices choices = GetCurrent(player);
   if (choices == s_known)
      return;
   s_known = choices; // Also when it cannot be saved: not tried again each frame
   const std::filesystem::path path = GetPath(s_table, true);
   if (path.empty() || !Write(path, GetConditions(player), choices))
      PLOGE << "Automatic settings: what they decided for this table could not be saved";
   else
      PLOGI << "Automatic settings: saved for the next plays of this table: " << GetText(choices);
}

#else

void OnTableStart(Player*) { }
void Update(const Player*) { }

#endif

}
