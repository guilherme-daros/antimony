#ifndef SB_EVENT_DISPATCH_REGISTRY_HPP
#define SB_EVENT_DISPATCH_REGISTRY_HPP

// Who listens to T.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "Subscription.hpp"
#include "event/platform/Posix.hpp"

namespace sb::event::dispatch {

template <typename T>
class Registry {
  using Lock = platform::Posix::Lock;
  using Guard = platform::Guard<Lock>;

 public:
  using List = std::unordered_map<std::uintptr_t, std::shared_ptr<Subscription<T>>>;

  static auto add(std::uintptr_t key, T* target) -> std::shared_ptr<Subscription<T>> {
    const Guard guard{lock_};
    return list_.try_emplace(key, std::make_shared<Subscription<T>>(target)).first->second;
  }

  static auto remove(std::uintptr_t key) -> void {
    std::shared_ptr<Subscription<T>> subscription;
    {
      const Guard guard{lock_};
      if (auto it = list_.find(key); it != list_.end()) {
        subscription = std::move(it->second);
        list_.erase(it);
      }
    }
    // Outside the lock: a running callback may itself need it.
    if (subscription) {
      subscription->Cancel();
    }
  }

  // The listeners of this moment, so that callbacks may add or remove listeners while they are called.
  static auto snapshot() -> std::vector<std::shared_ptr<Subscription<T>>> {
    const Guard guard{lock_};
    std::vector<std::shared_ptr<Subscription<T>>> subscriptions;
    subscriptions.reserve(list_.size());
    for (auto const& [id, subscription] : list_) {
      subscriptions.push_back(subscription);
    }
    return subscriptions;
  }

  static auto size() -> std::size_t {
    const Guard guard{lock_};
    return list_.size();
  }

 private:
  static inline List list_;
  static inline Lock lock_;
};

}  // namespace sb::event::dispatch

#endif  // SB_EVENT_DISPATCH_REGISTRY_HPP
