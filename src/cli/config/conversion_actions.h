#pragma once

#include <string>

#include "cli/utils/cli_context.h"
#include "cli/utils/formatter.h"

int RunConversionConfigShow(Formatter& fmt, const CliContext& ctx);
int RunConversionConfigSet(const std::string& engine, const std::string& profile, Formatter& fmt,
                           const CliContext& ctx);
