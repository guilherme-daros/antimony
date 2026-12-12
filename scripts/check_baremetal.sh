#!/usr/bin/env bash
# Compiles the portable logger headers for a Cortex-M4. With --report, also tries the whole front end, which is
# expected to fail until the logger no longer needs a hosted standard library.
set -euo pipefail
cd "$(dirname "$0")/.."

CXX="${CXX:-arm-none-eabi-g++}"
flags=(-std=c++23 -mcpu=cortex-m4 -mthumb -fno-exceptions -fno-rtti -Wall -Wextra -Werror -fsyntax-only)
for lib in types meta container logger; do flags+=("-Ilibs/$lib/include"); done

"$CXX" "${flags[@]}" tests/baremetal/PortableHeaders.cpp
echo "portable headers: ok"

if [[ "${1:-}" == "--report" ]]; then
  if errors=$(printf '#include "logger/Logger.hpp"\n' | "$CXX" "${flags[@]}" -x c++ - 2>&1); then
    echo "Logger.hpp: ok"
  else
    echo "Logger.hpp: not portable yet"
    grep -m5 'error:' <<<"$errors" || true
  fi
fi
