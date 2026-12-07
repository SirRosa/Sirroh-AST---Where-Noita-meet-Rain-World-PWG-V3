from pathlib import Path
import shutil,json,hashlib,subprocess,sys
r=Path(__file__).parent;old=Path('D:/PWGT/A2CP26')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def rep(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
assert not (r/'src').exists()
shutil.copytree(old/'src',r/'src')
base=Path('Plugins/AST_PWGv3/Source/AST_PWGv3')
for a in (r/'Delta'/base).rglob('*'):
 if a.is_file():
  b=r/'src'/a.relative_to(r/'Delta'/base);b.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(a,b)
t=r/'tests';t.mkdir()
s=(old/'tests/F5ColdReplicaCP26.cpp').read_text()
s=rep(s,'#include "Physics2D/GP020Terrain/J3RecoveredInitial32.h"','#include "Physics2D/GP020Terrain/J3RecoveredInitial32.h"\n#include "Physics2D/GP020Terrain/F5RecoveredStart32.h"')
s=rep(s,'world.capsule(p1,{-85,126},30,86,80)&&world.capsule(p2,{115,126},30,86,80)','world.capsule(p1,{-440,126},30,86,80)&&world.capsule(p2,{-240,126},30,86,80)')
s=rep(s,' CHECK(commits==2&&clock.tick()==trusted.root->tick());',''' CHECK(commits==2&&clock.tick()==trusted.root->tick());
 namespace R=D::terrain::f5recovered;
 const auto target=clock.nextNative();
 CHECK(R::decision(target-1,first,clock.tick(),true)==R::Decision::Wait);
 CHECK(R::decision(target,first,clock.tick(),false)==R::Decision::Deny);
 CHECK(R::decision(target+1,first,clock.tick(),true)==R::Decision::Deny);
 CHECK(R::decision(target,first,clock.tick(),true)==R::Decision::Release);
 for(auto key:{p1,p2}){
    auto pose=world.pose(key);auto ground=world.ground(key);
    double x=key==p1?-440:-240;
    std::cout<<"CP27_SPAWN_PROBE side="<<side<<" key="<<key.id<<" x="<<pose.p.x<<" z="<<pose.p.z<<" vx="<<pose.v.x<<" vz="<<pose.v.z<<" ground="<<ground.support.id<<" nz="<<ground.nz<<std::endl;
    CHECK(R::settledSpawn(x,126,0,0,pose.p.x,pose.p.z,pose.v.x,pose.v.z,86,30,bool(ground.support.id),ground.nz));
    CHECK(!R::settledSpawn(x+5,126,0,0,pose.p.x,pose.p.z,pose.v.x,pose.v.z,86,30,true,ground.nz));
    CHECK(!R::settledSpawn(x,126,0,0,pose.p.x,pose.p.z,pose.v.x,pose.v.z,86,30,false,ground.nz));
    CHECK(!R::settledSpawn(x,126,0,0,pose.p.x,pose.p.z-600,pose.v.x,pose.v.z,86,30,true,ground.nz));
 }
 std::cout<<"CP27_EXACT_BOUNDARY_PASS side="<<side<<" target="<<target<<" fresh_pose=1 clock_remap=0"<<std::endl;''')
(t/'F5ColdReplicaCP27.cpp').write_text(s)
(t/'F5ColdReplicaCP27.cmd').write_text((old/'tests/F5ColdReplicaCP26.cmd').read_text().replace('F5ColdReplicaCP26','F5ColdReplicaCP27'))
q=subprocess.run(['cmd','/d','/c',str(t/'F5ColdReplicaCP27.cmd')],cwd=t);assert q.returncode==0
for side,first,budget in [(128,5047,6104),(256,4661,6079)]:
 src=Path('D:/PWGT/A17R01')/('VJournal'+str(side))/'F5-Isolated/TerrainJournal'
 dest=r/('journal'+str(side));shutil.copytree(src,dest)
 before={f.name:sha(f) for f in src.iterdir()}
 assert before=={f.name:sha(f) for f in dest.iterdir()}
 q=subprocess.run([str(t/'F5ColdReplicaCP27.exe'),str(dest),str(side),str(first),str(budget),str(old/('witness'+str(side)+'.txt'))],cwd=t)
 assert q.returncode==0
 assert before=={f.name:sha(f) for f in src.iterdir()}=={f.name:sha(f) for f in dest.iterdir()}
 print('CP27_WAL_UNCHANGED',side,flush=True)
