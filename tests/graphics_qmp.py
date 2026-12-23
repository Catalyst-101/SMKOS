"""QEMU integration check: guest GPU pixels and real VirtIO input events.

This is only a host-side test harness. Rendering and input handling live in
the native RISC-V kernel. Requires the phase7_input ELF built with make.
"""
import json
from pathlib import Path
import socket
import subprocess
import tempfile
import time


def qmp_read(sock):
    data = b""
    while not data.endswith(b"\n"):
        block = sock.recv(1)
        if not block:
            raise RuntimeError("QMP closed")
        data += block
    return json.loads(data)


def qmp(sock, name, arguments=None):
    request = {"execute": name}
    if arguments is not None:
        request["arguments"] = arguments
    sock.sendall(json.dumps(request).encode() + b"\n")
    while True:
        response = qmp_read(sock)
        if "event" in response:
            continue
        if "error" in response:
            raise RuntimeError(f"{name}: {response['error']}")
        return response


def wait_for_log(log, needle, deadline):
    while time.monotonic() < deadline:
        if log.exists() and needle in log.read_text(errors="replace"):
            return
        time.sleep(0.05)
    raise RuntimeError(f"missing guest output: {needle}\n{log.read_text(errors='replace') if log.exists() else ''}")


def pixel_check(path):
    data = path.read_bytes()
    # QEMU screendump defaults to binary PPM (P6).
    if not data.startswith(b"P6\n"):
        raise RuntimeError("QEMU screenshot is not PPM")
    head, pixels = data.split(b"\n255\n", 1)
    width, height = map(int, head.splitlines()[1].split())
    if width != 640 or height != 480:
        raise RuntimeError(f"wrong scanout size: {width}x{height}")
    def at(x, y):
        offset = (y * width + x) * 3
        return tuple(pixels[offset:offset+3])
    if at(0, 0) != (0x17, 0x2e, 0x55):
        raise RuntimeError(f"wrong header pixel: {at(0, 0)}")
    if at(30, 70) != (0x3e, 0x7f, 0xd1):
        raise RuntimeError(f"wrong title bar pixel: {at(30, 70)}")
    if at(21, 15) != (255, 255, 255):
        raise RuntimeError(f"wrong text pixel: {at(21, 15)}")
    if at(64, 166) != (0xf2, 0x8c, 0x40):
        raise RuntimeError(f"wrong line pixel: {at(64, 166)}")
    if at(0, 470) != (0x12, 0x22, 0x3c):
        raise RuntimeError(f"wrong background pixel: {at(0, 470)}")
    print("QEMU screenshot: 640x480, sampled guest RGB pixels match")


def main():
    root = Path(__file__).resolve().parents[1]
    elf = root / "build/rv32ima/test_graphics_input.elf"
    if not elf.is_file():
        raise RuntimeError(f"build first: {elf}")
    with tempfile.TemporaryDirectory(prefix="smkos-phase7-") as tmp:
        tmp = Path(tmp)
        monitor, log, screenshot = tmp / "qmp", tmp / "serial", tmp / "display.ppm"
        command = ["qemu-system-riscv32", "-machine", "virt", "-bios", "none",
                   "-cpu", "rv32,pmp=true", "-m", "64", "-smp", "1",
                   "-display", "none", "-serial", f"file:{log}",
                   "-monitor", "none", "-qmp", f"unix:{monitor},server=on,wait=off",
                   "-global", "virtio-mmio.force-legacy=false",
                   "-device", "virtio-gpu-device", "-device", "virtio-keyboard-device",
                   "-device", "virtio-tablet-device", "-kernel", str(elf)]
        proc = subprocess.Popen(command, cwd=root, stdout=subprocess.DEVNULL,
                                stderr=subprocess.PIPE)
        try:
            deadline = time.monotonic() + 15
            while not monitor.exists():
                if proc.poll() is not None or time.monotonic() > deadline:
                    raise RuntimeError("QEMU monitor did not start")
                time.sleep(0.02)
            with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as sock:
                sock.settimeout(5)
                sock.connect(str(monitor))
                qmp_read(sock)
                qmp(sock, "qmp_capabilities")
                wait_for_log(log, "Testing phase7_input(render):", deadline)
                qmp(sock, "screendump", {"filename": str(screenshot)})
                pixel_check(screenshot)
                qmp(sock, "input-send-event", {"events": [
                    {"type": "key", "data": {"down": True,
                     "key": {"type": "qcode", "data": "a"}}},
                    {"type": "key", "data": {"down": False,
                     "key": {"type": "qcode", "data": "a"}}},
                    {"type": "key", "data": {"down": True,
                     "key": {"type": "qcode", "data": "shift"}}},
                    {"type": "key", "data": {"down": True,
                     "key": {"type": "qcode", "data": "b"}}},
                    {"type": "key", "data": {"down": False,
                     "key": {"type": "qcode", "data": "b"}}},
                    {"type": "key", "data": {"down": False,
                     "key": {"type": "qcode", "data": "shift"}}}]})
                qmp(sock, "input-send-event", {"events": [
                    {"type": "abs", "data": {"axis": "x", "value": 20000}},
                    {"type": "btn", "data": {"down": True, "button": "left"}},
                    {"type": "btn", "data": {"down": True, "button": "wheel-up"}}]})
                wait_for_log(log, "Run 11 tests. 0 tests failed, 11 tests OK", deadline)
                print("VirtIO keys, text, modifiers, tablet motion, buttons, and wheel: guest assertions passed")
        finally:
            if proc.poll() is None:
                proc.terminate()
            try:
                proc.communicate(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.communicate()


if __name__ == "__main__":
    main()
