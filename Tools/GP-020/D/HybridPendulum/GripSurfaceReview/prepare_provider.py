# Verify exact published traversal reference only; never modify its branch.
import subprocess,sys
from pathlib import Path
p=Path(sys.argv[1])
def git(*a):
    return subprocess.check_output(["git","-C",str(p),*map(str,a)],text=True).strip()
if git("rev-parse","HEAD")!="98d7965e5821a6a2711d07148cf16214d30085bb":raise SystemExit("GP040 reference mismatch")
base=p/"Plugins/AST_PWGv3/Source/AST_PWGv3/Public/Traversal"
for name,sha in [("TargetTicket.h","0623ce7aded2b6c81f711caac796e2afb0a7665f"),("FeatureProvider.h","3b608456492d4324260108e24639d9da57ad1c05"),("TraversalDrive.h","d6be432df39370fb016d38eb40faecfb3d574227")]:
    if git("hash-object",(base/name).resolve())!=sha:raise SystemExit("reference blob mismatch "+name)
print("H_GRIP_EXISTING_PROVIDER_REFERENCE_READY")
