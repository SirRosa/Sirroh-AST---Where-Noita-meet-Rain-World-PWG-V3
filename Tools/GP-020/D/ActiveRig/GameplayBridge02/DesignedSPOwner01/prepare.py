from pathlib import Path as P
import hashlib,json,difflib,subprocess,shutil
r=P(r'D:\PWGT\RIG-CP57-OWNERSHIP-01')
cp=P(r'D:\PWGT\RIG-CP55-PLANAR-01');base=cp/'Stage'
prefix='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/'
p3=prefix+'GP020P3/';d32=prefix+'GP020D32/'
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def pin(b):return dict(sha256=hashlib.sha256(b).hexdigest(),gitBlob=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest(),bytes=len(b))
def inv(root):return {f.relative_to(root).as_posix():pin(f.read_bytes()) for f in root.rglob('*') if f.is_file()}
assert sha(cp/'proof.json')=='672e42c44a4fddb7e70b003f45350f1f5080810c0976ef725bd32d4c4c28de12'
old=json.loads((cp/'proof.json').read_text(encoding='utf-8'))['inputs'];assert len(old)==112 and inv(base)==old
def rep(s,a,b):
 assert s.count(a)==1,a;return s.replace(a,b,1)
changes={}
for name in ['World32.h','Session32.h','Coordinator32.h']:
 rel=d32+name;s=(base/rel).read_bytes().decode()
 s=s.replace('namespace p3 { class RigBoundary;', 'namespace p3 { class RigBoundary; class DesignedRigBoundary;',1)
 assert 'class DesignedRigBoundary;' in s
 anchor='    friend class p3::RigBoundary; // offline same-world boundary candidate'
 s=rep(s,anchor,anchor+'\n    friend class p3::DesignedRigBoundary; // separate authored SP occupation; no legacy fixture changes')
 if name=='Session32.h':
  s=rep(s,'        bool pendingAttached=false;','        bool pendingAttached=false;\n        const p3::DesignedRigBoundary* designedOwner=nullptr; // dedicated SP only')
 changes[rel]=s.encode()
rel=p3+'RigPrepareUE.h';s=(base/rel).read_bytes().decode()
s=rep(s,'#include "RigDesignedPlanar32.h"','#include "RigDesignedPlanar32.h"\n#include "RigDesignedOwner32.h"')
a='inline void EmitDesignedSPPlan01(const FPrepared& P){'
adapter='''// Only a future verified SP owner lease can consume this input. No UE
// call to enter/recover here; old mapper, part A, and PT remain unchanged.
struct FDesignedSPNativeInput01{
    d32::p3::designedSP::CapsuleInput Capsule;
    std::array<d32::p3::designedSP::BodyInput,23> Bodies{};
    std::array<d32::p3::designedSP::JointInput,22> Joints{};
    std::array<d32::p3::DisabledRigBodyProbe,23> Shapes{};
    d32::p3::RigD32PolicySnapshot Domain;
};
inline TOptional<FDesignedSPNativeInput01> BuildDesignedSPNativeInput01(const FPrepared& P,const d32::World& Solver){
    using namespace d32::p3;
    if(!IsInGameThread()||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDesignedSPPlan01"))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigHandLQuad49"))||!BuildDesignedSPPlan01(P).ok)return {};
    const auto& Policy=P.PolicyDraft.GetValue();const auto& D=Policy.Descriptor;
    if(Policy.SourceMaterialsRead!=23||Policy.JointSourceRead!=22)return {};
    auto Actual=RigPolicyBoundary::read(Solver,P.Capsule);
    if(!Actual||Actual->stamp!=Policy.Domain.stamp||Actual->capsule!=Policy.Domain.capsule||
       Actual->highWater!=Policy.Domain.highWater||Actual->worldStateHash!=Policy.Domain.worldStateHash)return {};
    const auto id=Solver.nativeBody(P.Capsule.capsule);if(!b2Body_IsValid(id))return {};
    const auto c=b2Body_GetPosition(id),v=b2Body_GetLinearVelocity(id);
    FDesignedSPNativeInput01 Out;
    Out.Capsule={{c.x,c.y},{v.x,v.y},b2Body_GetMass(id),P.CapsulePose.angle,P.CapsulePose.omega};Out.Domain=*Actual;
    int32 Selected=0;
    for(int32 I=0;I<23;++I){
        const auto& B=D.Bodies[I];if(B.AssetIndex!=I||B.Shapes.Num()!=1)return {};
        const auto& S=B.Shapes[0];
        if(S.NativeIndex!=0||!S.SourceMaterial.IsSet()||S.CoreCm.Num()<1||S.CoreCm.Num()>8)return {};
        Out.Bodies[I]={B.AssetIndex,TCHAR_TO_UTF8(*B.Bone.ToString()),{B.CenterCm.X*.01,B.CenterCm.Y*.01},
            B.MassKg,B.InertiaKgM2,B.bKinematicAtCapture};
        auto& X=Out.Shapes[I];X.body=I;X.shape=S.NativeIndex;X.sourceHandle=S.SourceMaterial.GetValue().PackedHandle;
        X.center={float(B.CenterCm.X*.01),float(B.CenterCm.Y*.01)};X.count=S.CoreCm.Num();X.radius=float(S.RadiusCm*.01);
        for(int32 K=0;K<X.count;++K)X.core[K]={float(S.CoreCm[K].X*.01),float(S.CoreCm[K].Y*.01)};
        Selected+=int32(SelectHandLQuad49(true,B,S,X));
    }
    if(Selected!=1)return {};
    for(int32 I=0;I<22;++I){
        const auto& J=D.Joints[I];
        const int32 A=D.Bodies.IndexOfByPredicate([&](const FXZBody& B){return B.Bone==J.Child;});
        const int32 B=D.Bodies.IndexOfByPredicate([&](const FXZBody& V){return V.Bone==J.Parent;});
        Out.Joints[I]={J.AssetIndex,TCHAR_TO_UTF8(*J.Name.ToString()),A,B,
            {J.LocalAnchorA.X*.01,J.LocalAnchorA.Y*.01},{J.LocalAnchorB.X*.01,J.LocalAnchorB.Y*.01},J.SourceLimits.IsSet()};
    }
    if(!designedSP::build(Out.Capsule,Out.Bodies,Out.Joints).ok)return {};
    return Out;
}
'''
s=rep(s,a,adapter+a)
changes[rel]=s.encode()
newrel=p3+'RigDesignedOwner32.h';assert newrel not in old
changes[newrel]=(r/'RigDesignedOwner32.h').read_bytes()
def diff(path,pre,after):
 return 'diff --git a/'+path+' b/'+path+'\n'+('new file mode 100644\n' if pre is None else '')+''.join(difflib.unified_diff([] if pre is None else pre.decode().splitlines(True),after.decode().splitlines(True),fromfile='/dev/null' if pre is None else 'a/'+path,tofile='b/'+path,n=3))
