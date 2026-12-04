from pathlib import Path
import hashlib,json,shutil,difflib,subprocess,stat
r=Path(r'D:\PWGT\P3PACE01');base=Path(r'D:\PWGT\P3NP13101')
root='Plugins/AST_PWGv3/Source/AST_PWGv3/'
pub=root+'Public/';pri=root+'Private/Physics2D/'
paths={'wire':pub+'PWGv3J3Transport.h','auth':pri+'GP020Terrain/J3AuthorityUE.h','window':pri+'GP020Terrain/J3TransferWindow32.h','client':pri+'GP020D32/Runtime32.inl','helper':pub+'WorldField/J3InitialPacing32.h'}
def sha(b):return hashlib.sha256(b).hexdigest()
def pin(b):return dict(bytes=len(b),sha256=sha(b),gitBlob=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest())
def inv(p):return {x.relative_to(p).as_posix():sha(x.read_bytes()) for x in p.rglob('*') if x.is_file()}
assert {p.name for p in r.iterdir()}=={'prepare.py'}
m=json.loads((base/'stage-manifest.json').read_bytes());assert sha((base/'stage-manifest.json').read_bytes())=='8bd52c96e62ab7aa4e283cead6ded4521e85e70a122fa6185e6c9f14a87cfc99'
original=inv(base/'Stage');assert len(original)==111 and all(m['inputs'][k]==v for k,v in original.items())
expected={'wire':'603eb339aa022fe9ddac26f6e4f2680ff9dd48eccf0de39ec1004b69e1030b21','auth':'e2d2eafced470f573f7998bede6c4753a390113c0458fbc1dd013ec30e04e81c','window':'c7648a2956f5924385958e88f7db0df83aa2056b9a8ccea0a6e642712a98acdf','client':'6290f203d9ffd9e9634944421bad798d195de0bce3812704e5423fa17e773f5e'}
for k,h in expected.items():assert original[paths[k]]==h
assert paths['helper'] not in original
shutil.copytree(base/'Stage',r/'Stage')
before={k:(r/'Stage'/v).read_bytes() for k,v in paths.items() if k!='helper'};after={}
def edit(k,replacements):
 b=before[k];s=b.decode('utf-8');eol='\r\n' if '\r\n' in s else '\n'
 for a,z in replacements:
  a=a.replace('\n',eol);z=z.replace('\n',eol);assert s.count(a)==1,(k,a)
  s=s.replace(a,z)
 after[k]=s.encode('utf-8')
