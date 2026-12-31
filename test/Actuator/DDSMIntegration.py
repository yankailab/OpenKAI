#!/usr/bin/env python3
"""Check the DDSM HTTP and WebSocket graph using a pseudo-terminal, no motor.

Run: python3 test/Actuator/DDSMIntegration.py [build/OpenKAI]
"""
from contextlib import closing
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
sys.path.insert(0, str(ROOT / "test"))
from Sensor.LineScanner.live import WebSocket, free_port, wait_http


def frame(payload):
    """Append CRC-8/MAXIM to a nine-byte payload."""
    assert len(payload) == 9
    crc = 0
    for value in payload:
        crc ^= value
        for _ in range(8):
            crc = (crc >> 1) ^ (0x8C if crc & 1 else 0)
    return bytes([*payload, crc])


def read_frame(fd):
    data = b""
    while len(data) < 10:
        assert select.select([fd], [], [], 2)[0], f"Timed out after {data.hex()}"
        data += os.read(fd, 10 - len(data))
    return data


def exercise(ws, fd, motor_id, launch, no_feedback):
    def call(cmd, ok=True, **args):
        rid = str(time.monotonic_ns())
        ws.send(json.dumps(dict(module="DDSM", cmd=cmd, requestId=rid, **args)) + "EOJ")
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            reply = json.loads(ws.receive())
            if reply.get("requestId") == rid:
                assert reply["cmd"] == cmd and reply["module"] == "DDSM", reply
                assert reply["bSuccess"] is ok, reply
                return reply
        raise TimeoutError(cmd)

    def status(**expected):
        deadline = time.monotonic() + 1
        while True:
            state = call("getStatus")["status"]
            if expected.items() <= state.items():
                return state
            assert time.monotonic() < deadline, state
            time.sleep(0.02)

    query = frame([motor_id, 0x74, 0, 0, 0, 0, 0, 0, 0])
    output = frame([motor_id, 0x64, 0xff, 0xf4, 0, 0, 0, 0, 0])  # -12 RPM
    zero = frame([motor_id, 0x64, 0, 0, 0, 0, 0, 0, 0])

    def expect(packet, *allowed):
        deadline = time.monotonic() + 2
        while time.monotonic() < deadline:
            data = read_frame(fd)
            if no_feedback and data[1:4] == b"\x64\x01\x90":
                # Validate the original CRC before ignoring the speed ramp in current mode.
                assert data == frame(data[:9]), data.hex()
                data = frame(data[:6] + b"\0" + data[7:9])
            if data == packet:
                return
            assert data in (allowed or (query,)), data.hex()
        raise TimeoutError(packet.hex())

    assert read_frame(fd) == query
    if no_feedback:
        status(connected=False, ready=False, txActive=False, rxCount=0, txCount=0)
        mode = bytes([motor_id, 0xa0, 0, 0, 0, 0, 0, 0, 0, 1])
        current = frame([motor_id, 0x64, 1, 0x90, 0, 0, 0, 0, 0])  # +400
        call("setMode", ok=False, mode=1)
        call("power", ok=False, on=True, allowNoFeedback="true")
        call("setMode", ok=False, mode=3, allowNoFeedback=True)
        call("setMode", mode=1, allowNoFeedback=True)
        expect(mode)
        call("power", ok=False, on=True)
        for manual_stop in (True, False):
            call("power", on=True, allowNoFeedback=True)
            call("move", ok=False, on=True, mode=1, target=400)
            call("move", ok=False, on=True, mode=1, target=32768, allowNoFeedback=True)
            started = time.monotonic()
            call("move", on=True, mode=1, target=400, allowNoFeedback=True)
            expect(current, query, mode, zero)
            state = status(connected=False, ready=False, txActive=True, rxCount=0)
            assert state["txCount"] > 0, state
            if manual_stop:
                # Renew beyond the watchdog interval without sending any feedback.
                while time.monotonic() - started < 1.3:
                    call("keepAlive")
                    expect(current, query, mode)
                later = status(connected=False, ready=False, txActive=True, rxCount=0)
                assert later["txCount"] > state["txCount"], later
                call("stop")
            expect(zero, current, query, mode)
            if not manual_stop:
                assert time.monotonic() - started >= 0.95, "Early timeout"
            status(txActive=False, move=False, connected=False, rxCount=0)
            expect(query, zero, mode)

        # The opt-in only permits absent feedback. A real fault still stops drive.
        call("power", on=True, allowNoFeedback=True)
        call("move", on=True, mode=1, target=400, allowNoFeedback=True)
        expect(current, query, mode, zero)
        os.write(fd, frame([motor_id, 1, 0, 0, 0, 0, 0, 0, 4]))
        expect(zero, current, query, mode)
        status(txActive=False, move=False, alarm=True, rxCount=1)
        return

    # A corrupt frame and truncated feedback must never indicate a connection.
    reply = frame([motor_id, 2, 0xff, 0xe2, 0xff, 0xf4, 23, 64, 0])
    os.write(fd, reply[:-1] + bytes([reply[-1] ^ 1]) + reply[:4])
    time.sleep(0.12)
    assert not status()["connected"]
    os.write(fd, reply[4:])
    state = status(connected=True, c=-30, s=-12, rxCount=1)
    assert not state["power"] and not state["move"]
    assert state["rxBytes"] == 20, state
    call("move", ok=False, on=True)
    call("setID", ok=False, id=7)
    call("setConfig", ok=False, config={"aTarget": 256})
    call("setConfig", ok=False, config={"sTarget": 12, "sRange": [1, -1]})
    assert call("getConfig")["config"]["sTarget"] == 0
    call("setMode", ok=False, mode=4)
    call("setMode", ok=False, mode=3)  # Still above the 10 RPM switching limit.
    for mode in (1, 2):
        call("setMode", mode=mode)
        expect(bytes([motor_id, 0xa0, 0, 0, 0, 0, 0, 0, 0, mode]))
        expect(query, zero)
        os.write(fd, frame([motor_id, mode, 0, 0, 0, 0, 23, 64, 0]))
        status(connected=True, mode=mode, s=0)

    for manual_stop in (True, False):
        call("setConfig", config={"sTarget": -12})
        call("power", on=True)
        call("saveConfig", ok=False)
        started = time.monotonic()
        call("move", ok=False, on=True, mode=2, target=999)
        call("move", on=True, mode=2, target=-12)
        expect(output)
        if manual_stop:
            call("stop")
        # Keep the feedback fresh and poll status. Neither should extend the move.
        deadline = time.monotonic() + 2
        packet = output
        while packet == output:
            assert time.monotonic() < deadline, "Motion did not time out"
            os.write(fd, frame([motor_id, 2, 0, 0, 0xff, 0xf4, 0x20, 0, 0]))
            status()
            packet = read_frame(fd)
        assert packet == zero, packet.hex()
        elapsed = time.monotonic() - started
        assert (elapsed < 0.8 if manual_stop else elapsed >= 0.95), elapsed
        assert not status()["move"]
        expect(query, zero)
        os.write(fd, reply)
        status(connected=True, c=-30, s=-12)

    call("brake")
    expect(frame([motor_id, 0x64, 0, 0, 0, 0, 0, 0xff, 0]))
    call("power", on=False)

    # Start with live speed feedback. Only an opted-in move may survive RX loss.
    speed_mode = bytes([motor_id, 0xa0, 0, 0, 0, 0, 0, 0, 0, 2])
    for allow in (False, True):
        expect(query, zero)
        os.write(fd, frame([motor_id, 2, 0, 0, 0, 0, 23, 64, 0]))
        status(connected=True, ready=True, s=0)
        call("power", on=True)
        call("move", on=True, mode=2, target=-12, allowNoFeedback=allow)
        expect(output)
        deadline = time.monotonic() + 2
        while status()["connected"]:
            assert time.monotonic() < deadline
            call("keepAlive")
            time.sleep(0.05)
        if allow:
            expect(speed_mode, output)
            expect(output, speed_mode)
            status(txActive=True, connected=False, ready=False)
            # Returning feedback in the wrong mode stops an unconfirmed run.
            os.write(fd, frame([motor_id, 1, 0, 0, 0, 0, 0, 0, 0]))
        expect(zero, output, speed_mode)
        status(txActive=False, move=False, power=False)

    call("findID", ok=False)
    call("findID", singleMotor=True)
    expect(frame([0xc8, 0x64, 0, 0, 0, 0, 0, 0, 0]), query, zero)
    os.write(fd, frame([7, 2, 0, 0, 0, 0, 0, 0, 0]))
    status(connected=True, id=7)
    call("setID", id=motor_id, singleMotor=True)
    write_id = frame([0xaa, 0x55, 0x53, motor_id, 0, 0, 0, 0, 0])
    expect(write_id, frame([7, 0x74, 0, 0, 0, 0, 0, 0, 0]))
    for _ in range(4):
        assert read_frame(fd) == write_id
    expect(query)
    os.write(fd, frame([motor_id, 2, 0, 0, 0, 0, 23, 64, 4]))
    status(connected=True, id=motor_id, errorCode=4, alarm=True)
    call("power", ok=False, on=True)
    call("power", ok=False, on=True, allowNoFeedback=True)
    call("selectID", id=motor_id)
    call("setConfig", config={"sRange": [-50, 50]})
    call("saveConfig")
    saved = json.loads(launch.read_text())["DDSM"]
    assert saved["sRange"] == [-50, 50] and not saved["bfMove"] and not saved["bfSetPower"]


