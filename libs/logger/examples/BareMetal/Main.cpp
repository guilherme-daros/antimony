// Binary logs from a microcontroller: queued in main and in an interrupt, sent over the UART from the main loop.
#include "Board.hpp"
#include "logger/Logger.hpp"

using namespace sb::logger;
using namespace sb::logger::literals;

namespace {
using Link = Sink<Board, Serial<Uart>, Binary<Stamp::Uptime>, Async<1024>, MaxRecord<160>>;
using Log = Logger<"Firmware", Link>;
using Irq = Logger<"SysTick", Link>;
}  // namespace

extern "C" void SysTick_Handler() {
  uptime = uptime + 1;
  if (uptime == 3) {
    Irq::Warning() << "tick "_d << uptime;
  }
}

int main() {
  Uart::init();
  reg(0xE000E014) = 25'000 - 1;  // SysTick: 1 ms at 25 MHz
  reg(0xE000E010) = 7;           // enable, with interrupt, on the processor clock

  Log::Info() << "boot "_d << 42 << ' ' << 1.5F;
  while (uptime < 5) {
    Link::poll();
  }
  Log::Error() << "dropped records: "_d << Link::dropped();
  Link::flush();
  return 0;
}
