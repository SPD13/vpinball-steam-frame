// license:GPLv3+

#include "AutomaticChoicesFile.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>

namespace VPX::AutomaticChoices
{

// Raised when the renderer gets so much faster that the tables should decide again
static constexpr int kVersion = 1;

static constexpr std::pair<const char*, bool Choices::*> kNames[] = {
   { "extraMirrorsOff", &Choices::extraMirrorsOff },
   { "roomReflectionOff", &Choices::roomReflectionOff },
   { "reflectionQualityReduced", &Choices::reflectionQualityReduced },
   { "foveatedAntialiasing", &Choices::foveatedAntialiasing },
};

std::optional<Choices> Read(const std::filesystem::path& path, const Conditions& conditions, std::string& why)
{
   why.clear();
   std::ifstream file(path);
   if (!file)
      return std::nullopt;
   try
   {
      const nlohmann::json json = nlohmann::json::parse(file);
      if (json.at("version").get<int>() != kVersion)
      {
         why = "version";
         return std::nullopt;
      }
      const nlohmann::json& saved = json.at("conditions");
      for (const auto& [name, value] : conditions)
         if (const auto it = saved.find(name); it == saved.end() || it->get<std::string>() != value)
         {
            why = name;
            return std::nullopt;
         }
      for (const auto& item : saved.items()) // One that is no more, like an option of the table
         if (std::none_of(conditions.begin(), conditions.end(), [&item](const auto& condition) { return condition.first == item.key(); }))
         {
            why = item.key();
            return std::nullopt;
         }
      Choices choices;
      for (const auto& [name, member] : kNames)
         choices.*member = json.at("choices").value(name, false);
      return choices;
   }
   catch (const std::exception&) // Not a valid file: the table decides again, and replaces it
   {
      return std::nullopt;
   }
}

bool Write(const std::filesystem::path& path, const Conditions& conditions, const Choices& choices)
{
   std::error_code ec;
   if (!choices.Any())
   {
      std::filesystem::remove(path, ec);
      return !ec;
   }
   nlohmann::ordered_json json = { { "version", kVersion }, { "choices", nlohmann::ordered_json::object() }, { "conditions", nlohmann::ordered_json::object() } };
   for (const auto& [name, member] : kNames)
      json["choices"][name] = choices.*member;
   for (const auto& [name, value] : conditions)
      json["conditions"][name] = value;
   // Written, then renamed: never left truncated
   std::filesystem::path temp = path;
   temp += ".tmp";
   {
      std::ofstream file(temp, std::ios::trunc);
      file << json.dump(2, ' ', false, nlohmann::ordered_json::error_handler_t::replace) << '\n';
      file.close();
      if (!file)
      {
         std::filesystem::remove(temp, ec);
         return false;
      }
   }
   std::filesystem::rename(temp, path, ec);
   return !ec;
}

}
