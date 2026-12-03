"""Convert QEMU P6 screenshots to lossless PNG using Python's standard library."""
import struct
import sys
import zlib
from pathlib import Path


def convert(source, target):
    raw=Path(source).read_bytes()
    header,pixels=raw.split(b"\n255\n",1)
    if header.splitlines()[0]!=b"P6":raise ValueError("expected P6 PPM")
    width,height=map(int,header.splitlines()[1].split())
    if len(pixels)!=width*height*3:raise ValueError("invalid pixel count")
    rows=b"".join(b"\0"+pixels[y*width*3:(y+1)*width*3]
                  for y in range(height))
    def chunk(name,data):
        return (struct.pack(">I",len(data))+name+data+
                struct.pack(">I",zlib.crc32(name+data)&0xffffffff))
    png=(b"\x89PNG\r\n\x1a\n"+
         chunk(b"IHDR",struct.pack(">IIBBBBB",width,height,8,2,0,0,0))+
         chunk(b"IDAT",zlib.compress(rows,9))+chunk(b"IEND",b""))
    Path(target).write_bytes(png)


if __name__=="__main__":convert(sys.argv[1],sys.argv[2])