after['helper']=b'''// Initial attached TX1 only: envelope bounds and credit admission.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>
#include <span>
namespace pwg::j3pace {
inline constexpr int32_t Slice=512, LogicalHeader=81, MaxLogical=LogicalHeader+16*1024+8192;
inline constexpr int64_t RpcMarginBits=512, MoverReserveBits=3072;
inline bool scope(bool attached,bool prepared,bool reset,int64_t serial,int64_t tx) noexcept {
    return attached&&!prepared&&!reset&&serial==1&&tx==1;
}
inline bool shape(int32_t total,int32_t offset,int32_t bytes) noexcept {
    return total>=LogicalHeader&&total<=MaxLogical&&offset>=0&&offset<total&&offset%Slice==0&&
        bytes==std::min(Slice,total-offset);
}
// Measure the real envelope serializer; reserve the complete maximum single
// packet charge, including transport overhead, rather than assuming byte count
// alone is sufficient. No positive J3 debt is permitted. Margins are pilot
// admission policy, not a measured guarantee about all Mover traffic.
inline bool budget(bool ready,int64_t queued,int64_t buffered,int64_t measured,
                   int64_t maxBunch,int64_t maxPacketBytes,int64_t packetOverhead) noexcept {
    if(!ready||queued>=0||queued<INT32_MIN||buffered<0||buffered>128||
       measured<=0||measured>8192||maxBunch<=0||maxBunch>65536||
       maxPacketBytes<=0||maxPacketBytes>8192||packetOverhead<0||packetOverhead>1024)return false;
    if(measured+RpcMarginBits+buffered>maxBunch)return false;
    const int64_t packetCharge=(maxPacketBytes+packetOverhead)*8;
    return measured+RpcMarginBits+buffered<=packetCharge&&
        -queued>=buffered+packetCharge+MoverReserveBits;
}
struct Key {
    int32_t world=0,epoch=0,recipient=0,generation=0,total=0;
    int64_t serial=0,tx=0;
    uint16_t index=0,count=0;
    std::array<uint8_t,32> digest{};
    bool operator==(const Key&)const=default;
    bool valid()const noexcept {
        return world>0&&epoch>0&&recipient>0&&generation>0&&serial==1&&tx==1&&total>0&&total<=1024*1024&&
            count>0&&count<=64&&index<count&&std::any_of(digest.begin(),digest.end(),[](auto b){return b!=0;});
    }
};
enum class Status {Reject,Pending,Complete};
class Assembly {
    std::optional<Key> key_;
    int32_t total_=0;
    std::vector<uint8_t> bytes_;
public:
    bool active()const noexcept{return key_.has_value();}
    Status push(const Key& key,int32_t total,int32_t offset,std::span<const uint8_t> bytes) {
        if(!key.valid()||bytes.size()>size_t(Slice)||!shape(total,offset,int32_t(bytes.size())))return Status::Reject;
        if(!key_){
            if(offset)return Status::Reject;
            try{bytes_.reserve(size_t(total));}catch(...){return Status::Reject;}
            key_=key;total_=total;
        }
        if(*key_!=key||total_!=total||size_t(offset)!=bytes_.size())return Status::Reject;
        bytes_.insert(bytes_.end(),bytes.begin(),bytes.end());
        return bytes_.size()==size_t(total_)?Status::Complete:Status::Pending;
    }
    std::optional<std::vector<uint8_t>> take(){
        if(!key_||bytes_.size()!=size_t(total_))return {};
        key_.reset();total_=0;auto out=std::move(bytes_);bytes_.clear();return out;
    }
};
} // namespace pwg::j3pace
'''
edit('window', [('    std::optional<uint16_t> next()noexcept{\n        if(!count_||sent_==count_||sent_-acked_>=FieldWindow)return {};\n        return sent_++;\n    }','    std::optional<uint16_t> peek()const noexcept{\n        if(!count_||sent_==count_||sent_-acked_>=FieldWindow)return {};\n        return sent_;\n    }\n    std::optional<uint16_t> next()noexcept{\n        auto i=peek();if(i)++sent_;return i;\n    }')])
edit('wire',[
('#include "CoreMinimal.h"\n','#include "CoreMinimal.h"\n#include "WorldField/J3InitialPacing32.h"\n'),
('    static constexpr uint8 PartVersion=3;\n    bool CutoverValid','    static constexpr uint8 PartVersion=3, InitialFragmentVersion=4;\n    // v4 is a transport envelope over one exact v3 logical part. No new field/NP schema.\n    UPROPERTY() int32 FragmentTotal=0;\n    UPROPERTY() int32 FragmentOffset=0;\n    bool IsInitialFragment()const{return FragmentTotal!=0;}\n    bool CutoverValid'),
('    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){\n        bOutSuccess=false;\n        if(Ar.IsSaving()&&(!HeaderValid(Payload.Num())||Digest.Num()!=32||!CutoverValid(Cutover.Num())))return false;\n        uint32 Magic=Ar.IsSaving()?PartMagic:0;uint8 Version=Ar.IsSaving()?PartVersion:0;\n        Ar<<Magic<<Version;\n        if(Ar.IsError()||Magic!=PartMagic||Version!=PartVersion){Ar.SetError();return false;}\n        Ar<<World<<Epoch<<Recipient<<Generation<<Serial<<Transaction<<Total<<Index<<Count;\n        uint16 N=Ar.IsSaving()?uint16(Payload.Num()):0,K=Ar.IsSaving()?uint16(Cutover.Num()):0;Ar<<N<<K;', '''    bool FragmentValid(int32 N)const{
        using namespace pwg::j3pace;
        if(Serial!=1||Transaction!=1||Total<=0||Total>MaxMessage||Index>=Count||
           !shape(FragmentTotal,FragmentOffset,N))return false;
        const int32 Logical=FMath::Min(MaxPart,Total-int32(Index)*MaxPart);
        if(Logical<=0||!HeaderValid(Logical))return false;
        const int32 K=FragmentTotal-LogicalHeader-Logical;
        return CutoverValid(K);
    }
    pwg::j3pace::Key FragmentKey()const{
        pwg::j3pace::Key K;K.world=World;K.epoch=Epoch;K.recipient=Recipient;K.generation=Generation;
        K.serial=Serial;K.tx=Transaction;K.total=Total;K.index=Index;K.count=Count;
        if(Digest.Num()==32)std::copy_n(Digest.GetData(),32,K.digest.begin());return K;
    }
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
        bOutSuccess=false;
        if(Ar.IsSaving()&&(Digest.Num()!=32||(IsInitialFragment()?
            (!FragmentValid(Payload.Num())||!Cutover.IsEmpty()):
            (FragmentOffset!=0||!HeaderValid(Payload.Num())||!CutoverValid(Cutover.Num())))))return false;
        uint32 Magic=Ar.IsSaving()?PartMagic:0;uint8 Version=Ar.IsSaving()?(IsInitialFragment()?InitialFragmentVersion:PartVersion):0;
        Ar<<Magic<<Version;
        if(Ar.IsError()||Magic!=PartMagic||(Version!=PartVersion&&Version!=InitialFragmentVersion)){Ar.SetError();return false;}
        Ar<<World<<Epoch<<Recipient<<Generation<<Serial<<Transaction<<Total<<Index<<Count;
        if(Version==InitialFragmentVersion){
            uint16 N=Ar.IsSaving()?uint16(Payload.Num()):0;
            Ar<<FragmentTotal<<FragmentOffset<<N;
            if(Ar.IsError()||!FragmentValid(N)){Ar.SetError();return false;}
            if(Ar.IsLoading()){Digest.SetNumUninitialized(32);Payload.SetNumUninitialized(N);Cutover.Reset();}
            Ar.Serialize(Digest.GetData(),32);Ar.Serialize(Payload.GetData(),N);
            bOutSuccess=!Ar.IsError();return bOutSuccess;
        }
        if(Ar.IsLoading()){FragmentTotal=0;FragmentOffset=0;}
        uint16 N=Ar.IsSaving()?uint16(Payload.Num()):0,K=Ar.IsSaving()?uint16(Cutover.Num()):0;Ar<<N<<K;''')])
