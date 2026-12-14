#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <numeric>
#include <thread>
#include <vector>

#include "container/ConcurrentHeap.hpp"

constexpr int kProducers = 8;
constexpr int kConsumers = 8;
constexpr int kItemsPerProducer = 100000;
constexpr int kTotalItems = kProducers * kItemsPerProducer;
constexpr std::size_t kHeapCapacity = kTotalItems;
constexpr std::size_t kStagingCapacity = 4096;

struct PopStats {
  std::vector<int> values;
  std::vector<int64_t> durations_ns;
};

struct Packet {
  uint32_t header;
  uint8_t data[128];

  Packet() : header(0) {}

  Packet(uint32_t h) : header(h) {}

  ~Packet() {}

  operator int() { return header; }

  Packet(const Packet& other) noexcept : header(other.header) {}
  Packet& operator=(const Packet&) = default;
};

auto operator""_MB(unsigned long long const x) -> long { return 1024L * 1024L * x; }
auto operator""_kB(unsigned long long const x) -> long { return 1024L * x; }

auto main() -> int {
  auto heapPtr = std::make_unique<sb::container::ConcurrentHeap<Packet, kHeapCapacity, kStagingCapacity>>();
  auto& heap = *heapPtr;

  std::atomic<int> remaining{kTotalItems};
  std::vector<PopStats> stats(kConsumers);

  for (auto& s : stats) {
    s.values.reserve(kTotalItems / kConsumers + 64);
    s.durations_ns.reserve(kTotalItems / kConsumers + 64);
  }

  auto t0 = std::chrono::high_resolution_clock::now();

  std::vector<std::thread> producers;
  std::vector<std::thread> consumers;

  for (int p = 0; p < kProducers; ++p) {
    producers.emplace_back([&heap, p]() {
      int base = p * kItemsPerProducer;
      for (int i = 0; i < kItemsPerProducer; ++i) heap.push(base + i);
    });
  }

  for (int c = 0; c < kConsumers; ++c) {
    consumers.emplace_back([&heap, &remaining, &stats, c]() {
      while (true) {
        int old = remaining.fetch_sub(1, std::memory_order_acq_rel);

        if (old <= 0) {
          remaining.fetch_add(1, std::memory_order_relaxed);
          break;
        }

        auto before = std::chrono::high_resolution_clock::now();
        auto val = heap.pop();
        auto after = std::chrono::high_resolution_clock::now();
        stats[c].values.push_back(val);
        stats[c].durations_ns.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(after - before).count());
      }
    });
  }

  for (auto& t : producers) t.join();
  for (auto& t : consumers) t.join();

  auto t1 = std::chrono::high_resolution_clock::now();
  auto us = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

  std::vector<int> all;
  std::vector<int64_t> all_durations;
  all.reserve(kTotalItems);
  all_durations.reserve(kTotalItems);
  for (auto& s : stats) {
    all.insert(all.end(), s.values.begin(), s.values.end());
    all_durations.insert(all_durations.end(), s.durations_ns.begin(), s.durations_ns.end());
  }

  std::sort(all.begin(), all.end());
  bool ok = static_cast<int>(all.size()) == kTotalItems;
  for (int i = 0; i < kTotalItems && ok; ++i) ok = (all[i] == i);

  int64_t pop_min = *std::min_element(all_durations.begin(), all_durations.end());
  int64_t pop_max = *std::max_element(all_durations.begin(), all_durations.end());
  int64_t pop_sum = std::accumulate(all_durations.begin(), all_durations.end(), int64_t{0});
  int64_t pop_avg = pop_sum / static_cast<int64_t>(all_durations.size());

  std::sort(all_durations.begin(), all_durations.end());
  int64_t pop_p50 = all_durations[all_durations.size() / 2];
  int64_t pop_p99 = all_durations[all_durations.size() * 99 / 100];

  std::cout << "Producers:  " << kProducers << "\n";
  std::cout << "Consumers:  " << kConsumers << "\n";
  std::cout << "Items:      " << kTotalItems << "\n";
  std::cout << "Elapsed:    " << us << " us\n";
  if (us > 0) std::cout << "Throughput: " << (static_cast<long long>(kTotalItems) * 1'000'000 / us) << " items/s\n";
  size_t heap_mem = sizeof(heap);
  std::cout << "Heap memory usage (approx): " << heap_mem << " bytes (" << (heap_mem / 1_MB) << " MB)\n";
  std::cout << "\n";
  std::cout << "pop() latency (ns):\n";
  std::cout << "  min:  " << pop_min << "\n";
  std::cout << "  max:  " << pop_max << "\n";
  std::cout << "  avg:  " << pop_avg << "\n";
  std::cout << "  p50:  " << pop_p50 << "\n";
  std::cout << "  p99:  " << pop_p99 << "\n";
  std::cout << "\n";
  std::cout << "Result:     " << (ok ? "PASS" : "FAIL") << "\n";

  return ok ? 0 : 1;
}
