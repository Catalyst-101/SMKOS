"""Check native ELF identity, ISA attributes, key instructions and linkage."""
import argparse
from pathlib import Path
import re
import subprocess


def tool(prefix, name, elf, *options):
    result = subprocess.run([prefix + name, *options, str(elf)],
                            check=True, capture_output=True, text=True)
    return result.stdout


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", type=Path, required=True)
    parser.add_argument("--profile", choices=("primary", "legacy", "advanced"),
                        required=True)
    parser.add_argument("--tool", default="riscv64-unknown-elf-")
    args = parser.parse_args()
    if not args.elf.is_file():
        raise RuntimeError(f"missing ELF: {args.elf}")
    elf = args.elf.resolve()
    header = tool(args.tool, "readelf", elf, "-h")
    attrs = tool(args.tool, "readelf", elf, "-A")
    sections = tool(args.tool, "readelf", elf, "-S")
    symbols = tool(args.tool, "readelf", elf, "-Ws")
    segments = tool(args.tool, "readelf", elf, "-l")
    dynamic = tool(args.tool, "readelf", elf, "-d")
    assembly = tool(args.tool, "objdump", elf, "-d")
    for item in ("Class:                             ELF32",
                 "Machine:                           RISC-V",
                 "Entry point address:               0x80000000"):
        if item not in header:
            raise AssertionError(f"{elf}: missing {item}")
    if ".text" not in sections or ".bss" not in sections:
        raise AssertionError(f"{elf}: missing code or BSS section")
    if not re.search(r"\b_start\b", symbols):
        raise AssertionError(f"{elf}: missing _start symbol")
    if "INTERP" in segments or "There is no dynamic section" not in dynamic:
        raise AssertionError(f"{elf}: unexpected host runtime/dynamic linkage")
    undefined = [line for line in symbols.splitlines()
                 if len(line.split()) > 6 and line.split()[6] == "UND"
                 and line.split()[0] != "0:"]
    if undefined:
        raise AssertionError(f"{elf}: undefined symbols: {undefined[:4]}")
    if args.profile == "legacy":
        if "rv32e" not in attrs or "RVE" not in header:
            raise AssertionError("legacy ELF lost RV32E / ilp32e attributes")
    else:
        for feature in ("rv32i", "m2p", "a2p", "zicsr", "zifencei"):
            if feature not in attrs:
                raise AssertionError(f"{elf}: missing {feature} ISA attribute")
        if "Tag_RISCV_stack_align: 16-bytes" not in attrs:
            raise AssertionError(f"{elf}: missing 16-byte ABI stack alignment")
        for instruction in ("mret", "csrr"):
            if instruction not in assembly:
                raise AssertionError(f"{elf}: missing {instruction}")
    if args.profile == "advanced":
        for instruction in ("sret", "sfence.vma", "amoadd.w.aqrl"):
            if instruction not in assembly:
                raise AssertionError(f"{elf}: missing {instruction}")
        if not re.search(r"csrw\s+satp", assembly):
            raise AssertionError(f"{elf}: missing SATP write")
    print(f"ELF inspection PASS: {args.profile}, ELF32 RISC-V, entry, ISA/ABI, "
          "sections, symbols, native instructions, no dynamic runtime")


if __name__ == "__main__":
    main()
