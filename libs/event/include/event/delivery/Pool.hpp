#ifndef SB_EVENT_DELIVERY_POOL_HPP
#define SB_EVENT_DELIVERY_POOL_HPP

// Runs the callbacks of T on the shared thread pool.
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <future>
#include <utility>
#include <vector>

#include "event/platform/Posix.hpp"
#include "types/ThreadPool.hpp"

namespace sb::event::delivery {

template <typename T>
class Pool {
  using Lock = platform::Posix::Lock;
  using Guard = platform::Guard<Lock>;

 public:
  template <typename Task>
  static auto post(Task task) -> void {
    sb::types::ThreadPool::SetConfig(2);
    auto& pool = sb::types::ThreadPool::Instance();

    const Guard guard{lock_};
    // Drop finished calls, so that the list does not grow when wait() is never called. Scanning only when the list
    // has doubled keeps the cost of a call constant while a backlog builds up.
    if (futures_.size() >= prune_at_) {
      std::erase_if(futures_, [](const std::future<void>& f) {
        return f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
      });
      prune_at_ = std::max<std::size_t>(kMinPrune, futures_.size() * 2);
    }
    futures_.push_back(pool.enqueue(std::move(task)));
  }

  // Tasks handle their own exceptions, so nothing is rethrown here.
  static auto wait() -> void {
    std::vector<std::future<void>> pending;
    {
      const Guard guard{lock_};
      pending.swap(futures_);
    }
    for (auto& f : pending) {
      if (f.valid()) {
        f.wait();
      }
    }
  }

 private:
  static constexpr std::size_t kMinPrune = 64;
  static inline std::size_t prune_at_ = kMinPrune;
  static inline std::vector<std::future<void>> futures_;
  static inline Lock lock_;
};

}  // namespace sb::event::delivery

#endif  // SB_EVENT_DELIVERY_POOL_HPP
