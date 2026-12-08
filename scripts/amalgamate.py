#!/usr/bin/env python3
"""Generate self-contained single-header files and standalone decoder.cpp in dist/."""

import argparse
import pathlib
import re
import subprocess
import sys

INCLUDE_RE = re.compile(r'^\s*#\s*include\s+"([^"]+)"\s*$')

LIB_INCLUDE_DIRS = [
    "libs/types/include",
    "libs/meta/include",
    "libs/container/include",
    "libs/logger/include",
    "libs/event/include",
]

TARGETS = {
    "sb_types.hpp": {
        "guard": "SB_SINGLE_TYPES_HPP",
        "description": "Antimony sb::types single-header library",
        "roots": [
            "libs/types/include/types/StringLiteral.hpp",
            "libs/types/include/types/EnumStr.hpp",
            "libs/types/include/types/Typename.hpp",
            "libs/types/include/types/Result.hpp",
            "libs/types/include/types/Exception.hpp",
            "libs/types/include/types/Singleton.hpp",
            "libs/types/include/types/ThreadPool.hpp",
        ],
    },
    "sb_meta.hpp": {
        "guard": "SB_SINGLE_META_HPP",
        "description": "Antimony sb::meta single-header library",
        "roots": [
            "libs/meta/include/meta/Meta.hpp",
            "libs/meta/include/meta/TypeBridge.hpp",
            "libs/meta/include/meta/SparseBridge.hpp",
        ],
    },
    "sb_container.hpp": {
        "guard": "SB_SINGLE_CONTAINER_HPP",
        "description": "Antimony sb::container single-header library",
        "roots": [
            "libs/container/include/container/Bound.hpp",
            "libs/container/include/container/RingBuffer.hpp",
            "libs/container/include/container/SlotMap.hpp",
            "libs/container/include/container/FibonacciHeap.hpp",
            "libs/container/include/container/ConcurrentHeap.hpp",
        ],
    },
    "sb_logger.hpp": {
        "guard": "SB_SINGLE_LOGGER_HPP",
        "description": "Antimony sb::logger single-header library (self-contained)",
        "roots": [
            "libs/logger/include/logger/Logger.hpp",
        ],
    },
    "sb_event.hpp": {
        "guard": "SB_SINGLE_EVENT_HPP",
        "description": "Antimony sb::event & sb::system single-header library (self-contained)",
        "roots": [
            "libs/event/include/event/Listen.hpp",
            "libs/event/include/event/Listener.hpp",
            "libs/event/include/event/Notifier.hpp",
            "libs/event/include/system/Signals.hpp",
            "libs/event/include/system/SignalManager.hpp",
        ],
    },
    "antimony.hpp": {
        "guard": "SB_ANTIMONY_HPP",
        "description": "Antimony complete single-header library (types, meta, container, logger, event)",
        "roots": [
            "libs/types/include/types/StringLiteral.hpp",
            "libs/types/include/types/EnumStr.hpp",
            "libs/types/include/types/Typename.hpp",
            "libs/types/include/types/Result.hpp",
            "libs/types/include/types/Exception.hpp",
            "libs/types/include/types/Singleton.hpp",
            "libs/types/include/types/ThreadPool.hpp",
            "libs/meta/include/meta/Meta.hpp",
            "libs/meta/include/meta/TypeBridge.hpp",
            "libs/meta/include/meta/SparseBridge.hpp",
            "libs/container/include/container/Bound.hpp",
            "libs/container/include/container/RingBuffer.hpp",
            "libs/container/include/container/SlotMap.hpp",
            "libs/container/include/container/FibonacciHeap.hpp",
            "libs/container/include/container/ConcurrentHeap.hpp",
            "libs/logger/include/logger/Logger.hpp",
            "libs/event/include/event/Listen.hpp",
            "libs/event/include/event/Listener.hpp",
            "libs/event/include/event/Notifier.hpp",
            "libs/event/include/system/Signals.hpp",
            "libs/event/include/system/SignalManager.hpp",
        ],
    },
}


def get_version_string(repo_root: pathlib.Path, explicit_version: str | None) -> str:
    if explicit_version:
        return explicit_version
    try:
        out = subprocess.check_output(
            ["git", "describe", "--tags", "--always", "--dirty"],
            cwd=repo_root,
            stderr=subprocess.DEVNULL,
            text=True,
        ).strip()
        if out:
            return out
    except Exception:
        pass
    return "dev"


