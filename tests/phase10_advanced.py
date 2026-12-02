"""Boot the independent native M/S/Sv32 profile and verify its guest evidence."""
import argparse
from pathlib import Path
import re
import subprocess


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", required=True, type=Path)
    parser.add_argument("--harts", required=True, type=int, choices=(1, 2, 4))
    args = parser.parse_args()
    command = [
        "qemu-system-riscv32", "-machine", "virt", "-bios", "none",
        "-cpu", "rv32,pmp=true", "-m", "64", "-smp", str(args.harts),
        "-nographic", "-serial", "stdio", "-monitor", "none",
        "-kernel", str(args.elf.resolve()),
    ]
    completed = subprocess.run(command, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT, timeout=12,
                               check=False, text=True)
    output = completed.stdout
    required = (
        "P10 S-MODE SV32 ENTERED",
        "PTE=2010005b PA=80400000",
        "P10 VM VA=40400000 VPN1=00000101 VPN0=00000000 OFF=00000000 PDE=20200053 PTE=20200053 PA=80800000",
        "P10 VM VA=80000000 VPN1=00000200 VPN0=00000000 OFF=00000000 PDE=200000cf PTE=200000cf PA=80000000",
        "P10 VM VA=50000000 VPN1=00000140 VPN0=00000000 OFF=00000000 PDE=00000000 PTE=00000000 FAULT",
        "P10 USER SPACE 0 ECALL AND SV32 FAULTS PASS",
        "P10 SIMULATED TLB MISS HIT FLUSH MISS PASS",
        "P10 SATP SWITCH AND SFENCE.VMA",
        "PTE=2030005b PA=80c00000",
        "P10 USER SPACE 1 ECALL AND SV32 FAULTS PASS",
        "P10 ATOMIC JOBS AND M/S IPIS PASS",
        "P10 ADVANCED PROFILE PASS",
    )
    if completed.returncode != 0 or "P10 FAIL" in output:
        raise AssertionError(f"QEMU exited {completed.returncode}:\n{output}")
    for marker in required:
        if marker not in output:
            raise AssertionError(f"Missing {marker!r}:\n{output}")
    if not re.search(r"P10 VM VA=40003000 .* PDE=[0-9a-f]{8} PTE=00000000 FAULT", output):
        raise AssertionError(f"Missing second-level invalid PTE walk:\n{output}")
    records = re.findall(
        r"P10 HART ([0-9a-f]{8}) JOBS=([0-9a-f]{8}) STATE=([0-9a-f]{8})", output)
    jobs = {int(hart, 16): int(count, 16) for hart, count, _ in records}
    if set(jobs) != set(range(args.harts)) or sum(jobs.values()) != 16:
        raise AssertionError(f"Wrong hart job accounting: {jobs}\n{output}")
    if any(count == 0 for count in jobs.values()):
        raise AssertionError(f"A hart did not execute its pinned job: {jobs}")
    if any(int(state, 16) != 4 for _, _, state in records):
        raise AssertionError(f"A hart did not reach DONE: {records}")
    print(f"Phase 10 advanced RV32 QEMU {args.harts}-hart profile PASS: "
          f"S-mode, Sv32 permissions, ECALL, M/S IPIs, {jobs}")


if __name__ == "__main__":
    main()
