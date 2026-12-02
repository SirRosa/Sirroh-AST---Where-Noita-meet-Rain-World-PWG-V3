# CP94B only disposable CI. Exact R03 plus test-only diagnostic accessors.
from pathlib import Path
import subprocess,sys
tools=Path("Tools/GP-020/D")
def git(*args):
    return subprocess.check_output(["git",*map(str,args)],text=True).strip()
def require(p,expected):
    got=git("hash-object",p)
    if got!=expected:raise SystemExit(f"pin mismatch {p} {got} {expected}")
p=tools/"J3CanonicalKeyReview/prepare.py"
require(p,"33772f81ccdd139a7880cfa17e125560d8142b62")
subprocess.check_call([sys.executable,str(p),*sys.argv[1:4]])
# Test-only readback of the existing actual Intent.jumpThisFrame. No
# altered solver commands, impulses, scheduling, snapshots or admission.
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
def instrument(rel,pin,anchor,addition):
    p=base/rel;require(p,pin)
    v=p.read_text(encoding="utf-8")
    if v.count(anchor)!=1:raise SystemExit("diagnostic anchor "+rel)
    p.write_bytes(v.replace(anchor,addition+anchor).encode("utf-8"))
    print("CP94B_DIAGNOSTIC_ROW "+rel+" "+git("hash-object",p))
instrument("GP020D32/World32.h","6357906eb5ac634d08b7764085a23b58b12c7d56",
    "    ContactView ground(Key k)const",
    "    bool reviewJumpApplied(Key k)const{auto i=std::find_if(intents.begin(),intents.end(),[&](const Intent& x){return x.pawn==k;});return !poisoned&&i!=intents.end()&&i->jumpThisFrame;}\n")
instrument("GP020Topology/JointedSeed32.h","58c82700f9aa8f707a2fe0a8d06afde9dc9fb138",
    "    ContactView ground(Key key)const",
    "    bool reviewJumpApplied(Key k)const{return !failed&&world->reviewJumpApplied(k);}\n")
instrument("GP020Terrain/J3ClientDomain32.h","93e4d41b9242f07f21c6a206d9012855f46fd866",
    "    ContactView ground(Key k,const Roster& roster,const InstalledField& installed)",
    "    bool reviewJumpApplied(Key k,const Roster& roster,const InstalledField& installed){return checkLocal(roster,installed)&&world_->reviewJumpApplied(k);}\n")
instrument("GP020Terrain/J3ReplicaDomain32.h","235c479cc81ed8db9c522b378ba8f0b33edd1f75",
    "    ContactView ground(Key key,const Roster& roster)",
    "    bool reviewJumpApplied(Key k,const Roster& roster){return !busy()&&healthy()&&npAuthorized()&&active_->reviewJumpApplied(k,roster,installed());}\n")

out=Path(sys.argv[1])/"generated"
s=(out/"fixture.h").read_text(encoding="utf-8")
def once(a,b):
    global s
    if s.count(a)!=1:raise SystemExit("fixture anchor mismatch "+a)
    s=s.replace(a,b)
