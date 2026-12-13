# `sb::logger` refactoring plan (draft 3)

For discussion. No library code has changed for this plan.

## 1. Where we are

`Logger.hpp` does everything in one class: level filtering, call site, text formatting, binary packing, buffering,
async hand-off, locking and writing. Each config option is picked out of a flat type list, and each delivery mode is
an `if constexpr` branch in `~LogImpl()`.

### Confirmed by probe programs

| Problem | Detail |
| --- | --- |
| Two `Async` loggers on one file race | ThreadSanitizer data race; 51,214 lines written where 40,000 were expected |
| Two outputs are accepted | `File<"a">, File<"b">` writes only to `a` |
| Unknown options are accepted | `Logger<"x", Typo, int>` compiles |
| Two `BufferConfig`s are added together | `<10>` and `<20>` give 30 |
| `Disable` breaks user code | `logging_level = ...` stops compiling (the member becomes a constant) |
| Long domains are cut | Deferred metadata keeps 31 characters |
| Long strings are cut silently | A 70,000-character argument arrives as 4,464 |
| Manipulators are encoded as pointers | `std::hex << 255` decodes as `0x63bedcd217c8255` |

### From reading the code

- `Async` ignores `BufferConfig`. `Defer` ignores `BufferConfig` and the timing option, so binary logs have no timestamp.
- Each `Async` logger type starts its own thread.
- `logging_level` is a plain static, written and read from several threads.
- The decoder accepts only 64-bit ELF files, so it cannot read a typical 32-bit embedded binary.
- The wire header uses the device's byte order.
- Host-only decoding (`decode_payload`) lives in the device header `config/Defer.hpp`.
- Every log statement builds an `ostringstream`, even when its level is filtered out.
- `Listener` and `SignalManager` create their own console loggers and force them to `Debug`.

## 2. Target layers

```
 call site       Logger<Domain, Sink>      level filter, file hash + line, operator<<
     |
 encoding        Text | Binary             arguments -> one record (bytes)
     |
 delivery        Direct | Buffered | Async when and on which thread records move on
     |
 framing         (set by encoding)         Text: lines. Binary: COBS, CRC-16, periodic build ID
     |
 transport       Console | File | Port     write bytes, flush
```

Rules between layers:
- A layer only knows the one below it, and passes **whole records** down.
- Lock, buffer, queue, thread and "build ID last sent" belong to the **sink**, never to a logger type.
- Device headers contain no decoding code. A small wire-format header is shared with the host tools.

## 3. Configuration model (decided: one `Sink` per logger)

A logger says *who* is logging. A sink says *where and how*, and owns everything that must be shared.

```cpp
namespace sb::logger {
template <typename... Options> struct Sink;   // transport, encoding, delivery: any order, each at most once
template <types::StringLiteral Domain, typename SinkT = ConsoleSink, Level Floor = Level::Debug> class Logger;
}
```

| Category | Choices | Default |
| --- | --- | --- |
| Transport | `Console`, `File<path>`, `Serial<Port>` | `Console` |
| Encoding | `Text<Clock>`, `Binary<Options>` | `Text<Timestamp>` |
| Delivery | `Direct`, `Buffered<bytes>`, `Async<bytes>` | `Direct` |
| Platform | `Posix` or your own (see section 5) | `Posix` on Linux, otherwise required |

Framing follows from the encoding and is not a separate option: `Text` writes lines, `Binary` is always COBS with a
CRC. This gives the decoder one binary format and removes a whole set of invalid combinations.

`ConsoleSink` is `Sink<>`. `NullSink` discards everything, and replaces today's `Disable` option.

### Use

```cpp
struct Uart {
  static void write(std::span<const std::byte> bytes);
};

namespace app {
using Link  = sb::logger::Sink<sb::logger::Serial<Uart>, sb::logger::Binary<>>;
using Trace = sb::logger::Sink<sb::logger::File<"trace.log">, sb::logger::Async<1024>>;
}

using Motor = sb::logger::Logger<"Motor", app::Link>;
using Power = sb::logger::Logger<"Power", app::Link>;                               // shares Motor's sink
using Sensor = sb::logger::Logger<"Sensor", app::Trace, sb::logger::Level::Warning>; // Info and Debug compiled out
using Main  = sb::logger::Logger<"Main">;                                           // text on the console

Motor::Info() << "Starting at rpm "_d << rpm;
Motor::logging_level = sb::logger::Level::Error;   // per logger, at run time
app::Link::flush();                                // per sink
```

Switching a destination off for a build is one line: `using Link = sb::logger::NullSink;`. Call sites do not change.

### Who owns what

| State | Owner |
| --- | --- |
| Domain, run-time level, compile-time floor | `Logger` |
| Buffer, queue, worker thread, build ID timer | `Sink` type |
| Lock and the open file or port | Transport |

Two `Sink`s with identical options are the same type, so they share state automatically. Two different sinks on one
transport share only the transport lock, which is taken for each whole record, including by async workers.

### Migration

