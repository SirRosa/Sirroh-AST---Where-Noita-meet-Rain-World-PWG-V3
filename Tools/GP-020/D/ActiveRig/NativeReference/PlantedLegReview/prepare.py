"""Use previously accepted exact disposable overlay; run only new planted leg target."""
import argparse,subprocess,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
def main():
    p=argparse.ArgumentParser()
    p.add_argument("d8",type=Path);p.add_argument("accepted",type=Path);p.add_argument("descriptor",type=Path)
    a=p.parse_args()
    subprocess.run([sys.executable,str(HERE.parent/"MassTransferReview/prepare.py"),str(a.d8),str(a.accepted),str(a.descriptor)],check=True)
    target=a.d8.resolve()/"Tools/GP-020/D/ActiveRig"
    for name in ("planted_leg.cpp",):
        path=target/name
        if path.exists():raise RuntimeError("new review path already exists")
        path.write_bytes((HERE/name).read_bytes())
    for folder,name in (("GetUpReview","TreeActuation32.h"),("PartialDriveReview","PartialTreeDrive32.h")):
        dst=target/name
        if dst.exists():raise RuntimeError("new review path already exists")
        dst.write_bytes((HERE.parent/folder/name).read_bytes())
    with (target/"CMakeLists.txt").open("a",encoding="utf-8") as out:
        out.write('\nadd_executable(rig_planted_leg planted_leg.cpp)\n'
                  'target_include_directories(rig_planted_leg PRIVATE "${PHYS}/GP020P3" "${PHYS}/GP020Terrain" "${PHYS}/GP020Topology" "${CMAKE_CURRENT_SOURCE_DIR}" "${GP030_ROOT}/Plugins/AST_PWGv3/Source/AST_PWGv3/Public")\n'
                  'target_link_libraries(rig_planted_leg PRIVATE box2d::box2d)\n'
                  'if(MSVC)\n target_compile_options(rig_planted_leg PRIVATE /fp:strict)\nelse()\n target_compile_options(rig_planted_leg PRIVATE -ffp-contract=off)\nendif()\n'
                  'add_test(NAME rig_planted_leg COMMAND rig_planted_leg)\n')
if __name__=="__main__":main()
