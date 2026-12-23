"""Boot native Architecture Lab in the serial shell and guest GUI."""
from pathlib import Path
import socket
import subprocess
import tempfile
import time

from desktop_qmp import command, key, pixel, pointer as send_pointer, read_line, screenshot, wait_for


def pointer(sock,x,y,pressed=None):
    send_pointer(sock,x,y,pressed)
    if pressed is False:
        time.sleep(.3)  # Let guest input dequeue and present the resulting frame.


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
                        ("archlab bits 0x3fc00000","IEEE-754 binary32 fields:"),
                        ("archlab pipeline","SIMULATED retired=6"),
                        ("archlab pipeline forward 0x00500093,0x00300113,0x002081b3","x3=8 x5=0"),
                        ("archlab pipeline structural 0x00002083,0x00100113,0x00200193,0x00300213,0x00400293,0x00500313,0x00600393","hazard mode=structural"),
                        ("archlab pipeline predict 0x00300093,0xfff08093,0xfe009ee3,0x00700113","predictions=3"),
                        ("archlab cache","SIMULATED hits="),
                        ("archlab cache 64 16 2 fifo","capacity=64 block=16 ways=2"),
                        ("archlab cache 64 16 2 lru wt noalloc repeat","write-through/no-write-allocate"),
                        ("archlab calc cpi 200 400","SIMULATED CPI=2.00"),
                        ("archlab calc amdahl 80 4","SIMULATED Amdahl speedup=2.50"),
                        ("archlab calc amat 1 25 10","SIMULATED AMAT cycles=3.50"),
                        ("archlab calc freq 10","SIMULATED frequency MHz=100.00"),
                        ("archlab calc period 100","SIMULATED clock period ns=10.00"),
                        ("archlab bench arithmetic","LIVE QEMU guest benchmark arithmetic"),
                        ("archlab bench random","LIVE QEMU guest benchmark random"),
                        ("archlab bench syscalls","LIVE QEMU guest benchmark syscalls"),
                        ("archlab bench context","LIVE QEMU guest benchmark context"),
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
                    if pixel(opened,160,110)!=(37,99,235):
                        raise RuntimeError("Architecture Lab window did not open")
                    pointer(sock,214,404,True);pointer(sock,214,404,False)
                    time.sleep(.2)
                    stepped=screenshot(sock,ppm)
                    if stepped==opened:raise RuntimeError("pipeline step did not update GUI")
                    pointer(sock,280,158,True);pointer(sock,280,158,False)
                    time.sleep(.15)
                    cache=screenshot(sock,ppm)
                    if cache==stepped:raise RuntimeError("cache tab did not open")
                    pointer(sock,214,392,True);pointer(sock,214,392,False)
                    time.sleep(.15)
                    if screenshot(sock,ppm)==cache:
                        raise RuntimeError("cache workload did not update GUI")
                    pointer(sock,365,158,True);pointer(sock,365,158,False)
                    for _ in range(10):key(sock,"backspace");time.sleep(.06)
                    for letter in ("0","x","0","0","2","0","8","1","b","3","ret"):
                        key(sock,letter);time.sleep(.06)
                    coded=screenshot(sock,ppm)
                    pointer(sock,329,368,True);pointer(sock,329,368,False)
                    time.sleep(.12)
                    cleared=screenshot(sock,ppm)
                    if cleared==coded:raise RuntimeError("GUI program clear did not update")
                    pointer(sock,224,368,True);pointer(sock,224,368,False)
                    time.sleep(.12)
                    if screenshot(sock,ppm)==cleared:
                        raise RuntimeError("GUI instruction add did not update")
                    pointer(sock,204,158,True);pointer(sock,204,158,False)
                    pointer(sock,302,404,True);pointer(sock,302,404,False)
                    pointer(sock,482,158,True);pointer(sock,482,158,False)
                    before_model=screenshot(sock,ppm)
                    for _ in range(10):key(sock,"backspace");time.sleep(.06)
                    for letter in ("4","2","ret"):
                        key(sock,letter);time.sleep(.06)
                    time.sleep(.12)
                    if screenshot(sock,ppm)==before_model:
                        raise RuntimeError("GUI editable register did not update")
                    pointer(sock,550,158,True);pointer(sock,550,158,False)
                    before_memory=screenshot(sock,ppm)
                    pointer(sock,393,268,True);pointer(sock,393,268,False)
                    time.sleep(.12)
                    if screenshot(sock,ppm)==before_memory:
                        raise RuntimeError("GUI safe memory snapshot did not update")
                    pointer(sock,420,158,True);pointer(sock,420,158,False)
                    time.sleep(.2)
                    pointer(sock,535,435,True);pointer(sock,535,435,False)
                    time.sleep(.12)
                    branch_view=screenshot(sock,ppm)
                    pointer(sock,224,368,True);pointer(sock,224,368,False)
                    time.sleep(.12)
                    if screenshot(sock,ppm)==branch_view:
                        raise RuntimeError("branch predictor controls did not update GUI")
                    pointer(sock,305,409,True);pointer(sock,305,409,False)
                    time.sleep(.12)
                    allocation_view=screenshot(sock,ppm)
                    pointer(sock,226,373,True);pointer(sock,226,373,False)
                    time.sleep(.12)
                    if screenshot(sock,ppm)==allocation_view:
                        raise RuntimeError("page allocation did not update GUI")
                    pointer(sock,342,373,True);pointer(sock,342,373,False)
                    pointer(sock,429,373,True);pointer(sock,429,373,False)
                    pointer(sock,529,373,True);pointer(sock,529,373,False)
                    pointer(sock,395,409,True);pointer(sock,395,409,False)
                    time.sleep(.12)
                    performance_view=screenshot(sock,ppm)
                    pointer(sock,225,322,True);pointer(sock,225,322,False)
                    time.sleep(.12)
                    if screenshot(sock,ppm)==performance_view:
                        raise RuntimeError("performance sample did not update GUI")
                    pointer(sock,485,409,True);pointer(sock,485,409,False)
                    time.sleep(.12)
                    datapath_view=screenshot(sock,ppm)
                    pointer(sock,225,352,True);pointer(sock,225,352,False)
                    time.sleep(.12)
                    if screenshot(sock,ppm)==datapath_view:
                        raise RuntimeError("datapath step did not update GUI")
                    print("GUI Architecture Lab pipeline, cache contents, code, registers, memory, live, branch, allocation, performance and datapath views passed")
                    proc.stdin.write(b"shutdown\n");proc.stdin.flush()
                    if proc.wait(timeout=4)!=0:raise RuntimeError("shutdown failed")
            finally:
                if proc.poll() is None:proc.terminate()
                try:proc.communicate(timeout=3)
                except subprocess.TimeoutExpired:
                    proc.kill();proc.communicate()


if __name__=="__main__":main()
