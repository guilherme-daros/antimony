#include "meta/Meta.hpp"
#include "meta/SparseBridge.hpp"

#include <iostream>
#include <string>

namespace msg {

enum class Msg : int { Ping = 1, Data = 5, Close = 99 };

struct Ping {};
struct Data {
  std::string payload;
};
struct Close {
  int code = 0;
};

// Mappings associate an enum value with a type
using Mappings = std::tuple<
  sb::meta::Mapping<Msg::Ping, Ping>,
  sb::meta::Mapping<Msg::Data, Data>,
  sb::meta::Mapping<Msg::Close, Close>
  >;

using Bridge = sb::meta::SparseBridge<Mappings>;

} // namespace msg

int main() {
  std::cout << "=== SparseBridge Example ===\n";

  // Create a variant from a payload type
  auto msg = msg::Bridge::make<msg::Data>("hello");
  std::cout << "Tag of Data variant: " << static_cast<int>(msg::Bridge::to_enum(msg)) << '\n';

  // Pattern match on the variant
  msg >> sb::meta::match{
             [](const msg::Ping&) { std::cout << "Got Ping\n"; },
             [](const msg::Data& d) { std::cout << "Got Data: " << d.payload << '\n'; },
             [](const msg::Close& c) { std::cout << "Got Close code=" << c.code << '\n'; },
         };

  // Create a variant from an enum tag
  auto ping = msg::Bridge::from_enum(msg::Msg::Ping);
  if (!ping) return 1;  // empty for a tag that is not mapped
  sb::meta::if_get<msg::Ping>(*ping, [](const msg::Ping&) { 
      std::cout << "Confirmed Ping via if_get\n"; 
  });

  return 0;
}
