from pathlib import Path as P
import hashlib,json,difflib,subprocess,re,shutil
r=P(r'D:\PWGT\RIG-CP55-PLANAR-01')
cp=P(r'D:\PWGT\RIG-NATIVE-READY-01')
base=cp/'Stage'
prefix='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/'
rel=prefix+'RigPrepareUE.h';newrel=prefix+'RigDesignedPlanar32.h'
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def pin(b):return dict(sha256=hashlib.sha256(b).hexdigest(),gitBlob=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest(),bytes=len(b))
def inv(root):return {f.relative_to(root).as_posix():pin(f.read_bytes()) for f in root.rglob('*') if f.is_file()}
assert sha(cp/'handoff.json')=='0442b43b4b2c52f176cc827c2fbf6cd5dd7347ba6bb068549a95e1588a557cd2'
old=json.loads((cp/'handoff.json').read_text(encoding='utf-8'))['inputs'];assert len(old)==111 and inv(base)==old
assert sha(r/'capture.json')=='bfbd30cbc7dcadf5238fa6a5f4abf60c139a71805f16c72dead42ce1dba352e0'
b=(base/rel).read_bytes();assert sha(base/rel)=='1fb805c5d0061b4913b525642260de370d1e6bc66922fe76a4b8ed04344aa8b4'
h=(r/'RigDesignedPlanar32.h').read_bytes();s=b.decode()
def rep(a,z):
 global s
 assert s.count(a)==1,a[:100]
 s=s.replace(a,z,1)
rep('#include "RigPolicy32.h"','#include "RigPolicy32.h"\n#include "RigDesignedPlanar32.h"')
a='inline void Emit(const FPrepared& P){'
adapter='''// DEC001/B: separate explicit designed profile preflight. Existing capture
// has already validated original asset/instance/constraint identities.
// Never turn this value plan into a PT witness, active permit or owner change.
inline d32::p3::designedSP::Result BuildDesignedSPPlan01(const FPrepared& P){
    using namespace d32::p3::designedSP;
    Result Reject;Reject.gap="DESIGNED_CAPTURE_BINDING";
    if(!IsInGameThread()||!P.bCapsuleObserved||!P.bMassProjectionReady||
       P.Capsule.owner!=d32::p3::Owner::Capsule||!P.PolicyDraft.IsSet())return Reject;
    const auto& D=P.PolicyDraft.GetValue().Descriptor;
    if(D.Stamp!=P.Capsule.stamp||D.Capsule!=P.Capsule.capsule||
       D.Pawn!=P.Pawn||D.Mesh!=P.Mesh||D.World!=P.World||
       D.NativeFrame!=P.NativeFrame||D.Bodies.Num()!=23||D.Joints.Num()!=22)return Reject;
    std::array<BodyInput,23> Bodies{};
    std::array<JointInput,22> Joints{};
    for(int32 I=0;I<23;++I){
        const auto& B=D.Bodies[I];
        Bodies[I]={B.AssetIndex,TCHAR_TO_UTF8(*B.Bone.ToString()),{B.CenterCm.X*.01,B.CenterCm.Y*.01},
            B.MassKg,B.InertiaKgM2,B.bKinematicAtCapture};
    }
    for(int32 I=0;I<22;++I){
        const auto& J=D.Joints[I];
        const int32 A=D.Bodies.IndexOfByPredicate([&](const FXZBody& B){return B.Bone==J.Child;});
        const int32 B=D.Bodies.IndexOfByPredicate([&](const FXZBody& V){return V.Bone==J.Parent;});
        Joints[I]={J.AssetIndex,TCHAR_TO_UTF8(*J.Name.ToString()),A,B,
            {J.LocalAnchorA.X*.01,J.LocalAnchorA.Y*.01},{J.LocalAnchorB.X*.01,J.LocalAnchorB.Y*.01},J.SourceLimits.IsSet()};
    }
    const auto& C=P.CapsulePose;
    return build({{double(C.p.x)*.01,double(C.p.z)*.01},{double(C.v.x)*.01,double(C.v.z)*.01},
                  P.Capsule.mass,C.angle,C.omega},Bodies,Joints);
}
inline void EmitDesignedSPPlan01(const FPrepared& P){
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDesignedSPPlan01")))return;
    const auto R=BuildDesignedSPPlan01(P);
    UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_DESIGNED_SP01 app_frame=%llu revision=%llu valid=%d first_index=%d gap=%s bodies=%d joints=%d mass_kg=%.17g mass_scale=%.17g max_anchor_m=%.17g momentum_x=%.17g momentum_z=%.17g angular_about_capsule=%.17g self_collision=0 terrain_only_design=1 drives=0 admission=0 owner_changed=0"),
        (unsigned long long)P.BoundaryTick,(unsigned long long)P.BoundaryRevision,int32(R.ok),R.index,UTF8_TO_TCHAR(R.gap),
        R.ok?23:0,R.ok?22:0,R.plan.mass,R.plan.scale,R.plan.maxResidual,R.plan.momentum.x,R.plan.momentum.z,R.plan.angularMomentum);
}
'''
rep(a,adapter+a)
a='        P.NativeFrame,Frame,P.MassKg,*P.COM.ToString(),*P.LinearMomentumKgCmS.ToString());\n}\n}'
rep(a,'        P.NativeFrame,Frame,P.MassKg,*P.COM.ToString(),*P.LinearMomentumKgCmS.ToString());\n    EmitDesignedSPPlan01(P);\n}\n}')
post=s.encode()
def diff(path,pre,after):
 return 'diff --git a/'+path+' b/'+path+'\n'+('new file mode 100644\n' if pre is None else '')+''.join(difflib.unified_diff([] if pre is None else pre.decode().splitlines(True),after.decode().splitlines(True),fromfile='/dev/null' if pre is None else 'a/'+path,tofile='b/'+path,n=3))
