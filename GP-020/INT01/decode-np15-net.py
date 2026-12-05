import pathlib,struct,collections,hashlib
import sys,json
p=pathlib.Path(sys.argv[1]);raw=p.read_bytes()
assert raw[:4]==b'2CRT'
pos=6+struct.unpack_from('<H',raw,4)[0]
assert raw[pos:pos+2]==b'\x04\x07';pos+=2
def decode(s,size):
 out=bytearray();i=0
 while i<len(s):
  token=s[i];i+=1;l=token>>4
  if l==15:
   while True:
    x=s[i];i+=1;l+=x
    if x!=255:break
  out.extend(s[i:i+l]);i+=l
  if i==len(s):break
  off=int.from_bytes(s[i:i+2],'little');i+=2
  assert 0<off<=len(out)
  n=(token&15)+4
  if token&15==15:
   while True:
    x=s[i];i+=1;n+=x
    if x!=255:break
  q=out[-off:];out.extend((q*((n+off-1)//off))[:n])
 assert i==len(s) and len(out)==size
 return out
streams=collections.defaultdict(bytearray);packets=0
while pos<len(raw):
 n,tid=struct.unpack_from('<HH',raw,pos);assert n>=4 and pos+n<=len(raw)
 assert not tid&0x4000,'packet verification/partial unsupported'
 if tid&0x3fff!=0x3fff:
  data=raw[pos+4:pos+n]
  if tid&0x8000:
   size=struct.unpack_from('<H',data)[0];data=decode(data[2:],size)
  streams[tid&0x3fff].extend(data)
 pos+=n;packets+=1
print('PACKETS',packets,'THREADS',len(streams),'BYTES',sum(map(len,streams.values())))
types={}
s=streams[0];i=0
while i<len(s):
 u,n=struct.unpack_from('<HH',s,i);assert u==0 and i+4+n<=len(s)
 b=s[i+4:i+4+n];i+=4+n
 uid,count,flags,ll,el=struct.unpack_from('<HBBBB',b)
 q=6+count*8;logger=b[q:q+ll].decode();q+=ll;event=b[q:q+el].decode();q+=el;fs=[]
 for j in range(count):
  family,_,off,sz,typ,nm=struct.unpack_from('<BBHHBB',b,6+j*8)
  if family==0:name=b[q:q+nm].decode();q+=nm
  elif family==1:name=b[q:q+nm].decode();q+=nm;sz=1<<(typ&3)
  elif family==2:name='DefinitionId';sz=1<<(nm&3)
  else:raise ValueError(family)
  fs.append((name,off,sz,typ))
 assert q<=len(b),(logger,event,q,len(b))
 if q!=len(b):assert len(b)-q<=3,(logger,event,q,len(b),b[q:].hex())
 types[uid]=(logger,event,flags,sum(x[2] for x in fs),fs)
print('TYPES',len(types),[(u,v) for u,v in types.items() if v[0]=='NetworkPrediction' or 'Bookmark' in v[1]])
# Protocol7: important records use uint16 uid, uint16 size.
# Auxiliary data uses 4-byte header, size>>13, field index bits8..12.
def aux(buf,offset,end,important=False):
 chunks=collections.defaultdict(bytearray)
 while offset<end and buf[offset]==(1 if important else 2):
  pack=struct.unpack_from('<I',buf,offset)[0];n=pack>>13;k=(pack>>8)&31
  assert offset+4+n<=end
  chunks[k].extend(buf[offset+4:offset+4+n]);offset+=4+n
 if offset<end and buf[offset]==(3 if important else 6):offset+=1
 return offset,chunks
names={};s=streams[1];i=0
while i<len(s):
 u,n=struct.unpack_from('<HH',s,i);j=i+4;i=j+n
 assert i<=len(s)
 t=types.get(u)
 if not t:continue
 if t[:2]==('NetTrace','NameEvent'):
  ident=struct.unpack_from('<I',s,j)[0]
  z,a=aux(s,j+4,i,True)
  if z!=i: print('NAME_AUX_LAYOUT',ident,s[j+4:i].hex()[:100]);continue
  name=bytes(a[1]).decode('utf-8',errors='replace').rstrip('\\0')
  names[ident]=name
print('NAMES',len(names),[(i,n) for i,n in names.items() if 'ReplicationProxy' in n or 'ClientJ3Part' in n or 'Character_C_' in n])
packets=[];nps=[];objects={};npframe=None;tick=None
for tid,s in streams.items():
 if tid in (0,1,0x3ffe):continue
 i=0;scope=None;contents=collections.defaultdict(list);receives=[]
 while i<len(s):
  j=i;uid=s[i];i+=1
  if uid&1:uid|=s[i]<<8;i+=1
  uid>>=1
  if uid<16:
   if uid==1:
    n=struct.unpack_from('<I',s,j)[0]>>13;i=j+4+n
   elif uid in (6,7):i+=8
   elif uid in (8,9):i+=7
   continue
  v=types.get(uid)
  if v is None:
   print('UNDECLARED',tid,j,uid);break
  logger,event,flags,size,fs=v
  if not flags&4:i+=3
  b=s[i:i+size];i+=size
  if i>len(s):print('TRUNCATED',tid,j,uid);break
  vals={n:int.from_bytes(b[o:o+sz],'little',signed=False) for n,o,sz,_ in fs if sz in (1,2,4,8)}
  if logger=='NetworkPrediction':
   if event in ('SimulationScope','SimScope'):scope=vals['TraceID']
   if event=='WorldFrameStart':npframe=vals['EngineFrameNumber']
   if event=='Tick':tick=vals['OutputFrame']
   if event=='NetRecv':
    receives.append([scope,vals['Frame']])
   if event in ('SimulationCreated','SimulationConfig','SystemFault','NetRecv','SimTick'):
    nps.append([tid,npframe,tick,scope,event,vals])
  elif logger=='NetTrace':
   if event=='ObjectCreatedEvent':
    objects[vals['ObjectId']]=vals
   if event=='PacketContentEvent':
    z,a=aux(s,i,len(s));i=z
    key=(vals['GameInstanceId'],vals['ConnectionId'],vals['PacketType'])
    contents[key].append(bytes(a[3]).hex())
   if event=='PacketEvent':
    key=(vals['GameInstanceId'],vals['ConnectionId'],vals['PacketType'])
    packets.append({'thread':tid,'engineFrame':npframe,'tick':tick,'header':vals,'payload':contents.pop(key,[]),'recv':receives[:] if vals['PacketType']==1 else []})
    if vals['PacketType']==1:receives.clear()
print('PACKETS_PARSED',len(packets),'WITH_CONTENT',sum(bool(x['payload']) for x in packets),'NAMES',len(names),'OBJECTS',len(objects))
pathlib.Path(sys.argv[2]).write_text(json.dumps({'hash':hashlib.sha256(raw).hexdigest(),'names':names,'objects':objects,'packets':packets,'np':nps}))
