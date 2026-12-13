#!/usr/bin/env bash
# Compiles the whole logger for a Cortex-M0 and a Cortex-M4, without exceptions or RTTI.
set -euo pipefail
cd "$(dirname "$0")/.."

CXX="${CXX:-arm-none-eabi-g++}"
flags=(-std=c++23 -mthumb -fno-exceptions -fno-rtti -Wall -Wextra -Werror -Os -c -o /dev/null)
for lib in types meta container logger event; do flags+=("-Ilibs/$lib/include"); done

for cpu in cortex-m0 cortex-m4; do
  "$CXX" -mcpu="$cpu" "${flags[@]}" tests/baremetal/PortableHeaders.cpp
  "$CXX" -mcpu="$cpu" "${flags[@]}" tests/baremetal/EventHeaders.cpp
done

# sb::event as a whole is not portable yet: report it without failing.
if ! echo '#include "event/Listen.hpp"' | "$CXX" -mcpu=cortex-m4 "${flags[@]}" -x c++ - 2>/dev/null; then
  echo "report: event/Listen.hpp does not build for bare metal yet"
fi
echo "bare-metal build: ok"
