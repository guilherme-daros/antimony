#ifndef SB_LOGGER_CONFIG_OUTPUT_HPP
#define SB_LOGGER_CONFIG_OUTPUT_HPP

#include <concepts>
#include <mutex>
#include <ostream>

#include "logger/transport/Console.hpp"
#include "logger/transport/File.hpp"
#include "meta/Meta.hpp"
#include "types/StringLiteral.hpp"

namespace sb::logger::config {

template <typename T>
concept IsOutput = requires(T t) {
  { t.mutex() } -> std::same_as<std::mutex&>;
  { t.stream() } -> std::same_as<std::ostream&>;
};

using transport::Console;

template <types::StringLiteral FilePath>
using File = transport::File<FilePath>;

constexpr auto is_output = []<typename T>() { return IsOutput<T>; };

template <typename... Ts>
using Output = sb::meta::TypeFinder_t<Console, is_output, Ts...>;

}  // namespace sb::logger::config

#endif  // SB_LOGGER_CONFIG_OUTPUT_HPP
