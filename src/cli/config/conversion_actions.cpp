#include "cli/config/conversion_actions.h"

#include <fmt/printf.h>
#include <glaze/json/json_t.hpp>
#include <string>
#include <utility>
#include <vector>

#include "common/config/core_config.h"
#include "common/config/core_config_types.h"
#include "common/conversion/text_converter.h"
#include "common/i18n.h"

#include "cli/utils/cli_context.h"
#include "cli/utils/cli_helpers.h"
#include "cli/utils/formatter.h"

int RunConversionConfigShow(Formatter& fmt, const CliContext& ctx) {
  const CoreConfig config = LoadCoreConfig();
  const auto engines = vinput::conversion::DetectEngines();

  if (ctx.json_output) {
    glz::json_t::array_t engine_arr;
    engine_arr.reserve(engines.size());
    for (const auto& engine : engines) {
      glz::json_t::array_t prof_arr;
      prof_arr.reserve(engine.profiles.size());
      for (const auto& p : engine.profiles) {
        prof_arr.emplace_back(glz::json_t{{"id", p.id}, {"label", p.label}});
      }
      engine_arr.emplace_back(glz::json_t{
          {"id", engine.id},
          {"label", engine.label},
          {"available", engine.available},
          {"binary_path", engine.binary_path},
          {"profiles", std::move(prof_arr)},
      });
    }
    glz::json_t root = {
        {"engine", config.conversion.engine},
        {"profile", config.conversion.profile},
        {"detected_engines", std::move(engine_arr)},
    };
    fmt.PrintJson(root);
    return 0;
  }

  fmt.PrintInfo(::fmt::sprintf(_("Active conversion engine: %s"), config.conversion.engine));
  if (!config.conversion.profile.empty()) {
    fmt.PrintInfo(::fmt::sprintf(_("Active conversion profile: %s"), config.conversion.profile));
  }

  const std::vector<std::string> headers = {_("ENGINE"), _("STATUS"), _("BINARY"), _("PROFILES")};
  std::vector<std::vector<std::string>> rows;
  rows.reserve(engines.size());
  for (const auto& engine : engines) {
    rows.push_back({
        engine.id,
        engine.available ? _("Available") : _("Not installed"),
        engine.binary_path.empty() ? "-" : engine.binary_path,
        std::to_string(engine.profiles.size()),
    });
  }
  fmt.PrintTable(headers, rows);
  return 0;
}

int RunConversionConfigSet(const std::string& engine, const std::string& profile, Formatter& fmt,
                           const CliContext& ctx) {
  (void)ctx;
  CoreConfig config = LoadCoreConfig();
  config.conversion.engine = engine;
  if (!profile.empty()) {
    config.conversion.profile = profile;
  } else if (engine == vinput::conversion::kEngineOpenCc && config.conversion.profile.empty()) {
    config.conversion.profile = std::string(vinput::conversion::kDefaultOpenCcProfile);
  }

  NormalizeCoreConfig(&config);
  std::string err;
  if (!ValidateCoreConfig(config, &err)) {
    fmt.PrintError(err);
    return 1;
  }

  if (config.conversion.engine == vinput::conversion::kEngineOpenCc &&
      vinput::conversion::FindExecutableInPath("opencc").empty()) {
    fmt.PrintWarning(
        _("OpenCC binary was not found in PATH. Saving config anyway; install opencc to activate."));
  }

  if (!SaveConfigOrFail(config, fmt)) {
    return 1;
  }

  if (config.conversion.engine == vinput::conversion::kEngineNone) {
    fmt.PrintSuccess(_("Text conversion disabled. Restart daemon to apply changes."));
  } else {
    fmt.PrintSuccess(::fmt::sprintf(
        _("Text conversion set to engine '%s' (profile '%s'). Restart daemon to apply changes."),
        config.conversion.engine, config.conversion.profile));
  }
  return 0;
}
