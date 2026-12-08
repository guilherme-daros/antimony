#ifndef SB_EVENT_SYSTEM_SIGNAL_MANAGER_HPP
#define SB_EVENT_SYSTEM_SIGNAL_MANAGER_HPP

#include <unistd.h>

#include <algorithm>
#include <csignal>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "logger/Logger.hpp"
#include "system/Signals.hpp"
#include "types/Result.hpp"
#include "types/Singleton.hpp"

namespace sb::system {

class SignalManager final : public sb::types::Singleton<SignalManager> {
 public:
  SignalManager() {
    if (::pipe(pipe_fds_) == -1) {
      throw std::runtime_error("Failed to create pipe for SignalManager.");
    }

    bridge_thread_ = std::thread(&SignalManager::bridge_thread, this);
  }

  ~SignalManager() {
    ::close(pipe_fds_[1]);

    if (bridge_thread_.joinable()) {
      bridge_thread_.join();
    }

    ::close(pipe_fds_[0]);
  }

  static auto enable(Signal::Enum s) -> Result<void> {
    if (std::find(enabled_signals_.begin(), enabled_signals_.end(), s) != enabled_signals_.end()) {
      return {};
    }

    struct sigaction sa = {};
    sa.sa_handler = posix_signal_handler;
    ::sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;

    if (::sigaction(static_cast<int>(s), &sa, nullptr) != 0) {
      return std::unexpected("Failed to register signal handler for signal " + std::to_string(static_cast<int>(s)));
    }

    enabled_signals_.emplace_back(s);
    return {};
  }

  static auto enableAll() -> Result<void> {
    struct sigaction sa = {};
    sa.sa_handler = posix_signal_handler;
    ::sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;

    for (auto i = 1; i <= 31; i++) {
      if (::sigaction(i, &sa, nullptr) != 0) {
        return std::unexpected("Failed to register signal handler for signal " + std::to_string(i));
      }
      if (std::find(enabled_signals_.begin(), enabled_signals_.end(), static_cast<Signal::Enum>(i)) ==
          enabled_signals_.end()) {
        enabled_signals_.emplace_back(static_cast<Signal::Enum>(i));
      }
    }
    return {};
  }

 private:
  auto bridge_thread() -> void {
    using BridgeThread = sb::logger::Logger<"BridgeThread">;
    BridgeThread::logging_level = sb::logger::Level::Debug;

    BridgeThread::Debug() << "Started.";
    int signum;

    while (::read(pipe_fds_[0], &signum, sizeof(signum)) > 0) {
      auto sig = static_cast<Signal::Enum>(signum);

      sb::system::Notify(sig);
    }

    BridgeThread::Debug() << "Finished.";
  }

  static auto posix_signal_handler(int signum) -> void {
    auto&& instance = Instance();
    [[maybe_unused]] const auto n = ::write(instance.pipe_fds_[1], &signum, sizeof(signum));
  }

  std::thread bridge_thread_;
  inline static std::vector<Signal::Enum> enabled_signals_;
  int pipe_fds_[2];
};

}  // namespace sb::system

#endif  // SB_EVENT_SYSTEM_SIGNAL_MANAGER_HPP
