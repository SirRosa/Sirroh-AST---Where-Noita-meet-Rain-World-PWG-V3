# CP86 design-only review reuses exact CP82 field/solver fixture.
from pathlib import Path
import subprocess,sys
tools=Path("Tools/GP-020/D")
p=tools/"J3AttachedNativePilot/prepare.py"
if subprocess.check_output(["git","hash-object",str(p)],text=True).strip()!="4abf91828e80232522d0c52ff3bed9db6646c2ee":raise SystemExit("CP82 pin")
subprocess.check_call([sys.executable,str(p),*sys.argv[1:]])
print("CP86_EXACT_ANCHOR_PLAN_REVIEW_READY")
