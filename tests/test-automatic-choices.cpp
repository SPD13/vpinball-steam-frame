// license:GPLv3+

// The file of the automatic choices only depends on the standard library and nlohmann::json, so these tests do not need the VPX application.
// Build alone: clang++ -std=c++20 -DDOCTEST_CONFIG_IMPLEMENT_WITH_MAIN -Ithird-party/include tests/test-automatic-choices.cpp src/steamframe/AutomaticChoicesFile.cpp

#ifndef _WIN32

#include "doctest.h"

#include "../src/steamframe/AutomaticChoicesFile.h"

#include <fstream>
#include <unistd.h>

using namespace VPX::AutomaticChoices;
namespace fs = std::filesystem;

namespace
{
struct TempFolder
{
   fs::path path = fs::temp_directory_path() / ("vpx-automatic-choices-" + std::to_string(getpid()));
   TempFolder() { fs::create_directories(path); }
   ~TempFolder() { fs::remove_all(path); }
};
}

TEST_CASE("Automatic choices: remembered while the conditions are the same")
{
   const TempFolder folder;
   const fs::path file = folder.path / "automatic-choices.json";
   const Conditions conditions = { { "table file", "123 456" }, { "Player_PFReflection", "6" }, { "option VR Room", "1" } };
   Choices choices;
   choices.reflectionQualityReduced = true;
   std::string why;

   CHECK_FALSE(Read(file, conditions, why).has_value()); // First play
   CHECK(why.empty());

   REQUIRE(Write(file, conditions, choices));
   CHECK_FALSE(fs::exists(folder.path / "automatic-choices.json.tmp"));
   auto read = Read(file, conditions, why);
   REQUIRE(read.has_value());
   CHECK(*read == choices);

   SUBCASE("each choice is kept on its own")
   {
      for (bool Choices::*member : { &Choices::extraMirrorsOff, &Choices::roomReflectionOff, &Choices::reflectionQualityReduced, &Choices::foveatedAntialiasing })
      {
         Choices one;
         one.*member = true;
         REQUIRE(Write(file, conditions, one));
         read = Read(file, conditions, why);
         REQUIRE(read.has_value());
         CHECK(*read == one);
      }
   }
   SUBCASE("a new version of the table, another setting, another option")
   {
      for (size_t i = 0; i < conditions.size(); i++)
      {
         Conditions changed = conditions;
         changed[i].second += "0";
         CHECK_FALSE(Read(file, changed, why).has_value());
         CHECK(why == conditions[i].first);
      }
      CHECK(Read(file, conditions, why).has_value()); // Still there when they are set back
   }
   SUBCASE("a condition more or less")
   {
      Conditions changed = conditions;
      changed.emplace_back("option Glass", "0");
      CHECK_FALSE(Read(file, changed, why).has_value());
      CHECK(why == "option Glass");
      changed = conditions;
      changed.pop_back();
      CHECK_FALSE(Read(file, changed, why).has_value());
      CHECK(why == "option VR Room");
   }
   SUBCASE("no choice left: forgotten")
   {
      REQUIRE(Write(file, conditions, {}));
      CHECK_FALSE(fs::exists(file));
      CHECK(Write(file, conditions, {})); // Nothing to delete
   }
   SUBCASE("a damaged file is ignored, then replaced")
   {
      for (const char* const text : { "", "{", "[]", "{\"version\":\"1\"}", "{\"version\":1}", "{\"version\":1,\"conditions\":{\"table file\":5}}" })
      {
         std::ofstream(file, std::ios::trunc) << text;
         CHECK_FALSE(Read(file, conditions, why).has_value());
      }
      REQUIRE(Write(file, conditions, choices));
      CHECK(Read(file, conditions, why).has_value());
   }
   SUBCASE("a folder that cannot be written") { CHECK_FALSE(Write(folder.path / "missing" / "automatic-choices.json", conditions, choices)); }
   SUBCASE("a text that is not UTF-8") { CHECK(Write(file, { { "option \xE9", "1" } }, choices)); }
}

#endif
