from pathlib import Path
import hashlib,json,re,datetime,statistics,struct,zlib,sys
r=Path(__file__).parent;o=r/sys.argv[1]
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
a=json.loads((o/'runtime-result.json').read_text())
print("RESULT",a['status'],a['reason'],a['scaledSide'],a['commit'])
for k in ("domain","field2","asyncTX1","asyncTX2","showcaseTX1","showcaseTX2","catchLanding","postTX2Authority","chamberSettled","f5Start","f5TX1","f5TX2","f5Common"):
 if k in a["verdict"]:print("VERDICT",k,json.dumps(a["verdict"][k]))
for p in (o/"runtime-result.json",o/"host-UE.log",o/"client-UE.log",o/"host.utrace",o/"client.utrace",r/(o.name+"-transaction")/"transaction.json",r/(o.name+"-transaction")/"controller.stdout.log"):
 if p.exists():print("SHA",p.name,sha(p))
def tm(l):return datetime.datetime.strptime(l[1:24],"%Y.%m.%d-%H.%M.%S:%f")
for role in ('host','client'):
 lines=(o/(role+'-UE.log')).read_text(encoding='utf-8-sig',errors='replace').splitlines()
 np=[(i,l,tm(l)) for i,l in enumerate(lines) if l.startswith('[') and ('J3_NP_DESERIALIZED ' in l or 'J3H_NP_ARCHIVE ' in l)]
 for k in ("GP031_SCENE_SELECTED","GP031_VIEWPORT_STYLE","GP031_SHOWCASE_REUSE","GP031_SHOWCASE_DECOR","GP031_SHOWCASE_CAPTURE_REQUEST","GP031_SHOWCASE_CAPTURE_COMPLETE","GP031_SHOWCASE_PRESENTATION_FAILED","GP031_SHOWCASE_ASSET_MISSING","J1_DENY","GP020_DENY","Ensure condition failed:","Invalid interpolation frames","NP:131"):
  v=[l for l in lines if k in l];print('NATIVE',role,k,len(v),'\n'.join(v[-3:]))
 for i,l in enumerate(lines):
  if not any(k in l for k in ('GP031_SHOWCASE_CAPTURE_REQUEST ','GP031_SHOWCASE_CAPTURE_COMPLETE ','J2_VIEWPORT_OBSERVED ')):continue
  before=next(((j,x,t) for j,x,t in reversed(np) if j<i),None);after=next(((j,x,t) for j,x,t in np if j>i),None)
  gap=(after[2]-before[2]).total_seconds()*1000 if before and after else None
  print('NP_GAP',role,l,gap)
 # Compare adjacent marker gaps across the entire capture job interval, not
 # merely the two log endpoints, to catch a hitch during actual readback.
 requests={}
 for l in lines:
  if 'GP031_SHOWCASE_CAPTURE_REQUEST ' in l:
   f=dict(re.findall(r'(\w+)=([^\s]+)',l));requests[f['tx']]=tm(l)
  if 'GP031_SHOWCASE_CAPTURE_COMPLETE ' in l:
   f=dict(re.findall(r'(\w+)=([^\s]+)',l));start=requests.get(f['tx']);end=tm(l)
   if start:
    gaps=[(t2-t1).total_seconds()*1000 for (_,_,t1),(_,_,t2) in zip(np,np[1:]) if t1<=end and t2>=start]
    print('CAPTURE_INTERVAL',role,f['tx'],'markers',len(gaps),'max_gap_ms',max(gaps,default=None),'elapsed_ms',(end-start).total_seconds()*1000)
 for p in [o/(role+'-TX1.png'),o/(role+'-TX2.png')]:
  b=p.read_bytes();assert b[:8]==b'\x89PNG\r\n\x1a\n';pos=8;types=[];payload=[]
  while pos+12<=len(b):
   n=int.from_bytes(b[pos:pos+4],'big');typ=b[pos+4:pos+8];d=b[pos+8:pos+8+n];last=pos+12+n
   assert zlib.crc32(typ+d)&0xffffffff==int.from_bytes(b[last-4:last],'big');pos=last;types.append(typ)
   if typ==b'IHDR':assert struct.unpack('>IIBBBBB',d)==(880,540,8,2,0,0,0)
   if typ==b'IDAT':payload.append(d)
  assert pos==len(b) and types==[b'IHDR',b'IDAT',b'IEND']
  raw=zlib.decompress(b''.join(payload));stride=2641;assert len(raw)==540*stride and all(raw[y*stride]==0 for y in range(540))
  rgb=b''.join(raw[y*stride+1:(y+1)*stride] for y in range(540))
  print('DECODED_PNG',role,p.name,len(b),sha(p),hashlib.sha256(rgb).hexdigest(),sum(any(rgb[i:i+3]) for i in range(0,len(rgb),3)))
print('ANALYSIS_DONE')
