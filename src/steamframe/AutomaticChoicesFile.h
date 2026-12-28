// license:GPLv3+

#pragma once

// Steam Frame Edition: the file of the automatic choices of a table (see AutomaticChoices.h). Only depends on the standard library and nlohmann::json,
// so that it is tested without the VPX application (tests/test-automatic-choices.cpp).

#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace VPX::AutomaticChoices
{

// What the automatic settings decided for a table: each one true once the table could not hold its full resolution
struct Choices
{
   bool extraMirrorsOff = false;
   bool roomReflectionOff = false;
   bool reflectionQualityReduced = false;
   bool foveatedAntialiasing = false;

   bool operator==(const Choices&) const = default;
   bool Any() const { return *this != Choices(); }
};

// What the choices were made with, by name (the table's file, the settings, the options of the table): they only hold while all of it is the same
using Conditions = std::vector<std::pair<std::string, std::string>>;

// The choices saved, when they were made with the same conditions. Otherwise, 'why' tells the first one that differs (empty: no file, or not a valid one)
std::optional<Choices> Read(const std::filesystem::path& path, const Conditions& conditions, std::string& why);
// Replaces the file, or deletes it when there is no choice. False when it could not be written
bool Write(const std::filesystem::path& path, const Conditions& conditions, const Choices& choices);

}
