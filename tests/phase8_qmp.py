"""QEMU integration test for the native guest desktop and input routing."""
import json
from pathlib import Path
import socket
import subprocess
import tempfile
import time


def read_line(sock):
    data=b""
    while not data.endswith(b"\n"):
        part=sock.recv(1)
        if not part: raise RuntimeError("QMP closed")
        data+=part
    return json.loads(data)


def command(sock,name,args=None):
    obj={"execute":name}
    if args is not None:obj["arguments"]=args
    sock.sendall(json.dumps(obj).encode()+b"\n")
    while True:
        result=read_line(sock)
        if "event" in result:continue
        if "error" in result:raise RuntimeError(f"{name}: {result['error']}")
        return result


def screenshot(sock,path):
    command(sock,"screendump",{"filename":str(path)})
    raw=path.read_bytes()
    if not raw.startswith(b"P6\n"):raise RuntimeError("missing PPM screenshot")
    header,pixels=raw.split(b"\n255\n",1)
    width,height=map(int,header.splitlines()[1].split())
    if (width,height)!=(640,480):raise RuntimeError("wrong desktop dimensions")
    return pixels


def pixel(pixels,x,y):
    start=(y*640+x)*3
    return tuple(pixels[start:start+3])


def wait_pixel(sock,path,x,y,expected,seconds=3):
    deadline=time.monotonic()+seconds
    while time.monotonic()<deadline:
        frame=screenshot(sock,path)
        if pixel(frame,x,y)==expected:return frame
        time.sleep(.05)
    raise RuntimeError(f"pixel {x},{y} never became {expected}: {pixel(frame,x,y)}")


