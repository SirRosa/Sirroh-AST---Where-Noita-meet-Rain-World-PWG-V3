# Generate a proposal against exact MAIN CP D4; do not modify shared sources.
import difflib, subprocess, pathlib
ROOT=pathlib.Path(__file__).resolve().parents[2]
BASE="bab0cdc236b10dbc4810d9595c79fa573b9c5fc1"
PREFIX="Plugins/AST_PWGv3/Source/AST_PWGv3/"
patch=[]
def edit(name, changes):
    path=PREFIX+name
    raw=subprocess.check_output(["git","-C",str(ROOT),"show",BASE+":"+path])
    old=raw.decode("utf-8")
    crlf="\r\n" in old
    source=old.replace("\r\n","\n")
    for a,b,n in changes:
        if source.count(a)!=n: raise RuntimeError(f"{name}: expected {n}, found {source.count(a)} for {a[:100]}")
        source=source.replace(a,b)
    old_lines=old.splitlines(keepends=True)
    normalized=[line.replace("\r\n","\n") for line in old_lines]
    desired=source.splitlines(keepends=True)
    new_lines=[]
    for tag,i,j,k,l in difflib.SequenceMatcher(None,normalized,desired,autojunk=False).get_opcodes():
        if tag=="equal": new_lines.extend(old_lines[i:j])
        else:
            ending="\r\n" if (i<len(old_lines) and old_lines[i].endswith("\r\n")) or (i==len(old_lines) and crlf) else "\n"
            new_lines.extend(x.replace("\n",ending) for x in desired[k:l])
    patch.extend(difflib.unified_diff(old_lines,new_lines,"a/"+path,"b/"+path))
