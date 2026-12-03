# CP118 independent field-table reader: data only, no execution of decoded values.
import struct,json,hashlib,re,collections
from pathlib import Path
P=Path(r'D:\0 Sirro\Unreal Projects\AST_V1_18')
A=P/'Saved/ChatGPT/PWGv3/GP-020/20261202-TESTER02-CP105Prep'
N=str(P/'Saved/ChatGPT/PWGv3/GP-020/H03B/P')
X=A/'Retained/Intermediate/Build/Win64/x64/AST_V1_18Editor/Development/Makefile.bin'
def sha(b):return hashlib.sha256(b).hexdigest()
raw=X.read_bytes()
assert (len(raw),sha(raw))==(6291639,'cf3bff6151b1ba61719eba9ec6297dc1af59960fb20446133fb659fe94dd337d')
class Reader:
 def __init__(self):self.pos=0;self.table=[];self.ref=collections.Counter();self.spans=[]
 def val(self,f):
  n=struct.calcsize('<'+f);assert self.pos+n<=len(raw)
  z=struct.unpack_from('<'+f,raw,self.pos)[0];self.pos+=n;return z
 def string(self):
  n=self.val('i')
  if n==-1:return None
  assert 0<=n<=min(16777216,len(raw)-self.pos)
  x=raw[self.pos:self.pos+n].decode('utf-8','strict');self.pos+=n;return x
 def path(self):
  x=self.string();assert x is None or re.match(r'^[A-Za-z]:[\\/]|^\\\\',x);return x
 def typed(self,k):
  i=self.val('i')
  if i==-1:self.ref[k,'null']+=1;return None
  assert 0<=i<=len(self.table)
  if i==len(self.table):
   v=self.string() if k=='S' else self.path();assert v is not None
   self.table.append((k,v));self.ref[k,'new']+=1
  else:
   assert self.table[i][0]==k;self.ref[k,'existing']+=1
  return self.table[i][1]
 def list(self,f):
  n=self.val('i')
  if n==-1:return None
  assert 0<=n<=1000000 and n<=len(raw)-self.pos+1
  return [f() for _ in range(n)]
 def field(self,k):
  if k.startswith('['):return self.list(lambda:self.seq(k[1:-1].replace(',',' ')))
  if k in 'FRS':return self.typed(k)
  if k=='p':return self.path()
  if k=='s':return self.string()
  if k=='b':
   x=self.val('B');assert x in (0,1);return x
  if k=='J':json.loads(self.string());return 1
  return self.val(dict(I='i',U='I',Q='q',B='B',D='d')[k])
 def seq(self,g):
  a=[self.field(k) for k in g.split()]
  return a[0] if len(a)==1 else a
 def section(self,n,g):
  a=self.pos;v=g() if callable(g) else self.seq(g)
  self.spans.append([n,a,self.pos,len(v) if isinstance(v,list) else None]);return v
q=Reader();S=q.section;g=q.seq
def roots():g('[I,s] [I,R] [s,R] b')
def keep(xs):return [x for x in xs if x]
def vc():
 k,mode,compiler,ct,cv,tv=g('I B F I s s')
 f=g('F F F F F F F F F F F F F')
 ar,inc,si,defs,force,args=g('[F] [R] [R] [s] [F] [s]')
 g('b b b b b b s b b D U')
 ap,ao,dd=g('[F] [F] [F]');roots()
 pre=keep([f[9],f[0],f[11]]+ar+force+ap)
 prod=keep([f[i] for i in (1,2,3,4,5,6,8,10)]+ao)
 return k,Path(f[0]).name if f[0] else 'Compiling',pre,prod,f[0],f[9]
def action():
 start=q.pos;typ=g('S')
 if typ=='VCCompileActionSerializer':k,label,pre,prod,src,rsp=vc()
 elif typ=='VcSpecificFileActionSerializer':g('R R b b');k,_,_,_,_,_=vc();label='specific-file template';pre=[];prod=[];src=rsp=None
 elif typ=='DefaultActionSerializer':
  k,_,wd,cmd,_,_,_,_,label=g('B B p p s [s] s s s')
  g('b b b b b b b b b b b');pre,prod,_=g('[F] [F] [F]');roots();g('F b b D U');src=rsp=None
 else:raise ValueError(('unknown serializer',typ,start,q.pos))
 return dict(start=start,end=q.pos,type=typ,kind=k,label=label,pre=keep(pre),prod=keep(prod),src=src,rsp=rsp)
