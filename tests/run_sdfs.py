#!/usr/bin/env python3
"""Test native and kaiHEN SD routing without a console or emulator."""
import argparse
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default=os.environ.get("CC", "gcc"))
    parser.add_argument("--libounce", type=Path, help="also check the wire format against these libounce headers")
    args = parser.parse_args()
    out = ROOT / "obj" / "tests"
    out.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    if Path(args.cc).is_absolute():
        env["PATH"] = str(Path(args.cc).parent) + os.pathsep + env.get("PATH", "")

    tests = [("sdfs", [])]
    if args.libounce:
        tests.append(("sd_ipc", ["-I", str(args.libounce.resolve() / "include")]))
    for name, includes in tests:
        exe = out / (name + (".exe" if os.name == "nt" else ""))
        subprocess.run([
            args.cc, "-std=gnu11", "-O2", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter",
            "-Isrc/ootgz", *includes, f"tests/{name}.c", "-o", str(exe),
        ], cwd=ROOT, env=env, check=True)
        subprocess.run([str(exe)], cwd=ROOT, env=env, check=True)


if __name__ == "__main__":
    main()
