#include <chrono>
#include <optional>
#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <queue>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "container/Bound.hpp"
#include "container/ConcurrentHeap.hpp"
#include "container/FibonacciHeap.hpp"
#include "container/RingBuffer.hpp"
#include "container/SlotMap.hpp"

namespace {

struct LifetimeTracked {
  inline static std::atomic<int> live_count{0};
  int val = 0;

  LifetimeTracked() { live_count.fetch_add(1, std::memory_order_relaxed); }
  explicit LifetimeTracked(int v) : val(v) { live_count.fetch_add(1, std::memory_order_relaxed); }
  LifetimeTracked(const LifetimeTracked& o) : val(o.val) { live_count.fetch_add(1, std::memory_order_relaxed); }
  LifetimeTracked(LifetimeTracked&& o) noexcept : val(o.val) { live_count.fetch_add(1, std::memory_order_relaxed); }
  LifetimeTracked& operator=(const LifetimeTracked&) = default;
  LifetimeTracked& operator=(LifetimeTracked&&) noexcept = default;
  ~LifetimeTracked() { live_count.fetch_sub(1, std::memory_order_relaxed); }
};

}  // namespace

TEST(ContainerBoundTest, OwnsBufferAndSurvivesMove) {
  const std::string src = "antimony-bound-payload";
  std::vector<std::byte> buf(src.size());
  std::memcpy(buf.data(), src.data(), src.size());
  std::string_view view(reinterpret_cast<const char*>(buf.data()), buf.size());

  sb::Bound<std::string_view, std::vector<int>> b1(std::move(buf), view, std::vector<int>{1, 2, 3});
  EXPECT_EQ(*b1, "antimony-bound-payload");
  EXPECT_EQ(b1.raw().size(), src.size());

  auto b2 = std::move(b1);
  EXPECT_EQ(*b2, "antimony-bound-payload");
  EXPECT_EQ(b2->size(), src.size());
  EXPECT_EQ(b2.raw().size(), src.size());
}

TEST(ContainerRingBufferTest, FifoWraparoundAndFullEmpty) {
  sb::container::RingBuffer<int, 4> rb;
  int out = 0;
  EXPECT_FALSE(rb.try_pop(out));

  for (int round = 0; round < 5; ++round) {
    for (int i = 0; i < 4; ++i) {
      EXPECT_TRUE(rb.try_push(round * 10 + i));
    }
    EXPECT_FALSE(rb.try_push(999));

    for (int i = 0; i < 4; ++i) {
      ASSERT_TRUE(rb.try_pop(out));
      EXPECT_EQ(out, round * 10 + i);
    }
    EXPECT_FALSE(rb.try_pop(out));
  }
}

TEST(ContainerRingBufferTest, DestroysNonTrivialItemsAndSpscStress) {
  LifetimeTracked::live_count.store(0);
  {
    sb::container::RingBuffer<LifetimeTracked, 8> rb;
    rb.try_push(LifetimeTracked{1});
    rb.try_push(LifetimeTracked{2});
    rb.try_push(LifetimeTracked{3});
    LifetimeTracked popped;
    ASSERT_TRUE(rb.try_pop(popped));
    EXPECT_EQ(popped.val, 1);
  }
  EXPECT_EQ(LifetimeTracked::live_count.load(), 0);

  sb::container::RingBuffer<int, 64> spsc;
  constexpr int kItems = 20000;
  std::thread producer([&]() {
    for (int i = 0; i < kItems; ++i) {
      while (!spsc.try_push(i)) {
        std::this_thread::yield();
      }
    }
  });
  int expected = 0;
  while (expected < kItems) {
    int val = -1;
    if (spsc.try_pop(val)) {
      ASSERT_EQ(val, expected);
      ++expected;
    }
  }
  producer.join();
}

