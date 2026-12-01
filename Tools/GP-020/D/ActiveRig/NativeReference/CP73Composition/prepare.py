"""Compose exact D8 CP73 with prior RIG budgeted drive, review checkout only."""
import argparse,json,subprocess,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"D8Review"))
from stage import run,blob,req
def main():
    p=argparse.ArgumentParser()
    p.add_argument("cp73",type=Path);p.add_argument("accepted",type=Path);p.add_argument("descriptor",type=Path)
    a=p.parse_args();root=a.cp73.resolve();accepted=a.accepted.resolve()
    req(root.name=="rig-cp73-review" and accepted.name=="rig-accepted-review","isolated checkout paths")
    req(run(root,"rev-parse","HEAD").decode().strip()=="e1030ff233f0639d13508ba764b40fe6640cab35","exact D8 CP73")
    req(run(accepted,"rev-parse","HEAD").decode().strip()=="29082839da672ab011b15d704e56eaeb4b4a712b","eligible RIG only")
    req(run(root,"status","--porcelain")==b"" and run(accepted,"status","--porcelain")==b"","clean checkout")
    script=root/"Tools/GP-020/D/J3RigOccupationReview/prepare.py"
    req(blob(run(root,"show","HEAD:Tools/GP-020/D/J3RigOccupationReview/prepare.py"))=="8db401c909cf449620480fef9e4e6d3be190450c","exact CP73 transform")
    subprocess.run([sys.executable,str(script),str(accepted)],cwd=root,check=True)
    boundary=root/"Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigBoundary32.h"
    raw=boundary.read_bytes()
    req(b"clock.advanceFrame(clock.nextNative(),events,nullptr,probes,this)" in raw and b"session.confirmFrame(w.frame,this)" in raw and b"session.rigOccupation_" in raw,"CP73 owner guards")
    before=blob(raw)
    for patch in json.loads((HERE.parent/"GetUpReview/patch.json").read_text(encoding="utf-8")):
        old=patch["old"].encode();new=patch["new"].encode()
        req(raw.count(old)==1,"one precise prior budget patch anchor")
        raw=raw.replace(old,new)
    req(b"clock.advanceFrame(clock.nextNative(),events,nullptr,probes,this)" in raw and b"session.confirmFrame(w.frame,this)" in raw and b"session.rigOccupation_" in raw,"CP73 owner guards preserved")
    boundary.write_bytes(raw)
    print("CP73_BUDGET_COMPOSITION",before,blob(raw),flush=True)
    target=root/"Tools/GP-020/D/J3RigOccupationReview"
    for src,name in [(HERE.parent/"GetUpReview/TreeActuation32.h","TreeActuation32.h"),(HERE/"ReviewedPairs32.h","ReviewedPairs32.h"),(HERE/"composition.cpp","composition.cpp")]:
        dst=target/name;req(not dst.exists(),"new review file");dst.write_bytes(src.read_bytes())
    # exact B010 shape graph, never actual pair decisions inferred from it
    data=a.descriptor.read_bytes();req(blob(data)=="c0f2aa045010ffbc8a3a97745ca5df1ec1c321e5","exact B010")
    d=json.loads(data);req(d["solverAdmission"] is False and len(d["bodies"])==23 and len(d["joints"])==22,"authored scope")
    ids={b["bone"]:i+1 for i,b in enumerate(d["bodies"])}
    (target/"measured_edges.inc").write_text("constexpr unsigned edges[][2]={"+",".join("{%d,%d}"%(ids[j["a"]],ids[j["b"]]) for j in d["joints"])+"};\n",encoding="utf-8")
    with (target/"CMakeLists.txt").open("a",encoding="utf-8") as out:
        out.write('\nadd_executable(rig_composition composition.cpp)\n'
                  'target_include_directories(rig_composition PRIVATE "${PHYS}/GP020P3" "${PHYS}/GP020Terrain" "${PHYS}/GP020Topology" "${CMAKE_CURRENT_SOURCE_DIR}" "${PHYS}/../../Public")\n'
                  'target_link_libraries(rig_composition PRIVATE Threads::Threads box2d::box2d)\n'
                  'if(MSVC)\n target_compile_options(rig_composition PRIVATE /fp:strict)\nelse()\n target_compile_options(rig_composition PRIVATE -ffp-contract=off)\nendif()\n'
                  'add_test(NAME rig_composition COMMAND rig_composition)\n')
if __name__=="__main__":main()
