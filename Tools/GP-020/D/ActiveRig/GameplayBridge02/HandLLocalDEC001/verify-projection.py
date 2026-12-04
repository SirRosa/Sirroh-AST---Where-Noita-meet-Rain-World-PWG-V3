from pathlib import Path as P
import hashlib,json,re,math,struct,itertools
r=P(r'D:\PWGT\RIG-DEC001-LOCAL-01')
p=P(r'D:\PWGT\RIG-CP52-SP-02\binding-proof.json')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
assert sha(p)=='3b632399da462d296ab8781147ac239dde8ad5831fa45fa488026abf02757522'
raw=json.loads(p.read_text())
assert sha(r/'selector.inc')=='743381537d6bc71467c2a4dd1b021435deb7dee51c24d94db5464bab83823d38'
pr=json.loads((r/'proof.json').read_text())
assert sha(r/'CP51-hand-l-local-DEC001.patch')==pr['patch']['sha256']
def cross(a,b):return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
def rotate(q,v):
 t=[2*x for x in cross(q[:3],v)];u=cross(q[:3],t)
 return [v[i]+q[3]*t[i]+u[i] for i in range(3)]
def transform(s):
 v=s.split(';');assert len(v)==3
 return [list(map(float,x.split(','))) for x in v]
def pose(key):
 a=raw[key+'RawHandBody'][0]['text']
 m=re.search(r'body_world=(\S+) mass_world=(\S+) mass_local=(\S+) asset_rest_component=(\S+)',a);assert m
 b,com,local,rest=map(transform,m.groups())
 assert b[2]==com[2]==local[2]==[1,1,1]
 mat=[rotate(b[1],v) for v in ([1,0,0],[0,1,0],[0,0,1])]
 A=[[mat[j][i] for j in range(3)] for i in [0,2]]
 offset=[b[0][i]-com[0][i] for i in [0,2]]
 pts=[list(map(float,x.split(','))) for x in raw[key+'Geometry']['cm'].split(';')]
 return dict(body=b,com=com,local=local,rest=rest,A=A,offset=offset,pts=pts)
a,b=pose('old'),pose('new');assert a['local']==b['local'] and a['rest']==b['rest']
# Solve local points from independent, full precision CP46/CP53 projected source logs.
# This is a reconstructed test fixture, NOT exact native local SupportCore bytes.
# Runtime candidate obtains the actual local corners directly from SupportCore.
A=a['A']+b['A']
def solve(ys):
 mat=[[sum(v[i]*v[j] for v in A) for j in range(3)]+[sum(v[i]*y for v,y in zip(A,ys))] for i in range(3)]
 for j in range(3):
  k=max(range(j,3),key=lambda k:abs(mat[k][j]));mat[j],mat[k]=mat[k],mat[j]
  assert abs(mat[j][j])>1e-9
  d=mat[j][j];mat[j]=[x/d for x in mat[j]]
  for k in range(3):
   if k==j:continue
   v=mat[k][j];mat[k]=[x-v*y for x,y in zip(mat[k],mat[j])]
 return [row[3] for row in mat]
sourceSigns=[1,5,4,6,2,3]
localById={}
for i,id in enumerate(sourceSigns):
 ys=[a['pts'][i][k]-a['offset'][k] for k in range(2)]+[b['pts'][i][k]-b['offset'][k] for k in range(2)]
 localById[id]=solve(ys)
# Consolidate inferred local extent per sign; cross-check independent estimates.
extents=[]
for k,bit in enumerate((4,2,1)):
 vals=[[v[k] for id,v in localById.items() if bool(id&bit)==hi] for hi in [False,True]]
 spread=max(max(v)-min(v) for v in vals)
 assert spread<1e-7,(k,spread)
 extents.append([sum(v)/len(v) for v in vals])
local8=[[extents[k][bool(id&bit)] for k,bit in enumerate((4,2,1))] for id in range(8)]
ids=pr['localCornerIndices'];assert ids==[1,5,6,2]
def f32(v):return struct.unpack('<f',struct.pack('<f',v))[0]
def bits(v):return struct.pack('>f',v).hex()
def project(p,v):
 x=rotate(p['body'][1],v)
 x=[x[i]+p['body'][0][i]-p['com'][0][i] for i in range(3)]
 return [x[0],x[2]]
