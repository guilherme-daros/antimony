// What an application supplies to sb::logger: here, a BBC micro:bit v1 (nRF51822, Cortex-M0), QEMU's "microbit".
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "logger/platform/LinkerBuildId.hpp"

inline volatile std::uint32_t& reg(std::uintptr_t address) {
  return *reinterpret_cast<volatile std::uint32_t*>(address);
}

// Milliseconds since reset, counted by the timer interrupt.
extern volatile std::uint32_t uptime;

struct Board {
  // Masks interrupts, and puts them back as they were, so that it nests and works inside a handler.
  class Lock {
   public:
    void lock() {
      std::uint32_t primask = 0;
      asm volatile("mrs %0, primask\n cpsid i" : "=r"(primask)::"memory");
      saved_ = primask;
    }
    void unlock() { asm volatile("msr primask, %0" ::"r"(saved_) : "memory"); }

   private:
    std::uint32_t saved_ = 0;
  };

  static constexpr bool has_threads = false;

  // The exception number: 0 in main, 24 in the TIMER0 interrupt.
  static auto context_id() -> std::uint32_t {
    std::uint32_t ipsr = 0;
    asm volatile("mrs %0, ipsr" : "=r"(ipsr));
    return ipsr;
  }
  static auto now_ms() -> std::uint64_t { return uptime; }  // no wall clock on this board
  static auto uptime_ms() -> std::uint64_t { return uptime; }
  static auto build_id() -> std::string_view { return sb::logger::platform::linker_build_id(); }
};

// TIMER0, set to interrupt every millisecond. The nRF51 has no SysTick.
struct Timer {
  static constexpr std::uintptr_t base = 0x40008000;
  static void start() {
    reg(base + 0x510) = 4;         // prescaler: 16 MHz / 2^4 = 1 MHz
    reg(base + 0x540) = 1000;      // compare at 1000 ticks
    reg(base + 0x200) = 1;         // and start again from 0
    reg(base + 0x304) = 1U << 16;  // interrupt on compare
    reg(0xE000E100) = 1U << 8;     // enable interrupt 8 in the NVIC
    reg(base) = 1;                 // start
  }
  static void acknowledge() { reg(base + 0x140) = 0; }
};

// UART0, wired on the micro:bit to the USB serial port.
struct Uart {
  static constexpr std::uintptr_t base = 0x40002000;
  static void init() {
    reg(base + 0x50C) = 24;          // TXD is pin P0.24
    reg(base + 0x524) = 0x01D7E000;  // 115200 baud
    reg(base + 0x500) = 4;           // enable
    reg(base + 0x008) = 1;           // start transmitting
  }
  static void write(std::span<const std::byte> bytes) {
    for (const std::byte b : bytes) {
      reg(base + 0x11C) = 0;
      reg(base + 0x51C) = static_cast<std::uint32_t>(b);
      while (reg(base + 0x11C) == 0) {
      }
    }
  }
};
