#include <iostream>

#include "logger/Logger.hpp"

namespace {
using Logger = sb::logger::Logger<"Test", sb::logger::NullSink>;
// using Logger = sb::logger::Logger<"Test">;
}  // namespace

int main() {
  Logger::Info() << "This should not be printed";
  std::cout << "This should be printed";
  return 0;
}
