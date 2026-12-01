# Disposable CI-only instrumentation for a single physical witness test.
# No runtime owner or shared source commit. Exact pinned preimage or abort.
from pathlib import Path
import subprocess
p=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/World32.h")
raw=p.read_text(encoding="utf-8").encode("utf-8")
sha=subprocess.check_output(["git","hash-object","--stdin"],input=raw).decode().strip()
if sha!="6357906eb5ac634d08b7764085a23b58b12c7d56":
    raise SystemExit("unexpected World preimage "+sha)
s=raw.decode("utf-8")
old="class World{\n    friend class topology::AuthorityReceipt;"
new="namespace hybrid { struct BoundaryTestAccess; }\nclass World{\n    friend struct hybrid::BoundaryTestAccess; // CI ONLY\n    friend class topology::AuthorityReceipt;"
if s.count(old)!=1:
    raise SystemExit("unexpected friend anchor")
p.write_bytes(s.replace(old,new).encode("utf-8"))
print("HYBRID_TEST_ONLY_WORLD_FRIEND_READY")