assert S('version','I')==37 and S('vproject','b')==0
ticks=S('created','Q')
for n,spec in [('diagnostics','[s]'),('externalMetadata','s'),('executable','p'),('receipt','p'),('intermediate','p'),('intermediateNoArch','p'),('targetType','I'),('test','b')]:S(n,spec)
S('config',lambda:q.list(lambda:g('I p s s s [s]')));S('deploy','b')
for n in ('ubtPlugins','enabledUbt','enabledUht'):S(n,'[p]')
S('additionalArgs','[s]');S('uhtArgs','[s]');S('prebuildScripts','[p]');S('prebuildTargets',lambda:q.list(lambda:g('s s s [s] p [s] s')))
S('logEvents','[J]');acts=S('actions',lambda:q.list(action))
S('environment','[s,s]');out=S('output','[F]');mods=S('moduleOutput',lambda:q.list(lambda:g('s [F]')))
S('hotReload','[s]');S('sourceDirs','[R]');S('directorySource',lambda:q.list(lambda:g('R [F,I]')))
for n in ('headers','working','candidates'):S(n,'[F]')
S('uhtModules',lambda:q.list(lambda:g('s p [R] [p] [s] s s [F] [F] [F] [F] s R I b [s] s I b s s s [s] [s] b b b b')))
S('uhtModuleHeaders',lambda:q.list(lambda:g('R [F] b')));S('uhtSettings','s b b')
for n in ('plugins','external','internal'):S(n,'[F]')
S('sdk','[s,s]');S('ubaDisallowed','[R]');S('ubaCross','[R,R]');S('ubaHashes','[R,s]');S('memory','D')
assert q.pos==len(raw)
def uniq(xs):return sorted({x.lower():x for x in xs if x}.values(),key=str.lower)
def u(s):return len(s.encode('utf-16-le'))//2
def rem(p):
 old=str(P);return N+p[len(old):] if p.lower().startswith(old.lower()+'\\') else N if p.lower()==old.lower() else p
def fail(p):return u(p)>=260 and not ('intermediate' in p.lower().split('\\')[1:] and 'h' in p.lower().split('\\')[1:])
guard=uniq(p for a in acts for p in a['pre']+a['prod'])
assert not any(fail(p) for p in guard)
rows=[[i,a['type'],a['kind'],a['start'],a['end']] for i,a in enumerate(acts)]
for i in range(0,len(rows),30):print('ACT '+json.dumps(rows[i:i+30]))
def checked(rel,expected):
 b=(A/rel).read_bytes();assert sha(b)==expected,rel;return b
log=checked('build.log','bfd1f5ec46daa8f4f91d471237a279cec17af7f95f89bd095750d223781d839d')
rec=json.loads(checked('receipt.json','3e0de07c74ee7a1f2fb6e8b207d712586813254dd7a34393c8a3acbe9883da74'))
argv=json.loads(checked('build-args.json','bfb590bd264d7ddda5171995fb16fb48592cd06f6ee038212913d89bb4595d16'))
assert argv[1:4]==['AST_V1_18Editor','Win64','Development'] and '-NoUBTMakefiles' in argv and rec['source']=='2643baa7c19a470693897587b06e9df663c76054' and rec['exit']==0 and rec['restored']
lr=re.findall(r'^\[(\d+)/(\d+)\] (Compile|Link|WriteMetadata)(?: \[x64\])? (.*?) \[NoUba\]$',log.decode('utf-8-sig').replace('\r',''),re.M)
assert len(lr)==20 and rec['actions']==20
def retained(p):return A/'Retained'/Path(p).relative_to(P)
kinds={'Compile':3,'Link':6,'WriteMetadata':7};proof=[]
for i,n,k,label in lr:
 found=[(i,a) for i,a in enumerate(acts) if a['label']==label and a['kind']==kinds[k]]
 assert len(found)==1,(k,label)
 ai,a=found[0];name=label+'.obj' if k=='Compile' else label
 paths=[p for p in a['prod'] if Path(p).name==name];assert len(paths)==1,(label,paths)
 f=retained(paths[0]);hashv=sha(f.read_bytes());z=dict(i=int(i),kind=k,label=label,record=ai,product=paths[0],bytes=f.stat().st_size,sha=hashv)
 if name in rec['objects']:assert rec['objects'][name]['sha256']==hashv and rec['objects'][name]['bytes']==z['bytes'];z['objectReceipt']=True
 if k=='Compile' and a['rsp'] and Path(a['rsp']).name in rec['responses']:
  rr=sha(retained(a['rsp']).read_bytes());assert rr==rec['responses'][Path(a['rsp']).name];z['rspReceipt']=rr
 if label=='UnrealEditor-AST_PWGv3.dll':assert hashv==rec['dll']
 proof.append(z);print('PROOF '+json.dumps(z))
assert len(set(z['record'] for z in proof))==20
print('SUMMARY '+json.dumps(dict(bytes=q.pos,sha=sha(raw),records=len(acts),types=dict(collections.Counter(a['type'] for a in acts)),refs=len(q.table),guard=len(guard),oldMax=max(map(u,guard)),newMax=max(u(rem(p)) for p in guard),oldFailures=0,newFailures=sum(fail(rem(p)) for p in guard),oldNew239=sum(u(rem(p))>239 for p in guard),spans=q.spans,objectReceipt=sum(z.get('objectReceipt',False) for z in proof),rspReceipt=sum('rspReceipt' in z for z in proof),products=len(proof),createdTicks=ticks)))
print('CP118_READER_B_EOF_PASS')
