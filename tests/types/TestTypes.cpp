#include <gtest/gtest.h>

#include <atomic>
#include <functional>
#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "types/EnumStr.hpp"
#include "types/Exception.hpp"
#include "types/Result.hpp"
#include "types/Singleton.hpp"
#include "types/StringLiteral.hpp"
#include "types/ThreadPool.hpp"
#include "types/Typename.hpp"

namespace {

enum class Color { Red, Green, Blue };
enum UnscopedColor { UC_Cyan, UC_Magenta };

struct SampleStruct {};

namespace nested {
struct DeepStruct {};
}  // namespace nested

class CounterSingleton : public sb::types::Singleton<CounterSingleton> {
 public:
  int value = 0;

 private:
  friend class sb::types::Singleton<CounterSingleton>;
  CounterSingleton() = default;
};

template <sb::types::StringLiteral S>
constexpr auto nttp_view() -> std::string_view {
  return S.view();
}

}  // namespace

TEST(TypesStringLiteralTest, ConstructionAndOperations) {
  constexpr sb::types::StringLiteral a("hello");
  constexpr sb::types::StringLiteral b(" world");
  constexpr auto c = a + b;
  constexpr auto d = a + "!";
  constexpr auto e = ">" + a;

  static_assert(a.size() == 5);
  static_assert(a[0] == 'h');
  static_assert(a[4] == 'o');
  static_assert(c.view() == "hello world");
  static_assert(d.view() == "hello!");
  static_assert(e.view() == ">hello");
  static_assert(a == sb::types::StringLiteral("hello"));
  static_assert(!(a == b));
  static_assert((a <=> b) != std::strong_ordering::equal);
  static_assert(nttp_view<"nttp_ok">() == "nttp_ok");

  EXPECT_EQ(c.view(), "hello world");
  EXPECT_EQ(d.view(), "hello!");
  EXPECT_EQ(e.view(), ">hello");
}

TEST(TypesEnumStrTest, ScopedAndUnscopedEnums) {
  constexpr auto red = sb::types::EnumStr<Color::Red>::get();
  constexpr auto green_full = sb::types::EnumStr<Color::Green>::get_full();
  constexpr auto unscoped = sb::types::EnumStr<UC_Cyan>::get();

  static_assert(red.view() == "Red");
  static_assert(unscoped.view() == "UC_Cyan");

  EXPECT_EQ(red.view(), "Red");
  EXPECT_NE(green_full.view().find("Green"), std::string_view::npos);
  EXPECT_EQ(unscoped.view(), "UC_Cyan");
}

TEST(TypesTypenameTest, PrimitiveAndUserTypes) {
  constexpr auto int_name = sb::types::Typename<int>::get();
  constexpr auto dbl_sv = sb::types::Typename<double>::get_sv();
  constexpr auto struct_name = sb::types::Typename<SampleStruct>::get();
  constexpr auto deep_sv = sb::types::Typename<nested::DeepStruct>::get_sv();

  static_assert(int_name.view() == "int");
  static_assert(dbl_sv == "double");

  EXPECT_EQ(int_name.view(), "int");
  EXPECT_EQ(dbl_sv, "double");
  EXPECT_NE(struct_name.view().find("SampleStruct"), std::string_view::npos);
  EXPECT_NE(deep_sv.find("DeepStruct"), std::string_view::npos);
}

TEST(TypesResultTest, ValueAndErrorPaths) {
  auto ok = [](int x) -> sb::Result<int> { return x * 2; };
  auto fail = []() -> sb::Result<int> { return std::unexpected("boom"); };
  auto ok_void = []() -> sb::Result<void> { return {}; };
  auto fail_void = []() -> sb::Result<void> { return std::unexpected("void_err"); };

  auto r1 = ok(21);
  ASSERT_TRUE(r1.has_value());
  EXPECT_EQ(*r1, 42);

  auto r2 = fail();
  ASSERT_FALSE(r2.has_value());
  EXPECT_EQ(r2.error(), "boom");

  EXPECT_TRUE(ok_void().has_value());
  auto r4 = fail_void();
  ASSERT_FALSE(r4.has_value());
  EXPECT_EQ(r4.error(), "void_err");
}

