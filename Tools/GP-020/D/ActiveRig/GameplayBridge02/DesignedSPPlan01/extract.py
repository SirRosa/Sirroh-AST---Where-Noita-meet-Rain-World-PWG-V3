from pathlib import Path as P
import hashlib,json,re,math
r=P(r'D:\PWGT\RIG-CP55-PLANAR-01')
log=P(r'D:\PWGT\RIG-CP52-SP-02\disposable-run\GP-010-B\roles\standalone\1\UE.log')
assert hashlib.sha256(log.read_bytes()).hexdigest()=='b87bce0f4549a85bea8a427fa0167426599cbe6ac36c286a6f8b0014983c507d'
lines=log.read_text(encoding='utf-8-sig').splitlines()
def rows(token):
 return [(i+1,dict(re.findall(r'(\w+)=([^\s]+)',x))) for i,x in enumerate(lines) if token+' ' in x]
def tr(s):return [list(map(float,x.split(','))) for x in s.split(';')]
def rot(q,v):
 x,y,z,w=q;a,b,c=v
 t=[2*(y*c-z*b),2*(z*a-x*c),2*(x*b-y*a)]
 return [a+w*t[0]+y*t[2]-z*t[1],b+w*t[1]+z*t[0]-x*t[2],c+w*t[2]+x*t[1]-y*t[0]]
def anchor(body,s):
 a=tr(s)[0];t,q,scale=tr(body['body_world'])
 w=[x+y for x,y in zip(rot(q,a),t)];c=tr(body['mass_world'])[0]
 return [(w[k]-c[k])*.01 for k in (0,2)]
body={x['bone']:(i,x) for i,x in rows('GP020_RIG_WITNESS27_BODY')}
mass={x['bone']:(i,x) for i,x in rows('GP020_RIG_PREP02_BODY')}
joints=rows('GP020_RIG_WITNESS27_JOINT')
assert len(body)==len(mass)==23 and len(joints)==22
out={'sourceSHA256':hashlib.sha256(log.read_bytes()).hexdigest(),'bodies':[],'joints':[]}
for bone,(i,x) in sorted(body.items(),key=lambda item:int(item[1][1]['index'])):
 n,m=mass[bone];c=tr(x['mass_world'])[0];out['bodies'].append(dict(id=int(x['index']),bone=bone,centerM=[c[0]*.01,c[2]*.01],mass=float(m['mass_kg']),inertia=float(m['inertia_y_kgm2']),kinematic=int(m['kinematic']),line=i,massLine=n))
for i,j in sorted(joints,key=lambda item:int(item[1]['index'])):
 A,B=body[j['child']][1],body[j['parent']][1];a,b=int(A['index']),int(B['index'])
 aa,bb=anchor(A,j['local_a']),anchor(B,j['local_b'])
 ca,cb=out['bodies'][a]['centerM'],out['bodies'][b]['centerM']
 residual=math.hypot(*[ca[k]+aa[k]-cb[k]-bb[k] for k in range(2)])
 out['joints'].append(dict(id=int(j['index']),name=j['joint'],a=a,b=b,child=j['child'],parent=j['parent'],localA=aa,localB=bb,residualM=residual,line=i,pt=int(j['pt_read'])))
out['capsule']=rows('GP020_RIG_PREP02_CAP')[0][1]
(r/'capture.json').write_bytes((json.dumps(out,indent=2)+'\n').encode())
print(json.dumps(out,separators=(',',':')))
print('SHA',hashlib.sha256((r/'capture.json').read_bytes()).hexdigest())
