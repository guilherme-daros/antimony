// Built with one macro defined at a time; every variant must fail with its own message.
#include "logger/Logger.hpp"

using namespace sb::logger;

#if defined(UNKNOWN_OPTION)
struct Typo {};
using L = Logger<"x", Sink<Typo>>;
#elif defined(TWO_TRANSPORTS)
using L = Logger<"x", Sink<File<"a">, File<"b">>>;
#elif defined(TWO_ENCODINGS)
using L = Logger<"x", Sink<Text<>, Binary<>>>;
#elif defined(TWO_DELIVERIES)
using L = Logger<"x", Sink<Buffered<16>, Async<>>>;
#elif defined(OPTION_WITHOUT_SINK)
using L = Logger<"x", File<"a">>;
#elif defined(LONG_DOMAIN)
using L = Logger<"a-domain-name-that-is-longer-than-31-characters", Sink<Binary<>>>;
#elif defined(EMPTY_BUFFER)
using L = Logger<"x", Sink<Buffered<0>>>;
#elif defined(SMALL_QUEUE)
using L = Logger<"x", Sink<Async<64>>>;
#elif defined(BAD_PORT)
struct NoWrite {};
using L = Logger<"x", Sink<Serial<NoWrite>>>;
#else
using L = Logger<"x">;  // proves that the file itself compiles
#endif

int main() { L::Info() << 1; }
