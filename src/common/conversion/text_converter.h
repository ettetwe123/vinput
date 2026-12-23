#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "common/config/core_config_types.h"

namespace vinput::conversion {

inline constexpr std::string_view kEngineNone = "none";
inline constexpr std::string_view kEngineOpenCc = "opencc";
inline constexpr std::string_view kDefaultOpenCcProfile = "s2hk";

struct ProfileInfo {
  std::string id;
  std::string label;
};

struct EngineInfo {
  std::string id;
  std::string label;
  bool available = false;
  std::string binary_path;
  std::string install_hint;
  std::vector<ProfileInfo> profiles;
};

struct ConvertResult {
  std::string text;
  std::string warning;
  bool converted = false;
};

[[nodiscard]] bool IsSafeProfileName(std::string_view profile) noexcept;
[[nodiscard]] std::string FindExecutableInPath(std::string_view name);
[[nodiscard]] std::vector<std::filesystem::path> DefaultOpenCcSearchDirs();
[[nodiscard]] std::vector<ProfileInfo>
DiscoverOpenCcProfiles(const std::vector<std::filesystem::path>& search_dirs);
[[nodiscard]] std::vector<EngineInfo> DetectEngines();
[[nodiscard]] ConvertResult ConvertText(std::string_view text,
                                        const CoreConfig::Conversion& config);

} // namespace vinput::conversion
