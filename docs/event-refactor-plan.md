# `sb::event` refactoring plan (draft 2)

For discussion. Section 1 describes the code before the refactor.

It follows `logger-refactor-plan.md`: one core for embedded Linux and bare metal, a platform type for everything that
differs, shared state with one clear owner, and invalid combinations rejected at compile time.

## 1. Where we are

`Listener<T>` does everything for one event type: registry, queueing, threading, error handling and logging. It hands
work to the process-wide `ThreadPool`. `SignalManager` feeds signals into it through a pipe and its own thread.

This describes the working tree with `Listening<T>`, which is not committed yet.

### Confirmed by probe programs

GCC 15.2 on x86-64 Linux, 16 hardware threads.

| Problem | Detail |
| --- | --- |
| `Wait()` inside a callback of the same event hangs | The callback waits for its own task |
| Two listeners destroying each other from callbacks hang | Each destructor waits for the other's callback |
| One listener is called concurrently | 9,677 of 10,000 `Notify` calls overlapped another; 1 arrived out of order |
| `Notify` gets quadratically slower with a backlog | 5,000 pending: 16 ms. 40,000 pending: 1,110 ms. Each call scans every future |
| The queue has no limit | A stuck listener never pushes back on the sender |
| `Notify` allocates | 12.2 allocations per call with 3 listeners; `NotifySync` 3.0 |
| Slow listeners delay signals | Two listeners sleeping 500 ms held up a `SIGUSR1` callback for 480 ms |
| Signals are lost silently | 200,000 raised in a loop, 104,477 delivered |
| `SignalManager::enable` races | ThreadSanitizer data race on `enabled_signals_` |
| Reference arguments are copied | `NotifySync<E, int&>`: the listener's write never reaches the caller |
| Bare metal does not build | `event/Listen.hpp` fails on Cortex-M4 at `std::mutex` |

### From reading the code

- The pool is shared with the rest of the program. `Notify` calls `ThreadPool::SetConfig(2)`, which changes the size
  of a pool not yet created and does nothing to one that already exists.
- Every event type instantiates its own logger, always on the console.
- `Listener<T>::notify_list()` exposes the registry without its lock.
- The core depends on exceptions, `std::future`, `std::thread::id` and the heap.

## 2. Target layers

```
 call site     Listen, Listening<T>, Notify      types checked, arguments taken
     |
 record        arguments -> one fixed-size slot  what a queued notification is
     |
 delivery      Direct | Queued | Async           when and on which context callbacks run
     |
 dispatch      registry walk, cancellation       who is called; safe removal
     |
 platform      Lock, context, Worker             Posix or yours

 sources       Signals (Linux), your interrupts  call Notify like any other code
```

Rules between layers:
- A layer only knows the one below it.
- Queue, worker, lock and drop count belong to the **bus**, never to an event type.
- The core includes no signal or iostream headers. It reaches `sb::logger` only through the error handler.

## 3. Configuration model (proposed: one `Bus` per event)

An event says *what happened*. A bus says *where and when callbacks run*, and owns everything that must be shared.
This is the logger's `Logger` and `Sink` split.

```cpp
namespace sb::event {
template <typename... Options> struct Bus;   // delivery, platform, slot size, error handler: any order, each at most once
}
```

| Category | Choices | Default |
| --- | --- | --- |
| Delivery | `Direct`, `Queued<slots>`, `Async<slots, Overflow>` | `Async` with threads, otherwise `Queued` |
| Platform | `Posix` or your own (see section 5) | `Posix` on Linux, otherwise required |
| Slot size | `MaxEvent<bytes>` | 64 |
| Errors | `OnError<Handler>` | `LogErrors<ConsoleSink>` where there is a console, otherwise required |

`DefaultBus` is `Bus<>`. `NullBus` delivers nothing, to switch events off without touching call sites.

A listener that throws is logged with `::Error`. `LogErrors<SinkT>` writes through
`sb::logger::Logger<EventName, SinkT, Level::Warning>`, so `Debug` and `Info` are compiled out. A target without a
console names its own sink, or its own handler: errors are never silent by default.

