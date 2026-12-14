# Antimony (`sb::*`) C++23 Header-Only Library Collection

A lightweight, pure-`inline` C++23 header-only utility library collection designed for embedded Linux and systems programming.

**Requirements**: C++23 compiler (**GCC >= 14** or **Clang >= 19**) with `libstdc++ >= 14` (required for `std::expected` and the ELF section placement behind binary logging).

## Libraries

| Library | Single Header | Description |
| --- | --- | --- |
| `sb::types` | `sb_types.hpp` | `StringLiteral`, `EnumStr`, `Typename`, `Result`, `Exception`, `Singleton`, `ThreadPool` |
| `sb::meta` | `sb_meta.hpp` | `TypeFinder`, `any_of`, `Mapping`, `match`, `if_get`, `TypeBridge`, `SparseBridge` |
| `sb::container` | `sb_container.hpp` | `Bound`, `RingBuffer` (MPMC), `SlotMap`, `FibonacciHeap`, `ConcurrentHeap` |
| `sb::logger` | `sb_logger.hpp` | `Logger`, `Sink` (`Console`/`File`/`Serial`, `Text`/`Binary` + `""_d`, `Direct`/`Buffered`/`Async`), `NullSink` |
| `sb::event` | `sb_event.hpp` | `Listen`, `Listening`, `Bus`, `Notify`, POSIX `SignalManager` |
| Everything | `antimony.hpp` | All five libraries in a single self-contained header |

All single headers are **self-contained** and use per-component `#ifndef` include guards, so you can drop in just the header you want—or mix multiple single headers together—without duplicate-definition errors.

## Usage

### Single-header release zip
Download `antimony-<version>.zip` from GitHub Releases and include any header with `-std=c++23 -pthread`:

```cpp
#include "sb_logger.hpp"
// or include everything:
// #include "antimony.hpp"
```

A logger names who is logging; a sink says where and how. Loggers that share a sink share its buffer or queue:
```cpp
using Output = sb::logger::Sink<sb::logger::File<"app.log">, sb::logger::Async<1024>>;
using Motor = sb::logger::Logger<"Motor", Output>;
using Power = sb::logger::Logger<"Power", Output, sb::logger::Level::Warning>;  // Info and Debug compiled out
using Main = sb::logger::Logger<"Main">;                                        // text on the console

Motor::Info() << "rpm " << 1500;
```
Use `sb::logger::NullSink` to switch a destination off without touching the call sites.

Nothing allocates: a record is built in `MaxRecord<N>` bytes (512 by default) and cut with `...` if it does not fit.
`Async<bytes>` queues records. Without an operating system, give the sink your own platform and transport, and call
`poll()` from the main loop:
```cpp
struct Board {                 // your critical section and clock
  struct Lock { void lock(); void unlock(); };   // must nest safely if you log from interrupts
  static constexpr bool has_threads = false;
  static std::uint32_t context_id();
  static std::uint64_t now_ms();
  static std::uint64_t uptime_ms();
};
struct Uart {
  static void write(std::string_view bytes);
  static void flush();
};
using Link = sb::logger::Sink<Board, Uart, sb::logger::Async<4096>>;
Link::poll();
```
Interrupts stay enabled while the transport is sending. So with `Direct` or `Buffered`, a record logged from an interrupt that lands in the middle of a send is dropped and counted by `dropped()`. If you log from interrupts, use `Async`, which queues the record.

[`libs/logger/examples/BareMetal`](libs/logger/examples/BareMetal) is a complete firmware for a BBC micro:bit v1 (nRF51822, Cortex-M0), run in QEMU by `scripts/baremetal_example.sh`. To use binary logs in your own firmware:
- in your linker script, name the region for constants and include [`libs/logger/platform/sb_logger.ld`](libs/logger/platform/sb_logger.ld) inside `SECTIONS`, so that log text stays in the ELF file and out of flash;
- link with `-Wl,--build-id`, and return `sb::logger::platform::linker_build_id()` from your platform's `build_id()`.

