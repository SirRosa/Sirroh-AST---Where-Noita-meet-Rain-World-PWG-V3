# CI-only disposable read-only canonical preparation access, no owner
# state mutation, no new classifier or source modification in live project.
import subprocess,sys
from pathlib import Path
d8=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve();peer=Path(sys.argv[3]).resolve()
here=Path(__file__).resolve().parent
def git(repo,*args):
    return subprocess.check_output(["git","-C",str(repo),*map(str,args)],text=True).strip()
if git(peer,"rev-parse","HEAD")!="d13b3431ddede8f05eb70bc3a5497d591b1b87f9":raise SystemExit("CP86 pin")
p=peer/"Tools/GP-020/D/J3H3AnchorPlan/AnchorPlan32.h"
if git(peer,"hash-object",p)!="21204f93990b77b13c618ab721f8e16c24ed0eec":raise SystemExit("CP86 classifier pin")
(out/"generated/AnchorPlan32.h").write_bytes(p.read_bytes())
p=here.parent/"RetainedPhysicalWitness32.h"
if git(here,"hash-object",p)!="13d0289f8db29c7003a735b382fcc82920ac34e8":raise SystemExit("H witness pin")
s=p.read_text(encoding="utf-8")
if s.count('#include "HybridPendulum.h"')!=1:raise SystemExit("witness include")
(out/"generated/RetainedPhysicalWitnessGenerated32.h").write_bytes(s.replace('#include "HybridPendulum.h"','#include "Physics2D/GP020HybridPendulum/HybridPendulum.h"').encode("utf-8"))
p=d8/"Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/J1FieldOwner.h"
# NP5Review/prepare.py already checked all exact R02 rows.
s=p.read_text(encoding="utf-8")
a="    j1::Root diagnosticRoot()const noexcept{return field_->read();}"
if s.count(a)!=1:raise SystemExit("preview anchor")
p.write_bytes(s.replace(a,a+"""
    // Disposable H review seam. Actual owner canonical worker, only a
    // returned immutable candidate. No request/pending/history/CAS changes.
    j1::ContentLease previewRemovalForHReview(const j1::Request& req)const{
        if(!onOwner()||poisoned_||!active_||pending_||!validKey(req.key)||!req.key.id||
           req.baseTransaction!=field_->read()->transaction()||
           active_->id.content.job==UINT64_MAX||active_->id.content.geometryRevision==UINT64_MAX)return {};
        auto captured=field_->store_->captureForPreparation(field_->read());
        if(!captured)return {};
        auto result=work(*captured,req,origin_,active_->id.content.job+1,
            active_->id.content.geometryRevision+1,40*1024*1024,limits_);
        return result.code==Code::Ok?result.content:j1::ContentLease{};
    }
""").encode("utf-8"))
print("H_LOADED_MOUNT_EXACT_CP86_REVIEW_READY")