edit('auth',[
('#include "J3PreparedClientUE.h"\n','#include "J3PreparedClientUE.h"\n#include "Serialization/MemoryWriter.h"\n#include "Serialization/BitWriter.h"\n#include "CoreGlobals.h"\n'),
('    d32::terrain::j3::TransferWindow Window;\n','    d32::terrain::j3::TransferWindow Window;\n    bool bPacedInitial=false;\n    TArray<uint8> InitialWire;\n    int32 InitialOffset=0;\n    uint64 LastInitialSendFrame=MAX_uint64;\n'),
('    void ClearTransfer(){Payload.clear();Cutover.clear();SentTx=0;Count=0;Window.retire();}','    void ClearTransfer(){Payload.clear();Cutover.clear();SentTx=0;Count=0;Window.retire();bPacedInitial=false;InitialWire.Reset();InitialOffset=0;}'),
('            SentTx=int64(id.nextTx);++Serial;\n','            SentTx=int64(id.nextTx);++Serial;\n            bPacedInitial=initialPacked&&pwg::j3pace::scope(attached,bool(PreparedOffer),bResetProof,Serial,SentTx);\n'),
('        while(auto Index=Window.next()){\n            FPWGv3J3Part P;', '        auto MakePart=[&](uint16 Index){\n            FPWGv3J3Part P;'),
('P.Serial=Serial;P.Transaction=SentTx;P.Total=int32(Payload.size());P.Index=*Index;P.Count=Count;', 'P.Serial=Serial;P.Transaction=SentTx;P.Total=int32(Payload.size());P.Index=Index;P.Count=Count;'),
('const size_t offset=size_t(*Index)*FPWGv3J3Part::MaxPart;', 'const size_t offset=size_t(Index)*FPWGv3J3Part::MaxPart;'),
('            if(*Index==0)P.Cutover.Append(Cutover.data(),int32(Cutover.size()));\n            if(!P.HeaderValid(P.Payload.Num())||!P.CutoverValid(P.Cutover.Num()))return false;\n            PC->ClientJ3Part(P);\n        }', '''            if(Index==0)P.Cutover.Append(Cutover.data(),int32(Cutover.size()));
            return P;
        };
        if(bPacedInitial){
            using namespace pwg::j3pace;
            if(!IsInGameThread())return false;
            if(LastInitialSendFrame==GFrameCounter)return true;
            const auto Index=Window.peek();if(!Index)return true;
            if(InitialWire.IsEmpty()){
                auto P=MakePart(*Index);bool Ok=false;
                FMemoryWriter Writer(InitialWire);
                if(!P.NetSerialize(Writer,nullptr,Ok)||!Ok||Writer.IsError()||
                   InitialWire.Num()!=LogicalHeader+P.Payload.Num()+P.Cutover.Num())return false;
                InitialOffset=0;
            }
            FPWGv3J3Part F;
            F.World=Admission.World;F.Epoch=Admission.Epoch;F.Recipient=Admission.Recipient;F.Generation=Member().Generation;
            F.Serial=Serial;F.Transaction=SentTx;F.Total=int32(Payload.size());F.Index=*Index;F.Count=Count;
            F.Digest.Append(Digest.data(),int32(Digest.size()));
            F.FragmentTotal=InitialWire.Num();F.FragmentOffset=InitialOffset;
            const int32 N=FMath::Min(int32(Slice),F.FragmentTotal-InitialOffset);
            if(!F.FragmentValid(N))return false;
            F.Payload.Append(InitialWire.GetData()+InitialOffset,N);
            FBitWriter Measure(0,true);bool Ok=false;
            if(!F.NetSerialize(Measure,nullptr,Ok)||!Ok||Measure.IsError())return false;
            const auto* Conn=PC->GetNetConnection();
            if(!Conn||Conn->IsClosingOrClosed()||Conn->GetConnectionState()!=USOCK_Open)return false;
            const int64 Bits=Measure.GetNumBits();
            const int64 Queued=Conn->QueuedBits,Buffered=Conn->SendBuffer.GetNumBits();
            if(!budget(Conn->IsNetReady(),Queued,Buffered,Bits,Conn->GetMaxSingleBunchSizeBits(),Conn->MaxPacket,Conn->PacketOverhead))
                return true; // no window credit/offset/ready change on defer
            const bool Last=InitialOffset+N==F.FragmentTotal;
            if(Last&&Window.next()!=Index)return false; // original logical ACK only after entire part
            LastInitialSendFrame=GFrameCounter;
            InitialOffset+=N;
            UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_PACE_SEND serial=%lld part=%d offset=%d bytes=%d total=%d frame=%llu serialized_bits=%lld queued=%lld buffered=%lld packet_bound_bits=%lld reserve_bits=%lld"),
                Serial,int32(*Index),F.FragmentOffset,N,F.FragmentTotal,(unsigned long long)GFrameCounter,
                (long long)Bits,(long long)Queued,(long long)Buffered,
                (long long)(int64(Conn->MaxPacket+Conn->PacketOverhead)*8),(long long)MoverReserveBits);
            PC->ClientJ3Part(F);
            if(Last){InitialWire.Reset();InitialOffset=0;}
            return true;
        }
        while(auto Index=Window.next()){
            auto P=MakePart(*Index);
            if(!P.HeaderValid(P.Payload.Num())||!P.CutoverValid(P.Cutover.Num()))return false;
            PC->ClientJ3Part(P);
        }''')])
