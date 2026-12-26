// license:GPLv3+

// TablePatch only depends on the standard library and md2, so these tests do not need the VPX application.

#include "doctest.h"

#include "../src/steamframe/TablePatch.h"

#include <filesystem>
#include <fstream>
#include <iterator>

using namespace VPinballLib;
namespace fs = std::filesystem;

namespace {

struct Files
{
   Files() { fs::create_directories(folder); }
   ~Files() { fs::remove_all(folder); }

   fs::path Make(const char* name, const std::string& content) const
   {
      std::ofstream(folder / name, std::ios::binary) << content;
      return folder / name;
   }

   // The original patched, or the error
   std::string Apply(const std::string& original, const std::string& patch) const
   {
      std::string error;
      const auto dif = TablePatch::Read(Make("patch.dif", patch), error);
      if (!dif || !dif->Write(Make("original", original), folder / "output", nullptr, error))
         return "error: " + error;
      std::ifstream file(folder / "output", std::ios::binary);
      return { std::istreambuf_iterator<char>(file), {} };
   }

   const fs::path folder = fs::temp_directory_path() / "vpx-test-table-patch";
};

const std::string MOD = "\xA7\xA6", INS = "\xA7\xA5", DEL = "\xA7\xA4", EQL = "\xA7\xA3", BKT = "\xA7\xA2";
std::string Length(int n) { return std::string(1, static_cast<char>(n - 1)); } // Up to 252

}

TEST_CASE("TablePatch: operations")
{
   const Files files;
   const std::string original = "0123456789";
   CHECK(files.Apply(original, EQL + Length(10)) == original);
   CHECK(files.Apply(original, EQL + Length(2) + MOD + "ab" + EQL + Length(6)) == "01ab456789");
   CHECK(files.Apply(original, EQL + Length(2) + INS + "ab" + EQL + Length(8)) == "01ab23456789");
   CHECK(files.Apply(original, EQL + Length(2) + DEL + Length(3) + EQL + Length(5)) == "0156789");
   CHECK(files.Apply(original, EQL + Length(5) + BKT + Length(3) + EQL + Length(2)) == "0123423");
   // Data without an operation is a MOD
   CHECK(files.Apply(original, "ab" + EQL + Length(3)) == "ab234");
}

TEST_CASE("TablePatch: escapes in the data")
{
   const Files files;
   CHECK(files.Apply("0123", EQL + Length(1) + INS + "a\xA7\xA7" "b") == "0a\xA7" "b");
   CHECK(files.Apply("0123", EQL + Length(1) + INS + "a\xA7" "b") == "0a\xA7" "b");
   CHECK(files.Apply("0123", EQL + Length(1) + INS + "a" + INS + "b") == "0a\xA7\xA5" "b");
}

TEST_CASE("TablePatch: already patched")
{
   const Files files;
   std::string error;
   const auto dif = TablePatch::Read(files.Make("patch.dif", EQL + Length(2) + INS + "ab" + EQL + Length(2)), error);
   REQUIRE(dif.has_value());
   const fs::path original = files.Make("original", "0123");
   CHECK(dif->IsPatched(original, files.Make("same", "01ab23")));
   CHECK_FALSE(dif->IsPatched(original, files.Make("other", "01ac23")));
   CHECK_FALSE(dif->IsPatched(original, files.Make("longer", "01ab234")));
   CHECK_FALSE(dif->IsPatched(original, files.folder / "missing"));
}

TEST_CASE("TablePatch: long lengths")
{
   const Files files;
   std::string original;
   for (int i = 0; i < 70000; i++)
      original += static_cast<char>(i * 7);
   CHECK(files.Apply(original, EQL + "\xFC" + '\x07') == original.substr(0, 260));
   CHECK(files.Apply(original, EQL + "\xFD\x03\xE8") == original.substr(0, 1000));
   CHECK(files.Apply(original, EQL + "\xFE" + std::string("\0\1\x11\x70", 4)) == original);
}

TEST_CASE("TablePatch: files that are refused")
{
   const Files files;
   const std::string damaged = "error: The patch is damaged or incomplete: download it again.";
   CHECK(files.Apply("0123", "--- a.txt\n+++ b.txt\n").starts_with("error: This is not a table patch"));
   CHECK(files.Apply("0123", "").starts_with("error: This is not a table patch"));
   CHECK(files.Apply("0123", EQL + Length(2) + EQL) == damaged); // Cut in a length
   CHECK(files.Apply("0123", EQL + Length(2) + BKT + Length(3)) == damaged); // Before the start of the original
   CHECK(files.Apply("0123", EQL + Length(9)) == "error: The original table cannot be read."); // Shorter original
}

TEST_CASE("IsValidTable: other files")
{
   const Files files;
   CHECK_FALSE(IsValidTable(files.Make("text", std::string(5000, 'a'))));
   CHECK_FALSE(IsValidTable(files.Make("header", "\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1" + std::string(5000, '\xFF'))));
   CHECK_FALSE(IsValidTable(files.folder / "missing"));
}
