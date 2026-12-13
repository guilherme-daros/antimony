#ifndef SB_EVENT_LOG_ERRORS_HPP
#define SB_EVENT_LOG_ERRORS_HPP

// The default error handler: what a listener threw, logged with Error() under the name of the event.
#include <string_view>

#include "logger/Logger.hpp"
#include "types/StringLiteral.hpp"
#include "types/Typename.hpp"

namespace sb::event {

template <typename SinkT = sb::logger::ConsoleSink>
struct LogErrors {
  template <typename Event>
  static void error(std::string_view what) {
    static constexpr auto kName = sb::types::Typename<Event>::get();
    // A binary record has little room for the domain, and type names can be long.
    if constexpr (SinkT::Encoding::binary && kName.size() >= sizeof(sb::logger::wire::MetadataEntry::domain)) {
      sb::logger::Logger<"sb::event", SinkT, sb::logger::Level::Warning>::Error() << what;
    } else {
      sb::logger::Logger<kName, SinkT, sb::logger::Level::Warning>::Error() << what;
    }
  }
};

}  // namespace sb::event

#endif  // SB_EVENT_LOG_ERRORS_HPP
