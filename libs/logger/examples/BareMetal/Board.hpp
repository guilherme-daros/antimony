// What an application supplies to sb::logger: here, an Arm MPS2 board with a Cortex-M4 (QEMU's mps2-an386).
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "logger/platform/LinkerBuildId.hpp"

inline volatile std::uint32_t& reg(std::uintptr_t address) {
  return *reinterpret_cast<volatile std::uint32_t*>(address);
}

// Milliseconds since reset, counted by SysTick_Handler.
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

  // The exception number: 0 in main, 15 in SysTick.
  static auto context_id() -> std::uint32_t {
    std::uint32_t ipsr = 0;
    asm volatile("mrs %0, ipsr" : "=r"(ipsr));
    return ipsr;
  }
  static auto now_ms() -> std::uint64_t { return uptime; }  // no wall clock on this board
  static auto uptime_ms() -> std::uint64_t { return uptime; }
  static auto build_id() -> std::string_view { return sb::logger::platform::linker_build_id(); }
};

// UART0 of the board.
struct Uart {
  static constexpr std::uintptr_t base = 0x40004000;
  static void init() {
    reg(base + 0x10) = 217;  // 25 MHz / 115200
    reg(base + 0x08) = 1;    // transmit enable
  }
  static void write(std::span<const std::byte> bytes) {
    for (const std::byte b : bytes) {
      while ((reg(base + 0x04) & 1) != 0) {
      }
      reg(base) = static_cast<std::uint32_t>(b);
    }
  }
};
