#ifndef SB_EVENT_SYSTEM_SIGNAL_MANAGER_HPP
#define SB_EVENT_SYSTEM_SIGNAL_MANAGER_HPP

#include <fcntl.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>

#include "logger/Level.hpp"
#include "logger/Logger.hpp"
#include "logger/Sink.hpp"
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

    // Before the bridge thread, so that the bus outlives it: it notifies until this object is destroyed.
    SignalBus::start();

    bridge_thread_ = std::thread(&SignalManager::bridge_thread, this);
  }

  ~SignalManager() {
    // Stop handlers from writing to a descriptor that is about to be closed and may be reused.
    for (int signum = 1; signum < 32; ++signum) {
      if ((enabled_.load() & bit(signum)) != 0) {
        std::signal(signum, SIG_DFL);
      }
    }
    write_fd_.store(-1);
    ::close(pipe_fds_[1]);

    if (bridge_thread_.joinable()) {
      bridge_thread_.join();
    }

    ::close(pipe_fds_[0]);
  }

 public:
  // Safe to call from several threads.
  static auto enable(Signal::Enum s) -> Result<void> {
    const int signum = static_cast<int>(s);
    Instance();  // build the pipe and thread here, not inside the first signal handler

    const std::scoped_lock lock{mutex_};
    if (signum > 0 && signum < 32 && (enabled_.load() & bit(signum)) != 0) {
      return {};
    }
    if (install(signum) != 0) {
      return std::unexpected("Failed to register signal handler for signal " + std::to_string(signum));
    }
    enabled_.fetch_or(bit(signum));
    return {};
  }

  // Signals that arrived faster than they could be passed on, and were lost.
  static auto dropped() -> std::size_t { return dropped_.load(); }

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
    using BridgeThread = sb::logger::Logger<"BridgeThread", sb::logger::ConsoleSink, sb::logger::Level::Warning>;

    BridgeThread::Info() << "Started.";
    int signum;

    while (::read(pipe_fds_[0], &signum, sizeof(signum)) > 0) {
      auto sig = static_cast<Signal::Enum>(signum);

      sb::system::Notify(sig);
    }

    BridgeThread::Info() << "Finished.";
  }

  static auto posix_signal_handler(int signum) -> void {
    // Only async-signal-safe calls are allowed here: write() and lock-free atomics.
    const int saved_errno = errno;
    if (::write(write_fd_.load(), &signum, sizeof(signum)) != static_cast<ssize_t>(sizeof(signum))) {
      dropped_.fetch_add(1);
    }
    errno = saved_errno;
  }

  static constexpr auto bit(int signum) -> std::uint32_t { return std::uint32_t{1} << signum; }

  static_assert(std::atomic<std::size_t>::is_always_lock_free && std::atomic<int>::is_always_lock_free);

  std::thread bridge_thread_;
  inline static std::mutex mutex_;
  inline static std::atomic<std::uint32_t> enabled_{0};
  inline static std::atomic<std::size_t> dropped_{0};
  inline static std::atomic<int> write_fd_{-1};
  int pipe_fds_[2];
};

}  // namespace sb::system

#endif  // SB_EVENT_SYSTEM_SIGNAL_MANAGER_HPP
