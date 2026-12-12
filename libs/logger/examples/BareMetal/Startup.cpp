// The least a Cortex-M needs before main: a vector table and initialised memory. Exits QEMU through semihosting.
#include <cstddef>
#include <cstdint>

extern "C" {
extern std::uint32_t _sidata[], _sdata[], _edata[], _sbss[], _ebss[], _estack[];
extern void (*__init_array_start[])();
extern void (*__init_array_end[])();
int main();
void TIMER0_IRQHandler();
}

volatile std::uint32_t uptime = 0;

namespace {

[[noreturn]] void exit_emulator(bool ok) {
  register std::uint32_t operation asm("r0") = 0x18;                  // SYS_EXIT
  register std::uint32_t reason asm("r1") = ok ? 0x20026 : 0x20023;  // application exit, or run-time error
  asm volatile("bkpt 0xAB" ::"r"(operation), "r"(reason) : "memory");
  while (true) {
  }
}

void fault() { exit_emulator(false); }

}  // namespace

extern "C" [[noreturn]] void Reset_Handler() {
  for (std::uint32_t *from = _sidata, *to = _sdata; to < _edata;) *to++ = *from++;
  for (std::uint32_t* to = _sbss; to < _ebss;) *to++ = 0;
  for (auto* constructor = __init_array_start; constructor < __init_array_end; ++constructor) (*constructor)();
  exit_emulator(main() == 0);
}

// 16 exceptions of the core, then the nRF51's interrupts up to the one used here, TIMER0 (number 8).
__attribute__((section(".vectors"), used)) static const void* const vectors[16 + 9] = {
    _estack,
    reinterpret_cast<const void*>(Reset_Handler),
    reinterpret_cast<const void*>(fault),  // NMI
    reinterpret_cast<const void*>(fault),  // HardFault
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    reinterpret_cast<const void*>(fault),  // SVCall
    nullptr, nullptr,
    reinterpret_cast<const void*>(fault),  // PendSV
    reinterpret_cast<const void*>(fault),  // SysTick
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    reinterpret_cast<const void*>(TIMER0_IRQHandler)};