TEST(ContainerSlotMapTest, GenerationalValidityTreeAndSubtreeRemoval) {
  LifetimeTracked::live_count.store(0);
  {
    sb::container::SlotMap<LifetimeTracked, 8> sm;
    auto root = sm.emplace(10);
    auto c1 = sm.emplace(20);
    auto c2 = sm.emplace(30);
    auto gc1 = sm.emplace(40);

    ASSERT_TRUE(sm.is_valid(root));
    EXPECT_EQ(sm[root].val, 10);

    sm.attach(root, c1);
    sm.attach(root, c2);
    sm.attach(c1, gc1);

    EXPECT_EQ(sm.get_parent(c1), root);
    EXPECT_EQ(sm.get_parent(gc1), c1);

    std::vector<int> children;
    for (const auto& ch : sm.childrenOf(root)) {
      children.push_back(ch.val);
    }
    ASSERT_EQ(children.size(), 2U);
    EXPECT_TRUE(std::find(children.begin(), children.end(), 20) != children.end());
    EXPECT_TRUE(std::find(children.begin(), children.end(), 30) != children.end());

    // Remove subtree rooted at c1 (should invalidate both c1 and gc1)
    sm.remSubtree(c1);
    EXPECT_FALSE(sm.is_valid(c1));
    EXPECT_FALSE(sm.is_valid(gc1));
    EXPECT_TRUE(sm.is_valid(root));
    EXPECT_TRUE(sm.is_valid(c2));

    // Sentinel fallback via at() on invalid ref
    EXPECT_EQ(sm.at(c1).val, 0);

    // Move children from root to a new parent
    auto new_root = sm.emplace(99);
    sm.move_children(root, new_root);
    EXPECT_EQ(sm.get_parent(c2), new_root);

    // Verify capacity exhaustion returns null ref
    std::vector<decltype(root)> refs;
    for (int i = 0; i < 20; ++i) {
      auto r = sm.emplace(i);
      if (!r.is_null()) refs.push_back(r);
    }
    EXPECT_FALSE(refs.empty());
    EXPECT_TRUE(sm.emplace(1234).is_null());
  }
  // All active nodes + sentinel destroyed cleanly
  EXPECT_EQ(LifetimeTracked::live_count.load(), 0);
}

TEST(ContainerFibonacciHeapTest, OperationsAndRandomizedReferenceCheck) {
  sb::container::FibonacciHeap<int, 256> heap;
  EXPECT_TRUE(heap.empty());
  EXPECT_EQ(heap.size(), 0U);

  auto r50 = heap.insert(50);
  auto r30 = heap.insert(30);
  auto r40 = heap.insert(40);
  auto r20 = heap.insert(20);
  EXPECT_EQ(heap.top(), 20);
  EXPECT_EQ(heap.size(), 4U);

  // Force consolidation via pop, then decrease_key and remove
  heap.pop();
  EXPECT_EQ(heap.top(), 30);

  heap.decrease_key(r50, 10);
  EXPECT_EQ(heap.top(), 10);

  heap.remove(r30);
  EXPECT_EQ(heap.size(), 2U);

  std::ostringstream oss;
  heap.print(oss);
  EXPECT_FALSE(oss.str().empty());
  oss.str("");
  heap.printLevels(oss);
  EXPECT_FALSE(oss.str().empty());

  heap.clear();
  EXPECT_TRUE(heap.empty());
  EXPECT_EQ(heap.size(), 0U);
  (void)r40;
  (void)r20;

  // Randomized stress vs std::priority_queue
  std::mt19937 rng(42);
  std::uniform_int_distribution<int> dist(-1000, 1000);
  std::priority_queue<int, std::vector<int>, std::greater<int>> ref_pq;

  for (int i = 0; i < 150; ++i) {
    int v = dist(rng);
    heap.insert(v);
    ref_pq.push(v);
  }
  while (!ref_pq.empty()) {
    ASSERT_FALSE(heap.empty());
    EXPECT_EQ(heap.top(), ref_pq.top());
    heap.pop();
    ref_pq.pop();
  }
  EXPECT_TRUE(heap.empty());
}

