#include <sstream>
#include <string>

#include "antimony.hpp"

auto multi_tu_b_pool_addr() -> void* { return &sb::types::ThreadPool::Instance(); }

auto multi_tu_b_serialize_deferred() -> std::string {
  using namespace sb::logger::literals;
  std::ostringstream oss;
  sb::logger::encode::serialize_arg(oss, "from_tu_b="_d);
  sb::logger::encode::serialize_arg(oss, 222);
  return oss.str();
}

auto multi_tu_b_signal_enable_usr2() -> sb::Result<void> {
  return sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGUSR2);
}
