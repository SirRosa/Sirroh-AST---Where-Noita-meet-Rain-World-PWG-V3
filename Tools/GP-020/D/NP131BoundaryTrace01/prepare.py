from pathlib import Path
import hashlib,json,difflib,subprocess
r=Path(r'D:\PWGT\GP020-NP131-RESUME-01')
a=Path(r'D:\PWGT\RIG-CP42-CHAOS-LINK-NATIVE-30')
b=Path(r'D:\PWGT\RIG-CP45-SP-ADMISSION-NATIVE-31')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3PlanarMode.cpp'
dyn=rel.replace('PWGv3PlanarMode.cpp','PWGv3DynamicPlayground.cpp')
def sha(x):return hashlib.sha256(x).hexdigest()
def pin(x):return dict(bytes=len(x),sha256=sha(x),gitBlob=hashlib.sha1(b'blob '+str(len(x)).encode()+b'\0'+x).hexdigest())
assert sha((a/'candidate-manifest.json').read_bytes())=='fd8a0132179920d3688b898a26a273d87a443e59ffe216f79bf317fd83b412f6'
assert sha((b/'candidate-manifest.json').read_bytes())=='e7108dfe99b765863e0572beebd7500bc094302389c823ce5f4ecea5dc555654'
assert sha((a/'Stage'/dyn).read_bytes())=='01021bdaa38fdfe5ee1c9d0e3058f68114d370802fa6336aa2337b9b2c05eb1c'
assert sha((b/'Stage'/dyn).read_bytes())=='ff0bf8033c636ba60ac42d16f41259eddd1ce8ef52d70710c3bf19bab01280ef'
before=(b/'Stage'/rel).read_bytes()
assert before==(a/'Stage'/rel).read_bytes() and sha(before)=='2a9bf19fbc125f0988694c2b4ee64d1743f9a3d5e3f738c961289ab59b269e78'
# Full source stage identity (no copies of other source or output trees).
def stage(root):
 return {p.relative_to(root/'Stage').as_posix():sha(p.read_bytes()) for p in (root/'Stage').rglob('*') if p.is_file()}
aa,bb=stage(a),stage(b)
assert set(aa)==set(bb) and len(aa)==111
changed=[n for n in aa if aa[n]!=bb[n]]
assert changed==[dyn],changed
assert not (r/'ApplyCheck').exists()
s=before.decode('utf-8')
eol='\r\n' if '\r\n' in s else '\n'
assert '\r' not in s.replace('\r\n','')
def replace(old,new):
 global s
 old=old.replace('\n',eol);new=new.replace('\n',eol)
 assert s.count(old)==1,old
 s=s.replace(old,new)
replace('#include "NetworkPredictionWorldManager.h"\n','#include "NetworkPredictionWorldManager.h"\n#include "NetworkPredictionTrace.h"\n#include "Engine/PackageMapClient.h"\n#include "Engine/NetConnection.h"\n#include "Misc/Crc.h"\n#include "ProfilingDebugging/MiscTrace.h"\n')
replace('FArchive& Archive;const FPWGv3D32SyncState& State;const bool& Success;','FArchive& Archive;const FPWGv3D32SyncState& State;const bool& Success;UPackageMap* PackageMap;')
replace('FArchiveTrace(FArchive& A,const FPWGv3D32SyncState& S,const bool& B):Archive(A),State(S),Success(B){','FArchiveTrace(FArchive& A,const FPWGv3D32SyncState& S,const bool& B,UPackageMap* M):Archive(A),State(S),Success(B),PackageMap(M){')
replace('                (long long)Archive.Tell(),FPlatformTime::Seconds());\n        }\n        ~FArchiveTrace(){Mark(TEXT("exit"),true);}\n    } Trace(Ar,*this,bOutSuccess);','''                (long long)Archive.Tell(),FPlatformTime::Seconds());
#if PWGV3_WITH_BOX2D32
            // Match the native NetRecv trace on the same thread; do not infer
            // ServerFrame from the project seed Frame or the global latest_sp.
            if(Serial<=64&&Archive.IsLoading()&&State.ProtocolVersion==5&&State.bAuthorityBundle&&
               IsInGameThread()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3NP131BoundaryTrace"))&&
               (ReadSuccess||FCString::Strcmp(Phase,TEXT("header"))==0)){
                auto* PC=Cast<UPackageMapClient>(PackageMap);
                auto* Conn=PC?PC->GetConnection():nullptr;
                auto* World=Conn?Conn->GetWorld():nullptr;
                const auto* NP=World&&World->GetNetMode()==NM_Client?World->GetSubsystem<UNetworkPredictionWorldManager>():nullptr;
                const auto* T=NP?&NP->GetFixedTickState():nullptr;
                const bool bAccepted=ReadSuccess&&Success&&!Archive.IsError();
                const uint32 Crc=bAccepted&&State.J3Topology.Num()>0?
                    FCrc::MemCrc32(State.J3Topology.GetData(),State.J3Topology.Num()):0;
                const int32 To=T?T->Interpolation.ToFrame:INDEX_NONE;
                const int32 AP=T?T->Interpolation.LatestRecvFrameAP:INDEX_NONE;
                const int32 SP=T?T->Interpolation.LatestRecvFrameSP:INDEX_NONE;
                const int32 Pending=T?T->PendingFrame:INDEX_NONE;
                const int32 Offset=T?T->Offset:INDEX_NONE;
                UE_LOG(LogPWGv3Physics2D,Display,TEXT("J3H_NP131_RX seq=%u exit=%d accepted=%d world_valid=%d to=%d latest_ap=%d latest_sp=%d pending=%d offset=%d epoch=%d geometry=%d own=%d seed_frame=%d origin=%d revision=%d raw=%d crc=%u"),
                    Serial,int32(ReadSuccess),int32(bAccepted),int32(T!=nullptr),To,AP,SP,Pending,Offset,
                    State.Epoch,State.GeometryRevision,State.OwnId,State.Frame,State.NativeOrigin,State.Revision,
                    bAccepted?State.J3Topology.Num():0,Crc);
                TRACE_BOOKMARK(TEXT("J3H_NP131_RX seq=%u exit=%d accepted=%d world_valid=%d to=%d ap=%d sp=%d own=%d seed=%d epoch=%d origin=%d crc=%u"),
                    Serial,int32(ReadSuccess),int32(bAccepted),int32(T!=nullptr),To,AP,SP,
                    State.OwnId,State.Frame,State.Epoch,State.NativeOrigin,Crc);
            }
#endif
        }
        ~FArchiveTrace(){Mark(TEXT("exit"),true);}
    } Trace(Ar,*this,bOutSuccess,Map);''')
