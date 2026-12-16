from pathlib import Path
import re, struct, sys, zlib
root=Path(__file__).parent
def chunk(kind,buf):
    return struct.pack('!I',len(buf))+kind+buf+struct.pack('!I',zlib.crc32(kind+buf))
for seed in sys.argv[1:]:
    p=root/f'GP060-ksztalt-{seed}.ppm'
    if not p.exists(): continue
    ppm=p.read_bytes()
    m=re.match(rb'P6\s+(\d+)\s+(\d+)\s+255\s',ppm)
    w,h=map(int,m.groups());stride=3*w
    raw=ppm[m.end():]; assert len(raw)==h*stride
    h *= 2; w *= 2
    rows=[]
    for i in range(0,len(raw),stride):
        src=raw[i:i+stride]
        row=b'\0'+b''.join(src[x:x+3]*2 for x in range(0,len(src),3))
        rows.extend((row,row))
    p.with_suffix('.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('!2I5B',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(rows)))+chunk(b'IEND',b''))
