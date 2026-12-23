#include <cstdlib>
#include <iostream>
#include <string>

#include "common/config/core_config.h"
#include "common/config/core_config_types.h"

namespace {

void Expect(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "Assertion failed: " << message << '\n';
    std::abort();
  }
}

void TestDefaultAndLegacyJson() {
  const std::string legacy = R"({
    "version": ">=3.0.0",
    "global": { "capture_device": "default" },
    "scenes": {
      "active_scene": "__raw__",
      "definitions": [
        { "id": "__raw__", "label": "__label_raw__", "count": 0 },
        { "id": "__command__", "label": "__label_command__" }
      ]
    }
  })";

  CoreConfig cfg;
  std::string err;
  Expect(CoreConfigFromJson(legacy, &cfg, &err), "Legacy JSON must parse");
  NormalizeCoreConfig(&cfg);
  Expect(cfg.conversion.engine == "none", "Missing conversion section must default to none");
  Expect(cfg.conversion.profile.empty(), "Missing conversion profile must default to empty");
  Expect(ValidateCoreConfig(cfg, &err), "Default conversion config must validate");
}

void TestRoundTripOpenCc() {
  CoreConfig cfg;
  NormalizeCoreConfig(&cfg);
  cfg.conversion.engine = "OpenCC ";
  cfg.conversion.profile = " s2hk ";
  NormalizeCoreConfig(&cfg);

  Expect(cfg.conversion.engine == "opencc", "Engine must be lowercased and trimmed");
  Expect(cfg.conversion.profile == "s2hk", "Profile must be trimmed");

  std::string err;
  Expect(ValidateCoreConfig(cfg, &err), "Valid opencc config must validate");

  const std::string json = CoreConfigToJson(cfg);
  CoreConfig parsed;
  Expect(CoreConfigFromJson(json, &parsed, &err), "Serialized config must parse");
  Expect(parsed.conversion.engine == "opencc", "Round-tripped engine must match");
  Expect(parsed.conversion.profile == "s2hk", "Round-tripped profile must match");
}

void TestValidationRejectsBadConversion() {
  CoreConfig cfg;
  NormalizeCoreConfig(&cfg);
  std::string err;

  cfg.conversion.engine = "unknown_engine";
  Expect(!ValidateCoreConfig(cfg, &err), "Unknown conversion engine must fail validation");

  cfg.conversion.engine = "opencc";
  cfg.conversion.profile = "";
  Expect(!ValidateCoreConfig(cfg, &err), "Empty opencc profile must fail validation");

  cfg.conversion.profile = "../../etc/passwd";
  Expect(!ValidateCoreConfig(cfg, &err), "Path traversal profile must fail validation");

  cfg.conversion.profile = "dir/s2hk";
  Expect(!ValidateCoreConfig(cfg, &err), "Slash in profile must fail validation");
}

} // namespace

int main() {
  TestDefaultAndLegacyJson();
  TestRoundTripOpenCc();
  TestValidationRejectsBadConversion();
  return 0;
}
