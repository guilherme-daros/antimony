#ifndef SB_LOGGER_CONFIG_DEFER_HPP
#define SB_LOGGER_CONFIG_DEFER_HPP

#include "logger/encode/Binary.hpp"

namespace sb::logger::config {

struct Defer {};

using encode::ArgType;
using encode::DeferredString;
using encode::DeferredStringStorage;
using encode::LogMetadata;
using encode::MetadataEntry;
using encode::PacketHeader;

namespace detail {
using encode::serialize_arg;
using encode::write_string;
using encode::write_tag;
}  // namespace detail

}  // namespace sb::logger::config

#endif  // SB_LOGGER_CONFIG_DEFER_HPP
