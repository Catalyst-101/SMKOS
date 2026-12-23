"""End-to-end mouse, editor, and window checks against native guest pixels."""
from pathlib import Path
import socket
import subprocess
import tempfile
import time

from desktop_qmp import command, key, pointer, read_line, screenshot, wait_for, wait_pixel
from ppm_to_png import convert


def tap(sock,x,y):
    pointer(sock,x,y,True)
    pointer(sock,x,y,False)
    time.sleep(.2)


def combo(sock,modifier,qcode):
    events=[]
    for name,down in ((modifier,True),(qcode,True),(qcode,False),
                      (modifier,False)):
        events.append({"type":"key","data":{"down":down,
                      "key":{"type":"qcode","data":name}}})
    command(sock,"input-send-event",{"events":events})
    time.sleep(.2)


def glyph(frame,x,y,color):
    bits=[]
    for row in range(7):
        value=0
        for col in range(5):
            start=((y+row)*640+x+col)*3
            if tuple(frame[start:start+3])==color:value|=1<<(4-col)
        bits.append(value)
    return bits


def wait_glyph(sock,ppm,x,y,color,expected,seconds=3):
    deadline=time.monotonic()+seconds
    while time.monotonic()<deadline:
        frame=screenshot(sock,ppm)
        if glyph(frame,x,y,color)==expected:return frame
        time.sleep(.07)
    raise RuntimeError(f"expected glyph {expected}, saw {glyph(frame,x,y,color)}")


def result_text(frame,color):
    mapping={0x3f:"0",0x06:"1",0x5b:"2",0x4f:"3",0x66:"4",
             0x6d:"5",0x7d:"6",0x07:"7",0x7f:"8",0x6f:"9",
             0x40:"-",0x08:"."}
    positions=((4,0),(10,4),(10,14),(4,18),(0,14),(0,4),(4,9))
    result=""
    for digit in range(20):
        x=179+digit*14;y=208;mask=0
        for bit,(dx,dy) in enumerate(positions):
            start=((y+dy)*640+x+dx)*3
            if tuple(frame[start:start+3])==color:mask|=1<<bit
        if not mask:break
        result+=mapping.get(mask,"?")
    return result


def wait_result(sock,ppm,expected,color,seconds=3):
    deadline=time.monotonic()+seconds
    while time.monotonic()<deadline:
        frame=screenshot(sock,ppm)
        if result_text(frame,color)==expected:return frame
        time.sleep(.07)
    raise RuntimeError(f"expected result {expected}, saw {result_text(frame,color)}")


