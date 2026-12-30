#!/usr/bin/env python3
"""Run AFM711 wire, scan assembly, NVM save, and lifecycle regressions with a WITH_SENSOR build.

Usage: python3 test/run_afm711_tests.py [build-directory]
Build OpenKAI first with compile_commands.json enabled. No hardware is accessed;
CAN messages are injected into in-memory data streams.
"""
import json
import pathlib
import shlex
import subprocess
import sys
import tempfile
from build_helpers import link_command


def main():
    repo = pathlib.Path(__file__).resolve().parents[1]
    build = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else repo / "build"
    entry = next(item for item in json.loads((build / "compile_commands.json").read_text())
                 if item["file"].endswith("/src/Sensor/Radar/Nanoradar/w_AFM711.cpp"))
    with tempfile.TemporaryDirectory(prefix="openkai-afm711-test-") as temp:
        obj = str(pathlib.Path(temp) / "afm711-tests.o")
        args = shlex.split(entry["command"])
        args[args.index("-o") + 1] = obj
        args[args.index("-c") + 1] = str(repo / "test/Sensor/AFM711.cpp")
        if "-MF" in args:
            args[args.index("-MF") + 1] = obj + ".d"
        args.extend(["-DOPENKAI_AFM711_TEST", "-UNDEBUG"])
        subprocess.run(args, cwd=entry["directory"], check=True)
        args = link_command(build)
        args[next(i for i, arg in enumerate(args) if arg.endswith("/src/main.cpp.o"))] = obj
        executable = str(pathlib.Path(temp) / "afm711-tests")
        args[args.index("-o") + 1] = executable
        subprocess.run(args, cwd=build, check=True)
        subprocess.run([executable], cwd=repo, check=True, timeout=30)


if __name__ == "__main__":
    main()
