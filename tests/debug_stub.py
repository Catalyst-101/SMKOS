"""Verify QEMU's GDB remote stub can stop at native RV32 boot code."""
from pathlib import Path
import socket
import subprocess
import time


def packet(sock, command):
    body = command.encode("ascii")
    sock.sendall(b"$" + body + b"#" + f"{sum(body) & 255:02x}".encode())
    if sock.recv(1) != b"+":
        raise RuntimeError(f"GDB stub did not acknowledge {command}")
    while sock.recv(1) != b"$":
        pass
    payload = bytearray()
    while True:
        part = sock.recv(1)
        if part == b"#":
            break
        if not part:
            raise RuntimeError("GDB stub disconnected")
        payload.extend(part)
    checksum = sock.recv(2)
    if int(checksum, 16) != (sum(payload) & 255):
        raise RuntimeError("GDB packet checksum mismatch")
    sock.sendall(b"+")
    return payload.decode("ascii")


def main():
    root = Path(__file__).resolve().parents[1]
    elf = root / "build/rv32ima/virt-serial.elf"
    if not elf.exists():
        raise RuntimeError("build debug serial ELF first")
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        port = probe.getsockname()[1]
    cmd = ["qemu-system-riscv32", "-machine", "virt", "-bios", "none",
           "-cpu", "rv32,pmp=true", "-m", "64", "-smp", "1",
           "-nographic", "-serial", "null", "-monitor", "none",
           "-S", "-gdb", f"tcp:127.0.0.1:{port}", "-kernel", str(elf)]
    process = subprocess.Popen(cmd, cwd=root, stdin=subprocess.DEVNULL,
                               stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    try:
        deadline = time.monotonic() + 6
        while True:
            try:
                sock = socket.create_connection(("127.0.0.1", port), timeout=3)
                break
            except OSError:
                if process.poll() is not None or time.monotonic() > deadline:
                    raise RuntimeError("QEMU GDB stub did not start")
                time.sleep(.05)
        with sock:
            sock.settimeout(5)
            if not packet(sock, "?").startswith("T05"):
                raise AssertionError("QEMU was not stopped for debugging")
            registers = packet(sock, "g")
            if len(registers) < 32 * 8:
                raise AssertionError("RV32 register packet is incomplete")
            instruction = packet(sock, "m80000000,4")
            if len(instruction) != 8:
                raise AssertionError("cannot inspect kernel entry memory")
            if packet(sock, "Z0,80000000,4") != "OK":
                raise AssertionError("cannot set boot breakpoint")
            stop = packet(sock, "c")
            if not stop.startswith("T05"):
                raise AssertionError(f"boot breakpoint did not stop: {stop}")
            pc = packet(sock, "p20")  # register 32 is the RISC-V program counter
            if pc.lower() != "00000080":
                raise AssertionError(f"wrong stopped PC: {pc}")
            if packet(sock, "z0,80000000,4") != "OK":
                raise AssertionError("cannot remove breakpoint")
        print("Phase 11 QEMU GDB-stub PASS: halt, registers, memory, boot breakpoint")
    finally:
        if process.poll() is None:
            process.terminate()
        try:
            process.wait(timeout=3)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()


if __name__ == "__main__":
    main()
