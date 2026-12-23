#include "common/conversion/text_converter.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fmt/printf.h>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

#include "common/i18n.h"
#include "common/utils/debug_log.h"
#include "common/utils/process_utils.h"
#include "common/utils/string_utils.h"

namespace vinput::conversion {

namespace {

constexpr int kOpenCcTimeoutMs = 2000;

struct CuratedProfile {
  std::string_view id;
  const char* label_key;
};

constexpr std::array<CuratedProfile, 14> kCuratedOpenCcProfiles = {{
    {"s2hk", N_("Simplified to Traditional (Hong Kong)")},
    {"s2hkp", N_("Simplified to Traditional (Hong Kong phrases)")},
    {"s2tw", N_("Simplified to Traditional (Taiwan)")},
    {"s2twp", N_("Simplified to Traditional (Taiwan phrases)")},
    {"s2t", N_("Simplified to Traditional (Standard)")},
    {"t2s", N_("Traditional to Simplified")},
    {"hk2s", N_("Traditional (Hong Kong) to Simplified")},
    {"hk2sp", N_("Traditional (Hong Kong phrases) to Simplified")},
    {"tw2s", N_("Traditional (Taiwan) to Simplified")},
    {"tw2sp", N_("Traditional (Taiwan phrases) to Simplified")},
    {"t2hk", N_("Traditional to Hong Kong Standard")},
    {"t2tw", N_("Traditional to Taiwan Standard")},
    {"hk2t", N_("Hong Kong Standard to Traditional")},
    {"tw2t", N_("Taiwan Standard to Traditional")},
}};

bool IsExecutableFile(const std::filesystem::path& path) {
  std::error_code ec;
  if (!std::filesystem::is_regular_file(path, ec) || ec) {
    return false;
  }
  return ::access(path.c_str(), X_OK) == 0;
}

std::string ResolveOpenCcConfigArg(std::string_view profile) {
  std::string arg(profile);
  if (!std::string_view(arg).ends_with(".json")) {
    arg += ".json";
  }
  return arg;
}

} // namespace

bool IsSafeProfileName(std::string_view profile) noexcept {
  if (profile.empty()) {
    return false;
  }
  if (profile.find('/') != std::string_view::npos || profile.find('\\') != std::string_view::npos ||
      profile.find("..") != std::string_view::npos) {
    return false;
  }
  return true;
}

std::string FindExecutableInPath(std::string_view name) {
  if (name.empty()) {
    return {};
  }

  std::vector<std::filesystem::path> dirs;
  if (const char* path_env = std::getenv("PATH"); path_env != nullptr && *path_env != '\0') {
    std::string_view remaining(path_env);
    while (!remaining.empty()) {
      const std::size_t sep = remaining.find(':');
      const std::string_view entry =
          (sep == std::string_view::npos) ? remaining : remaining.substr(0, sep);
      if (!entry.empty()) {
        dirs.emplace_back(entry);
      }
      if (sep == std::string_view::npos) {
        break;
      }
      remaining.remove_prefix(sep + 1);
    }
  } else {
    dirs = {"/usr/local/bin", "/usr/bin", "/bin", "/usr/sbin"};
  }

  for (const auto& dir : dirs) {
    const auto candidate = dir / std::string(name);
    if (IsExecutableFile(candidate)) {
      return candidate.string();
    }
  }
  return {};
}

std::vector<std::filesystem::path> DefaultOpenCcSearchDirs() {
  std::vector<std::filesystem::path> dirs;
  if (const char* env_dir = std::getenv("OPENCC_DATA_PATH");
      env_dir != nullptr && *env_dir != '\0') {
    dirs.emplace_back(env_dir);
  }
  dirs.emplace_back("/usr/share/opencc");
  dirs.emplace_back("/usr/local/share/opencc");
  return dirs;
}

std::vector<ProfileInfo>
DiscoverOpenCcProfiles(const std::vector<std::filesystem::path>& search_dirs) {
  std::set<std::string> found_ids;
  for (const auto& dir : search_dirs) {
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec) || ec) {
      continue;
    }
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
      if (ec) {
        break;
      }
      if (!entry.is_regular_file(ec) || ec) {
        continue;
      }
      const auto path = entry.path();
      if (path.extension() != ".json") {
        continue;
      }
      const std::string stem = path.stem().string();
      if (IsSafeProfileName(stem)) {
        found_ids.insert(stem);
      }
    }
  }

  std::vector<ProfileInfo> profiles;
  profiles.reserve(found_ids.size());

  std::set<std::string> emitted;
  for (const auto& curated : kCuratedOpenCcProfiles) {
    const std::string id(curated.id);
    if (found_ids.contains(id) && emitted.insert(id).second) {
      profiles.push_back(ProfileInfo{.id = id, .label = _(curated.label_key)});
    }
  }

  for (const auto& id : found_ids) {
    if (emitted.insert(id).second) {
      profiles.push_back(ProfileInfo{.id = id, .label = id});
    }
  }

  return profiles;
}

