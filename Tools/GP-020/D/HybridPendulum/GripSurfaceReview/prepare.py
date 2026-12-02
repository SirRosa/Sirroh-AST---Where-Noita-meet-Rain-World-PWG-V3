# Exact previously reviewed common preimages, no native deployment.
import subprocess
from pathlib import Path
root=Path("Tools/GP-020/D/HybridPendulum/")
for p,sha in [(root/"GripQuery32.h","6a38366a48c5991dd3637eb8c2383f488c9b2057"),(root/"D7-local-closure-review.patch","0c8e9a86053eead6d286847ca1607e5efc2240b4")]:
    got=subprocess.check_output(["git","hash-object",str(p)],text=True).strip()
    if got!=sha:raise SystemExit("pin mismatch "+str(p))
print("H_GRIP_SURFACE_EXACT_INPUTS_READY")
