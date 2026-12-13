#!/usr/bin/env python3
"""End-to-end verification for DeferApp, DeferApp_stripped, and standalone decoder."""

import argparse
import os
import pathlib
import subprocess
import sys
import tempfile


def crc16(data: bytes) -> int:
    """CRC-16/CCITT-FALSE, as wire::crc16."""
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", required=True)
    parser.add_argument("--stripped", required=True)
    parser.add_argument("--decoder", required=True)
    parser.add_argument("--src", required=True)
    args = parser.parse_args()

    # 1. Verify zero deferred/domain/file strings remain in stripped binary
    stripped_bytes = pathlib.Path(args.stripped).read_bytes()
    for forbidden in (b"Deferred log entry string", b"Deferred warning message", b"DeferApp", b"Logger.hpp", b"Main.cpp"):
        if forbidden in stripped_bytes:
            print(f"FAIL: Found forbidden string {forbidden!r} inside {args.stripped}", file=sys.stderr)
            return 1

    # 2. Run both unstripped and stripped binaries and decode with standalone decoder
    for binary in (args.elf, args.stripped):
        app = subprocess.run([binary], capture_output=True, check=True)
        dec = subprocess.run(
            [args.decoder, "--elf", args.elf, "--src", args.src],
            input=app.stdout,
            capture_output=True,
            check=True,
        )
        out = dec.stdout.decode("utf-8")
        if "[DeferApp] [I]" not in out or "Deferred log entry string 100" not in out:
            print(f"FAIL ({binary}): Missing Info decoded line:\n{out}", file=sys.stderr)
            return 1
        if "[DeferApp] [W]" not in out or "Deferred warning message 3.14159" not in out:
            print(f"FAIL ({binary}): Missing Warning decoded line:\n{out}", file=sys.stderr)
            return 1

        if "Main.cpp:" not in out:
            print(f"FAIL ({binary}): Decoded lines do not name the call site:\n{out}", file=sys.stderr)
            return 1

        if "build ID matches" not in out or "[unverified]" in out:
            print(f"FAIL ({binary}): Build ID was not confirmed:\n{out}", file=sys.stderr)
            return 1

    # A dictionary file decodes the same stream as the program it was written from.
    with tempfile.TemporaryDirectory() as folder:
        dictionary = os.path.join(folder, "app.sbdict")
        subprocess.run(
            [args.decoder, "--elf", args.elf, "--src", args.src, "--write-dict", dictionary], check=True
        )
        stream = subprocess.run([args.stripped], capture_output=True, check=True).stdout
        from_dict = subprocess.run(
            [args.decoder, "--dict", dictionary], input=stream, capture_output=True, check=True
        ).stdout.decode("utf-8")
        from_elf = subprocess.run(
            [args.decoder, "--elf", args.elf, "--src", args.src], input=stream, capture_output=True, check=True
        ).stdout.decode("utf-8")
    if from_dict.replace(dictionary, args.elf) != from_elf:
        print(f"FAIL: The dictionary decodes differently:\n{from_dict}\n{from_elf}", file=sys.stderr)
        return 1

    # The decoder is some other build: it must not decode records against it.
    app = subprocess.run([args.elf], capture_output=True, check=True)
    with tempfile.TemporaryDirectory() as folder:
        other = os.path.join(folder, "other.sbdict")
        with open(args.elf + ".sbdict", "rb") as file:
            body = bytearray(file.read()[:-2])
        body[11] ^= 0xFF  # the first byte of the build ID
        with open(other, "wb") as file:
            file.write(bytes(body) + crc16(body).to_bytes(2, "little"))
        wrong = subprocess.run(
            [args.decoder, "--dict", other], input=app.stdout, capture_output=True, check=True
        ).stdout.decode("utf-8")
    if "build ID mismatch" not in wrong or "[DeferApp]" in wrong:
        print(f"FAIL: A different build was not refused:\n{wrong}", file=sys.stderr)
        return 1

    print("PASS: DeferApp_stripped has zero leaked strings and decodes identically via standalone decoder.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
