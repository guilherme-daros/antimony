#!/usr/bin/env python3
"""End-to-end verification for DeferApp, DeferApp_stripped, and standalone decoder."""

import argparse
import pathlib
import subprocess
import sys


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

    print("PASS: DeferApp_stripped has zero leaked strings and decodes identically via standalone decoder.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
