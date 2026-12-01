"""Reuse exact native shape review staging; only new mass-transfer target."""
import argparse,subprocess,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
def main():
    p=argparse.ArgumentParser()
    p.add_argument("d8",type=Path);p.add_argument("accepted",type=Path);p.add_argument("descriptor",type=Path)
    a=p.parse_args()
    subprocess.run([sys.executable,str(HERE.parent/"ShapeReview/prepare.py"),str(a.d8),str(a.accepted),str(a.descriptor)],check=True)
    target=a.d8.resolve()/"Tools/GP-020/D/ActiveRig"
    for name in ("MassTransfer32.h","mass_transfer.cpp"):
        path=target/name
        if path.exists():raise RuntimeError("new review path already exists")
        path.write_bytes((HERE/name).read_bytes())
    # Extend generated exact shape data with all actual 22 anchor pairs.
    import json
    d=json.loads(a.descriptor.read_text(encoding="utf-8"))
    by={b["bone"]:i for i,b in enumerate(d["bodies"])}
    def pt(v):return "{"+",".join(float(x).hex()+"f" for x in v)+"}"
    with (target/"measured_shapes.inc").open("a",encoding="utf-8") as out:
        out.write("static const std::vector<MeasuredEdge> allEdges={"+",\n".join(
            "{%d,%d,%s,%s}"%(by[j["b"]],by[j["a"]],pt(j["bBindAlignedOffsetXZCm"]),pt(j["aBindAlignedOffsetXZCm"])) for j in d["joints"])+"};\n")
    with (target/"CMakeLists.txt").open("a",encoding="utf-8") as out:
        out.write('\nadd_executable(rig_mass_transfer mass_transfer.cpp)\n'
                  'target_include_directories(rig_mass_transfer PRIVATE "${PHYS}/GP020P3" "${PHYS}/GP020Terrain" "${PHYS}/GP020Topology" "${CMAKE_CURRENT_SOURCE_DIR}" "${GP030_ROOT}/Plugins/AST_PWGv3/Source/AST_PWGv3/Public")\n'
                  'target_link_libraries(rig_mass_transfer PRIVATE box2d::box2d)\n'
                  'if(MSVC)\n target_compile_options(rig_mass_transfer PRIVATE /fp:strict)\nelse()\n target_compile_options(rig_mass_transfer PRIVATE -ffp-contract=off)\nendif()\n'
                  'add_test(NAME rig_mass_transfer COMMAND rig_mass_transfer)\n')
if __name__=="__main__":main()
