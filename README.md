# Antimony (`sb::*`) C++23 Header-Only Library Collection

A lightweight, pure-`inline` C++23 header-only utility library collection designed for embedded Linux and systems programming.

**Requirements**: C++23 compiler (**GCC >= 14** or **Clang >= 19**) with `libstdc++ >= 14` (required for `std::expected` and template ELF section placement in `sb::logger::config::Defer`).

## Libraries

| Library | Single Header | Description |
| --- | --- | --- |
| `sb::types` | `sb_types.hpp` | `StringLiteral`, `EnumStr`, `Typename`, `Result`, `Exception`, `Singleton`, `ThreadPool` |
| `sb::meta` | `sb_meta.hpp` | `TypeFinder`, `any_of`, `Mapping`, `match`, `if_get`, `TypeBridge`, `SparseBridge` |
| `sb::container` | `sb_container.hpp` | `Bound`, `RingBuffer` (MPMC), `SlotMap`, `FibonacciHeap`, `ConcurrentHeap` |
| `sb::logger` | `sb_logger.hpp` | `Logger`, `Sink` (`Console`/`File`, `Text`/`Binary` + `""_d`, `Direct`/`Buffered`/`Async`), `NullSink` |
| `sb::event` | `sb_event.hpp` | `Listen`, `Listener`, `Notifier`, POSIX `SignalManager` |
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

For binary logging (`sb::logger::Sink<sb::logger::Binary>` + `"..."_d`), log through `SB_LOG` so the call site is recorded (a plain `Info()` call decodes as `?:0`):
```cpp
SB_LOG(DeferLogger, Info) << "Deferred log entry string "_d << 100;
```
Then pipe the output through `decoder`:
```bash
./my_app_stripped | ./decoder --elf ./my_app
```
(Both a prebuilt Linux `x86_64` `decoder` binary and standalone `decoder.cpp` source are included in the release zip.)

Listeners should call `Listen::StopListening()` in their destructor (after `Listen::Wait()` if queued notifications must still be delivered). It waits for callbacks running on other threads, which `~Listen` alone cannot do before your members are destroyed:
```cpp
~MyListener() {
  Listen::Wait();
  Listen::StopListening();
}
```

### Build, test & amalgamate from source
```bash
./scripts/build --tests --examples
ctest --test-dir build --output-on-failure

# Generate single headers into dist/
python3 scripts/amalgamate.py
```
