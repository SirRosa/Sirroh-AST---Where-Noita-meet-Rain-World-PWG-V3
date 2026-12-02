"""Exact CP73 and previous RIG controller in isolated checkout."""
import argparse,subprocess,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
def main():
    p=argparse.ArgumentParser()
    p.add_argument("cp73",type=Path);p.add_argument("accepted",type=Path);p.add_argument("descriptor",type=Path)
    a=p.parse_args()
    subprocess.run([sys.executable,str(HERE.parent/"RecoveryDriveReview/prepare.py"),str(a.cp73),str(a.accepted),str(a.descriptor)],check=True)
    target=a.cp73.resolve()/"Tools/GP-020/D/J3RigOccupationReview"
    for name in ("RecoveryBalance32.h","recovery_balance.cpp"):
        path=target/name
        if path.exists():raise RuntimeError("new review path already exists")
        path.write_bytes((HERE/name).read_bytes())
    with (target/"CMakeLists.txt").open("a",encoding="utf-8") as out:
        out.write('\nadd_executable(rig_recovery_balance recovery_balance.cpp)\n'
                  'target_include_directories(rig_recovery_balance PRIVATE "${PHYS}/GP020P3" "${PHYS}/GP020Terrain" "${PHYS}/GP020Topology" "${CMAKE_CURRENT_SOURCE_DIR}" "${PHYS}/../../Public")\n'
                  'target_link_libraries(rig_recovery_balance PRIVATE Threads::Threads box2d::box2d)\n'
                  'if(MSVC)\n target_compile_options(rig_recovery_balance PRIVATE /fp:strict)\nelse()\n target_compile_options(rig_recovery_balance PRIVATE -ffp-contract=off)\nendif()\n'
                  'add_test(NAME rig_recovery_balance COMMAND rig_recovery_balance)\n')
if __name__=="__main__":main()