def run(binary, no_feedback):
    config = json.loads((ROOT / "jsonCfg/DDSM.json").read_text())
    config["APP"]["bStdErr"] = False
    config["console"]["bON"] = False
    config["DDSM"].update(bLog=False, bfSetPower=False, bfMove=False, bfSetMode=False,
                          bfSetID=False, sTarget=0, tCmdTimeoutNs=1_000_000_000)
    http_port = config["httpServer"]["port"] = free_port()
    ws_port = config["wsServer"]["port"] = free_port()
    while ws_port == http_port:
        ws_port = config["wsServer"]["port"] = free_port()
    master, slave = os.openpty()
    config["serial"]["port"] = os.ttyname(slave)
    with tempfile.TemporaryDirectory(prefix="ddsm-test-") as temp:
        launch = Path(temp) / "DDSM.json"
        launch.write_text(json.dumps(config))
        process = subprocess.Popen([str(binary), str(launch)], cwd=ROOT)
        try:
            base = f"http://127.0.0.1:{http_port}"
            assert b"DDSM" in wait_http(base + "/viewer/w_DDSM/index.html", process, 5)
            for asset in ("/viewer/w_DDSM/js/main.js", "/common/css/theme.css", "/common/js/wsCmdBase.js"):
                assert wait_http(base + asset, process, 3), asset
            with closing(WebSocket(f"ws://127.0.0.1:{ws_port}/", timeout=3)) as ws:
                exercise(ws, master, config["DDSM"]["id"], launch, no_feedback)
        finally:
            process.send_signal(signal.SIGINT)
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
                raise
            finally:
                os.close(master)
                os.close(slave)
        assert process.returncode == 0, process.returncode


if __name__ == "__main__":
    executable = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / "build/OpenKAI"
    run(executable, no_feedback=False)
    run(executable, no_feedback=True)
    print("DDSM HTTP, WebSocket and serial integration passed with and without feedback")
