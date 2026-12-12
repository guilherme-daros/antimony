#include <gtest/gtest.h>
#include <atomic>
#include <sstream>
#include "antimony.hpp"

namespace {
enum class Tag { X = 5, Y = 9 };
struct XVal { int n = 1; };
struct YVal { int n = 2; };
using Map = std::tuple<sb::meta::Mapping<Tag::X, XVal>, sb::meta::Mapping<Tag::Y, YVal>>;

struct AllEvent {
  virtual void onAllEvent(int n) = 0;
  void operator()(int n) { onAllEvent(n); }
};

class AllReceiver final : public sb::event::Listen<AllEvent> {
 public:
  AllReceiver() : Listen(this) {}
  ~AllReceiver() { Listen::Wait(); }
  void onAllEvent(int n) override { seen.store(n, std::memory_order_relaxed); }
  std::atomic<int> seen{0};
};
}  // namespace

TEST(AmalgAntimonyAll, ExercisesAllFiveLibraries) {
  using namespace sb::logger::literals;

  // sb::types
  static_assert(sb::types::EnumStr<Tag::X>::get().view() == "X");
  static_assert(sb::types::Typename<XVal>::get_sv().find("XVal") != std::string_view::npos);
  EXPECT_EQ(sb::types::ThreadPool::Instance().enqueue([] { return 10; }).get(), 10);

  // sb::meta
  using Bridge = sb::meta::SparseBridge<Map>;
  auto v = Bridge::make<YVal>(77);
  EXPECT_EQ(Bridge::to_enum(v), Tag::Y);

  // sb::container
  sb::container::FibonacciHeap<int, 16> heap;
  heap.insert(5);
  heap.insert(2);
  EXPECT_EQ(heap.top(), 2);

  // sb::logger (Defer + _d)
  sb::logger::Record<64> record;
  sb::logger::encode::serialize_arg<sb::logger::TextWriter, 32>(record, "antimony="_d);
  sb::logger::encode::serialize_arg<sb::logger::TextWriter, 32>(record, 2026);
  ASSERT_NE(__start_sb_defmt_str, nullptr);
  const std::string_view table(__start_sb_defmt_str,
                               static_cast<size_t>(__stop_sb_defmt_str - __start_sb_defmt_str));
  EXPECT_NE(table.find("antimony="), std::string_view::npos);
  EXPECT_EQ(record.size(), 10U);  // tag + string id, tag + int32

  // sb::event
  AllReceiver recv;
  sb::event::NotifySync<AllEvent>(55);
  EXPECT_EQ(recv.seen.load(), 55);
}
