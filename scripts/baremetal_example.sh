#!/usr/bin/env bash
# Builds the bare-metal example, runs it in QEMU, decodes what it sends over its UART and reports its size.
#   DECODER  a decoder built for this machine (default: built here with HOSTCXX, or g++)
#   QEMU     how to run qemu-system-arm, e.g. "docker run --rm -i -v /tmp:/tmp <image> qemu-system-arm"
set -euo pipefail
cd "$(dirname "$0")/.."

CXX="${CXX:-arm-none-eabi-g++}"
SIZE="${SIZE:-arm-none-eabi-size}"
OBJCOPY="${OBJCOPY:-arm-none-eabi-objcopy}"
read -ra qemu <<<"${QEMU:-qemu-system-arm}"
example=libs/logger/examples/BareMetal
out="$(mktemp -d /tmp/sb-baremetal.XXXXXX)"
trap 'rm -rf "$out"' EXIT
chmod 755 "$out"

flags=(-std=c++23 -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -Os -g
  -fno-exceptions -fno-rtti -fno-threadsafe-statics -ffunction-sections -fdata-sections -Wall -Wextra -Werror
  -nostartfiles --specs=nano.specs --specs=nosys.specs
  -T "$example/mps2.ld" -Llibs/logger/platform -Wl,--gc-sections -Wl,--build-id)
for lib in types meta container logger; do flags+=("-Ilibs/$lib/include"); done
"$CXX" "${flags[@]}" "$example/Startup.cpp" "$example/Main.cpp" -o "$out/firmware.elf"

if [[ -z "${DECODER:-}" ]]; then
  DECODER="$out/decoder"
  "${HOSTCXX:-g++}" -std=c++23 -Ilibs/logger/tools -Ilibs/logger/include -Ilibs/types/include \
    -Ilibs/meta/include -Ilibs/container/include libs/logger/tools/decoder.cpp -o "$DECODER"
fi

# What is flashed must hold none of the log text or file names.
"$OBJCOPY" -O binary "$out/firmware.elf" "$out/firmware.bin"
if grep -qaE "boot |tick |dropped|Firmware|SysTick|Main\.cpp" "$out/firmware.bin"; then
  echo "log strings are in the flash image" >&2
  exit 1
fi

"$DECODER" --elf "$out/firmware.elf" --src "$example" --write-dict "$out/firmware.sbdict"
timeout 60 "${qemu[@]}" -M mps2-an386 -display none -monitor none -serial stdio \
  -semihosting-config enable=on,target=native -kernel "$out/firmware.elf" </dev/null >"$out/uart.bin"
decoded="$("$DECODER" --dict "$out/firmware.sbdict" --log "$out/uart.bin")"
echo "$decoded"

for expected in "build ID matches" "[Firmware] [I] Main.cpp:" "boot 42 1.5" "[SysTick] [W] Main.cpp:" "tick 3" \
  "dropped records: 0"; do
  grep -qF -- "$expected" <<<"$decoded" || { echo "missing from the decoded log: $expected" >&2; exit 1; }
done
if grep -qE "unverified|damaged|UNKNOWN" <<<"$decoded"; then
  echo "the stream was not decoded cleanly" >&2
  exit 1
fi

echo
echo "size of the example (flash = text + data, RAM = data + bss):"
"$SIZE" "$out/firmware.elf" | sed "s|$out/||"
echo "bare-metal example: ok"