std::vector<EngineInfo> DetectEngines() {
  EngineInfo opencc;
  opencc.id = std::string(kEngineOpenCc);
  opencc.label = "OpenCC";
  opencc.binary_path = FindExecutableInPath("opencc");
  opencc.available = !opencc.binary_path.empty();
  opencc.install_hint =
      _("Install the opencc package (e.g. pacman -S opencc or apt install opencc) to enable.");
  if (opencc.available) {
    opencc.profiles = DiscoverOpenCcProfiles(DefaultOpenCcSearchDirs());
  }
  return {std::move(opencc)};
}

ConvertResult ConvertText(std::string_view text, const CoreConfig::Conversion& config) {
  ConvertResult out;
  out.text = std::string(text);

  if (text.empty() || vinput::str::Trim(text).empty()) {
    return out;
  }

  if (config.engine.empty() || config.engine == kEngineNone) {
    return out;
  }

  if (config.engine != kEngineOpenCc) {
    out.warning = fmt::sprintf(_("Unknown conversion engine '%s'."), config.engine);
    VLOG_WARN("{}", out.warning);
    return out;
  }

  if (!IsSafeProfileName(config.profile)) {
    out.warning = fmt::sprintf(_("Invalid OpenCC profile '%s'."), config.profile);
    VLOG_WARN("{}", out.warning);
    return out;
  }

  const std::string binary = FindExecutableInPath("opencc");
  if (binary.empty()) {
    out.warning = _("OpenCC binary not found in PATH; keeping original text.");
    VLOG_WARN("{}", out.warning);
    return out;
  }

  vinput::process::CommandSpec spec;
  spec.command = binary;
  spec.args = {"-c", ResolveOpenCcConfigArg(config.profile)};
  spec.timeout_ms = kOpenCcTimeoutMs;

  auto result = vinput::process::Run(spec, std::as_bytes(std::span(text)));
  if (result.launch_failed) {
    out.warning = _("Failed to start OpenCC; keeping original text.");
    VLOG_WARN("{}", out.warning);
    return out;
  }
  if (result.timed_out) {
    out.warning = _("OpenCC timed out; keeping original text.");
    VLOG_WARN("{}", out.warning);
    return out;
  }
  if (result.exit_code != 0) {
    out.warning =
        fmt::sprintf(_("OpenCC exited with code %d for profile '%s'; keeping original text."),
                     result.exit_code, config.profile);
    VLOG_WARN("{} stderr={}", out.warning, vinput::str::Trim(result.stderr_text));
    return out;
  }

  std::string converted = std::move(result.stdout_text);
  if (!text.ends_with('\n') && converted.ends_with('\n')) {
    converted.pop_back();
    if (!text.ends_with('\r') && converted.ends_with('\r')) {
      converted.pop_back();
    }
  }

  if (converted.empty()) {
    out.warning = _("OpenCC returned empty output; keeping original text.");
    VLOG_WARN("{}", out.warning);
    return out;
  }

  out.text = std::move(converted);
  out.converted = true;
  return out;
}

} // namespace vinput::conversion