# MemoryReader included before Runtime32.inl via J3AuthorityUE.h; add there explicitly.
after['auth']=after['auth'].replace(b'#include "Serialization/MemoryWriter.h"',b'#include "Serialization/MemoryWriter.h"\n#include "Serialization/MemoryReader.h"') if b'\r\n' not in after['auth'] else after['auth'].replace(b'#include "Serialization/MemoryWriter.h"\r\n',b'#include "Serialization/MemoryWriter.h"\r\n#include "Serialization/MemoryReader.h"\r\n')
edit('client',[
('    FGuid ResetId;\n    TOptional<FPWGv3J3ResetResumePoint> ResetContinuation;', '    FGuid ResetId;\n    pwg::j3pace::Assembly InitialParts;\n    uint16 InitialNextPart=0;\n    TOptional<FPWGv3J3ResetResumePoint> ResetContinuation;'),
('    bool Part(APWGv3SandboxController& PC,const FPWGv3J3Part& P){\n        namespace C=d32::terrain::j3;', '''    bool Part(APWGv3SandboxController& PC,const FPWGv3J3Part& P){
        using namespace pwg::j3pace;
        const bool Initial=scope(bool(AttachedOffer),bool(PreparedContract)||bPreparedPairCommitted,ResetId.IsValid(),P.Serial,P.Transaction);
        if(!P.IsInitialFragment())return !Initial&&!InitialParts.active()&&PartWhole(PC,P);
        const auto& M=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        if(!Initial||Owner.Get()!=&PC||!CurrentRoster()||!Replica||!Replica->Healthy()||
           P.World!=Admission.World||P.Epoch!=Admission.Epoch||P.Recipient!=M.Player||P.Generation!=M.Generation||
           P.Digest.Num()!=32||!P.Cutover.IsEmpty()||!P.FragmentValid(P.Payload.Num()))return false;
        if(RequestedResyncSerial==1)return true; // retired initial fragments drain, no ACK
        if(P.Index!=InitialNextPart)return false;
        const auto K=P.FragmentKey();
        const auto Status=InitialParts.push(K,P.FragmentTotal,P.FragmentOffset,
            std::span<const uint8_t>(P.Payload.GetData(),size_t(P.Payload.Num())));
        if(Status==pwg::j3pace::Status::Reject)return false;
        if(Status==pwg::j3pace::Status::Pending)return true;
        auto Whole=InitialParts.take();if(!Whole)return false;
        TArray<uint8> Wire;Wire.Append(Whole->data(),int32(Whole->size()));
        FMemoryReader Reader(Wire);FPWGv3J3Part Logical;bool Ok=false;
        if(!Logical.NetSerialize(Reader,nullptr,Ok)||!Ok||Reader.IsError()||
           Reader.Tell()!=Wire.Num()||Logical.IsInitialFragment()||Logical.FragmentKey()!=K)return false;
        UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_PACE_REASSEMBLED serial=%lld part=%d bytes=%d payload=%d cutover=%d"),
            Logical.Serial,int32(Logical.Index),Wire.Num(),Logical.Payload.Num(),Logical.Cutover.Num());
        ++InitialNextPart;
        return PartWhole(PC,Logical); // existing digest, exact Cutover, ACK, install gates
    }
    bool PartWhole(APWGv3SandboxController& PC,const FPWGv3J3Part& P){
        namespace C=d32::terrain::j3;''')])