TEST(TypesExceptionTest, StoresTypePrefix) {
  sb::types::Exception<SampleStruct> ex;
  EXPECT_NE(ex.base_.find("SampleStruct"), std::string::npos);
  EXPECT_NE(ex.base_.find(": "), std::string::npos);
  static_assert(std::is_base_of_v<std::exception, sb::types::Exception<SampleStruct>>);
}

TEST(TypesSingletonTest, IdentityAndNonCopyable) {
  static_assert(!std::is_copy_constructible_v<CounterSingleton>);
  static_assert(!std::is_move_constructible_v<CounterSingleton>);
  static_assert(!std::is_copy_assignable_v<CounterSingleton>);
  static_assert(!std::is_move_assignable_v<CounterSingleton>);

  auto& a = CounterSingleton::Instance();
  auto& b = CounterSingleton::Instance();
  a.value = 123;
  EXPECT_EQ(&a, &b);
  EXPECT_EQ(b.value, 123);
}

TEST(TypesThreadPoolTest, EnqueueValuesVoidAndExceptions) {
  sb::types::ThreadPool::SetConfig(4);
  auto& pool = sb::types::ThreadPool::Instance();

  auto fut_val = pool.enqueue([](int x, int y) { return x + y; }, 19, 23);
  EXPECT_EQ(fut_val.get(), 42);

  std::atomic<int> sum{0};
  std::vector<std::future<void>> futs;
  constexpr int kTasks = 200;
  futs.reserve(kTasks);
  for (int i = 1; i <= kTasks; ++i) {
    futs.push_back(pool.enqueue([&sum, i]() { sum.fetch_add(i, std::memory_order_relaxed); }));
  }
  for (auto& f : futs) {
    f.get();
  }
  EXPECT_EQ(sum.load(), kTasks * (kTasks + 1) / 2);

  auto fut_err = pool.enqueue([]() -> int { throw std::runtime_error("pool_error"); });
  EXPECT_THROW(fut_err.get(), std::runtime_error);
}

TEST(TypesExceptionTest, WhatReturnsMessage) {
  struct Tag {};
  sb::types::Exception<Tag> e;
  e.base_ += "boom";
  const std::exception& as_base = e;
  EXPECT_EQ(std::string(as_base.what()), e.base_);
}

namespace {
template <typename F, typename... Args>
concept Enqueueable = requires(sb::types::ThreadPool& pool, F f, Args&&... args) {
  pool.enqueue(f, std::forward<Args>(args)...);
};
}  // namespace

TEST(TypesThreadPoolTest, ArgumentsAreMovedInAndReferencesNeedStdRef) {
  auto& pool = sb::types::ThreadPool::Instance();
  auto take = [](std::unique_ptr<int> p) { return *p; };
  EXPECT_EQ(pool.enqueue(take, std::make_unique<int>(7)).get(), 7);

  auto set = [](int& out) { out = 42; };
  static_assert(!Enqueueable<decltype(set), int&>, "a reference parameter would write to a copy");
  int value = 0;
  pool.enqueue(set, std::ref(value)).get();
  EXPECT_EQ(value, 42);
}

TEST(TypesEnumStrTest, ValueWithoutAnEnumeratorIsEmpty) {
  static_assert(sb::types::EnumStr<static_cast<Color>(7)>::get().view().empty());
  static_assert(sb::types::EnumStr<static_cast<UnscopedColor>(1)>::get().view() == "UC_Magenta");
}

TEST(TypesTypenameTest, ArrayTypesAreNotCutShort) {
  constexpr auto name = sb::types::Typename<int[3]>::get_sv();
  EXPECT_NE(name.find("[3]"), std::string_view::npos) << name;
}
