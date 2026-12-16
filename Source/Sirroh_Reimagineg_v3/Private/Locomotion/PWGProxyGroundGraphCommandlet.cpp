#include "PWGProxyGroundGraphCommandlet.h"
#if WITH_EDITOR
#include "Physics2D/PWGv3ProxyAnimationFloor.h"
#include "Animation/AnimBlueprint.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Self.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UObject/SavePackage.h"

namespace
{
constexpr TCHAR AssetPath[]=TEXT("/Game/Blueprints/SandboxCharacter_Mover_ABP.SandboxCharacter_Mover_ABP");
constexpr TCHAR GraphName[]=TEXT("Update_PropertiesFromCharacter");
const FGuid PriorId(0x9B1693E5,0x46E0C28D,0xC335BD9B,0xCEC4F40B);
const FGuid NextId(0x318C95F3,0x47A01962,0x175E8DAF,0x134F15EA);
const FGuid HelperId(0xAD207001,0x137A3E01,0xAB207001,0x00000001);
const FGuid SelfId(0xAD207001,0x137A3E01,0xAB207001,0x00000002);

UEdGraphNode* UniqueNode(UEdGraph& G,const FGuid& Id)
{
    UEdGraphNode* Result=nullptr;
    for(UEdGraphNode* N:G.Nodes)
    {
        if(N&&N->NodeGuid==Id)
        {
            if(Result)return nullptr;
            Result=N;
        }
    }
    return Result;
}
bool OnlyLink(const UEdGraphPin* A,const UEdGraphPin* B)
{
    return A&&B&&A->LinkedTo.Num()==1&&A->LinkedTo[0]==B&&B->LinkedTo.Num()==1&&B->LinkedTo[0]==A;
}
FString Edge(const UEdGraphPin& A,const UEdGraphPin& B)
{
    return A.GetOwningNode()->NodeGuid.ToString()+TEXT(":")+A.PinName.ToString()+TEXT("->")+
        B.GetOwningNode()->NodeGuid.ToString()+TEXT(":")+B.PinName.ToString();
}
TArray<FString> Edges(const UEdGraph& G)
{
    TArray<FString> Result;
    for(UEdGraphNode* N:G.Nodes)if(N)for(auto* P:N->Pins)
        if(P&&P->Direction==EGPD_Output)for(auto* Q:P->LinkedTo)if(Q)Result.Add(Edge(*P,*Q));
    Result.Sort();
    return Result;
}
bool Integrated(UEdGraph& G,UEdGraphNode* Prior,UEdGraphNode* Next,FName Function)
{
    auto* H=Cast<UK2Node_CallFunction>(UniqueNode(G,HelperId));
    auto* S=Cast<UK2Node_Self>(UniqueNode(G,SelfId));
    if(!Prior||!Next||!H||!S||G.Nodes.Num()!=8||
       H->GetTargetFunction()!=UPWGv3ProxyAnimationFloor::StaticClass()->FindFunctionByName(
           Function))return false;
    return OnlyLink(Prior->FindPin(UEdGraphSchema_K2::PN_Then),H->GetExecPin())&&
        OnlyLink(H->GetThenPin(),Next->FindPin(UEdGraphSchema_K2::PN_Execute))&&
        OnlyLink(S->FindPin(UEdGraphSchema_K2::PN_Self),H->FindPin(TEXT("Anim")));
}
int32 Failure(const TCHAR* Message)
{
    UE_LOG(LogTemp,Error,TEXT("GP050_PROXY_GRAPH_FAIL %s"),Message);
    return 1;
}
}
#endif