once("bool hold=false)","bool hold=false,uint16_t overhead=60,float hostX=0,float clientX=400)")
once("for(int row:{2,60})","for(int row:{2,int(overhead)})")
once("w.capsule(k(1),{0,160}","w.capsule(k(1),{hostX,160}")
once("w.capsule(k(2),{400,160}","w.capsule(k(2),{clientX,160}")
(out/"support_fixture.h").write_bytes(s.encode("utf-8"))
peer=Path(sys.argv[4])
if git("-C",peer,"rev-parse","HEAD")!="9fa23e635ce89a3f8b0b73d8b88ee396c02ba6d9":raise SystemExit("H peer pin")
src=peer/"Tools/GP-020/D/HybridPendulum/RideReview/review.cpp"
require(src,"d48e73ab3d69af3332495a9656ab10d0b1750a72")
s=src.read_text(encoding="utf-8")
once('#include "J3FixedProfile32.h"','#include "J3FixedProfile32.h"\n#include "J3NPCompact32.h"')
a='    check("actual continuous moving support for 15 completed common ticks",longest>=15&&maxPointSpeed>1.f&&maxPointError<=.02f);'
once(a,a+"\n"+"    // Only the changed-risk seam: independently cold-reconstruct the actual\n    // supported state and compare first jump with existing warm authority.\n    // The setup is H-2's exact low-impact fixture, not a new H acceptance run.\n    auto capture=[&](){\n        auto r=h.registry();for(auto& m:r.members)m.lastCommand=h.w.tick();\n        return h.runtime->captureSelected(r,256+role,roster);\n    };\n    auto p=capture();auto raw=p?wire::encode(*p,P::Attached):std::nullopt;\n    auto packed=raw?c::npcompact::pack(*raw):std::nullopt;\n    auto decoded=packed?c::npcompact::unpack(*packed,raw->size()):std::nullopt;\n    check(\"actual supported moving authority receipt survives exact R03 compact path\",p&&raw&&decoded==raw);\n    auto before=h.w.ground(who);auto prePose=h.w.pose(who);auto preBob=h.w.pose(bob);\n    check(\"authority actually has loaded moving support and released jump\",\n          before.support==bob&&before.normalImpulse>0&&p->seed.members[role].last.jump==0);\n    using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;\n    auto bound=h.runtime->bundle()->bound;\n    auto snap=Codec::encode(bound,Kind::Snapshot);\n    f::a2::j3wire::Identity identity{bound->finalRoot->config(),reg,1,9,{{0,0},1,2}};\n    auto verified=snap?Codec::decode(*snap,identity,{},true):Codec::Decoded{};\n    auto replica=std::make_unique<c::ClientReplica>(256+role,std::make_unique<R>(std::make_unique<Mock>()),true,true,\n         contract.attached(),P::Attached,P::Attached);\n    check(\"independently installs actual canonical field and aligns cold current support receipt\",\n          verified.value&&replica->stage(verified.value,*decoded,roster)==j::Code::Pending&&\n          replica->pump(roster)==j::Code::Pending&&replica->pump(roster)==j::Code::Ok&&\n          replica->alignAuthority(*decoded,roster)&&replica->interactive());\n    auto cold=replica->ground(who,roster);\n    const auto at=h.w.tick();const auto hash=h.w.stateHash();\n    check(\"cold query makes no new contact or authority step\",!cold.support.id&&h.w.tick()==at&&h.w.stateHash()==hash&&replica->confirmedFrame()==at);\n    auto poseIn=[](const topology::Seed& s,Key k)->Pose{\n        auto p=std::find_if(s.bodies.begin(),s.bodies.end(),[&](const auto& x){return x.key==k;});\n        if(p==s.bodies.end())throw std::runtime_error(\"missing retained body\");\n        return p->pose;\n    };\n    auto distance=[](XZ a,XZ b){return std::hypot(a.x-b.x,a.z-b.z);};\n    Input jump{who,0,350.f,false};\n    // Same exact local command, remote member neutral. Existing cold first\n    // microstep must establish support before bounded jump (no extra dt).\n    check(\"cold client advances only one ordinary predicted tick\",replica->advance(jump,roster));\n    tick(0,350.f,false);\n    const auto* current=replica->gameplay(roster);\n    check(\"both real solvers completed same next frame\",current&&current->frame==at+1&&h.w.tick()==at+1);\n    auto predPawn=poseIn(*current,who),predBob=poseIn(*current,bob);\n    auto authPawn=h.w.pose(who),authBob=h.w.pose(bob);\n    const float predDeltaVz=predPawn.v.z-prePose.v.z,authDeltaVz=authPawn.v.z-prePose.v.z;\n    const auto predGround=replica->ground(who,roster),authGround=h.w.ground(who);\n    const float pawnError=distance(predPawn.p,authPawn.p),bobError=distance(predBob.p,authBob.p);\n    std::cout<<\"CP94_COLD_JUMP role=\"<<role<<\" initial_frame=\"<<at\n        <<\" cold_support=\"<<cold.support.id<<\" authority_support=\"<<before.support.id\n        <<\" predicted_delta_vz=\"<<predDeltaVz<<\" authority_delta_vz=\"<<authDeltaVz\n        <<\" predicted_payload_dvz=\"<<(predBob.v.z-preBob.v.z)<<\" authority_payload_dvz=\"<<(authBob.v.z-preBob.v.z)\n        <<\" pawn_error_cm=\"<<pawnError<<\" payload_error_cm=\"<<bobError\n        <<\" predicted_ground=\"<<predGround.support.id<<\" authority_ground=\"<<authGround.support.id<<std::endl;\n    check(\"actual first cold and warm authority jump impulse execution read back from existing Intent\",\n          replica->reviewJumpApplied(who,roster)&&h.w.reviewJumpApplied(who)&&std::isfinite(predDeltaVz)&&std::isfinite(authDeltaVz));\n    std::cout<<\"CP94B_REACTION_DIFFERENCE role=\"<<role<<\" payload_vz_error_cmps=\"<<std::abs(predBob.v.z-authBob.v.z)<<\" pawn_vz_error_cmps=\"<<std::abs(predPawn.v.z-authPawn.v.z)<<std::endl;\n    // Compare measured error, no invented network SLA. Restore exact initial\n    // retained seed and prove the same command reproduces the cold result.\n    check(\"restore initial retained state without extra tick\",replica->restore(at,p->geometry,roster)&&\n          !replica->ground(who,roster).support.id&&replica->confirmedFrame()==at);\n    check(\"cold replay is deterministic on same retained history\",replica->advance(jump,roster)&&\n          replica->gameplay(roster)&&distance(poseIn(*replica->gameplay(roster),who).p,predPawn.p)==0&&\n          distance(poseIn(*replica->gameplay(roster),bob).p,predBob.p)==0);\n    auto actual=capture();auto actualBytes=actual?wire::encode(*actual,P::Attached):std::nullopt;\n    check(\"actual next authority correction removes first-step divergence\",\n          actualBytes&&replica->alignAuthority(*actualBytes,roster)&&replica->confirmedFrame()==at+1&&\n          replica->gameplay(roster)&&distance(poseIn(*replica->gameplay(roster),who).p,authPawn.p)<.001f&&\n          distance(poseIn(*replica->gameplay(roster),bob).p,authBob.p)<.001f);\n    replica->closeMembership();\n    check(\"closed prediction owner cannot query or advance\",!replica->ground(who,roster).support.id&&!replica->advance(jump,roster));\n")
once("H_RIDE_RESULT roles=","CP94B_COLD_RIDE_RESULT roles=")
(out/"cold_ride.cpp").write_bytes(s.encode("utf-8"))
print("CP94_EXACT_H_RIDE_SETUP_AND_R03_READY")
