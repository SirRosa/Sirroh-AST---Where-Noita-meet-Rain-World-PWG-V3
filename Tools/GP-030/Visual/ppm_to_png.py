from pathlib import Path
import struct,zlib,sys
def chunk(tag,data):return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data)&0xffffffff)
for f in Path(sys.argv[1]).glob('*.ppm'):
    magic,dim,maxval,raw=f.read_bytes().split(b'\n',3)
    w,h=map(int,dim.split());assert magic==b'P6' and maxval==b'255' and len(raw)==w*h*3
    rows=b''.join(b'\0'+raw[y*w*3:(y+1)*w*3] for y in range(h))
    f.with_suffix('.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(rows))+chunk(b'IEND',b''))
    print(f.with_suffix('.png'))