UPWGProxyGroundGraphCommandlet::UPWGProxyGroundGraphCommandlet()
{
    IsClient=false;
    IsServer=false;
    IsEditor=true;
    LogToConsole=true;
    ShowErrorCount=true;
}
int32 UPWGProxyGroundGraphCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    const bool Apply207=FParse::Param(*Params,TEXT("ApplyCP207"));
    const bool Verify207=FParse::Param(*Params,TEXT("VerifyCP207"));
    const bool Apply211=FParse::Param(*Params,TEXT("ApplyCP211"));
    const bool Verify211=FParse::Param(*Params,TEXT("VerifyCP211"));
    const bool Apply214=FParse::Param(*Params,TEXT("ApplyCP214"));
    const bool Verify214=FParse::Param(*Params,TEXT("VerifyCP214"));
    if(int32(Apply207)+int32(Verify207)+int32(Apply211)+int32(Verify211)+int32(Apply214)+int32(Verify214)!=1)return Failure(TEXT("choose exactly one explicit operation"));
    const bool Apply=Apply207||Apply211||Apply214;
    const bool Verify=!Apply;
    const bool Direction=Apply211||Verify211;
    const bool Location=Apply214||Verify214;
    const FName Function=Location?GET_FUNCTION_NAME_CHECKED(UPWGv3ProxyAnimationFloor,UpdateProxyGroundLocation):
        Direction?GET_FUNCTION_NAME_CHECKED(UPWGv3ProxyAnimationFloor,UpdateProxyDirectionalInput):GET_FUNCTION_NAME_CHECKED(UPWGv3ProxyAnimationFloor,UpdateProxyGroundNormal);
    const FString Filename=FPackageName::LongPackageNameToFilename(TEXT("/Game/Blueprints/SandboxCharacter_Mover_ABP"),FPackageName::GetAssetPackageExtension());
    if(Apply)
    {
        const FString Backup=FPaths::ProjectDir()/(Location?TEXT("Docs/Backups/GP050-MAIN13-CP214/SandboxCharacter_Mover_ABP.uasset"):
            Direction?TEXT("Docs/Backups/GP050-MAIN13-CP211/SandboxCharacter_Mover_ABP.uasset"):TEXT("Docs/Backups/GP050-MAIN13-CP207/SandboxCharacter_Mover_ABP.preimage.uasset"));
        TArray<uint8> A,B;
        if(!FFileHelper::LoadFileToArray(A,*Filename)||!FFileHelper::LoadFileToArray(B,*Backup)||A.Num()!=6190494||A!=B)
            return Failure(TEXT("exact preimage mismatch; no asset save"));
    }
    auto* BP=LoadObject<UAnimBlueprint>(nullptr,AssetPath);
    if(!BP||BP->GetOutermost()->IsDirty())return Failure(TEXT("missing or dirty blueprint"));
    UEdGraph* G=nullptr;
    for(UEdGraph* F:BP->FunctionGraphs)if(F&&F->GetFName()==FName(GraphName))
    {
        if(G)return Failure(TEXT("ambiguous graph"));
        G=F;
    }
    if(!G)return Failure(TEXT("missing function"));
    auto* Prior=UniqueNode(*G,PriorId);
    auto* Next=UniqueNode(*G,NextId);
    if(!Prior||!Next)return Failure(TEXT("original GUIDs missing"));
    if(Verify)
    {
        if(!Integrated(*G,Prior,Next,Function))return Failure(TEXT("persisted topology mismatch"));
        FKismetEditorUtilities::CompileBlueprint(BP);
        if(BP->Status==BS_Error||!Integrated(*G,UniqueNode(*G,PriorId),UniqueNode(*G,NextId),Function))
            return Failure(TEXT("persisted compile/topology failed"));
        UE_LOG(LogTemp,Display,TEXT("GP050_PROXY_GRAPH_VERIFIED 8 nodes, original execution order retained"));
        return 0; // verify never saves
    }
    auto* Out=Prior->FindPin(UEdGraphSchema_K2::PN_Then);
    auto* In=Next->FindPin(UEdGraphSchema_K2::PN_Execute);
    if(G->Nodes.Num()!=6||!OnlyLink(Out,In)||UniqueNode(*G,HelperId)||UniqueNode(*G,SelfId))
        return Failure(TEXT("original graph differs"));
    auto* Fn=UPWGv3ProxyAnimationFloor::StaticClass()->FindFunctionByName(
        Function);
    const auto* Schema=Cast<UEdGraphSchema_K2>(G->GetSchema());
    if(!Fn||!Schema)return Failure(TEXT("native helper or schema missing"));
    auto Expected=Edges(*G);
    if(Expected.Remove(Edge(*Out,*In))!=1)return Failure(TEXT("ambiguous old edge"));
    auto* H=NewObject<UK2Node_CallFunction>(G);
    G->AddNode(H);H->NodeGuid=HelperId;H->SetFromFunction(Fn);H->AllocateDefaultPins();
    H->NodePosX=Prior->NodePosX+250;H->NodePosY=Prior->NodePosY-130;
    auto* S=NewObject<UK2Node_Self>(G);
    G->AddNode(S);S->NodeGuid=SelfId;S->AllocateDefaultPins();
    S->NodePosX=Prior->NodePosX+20;S->NodePosY=Prior->NodePosY-220;
    auto* SelfPin=S->FindPin(UEdGraphSchema_K2::PN_Self);
    auto* AnimPin=H->FindPin(TEXT("Anim"));
    if(!SelfPin||!AnimPin||!H->GetExecPin()||!H->GetThenPin())return Failure(TEXT("helper pin schema changed"));
    Out->BreakLinkTo(In);
    if(!Schema->TryCreateConnection(Out,H->GetExecPin())||
       !Schema->TryCreateConnection(H->GetThenPin(),In)||
       !Schema->TryCreateConnection(SelfPin,AnimPin))return Failure(TEXT("connection failed; no save"));
    Expected.Add(Edge(*Out,*H->GetExecPin()));
    Expected.Add(Edge(*H->GetThenPin(),*In));
    Expected.Add(Edge(*SelfPin,*AnimPin));
    Expected.Sort();
    if(Edges(*G)!=Expected||!Integrated(*G,Prior,Next,Function))return Failure(TEXT("unrelated edge changed; no save"));
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if(BP->Status==BS_Error||Edges(*G)!=Expected||!Integrated(*G,UniqueNode(*G,PriorId),UniqueNode(*G,NextId),Function))
        return Failure(TEXT("compile or topology failed; no save"));
    UPackage* Package=BP->GetOutermost();
    FSavePackageArgs SaveArgs;
    SaveArgs.TopLevelFlags=RF_Public|RF_Standalone;
    if(!UPackage::SavePackage(Package,BP,*Filename,SaveArgs))
        return Failure(TEXT("single asset save failed"));
    UE_LOG(LogTemp,Display,TEXT("GP050_PROXY_GRAPH_SAVED %s"),*Filename);
    return 0;
#else
    return 2;
#endif
}
