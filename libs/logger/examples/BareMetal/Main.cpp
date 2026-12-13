// Binary logs from a microcontroller: queued in main and in an interrupt, sent over the UART from the main loop.
#include "Board.hpp"
#include "logger/Logger.hpp"

using namespace sb::logger;
using namespace sb::logger::literals;

namespace {
using Link = Sink<Board, Serial<Uart>, Binary<Stamp::Uptime>, Async<1024>, MaxRecord<160>>;
using Log = Logger<"Firmware", Link>;
using Irq = Logger<"Timer", Link>;
}  // namespace

extern "C" void TIMER0_IRQHandler() {
  Timer::acknowledge();
  uptime = uptime + 1;
  if (uptime == 3) {
    Irq::Warning() << "tick "_d << uptime;
  }
}

int main() {
  Uart::init();
  Timer::start();

  Log::Info() << "boot "_d << 42 << ' ' << 1.5F;
  while (uptime < 5) {
    Link::poll();
  }
  Log::Error() << "dropped records: "_d << Link::dropped();
  Link::flush();
  return 0;
}
