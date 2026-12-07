from pathlib import Path
import json,re,struct,zlib,hashlib
p=Path(r'D:/0 Sirro/Reports/GP-040-A/CP32-AP-INPUT-R02')
v=json.loads((p/'runtime-result.json').read_text())
print({k:v.get(k) for k in ('status','reason','roles','slotReleased','protectedSavesUnchanged','inputsUnchanged')})
w=v['verdict']
print({k:w.get(k) for k in ('ingress','motorStart','motorAttached','release','physicalHoldOK','visualFailures','apReleaseIntent')})
rows=w['apSteps']
print('AP step count',len(rows),'resim',sum('resim=1' in x for x in rows),'auth',sum('authority_seed=1' in x for x in rows),'forward',sum('resim=0' in x for x in rows),'terminal',[x for x in rows if 'active=0' in x])
# Decode actual native PNG format to confirm pixel payload not black.
# This is a quantitative image validity check, not visual judgement.
captures={}
for role in ('host','client'):
 f=p/(role+'-hang.png');b=f.read_bytes();assert b[:8]==b'\x89PNG\r\n\x1a\n'
 pos=8;data=[];types=[]
 while pos+12<=len(b):
  n=int.from_bytes(b[pos:pos+4],'big');typ=b[pos+4:pos+8];chunk=b[pos+8:pos+8+n];crc=b[pos+8+n:pos+12+n];assert zlib.crc32(typ+chunk)&0xffffffff==int.from_bytes(crc,'big')
  types.append(typ)
  if typ==b'IHDR':width,height=struct.unpack('>II',chunk[:8]);assert chunk[8:]==bytes([8,2,0,0,0])
  if typ==b'IDAT':data.append(chunk)
  pos+=n+12
  if typ==b'IEND':break
 assert pos==len(b) and (width,height)==(880,540)
 raw=zlib.decompress(b''.join(data));stride=width*3+1
 assert len(raw)==stride*height and all(raw[y*stride]==0 for y in range(height))
 rgb=b''.join(raw[y*stride+1:(y+1)*stride] for y in range(height))
 count=sum(any(rgb[i:i+3]) for i in range(0,len(rgb),3))
 captures[role]={'sha256':hashlib.sha256(b).hexdigest(),'width':width,'height':height,'nonblack':count,'total':width*height,'rgbSHA256':hashlib.sha256(rgb).hexdigest(),'min':min(rgb),'max':max(rgb)}
 print(role,captures[role])
(p/'pixel-integrity.json').write_text(json.dumps(captures,indent=2))
assert all(x['nonblack']>x['total']*.5 and x['max']>20 for x in captures.values())
summary={k:v[k] for k in ('status','reason','roles','slotReleased','protectedSavesUnchanged','inputsUnchanged','scaledSide','commit','build')}
summary['ap']={'steps':len(rows),'resim':sum('resim=1' in x for x in rows),'forward':sum('resim=0' in x for x in rows),'terminal':[x for x in rows if 'active=0' in x],'intent':w['apReleaseIntent']}
summary['catch']={k:w.get(k) for k in ('ingress','motorStart','motorAttached','release','physicalHoldOK','visualFailures','hangCaptures')}
summary['pixels']=captures
(p/'summary.json').write_text(json.dumps(summary,indent=2))
