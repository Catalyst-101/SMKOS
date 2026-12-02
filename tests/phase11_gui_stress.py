"""Bounded QEMU stress of guest GUI input, windows, and disposable disk I/O."""
from pathlib import Path
import socket
import subprocess
import tempfile
import time

from phase8_qmp import command, key, pixel, pointer, read_line, screenshot, wait_for


def send_line(process, line):
    process.stdin.write((line + "\n").encode())
    process.stdin.flush()


def wait_count(log, needle, count, seconds=6):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if log.read_text(errors="replace").count(needle) >= count:
            return
        time.sleep(.05)
    raise RuntimeError(f"missing {count} copies of {needle!r}")


def wait_lab_pixel(sock, ppm, open_window, seconds=3):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        frame = screenshot(sock, ppm)
        visible = pixel(frame, 160, 110) == (196, 248, 42)
        if visible == open_window:
            return
        time.sleep(.05)
    state = "open" if open_window else "close"
    raise RuntimeError(f"Architecture Lab did not {state}")


def main():
    root = Path(__file__).resolve().parents[1]
    elf = root / "build/rv32ima/virt-serial.elf"
    disc = root / "apps/disc.tar"
    if not elf.exists() or not disc.exists():
        raise RuntimeError("build virt-serial.elf and apps/disc.tar first")
    with tempfile.TemporaryDirectory(prefix="smkos-phase11-") as name:
        temp = Path(name)
        disk, qmp, log, ppm = (temp / part for part in
                               ("disk.img", "qmp", "serial", "screen.ppm"))
        with disk.open("wb") as image:
            image.truncate(1024 * 1024)
        cmd = [
            "qemu-system-riscv32", "-machine", "virt", "-bios", "none",
            "-cpu", "rv32,pmp=true", "-m", "64", "-smp", "1",
            "-display", "none", "-serial", "stdio", "-monitor", "none",
            "-qmp", f"unix:{qmp},server=on,wait=off",
            "-global", "virtio-mmio.force-legacy=false",
            "-device", "virtio-gpu-device", "-device", "virtio-keyboard-device",
            "-device", "virtio-tablet-device",
            "-drive", f"file={disc},format=raw,if=pflash,unit=1",
            "-drive", f"file={disk},format=raw,if=none,id=stressdisk",
            "-device", "virtio-blk-device,drive=stressdisk",
            "-kernel", str(elf),
        ]
        with log.open("wb") as output:
            proc = subprocess.Popen(cmd, cwd=root, stdin=subprocess.PIPE,
                                    stdout=output, stderr=subprocess.PIPE)
            try:
                deadline = time.monotonic() + 15
                while not qmp.exists():
                    if proc.poll() is not None or time.monotonic() > deadline:
                        raise RuntimeError("QEMU did not start")
                    time.sleep(.02)
                with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as sock:
                    sock.settimeout(5)
                    sock.connect(str(qmp))
                    read_line(sock)
                    command(sock, "qmp_capabilities")
                    wait_for(log, "SMKOS: C kernel boot check passed", deadline)
                    send_line(proc, "format YES")
                    send_line(proc, "df")
                    wait_for(log, "disk mounted=1 files=0/16", time.monotonic()+5)
                    for i in range(8):
                        send_line(proc, f"write stress{i} value{i}")
                    send_line(proc, "df")
                    wait_for(log, "disk mounted=1 files=8/16", time.monotonic()+6)
                    for i in range(8):
                        send_line(proc, f"rm stress{i}")
                    send_line(proc, "df")
                    wait_count(log, "disk mounted=1 files=0/16", 2)

                    for _ in range(12):
                        pointer(sock, 25, 420, True)
                        pointer(sock, 25, 420, False)
                        wait_lab_pixel(sock, ppm, True)
                        pointer(sock, 592, 121, True)
                        pointer(sock, 592, 121, False)
                        wait_lab_pixel(sock, ppm, False)
                    pointer(sock, 120, 95, True)
                    pointer(sock, 120, 95, False)
                    before = screenshot(sock, ppm)
                    for _ in range(80):
                        key(sock, "a")
                    time.sleep(.2)
                    after = screenshot(sock, ppm)
                    if after == before:
                        raise RuntimeError("rapid keyboard input did not reach guest")
                    if proc.poll() is not None:
                        raise RuntimeError("desktop exited during stress")
                    soak_deadline = time.monotonic() + 8
                    while time.monotonic() < soak_deadline:
                        screenshot(sock, ppm)
                        if proc.poll() is not None:
                            raise RuntimeError("desktop exited during soak")
                        time.sleep(.4)
                    print("Phase 11 GUI/disk stress PASS: 8 create/remove cycles, "
                          "12 window lifecycles, 80 rapid keys, 8-second soak")
                    send_line(proc, "shutdown")
                    if proc.wait(timeout=5) != 0:
                        raise RuntimeError("guest shutdown failed")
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
