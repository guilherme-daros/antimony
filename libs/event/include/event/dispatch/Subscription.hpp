#ifndef SB_EVENT_DISPATCH_SUBSCRIPTION_HPP
#define SB_EVENT_DISPATCH_SUBSCRIPTION_HPP

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "event/platform/Posix.hpp"

namespace sb::event {

// One registered listener. Queued notifications share ownership of it, so they can tell whether the listener is gone.
template <typename T>
class Subscription {
  using Platform = platform::Posix;
  using Guard = platform::Guard<Platform::Lock>;

 public:
  explicit Subscription(T* target) : target_(target) {}

  // Calls fn with the listener, unless it has been cancelled.
  template <typename Fn>
  auto Invoke(Fn&& fn) -> void {
    T* target = nullptr;
    {
      const Guard guard{lock_};
      if (target_ == nullptr) {
        return;
      }
      target = target_;
      running_.push_back(Platform::context_id());
    }

    struct Finish {
      Subscription& self;
      ~Finish() {
        {
          const Guard guard{self.lock_};
          self.running_.erase(std::ranges::find(self.running_, Platform::context_id()));
        }
        self.idle_.notify_all();
      }
    } finish{*this};

    std::forward<Fn>(fn)(*target);
  }

  // No call starts after this, and calls running on other threads have returned once it does. A listener may
  // cancel itself from inside its own callback.
  auto Cancel() -> void {
    const Guard guard{lock_};
    target_ = nullptr;
    idle_.wait(lock_, [this] {
      return std::ranges::all_of(running_, [](std::uintptr_t id) { return id == Platform::context_id(); });
    });
  }

 private:
  Platform::Lock lock_;
  Platform::Condition idle_;
  std::vector<std::uintptr_t> running_;
  T* target_;
};

}  // namespace sb::event

#endif  // SB_EVENT_DISPATCH_SUBSCRIPTION_HPP
