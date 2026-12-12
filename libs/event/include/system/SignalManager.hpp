#ifndef SB_EVENT_SYSTEM_SIGNAL_MANAGER_HPP
#define SB_EVENT_SYSTEM_SIGNAL_MANAGER_HPP

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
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
 private:
  friend class sb::types::Singleton<SignalManager>;

  SignalManager() {
    if (::pipe2(pipe_fds_, O_CLOEXEC) == -1) {
      throw std::runtime_error("Failed to create pipe for SignalManager.");
    }
    // The handler must never block, even if the bridge thread falls behind.
    ::fcntl(pipe_fds_[1], F_SETFL, O_NONBLOCK);
    write_fd_.store(pipe_fds_[1]);

    bridge_thread_ = std::thread(&SignalManager::bridge_thread, this);
  }

  ~SignalManager() {
    // Stop handlers from writing to a descriptor that is about to be closed and may be reused.
    for (const auto s : enabled_signals_) {
      std::signal(static_cast<int>(s), SIG_DFL);
    }
    write_fd_.store(-1);
    ::close(pipe_fds_[1]);

    if (bridge_thread_.joinable()) {
      bridge_thread_.join();
    }

    ::close(pipe_fds_[0]);
  }

 public:
  static auto enable(Signal::Enum s) -> Result<void> {
    if (std::find(enabled_signals_.begin(), enabled_signals_.end(), s) != enabled_signals_.end()) {
      return {};
    }

    Instance();  // build the pipe and thread here, not inside the first signal handler

    if (install(static_cast<int>(s)) != 0) {
      return std::unexpected("Failed to register signal handler for signal " + std::to_string(static_cast<int>(s)));
    }

    enabled_signals_.emplace_back(s);
    return {};
  }

  static auto enableAll() -> Result<void> {
    Instance();

    for (auto i = 1; i <= 31; i++) {
      // The kernel does not allow these two to be caught.
      if (i == static_cast<int>(Signal::Enum::SIGKILL) || i == static_cast<int>(Signal::Enum::SIGSTOP)) {
        continue;
      }
      if (install(i) != 0) {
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
  static auto install(int signum) -> int {
    struct sigaction sa = {};
    sa.sa_handler = posix_signal_handler;
    ::sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;

    // Returning from a handler re-runs a faulting instruction, so go back to the default action after one delivery.
    const auto s = static_cast<Signal::Enum>(signum);
    if (s == Signal::Enum::SIGSEGV || s == Signal::Enum::SIGBUS || s == Signal::Enum::SIGFPE ||
        s == Signal::Enum::SIGILL) {
      sa.sa_flags |= SA_RESETHAND;
    }

    return ::sigaction(signum, &sa, nullptr);
  }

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
    // Only async-signal-safe calls are allowed here.
    const int saved_errno = errno;
    [[maybe_unused]] const auto n = ::write(write_fd_.load(), &signum, sizeof(signum));
    errno = saved_errno;
  }

  std::thread bridge_thread_;
  inline static std::vector<Signal::Enum> enabled_signals_;
  inline static std::atomic<int> write_fd_{-1};
  int pipe_fds_[2];
};

}  // namespace sb::system

#endif  // SB_EVENT_SYSTEM_SIGNAL_MANAGER_HPP
