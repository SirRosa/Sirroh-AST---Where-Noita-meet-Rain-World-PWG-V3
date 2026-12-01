# CP74 only disposable runner. Reuse exact CP72 profile overlay + fixture.
from pathlib import Path
import subprocess,sys
cp72=Path("Tools/GP-020/D/J3AttachedProfileReview")
def pin(p,sha):
    actual=subprocess.check_output(["git","hash-object",str(p)],text=True).strip()
    if actual!=sha:raise SystemExit(f"pin mismatch {p}: {actual}")
pin(cp72/"prepare.py","f6eaf3d4ae5271d585307ae1fab4127e10803d72")
pin(cp72/"review.cpp","a5653550c6bbff9286c556abe78faaf31bb0834f")
pin(Path(sys.argv[2])/"HybridPendulum.h","19bb95d49fcb642a33d6cae0d02aa64403e39210")
pin(Path(sys.argv[2])/"StageFootprint32.h","9366f8f5d1e6e50bf0d43a04304751f1453f2338")
subprocess.check_call([sys.executable,str(cp72/"prepare.py"),sys.argv[1]])
p=Path(sys.argv[1])/"generated/fixture.h";s=p.read_text(encoding="utf-8")
def rep(a,b):
    global s
    if s.count(a)!=1:raise SystemExit(f"fixture anchor {a}")
    s=s.replace(a,b)
rep("auto chunks=f::a2::j1prep::fixture(cfg,*reg,1,2,1,7,42);",'''// Same 12 resident chunks and two exact derived owners; two slabs
        // in the actual field, floor 20..30 and overhead 600..610 cm.
        f::Chunks chunks;
        for(int z=-1;z<=1;++z)for(int x=-2;x<=1;++x){
            f::Key key{x,z};std::vector<f::MaterialId> cells(128*128);
            if(z==0)for(int row:{2,60})for(int i=0;i<128;++i)cells[row*128+i]=x<0?7:42;
            auto chunk=f::Chunk::create({key,1,1},128,std::move(cells),*reg);
            if(!chunk)return false;chunks.emplace(key,std::move(chunk));
        }''')
rep("const std::function<bool(World&)>& staged={}","const std::function<bool(World&,const j::Root&)>& staged={}")
rep("if(staged&&!staged(w))return false;","if(staged&&!staged(w,own->diagnosticRoot()))return false;")
p.write_bytes(s.encode("utf-8"))
(cp72/"review.cpp").write_bytes(Path("Tools/GP-020/D/J3AttachedResidentReview/review.cpp").read_bytes())
print("CP74_EXACT_RESIDENT_OVERHEAD_FIXTURE_READY")
