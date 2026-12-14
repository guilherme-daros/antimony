#ifndef SB_TYPES_THREAD_POOL_HPP
#define SB_TYPES_THREAD_POOL_HPP

#include <condition_variable>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

#include "Singleton.hpp"

namespace sb::types {

class ThreadPool : public Singleton<ThreadPool> {
 public:
  ThreadPool(const ThreadPool&) = delete;
  ThreadPool& operator=(const ThreadPool&) = delete;

  // Arguments are stored by value and moved into the call, as with std::thread. Use std::ref to pass a reference.
  template <class F, class... Args>
  auto enqueue(F&& f, Args&&... args)
      -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>>;

  static void SetConfig(size_t count) { thread_count_ = count; }

 private:
  friend class Singleton<ThreadPool>;

  ThreadPool() : stop(false) {
    // hardware_concurrency() may report 0, and a pool without workers would never run anything.
    const size_t count = thread_count_ == 0 ? 1 : thread_count_;
    for (size_t i = 0; i < count; ++i)
      workers.emplace_back([this] {
        for (;;) {
          std::function<void()> task;

          {
            std::unique_lock<std::mutex> lock(this->queue_mutex);

            this->condition.wait(lock, [this] { return this->stop || !this->tasks.empty(); });

            if (this->stop && this->tasks.empty()) {
              return;
            }

            task = std::move(this->tasks.front());
            this->tasks.pop();
          }

          task();
        }
      });
  }

  ~ThreadPool() {
    {
      std::unique_lock<std::mutex> lock(queue_mutex);
      stop = true;
    }

    condition.notify_all();

    for (auto& worker : workers) {
      worker.join();
    }
  }

  std::vector<std::thread> workers;
  std::queue<std::function<void()>> tasks;

  std::mutex queue_mutex;
  std::condition_variable condition;
  bool stop;

  inline static size_t thread_count_ = std::thread::hardware_concurrency();
};

template <class F, class... Args>
auto ThreadPool::enqueue(F&& f, Args&&... args)
    -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>> {
  using return_type = std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>;

  auto task = std::make_shared<std::packaged_task<return_type()>>(
      [fn = std::forward<F>(f), ... bound = std::forward<Args>(args)]() mutable -> return_type {
        return std::invoke(std::move(fn), std::move(bound)...);
      });

  std::future<return_type> res = task->get_future();
  {
    std::unique_lock<std::mutex> lock(queue_mutex);

    if (stop) throw std::runtime_error("enqueue on stopped ThreadPool");

    tasks.emplace([task]() { (*task)(); });
  }
  condition.notify_one();
  return res;
}

}  // namespace sb::types

#endif  // SB_TYPES_THREAD_POOL_HPP