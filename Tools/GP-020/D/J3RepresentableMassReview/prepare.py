# CP84: isolated changed-risk review, NOT a change to queued CP82.
from pathlib import Path
import subprocess,sys
tools=Path("Tools/GP-020/D")
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
p=tools/"J3AttachedNativePilot/prepare.py"
if subprocess.check_output(["git","hash-object",str(p)],text=True).strip()!="4abf91828e80232522d0c52ff3bed9db6646c2ee":raise SystemExit("CP82 pin")
subprocess.check_call([sys.executable,str(p),*sys.argv[1:]])
p=base/"GP020Topology/AuthorityReceipt32.h";s=p.read_text(encoding="utf-8")
old="        return b;\n    }\npublic:\n    // Called after the completed common tick"
if s.count(old)!=1:raise SystemExit("body receipt anchor")
# The baseline target compiles the exact old behavior only to demonstrate
# the defect. Never include the diagnostic preprocessor condition in a
# deployable patch. The reviewed default is strict.
s=s.replace(old,"""#if !defined(PWG_CP84_BASELINE_OBSERVATION_ONLY)
        // The current receipt only carries uniform centered primitive
        // geometry and mass. Reject unrepresented mass properties for ALL
        // bodies, including locked capsules and nominally passive rigs.
        const auto actual=b2Body_GetMassData(r.body);
        if(!std::isfinite(actual.center.x)||!std::isfinite(actual.center.y)||
           std::hypot(actual.center.x,actual.center.y)>1e-5f||
           !std::isfinite(actual.mass)||!std::isfinite(actual.rotationalInertia))return {};
        if(type==b2_staticBody){
            if(actual.mass!=0||actual.rotationalInertia!=0)return {};
        }else if(b.lock){
            // Pinned b2UpdateBodyMassData explicitly zeros the inertia
            // of fixed-rotation bodies, independently of their shape.
            if(!(actual.mass>0)||actual.rotationalInertia!=0)return {};
        }else{
            // Reconstruct from the exact SERIALIZED dimensions, not density
            // or custom shape state omitted by the existing FrozenDomain.
            b2MassData unit{};
            if(b.shape==Shape::Box){
                const auto g=b2MakeBox(b.half.x*.01f,b.half.z*.01f);unit=b2ComputePolygonMass(&g,1.f);
            }else if(b.shape==Shape::Circle){
                const b2Circle g{{0,0},b.half.x*.01f};unit=b2ComputeCircleMass(&g,1.f);
            }else if(b.shape==Shape::Capsule){
                const auto h=(b.half.z-b.half.x)*.01f;
                const b2Capsule g{{0,-h},{0,h},b.half.x*.01f};unit=b2ComputeCapsuleMass(&g,1.f);
            }else return {};
            if(!std::isfinite(unit.mass)||!(unit.mass>0)||!std::isfinite(unit.rotationalInertia)||
               !(unit.rotationalInertia>0)||!(actual.mass>0))return {};
            const double expected=double(unit.rotationalInertia)*actual.mass/unit.mass;
            // Relative numerical margin only; not a new physics tuning or
            // production COM/inertia allowance. Never change actual mass.
            if(!(expected>0)||!std::isfinite(expected)||
               std::abs(double(actual.rotationalInertia)-expected)>std::max(1e-7,expected*2e-5))return {};
        }
#endif
        return b;
    }
public:
    // Called after the completed common tick""")
p.write_bytes(s.encode("utf-8"))
print("CP84_EXACT_MASS_REPRESENTABILITY_REVIEW_READY")
