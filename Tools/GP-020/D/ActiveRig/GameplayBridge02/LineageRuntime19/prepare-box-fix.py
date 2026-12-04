from pathlib import Path
import hashlib,json,difflib,subprocess,tempfile,shutil,re,collections
r=Path(r'D:\PWGT\RIG-CP31-LINEAGE-RUNTIME-19')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPrepareUE.h'
def sha(b):return hashlib.sha256(b).hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
txraw=(r/'transaction.json').read_bytes();assert sha(txraw)=='6af54c5b69c20454862aa076f708b59965587e1673d53be579059428e31d2082'
tx=json.loads(txraw)
assert tx['state']=='RESTORED_SLOT_RELEASED' and (tx['source'],tx['trees'],tx['protected'],tx['saves'],tx['processes'])==(98,12,20,2,0)
rt=json.loads((r/'runtime-result.json').read_text(encoding='utf-8'))
assert rt['F9']==1 and rt['exit']==0 and rt['processDrain']['status']=='CLEAR'
assert rt['mesh'].endswith('gap=MESH_GATE_PASS') and 'bodies=23 joints=22' in rt['marker']
assert rt['policy'].endswith('gap=XZ_BODY_hand_l_SHAPE_0:XZ_UNSUPPORTED_NATIVE_LEAF_OR_SCALE')
log=(r/'disposable-run/GP-010-B/roles/standalone/1/UE.log').read_bytes()
assert sha(log)=='3b2ac32700258b9a7e3602163a919bb927e298d1315a3d099399d569d640c34e'
lines=log.decode('utf-8-sig').splitlines()
keys=('D2_INITIAL_FIXTURE status=0','D2_WRITER_OBSERVATION accepted=1','GP020D32_DOMAIN_ORIGIN','GP020D32_COMMON frame=1 ','GP020_RIG_MESH17 native_frame=','GP020_RIG_PREP02 native_frame=','GP020_RIG_POLICY15 app_frame=','GP020_RIG_PREP02_CAP ','GP020_RIG_PREP02_BODY ','GP020_RIG_PREP02_SHAPE ','GP020_RIG_PREP02_JOINT ','GP020_RIG_PREP02_MASS ')
rows=[dict(line=i+1,text=l) for i,l in enumerate(lines) if any(k in l for k in keys)]
shapes=[x for x in rows if 'GP020_RIG_PREP02_SHAPE ' in x['text']]
bodies=[x for x in rows if 'GP020_RIG_PREP02_BODY ' in x['text']]
joints=[x for x in rows if 'GP020_RIG_PREP02_JOINT ' in x['text']]
assert (len(shapes),len(bodies),len(joints))==(23,23,22)
types=collections.Counter(re.search(r'type=(\d+) implicit=(\d+)',x['text']).groups() for x in shapes)
assert types=={('3','3'):19,('2','1'):2,('2','4'):2}
filters=collections.Counter(re.search(r'simulation=(\d+) query=(\d+) filter_valid=(\d+) sim_filter_valid=(\d+) channel=(\d+) block=(\w+) overlap=(\w+)',x['text']).groups() for x in shapes)
assert filters=={('1','1','1','1','5','fffffffffff6bee3','0000000000000000'):23}
hand=next(x for x in shapes if 'bone=hand_l index=0 ' in x['text'])
assert 'type=2 implicit=1 ' in hand['text']
raw=(r/'Stage'/rel).read_bytes()
assert sha(raw)=='d86ad2130cd50c0c5eb085709ed37470e6cb88618ff3622eb1d6b52c2baffcec'
assert blob(raw)=='5effc06be2e9f7a3f5c9f07d8942b773cb8f3f51'
s=raw.decode();new=s
def rep(a,b):
 global new
 assert new.count(a)==1,a[:150]
 new=new.replace(a,b,1)