def resolve_include(include_str: str, current_file: pathlib.Path, search_dirs: list[pathlib.Path]) -> pathlib.Path | None:
    candidate = (current_file.parent / include_str).resolve()
    if candidate.is_file():
        return candidate
    for inc_dir in search_dirs:
        candidate = (inc_dir / include_str).resolve()
        if candidate.is_file():
            return candidate
    return None


def expand_file(
    path: pathlib.Path,
    repo_root: pathlib.Path,
    search_dirs: list[pathlib.Path],
    seen: set[pathlib.Path],
    active_stack: list[pathlib.Path],
) -> list[str]:
    resolved = path.resolve()
    if resolved in seen:
        return []
    if resolved in active_stack:
        cycle = " -> ".join(str(p.relative_to(repo_root)) for p in active_stack + [resolved])
        raise RuntimeError(f"Circular #include detected: {cycle}")

    seen.add(resolved)
    active_stack.append(resolved)

    rel = resolved.relative_to(repo_root).as_posix()
    lines: list[str] = [f"// === begin {rel} ==="]

    for raw_line in resolved.read_text(encoding="utf-8").splitlines():
        if raw_line.strip() == "#pragma once":
            continue
        match = INCLUDE_RE.match(raw_line)
        if match:
            inc_name = match.group(1)
            target = resolve_include(inc_name, resolved, search_dirs)
            if target is not None:
                if target not in seen:
                    lines.extend(expand_file(target, repo_root, search_dirs, seen, active_stack))
                continue
        lines.append(raw_line)

    lines.append(f"// === end {rel} ===")
    lines.append("")
    active_stack.pop()
    return lines


def generate_header(
    out_path: pathlib.Path,
    guard: str,
    description: str,
    roots: list[str],
    repo_root: pathlib.Path,
    search_dirs: list[pathlib.Path],
    version: str,
) -> None:
    seen: set[pathlib.Path] = set()
    body: list[str] = []
    for root in roots:
        root_path = (repo_root / root).resolve()
        if not root_path.is_file():
            raise FileNotFoundError(f"Missing root header: {root_path}")
        body.extend(expand_file(root_path, repo_root, search_dirs, seen, []))

    banner = [
        "// =============================================================================",
        f"// {description}",
        f"// Version: {version}",
        "// Auto-generated by scripts/amalgamate.py — do not edit directly.",
        "// License: MIT (see LICENSE.md)",
        "// =============================================================================",
        "",
        f"#ifndef {guard}",
        f"#define {guard}",
        "",
    ]
    footer = [
        f"#endif  // {guard}",
        "",
    ]

    out_path.write_text("\n".join(banner + body + footer), encoding="utf-8")


def generate_standalone_decoder(
    out_path: pathlib.Path,
    repo_root: pathlib.Path,
    search_dirs: list[pathlib.Path],
    version: str,
) -> None:
    src_path = (repo_root / "libs/logger/tools/decoder.cpp").resolve()
    seen: set[pathlib.Path] = set()
    body = expand_file(src_path, repo_root, search_dirs, seen, [])
    banner = [
        "// =============================================================================",
        "// Antimony deferred log decoder (standalone single-file source)",
        f"// Version: {version}",
        "// Compile: clang++ -std=c++23 -O2 decoder.cpp -o decoder",
        "//          g++     -std=c++23 -O2 decoder.cpp -o decoder",
        "// Auto-generated by scripts/amalgamate.py — do not edit directly.",
        "// =============================================================================",
        "",
    ]
    out_path.write_text("\n".join(banner + body), encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description="Amalgamate Antimony libraries into single headers.")
    parser.add_argument("--output-dir", default="dist", help="Output directory relative to repo root (default: dist)")
    parser.add_argument("--version", default=None, help="Version label stamped into generated headers")
    args = parser.parse_args()

    repo_root = pathlib.Path(__file__).resolve().parent.parent
    out_dir = (repo_root / args.output_dir).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)

    search_dirs = [(repo_root / d).resolve() for d in LIB_INCLUDE_DIRS]
    version = get_version_string(repo_root, args.version)

    for filename, spec in TARGETS.items():
        out_path = out_dir / filename
        generate_header(
            out_path=out_path,
            guard=spec["guard"],
            description=spec["description"],
            roots=spec["roots"],
            repo_root=repo_root,
            search_dirs=search_dirs,
            version=version,
        )
        print(f"Generated {out_path.relative_to(repo_root)} ({out_path.stat().st_size} bytes)")

    decoder_out = out_dir / "decoder.cpp"
    generate_standalone_decoder(decoder_out, repo_root, search_dirs, version)
    print(f"Generated {decoder_out.relative_to(repo_root)} ({decoder_out.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