replace('void FPWGv3D32SyncState::Interpolate(const FMoverDataStructBase& From,const FMoverDataStructBase& To,float Pct){\n    *this=static_cast<const FPWGv3D32SyncState&>(Pct<.5f?From:To);\n}', '''void FPWGv3D32SyncState::Interpolate(const FMoverDataStructBase& From,const FMoverDataStructBase& To,float Pct){
#if PWGV3_WITH_BOX2D32
    // Actual source states BEFORE the unchanged nearest-sample assignment.
    // The native simulation scope associates these with the Mover instance.
    if(IsInGameThread()&&APWGv3DynamicPlayground::J3AttachedRequested()&&
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3PhaseTrace"))&&
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3NP131BoundaryTrace"))){
        const auto& A=static_cast<const FPWGv3D32SyncState&>(From);
        const auto& B=static_cast<const FPWGv3D32SyncState&>(To);
        if((A.ProtocolVersion==5&&A.bAuthorityBundle)||(B.ProtocolVersion==5&&B.bAuthorityBundle)){
            static uint32 Samples=0; // GT only; bounded, no state writes
            if(Samples<96){
                const uint32 Seq=++Samples;
                const uint32 AC=A.J3Topology.Num()>0?FCrc::MemCrc32(A.J3Topology.GetData(),A.J3Topology.Num()):0;
                const uint32 BC=B.J3Topology.Num()>0?FCrc::MemCrc32(B.J3Topology.GetData(),B.J3Topology.Num()):0;
                UE_LOG(LogPWGv3Physics2D,Display,TEXT("J3H_NP131_PAIR seq=%u pick_to=%d a_protocol=%u a_auth=%d a_epoch=%d a_geometry=%d a_own=%d a_seed=%d a_origin=%d a_revision=%d a_crc=%u b_protocol=%u b_auth=%d b_epoch=%d b_geometry=%d b_own=%d b_seed=%d b_origin=%d b_revision=%d b_crc=%u"),
                    Seq,int32(!(Pct<.5f)),uint32(A.ProtocolVersion),int32(A.bAuthorityBundle),A.Epoch,A.GeometryRevision,A.OwnId,A.Frame,A.NativeOrigin,A.Revision,AC,
                    uint32(B.ProtocolVersion),int32(B.bAuthorityBundle),B.Epoch,B.GeometryRevision,B.OwnId,B.Frame,B.NativeOrigin,B.Revision,BC);
                TRACE_BOOKMARK(TEXT("J3H_NP131_PAIR seq=%u pick_to=%d a_own=%d a_seed=%d a_epoch=%d a_crc=%u b_own=%d b_seed=%d b_epoch=%d b_crc=%u"),
                    Seq,int32(!(Pct<.5f)),A.OwnId,A.Frame,A.Epoch,AC,B.OwnId,B.Frame,B.Epoch,BC);
            }
        }
    }
#endif
    *this=static_cast<const FPWGv3D32SyncState&>(Pct<.5f?From:To);
}''')
after=s.encode('utf-8')
patch=''.join(difflib.unified_diff(before.decode('utf-8').splitlines(keepends=True),after.decode('utf-8').splitlines(keepends=True),fromfile='a/'+rel,tofile='b/'+rel,n=3)).encode('utf-8')
assert patch and before!=after
scratch=r/'ApplyCheck';p=scratch/rel;p.parent.mkdir(parents=True,exist_ok=False);p.write_bytes(before)
pfile=r/'NP131-boundary-trace.patch';pfile.write_bytes(patch)
# Git works in this new scratch only. No project repository operations.
for opts in (['--check'],[],['--reverse','--check'],['--reverse']):
 cp=subprocess.run(['git','-c','core.autocrlf=false','apply','--whitespace=nowarn',*opts,str(pfile)],cwd=scratch,capture_output=True,text=True,timeout=10)
 assert cp.returncode==0,(opts,cp.stdout,cp.stderr)
 if opts==[]:assert p.read_bytes()==after
assert p.read_bytes()==before
assert (a/'Stage'/rel).read_bytes()==(b/'Stage'/rel).read_bytes()==before and stage(a)==aa and stage(b)==bb
proof=dict(stageFiles=len(aa),stageDiff=changed,preimage=pin(before),postimage=pin(after),patch=pin(patch),path=rel,applyCheck=True,applyExact=True,reverseCheck=True,reverseExact=True,stageUnchanged=True,build='NOT_RUN',runtime='NOT_RUN')
(r/'proof.json').write_text(json.dumps(proof,indent=2)+'\n',encoding='utf-8')
print(json.dumps(proof),flush=True)
