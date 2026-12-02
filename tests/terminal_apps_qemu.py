"""Boot both terminal builds and verify game launch or a clean capability error."""
from pathlib import Path
import re
import subprocess
import tempfile
import time
import unicodedata


ROOT = Path(__file__).resolve().parents[1]
DISC = ROOT / "apps/disc.tar"


def wait_for(log, needle, start=0, seconds=12):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        data = log.read_bytes()
        if b"Kernel panic:" in data:
            raise AssertionError(data[-600:].decode(errors="replace"))
        if needle.encode() in data[start:]:
            return len(data)
        time.sleep(.05)
    raise AssertionError(f"missing {needle!r}: {log.read_bytes()[-600:]!r}")


def send(process, command):
    process.stdin.write((command + "\n").encode())
    process.stdin.flush()


def wait_screen(log, needle, seconds=10):
    """Reconstruct text emitted as individually positioned ANSI glyphs."""
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        data = log.read_bytes()
        if b"Kernel panic:" in data:
            raise AssertionError(data[-600:].decode(errors="replace"))
        cells = {}
        for match in re.finditer(rb"\x1b\[(\d{3});(\d{3})H([^\x1b]*)", data):
            glyph = match.group(3).decode("utf-8", errors="replace")
            if glyph:
                cells[(int(match.group(1)), int(match.group(2)))] = glyph[0]
        for row in {point[0] for point in cells}:
            line = "".join(cells.get((row, col), " ") for col in range(1, 90))
            if needle in unicodedata.normalize("NFKC", line).replace(" ", ""):
                return
        time.sleep(.1)
    rows = []
    for row in sorted({point[0] for point in cells}):
        line = "".join(cells.get((row, col), " ") for col in range(1, 90))
        if line.strip():
            rows.append(f"{row}: {line.rstrip()}")
    raise AssertionError(f"screen did not show {needle!r}: {rows[:12]!r}")


def exercise(elf, screen):
    with tempfile.TemporaryDirectory(prefix="smkos-terminal-") as name:
        log = Path(name) / "serial.log"
        cmd = ["qemu-system-riscv32", "-machine", "virt", "-bios", "none",
               "-cpu", "rv32,pmp=true", "-m", "64", "-smp", "1",
               "-nographic", "-serial", "stdio", "-monitor", "none",
               "-drive", f"file={DISC},format=raw,if=pflash,unit=1",
               "-kernel", str(elf)]
        with log.open("wb") as output:
            proc = subprocess.Popen(cmd, cwd=ROOT, stdin=subprocess.PIPE,
                                    stdout=output, stderr=subprocess.STDOUT)
            try:
                if screen:
                    # The screen-over-serial renderer positions each glyph with
                    # ANSI escapes, so words are not contiguous in the log.
                    wait_for(log, "\x1b[")
                    time.sleep(1)
                    send(proc, "snake")
                    wait_screen(log, "🍎")
                    send(proc, "q")
                    time.sleep(.5)
                    send(proc, "tetris")
                    wait_screen(log, "TETRIS")
                    send(proc, "q")
                    time.sleep(.5)
                else:
                    wait_for(log, "SMKOS: C kernel boot check passed")
                    send(proc, "uptime")
                    wait_for(log, "Uptime:")
                    send(proc, "cpuinfo")
                    wait_for(log, "CPU: RISC-V 32-bit")
                    send(proc, "meminfo")
                    wait_for(log, "Kernel heap:")
                    send(proc, "snake")
                    wait_for(log, "Snake needs the text-screen terminal")
                    send(proc, "tetris")
                    wait_for(log, "Tetris needs the text-screen terminal")
                send(proc, "shutdown")
                if proc.wait(timeout=8) != 0:
                    raise AssertionError("QEMU did not shut down cleanly")
                if b"Kernel panic:" in log.read_bytes():
                    raise AssertionError("kernel panic during terminal app test")
            finally:
                if proc.poll() is None:
                    proc.terminate()
                    try:
                        proc.wait(timeout=3)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.wait()


if __name__ == "__main__":
    if not DISC.is_file():
        raise RuntimeError("build apps/disc.tar first")
    exercise(ROOT / "build/rv32ima/virt.elf", True)
    exercise(ROOT / "build/rv32ima/virt-serial.elf", False)
    print("Terminal apps PASS: readable status, Snake/Tetris, no-screen errors")