def one(a,b): return (a,b,1)
h="Public/PWGv3SandboxGameMode.h"
fields="\n".join(f"    UPROPERTY() uint64 W{i}=0;" for i in range(10))
struct="""// GP050 product admission only; legacy admission messages unchanged.
USTRUCT()
struct FPWGv3J3ProductOffer
{
    GENERATED_BODY()
"""+fields+"""
    UPROPERTY() uint16 Tail=0;
};
"""
edit(h,[
one("UCLASS()\nclass AST_PWGV3_API UPWGv3ProbeSaveGame",struct+"\nUCLASS()\nclass AST_PWGV3_API UPWGv3ProbeSaveGame"),
one("    UFUNCTION(Server, Reliable) void ServerJ3TraversalReady(int32 Epoch,uint8 Protocol);","    UFUNCTION(Server, Reliable) void ServerJ3TraversalReady(int32 Epoch,uint8 Protocol);\n    UFUNCTION(Client, Reliable) void ClientJ3ProductAdmission(const FPWGv3J3Admission& Admission,uint8 Protocol,const FPWGv3J3ProductOffer& Offer);\n    UFUNCTION(Server, Reliable) void ServerJ3ProductReady(int32 Epoch,uint8 Protocol,const FPWGv3J3ProductOffer& Offer);"),
one("    uint8 J3PendingTraversalProtocol=0;","    uint8 J3PendingTraversalProtocol=0;\n    TOptional<FPWGv3J3ProductOffer> J3PendingProductOffer;")])
edit("Private/Physics2D/PWGv3DynamicPlayground.h",[
one("struct FPWGv3GP050ToolRequest;","struct FPWGv3GP050ToolRequest;\nstruct FPWGv3J3ProductOffer;"),
one("    static bool TraversalNPRequested();","    static bool TraversalNPRequested();\n    static bool GP050ProductRequested();"),
one("const FPWGv3J3Admission& Admission,uint8 TraversalProtocol=0);","const FPWGv3J3Admission& Admission,uint8 TraversalProtocol=0,const FPWGv3J3ProductOffer* Product=nullptr);"),
one("bool J3Ready(APWGv3SandboxController& Controller,int32 Epoch,uint8 TraversalProtocol=0);","bool J3Ready(APWGv3SandboxController& Controller,int32 Epoch,uint8 TraversalProtocol=0,const FPWGv3J3ProductOffer* Product=nullptr);")])
edit("Private/Physics2D/PWGv3DynamicPlayground.cpp",[
one("bool APWGv3DynamicPlayground::TraversalNPRequested(){","bool APWGv3DynamicPlayground::GP050ProductRequested(){return FParse::Param(FCommandLine::Get(),TEXT(\"PWGv3GP050Product\"));}\nbool APWGv3DynamicPlayground::TraversalNPRequested(){"),
one("const FPWGv3J3Admission& Admission,uint8 TraversalProtocol){","const FPWGv3J3Admission& Admission,uint8 TraversalProtocol,const FPWGv3J3ProductOffer* Product){"),
one("if(J3AttachedRequested()||TraversalProtocol!=TraversalNPProtocolRequested())return false;","if(J3AttachedRequested()||TraversalProtocol!=TraversalNPProtocolRequested()||GP050ProductRequested()!=bool(Product))return false;"),
one("J3Client->TraversalProtocol==TraversalProtocol&&J3Client->CurrentRoster().has_value();","J3Client->TraversalProtocol==TraversalProtocol&&J3Client->MatchesProduct(Product)&&J3Client->CurrentRoster().has_value();"),
one("std::chrono::steady_clock::time_point{},TraversalProtocol);return true;","std::chrono::steady_clock::time_point{},TraversalProtocol,Product);return true;"),
one("::J3Ready(APWGv3SandboxController& Controller,int32 Epoch,uint8 TraversalProtocol){","::J3Ready(APWGv3SandboxController& Controller,int32 Epoch,uint8 TraversalProtocol,const FPWGv3J3ProductOffer* Product){"),
one("Physics->J3Peer->Ready(Controller,Epoch,TraversalProtocol);","Physics->J3Peer->Ready(Controller,Epoch,TraversalProtocol,Product);")])
edit("Private/PWGv3SandboxGameMode.cpp",[
one("void APWGv3SandboxController::ClientJ3TraversalAdmission_Implementation(const FPWGv3J3Admission& Admission,uint8 Protocol){","void APWGv3SandboxController::ClientJ3TraversalAdmission_Implementation(const FPWGv3J3Admission& Admission,uint8 Protocol){\n    if(APWGv3DynamicPlayground::GP050ProductRequested())return;"),
one("void APWGv3SandboxController::ServerJ3TraversalReady_Implementation(int32 Epoch,uint8 Protocol){","void APWGv3SandboxController::ServerJ3TraversalReady_Implementation(int32 Epoch,uint8 Protocol){\n    if(APWGv3DynamicPlayground::GP050ProductRequested())return;"),
one("void APWGv3SandboxController::ClientJ3TraversalDependency_Implementation", """void APWGv3SandboxController::ClientJ3ProductAdmission_Implementation(const FPWGv3J3Admission& Admission,uint8 Protocol,const FPWGv3J3ProductOffer& Offer){
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::GP050ProductRequested()||!APWGv3DynamicPlayground::TraversalNPRequested()||
       Protocol!=APWGv3DynamicPlayground::TraversalNPProtocolRequested()||!CanRunController(GetWorld())||!Admission.Valid())return;
    if(const auto* W=APWGv3DynamicPlayground::Find(GetWorld());W&&W->J3ResetBlocked())return;
    // One immutable offer per existing pending controller admission.
    if(J3PendingAdmission.IsSet())return;
    J3PendingTraversalProtocol=Protocol;J3PendingProductOffer=Offer;J3PendingAdmission=Admission;
}
void APWGv3SandboxController::ServerJ3ProductReady_Implementation(int32 Epoch,uint8 Protocol,const FPWGv3J3ProductOffer& Offer){
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::GP050ProductRequested()||!APWGv3DynamicPlayground::TraversalNPRequested()||
       Protocol!=APWGv3DynamicPlayground::TraversalNPProtocolRequested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3Ready(*this,Epoch,Protocol,&Offer);
}
void APWGv3SandboxController::ClientJ3TraversalDependency_Implementation"""),
("bJ3AdmissionAccepted=false;J3PendingAdmission.Reset();J3PendingAttached.Reset();","bJ3AdmissionAccepted=false;J3PendingAdmission.Reset();J3PendingAttached.Reset();J3PendingProductOffer.Reset();",2),
one("P->AcceptJ3Admission(*this,J3PendingAdmission.GetValue(),J3PendingTraversalProtocol)","P->AcceptJ3Admission(*this,J3PendingAdmission.GetValue(),J3PendingTraversalProtocol,J3PendingProductOffer.IsSet()?&J3PendingProductOffer.GetValue():nullptr)"),
one("if(J3PendingTraversalProtocol)ServerJ3TraversalReady(J3PendingAdmission.GetValue().Epoch,J3PendingTraversalProtocol);","if(J3PendingProductOffer.IsSet())ServerJ3ProductReady(J3PendingAdmission.GetValue().Epoch,J3PendingTraversalProtocol,J3PendingProductOffer.GetValue());\n            else if(J3PendingTraversalProtocol)ServerJ3TraversalReady(J3PendingAdmission.GetValue().Epoch,J3PendingTraversalProtocol);")])
edit("Private/Physics2D/GP020Terrain/J3AuthorityUE.h",[
one('#include "J3FixedProfile32.h"','#include "J3FixedProfile32.h"\n#include "J3GP050NegotiationUE.h"'),
one("    const FPWGv3J3Admission Admission;","    const FPWGv3J3Admission Admission;\n    const std::optional<d32::terrain::j3::gp050profile::Offer> ProductOffer;"),
one("std::shared_ptr<const d32::terrain::j3::ObjectAdmission> Objects={}):","std::shared_ptr<const d32::terrain::j3::ObjectAdmission> Objects={},std::optional<d32::terrain::j3::gp050profile::Offer> Product={}):"),
one("Admission(std::move(A)),Profile(Selected)","Admission(std::move(A)),ProductOffer(std::move(Product)),Profile(Selected)"),
one("if(!Admission.Valid()||!Owns(PC)||!d32::wire::validTraversalReceipt(Traversal)||","if(!Admission.Valid()||!Owns(PC)||!d32::wire::validTraversalReceipt(Traversal)||\n           (ProductOffer&&!ExpectedTraversalProtocol())||"),
one("bool Ready(APWGv3SandboxController& PC,int32 Epoch,uint8 Protocol=0){","bool Ready(APWGv3SandboxController& PC,int32 Epoch,uint8 Protocol=0,const FPWGv3J3ProductOffer* Product=nullptr){\n        if(bool(ProductOffer)!=bool(Product)||(Product&&PWGv3J3UE::DecodeGP050Offer(*Product)!=*ProductOffer))return false;"),
one("if(AttachedOffer)PC->ClientJ3AttachedAdmission(*AttachedOffer);","if(ProductOffer)PC->ClientJ3ProductAdmission(Admission,ExpectedTraversalProtocol(),PWGv3J3UE::EncodeGP050Offer(*ProductOffer));\n            else if(AttachedOffer)PC->ClientJ3AttachedAdmission(*AttachedOffer);"),
one("Codec::encode(B,kind,Active);","Codec::encode(B,kind,Active,bool(ProductOffer));")])
edit("Private/Physics2D/GP020D32/Runtime32.inl",[
one("if((ColdRequested&&!F5Requested)||(bF5ColdResume&&!ColdRequested))return false;","const bool ProductRequested=APWGv3DynamicPlayground::GP050ProductRequested();\n        if(ProductRequested&&(!F5Requested||ColdRequested||bF5ColdResume||!APWGv3DynamicPlayground::TraversalNPRequested()||!FParse::Param(FCommandLine::Get(),TEXT(\"PWGv3GP050Tool\"))))return false;\n        if((ColdRequested&&!F5Requested)||(bF5ColdResume&&!ColdRequested))return false;"),
one("F::a2::j3wire::Identity Identity{C,Registry,Epoch,Epoch,{{0,0},1,2},J1Active};","F::a2::j3wire::Identity Identity{C,Registry,Epoch,Epoch,{{0,0},1,2},J1Active,ProductRequested};"),
one("J3Peer=std::make_unique<PWGv3J3UE::FAuthorityPeer>(*Remote,A,d32::wire::Profile::Legacy,std::nullopt,J1Active,\n                    Mode,NativeObjectContract);","""std::optional<d32::terrain::j3::gp050profile::Offer> Product;
                if(APWGv3DynamicPlayground::GP050ProductRequested()){
                    if(!F5||!F5->ProductMode()||!Active->bound||!Active->bound->finalRoot)return false;
                    namespace F=pwg::field;namespace M=d32::terrain::j3::gp050profile;
                    const auto Root=Active->bound->finalRoot;
                    std::vector<F::Material> Materials;
                    for(const auto& Entry:Root->registry().materials())Materials.push_back(Entry.second);
                    auto Registry=F::Registry::create(std::move(Materials));
                    const F::a2::j3wire::Identity Identity{Root->config(),Registry,Epoch,Epoch,Active->bound->id.content.origin,J1Active,true};
                    Product=M::make(Identity,APWGv3DynamicPlayground::TraversalNPProtocolRequested(),F::a2::f5::format(Identity));
                    if(!Product)return false;
                }
                J3Peer=std::make_unique<PWGv3J3UE::FAuthorityPeer>(*Remote,A,d32::wire::Profile::Legacy,std::nullopt,J1Active,
                    Mode,NativeObjectContract,std::move(Product));"""),
one("    const uint8 TraversalProtocol;","    const uint8 TraversalProtocol;\n    std::optional<d32::terrain::j3::gp050profile::Offer> ProductOffer;\n    bool MatchesProduct(const FPWGv3J3ProductOffer* Offer)const{return bool(ProductOffer)==bool(Offer)&&(!Offer||PWGv3J3UE::DecodeGP050Offer(*Offer)==*ProductOffer);}"),
one("std::chrono::steady_clock::time_point Limit={},uint8 InTraversalProtocol=0):","std::chrono::steady_clock::time_point Limit={},uint8 InTraversalProtocol=0,const FPWGv3J3ProductOffer* Product=nullptr):"),
one("F::a2::j3wire::Identity Identity{Config,Registry,uint64_t(Admission.Epoch),uint64_t(Admission.Epoch),{{0,0},1,2},*Active};","""const bool ProductRequested=APWGv3DynamicPlayground::GP050ProductRequested();
        if(ProductRequested!=bool(Product))throw std::invalid_argument("GP050 product offer missing or unexpected");
        F::a2::j3wire::Identity Identity{Config,Registry,uint64_t(Admission.Epoch),uint64_t(Admission.Epoch),{{0,0},1,2},*Active,ProductRequested};
        if(Product){
            namespace M=d32::terrain::j3::gp050profile;
            const auto Bytes=PWGv3J3UE::DecodeGP050Offer(*Product);
            if(M::match(Identity,TraversalProtocol,F::a2::f5::format(Identity),Bytes)!=M::Result::Accepted)
                throw std::invalid_argument("GP050 product profile mismatch");
            ProductOffer=Bytes;
        }""")])
out=ROOT/"Tools/GP-050/D-M1-NativeIntegration.patch"
out.write_bytes("".join(patch).encode("utf-8"))
print(out, out.stat().st_size)
