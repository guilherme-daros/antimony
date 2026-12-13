#ifndef SB_EVENT_LISTENER_HPP
#define SB_EVENT_LISTENER_HPP

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <future>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "Subscription.hpp"
#include "logger/Level.hpp"
#include "logger/Logger.hpp"
#include "logger/Sink.hpp"
#include "types/ThreadPool.hpp"
#include "types/Typename.hpp"

namespace sb::event {

class Notifier;

template <typename T>
class Listener {
  static constexpr auto kName = sb::types::Typename<T>::get();

  using List = std::unordered_map<std::uintptr_t, std::shared_ptr<Subscription<T>>>;
  using EventLogger = sb::logger::Logger<kName, sb::logger::ConsoleSink, sb::logger::Level::Warning>;

 public:
  static auto Add(std::uintptr_t key, T* target) -> std::shared_ptr<Subscription<T>> {
    std::lock_guard<std::mutex> lock(mtx_);
    return notify_list_.try_emplace(key, std::make_shared<Subscription<T>>(target)).first->second;
  }

  static auto Remove(std::uintptr_t key) -> void {
    std::shared_ptr<Subscription<T>> subscription;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      if (auto it = notify_list_.find(key); it != notify_list_.end()) {
        subscription = std::move(it->second);
        notify_list_.erase(it);
      }
    }
    // Outside the lock: a running callback may itself need it.
    if (subscription) {
      subscription->Cancel();
    }
  }

  static auto Notify(auto... args) -> void {
    std::lock_guard<std::mutex> lock(mtx_);

    sb::types::ThreadPool::SetConfig(2);
    auto& tp = sb::types::ThreadPool::Instance();

    EventLogger::Debug() << "Notifying";
    // Drop finished calls, so that the list does not grow when Wait() is never called. Scanning only when the list
    // has doubled keeps the cost of a call constant while a backlog builds up.
    if (futures_.size() >= prune_at_) {
      std::erase_if(futures_, [](const std::future<void>& f) {
        return f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
      });
      prune_at_ = std::max<std::size_t>(kMinPrune, futures_.size() * 2);
    }
    for (auto const& [id, subscription] : notify_list_) {
      futures_.push_back(tp.enqueue([subscription, args...]() {
        try {
          subscription->Invoke([&](T& listener) { listener(args...); });
        } catch (const std::exception& e) {
          EventLogger::Error() << e.what();
        } catch (...) {
          EventLogger::Error() << "Unknown exception caught";
        }
      }));
    }
  }

  static auto NotifySync(auto... args) -> void {
    // Call from a copy, so that callbacks may add or remove listeners.
    std::vector<std::shared_ptr<Subscription<T>>> subscriptions;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      for (auto const& [id, subscription] : notify_list_) {
        subscriptions.push_back(subscription);
      }
    }

    for (auto const& subscription : subscriptions) {
      try {
        subscription->Invoke([&](T& listener) { listener(args...); });
      } catch (const std::exception& e) {
        EventLogger::Error() << e.what();
      } catch (...) {
        EventLogger::Error() << "Unknown exception caught";
      }
    }
  }

  static auto Wait() -> void {
    std::vector<std::future<void>> local_futures;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      local_futures.swap(futures_);
    }

    for (auto& f : local_futures) {
      if (f.valid()) {
        try {
          f.get();
        } catch (const std::exception& e) {
          EventLogger::Error() << "Thrown: " << e.what();
        } catch (...) {
          EventLogger::Error() << "Unknown exception caught";
        }
      }
    }
  }

  static auto notify_list() -> List& { return notify_list_; }

 private:
  static constexpr std::size_t kMinPrune = 64;
  static inline std::size_t prune_at_ = kMinPrune;
  static List notify_list_;
  static std::vector<std::future<void>> futures_;
  static std::mutex mtx_;
};

template <typename T>
Listener<T>::List Listener<T>::notify_list_;

template <typename T>
std::vector<std::future<void>> Listener<T>::futures_;

template <typename T>
std::mutex Listener<T>::mtx_;

}  // namespace sb::event

#endif  // SB_EVENT_LISTENER_HPP
