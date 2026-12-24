"""Exercise the presentation target in a resizable Linux PTY on a disk copy."""
import os
from pathlib import Path
import pty
import re
import select
import shutil
import signal
import subprocess
import sys
import tempfile
import termios
import time

COMMANDS = """about
cpuinfo
platform
regs
decode 0x002081b3
archlab encode addi 1 2 12
archlab compiler
csr
interrupts
timer
ps
sched-demo
sched stats
memmap
meminfo
heapinfo
stackinfo
mem endian
mem test
devices
uart
virtio
diskinfo
mkdir ca339
cd ca339
pwd
touch note
write note Hello RV32
cat note
ls -l
stat note
df
archlab alu 5 3
archlab datapath 0x002081b3
archlab pipeline stall
archlab pipeline forward
archlab cache 64 16 1 lru wb alloc repeat
archlab cache 64 16 2 lru wb alloc repeat
archlab calc cpi 200 400""".splitlines()


def run(disk, commands):
    master, slave = pty.openpty()
    termios.tcsetwinsize(slave, (32, 120))
    process = subprocess.Popen(["make", "-s", "run-demo", f"BLOCK_IMAGE={disk}"],
                               stdin=slave, stdout=slave, stderr=slave,
                               start_new_session=True)
    results = {}
    try:
        for cmd in ["", *commands]:
            if cmd:
                os.write(master, cmd.encode() + b"\r")
            data = b""
            deadline = time.monotonic() + (10 if cmd else 90)
            while not re.search(rb"\n/(?:ca339)?> $", data):
                if time.monotonic() > deadline or process.poll() is not None:
                    raise AssertionError((cmd, data[-500:]))
                if select.select([master], [], [], .2)[0]:
                    data += os.read(master, 65536)
                if cmd == "archlab compiler":
                    termios.tcsetwinsize(slave, (25, 80))
                if cmd == "memmap":
                    termios.tcsetwinsize(slave, (40, 120))
            output = data.decode().replace("\r", "")
            print(output, flush=True)
            clean = re.sub(r"\x1b\[[0-9;]+m", "", output)
            if cmd and "\x1b" not in cmd:
                assert "\x1b" not in clean and "\t" not in clean, cmd
                assert max(map(len, clean.splitlines())) < 80, cmd
            if cmd == "about":
                assert "\x1b[1;36m" in output
            if cmd == "theme status":
                assert "\x1b[32m" in output
            if cmd == "theme on extra":
                assert "\x1b[31m" in output
            if cmd == "format":  # no confirmation, only the warning on the copy
                assert "\x1b[33m" in output
            if cmd == "theme off":
                assert "\x1b" not in output
            results[cmd] = clean
        os.write(master, b"shutdown\r")
        assert process.wait(timeout=6) == 0
    finally:
        if process.poll() is None:
            os.killpg(process.pid, signal.SIGTERM)
            process.wait(timeout=5)
        os.close(master)
        os.close(slave)
    return results


def check(source):
    with tempfile.TemporaryDirectory() as tmp:
        disk = Path(tmp) / "copy.img"
        shutil.copyfile(source, disk)
        results = run(disk, ["theme on", "theme status", "theme on extra",
                             "format", *COMMANDS, "theme off", "echo helo\x1b[Dl"])
        assert "Directory created." in results["mkdir ca339"]
        assert "Hello RV32\n" in results["cat note"]
        assert "hello\n" in results["echo helo\x1b[Dl"]
        assert "Unexpected extra argument" in results["theme on extra"]
        assert "SFS2 mounted, writable" in results["diskinfo"]
        for event in ("timer IRQ on task", "saved task", "selected task",
                      "resumed at tick", "scheduler demo PASS"):
            assert event in results["sched-demo"], event
        for cmd in COMMANDS:
            assert "Error:" not in results[cmd] and "Error in " not in results[cmd], cmd
        assert "04 03 02 01" in results["mem endian"]
        assert "memory selftest failures: 0" in results["mem test"]
        assert "0000000  00010  00001  000     00011  0110011" in results[COMMANDS[4]]
        assert "0x00c10093" in results[COMMANDS[5]]
        assert results["archlab compiler"].count("C lab_") == 7
        alu = results["archlab alu 5 3"]
        for op, value in dict(add=8, sub=2, sll=40, sra=0, slt=0, sltu=0,
                              mul=15, div=1, rem=2, xor=6,
                              **{"and": 1, "or": 7, "not": -6}).items():
            assert re.search(rf" {op}=0x{value & 0xffffffff:08x} +signed={value}\n", alu)
        assert "x3=0x00000008" in results["archlab datapath 0x002081b3"]
        for mode, stalls, forwards in [("stall", 6, 0), ("forward", 1, 4)]:
            out = results[f"archlab pipeline {mode}"]
            cycles = 6 + 4 + stalls
            assert f"Total cycles={cycles}" in out
            assert f"retired=6 stalls={stalls} forwards={forwards} faults=0" in out
            assert f"CPI={cycles/6:.2f} IPC={6/cycles:.2f}" in out
            assert out.count("STALL") == stalls
        for ways in [1, 2]:
            out = results[f"archlab cache 64 16 {ways} lru wb alloc repeat"]
            assert "hits=7 misses=1 evictions=0" in out and "hit%=87.50" in out
        assert "CPI=2.00 IPC=0.50" in results[COMMANDS[-1]]
        assert "Hello RV32\n" in run(disk, ["cat /ca339/note"])["cat /ca339/note"]
        print("Demo PASS including resize, arithmetic, ANSI and second boot")


if __name__ == "__main__":
    check(sys.argv[1] if len(sys.argv) > 1 else "smkos.img")