TEST(ContainerConcurrentHeapTest, MultiProducerConsumerIntegrity) {
  sb::container::ConcurrentHeap<int, 512, 128> cheap;
  EXPECT_FALSE(cheap.try_pop().has_value());

  constexpr int kProducers = 4;
  constexpr int kPerProducer = 100;
  constexpr int kTotal = kProducers * kPerProducer;

  std::vector<std::thread> producers;
  for (int p = 0; p < kProducers; ++p) {
    producers.emplace_back([&cheap, p]() {
      for (int i = 0; i < kPerProducer; ++i) {
        cheap.push(p * kPerProducer + i);
      }
    });
  }

  std::vector<int> popped;
  popped.reserve(kTotal);
  for (int i = 0; i < kTotal; ++i) {
    popped.push_back(cheap.pop());
  }

  for (auto& t : producers) {
    t.join();
  }

  std::sort(popped.begin(), popped.end());
  ASSERT_EQ(static_cast<int>(popped.size()), kTotal);
  for (int i = 0; i < kTotal; ++i) {
    EXPECT_EQ(popped[i], i);
  }
}

TEST(ContainerSlotMapTest, RemSubtreeFreesDeepBranches) {
  sb::container::SlotMap<int, 5> sm;
  auto top = sm.emplace(0), a = sm.emplace(1), a1 = sm.emplace(2), a2 = sm.emplace(3), b = sm.emplace(4);
  sm.attach(top, b);
  sm.attach(top, a);
  sm.attach(a, a1);
  sm.attach(a1, a2);

  sm.remSubtree(top);

  for (auto ref : {top, a, a1, a2, b}) EXPECT_FALSE(sm.is_valid(ref));
  for (int i = 0; i < 5; ++i) EXPECT_FALSE(sm.emplace(i).is_null());
  EXPECT_TRUE(sm.emplace(5).is_null());
}

TEST(ContainerFibonacciHeapTest, InsertWhenFullIsRejected) {
  sb::container::FibonacciHeap<int, 2> heap;
  heap.insert(5);
  heap.insert(7);

  EXPECT_TRUE(heap.insert(1).is_null());
  EXPECT_EQ(heap.size(), 2U);
  EXPECT_EQ(heap.top(), 5);
  heap.pop();
  EXPECT_EQ(heap.top(), 7);
  heap.pop();
  EXPECT_TRUE(heap.empty());
}

TEST(ContainerFibonacciHeapTest, SlotsSurviveHeavyReuse) {
  sb::container::FibonacciHeap<int, 2> heap;
  for (int i = 0; i < 300000; ++i) {
    ASSERT_FALSE(heap.insert(i).is_null()) << "after " << i << " cycles";
    heap.pop();
  }
}

TEST(ContainerConcurrentHeapTest, TryPushFailsWhenFull) {
  sb::container::ConcurrentHeap<int, 4, 16> heap;
  for (int i = 1; i <= 4; ++i) EXPECT_TRUE(heap.try_push(i));
  EXPECT_FALSE(heap.try_push(5));
  for (int i = 1; i <= 4; ++i) EXPECT_EQ(heap.try_pop(), i);
  EXPECT_EQ(heap.try_pop(), std::nullopt);
  EXPECT_TRUE(heap.try_push(5));
}

