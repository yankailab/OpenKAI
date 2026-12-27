#!/usr/bin/env python3
"""Test okApt.sh against a temporary dpkg database, without sudo or apt access."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def main():
    script = Path(__file__).resolve().parents[1] / "okApt.sh"
    with tempfile.TemporaryDirectory(prefix="openkai-apt-") as temp:
        root = Path(temp)
        log = root / "calls"
        status = root / "status"
        env = dict(os.environ, PATH=temp + os.pathsep + os.environ["PATH"],
                   SANDBOX=temp, QUERY=shutil.which("dpkg-query"))

        def stub(name, body):
            path = root / name
            path.write_text("#!/bin/sh\nset -eu\n" + body + "\n")
            path.chmod(0o755)

        stub("dpkg", 'test "$1" = --print-architecture\necho "$TEST_ARCH"')
        stub("dpkg-query", 'exec "$QUERY" --admindir="$SANDBOX" "$@"')
        stub("sudo", """
            printf 'sudo ' >> "$SANDBOX/calls"
            test "$1" = apt-get
            shift
            exec "$SANDBOX/apt-get" "$@"
        """)
        stub("apt-get", """
            echo "apt-get $*" >> "$SANDBOX/calls"
            if [ "$1" = update ] && [ "$FAIL_UPDATE" = 1 ]; then exit 100; fi
        """)

        def run(*args, code=0, fail_update=False, arch="amd64"):
            log.write_text("")
            proc = subprocess.run(
                [script, *args], cwd=root, env=dict(env, TEST_ARCH=arch, FAIL_UPDATE=str(int(fail_update))),
                stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, text=True, timeout=15,
            )
            assert (proc.returncode == code if code is not None else proc.returncode != 0), proc.stdout
            calls = [line.split() for line in log.read_text().splitlines()]
            return proc.stdout, calls

        def record(pkg, state="install ok installed", architecture="amd64", provides=None):
            aliases = f"Provides: {provides}\n" if provides else ""
            return (f"Package: {pkg}\nStatus: {state}\nArchitecture: {architecture}\n"
                    f"{aliases}Version: 1\nMaintainer: OpenKAI\nDescription: test package\n\n")

        prefix = ["apt-get"] if os.geteuid() == 0 else ["sudo", "apt-get"]
        update = prefix + ["update"]

        def install(*args, arch="amd64"):
            _, calls = run(*args, arch=arch)
            assert len(calls) == 2 and calls[0] == update, calls
            assert calls[1][:len(prefix)] == prefix, calls
            options = calls[1][len(prefix):]
            assert {"--no-remove", "--no-install-recommends"} <= set(options), options
            assert bool({"--yes", "-y"} & set(options)) == ("--yes" in args), options
            command, *packages = [arg for arg in options if not arg.startswith("-")]
            assert command == "install" and len(packages) == len(set(packages)), options
            return set(packages)

        status.write_text("")
        help_text, calls = run("--help")
        assert not calls and all(flag in help_text for flag in ("--check", "--all", "--opencv", "--glim"))
        assert not run("--opencv", "--invalid", code=None)[1]
        report, calls = run("--check", "--glim", code=1)
        assert not calls and "libmetis-dev" in report and "cmake" in report, report
        assert run(fail_update=True, code=None)[1] == [update]

        base = install()
        assert {"cmake", "build-essential", "git", "libssl-dev"} <= base
        opencv = install("--opencv")
        glim = install("--glim")
        assert {"libavcodec-dev", "protobuf-compiler"} <= opencv - glim - base
        assert {"libmetis-dev", "libspdlog-dev"} <= glim - opencv - base
        selected = install("--opencv", "--glim", "--opencv", "--yes")
        assert selected == opencv | glim and base <= selected
        everything = install("--all")
        assert selected | {"libexif-dev", "autoconf", "libudev-dev"} <= everything
        assert not any(pkg.startswith(("cuda-", "nvidia-", "tensorrt")) for pkg in everything)
        desktop = install("--open3d")
        arm = install("--open3d", arch="arm64")
        assert "nasm" in desktop - arm and "libosmesa6-dev" in arm - desktop
        boost = install("--boost")
        assert {"ca-certificates", "libboost-dev", "libboost-system-dev"} <= boost

        # A removed package or a foreign architecture cannot satisfy a native dependency.
        status.write_text(record("git") + record("cmake", "deinstall ok config-files")
                          + record("libssl-dev", architecture="arm64"))
        assert install() == base - {"git"}
        status.write_text(record("ca-certificates", architecture="all")
                          + record("libboost-dev", provides="boost-dev, libboost-system-dev (= 1.0)"))
        assert install("--boost") == boost - {"ca-certificates", "libboost-dev", "libboost-system-dev"}
        status.write_text("".join(record(pkg) for pkg in selected))
        assert not run("--opencv", "--glim", "--check")[1]
        assert not run("--opencv", "--glim")[1]
        print("PASS: apt selection, check mode, sudo scope, update failure and installed package reuse")


if __name__ == "__main__":
    main()
