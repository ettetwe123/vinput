#include <CLI/CLI.hpp>
#include <memory>
#include <string>

#include "common/i18n.h"

#include "cli/config/action.h"
#include "cli/config/conversion_actions.h"
#include "cli/config/register.h"
#include "cli/utils/cli_context.h"
#include "cli/utils/formatter.h"

namespace vinput::cli::config {

void RegisterConversionCommands(CLI::App& app, CliAction* action) {
  auto* conv = app.add_subcommand("conversion", _("Manage post-processing text conversion"));
  conv->alias("conv");
  conv->require_subcommand(1);

  auto* show = conv->add_subcommand("show", _("Show conversion settings and detected engines"));
  show->callback([action]() {
    *action = [](Formatter& fmt, const CliContext& ctx) {
      return RunConversionConfigShow(fmt, ctx);
    };
  });

  auto engine = std::make_shared<std::string>();
  auto profile = std::make_shared<std::string>();
  auto* set = conv->add_subcommand("set", _("Set conversion engine and profile"));
  set->add_option("--engine,-e", *engine, _("Conversion engine ('none' or 'opencc')"))->required();
  set->add_option("--profile,-p", *profile, _("Engine profile (e.g. 's2hk', 's2hkp', 's2twp')"));
  set->callback([action, engine, profile]() {
    *action = [engine, profile](Formatter& fmt, const CliContext& ctx) {
      return RunConversionConfigSet(*engine, *profile, fmt, ctx);
    };
  });
}

} // namespace vinput::cli::config