Flash used by the example, built with `-Os` and newlib-nano (RAM is 1 KB, almost all of it the queue):

| Logging | Flash |
| --- | --- |
| Binary | 3.1 KB |
| Text, no floating point | 6.2 KB |
| Text, with floating point | 124 KB |

The last is the standard library's floating point formatting. On a small device, log floats in binary.

For binary logging (`sb::logger::Sink<sb::logger::Binary<>>` + `"..."_d`), the device sends ids and raw arguments, and `decoder` turns them back into text:
```bash
./my_app_stripped | ./decoder --elf ./my_app --src ./src
```
The call site travels as a hash of the file name and a line number, so no path is in the binary. `--src` (repeatable) gives the decoder the names behind the hashes; without it they show as `#1a2b3c4d:42`.

Instead of keeping the program and its sources, keep a dictionary file for each build:
```bash
./decoder --elf ./my_app --src ./src --write-dict my_app.sbdict
./decoder --dict my_app.sbdict --log device.bin
```
In CMake, `sb_logger_add_dictionary(my_app SOURCES src)` (from `cmake/SbLoggerDictionary.cmake`) writes it after every link. 32- and 64-bit little-endian ELF files are read.

`Binary<sb::logger::Stamp::Uptime>` adds a timestamp.

A binary stream is COBS-framed with a CRC-16, so a reader can join at any point, for example on a serial port. The sender names its build before the first record and every 5 seconds of logging after that (`Binary<Stamp, ResendMs>`); the decoder refuses records from another build, and marks those it cannot yet check as `[unverified]`. Link with `-Wl,--build-id`. To send over your own port:
```cpp
struct Uart { static void write(std::span<const std::byte> bytes); };
using Link = sb::logger::Sink<sb::logger::Serial<Uart>, sb::logger::Binary<>>;
```
```bash
stty -F /dev/ttyUSB0 115200 raw
./decoder --elf ./my_app --src ./src --log /dev/ttyUSB0
```

(Both a prebuilt Linux `x86_64` `decoder` binary and standalone `decoder.cpp` source are included in the release zip.)

A listener derives from `sb::event::Listen<Events...>` and is created as `sb::event::Listening<MyListener>`, which registers it once it is fully constructed and unregisters it before it is destroyed. It cannot be `final`, copied or moved.
```cpp
sb::event::Listening<MyListener> listener;
sb::event::Notify<MyEvent>();
listener.Wait();  // destruction drops notifications that are still queued
```

Where callbacks run is set by the event's bus: `using Bus = sb::event::Bus<...>;` inside the event, or `DefaultBus`. An `Async` bus has one thread of its own, so its callbacks run one at a time and in order; a `Queued` bus runs them in `Bus::poll()`, a `Direct` bus at once. `Bus::wait()` waits for what is queued. What a listener throws is logged with `Error()`, or goes to your `OnError<Handler>`. `Notify` rejects views and reference parameters; `NotifySync` takes both. Nothing is allocated: a queue has a fixed number of slots (`Async<64>`, `Queued<16>`) of `MaxEvent<64>` bytes. A full `Async` queue blocks the sender unless you choose `Overflow::Drop`; a full `Queued` queue, and a callback notifying its own full bus, drop and count in `Bus::dropped()`.

Enable each signal you listen for by name with `SignalManager::enable()`. Signal listeners run on `sb::system::SignalBus`, apart from other events, and `SignalManager::dropped()` counts signals that came faster than they could be passed on.

On a target without an operating system, name your own platform (a `Lock`, `context_id()` and `has_threads = false`) and an error handler in the bus, and call `Bus::poll()` from the main loop; `Notify` may be called from an interrupt. See `libs/event/examples/BareMetal`. A real crash (`SIGSEGV`, `abort()`, ...) will likely end the process before a listener runs.

### Build, test & amalgamate from source
```bash
./scripts/build --tests --examples
ctest --test-dir build --output-on-failure

# Generate single headers into dist/
python3 scripts/amalgamate.py
```
