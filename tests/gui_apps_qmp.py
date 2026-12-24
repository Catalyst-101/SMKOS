"""Exercise real guest windows and inspect local pixel regions via QMP."""
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import time

from desktop_qmp import command, key, pointer, read_line, screenshot, wait_for


def crop(frame, x, y, width, height):
    return b"".join(frame[(row*640+x)*3:(row*640+x+width)*3]
                    for row in range(y, y+height))


def main():
    root=Path(__file__).resolve().parents[1]
    elf=root/"build/rv32ima/virt-serial.elf"
    if not elf.exists():raise RuntimeError("build virt-serial.elf with OUTPUT_DEV=2 first")
    with tempfile.TemporaryDirectory(prefix="smkos-phase8-") as d:
        d=Path(d);qmp=d/"qmp";log=d/"serial";ppm=d/"desktop.ppm"
        disk=d/"disk.img"
        with disk.open("wb") as image:image.truncate(1024*1024)
        cmd=["qemu-system-riscv32","-machine","virt","-bios","none",
             "-cpu","rv32,pmp=true","-m","64","-smp","1","-display","none",
             "-serial","stdio","-monitor","none",
             "-qmp",f"unix:{qmp},server=on,wait=off",
             "-global","virtio-mmio.force-legacy=false",
             "-device","virtio-gpu-device","-device","virtio-keyboard-device",
             "-device","virtio-tablet-device",
             "-drive","file=apps/disc.tar,format=raw,if=pflash,unit=1",
             "-drive",f"file={disk},format=raw,if=none,id=smkosblk",
             "-device","virtio-blk-device,drive=smkosblk",
             "-kernel",str(elf)]
        serial_output=log.open("wb")
        proc=subprocess.Popen(cmd,cwd=root,stdin=subprocess.PIPE,
                              stdout=serial_output,stderr=subprocess.PIPE)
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
                time.sleep(.8)
                def click(x,y):
                    pointer(sock,x,y,True)
                    pointer(sock,x,y,False)
                    time.sleep(.24)

                def snap(name):
                    folder=Path(os.environ.get("SMKOS_SHOTS",d))
                    return screenshot(sock,folder/(name+".ppm"))

                def run(text, expected):
                    start=log.stat().st_size
                    for char in text:
                        key(sock,{" ":"spc","-":"minus",".":"dot","/":"slash"}.get(char,char))
                        time.sleep(.035)
                    key(sock,"ret")
                    deadline=time.monotonic()+6
                    while expected not in log.read_bytes()[start:]:
                        if time.monotonic()>deadline:
                            raise AssertionError((text,log.read_bytes()[-500:]))
                        time.sleep(.05)
                    time.sleep(.2)

                click(25,90)
                run("echo "+"z"*68,b"z"*68)
                for ch in ("e","c","h","o","spc","h","e","l","o","left","l","ret"):
                    key(sock,ch)
                    time.sleep(.05)
                wait_for(log,"hello",time.monotonic()+5)
                run("regs",b"next_pc=")
                last=snap("regs")
                key(sock,"pgup")
                time.sleep(.3)
                assert crop(last,115,94,330,220)!=crop(snap("page"),115,94,330,220)
                run("decode 0x002081b3",b"rd=x3")
                run("archlab alu 5 3",b"sub=0x00000002")
                snap("alu")
                run("archlab compiler",b"C lab_recursion")
                run("memmap",b"Physical memory")
                run("csr",b"mcycleh")
                run("diskinfo",b"Unformatted")
                # Only the disposable image created by this test is attached.
                proc.stdin.write(b"format yes\n")
                proc.stdin.flush()
                wait_for(log,"formatted and mounted",time.monotonic()+5)
                run("mkdir demo",b"Directory created")
                run("cd demo",b"/demo>")
                run("write note hello",b"OK /demo/note")
                run("cat note",b"hello")
                snap("terminal")
                print("GUI native shell, archive app, scrollback and disk commands passed")
                click(25,183)
                archive=snap("archive")
                click(220,222)  # fbdump
                info=snap("info")
                assert crop(info,178,334,390,25)!=crop(archive,178,334,390,25)
                click(570,419)
                assert crop(snap("second"),175,180,389,138)!=crop(info,175,180,389,138)
                click(520,419)
                click(215,257)  # hello-c
                snap("program")
                click(285,418)
                wait_for(log,"Hello, RISCV-OS",time.monotonic()+6)
                time.sleep(.25)
                snap("hello")
                click(25,183)
                click(225,188)
                click(285,418)
                opened=snap("pipeline")
                click(140,345)
                stepped=snap("step")
                assert crop(opened,104,147,410,50)!=crop(stepped,104,147,410,50)
                click(230,345)
                snap("complete")
                click(207,99)
                cache=snap("cache")
                click(255,334)
                assert crop(cache,104,147,410,158)!=crop(snap("repeat"),104,147,410,158)
                click(267,99)
                snap("code")
                print("Archive pagination, launch and graphical pipeline/cache updates passed")
                click(523,65)  # close Lab
                click(594,123) # close Files
                click(25,322)
                click(205,273)
                click(205,305)
                start=snap("clock")
                time.sleep(1.65)
                end=snap("running")
                for x,y in [(184,176),(399,176),(174,235),(362,235)]:
                    assert crop(start,x,y,75,10)!=crop(end,x,y,75,10),(x,y)
                click(205,273)
                click(205,305)
                paused=snap("paused")
                time.sleep(1.35)
                assert crop(paused,174,235,300,10)==crop(snap("still"),174,235,300,10)
                assert b"Kernel panic" not in log.read_bytes()
                print("Clock, uptime, stopwatch, countdown and pause passed")
                for attempt in range(3):
                    start=log.stat().st_size
                    if attempt<2:
                        click(620,16)
                        click(520,76)
                    else:
                        run("reboot",b"SMKOS ready")
                    deadline=time.monotonic()+8
                    while b"SMKOS ready" not in log.read_bytes()[start:]:
                        if proc.poll() is not None or time.monotonic()>deadline:
                            raise AssertionError(("reboot",attempt,log.read_bytes()[start:],proc.poll()))
                        time.sleep(.1)
                    time.sleep(.6)
                    frame=snap(f"reboot-{attempt}")
                    assert frame[:3]==bytes((37,99,235)), "missing desktop after reset"
                    assert b"Kernel panic" not in log.read_bytes()
                    click(25,90)
                    run("cat /demo/note",b"hello")
                    run("archlab alu 5 3",b"sub=0x00000002")
                    print("Desktop reboot, input, persistent file and archive passed",attempt+1)
                proc.stdin.write(b"shutdown\n")
                proc.stdin.flush()
                assert proc.wait(timeout=5)==0
        except Exception:
            print(log.read_bytes()[-500:])
            raise
        finally:
            if proc.poll() is None:
                proc.terminate()
                proc.wait(timeout=5)
            serial_output.close()


if __name__=="__main__":
    main()
