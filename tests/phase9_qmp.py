"""Boot native Architecture Lab in the serial shell and guest GUI."""
from pathlib import Path
import socket
import subprocess
import tempfile
import time

from phase8_qmp import command, key, pixel, pointer, read_line, screenshot, wait_for


def main():
    root=Path(__file__).resolve().parents[1]
    elf=root/"build/rv32ima/virt-serial.elf"
    if not elf.exists() or not (root/"apps/disc.tar").exists():
        raise RuntimeError("build virt-serial.elf and apps/disc.tar first")
    with tempfile.TemporaryDirectory(prefix="smkos-phase9-") as name:
        d=Path(name);qmp=d/"qmp";log=d/"serial";ppm=d/"screen.ppm"
        cmd=["qemu-system-riscv32","-machine","virt","-bios","none",
             "-cpu","rv32,pmp=true","-m","64","-smp","1","-display","none",
             "-serial","stdio","-monitor","none",
             "-qmp",f"unix:{qmp},server=on,wait=off",
             "-global","virtio-mmio.force-legacy=false",
             "-device","virtio-gpu-device","-device","virtio-keyboard-device",
             "-device","virtio-tablet-device",
             "-drive","file=apps/disc.tar,format=raw,if=pflash,unit=1",
             "-kernel",str(elf)]
        with log.open("wb") as output:
            proc=subprocess.Popen(cmd,cwd=root,stdin=subprocess.PIPE,
                                  stdout=output,stderr=subprocess.PIPE)
            try:
                deadline=time.monotonic()+15
                while not qmp.exists():
                    if proc.poll() is not None or time.monotonic()>deadline:
                        raise RuntimeError("QEMU did not start")
                    time.sleep(.02)
                with socket.socket(socket.AF_UNIX,socket.SOCK_STREAM) as sock:
                    sock.settimeout(5);sock.connect(str(qmp));read_line(sock)
                    command(sock,"qmp_capabilities")
                    wait_for(log,"SMKOS: C kernel boot check passed",deadline)
                    for line,needle in [
                        ("archlab decode 0x002081b3","DECODED RV32: add"),
                        ("archlab encode addi 1 2 12","ENCODED: 0x00c10093"),
                        ("archlab encode beq 1 2 -4","ENCODED: 0xfe208ee3"),
                        ("archlab alu 5 3","LIVE RV32 add=0x00000008"),
                        ("archlab bits 0xff","zeroextend8=0x000000ff"),
                        ("archlab pipeline","SIMULATED retired=6"),
                        ("archlab cache","SIMULATED hits="),
                        ("archlab cache 64 16 2 fifo","capacity=64 block=16 ways=2"),
                        ("archlab hazards","SIMULATED RAW and load-use hazards"),
                        ("archlab branch","SIMULATED branch predictor"),
                        ("archlab datapath 0x002081b3","SIMULATED datapath for add"),
                        ("archlab model 5 42","SIMULATED editable x5"),
                        ("archlab alloc","LIVE one-page User Mode allocation"),
                        ("archlab sync","LIVE RV32A AMO old/new="),
                        ("archlab perf","LIVE guest arithmetic loop"),
                        ("archlab compiler","C lab_arithmetic: return (a+b)*3-b;"),
                        ("archlab live","LIVE guest counters"),
                        ("archlab trace","LIVE bounded guest trace"),
                        ("archlab memory 0x80100000","LIVE permitted guest bytes")]:
                        proc.stdin.write((line+"\n").encode());proc.stdin.flush()
                        wait_for(log,needle,time.monotonic()+7)
                    print("Native lab encoding, ALU, datapath, pipeline, hazards, branch, cache, allocation, atomic, counters and trace passed")
                    pointer(sock,25,420,True);pointer(sock,25,420,False)
                    time.sleep(.3)
                    opened=screenshot(sock,ppm)
                    if pixel(opened,160,110)!=(196,248,42):
                        raise RuntimeError("Architecture Lab window did not open")
                    pointer(sock,214,404,True);pointer(sock,214,404,False)
                    time.sleep(.2)
                    stepped=screenshot(sock,ppm)
                    if stepped==opened:raise RuntimeError("pipeline step did not update GUI")
                    pointer(sock,280,158,True);pointer(sock,280,158,False)
                    time.sleep(.15)
                    cache=screenshot(sock,ppm)
                    if cache==stepped:raise RuntimeError("cache tab did not open")
                    pointer(sock,214,322,True);pointer(sock,214,322,False)
                    time.sleep(.15)
                    if screenshot(sock,ppm)==cache:
                        raise RuntimeError("cache workload did not update GUI")
                    pointer(sock,365,158,True);pointer(sock,365,158,False)
                    for _ in range(10):key(sock,"backspace")
                    for letter in ("0","x","0","0","2","0","8","1","b","3","ret"):
                        key(sock,letter)
                    pointer(sock,452,158,True);pointer(sock,452,158,False)
                    time.sleep(.2)
                    print("GUI Architecture Lab pipeline, cache, encoding, live tabs passed")
                    proc.stdin.write(b"shutdown\n");proc.stdin.flush()
                    if proc.wait(timeout=4)!=0:raise RuntimeError("shutdown failed")
            finally:
                if proc.poll() is None:proc.terminate()
                try:proc.communicate(timeout=3)
                except subprocess.TimeoutExpired:
                    proc.kill();proc.communicate()


if __name__=="__main__":main()
