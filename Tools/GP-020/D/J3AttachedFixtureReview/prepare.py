# CP81: pure existing A-worker preview, isolated proposal only.
from pathlib import Path
import subprocess,sys
tools=Path("Tools/GP-020/D")
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3")
p=tools/"J3AttachedAgreementReview/prepare.py"
if subprocess.check_output(["git","hash-object",str(p)],text=True).strip()!="3c12dd649bbd105bc13bc7b0d6e23a7c5f82d7b9":raise SystemExit("CP80 pin")
subprocess.check_call([sys.executable,str(p),*sys.argv[1:]])
p=base/"Public/WorldField/J1FieldOwner.h"
if subprocess.check_output(["git","hash-object",str(p)],text=True).strip()!="87f1598b19d7b5879f5ed8ded29f68e150f81ca6":raise SystemExit("A worker pin")
s=p.read_text(encoding="utf-8")
old="public:\n    static std::unique_ptr<J1FieldOwner> create"
if s.count(old)!=1:raise SystemExit("A preview anchor")
s=s.replace(old,"""public:
    // Read-only initial expectation. Reuse the exact canonical worker.
    // No retained owner, CAS, commit, renderer or gameplay authority.
    static j1::ContentLease previewInitial(const FieldStore::Capture& input,uint64_t fieldEpoch,
            uint64_t domainEpoch,j1::Origin origin){
        if(!input.root()||!fieldEpoch||!domainEpoch)return {};
        j1::Request req;req.key={input.root()->config().world,fieldEpoch,domainEpoch,0};
        auto output=work(input,req,origin,1,1,40*1024*1024,j1::FixtureLimits{});
        return output.code==Code::Ok?output.content:j1::ContentLease{};
    }
    static std::unique_ptr<J1FieldOwner> create""")
p.write_bytes(s.encode("utf-8"))
p=base/"Private/Physics2D/GP020Terrain/J3AttachedFixture32.h"
if p.exists():raise SystemExit("target exists")
p.write_bytes((tools/"J3AttachedFixtureReview/Fixture32.h").read_bytes())
print("CP81_EXACT_FIXTURE_OVERLAY_READY")
