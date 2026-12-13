#include <ostream>
#include "event/Listen.hpp"
#include "logger/Logger.hpp"
#include "system/SignalManager.hpp"

namespace {
using AppLogger = sb::logger::Logger<"SignalApp">;
}  // namespace

class ObjectA : public sb::event::Listen<sb::system::Signal::SIGINT> {
 public:
  void onSIGINT() override { LogA::Info() << "Received " << static_cast<int>(sb::system::Signal::SIGINT::I); }

 private:
  using LogA = sb::logger::Logger<"LogA">;
};

int main() {
  AppLogger::logging_level = sb::logger::Level::Debug;
  auto res = sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGINT);
  if (!res) {
    AppLogger::Error() << "Failed to enable signal: " << res.error();
    return 1;
  }

  AppLogger::Debug() << "Creating ObjectA";
  sb::event::Listening<ObjectA> a;

  AppLogger::Debug() << "Halting MainThread";
  std::cin.get();
  a.Wait();
  return 0;
}