| Today | After |
| --- | --- |
| `Logger<"x">` | unchanged |
| `Logger<"x", File<"a.log">>` | `Logger<"x", Sink<File<"a.log">>>` |
| `Logger<"x", Async>` | `Logger<"x", Sink<Async<1024>>>` |
| `Logger<"x", BufferConfig<2048>>` | `Logger<"x", Sink<Buffered<2048>>>` |
| `Logger<"x", Defer>` | `Logger<"x", Sink<Binary<>>>` |
| `Logger<"x", Uptime>` | `Logger<"x", Sink<Text<Uptime>>>` |
| `Logger<"x", Disable>` | `Logger<"x", NullSink>` |
| `Logger<...>::flush()` | still works; forwards to the sink |

## 4. Combinations to reject at compile time

| Combination | Proposed result |
| --- | --- |
| An option that is not a transport, encoding, delivery or platform | error |
| No platform on a target other than Linux | error |
| `Console` or `File` on a platform without them | error |
| Two options of one category | error |
| A sink option passed straight to `Logger` | error, with a message pointing to `Sink<...>` |
| A `Serial<Port>` whose `Port` has no suitable `write` | error |
| Domain longer than the metadata field | error |
| `Buffered<0>`, or an `Async` queue too small for one record | error |

`Buffered` with `Async` can no longer be written, because both are deliveries.

Still not checkable: two different sinks on the same transport with different encodings. The transport lock keeps
the bytes whole, but text mixed into a binary stream would be rejected by the decoder, and could take the next frame
with it. The documentation should say: one transport, one sink.

## 5. Targets: embedded Linux and bare metal (decided: both)

One core, with everything that differs behind a platform type. The core needs no heap, threads, exceptions, RTTI or
file system.

```cpp
struct Board {
  struct Lock { void lock(); void unlock(); };          // for example, mask interrupts
  static std::uint32_t now_ms();                        // timestamps and build ID resending
  static std::uint32_t context_id();                    // thread, task or interrupt number
  static std::span<const std::byte> build_id();         // from a linker script symbol
};

using Link = sb::logger::Sink<Board, sb::logger::Serial<Uart>, sb::logger::Binary<>, sb::logger::Async<4096>>;
```

| Concern | Embedded Linux (`Posix`) | Bare metal (yours) |
| --- | --- | --- |
| Lock | `std::mutex` | critical section |
| `Async` | worker thread drains the queue | you call `Link::poll()` from the main loop or an idle task |
| Full queue | block or drop, your choice | drop and count; never block |
| Build ID | read from the running program | linker script symbol |
| Flush at exit | automatic | call `flush()` yourself |
| Removing metadata | `objcopy` | linker script sections that are not loaded into flash |

What this changes in the core:
- **Fixed-size records.** A record is built in a buffer of compile-time size, and a record that does not fit is
  marked as cut.
- **A byte queue for `Async`.** It replaces today's queue of `std::function`, which allocates.
- **No iostream in the core.** Numbers are formatted with `std::to_chars`. Types with their own `operator<<` work
  through an optional adapter, for `std` streams or yours.
- **Atomics are not assumed.** Cores such as Cortex-M0 have no compare-and-swap, so the queue must be able to use
  the platform lock.
- **Metadata addressing.** The code treats a section start of address 0 as "no section". A linker script often
  places unloaded sections at 0, so this check has to change.

Only `sb::logger` and what it uses from `types`, `meta` and `container` would be ported. `sb::event` stays
Linux-only.

## 6. Proposed layout

```
logger/
  Logger.hpp            front end only
  Level.hpp
  CallSite.hpp          consteval file hash and line
  Sink.hpp              Sink and NullSink: composes the layers, owns shared state, validates options
  Record.hpp            fixed-size record buffer
  wire/Format.hpp       record layout, argument tags, byte order (device and host)
  encode/{Text,Binary}.hpp
  delivery/{Direct,Buffered,Async,ByteQueue}.hpp
  framing/Cobs.hpp
  transport/{Console,File,Serial}.hpp
  platform/{Concept,Posix}.hpp
  platform/sb_logger.ld linker script fragment for bare metal
tools/
  decoder.cpp
  Decode.hpp            host-only decoding
  Dictionary.hpp        read ELF32/ELF64, write and load the dictionary
```

## 7. Phases

Each phase builds, passes the tests and can be reviewed on its own.

| # | Phase | Contents | Changes behaviour? |
| --- | --- | --- | --- |
| 0 | Safety net | Commit the current fixes; add exact-output tests for text and binary | no |
| 1 | Split and platform boundary | Move code into the layers; `Posix` platform; move decoding to `tools/`; add a bare-metal compile check to CI | no |
| 2 | Sinks and validation | `Sink`, shared state per sink, the checks in section 4 | yes: API; fixes the async race |
| 3 | No allocation | Fixed-size records, byte queue, `poll()`, overflow policy, no iostream in the core | yes: limits and overflow |
| 4 | Binary protocol v2 | Hashed call site (remove `SB_LOG`), little-endian, optional timestamp, manipulators | yes: wire format |
| 5 | Serial | `Cobs`, CRC-16, periodic build ID, `Serial<Port>` | yes: wire format |
| 6 | Dictionary | Writer and reader, ELF32 and ELF64, CMake helper | decoder command line |
| 7 | Bare-metal proof | Linker script, an example that runs in an emulator, size report | no |

