#ifndef SB_EVENT_SUBSCRIPTION_HPP
#define SB_EVENT_SUBSCRIPTION_HPP

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace sb::event {

// One registered listener. Queued notifications share ownership of it, so they can tell whether the listener is gone.
template <typename T>
class Subscription {
 public:
  explicit Subscription(T* target) : target_(target) {}

  // Calls fn with the listener, unless it has been cancelled.
  template <typename Fn>
  auto Invoke(Fn&& fn) -> void {
    T* target = nullptr;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      if (target_ == nullptr) {
        return;
      }
      target = target_;
      running_.push_back(std::this_thread::get_id());
    }

    struct Finish {
      Subscription& self;
      ~Finish() {
        {
          std::lock_guard<std::mutex> lock(self.mtx_);
          self.running_.erase(std::ranges::find(self.running_, std::this_thread::get_id()));
        }
        self.idle_.notify_all();
      }
    } finish{*this};

    std::forward<Fn>(fn)(*target);
  }

  // No call starts after this, and calls running on other threads have returned once it does. A listener may
  // cancel itself from inside its own callback.
  auto Cancel() -> void {
    std::unique_lock<std::mutex> lock(mtx_);
    target_ = nullptr;
    idle_.wait(lock, [this] {
      return std::ranges::all_of(running_, [](std::thread::id id) { return id == std::this_thread::get_id(); });
    });
  }

 private:
  std::mutex mtx_;
  std::condition_variable idle_;
  std::vector<std::thread::id> running_;
  T* target_;
};

}  // namespace sb::event

#endif  // SB_EVENT_SUBSCRIPTION_HPP
