# Antimony (`sb::*`) C++23 Header-Only Library Collection

A lightweight, pure-`inline` C++23 header-only utility library collection designed for embedded Linux and systems programming.

**Requirements**: C++23 compiler (**GCC >= 14** or **Clang >= 19**) with `libstdc++ >= 14` (required for `std::expected` and template ELF section placement in `sb::logger::config::Defer`).

## Libraries

| Library | Single Header | Description |
| --- | --- | --- |
| `sb::types` | `sb_types.hpp` | `StringLiteral`, `EnumStr`, `Typename`, `Result`, `Exception`, `Singleton`, `ThreadPool` |
| `sb::meta` | `sb_meta.hpp` | `TypeFinder`, `any_of`, `Mapping`, `match`, `if_get`, `TypeBridge`, `SparseBridge` |
| `sb::container` | `sb_container.hpp` | `Bound`, `RingBuffer` (MPMC), `SlotMap`, `FibonacciHeap`, `ConcurrentHeap` |
| `sb::logger` | `sb_logger.hpp` | Compile-time configured logger (`Console`/`File`, `Buffer`, `Async`, `Defer` + `""_d`, `Disable`) |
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

For deferred binary logging (`sb::logger::config::Defer` + `"..."_d`), log through `SB_LOG` so the call site is recorded (a plain `Info()` call decodes as `?:0`):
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