`Queued` holds notifications until you call `Bus::poll()`. `Async` drains them on **one worker per bus**, so
callbacks of a bus run one at a time and in order. Events that must not hold each other up go on different buses.

### Use

```cpp
namespace app {
using Control = sb::event::Bus<sb::event::Async<64>>;
}

struct Motion {
  using Bus = app::Control;                 // optional; DefaultBus without it
  virtual void onMotion(int rpm) = 0;
  void operator()(int rpm) { onMotion(rpm); }
};

class Motor : public sb::event::Listen<Motion> {
  void onMotion(int rpm) override;
};

sb::event::Listening<Motor> motor;          // unchanged: registers itself
sb::event::Notify<Motion>(1200);            // queued on app::Control
sb::event::NotifySync<Motion>(1200);        // called here, now
app::Control::wait();                       // per bus
app::Control::dropped();                    // notifications lost to a full queue
```

### Who owns what

| State | Owner |
| --- | --- |
| Link in the registry, active call count | The listener object, inside `Listen` |
| List head per event type | Dispatch |
| Queue, worker, lock, drop count | `Bus` type |

The registry is an intrusive list: each listener carries its own link, so registering never allocates and there is
no maximum number of listeners.

### Behaviour to preserve

- Registration happens through `Listening<T>`, after construction and before destruction.
- Once destruction returns, no callback of that listener is running or will start.
- A listener may unsubscribe itself from its own callback.
- A notification queued before a listener registered is not delivered to it. Each link records when it joined.

### Rules that change

- `Wait()` from a callback on the same bus returns `false` at once instead of hanging.
- `Notify` from a callback never blocks on a full queue of its own bus. It drops and counts.
- Destroying **another** listener from a callback is safe on the same single-worker bus. Across buses, or with
  `NotifySync` from several threads, two listeners destroying each other can still hang. This is documented, not
  solved.

### Migration

| Today | After |
| --- | --- |
| `Listen<E>`, `Listening<T>` | unchanged |
| `Notify<E>(...)`, `NotifySync<E>(...)` | unchanged |
| `listener.Wait()` | still works; waits for the buses of its events |
| `Listener<E>::Wait()` | `E::Bus::wait()` |
| `Listener<E>::notify_list()` | removed; `listener_count<E>()` for tests |
| Callbacks may run concurrently | one at a time per bus |
| Listener errors are printed | still logged with `::Error`; the bus can change the sink or handler |
| `Notify` accepts views | compile error; pass an owning type, or use `NotifySync` |
| `Signals.hpp`, `SignalManager.hpp` | same names, Linux only |

## 4. Combinations to reject at compile time

| Combination | Proposed result |
| --- | --- |
| An option that is not a delivery, platform, slot size or error handler | error |
| Two options of one category | error |
| No platform on a target other than Linux | error |
| `Async` on a platform without threads | error |
| `Queued<0>`, `Async<0>` | error |
| Arguments that do not fit in a slot, on `Notify` | error, naming `MaxEvent<bytes>` |
| Reference parameters on `Notify` | error, pointing to `NotifySync` |
| A view (`std::ranges::view`, such as `std::span` or `std::string_view`) as an argument to `Notify` | error, pointing to `NotifySync` |
| No error handler on a target without a console | error |
| Arguments that can throw when moved, on `Notify` | error |
| `Listen` of events on different buses without a matching platform | error |

Not checkable: a raw pointer, including a C string, or a view held inside your own type, can outlive its data while
queued. The documentation should say that a queued argument owns what it refers to, or points to static data.

## 5. Targets: embedded Linux and bare metal

The core needs no heap, threads, exceptions, RTTI or file system.

```cpp
struct Board {
  struct Lock { void lock(); void unlock(); };   // for example, mask interrupts
  static std::uintptr_t context_id();            // main loop or interrupt number
  static constexpr bool has_threads = false;
};

using Irq = sb::event::Bus<Board, sb::event::Queued<16>>;
```