patch=r/'CP56-designed-SP-owner01.patch';patch.write_bytes(''.join(diff(k,(base/k).read_bytes() if k in old else None,v) for k,v in changes.items()).encode())
stage=r/'Stage';assert not stage.exists()
shutil.copytree(base,stage)
def apply(*args):
 z=subprocess.run(['git','-c','core.autocrlf=false','apply',*args,str(patch)],cwd=stage,capture_output=True,timeout=10)
 assert z.returncode==0,(args,z.stderr.decode(errors='replace'))
apply('--check');apply()
new=inv(stage);assert len(new)==113 and {k for k in old if old[k]!=new[k]}==set(changes)-{newrel}
assert all(new[k]==pin(v) for k,v in changes.items())
apply('--reverse','--check');apply('--reverse');assert inv(stage)==old
apply();assert inv(stage)==new and inv(base)==old
# Exact portable dependencies for isolated CI; not the shared project.
portable=r/'portable'
names=[d32+x for x in ('World32.h','Session32.h','Coordinator32.h')]+[p3+x for x in ('RigPlan32.h','RigPolicy32.h','RigBoundary32.h','ActiveRig32.h','RigDesignedPlanar32.h','RigDesignedOwner32.h')]
for n in names:
 f=portable/n[len(prefix):];f.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(stage/n,f);assert pin(f.read_bytes())==new[n]
shutil.copy2(cp/'capture.inc',portable/'capture.inc')
assert sha(portable/'capture.inc')=='55d7dfce0bcd678632e4ac0ef9e74a940d040ec698b850ab3c0c305142ba60c2'
proof=dict(parent='8d41b5497bb626fd564dc0e8bfbbd6372df7d930',decision='111159ac60b19dbef18546171330a7019179b1fb',patch=pin(patch.read_bytes()),changes={k:dict(pre=old.get(k),post=new[k]) for k in changes},inputs=new,baseInputs=old,portable=inv(portable),stage=str(stage),stageFiles=len(new),stageBytes=sum(x['bytes'] for x in new.values()),applyReversePass=True,partAAndCP56Unchanged=True,UEStarted=False,slotReserved=False)
(r/'proof.json').write_bytes((json.dumps(proof,indent=2)+'\n').encode())
print('PATCH',json.dumps(proof['patch']),'PROOF',sha(r/'proof.json'),'STAGE',len(new),proof['stageBytes'])
print('CHANGES',json.dumps(proof['changes']))
print('PORTABLE',json.dumps(proof['portable']))
