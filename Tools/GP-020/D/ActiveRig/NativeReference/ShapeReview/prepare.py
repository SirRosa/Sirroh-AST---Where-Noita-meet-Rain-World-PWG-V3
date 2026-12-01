"""Exact source-only review overlay in disposable CI checkout."""
import json,sys,argparse
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"D8Review"))
from stage import stage,blob,req,run

def main():
    p=argparse.ArgumentParser()
    p.add_argument("d8",type=Path);p.add_argument("accepted",type=Path);p.add_argument("descriptor",type=Path)
    args=p.parse_args();root=args.d8.resolve()
    manifest=json.loads((HERE.parent/"D8Review/manifest.json").read_text(encoding="utf-8"))
    stage(root,args.accepted.resolve(),manifest)
    boundary=root/manifest["d8Guard"]["path"]
    raw=boundary.read_bytes()
    req(blob(raw)=="20f9f1a6c3a659885e864eb8a165473d26f7de57","exact D8 overlay")
    for patch in json.loads((HERE/"patch.json").read_text(encoding="utf-8")):
        old=patch["old"].encode();new=patch["new"].encode()
        req(raw.count(old)==1,"one precise patch anchor");raw=raw.replace(old,new)
    boundary.write_bytes(raw);print("PROJECTED_BODY_REVIEW_BOUNDARY",blob(raw),flush=True)
    target=root/"Tools/GP-020/D/ActiveRig"
    for name in ("ProjectedBody32.h","shape_review.cpp"):
        path=target/name;req(not path.exists(),"new review file");path.write_bytes((HERE/name).read_bytes())
    # Read exact committed descriptor bytes, not a local editable approximation.
    source=HERE.parents[5]
    data=run(source,"show","HEAD:"+args.descriptor.as_posix())
    req(blob(data)=="c0f2aa045010ffbc8a3a97745ca5df1ec1c321e5","exact B010 blob")
    d=json.loads(data);req(d["solverAdmission"] is False and len(d["bodies"])==23 and len(d["joints"])==22,"static scope")
    def f(x):return float(x).hex()+"f"
    def point(v):return "{"+",".join(f(x) for x in v)+"}"
    rows=[];by={x["bone"]:i+4 for i,x in enumerate(d["bodies"])}
    for b in d["bodies"]:
        g=b["geometryInBindAlignedXZ"];kind=g["type"]
        if kind=="CIRCLE":
            req(max(abs(a-b) for a,b in zip(g["aCm"],g["bCm"]))<1e-8,"exact circle center")
            points=[[(a+b)/2 for a,b in zip(g["aCm"],g["bCm"])]];k="Circle"
        elif kind=="CAPSULE":points=[g["aCm"],g["bCm"]];k="Capsule"
        elif kind=="CONVEX_POLYGON":points=g["verticesCm"];k="Convex"
        else:raise ValueError("unsupported")
        rows.append('{"%s",{ProjectedKind::%s,{%s},%s},%s}'%(b["bone"],k,",".join(point(x) for x in points),f(g.get("radiusCm",0)),point(b["referenceOriginXZCm"])))
    j=next(x for x in d["joints"] if x["a"]=="foot_l" and x["b"]=="calf_l")
    txt="static const std::vector<Sample> samples={"+",\n".join(rows)+"};\n"
    txt+="static const size_t calfIndex=%d,footIndex=%d;\n"%(by["calf_l"]-4,by["foot_l"]-4)
    txt+="static const XZ calfAnchor="+point(j["bBindAlignedOffsetXZCm"])+",footAnchor="+point(j["aBindAlignedOffsetXZCm"])+";\n"
    (target/"measured_shapes.inc").write_text(txt,encoding="utf-8")
    cmake=target/"CMakeLists.txt"
    with cmake.open("a",encoding="utf-8") as out:
        out.write('\nadd_executable(rig_shape_review shape_review.cpp)\n'
                  'target_include_directories(rig_shape_review PRIVATE "${PHYS}/GP020P3" "${PHYS}/GP020Terrain" "${PHYS}/GP020Topology" "${CMAKE_CURRENT_SOURCE_DIR}" "${GP030_ROOT}/Plugins/AST_PWGv3/Source/AST_PWGv3/Public")\n'
                  'target_link_libraries(rig_shape_review PRIVATE box2d::box2d)\n'
                  'if(MSVC)\n target_compile_options(rig_shape_review PRIVATE /fp:strict)\nelse()\n target_compile_options(rig_shape_review PRIVATE -ffp-contract=off)\nendif()\n'
                  'add_test(NAME rig_shape_review COMMAND rig_shape_review)\n')
if __name__=="__main__":main()
