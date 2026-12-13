#!/usr/bin/env bash
# Builds the bare-metal event example, checks that it needs no heap, runs it in QEMU and reports its size.
#   QEMU  how to run qemu-system-arm; set it to "" to build and check without running
set -euo pipefail
cd "$(dirname "$0")/.."

CXX="${CXX:-arm-none-eabi-g++}"
SIZE="${SIZE:-arm-none-eabi-size}"
NM="${NM:-arm-none-eabi-nm}"
read -ra qemu <<<"${QEMU-qemu-system-arm}"
board=libs/logger/examples/BareMetal
out="$(mktemp -d /tmp/sb-baremetal.XXXXXX)"
trap 'rm -rf "$out"' EXIT
chmod 755 "$out"

flags=(-std=c++23 -mcpu=cortex-m0 -mthumb -Os -g
  -fno-exceptions -fno-rtti -fno-threadsafe-statics -ffunction-sections -fdata-sections -Wall -Wextra -Werror
  -nostartfiles --specs=nano.specs --specs=nosys.specs
  -T "$board/microbit.ld" -Llibs/logger/platform -Wl,--gc-sections -Wl,--build-id "-I$board")
for lib in types meta container logger event; do flags+=("-Ilibs/$lib/include"); done
"$CXX" "${flags[@]}" "$board/Startup.cpp" libs/event/examples/BareMetal/Main.cpp -o "$out/firmware.elf"

if "$NM" -C "$out/firmware.elf" | grep -E ' (malloc|_malloc_r|_sbrk|operator new.*)$'; then
  echo "the firmware allocates" >&2
  exit 1
fi

if ((${#qemu[@]})); then
  timeout 60 "${qemu[@]}" -M microbit -display none -monitor none -serial null \
    -semihosting-config enable=on,target=native -kernel "$out/firmware.elf" </dev/null
  echo "ran in the emulator"
fi

echo "size of the example (flash = text + data, RAM = data + bss):"
"$SIZE" "$out/firmware.elf" | sed "s|$out/||"
echo "bare-metal event example: ok"