def pointer(sock,x,y,pressed=None):
    events=[{"type":"abs","data":{"axis":"x","value":x*32767//639}},
            {"type":"abs","data":{"axis":"y","value":y*32767//479}}]
    if pressed is not None:
        events.append({"type":"btn","data":{"button":"left","down":pressed}})
    command(sock,"input-send-event",{"events":events})


def key(sock,qcode):
    events=[]
    for down in (True,False):
        events.append({"type":"key","data":{"down":down,
            "key":{"type":"qcode","data":qcode}}})
    command(sock,"input-send-event",{"events":events})


def wait_for(log,needle,deadline):
    while time.monotonic()<deadline:
        if log.exists() and needle in log.read_text(errors="replace"):return
        time.sleep(.05)
    raise RuntimeError(f"missing serial output {needle}: {log.read_text(errors='replace')[-800:] if log.exists() else ''}")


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
                first=screenshot(sock,ppm)
                if pixel(first,0,0)!=(196,248,42):
                    raise RuntimeError(f"desktop accent missing: {pixel(first,0,0)}")
                if pixel(first,100,40)!=(16,21,18):
                    raise RuntimeError(f"desktop background missing: {pixel(first,100,40)}")
                print("Desktop booted: 640x480 guest pixels, panel, background")
                proc.stdin.write(b"format YES\n")
                proc.stdin.flush()
                time.sleep(.2)
                pointer(sock,200,94,True);time.sleep(.1)
                pointer(sock,260,134);time.sleep(.1)
                pointer(sock,260,134,False);time.sleep(.3)
                moved=screenshot(sock,ppm)
                if pixel(first,160,90)==pixel(moved,160,90):
                    raise RuntimeError("monitor title did not move")
                print("Mouse drag changed the window compositor output")
                pointer(sock,25,180,True);pointer(sock,25,180,False)
                time.sleep(.3)
                launched=screenshot(sock,ppm)
                if pixel(launched,160,110)!=(196,248,42):
                    raise RuntimeError(f"new File Manager border missing: {pixel(launched,160,110)}")
                print("File Manager launched with other windows visible")
                pointer(sock,285,158,True);pointer(sock,285,158,False)
                pointer(sock,200,419,True);pointer(sock,200,419,False)
                time.sleep(.2)
                proc.stdin.write(b"ls\n");proc.stdin.flush()
                wait_for(log,"new1",time.monotonic()+8)
                print("File Manager created a persistent guest disk file")
                pointer(sock,110,63,True);pointer(sock,110,63,False)
                for letter in ("e","c","h","o","spc","p","h","a","s","e","8","ret"):
                    key(sock,letter)
                    time.sleep(.05)
                wait_for(log,"phase8",time.monotonic()+8)
                terminal=screenshot(sock,ppm)
                if terminal==launched:
                    raise RuntimeError("terminal command did not redraw")
                print("Graphical terminal ran the native shell echo command")
                previous=log.read_text(errors="replace").count("phase8")
                key(sock,"up");key(sock,"ret")
                deadline=time.monotonic()+4
                while time.monotonic()<deadline and log.read_text(errors="replace").count("phase8")<=previous:
                    time.sleep(.05)
                if log.read_text(errors="replace").count("phase8")<=previous:
                    raise RuntimeError("graphical terminal command history did not repeat echo")
                for letter in ("h","e","l","p","ret"):
                    key(sock,letter);time.sleep(.05)
                time.sleep(.2)
                terminal_bottom=screenshot(sock,ppm)
                for _ in range(3):
                    command(sock,"input-send-event",{"events":[
                        {"type":"btn","data":{"button":"wheel-up","down":True}}]})
                time.sleep(.2)
                if screenshot(sock,ppm)==terminal_bottom:
                    raise RuntimeError("graphical terminal wheel scroll did not redraw")
                print("Graphical terminal history and scrollback passed")
                proc.stdin.write(b"spawn spawn-a.elf\nspawn spawn-b.elf\n")
                proc.stdin.flush()
                wait_for(log,"spawn-a: running",time.monotonic()+8)
                wait_for(log,"spawn-b: running",time.monotonic()+8)
                busy=screenshot(sock,ppm)
                if pixel(busy,0,0)!=(196,248,42):
                    raise RuntimeError("desktop lost its GPU while apps ran")
                print("Desktop stayed active alongside two scheduled ELF tasks")
                pointer(sock,25,228,True);pointer(sock,25,228,False)
                time.sleep(.15)
                for letter in ("2","minus","1","ret"):
                    key(sock,letter);time.sleep(.05)
                calc=wait_pixel(sock,ppm,109,157,(196,248,42))
                print("Calculator evaluated 2-1 on the guest")
                pointer(sock,25,370,True);pointer(sock,25,370,False)
                time.sleep(.15)
                pointer(sock,145,148,True);pointer(sock,145,148,False)
                time.sleep(.25)
                light=wait_pixel(sock,ppm,100,40,(232,238,229))
                print("Settings switched to the light palette")
                pointer(sock,360,218,True);pointer(sock,360,218,False)
                wait_pixel(sock,ppm,0,0,(96,165,250))
                print("Settings changed the desktop accent color")
                pointer(sock,25,276,True);pointer(sock,25,276,False)
                time.sleep(.15)
                for letter in ("h","e","l","l","o"):
                    key(sock,letter);time.sleep(.05)
                pointer(sock,270,417,True);pointer(sock,270,417,False)
                time.sleep(.2)
                proc.stdin.write(b"cat notes\n")
                proc.stdin.flush()
                wait_for(log,"hello",time.monotonic()+8)
                print("Text Editor saved a file through guest VirtIO storage")
                before_min=screenshot(sock,ppm)
                pointer(sock,570,123,True);pointer(sock,570,123,False)
                time.sleep(.15)
                minimized=screenshot(sock,ppm)
                if minimized==before_min:raise RuntimeError("minimize did not redraw")
                pointer(sock,25,276,True);pointer(sock,25,276,False)
                time.sleep(.15)
                restored=screenshot(sock,ppm)
                if restored==minimized:raise RuntimeError("restore did not redraw")
                pointer(sock,604,432,True);time.sleep(.08)
                pointer(sock,550,390);pointer(sock,550,390,False)
                time.sleep(.2)
                resized=screenshot(sock,ppm)
                if pixel(resized,600,430)==pixel(restored,600,430):
                    raise RuntimeError("resize did not move the window edge")
                pointer(sock,538,124,True);pointer(sock,538,124,False)
                time.sleep(.15)
                closed=screenshot(sock,ppm)
                if closed==resized:raise RuntimeError("close did not redraw")
                print("Window minimize, restore, resize, and close passed")
                pointer(sock,620,16,True);pointer(sock,620,16,False)
                time.sleep(.1)
                pointer(sock,520,106,True);pointer(sock,520,106,False)
                if proc.wait(timeout=4)!=0:raise RuntimeError("power menu shutdown failed")
                print("Power menu shut down QEMU cleanly")
        finally:
            if proc.poll() is None:proc.terminate()
            try:proc.communicate(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill();proc.communicate()
            serial_output.close()


if __name__=="__main__":main()