# Preserve original stage and generate exact reversible patch. New header is a new path.
changes={}
for k,v in paths.items():
 dst=r/'Stage'/v;dst.parent.mkdir(parents=True,exist_ok=True)
 if k!='helper':
  pre=r/'Preimage'/v;pre.parent.mkdir(parents=True,exist_ok=True);pre.write_bytes(before[k])
 dst.write_bytes(after[k]);changes[v]=dict(before=pin(before[k]) if k in before else 'ABSENT',after=pin(after[k]))
patch=b''
for k,v in paths.items():
 a=before.get(k,b'');z=after[k]
 patch+=b''.join(difflib.diff_bytes(difflib.unified_diff,a.splitlines(keepends=True),z.splitlines(keepends=True),fromfile=('a/'+v if k in before else '/dev/null').encode(),tofile=('b/'+v).encode(),n=3))
(r/'pacing.patch').write_bytes(patch)
# Validate forward/reverse against complete source stage, leave candidate applied.
def apply(args):
 z=subprocess.run(['git','-c','core.autocrlf=false','apply','--whitespace=nowarn',*args,str(r/'pacing.patch')],cwd=r/'Stage',capture_output=True,text=True,timeout=10)
 assert z.returncode==0,(args,z.stdout,z.stderr)
post=inv(r/'Stage');assert len(post)==112 and set(k for k in post if post[k]!=original.get(k))==set(changes)
apply(['--reverse','--check']);apply(['--reverse']);assert inv(r/'Stage')==original
apply(['--check']);apply([]);assert inv(r/'Stage')==post and inv(base/'Stage')==original
proof=dict(baseManifestSHA256=sha((base/'stage-manifest.json').read_bytes()),changes=changes,patch=pin(patch),stageFiles=len(post),unchanged=107,applyReverseExact=True,baseUnchanged=True,build='NOT_RUN',runtime='NOT_RUN',inputs=post)
(r/'stage-proof.json').write_text(json.dumps(proof,indent=2)+'\n')
print(json.dumps({k:v for k,v in proof.items() if k!='inputs'}),flush=True)