| Concern | Embedded Linux (`Posix`) | Bare metal (yours) |
| --- | --- | --- |
| Lock | `std::mutex` | critical section |
| Delivery | worker thread | you call `Bus::poll()` from the main loop |
| Full queue | block by default, or drop | drop and count; never block |
| Destroying a listener | waits for running callbacks | from the main loop only, never from an interrupt |
| `Notify` from an interrupt | not applicable | allowed on `Queued`; `NotifySync` is not |
| Event sources | signals | your interrupt handlers |

What this changes in the core:
- **Fixed-size slots and a ring per bus.** They replace `std::function`, `std::future` and `shared_ptr`.
- **Intrusive registry.** It replaces `std::unordered_map`.
- **Exceptions are optional.** Callbacks are wrapped only when `__cpp_exceptions` is defined.
- **Atomics are not assumed**, for Cortex-M0.
- **One way out for errors.** The core calls the bus's handler; `LogErrors` is the only part that uses `sb::logger`.

Signals stay Linux-only. The handler still only writes to a pipe, and a source thread calls `Notify`. Dropped writes
are counted, and `enable` becomes thread safe.

`sb::event` already depends on `sb::logger`, so it reuses the logger's `Posix` `Lock` and `Worker`.

## 6. Proposed layout

```
event/
  Listen.hpp            Listen and Listening
  Notifier.hpp          Notify and NotifySync
  Bus.hpp               Bus and NullBus: composes the layers, owns shared state, validates options
  Slot.hpp              fixed-size record of one notification
  delivery/{Direct,Queued,Async}.hpp
  dispatch/Registry.hpp intrusive list, cancellation
  platform/{Concept,Posix}.hpp
  LogErrors.hpp         the default error handler, over sb::logger
system/
  Signals.hpp           Linux only
  SignalManager.hpp     Linux only
```

## 7. Phases

Each phase builds, passes the tests and can be reviewed on its own.

| # | Phase | Contents | Changes behaviour? |
| --- | --- | --- | --- |
| 0 | Safety net | Commit the current fixes; tests for the behaviour to preserve; fix the quadratic scan | no |
| 1 | Split and platform boundary | Move code into the layers; `Posix` platform; bare-metal compile check in CI, as a report | no |
| 2 | Buses | `Bus`, one worker per bus, the checks in section 4, error handler | yes: order, errors, API |
| 3 | No allocation | Intrusive registry, slots, ring, overflow policy, no exceptions required | yes: limits and overflow |
| 4 | Signals | Thread-safe `enable`, dropped-signal count, signal bus | yes: small API |
| 5 | Bare-metal proof | Interrupt-driven example in QEMU (micro:bit), size report | no |

The compile check becomes required at the end of phase 3. Phases 2 and 3 both break the API, so they should ship in
the same release.

Also touched: `scripts/amalgamate.py`, `CMakeLists.txt`, `check_baremetal.sh`, CI, examples and README.

### Progress

**All phases are done**, as a stack of pull requests.

Differences from the plan:
- `Name<"...">` is a bus option of its own. Buses with equal options are the same type and share a thread.
- A full `Queued` queue always drops and counts. Waiting for room could wait for the thread that has to call `poll()`.
- `OnError<Handler>` takes `template <typename Event> static void error(std::string_view)`.
- Signal listeners run on `sb::system::SignalBus`.
- The `Posix` platform of `sb::event` is its own type, which borrows the logger's `Worker`.

The bare-metal example runs on an emulated BBC micro:bit (Cortex-M0): 2.3 KB of flash, 212 bytes of RAM, no heap.
Not tried on real hardware.

## 8. Assumptions

Correct any that are wrong.
- `sb::event` now targets bare metal too. The logger plan says it stays Linux-only; this plan replaces that.
- Self-registration through `Listening<T>` stays.
- Events stay interfaces with an `operator()`.
- The API may break, in the same 2.0.0 release as the logger.

## 9. Decisions

| Question | Decision |
| --- | --- |
| Workers per bus | One |
| Listener errors | Logged with `::Error` by default, `Floor` set to `Warning` |
| Views passed to `Notify` | Rejected at compile time |
| Full queue on Linux | Block, as the logger does; a callback notifying its own full bus drops and counts |
| Priorities between events | Not needed |
