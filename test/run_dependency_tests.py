#!/usr/bin/env python3
"""Exercise a clean Linux build with Git access, then reconfigure it offline."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def output(*command):
    return subprocess.check_output(command, text=True).strip()


def main():
    repo = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix="openkai-dependencies-") as temp:
        source = Path(temp)
        for name in ("cmake", "src"):
            shutil.copytree(repo / name, source / name)
        shutil.copy(repo / "CMakeLists.txt", source)
        build = source / "build"
        build.mkdir()
        deps = source / "3rdparty"

        def configure(*options, offline=False):
            env = os.environ.copy()
            if offline:
                env["GIT_ALLOW_PROTOCOL"] = "file"
            subprocess.run(["cmake", "..", *options], cwd=build, env=env, check=True)

        def check_repos(expected):
            actual = {path.name for path in deps.iterdir() if (path / ".git").exists()}
            assert actual == expected, actual
            for name in actual:
                assert output("git", "-C", deps / name, "rev-parse", "--is-shallow-repository") == "true"

        configure("-DBUILD_EXECUTABLE=ON", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON")
        check_repos({"eigen"})
        assert output("git", "-C", deps / "eigen", "describe", "--tags", "--exact-match") == "5.0.1"
        assert str(deps / "install/include/eigen3") in (build / "compile_commands.json").read_text()

        configure("-DWITH_IO=ON", "-DWITH_PROTOCOL=ON", "-DUSE_LIBMODBUS=ON")
        check_repos({"eigen", "libmodbus"})
        configure(offline=True)
        subprocess.run(["cmake", "--build", ".", "--parallel", "4"], cwd=build, check=True)
        linked = output("ldd", "-r", build / "OpenKAI")
        assert str(deps / "install/lib/libmodbus") in linked, linked
        assert "not found" not in linked and "undefined symbol" not in linked, linked

        configure("-DUSE_LIBMODBUS=OFF", offline=True)
        assert "-DUSE_LIBMODBUS" not in (build / "compile_commands.json").read_text()
        print("PASS: local Eigen and Modbus, option selection, shallow clones and offline reuse")


if __name__ == "__main__":
    main()
