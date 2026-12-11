"""Use the patched libsigrok client with the real LA-8 command parser over local TCP."""
import argparse
import select
import socket
import subprocess
import tempfile
import time
import zipfile
from pathlib import Path
from test_protocol import Analyzer, DEPTH, pattern


def run(client, archive, mode):
    mask = {"nibble": 0x05, "highpin": 0x80}.get(mode, 0xff)
    with tempfile.TemporaryDirectory() as tmp, socket.socket() as listener:
        board = Analyzer(tmp)
        listener.bind(("127.0.0.1", 0))
        listener.listen()
        addr = "tcp-raw/127.0.0.1/" + str(listener.getsockname()[1])
        process = subprocess.Popen([client, addr, archive, mode])
        peer = None
        captures = 0
        deadline = time.monotonic() + 25
        try:
            while process.poll() is None:
                if time.monotonic() > deadline:
                    raise TimeoutError(mode)
                readable, _, _ = select.select([listener] + ([peer] if peer else []), [], [], 0.02)
                if listener in readable:
                    if peer:
                        peer.close()
                    peer, _ = listener.accept()
                    peer.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                    board.lib.la8_reset()
                if peer not in readable:
                    continue
                command = peer.recv(1024)
                if not command:
                    peer.close()
                    peer = None
                    continue
                for ch in command:
                    board.lib.la8_input(ch)
                    board.lib.la8_service()
                reply = board.read()
                if reply:
                    peer.sendall(reply)
                if board.lib.fixture_armed():
                    assert board.lib.fixture_mode() == (2 if mode == "rising" else -1)
                    if mode == "rising":
                        assert board.lib.fixture_pin() == 9
                    time.sleep(0.02)
                    board.lib.fixture_release(False)
                    payload = board.drain()
                    marker = payload.index(b"$")
                    assert marker == DEPTH * (2 if mask == 0xff else 1)
                    # Split both an encoded sample and the byte-count trailer.
                    peer.sendall(payload[:1])
                    time.sleep(0.003)
                    peer.sendall(payload[1:marker+1])
                    time.sleep(0.03)
                    peer.sendall(payload[marker+1:])
                    captures += 1
            assert process.returncode == 0 and captures == 1, (mode, process.returncode, captures)
        finally:
            if peer:
                peer.close()
            if process.poll() is None:
                process.kill()
            process.wait()
    with zipfile.ZipFile(archive) as sr:
        meta = sr.read("metadata").decode()
        assert "samplerate=24 MHz" in meta, meta
        for i in range(8):
            if mask & (1 << i):
                assert f"probe{i+1}=D{i+2}" in meta, meta
        logic = b"".join(sr.read(k) for k in sr.namelist() if k.startswith("logic-1-"))
        assert logic == bytes(pattern(i) & mask for i in range(DEPTH))
    print(f"PASS {mode}: 65,536 replayed samples, enabled probe names and 24 MHz in the archive.", flush=True)


if __name__ == "__main__":
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("client", type=Path)
    args.add_argument("archive", type=Path, help="output path for the synthetic rising-edge session")
    opts = args.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        for mode in ("immediate", "highpin", "nibble"):
            run(opts.client.resolve(), Path(tmp) / f"{mode}.sr", mode)
        run(opts.client.resolve(), opts.archive.resolve(), "rising")