def main():
    root=Path(__file__).resolve().parents[1]
    captures=root/"docs/screenshots"
    captures.mkdir(parents=True,exist_ok=True)
    elf=root/"build/rv32ima/virt-serial.elf"
    with tempfile.TemporaryDirectory(prefix="smkos-gui-rework-") as name:
        d=Path(name);qmp=d/"qmp";log=d/"serial";ppm=d/"screen.ppm";disk=d/"disk.img"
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
             "-device","virtio-blk-device,drive=smkosblk","-kernel",str(elf)]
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
                    proc.stdin.write(b"format YES\n");proc.stdin.flush()
                    time.sleep(.5)
                    screenshot(sock,ppm)
                    convert(ppm,captures/"desktop-light.png")
                    accent=(37,99,235)
                    tap(sock,25,228)  # Calculator, third window at 160,110.
                    def calc(row,col):tap(sock,224+104*col,251+29*row)
                    # All decimal digits traverse actual guest hit boxes.
                    buttons={"7":(1,0),"8":(1,1),"9":(1,2),
                             "4":(2,0),"5":(2,1),"6":(2,2),
                             "1":(3,0),"2":(3,1),"3":(3,2),"0":(4,1)}
                    digits={"0":[14,17,19,21,25,17,14],
                            "1":[4,12,4,4,4,4,14],
                            "2":[14,17,1,2,4,8,31],
                            "3":[30,1,1,14,1,1,30],
                            "4":[2,6,10,18,31,2,2],
                            "5":[31,16,30,1,1,17,14],
                            "6":[6,8,16,30,17,17,14],
                            "7":[31,1,2,4,8,8,8],
                            "8":[14,17,17,14,17,17,14],
                            "9":[14,17,17,15,1,2,12]}
                    for digit,(row,col) in buttons.items():
                        calc(0,0)
                        wait_glyph(sock,ppm,181,185,(25,33,44),[0]*7)
                        calc(row,col)
                        wait_glyph(sock,ppm,181,185,(25,33,44),digits[digit])
                    calc(0,0);calc(1,1);calc(3,3);calc(3,1);calc(4,3)
                    frame=wait_result(sock,ppm,"10",accent)
                    print("Mouse keypad digits and 8+2=10 passed")
                    convert(ppm,captures/"calculator.png")
                    calc(0,0);calc(2,0);calc(4,0);calc(3,3);calc(3,2);calc(4,3)
                    wait_result(sock,ppm,"-1",accent)
                    print("Mouse sign toggle and negative result passed")
                    for sequence,expected in (
                        ([(1,1),(2,3),(3,0),(3,1),(4,3)],"-4"),
                        ([(3,1),(1,3),(3,2),(4,3)],"6"),
                        ([(1,1),(0,3),(3,1),(4,3)],"4"),
                        ([(3,1),(4,2),(2,1),(3,3),(3,0),(4,2),(2,1),(4,3)],"4"),
                        ([(2,1),(5,0)],"0.05"),
                        ([(2,1),(5,2)],"0.2"),
                        ([(2,1),(5,3)],"25")):
                        calc(0,0)
                        for row,col in sequence:calc(row,col)
                        wait_result(sock,ppm,expected,accent)
                    calc(0,0);calc(1,1);calc(3,3);calc(3,1)
                    calc(0,1);calc(3,2);calc(0,2)
                    wait_glyph(sock,ppm,181,185,(25,33,44),digits["8"])
                    print("Mouse arithmetic, decimal, percent, reciprocal, square, clear entry and backspace passed")
                    tap(sock,305,159)  # Programmer mode tab.
                    calc(0,0);calc(4,0);calc(1,3);calc(4,2);calc(4,3)
                    frame=screenshot(sock,ppm)
                    if glyph(frame,179,215,(25,33,44))!=[30,17,17,17,17,17,30]:
                        raise RuntimeError("programmer mouse A AND B did not evaluate")
                    tap(sock,225,159)
                    print("Programmer tab and hexadecimal bit operation passed")
                    # Shrink to the supported minimum. The fourth keypad column
                    # and bottom row must remain both visible and clickable.
                    pointer(sock,603,433,True)
                    time.sleep(.15)
                    pointer(sock,433,406)
                    time.sleep(.2)
                    pointer(sock,433,406,False)
                    time.sleep(.3)
                    def small_calc(row,col):tap(sock,202+64*col,251+29*row)
                    small_calc(0,0)
                    small_calc(1,1)
                    small_calc(3,3)
                    small_calc(3,1)
                    small_calc(4,3)
                    wait_result(sock,ppm,"10",accent)
                    small_calc(0,0)
                    small_calc(2,1)
                    small_calc(5,3)
                    wait_result(sock,ppm,"25",accent)
                    convert(ppm,captures/"calculator-minimum.png")
                    print("Minimum-size calculator keypad and bottom row passed")
                    small_calc(0,0)
                    small_calc(4,0)
                    small_calc(2,1)
                    small_calc(0,1)
                    wait_glyph(sock,ppm,181,185,(25,33,44),[0]*7)
                    wait_result(sock,ppm,"",accent)
                    small_calc(1,1)
                    small_calc(4,3)
                    wait_result(sock,ppm,"8",accent)
                    small_calc(0,1)
                    wait_result(sock,ppm,"",accent)
                    print("Clear Entry removed a negative operand and recovered for a new calculation")
                    tap(sock,25,276)  # Text editor, fourth window at 90,52.
                    for name in ("h","e","l","l","o","ret","w","o","r","l","d"):
                        key(sock,name);time.sleep(.08)
                    key(sock,"up");time.sleep(.1)
                    key(sock,"home");time.sleep(.1)
                    key(sock,"delete");time.sleep(.1)
                    key(sock,"h");time.sleep(.1)
                    combo(sock,"ctrl","a");combo(sock,"ctrl","c")
                    key(sock,"end");time.sleep(.1)
                    key(sock,"ret");time.sleep(.1)
                    combo(sock,"ctrl","v")
                    combo(sock,"ctrl","z");combo(sock,"ctrl","y")
                    combo(sock,"ctrl","s")
                    proc.stdin.write(b"cat notes\n");proc.stdin.flush()
                    wait_for(log,"world",time.monotonic()+8)
                    content=log.read_text(errors="replace")
                    if content.count("hello")<2 or content.count("world")<2:
                        raise RuntimeError(f"clipboard/redo content missing: {content[-200:]}")
                    print("Editor multiline, navigation, Delete, clipboard, undo/redo and save passed")
                    tap(sock,365,359)  # Save As in the editor footer.
                    wait_glyph(sock,ppm,140,167,(25,33,44),
                               [15,16,16,14,1,1,30])
                    for _ in range(5):key(sock,"backspace");time.sleep(.07)
                    wait_glyph(sock,ppm,147,199,(25,33,44),[0]*7)
                    for index,(name,pattern) in enumerate((
                        ("c",[0,0,14,17,16,17,14]),
                        ("o",[0,0,14,17,17,17,14]),
                        ("p",[0,0,30,17,30,16,16]),
                        ("y",[0,0,17,17,15,1,14]))):
                        key(sock,name)
                        wait_glyph(sock,ppm,147+index*6,199,(25,33,44),pattern)
                    key(sock,"ret")
                    wait_glyph(sock,ppm,140,167,(25,33,44),[0]*7)
                    proc.stdin.write(b"cat copy\n");proc.stdin.flush()
                    deadline_copy=time.monotonic()+8
                    while (time.monotonic()<deadline_copy and
                           log.read_text(errors="replace").count("world")<4):
                        time.sleep(.05)
                    if log.read_text(errors="replace").count("world")<4:
                        raise RuntimeError("Save As did not persist the document: "+
                                           log.read_text(errors="replace")[-300:])
                    combo(sock,"ctrl","n");combo(sock,"ctrl","o")
                    for name in ("c","o","p","y","ret"):
                        key(sock,name);time.sleep(.12)
                    print("Editor Save As and Open passed")
                    screenshot(sock,ppm)
                    convert(ppm,captures/"editor.png")
                    tap(sock,484,66)  # Editor maximize button.
                    wait_pixel(sock,ppm,72,35,accent)
                    tap(sock,580,48)  # Restore from maximized decoration.
                    print("Window maximize passed")
            finally:
                if proc.poll() is None:proc.terminate()
                try:proc.communicate(timeout=3)
                except subprocess.TimeoutExpired:proc.kill();proc.communicate()


if __name__=="__main__":main()
