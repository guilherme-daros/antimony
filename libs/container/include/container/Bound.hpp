#ifndef SB_CONTAINER_BOUND_HPP
#define SB_CONTAINER_BOUND_HPP

#include <cstddef>
#include <cstring>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

namespace sb {
/*
 * The Bound class owns a heap-allocated buffer, an optional auxiliary data object (Aux),
 * and a view struct (View), ensuring that none of these are destroyed until the Bound
 * wrapper itself is destroyed. It is move-safe: moving the underlying vector preserves
 * buffer addresses, so all views (string_view, span, etc.) remain valid after a move.
 *
 * The Aux type holds any additional parsed referenced by the View but not stored
 * in the raw buffer (for example, a vector of key-value pairs). Aux is  destroyed after
 * the View but before the buffer, due to reverse declaration order.
 */
template <typename View, typename Aux = std::tuple<>>
class Bound {
  std::vector<std::byte> buffer_;
  [[no_unique_address]] Aux aux_;
  View value_;

 public:
  Bound(std::vector<std::byte> buf, View val, Aux aux = {})
      : buffer_(std::move(buf)), aux_(std::move(aux)), value_(std::move(val)) {}

  Bound(const Bound&) = delete;
  Bound& operator=(const Bound&) = delete;

  Bound(Bound&&) noexcept = default;
  Bound& operator=(Bound&&) noexcept = default;

  const View& operator*() const noexcept { return value_; }
  const View* operator->() const noexcept { return &value_; }
  View& operator*() noexcept { return value_; }
  View* operator->() noexcept { return &value_; }

  std::span<const std::byte> raw() const noexcept { return buffer_; }
};
}  // namespace sb

#endif  // SB_CONTAINER_BOUND_HPP
