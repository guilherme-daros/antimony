#ifndef SB_LOGGER_PLATFORM_POSIX_HPP
#define SB_LOGGER_PLATFORM_POSIX_HPP

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <ostream>
#include <streambuf>
#include <thread>

#include "Concept.hpp"
#include "logger/Record.hpp"

namespace sb::logger::platform {

// An std::ostream over a record, so that manipulators and your own operator<< work, without allocating.
class OstreamText {
 public:
  explicit OstreamText(RecordBuffer& record) : buffer_(record), stream_(&buffer_) {}

  template <typename T>
  void put(const T& value) {
    stream_ << value;
    stream_.clear();  // a full record is reported by RecordBuffer, not by the stream
  }

 private:
  class Buffer : public std::streambuf {
   public:
    explicit Buffer(RecordBuffer& record) : record_(record) {}

   protected:
    auto xsputn(const char* text, std::streamsize count) -> std::streamsize override {
      record_.append({text, static_cast<std::size_t>(count)});
      return count;
    }
    auto overflow(int_type c) -> int_type override {
      if (!traits_type::eq_int_type(c, traits_type::eof())) {
        record_.append(traits_type::to_char_type(c));
      }
      return traits_type::not_eof(c);
    }

   private:
    RecordBuffer& record_;
  };

  Buffer buffer_;
  std::ostream stream_;
};

struct Posix {
  using Lock = std::mutex;
  using TextStream = OstreamText;
  static constexpr bool has_threads = true;

  // A short number that tells threads apart in the output.
  static auto context_id() -> std::uint64_t {
    return std::hash<std::thread::id>{}(std::this_thread::get_id()) % 1000000;
  }

  static auto now_ms() -> std::uint64_t {
    using namespace std::chrono;
    return static_cast<std::uint64_t>(duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count());
  }

  static auto uptime_ms() -> std::uint64_t {
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    return static_cast<std::uint64_t>(duration_cast<milliseconds>(steady_clock::now() - start).count());
  }

  static void yield() { std::this_thread::yield(); }

  // A thread that calls drain() until it returns false, each time it is notified. Destroying it drains what is left.
  class Worker {
   public:
    explicit Worker(bool (*drain)()) : drain_(drain), thread_([this] { run(); }) {}

    ~Worker() {
      {
        std::scoped_lock lock{mutex_};
        stop_ = true;
      }
      wake_.notify_one();
      thread_.join();
    }

    void notify() {
      {
        std::scoped_lock lock{mutex_};
        pending_ = true;
      }
      wake_.notify_one();
    }

    void wait_idle() {
      std::unique_lock lock{mutex_};
      idle_.wait(lock, [this] { return !pending_ && !busy_; });
    }

   private:
    void run() {
      std::unique_lock lock{mutex_};
      while (true) {
        wake_.wait(lock, [this] { return pending_ || stop_; });
        pending_ = false;
        busy_ = true;
        lock.unlock();
        while (drain_()) {
        }
        lock.lock();
        busy_ = false;
        idle_.notify_all();
        if (stop_ && !pending_) {
          return;
        }
      }
    }

    bool (*drain_)();
    std::mutex mutex_;
    std::condition_variable wake_;
    std::condition_variable idle_;
    bool pending_ = false;
    bool busy_ = false;
    bool stop_ = false;
    std::thread thread_;  // last: it uses the members above
  };
};

static_assert(Platform<Posix>);

}  // namespace sb::logger::platform

#endif  // SB_LOGGER_PLATFORM_POSIX_HPP
