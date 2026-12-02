"""Verify the isolated optimized ELF reaches the live serial shell in QEMU."""
from pathlib import Path
import subprocess
import tempfile
import time


def main():
    root = Path(__file__).resolve().parents[1]
    elf = root / "build/rv32ima-release/virt-serial.elf"
    if not elf.exists():
        raise RuntimeError("build release serial ELF first")
    with tempfile.TemporaryDirectory(prefix="smkos-release-") as name:
        log = Path(name) / "serial.log"
        cmd = ["qemu-system-riscv32", "-machine", "virt", "-bios", "none",
               "-cpu", "rv32,pmp=true", "-m", "64", "-smp", "1",
               "-nographic", "-serial", "stdio", "-monitor", "none",
               "-kernel", str(elf)]
        with log.open("wb") as output:
            process = subprocess.Popen(cmd, cwd=root, stdin=subprocess.DEVNULL,
                                       stdout=output, stderr=subprocess.STDOUT)
            try:
                deadline = time.monotonic() + 8
                while time.monotonic() < deadline:
                    content = log.read_text(errors="replace")
                    if "SMKOS: C kernel boot check failed" in content:
                        raise AssertionError(content[-500:])
                    if "SMKOS: C kernel boot check passed" in content and "> " in content:
                        print("Phase 11 release ELF boot PASS: kernel check and serial shell")
                        return
                    if process.poll() is not None:
                        raise AssertionError(f"QEMU exited early: {content[-500:]}")
                    time.sleep(.05)
                raise AssertionError(f"release boot timed out: {log.read_text(errors='replace')[-500:]}")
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
