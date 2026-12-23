#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <system_error>
#include <vector>

#include "common/config/core_config_types.h"
#include "common/conversion/text_converter.h"

namespace {

void Expect(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "Assertion failed: " << message << '\n';
    std::abort();
  }
}

void TestDisabledAndEmptyPassthrough() {
  CoreConfig::Conversion cfg;
  cfg.engine = "none";
  cfg.profile = "s2hk";

  const auto res = vinput::conversion::ConvertText("简体中文", cfg);
  Expect(!res.converted, "Disabled conversion must not mark converted");
  Expect(res.warning.empty(), "Disabled conversion must not emit warning");
  Expect(res.text == "简体中文", "Disabled conversion must preserve text");

  cfg.engine = "opencc";
  const auto empty_res = vinput::conversion::ConvertText("   ", cfg);
  Expect(!empty_res.converted, "Whitespace text must bypass conversion");
  Expect(empty_res.warning.empty(), "Whitespace text must not emit warning");
  Expect(empty_res.text == "   ", "Whitespace text must be preserved");
}

void TestInvalidProfileFallback() {
  CoreConfig::Conversion cfg;
  cfg.engine = "opencc";
  cfg.profile = "../bad";

  const auto res = vinput::conversion::ConvertText("简体中文", cfg);
  Expect(!res.converted, "Path traversal profile must not convert");
  Expect(!res.warning.empty(), "Path traversal profile must emit warning");
  Expect(res.text == "简体中文", "Failed conversion must preserve original text");
}

void TestDiscoverProfilesOrdering() {
  const auto temp_dir = std::filesystem::temp_directory_path() / "vinput_test_opencc_profiles";
  std::error_code ec;
  std::filesystem::remove_all(temp_dir, ec);
  std::filesystem::create_directories(temp_dir, ec);
  Expect(!ec, "Temp dir creation must succeed");

  for (const char* name : {"custom_z.json", "s2twp.json", "s2hk.json", "ignored.txt"}) {
    std::ofstream ofs(temp_dir / name);
    ofs << "{}";
  }

  const auto profiles = vinput::conversion::DiscoverOpenCcProfiles({temp_dir});
  std::filesystem::remove_all(temp_dir, ec);

  Expect(profiles.size() == 3, "Must discover exactly 3 .json profiles");
  Expect(profiles[0].id == "s2hk", "s2hk must appear first in curated order");
  Expect(profiles[1].id == "s2twp", "s2twp must appear second in curated order");
  Expect(profiles[2].id == "custom_z", "Custom profile must appear after curated profiles");
}

void TestLiveOpenCcIfInstalled() {
  if (vinput::conversion::FindExecutableInPath("opencc").empty()) {
    return;
  }

  const auto engines = vinput::conversion::DetectEngines();
  Expect(!engines.empty() && engines[0].id == "opencc" && engines[0].available,
         "OpenCC must be detected as available when in PATH");

  bool has_s2hk = false;
  for (const auto& p : engines[0].profiles) {
    if (p.id == "s2hk") {
      has_s2hk = true;
      break;
    }
  }
  if (!has_s2hk) {
    return;
  }

  CoreConfig::Conversion cfg;
  cfg.engine = "opencc";
  cfg.profile = "s2hk";

  const auto res = vinput::conversion::ConvertText("简体中文", cfg);
  Expect(res.converted, "Live OpenCC s2hk conversion must succeed");
  Expect(res.warning.empty(), "Live OpenCC s2hk conversion must not emit warning");
  Expect(res.text == "簡體中文", "Live OpenCC s2hk must convert Simplified to Traditional");
}

} // namespace

int main() {
  TestDisabledAndEmptyPassthrough();
  TestInvalidProfileFallback();
  TestDiscoverProfilesOrdering();
  TestLiveOpenCcIfInstalled();
  return 0;
}
