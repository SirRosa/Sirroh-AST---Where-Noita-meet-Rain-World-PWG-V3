# CP87 offline review uses exact R02 native closure in disposable checkout.
from pathlib import Path
import subprocess,sys
tools=Path("Tools/GP-020/D")
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
p=tools/"J3AttachedNativeRepair/prepare.py"
if subprocess.check_output(["git","hash-object",str(p)],text=True).strip()!="f545abd0cb867b36462e6983239e8b59fa96c0f6":raise SystemExit("R02 pin")
subprocess.check_call([sys.executable,str(p),*sys.argv[1:]])
print("CP87_EXACT_COMPACT_REVIEW_READY")
