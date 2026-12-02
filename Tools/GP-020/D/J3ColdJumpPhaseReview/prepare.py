# CP95 diagnostic phase hypothesis, ONLY isolated portable experiment.
# Reuses exact CP94B scenario/readbacks. No native candidate, no admission.
from pathlib import Path
import subprocess,sys
tools=Path("Tools/GP-020/D")
def git(*args):
    return subprocess.check_output(["git",*map(str,args)],text=True).strip()
def require(p,expected):
    got=git("hash-object",p)
    if got!=expected:raise SystemExit(f"pin mismatch {p} {got} {expected}")
p=tools/"J3ColdRideReview/prepare.py"
require(p,"8fa9d471b281125b30bbbf41c8df43566da86197")
subprocess.check_call([sys.executable,str(p),*sys.argv[1:]])
p=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/World32.h")
require(p,"a1d62880b497253977cd883639b62934ff04c734")
s=p.read_text(encoding="utf-8")
def once(a,b):
    global s
    if s.count(a)!=1:raise SystemExit("phase anchor mismatch "+a)
    s=s.replace(a,b)
once("        if(!cold)for(auto& i:intents){jump(i);i.jumpHeld=i.jumpCm>0;}","""        // EXPERIMENT: warm dynamic-supported rising edge uses the same
        // first completed real microstep boundary as the cold path. No
        // synthetic contact, zero-dt step, extra tick or forced velocity.
        // Old static-support/non-jump path untouched. Only test fixture.
        std::vector<Key> deferred;
        if(!cold)for(auto& in:intents){
            if(in.jumpCm>0&&!in.jumpHeld){
                auto s=support(nativeBody(in.pawn));
                if(B2_IS_NON_NULL(s.body)&&b2Body_GetType(s.body)==b2_dynamicBody){
                    deferred.push_back(in.pawn);continue;
                }
            }
            jump(in);in.jumpHeld=in.jumpCm>0;
        }
        auto waiting=[&](const Intent& in){return std::find(deferred.begin(),deferred.end(),in.pawn)!=deferred.end();};""")
once("            for(auto& in:intents){auto t=traction(in,(1.f/60)/refresh);if(samples)samples->push_back(t);}","""            for(auto& in:intents){
                if(i==0&&waiting(in))continue; // do not apply warm support braking before deferred jump
                auto t=traction(in,(1.f/60)/refresh);if(samples)samples->push_back(t);
            }""")
once("            if(cold&&i==0)for(auto& in:intents){jump(in);in.jumpHeld=in.jumpCm>0;}","""            if(i==0)for(auto& in:intents)if(cold||waiting(in)){jump(in);in.jumpHeld=in.jumpCm>0;}""")
p.write_bytes(s.encode("utf-8"))
print("CP95_EXPERIMENT_WORLD "+git("hash-object",p))
p=Path(sys.argv[1])/"generated/cold_ride.cpp";s=p.read_text(encoding="utf-8")
once("    // Compare measured error, no invented network SLA.","""    // Preregistered comparison against measured exact R03 CP94B baseline,
    // not a product SLA. No pass claimed unless actual jump and correction
    // tests also pass. Report residual rather than assert perfect parity.
    const float baselinePayload=role==0?56.043f:56.1302f;
    const float baselinePawn=role==0?.418596f:.417816f;
    const float baselineBob=role==0?.168333f:.170725f;
    const float reactionError=std::abs(predBob.v.z-authBob.v.z);
    std::cout<<"CP95_PHASE_COMPARISON role="<<role
        <<" reaction_before_cmps="<<baselinePayload<<" reaction_after_cmps="<<reactionError
        <<" pawn_pos_before_cm="<<baselinePawn<<" pawn_pos_after_cm="<<pawnError
        <<" payload_pos_before_cm="<<baselineBob<<" payload_pos_after_cm="<<bobError<<std::endl;
    check("matched microstep hypothesis reduces actual reaction and position error",
          reactionError<baselinePayload&&pawnError<baselinePawn&&bobError<baselineBob);
    // Compare measured error, no invented network SLA.""")
once("CP94B_COLD_RIDE_RESULT roles=","CP95_COLD_RIDE_RESULT roles=")
p.write_bytes(s.encode("utf-8"))
