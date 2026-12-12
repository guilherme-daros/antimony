#include <gtest/gtest.h>
#include "logger/Logger.hpp"

TEST(DisableTest, DisabledLoggerCompilation) {
  using DisabledLogger = sb::logger::Logger<"DisabledDomain", sb::logger::NullSink>;

  DisabledLogger::logging_level = sb::logger::Level::Debug;  // still assignable, so call sites need no change

  // All stream operations should compile seamlessly and be no-ops
  DisabledLogger::Debug() << "Debug message " << 42;
  DisabledLogger::Info() << "Info message " << 3.14;
  DisabledLogger::Warning() << "Warning message " << "test";
  DisabledLogger::Error() << "Error message";

  SUCCEED();
}

TEST(DisableTest, MacroCompilesWhenDisabled) {
  using DisabledLogger = sb::logger::Logger<"DisabledMacro", sb::logger::NullSink>;
  SB_LOG(DisabledLogger, Info) << "ignored " << 1;
  SUCCEED();
}
