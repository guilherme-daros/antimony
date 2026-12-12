#include <iostream>

#include "logger/Logger.hpp"

using namespace sb::logger::literals;
using Output = sb::logger::Sink<sb::logger::Binary>;
using DeferLogger = sb::logger::Logger<"DeferApp", Output>;

int main() {
  DeferLogger::logging_level = sb::logger::Level::Debug;

  SB_LOG(DeferLogger, Info) << "Deferred log entry string "_d << 100;
  SB_LOG(DeferLogger, Warning) << "Deferred warning message "_d << 3.14159;

  return 0;
}
