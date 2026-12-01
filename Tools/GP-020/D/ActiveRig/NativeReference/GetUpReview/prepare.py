"""Temporary review overlay only. No commit/branch/host writes."""
import hashlib
import json
from pathlib import Path
import sys
import argparse
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"D8Review"))
from stage import stage,blob,req,run

def main():
    p=argparse.ArgumentParser()
    p.add_argument("d8",type=Path);p.add_argument("accepted",type=Path)
    p.add_argument("descriptor",type=Path)
    args=p.parse_args()
    root=args.d8.resolve()
    manifest=json.loads((HERE.parent/"D8Review/manifest.json").read_text(encoding="utf-8"))
    stage(root,args.accepted.resolve(),manifest)
    boundary=root/manifest["d8Guard"]["path"]
    raw=boundary.read_bytes()
    req(blob(raw)=="20f9f1a6c3a659885e864eb8a165473d26f7de57","exact independently verified D8/accepted overlay")
    # This file is an ephemeral review seam, not an accepted production import.
    for patch in json.loads((HERE/"patch.json").read_text(encoding="utf-8")):
        old=patch["old"].encode();new=patch["new"].encode()
        req(raw.count(old)==1,"one precise patch anchor")
        raw=raw.replace(old,new)
    boundary.write_bytes(raw)
    print("BUDGETED_RIG_REVIEW_BOUNDARY",blob(raw),flush=True)
    target=root/"Tools/GP-020/D/ActiveRig"
    for file in ("TreeActuation32.h","tree_drive.cpp"):
        dest=target/file;req(not dest.exists(),"new review file")
        dest.write_bytes((HERE/file).read_bytes())
    # Actual authored tree, synthetic inertias only for pure math assertions.
    descriptor=json.loads(args.descriptor.read_text(encoding="utf-8"))
    req(descriptor["source"]["b010RawSha256"]=="7be412498267ab3d4f858e00cebfa146e7d1661e60a07661682bf7bbf3dd2805" and
        descriptor["solverAdmission"] is False,"exact authored scope")
    ids={b["bone"]:i+1 for i,b in enumerate(descriptor["bodies"])}
    pairs=[(ids[j["b"]],ids[j["a"]]) for j in descriptor["joints"]]
    req(len(ids)==23 and len(pairs)==22,"tree cardinality")
    (target/"authored_tree.inc").write_text("constexpr unsigned measuredEdges[][2]={"+",".join("{%d,%d}"%x for x in pairs)+"};\n",encoding="utf-8")
    cmake=target/"CMakeLists.txt"
    with cmake.open("a",encoding="utf-8") as out:
        out.write('\nadd_executable(rig_tree_drive tree_drive.cpp)\n'
                  'target_include_directories(rig_tree_drive PRIVATE "${PHYS}/GP020P3" "${PHYS}/GP020Terrain" "${PHYS}/GP020Topology" "${CMAKE_CURRENT_SOURCE_DIR}" "${GP030_ROOT}/Plugins/AST_PWGv3/Source/AST_PWGv3/Public")\n'
                  'target_link_libraries(rig_tree_drive PRIVATE box2d::box2d)\n'
                  'if(MSVC)\n target_compile_options(rig_tree_drive PRIVATE /fp:strict)\nelse()\n target_compile_options(rig_tree_drive PRIVATE -ffp-contract=off)\nendif()\n'
                  'add_test(NAME rig_tree_drive COMMAND rig_tree_drive)\n')
if __name__=="__main__":main()
