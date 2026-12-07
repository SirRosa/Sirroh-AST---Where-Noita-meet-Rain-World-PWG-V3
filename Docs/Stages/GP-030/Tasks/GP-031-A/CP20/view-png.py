from pathlib import Path
import zlib,struct,hashlib,sys
# Lossless display copy of exact archived RGB; no edits to the original.
p=Path(sys.argv[1]);b=p.read_bytes();assert b[:8]==b'\x89PNG\r\n\x1a\n';pos=8;chunks={}
while pos<len(b):
 n=struct.unpack_from('>I',b,pos)[0];t=b[pos+4:pos+8];d=b[pos+8:pos+8+n]
 assert zlib.crc32(t+d)==struct.unpack_from('>I',b,pos+8+n)[0]
 chunks.setdefault(t,[]).append(d);pos+=n+12
assert pos==len(b) and list(chunks)==[b'IHDR',b'IDAT',b'IEND']
raw=zlib.decompress(b''.join(chunks[b'IDAT']));assert struct.unpack('>IIBBBBB',chunks[b'IHDR'][0])==(880,540,8,2,0,0,0)
def chunk(t,d):return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
# Reversible PNG Sub filter to shrink transmission copy, same exact RGB.
stride=2641
assert len(raw)==540*stride and all(raw[y*stride]==0 for y in range(540))
filtered=bytearray()
for y in range(540):
 row=raw[y*stride+1:(y+1)*stride];filtered.append(1)
 filtered.extend(row[:3]);filtered.extend((v-row[i])&255 for i,v in enumerate(row[3:]))
comp=zlib.compress(filtered,9)
out=p.with_suffix('.preview.png');assert not out.exists()
out.write_bytes(b[:8]+chunk(b'IHDR',chunks[b'IHDR'][0])+chunk(b'IDAT',comp)+chunk(b'IEND',b''))
print('EXACT_PREVIEW',out,out.stat().st_size,hashlib.sha256(raw).hexdigest())
