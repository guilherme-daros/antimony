#include <iostream>

#include "logger/Logger.hpp"
#include "logger/config/Defer.hpp"
#include "logger/config/Output.hpp"

namespace cfg {
 using Defer = sb::logger::config::Defer;
 using Console = sb::logger::config::Console;
}

using namespace sb::logger::literals;
using DeferLogger = sb::logger::Logger<"DeferApp", cfg::Defer, cfg::Console>;

int main() {
  DeferLogger::logging_level = sb::logger::Level::Debug;

  SB_LOG(DeferLogger, Info) << "Deferred log entry string "_d << 100;
  SB_LOG(DeferLogger, Warning) << "Deferred warning message "_d << 3.14159;

  return 0;
}
