#include "container/RingBuffer.hpp"
#include <iostream>
#include <thread>
#include <vector>

int main() {
  std::cout << "=== RingBuffer Example ===\n";

  // Capacity must be power of 2
  sb::container::RingBuffer<int, 1024> rb;

  // Single-threaded usage
  rb.try_push(42);
  rb.try_push(1337);

  int val;
  if (rb.try_pop(val)) std::cout << "Popped: " << val << "\n";
  if (rb.try_pop(val)) std::cout << "Popped: " << val << "\n";

  // Simple Multi-threaded test
  std::thread producer([&rb]() {
    for (int i = 0; i < 100; ++i) {
      while (!rb.try_push(i)) std::this_thread::yield();
    }
  });

  std::thread consumer([&rb]() {
    int count = 0;
    while (count < 100) {
      int v;
      if (rb.try_pop(v)) {
        std::cout << v << " ";
        count++;
      } else {
        std::this_thread::yield();
      }
    }
    std::cout << "\n";
  });

  producer.join();
  consumer.join();

  return 0;
}
