#!/usr/bin/env bash
# Compiles the whole logger for a Cortex-M4, without exceptions or RTTI.
set -euo pipefail
cd "$(dirname "$0")/.."

CXX="${CXX:-arm-none-eabi-g++}"
flags=(-std=c++23 -mcpu=cortex-m4 -mthumb -fno-exceptions -fno-rtti -Wall -Wextra -Werror -Os -c -o /dev/null)
for lib in types meta container logger; do flags+=("-Ilibs/$lib/include"); done

"$CXX" "${flags[@]}" tests/baremetal/PortableHeaders.cpp
echo "bare-metal build: ok"
