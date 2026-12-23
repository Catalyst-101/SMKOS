"""Compare Phase 9's reference words with GNU assembler/objdump output."""
from pathlib import Path
import re
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
source=root/"tests/instruction_encoding.s"
with tempfile.TemporaryDirectory() as directory:
    obj=Path(directory)/"reference.o"
    subprocess.run(["riscv64-unknown-elf-as","-march=rv32ima_zicsr_zifencei",
                    "-mabi=ilp32","-o",str(obj),str(source)],check=True)
    result=subprocess.run(["riscv64-unknown-elf-objdump","-d",str(obj)],
                          check=True,capture_output=True,text=True).stdout
    words=[int(value,16) for value in re.findall(
        r"^\s*[0-9a-f]+:\s+([0-9a-f]{8})\s",result,re.M)]
    expected=[0x002081b3,0xfff10093,0x00302023,0x00002203,0x004182b3,
              0x0000006f,0x123450b7,0x40315093,0x00311093]
    if words[:len(expected)]!=expected:
        raise RuntimeError(f"GNU assembler encoding mismatch: {words[:len(expected)]}")
    if len(words)!=13:
        raise RuntimeError(f"reference program has {len(words)} instructions")
    print("GNU assembler/objdump RV32IMA reference encodings verified:",len(words))