patch=r/'CP55-designed-SP-plan01.patch';patch.write_bytes((diff(rel,b,post)+diff(newrel,None,h)).encode())
stage=r/'Stage';assert not stage.exists() and newrel not in old
shutil.copytree(base,stage)
def apply(*args):
 z=subprocess.run(['git','-c','core.autocrlf=false','apply',*args,str(patch)],cwd=stage,capture_output=True,timeout=10)
 assert z.returncode==0,(args,z.stderr.decode(errors='replace'))
apply('--check');apply()
new=inv(stage);assert len(new)==112 and new[rel]==pin(post) and new[newrel]==pin(h) and {k for k in old if old[k]!=new[k]}=={rel}
apply('--reverse','--check');apply('--reverse');assert inv(stage)==old
apply();assert inv(stage)==new and inv(base)==old
# Exact original functions untouched; separate opt-in only.
for start,end in [('inline TOptional<FXZRevoluteGeometry> MapRevoluteGeometry','struct FXZPolicyDraft'),('inline bool WitnessQuietSolver27','struct FBodyRow'),('inline d32::p3::DisabledRigReceipt ProbeDisabledAtOwner','// Exactly one bounded packet')]:
 pre=b.decode();assert pre[pre.index(start):pre.index(end,pre.index(start))]==s[s.index(start):s.index(end,s.index(start))]
# Export a portable C++ fixture from actual recorded body/joint positions.
cap=json.loads((r/'capture.json').read_text(encoding='utf-8'))
def vec(v):return '{'+','.join(repr(float(x)) for x in v)+'}'
bodyrows=',\n'.join('    {'+str(x['id'])+',"'+x['bone']+'",'+vec(x['centerM'])+','+repr(x['mass'])+','+repr(x['inertia'])+','+('true' if x['kinematic'] else 'false')+'}' for x in cap['bodies'])
jointrows=',\n'.join('    {'+str(x['id'])+',"'+x['name']+'",'+str(x['a'])+','+str(x['b'])+','+vec(x['localA'])+','+vec(x['localB'])+',true}' for x in cap['joints'])
c=cap['capsule']
fixture='const std::array<BodyInput,23> capturedBodies={{\n'+bodyrows+'\n}};\nconst std::array<JointInput,22> capturedJoints={{\n'+jointrows+'\n}};\nconst CapsuleInput capturedCapsule={'+vec([float(c['x_cm'])*.01,float(c['z_cm'])*.01])+','+vec([float(c['vx_cm_s'])*.01,float(c['vz_cm_s'])*.01])+','+c['mass_kg']+',0,0};\n'
(r/'capture.inc').write_bytes(fixture.encode())
proof=dict(status='CP55_DESIGNED_PROFILE_DELTA_READY',parent='2453a44fbfe181d7f383d23e94ef7aef17678a17',decision='111159ac60b19dbef18546171330a7019179b1fb',patch=pin(patch.read_bytes()),header=pin(h),adapterPre=pin(b),adapterPost=pin(post),baseInputs=old,inputs=new,stage=str(stage),sourceBytes=sum(x['bytes'] for x in new.values()),capture=pin((r/'capture.json').read_bytes()),fixture=pin(fixture.encode()),oldMapperExact=True,PTExact=True,disabledProbeExact=True,partAStageUnchanged=True,buildStarted=False,activeEntry=False,slotReserved=False)
(r/'proof.json').write_bytes((json.dumps(proof,indent=2)+'\n').encode())
print('PATCH',json.dumps(proof['patch']),'HEADER',json.dumps(proof['header']),'ADAPTER',json.dumps(proof['adapterPost']))
print('PROOF',sha(r/'proof.json'),'FIXTURE',sha(r/'capture.inc'),'STAGE',len(new),proof['sourceBytes'])
print(fixture)