namespace {
std::atomic<bool> stalled_copy_started{false};

// Its first copy can be made slow, to hold a staging cell claimed but not yet written.
struct StallingItem {
  int value = 0;
  bool stall = false;
  StallingItem() = default;
  StallingItem(int v, bool s = false) : value(v), stall(s) {}
  StallingItem(const StallingItem& other) noexcept : value(other.value) {
    if (other.stall) {
      stalled_copy_started = true;
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }
  StallingItem& operator=(const StallingItem&) = default;
  bool operator<(const StallingItem& other) const { return value < other.value; }
  bool operator>(const StallingItem& other) const { return value > other.value; }
};
}  // namespace

TEST(ContainerConcurrentHeapTest, PopWaitsForSlowProducer) {
  sb::container::ConcurrentHeap<StallingItem, 8, 8> heap;
  std::thread slow([&] { heap.push(StallingItem{1, true}); });
  while (!stalled_copy_started) std::this_thread::yield();
  heap.push(StallingItem{2});

  EXPECT_EQ(heap.pop().value, 1);
  slow.join();
  EXPECT_EQ(heap.pop().value, 2);
}

namespace {
struct ThrowsOnCopy {
  int value = 0;
  bool armed = false;
  ThrowsOnCopy() = default;
  ThrowsOnCopy(int v, bool a = false) : value(v), armed(a) {}
  ThrowsOnCopy(const ThrowsOnCopy& other) : value(other.value) {
    if (other.armed) throw std::runtime_error("copy");
  }
  ThrowsOnCopy(ThrowsOnCopy&&) noexcept = default;
  ThrowsOnCopy& operator=(const ThrowsOnCopy&) = default;
  ThrowsOnCopy& operator=(ThrowsOnCopy&&) noexcept = default;
  bool operator<(const ThrowsOnCopy& other) const { return value < other.value; }
  bool operator>(const ThrowsOnCopy& other) const { return value > other.value; }
};

struct ThrowsOnConstruct {
  ThrowsOnConstruct() = default;
  explicit ThrowsOnConstruct(bool fail) {
    if (fail) throw std::runtime_error("construct");
  }
};
}  // namespace

TEST(ContainerRingBufferTest, ThrowingCopyLeavesTheQueueUsable) {
  sb::container::RingBuffer<ThrowsOnCopy, 4> rb;
  const ThrowsOnCopy bad{1, true};
  EXPECT_THROW(rb.try_push(bad), std::runtime_error);
  EXPECT_TRUE(rb.try_push(ThrowsOnCopy{2}));
  ThrowsOnCopy out;
  ASSERT_TRUE(rb.try_pop(out));
  EXPECT_EQ(out.value, 2);
}

TEST(ContainerSlotMapTest, ThrowingConstructorKeepsTheSlot) {
  sb::container::SlotMap<ThrowsOnConstruct, 2> sm;
  for (int i = 0; i < 4; ++i) EXPECT_THROW(sm.emplace(true), std::runtime_error);
  EXPECT_FALSE(sm.emplace(false).is_null());
  EXPECT_FALSE(sm.emplace(false).is_null());
  EXPECT_TRUE(sm.emplace(false).is_null());
}

TEST(ContainerSlotMapTest, ChildrenOfARemovedParentCanBeReattached) {
  sb::container::SlotMap<int, 8> sm;
  auto parent = sm.emplace(0), first = sm.emplace(1), second = sm.emplace(2);
  auto other = sm.emplace(3), kept = sm.emplace(4);
  sm.attach(parent, first);
  sm.attach(parent, second);
  sm.rem(parent);

  sm.attach(other, kept);
  sm.attach(other, first);
  sm.detach(first);

  std::vector<int> children;
  for (int v : sm.childrenOf(other)) children.push_back(v);
  EXPECT_EQ(children, std::vector<int>{4});
}

TEST(ContainerConcurrentHeapTest, ThrowingPushDoesNotUseUpRoom) {
  sb::container::ConcurrentHeap<ThrowsOnCopy, 2, 2> heap;
  const ThrowsOnCopy bad{1, true};
  for (int i = 0; i < 4; ++i) {
    EXPECT_THROW(heap.try_push(bad), std::runtime_error);
    EXPECT_THROW(heap.push(bad), std::runtime_error);
  }
  EXPECT_TRUE(heap.try_push(ThrowsOnCopy{2}));
  EXPECT_TRUE(heap.try_push(ThrowsOnCopy{3}));
  EXPECT_EQ(heap.pop().value, 2);
}
