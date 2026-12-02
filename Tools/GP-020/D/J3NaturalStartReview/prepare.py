# CP107 isolated portable natural-start route experiment only.
# Exact R07 generated runtime remains unchanged. Never stage generated test headers.
from pathlib import Path
import subprocess,sys,json
tools=Path("Tools/GP-020/D")
docs=Path("Docs/Stages/GP-020/Tasks/GP-020-D")
def git(*args):
    return subprocess.check_output(["git",*map(str,args)],text=True).strip()
def require(p,expected):
    got=git("hash-object",p)
    if got!=expected:raise SystemExit(f"pin mismatch {p} {got} {expected}")
g=tools/"J3InitialFieldPackRepair/manifest.py"
require(g,"320a8518ec95fd7038f51b274627dd687dc58500")
m=docs/"J3-D9-CP105-InitialFieldPackRepairManifest.json"
require(m,"7a5af847762faad77d2b5ac12fb2bda79322c840")
subprocess.check_call([sys.executable,str(g),*sys.argv[1:4]])
rows=json.loads(m.read_text(encoding="utf-8"))["files"]
if len(rows)!=83:raise SystemExit("manifest row count")
for row in rows:require(Path(row["path"]),row["blob"])
out=Path(sys.argv[1])/"generated"
s=(out/"fixture.h").read_text(encoding="utf-8")
def once(a,b):
    global s
    if s.count(a)!=1:raise SystemExit("CP107 fixture anchor "+a)
    s=s.replace(a,b)
once("bool hold=false)","bool hold=false,uint16_t overhead=60,float hostX=0,float clientX=400)")
once("for(int row:{2,60})","for(int row:{2,int(overhead)})")
once("Participant{256,1,k(1),30,80,80}","Participant{256,1,k(1),30,86,80}")
once("Participant{257,1,k(2),30,80,80}","Participant{257,1,k(2),30,86,80}")
once("w.capsule(k(1),{0,160},30,80,80)","w.capsule(k(1),{hostX,126},30,86,80)")
once("w.capsule(k(2),{400,160},30,80,80)","w.capsule(k(2),{clientX,126},30,86,80)")
(out/"support_fixture.h").write_bytes(s.encode("utf-8"))
peer=Path(sys.argv[4])
if git("-C",peer,"rev-parse","HEAD")!="f37c53a1943546537d15644f59fb366416a5b5ba":raise SystemExit("H peer pin")
src=peer/"Tools/GP-020/D/HybridPendulum/RideReview/compose_exit_review.cpp"
require(src,"139e125e1f2f61cd6bf54c301355c743e0fa7c9d")
s=src.read_text(encoding="utf-8")
once("const float sign=role==0?1.f:-1.f;","const float sign=role==0?-1.f:1.f;")
once("spec.overhead=48; // 120 cm lower than immutable R03, experiment only",
     "spec.overhead=48;spec.mountX=-340; // between actual observed B037 native starts, portable trial only")
once("h.init(500,stage,reserve,true,spec.overhead,-390.f,-890.f)",
     "h.init(500,stage,reserve,true,spec.overhead,-440.f,-240.f)")
once("    const auto start=h.w.pose(who);","""    // Actual B037 natural start coordinates are closer to the relocated
    // authored assembly. Use normal two-player ground inputs to retreat
    // to approach distance before the original H movement/jump sequence.
    // No pose or velocity setter, no forced pawn, no altered controller.
    const auto neutral=h.w.pose(bob).p.x;
    bool retreated=false;
    for(int i=0;i<120;++i){
        auto n=h.clock->nextNative();
        bool both=true;
        for(const auto& m:roster){
            const auto pose=h.w.pose(m.capsule);
            const float side=m.capsule==k(1)?-1.f:1.f;
            const float offset=side*(pose.p.x-neutral);
            const auto floor=h.w.ground(m.capsule);
            if(!floor.support.id||floor.support==bob||floor.nz<.7f)throw std::runtime_error("retreat floor contact");
            const bool drive=offset<250.f;
            both&=!drive&&std::abs(pose.v.x)<1.f&&std::abs(pose.v.z)<.1f;
            if(h.clock->submit(n,{m.capsule,drive?side*180.f:0.f,0.f,drive})!=SubmitResult::Accepted)
                throw std::runtime_error("retreat input");
        }
        if(!h.step(1))throw std::runtime_error("retreat common step");
        if(both){retreated=true;break;}
    }
    const auto left=h.w.pose(k(1)),right=h.w.pose(k(2));
    std::cout<<"CP107_NATURAL_RETREAT role="<<role<<" frame="<<h.w.tick()
        <<" left_x="<<left.p.x<<" right_x="<<right.p.x<<" left_vx="<<left.v.x
        <<" right_vx="<<right.v.x<<" mount_x="<<neutral<<std::endl;
    check("both real actors retreat along floor to opposite approach distances",
        retreated&&neutral-left.p.x>=250.f&&right.p.x-neutral>=250.f);
    const auto start=h.w.pose(who);""")
once("H_COMPOSE_EXIT_RESULT roles=","CP107_NATURAL_EXIT_RESULT roles=")
(out/"natural_start.cpp").write_bytes(s.encode("utf-8"))
for row in rows:require(Path(row["path"]),row["blob"])
print("CP107_R07_83_UNCHANGED_TEST_ONLY_READY")
