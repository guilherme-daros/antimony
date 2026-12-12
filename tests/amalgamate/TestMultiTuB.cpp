#include <sstream>
#include <string>

#include "antimony.hpp"

auto multi_tu_b_pool_addr() -> void* { return &sb::types::ThreadPool::Instance(); }

auto multi_tu_b_serialize_deferred() -> std::string {
  using namespace sb::logger::literals;
  sb::logger::Record<64> record;
  sb::logger::encode::serialize_arg<sb::logger::TextWriter, 32>(record, "from_tu_b="_d);
  sb::logger::encode::serialize_arg<sb::logger::TextWriter, 32>(record, 222);
  return std::string{record.view()};
}

auto multi_tu_b_signal_enable_usr2() -> sb::Result<void> {
  return sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGUSR2);
}
