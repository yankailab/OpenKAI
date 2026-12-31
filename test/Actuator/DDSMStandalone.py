#!/usr/bin/env python3
"""Run the standalone DDSM launch against a fresh pseudo-terminal per case.

Usage: python3 test/Actuator/DDSMStandalone.py [build/OpenKAI]
"""
import json
import os
from pathlib import Path
import select
import signal
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
# Complete ID 1 packets, including CRC-8/MAXIM.
SPEED = bytes.fromhex("01 64 00 0a 00 00 00 00 00 9f")    # +10 RPM
CURRENT = bytes.fromhex("01 64 01 90 00 00 ff 00 00 0e")  # +400, ramp 255
ZERO = bytes.fromhex("01 64 00 00 00 00 00 00 00 50")
QUERY = bytes.fromhex("01 74 00 00 00 00 00 00 00 04")
FAULT = bytes.fromhex("01 01 00 00 00 00 00 00 04 86")
HEALTHY = bytes.fromhex("01 01 00 00 00 00 00 00 00 e7")


def packet(tty):
    data = b""
    while len(data) < 10:
        if not select.select([tty], [], [], 2)[0]:
            raise TimeoutError(f"Missing serial frame after {data.hex()}")
        data += tty.read(10 - len(data))
    return data


def expect(tty, wanted, *allowed):
    deadline = time.monotonic() + 3
    while time.monotonic() < deadline:
        data = packet(tty)
        if data == wanted:
            return
        assert data in allowed, data.hex()
    raise TimeoutError(wanted.hex())


def exercise(tty, process, mode, enabled, shutdown):
    switch = bytes([1, 0xa0, 0, 0, 0, 0, 0, 0, 0, mode])
    if not enabled:
        expect(tty, QUERY, switch, ZERO)
        time.sleep(0.4)
    else:
        target = SPEED if mode == 2 else CURRENT
        expect(tty, switch, QUERY)
        expect(tty, target, switch, QUERY)
        # Standalone output continues beyond the one-second command timeout.
        started = time.monotonic()
        count = 0
        while time.monotonic() - started < 1.2:
            expect(tty, target, switch, QUERY)
            count += 1
        assert count >= 3, count
    if enabled and mode == 1:
        tty.write(FAULT)
        expect(tty, ZERO, switch, CURRENT, QUERY)
        expect(tty, QUERY, ZERO)
        tty.write(HEALTHY)
        time.sleep(1.2)  # Clearing the fault must not restart output.

    assert process.poll() is None
    process.send_signal(shutdown)
    process.wait(timeout=5)
    assert process.returncode == 0, process.returncode
    if enabled and mode == 2:
        expect(tty, ZERO, switch, SPEED, QUERY)
    while select.select([tty], [], [], 0)[0]:
        data = packet(tty)
        assert data in (ZERO, QUERY), data.hex()


def run(binary, mode, enabled=True, shutdown=signal.SIGINT):
    config = json.loads((ROOT / "jsonCfg/DDSM_standalone.json").read_text())
    config.pop("console", None)
    assert set(config) == {"APP", "serial", "DDSM", "serial_tx", "serial_rx"}
    assert not config["APP"].get("vInclude")
    config["APP"]["bStdErr"] = False
    motor = config["DDSM"]
    assert motor["standaloneNoFeedback"] and motor["bfSetPower"] and motor["bfMove"]
    assert motor["id"] == 1 and motor["sTarget"] == 0 and not motor.get("bfSetID")
    motor.update(mode=mode, sTarget=10 if mode == 2 else 0, cTarget=400 if mode == 1 else 0,
                 standaloneNoFeedback=enabled, tCmdTimeoutNs=1_000_000_000)
    master, slave = os.openpty()
    with os.fdopen(master, "r+b", buffering=0) as tty, os.fdopen(slave, "rb"):
        port = os.ttyname(slave)
        assert port.startswith("/dev/pts/") and config["serial"]["class"] == "w_SerialPort"
        config["serial"]["port"] = port
        with tempfile.TemporaryDirectory(prefix="ddsm-standalone-") as temp:
            launch = Path(temp) / "launch.json"
            launch.write_text(json.dumps(config))
            process = subprocess.Popen([str(binary), str(launch)], cwd=temp)
            try:
                exercise(tty, process, mode, enabled, shutdown)
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait()


if __name__ == "__main__":
    executable = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / "build/OpenKAI"
    run(executable, mode=2)
    run(executable, mode=2, shutdown=signal.SIGTERM)
    run(executable, mode=1)
    run(executable, mode=2, enabled=False)
    print("DDSM standalone speed, shutdown, fault stop and opt-out passed")