rep('#include "Chaos/Capsule.h"','#include "Chaos/Capsule.h"\n#include "Chaos/Box.h"')
rep('TArray<FVector2D> CoreCm; // exact projected point/segment core, relative to COM','TArray<FVector2D> CoreCm; // projected point/segment/CCW convex core, relative to COM')
rep('// Native geometry is already in actor-local space including wrappers.',r'''// Exact convex hull of projected native box core vertices. No invented
// extents or radius; reject degenerate/numerically unresolved polygons.
inline bool BoxCoreHull(TArray<FVector2D>& P){
    if(P.Num()!=8)return false;
    P.Sort([](const FVector2D& A,const FVector2D& B){return A.X<B.X||(A.X==B.X&&A.Y<B.Y);});
    TArray<FVector2D> Unique;
    for(const auto& V:P)if(Unique.IsEmpty()||Unique.Last()!=V)Unique.Add(V);
    if(Unique.Num()<3)return false;
    auto Cross=[](const FVector2D& A,const FVector2D& B,const FVector2D& C){
        return (B.X-A.X)*(C.Y-A.Y)-(B.Y-A.Y)*(C.X-A.X);
    };
    TArray<FVector2D> Lower,Upper;
    auto Push=[&](TArray<FVector2D>& H,const FVector2D& V){
        while(H.Num()>=2){
            const double Turn=Cross(H[H.Num()-2],H.Last(),V);
            if(!FMath::IsFinite(Turn))return false;
            if(Turn>0)break;
            H.Pop(EAllowShrinking::No);
        }
        H.Add(V);return true;
    };
    for(const auto& V:Unique)if(!Push(Lower,V))return false;
    for(int32 I=Unique.Num()-1;I>=0;--I)if(!Push(Upper,Unique[I]))return false;
    if(Lower.Num()<2||Upper.Num()<2)return false;
    Lower.Pop(EAllowShrinking::No);Upper.Pop(EAllowShrinking::No);
    Lower.Append(Upper);
    if(Lower.Num()<3||Lower.Num()>8)return false;
    for(int32 I=0;I<Lower.Num();++I){
        const double Turn=Cross(Lower[I],Lower[(I+1)%Lower.Num()],Lower[(I+2)%Lower.Num()]);
        if(!FMath::IsFinite(Turn)||Turn<=0)return false;
    }
    P=MoveTemp(Lower);return true;
}
// Native geometry is already in actor-local space including wrappers.''')
rep('    TArray<FVector> Points;\n    if(const auto* S=Leaf->GetObject<Chaos::FSphere>()){','    TArray<FVector> Points;bool bBox=false;\n    if(const auto* S=Leaf->GetObject<Chaos::FSphere>()){')
rep('''    }else return Fail(TEXT("XZ_UNSUPPORTED_NATIVE_LEAF_OR_SCALE"));
    if(!FMath::IsFinite(Out.RadiusCm)||Out.RadiusCm<=0)return Fail(TEXT("XZ_INVALID_NATIVE_RADIUS"));''',r'''    }else if(const auto* B=Leaf->GetObject<Chaos::TBox<Chaos::FReal,3>>()){
        // CP32 hand_l: actual Chaos Box, not a generic bounding box.
        // TBox::SupportCore uses the actual inward margin on each face.
        // Orthogonal projection commutes with the spherical margin:
        // hull of projected core corners, swept by the native margin.
        bBox=true;Out.RadiusCm=B->GetMarginf();
        const FVector Min(B->Min()),Max(B->Max());
        if(!Finite(Min)||!Finite(Max)||!FMath::IsFinite(Out.RadiusCm)||Out.RadiusCm<0||
           Max.X-Min.X<=2*Out.RadiusCm||Max.Y-Min.Y<=2*Out.RadiusCm||Max.Z-Min.Z<=2*Out.RadiusCm)
            return Fail(TEXT("XZ_INVALID_OR_DEGENERATE_BOX_CORE"));
        for(int32 X=-1;X<=1;X+=2)for(int32 Y=-1;Y<=1;Y+=2)for(int32 Z=-1;Z<=1;Z+=2){
            int32 Vertex=INDEX_NONE;
            const auto Point=B->SupportCore(Chaos::FVec3(X,Y,Z),Out.RadiusCm,nullptr,Vertex);
            if(Vertex<0||Vertex>=8)return Fail(TEXT("XZ_BOX_CORE_VERTEX"));
            Points.Add(FVector(Point));
        }
    }else return Fail(TEXT("XZ_UNSUPPORTED_NATIVE_LEAF_OR_SCALE"));
    if(!FMath::IsFinite(Out.RadiusCm)||Out.RadiusCm<0||(!bBox&&Out.RadiusCm==0))
        return Fail(TEXT("XZ_INVALID_NATIVE_RADIUS"));''')
