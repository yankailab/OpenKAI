#!/usr/bin/env python3
"""Exercise the AFM711 launch graph over loopback TCP, HTTP and WebSocket.

No real radar is contacted. Requires a built OpenKAI executable; Python stdlib only.
Usage: python3 test/Sensor/AFM711Integration.py [build/OpenKAI]
"""
import importlib.util
import json
from pathlib import Path
import signal
import socket
import subprocess
import sys
import tempfile
import time
import urllib.request

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('live_helpers', ROOT / 'test/Sensor/LineScanner/live.py')
helpers = importlib.util.module_from_spec(spec)
spec.loader.exec_module(helpers)


def record(identifier, payload):
    return bytes([len(payload)]) + identifier.to_bytes(4, 'big') + bytes(payload).ljust(8, b'\0')


class Commands:
    def __init__(self, port):
        self.ws = helpers.WebSocket(f'ws://127.0.0.1:{port}/', timeout=5)
        self.buffer = ''
        self.serial = 0

    def call(self, cmd='getRadar', **fields):
        self.serial += 1
        rid = f'integration:{self.serial}'
        self.ws.send(json.dumps(dict(cmd=cmd, module='radar', protocol=1, requestId=rid, **fields)) + 'EOJ')
        while True:
            self.buffer = self.buffer.lstrip()
            try:
                reply, end = json.JSONDecoder().raw_decode(self.buffer)
            except ValueError:
                self.buffer += self.ws.receive()
                continue
            self.buffer = self.buffer[end:]
            if reply.get('requestId') == rid:
                return reply


def main():
    executable = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / 'build/OpenKAI'
    config = json.loads((ROOT / 'jsonCfg/w_AFM711.json').read_text())
    listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    listener.bind(('127.0.0.1', 0)); listener.listen(1); listener.settimeout(3)
    peer = None
    http_port, ws_port = helpers.free_port(), helpers.free_port()
    config['tcp'].update(addr='127.0.0.1', port=listener.getsockname()[1])
    config['http'].update(port=http_port, webRoot=str(ROOT / 'html'))
    config['wsServer']['port'] = ws_port
    process = None; command = None
    with tempfile.TemporaryDirectory(prefix='openkai-afm711-integration-') as temp:
        path = Path(temp) / 'launch.json'; path.write_text(json.dumps(config))
        log = (Path(temp) / 'backend.log').open('w+')
        try:
            process = subprocess.Popen([str(executable), str(path)], cwd=ROOT, stdout=log, stderr=log)
            base = f'http://127.0.0.1:{http_port}'
            assert b'AFM711 radar' in helpers.wait_http(base + '/viewer/w_AFM711/index.html', process)
            for asset in ['/viewer/w_AFM711/js/main.js', '/viewer/w_AFM711/js/protocol.js',
                          '/viewer/w_AFM711/css/viewer.css', '/viewer/w_AFM711/vendor/three.module.min.js',
                          '/viewer/w_AFM711/vendor/OrbitControls.js', '/common/js/geometryViewer3D.js', '/common/css/theme.css']:
                with urllib.request.urlopen(base + asset, timeout=3) as response:
                    assert response.status == 200 and response.read(), asset
            peer, _ = listener.accept(); peer.settimeout(3)
            def receive_record():
                data = bytearray()
                while len(data) < 13:
                    chunk = peer.recv(13 - len(data))
                    if not chunk: raise EOFError('TCP client closed')
                    data.extend(chunk)
                return bytes(data)
            query = receive_record()
            assert query == record(0x500, [0x16,0,0,0,0,0,0,0]), query.hex()
            command = Commands(ws_port)
            def state(sort=1):
                peer.sendall(record(0x201, [0xc0,0x14,0,0,sort<<4,4,0,0]))
            state()
            scan = (record(0x700,[1,0,21]) + record(0x60a,[1,0x12,0x34,0]) +
                    record(0x60b,[0x57,0x9d,0x34,0x1d,0x47,0xa0,2,0x80]))
            # TCP reads need not coincide with 13-byte CANET records.
            peer.sendall(scan[:7]); time.sleep(.02)
            peer.sendall(scan[7:29]); time.sleep(.02)
            peer.sendall(scan[29:])
            deadline=time.monotonic()+3
            while True:
                snapshot=command.call()
                if snapshot['scan']['complete']: break
                assert time.monotonic()<deadline, snapshot
                time.sleep(.02)
            assert snapshot['protocol']==1 and snapshot['firmware']==[1,0,21]
            assert snapshot['scan']['counter']==0x1234 and len(snapshot['scan']['objects'])==1
            assert abs(snapshot['scan']['objects'][0]['longitudinal']-3)<.0001
            # Preview/config reads must not transmit persistent commands.
            for _ in range(3): assert command.call('getConfig')['ok']
            peer.settimeout(.15)
            try:
                unexpected=peer.recv(4096); raise AssertionError(unexpected.hex())
            except socket.timeout: pass
            assert not command.call('saveSensor',config={'canBaudRate':2})['ok']
            result=command.call('saveSensor',config={'sortIndex':2}); assert result['ok'] and result['save']['status']=='pending'
            peer.settimeout(3)
            outgoing=receive_record()
            assert outgoing==record(0x200,[0xc0,0,0,0,0,0xa0,0,0]), outgoing.hex()
            state(2)
            deadline=time.monotonic()+3
            while True:
                result=command.call()
                if result['save']['status']!='pending': break
                assert time.monotonic()<deadline
                time.sleep(.02)
            assert result['save']['status']=='confirmed', result
            # The only follow-up is a read; empty scans explicitly replace previous tracks.
            outgoing=receive_record(); assert outgoing==query
            peer.sendall(record(0x60a,[0,0x12,0x35,0]))
            deadline=time.monotonic()+3
            while True:
                snapshot=command.call()
                if snapshot['scan']['counter']==0x1235: break
                assert time.monotonic()<deadline
                time.sleep(.02)
            assert snapshot['scan']['complete'] and snapshot['scan']['objects']==[]
            # A disconnected partial record must not corrupt the next TCP session.
            peer.sendall(record(0x60a,[1,0x12,0x36,0])[:7])
            time.sleep(.05)
            peer.close(); peer = None
            peer, _ = listener.accept(); peer.settimeout(3)
            state(2)
            peer.sendall(record(0x60a,[0,0x12,0x37,0]))
            deadline=time.monotonic()+3
            while True:
                snapshot=command.call()
                if snapshot['scan']['counter']==0x1237: break
                assert time.monotonic()<deadline, snapshot
                time.sleep(.02)
            assert snapshot['scan']['complete'] and snapshot['scan']['objects']==[]
            assert snapshot['stats']['invalid']==0, snapshot['stats']
            print('AFM711 TCP → CANET → driver → WebSocket and HTTP integration passed')
        except BaseException:
            log.flush(); log.seek(0); print(log.read()[-8000:]); raise
        finally:
            if command: command.ws.close()
            if peer: peer.close()
            listener.close()
            if process:
                process.send_signal(signal.SIGINT)
                try: process.wait(timeout=8)
                except subprocess.TimeoutExpired: process.kill(); process.wait(); raise
            log.close()


if __name__ == '__main__': main()
