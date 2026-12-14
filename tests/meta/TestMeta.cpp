#include <gtest/gtest.h>

#include <string>
#include <tuple>
#include <type_traits>
#include <variant>

#include "meta/Meta.hpp"
#include "meta/SparseBridge.hpp"
#include "meta/TypeBridge.hpp"

namespace {

struct TagA {
  static constexpr int id = 1;
};
struct TagB {
  static constexpr int id = 2;
};
struct DefaultTag {
  using Default = DefaultTag;
};

constexpr auto is_tag_b = []<typename T>() { return std::is_same_v<T, TagB>; };

enum class DenseKind : std::size_t { Alpha = 0, Beta = 1, Gamma = 2, Count = 3 };
struct Alpha {
  int a = 1;
};
struct Beta {
  double b = 2.5;
};
struct Gamma {
  std::string g = "hi";
};
using DenseTuple = std::tuple<Alpha, Beta, Gamma>;

enum class SparseCode : int { Ping = 10, Pong = 42, Bye = 99 };
struct PingMsg {
  int seq = 0;
};
struct PongMsg {
  int seq = 0;
};
struct ByeMsg {
  std::string reason = "done";
};

using SparseMappings = std::tuple<sb::meta::Mapping<SparseCode::Ping, PingMsg>,
                                  sb::meta::Mapping<SparseCode::Pong, PongMsg>,
                                  sb::meta::Mapping<SparseCode::Bye, ByeMsg>>;

namespace sparse_ns {
using namespace sb::meta;
BridgeImpl(SparseMappings, SparseCode)
}  // namespace sparse_ns

}  // namespace

TEST(MetaTypeFinderTest, FindsMatchAndFallsBackToDefault) {
  using Found = sb::meta::TypeFinder_t<DefaultTag, is_tag_b, TagA, TagB, int>;
  using Fallback = sb::meta::TypeFinder_t<DefaultTag, is_tag_b, TagA, int, double>;
  using Empty = sb::meta::TypeFinder_t<DefaultTag, is_tag_b>;

  static_assert(std::is_same_v<Found, TagB>);
  static_assert(std::is_same_v<Fallback, DefaultTag>);
  static_assert(std::is_same_v<Empty, DefaultTag>);
  SUCCEED();
}

TEST(MetaAnyOfTest, MatchesAndRejectsPacks) {
  static_assert(sb::meta::any_of<is_tag_b, TagB>);
  static_assert(sb::meta::any_of<is_tag_b, TagA, TagB, int>);
  static_assert(!sb::meta::any_of<is_tag_b, TagA, int, double>);
  static_assert(!sb::meta::any_of<is_tag_b>);
  SUCCEED();
}

TEST(MetaMatchAndIfGetTest, VariantDispatch) {
  using Var = sb::meta::to_variant<std::tuple<int, double, std::string>>::type;
  static_assert(sb::meta::std_variant<Var>);
  static_assert(!sb::meta::std_variant<int>);

  Var v1 = 42;
  int result = v1 >> sb::meta::match{
                         [](int x) { return x + 1; },
                         [](double) { return -1; },
                         [](const std::string&) { return -2; },
                     };
  EXPECT_EQ(result, 43);

  Var v2 = std::string("antimony");
  std::string captured;
  EXPECT_TRUE(sb::meta::if_get<std::string>(v2, [&](const std::string& s) { captured = s; }));
  EXPECT_EQ(captured, "antimony");

  bool called = false;
  EXPECT_FALSE(sb::meta::if_get<int>(v2, [&](int) { called = true; }));
  EXPECT_FALSE(called);
}

TEST(MetaTypeBridgeTest, DenseRoundTripAndSyncConcept) {
  static_assert(sb::meta::IsSynced<DenseKind, DenseTuple>);
  using Bridge = sb::meta::TypeBridge<DenseKind, DenseTuple>;

  auto v0 = Bridge::from_enum(DenseKind::Alpha);
  auto v1 = Bridge::from_enum(DenseKind::Beta);
  auto v2 = Bridge::from_enum(DenseKind::Gamma);

  ASSERT_TRUE(v0 && v1 && v2);
  EXPECT_FALSE(Bridge::from_enum(DenseKind::Count).has_value());
  EXPECT_FALSE(Bridge::from_enum(static_cast<DenseKind>(1234)).has_value());

  EXPECT_EQ(Bridge::to_enum(*v0), DenseKind::Alpha);
  EXPECT_EQ(Bridge::to_enum(*v1), DenseKind::Beta);
  EXPECT_EQ(Bridge::to_enum(*v2), DenseKind::Gamma);
  EXPECT_TRUE(std::holds_alternative<Alpha>(*v0));
  EXPECT_TRUE(std::holds_alternative<Beta>(*v1));
  EXPECT_TRUE(std::holds_alternative<Gamma>(*v2));
}

TEST(MetaSparseBridgeTest, SparseRoundTripMakeAndMacro) {
  using Bridge = sb::meta::SparseBridge<SparseMappings>;

  static_assert(Bridge::index_of_type<PingMsg>() == 0);
  static_assert(Bridge::index_of_type<PongMsg>() == 1);
  static_assert(Bridge::index_of_type<ByeMsg>() == 2);
  static_assert(Bridge::index_of_type<int>() == std::variant_npos);

  auto v_ping = Bridge::make<PingMsg>(7);
  EXPECT_EQ(Bridge::to_enum(v_ping), SparseCode::Ping);
  EXPECT_EQ(std::get<PingMsg>(v_ping).seq, 7);

  auto v_bye = sparse_ns::from_enum(SparseCode::Bye);
  ASSERT_TRUE(v_bye.has_value());
  EXPECT_EQ(sparse_ns::to_enum(*v_bye), SparseCode::Bye);
  EXPECT_EQ(std::get<ByeMsg>(*v_bye).reason, "done");

  EXPECT_FALSE(Bridge::from_enum(static_cast<SparseCode>(1234)).has_value());

  auto v_pong = sparse_ns::make<PongMsg>();
  EXPECT_EQ(sparse_ns::to_enum(v_pong), SparseCode::Pong);
}