The CI compile check in phase 1 (for example `arm-none-eabi-g++ -fno-exceptions -fno-rtti`) starts as a report and
becomes required at the end of phase 3, when the core no longer needs the hosted library. Phases 4 and 5 both change
the wire format, so they should ship in the same release.

Also touched: `scripts/amalgamate.py`, `CMakeLists.txt`, the release workflow, examples, README, and the logger use
in `sb::event`.

### Progress

**Phases 0 and 1 are done.**
- `tests/logger/TestGolden.cpp` pins the exact output, and passed unchanged before and after the split.
- `wire/`, `encode/`, `delivery/`, `transport/` and `platform/` exist. The `config/` headers keep the current option
  names as thin aliases until phase 2 replaces them.
- Decoding moved to `tools/Decode.hpp`, so `decode_payload` is no longer part of `sb_logger.hpp`.
- State is still owned per logger type, so the async race is still there until phase 2.
- `scripts/check_baremetal.sh` compiles `Level.hpp`, `wire/Format.hpp` and `platform/Concept.hpp` for a Cortex-M4.
  `Logger.hpp` does not build there yet; CI reports this without failing.

**Phase 2 is done.** `Sink` replaces the option list, and `config/` and `specializations/` are gone. Shared state is
keyed by transport and delivery, so option order cannot split it. Until phase 3, `Async<N>` counts records, not bytes,
and the platform option only supplies the context id. `Serial` arrives with phase 5.

**Phase 3 is done.** Records have a fixed size (`MaxRecord<N>`, 512 by default), `Async<bytes>` is a byte queue with
`poll()` and a drop count, and the whole logger compiles for a Cortex-M4 (a required CI job). Differences from the
plan:
- Linux formats with `std::ostream` over the fixed record, so manipulators and `operator<<` work as before. Other
  platforms use `TextWriter`, or their own `TextStream`.
- Without threads, `Async` writes outside the lock, so its transport must not be shared with another delivery.
- Manipulators on a binary sink are now a compile error instead of garbage.

**Phase 4 is done.** Binary records carry a file hash and line (`SB_LOG` is gone), every integer is little-endian,
`Binary<Stamp::Uptime>` adds a timestamp, and `std::hex`, `std::dec` and `std::oct` work. Metadata is one entry per
domain and level. `decoder --src` resolves file names until the dictionary arrives.

**Phase 5 is done.** A binary stream is COBS-framed with a CRC-16 and protocol version 2, the build ID is announced
before the first record and then every `ResendMs` (5 s), and `Serial<Port>` sends over your own port. The decoder
refuses another build and marks records `[unverified]` until the IDs are known to match.

**Phase 6 is done.** `decoder --write-dict` turns a program (ELF32 or ELF64) and its sources into a dictionary,
`decoder --dict` decodes with it, and `sb_logger_add_dictionary()` does the first in CMake. `--elf` decoding is kept.

**Phase 7 is done.** `libs/logger/platform/sb_logger.ld` keeps metadata out of flash, `examples/BareMetal` runs on an
emulated BBC micro:bit (Cortex-M0, QEMU `microbit`) and its UART stream decodes with a dictionary, and CI runs it. Flash: 3.1 KB
binary, 6.2 KB text without floating point, 124 KB text with it (`std::to_chars`). Not tried on real hardware.
- Binary logging needs GCC 14 or newer, or Clang. GCC 13 ignores section attributes on statics in templates, so it
  is now a compile error there (before, log text was silently flashed).

**After phase 7:** without threads, no delivery sends while holding the platform lock, which may mask interrupts. A
record logged from an interrupt during a `Direct` or `Buffered` send is dropped and counted.

## 8. Assumptions

Taken from our discussion; correct any that are wrong.
- Call sites use the hashed file name and line, with no macro.
- The decoder reads a generated dictionary.
- The build ID is resent periodically.
- Serial is a transport you supply through a `Port` type, and your device has its own iostream.

## 9. Open questions

1. **What is the bare-metal target?** Core, compiler and version, standard library, and any RTOS. This decides what
   the core may use, and which emulator phase 7 targets.
2. **Do you log from interrupt handlers?** If so, `Async` must be safe to call there, and the lock must be an
   interrupt mask.
3. **May the API break?** The migration table above is a breaking change. I recommend no compatibility layer, and
   releasing 2.0.0.
4. **Should binary records carry a timestamp?** I recommend optional.
5. **Should `sb::event` log at all?** I recommend off by default, with a sink you can supply.
6. **Keep `--elf` decoding** next to the dictionary, or replace it?