def turn(a,b,c):return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
def distance(a,b):return math.hypot(a[0]-b[0],a[1]-b[1])
def check(p,key):
 # Verify reconstruction against every six raw observed projection, not just selected quad.
 errors=[distance(project(p,local8[id]),p['pts'][i]) for i,id in enumerate(sourceSigns)]
 assert max(errors)<1e-7,errors
 quad=[[f32(v*.01) for v in project(p,local8[id])] for id in ids]
 expected=[raw[key+'Geometry']['pointBits'][i] for i in [0,1,3,4]]
 assert [[bits(x) for x in q] for q in quad]==expected
 turns=[turn(quad[i],quad[(i+1)%4],quad[(i+2)%4]) for i in range(4)]
 assert all(x>0 for x in turns) or all(x<0 for x in turns)
 area=abs(sum(quad[i][0]*quad[(i+1)%4][1]-quad[i][1]*quad[(i+1)%4][0] for i in range(4)))/2
 pair=min(distance(u,v) for u,v in itertools.combinations(quad,2))
 chord=min(abs(turn(quad[(i+3)%4],quad[(i+1)%4],quad[i]))/distance(quad[(i+3)%4],quad[(i+1)%4]) for i in range(4))
 assert pair>.01 and chord>.01 and area>0
 return dict(pose=p,projectedM=quad,bits=[[bits(x) for x in q] for q in quad],rawSelectedBits=expected,maxReconstructionErrorCm=max(errors),minPairM=pair,minCornerChordHeightM=chord,coreAreaM2=area,strictConvex=True,projectedMatchesRawFloat32=True)
rows=[check(a,'old'),check(b,'new')]
# Extract actual UE source gates and unchanged caller; verify original binding
# remains upstream of the only local capture and only selector.
rel=pr['file'];pre=(r/'Preimage'/rel).read_text();post=(r/'Postimage'/rel).read_text()
for gate in ('Path(SM)!=MeshPath','Path(M->GetPhysicsAsset())!=AssetPath','Setup->GetFName()!=FName(ExpectedRigSetup(Key))','BI->GetBodySetup()!=Setup','S.Instance->GetOriginalBodyInstance(Shape)!=S.Instance','S.Instance->GetPhysicsActor()!=H','Out.NativeIndex==0','bHandLQuad49Capture&&S.Bone==FName(TEXT("hand_l"))&&S.AssetIndex==9&&Count==1','if(bHandLQuad49&&SelectedHandLQuad49!=1)'):
 assert gate in post,gate
assert post.count('Out.HandLLocalCore49.Add(Points[I])')==1
assert post.count('SelectedHandLQuad49+=int32(SelectHandLQuad49(bHandLQuad49,B,S,X));')==1
assert post.index('if(bHandLQuad49&&SelectedHandLQuad49!=1)')<post.index('return RigPolicyBoundary::probeDisabled(Solver,P.Capsule,W,Bodies,Joints);')
assert pre[pre.index('inline bool WitnessQuietSolver27'):pre.index('struct FBodyRow')]==post[post.index('inline bool WitnessQuietSolver27'):post.index('struct FBodyRow')]
out=dict(status='TWO_POSE_RECONSTRUCTED_LOCAL_GEOMETRY_PASS_OFFLINE',sourceProofSHA256=sha(p),fixtureScope='reconstructed actual CP46/CP53 observations, not directly read native local bytes or native Box2D execution',selectorSHA256=sha(r/'selector.inc'),localExtentsCm=extents,local8Cm=local8,selected=ids,poses=rows,originalAssetBodyShapeGuardsStaticPass=True,PTFunctionByteExact=True)
(r/'projection-proof.json').write_bytes((json.dumps(out,indent=2)+'\n').encode())
print('proofSHA',sha(r/'projection-proof.json'))
print('local8',json.dumps(local8))
for i,q in enumerate(rows):print('pose',i,json.dumps({k:v for k,v in q.items() if k!='pose'}))
