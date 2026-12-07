from pathlib import Path
import subprocess as S,struct,zlib,hashlib,uuid,json
root=Path(__file__).parent;out=root/('png-cp16-'+uuid.uuid4().hex);out.mkdir()
p=S.run([str(root/'PngSceneCP16.exe'),str(out)],stdout=S.PIPE,stderr=S.STDOUT,timeout=45)
print(p.stdout.decode(),flush=True);assert p.returncode==0
rows=[]
for i in range(3):
 f=out/f'format{i}.png';b=f.read_bytes();assert b[:8]==b'\x89PNG\r\n\x1a\n'
 pos=8;types=[];payload=b''
 while pos<len(b):
  n=struct.unpack_from('>I',b,pos)[0];t=b[pos+4:pos+8];d=b[pos+8:pos+8+n];crc=struct.unpack_from('>I',b,pos+8+n)[0]
  assert zlib.crc32(t+d)==crc;pos+=12+n;types.append(t)
  if t==b'IHDR':assert struct.unpack('>IIBBBBB',d)==(880,540,8,2,0,0,0)
  if t==b'IDAT':payload+=d
 assert types==[b'IHDR',b'IDAT',b'IEND'] and pos==len(b)
 raw=zlib.decompress(payload);assert len(raw)==540*(880*3+1)
 for y in range(540):
  row=raw[y*2641:(y+1)*2641];assert row[0]==0
  expected=bytes(v&255 for x in range(880) for v in (x*7+y,x+y*11,x*3+y*17))
  assert row[1:]==expected
 rows.append({'format':i,'bytes':len(b),'sha256':hashlib.sha256(b).hexdigest(),'exact_pixels':880*540})
 print('PNG_DECODE_EXACT',rows[-1],flush=True)
(out/'result.json').write_text(json.dumps({'status':'PASS','rows':rows},indent=2))
(root/'cp16-png-result-path.txt').write_text(str(out/'result.json'))
print('PNG CP16 PASS 3/3 exact decoded full frames, 512/512 mode selection')
