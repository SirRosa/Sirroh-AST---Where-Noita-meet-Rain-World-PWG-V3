# CP80: compose exact CP78 and independent admission agreement helper.
from pathlib import Path
import subprocess,sys
tools=Path("Tools/GP-020/D")
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
p=tools/"J3AttachedStartupReview/prepare.py"
if subprocess.check_output(["git","hash-object",str(p)],text=True).strip()!="b7d21bc258c71c504166a0e393a8d031d1da7162":raise SystemExit("CP78 pin")
subprocess.check_call([sys.executable,str(p),*sys.argv[1:]])
p=base/"GP020Terrain/J3AttachedAgreement32.h"
if p.exists():raise SystemExit("target exists")
p.write_bytes((tools/"J3AttachedAgreementReview/Agreement32.h").read_bytes())
print("CP80_EXACT_AGREEMENT_OVERLAY_READY")
