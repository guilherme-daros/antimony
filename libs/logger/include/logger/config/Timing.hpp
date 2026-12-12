#ifndef SB_LOGGER_CONFIG_TIMING_HPP
#define SB_LOGGER_CONFIG_TIMING_HPP

#include <concepts>
#include <cstdint>
#include <string_view>

#include "logger/encode/Clock.hpp"
#include "meta/Meta.hpp"

namespace sb::logger::config {

template <typename T>
concept IsTiming = requires(T t) {
  { t.get() } -> std::same_as<std::string_view>;
  { t.width() } -> std::same_as<uint8_t>;
};

using encode::Timestamp;
using encode::Uptime;

constexpr auto is_timing = []<typename T>() { return IsTiming<T>; };

template <typename... Ts>
using Timing = sb::meta::TypeFinder_t<Timestamp, is_timing, Ts...>;

}  // namespace sb::logger::config

#endif  // SB_LOGGER_CONFIG_TIMING_HPP