rep('    if(Out.CoreCm.Num()==2&&Out.CoreCm[0]==Out.CoreCm[1])Out.CoreCm.SetNum(1);','    if(bBox){if(!BoxCoreHull(Out.CoreCm))return Fail(TEXT("XZ_BOX_PROJECTED_CORE_DEGENERATE"));}\n    else if(Out.CoreCm.Num()==2&&Out.CoreCm[0]==Out.CoreCm[1])Out.CoreCm.SetNum(1);')
# Preserve complete pipeline outside the projection. No native solver or owner change.
assert new[new.index('struct FShapeRow{'):]==s[s.index('struct FShapeRow{'):]
after=new.encode();out=r/'RigPrepareUE-box-projection.h';out.open('xb').write(after)
patch=(f'diff --git a/{rel} b/{rel}\nindex {blob(raw)}..{blob(after)} 100644\n'+''.join(difflib.unified_diff(s.splitlines(keepends=True),new.splitlines(keepends=True),fromfile='a/'+rel,tofile='b/'+rel))).encode()
target=r/'CP31-native-box-projection.patch';target.open('xb').write(patch)
git=shutil.which('git');assert git
with tempfile.TemporaryDirectory(prefix='check-',dir=r) as td:
 f=Path(td)/rel;f.parent.mkdir(parents=True);f.write_bytes(raw)
 for args in (['--check'],[],['--reverse','--check']):
  subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(target)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==after
 subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(target)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==raw
engine=Path(r'D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Source\Runtime')
pins={}
for n,terms in [
 ('Experimental/Chaos/Public/Chaos/ImplicitObjectType.h',('Box,','Capsule,','Transformed,')),
 ('Experimental/Chaos/Public/Chaos/Box.h',('Axis-aligned box collision geometry','GetMarginf()','SupportCore(const','return AABB.SupportCore(Direction, InMargin, OutSupportDelta, VertexIndex);')),
 ('Experimental/ChaosCore/Public/Chaos/AABB.h',('Support vertex in the specified direction','ChosenPt[Axis] = MMin[Axis] + InMargin;','ChosenPt[Axis] = MMax[Axis] - InMargin;')),
 ('PhysicsCore/Private/ChaosEngineInterface.cpp',('GetInnerGeometryChecked<Chaos::TBox<Chaos::FReal, 3>>(Geom)','new Chaos::TBox<Chaos::FReal,3>')),
 ('Experimental/Chaos/Public/Chaos/ImplicitObject.h',('virtual FRealSingle GetMarginf() const','T_DERIVED::StaticType() == Type'))]:
 b=(engine/n).read_bytes();src=b.decode('utf-8-sig').splitlines();hits={}
 for term in terms:
  hits[term]=[i+1 for i,l in enumerate(src) if term in l];assert hits[term],term
 pins[n]={'sha256':sha(b),'lines':hits}
# Runtime proof is the actual complete rows, with exact line numbers, not an
# assumed success of the new code or a claim that transformed leaves are boxes.
proof={'status':'SOURCE_APPLY_REVERSE_PASS','compile':'NOT_RUN','runtime':'NOT_RUN','target':rel,'beforeSHA256':sha(raw),'beforeBlob':blob(raw),'afterSHA256':sha(after),'afterBlob':blob(after),'patchSHA256':sha(patch),'patchBlob':blob(patch),'patchBytes':len(patch),'postimageBytes':len(after),'runtimeWitness':{'logSHA256':sha(log),'transactionSHA256':sha(txraw),'counts':{'bodies':len(bodies),'joints':len(joints),'shapes':len(shapes)},'types':[{'shapeType':k[0],'implicitType':k[1],'count':v} for k,v in types.items()],'filters':[{'fields':list(k),'count':v} for k,v in filters.items()],'hand_l':hand,'firstGap':rt['policy'].split('gap=',1)[1]},'engineSources':pins,'scope':'typed box core projection only; material, effective active pair and transfer still unresolved'}
(r/'box-fix-proof.json').open('x',encoding='utf-8').write(json.dumps(proof,indent=2))
(r/'native-witness.json').open('x',encoding='utf-8').write(json.dumps({'logSHA256':sha(log),'lineCount':len(lines),'rows':rows},indent=2))
print(json.dumps(proof,ensure_ascii=False),flush=True)
