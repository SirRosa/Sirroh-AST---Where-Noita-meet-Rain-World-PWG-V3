#include "Traversal/NativeAstAirSelection.h"
#include "NativeAstVaultWarp.h"
#if PWGV3_WITH_BOX2D32 && WITH_EDITOR
#include "Physics2D/GP020D32/NativeVaultToBraced32.h"
#include "Physics2D/GP020D32/NativeVaultOwner32.h"
#include "Physics2D/GP020D32/NativeVaultRunMotor32.h"
#include "Physics2D/GP020D32/NativeVaultRunOwner32.h"
#include "Physics2D/GP020D32/NativeVaultRouteGraph32.h"
#include "Physics2D/GP020Terrain/J3NativeObjectSpawn32.h"
#endif
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Engine/SkeletalMesh.h"
#include "MoverComponent.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "DefaultMovementSet/Settings/StanceSettings.h"
#include "Components/CapsuleComponent.h"
#include "MotionWarpingMoverAdapter.h"
#include "Misc/MemStack.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Components/ActorComponent.h"
#include "UObject/Package.h"
#include "IO/IoHash.h"
#include "Traversal/BoundFieldTraversal.h"
#include "Traversal/GroundObstacleMeasure.h"
#include "MotionWarpingComponent.h"
#include "MotionWarpingAdapter.h"
#include "AnimNotifyState_MotionWarping.h"
#include "RootMotionModifier_SkewWarp.h"
#include "Chooser.h"
#include "ChooserFunctionLibrary.h"
#include "ChooserPropertyAccess.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Math/RotationMatrix.h"
#include "PoseSearch/PoseSearchLibrary.h"
#include "UObject/StructOnScope.h"
#include "UObject/EnumProperty.h"
#include "UObject/UnrealType.h"

namespace pwg::traversal {
namespace {
constexpr TCHAR AirChooser[]=TEXT("/AST_ParkourSystem/Character/Animation/MotionMatchingData/CHT_ParkourAirMontages.CHT_ParkourAirMontages");
constexpr TCHAR LowerDropChooser[]=TEXT("/AST_ParkourSystem/Character/Animation/MotionMatchingData/CHT_ParkourDropMontages.CHT_ParkourDropMontages");
constexpr TCHAR VerticalChooser[]=TEXT("/AST_ParkourSystem/Character/Animation/MotionMatchingData/CHT_ParkourVerticalJumpMontages.CHT_ParkourVerticalJumpMontages");
constexpr TCHAR VerticalSuccessChooser[]=TEXT("/AST_ParkourSystem/Character/Animation/MotionMatchingData/CHT_ParkouVerticalJumpSuccessMontages.CHT_ParkouVerticalJumpSuccessMontages");
constexpr TCHAR VerticalInputStruct[]=TEXT("/AST_ParkourSystem/Blueprints/Structs/S_ParkourVerticalChooserInput.S_ParkourVerticalChooserInput");
constexpr TCHAR GroundChooser[]=TEXT("/AST_ParkourSystem/Character/Animation/MotionMatchingData/CHT_ParkourType.CHT_ParkourType");
constexpr TCHAR HopChooser[]=TEXT("/AST_ParkourSystem/Character/Animation/MotionMatchingData/CHT_ParkourHopMontages.CHT_ParkourHopMontages");
constexpr TCHAR HopInputStruct[]=TEXT("/AST_ParkourSystem/Blueprints/Structs/S_ParkourHopChooserInput.S_ParkourHopChooserInput");
constexpr TCHAR BackHopChooser[]=TEXT("/AST_ParkourSystem/Character/Animation/MotionMatchingData/CHT_ParkourBackHopMontages.CHT_ParkourBackHopMontages");
constexpr TCHAR BackHopInputStruct[]=TEXT("/AST_ParkourSystem/Blueprints/Structs/S_ParkourBackHopChooserInput.S_ParkourBackHopChooserInput");
constexpr TCHAR GroundInputStruct[]=TEXT("/AST_ParkourSystem/Blueprints/Structs/S_ParkourMontageChooserInput.S_ParkourMontageChooserInput");
constexpr TCHAR InputStruct[]=TEXT("/AST_ParkourSystem/Blueprints/Structs/S_ParkourDropChooserInput.S_ParkourDropChooserInput");
constexpr TCHAR OutputStruct[]=TEXT("/AST_ParkourSystem/Blueprints/Structs/NewPlugin/S_ParkourTypeOutput.S_ParkourTypeOutput");
constexpr TCHAR LibraryClass[]=TEXT("/AST_StateManager/Blueprints/Instance/BPFL_AST.BPFL_AST_C");
constexpr int32 MaxRows=256; // finite GT guard; refuse, never truncate the chooser
bool Ready(UAnimInstance* Anim) {
    return IsInGameThread()&&IsValid(Anim)&&Anim->IsInitialized()&&
        Anim->GetSkelMeshComponent()&&!Anim->GetSkelMeshComponent()->IsRunningParallelEvaluation();
}
FProperty* Field(const UStruct* Struct,const TCHAR* Name) {
    // Blueprint user-defined struct names carry generated suffixes. Match
    // authored name or generated prefix, refusing ambiguity, not ordinal.
    FProperty* Found=nullptr;
    const FString Prefix=FString(Name)+TEXT("_");
    for(TFieldIterator<FProperty> It(Struct);It;++It) {
        FProperty* P=*It;
        if(P->GetName()!=Name&&P->GetAuthoredName()!=Name&&!P->GetName().StartsWith(Prefix))continue;
        if(Found)return nullptr;
        Found=P;
    }
    return Found;
}
bool ReadByte(const UStruct* S,const uint8* Memory,const TCHAR* Name,uint8& Out) {
    auto* P=Field(S,Name);
    if(auto* E=CastField<FEnumProperty>(P)) {
        const auto V=E->GetUnderlyingProperty()->GetUnsignedIntPropertyValue(E->ContainerPtrToValuePtr<void>(Memory));
        if(V>MAX_uint8||!E->GetEnum()->IsValidEnumValue(int64(V)))return false;
        Out=uint8(V);return true;
    }
    if(auto* B=CastField<FByteProperty>(P)) {
        Out=B->GetPropertyValue_InContainer(Memory);
        return !B->Enum||B->Enum->IsValidEnumValue(Out);
    }
    return false;
}
bool WriteByte(const UStruct* S,uint8* Memory,const TCHAR* Name,uint8 Value) {
    auto* P=Field(S,Name);
    if(auto* E=CastField<FEnumProperty>(P)) {
        if(!E->GetEnum()->IsValidEnumValue(Value))return false;
        E->GetUnderlyingProperty()->SetIntPropertyValue(E->ContainerPtrToValuePtr<void>(Memory),uint64(Value));return true;
    }
    if(auto* B=CastField<FByteProperty>(P)) {
        if(B->Enum&&!B->Enum->IsValidEnumValue(Value))return false;
        B->SetPropertyValue_InContainer(Memory,Value);return true;
    }
    return false;
}
bool NamedEnumByte(const UStruct* S,const TCHAR* Name,const TCHAR* Literal,uint8& Out){
    auto* P=Field(S,Name);
    const UEnum* Enum=nullptr;
    if(auto* E=CastField<FEnumProperty>(P))Enum=E->GetEnum();
    else if(auto* B=CastField<FByteProperty>(P))Enum=B->Enum;
    if(!Enum)return false;
    const auto Value=Enum->GetValueByNameString(Literal);
    if(Value<0||Value>MAX_uint8||!Enum->IsValidEnumValue(Value))return false;
    Out=uint8(Value);return true;
}
bool WriteReal(const UStruct* S,uint8* Memory,const TCHAR* Name,double Value) {
    auto* P=CastField<FDoubleProperty>(Field(S,Name));
    if(!P||!FMath::IsFinite(Value))return false;
    P->SetPropertyValue_InContainer(Memory,Value);return true;
}
bool TransformValid(const FTransform& T) {
    return !T.ContainsNaN()&&T.GetRotation().IsNormalized();
}
bool OriginalCatalogue(UClass* Class,UWorld* World,TArray<UAnimMontage*>& Out) {
    // BPFL_AST.GetParkourMontages is an EXEC function forwarding the
    // BPI_ASTGI message to AST_GameInstance.GetParkourMontages. Its graph
    // returns precisely the authored Parkour Montage array. Read that
    // actual instance property instead of executing a possibly impure BP
    // call or requiring FUNC_BlueprintPure (the original does not have it).
    if(!IsValid(Class)||Class->GetPathName()!=LibraryClass||
       !Class->IsChildOf(UBlueprintFunctionLibrary::StaticClass())||!IsValid(World))return false;
    auto* GI=World?World->GetGameInstance():nullptr;
    if(!IsValid(GI)||GI->GetClass()->GetPathName()!=TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"))return false;
    auto* P=CastField<FArrayProperty>(Field(GI->GetClass(),TEXT("Parkour Montage")));
    auto* Inner=P?CastField<FObjectPropertyBase>(P->Inner):nullptr;
    if(!Inner||!Inner->PropertyClass->IsChildOf(UAnimMontage::StaticClass()))return false;
    FScriptArrayHelper Array(P,P->ContainerPtrToValuePtr<void>(GI));
    if(!Array.Num()||Array.Num()>MaxRows)return false;
    Out.Reserve(Array.Num());
    for(int32 I=0;I<Array.Num();++I)Out.Add(Cast<UAnimMontage>(Inner->GetObjectPropertyValue(Array.GetRawPtr(I))));
    return true;
}
}

bool SetAstInteractionTransform(UAnimInstance* Anim,const FTransform& Transform) {
    if(!Ready(Anim)||!TransformValid(Transform))return false;
    UFunction* Fn=Anim->FindFunction(TEXT("Set_InteractionTransform"));
    if(!Fn||Fn->HasAnyFunctionFlags(FUNC_Net))return false;
    FStructProperty* Input=nullptr;
    for(TFieldIterator<FProperty> It(Fn);It&&It->HasAnyPropertyFlags(CPF_Parm);++It) {
        auto* P=CastField<FStructProperty>(*It);
        if(Input||!P||P->GetName()!=TEXT("InteractionTransform")||
           P->Struct!=TBaseStructure<FTransform>::Get()||P->HasAnyPropertyFlags(CPF_OutParm|CPF_ReturnParm))return false;
        Input=P;
    }
    if(!Input)return false;
    FStructOnScope Args(Fn);
    *Input->ContainerPtrToValuePtr<FTransform>(Args.GetStructMemory())=Transform;
    Anim->ProcessEvent(Fn,Args.GetStructMemory());
    return true;
}
bool ReadAstInteractionTransform(const UAnimInstance* Anim,FTransform& Out) {
    if(!Ready(const_cast<UAnimInstance*>(Anim)))return false;
    const auto* P=CastField<FStructProperty>(Field(Anim->GetClass(),TEXT("InteractionTransform")));
    if(!P||P->Struct!=TBaseStructure<FTransform>::Get())return false;
    const FTransform T=*P->ContainerPtrToValuePtr<FTransform>(Anim);
    if(!TransformValid(T))return false;
    Out=T;return true;
}

static EAstAirCapture ReadAstCandidatesInWorld(UWorld* World,UChooserTable* Chooser,UClass* ASTLibrary,
    uint8 ClimbStyle,const FNativeAstGroundChooserInput* Ground,TArray<FNativeAstAirCandidate>& Out,
    const FNativeAstHopChooserInput* Hop=nullptr,bool LowerDrop=false,const FNativeAstBackHopChooserInput* BackHop=nullptr,
    const FNativeAstVerticalChooserInput* Vertical=nullptr) {
    Out.Reset();
    if(unsigned(Ground!=nullptr)+unsigned(Hop!=nullptr)+unsigned(LowerDrop)+unsigned(BackHop!=nullptr)+unsigned(Vertical!=nullptr)>1||
       !IsInGameThread()||!IsValid(World)||!IsValid(Chooser)||
       Chooser->GetPathName()!=(Vertical?(Vertical->bSuccess?VerticalSuccessChooser:VerticalChooser):
       (BackHop?BackHopChooser:(Hop?HopChooser:(Ground?GroundChooser:(LowerDrop?LowerDropChooser:AirChooser))))))
        return EAstAirCapture::Invalid;
    // Read the real table's context types and order; never reinterpret an
    // arbitrary UDS or a context layout from a different version.
    const auto Data=Chooser->GetContextData();
    if(Data.Num()!=2)return EAstAirCapture::SchemaChanged;
    const UScriptStruct* In=nullptr;const UScriptStruct* Result=nullptr;
    for(const auto& Entry:Data) {
        const auto* P=Entry.GetPtr<FContextObjectTypeStruct>();
        if(!P||!P->Struct)return EAstAirCapture::SchemaChanged;
        const FString Path=P->Struct->GetPathName();
        if(Path==(Vertical&&!Vertical->bSuccess?VerticalInputStruct:
            (BackHop?BackHopInputStruct:(Hop?HopInputStruct:(Ground?GroundInputStruct:InputStruct))))&&P->Direction==EContextObjectDirection::Read&&!In)In=P->Struct;
        else if(Path==OutputStruct&&P->Direction!=EContextObjectDirection::Read&&!Result)Result=P->Struct;
        else return EAstAirCapture::SchemaChanged;
    }
    if(!In||!Result)return EAstAirCapture::SchemaChanged;
    FStructOnScope Input(In),Output(Result);
    if(Ground){
        const auto& G=*Ground;
        // Exact eight inputs from authored Select Parkour Type. Original
        // CurrentClimbStyle literal is NewEnumerator0 (not next style).
        if(G.CurrentClimbStyle!=0||(G.bFromHang&&G.CurrentState!=0)||!FMath::IsFinite(G.WallHeight)||G.WallHeight<0||
           !FMath::IsFinite(G.WallDepth)||G.WallDepth<0||
           !FMath::IsFinite(G.VaultHeight)||!FMath::IsFinite(G.CharacterMovementSpeed)||G.CharacterMovementSpeed<0)
            return EAstAirCapture::Invalid;
        auto* Mem=Input.GetStructMemory();
        uint8 State=G.CurrentState,CurrentStyle=G.CurrentClimbStyle;
        if(G.bFromHang&&(!NamedEnumByte(In,TEXT("CurrentState"),TEXT("NewEnumerator1"),State)||
            !NamedEnumByte(In,TEXT("CurrentClimbStyle"),TEXT("NewEnumerator0"),CurrentStyle)))return EAstAirCapture::SchemaChanged;
        if(!WriteReal(In,Mem,TEXT("WallHeight"),G.WallHeight)||
           !WriteReal(In,Mem,TEXT("WallDepth"),G.WallDepth)||
           !WriteReal(In,Mem,TEXT("VaultHeight"),G.VaultHeight)||
           !WriteReal(In,Mem,TEXT("CharacterMovementSpeed"),G.CharacterMovementSpeed)||
           !WriteByte(In,Mem,TEXT("CurrentState"),State)||
           !WriteByte(In,Mem,TEXT("CurrentClimbStyle"),CurrentStyle)||
           !WriteByte(In,Mem,TEXT("NextClimbStyle"),G.NextClimbStyle)||
           !WriteByte(In,Mem,TEXT("LedgeType"),G.LedgeType))return EAstAirCapture::SchemaChanged;
    }else if(Hop){
        // Original Make S Parkour Hop Chooser Input (both branches).
        // Current style comes from the previous ParkourCheckResult;
        // next style is the newly evaluated climb style.
        if(!FMath::IsFinite(Hop->HopDegrees)||Hop->HopDegrees < -180.||Hop->HopDegrees > 180.||
           ClimbStyle!=Hop->NextClimbStyle)return EAstAirCapture::Invalid;
        auto* Mem=Input.GetStructMemory();
        if(!WriteReal(In,Mem,TEXT("HopDegrees"),Hop->HopDegrees)||
           !WriteByte(In,Mem,TEXT("CurrentClimbStyle"),Hop->CurrentClimbStyle)||
           !WriteByte(In,Mem,TEXT("NextClimbStyle"),Hop->NextClimbStyle))return EAstAirCapture::SchemaChanged;
    }else if(BackHop){
        if(BackHop->DestinationStyle!=ClimbStyle||ClimbStyle>1)return EAstAirCapture::Invalid;
        auto* Mem=Input.GetStructMemory();
        auto* Right=CastField<FBoolProperty>(Field(In,TEXT("Right")));
        if(!Right||!WriteByte(In,Mem,TEXT("ClimbStyle"),ClimbStyle))return EAstAirCapture::SchemaChanged;
        Right->SetPropertyValue_InContainer(Mem,BackHop->bRight);
    }else if(Vertical){
        if(Vertical->DestinationStyle!=ClimbStyle||ClimbStyle>1||
           (Vertical->bSuccess?Vertical->bFar:ClimbStyle!=0))return EAstAirCapture::Invalid;
        auto* Mem=Input.GetStructMemory();
        if(Vertical->bSuccess){
            if(!WriteByte(In,Mem,TEXT("ClimbStyle"),ClimbStyle))return EAstAirCapture::SchemaChanged;
        }else{
            auto* Far=CastField<FBoolProperty>(Field(In,TEXT("Far")));
            if(!Far)return EAstAirCapture::SchemaChanged;
            Far->SetPropertyValue_InContainer(Mem,Vertical->bFar);
        }
    }else if(!WriteByte(In,Input.GetStructMemory(),TEXT("ClimbStyle"),ClimbStyle))return EAstAirCapture::SchemaChanged;
    FChooserEvaluationContext Ctx;
    for(const auto& Entry:Data) {
        const auto* P=Entry.GetPtr<FContextObjectTypeStruct>();
        if(P->Struct==In)Ctx.AddStructViewParam(FStructView(In,Input.GetStructMemory()));
        else {
            Ctx.OutputArrays.Add(FChooserEvaluationOutputArray(uint32(Ctx.Params.Num())));
            Ctx.AddStructViewParam(FStructView(Result,Output.GetStructMemory()));
        }
    }
    const auto Selector=UChooserFunctionLibrary::MakeEvaluateChooser(Chooser);
    UChooserFunctionLibrary::EvaluateObjectChooserBaseMulti(Ctx,Selector,UObject::StaticClass(),false);
    if(Ctx.OutputArrays.Num()!=1)return EAstAirCapture::SchemaChanged;
    const auto& Rows=Ctx.OutputArrays[0].OutputValues;
    if(Rows.IsEmpty())return EAstAirCapture::NoChoice;
    if(Rows.Num()>MaxRows)return EAstAirCapture::Invalid;
    TArray<UAnimMontage*> Catalog;
    if(!OriginalCatalogue(ASTLibrary,World,Catalog))return EAstAirCapture::SchemaChanged;
    TArray<UObject*> Search;
    TArray<uint8> Types;
    uint8 InState=0,OutState=0;
    const bool FromHang=Ground&&Ground->bFromHang;
    if(FromHang){
        // Original Select Hang Parkour Type sets fixed result states on
        // the first row (graph node 9B431F88): NewEnumerator5/0.
        // Do not substitute the chooser's In/Out output in this branch.
        const auto* ParkourResult=FindObject<UScriptStruct>(nullptr,
            TEXT("/AST_ParkourSystem/Blueprints/S_ParkourCheckResult.S_ParkourCheckResult"));
        if(!ParkourResult||!NamedEnumByte(ParkourResult,TEXT("InState"),TEXT("NewEnumerator5"),InState)||
           !NamedEnumByte(ParkourResult,TEXT("OutState"),TEXT("NewEnumerator0"),OutState))return EAstAirCapture::SchemaChanged;
    }
    for(int32 I=0;I<Rows.Num();++I) {
        const auto& Row=Rows[I];
        uint8 Type=0;
        if(Row.GetScriptStruct()!=Result||!ReadByte(Result,Row.GetMemory(),TEXT("ParkourTypeNumber"),Type)||
           !Type||!Catalog.IsValidIndex(int32(Type)-1)||!IsValid(Catalog[int32(Type)-1]))
            return EAstAirCapture::SchemaChanged;
        Search.Add(Catalog[int32(Type)-1]);Types.Add(Type);
        // Original graph takes the states from array index zero, NOT from the
        // row that later wins PoseSearch. Preserve that AST semantics.
        if(!FromHang&&I==0&&(!ReadByte(Result,Row.GetMemory(),TEXT("InState"),InState)||
                 !ReadByte(Result,Row.GetMemory(),TEXT("OutState"),OutState)))
            return EAstAirCapture::SchemaChanged;
    }
    TArray<FNativeAstAirCandidate> Candidates;
    for(int32 I=0;I<Search.Num();++I){
        auto* Asset=Cast<UAnimMontage>(Search[I]);
        if(!IsValid(Asset))return EAstAirCapture::SchemaChanged;
        FNativeAstAirCandidate Candidate;
        Candidate.Montage=Asset;Candidate.ClimbStyle=ClimbStyle;
        Candidate.InState=InState;Candidate.OutState=OutState;Candidate.ParkourType=Types[I];
        Candidates.Add(Candidate);
    }
    Out=MoveTemp(Candidates);return EAstAirCapture::Captured;
}

EAstAirCapture ReadAstAirCandidates(UAnimInstance* Anim,UChooserTable* Chooser,UClass* ASTLibrary,
    uint8 ClimbStyle,TArray<FNativeAstAirCandidate>& Out) {
    Out.Reset();if(!Ready(Anim))return EAstAirCapture::Busy;
    return ReadAstCandidatesInWorld(Anim->GetWorld(),Chooser,ASTLibrary,ClimbStyle,nullptr,Out);
}
EAstAirCapture ReadAstGroundCandidates(UAnimInstance* Anim,UChooserTable* Chooser,UClass* ASTLibrary,
    const FNativeAstGroundChooserInput& Ground,TArray<FNativeAstAirCandidate>& Out) {
    Out.Reset();if(!Ready(Anim))return EAstAirCapture::Busy;
    return ReadAstCandidatesInWorld(Anim->GetWorld(),Chooser,ASTLibrary,Ground.NextClimbStyle,&Ground,Out);
}

bool NativeAstHopDegrees(const FTransform& LastClimbFrame,const FVector& TargetLocation,double& Out) {
    Out=0;
    if(!TransformValid(LastClimbFrame)||!LastClimbFrame.GetScale3D().Equals(FVector::OneVector,1.e-6)||
       TargetLocation.ContainsNaN())return false;
    // BP MakeRelativeTransform FE44CA41, Atan2 (Degrees) 42AB1254.
    const FVector Local=LastClimbFrame.InverseTransformPositionNoScale(TargetLocation);
    if(Local.ContainsNaN()||(Local.Y==0.&&Local.Z==0.))return false;
    const double Degrees=FMath::RadiansToDegrees(FMath::Atan2(Local.Y,Local.Z));
    if(!FMath::IsFinite(Degrees)||Degrees < -180.||Degrees > 180.)return false;
    Out=Degrees;return true;
}
EAstAirCapture ReadAstHopCandidates(UAnimInstance* Anim,UChooserTable* Chooser,UClass* ASTLibrary,
    const FNativeAstHopChooserInput& Hop,TArray<FNativeAstAirCandidate>& Out) {
    Out.Reset();if(!Ready(Anim))return EAstAirCapture::Busy;
    return ReadAstCandidatesInWorld(Anim->GetWorld(),Chooser,ASTLibrary,Hop.NextClimbStyle,nullptr,Out,&Hop);
}

EAstAirCapture ReadAstBackHopCandidates(UAnimInstance* Anim,UChooserTable* Chooser,UClass* ASTLibrary,
    const FNativeAstBackHopChooserInput& BackHop,TArray<FNativeAstAirCandidate>& Out) {
    Out.Reset();if(!Ready(Anim))return EAstAirCapture::Busy;
    return ReadAstCandidatesInWorld(Anim->GetWorld(),Chooser,ASTLibrary,BackHop.DestinationStyle,nullptr,Out,nullptr,false,&BackHop);
}

bool NativeAstVerticalStartInput(const FVector& Center,double HalfHeight,const FVector& Impact,
    const FVector& Normal,FNativeAstVerticalChooserInput& Out,FVector& Location){
    Out={};Location=FVector::ZeroVector;
    // Original BP nodes 489C3E20 / 77BBD5AC / 5A937B78. Only the
    // admitted X/Z wall is allowed; do not make a 3D hit into a 2D hit.
    if(Center.ContainsNaN()||Impact.ContainsNaN()||Normal.ContainsNaN()||
       !FMath::IsFinite(HalfHeight)||HalfHeight<=0||
       !FMath::IsNearlyEqual(Center.Y,Impact.Y,1.e-4)||
       !FMath::IsNearlyEqual(FMath::Abs(Normal.X),1.,1.e-4)||
       !FMath::IsNearlyZero(Normal.Y,1.e-4)||!FMath::IsNearlyZero(Normal.Z,1.e-4)||
       (Center.X-Impact.X)*Normal.X<=0)return false;
    const double Distance=FVector::Dist2D(Center,Impact);
    const double Z=Center.Z-HalfHeight+60.;
    if(!FMath::IsFinite(Distance)||!FMath::IsFinite(Z))return false;
    Out.bFar=Distance>100.;Location=FVector(Impact.X,Impact.Y,Z);
    return true;
}
EAstAirCapture ReadAstVerticalCandidates(UAnimInstance* Anim,UChooserTable* Chooser,UClass* ASTLibrary,
    const FNativeAstVerticalChooserInput& Vertical,TArray<FNativeAstAirCandidate>& Out){
    Out.Reset();if(!Ready(Anim))return EAstAirCapture::Busy;
    return ReadAstCandidatesInWorld(Anim->GetWorld(),Chooser,ASTLibrary,Vertical.DestinationStyle,nullptr,Out,nullptr,false,nullptr,&Vertical);
}

static EAstAirCapture CaptureAstSelection(UAnimInstance* Anim,UChooserTable* Chooser,UClass* ASTLibrary,
    const FVector& Location,const FVector& Normal,uint8 ClimbStyle,const FNativeAstGroundChooserInput* Ground,
    const FTransform& PreviousInteraction,FNativeAstAirSelection& Out,const FNativeAstHopChooserInput* Hop=nullptr,bool LowerDrop=false,
    const FNativeAstBackHopChooserInput* BackHop=nullptr,const FNativeAstVerticalChooserInput* Vertical=nullptr) {
    Out={};
    if(unsigned(Ground!=nullptr)+unsigned(Hop!=nullptr)+unsigned(LowerDrop)+unsigned(BackHop!=nullptr)+unsigned(Vertical!=nullptr)>1||
       Location.ContainsNaN()||Normal.ContainsNaN()||!FMath::IsNearlyEqual(Normal.SizeSquared(),1.,1.e-4)||
       !TransformValid(PreviousInteraction))return EAstAirCapture::Invalid;
    TArray<FNativeAstAirCandidate> Candidates;
    if(!Ready(Anim))return EAstAirCapture::Busy;
    const auto Status=Vertical?ReadAstVerticalCandidates(Anim,Chooser,ASTLibrary,*Vertical,Candidates):
        BackHop?ReadAstBackHopCandidates(Anim,Chooser,ASTLibrary,*BackHop,Candidates):
        LowerDrop?ReadAstCandidatesInWorld(Anim->GetWorld(),Chooser,ASTLibrary,ClimbStyle,nullptr,Candidates,nullptr,true):Hop?ReadAstHopCandidates(Anim,Chooser,ASTLibrary,*Hop,Candidates):
        (Ground?ReadAstGroundCandidates(Anim,Chooser,ASTLibrary,*Ground,Candidates):
         ReadAstAirCandidates(Anim,Chooser,ASTLibrary,ClimbStyle,Candidates));
    if(Status!=EAstAirCapture::Captured)return Status;
    TArray<UObject*> Search;
    for(const auto& C:Candidates)Search.Add(C.Montage.Get());
    const FTransform Interaction(FRotationMatrix::MakeFromX(-Normal).ToQuat(),Location);
    if(!SetAstInteractionTransform(Anim,Interaction))return EAstAirCapture::SchemaChanged;
    FPoseSearchBlueprintResult Match;
    UPoseSearchLibrary::MotionMatch(Anim,Search,FName(TEXT("PoseHistory")),
        FPoseSearchContinuingProperties{},FPoseSearchFutureProperties{},Match);
    if(!SetAstInteractionTransform(Anim,PreviousInteraction))return EAstAirCapture::Invalid;
    auto* Montage=Cast<UAnimMontage>(Match.SelectedAnim.Get());
    const int32 Index=Search.IndexOfByKey(Montage);
    if(!IsValid(Montage)||Index==INDEX_NONE||!FMath::IsFinite(Match.SelectedTime)||
       Match.SelectedTime<0||Match.SelectedTime>Montage->GetPlayLength())return EAstAirCapture::NoPose;
    const int32 Section=Montage->GetSectionIndexFromPosition(Match.SelectedTime);
    if(Section==INDEX_NONE)return EAstAirCapture::NoPose;
    Out.Montage=Montage;Out.StartTime=Match.SelectedTime;Out.Section=uint64(Section)+1;
    Out.InState=Candidates[Index].InState;Out.OutState=Candidates[Index].OutState;Out.ClimbStyle=ClimbStyle;
    Out.ParkourType=Candidates[Index].ParkourType;Out.Interaction=Interaction;Out.Rate=1.;
    return EAstAirCapture::Captured;
}

EAstAirCapture CaptureAstAirSelection(UAnimInstance* Anim,UChooserTable* Chooser,UClass* ASTLibrary,
    const FVector& Location,const FVector& Normal,uint8 ClimbStyle,
    const FTransform& PreviousInteraction,FNativeAstAirSelection& Out) {
    return CaptureAstSelection(Anim,Chooser,ASTLibrary,Location,Normal,ClimbStyle,nullptr,PreviousInteraction,Out);
}
EAstAirCapture CaptureAstGroundSelection(UAnimInstance* Anim,UChooserTable* Chooser,UClass* ASTLibrary,
    const FNativeAstGroundChooserInput& Ground,const FVector& Location,const FVector& Normal,
    const FTransform& PreviousInteraction,FNativeAstAirSelection& Out) {
    return CaptureAstSelection(Anim,Chooser,ASTLibrary,Location,Normal,Ground.NextClimbStyle,&Ground,PreviousInteraction,Out);
}

EAstAirCapture CaptureAstHopSelection(UAnimInstance* Anim,UChooserTable* Chooser,UClass* ASTLibrary,
    const FNativeAstHopChooserInput& Hop,const FVector& Location,const FVector& Normal,
    const FTransform& PreviousInteraction,FNativeAstAirSelection& Out) {
    return CaptureAstSelection(Anim,Chooser,ASTLibrary,Location,Normal,Hop.NextClimbStyle,nullptr,PreviousInteraction,Out,&Hop);
}

EAstAirCapture CaptureAstVerticalSelection(UAnimInstance* Anim,UChooserTable* Chooser,UClass* ASTLibrary,
    const FNativeAstVerticalChooserInput& Vertical,const FVector& Location,const FVector& Normal,
    const FTransform& PreviousInteraction,FNativeAstAirSelection& Out){
    Out={};
    if(Normal.ContainsNaN()||!FMath::IsNearlyEqual(FMath::Abs(Normal.X),1.,1.e-4)||
       !FMath::IsNearlyZero(Normal.Y,1.e-4)||!FMath::IsNearlyZero(Normal.Z,1.e-4))return EAstAirCapture::Invalid;
    return CaptureAstSelection(Anim,Chooser,ASTLibrary,Location,Normal,Vertical.DestinationStyle,nullptr,
        PreviousInteraction,Out,nullptr,false,nullptr,&Vertical);
}

static bool CaptureWarpProfile(UAnimMontage* Montage,USkeletalMeshComponent* Mesh,
    UMotionWarpingBaseAdapter* Adapter,FNativeAstAirWarpProfile& Out){
    Out={};
    if(!IsInGameThread()||!IsValid(Montage)||!IsValid(Mesh)||!Mesh->GetSkeletalMeshAsset()||
       Mesh->GetBoneIndex(TEXT("attach"))==INDEX_NONE||
       !Mesh->GetComponentScale().Equals(FVector::OneVector,1.e-5))return false;
    const auto* Anim=Mesh->GetAnimInstance();
    if(Adapter&&(!Ready(const_cast<UAnimInstance*>(Anim))||
       Anim->GetRequiredBones().GetPoseBoneIndexForBoneName(TEXT("attach"))==INDEX_NONE))return false;
    TArray<FMotionWarpingWindowData> Windows;
    UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(Montage,Windows);
    if(Windows.Num()!=1)return false;
    const auto& W=Windows[0];
    const auto* M=W.AnimNotify?Cast<URootMotionModifier_SkewWarp>(W.AnimNotify->RootMotionModifier):nullptr;
    if(!M||M->GetClass()!=URootMotionModifier_SkewWarp::StaticClass()||
       M->WarpTargetName!=TEXT("FrontLedge")||!M->bWarpTranslation||!M->bWarpRotation||
       M->bIgnoreZAxis||!M->bWarpToFeetLocation||M->bSubtractRemainingRootMotion||
       M->WarpPointAnimProvider!=EWarpPointAnimProvider::Bone||M->WarpPointAnimBoneName!=TEXT("attach")||
       M->RotationType!=EMotionWarpRotationType::Default||
       M->RotationMethod!=EMotionWarpRotationMethod::Slerp||
       !FMath::IsFinite(M->WarpRotationTimeMultiplier)||M->WarpRotationTimeMultiplier<=0||
       M->AdditionalRotationOffset.ContainsNaN()||
       !(W.StartTime>=0&&W.EndTime>W.StartTime&&W.EndTime<=Montage->GetPlayLength()))return false;
    const auto* Clamp=FindFProperty<FFloatProperty>(M->GetClass(),TEXT("MaxSpeedClampRatio"));
    if(!Clamp||Clamp->GetPropertyValue_InContainer(M)!=0)return false;
    // Engine pose extraction uses the thread memstack; this GT admission
    // is outside its usual animation update allocation scope.
    FMemMark Mark(FMemStack::Get());
    const auto Visual=Adapter?FTransform(Adapter->GetBaseVisualRotationOffset(),Adapter->GetBaseVisualTranslationOffset()):
        FTransform(Mesh->GetRelativeRotation().Quaternion(),Mesh->GetRelativeLocation());
    FTransform Offset;
    if(Adapter)Offset=UMotionWarpingUtilities::CalculateRootTransformRelativeToWarpPointAtTime(*Adapter,Montage,W.EndTime,M->WarpPointAnimBoneName);
    else {
        // Simulated Mover proxies need not install the root-motion delegate.
        // Extract the same two immutable asset bones as the engine adapter;
        // never bind a new delegate or use interpolated live animation pose.
        auto* Asset=Mesh->GetSkeletalMeshAsset();
        const auto& Skeleton=Asset->GetRefSkeleton();
        const int32 Index=Skeleton.FindBoneIndex(M->WarpPointAnimBoneName);
        if(Index<=0)return false;
        TArray<FBoneIndexType> Indices{0,FBoneIndexType(Index)};
        Skeleton.EnsureParentsExistAndSort(Indices);
        // Current native utility reads compact indices 0 and 1. Only use
        // this fallback if attach really is that second compact bone.
        if(Indices.Num()!=2||Indices[1]!=Index)return false;
        FBoneContainer Bones(Indices,UE::Anim::FCurveFilterSettings(UE::Anim::ECurveFilterMode::DisallowAll),*Asset);
        FCSPose<FCompactPose> Pose;
        UMotionWarpingUtilities::ExtractComponentSpacePose(Montage,Bones,W.EndTime,false,Pose);
        const FTransform Inv(Visual.GetRotation().Inverse());
        Offset=(Inv*Pose.GetComponentSpaceTransform(FCompactPoseBoneIndex(0))).GetRelativeTransform(
            Inv*Pose.GetComponentSpaceTransform(FCompactPoseBoneIndex(1)));
    }
    if(!TransformValid(Offset)||!TransformValid(Visual))return false;
    Out.WindowStart=W.StartTime;Out.WindowEnd=W.EndTime;Out.Length=Montage->GetPlayLength();Out.RateScale=Montage->RateScale;
    Out.RootRelativeToAttach=Offset;Out.VisualRelative=Visual;
    Out.RotationTimeMultiplier=M->WarpRotationTimeMultiplier;
    Out.AdditionalRotation=M->AdditionalRotationOffset.Quaternion();
    // Original Check Vertical Run Ledge uses the attach bone at its notify.
    // Extract the exact immutable asset pose in the admitted skeleton, using
    // the same compact root/attach convention as the existing warp utility.
    if(NativeAstVerticalRunMontage(Montage,84)||NativeAstVerticalRunMontage(Montage,85)){
        auto* Asset=Mesh->GetSkeletalMeshAsset();
        const auto& Skeleton=Asset->GetRefSkeleton();
        const int32 Index=Skeleton.FindBoneIndex(TEXT("attach"));
        if(Index<=0)return false;
        TArray<FBoneIndexType> Indices{0,FBoneIndexType(Index)};
        Skeleton.EnsureParentsExistAndSort(Indices);
        if(Indices.Num()!=2||Indices[1]!=Index)return false;
        FBoneContainer Bones(Indices,UE::Anim::FCurveFilterSettings(UE::Anim::ECurveFilterMode::DisallowAll),*Asset);
        for(const auto& N:Montage->Notifies)if(N.NotifyName==TEXT("AN_WallRunCheckLedge_C")){
            if(Out.VerticalCheckAttachZ)return false;
            FCSPose<FCompactPose> Pose;
            UMotionWarpingUtilities::ExtractComponentSpacePose(Montage,Bones,N.GetTriggerTime(),false,Pose);
            const auto Relative=Pose.GetComponentSpaceTransform(FCompactPoseBoneIndex(1)).GetRelativeTransform(
                Pose.GetComponentSpaceTransform(FCompactPoseBoneIndex(0)));
            const double Z=Visual.TransformPosition(Relative.GetLocation()).Z;
            if(!TransformValid(Relative)||!FMath::IsFinite(Z)||FMath::Abs(Z)>300.)return false;
            Out.VerticalCheckAttachZ=Z;
        }
        if(!Out.VerticalCheckAttachZ)return false;
    }
    Out.FrontWarpOffset=FVector(0,0,.5); // actual SetWarpTargets authored pin
    return FMath::IsFinite(Out.RateScale)&&Out.RateScale>0;
}

bool CaptureAstAirWarpProfile(UAnimMontage* Montage,UMotionWarpingComponent* Warp,FNativeAstAirWarpProfile& Out){
    auto* Adapter=IsValid(Warp)?Warp->GetOwnerAdapter():nullptr;
    return Adapter&&CaptureWarpProfile(Montage,Adapter->GetMesh(),Adapter,Out);
}

bool NativeAstVerticalRunMontage(UAnimMontage* M,uint64 Asset){
    if(!IsValid(M)||Asset<84||Asset>87)return false;
    const TCHAR* Names[]={TEXT("DistanceVerticalWallRunUp_Montage"),TEXT("VerticalWallRunUp_Montage"),
        TEXT("VerticalWallRunUpSuccess_Montage"),TEXT("VerticalWallRunUpFreeHangSuccess_Montage")};
    const FString Name=Names[Asset-84];
    return M->GetPathName()==FString(TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/VerticalWallRunUp/"))+Name+TEXT(".")+Name;
}
static bool BuildVerticalRunProfile(const FNativeAstAirCandidate& C,const FNativeAstAirWarpProfile& Warp,
    FNativeAstVerticalRunProfile& Out){
    Out={};
    auto* M=C.Montage.Get();const bool Success=C.ParkourType>=86;
    if(!NativeAstVerticalRunMontage(M,C.ParkourType)||
       C.InState!=(Success?4:2)||C.OutState!=(Success?3:0)||C.ClimbStyle!=uint8(C.ParkourType==87)||
       Warp.bPlanarHangUp||Warp.bPlanarLowerDrop||Warp.bPlanarBackHop||Warp.bPlanarVerticalRun||
       Warp.Length!=M->GetPlayLength()||Warp.RateScale!=1.||
       !TransformValid(Warp.RootRelativeToAttach)||!TransformValid(Warp.VisualRelative)||
       FMath::Abs(Warp.RootRelativeToAttach.GetLocation().Y)>3.2||
       !(Warp.WindowStart>=0&&Warp.WindowEnd>Warp.WindowStart&&Warp.WindowEnd<=Warp.Length))return false;
    FNativeAstVerticalRunProfile P;P.Candidate=C;P.Warp=Warp;
    bool Branch=false,Blend=false,Check=false;
    for(const auto& N:M->Notifies){
        const auto Name=N.NotifyName.ToString();
        const double Start=N.GetTriggerTime(),End=N.GetEndTriggerTime();
        if(!FMath::IsFinite(Start)||!FMath::IsFinite(End)||Start<0||End<Start||End>Warp.Length+1.e-4)return false;
        if(Name==TEXT("PoseSearchBranchIn")){
            // PoseSearchDatabase.cpp GetSamplingRange uses authored GetTime
            // and GetDuration, not animation-event trigger offsets. In
            // particular UE adds +0.0001 at an authored time-zero notify.
            // Keep the real event timing for blend/check, but use the exact
            // authored inclusive branch range for selector/owner admission.
            const double AuthoredStart=N.GetTime(),AuthoredEnd=N.GetTime()+N.GetDuration();
            if(Branch||!N.NotifyStateClass||!FMath::IsFinite(AuthoredStart)||!FMath::IsFinite(AuthoredEnd)||
               AuthoredStart<0||AuthoredEnd<=AuthoredStart||AuthoredEnd>Warp.Length+1.e-4)return false;
            Branch=true;P.BranchStart=AuthoredStart;P.BranchEnd=AuthoredEnd;
        }else if(Name==TEXT("AN_WallRunCheckLedge_C")){
            if(Check||Success||End!=Start||!N.Notify||
               N.Notify->GetClass()->GetPathName()!=TEXT("/AST_ParkourSystem/Character/Animation/AnimNotifies/AN_WallRunCheckLedge.AN_WallRunCheckLedge_C"))return false;
            Check=true;P.CheckLedgeTime=Start;
        }else if(Name==TEXT("BP_NotifyState_TraversalBlendOut_C")){
            if(Blend||End<=Start)return false;Blend=true;P.BlendStart=Start;P.BlendEnd=End;
        }
    }
    if(!Branch||!Blend||Check==Success||bool(Warp.VerticalCheckAttachZ)==Success||P.BranchEnd>=Warp.WindowEnd||
       P.BlendStart<=Warp.WindowEnd||(!Success&&!(P.CheckLedgeTime>Warp.WindowEnd&&P.CheckLedgeTime<P.BlendStart)))return false;
    P.Warp.bPlanarVerticalRun=true;Out=MoveTemp(P);return true;
}
bool CaptureNativeAstVerticalRunProfile(const FNativeAstAirCandidate& C,UMotionWarpingComponent* Warp,
    FNativeAstVerticalRunProfile& Out){
    Out={};FNativeAstAirWarpProfile P;
    return CaptureAstAirWarpProfile(C.Montage.Get(),Warp,P)&&BuildVerticalRunProfile(C,P,Out);
}
bool NativeAstVerticalLedgeCheckCrossed(const FNativeAstVerticalRunProfile& P,double From,double To){
    // Crossing is reconstructed from retained clip position. Never fire a
    // Blueprint notify or a second motor during rollback/replay.
    return P.Warp.bPlanarVerticalRun&&(P.Candidate.ParkourType==84||P.Candidate.ParkourType==85)&&
        NativeAstVerticalRunMontage(P.Candidate.Montage.Get(),P.Candidate.ParkourType)&&
        FMath::IsFinite(From)&&FMath::IsFinite(To)&&From>=0&&To>=From&&To<=P.Warp.Length&&
        P.CheckLedgeTime>P.Warp.WindowEnd&&P.CheckLedgeTime<P.BlendStart&&
        From<P.CheckLedgeTime&&To>=P.CheckLedgeTime;
}

static bool BuildNativeAstCatchDefinitionImpl(const FNativeAstAirCandidate& C,const FNativeAstAirWarpProfile& P,
    int Side,double Radius,double Half,double Mass,bool Grounded,FNativeAstCatchDefinition& Out,bool HangUp=false,bool Hop=false,bool LowerDrop=false,bool VerticalStart=false,bool VerticalSuccess=false){
    Out={};
    const bool BackHop=Hop&&NativeAstBackHopAsset(C.ParkourType);
    if(unsigned(Grounded)+unsigned(HangUp)+unsigned(Hop)+unsigned(LowerDrop)+unsigned(VerticalStart)+unsigned(VerticalSuccess)>1||
       P.bPlanarLowerDrop||P.bPlanarBackHop||P.bPlanarVerticalRun)return false;
    FNativeAstVerticalRunProfile Vertical;
    if((VerticalStart||VerticalSuccess)&&(!BuildVerticalRunProfile(C,P,Vertical)||
       (VerticalStart?!nativeVerticalStartAsset(C.ParkourType):(C.ParkourType!=86&&C.ParkourType!=87))))return false;
    auto* M=C.Montage.Get();
    const bool CorrectType=VerticalSuccess?(C.ParkourType==86||C.ParkourType==87)&&C.ClimbStyle==uint8(C.ParkourType==87):VerticalStart?nativeVerticalStartAsset(C.ParkourType):LowerDrop?((C.ParkourType==78||C.ParkourType==79)&&C.ClimbStyle==uint8(C.ParkourType==79)&&!P.bPlanarHangUp&&P.RateScale==1.):Hop?(BackHop?(NativeAstBackHopMontage(M,C.ParkourType)&&C.ClimbStyle==uint8(C.ParkourType>=82)):(NativeAstHopAsset(C.ParkourType)&&C.ClimbStyle==nativeVerticalHopDestinationStyle(C.ParkourType))):HangUp?(NativeAstHangUpAsset(C.ParkourType)&&C.ClimbStyle==uint8(C.ParkourType==26)):
        Grounded?(NativeAstGroundCatchAsset(C.ParkourType)&&C.ClimbStyle==uint8(C.ParkourType>=3)):
        ((C.ParkourType==94&&C.ClimbStyle==0)||(C.ParkourType==95&&C.ClimbStyle==1));
    if(!IsInGameThread()||!IsValid(M)||!CorrectType||
       (VerticalStart?(C.InState!=2||C.OutState!=0):Hop?(C.InState!=7||C.OutState!=3||P.bPlanarHangUp||P.RateScale!=nativeHopRateScale(C.ParkourType)):HangUp?(C.InState!=6||C.OutState!=0):(C.InState!=4||C.OutState!=3))||
       (Side!=-1&&Side!=1)||!FMath::IsFinite(Radius)||Radius<=0||!FMath::IsFinite(Half)||Half<Radius||
       !FMath::IsFinite(Mass)||Mass<=0||Mass>500||
       P.Length!=M->GetPlayLength()||P.RateScale!=M->RateScale||
       !(P.WindowStart>=0&&P.WindowEnd>P.WindowStart&&P.WindowEnd<=P.Length)||
       !TransformValid(P.RootRelativeToAttach)||!TransformValid(P.VisualRelative))return false;
#if !WITH_EDITOR
    // This first GP040 catalogue is scoped to the existing editor NP pilot.
    // No fabricated content revision on an unverified cooked build.
    return false;
#else
    uint64 AssetRevision=14695981039346656037ULL;
    auto HashText=[&](const FString& S){
        FTCHARToUTF8 Utf8(*S);pwg::field::hashWord(AssetRevision,uint64(Utf8.Length()));
        for(int32 I=0;I<Utf8.Length();++I){AssetRevision^=uint8(Utf8.Get()[I]);AssetRevision*=1099511628211ULL;}
    };
    auto HashAsset=[&](const UObject* Asset){
        if(!IsValid(Asset))return false;
        const auto Hash=Asset->GetPackage()->GetSavedHash();
        if(Hash==FIoHash::Zero)return false;
        HashText(Asset->GetPathName());HashText(LexToString(Hash));return true;
    };
    if(!HashAsset(M)||!M->GetSkeleton()||!HashAsset(M->GetSkeleton())||M->SlotAnimTracks.Num()!=1){
        if(HangUp)UE_LOG(LogTemp,Display,TEXT("GP040_HANG_DEF_REFUSE type=%u stage=hash_or_tracks tracks=%d"),unsigned(C.ParkourType),M->SlotAnimTracks.Num());
        return false;
    }
    for(const auto& Segment:M->SlotAnimTracks[0].AnimTrack.AnimSegments)
        if(!HashAsset(Segment.GetAnimReference())){
            if(HangUp)UE_LOG(LogTemp,Display,TEXT("GP040_HANG_DEF_REFUSE type=%u stage=segment_hash"),unsigned(C.ParkourType));
            return false;
        }
    // Warp target origin is the exact ledge, facing inward (original AST
    // MakeFromX(-Normal)). The engine's attach-root offset refers to feet.
    const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
    const FTransform Feet=P.RootRelativeToAttach*FTransform(Facing,P.FrontWarpOffset);
    const FQuat ActorRot=P.AdditionalRotation*Feet.GetRotation();
    const FTransform Actor(ActorRot,Feet.GetLocation()-ActorRot.RotateVector(P.VisualRelative.GetLocation()));
    const FTransform Mesh=P.VisualRelative*Actor;
    const auto Tail=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(M,float(P.WindowEnd),float(P.Length));
    const FTransform End=Actor.GetRelativeTransform(Mesh)*(Tail*Mesh);
    const FVector Offset=End.GetLocation();
    if(HangUp)UE_LOG(LogTemp,Display,TEXT("GP040_HANG_AUTHORED type=%u side=%d window=%s tail=%s end=%s up=%s lateral=%.6f"),
        unsigned(C.ParkourType),Side,*Actor.ToString(),*Tail.ToString(),*End.ToString(),*End.GetRotation().GetUpVector().ToString(),Offset.Y);
    if(BackHop)UE_LOG(LogTemp,Display,TEXT("GP040_BACKHOP_AUTHORED type=%u side=%d window=%s end=%s"),unsigned(C.ParkourType),Side,*Actor.ToString(),*End.ToString());
    if(BackHop&&(FMath::Abs(Actor.GetLocation().Y)>15.||FMath::Abs(Offset.Y)>15.||
       !Actor.GetRotation().GetUpVector().Equals(FVector::UpVector,1.e-4)))return false;
    if(!TransformValid(End)||(!VerticalStart&&!HangUp&&!BackHop&&FMath::Abs(Offset.Y)>(LowerDrop?1.:.5))||
       !End.GetRotation().GetUpVector().Equals(FVector::UpVector,1.e-4)||
       FMath::Abs(Offset.X)>300||FMath::Abs(Offset.Z)>(VerticalStart?1000.:300.))return false;
    if(VerticalStart){
        // No grip at the descending tail. Its endpoint is not a hang or
        // a floor destination; use the actual native solver for release.
        if(!Actor.GetRotation().GetUpVector().Equals(FVector::UpVector,1.e-4))return false;
    }else if(HangUp){
        // Final center is an authored landing, not a ledge grip.
        // Exact top support/capsule clearance is checked by live owner.
        // CP62 measured original bilateral endpoints: 5.36 cm braced,
        // 12.76 cm free; window <=13.58. Explicit 2D adaptation for these
        // exact assets only, retaining authored X/Z and upright capsule.
        if(Side*Offset.X>=0||Offset.Z<=0||FMath::Abs(Offset.Y)>15.||
           FMath::Abs(Actor.GetLocation().Y)>15.||
           !Actor.GetRotation().GetUpVector().Equals(FVector::UpVector,1.e-4))return false;
    }else if(Side*Offset.X<=Radius||Offset.Z>=0||FMath::Abs(Offset.X)>200||FMath::Abs(Offset.Z)>200)return false;
    // Canonicalize authored center offsets to .01 cm, never use client
    // transforms as the definition. Different pawn/asset revisions differ.
    auto Q=[](double V){return FMath::RoundToInt64(V*100.);};
    auto Canon=[&](double V){return double(Q(V))*.01;};
    ActionDefinition D;
    D.id=uint64(C.ParkourType)*2+uint64(Side>0);
    D.asset=C.ParkourType;D.assetRevision=AssetRevision;
    uint64 Revision=14695981039346656037ULL;
    for(auto N:{uint64(1),AssetRevision,D.id,uint64(Q(Radius)),uint64(Q(Half)),uint64(Q(Mass)),
               uint64(Q(Offset.X)),uint64(Q(Offset.Z))})pwg::field::hashWord(Revision,N);
    if(HangUp)for(auto N:{uint64(2),uint64(Q(Actor.GetLocation().X)),uint64(Q(Actor.GetLocation().Z))})pwg::field::hashWord(Revision,N);
    if(LowerDrop)pwg::field::hashWord(Revision,uint64(78)); // distinct Ground action contract
    if(BackHop)pwg::field::hashWord(Revision,uint64(80)); // distinct turning successor
    if(VerticalStart||VerticalSuccess){
        for(auto N:{uint64(VerticalSuccess?86:84),uint64(Q(Vertical.CheckLedgeTime*1000.)),uint64(Q(Vertical.BlendStart*1000.)),
                    uint64(Q(Actor.GetLocation().X)),uint64(Q(Actor.GetLocation().Z)),
                    uint64(Q(Vertical.Warp.VerticalCheckAttachZ.value_or(0.)))})pwg::field::hashWord(Revision,N);
    }
    D.revision=Revision;D.profile=Revision;D.length=P.Length;D.velocitySpace=RootVelocitySpace::World;
    D.modes=(HangUp||VerticalStart)?std::array<DriveMode,PhaseCount>{DriveMode::Supported,DriveMode::Supported,DriveMode::Supported,DriveMode::Supported}:
        std::array<DriveMode,PhaseCount>{DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
    D.supportRoles.fill(Role::Front);
    // Initial bounded PWG policy: supported approach, max 3 body weights
    // of force, limited 6 m/s intent and 20 cm grip error. Requires actual
    // physical acceptance testing; these values are not copied from AST.
    const double CanonMass=Canon(Mass);
    D.limits[0]={600.,CanonMass*981.*3.,20.,12.};
    D.limits[1]=D.limits[0];
    if(HangUp){
        D.limits[2]=D.limits[3]=D.limits[0];
        // Retain original authored window-end and terminal center in the
        // existing phase offsets. Supported mode never applies grip correction.
        D.gripOffsets[0]={Canon(Actor.GetLocation().X),Canon(Actor.GetLocation().Z)};
        D.gripOffsets[2]=D.gripOffsets[3]={Canon(Offset.X),Canon(Offset.Z)};
    }
    D.gripOffsets[1]={Canon(Offset.X),Canon(Offset.Z)};
    if(VerticalStart){D.limits[2]=D.limits[3]=D.limits[0];D.gripOffsets.fill({});}
    if(!D.valid())return false;
    Out.Candidate=C;Out.Warp=P;Out.Warp.bPlanarHangUp=HangUp;Out.Warp.bPlanarLowerDrop=LowerDrop;Out.Warp.bPlanarBackHop=BackHop;Out.Definition=D;Out.OutwardSide=Side;
    Out.RadiusCm=Canon(Radius);Out.HalfHeightCm=Canon(Half);
    Out.Required=(HangUp||VerticalStart)?std::array<uint8_t,PhaseCount>{bit(Role::Front),bit(Role::Front),bit(Role::Front),bit(Role::Front)}:
        std::array<uint8_t,PhaseCount>{bit(Role::Front),bit(Role::Front),0,0};
    if(Hop||VerticalSuccess)Out.Required[0]|=bit(Role::Support);
    Out.Grips=(HangUp||VerticalStart)?std::array<uint8_t,PhaseCount>{0,0,0,0}:std::array<uint8_t,PhaseCount>{0,bit(Role::Front),0,0};
    if(VerticalStart){Out.Warp=Vertical.Warp;Out.VerticalStart=std::make_shared<const FNativeAstVerticalRunProfile>(MoveTemp(Vertical));}
    if(VerticalSuccess){Out.Warp=Vertical.Warp;Out.VerticalSuccess=std::make_shared<const FNativeAstVerticalRunProfile>(MoveTemp(Vertical));}
    return true;
#endif
}

bool BuildNativeAstVerticalStartDefinition(const FNativeAstAirCandidate& C,const FNativeAstAirWarpProfile& P,
    int Side,double Radius,double Half,double Mass,FNativeAstCatchDefinition& Out){
    return BuildNativeAstCatchDefinitionImpl(C,P,Side,Radius,Half,Mass,false,Out,false,false,false,true);
}
bool BuildNativeAstVerticalSuccessDefinition(const FNativeAstAirCandidate& C,const FNativeAstAirWarpProfile& P,
    int Side,double Radius,double Half,double Mass,FNativeAstCatchDefinition& Out){
    // Same bounded Catch acquisition and final Front grip, plus the exact
    // predecessor Support during Approach. Not admitted as a fresh action.
    return BuildNativeAstCatchDefinitionImpl(C,P,Side,Radius,Half,Mass,false,Out,false,false,false,false,true);
}
bool BuildNativeAstCatchDefinition(const FNativeAstAirCandidate& C,const FNativeAstAirWarpProfile& P,
    int Side,double Radius,double Half,double Mass,FNativeAstCatchDefinition& Out){
    return BuildNativeAstCatchDefinitionImpl(C,P,Side,Radius,Half,Mass,false,Out);
}
bool BuildNativeAstGroundCatchDefinition(const FNativeAstAirCandidate& C,const FNativeAstAirWarpProfile& P,
    int Side,double Radius,double Half,double Mass,FNativeAstCatchDefinition& Out){
    return BuildNativeAstCatchDefinitionImpl(C,P,Side,Radius,Half,Mass,true,Out);
}

bool BuildNativeAstHangUpDefinition(const FNativeAstAirCandidate& C,const FNativeAstAirWarpProfile& P,
    int Side,double Radius,double Half,double Mass,FNativeAstCatchDefinition& Out){
    return BuildNativeAstCatchDefinitionImpl(C,P,Side,Radius,Half,Mass,false,Out,true);
}

bool BuildNativeAstHopDefinition(const FNativeAstAirCandidate& C,const FNativeAstAirWarpProfile& P,
    int Side,double Radius,double Half,double Mass,FNativeAstCatchDefinition& Out){
    if(!NativeAstHopAsset(C.ParkourType)){Out={};return false;}
    return BuildNativeAstCatchDefinitionImpl(C,P,Side,Radius,Half,Mass,false,Out,false,true);
}
bool NativeAstBackHopMontage(UAnimMontage* M,uint64 Asset){
    if(!IsValid(M)||!NativeAstBackHopAsset(Asset))return false;
    const TCHAR* Names[]={TEXT("BracedBackHopLeft_Montage"),TEXT("BracedBackHopRight_Montage"),
        TEXT("FreeHangBackHopLeft_Montage"),TEXT("FreeHangBackHopRight_Montage")};
    const FString Name=Names[Asset-80];
    return M->GetPathName()==FString(TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Hop/"))+Name+TEXT(".")+Name;
}
bool BuildNativeAstBackHopDefinition(const FNativeAstAirCandidate& C,const FNativeAstAirWarpProfile& P,
    int Side,double Radius,double Half,double Mass,FNativeAstCatchDefinition& Out){
    if(!NativeAstBackHopAsset(C.ParkourType)){Out={};return false;}
    return BuildNativeAstCatchDefinitionImpl(C,P,Side,Radius,Half,Mass,false,Out,false,true);
}

bool BuildNativeAstLowerDropDefinition(const FNativeAstAirCandidate& C,const FNativeAstAirWarpProfile& P,
    int Side,double Radius,double Half,double Mass,FNativeAstCatchDefinition& Out){
    return BuildNativeAstCatchDefinitionImpl(C,P,Side,Radius,Half,Mass,false,Out,false,false,true);
}
// Immutable authored yaw derived from the exact selected asset and clip
// position. No live actor rotation or unreplicated per-pawn accumulator.
static bool TurningPoseAt(UAnimMontage* Asset,const FNativeAstAirWarpProfile& P,int Side,double Position,FTransform& Out){
    Out=FTransform::Identity;
    if(!IsInGameThread()||!IsValid(Asset)||P.bPlanarHangUp||
       (Side!=-1&&Side!=1)||!FMath::IsFinite(Position)||Position<0||Position>P.Length||
       P.Length!=Asset->GetPlayLength()||P.WindowEnd<=0||P.WindowEnd>P.Length)return false;
    const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
    const FTransform Feet=P.RootRelativeToAttach*FTransform(Facing,P.FrontWarpOffset);
    const FQuat ActorRot=P.AdditionalRotation*Feet.GetRotation();
    const FTransform Window(ActorRot,Feet.GetLocation()-ActorRot.RotateVector(P.VisualRelative.GetLocation()));
    const FTransform WindowMesh=P.VisualRelative*Window;
    const auto Prefix=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,0.f,float(P.WindowEnd));
    const FTransform StartMesh=Prefix.Inverse()*WindowMesh;
    const FTransform M=Position<=P.WindowEnd?
        UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,0.f,float(Position))*StartMesh:
        UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,float(P.WindowEnd),float(Position))*WindowMesh;
    Out=P.VisualRelative.Inverse()*M;
    return TransformValid(Out)&&Out.GetRotation().GetUpVector().Equals(FVector::UpVector,1.e-4);
}

bool NativeAstLowerDropPoseAt(UAnimMontage* Asset,const FNativeAstAirWarpProfile& P,int Side,double Position,FTransform& Out){
    return P.bPlanarLowerDrop&&!P.bPlanarBackHop&&TurningPoseAt(Asset,P,Side,Position,Out);
}
bool NativeAstBackHopPoseAt(UAnimMontage* Asset,const FNativeAstAirWarpProfile& P,int Side,double Position,FTransform& Out){
    if(!P.bPlanarBackHop||P.bPlanarLowerDrop)return false;
    for(uint64 Type=80;Type<=83;++Type)if(NativeAstBackHopMontage(Asset,Type))return TurningPoseAt(Asset,P,Side,Position,Out);
    return false;
}

bool NativeAstCatchCatalogueValid(const TArray<FNativeAstCatchDefinition>& Entries){
    if(Entries.Num()<4||Entries.Num()>84||Entries.Num()%2)return false;
    const bool Vault=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault11"));
    const bool Vault6=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault6"));
    const bool VaultRun=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRun"));
    const bool Vault5=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault5"));
    if(int(Vault)+int(Vault6)+int(VaultRun)+int(Vault5)>1)return false;
    const bool Hop=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Hop"));
    const bool Hang=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HangUp"));
    const bool Ground=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundWitness"));
    const bool Drop=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040LowerDrop"));
    const bool BackHop=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHop"));
    const bool Vertical=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VerticalRun"));
    uint64 Mask=0;uint16 DownMask=0;uint16 WalkMask=0;uint8 Vault5Mask=0;
    for(const auto& X:Entries){
        const auto Type=X.Candidate.ParkourType;
        if(Type==5){
#if PWGV3_WITH_BOX2D32 && WITH_EDITOR
            if(!Vault5||!X.Vault5||X.Vault11||X.VaultRun||X.VerticalStart||X.VerticalSuccess||
               (X.OutwardSide!=-1&&X.OutwardSide!=1)||X.Vault5->side!=X.OutwardSide||
               X.Candidate.ClimbStyle!=1||X.Candidate.InState!=4||X.Candidate.OutState!=3||
               !X.Candidate.Montage.IsValid()||X.Candidate.Montage!=X.Vault5->warp.active.asset||
               !X.Definition.valid()||X.Definition.asset!=5||X.Definition.id!=uint64(10+(X.OutwardSide>0))||
               X.Definition.revision!=X.Vault5->action.revision||X.Definition.profile!=X.Vault5->action.profile||
               X.Definition.assetRevision!=X.Vault5->action.assetRevision||X.Required!=d32::vaultbraced::Required||X.Grips!=d32::vaultbraced::Grips||
               X.RadiusCm!=30.||X.HalfHeightCm!=86.)return false;
            const uint8 Bit=uint8(1u<<(X.OutwardSide>0?1:0));if(Vault5Mask&Bit)return false;Vault5Mask|=Bit;continue;
#else
            return false;
#endif
        }
        if(X.Vault5)return false;
        const int Base=Type==94?0:Type==95?2:Type==2?4:Type==4?6:Type==1?8:Type==3?10:Type==25?12:Type==26?14:Type==36?16:Type==38?18:Type==78?20:Type==79?22:Type==11?24:Type==6?26:Type==14?28:Type==15?30:NativeAstBackHopAsset(Type)?32+2*(Type-80):(nativeVerticalStartAsset(Type)||nativeVerticalSuccessAsset(Type))?40+2*(Type-84):Type==37?48:Type==39?50:Type==56?52:Type==57?54:Type==12?72:Type==13?74:Type==8?76:Type==7?78:Type==9?80:Type==10?82:nativeDownHopAsset(Type)?56+2*(Type<44?Type-40:Type-54):-1;
        if(Base<0||(X.OutwardSide!=-1&&X.OutwardSide!=1)||!X.Candidate.Montage.IsValid()||
           X.Definition.id!=uint64(Type)*2+uint64(X.OutwardSide>0)||X.Definition.asset!=Type||
           !X.Definition.valid()||X.Candidate.ClimbStyle!=uint8(Type==95||Type==3||Type==4||Type==26||Type==79||Type==82||Type==83||Type==87||nativeVerticalHopDestinationStyle(Type)==1||NativeAstVaultRunAsset(Type)))return false;
        if(bool(X.Vault11)!=NativeAstStationaryVaultAsset(Type)||bool(X.VaultRun)!=NativeAstVaultRunAsset(Type))return false;
        if(NativeAstLowerDropAsset(Type)!=X.Warp.bPlanarLowerDrop)return false;
        if(nativeVerticalStartAsset(Type)!=bool(X.VerticalStart)||nativeVerticalSuccessAsset(Type)!=bool(X.VerticalSuccess)||(nativeVerticalStartAsset(Type)||nativeVerticalSuccessAsset(Type))!=X.Warp.bPlanarVerticalRun||
           (X.VerticalStart&&(!NativeAstVerticalRunMontage(X.Candidate.Montage.Get(),Type)||
            X.VerticalStart->Candidate.Montage!=X.Candidate.Montage||X.VerticalStart->Candidate.ParkourType!=Type))||
           (X.VerticalSuccess&&(!NativeAstVerticalRunMontage(X.Candidate.Montage.Get(),Type)||
            X.VerticalSuccess->Candidate.Montage!=X.Candidate.Montage||X.VerticalSuccess->Candidate.ParkourType!=Type)))return false;
        if(NativeAstBackHopAsset(Type)!=X.Warp.bPlanarBackHop||
           (NativeAstBackHopAsset(Type)&&!NativeAstBackHopMontage(X.Candidate.Montage.Get(),Type)))return false;
        const int Index=Base+(X.OutwardSide>0?1:0);
        if(Type==7||Type==8||Type==9||Type==10||Type==12||Type==13){const uint16 Bit=uint16(1)<<(Index-72);if(WalkMask&Bit)return false;WalkMask|=Bit;}
        else if(Base>=56){const uint16 Bit=uint16(1)<<(Index-56);if(DownMask&Bit)return false;DownMask|=Bit;}
        else {const uint64 Bit=uint64(1)<<Index;if(Mask&Bit)return false;Mask|=Bit;}
    }
    // Every enabled group is a complete pair of styles and mirrored
    // sides. The air + attached catalogue is independent of the ground
    // witness. A hang flag requires both attached assets, not a partial
    // or accidentally accepted ground-only catalogue.
    if(Vault5Mask!=(Vault5?3:0))return false;
    if((Mask&0x000f)!=0x000f)return false;
    if((Mask&0xf000)!=(Hang?0xf000:0))return false;
    constexpr uint64 UpMask=uint64(0xf0000)|(uint64(0xff)<<48);
    if((Mask&UpMask)!=(Hop?UpMask:0)||DownMask!=(Hop?0xffff:0))return false;
    if((Mask&0xf00000)!=(Drop?0xf00000:0))return false;
    constexpr uint64 BackMask=uint64(0xff)<<32;
    if((Mask&BackMask)!=(BackHop?BackMask:0))return false;
    constexpr uint64 VerticalMask=uint64(0xff)<<40;
    if((Mask&VerticalMask)!=(Vertical?VerticalMask:0))return false;
    const auto VaultMask=Mask&0x03000000;
    if(Vault?(VaultMask!=0&&VaultMask!=0x03000000):VaultMask!=0)return false;
    const auto Vault6Mask=Mask&0x0c000000;
    if(Vault6?(Vault6Mask!=0&&Vault6Mask!=0x0c000000):Vault6Mask!=0)return false;
    if((Mask&0xf0000000u)!=(VaultRun?0xf0000000u:0u)||WalkMask!=(VaultRun?4095:0))return false;
    const auto GroundMask=Mask&0x0ff0;
    return Ground? (GroundMask==0||GroundMask==0x00f0||GroundMask==0x0f00||GroundMask==0x0ff0):GroundMask==0;
}

#if PWGV3_WITH_BOX2D32 && WITH_EDITOR
static EAstAirCapture AppendNativeAstMovingVaultCatalogue(UWorld* World,UClass* Library,
        USkeletalMeshComponent* Mesh,UMotionWarpingBaseAdapter* Adapter,double Radius,double Half,double Mass,
        TArray<FNativeAstCatchDefinition>& Complete){
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    TArray<FNativeAstAirCandidate> Rows;
    for(double Speed:{150.,300.}){
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=Speed;
        TArray<FNativeAstAirCandidate> Candidates;
        if(ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)!=EAstAirCapture::Captured)return EAstAirCapture::SchemaChanged;
        for(uint8 Type:{uint8(14),uint8(15)}){
            const auto* Row=Candidates.FindByPredicate([Type](const auto& X){return X.ParkourType==Type;});
            if(!Row||Candidates.FilterByPredicate([Type](const auto& X){return X.ParkourType==Type;}).Num()!=1||
               Row->InState!=1||Row->OutState!=0||Row->ClimbStyle!=1)return EAstAirCapture::SchemaChanged;
            if(Speed==150.)Rows.Add(*Row);
            else {
                const auto* Prior=Rows.FindByPredicate([Type](const auto& X){return X.ParkourType==Type;});
                if(!Prior||Prior->Montage.Get()!=Row->Montage.Get()||Prior->InState!=Row->InState||Prior->OutState!=Row->OutState||Prior->ClimbStyle!=Row->ClimbStyle)return EAstAirCapture::SchemaChanged;
            }
        }
    }
    // CP617/631: both measured grounded walk contracts, with distinct assets.
    // Never replace an actual selected montage or pose-search sample.
    {
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=165;
        TArray<FNativeAstAirCandidate> Candidates;
        if(ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)!=EAstAirCapture::Captured)return EAstAirCapture::SchemaChanged;
        for(uint8 Type:{uint8(12),uint8(13)}){
            const auto* Row=Candidates.FindByPredicate([Type](const auto& X){return X.ParkourType==Type;});
            if(!Row||Candidates.FilterByPredicate([Type](const auto& X){return X.ParkourType==Type;}).Num()!=1||
               Row->InState!=1||Row->OutState!=0||Row->ClimbStyle!=1)return EAstAirCapture::SchemaChanged;
            Rows.Add(*Row);
        }
    }
    // CP636: thin self-contained Walk8, independent exact width and actual row.
    {
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=20;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=165;
        TArray<FNativeAstAirCandidate> Candidates;
        if(ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)!=EAstAirCapture::Captured)return EAstAirCapture::SchemaChanged;
        for(uint8 Type:{uint8(7),uint8(8)}){
            const auto* Row=Candidates.FindByPredicate([Type](const auto& X){return X.ParkourType==Type;});
            if(!Row||Candidates.FilterByPredicate([Type](const auto& X){return X.ParkourType==Type;}).Num()!=1||Row->InState!=1||Row->OutState!=0||Row->ClimbStyle!=1)return EAstAirCapture::SchemaChanged;
            Rows.Add(*Row);
        }
    }
    // CP641: exact thin running hurdle rows at the certified gait.
    {
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=20;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=300;
        TArray<FNativeAstAirCandidate> Candidates;
        if(ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)!=EAstAirCapture::Captured)return EAstAirCapture::SchemaChanged;
        for(uint8 Type:{uint8(9),uint8(10)}){
            const auto* Row=Candidates.FindByPredicate([Type](const auto& X){return X.ParkourType==Type;});
            if(!Row||Candidates.FilterByPredicate([Type](const auto& X){return X.ParkourType==Type;}).Num()!=1||Row->InState!=1||Row->OutState!=0||Row->ClimbStyle!=1)return EAstAirCapture::SchemaChanged;
            Rows.Add(*Row);
        }
    }
    for(const auto& Row:Rows)for(int Side:{-1,1}){
        auto Run=Row.ParkourType==7?d32::vaultowner::CaptureRun<7>(Row,Mesh,Side,Radius,Half,Mass):Row.ParkourType==8?d32::vaultowner::CaptureRun<8>(Row,Mesh,Side,Radius,Half,Mass):Row.ParkourType==9?d32::vaultowner::CaptureRun<9>(Row,Mesh,Side,Radius,Half,Mass):Row.ParkourType==10?d32::vaultowner::CaptureRun<10>(Row,Mesh,Side,Radius,Half,Mass):Row.ParkourType==12?d32::vaultowner::CaptureRun<12>(Row,Mesh,Side,Radius,Half,Mass):Row.ParkourType==13?d32::vaultowner::CaptureRun<13>(Row,Mesh,Side,Radius,Half,Mass):Row.ParkourType==14?d32::vaultowner::CaptureRun<14>(Row,Mesh,Side,Radius,Half,Mass):d32::vaultowner::CaptureRun<15>(Row,Mesh,Side,Radius,Half,Mass);
        if(!Run)return EAstAirCapture::SchemaChanged;
        const auto& Captured=Run->captured;
        if(Adapter&&(!Captured.warp.visual.GetLocation().Equals(Adapter->GetBaseVisualTranslationOffset(),1.e-5)||
           !Captured.warp.visual.GetRotation().Equals(Adapter->GetBaseVisualRotationOffset(),1.e-5)))return EAstAirCapture::SchemaChanged;
        FNativeAstCatchDefinition D;D.Candidate=Row;D.Definition=Captured.trusted.action;
        D.Required=Captured.trusted.required;D.Grips=Captured.trusted.grips;D.OutwardSide=Side;
        D.RadiusCm=Radius;D.HalfHeightCm=Half;
        D.VaultRun=std::make_shared<const d32::vaultowner::DefinitionRun>(std::move(*Run));
        Complete.Add(MoveTemp(D));
    }
    return EAstAirCapture::Captured;
}
#endif

EAstAirCapture CaptureNativeAstCatchCatalogue(APawn& Pawn,double Radius,double Half,double Mass,TArray<FNativeAstCatchDefinition>& Out){
    Out.Reset();
    if(!IsInGameThread()||!IsValid(&Pawn))return EAstAirCapture::Invalid;
    auto* Warp=Pawn.FindComponentByClass<UMotionWarpingComponent>();
    auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
    auto* Mover=Pawn.FindComponentByClass<UMoverComponent>();
    auto* Mesh=Adapter?Adapter->GetMesh():(Mover?Mover->GetPrimaryVisualComponent<USkeletalMeshComponent>():nullptr);
    const bool Simulated=Pawn.GetLocalRole()==ROLE_SimulatedProxy;
    if(!IsValid(Mesh)||!Mesh->GetSkeletalMeshAsset())return EAstAirCapture::Busy;
    if(!Simulated&&!Ready(Mesh->GetAnimInstance()))return EAstAirCapture::Busy;
    if(!Simulated&&!Adapter)return EAstAirCapture::Busy;
    // Simulated pawns reconstruct from their actual primary visual mesh;
    // do not wait indefinitely for a locally controlled warp adapter.
    if(Simulated&&Adapter&&!Ready(Mesh->GetAnimInstance())){
        if(!Cast<UMotionWarpingMoverAdapter>(Adapter))return EAstAirCapture::SchemaChanged;
        Adapter=nullptr;
    }
    auto* Chooser=LoadObject<UChooserTable>(nullptr,AirChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    TArray<FNativeAstCatchDefinition> Complete;
    for(uint8 Style:{uint8(0),uint8(1)}){
        TArray<FNativeAstAirCandidate> Candidates;
        const auto Status=ReadAstCandidatesInWorld(Pawn.GetWorld(),Chooser,Library,Style,nullptr,Candidates);
        if(Status!=EAstAirCapture::Captured)return Status;
        if(Candidates.Num()!=1)return EAstAirCapture::SchemaChanged;
        FNativeAstAirWarpProfile P;
        if(!CaptureWarpProfile(Candidates[0].Montage.Get(),Mesh,Adapter,P))return EAstAirCapture::SchemaChanged;
        for(int Side:{-1,1}){
            FNativeAstCatchDefinition Def;
            if(!BuildNativeAstCatchDefinition(Candidates[0],P,Side,Radius,Half,Mass,Def))return EAstAirCapture::SchemaChanged;
            Complete.Add(MoveTemp(Def));
        }
    }
    // Enumerate the CP47-proven catalogue identities from the actual
    // chooser and real pawn adapter. These fixture inputs enumerate rows
    // only: they are NEVER used to select a live action or prove geometry.
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundWitness"))){
        auto* GroundTable=LoadObject<UChooserTable>(nullptr,GroundChooser);
        // Each speed group is a complete bilateral/side pair or absent.
        // Real chooser enumeration; CP53 actual stationary input selected
        // row 1 at speed 0, not the previously proven running row 2.
        for(bool Stationary:{false,true}){
            TArray<FNativeAstCatchDefinition> GroundDefinitions;
            for(uint8 Style:{uint8(0),uint8(1)}){
                FNativeAstGroundChooserInput G;
                G.WallHeight=210;G.WallDepth=Stationary?80:50;
                G.VaultHeight=Stationary?0:300;G.CharacterMovementSpeed=Stationary?0:250;
                G.NextClimbStyle=Style;G.LedgeType=2;
                const uint8 Expected=uint8((Style?3:1)+(Stationary?0:1));
                TArray<FNativeAstAirCandidate> Candidates;
                const auto Status=ReadAstCandidatesInWorld(Pawn.GetWorld(),GroundTable,Library,Style,&G,Candidates);
                if(Status!=EAstAirCapture::Captured||Candidates.Num()!=1||
                   Candidates[0].ParkourType!=Expected||Candidates[0].InState!=4||Candidates[0].OutState!=3){
                    UE_LOG(LogTemp,Display,TEXT("GP040_GROUND_CATALOGUE_REFUSE pawn=%s type=%u stage=chooser status=%d count=%d"),
                        *GetNameSafe(&Pawn),unsigned(Expected),int32(Status),Candidates.Num());break;
                }
                FNativeAstAirWarpProfile P;
                if(!CaptureWarpProfile(Candidates[0].Montage.Get(),Mesh,Adapter,P)){
                    UE_LOG(LogTemp,Display,TEXT("GP040_GROUND_CATALOGUE_REFUSE pawn=%s type=%u stage=warp"),*GetNameSafe(&Pawn),unsigned(Expected));break;
                }
                for(int Side:{-1,1}){
                    FNativeAstCatchDefinition Def;
                    if(!BuildNativeAstGroundCatchDefinition(Candidates[0],P,Side,Radius,Half,Mass,Def)){
                        UE_LOG(LogTemp,Display,TEXT("GP040_GROUND_CATALOGUE_REFUSE pawn=%s type=%u stage=definition side=%d"),*GetNameSafe(&Pawn),unsigned(Expected),Side);break;
                    }
                    GroundDefinitions.Add(MoveTemp(Def));
                }
            }
            if(GroundDefinitions.Num()==4)Complete.Append(MoveTemp(GroundDefinitions));
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HangUp"))){
        // Both styles and sides must be present in one trusted catalogue.
        // Fixture values enumerate real rows only; never choose live action.
        auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
        for(uint8 Style:{uint8(0),uint8(1)}){
            FNativeAstGroundChooserInput G;G.bFromHang=true;G.WallHeight=165;G.WallDepth=150;
            G.LedgeType=2;G.NextClimbStyle=Style;
            TArray<FNativeAstAirCandidate> Candidates;
            const auto Status=ReadAstCandidatesInWorld(Pawn.GetWorld(),Table,Library,Style,&G,Candidates);
            if(Status!=EAstAirCapture::Captured||Candidates.Num()!=1||Candidates[0].ParkourType!=uint8(25+Style))return EAstAirCapture::SchemaChanged;
            FNativeAstAirWarpProfile P;
            if(!CaptureWarpProfile(Candidates[0].Montage.Get(),Mesh,Adapter,P))return EAstAirCapture::SchemaChanged;
            for(int Side:{-1,1}){
                FNativeAstCatchDefinition Def;
                if(!BuildNativeAstHangUpDefinition(Candidates[0],P,Side,Radius,Half,Mass,Def))return EAstAirCapture::SchemaChanged;
                Complete.Add(MoveTemp(Def));
            }
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Hop"))){
        auto* Table=LoadObject<UChooserTable>(nullptr,HopChooser);
        TArray<FNativeAstAirCandidate> Candidates;
        for(uint8 Current:{uint8(0),uint8(1)})for(uint8 Next:{uint8(0),uint8(1)}){
            FNativeAstHopChooserInput H{0.,Current,Next};
            TArray<FNativeAstAirCandidate> Rows;
            if(ReadAstCandidatesInWorld(Pawn.GetWorld(),Table,Library,Next,nullptr,Rows,&H)!=EAstAirCapture::Captured||
               Rows.Num()!=(Next?1:2))return EAstAirCapture::SchemaChanged;
            for(const auto& C:Rows){
                if(nativeVerticalHopSourceStyle(C.ParkourType)!=Current||nativeVerticalHopDestinationStyle(C.ParkourType)!=Next||
                   Candidates.ContainsByPredicate([&](const auto& X){return X.ParkourType==C.ParkourType;}))return EAstAirCapture::SchemaChanged;
                Candidates.Add(C);
            }
        }
        if(Candidates.Num()!=6)return EAstAirCapture::SchemaChanged;
        for(uint8 Current:{uint8(0),uint8(1)})for(uint8 Next:{uint8(0),uint8(1)})for(double Angle:{-180.,180.}){
            FNativeAstHopChooserInput H{Angle,Current,Next};TArray<FNativeAstAirCandidate> Rows;
            if(ReadAstCandidatesInWorld(Pawn.GetWorld(),Table,Library,Next,nullptr,Rows,&H)!=EAstAirCapture::Captured||Rows.Num()!=1)return EAstAirCapture::SchemaChanged;
            const auto& C=Rows[0];
            if(!nativeDownHopAsset(C.ParkourType)||nativeVerticalHopSourceStyle(C.ParkourType)!=Current||nativeVerticalHopDestinationStyle(C.ParkourType)!=Next||
               Candidates.ContainsByPredicate([&](const auto& X){return X.ParkourType==C.ParkourType;}))return EAstAirCapture::SchemaChanged;
            Candidates.Add(C);
        }
        if(Candidates.Num()!=14)return EAstAirCapture::SchemaChanged;
        for(const auto& C:Candidates){
            FNativeAstAirWarpProfile P;
            if(!CaptureWarpProfile(C.Montage.Get(),Mesh,Adapter,P))return EAstAirCapture::SchemaChanged;
            for(int Side:{-1,1}){
                FNativeAstCatchDefinition Def;
                if(!BuildNativeAstHopDefinition(C,P,Side,Radius,Half,Mass,Def))return EAstAirCapture::SchemaChanged;
                Complete.Add(MoveTemp(Def));
            }
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHop"))){
        auto* Table=LoadObject<UChooserTable>(nullptr,BackHopChooser);
        TArray<FNativeAstAirCandidate> Unique;
        for(uint8 Style:{uint8(0),uint8(1)})for(bool Right:{false,true}){
            TArray<FNativeAstAirCandidate> Rows;const FNativeAstBackHopChooserInput H{Style,Right};
            if(ReadAstCandidatesInWorld(Pawn.GetWorld(),Table,Library,Style,nullptr,Rows,nullptr,false,&H)!=EAstAirCapture::Captured)return EAstAirCapture::SchemaChanged;
            for(const auto& C:Rows){
                if(!NativeAstBackHopMontage(C.Montage.Get(),C.ParkourType)||C.ClimbStyle!=Style||C.InState!=7||C.OutState!=3)return EAstAirCapture::SchemaChanged;
                const auto* Prior=Unique.FindByPredicate([&](const auto& X){return X.ParkourType==C.ParkourType;});
                if(Prior){if(Prior->Montage!=C.Montage||Prior->ClimbStyle!=C.ClimbStyle)return EAstAirCapture::SchemaChanged;}
                else Unique.Add(C);
            }
        }
        if(Unique.Num()!=4)return EAstAirCapture::SchemaChanged;
        for(const auto& C:Unique){
            FNativeAstAirWarpProfile P;
            if(!CaptureWarpProfile(C.Montage.Get(),Mesh,Adapter,P))return EAstAirCapture::SchemaChanged;
            for(int Side:{-1,1}){
                FNativeAstCatchDefinition Def;
                if(!BuildNativeAstBackHopDefinition(C,P,Side,Radius,Half,Mass,Def))return EAstAirCapture::SchemaChanged;
                Complete.Add(MoveTemp(Def));
            }
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040LowerDrop"))){
        auto* Table=LoadObject<UChooserTable>(nullptr,LowerDropChooser);
        for(uint8 Style:{uint8(0),uint8(1)}){
            TArray<FNativeAstAirCandidate> Candidates;
            const auto Status=ReadAstCandidatesInWorld(Pawn.GetWorld(),Table,Library,Style,nullptr,Candidates,nullptr,true);
            if(Status!=EAstAirCapture::Captured||Candidates.Num()!=1||Candidates[0].ParkourType!=78+Style)return EAstAirCapture::SchemaChanged;
            FNativeAstAirWarpProfile P;
            if(!CaptureWarpProfile(Candidates[0].Montage.Get(),Mesh,Adapter,P))return EAstAirCapture::SchemaChanged;
            for(int Side:{-1,1}){
                FNativeAstCatchDefinition Def;
                if(!BuildNativeAstLowerDropDefinition(Candidates[0],P,Side,Radius,Half,Mass,Def))return EAstAirCapture::SchemaChanged;
                Complete.Add(MoveTemp(Def));
            }
        }
    }
#if PWGV3_WITH_BOX2D32 && WITH_EDITOR
    // Enumerate the proven authored row only. Runtime selection still uses
    // actual CheckParkour + PoseSearch. No fallback or fixture start time.
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault11"))||FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault6"))){
        const bool Vault6=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault6"));
        const uint8 VaultType=Vault6?6:11;
        auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=Vault6?20:50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=0;
        TArray<FNativeAstAirCandidate> Candidates;
        const auto Status=ReadAstCandidatesInWorld(Pawn.GetWorld(),Table,Library,0,&G,Candidates);
        const auto* Row=Candidates.FindByPredicate([VaultType](const auto& X){return X.ParkourType==VaultType;});
        TArray<FNativeAstCatchDefinition> Both;
        if(Status==EAstAirCapture::Captured&&Row&&Candidates.FilterByPredicate([VaultType](const auto& X){return X.ParkourType==VaultType;}).Num()==1){
            for(int Side:{-1,1}){
                auto Captured=Vault6?d32::vaultowner::Capture11<6>(*Row,Mesh,Side,Radius,Half,Mass):d32::vaultowner::Capture11(*Row,Mesh,Side,Radius,Half,Mass);
                if(!Captured)break;
                if(Adapter&&(!Captured->warp.visual.GetLocation().Equals(Adapter->GetBaseVisualTranslationOffset(),1.e-5)||
                   !Captured->warp.visual.GetRotation().Equals(Adapter->GetBaseVisualRotationOffset(),1.e-5)))break;
                FNativeAstCatchDefinition D;D.Candidate=*Row;D.Definition=Captured->trusted.action;
                D.Required=Captured->trusted.required;D.Grips=Captured->trusted.grips;D.OutwardSide=Side;
                D.RadiusCm=Radius;D.HalfHeightCm=Half;
                D.Vault11=std::make_shared<const d32::vaultowner::Definition11>(std::move(*Captured));
                Both.Add(MoveTemp(D));
            }
        }
        UE_LOG(LogTemp,Display,TEXT("GP040_VAULT11_CATALOGUE pawn=%s status=%d count=%d type=%u"),*GetNameSafe(&Pawn),int32(Status),Both.Num(),unsigned(VaultType));
        if(Both.Num()==2)Complete.Append(MoveTemp(Both));
    }
    // CP860: catalogue enumeration only. These values never authorize
    // ingress: the unchanged native probe and original actual PoseSearch
    // must independently accept before the typed owner can queue anything.
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault5"))){
        auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=200;G.LedgeType=1;G.NextClimbStyle=1;
        TArray<FNativeAstAirCandidate> Candidates;
        const auto Status=ReadAstCandidatesInWorld(Pawn.GetWorld(),Table,Library,1,&G,Candidates);
        const auto* Row=Candidates.FindByPredicate([](const auto& X){return X.ParkourType==5;});
        if(Status!=EAstAirCapture::Captured||!Row||Candidates.FilterByPredicate([](const auto& X){return X.ParkourType==5;}).Num()!=1)return EAstAirCapture::SchemaChanged;
        for(int Side:{-1,1}){
            auto Captured=d32::vaultbraced::Capture5(*Row,Mesh,Side,Radius,Half,Mass);
            if(!Captured)return EAstAirCapture::SchemaChanged;
            const auto& Visual=Captured->warp.active.visual;
            if(Adapter&&(!Visual.GetLocation().Equals(Adapter->GetBaseVisualTranslationOffset(),1.e-5)||
               !Visual.GetRotation().Equals(Adapter->GetBaseVisualRotationOffset(),1.e-5)))return EAstAirCapture::SchemaChanged;
            FNativeAstCatchDefinition D;D.Candidate=*Row;D.Definition=Captured->action;
            D.Required=d32::vaultbraced::Required;D.Grips=d32::vaultbraced::Grips;D.OutwardSide=Side;
            D.RadiusCm=Radius;D.HalfHeightCm=Half;
            D.Vault5=std::make_shared<const d32::vaultbraced::Definition5>(std::move(*Captured));
            Complete.Add(MoveTemp(D));
        }
        UE_LOG(LogTemp,Display,TEXT("GP040_VAULT5_CATALOGUE pawn=%s count=2"),*GetNameSafe(&Pawn));
    }
    // CP196: enumerate both original moving rows at both authored speeds.
    // These are catalogue inputs only; live selection still uses PoseSearch.
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRun"))){
        const int32 Before=Complete.Num();
        const auto Status=AppendNativeAstMovingVaultCatalogue(Pawn.GetWorld(),Library,Mesh,Adapter,Radius,Half,Mass,Complete);
        if(Status!=EAstAirCapture::Captured)return Status;
        UE_LOG(LogTemp,Display,TEXT("GP040_VAULTRUN_CATALOGUE pawn=%s count=%d"),*GetNameSafe(&Pawn),Complete.Num()-Before);
    }
#endif
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VerticalRun"))){
        auto* Table=LoadObject<UChooserTable>(nullptr,VerticalChooser);
        for(bool Far:{false,true}){
            FNativeAstVerticalChooserInput V;V.bFar=Far;
            TArray<FNativeAstAirCandidate> Candidates;
            if(ReadAstCandidatesInWorld(Pawn.GetWorld(),Table,Library,0,nullptr,Candidates,nullptr,false,nullptr,&V)!=EAstAirCapture::Captured||
               Candidates.Num()!=1||Candidates[0].ParkourType!=(Far?84:85))return EAstAirCapture::SchemaChanged;
            FNativeAstAirWarpProfile P;
            if(!CaptureWarpProfile(Candidates[0].Montage.Get(),Mesh,Adapter,P))return EAstAirCapture::SchemaChanged;
            for(int Side:{-1,1}){
                FNativeAstCatchDefinition Def;
                if(!BuildNativeAstVerticalStartDefinition(Candidates[0],P,Side,Radius,Half,Mass,Def))return EAstAirCapture::SchemaChanged;
                Complete.Add(MoveTemp(Def));
            }
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VerticalRun"))){
        auto* Table=LoadObject<UChooserTable>(nullptr,VerticalSuccessChooser);
        for(uint8 Style:{uint8(0),uint8(1)}){
            FNativeAstVerticalChooserInput V;V.bSuccess=true;V.DestinationStyle=Style;
            TArray<FNativeAstAirCandidate> Candidates;
            if(ReadAstCandidatesInWorld(Pawn.GetWorld(),Table,Library,Style,nullptr,Candidates,nullptr,false,nullptr,&V)!=EAstAirCapture::Captured||
               Candidates.Num()!=1||Candidates[0].ParkourType!=86+Style)return EAstAirCapture::SchemaChanged;
            FNativeAstAirWarpProfile P;
            if(!CaptureWarpProfile(Candidates[0].Montage.Get(),Mesh,Adapter,P))return EAstAirCapture::SchemaChanged;
            for(int Side:{-1,1}){
                FNativeAstCatchDefinition Def;
                if(!BuildNativeAstVerticalSuccessDefinition(Candidates[0],P,Side,Radius,Half,Mass,Def))return EAstAirCapture::SchemaChanged;
                Complete.Add(MoveTemp(Def));
            }
        }
    }
    if(!NativeAstCatchCatalogueValid(Complete))return EAstAirCapture::SchemaChanged;
    Out=MoveTemp(Complete);return EAstAirCapture::Captured;
}

EAstAirCapture CaptureNativeAstCatchSelection(APawn& Pawn,const FVector& Location,const FVector& Normal,
    uint8 Style,FNativeAstAirSelection& Out){
    Out={};
    if(!IsInGameThread()||!Pawn.HasAuthority())return EAstAirCapture::Invalid;
    auto* Warp=Pawn.FindComponentByClass<UMotionWarpingComponent>();
    auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
    auto* Mesh=Adapter?Adapter->GetMesh():nullptr;
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    if(!Ready(Anim))return EAstAirCapture::Busy;
    FTransform Previous;
    if(!ReadAstInteractionTransform(Anim,Previous))return EAstAirCapture::SchemaChanged;
    auto* Chooser=FindObject<UChooserTable>(nullptr,AirChooser);
    auto* Library=FindObject<UClass>(nullptr,LibraryClass);
    return CaptureAstAirSelection(Anim,Chooser,Library,Location,Normal,Style,Previous,Out);
}

EAstAirCapture CaptureNativeAstGroundSelection(APawn& Pawn,FNativeAstGroundChooserInput& G,
    const FVector& Location,const FVector& Normal,FNativeAstAirSelection& Out,bool bAuthoredMantle){
    Out={};
    if(G.bFromHang||!IsInGameThread()||!Pawn.HasAuthority()||!FMath::IsFinite(G.WallDepth)||G.WallDepth<=0||
       G.WallDepth>(bAuthoredMantle?2000.:150.)||
       (bAuthoredMantle&&(G.LedgeType!=2||G.NextClimbStyle!=0||G.WallDepth<=60.))||
       G.LedgeType!=(G.WallDepth>60?2:1)||!FMath::IsFinite(G.VaultHeight)||G.VaultHeight<0)return EAstAirCapture::Invalid;
    auto* Warp=Pawn.FindComponentByClass<UMotionWarpingComponent>();
    auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
    auto* Mesh=Adapter?Adapter->GetMesh():nullptr;
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    if(!Ready(Anim))return EAstAirCapture::Busy;
    auto Refuse=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Display,TEXT("GP040_GROUND_SCHEMA_REFUSE pawn=%s reason=%s"),*GetNameSafe(&Pawn),Reason);
        return EAstAirCapture::SchemaChanged;
    };
    const auto OriginalClass=[](const UActorComponent* C,const TCHAR* Path){
        for(const UClass* Class=C->GetClass();Class;Class=Class->GetSuperClass())
            if(Class->GetPathName()==Path)return true;
        return false;
    };
    UActorComponent* BPC=nullptr;UActorComponent* State=nullptr;
    TArray<UActorComponent*> Components;Pawn.GetComponents(Components);
    for(auto* C:Components)if(IsValid(C)){
        if(OriginalClass(C,TEXT("/AST_ParkourSystem/Blueprints/ActorComponent/BPC_ParkourSystem.BPC_ParkourSystem_C"))){
            if(BPC)return Refuse(TEXT("duplicate_bpc"));BPC=C;
        }
        if(OriginalClass(C,TEXT("/AST_StateManager/Blueprints/ActorComponent/StateActorComponent.StateActorComponent_C"))){
            if(State)return Refuse(TEXT("duplicate_state"));State=C;
        }
    }
    if(!BPC)return Refuse(TEXT("missing_bpc"));
    if(!State)return Refuse(TEXT("missing_state_component"));
    const auto* Doing=CastField<FBoolProperty>(Field(BPC->GetClass(),TEXT("DoingTraversalAction")));
    uint8 BPCState=255;
    if(!Doing)return Refuse(TEXT("doing_property"));
    if(!ReadByte(BPC->GetClass(),reinterpret_cast<const uint8*>(BPC),TEXT("Parkour State"),BPCState))
        return Refuse(TEXT("bpc_parkour_state_property"));
    if(Doing->GetPropertyValue_InContainer(BPC)||BPCState!=0)return EAstAirCapture::Invalid;
    // Blueprint interface function result may be a named OutParm rather
    // than C++ ReturnParm. Follow its single actual enum output, not a
    // hardcoded byte offset or a fabricated ground state.
    auto* Getter=State->FindFunction(TEXT("Get Parkour State"));
    if(!Getter||Getter->NumParms!=1||Getter->HasAnyFunctionFlags(FUNC_Net))return Refuse(TEXT("state_getter_signature"));
    FProperty* Ret=nullptr;
    for(TFieldIterator<FProperty> It(Getter);It;++It){
        auto* P=*It;
        if(!P->HasAnyPropertyFlags(CPF_Parm))continue;
        if(Ret||!P->HasAnyPropertyFlags(CPF_OutParm|CPF_ReturnParm))return Refuse(TEXT("state_getter_not_single_output"));
        Ret=P;
    }
    if(!Ret)return Refuse(TEXT("state_getter_missing_output"));
    const UEnum* Enum=nullptr;
    if(auto* E=CastField<FEnumProperty>(Ret))Enum=E->GetEnum();
    else if(auto* B=CastField<FByteProperty>(Ret))Enum=B->Enum;
    if(!Enum||Enum->GetPathName()!=TEXT("/AST_StateManager/Blueprints/Enums/E_ParkourState.E_ParkourState"))
        return Refuse(TEXT("state_getter_wrong_enum"));
    FStructOnScope Params(Getter);
    State->ProcessEvent(Getter,Params.GetStructMemory());
    if(!ReadByte(Getter,Params.GetStructMemory(),*Ret->GetName(),G.CurrentState))
        return Refuse(TEXT("state_getter_output_value"));
    if(G.CurrentState!=BPCState)return EAstAirCapture::Invalid;
    // Read the exact authored result struct through its actual BPC
    // property (the graph's local and persistent result share this type).
    const auto* ResultProp=CastField<FStructProperty>(Field(BPC->GetClass(),TEXT("Parkour Result")));
    const UScriptStruct* Result=ResultProp?ResultProp->Struct:nullptr;
    if(!Result||Result->GetPathName()!=TEXT("/AST_ParkourSystem/Blueprints/S_ParkourCheckResult.S_ParkourCheckResult"))
        return Refuse(TEXT("parkour_result_struct"));
    const auto* Height=CastField<FDoubleProperty>(Field(Result,TEXT("BackLedgeHeight")));
    if(!Height)return Refuse(TEXT("back_ledge_height_property"));
    if(G.LedgeType==2){
        FStructOnScope Defaults(Result);
        G.VaultHeight=Height->GetPropertyValue_InContainer(Defaults.GetStructMemory());
        if(!FMath::IsFinite(G.VaultHeight)||G.VaultHeight<0)return Refuse(TEXT("back_ledge_height_value"));
    } // type 1 supplied by exact admitted back-floor sphere, never a fixture default
    FTransform Previous;if(!ReadAstInteractionTransform(Anim,Previous))return Refuse(TEXT("interaction_transform"));
    UE_LOG(LogTemp,Display,TEXT("GP040_GROUND_SCHEMA_OK pawn=%s state=%u out=%s vault=%.3f"),*GetNameSafe(&Pawn),
        unsigned(G.CurrentState),*Ret->GetName(),G.VaultHeight);
    auto* Chooser=FindObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=FindObject<UClass>(nullptr,LibraryClass);
    const auto Status=CaptureAstGroundSelection(Anim,Chooser,Library,G,Location,Normal,Previous,Out);
    if(Status==EAstAirCapture::SchemaChanged)return Refuse(TEXT("chooser_or_pose_schema"));
    return Status;
}

// The same read-only original Ground state guard used by GroundCatch.
// The physical owner separately proves actual grounded contact.
static EAstAirCapture CaptureNativeAstGroundStateSelection(APawn& Pawn,const FVector& Location,const FVector& Normal,
    uint8 Style,FNativeAstAirSelection& Out,const FNativeAstVerticalChooserInput* Vertical=nullptr){
    Out={};
    if(!IsInGameThread()||!Pawn.HasAuthority()||Style>1)return EAstAirCapture::Invalid;
    auto* Warp=Pawn.FindComponentByClass<UMotionWarpingComponent>();
    auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
    auto* Mesh=Adapter?Adapter->GetMesh():nullptr;
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    if(!Ready(Anim))return EAstAirCapture::Busy;
    UActorComponent* BPC=nullptr;UActorComponent* State=nullptr;
    TArray<UActorComponent*> Components;Pawn.GetComponents(Components);
    for(auto* Component:Components)if(IsValid(Component)){
        for(const UClass* Class=Component->GetClass();Class;Class=Class->GetSuperClass()){
            const auto Path=Class->GetPathName();
            if(Path==TEXT("/AST_ParkourSystem/Blueprints/ActorComponent/BPC_ParkourSystem.BPC_ParkourSystem_C")){
                if(BPC)return EAstAirCapture::SchemaChanged;BPC=Component;break;}
            if(Path==TEXT("/AST_StateManager/Blueprints/ActorComponent/StateActorComponent.StateActorComponent_C")){
                if(State)return EAstAirCapture::SchemaChanged;State=Component;break;}
        }
    }
    if(!BPC||!State)return EAstAirCapture::SchemaChanged;
    const auto* Doing=CastField<FBoolProperty>(Field(BPC->GetClass(),TEXT("DoingTraversalAction")));
    uint8 BPCState=255;
    if(!Doing||!ReadByte(BPC->GetClass(),reinterpret_cast<const uint8*>(BPC),TEXT("Parkour State"),BPCState))
        return EAstAirCapture::SchemaChanged;
    if(Doing->GetPropertyValue_InContainer(BPC)||BPCState!=0)return EAstAirCapture::Invalid;
    auto* Getter=State->FindFunction(TEXT("Get Parkour State"));
    if(!Getter||Getter->NumParms!=1||Getter->HasAnyFunctionFlags(FUNC_Net))return EAstAirCapture::SchemaChanged;
    FProperty* Ret=nullptr;
    for(TFieldIterator<FProperty> It(Getter);It;++It){
        auto* P=*It;if(!P->HasAnyPropertyFlags(CPF_Parm))continue;
        if(Ret||!P->HasAnyPropertyFlags(CPF_OutParm|CPF_ReturnParm))return EAstAirCapture::SchemaChanged;
        Ret=P;
    }
    const UEnum* Enum=nullptr;
    if(auto* E=CastField<FEnumProperty>(Ret))Enum=E->GetEnum();
    else if(auto* B=CastField<FByteProperty>(Ret))Enum=B->Enum;
    if(!Enum||Enum->GetPathName()!=TEXT("/AST_StateManager/Blueprints/Enums/E_ParkourState.E_ParkourState"))
        return EAstAirCapture::SchemaChanged;
    FStructOnScope Params(Getter);
    State->ProcessEvent(Getter,Params.GetStructMemory());
    uint8 Current=255;
    if(!ReadByte(Getter,Params.GetStructMemory(),*Ret->GetName(),Current))return EAstAirCapture::SchemaChanged;
    if(Current!=BPCState)return EAstAirCapture::Invalid;
    FTransform Previous;
    if(!ReadAstInteractionTransform(Anim,Previous))return EAstAirCapture::SchemaChanged;
    if(Vertical){
        if(Vertical->bSuccess||Vertical->DestinationStyle||Style)return EAstAirCapture::Invalid;
        const auto Status=CaptureAstVerticalSelection(Anim,FindObject<UChooserTable>(nullptr,VerticalChooser),
            FindObject<UClass>(nullptr,LibraryClass),*Vertical,Location,Normal,Previous,Out);
        if(Status==EAstAirCapture::Captured&&(Out.ParkourType!=(Vertical->bFar?84:85)||Out.InState!=2||Out.OutState!=0)){
            Out={};return EAstAirCapture::SchemaChanged;
        }
        return Status;
    }
    const auto Result=CaptureAstSelection(Anim,FindObject<UChooserTable>(nullptr,LowerDropChooser),
        FindObject<UClass>(nullptr,LibraryClass),Location,Normal,Style,nullptr,Previous,Out,nullptr,true);
    if(Result==EAstAirCapture::Captured&&
       (Out.ParkourType!=78+Style||Out.InState!=4||Out.OutState!=3)){
        Out={};return EAstAirCapture::SchemaChanged;
    }
    return Result;
}

EAstAirCapture CaptureNativeAstLowerDropSelection(APawn& Pawn,const FVector& Location,const FVector& Normal,
    uint8 Style,FNativeAstAirSelection& Out){
    return CaptureNativeAstGroundStateSelection(Pawn,Location,Normal,Style,Out);
}
EAstAirCapture CaptureNativeAstVerticalStartSelection(APawn& Pawn,const FNativeAstVerticalChooserInput& Vertical,
    const FVector& Location,const FVector& Normal,FNativeAstAirSelection& Out){
    return CaptureNativeAstGroundStateSelection(Pawn,Location,Normal,0,Out,&Vertical);
}
EAstAirCapture CaptureNativeAstVerticalSuccessSelection(APawn& Pawn,const FVector& Location,const FVector& Normal,
    uint8 Style,FNativeAstAirSelection& Out){
    Out={};
    if(!IsInGameThread()||!Pawn.HasAuthority()||Style>1)return EAstAirCapture::Invalid;
    auto* Warp=Pawn.FindComponentByClass<UMotionWarpingComponent>();
    auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
    auto* Mesh=Adapter?Adapter->GetMesh():nullptr;
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    if(!Ready(Anim))return EAstAirCapture::Busy;
    FTransform Previous;if(!ReadAstInteractionTransform(Anim,Previous))return EAstAirCapture::SchemaChanged;
    FNativeAstVerticalChooserInput V;V.bSuccess=true;V.DestinationStyle=Style;
    const auto Status=CaptureAstVerticalSelection(Anim,FindObject<UChooserTable>(nullptr,VerticalSuccessChooser),
        FindObject<UClass>(nullptr,LibraryClass),V,Location,Normal,Previous,Out);
    if(Status==EAstAirCapture::Captured&&(Out.ParkourType!=86+Style||Out.ClimbStyle!=Style||Out.InState!=4||Out.OutState!=3||
       !NativeAstVerticalRunMontage(Out.Montage.Get(),Out.ParkourType))){Out={};return EAstAirCapture::SchemaChanged;}
    return Status;
}
EAstAirCapture CaptureNativeAstHangUpSelection(APawn& Pawn,FNativeAstGroundChooserInput& G,
    const FVector& Location,const FVector& Normal,FNativeAstAirSelection& Out){
    Out={};
    // Caller is the existing authority action owner, which independently
    // verifies current attached Catch and exact front target. No BPC legacy
    // state, spline call, transform write, or PerformTraversalAction RPC.
    if(!IsInGameThread()||!Pawn.HasAuthority()||!G.bFromHang||G.CurrentState||
       !FMath::IsFinite(G.WallDepth)||G.WallDepth<=0||G.WallDepth>150||
       G.LedgeType!=(G.WallDepth>60?2:1)||!FMath::IsFinite(G.VaultHeight)||G.VaultHeight<0)return EAstAirCapture::Invalid;
    auto* Warp=Pawn.FindComponentByClass<UMotionWarpingComponent>();
    auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
    auto* Mesh=Adapter?Adapter->GetMesh():nullptr;
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    if(!Ready(Anim))return EAstAirCapture::Busy;
    FTransform Previous;if(!ReadAstInteractionTransform(Anim,Previous))return EAstAirCapture::SchemaChanged;
    if(G.LedgeType==2){
        const auto* Result=FindObject<UScriptStruct>(nullptr,TEXT("/AST_ParkourSystem/Blueprints/S_ParkourCheckResult.S_ParkourCheckResult"));
        const auto* Height=Result?CastField<FDoubleProperty>(Field(Result,TEXT("BackLedgeHeight"))):nullptr;
        if(!Height)return EAstAirCapture::SchemaChanged;
        FStructOnScope Defaults(Result);G.VaultHeight=Height->GetPropertyValue_InContainer(Defaults.GetStructMemory());
        if(!FMath::IsFinite(G.VaultHeight)||G.VaultHeight<0)return EAstAirCapture::SchemaChanged;
    }
    const auto Status=CaptureAstGroundSelection(Anim,FindObject<UChooserTable>(nullptr,GroundChooser),
        FindObject<UClass>(nullptr,LibraryClass),G,Location,Normal,Previous,Out);
    return Status==EAstAirCapture::Captured&&!NativeAstHangUpAsset(Out.ParkourType)?EAstAirCapture::NoChoice:Status;
}
EAstAirCapture CaptureNativeAstHopSelection(APawn& Pawn,const FNativeAstHopChooserInput& H,
    const FVector& Location,const FVector& Normal,FNativeAstAirSelection& Out){
    Out={};
    if(!IsInGameThread()||!Pawn.HasAuthority()||H.CurrentClimbStyle>1||H.NextClimbStyle>1||
       !FMath::IsFinite(H.HopDegrees)||(FMath::Abs(H.HopDegrees)>1.e-4&&FMath::Abs(FMath::Abs(H.HopDegrees)-180.)>1.e-4))return EAstAirCapture::Invalid;
    auto* Warp=Pawn.FindComponentByClass<UMotionWarpingComponent>();
    auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
    auto* Mesh=Adapter?Adapter->GetMesh():nullptr;
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    if(!Ready(Anim))return EAstAirCapture::Busy;
    FTransform Previous;if(!ReadAstInteractionTransform(Anim,Previous))return EAstAirCapture::SchemaChanged;
    const auto Status=CaptureAstHopSelection(Anim,FindObject<UChooserTable>(nullptr,HopChooser),
        FindObject<UClass>(nullptr,LibraryClass),H,Location,Normal,Previous,Out);
    return Status==EAstAirCapture::Captured&&(!NativeAstHopAsset(Out.ParkourType)||
        nativeDownHopAsset(Out.ParkourType)!=(FMath::Abs(H.HopDegrees)>90.)||
        nativeVerticalHopSourceStyle(Out.ParkourType)!=H.CurrentClimbStyle||nativeVerticalHopDestinationStyle(Out.ParkourType)!=H.NextClimbStyle)?EAstAirCapture::NoChoice:Status;
}
EAstAirCapture CaptureNativeAstBackHopSelection(APawn& Pawn,const FVector& Location,
    const FVector& Normal,uint8 DestinationStyle,FNativeAstAirSelection& Out){
    Out={};
    if(!IsInGameThread()||!Pawn.HasAuthority()||!Pawn.GetController()||DestinationStyle>1||
       Normal.ContainsNaN()||!FMath::IsNearlyEqual(FMath::Abs(Normal.X),1.,1.e-4)||
       !FMath::IsNearlyZero(Normal.Y,1.e-4)||!FMath::IsNearlyZero(Normal.Z,1.e-4))return EAstAirCapture::Invalid;
    auto* Warp=Pawn.FindComponentByClass<UMotionWarpingComponent>();
    auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
    auto* Mesh=Adapter?Adapter->GetMesh():nullptr;
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    if(!Ready(Anim))return EAstAirCapture::Busy;
    const auto Control=Pawn.GetControlRotation();
    if(Control.ContainsNaN())return EAstAirCapture::Invalid;
    // Exact 79B9116D: Delta(MakeRotFromX(FrontLedgeNormal),ControlRotation).Yaw < 0.
    const FNativeAstBackHopChooserInput H{DestinationStyle,
        (FRotationMatrix::MakeFromX(Normal).Rotator()-Control).GetNormalized().Yaw<0.};
    FTransform Previous;if(!ReadAstInteractionTransform(Anim,Previous))return EAstAirCapture::SchemaChanged;
    const auto Status=CaptureAstSelection(Anim,LoadObject<UChooserTable>(nullptr,BackHopChooser),
        FindObject<UClass>(nullptr,LibraryClass),Location,Normal,DestinationStyle,nullptr,Previous,Out,nullptr,false,&H);
    if(Status==EAstAirCapture::Captured&&(!NativeAstBackHopAsset(Out.ParkourType)||
       uint8(Out.ParkourType>=82)!=DestinationStyle)){Out={};return EAstAirCapture::NoChoice;}
    return Status;
}
bool MakeAcceptedAstAirClip(const FNativeAstAirSelection& Selection,const ActionDefinition& Def,
    UAnimMontage* TrustedMontage,const Plan& P,const View& V,ClipSample& Out) {
    Out={};
    if(!IsInGameThread()||!IsValid(TrustedMontage)||Selection.Montage.Get()!=TrustedMontage||
       !Selection.Section||!Selection.ParkourType||Selection.Rate!=1.||
       !P.valid()||!V.coherent||!V.receipt||P.startTick!=V.tick||
       !FMath::IsNearlyEqual(double(TrustedMontage->GetPlayLength()),Def.length,1.e-5)||
       !FMath::IsFinite(Selection.StartTime)||Selection.StartTime<0||
       Selection.StartTime>TrustedMontage->GetPlayLength())return false;
    const int32 Section=TrustedMontage->GetSectionIndexFromPosition(float(Selection.StartTime));
    if(Section==INDEX_NONE||uint64(Section)+1!=Selection.Section)return false;
    ClipSample Sample;
    Sample.scope=P.scope;Sample.action=P.sequence;Sample.asset=Def.asset;Sample.assetRevision=Def.assetRevision;
    Sample.section=Selection.Section;Sample.simTick=V.tick;Sample.position=Selection.StartTime;
    Sample.length=Def.length;Sample.rate=Selection.Rate;Sample.phase=ClipPhase::Playing;
    if(!matchingClip(Def,P,Sample,V))return false;
    Out=Sample;return true;
}
}

// Every test in this block uses EditorContext and authored editor data.
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#if PWGV3_WITH_BOX2D32
#include "Physics2D/GP020D32/NativeCatchMotor32.h"
#include "Physics2D/GP020D32/NativeVaultMotor32.h"
#include "Physics2D/GP020D32/NativeVaultToBraced32.h"
#if WITH_EDITOR
#include "Physics2D/GP020D32/NativeVaultOwner32.h"
#include "Physics2D/GP020D32/NativeVaultToBracedOwner32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include "Traversal/LocalDropGraph.h"
#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "Physics2D/GP020D32/NativeVerticalStartOwner32.h"
#endif
#endif
#include "Misc/AutomationTest.h"
#include "Traversal/NativeMontagePresentation.h"
#include "Engine/Engine.h"
#include "Misc/ScopeExit.h"
#include "GameFramework/Character.h"
#include "Traversal/NativeRootMotion.h"
#include "MoverSimulationTypes.h"
#include "MoveLibrary/MoverBlackboard.h"
namespace pwg::traversal {
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040GroundChooserTest,"PWGv3.GP040.GroundChooser",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040GroundChooserTest::RunTest(const FString&){
    // Isolated fixture: actual authored Chooser and catalogue, no Blueprint
    // gameplay invocation, no live world, no asset writes.
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Air=LoadObject<UChooserTable>(nullptr,AirChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!TestNotNull(TEXT("original ground chooser"),Table)||!TestNotNull(TEXT("original air chooser"),Air)||
       !TestNotNull(TEXT("actual AST library"),Library)||!TestNotNull(TEXT("actual game instance class"),GIClass))return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("isolated world"),World))return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);
    if(!TestNotNull(TEXT("isolated AST game instance"),GI))return false;
    World->SetGameInstance(GI);
    TArray<UAnimMontage*> Catalogue;
    if(!TestTrue(TEXT("actual authored catalogue available"),OriginalCatalogue(Library,World,Catalogue)))return false;
    AddInfo(FString::Printf(TEXT("Original catalogue entries=%d"),Catalogue.Num()));
    const auto Context=Table->GetContextData();
    if(!TestEqual(TEXT("ground table two contexts"),Context.Num(),2))return false;
    const UScriptStruct* In=nullptr;
    for(const auto& Entry:Context){
        const auto* P=Entry.GetPtr<FContextObjectTypeStruct>();
        if(P&&P->Struct&&P->Struct->GetPathName()==GroundInputStruct)In=P->Struct;
    }
    if(!TestNotNull(TEXT("exact authored input schema"),In))return false;
    FStructOnScope Input(In);
    for(const TCHAR* N:{TEXT("WallHeight"),TEXT("WallDepth"),TEXT("VaultHeight"),TEXT("CharacterMovementSpeed")})
        TestTrue(N,WriteReal(In,Input.GetStructMemory(),N,42.));
    for(const TCHAR* N:{TEXT("CurrentState"),TEXT("CurrentClimbStyle"),TEXT("NextClimbStyle"),TEXT("LedgeType")})
        TestTrue(N,WriteByte(In,Input.GetStructMemory(),N,0));
    FNativeAstGroundChooserInput G;
    TArray<FNativeAstAirCandidate> Candidates;
    auto Read=[&](UChooserTable* T,const FNativeAstGroundChooserInput& V){
        return ReadAstCandidatesInWorld(World,T,Library,V.NextClimbStyle,&V,Candidates);
    };
    TestTrue(TEXT("reject air chooser substituted for ground"),Read(Air,G)==EAstAirCapture::Invalid&&Candidates.IsEmpty());
    auto Bad=G;Bad.WallHeight=-1;
    TestTrue(TEXT("invalid height rejected"),Read(Table,Bad)==EAstAirCapture::Invalid&&Candidates.IsEmpty());
    Bad=G;Bad.CharacterMovementSpeed=-1;
    TestTrue(TEXT("negative speed rejected"),Read(Table,Bad)==EAstAirCapture::Invalid&&Candidates.IsEmpty());
    Bad=G;Bad.CurrentClimbStyle=1;
    TestTrue(TEXT("authored literal current climb style protected"),Read(Table,Bad)==EAstAirCapture::Invalid&&Candidates.IsEmpty());
    Bad=G;Bad.LedgeType=255;
    TestTrue(TEXT("invalid authored enum rejected"),Read(Table,Bad)==EAstAirCapture::SchemaChanged&&Candidates.IsEmpty());
    // Representative finite inputs to exercise actual table/array indexing;
    // these are test vectors only, not a gameplay profile or geometry proof.
    int32 Match=0,Empty=0,Rejected=0;
    for(double Height:{50.,100.,150.,210.})for(double Depth:{50.,150.})
        for(uint8 Ledge:{uint8(0),uint8(1),uint8(2)})for(uint8 Style:{uint8(0),uint8(1)}){
        G.WallHeight=Height;G.WallDepth=Depth;G.VaultHeight=300.;
        G.CharacterMovementSpeed=250.;G.LedgeType=Ledge;G.NextClimbStyle=Style;
        const auto Result=Read(Table,G);
        if(Result==EAstAirCapture::NoChoice){++Empty;continue;}
        if(Result!=EAstAirCapture::Captured){++Rejected;continue;}
        ++Match;
        TestTrue(TEXT("nonempty bounded result"),Candidates.Num()>0&&Candidates.Num()<=MaxRows);
        for(const auto& C:Candidates){
            TestTrue(TEXT("authored catalogue index and actual montage"),C.ParkourType&&Catalogue.IsValidIndex(C.ParkourType-1)&&
                C.Montage.Get()==Catalogue[C.ParkourType-1]&&C.ClimbStyle==Style);
            TestTrue(TEXT("original first row states retained"),C.InState==Candidates[0].InState&&C.OutState==Candidates[0].OutState);
        }
        AddInfo(FString::Printf(TEXT("GROUND_CHOOSER h=%.0f d=%.0f ledge=%u style=%u rows=%d first=%u in=%u out=%u"),
            Height,Depth,unsigned(Ledge),unsigned(Style),Candidates.Num(),unsigned(Candidates[0].ParkourType),
            unsigned(Candidates[0].InState),unsigned(Candidates[0].OutState)));
    }
    AddInfo(FString::Printf(TEXT("GROUND_CHOOSER summary captured=%d empty=%d rejected=%d"),Match,Empty,Rejected));
    TestTrue(TEXT("at least one actual grounded chooser result"),Match>0);
    TestEqual(TEXT("no ABI/schema rejection for valid fixture inputs"),Rejected,0);
    return true;
}
// CP529: read the actual six original NarrowPassage BPC array indices.
// The authored GetParkourMontages array is zero based; do not infer
// ParkourType wire IDs from these indices or inject a traversal action.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040NarrowMontageAudit,"PWGv3.GP040.C10.NarrowMontageAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040NarrowMontageAudit::RunTest(const FString&){
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!TestNotNull(TEXT("actual AST library"),Library)||!TestNotNull(TEXT("actual AST game instance"),GIClass))return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("isolated source audit world"),World))return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);
    if(!GI)return false;
    World->SetGameInstance(GI);
    TArray<UAnimMontage*> Catalogue;
    if(!TestTrue(TEXT("actual original catalogue"),OriginalCatalogue(Library,World,Catalogue)&&Catalogue.IsValidIndex(92)))return false;
    TSet<FString> Seen;
    for(int32 Index=87;Index<=92;++Index){
        auto* M=Catalogue[Index];
        if(!TestTrue(TEXT("actual distinct authored montage"),IsValid(M)&&M->GetSkeleton()&&
            !Seen.Contains(M->GetPathName())&&M->GetPlayLength()>0&&M->RateScale>0))return false;
        Seen.Add(M->GetPathName());
        const auto Root=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(M,0.f,M->GetPlayLength());
        TestTrue(TEXT("finite native root motion"),TransformValid(Root));
        TArray<FMotionWarpingWindowData> Windows;
        UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(M,Windows);
        const TCHAR* Phase=Index<89?TEXT("entry"):Index<91?TEXT("turn"):TEXT("exit");
        AddInfo(FString::Printf(TEXT("GP040_NARROW_MONTAGE index=%d phase=%s length=%.9f rate=%.6f root=%s windows=%d sections=%d tracks=%d asset=%s"),
            Index,Phase,M->GetPlayLength(),M->RateScale,*Root.ToString(),Windows.Num(),M->CompositeSections.Num(),M->SlotAnimTracks.Num(),*M->GetPathName()));
        if(Index<89)TestTrue(TEXT("original mapped entry clip lies within montage"),M->GetPlayLength()>=1.035043);
        for(const auto& W:Windows){
            const auto* Mod=W.AnimNotify?Cast<URootMotionModifier_SkewWarp>(W.AnimNotify->RootMotionModifier):nullptr;
            TestTrue(TEXT("finite authored motion warp interval"),W.StartTime>=0&&W.EndTime>W.StartTime&&W.EndTime<=M->GetPlayLength());
            AddInfo(FString::Printf(TEXT("GP040_NARROW_WINDOW index=%d from=%.9f to=%.9f target=%s bone=%s feet=%d provider=%d translation=%d rotation=%d ignore_z=%d subtract=%d"),
                Index,W.StartTime,W.EndTime,Mod?*Mod->WarpTargetName.ToString():TEXT("unsupported"),
                Mod?*Mod->WarpPointAnimBoneName.ToString():TEXT("none"),int32(Mod&&Mod->bWarpToFeetLocation),
                Mod?int32(Mod->WarpPointAnimProvider):-1,int32(Mod&&Mod->bWarpTranslation),int32(Mod&&Mod->bWarpRotation),
                int32(Mod&&Mod->bIgnoreZAxis),int32(Mod&&Mod->bSubtractRemainingRootMotion)));
        }
        for(const auto& N:M->Notifies)AddInfo(FString::Printf(TEXT("GP040_NARROW_NOTIFY index=%d name=%s at=%.9f end=%.9f"),
            Index,*N.NotifyName.ToString(),N.GetTriggerTime(),N.GetEndTriggerTime()));
        for(const auto& Track:M->SlotAnimTracks)AddInfo(FString::Printf(TEXT("GP040_NARROW_SLOT index=%d slot=%s segments=%d"),
            Index,*Track.SlotName.ToString(),Track.AnimTrack.AnimSegments.Num()));
    }
    TestEqual(TEXT("six original entry/turn/exit montage assets"),Seen.Num(),6);
    return true;
}
// C16: authored asset correction, ownership and teardown in an isolated
// animation consumer. This does not start a pawn action or test live MP.
static bool RunAuthoredClipCorrection(FAutomationTestBase& Test,uint8 WalkType){
    const bool Walk13=WalkType==13;
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    auto* PawnClass=LoadObject<UClass>(nullptr,TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"));
    if(!Library||!GIClass||!PawnClass||!GEngine)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Pawn=World->SpawnActor<APawn>(PawnClass,FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    if(!Pawn||Pawn->HasActorBegunPlay())return false;
    auto* Mover=Pawn->FindComponentByClass<UMoverComponent>();
    auto* Mesh=Mover?Mover->GetPrimaryVisualComponent<USkeletalMeshComponent>():nullptr;
    if(!Mesh||!Mesh->GetSkeletalMeshAsset()||Mesh->GetBoneIndex(TEXT("attach"))==INDEX_NONE){
        TInlineComponentArray<USkeletalMeshComponent*> Candidates(Pawn);Mesh=nullptr;
        for(auto* Candidate:Candidates){
            if(!IsValid(Candidate)||!Candidate->GetSkeletalMeshAsset()||Candidate->GetBoneIndex(TEXT("attach"))==INDEX_NONE)continue;
            if(Mesh)return false;Mesh=Candidate;
        }
    }
    if(!Test.TestTrue(TEXT("actual authored pawn skeletal mesh"),Mesh&&Mesh->GetOwner()==Pawn&&Mesh->GetSkeletalMeshAsset()))return false;
    TArray<UAnimMontage*> Catalogue;
    if(!OriginalCatalogue(Library,World,Catalogue))return false;
    // Use the real mesh asset but a private, unlinked native AnimInstance.
    // No original ABP update callbacks, no arbitrary notifies, no actor writes.
    auto* TestMesh=NewObject<USkeletalMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
    TestMesh->SetSkeletalMesh(Mesh->GetSkeletalMeshAsset(),false);
    auto* Anim=NewObject<UAnimInstance>(TestMesh);Anim->InitializeAnimation();
    if(!Test.TestTrue(TEXT("private native animation owner initialized"),Anim->IsInitialized()))return false;
    uint64 Count=0;
    const TArray<uint64> Types=WalkType?TArray<uint64>{WalkType}:TArray<uint64>{1,2,3,4,14,15,78,79,84,85,86,87,94,95};
    for(uint64 Type:Types){
        if(!Catalogue.IsValidIndex(int32(Type)-1))return false;
        auto* Asset=Catalogue[int32(Type)-1];
        if(!Test.TestTrue(TEXT("original montage compatible with actual mesh"),Asset&&Asset->GetSkeleton()&&
            Asset->GetSkeleton()->IsCompatibleMesh(TestMesh->GetSkeletalMeshAsset())&&Asset->GetPlayLength()>0))return false;
        FNativeMontagePresentation Consumer;ClipUpdate Update;ClipSample S;
        S.scope={1,2,3,4};S.action=Type;S.asset=Type;S.assetRevision=1;S.section=1;
        S.length=Asset->GetPlayLength();S.position=.2*S.length;S.simTick=100;
        uint64 Serial=1;bool Ended=false;
        if(!Test.TestTrue(TEXT("actual authored owned publication"),Consumer.Publish(Anim,Asset,Serial,S,SampleKind::Correction,1.f,Update)==EClipPublish::Published))return false;
        const int32 Id=Consumer.InstanceId();auto* I=Anim->GetMontageInstanceForID(Id);
        if(!I)return false;
        I->OnMontageEnded.BindLambda([&](UAnimMontage*,bool){Ended=true;});
        const auto Verify=[&](){return Consumer.IsCurrent(Anim,Asset,S,1.f)&&!I->IsPlaying()&&I->IsRootMotionDisabled();};
        if(!Test.TestTrue(TEXT("owned clip paused and root disabled"),Verify()))return false;
        double OverlapStart=0.,OverlapEnd=0.;
        if(Walk13){
            TArray<FMotionWarpingWindowData> Windows;UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(Asset,Windows);
            Windows.Sort([](const auto& X,const auto& Y){return X.StartTime<Y.StartTime;});
            if(!Test.TestTrue(TEXT("actual authored overlapping windows"),Windows.Num()==3&&Windows[2].StartTime<Windows[1].EndTime))return false;
            OverlapStart=Windows[2].StartTime;OverlapEnd=Windows[1].EndTime;
            S.simTick=105;S.position=.5*(OverlapStart+OverlapEnd);
            if(!Test.TestTrue(TEXT("forward into original overlap, paused owned root"),Consumer.Publish(Anim,Asset,++Serial,S,SampleKind::Forward,1.f,Update)==EClipPublish::Published&&
                Update.command==ClipCommand::AdvanceCosmeticRange&&Verify()))return false;
        }
        S.simTick=110;S.position=.8*S.length;
        if(!Test.TestTrue(TEXT("forward only cosmetic range"),Consumer.Publish(Anim,Asset,++Serial,S,SampleKind::Forward,1.f,Update)==EClipPublish::Published&&
            Update.command==ClipCommand::AdvanceCosmeticRange&&Verify()))return false;
        // Rewind across actual authored warp and notify intervals, without
        // evaluating gameplay. No forward event range from correction.
        S.simTick=104;S.position=Walk13?.5*(OverlapStart+OverlapEnd):.3*S.length;
        if(!Test.TestTrue(TEXT("rewind same owned instance"),Consumer.Publish(Anim,Asset,++Serial,S,SampleKind::Correction,1.f,Update)==EClipPublish::Published&&
            Update.command==ClipCommand::Seek&&Update.from==Update.to&&Consumer.InstanceId()==Id&&Verify()))return false;
        S.position=Walk13?OverlapStart-.001:.45*S.length;
        if(!Test.TestTrue(TEXT("same-tick authoritative correction"),Consumer.Publish(Anim,Asset,++Serial,S,SampleKind::Correction,1.f,Update)==EClipPublish::Published&&Verify()))return false;
        if(WalkType==5){
            // Type5 changes facing and warp support during the montage.
            // Seek through its actual authored window boundaries, then
            // hold the real terminal sample without an independent clock.
            TArray<FMotionWarpingWindowData> Windows;
            UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(Asset,Windows);
            if(!Test.TestTrue(TEXT("type5 actual three authored warp windows"),Windows.Num()==3))return false;
            TArray<double> Positions{0.};
            for(const auto& W:Windows){
                if(!Test.TestTrue(TEXT("finite ordered authored type5 window"),std::isfinite(W.StartTime)&&std::isfinite(W.EndTime)&&
                    W.StartTime>=0.&&W.StartTime<W.EndTime&&W.EndTime<=S.length))return false;
                Positions.Add(W.StartTime);Positions.Add(W.EndTime);
            }
            Positions.Add(S.length);Positions.Sort();
            const auto stableGeneration=Consumer.Cursor().generation;
            S.position=Positions[0];++S.simTick;
            if(!Test.TestTrue(TEXT("type5 seek to start"),Consumer.Publish(Anim,Asset,++Serial,S,SampleKind::Correction,1.f,Update)==EClipPublish::Published&&
                Update.command==ClipCommand::Seek&&Update.from==Update.to&&Verify()))return false;
            for(int32 N=1;N<Positions.Num();++N){
                ++S.simTick;S.position=Positions[N];
                if(!Test.TestTrue(TEXT("type5 forward authored boundary"),Consumer.Publish(Anim,Asset,++Serial,S,SampleKind::Forward,1.f,Update)==EClipPublish::Published&&
                    Update.command==ClipCommand::AdvanceCosmeticRange&&Update.from==Positions[N-1]&&Update.to==Positions[N]&&
                    Consumer.InstanceId()==Id&&Consumer.Cursor().generation==stableGeneration&&Verify()&&!Ended))return false;
            }
            const auto terminal=S;
            for(unsigned N=0;N<30;++N){
                ++S.simTick;
                if(!Test.TestTrue(TEXT("type5 held terminal clip"),Consumer.Publish(Anim,Asset,++Serial,S,SampleKind::Forward,1.f,Update)==EClipPublish::Published&&
                    Update.from==S.length&&Update.to==S.length&&Consumer.InstanceId()==Id&&Verify()&&!Ended))return false;
            }
            S=terminal;S.simTick-=3;S.position=Positions[Positions.Num()-3];
            if(!Test.TestTrue(TEXT("type5 rewind from held terminal through actual warp"),Consumer.Publish(Anim,Asset,++Serial,S,SampleKind::Correction,1.f,Update)==EClipPublish::Published&&
                Update.command==ClipCommand::Seek&&Update.from==Update.to&&Consumer.InstanceId()==Id&&
                Consumer.Cursor().generation==stableGeneration&&Verify()&&!Ended))return false;
            Test.AddInfo(FString::Printf(TEXT("VAULT5_CLIP_BOUNDARIES windows=%d samples=%d held=30 rewind=1 generation=%llu"),Windows.Num(),Positions.Num(),(unsigned long long)stableGeneration));
        }
        const auto Before=I->GetPosition();I->Advance(.5f,nullptr,false);
        if(!Test.TestTrue(TEXT("no independent authored playback clock"),I->GetPosition()==Before&&!Ended))return false;
        auto* Foreign=new FAnimMontageInstance();Foreign->Initialize(Asset);Anim->MontageInstances.Add(Foreign);
        const auto ForeignId=Foreign->GetInstanceID();
        const auto OldSerial=Consumer.Cursor().serial;
        auto Next=S;++Next.action;
        const auto Conflict=Consumer.Publish(Anim,Asset,++Serial,Next,SampleKind::Correction,1.f,Update);
        const bool ForeignIntact=Anim->GetMontageInstanceForID(ForeignId)==Foreign;
        Anim->MontageInstances.RemoveSingle(Foreign);delete Foreign;
        if(!Test.TestTrue(TEXT("foreign group conflict leaves old owner and serial untouched"),Conflict==EClipPublish::Conflict&&ForeignIntact&&
            Consumer.Cursor().serial==OldSerial&&Consumer.InstanceId()==Id&&Verify()))return false;
        const auto Generation=Consumer.Cursor().generation;S=Next;
        if(!Test.TestTrue(TEXT("action replacement retires old montage only"),Consumer.Publish(Anim,Asset,++Serial,S,SampleKind::Correction,1.f,Update)==EClipPublish::Published&&
            Consumer.Cursor().generation>Generation&&Consumer.InstanceId()!=Id&&!Anim->GetMontageInstanceForID(Id)&&!Ended))return false;
        const auto ReinitGeneration=Consumer.Cursor().generation;
        Anim->UninitializeAnimation();Anim->InitializeAnimation();
        if(!Test.TestFalse(TEXT("old publication invalid after reinit"),Consumer.IsCurrent(Anim,Asset,S,1.f)))return false;
        if(!Test.TestTrue(TEXT("reinitialized owner correction"),Consumer.Publish(Anim,Asset,++Serial,S,SampleKind::Correction,1.f,Update)==EClipPublish::Published&&
            Consumer.Cursor().generation>ReinitGeneration&&Consumer.IsCurrent(Anim,Asset,S,1.f)))return false;
        S.phase=ClipPhase::Finished;
        if(!Test.TestTrue(TEXT("terminal cleanup"),Consumer.Publish(Anim,Asset,++Serial,S,SampleKind::Correction,1.f,Update)==EClipPublish::Published&&
            !Consumer.Cursor().hasInstance&&Anim->MontageInstances.IsEmpty()&&!Ended))return false;
        S.phase=ClipPhase::Playing;
        if(!Test.TestTrue(TEXT("stale packet cannot resurrect"),Consumer.Publish(Anim,Asset,Serial-1,S,SampleKind::Correction,1.f,Update)==EClipPublish::Stale&&Anim->MontageInstances.IsEmpty()))return false;
        TArray<FMotionWarpingWindowData> Windows;UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(Asset,Windows);
        Test.AddInfo(FString::Printf(TEXT("GP040_AUTHORED_CORRECTION type=%llu asset=%s length=%.6f notifies=%d warp_windows=%d generations=%llu"),
            (unsigned long long)Type,*Asset->GetPathName(),S.length,Asset->Notifies.Num(),Windows.Num(),(unsigned long long)Consumer.Cursor().generation));
        ++Count;
    }
    return Test.TestEqual(TEXT("all selected original authored assets"),Count,uint64(Types.Num()));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040AuthoredClipCorrection,"PWGv3.GP040.C16.AuthoredClipCorrection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040AuthoredClipCorrection::RunTest(const FString&){return RunAuthoredClipCorrection(*this,0);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault13ClipCorrection,"PWGv3.GP040.C16.Vault13ClipCorrection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault13ClipCorrection::RunTest(const FString&){return RunAuthoredClipCorrection(*this,13);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault8ClipCorrection,"PWGv3.GP040.C16.Vault8ClipCorrection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault8ClipCorrection::RunTest(const FString&){return RunAuthoredClipCorrection(*this,8);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault7ClipCorrection,"PWGv3.GP040.C16.Vault7ClipCorrection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault7ClipCorrection::RunTest(const FString&){return RunAuthoredClipCorrection(*this,7);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault9ClipCorrection,"PWGv3.GP040.C16.Vault9ClipCorrection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault9ClipCorrection::RunTest(const FString&){return RunAuthoredClipCorrection(*this,9);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault10ClipCorrection,"PWGv3.GP040.C16.Vault10ClipCorrection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault10ClipCorrection::RunTest(const FString&){return RunAuthoredClipCorrection(*this,10);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault5ClipCorrection,"PWGv3.GP040.C16.Vault5ClipCorrection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault5ClipCorrection::RunTest(const FString&){return RunAuthoredClipCorrection(*this,5);}
// CP663: try the original actual pawn's initialized linked graph, without
// creating replacement AnimInstances, linking layers manually, forging an
// owner callback, possessing a gameplay pawn, or writing Blueprint state.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040ActualLinkedClip,"PWGv3.GP040.C16.ActualLinkedClip",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040ActualLinkedClip::RunTest(const FString&){
#define LINK_CHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    auto* PawnClass=LoadObject<UClass>(nullptr,TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"));
    LINK_CHECK(Library&&GIClass&&PawnClass&&GEngine);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);LINK_CHECK(Scene);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);GEngine->DestroyWorldContext(Scene);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    FActorSpawnParameters spawn;spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Pawn=Scene->SpawnActor<APawn>(PawnClass,FVector::ZeroVector,FRotator::ZeroRotator,spawn);
    LINK_CHECK(Pawn&&!Pawn->HasActorBegunPlay()&&!Pawn->GetController());
    auto* Mover=Pawn->FindComponentByClass<UMoverComponent>();
    auto* Warp=Pawn->FindComponentByClass<UMotionWarpingComponent>();
    auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
    auto* Mesh=Adapter?Adapter->GetMesh():(Mover?Mover->GetPrimaryVisualComponent<USkeletalMeshComponent>():nullptr);
    if(!Mesh||!Mesh->GetSkeletalMeshAsset()||Mesh->GetBoneIndex(TEXT("attach"))==INDEX_NONE){
        TInlineComponentArray<USkeletalMeshComponent*> Candidates(Pawn);Mesh=nullptr;
        for(auto* candidate:Candidates){
            if(!IsValid(candidate)||!candidate->GetSkeletalMeshAsset()||candidate->GetBoneIndex(TEXT("attach"))==INDEX_NONE)continue;
            LINK_CHECK(!Mesh);Mesh=candidate;
        }
    }
    LINK_CHECK(Mesh&&Mesh->GetOwner()==Pawn&&Mesh->GetSkeletalMeshAsset());
    auto* Main=Mesh->GetAnimInstance();
    const auto& Links=static_cast<const USkeletalMeshComponent*>(Mesh)->GetLinkedAnimInstances();
    AddInfo(FString::Printf(TEXT("ACTUAL_LINKED_BASE mesh=%s class=%s registered=%d main=%s initialized=%d links=%d"),
        *GetPathNameSafe(Mesh),*GetPathNameSafe(Mesh->GetAnimClass()),int32(Mesh->IsRegistered()),
        *GetPathNameSafe(Main?Main->GetClass():nullptr),int32(Main&&Main->IsInitialized()),Links.Num()));
    LINK_CHECK(Main&&Main->TryGetPawnOwner()==Pawn&&Main->GetSkelMeshComponent()==Mesh&&Main->IsInitialized()&&!Mesh->IsRunningParallelEvaluation());
    UAnimInstance* IK=nullptr;UAnimInstance* Layer=nullptr;
    auto isClass=[](const UAnimInstance* a,const TCHAR* path){
        if(!a)return false;for(auto* c=a->GetClass();c;c=c->GetSuperClass())if(c->GetPathName()==path)return true;return false;};
    for(auto* L:Links){
        LINK_CHECK(L&&L->GetSkelMeshComponent()==Mesh&&L->TryGetPawnOwner()==Pawn&&L->IsInitialized());
        AddInfo(FString::Printf(TEXT("ACTUAL_LINKED_INSTANCE class=%s"),*L->GetClass()->GetPathName()));
        if(isClass(L,TEXT("/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourIK.ABP_ParkourIK_C"))){LINK_CHECK(!IK);IK=L;}
        if(isClass(L,TEXT("/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourSystemLayer.ABP_ParkourSystemLayer_C"))){LINK_CHECK(!Layer);Layer=L;}
    }
    LINK_CHECK(IK&&Layer);
    TArray<UAnimMontage*> Catalogue;LINK_CHECK(OriginalCatalogue(Library,Scene,Catalogue));
    const auto transform=Pawn->GetActorTransform();
    const FName bones[]{TEXT("attach"),TEXT("hand_l"),TEXT("hand_r"),TEXT("foot_l"),TEXT("foot_r"),TEXT("root"),TEXT("pelvis")};
    const auto& skeleton=Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
    TArray<FBoneIndexType> indices{0};
    std::array<int32,7> boneIndices{};
    for(unsigned i=0;i<7;++i){
        boneIndices[i]=skeleton.FindBoneIndex(bones[i]);LINK_CHECK(boneIndices[i]!=INDEX_NONE);
        indices.AddUnique(FBoneIndexType(boneIndices[i]));
    }
    skeleton.EnsureParentsExistAndSort(indices);
    unsigned samples=0;
    for(uint64 type:{5,94}){
        LINK_CHECK(Catalogue.IsValidIndex(int32(type)-1));
        auto* Asset=Catalogue[int32(type)-1];LINK_CHECK(Asset&&Asset->GetPlayLength()>0.);
        FNativeMontagePresentation consumer;
        ON_SCOPE_EXIT {consumer.Release();};
        ClipSample sample;sample.scope={1,2,3,4};sample.action=type;sample.asset=type;
        sample.assetRevision=1;sample.section=1;sample.simTick=100;sample.length=Asset->GetPlayLength();
        ClipUpdate update;uint64 serial=0;
        std::array<FVector,7> previous{},first{};
        double changed=0.,returnError=0.;
        for(double fraction:{.2,.8,.2}){
            sample.position=sample.length*fraction;++sample.simTick;
            LINK_CHECK(consumer.Publish(Main,Asset,++serial,sample,SampleKind::Correction,1.f,update)==EClipPublish::Published);
            Mesh->TickAnimation(1.f/60.f,false);Mesh->RefreshBoneTransforms(nullptr);
            LINK_CHECK(!Mesh->IsRunningParallelEvaluation()&&Mesh->GetAnimInstance()==Main&&
                consumer.IsCurrent(Main,Asset,sample,1.f)&&Pawn->GetActorTransform().Equals(transform,.001));
            auto* owned=Main->GetMontageInstanceForID(consumer.InstanceId());
            LINK_CHECK(owned&&!owned->IsPlaying()&&owned->IsRootMotionDisabled());
            LINK_CHECK(static_cast<const USkeletalMeshComponent*>(Mesh)->GetLinkedAnimInstances().Contains(IK)&&
                static_cast<const USkeletalMeshComponent*>(Mesh)->GetLinkedAnimInstances().Contains(Layer));
            FMemMark mark(FMemStack::Get());
            FBoneContainer container(indices,UE::Anim::FCurveFilterSettings(UE::Anim::ECurveFilterMode::DisallowAll),*Mesh->GetSkeletalMeshAsset());
            FCSPose<FCompactPose> authored;
            UMotionWarpingUtilities::ExtractComponentSpacePose(Asset,container,float(sample.position),false,authored);
            const auto root=authored.GetComponentSpaceTransform(FCompactPoseBoneIndex(0));
            LINK_CHECK(!root.ContainsNaN()&&root.GetRotation().IsNormalized());
            for(unsigned i=0;i<7;++i){
                LINK_CHECK(Mesh->GetBoneIndex(bones[i])!=INDEX_NONE);
                const auto index=container.MakeCompactPoseIndex(FMeshPoseBoneIndex(boneIndices[i]));
                LINK_CHECK(index.GetInt()>=0&&index.GetInt()<container.GetCompactPoseNumBones());
                const auto source=authored.GetComponentSpaceTransform(index).GetLocation();
                const auto relative=root.InverseTransformPosition(source);
                const auto graph=Mesh->GetSocketTransform(bones[i],RTS_Component).GetLocation();
                LINK_CHECK(!relative.ContainsNaN()&&!graph.ContainsNaN());
                AddInfo(FString::Printf(TEXT("ACTUAL_LINKED_SOURCE type=%llu sample=%llu name=%s source=%s root_relative=%s graph_delta=%.6f"),
                    (unsigned long long)type,(unsigned long long)serial,*bones[i].ToString(),*source.ToString(),*relative.ToString(),FVector::Dist(graph,relative)));
                const auto point=Mesh->GetSocketTransform(bones[i],RTS_Component).GetLocation();
                LINK_CHECK(!point.ContainsNaN());
                const double delta=serial>1?FVector::Dist(point,previous[i]):0.;
                if(i<5)changed=FMath::Max(changed,delta);
                if(serial==1)first[i]=point;
                if(serial==3)returnError=FMath::Max(returnError,FVector::Dist(point,first[i]));
                AddInfo(FString::Printf(TEXT("ACTUAL_LINKED_BONE type=%llu sample=%llu name=%s pos=%s delta_cm=%.6f return_cm=%.6f"),
                    (unsigned long long)type,(unsigned long long)serial,*bones[i].ToString(),*point.ToString(),delta,
                    serial==3?FVector::Dist(point,first[i]):0.));
                previous[i]=point;
            }
            AddInfo(FString::Printf(TEXT("ACTUAL_LINKED_CURVES type=%llu sample=%llu lh=%.6f rh=%.6f lf=%.6f rf=%.6f"),
                (unsigned long long)type,(unsigned long long)serial,Main->GetCurveValue(TEXT("LeftHandIK")),
                Main->GetCurveValue(TEXT("RightHandIK")),Main->GetCurveValue(TEXT("LeftFootIK")),Main->GetCurveValue(TEXT("RightFootIK"))));
            if(serial==3){
                // Same accepted sample, no new clip command: test whether
                // the observed hand residual is transient graph history.
                for(unsigned frame=1;frame<=30;++frame){
                    Mesh->TickAnimation(1.f/60.f,false);Mesh->RefreshBoneTransforms(nullptr);
                    LINK_CHECK(consumer.IsCurrent(Main,Asset,sample,1.f)&&Pawn->GetActorTransform().Equals(transform,.001)&&
                        !Mesh->IsRunningParallelEvaluation()&&Mesh->GetAnimInstance()==Main);
                    if(frame==1||frame==2||frame==5||frame==10||frame==30){
                        const auto left=Mesh->GetSocketTransform(bones[1],RTS_Component).GetLocation();
                        const auto right=Mesh->GetSocketTransform(bones[2],RTS_Component).GetLocation();
                        LINK_CHECK(!left.ContainsNaN()&&!right.ContainsNaN());
                        AddInfo(FString::Printf(TEXT("ACTUAL_LINKED_SETTLE type=%llu frame=%u left_return=%.6f right_return=%.6f"),
                            (unsigned long long)type,frame,FVector::Dist(left,first[1]),FVector::Dist(right,first[2])));
                    }
                }
            }
            ++samples;
        }
        LINK_CHECK(changed>.001);
        AddInfo(FString::Printf(TEXT("ACTUAL_LINKED_CLIP type=%llu samples=3 max_dist_cm=%.6f return_cm=%.6f root_disabled=1 gameplay_owner=0"),(unsigned long long)type,changed,returnError));
        LINK_CHECK(consumer.Release());
    }
#undef LINK_CHECK
    return TestEqual(TEXT("original linked graph clip evaluations, no native gameplay owner"),samples,6u);
}
// CP658: read-only actual authored terminal bone/curve witness. Compare
// root-relative body configuration, not world contacts or evaluated IK.
// No pose write, no new selector or automatic successor authorization.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault5PoseSource,"PWGv3.GP040.C03.Vault5PoseSource",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault5PoseSource::RunTest(const FString&){
#define PS_CHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    auto* PawnClass=LoadObject<UClass>(nullptr,TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"));
    PS_CHECK(Library&&GIClass&&PawnClass&&GEngine);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);PS_CHECK(Scene);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);GEngine->DestroyWorldContext(Scene);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    FActorSpawnParameters spawn;spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Pawn=Scene->SpawnActor<APawn>(PawnClass,FVector::ZeroVector,FRotator::ZeroRotator,spawn);
    PS_CHECK(Pawn&&!Pawn->HasActorBegunPlay()&&!Pawn->GetController());
    auto* Mover=Pawn->FindComponentByClass<UMoverComponent>();
    auto* Mesh=Mover?Mover->GetPrimaryVisualComponent<USkeletalMeshComponent>():nullptr;
    if(!Mesh||!Mesh->GetSkeletalMeshAsset()||Mesh->GetBoneIndex(TEXT("attach"))==INDEX_NONE){
        TInlineComponentArray<USkeletalMeshComponent*> Candidates(Pawn);Mesh=nullptr;
        for(auto* candidate:Candidates){
            if(!IsValid(candidate)||!candidate->GetSkeletalMeshAsset()||candidate->GetBoneIndex(TEXT("attach"))==INDEX_NONE)continue;
            PS_CHECK(!Mesh);Mesh=candidate;
        }
    }
    PS_CHECK(Mesh&&Mesh->GetOwner()==Pawn&&Mesh->GetSkeletalMeshAsset());
    auto* MeshAsset=Mesh->GetSkeletalMeshAsset();
    const auto& skeleton=MeshAsset->GetRefSkeleton();
    const FName names[]{TEXT("attach"),TEXT("hand_l"),TEXT("hand_r"),TEXT("foot_l"),TEXT("foot_r")};
    const FName curveNames[]{TEXT("LeftHandIK"),TEXT("RightHandIK"),TEXT("LeftFootIK"),TEXT("RightFootIK")};
    TArray<FBoneIndexType> indices{0};
    std::array<int32,5> meshIndices{};
    for(unsigned i=0;i<5;++i){
        meshIndices[i]=skeleton.FindBoneIndex(names[i]);PS_CHECK(meshIndices[i]>0);
        indices.Add(FBoneIndexType(meshIndices[i]));
    }
    skeleton.EnsureParentsExistAndSort(indices);
    const FQuat basis=Mesh->GetRelativeRotation().Quaternion();PS_CHECK(basis.IsNormalized());
    TArray<UAnimMontage*> Catalogue;PS_CHECK(OriginalCatalogue(Library,Scene,Catalogue));
    std::array<std::array<std::array<FVector,5>,3>,3> poses{};
    unsigned row=0;
    for(uint64 Type:{5,94,95}){
        PS_CHECK(Catalogue.IsValidIndex(int32(Type)-1));
        auto* Asset=Catalogue[int32(Type)-1];
        PS_CHECK(Asset&&Asset->GetSkeleton()&&Asset->GetSkeleton()->IsCompatibleMesh(MeshAsset)&&
            Asset->SlotAnimTracks.Num()==1&&Asset->GetPlayLength()>3.f/60.f);
        if(Type==5)PS_CHECK(Asset->GetPathName()==vault11::AssetPath5);
        for(unsigned sample=0;sample<3;++sample){
            const float length=Asset->GetPlayLength();
            const float time=sample==2?std::nextafter(length,0.f):length-float(2-sample)/60.f;
            const auto* segment=Asset->SlotAnimTracks[0].AnimTrack.GetSegmentAtTime(time);
            PS_CHECK(segment&&segment->GetAnimReference());
            FMemMark mark(FMemStack::Get());
            FBoneContainer bones(indices,UE::Anim::FCurveFilterSettings(UE::Anim::ECurveFilterMode::DisallowAll),*MeshAsset);
            FCSPose<FCompactPose> pose;
            UMotionWarpingUtilities::ExtractComponentSpacePose(Asset,bones,time,false,pose);
            const auto root=pose.GetComponentSpaceTransform(FCompactPoseBoneIndex(0));
            PS_CHECK(!root.ContainsNaN()&&root.GetRotation().IsNormalized());
            for(unsigned i=0;i<5;++i){
                const auto index=bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(meshIndices[i]));
                PS_CHECK(index.GetInt()>=0&&index.GetInt()<bones.GetCompactPoseNumBones());
                const auto bone=pose.GetComponentSpaceTransform(index);PS_CHECK(!bone.ContainsNaN());
                // Remove authored root trajectory, rotate to actual pawn
                // visual basis; these are offsets, not contact positions.
                poses[row][sample][i]=basis.RotateVector(root.InverseTransformPosition(bone.GetLocation()));
                PS_CHECK(!poses[row][sample][i].ContainsNaN());
            }
            const UAnimSequenceBase* source=segment->GetAnimReference();
            const float t=FMath::Clamp(segment->ConvertTrackPosToAnimPos(time),segment->AnimStartTime,segment->AnimEndTime);
            FString curves;
            for(unsigned i=0;i<4;++i){
                if(source->HasCurveData(curveNames[i])){
                    const float value=source->EvaluateCurveData(curveNames[i],FAnimExtractContext(double(t)));
                    PS_CHECK(FMath::IsFinite(value));curves+=FString::Printf(TEXT(" %s=%.6f"),*curveNames[i].ToString(),value);
                }else curves+=FString::Printf(TEXT(" %s=ABSENT"),*curveNames[i].ToString());
            }
            const auto& p=poses[row][sample];
            AddInfo(FString::Printf(TEXT("VAULT5_POSE_SOURCE asset=%llu sample=%u time=%.9f attach=%s lh=%s rh=%s lf=%s rf=%s%s"),
                (unsigned long long)Type,sample,time,*p[0].ToString(),*p[1].ToString(),*p[2].ToString(),*p[3].ToString(),*p[4].ToString(),*curves));
        }
        ++row;
    }
    for(unsigned sample=0;sample<3;++sample){
        // Compare relative to attach so root offsets do not masquerade
        // as articulation differences. No numerical classification gate.
        std::array<double,2> all{},feet{};
        for(unsigned reference=1;reference<=2;++reference)for(unsigned i=1;i<5;++i){
            const auto delta=(poses[0][sample][i]-poses[0][sample][0])-
                (poses[reference][sample][i]-poses[reference][sample][0]);
            all[reference-1]+=delta.SizeSquared();
            if(i>=3)feet[reference-1]+=delta.SizeSquared();
        }
        AddInfo(FString::Printf(TEXT("VAULT5_POSE_DELTA sample=%u attach_relative_rms94=%.6f rms95=%.6f feet_rms94=%.6f feet_rms95=%.6f linked_ik=0"),
            sample,std::sqrt(all[0]/4.),std::sqrt(all[1]/4.),std::sqrt(feet[0]/2.),std::sqrt(feet[1]/2.)));
    }
#undef PS_CHECK
    return TestEqual(TEXT("actual terminal source clips extracted"),row,3u);
}


// C08: read-only audit of the actual original corner chooser, catalogue and
// lateral locomotion. No pose publication, input, new action ID or motor.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040CornerPlaneAudit,"PWGv3.GP040.C08.CornerPlaneAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040CornerPlaneAudit::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,TEXT("/AST_ParkourSystem/Character/Animation/MotionMatchingData/CHT_ParkourCornerMontages.CHT_ParkourCornerMontages"));
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    auto* PawnClass=LoadObject<UClass>(nullptr,TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"));
    if(!Table||!Library||!GIClass||!PawnClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);if(!GI)return false;
    World->SetGameInstance(GI);
    // BP SCS components are not guaranteed on the CDO. Instantiate only
    // inside this isolated non-playing world, with no controller or input.
    FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Pawn=World->SpawnActor<APawn>(PawnClass,FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    if(!TestTrue(TEXT("actual isolated BP pawn without BeginPlay"),Pawn&&!Pawn->HasActorBegunPlay()))return false;
    auto* Mover=Pawn->FindComponentByClass<UMoverComponent>();
    auto* Mesh=Mover?Mover->GetPrimaryVisualComponent<USkeletalMeshComponent>():nullptr;
    if(!Mesh||!Mesh->GetSkeletalMeshAsset()||Mesh->GetBoneIndex(TEXT("attach"))==INDEX_NONE){
        TInlineComponentArray<USkeletalMeshComponent*> Candidates(Pawn);
        Mesh=nullptr;
        for(auto* Candidate:Candidates){
            if(!IsValid(Candidate)||!Candidate->GetSkeletalMeshAsset()||Candidate->GetBoneIndex(TEXT("attach"))==INDEX_NONE)continue;
            if(Mesh){Mesh=nullptr;break;}Mesh=Candidate;
        }
    }
    const bool ActualBasis=IsValid(Mesh)&&Mesh->GetOwner()==Pawn&&Mesh->GetSkeletalMeshAsset();
    // If the original BP defers visual ownership until gameplay, preserve
    // the asset/chooser audit without pretending to have the live basis.
    const FTransform Visual=ActualBasis?Mesh->GetComponentTransform().GetRelativeTransform(Pawn->GetActorTransform()):
        FTransform(FRotator(0,-90,0),FVector(0,0,-88));
    if(!TransformValid(Visual))return false;
    AddInfo(FString::Printf(TEXT("GP040_CORNER_VISUAL actual=%d mesh=%s relative=%s"),int32(ActualBasis),*GetPathNameSafe(Mesh),*Visual.ToString()));
    TArray<UAnimMontage*> Catalogue;
    if(!OriginalCatalogue(Library,World,Catalogue))return false;
    const auto Data=Table->GetContextData();const UScriptStruct* In=nullptr;const UScriptStruct* Out=nullptr;
    for(const auto& Entry:Data){
        const auto* C=Entry.GetPtr<FContextObjectTypeStruct>();if(!C||!C->Struct)return false;
        if(C->Direction==EContextObjectDirection::Read&&!In&&C->Struct->GetPathName()==TEXT("/AST_ParkourSystem/Blueprints/Structs/S_ParkourCornerChooserInput.S_ParkourCornerChooserInput"))In=C->Struct;
        else if(C->Direction!=EContextObjectDirection::Read&&!Out&&C->Struct->GetPathName()==OutputStruct)Out=C->Struct;
        else return false;
    }
    if(!In||!Out||Data.Num()!=2)return false;
    // Enumerate only actual finite authored enum/boolean input domains.
    // Unknown numeric input refuses the audit rather than inventing a range.
    struct FDomain{FProperty* Property=nullptr;TArray<uint8> Values;};
    TArray<FDomain> Domains;int32 Combinations=1;
    for(TFieldIterator<FProperty> It(In);It;++It){
        auto* P=*It;FDomain D;D.Property=P;
        const UEnum* E=nullptr;
        if(const auto* Enum=CastField<FEnumProperty>(P))E=Enum->GetEnum();
        else if(const auto* Byte=CastField<FByteProperty>(P))E=Byte->Enum;
        if(E){
            for(int32 I=0;I<E->NumEnums();++I){
                const int64 V=E->GetValueByIndex(I);
                const FString N=E->GetNameStringByIndex(I);
                if(V<0||V>MAX_uint8||N.EndsWith(TEXT("_MAX"))||E->HasMetaData(TEXT("Hidden"),I))continue;
                D.Values.AddUnique(uint8(V));
                AddInfo(FString::Printf(TEXT("GP040_CORNER_ENUM field=%s value=%lld name=%s display=%s"),
                    *P->GetAuthoredName(),(long long)V,*N,*E->GetDisplayNameTextByIndex(I).ToString()));
            }
        }else if(CastField<FBoolProperty>(P))D.Values={0,1};
        AddInfo(FString::Printf(TEXT("GP040_CORNER_INPUT name=%s type=%s count=%d"),
            *P->GetAuthoredName(),*P->GetCPPType(),D.Values.Num()));
        if(D.Values.IsEmpty()||D.Values.Num()>16||Combinations>128/D.Values.Num())return false;
        Combinations*=D.Values.Num();Domains.Add(MoveTemp(D));
    }
    if(Domains.IsEmpty())return false;
    TSet<uint8> Chosen;
    for(int32 Case=0;Case<Combinations;++Case){
        FStructOnScope Input(In),Output(Out);int32 Index=Case;FString Labels;
        for(const auto& D:Domains){
            const auto Value=D.Values[Index%D.Values.Num()];Index/=D.Values.Num();
            if(auto* B=CastField<FBoolProperty>(D.Property))B->SetPropertyValue_InContainer(Input.GetStructMemory(),Value!=0);
            else if(auto* E=CastField<FEnumProperty>(D.Property))E->GetUnderlyingProperty()->SetIntPropertyValue(E->ContainerPtrToValuePtr<void>(Input.GetStructMemory()),uint64(Value));
            else if(auto* Byte=CastField<FByteProperty>(D.Property))Byte->SetPropertyValue_InContainer(Input.GetStructMemory(),Value);
            else return false;
            Labels+=FString::Printf(TEXT("%s=%u "),*D.Property->GetAuthoredName(),unsigned(Value));
        }
        FChooserEvaluationContext Ctx;
        for(const auto& Entry:Data){
            const auto* C=Entry.GetPtr<FContextObjectTypeStruct>();
            if(C->Struct==In)Ctx.AddStructViewParam(FStructView(In,Input.GetStructMemory()));
            else{
                Ctx.OutputArrays.Add(FChooserEvaluationOutputArray(uint32(Ctx.Params.Num())));
                Ctx.AddStructViewParam(FStructView(Out,Output.GetStructMemory()));
            }
        }
        const auto Selector=UChooserFunctionLibrary::MakeEvaluateChooser(Table);
        UChooserFunctionLibrary::EvaluateObjectChooserBaseMulti(Ctx,Selector,UObject::StaticClass(),false);
        if(Ctx.OutputArrays.Num()!=1)return false;
        const auto& Rows=Ctx.OutputArrays[0].OutputValues;
        AddInfo(FString::Printf(TEXT("GP040_CORNER_CASE %s rows=%d"),*Labels,Rows.Num()));
        if(Rows.Num()>MaxRows)return false;
        for(const auto& Row:Rows){
            uint8 Type=0,InState=0,OutState=0;
            if(Row.GetScriptStruct()!=Out||!ReadByte(Out,Row.GetMemory(),TEXT("ParkourTypeNumber"),Type)||
                !ReadByte(Out,Row.GetMemory(),TEXT("InState"),InState)||!ReadByte(Out,Row.GetMemory(),TEXT("OutState"),OutState)||
                !Type||!Catalogue.IsValidIndex(int32(Type)-1)||!IsValid(Catalogue[int32(Type)-1]))return false;
            auto* M=Catalogue[int32(Type)-1];
            if(!TestTrue(TEXT("chooser returns original Corner montage"),M->GetPathName().Contains(TEXT("/ClimbAnimations/Corner/"))))return false;
            AddInfo(FString::Printf(TEXT("GP040_CORNER_ROW type=%u in=%u out=%u asset=%s"),unsigned(Type),unsigned(InState),unsigned(OutState),*M->GetPathName()));
            Chosen.Add(Type);
        }
    }
    if(!TestEqual(TEXT("eight actual Corner catalogue rows"),Chosen.Num(),8))return false;
    // Original mesh basis, initial actor facing +X or -X. Integrate the
    // unwarped authored root in fixed orientation frames, not a new
    // collision path or a claim that the warped target must be identical.
    auto Measure=[&](UAnimSequenceBase* A,const TCHAR* Kind)->bool{
        if(!IsValid(A)||!A->GetSkeleton()||A->GetPlayLength()<=0)return false;
        const auto Full=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(A,0.f,A->GetPlayLength());
        if(!TestTrue(FString(TEXT("finite full root "))+A->GetName(),TransformValid(Full)))return false;
        for(int Facing:{-1,1}){
            const FTransform Initial(FRotator(0,Facing>0?0:180,0),FVector::ZeroVector);
            FTransform Actor=Initial;
            double PeakY=0.,AbsY=0.,PeakFacingY=0.;
            for(int32 I=0;I<120;++I){
                const float T=I==119?A->GetPlayLength():A->GetPlayLength()*(float(I+1)/120.f);
                // Cumulative root in the original start basis avoids
                // repeated quaternion composition drift in this audit.
                const auto Delta=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(A,0.f,T);
                if(!TestTrue(FString::Printf(TEXT("finite cumulative root %s sample=%d"),*A->GetName(),I),TransformValid(Delta)))return false;
                const auto M=Visual*Initial;
                const auto Next=Initial.GetRelativeTransform(M)*(Delta*M);
                if(!TestTrue(FString::Printf(TEXT("finite actor root %s sample=%d"),*A->GetName(),I),TransformValid(Next)))return false;
                AbsY+=FMath::Abs(Next.GetLocation().Y-Actor.GetLocation().Y);
                PeakY=FMath::Max(PeakY,FMath::Abs(Next.GetLocation().Y));
                PeakFacingY=FMath::Max(PeakFacingY,FMath::Abs(Next.GetRotation().GetForwardVector().Y));
                Actor=Next;
            }
            AddInfo(FString::Printf(TEXT("GP040_CORNER_ROOT kind=%s facing=%d asset=%s length=%.6f root=%s end=%s yaw=%.6f peak_y=%.6f abs_y=%.6f peak_forward_y=%.6f"),
                Kind,Facing,*A->GetName(),A->GetPlayLength(),*Full.ToString(),*Actor.GetLocation().ToString(),
                Actor.Rotator().Yaw,PeakY,AbsY,PeakFacingY));
        }
        return true;
    };
    for(uint8 Type:Chosen){
        auto* M=Catalogue[int32(Type)-1];if(!Measure(M,TEXT("corner")))return false;
        TArray<FMotionWarpingWindowData> Windows;
        UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(M,Windows);
        AddInfo(FString::Printf(TEXT("GP040_CORNER_MONTAGE type=%u windows=%d sections=%d slots=%d"),
            unsigned(Type),Windows.Num(),M->CompositeSections.Num(),M->SlotAnimTracks.Num()));
        for(const auto& W:Windows){
            const auto* Mod=W.AnimNotify?Cast<URootMotionModifier_SkewWarp>(W.AnimNotify->RootMotionModifier):nullptr;
            if(!TestTrue(TEXT("valid original warp interval"),W.StartTime>=0&&W.EndTime>W.StartTime&&W.EndTime<=M->GetPlayLength()))return false;
            AddInfo(FString::Printf(TEXT("GP040_CORNER_WINDOW type=%u start=%.6f end=%.6f target=%s bone=%s rotation=%d translation=%d"),
                unsigned(Type),W.StartTime,W.EndTime,Mod?*Mod->WarpTargetName.ToString():TEXT("unsupported"),
                Mod?*Mod->WarpPointAnimBoneName.ToString():TEXT("none"),int32(Mod&&Mod->bWarpRotation),int32(Mod&&Mod->bWarpTranslation)));
        }
        for(const auto& N:M->Notifies)AddInfo(FString::Printf(TEXT("GP040_CORNER_NOTIFY type=%u name=%s at=%.6f"),
            unsigned(Type),*N.NotifyName.ToString(),N.GetTriggerTime()));
    }
    for(const TCHAR* Name:{TEXT("Braced_MoveLeft"),TEXT("Braced_MoveRight"),TEXT("FreeHang_Moveleft"),TEXT("FreeHang_MoveRight")}){
        const auto Path=FString::Printf(TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Locomotion/%s.%s"),Name,Name);
        if(!Measure(LoadObject<UAnimSequenceBase>(nullptr,*Path),TEXT("locomotion")))return false;
    }
    return true;
}
// CP442: exercise the original Ground chooser with the actual independently
// measured CP441 authored 60kg crate width/height. Selection-only: no input
// injection, no gameplay or PoseSearch/physics acceptance claim.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040AuthoredMantleChooserTest,"PWGv3.GP040.AuthoredMantleChooser",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040AuthoredMantleChooserTest::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    const auto* Result=LoadObject<UScriptStruct>(nullptr,TEXT("/AST_ParkourSystem/Blueprints/S_ParkourCheckResult.S_ParkourCheckResult"));
    const auto* Height=Result?CastField<FDoubleProperty>(Field(Result,TEXT("BackLedgeHeight"))):nullptr;
    if(!Table||!Library||!GIClass||!Height)return false;
    FStructOnScope Defaults(Result);
    const double VaultHeight=Height->GetPropertyValue_InContainer(Defaults.GetStructMemory());
    if(!FMath::IsFinite(VaultHeight)||VaultHeight<0.)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    FNativeAstGroundChooserInput G;G.WallHeight=200.248276;G.WallDepth=199.600001895;
    G.VaultHeight=VaultHeight;G.LedgeType=2;G.NextClimbStyle=0;
    for(double Speed:{0.,150.,250.,375.}){
        G.CharacterMovementSpeed=Speed;
        TArray<FNativeAstAirCandidate> C;
        const auto Status=ReadAstCandidatesInWorld(World,Table,Library,G.NextClimbStyle,&G,C);
        AddInfo(FString::Printf(TEXT("AUTHORED_MANTLE_CHOOSER height=%.6f depth=%.6f vault=%.6f speed=%.1f status=%d count=%d"),
            G.WallHeight,G.WallDepth,VaultHeight,Speed,int32(Status),C.Num()));
        for(const auto& Row:C)AddInfo(FString::Printf(TEXT("AUTHORED_MANTLE_ROW type=%u style=%u in=%u out=%u asset=%s"),
            unsigned(Row.ParkourType),unsigned(Row.ClimbStyle),unsigned(Row.InState),unsigned(Row.OutState),*GetPathNameSafe(Row.Montage.Get())));
        TestTrue(TEXT("actual authored wide Mantle selects implemented braced ground action"),
            Status==EAstAirCapture::Captured&&C.Num()==1&&(C[0].ParkourType==1||C[0].ParkourType==2)&&
            C[0].ClimbStyle==0&&C[0].InState==4&&C[0].OutState==3);
    }
    return true;
}
// CP116: selection-only audit of original Ground Vault rows and all authored windows.
// This test is intentionally not a new motor, does not play an animation or alter the BPC.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultAssetAudit,"PWGv3.GP040.VaultAssetAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultAssetAudit::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    const auto Context=Table->GetContextData();const UScriptStruct* In=nullptr;
    for(const auto& Entry:Context)if(const auto* P=Entry.GetPtr<FContextObjectTypeStruct>();P&&P->Struct&&P->Struct->GetPathName()==GroundInputStruct)In=P->Struct;
    if(!In)return false;
    uint8 Vault=255;
    if(!TestTrue(TEXT("actual authored Vault enum"),NamedEnumByte(In,TEXT("LedgeType"),TEXT("NewEnumerator1"),Vault)))return false;
    TMap<uint8,FNativeAstAirCandidate> Seen;
    int32 Captured=0,Empty=0,Denied=0;
    for(double Height:{40.,60.,90.,120.,140.,160.})for(double Depth:{20.,50.,60.})
        for(double Landing:{40.,100.,140.,200.})for(double Speed:{0.,150.,300.})for(uint8 Style:{uint8(0),uint8(1)}){
        FNativeAstGroundChooserInput G;G.LedgeType=Vault;G.WallHeight=Height;G.WallDepth=Depth;
        G.VaultHeight=Landing;G.CharacterMovementSpeed=Speed;G.NextClimbStyle=Style;
        TArray<FNativeAstAirCandidate> Candidates;
        const auto Status=ReadAstCandidatesInWorld(World,Table,Library,Style,&G,Candidates);
        if(Status==EAstAirCapture::NoChoice){++Empty;continue;}
        if(Status!=EAstAirCapture::Captured){++Denied;continue;}
        ++Captured;
        for(const auto& C:Candidates){
            if(const auto* Previous=Seen.Find(C.ParkourType))
                TestTrue(TEXT("same immutable original catalogue asset"),Previous->Montage==C.Montage);
            else Seen.Add(C.ParkourType,C);
            AddInfo(FString::Printf(TEXT("VAULT_ROW h=%.0f d=%.0f land=%.0f speed=%.0f style=%u type=%u in=%u out=%u"),Height,Depth,Landing,Speed,unsigned(Style),unsigned(C.ParkourType),unsigned(C.InState),unsigned(C.OutState)));
        }
    }
    TArray<uint8> Types;Seen.GetKeys(Types);Types.Sort();
    for(uint8 Type:Types){
        const auto* C=Seen.Find(Type);auto* M=C?C->Montage.Get():nullptr;
        if(!TestNotNull(TEXT("actual original montage"),M))continue;
        AddInfo(FString::Printf(TEXT("VAULT_ASSET type=%u path=%s len=%.6f rate=%.6f sections=%d tracks=%d"),unsigned(Type),*M->GetPathName(),M->GetPlayLength(),M->RateScale,M->CompositeSections.Num(),M->SlotAnimTracks.Num()));
        TArray<FMotionWarpingWindowData> Windows;UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(M,Windows);
        for(const auto& W:Windows){
            const auto* Modifier=W.AnimNotify?W.AnimNotify->RootMotionModifier.Get():nullptr;
            const auto* Skew=Cast<URootMotionModifier_SkewWarp>(Modifier);
            AddInfo(FString::Printf(TEXT("VAULT_WINDOW type=%u from=%.6f to=%.6f class=%s target=%s bone=%s feet=%d translation=%d rotation=%d ignore_z=%d subtract=%d"),unsigned(Type),W.StartTime,W.EndTime,*GetNameSafe(Modifier?Modifier->GetClass():nullptr),
                Skew?*Skew->WarpTargetName.ToString():TEXT("-"),Skew?*Skew->WarpPointAnimBoneName.ToString():TEXT("-"),
                Skew?int32(Skew->bWarpToFeetLocation):0,Skew?int32(Skew->bWarpTranslation):0,Skew?int32(Skew->bWarpRotation):0,Skew?int32(Skew->bIgnoreZAxis):0,Skew?int32(Skew->bSubtractRemainingRootMotion):0));
        }
    }
    AddInfo(FString::Printf(TEXT("VAULT_AUDIT captured=%d empty=%d denied=%d assets=%d"),Captured,Empty,Denied,Seen.Num()));
    TestTrue(TEXT("actual rows present"),Captured>0&&Seen.Num()>0);
    TestEqual(TEXT("valid input ABI no schema failure"),Denied,0);
    return true;
}
// CP117: actual original selector Hurdle11, immutable curve-derived
// targets and all three windows. Raw path is diagnostic, NOT clearance
// or physical admission. The same historical start must replay exactly.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault11RootAudit,"PWGv3.GP040.Vault11RootAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault11RootAudit::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;
    TArray<FNativeAstAirCandidate> Candidates;
    if(!TestTrue(TEXT("actual Ground chooser"),ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)==EAstAirCapture::Captured))return false;
    const auto* C=Candidates.FindByPredicate([](const auto& Row){return Row.ParkourType==11;});
    if(!TestTrue(TEXT("original hurdle Ground destination row"),C&&C->InState==1&&C->OutState==0))return false;
    auto* Asset=C->Montage.Get();if(!Asset)return false;
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    if(!MeshAsset)return false;
    auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
    auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    vault11::Profile P;
    if(!TestTrue(TEXT("exact actual three-window profile and distance curves"),vault11::capture(Asset,Mesh,P)))return false;
    const double Travel=vault11::landingTravel(P);
    AddInfo(FString::Printf(TEXT("VAULT11_CURVES back=%.9f floor=%.9f delta=%.9f length=%.6f"),P.backDistance,P.floorDistance,Travel,P.length));
    for(const auto& W:P.windows)AddInfo(FString::Printf(TEXT("VAULT11_PROFILE target=%s begin=%.9f end=%.9f offset=%s additional=%s rotation=%d multiplier=%.6f"),*W.target.ToString(),W.begin,W.end,*W.rootRelative.ToString(),*W.additional.Rotator().ToString(),int32(W.rotation),W.rotationMultiplier));
    int32 Cases=0,Passed=0;
    for(int Side:{-1,1}){
        vault11::Targets T;
        if(!TestTrue(TEXT("authored three targets"),vault11::targets(P,{0,0,90},{-Side*50.,0,90},0,Side,T)))continue;
        TestTrue(TEXT("curve-derived exact landing, not 55cm trace probe"),FMath::Abs(T.feet[2].GetLocation().X+Side*(50.+Travel))<1.e-6&&T.feet[2].GetLocation().Z==0.);
        vault11::Targets Bad;
        TestFalse(TEXT("wrong direction refused"),vault11::targets(P,{0,0,90},{Side*50.,0,90},0,Side,Bad));
        TestFalse(TEXT("Mantle width refused"),vault11::targets(P,{0,0,90},{-Side*80.,0,90},0,Side,Bad));
        const auto Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
        // Raw authored start from the front window and real extracted prefix.
        // Its Z, lateral offset and capsule collision are diagnostic here.
        const auto FrontActor=FTransform(P.windows[0].additional*T.feet[0].GetRotation(),
            T.feet[0].GetLocation()-(P.windows[0].additional*T.feet[0].GetRotation()).RotateVector(P.visual.GetLocation()));
        const auto FrontMesh=P.visual*FrontActor;
        const auto Prefix=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,0.f,P.windows[0].end);
        const auto AuthoredStart=P.visual.Inverse()*(Prefix.Inverse()*FrontMesh);
        AddInfo(FString::Printf(TEXT("VAULT11_SOURCE side=%d authored=%s actualFacing=%s targets=%s / %s / %s"),Side,*AuthoredStart.ToString(),*Facing.Rotator().ToString(),*T.feet[0].ToString(),*T.feet[1].ToString(),*T.feet[2].ToString()));
        for(double StartX:{50.,75.}){
            ++Cases;
            const FTransform Start(Facing,FVector(Side*StartX,0,86.));
            FTransform Current=Start,Replay=Start;float From=0.f;
            double Peak=0.,Lateral=0.;int32 Steps=0,FirstCollision=-1;
            // Pure scoped rectangle/capsule exact sweep; an observed
            // collision is a real negative witness, never bypassed.
            struct Geometry final:ClearanceGeometry{
                std::vector<CollisionEdge> E;Bounds2 Obstacle;
                Availability coverage(const Bounds2& B,const View&)const override{return B.min.x>=-1000&&B.max.x<=1000&&B.min.z>=-500&&B.max.z<=1000?Availability::Valid:Availability::Unavailable;}
                Interior interior(Vec2 v,const View&)const override{return v.z<0||(v.x>Obstacle.min.x&&v.x<Obstacle.max.x&&v.z>0&&v.z<90)?Interior::Solid:Interior::Air;}
                const std::vector<CollisionEdge>& edges()const override{return E;}
            } Geom;
            Geom.Obstacle={{Side>0?-50.:0.,0},{Side>0?0.:50.,90}};
            const auto lo=Geom.Obstacle.min.x,hi=Geom.Obstacle.max.x;
            Geom.E={{{-1000,0},{lo,0}},{{lo,0},{lo,90}},{{lo,90},{hi,90}},{{hi,90},{hi,0}},{{hi,0},{1000,0}}};
            const View V{{17,9,1,1},1,6,77,true};const CapsuleProfile Cap{6,30,86,.01};
            bool Good=true;
            while(From<float(P.length)&&Steps<160){
                const float To=FMath::Min(float(P.length),float(double(Steps+1)/60.));
                if(To<=From){Good=false;break;}
                const auto Old=Current.GetLocation();
                if(!vault11::step(P,T,From,To,Current)||!vault11::step(P,T,From,To,Replay)||
                   !Current.Equals(Replay,1.e-8)){Good=false;break;}
                const auto Next=Current.GetLocation(),Delta=Next-Old;
                Peak=FMath::Max(Peak,Delta.Size()/double(To-From));Lateral=FMath::Max(Lateral,FMath::Abs(Next.Y));
                const auto Clear=sweepCapsulePath(V,Cap,{{{Old.X,Old.Z},0},{{Next.X,Next.Z},0}},Geom,1);
                if(Clear.evidence.status!=Availability::Valid&&FirstCollision<0)FirstCollision=Steps;
                ++Steps;From=To;
            }
            TestTrue(TEXT("all raw native intervals evaluated and replayed"),Good&&From==float(P.length));
            if(Good&&From==float(P.length))++Passed;
            AddInfo(FString::Printf(TEXT("VAULT11_RAW side=%d start=%.1f steps=%d peak=%.6f lateral=%.6f first_collision=%d terminal=%s"),Side,StartX,Steps,Peak,Lateral,FirstCollision,*Current.ToString()));
        }
    }
    TestEqual(TEXT("both source ranges and sides"),Cases,4);
    TestEqual(TEXT("raw root replay cases"),Passed,4);
    return true;
}
// CP164: exact authored Vault6 profile and raw replay; no gameplay admission.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault6RootAudit,"PWGv3.GP040.Vault6RootAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault6RootAudit::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=20;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;
    TArray<FNativeAstAirCandidate> Candidates;
    if(!TestTrue(TEXT("actual Ground chooser"),ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)==EAstAirCapture::Captured))return false;
    const auto* C=Candidates.FindByPredicate([](const auto& Row){return Row.ParkourType==6;});
    if(!TestTrue(TEXT("original hurdle Ground destination row"),C&&C->InState==1&&C->OutState==0))return false;
    auto* Asset=C->Montage.Get();if(!Asset)return false;
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    if(!MeshAsset)return false;
    auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
    auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    vault11::Profile P;
    if(!TestTrue(TEXT("exact actual three-window profile and distance curves"),vault11::capture6(Asset,Mesh,P)))return false;
    vault11::Profile Wrong;
    TestFalse(TEXT("Vault11 production capture refuses Vault6"),vault11::capture(Asset,Mesh,Wrong));
    const double Travel=vault11::landingTravel(P);
    AddInfo(FString::Printf(TEXT("VAULT6_CURVES back=%.9f floor=%.9f delta=%.9f length=%.6f"),P.backDistance,P.floorDistance,Travel,P.length));
    for(const auto& W:P.windows)AddInfo(FString::Printf(TEXT("VAULT6_PROFILE target=%s begin=%.9f end=%.9f offset=%s additional=%s rotation=%d multiplier=%.6f"),*W.target.ToString(),W.begin,W.end,*W.rootRelative.ToString(),*W.additional.Rotator().ToString(),int32(W.rotation),W.rotationMultiplier));
    int32 Cases=0,Passed=0;
    for(int Side:{-1,1}){
        double TerminalTravel=0.;
        if(!TestTrue(TEXT("actual Vault6 terminal tail"),vault11::terminalTravel6(P,Side,TerminalTravel)))continue;
        AddInfo(FString::Printf(TEXT("VAULT6_TERMINAL side=%d travel=%.9f"),Side,TerminalTravel));
        vault11::Targets T;
        if(!TestTrue(TEXT("authored three targets"),vault11::targets(P,{0,0,90},{-Side*20.,0,90},0,Side,T)))continue;
        TestTrue(TEXT("curve-derived exact landing, not 55cm trace probe"),FMath::Abs(T.feet[2].GetLocation().X+Side*(20.+Travel))<1.e-6&&T.feet[2].GetLocation().Z==0.);
        vault11::Targets Bad;
        TestFalse(TEXT("wrong direction refused"),vault11::targets(P,{0,0,90},{Side*20.,0,90},0,Side,Bad));
        TestFalse(TEXT("Mantle width refused"),vault11::targets(P,{0,0,90},{-Side*80.,0,90},0,Side,Bad));
        const auto Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
        // Raw authored start from the front window and real extracted prefix.
        // Its Z, lateral offset and capsule collision are diagnostic here.
        const auto FrontActor=FTransform(P.windows[0].additional*T.feet[0].GetRotation(),
            T.feet[0].GetLocation()-(P.windows[0].additional*T.feet[0].GetRotation()).RotateVector(P.visual.GetLocation()));
        const auto FrontMesh=P.visual*FrontActor;
        const auto Prefix=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,0.f,P.windows[0].end);
        const auto AuthoredStart=P.visual.Inverse()*(Prefix.Inverse()*FrontMesh);
        AddInfo(FString::Printf(TEXT("VAULT6_SOURCE side=%d authored=%s actualFacing=%s targets=%s / %s / %s"),Side,*AuthoredStart.ToString(),*Facing.Rotator().ToString(),*T.feet[0].ToString(),*T.feet[1].ToString(),*T.feet[2].ToString()));
        for(double StartX:{50.,75.}){
            ++Cases;
            const FTransform Start(Facing,FVector(Side*StartX,0,86.));
            FTransform Current=Start,Replay=Start;float From=0.f;
            double Peak=0.,Lateral=0.;int32 Steps=0,FirstCollision=-1;
            // Pure scoped rectangle/capsule exact sweep; an observed
            // collision is a real negative witness, never bypassed.
            struct Geometry final:ClearanceGeometry{
                std::vector<CollisionEdge> E;Bounds2 Obstacle;
                Availability coverage(const Bounds2& B,const View&)const override{return B.min.x>=-1000&&B.max.x<=1000&&B.min.z>=-500&&B.max.z<=1000?Availability::Valid:Availability::Unavailable;}
                Interior interior(Vec2 v,const View&)const override{return v.z<0||(v.x>Obstacle.min.x&&v.x<Obstacle.max.x&&v.z>0&&v.z<90)?Interior::Solid:Interior::Air;}
                const std::vector<CollisionEdge>& edges()const override{return E;}
            } Geom;
            Geom.Obstacle={{Side>0?-20.:0.,0},{Side>0?0.:20.,90}};
            const auto lo=Geom.Obstacle.min.x,hi=Geom.Obstacle.max.x;
            Geom.E={{{-1000,0},{lo,0}},{{lo,0},{lo,90}},{{lo,90},{hi,90}},{{hi,90},{hi,0}},{{hi,0},{1000,0}}};
            const View V{{17,9,1,1},1,6,77,true};const CapsuleProfile Cap{6,30,86,.01};
            bool Good=true;
            while(From<float(P.length)&&Steps<160){
                const float To=FMath::Min(float(P.length),float(double(Steps+1)/60.));
                if(To<=From){Good=false;break;}
                const auto Old=Current.GetLocation();
                if(!vault11::step(P,T,From,To,Current)||!vault11::step(P,T,From,To,Replay)||
                   !Current.Equals(Replay,1.e-8)){Good=false;break;}
                const auto Next=Current.GetLocation(),Delta=Next-Old;
                Peak=FMath::Max(Peak,Delta.Size()/double(To-From));Lateral=FMath::Max(Lateral,FMath::Abs(Next.Y));
                const auto Clear=sweepCapsulePath(V,Cap,{{{Old.X,Old.Z},0},{{Next.X,Next.Z},0}},Geom,1);
                if(Clear.evidence.status!=Availability::Valid&&FirstCollision<0)FirstCollision=Steps;
                ++Steps;From=To;
            }
            TestTrue(TEXT("all raw native intervals evaluated and replayed"),Good&&From==float(P.length));
            if(Good&&From==float(P.length))++Passed;
            AddInfo(FString::Printf(TEXT("VAULT6_RAW side=%d start=%.1f steps=%d peak=%.6f lateral=%.6f first_collision=%d terminal=%s"),Side,StartX,Steps,Peak,Lateral,FirstCollision,*Current.ToString()));
        }
    }
    TestEqual(TEXT("both source ranges and sides"),Cases,4);
    TestEqual(TEXT("raw root replay cases"),Passed,4);
    return true;
}
// CP175: measured original running rows, raw deterministic evaluation only.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultRunRootAudit,"PWGv3.GP040.VaultRunRootAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultRunRootAudit::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    int32 Cases=0,Passed=0;
    for(uint8 Type:{uint8(14),uint8(15)})for(double Speed:{150.,300.}){
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=Speed;
    TArray<FNativeAstAirCandidate> Candidates;
    if(!TestTrue(TEXT("actual Ground chooser"),ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)==EAstAirCapture::Captured))return false;
    const auto* C=Candidates.FindByPredicate([Type](const auto& Row){return Row.ParkourType==Type;});
    if(!TestTrue(TEXT("original hurdle Ground destination row"),C&&C->InState==1&&C->OutState==0))return false;
    auto* Asset=C->Montage.Get();if(!Asset)return false;
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    if(!MeshAsset)return false;
    auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
    auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    vault11::Profile P;
    if(!TestTrue(TEXT("exact actual three-window profile and distance curves"),vault11::captureRunAudit(Asset,Mesh,P,Type)))return false;
    vault11::Profile Wrong;
    TestFalse(TEXT("stationary Rfoot capture refuses moving row"),vault11::capture(Asset,Mesh,Wrong));
    TestFalse(TEXT("stationary Lfoot capture refuses moving row"),vault11::capture6(Asset,Mesh,Wrong));
    TestFalse(TEXT("other running asset refused"),vault11::captureRunAudit(Asset,Mesh,Wrong,Type==14?15:14));
    AddInfo(FString::Printf(TEXT("VAULTRUN_ROW type=%u speed=%.0f path=%s"),unsigned(Type),Speed,*Asset->GetPathName()));
    const double Travel=vault11::landingTravel(P);
    AddInfo(FString::Printf(TEXT("VAULTRUN_CURVES back=%.9f floor=%.9f delta=%.9f length=%.6f"),P.backDistance,P.floorDistance,Travel,P.length));
    for(const auto& W:P.windows)AddInfo(FString::Printf(TEXT("VAULTRUN_PROFILE target=%s begin=%.9f end=%.9f offset=%s additional=%s rotation=%d multiplier=%.6f"),*W.target.ToString(),W.begin,W.end,*W.rootRelative.ToString(),*W.additional.Rotator().ToString(),int32(W.rotation),W.rotationMultiplier));
    for(int Side:{-1,1}){
        double TerminalTravel=0.;
        // The stationary admission guard is intentionally unchanged. A rejected
        // tail is evidence, not a reason to skip measuring the actual raw clip.
        const bool StandingTail=vault11::terminalTravelForWidth(P,Side,50.,TerminalTravel);
        TestFalse(TEXT("running tail is not admitted by stationary terminal gate"),StandingTail);
        vault11::Targets T;
        if(!TestTrue(TEXT("authored three targets"),vault11::targets(P,{0,0,90},{-Side*50.,0,90},0,Side,T)))continue;
        TestTrue(TEXT("curve-derived exact landing, not 55cm trace probe"),FMath::Abs(T.feet[2].GetLocation().X+Side*(50.+Travel))<1.e-6&&T.feet[2].GetLocation().Z==0.);
        vault11::Targets Bad;
        TestFalse(TEXT("wrong direction refused"),vault11::targets(P,{0,0,90},{Side*50.,0,90},0,Side,Bad));
        TestFalse(TEXT("Mantle width refused"),vault11::targets(P,{0,0,90},{-Side*80.,0,90},0,Side,Bad));
        const auto Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
        FTransform Tail(Facing,T.feet[2].GetLocation()-Facing.RotateVector(P.visual.GetLocation()));
        const FTransform TailStart=Tail;
        if(!TestTrue(TEXT("raw running tail extraction"),vault11::step(P,T,P.windows[2].end,float(P.length),Tail)))continue;
        const double RawTravel=-Side*Tail.GetLocation().X-50.;
        AddInfo(FString::Printf(TEXT("VAULTRUN_TERMINAL type=%u speed=%.0f side=%d stationary_gate=%d travel=%.9f lateral=%.9f yaw=%.9f delta=%s"),unsigned(Type),Speed,Side,int32(StandingTail),RawTravel,Tail.GetLocation().Y,Tail.Rotator().Yaw,*(Tail.GetLocation()-TailStart.GetLocation()).ToString()));
        // Raw authored start from the front window and real extracted prefix.
        // Its Z, lateral offset and capsule collision are diagnostic here.
        const auto FrontActor=FTransform(P.windows[0].additional*T.feet[0].GetRotation(),
            T.feet[0].GetLocation()-(P.windows[0].additional*T.feet[0].GetRotation()).RotateVector(P.visual.GetLocation()));
        const auto FrontMesh=P.visual*FrontActor;
        const auto Prefix=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,0.f,P.windows[0].end);
        const auto AuthoredStart=P.visual.Inverse()*(Prefix.Inverse()*FrontMesh);
        AddInfo(FString::Printf(TEXT("VAULTRUN_SOURCE side=%d authored=%s actualFacing=%s targets=%s / %s / %s"),Side,*AuthoredStart.ToString(),*Facing.Rotator().ToString(),*T.feet[0].ToString(),*T.feet[1].ToString(),*T.feet[2].ToString()));
        for(double StartX:{75.,120.,180.}){
            ++Cases;
            const FTransform Start(Facing,FVector(Side*StartX,0,86.));
            FTransform Current=Start,Replay=Start;float From=0.f;
            double Peak=0.,Lateral=0.,InitialX=0.,InitialZ=0.;int32 Steps=0,FirstCollision=-1;
            // Pure scoped rectangle/capsule exact sweep; an observed
            // collision is a real negative witness, never bypassed.
            struct Geometry final:ClearanceGeometry{
                std::vector<CollisionEdge> E;Bounds2 Obstacle;
                Availability coverage(const Bounds2& B,const View&)const override{return B.min.x>=-1000&&B.max.x<=1000&&B.min.z>=-500&&B.max.z<=1000?Availability::Valid:Availability::Unavailable;}
                Interior interior(Vec2 v,const View&)const override{return v.z<0||(v.x>Obstacle.min.x&&v.x<Obstacle.max.x&&v.z>0&&v.z<90)?Interior::Solid:Interior::Air;}
                const std::vector<CollisionEdge>& edges()const override{return E;}
            } Geom;
            Geom.Obstacle={{Side>0?-50.:0.,0},{Side>0?0.:50.,90}};
            const auto lo=Geom.Obstacle.min.x,hi=Geom.Obstacle.max.x;
            Geom.E={{{-1000,0},{lo,0}},{{lo,0},{lo,90}},{{lo,90},{hi,90}},{{hi,90},{hi,0}},{{hi,0},{1000,0}}};
            const View V{{17,9,1,1},1,6,77,true};const CapsuleProfile Cap{6,30,86,.01};
            bool Good=true;
            while(From<float(P.length)&&Steps<240){
                const float To=FMath::Min(float(P.length),float(double(Steps+1)/60.));
                if(To<=From){Good=false;break;}
                const auto Old=Current.GetLocation();
                if(!vault11::step(P,T,From,To,Current)||!vault11::step(P,T,From,To,Replay)||
                   !Current.Equals(Replay,1.e-8)){Good=false;break;}
                const auto Next=Current.GetLocation(),Delta=Next-Old;
                if(Steps==0){InitialX=-Side*Delta.X/double(To-From);InitialZ=Delta.Z/double(To-From);}
                Peak=FMath::Max(Peak,Delta.Size()/double(To-From));Lateral=FMath::Max(Lateral,FMath::Abs(Next.Y));
                const auto Clear=sweepCapsulePath(V,Cap,{{{Old.X,Old.Z},0},{{Next.X,Next.Z},0}},Geom,1);
                if(Clear.evidence.status!=Availability::Valid&&FirstCollision<0)FirstCollision=Steps;
                ++Steps;From=To;
            }
            TestTrue(TEXT("all raw native intervals evaluated and replayed"),Good&&From==float(P.length));
            if(Good&&From==float(P.length))++Passed;
            AddInfo(FString::Printf(TEXT("VAULTRUN_RAW type=%u chooser_speed=%.0f side=%d start=%.1f initial_vx=%.6f initial_vz=%.6f steps=%d peak=%.6f lateral=%.6f first_collision=%d terminal=%s"),unsigned(Type),Speed,Side,StartX,InitialX,InitialZ,Steps,Peak,Lateral,FirstCollision,*Current.ToString()));
        }
    }
    }
    TestEqual(TEXT("both authored variants, two chooser speeds, three distances and sides"),Cases,24);
    TestEqual(TEXT("raw root replay cases"),Passed,24);
    return true;
}
// CP633: actual old thin-hurdle contracts, including absent BackLedge
// windows and interaction-bone floor offsets. No live owner/selection.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040LegacyHurdleContracts,"PWGv3.GP040.C05.LegacyHurdleContracts",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040LegacyHurdleContracts::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    World->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    std::optional<double> ActualBack;unsigned Passed=0,Intervals=0;
    for(uint8 Type:{uint8(8),uint8(7),uint8(9),uint8(10)}){
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=20;G.VaultHeight=100;G.LedgeType=1;G.NextClimbStyle=1;
        G.CharacterMovementSpeed=Type<=8?150.:300.;
        TArray<FNativeAstAirCandidate> Candidates;
        if(!TestTrue(TEXT("actual thin-hurdle chooser row"),ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)==EAstAirCapture::Captured))return false;
        const auto* Row=Candidates.FindByPredicate([Type](const auto& C){return C.ParkourType==Type;});
        if(!TestTrue(TEXT("exact unique authored type"),Row&&Row->InState==1&&Row->OutState==0&&
            Candidates.FilterByPredicate([Type](const auto& C){return C.ParkourType==Type;}).Num()==1))return false;
        auto* Asset=Row->Montage.Get();if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        vault11::LegacyHurdleProfile Legacy,Again,Wrong;const TCHAR* Why=TEXT("unset");
        const bool Captured=vault11::captureLegacyHurdle(Asset,Mesh,Type,Legacy,&Why);
        AddInfo(FString::Printf(TEXT("LEGACY_HURDLE_CAPTURE type=%u result=%d reason=%s"),unsigned(Type),int32(Captured),Why));
        if(!TestTrue(TEXT("exact actual old-hurdle modifier contract"),Captured&&vault11::captureLegacyHurdle(Asset,Mesh,Type,Again)))return false;
        if(!TestTrue(TEXT("wrong asset refused"),!vault11::captureLegacyHurdle(Asset,Mesh,Type==8?7:8,Wrong)))return false;
        const auto& P=Legacy.warp;
        if(!TestTrue(TEXT("authored BackLedge curve exists only for type8"),bool(Legacy.backCurve)==(Type==8)&&Legacy.backCurve==Again.backCurve))return false;
        if(Type==8)ActualBack=Legacy.backCurve;
        if(!ActualBack)return false;
        AddInfo(FString::Printf(TEXT("LEGACY_HURDLE_PROFILE type=%u length=%.9f back_present=%d back=%.9f floor=%.9f windows=%d"),unsigned(Type),P.length,int32(bool(Legacy.backCurve)),Legacy.backCurve.value_or(0.),P.floorDistance,P.windows.Num()));
        for(const auto& W:P.windows)AddInfo(FString::Printf(TEXT("LEGACY_HURDLE_WINDOW type=%u target=%s begin=%.9f end=%.9f root=%s"),unsigned(Type),*W.target.ToString(),W.begin,W.end,*W.rootRelative.ToString()));
        for(int Side:{-1,1}){
            vault11::Targets Targets,Other,Missing;
            const FVector Front(0,0,90),Back(-Side*20.,0,90);
            const bool WithoutHistory=vault11::legacyHurdleTargets(Legacy,Front,Back,-10.,Side,{},Missing);
            if(!TestTrue(TEXT("absent history is not fabricated as zero"),WithoutHistory==(Type==8)))return false;
            if(!TestTrue(TEXT("explicit real preceding curve or current immutable curve"),vault11::legacyHurdleTargets(Legacy,Front,Back,-10.,Side,ActualBack,Targets)&&
                vault11::legacyHurdleTargets(Again,Front,Back,-10.,Side,ActualBack,Other)))return false;
            const int32 Last=P.windows.Num()-1;
            if(!TestTrue(TEXT("recaptured floor target exact"),Targets.feet[Last].Equals(Other.feet[Last],1.e-8)))return false;
            // Pure history sensitivity diagnostic. The alternate input is
            // deliberately a finite different test value, never live state.
            vault11::Targets Alternate;
            const auto Alternative= P.floorDistance-25.;
            if(!TestTrue(TEXT("finite alternate history"),vault11::legacyHurdleTargets(Legacy,Front,Back,-10.,Side,Alternative,Alternate)))return false;
            if(!TestTrue(TEXT("only actual BackLedge window ignores previous history"),Type==8?
                Targets.feet[Last].Equals(Alternate.feet[Last],1.e-8):
                FMath::Abs(FMath::Abs(P.floorDistance-*ActualBack)-25.)<1.e-7||!Targets.feet[Last].Equals(Alternate.feet[Last],1.e-8)))return false;
            const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
            FTransform Current(Facing,FVector(Side*120.,0,86.)),Replay=Current;
            float From=0.f;unsigned N=0;double Peak=0.,Lateral=0.;
            while(From<float(P.length)&&N<300){
                const float To=FMath::Min(float(P.length),float(double(N+1)/60.));if(To<=From)return false;
                const auto Old=Current.GetLocation();
                if(!TestTrue(TEXT("raw exact interval and independent recapture replay"),vault11::stepLegacyHurdle(Legacy,Targets,From,To,Current)&&
                    vault11::stepLegacyHurdle(Again,Other,From,To,Replay)&&Current.Equals(Replay,1.e-8)))return false;
                Peak=FMath::Max(Peak,(Current.GetLocation()-Old).Size()/double(To-From));
                Lateral=FMath::Max(Lateral,FMath::Abs(Current.GetLocation().Y));
                ++N;From=To;
            }
            if(!TestTrue(TEXT("complete authored raw clip"),From==float(P.length)&&N>0))return false;
            AddInfo(FString::Printf(TEXT("LEGACY_HURDLE_RAW type=%u side=%d intervals=%u peak=%.6f lateral=%.6f floor_target=%s terminal=%s"),unsigned(Type),Side,N,Peak,Lateral,*Targets.feet[Last].ToString(),*Current.ToString()));
            ++Passed;Intervals+=N;
        }
    }
    AddInfo(FString::Printf(TEXT("LEGACY_HURDLE_SUMMARY cases=%u intervals=%u"),Passed,Intervals));
    return TestEqual(TEXT("four actual old hurdle assets, both directions, no gameplay admission"),Passed,8u);
}
// CP643: actual original VaultToBraced asset contract and raw trajectory.
// This is not a supported hang owner, collision proof or gameplay admission.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultToBracedContract,"PWGv3.GP040.C05.VaultToBracedContract",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultToBracedContract::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!TestTrue(TEXT("original chooser and library"),Table&&Library&&GIClass))return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    World->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    unsigned Cases=0,Intervals=0;
    for(double Width:{20.,50.,60.}){
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=Width;G.VaultHeight=200;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=0.;
        TArray<FNativeAstAirCandidate> Candidates;
        if(!TestTrue(TEXT("original VaultToBraced chooser"),ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)==EAstAirCapture::Captured))return false;
        const auto* Row=Candidates.FindByPredicate([](const auto& X){return X.ParkourType==5;});
        if(!TestTrue(TEXT("unique distinct type5 climb transition"),Row&&Row->InState==4&&Row->OutState==3&&
            Candidates.FilterByPredicate([](const auto& X){return X.ParkourType==5;}).Num()==1))return false;
        auto* Asset=Row->Montage.Get();if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        vault11::VaultToBracedProfile Profile,Again;const TCHAR* Why=TEXT("unset");
        const bool Captured=vault11::captureVaultToBraced(Asset,Mesh,Profile,&Why);
        AddInfo(FString::Printf(TEXT("VAULT5_CAPTURE width=%.0f result=%d reason=%s"),Width,int32(Captured),Why));
        if(!TestTrue(TEXT("exact actual modifier contract"),Captured&&vault11::captureVaultToBraced(Asset,Mesh,Again)))return false;
        vault11::LegacyHurdleProfile Wrong;vault11::Profile WrongGround;
        if(!TestTrue(TEXT("grounded hurdle contracts refuse type5"),!vault11::captureLegacyHurdle(Asset,Mesh,7,Wrong)&&!vault11::capture(Asset,Mesh,WrongGround)))return false;
        const auto& P=Profile.active;
        AddInfo(FString::Printf(TEXT("VAULT5_PROFILE length=%.9f inactive_back=%.9f-%.9f style=%u"),P.length,Profile.inactiveBack.begin,Profile.inactiveBack.end,unsigned(Row->ClimbStyle)));
        for(const auto& W:P.windows)AddInfo(FString::Printf(TEXT("VAULT5_WINDOW target=%s begin=%.9f end=%.9f offset=%s"),*W.target.ToString(),W.begin,W.end,*W.rootRelative.ToString()));
        for(int Side:{-1,1}){
            vault11::Targets Targets,Other,Invalid;
            const FVector Front(0,0,90),Back(-Side*Width,0,90);
            if(!TestTrue(TEXT("exact original graph targets"),vault11::vaultToBracedTargets(Profile,Front,Back,Side,Targets)&&vault11::vaultToBracedTargets(Again,Front,Back,Side,Other)))return false;
            if(!TestTrue(TEXT("invalid geometry denied"),!vault11::vaultToBracedTargets(Profile,Front,Back,0,Invalid)&&!vault11::vaultToBracedTargets(Profile,Front,Back+FVector(0,0,1),Side,Invalid)))return false;
            const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
            FTransform Current(Facing,FVector(Side*50.,0,86.)),Replay=Current;
            float From=0.f;unsigned N=0;double Peak=0.,Lateral=0.;
            while(From<float(P.length)&&N<300){
                const float To=FMath::Min(float(P.length),float(double(N+1)/60.));if(To<=From)return false;
                const auto Old=Current.GetLocation();
                const bool A=vault11::stepVaultToBraced(Profile,Targets,From,To,Current);
                const bool B=vault11::stepVaultToBraced(Again,Other,From,To,Replay);
                const bool Equal=Current.Equals(Replay,1.e-8);
                if(!A||!B||!Equal){
                    for(const auto& W:P.windows)if(From>=W.begin&&From<W.end){
                        const auto Delta=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,From,FMath::Min(To,W.end));
                        const auto Total=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,From,W.end);
                        AddInfo(FString::Printf(TEXT("VAULT5_RAW_ROOT delta=%s total=%s"),*Delta.ToString(),*Total.ToString()));
                    }
                    AddInfo(FString::Printf(TEXT("VAULT5_RAW_DENY width=%.0f side=%d interval=%u from=%.9f to=%.9f a=%d b=%d equal=%d current=%s replay=%s"),Width,Side,N,From,To,int32(A),int32(B),int32(Equal),*Current.ToString(),*Replay.ToString()));
                }
                if(!TestTrue(TEXT("actual authored interval and independent capture replay"),A&&B&&Equal))return false;
                Peak=FMath::Max(Peak,(Current.GetLocation()-Old).Size()/double(To-From));Lateral=FMath::Max(Lateral,FMath::Abs(Current.GetLocation().Y));
                ++N;From=To;
            }
            if(!TestTrue(TEXT("complete authored raw clip"),From==float(P.length)&&N>0))return false;
            AddInfo(FString::Printf(TEXT("VAULT5_RAW width=%.0f side=%d intervals=%u peak=%.6f lateral=%.6f front=%s vault=%s terminal=%s"),Width,Side,N,Peak,Lateral,*Targets.feet[0].ToString(),*Targets.feet[1].ToString(),*Current.ToString()));
            ++Cases;Intervals+=N;
        }
    }
    AddInfo(FString::Printf(TEXT("VAULT5_SUMMARY cases=%u intervals=%u"),Cases,Intervals));
    return TestEqual(TEXT("three actual widths, both directions, no gameplay admission"),Cases,6u);
}
// CP645: canonical typed destination Front + source Support, shared native motor.
// Scoped physical test, not a production registration or MP proof.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultToBracedPhysicalProof,"PWGv3.GP040.C05.VaultToBracedPhysicalProof",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultToBracedPhysicalProof::RunTest(const FString&){
    struct Fixture final:Provider,ClearanceGeometry{
        std::array<Ref,2> Refs;std::array<Anchor,2> Anchors;
        CapsuleProfile Cap;Vec2 Center;Bounds2 Wall,Floor;std::vector<CollisionEdge> E;bool RemovedBack=false;
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-1000&&B.max.x<=1000&&B.min.z>=-500&&B.max.z<=500?Availability::Valid:Availability::Unavailable;}
        Interior interior(Vec2 v,const View&)const override{
            auto In=[&](const Bounds2& B){return v.x>B.min.x&&v.x<B.max.x&&v.z>B.min.z&&v.z<B.max.z;};
            return In(Wall)||In(Floor)?Interior::Solid:Interior::Air;}
        const std::vector<CollisionEdge>& edges()const override{return E;}
        Evidence resolve(const Ref& R,const View& V)const override{
            for(size_t I=0;I<Refs.size();++I)if(d32::sameRef(R,Refs[I]))return {I==1&&RemovedBack?Availability::Removed:Availability::Valid,V.tick,V.receipt,Anchors[I]};
            return {Availability::Invalid,V.tick,V.receipt,{}};}
        Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& V)const override{
            return sweepCapsulePath(V,Cap,{{Center,0},{Center,0}},*this,1).evidence;}
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    World->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    unsigned Passed=0;
    for(double Width:{20.,50.,60.}){
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=Width;G.VaultHeight=200;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=0.;
        TArray<FNativeAstAirCandidate> Candidates;
        if(ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)!=EAstAirCapture::Captured)return false;
        const auto* Row=Candidates.FindByPredicate([](const auto& X){return X.ParkourType==5;});
        if(!Row||Row->InState!=4||Row->OutState!=3)return false;
        auto* Asset=Row->Montage.Get();if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Visual=World->SpawnActor<ACharacter>();if(!Visual)return false;
        auto* Mesh=Visual->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        vault11::VaultToBracedProfile Profile;if(!vault11::captureVaultToBraced(Asset,Mesh,Profile))return false;
        const auto& P=Profile.active;
        for(int Side:{-1,1}){
            vault11::Targets Targets;const FVector Front(0,0,90),Back(-Side*Width,0,90);
            if(!vault11::vaultToBracedTargets(Profile,Front,Back,Side,Targets))return false;
            const auto Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
            FTransform Raw(Facing,FVector(Side*50.,0,86.));float From=0.f;
            for(unsigned N=1;From<float(P.length)&&N<=300;++N){
                const float To=FMath::Min(float(P.length),float(double(N)/60.));
                if(To<=From||!vault11::stepVaultToBraced(Profile,Targets,From,To,Raw))return false;From=To;
            }
            if(From!=float(P.length))return false;
            const auto End=Raw.GetLocation();const auto Forward=Raw.GetRotation().GetForwardVector();
            if(!TestTrue(TEXT("original rear facing and capsule clearance"),Side*Forward.X>.99&&-Side*(End.X-Back.X)>30&&End.Z<90))return false;
            const Vec2 Goal{End.X,End.Z};
            const d32::Key Floor{9,1},Wall{9,2},Pawn{9,3};d32::World Physics(9);
            if(!Physics.box(Floor,{float(Side*200),-25},{200,25},0)||
                !Physics.box(Wall,{float(-Side*Width/2),-65},{float(Width/2),155},0)||
                !Physics.capsule(Pawn,{float(Side*50),88},30,86,80)||!Physics.setPawn(Pawn)||!Physics.capture())return false;
            uint64 Base=0;for(;Base<30;)if(!Physics.step(++Base,{})||!Physics.capture())return false;
            const auto Initial=Physics.pose(Pawn);
            if(!TestTrue(TEXT("native grounded entry"),Physics.ground(Pawn).support==Floor))return false;
            const auto Typed=d32::vaultbraced::Capture5(*Row,Mesh,-Side,30.,86.,80.);
            const auto Again=d32::vaultbraced::Capture5(*Row,Mesh,-Side,30.,86.,80.);
            if(!TestTrue(TEXT("immutable type5 definition"),Typed&&Again&&Typed->action.revision==Again->action.revision))return false;
            const auto& Def=Typed->action;
            if(!TestTrue(TEXT("authored terminal offset, canonical destination side"),Def.id==10+uint64(-Side>0)&&
                std::abs(Def.gripOffsets[1].x-(Goal.x-Back.X))<=.0051&&std::abs(Def.gripOffsets[1].z-(Goal.z-Back.Z))<=.0051))return false;
            const d32::vaultbraced::Binding5 Binding{{Front.X,Front.Z},{Back.X,Back.Z}};
            auto* Air=LoadObject<UChooserTable>(nullptr,AirChooser);
            for(uint8 Style:{uint8(0),uint8(1)}){
                TArray<FNativeAstAirCandidate> AirRows;FNativeAstAirWarpProfile AirWarp;FNativeAstCatchDefinition Catch;
                if(!Air||ReadAstCandidatesInWorld(World,Air,Library,Style,nullptr,AirRows)!=EAstAirCapture::Captured||
                   AirRows.Num()!=1||!CaptureWarpProfile(AirRows[0].Montage.Get(),Mesh,nullptr,AirWarp)||
                   !BuildNativeAstCatchDefinition(AirRows[0],AirWarp,-Side,30.,86.,80.,Catch))return false;
                const auto Diff=Catch.Definition.gripOffsets[1]-Def.gripOffsets[1];
                AddInfo(FString::Printf(TEXT("VAULT5_CATCH_COMPARE type=%u side=%d width=%.0f offset=%.4f,%.4f difference=%.4f"),unsigned(Catch.Definition.asset),-Side,Width,
                    Catch.Definition.gripOffsets[1].x,Catch.Definition.gripOffsets[1].z,std::hypot(Diff.x,Diff.z)));
            }
            const Scope S{17,9,1,1};Fixture F;F.Cap={Def.profile,30,86,.01};F.Center={Initial.p.x,Initial.p.z};
            F.Refs={Ref{Source::Terrain,1,1,1,77},Ref{Source::Terrain,1,1,2,77}};
            F.Anchors={Anchor{0,90,0,1,0,0},Anchor{Back.X,90,0,1,0,0}};
            F.Wall={{FMath::Min(0.,Back.X),-220},{FMath::Max(0.,Back.X),90}};
            F.Floor={{FMath::Min(0.,Side*400.),-50},{FMath::Max(0.,Side*400.),0}};
            // Exterior union boundary, no internal seam between wall and floor.
            const double Far=Side*400.;
            F.E={{{Far,-50},{0,-50}},{{0,-50},{0,-220}},{{0,-220},{Back.X,-220}},
                 {{Back.X,-220},{Back.X,90}},{{Back.X,90},{0,90}},{{0,90},{0,0}},
                 {{0,0},{Far,0}},{{Far,0},{Far,-50}}};
            if(Side<0)for(auto& E:F.E)std::swap(E.a,E.b);
            Plan Ticket;Ticket.scope=S;Ticket.sequence=1;Ticket.startTick=101+Base;Ticket.expiresTick=Ticket.startTick+300;Ticket.profile=Def.profile;
            Ticket.targets[0]=F.Refs[1];Ticket.targets[3]=F.Refs[0];Ticket.required=d32::vaultbraced::Required;Ticket.grips=d32::vaultbraced::Grips;
            const View First{S,Ticket.startTick,Def.profile,77,true};
            FNativeAstAirSelection Sel;Sel.Montage=Asset;Sel.ParkourType=5;Sel.InState=Row->InState;Sel.OutState=Row->OutState;Sel.ClimbStyle=Row->ClimbStyle;Sel.Section=1;Sel.StartTime=0.;Sel.Rate=1.;
            ClipSample Clip;if(!MakeAcceptedAstAirClip(Sel,Def,Asset,Ticket,First,Clip))return false;
            auto Start=beginAction(Ticket,Def,Clip,First,F);
            auto Clear=[&](const View& V,Vec2 A,Vec2 B){return sweepCapsulePath(V,F.Cap,{{A,0},{B,0}},F,1).evidence.status==Availability::Valid;};
            auto Apply=[&](const ActionStep& Step,uint64 Frame){
                const auto Pose=Physics.pose(Pawn);const Vec2 Center{Pose.p.x,Pose.p.z};const View V{S,100+Frame,Def.profile,77,true};
                if(Step.status!=ActionStatus::Ready&&Step.status!=ActionStatus::Ended)return false;
                d32::AcceptedTraversalFrame Accepted{Step.next,{}};
                if(Step.status==ActionStatus::Ready){
                    if(Step.drive.status!=DriveStatus::Ready)return false;const auto& D=Step.drive.command;
                    if(!Clear(V,Center,Center+D.relativeVelocity*(1./60.)))return false;
                    const auto A=D.supportRole==Role::Front?F.Anchors[1]:F.Anchors[0];
                    const auto Local=d32::cm(b2Body_GetLocalPoint(Physics.nativeBody(Wall),d32::meters({float(A.x),float(A.z)})));
                    Accepted.drive=d32::NativeTraversalDrive{D,Wall,Local};
                }
                if(!d32::validAcceptedTraversal(Accepted,Pawn,V.tick))return false;
                d32::Command Cmd;Cmd.type=d32::Command::Traversal;Cmd.key=Pawn;Cmd.domainTick=V.tick;Cmd.action=Accepted.state;
                if(Accepted.drive){Cmd.traversal=*Accepted.drive;Cmd.traversal.command.tick=Frame;}
                if(!Physics.step(Frame,{Cmd})||!Physics.capture())return false;
                const auto After=Physics.pose(Pawn);
                return !Physics.traversalGripLost(Pawn)&&Physics.freshPair(Pawn,Floor)>=-.05f&&Physics.freshPair(Pawn,Wall)>=-.05f&&
                    std::hypot(After.v.x,After.v.z)<=600.01&&Clear(V,Center,{After.p.x,After.p.z});
            };
            auto Step=[&](uint64 Frame){
                const auto Old=Physics.traversalAction(Pawn);if(!Old)return ActionStep{};
                const auto Pose=Physics.pose(Pawn);F.Center={Pose.p.x,Pose.p.z};
                const View V{S,100+Frame,Def.profile,77,true};
                auto Inventory=[&](Vec2 A,Vec2 B,const View& W){return A.finite()&&B.finite()&&W.coherent&&W.receipt==77&&W.scope==S&&W.profile==Def.profile;};
                return d32::vaultbraced::Continue5(*Typed,Binding,*Old,Pose,V,F,F,F.Cap,Inventory);
            };
            struct Record{uint64 Hash;d32::Pose Pose;ActionState State;};std::vector<Record> History;
            auto Save=[&](){History.push_back({Physics.stateHash(),Physics.pose(Pawn),*Physics.traversalAction(Pawn)});};
            auto Replay=[&](uint64 Begin,uint64 Finish){
                if(Finish-Begin>=121||!Physics.restore(Begin))return false;
                for(uint64 I=Begin+1;I<=Finish;++I){
                    if(!Apply(I==Base+1?Start:Step(I),I))return false;
                    const auto& R=History[size_t(I-Base-1)];const auto A=Physics.pose(Pawn);
                    if(Physics.stateHash()!=R.Hash||A.p.x!=R.Pose.p.x||A.p.z!=R.Pose.p.z||A.v.x!=R.Pose.v.x||A.v.z!=R.Pose.v.z||
                        !d32::sameAction(*Physics.traversalAction(Pawn),R.State))return false;
                }return true;
            };
            bool Good=Apply(Start,Base+1);if(Good)Save();
            unsigned Held=0;uint64 Last=Base,Finish=Base+1;double Peak=0.;
            for(uint64 I=Base+2;Good&&I<=Base+299;++I){
                const auto Next=Step(I);Good=Apply(Next,I);
                const auto A=Physics.pose(Pawn);Peak=FMath::Max(Peak,double(std::hypot(A.v.x,A.v.z)));
                if(!Good){AddInfo(FString::Printf(TEXT("VAULT5_DENY width=%.0f side=%d tick=%llu status=%d pos=%.6f center=%.4f,%.4f vel=%.4f,%.4f"),Width,Side,I-Base,int32(Next.status),Next.next.clip.position,A.p.x,A.p.z,A.v.x,A.v.z));break;}
                Save();Finish=I;
                const auto State=Physics.traversalAction(Pawn);
                if(State&&State->ticket.active&&State->ticket.phase==Phase::Attached&&State->ticket.held==bit(Role::Front)&&
                    !Physics.ground(Pawn).support.id&&std::hypot(A.p.x-Goal.x,A.p.z-Goal.z)<5.)++Held;else Held=0;
                if((I-Base)%80==0){Good=Replay(Last,I);Last=I;}
                if(Held>=30)break;
            }
            if(Good&&Finish>Last)Good=Replay(Last,Finish);
            const auto A=Physics.pose(Pawn);const auto State=Physics.traversalAction(Pawn);
            Good=Good&&Held>=30&&State&&State->ticket.active&&State->clip.position==P.length;
            AddInfo(FString::Printf(TEXT("VAULT5_PHYSICAL width=%.0f side=%d frames=%llu held=%u peak=%.6f goal=%.6f,%.6f actual=%.6f,%.6f pass=%d"),Width,Side,Finish-Base,Held,Peak,Goal.x,Goal.z,A.p.x,A.p.z,int32(Good)));
            if(Good){
                F.RemovedBack=true;const auto Abort=Step(Finish+1);
                Good=Abort.status==ActionStatus::Ended&&Apply(Abort,Finish+1)&&!Physics.traversalAction(Pawn)->ticket.active;
                TestTrue(TEXT("removed rear anchor aborts existing grip"),Good);
            }
            TestTrue(TEXT("bounded native crossing and rear grip, no rear floor, exact replay"),Good);Passed+=unsigned(Good);
        }
    }
    return TestEqual(TEXT("six native VaultToBraced physical cases"),Passed,6u);
}
// CP177: real native ground drive during the existing 30-tick offer lead.
// Diagnostic only. No selection, dependency, production activation or body writes.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultRunLeadAudit,"PWGv3.GP040.VaultRunLeadAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultRunLeadAudit::RunTest(const FString&){
    unsigned Cases=0,Passed=0,SafeMoving=0,UnsafeMoving=0;
    for(int Side:{-1,1})for(float Speed:{150.f,300.f})for(float Reach:{75.f,120.f,180.f,230.f}){
        ++Cases;
        const d32::Key Floor{9,1},Wall{9,2},Pawn{9,3};
        d32::World Physics(9);
        if(!Physics.box(Floor,{0,-50},{500,50},0)||
           !Physics.box(Wall,{float(-Side*25),45},{25,45},0)||
           !Physics.capsule(Pawn,{float(Side*350),88},30,86,80)||
           !Physics.setPawn(Pawn)||!Physics.capture())return false;
        uint64 Tick=0;
        for(;Tick<30;)if(!Physics.step(++Tick,{})||!Physics.capture())return false;
        d32::Command Run;Run.type=d32::Command::Drive;Run.key=Pawn;Run.active=true;Run.value=-Side*Speed;
        d32::Command Stop=Run;Stop.active=false;Stop.value=0.;
        // Run from rest using ordinary native traction, never inject velocity.
        for(unsigned I=0;I<240&&Side*Physics.pose(Pawn).p.x>Reach;++I)
            if(!Physics.step(++Tick,{Run})||!Physics.capture())return false;
        const auto Start=Physics.pose(Pawn);
        const auto Contact=Physics.ground(Pawn);
        if(!TestTrue(TEXT("real grounded moving source"),Contact.support==Floor&&Contact.nz>=.9f&&
            std::abs(-Side*Start.v.x-Speed)<5.&&std::abs(Start.v.z)<1.&&
            Side*Start.p.x<=Reach&&Side*Start.p.x>=Reach-Speed/60.-.5f))continue;
        const uint64 Base=Tick;
        struct Row {uint64 Hash;d32::Pose Pose;bool Clear;};
        auto Trial=[&](const d32::Command& Cmd,std::vector<Row>& Rows,bool Replay){
            if(!Physics.restore(Base))return false;
            for(unsigned I=1;I<=30;++I){
                if(!Physics.step(Base+I,{Cmd})||!Physics.capture())return false;
                const auto P=Physics.pose(Pawn);
                const bool Clear=Side*P.p.x>31.&&Physics.ground(Pawn).support==Floor&&
                    Physics.freshPair(Pawn,Floor)>=-.05f&&Physics.freshPair(Pawn,Wall)>=-.05f;
                const auto H=Physics.stateHash();
                if(Replay){
                    const auto& R=Rows[I-1];
                    if(R.Hash!=H||R.Pose.p.x!=P.p.x||R.Pose.p.z!=P.p.z||R.Pose.v.x!=P.v.x||
                       R.Pose.v.z!=P.v.z||R.Clear!=Clear)return false;
                }else Rows.push_back({H,P,Clear});
            }
            return true;
        };
        std::vector<Row> Moving,Braked;
        const bool Ok=Trial(Run,Moving,false)&&Trial(Run,Moving,true)&&
            Trial(Stop,Braked,false)&&Trial(Stop,Braked,true);
        if(!TestTrue(TEXT("both actual lead policies replay exactly"),Ok))continue;
        const auto& M=Moving.back().Pose;const auto& B=Braked.back().Pose;
        const bool Safe=std::all_of(Moving.begin(),Moving.end(),[](const auto& R){return R.Clear;});
        const bool BrakeSafe=std::all_of(Braked.begin(),Braked.end(),[](const auto& R){return R.Clear;});
        SafeMoving+=unsigned(Safe);UnsafeMoving+=unsigned(!Safe);
        AddInfo(FString::Printf(TEXT("VAULTRUN_LEAD side=%d speed=%.0f requested_reach=%.0f actual_reach=%.6f actual_speed=%.6f moving_reach=%.6f moving_speed=%.6f moving_clear=%d brake_reach=%.6f brake_speed=%.6f brake_clear=%d"),Side,Speed,Reach,Side*Start.p.x,-Side*Start.v.x,Side*M.p.x,-Side*M.v.x,int32(Safe),Side*B.p.x,-Side*B.v.x,int32(BrakeSafe)));
        ++Passed;
    }
    TestEqual(TEXT("both sides, speeds and four reaches"),Cases,16u);
    TestEqual(TEXT("measured native lead replay cases"),Passed,16u);
    TestTrue(TEXT("safe and unsafe moving lead cases distinguished"),SafeMoving>0&&UnsafeMoving>0);
    return true;
}
// CP178: isolated grounded run-out with real authored tail deltas and native traction.
// Not a live traversal owner or a substitute for crossing/landing admission.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultRunTailAudit,"PWGv3.GP040.VaultRunTailAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultRunTailAudit::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    unsigned Cases=0,Passed=0;
    for(uint8 Type:{uint8(14),uint8(15)}){
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=300;
        TArray<FNativeAstAirCandidate> Candidates;
        if(ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)!=EAstAirCapture::Captured)return false;
        const auto* C=Candidates.FindByPredicate([Type](const auto& Row){return Row.ParkourType==Type;});
        if(!C||C->InState!=1||C->OutState!=0)return false;
        auto* Asset=C->Montage.Get();if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Visual=World->SpawnActor<ACharacter>();if(!Visual)return false;
        auto* Mesh=Visual->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        vault11::Profile P;if(!vault11::captureRunAudit(Asset,Mesh,P,Type))return false;
        for(int Side:{-1,1}){
            ++Cases;
            vault11::Targets Targets;
            if(!vault11::targets(P,{0,0,90},{-Side*50.,0,90},0.,Side,Targets))continue;
            const auto Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
            FTransform Tail(Facing,Targets.feet[2].GetLocation()-Facing.RotateVector(P.visual.GetLocation()));
            const auto StartTail=Tail.GetLocation();
            const double Begin=P.windows[2].end;
            std::vector<float> Speeds;
            double RawPeak=0.;
            // Quantize the remaining clip duration to whole native frames.
            // A short final root interval followed by a full native step
            // caused a traction-limited velocity discontinuity. Spread
            // the subframe remainder over all samples, never skip root motion.
            const unsigned TailFrames=unsigned(std::ceil((P.length-Begin)*60.));
            if(!TailFrames||TailFrames>120)return false;
            float From=float(Begin);
            for(unsigned I=1;From<float(P.length)&&I<=TailFrames;++I){
                const float To=I==TailFrames?float(P.length):float(Begin+(P.length-Begin)*double(I)/double(TailFrames));
                const auto Old=Tail.GetLocation();
                if(To<=From||!vault11::step(P,Targets,From,To,Tail))return false;
                const double Speed=(Tail.GetLocation().X-Old.X)*60.;
                if(!std::isfinite(Speed)||Side*Speed>0.||std::abs(Speed)>600.)break;
                Speeds.push_back(float(Speed));RawPeak=std::max(RawPeak,std::abs(Speed));From=To;
            }
            if(!TestTrue(TEXT("entire authored grounded tail inside existing 600 cm/s limit"),From==float(P.length)&&!Speeds.empty()&&Speeds.size()<121))continue;
            const double Travel=Tail.GetLocation().X-StartTail.X;
            AddInfo(FString::Printf(TEXT("VAULTRUN_TAIL_GRID type=%u side=%d ticks=%u duration=%.9f first=%.6f last=%.6f"),unsigned(Type),Side,TailFrames,P.length-Begin,Speeds.front(),Speeds.back()));
            const d32::Key Floor{9,1},Pawn{9,2};d32::World Physics(9);
            if(!Physics.box(Floor,{0,-50},{2000,50},0)||!Physics.capsule(Pawn,{float(Side*500),88},30,86,80)||
               !Physics.setPawn(Pawn)||!Physics.capture())return false;
            uint64 Tick=0;for(;Tick<30;)if(!Physics.step(++Tick,{})||!Physics.capture())return false;
            d32::Command Drive;Drive.type=d32::Command::Drive;Drive.key=Pawn;Drive.active=true;Drive.value=Speeds.front();
            for(unsigned I=0;I<90;++I)if(!Physics.step(++Tick,{Drive})||!Physics.capture())return false;
            const auto Initial=Physics.pose(Pawn);const uint64 Base=Tick;
            if(!TestTrue(TEXT("actual native moving floor contact at tail entry"),Physics.ground(Pawn).support==Floor&&std::abs(Initial.v.x-Speeds.front())<5.))continue;
            std::vector<uint64> Hashes;bool Good=true;double Peak=0.;
            auto Run=[&](bool Replay){
                double Expected=0.;
                for(size_t I=0;I<Speeds.size();++I){
                    const double Actual=double(Physics.pose(Pawn).p.x)-Initial.p.x;
                    // Correct native horizontal tracking error, not the authored
                    // distance, contact or replay tolerance. One traction writer.
                    const double Correction=std::clamp(8.*(Expected-Actual),-30.,30.);
                    Drive.value=float(-Side*std::clamp(-Side*(double(Speeds[I])+Correction),0.,600.));
                    Expected+=double(Speeds[I])/60.;
                    if(!Physics.step(Base+I+1,{Drive})||!Physics.capture())return false;
                    const auto Pose=Physics.pose(Pawn);
                    if(Physics.ground(Pawn).support!=Floor||Physics.freshPair(Pawn,Floor)<-.05f||
                       std::abs(Pose.p.z-86.02)>3.||std::abs(Pose.v.x)>600.01)return false;
                    Peak=std::max(Peak,double(std::abs(Pose.v.x)));
                    const auto Hash=Physics.stateHash();
                    if(Replay){if(Hashes[I]!=Hash)return false;}else Hashes.push_back(Hash);
                }
                return true;
            };
            Good=Run(false);const auto End=Physics.pose(Pawn);
            const double Error=std::abs((End.p.x-Initial.p.x)-Travel);
            Good=Good&&Physics.restore(Base)&&Run(true)&&Error<5.;
            AddInfo(FString::Printf(TEXT("VAULTRUN_TAIL type=%u side=%d ticks=%d authored=%.6f physical=%.6f error=%.6f raw_peak=%.6f actual_peak=%.6f entry=%.6f exit=%.6f pass=%d"),unsigned(Type),Side,int32(Speeds.size()),Travel,double(End.p.x-Initial.p.x),Error,RawPeak,Peak,Initial.v.x,End.v.x,int32(Good)));
            TestTrue(TEXT("native grounded run-out exact replay and authored distance within 5cm"),Good);Passed+=unsigned(Good);
        }
    }
    TestEqual(TEXT("both original run-out tails and both directions"),Cases,4u);
    TestEqual(TEXT("isolated native grounded tail acceptance"),Passed,4u);
    return true;
}
// CP183: experimental full moving-source physical action, not registered in gameplay.
// The accepted action transaction is the sole native writer, including the run-out.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultRunPhysicalAudit,"PWGv3.GP040.VaultRunPhysicalAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultRunPhysicalAudit::RunTest(const FString&){
    struct Fixture final:Provider,ClearanceGeometry{
        std::array<Ref,3> Refs;std::array<Anchor,3> Anchors;
        CapsuleProfile Cap;Vec2 Center;Bounds2 Obstacle;std::vector<CollisionEdge> E;
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-2000&&B.max.x<=2000&&B.min.z>=-200&&B.max.z<=500?Availability::Valid:Availability::Unavailable;}
        Interior interior(Vec2 v,const View&)const override{
            return v.z<0||(v.x>Obstacle.min.x&&v.x<Obstacle.max.x&&v.z>0&&v.z<90)?Interior::Solid:Interior::Air;}
        const std::vector<CollisionEdge>& edges()const override{return E;}
        Evidence resolve(const Ref& R,const View& V)const override{
            for(size_t I=0;I<Refs.size();++I)if(d32::sameRef(R,Refs[I]))return {Availability::Valid,V.tick,V.receipt,Anchors[I]};
            return {Availability::Invalid,V.tick,V.receipt,{}};
        }
        Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& V)const override{
            return sweepCapsulePath(V,Cap,{{Center,0},{Center,0}},*this,1).evidence;}
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    unsigned Cases=0,Passed=0;
    for(uint8 Type:{uint8(14),uint8(15)})for(float Speed:{150.f,300.f}){
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=Speed;
        TArray<FNativeAstAirCandidate> Candidates;
        if(ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)!=EAstAirCapture::Captured)return false;
        const auto* C=Candidates.FindByPredicate([Type](const auto& Row){return Row.ParkourType==Type;});
        if(!C||C->InState!=1||C->OutState!=0)return false;
        auto* Asset=C->Montage.Get();if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Visual=World->SpawnActor<ACharacter>();if(!Visual)return false;
        auto* Mesh=Visual->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        vault11::Profile P;if(!vault11::captureRunAudit(Asset,Mesh,P,Type))return false;
        for(int Side:{-1,1}){
            ++Cases;
            const Scope S{17,9,1,1};
            const d32::Key Floor{9,1},Wall{9,2},Pawn{9,3};
            d32::World Physics(9);
            if(!Physics.box(Floor,{0,-50},{2000,50},0)||!Physics.box(Wall,{float(-Side*25),45},{25,45},0)||
               !Physics.capsule(Pawn,{float(Side*350),88},30,86,80)||!Physics.setPawn(Pawn)||!Physics.capture())return false;
            uint64 Base=0;for(;Base<30;)if(!Physics.step(++Base,{})||!Physics.capture())return false;
            d32::Command Run;Run.type=d32::Command::Drive;Run.key=Pawn;Run.active=true;Run.value=-Side*Speed;
            for(unsigned I=0;I<240&&Side*Physics.pose(Pawn).p.x>230.;++I)
                if(!Physics.step(++Base,{Run})||!Physics.capture())return false;
            for(unsigned I=0;I<30;++I)if(!Physics.step(++Base,{Run})||!Physics.capture())return false;
            const auto Initial=Physics.pose(Pawn);
            if(!TestTrue(TEXT("native moving entry after exact 30-tick lead"),Physics.ground(Pawn).support==Floor&&
                Side*Initial.p.x>70.&&std::abs(-Side*Initial.v.x-Speed)<5.))continue;
            ActionDefinition Def;
            if(!(Type==14?vault11::buildDefinition<14>(*C,P,Side,30,86,80,Def):vault11::buildDefinition<15>(*C,P,Side,30,86,80,Def)))return false;
            vault11::Targets Targets;
            if(!vault11::targets(P,{0,0,90},{-Side*50.,0,90},0.,Side,Targets))return false;
            const Vec2 Landing{Targets.feet[2].GetLocation().X,86.02};
            const d32::vaultmotor::Binding11 Binding{{0,90},{-Side*50.,90},Landing,Side};
            const auto Grid=d32::vaultmotor::CaptureRunTail(P,Binding,0.);if(!Grid)return false;
            const double TailBegin=Grid->begin,EndX=Grid->endX,ExitV=Grid->exitV;
            Fixture F;F.Cap={Def.profile,30,86,.01};F.Center={Initial.p.x,Initial.p.z};
            F.Refs={Ref{Source::Terrain,1,1,1,77},Ref{Source::Terrain,1,1,2,77},Ref{Source::Terrain,2,1,1,77}};
            F.Anchors={Anchor{0,90,0,1,0,0},Anchor{-Side*50.,90,0,1,0,0},Anchor{Landing.x,0,0,1,0,0}};
            F.Obstacle={{Side>0?-50.:0.,0},{Side>0?0.:50.,90}};
            const auto Lo=F.Obstacle.min.x,Hi=F.Obstacle.max.x;
            F.E={{{2000,0},{Hi,0}},{{Hi,0},{Hi,90}},{{Hi,90},{Lo,90}},{{Lo,90},{Lo,0}},{{Lo,0},{-2000,0}}};
            Plan Ticket;Ticket.scope=S;Ticket.sequence=1;Ticket.startTick=101+Base;Ticket.expiresTick=Ticket.startTick+300;Ticket.profile=Def.profile;
            std::copy(F.Refs.begin(),F.Refs.end(),Ticket.targets.begin());Ticket.required.fill(bit(Role::Front)|bit(Role::Back)|bit(Role::Landing));
            const View First{S,Ticket.startTick,Def.profile,77,true};
            // Explicit fixture starts, not a claim about live PoseSearch.
            FNativeAstAirSelection Selection;Selection.Montage=Asset;Selection.ParkourType=Type;Selection.InState=C->InState;Selection.OutState=C->OutState;
            Selection.ClimbStyle=C->ClimbStyle;Selection.Section=1;Selection.StartTime=Speed==300.f?.45:0.;Selection.Rate=1.;
            ClipSample Clip;if(!MakeAcceptedAstAirClip(Selection,Def,Asset,Ticket,First,Clip))return false;
            auto Start=beginAction(Ticket,Def,Clip,First,F);
            Start.drive=prepareDrive(Start.decision,First,DriveMode::Supported,Role::Landing,{Initial.v.x,Initial.v.z},{},Def.limits[0]);
            auto Clear=[&](const View& V,Vec2 A,Vec2 B){return sweepCapsulePath(V,F.Cap,{{A,0},{B,0}},F,1).evidence.status==Availability::Valid;};
            auto Apply=[&](const ActionStep& Step,uint64 Frame){
                const auto Pose=Physics.pose(Pawn);const Vec2 Center{Pose.p.x,Pose.p.z};const View V{S,100+Frame,Def.profile,77,true};
                if(Step.status!=ActionStatus::Ready&&Step.status!=ActionStatus::Ended)return false;
                d32::AcceptedTraversalFrame Accepted{Step.next,{}};
                if(Step.status==ActionStatus::Ready){
                    if(Step.drive.status!=DriveStatus::Ready)return false;
                    const auto& D=Step.drive.command;
                    if(!Clear(V,Center,Center+D.relativeVelocity*(1./60.)))return false;
                    const auto Local=d32::cm(b2Body_GetLocalPoint(Physics.nativeBody(Floor),d32::meters({float(Landing.x),0})));
                    Accepted.drive=d32::NativeTraversalDrive{D,Floor,Local};
                }
                if(!d32::validAcceptedTraversal(Accepted,Pawn,V.tick))return false;
                d32::Command Cmd;Cmd.type=d32::Command::Traversal;Cmd.key=Pawn;Cmd.domainTick=V.tick;Cmd.action=Accepted.state;
                if(Accepted.drive){Cmd.traversal=*Accepted.drive;Cmd.traversal.command.tick=Frame;}
                if(!Physics.step(Frame,{Cmd})||!Physics.capture())return false;
                const auto After=Physics.pose(Pawn);
                return !Physics.traversalGripLost(Pawn)&&Physics.freshPair(Pawn,Floor)>=-.05f&&
                    Physics.freshPair(Pawn,Wall)>=-.05f&&Clear(V,Center,{After.p.x,After.p.z});
            };
            auto Step=[&](uint64 Frame){
                const auto Old=Physics.traversalAction(Pawn);if(!Old)return ActionStep{};
                const auto Pose=Physics.pose(Pawn);F.Center={Pose.p.x,Pose.p.z};
                const auto Ground=Physics.ground(Pawn);const View V{S,100+Frame,Def.profile,77,true};
                auto Inventory=[&](Vec2 A,Vec2 B,const View& W){return A.finite()&&B.finite()&&W.coherent&&W.receipt==77&&W.scope==S&&W.profile==Def.profile;};
                return d32::vaultmotor::ContinueRunAudit(*Old,P,Binding,*Grid,Speed,Pose,Ground,Floor,V,F,F,F.Cap,Inventory);
            };
            struct Record{uint64 Hash;d32::Pose Pose;ActionState State;};std::vector<Record> History;
            auto Save=[&](){History.push_back({Physics.stateHash(),Physics.pose(Pawn),*Physics.traversalAction(Pawn)});};
            auto Replay=[&](uint64 Begin,uint64 End){
                if(End-Begin>=121||!Physics.restore(Begin))return false;
                for(uint64 I=Begin+1;I<=End;++I){
                    if(!Apply(I==Base+1?Start:Step(I),I))return false;
                    const auto& R=History[size_t(I-Base-1)];const auto A=Physics.pose(Pawn);
                    if(Physics.stateHash()!=R.Hash||A.p.x!=R.Pose.p.x||A.p.z!=R.Pose.p.z||A.v.x!=R.Pose.v.x||A.v.z!=R.Pose.v.z||
                        !d32::sameAction(*Physics.traversalAction(Pawn),R.State))return false;
                }
                return true;
            };
            bool Good=Apply(Start,Base+1);if(Good)Save();
            unsigned Holds=0;uint64 Last=Base,Complete=0;double LandingError=999.,TailError=999.;
            for(uint64 I=Base+2;Good&&I<=Base+299;++I){
                const auto Old=Physics.traversalAction(Pawn);const auto Before=Physics.pose(Pawn);const auto Next=Step(I);
                Good=Apply(Next,I);
                if(!Good){AddInfo(FString::Printf(TEXT("VAULTRUN_PHYSICAL_DENY type=%u speed=%.0f side=%d tick=%llu clip=%.6f x=%.6f z=%.6f vx=%.6f vz=%.6f status=%d proposed=%.6f"),unsigned(Type),Speed,Side,(unsigned long long)(I-Base),Old?Old->clip.position:-1.,Before.p.x,Before.p.z,Before.v.x,Before.v.z,int32(Next.status),Next.next.clip.position));break;}
                if(Old&&Old->clip.position<P.length&&Next.next.clip.position==Old->clip.position)++Holds;
                if(Old&&Old->clip.position<TailBegin&&Next.next.clip.position>=TailBegin)LandingError=std::hypot(Physics.pose(Pawn).p.x-Landing.x,Physics.pose(Pawn).p.z-Landing.z);
                if(Old&&Old->clip.position<P.length&&Next.next.clip.position==P.length)TailError=std::abs(Physics.pose(Pawn).p.x-EndX);
                Save();
                if((I-Base)%80==0){Good=Replay(Last,I);Last=I;}
                if(Next.status==ActionStatus::Ended){Complete=I;break;}
            }
            if(Good&&Complete>Last)Good=Replay(Last,Complete);
            Good=Good&&Complete&&Holds<=12&&LandingError<5.&&TailError<5.&&
                Physics.ground(Pawn).support==Floor&&Physics.traversalAction(Pawn)&&!Physics.traversalAction(Pawn)->ticket.active;
            const auto End=Physics.pose(Pawn);
            AddInfo(FString::Printf(TEXT("VAULTRUN_PHYSICAL type=%u speed=%.0f side=%d entry=%.6f,%.6f clip_start=%.6f complete=%llu frames=%d holds=%u landing_error=%.6f tail_error=%.6f end=%.6f,%.6f exit=%.6f expected_exit=%.6f pass=%d"),unsigned(Type),Speed,Side,Initial.p.x,Initial.v.x,Selection.StartTime,(unsigned long long)(Complete?Complete-Base:0),int32(History.size()),Holds,LandingError,TailError,End.p.x,End.p.z,End.v.x,ExitV,int32(Good)));
            TestTrue(TEXT("moving source, full capsule crossing and run-out, bounded holds, exact replay"),Good);Passed+=unsigned(Good);
        }
    }
    TestEqual(TEXT("both running variants speeds and directions"),Cases,8u);
    TestEqual(TEXT("scoped full moving action physical acceptance"),Passed,8u);
    return true;
}
// CP119: geometry-only capped contact projection experiment, no native owner admission.
// Never alter the authored clip/targets or accept a penetrating interval.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault11ClearanceAudit,"PWGv3.GP040.Vault11ClearanceAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault11ClearanceAudit::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;
    TArray<FNativeAstAirCandidate> Candidates;
    if(!TestTrue(TEXT("actual Ground chooser"),ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)==EAstAirCapture::Captured))return false;
    const auto* C=Candidates.FindByPredicate([](const auto& Row){return Row.ParkourType==11;});
    if(!TestTrue(TEXT("original hurdle Ground destination row"),C&&C->InState==1&&C->OutState==0))return false;
    auto* Asset=C->Montage.Get();if(!Asset)return false;
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    if(!MeshAsset)return false;
    auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
    auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    vault11::Profile P;
    if(!TestTrue(TEXT("exact actual three-window profile and distance curves"),vault11::capture(Asset,Mesh,P)))return false;
    const double Travel=vault11::landingTravel(P);
    AddInfo(FString::Printf(TEXT("VAULT11_CURVES back=%.9f floor=%.9f delta=%.9f length=%.6f"),P.backDistance,P.floorDistance,Travel,P.length));
    for(const auto& W:P.windows)AddInfo(FString::Printf(TEXT("VAULT11_PROFILE target=%s begin=%.9f end=%.9f offset=%s additional=%s rotation=%d multiplier=%.6f"),*W.target.ToString(),W.begin,W.end,*W.rootRelative.ToString(),*W.additional.Rotator().ToString(),int32(W.rotation),W.rotationMultiplier));
    int32 Cases=0,Passed=0;
    for(int Side:{-1,1}){
        vault11::Targets T;
        if(!TestTrue(TEXT("authored three targets"),vault11::targets(P,{0,0,90},{-Side*50.,0,90},0,Side,T)))continue;
        TestTrue(TEXT("curve-derived exact landing, not 55cm trace probe"),FMath::Abs(T.feet[2].GetLocation().X+Side*(50.+Travel))<1.e-6&&T.feet[2].GetLocation().Z==0.);
        vault11::Targets Bad;
        TestFalse(TEXT("wrong direction refused"),vault11::targets(P,{0,0,90},{Side*50.,0,90},0,Side,Bad));
        TestFalse(TEXT("Mantle width refused"),vault11::targets(P,{0,0,90},{-Side*80.,0,90},0,Side,Bad));
        const auto Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
        // Raw authored start from the front window and real extracted prefix.
        // Its Z, lateral offset and capsule collision are diagnostic here.
        const auto FrontActor=FTransform(P.windows[0].additional*T.feet[0].GetRotation(),
            T.feet[0].GetLocation()-(P.windows[0].additional*T.feet[0].GetRotation()).RotateVector(P.visual.GetLocation()));
        const auto FrontMesh=P.visual*FrontActor;
        const auto Prefix=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,0.f,P.windows[0].end);
        const auto AuthoredStart=P.visual.Inverse()*(Prefix.Inverse()*FrontMesh);
        AddInfo(FString::Printf(TEXT("VAULT11_SOURCE side=%d authored=%s actualFacing=%s targets=%s / %s / %s"),Side,*AuthoredStart.ToString(),*Facing.Rotator().ToString(),*T.feet[0].ToString(),*T.feet[1].ToString(),*T.feet[2].ToString()));
        for(double StartX:{50.,75.}){
            ++Cases;
            const FTransform Start(Facing,FVector(Side*StartX,0,86.));
            FTransform Current=Start,Replay=Start;float From=0.f;
            double Peak=0.,Lateral=0.;int32 Steps=0,FirstCollision=-1,Projected=0,Capped=0;
            // Pure scoped rectangle/capsule exact sweep; an observed
            // collision is a real negative witness, never bypassed.
            struct Geometry final:ClearanceGeometry{
                std::vector<CollisionEdge> E;Bounds2 Obstacle;
                Availability coverage(const Bounds2& B,const View&)const override{return B.min.x>=-1000&&B.max.x<=1000&&B.min.z>=-500&&B.max.z<=1000?Availability::Valid:Availability::Unavailable;}
                Interior interior(Vec2 v,const View&)const override{return v.z<0||(v.x>Obstacle.min.x&&v.x<Obstacle.max.x&&v.z>0&&v.z<90)?Interior::Solid:Interior::Air;}
                const std::vector<CollisionEdge>& edges()const override{return E;}
            } Geom;
            Geom.Obstacle={{Side>0?-50.:0.,0},{Side>0?0.:50.,90}};
            const auto lo=Geom.Obstacle.min.x,hi=Geom.Obstacle.max.x;
            Geom.E={{{1000,0},{hi,0}},{{hi,0},{hi,90}},{{hi,90},{lo,90}},{{lo,90},{lo,0}},{{lo,0},{-1000,0}}};
            const View V{{17,9,1,1},1,6,77,true};const CapsuleProfile Cap{6,30,86,.01};
            bool Good=true;
            while(From<float(P.length)&&Steps<160){
                const float To=FMath::Min(float(P.length),float(double(Steps+1)/60.));
                if(To<=From){Good=false;break;}
                const auto Advance=[&](FTransform& Actor,bool Count){
                    const auto Old=Actor.GetLocation();FTransform Raw=Actor;
                    if(!vault11::step(P,T,From,To,Raw))return false;
                    const auto N=Raw.GetLocation();
                    if(FMath::Abs(N.Y)>1.e-5)return false;
                    Vec2 D{N.X-Old.X,N.Z-Old.Z};const Vec2 Center{Old.X,Old.Z};
                    const double Limit=600.*double(To-From),Length=std::hypot(D.x,D.z);
                    if(Length>Limit){D=D*(Limit/Length);if(Count)++Capped;}
                    const auto Clear=[&](Vec2 Delta){return sweepCapsulePath(V,Cap,{{Center,0},{Center+Delta,0}},Geom,1).evidence.status;};
                    auto Status=Clear(D);
                    if(Status==Availability::Removed){
                        const auto A=constrainGroundApproach(V,Cap,Geom,Center,D,{0,90},Side,true,false);
                        const auto B=constrainLowerDrop(V,Cap,Geom,Center,D,{-Side*50.,90},-Side);
                        const bool AG=A.status==Availability::Valid,BG=B.status==Availability::Valid;
                        if(AG&&BG&&(std::hypot(A.delta.x-B.delta.x,A.delta.z-B.delta.z)>1.e-6))return false;
                        if(!AG&&!BG)return false;
                        D=AG?A.delta:B.delta;if(Count)++Projected;
                        Status=Clear(D);
                    }
                    if(Status!=Availability::Valid)return false;
                    Raw.SetLocation(FVector(Center.x+D.x,0,Center.z+D.z));Actor=Raw;
                    if(Count){Peak=FMath::Max(Peak,std::hypot(D.x,D.z)/double(To-From));Lateral=FMath::Max(Lateral,FMath::Abs(N.Y));}
                    return true;
                };
                if(!Advance(Current,true)||!Advance(Replay,false)||!Current.Equals(Replay,1.e-8)){
                    FirstCollision=Steps;Good=false;break;
                }
                ++Steps;From=To;
            }
            const double EndError=std::hypot(Current.GetLocation().X+Side*129.976185,Current.GetLocation().Z-87.505642);
            // Historical CP119 negative control: projection alone clears every
            // interval but cannot reach the authored endpoint. A generic
            // failure is not sufficient to satisfy this regression.
            const double ExpectedError=StartX==50.?48.252502:66.775840;
            Good=Good&&From==float(P.length)&&Steps==106&&FirstCollision==-1&&
                Peak<=600.00001&&Lateral<=1.e-5&&std::abs(EndError-ExpectedError)<.02;
            TestTrue(TEXT("projection-only path clears but misses exact terminal by measured amount"),Good);
            Passed+=int32(Good);
            AddInfo(FString::Printf(TEXT("VAULT11_PROJECTED side=%d start=%.1f steps=%d peak=%.6f lateral=%.6f first_collision=%d projected=%d capped=%d end_error=%.6f terminal=%s"),Side,StartX,Steps,Peak,Lateral,FirstCollision,Projected,Capped,EndError,*Current.ToString()));
        }
    }
    TestEqual(TEXT("both source ranges and sides"),Cases,4);
    TestEqual(TEXT("clearance root replay cases"),Passed,4);
    return true;
}
#if PWGV3_WITH_BOX2D32 && WITH_EDITOR
// CP121: actual original Hurdle11, native action transaction and Box2D
// motor. Isolated static fixture; no live catalogue or NP ingress yet.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault11Physics,"PWGv3.GP040.Vault11Physics",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault11Physics::RunTest(const FString&){
    struct Fixture final:Provider,ClearanceGeometry{
        std::array<Ref,3> Refs;
        std::array<Anchor,3> Anchors;
        CapsuleProfile Cap;
        Vec2 Center;
        Bounds2 Obstacle;
        std::vector<CollisionEdge> E;
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-500&&B.max.x<=500&&B.min.z>=-200&&B.max.z<=500?Availability::Valid:Availability::Unavailable;}
        Interior interior(Vec2 v,const View&)const override{
            return v.z<0||(v.x>Obstacle.min.x&&v.x<Obstacle.max.x&&v.z>0&&v.z<90)?Interior::Solid:Interior::Air;}
        const std::vector<CollisionEdge>& edges()const override{return E;}
        Evidence resolve(const Ref& R,const View& V)const override{
            for(size_t i=0;i<Refs.size();++i)if(d32::sameRef(R,Refs[i]))return {Availability::Valid,V.tick,V.receipt,Anchors[i]};
            return {Availability::Invalid,V.tick,V.receipt,{}};
        }
        Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& V)const override{
            return sweepCapsulePath(V,Cap,{{Center,0},{Center,0}},*this,1).evidence;
        }
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;
    TArray<FNativeAstAirCandidate> Candidates;
    if(ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)!=EAstAirCapture::Captured)return false;
    const auto* C=Candidates.FindByPredicate([](const auto& Row){return Row.ParkourType==11;});
    if(!C||C->InState!=1||C->OutState!=0)return false;
    auto* Asset=C->Montage.Get();if(!Asset)return false;
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    if(!MeshAsset)return false;
    auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
    auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    vault11::Profile P;if(!vault11::capture(Asset,Mesh,P))return false;
    uint64 Revision=14695981039346656037ULL;
    auto HashAsset=[&](const UObject* A){
        if(!IsValid(A)||A->GetPackage()->GetSavedHash()==FIoHash::Zero)return false;
        const FString S=A->GetPathName()+LexToString(A->GetPackage()->GetSavedHash());
        FTCHARToUTF8 Utf8(*S);pwg::field::hashWord(Revision,uint64(Utf8.Length()));
        for(int32 I=0;I<Utf8.Length();++I){Revision^=uint8(Utf8.Get()[I]);Revision*=1099511628211ULL;}
        return true;
    };
    if(!HashAsset(Asset)||!HashAsset(Asset->GetSkeleton()))return false;
    for(const auto& Segment:Asset->SlotAnimTracks[0].AnimTrack.AnimSegments)if(!HashAsset(Segment.GetAnimReference()))return false;
    int32 Cases=0,Passed=0;
    for(int Side:{-1,1})for(double StartX:{50.,75.}){
        ++Cases;
        const Scope S{17,9,1,1};
        const d32::Key Floor{9,1},Wall{9,2},Key{9,3};
        d32::World Physics(9);
        if(!Physics.box(Floor,{0,-50},{500,50},0)||
           !Physics.box(Wall,{float(-Side*25),45},{25,45},0)||
           !Physics.capsule(Key,{float(Side*StartX),88},30,86,80)||
           !Physics.setPawn(Key)||!Physics.capture())return false;
        constexpr uint64 Warm=30;
        for(uint64 F=1;F<=Warm;++F)if(!Physics.step(F,{})||!Physics.capture())return false;
        const auto Initial=Physics.pose(Key);
        const auto Ground=Physics.ground(Key);
        if(!TestTrue(TEXT("actual initial floor"),Ground.support==Floor&&Ground.nz>=.9f&&std::hypot(Initial.v.x,Initial.v.z)<20.))continue;
        const auto Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
        vault11::Targets Targets;
        if(!vault11::targets(P,{0,0,90},{-Side*50.,0,90},0,Side,Targets))return false;
        // Exact authored tail X, actual upright capsule center on floor.
        FTransform TailStart(Facing,Targets.feet[2].GetLocation()-Facing.RotateVector(P.visual.GetLocation()));
        if(!vault11::step(P,Targets,P.windows[2].end,float(P.length),TailStart))return false;
        const Vec2 Landing{TailStart.GetLocation().X,86.02};
        Fixture F;
        F.Refs={Ref{Source::Terrain,1,1,1,77},Ref{Source::Terrain,1,1,2,77},Ref{Source::Terrain,2,1,1,77}};
        F.Anchors={Anchor{0,90,0,1,0,0},Anchor{-Side*50.,90,0,1,0,0},Anchor{Landing.x,0,0,1,0,0}};
        F.Obstacle={{Side>0?-50.:0.,0},{Side>0?0.:50.,90}};
        const auto Lo=F.Obstacle.min.x,Hi=F.Obstacle.max.x;
        F.E={{{500,0},{Hi,0}},{{Hi,0},{Hi,90}},{{Hi,90},{Lo,90}},{{Lo,90},{Lo,0}},{{Lo,0},{-500,0}}};
        ActionDefinition Def;
        Def.id=22+uint64(Side>0);Def.asset=11;Def.assetRevision=Revision;Def.revision=Revision;
        for(auto Word:{Def.id,uint64(30),uint64(86),uint64(80),uint64(121)})pwg::field::hashWord(Def.revision,Word);
        Def.profile=Def.revision;Def.length=P.length;Def.velocitySpace=RootVelocitySpace::World;
        Def.modes.fill(DriveMode::Supported);Def.supportRoles.fill(Role::Landing);
        Def.limits.fill({600.,80.*981.*3.,20.,12.});
        F.Cap={Def.profile,30,86,.01};
        F.Center={Initial.p.x,Initial.p.z};
        Plan Ticket;Ticket.scope=S;Ticket.sequence=1;Ticket.startTick=101+Warm;Ticket.expiresTick=401+Warm;Ticket.profile=Def.profile;
        std::copy(F.Refs.begin(),F.Refs.end(),Ticket.targets.begin());
        Ticket.required.fill(bit(Role::Front)|bit(Role::Back)|bit(Role::Landing));
        const View First{S,Ticket.startTick,Def.profile,77,true};
        ClipSample Clip;Clip.scope=S;Clip.action=1;Clip.asset=11;Clip.assetRevision=Revision;Clip.section=1;Clip.simTick=First.tick;Clip.length=P.length;
        const auto Start=beginAction(Ticket,Def,Clip,First,F);
        auto Apply=[&](const ActionStep& Step,uint64 Frame){
            const auto Pose=Physics.pose(Key);
            const Vec2 Center{Pose.p.x,Pose.p.z};const View V{S,100+Frame,Def.profile,77,true};
            if(Step.status!=ActionStatus::Ready&&Step.status!=ActionStatus::Ended)return false;
            d32::AcceptedTraversalFrame Accepted{Step.next,{}};
            if(Step.status==ActionStatus::Ready){
                if(Step.drive.status!=DriveStatus::Ready)return false;
                const auto& D=Step.drive.command;
                if(sweepCapsulePath(V,F.Cap,{{Center,0},{Center+D.relativeVelocity*(1./60.),0}},F,1).evidence.status!=Availability::Valid)return false;
                const auto Local=d32::cm(b2Body_GetLocalPoint(Physics.nativeBody(Floor),d32::meters({float(Landing.x),0})));
                Accepted.drive=d32::NativeTraversalDrive{D,Floor,Local};
            }
            if(!d32::validAcceptedTraversal(Accepted,Key,V.tick))return false;
            d32::Command Cmd;Cmd.type=d32::Command::Traversal;Cmd.key=Key;Cmd.domainTick=V.tick;Cmd.action=Accepted.state;
            if(Accepted.drive){Cmd.traversal=*Accepted.drive;Cmd.traversal.command.tick=Frame;}
            if(!Physics.step(Frame,{Cmd})||!Physics.capture())return false;
            const auto After=Physics.pose(Key);
            return !Physics.traversalGripLost(Key)&&Physics.freshPair(Key,Floor)>=-.05f&&Physics.freshPair(Key,Wall)>=-.05f&&
                sweepCapsulePath(V,F.Cap,{{Center,0},{{After.p.x,After.p.z},0}},F,1).evidence.status==Availability::Valid;
        };
        auto Step=[&](uint64 Frame){
            const auto Old=Physics.traversalAction(Key);if(!Old)return ActionStep{};
            const auto Pose=Physics.pose(Key);const Vec2 Center{Pose.p.x,Pose.p.z};F.Center=Center;
            const View V{S,100+Frame,Def.profile,77,true};
            auto Next=Old->clip;Next.simTick=V.tick;Next.position=std::min(Next.length,Next.position+1./60.);
            auto PhaseNow=Old->ticket.phase;
            if(PhaseNow==Phase::Approach&&Next.position>=P.windows[0].end)PhaseNow=Phase::Attached;
            else if(PhaseNow==Phase::Attached&&Next.position>=P.windows[1].end)PhaseNow=Phase::Transfer;
            else if(PhaseNow==Phase::Transfer&&Next.position>=Next.length)PhaseNow=Phase::Recovery;
            const auto Contact=Physics.ground(Key);
            const bool Finish=Old->ticket.phase==Phase::Recovery&&Old->clip.position>=Old->clip.length&&
                Contact.support==Floor&&Contact.nz>=.9f&&std::abs(Contact.point.z)<2.&&
                std::abs(Center.x-Landing.x)<5.&&std::abs(Center.z-Landing.z)<3.&&std::hypot(Pose.v.x,Pose.v.z)<20.;
            if(Finish)Next.phase=ClipPhase::Finished;
            return advanceAction(*Old,V,PhaseNow,Finish,Next,F,[&](const ClipSample& A,const ClipSample& B,const Decision& D,Vec2& Velocity){
                if(D.resolved!=Ticket.required[0])return false;
                Vec2 Delta;
                if(A.position<A.length){
                    FTransform Raw(Facing,FVector(Center.x,0,Center.z));
                    if(!vault11::step(P,Targets,float(A.position),float(B.position),Raw)||FMath::Abs(Raw.GetLocation().Y)>1.e-5||
                       !Raw.GetRotation().Equals(Facing,1.e-4))return false;
                    Delta={Raw.GetLocation().X-Center.x,Raw.GetLocation().Z-Center.z};
                    const double Len=std::hypot(Delta.x,Delta.z);if(Len>10.)Delta=Delta*(10./Len);
                }else{
                    const Vec2 Error=Landing-Center;const double Dist=std::hypot(Error.x,Error.z);
                    if(Dist>0.)Delta=Error*(std::min(Dist,std::min({600.,12.*Dist,std::sqrt(2.*981.*Dist)})/60.)/Dist);
                }
                auto Clear=[&](Vec2 Dv){return sweepCapsulePath(V,F.Cap,{{Center,0},{Center+Dv,0}},F,1).evidence.status;};
                auto Status=Clear(Delta);
                if(Status==Availability::Removed){
                    const auto Front=constrainGroundApproach(V,F.Cap,F,Center,Delta,{0,90},Side,true,false);
                    const auto Back=constrainLowerDrop(V,F.Cap,F,Center,Delta,{-Side*50.,90},-Side);
                    const bool Aok=Front.status==Availability::Valid,Bok=Back.status==Availability::Valid;
                    if(!Aok&&!Bok)return false;
                    if(Aok&&Bok&&std::hypot(Front.delta.x-Back.delta.x,Front.delta.z-Back.delta.z)>1.e-6)return false;
                    Delta=Aok?Front.delta:Back.delta;Status=Clear(Delta);
                }
                if(Status!=Availability::Valid)return false;
                Velocity=Delta*60.;return true;
            });
        };
        struct Record{uint64 Hash;d32::Pose Pose;ActionState State;};std::vector<Record> History;
        const auto Save=[&](){History.push_back({Physics.stateHash(),Physics.pose(Key),*Physics.traversalAction(Key)});};
        bool Good=Apply(Start,Warm+1);if(Good)Save();
        uint64 Complete=0;
        bool ExpectedRefusal=false;
        for(uint64 Frame=Warm+2;Good&&Frame<=Warm+250;++Frame){
            const auto Before=Physics.stateHash();
            const auto Next=Step(Frame);Good=Apply(Next,Frame);
            if(!Good){
                ExpectedRefusal=Frame==68&&Next.status==ActionStatus::AwaitAuthority&&
                    Next.drive.status==DriveStatus::Invalid&&Next.next.suspended&&
                    std::abs(Next.next.clip.position-.6)<1.e-6&&
                    std::abs(std::abs(F.Center.x)-30.)<.1&&F.Center.z>157.&&F.Center.z<159.&&
                    Physics.stateHash()==Before;
                AddInfo(FString::Printf(TEXT("VAULT11_PHYSICS_REFUSE side=%d start=%.0f frame=%llu status=%d drive=%d clip=%.6f pose=%.6f,%.6f expected=%d"),Side,StartX,(unsigned long long)Frame,int32(Next.status),int32(Next.drive.status),Next.next.clip.position,F.Center.x,F.Center.z,int32(ExpectedRefusal)));break;
            }
            Save();if(Next.status==ActionStatus::Ended){Complete=Frame;break;}
        }
        const auto End=Physics.pose(Key);
        const double Error=std::hypot(End.p.x-Landing.x,End.p.z-Landing.z);
        Good=ExpectedRefusal&&Complete==0&&History.size()==37&&Error>175.&&Error<176.;
        if(Good){
            Good=Physics.restore(Warm)&&Apply(Start,Warm+1);
            const auto Match=[&](size_t I){const auto A=Physics.pose(Key);const auto& R=History[I];
                return Physics.stateHash()==R.Hash&&A.p.x==R.Pose.p.x&&A.p.z==R.Pose.p.z&&A.v.x==R.Pose.v.x&&A.v.z==R.Pose.v.z&&d32::sameAction(*Physics.traversalAction(Key),R.State);};
            Good=Good&&Match(0);
            for(size_t I=1;Good&&I<History.size();++I)Good=Apply(Step(Warm+1+I),Warm+1+I)&&Match(I);
            if(Good){
                const auto Before=Physics.stateHash();
                const auto Refused=Step(68);
                Good=Refused.status==ActionStatus::AwaitAuthority&&Refused.next.suspended&&
                    Refused.drive.status==DriveStatus::Invalid&&Physics.stateHash()==Before;
            }
        }
        AddInfo(FString::Printf(TEXT("VAULT11_PHYSICS side=%d start=%.0f complete=%llu frames=%d end=%.6f,%.6f target=%.6f,%.6f error=%.6f pass=%d"),Side,StartX,(unsigned long long)Complete,int32(History.size()),End.p.x,End.p.z,Landing.x,Landing.z,Error,int32(Good)));
        TestTrue(TEXT("actual full montage, floor landing, completion and exact owner replay"),Good);Passed+=int32(Good);
    }
    TestEqual(TEXT("both directions and source ranges"),Cases,4);
    TestEqual(TEXT("native physical completion"),Passed,4);return true;
}
#endif
#if PWGV3_WITH_BOX2D32 && WITH_EDITOR
// CP123: actual original Hurdle11 with bounded physical phase gate before
// authored BackFloor descent. Clip hold is explicit, never a pose write.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault11PhysicalGate,"PWGv3.GP040.Vault11PhysicalGate",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault11PhysicalGate::RunTest(const FString&){
    struct Fixture final:Provider,ClearanceGeometry{
        std::array<Ref,3> Refs;
        std::array<Anchor,3> Anchors;
        CapsuleProfile Cap;
        Vec2 Center;
        Bounds2 Obstacle;
        std::vector<CollisionEdge> E;
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-500&&B.max.x<=500&&B.min.z>=-200&&B.max.z<=500?Availability::Valid:Availability::Unavailable;}
        Interior interior(Vec2 v,const View&)const override{
            return v.z<0||(v.x>Obstacle.min.x&&v.x<Obstacle.max.x&&v.z>0&&v.z<90)?Interior::Solid:Interior::Air;}
        const std::vector<CollisionEdge>& edges()const override{return E;}
        Evidence resolve(const Ref& R,const View& V)const override{
            for(size_t i=0;i<Refs.size();++i)if(d32::sameRef(R,Refs[i]))return {Availability::Valid,V.tick,V.receipt,Anchors[i]};
            return {Availability::Invalid,V.tick,V.receipt,{}};
        }
        Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& V)const override{
            return sweepCapsulePath(V,Cap,{{Center,0},{Center,0}},*this,1).evidence;
        }
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;
    TArray<FNativeAstAirCandidate> Candidates;
    if(ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)!=EAstAirCapture::Captured)return false;
    const auto* C=Candidates.FindByPredicate([](const auto& Row){return Row.ParkourType==11;});
    if(!C||C->InState!=1||C->OutState!=0)return false;
    auto* Asset=C->Montage.Get();if(!Asset)return false;
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    if(!MeshAsset)return false;
    auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
    auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    vault11::Profile P;if(!vault11::capture(Asset,Mesh,P))return false;
    vault11::Profile SecondProfile;if(!vault11::capture(Asset,Mesh,SecondProfile))return false;
    for(double H:{89.993134,90.006866}){
        auto Input=G;Input.WallHeight=H;TArray<FNativeAstAirCandidate> Local;
        const auto Status=ReadAstCandidatesInWorld(World,Table,Library,1,&Input,Local);
        TestTrue(TEXT("actual chooser row remains valid at native floor contact tolerance"),
            Status==EAstAirCapture::Captured&&Local.ContainsByPredicate([&](const auto& Row){return Row.ParkourType==11&&Row.Montage==C->Montage;}));
    }
    int32 Cases=0,Passed=0;
    for(double SelectedStart:{0.,d32::terrain::j3::Vault11ObservedStart})
    for(int Side:{-1,1})for(double StartX:{50.,75.}){
        ++Cases;
        const Scope S{17,9,1,1};
        const d32::Key Floor{9,1},Wall{9,2},Key{9,3};
        d32::World Physics(9);
        if(!Physics.box(Floor,{0,-50},{500,50},0)||
           !Physics.box(Wall,{float(-Side*25),45},{25,45},0)||
           !Physics.capsule(Key,{float(Side*StartX),88},30,86,80)||
           !Physics.setPawn(Key)||!Physics.capture())return false;
        constexpr uint64 Warm=30;
        for(uint64 F=1;F<=Warm;++F)if(!Physics.step(F,{})||!Physics.capture())return false;
        const auto Initial=Physics.pose(Key);
        const auto Ground=Physics.ground(Key);
        if(!TestTrue(TEXT("actual initial floor"),Ground.support==Floor&&Ground.nz>=.9f&&std::hypot(Initial.v.x,Initial.v.z)<20.))continue;
        double Travel=0.;
        if(!TestTrue(TEXT("actual terminal tail travel"),vault11::terminalTravel(P,Side,Travel)&&std::abs(Travel-79.976185)<1.e-5))continue;
        const Vec2 Landing{-Side*(50.+Travel),86.02};
        Fixture F;
        F.Refs={Ref{Source::Terrain,1,1,1,77},Ref{Source::Terrain,1,1,2,77},Ref{Source::Terrain,2,1,1,77}};
        F.Anchors={Anchor{0,90,0,1,0,0},Anchor{-Side*50.,90,0,1,0,0},Anchor{Landing.x,0,0,1,0,0}};
        F.Obstacle={{Side>0?-50.:0.,0},{Side>0?0.:50.,90}};
        const auto Lo=F.Obstacle.min.x,Hi=F.Obstacle.max.x;
        F.E={{{500,0},{Hi,0}},{{Hi,0},{Hi,90}},{{Hi,90},{Lo,90}},{{Lo,90},{Lo,0}},{{Lo,0},{-500,0}}};
        ActionDefinition Def,Second;
        if(!TestTrue(TEXT("actual trusted static Vault definition"),vault11::buildDefinition(*C,P,Side,30,86,80,Def)))continue;
        if(!TestTrue(TEXT("independent local recapture same revision"),vault11::buildDefinition(*C,SecondProfile,Side,30,86,80,Second)&&Def.revision==Second.revision&&Def.assetRevision==Second.assetRevision))continue;
        auto WrongCandidate=*C;WrongCandidate.ParkourType=10;
        TestFalse(TEXT("unverified asset type rejected"),vault11::buildDefinition(WrongCandidate,P,Side,30,86,80,Second));
        TestFalse(TEXT("unverified capsule rejected"),vault11::buildDefinition(*C,P,Side,31,86,80,Second));
        auto Shift=P;Shift.floorDistance+=1.;
        TestTrue(TEXT("changed authored profile cannot alias accepted definition"),vault11::buildDefinition(*C,Shift,Side,30,86,80,Second)&&Def.revision!=Second.revision);
        AddInfo(FString::Printf(TEXT("VAULT11_DEFINITION side=%d asset=%llu revision=%llu"),Side,(unsigned long long)Def.assetRevision,(unsigned long long)Def.revision));
        F.Cap={Def.profile,30,86,.01};
        F.Center={Initial.p.x,Initial.p.z};
        Plan Ticket;Ticket.scope=S;Ticket.sequence=1;Ticket.startTick=101+Warm;Ticket.expiresTick=401+Warm;Ticket.profile=Def.profile;
        std::copy(F.Refs.begin(),F.Refs.end(),Ticket.targets.begin());
        Ticket.required.fill(bit(Role::Front)|bit(Role::Back)|bit(Role::Landing));
        const View First{S,Ticket.startTick,Def.profile,77,true};
        FNativeAstAirSelection Selection;
        Selection.Montage=Asset;Selection.ParkourType=C->ParkourType;Selection.InState=C->InState;Selection.OutState=C->OutState;
        Selection.ClimbStyle=C->ClimbStyle;Selection.Section=1;Selection.StartTime=SelectedStart;Selection.Rate=1.;
        ClipSample Clip;if(!MakeAcceptedAstAirClip(Selection,Def,Asset,Ticket,First,Clip)||Clip.position!=SelectedStart)return false;
        const auto Start=beginAction(Ticket,Def,Clip,First,F);
        auto Apply=[&](const ActionStep& Step,uint64 Frame){
            const auto Pose=Physics.pose(Key);
            const Vec2 Center{Pose.p.x,Pose.p.z};const View V{S,100+Frame,Def.profile,77,true};
            if(Step.status!=ActionStatus::Ready&&Step.status!=ActionStatus::Ended)return false;
            d32::AcceptedTraversalFrame Accepted{Step.next,{}};
            if(Step.status==ActionStatus::Ready){
                if(Step.drive.status!=DriveStatus::Ready)return false;
                const auto& D=Step.drive.command;
                if(sweepCapsulePath(V,F.Cap,{{Center,0},{Center+D.relativeVelocity*(1./60.),0}},F,1).evidence.status!=Availability::Valid)return false;
                const auto Local=d32::cm(b2Body_GetLocalPoint(Physics.nativeBody(Floor),d32::meters({float(Landing.x),0})));
                Accepted.drive=d32::NativeTraversalDrive{D,Floor,Local};
            }
            if(!d32::validAcceptedTraversal(Accepted,Key,V.tick))return false;
            d32::Command Cmd;Cmd.type=d32::Command::Traversal;Cmd.key=Key;Cmd.domainTick=V.tick;Cmd.action=Accepted.state;
            if(Accepted.drive){Cmd.traversal=*Accepted.drive;Cmd.traversal.command.tick=Frame;}
            if(!Physics.step(Frame,{Cmd})||!Physics.capture())return false;
            const auto After=Physics.pose(Key);
            const auto GapFloor=Physics.freshPair(Key,Floor),GapWall=Physics.freshPair(Key,Wall);
            const auto ActualSweep=sweepCapsulePath(V,F.Cap,{{Center,0},{{After.p.x,After.p.z},0}},F,1).evidence.status;
            const bool Lost=Physics.traversalGripLost(Key);
            if(Lost||GapFloor<-.05f||GapWall<-.05f||ActualSweep!=Availability::Valid)
                AddInfo(FString::Printf(TEXT("VAULT11_ACTUAL_STEP_DENY frame=%llu before=%.6f,%.6f after=%.6f,%.6f vel=%.6f,%.6f floor=%.6f wall=%.6f sweep=%d lost=%d"),(unsigned long long)Frame,Center.x,Center.z,After.p.x,After.p.z,After.v.x,After.v.z,GapFloor,GapWall,int32(ActualSweep),int32(Lost)));
            return !Lost&&GapFloor>=-.05f&&GapWall>=-.05f&&ActualSweep==Availability::Valid;
        };
        // Scoped single-pawn fixture. Floor and wall are in F's exact
        // geometry; there are no other dynamic bodies in this world.
        auto ClearInventory=[&](Vec2 A,Vec2 B,const View& W){
            return A.finite()&&B.finite()&&W.coherent&&W.receipt==77&&
                W.scope==S&&W.profile==Def.profile;
        };
        // Frozen geometric witness uses actual initial native pose/contact,
        // with the same delta policy; it cannot advance the native owner.
        const d32::vaultmotor::Binding11 Binding{{0,90},{-Side*50.,90},Landing,Side};
        const auto BeforeWitness=Physics.stateHash();
        unsigned WitnessIntervals=0,WitnessHolds=0;
        const View WitnessView{S,Warm,Def.profile,77,true};
        const bool Witness=d32::vaultmotor::RootWitness11(P,Binding,Initial,Ground,Floor,SelectedStart,
            WitnessView,F,F.Cap,ClearInventory,WitnessIntervals,WitnessHolds);
        AddInfo(FString::Printf(TEXT("VAULT11_WITNESS side=%d start=%.0f intervals=%u holds=%u pass=%d"),Side,StartX,WitnessIntervals,WitnessHolds,int32(Witness)));
        TestTrue(TEXT("full frozen geometric witness on native start"),Witness);
        unsigned N=0,H=0;
        TestFalse(TEXT("uncertified selected start denied"),d32::vaultmotor::RootWitness11(P,Binding,Initial,Ground,Floor,.066667,WitnessView,F,F.Cap,ClearInventory,N,H));
        auto Wrong=Binding;Wrong.landing.x+=1.;
        TestFalse(TEXT("changed terminal denied"),d32::vaultmotor::RootWitness11(P,Wrong,Initial,Ground,Floor,0.,WitnessView,F,F.Cap,ClearInventory,N,H));
        const auto Blocked=[&](Vec2 A,Vec2 B,const View& W){
            return ClearInventory(A,B,W)&&!(Side*(B.x-Binding.back.x)<0.);
        };
        TestFalse(TEXT("future path inventory refusal"),d32::vaultmotor::RootWitness11(P,Binding,Initial,Ground,Floor,0.,WitnessView,F,F.Cap,Blocked,N,H));
        TestTrue(TEXT("witness and refusals do not mutate solver"),Physics.stateHash()==BeforeWitness);
        auto Step=[&](uint64 Frame){
            const auto Old=Physics.traversalAction(Key);if(!Old)return ActionStep{};
            const auto Pose=Physics.pose(Key);F.Center={Pose.p.x,Pose.p.z};
            const View V{S,100+Frame,Def.profile,77,true};
            return d32::vaultmotor::Continue11(*Old,P,{{0,90},{-Side*50.,90},Landing,Side},
                Pose,Physics.ground(Key),Floor,V,F,F,F.Cap,ClearInventory);
        };
        // Check the actual motor's fail-closed paths on an accepted state.
        // No denial can touch the solver or publish a usable drive.
        auto Negative=[&](){
            const auto Old=Physics.traversalAction(Key);
            if(!Old)return false;
            const auto Before=Physics.stateHash();const auto Pose=Physics.pose(Key);
            F.Center={Pose.p.x,Pose.p.z};
            const View V{S,Old->ticket.lastTick+1,Def.profile,77,true};
            const d32::vaultmotor::Binding11 B{{0,90},{-Side*50.,90},Landing,Side};
            auto Check=[&](const Provider& Pr,const ClearanceGeometry& Geom,
                           const d32::vaultmotor::Binding11& Bind,const View& W){
                const auto R=d32::vaultmotor::Continue11(*Old,P,Bind,Pose,Physics.ground(Key),Floor,W,Pr,Geom,F.Cap,ClearInventory);
                return R.status!=ActionStatus::Ready&&R.drive.status!=DriveStatus::Ready&&Physics.stateHash()==Before;
            };
            struct DeniedProvider final:Provider{
                const Fixture& F;int RoleIndex;Availability Status;bool Stale;
                DeniedProvider(const Fixture& In,int I,Availability A,bool T=false):F(In),RoleIndex(I),Status(A),Stale(T){}
                Evidence resolve(const Ref& R,const View& W)const override{
                    auto E=F.resolve(R,W);
                    if(d32::sameRef(R,F.Refs[RoleIndex])){E.status=Status;if(Stale)--E.receipt;}return E;
                }
                Clearance clearance(const Plan& P,Phase Ph,uint8_t M,const std::array<Anchor,RoleCount>& A,const View& W)const override{
                    return F.clearance(P,Ph,M,A,W);
                }
            };
            bool Good=true;
            for(int I=0;I<3;++I){
                for(auto A:{Availability::Unavailable,Availability::Removed,Availability::Stale}){
                    DeniedProvider D(F,I,A);Good=Check(D,F,B,V)&&Good;
                }
                DeniedProvider D(F,I,Availability::Valid,true);Good=Check(D,F,B,V)&&Good;
            }
            auto Wrong=B;Wrong.back.x+=1.;Good=Check(F,F,Wrong,V)&&Good;
            Wrong=B;Wrong.landing.x+=1.;Good=Check(F,F,Wrong,V)&&Good;
            auto BadView=V;BadView.coherent=false;Good=Check(F,F,B,BadView)&&Good;
            struct MissingGeometry final:ClearanceGeometry{
                const Fixture& F;explicit MissingGeometry(const Fixture& In):F(In){}
                Availability coverage(const Bounds2&,const View&)const override{return Availability::Unavailable;}
                Interior interior(Vec2,const View&)const override{return Interior::Unknown;}
                const std::vector<CollisionEdge>& edges()const override{return F.E;}
            } Missing(F);
            Good=Check(F,Missing,B,V)&&Good;
            for(int Mode:{0,1}){
                unsigned Calls=0;
                const auto Deny=[&](Vec2,Vec2,const View&){
                    ++Calls;return Mode==1&&Calls==1;
                };
                const auto R=d32::vaultmotor::Continue11(*Old,P,B,Pose,Physics.ground(Key),Floor,V,F,F,F.Cap,Deny);
                Good=R.status!=ActionStatus::Ready&&R.drive.status!=DriveStatus::Ready&&
                    Calls==unsigned(Mode+1)&&Physics.stateHash()==Before&&Good;
            }
            return Good;
        };
        struct Record{uint64 Hash;d32::Pose Pose;ActionState State;};std::vector<Record> History;
        const auto Save=[&](){History.push_back({Physics.stateHash(),Physics.pose(Key),*Physics.traversalAction(Key)});};
        auto Match=[&](size_t I){const auto A=Physics.pose(Key);const auto& R=History[I];
            return Physics.stateHash()==R.Hash&&A.p.x==R.Pose.p.x&&A.p.z==R.Pose.p.z&&A.v.x==R.Pose.v.x&&A.v.z==R.Pose.v.z&&d32::sameAction(*Physics.traversalAction(Key),R.State);};
        auto ReplayRange=[&](uint64 Base,uint64 End){
            if(End<=Base||End-Base>=121||!Physics.restore(Base))return false;
            for(uint64 Frame=Base+1;Frame<=End;++Frame){
                if(!Apply(Frame==Warm+1?Start:Step(Frame),Frame)||!Match(size_t(Frame-Warm-1))){
                    AddInfo(FString::Printf(TEXT("VAULT11_REPLAY_MISMATCH side=%d start=%.0f frame=%llu base=%llu"),Side,StartX,(unsigned long long)Frame,(unsigned long long)Base));
                    return false;
                }
            }
            return true;
        };
        bool Good=Apply(Start,Warm+1);if(Good)Save();
        if(Good)Good=TestTrue(TEXT("18 exact missing stale changed target geometry or inventory refusals without state mutation"),Negative());
        constexpr uint64 Split=Warm+75;
        uint64 Complete=0,HoldFrames=0,RetimedFrames=0,MovingHoldFrames=0;
        constexpr uint64 MaxHoldFrames=12;
        bool FirstReplay=false,SecondReplay=false;
        for(uint64 Frame=Warm+2;Good&&Frame<=Warm+250;++Frame){
            const auto Prior=Physics.traversalAction(Key);
            const auto Next=Step(Frame);Good=Apply(Next,Frame);
            if(Good&&Prior&&Prior->clip.position<P.length){
                const double Delta=Next.next.clip.position-Prior->clip.position;
                if(Delta==0.){
                    ++HoldFrames;
                    const auto After=Physics.pose(Key);
                    if(std::hypot(After.p.x-F.Center.x,After.p.z-F.Center.z)>.1)++MovingHoldFrames;
                }else if(Delta>0.&&Delta<1./60.-1.e-6&&Prior->clip.position>=P.windows[0].begin&&Prior->clip.position<P.windows[2].begin)++RetimedFrames;
                else if(Delta<0.||Delta>1./60.+1.e-6)Good=false;
            }
            if(!Good){AddInfo(FString::Printf(TEXT("VAULT11_GATE_REFUSE side=%d start=%.0f frame=%llu status=%d drive=%d clip=%.6f pose=%.6f,%.6f"),Side,StartX,(unsigned long long)Frame,int32(Next.status),int32(Next.drive.status),Next.next.clip.position,F.Center.x,F.Center.z));break;}
            Save();if(Frame==Split){FirstReplay=ReplayRange(Warm,Split);Good=Good&&FirstReplay;}
            if(Next.status==ActionStatus::Ended){Complete=Frame;break;}
        }
        const auto End=Physics.pose(Key);
        const double Error=std::hypot(End.p.x-Landing.x,End.p.z-Landing.z);
        Good=Good&&Complete&&HoldFrames<=MaxHoldFrames&&RetimedFrames>=40&&Error<5.&&Physics.ground(Key).support==Floor&&!Physics.traversalAction(Key)->ticket.active;
        if(Good&&Complete>Split)SecondReplay=ReplayRange(Split,Complete);
        Good=Good&&FirstReplay&&SecondReplay;
        AddInfo(FString::Printf(TEXT("VAULT11_REPLAY side=%d start=%.0f split=%llu first=%d second=%d history=%d"),Side,StartX,(unsigned long long)Split,int32(FirstReplay),int32(SecondReplay),int32(Physics.historyCount())));
        AddInfo(FString::Printf(TEXT("VAULT11_GATE side=%d start=%.0f complete=%llu hold=%llu frames=%d end=%.6f,%.6f target=%.6f,%.6f error=%.6f pass=%d"),Side,StartX,(unsigned long long)Complete,(unsigned long long)HoldFrames,int32(History.size()),End.p.x,End.p.z,Landing.x,Landing.z,Error,int32(Good)));
        AddInfo(FString::Printf(TEXT("VAULT11_RETIME initial=%.6f side=%d reach=%.0f retimed=%llu hold=%llu moving_hold=%llu limit=%llu pass=%d"),SelectedStart,Side,StartX,(unsigned long long)RetimedFrames,(unsigned long long)HoldFrames,(unsigned long long)MovingHoldFrames,(unsigned long long)MaxHoldFrames,int32(Good)));
        TestTrue(TEXT("actual full montage, floor landing, bounded hold and exact owner replay"),Good);Passed+=int32(Good);
    }
    TestEqual(TEXT("both selected starts, directions and source ranges"),Cases,8);
    TestEqual(TEXT("retimed native physical completion"),Passed,8);return true;
}
// CP167: physical Vault6 fixture, no live registration. Identical safety limits.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault6PhysicalGate,"PWGv3.GP040.Vault6PhysicalGate",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault6PhysicalGate::RunTest(const FString&){
    struct Fixture final:Provider,ClearanceGeometry{
        std::array<Ref,3> Refs;
        std::array<Anchor,3> Anchors;
        CapsuleProfile Cap;
        Vec2 Center;
        Bounds2 Obstacle;
        std::vector<CollisionEdge> E;
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-500&&B.max.x<=500&&B.min.z>=-200&&B.max.z<=500?Availability::Valid:Availability::Unavailable;}
        Interior interior(Vec2 v,const View&)const override{
            return v.z<0||(v.x>Obstacle.min.x&&v.x<Obstacle.max.x&&v.z>0&&v.z<90)?Interior::Solid:Interior::Air;}
        const std::vector<CollisionEdge>& edges()const override{return E;}
        Evidence resolve(const Ref& R,const View& V)const override{
            for(size_t i=0;i<Refs.size();++i)if(d32::sameRef(R,Refs[i]))return {Availability::Valid,V.tick,V.receipt,Anchors[i]};
            return {Availability::Invalid,V.tick,V.receipt,{}};
        }
        Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& V)const override{
            return sweepCapsulePath(V,Cap,{{Center,0},{Center,0}},*this,1).evidence;
        }
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=20;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;
    TArray<FNativeAstAirCandidate> Candidates;
    if(ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates)!=EAstAirCapture::Captured)return false;
    const auto* C=Candidates.FindByPredicate([](const auto& Row){return Row.ParkourType==6;});
    if(!C||C->InState!=1||C->OutState!=0)return false;
    auto* Asset=C->Montage.Get();if(!Asset)return false;
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    if(!MeshAsset)return false;
    auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
    auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    vault11::Profile P;if(!vault11::capture6(Asset,Mesh,P))return false;
    vault11::Profile SecondProfile;if(!vault11::capture6(Asset,Mesh,SecondProfile))return false;
    for(double H:{89.993134,90.006866}){
        auto Input=G;Input.WallHeight=H;TArray<FNativeAstAirCandidate> Local;
        const auto Status=ReadAstCandidatesInWorld(World,Table,Library,1,&Input,Local);
        TestTrue(TEXT("actual chooser row remains valid at native floor contact tolerance"),
            Status==EAstAirCapture::Captured&&Local.ContainsByPredicate([&](const auto& Row){return Row.ParkourType==6&&Row.Montage==C->Montage;}));
    }
    int32 Cases=0,Passed=0;
    // Two fixture starts, not a claim that the live Vault6 PoseSearch selected either.
    for(double SelectedStart:{0.,d32::terrain::j3::Vault11ObservedStart})
    for(int Side:{-1,1})for(double StartX:{50.,75.}){
        ++Cases;
        const Scope S{17,9,1,1};
        const d32::Key Floor{9,1},Wall{9,2},Key{9,3};
        d32::World Physics(9);
        if(!Physics.box(Floor,{0,-50},{500,50},0)||
           !Physics.box(Wall,{float(-Side*10),45},{10,45},0)||
           !Physics.capsule(Key,{float(Side*StartX),88},30,86,80)||
           !Physics.setPawn(Key)||!Physics.capture())return false;
        constexpr uint64 Warm=30;
        for(uint64 F=1;F<=Warm;++F)if(!Physics.step(F,{})||!Physics.capture())return false;
        const auto Initial=Physics.pose(Key);
        const auto Ground=Physics.ground(Key);
        if(!TestTrue(TEXT("actual initial floor"),Ground.support==Floor&&Ground.nz>=.9f&&std::hypot(Initial.v.x,Initial.v.z)<20.))continue;
        double Travel=0.;
        if(!TestTrue(TEXT("actual terminal tail travel"),vault11::terminalTravel6(P,Side,Travel)&&std::abs(Travel-75.902614594)<1.e-5))continue;
        const Vec2 Landing{-Side*(20.+Travel),86.02};
        Fixture F;
        F.Refs={Ref{Source::Terrain,1,1,1,77},Ref{Source::Terrain,1,1,2,77},Ref{Source::Terrain,2,1,1,77}};
        F.Anchors={Anchor{0,90,0,1,0,0},Anchor{-Side*20.,90,0,1,0,0},Anchor{Landing.x,0,0,1,0,0}};
        F.Obstacle={{Side>0?-20.:0.,0},{Side>0?0.:20.,90}};
        const auto Lo=F.Obstacle.min.x,Hi=F.Obstacle.max.x;
        F.E={{{500,0},{Hi,0}},{{Hi,0},{Hi,90}},{{Hi,90},{Lo,90}},{{Lo,90},{Lo,0}},{{Lo,0},{-500,0}}};
        ActionDefinition Def,Second;
        if(!TestTrue(TEXT("actual trusted static Vault definition"),vault11::buildDefinition<6>(*C,P,Side,30,86,80,Def)))continue;
        if(!TestTrue(TEXT("independent local recapture same revision"),vault11::buildDefinition<6>(*C,SecondProfile,Side,30,86,80,Second)&&Def.revision==Second.revision&&Def.assetRevision==Second.assetRevision))continue;
        TestFalse(TEXT("Vault11 production definition refuses Vault6"),vault11::buildDefinition(*C,P,Side,30,86,80,Second));
        auto WrongCandidate=*C;WrongCandidate.ParkourType=10;
        TestFalse(TEXT("unverified asset type rejected"),vault11::buildDefinition<6>(WrongCandidate,P,Side,30,86,80,Second));
        TestFalse(TEXT("unverified capsule rejected"),vault11::buildDefinition<6>(*C,P,Side,31,86,80,Second));
        auto Shift=P;Shift.floorDistance+=1.;
        TestTrue(TEXT("changed authored profile cannot alias accepted definition"),vault11::buildDefinition<6>(*C,Shift,Side,30,86,80,Second)&&Def.revision!=Second.revision);
        AddInfo(FString::Printf(TEXT("VAULT6_DEFINITION side=%d asset=%llu revision=%llu"),Side,(unsigned long long)Def.assetRevision,(unsigned long long)Def.revision));
        F.Cap={Def.profile,30,86,.01};
        F.Center={Initial.p.x,Initial.p.z};
        Plan Ticket;Ticket.scope=S;Ticket.sequence=1;Ticket.startTick=101+Warm;Ticket.expiresTick=401+Warm;Ticket.profile=Def.profile;
        std::copy(F.Refs.begin(),F.Refs.end(),Ticket.targets.begin());
        Ticket.required.fill(bit(Role::Front)|bit(Role::Back)|bit(Role::Landing));
        const View First{S,Ticket.startTick,Def.profile,77,true};
        FNativeAstAirSelection Selection;
        Selection.Montage=Asset;Selection.ParkourType=C->ParkourType;Selection.InState=C->InState;Selection.OutState=C->OutState;
        Selection.ClimbStyle=C->ClimbStyle;Selection.Section=1;Selection.StartTime=SelectedStart;Selection.Rate=1.;
        ClipSample Clip;if(!MakeAcceptedAstAirClip(Selection,Def,Asset,Ticket,First,Clip)||Clip.position!=SelectedStart)return false;
        const auto Start=beginAction(Ticket,Def,Clip,First,F);
        auto Apply=[&](const ActionStep& Step,uint64 Frame){
            const auto Pose=Physics.pose(Key);
            const Vec2 Center{Pose.p.x,Pose.p.z};const View V{S,100+Frame,Def.profile,77,true};
            if(Step.status!=ActionStatus::Ready&&Step.status!=ActionStatus::Ended)return false;
            d32::AcceptedTraversalFrame Accepted{Step.next,{}};
            if(Step.status==ActionStatus::Ready){
                if(Step.drive.status!=DriveStatus::Ready)return false;
                const auto& D=Step.drive.command;
                if(sweepCapsulePath(V,F.Cap,{{Center,0},{Center+D.relativeVelocity*(1./60.),0}},F,1).evidence.status!=Availability::Valid)return false;
                const auto Local=d32::cm(b2Body_GetLocalPoint(Physics.nativeBody(Floor),d32::meters({float(Landing.x),0})));
                Accepted.drive=d32::NativeTraversalDrive{D,Floor,Local};
            }
            if(!d32::validAcceptedTraversal(Accepted,Key,V.tick))return false;
            d32::Command Cmd;Cmd.type=d32::Command::Traversal;Cmd.key=Key;Cmd.domainTick=V.tick;Cmd.action=Accepted.state;
            if(Accepted.drive){Cmd.traversal=*Accepted.drive;Cmd.traversal.command.tick=Frame;}
            if(!Physics.step(Frame,{Cmd})||!Physics.capture())return false;
            const auto After=Physics.pose(Key);
            const auto GapFloor=Physics.freshPair(Key,Floor),GapWall=Physics.freshPair(Key,Wall);
            const auto ActualSweep=sweepCapsulePath(V,F.Cap,{{Center,0},{{After.p.x,After.p.z},0}},F,1).evidence.status;
            const bool Lost=Physics.traversalGripLost(Key);
            if(Lost||GapFloor<-.05f||GapWall<-.05f||ActualSweep!=Availability::Valid)
                AddInfo(FString::Printf(TEXT("VAULT6_ACTUAL_STEP_DENY frame=%llu before=%.6f,%.6f after=%.6f,%.6f vel=%.6f,%.6f floor=%.6f wall=%.6f sweep=%d lost=%d"),(unsigned long long)Frame,Center.x,Center.z,After.p.x,After.p.z,After.v.x,After.v.z,GapFloor,GapWall,int32(ActualSweep),int32(Lost)));
            return !Lost&&GapFloor>=-.05f&&GapWall>=-.05f&&ActualSweep==Availability::Valid;
        };
        // Scoped single-pawn fixture. Floor and wall are in F's exact
        // geometry; there are no other dynamic bodies in this world.
        auto ClearInventory=[&](Vec2 A,Vec2 B,const View& W){
            return A.finite()&&B.finite()&&W.coherent&&W.receipt==77&&
                W.scope==S&&W.profile==Def.profile;
        };
        // Frozen geometric witness uses actual initial native pose/contact,
        // with the same delta policy; it cannot advance the native owner.
        const d32::vaultmotor::Binding11 Binding{{0,90},{-Side*20.,90},Landing,Side};
        const auto BeforeWitness=Physics.stateHash();
        unsigned WitnessIntervals=0,WitnessHolds=0;
        const View WitnessView{S,Warm,Def.profile,77,true};
        const bool Witness=d32::vaultmotor::RootWitness11<6>(P,Binding,Initial,Ground,Floor,SelectedStart,
            WitnessView,F,F.Cap,ClearInventory,WitnessIntervals,WitnessHolds);
        AddInfo(FString::Printf(TEXT("VAULT6_WITNESS side=%d start=%.0f intervals=%u holds=%u pass=%d"),Side,StartX,WitnessIntervals,WitnessHolds,int32(Witness)));
        TestTrue(TEXT("full frozen geometric witness on native start"),Witness);
        unsigned N=0,H=0;
        TestFalse(TEXT("uncertified selected start denied"),d32::vaultmotor::RootWitness11<6>(P,Binding,Initial,Ground,Floor,.066667,WitnessView,F,F.Cap,ClearInventory,N,H));
        auto Wrong=Binding;Wrong.landing.x+=1.;
        TestFalse(TEXT("changed terminal denied"),d32::vaultmotor::RootWitness11<6>(P,Wrong,Initial,Ground,Floor,0.,WitnessView,F,F.Cap,ClearInventory,N,H));
        const auto Blocked=[&](Vec2 A,Vec2 B,const View& W){
            return ClearInventory(A,B,W)&&!(Side*(B.x-Binding.back.x)<0.);
        };
        TestFalse(TEXT("future path inventory refusal"),d32::vaultmotor::RootWitness11<6>(P,Binding,Initial,Ground,Floor,0.,WitnessView,F,F.Cap,Blocked,N,H));
        TestTrue(TEXT("witness and refusals do not mutate solver"),Physics.stateHash()==BeforeWitness);
        auto Step=[&](uint64 Frame){
            const auto Old=Physics.traversalAction(Key);if(!Old)return ActionStep{};
            const auto Pose=Physics.pose(Key);F.Center={Pose.p.x,Pose.p.z};
            const View V{S,100+Frame,Def.profile,77,true};
            return d32::vaultmotor::Continue11<6>(*Old,P,{{0,90},{-Side*20.,90},Landing,Side},
                Pose,Physics.ground(Key),Floor,V,F,F,F.Cap,ClearInventory);
        };
        // Check the actual motor's fail-closed paths on an accepted state.
        // No denial can touch the solver or publish a usable drive.
        auto Negative=[&](){
            const auto Old=Physics.traversalAction(Key);
            if(!Old)return false;
            const auto Before=Physics.stateHash();const auto Pose=Physics.pose(Key);
            F.Center={Pose.p.x,Pose.p.z};
            const View V{S,Old->ticket.lastTick+1,Def.profile,77,true};
            const d32::vaultmotor::Binding11 B{{0,90},{-Side*20.,90},Landing,Side};
            auto Check=[&](const Provider& Pr,const ClearanceGeometry& Geom,
                           const d32::vaultmotor::Binding11& Bind,const View& W){
                const auto R=d32::vaultmotor::Continue11<6>(*Old,P,Bind,Pose,Physics.ground(Key),Floor,W,Pr,Geom,F.Cap,ClearInventory);
                return R.status!=ActionStatus::Ready&&R.drive.status!=DriveStatus::Ready&&Physics.stateHash()==Before;
            };
            struct DeniedProvider final:Provider{
                const Fixture& F;int RoleIndex;Availability Status;bool Stale;
                DeniedProvider(const Fixture& In,int I,Availability A,bool T=false):F(In),RoleIndex(I),Status(A),Stale(T){}
                Evidence resolve(const Ref& R,const View& W)const override{
                    auto E=F.resolve(R,W);
                    if(d32::sameRef(R,F.Refs[RoleIndex])){E.status=Status;if(Stale)--E.receipt;}return E;
                }
                Clearance clearance(const Plan& P,Phase Ph,uint8_t M,const std::array<Anchor,RoleCount>& A,const View& W)const override{
                    return F.clearance(P,Ph,M,A,W);
                }
            };
            bool Good=true;
            for(int I=0;I<3;++I){
                for(auto A:{Availability::Unavailable,Availability::Removed,Availability::Stale}){
                    DeniedProvider D(F,I,A);Good=Check(D,F,B,V)&&Good;
                }
                DeniedProvider D(F,I,Availability::Valid,true);Good=Check(D,F,B,V)&&Good;
            }
            auto Wrong=B;Wrong.back.x+=1.;Good=Check(F,F,Wrong,V)&&Good;
            Wrong=B;Wrong.landing.x+=1.;Good=Check(F,F,Wrong,V)&&Good;
            auto BadView=V;BadView.coherent=false;Good=Check(F,F,B,BadView)&&Good;
            struct MissingGeometry final:ClearanceGeometry{
                const Fixture& F;explicit MissingGeometry(const Fixture& In):F(In){}
                Availability coverage(const Bounds2&,const View&)const override{return Availability::Unavailable;}
                Interior interior(Vec2,const View&)const override{return Interior::Unknown;}
                const std::vector<CollisionEdge>& edges()const override{return F.E;}
            } Missing(F);
            Good=Check(F,Missing,B,V)&&Good;
            for(int Mode:{0,1}){
                unsigned Calls=0;
                const auto Deny=[&](Vec2,Vec2,const View&){
                    ++Calls;return Mode==1&&Calls==1;
                };
                const auto R=d32::vaultmotor::Continue11<6>(*Old,P,B,Pose,Physics.ground(Key),Floor,V,F,F,F.Cap,Deny);
                Good=R.status!=ActionStatus::Ready&&R.drive.status!=DriveStatus::Ready&&
                    Calls==unsigned(Mode+1)&&Physics.stateHash()==Before&&Good;
            }
            return Good;
        };
        struct Record{uint64 Hash;d32::Pose Pose;ActionState State;};std::vector<Record> History;
        const auto Save=[&](){History.push_back({Physics.stateHash(),Physics.pose(Key),*Physics.traversalAction(Key)});};
        auto Match=[&](size_t I){const auto A=Physics.pose(Key);const auto& R=History[I];
            return Physics.stateHash()==R.Hash&&A.p.x==R.Pose.p.x&&A.p.z==R.Pose.p.z&&A.v.x==R.Pose.v.x&&A.v.z==R.Pose.v.z&&d32::sameAction(*Physics.traversalAction(Key),R.State);};
        auto ReplayRange=[&](uint64 Base,uint64 End){
            if(End<=Base||End-Base>=121||!Physics.restore(Base))return false;
            for(uint64 Frame=Base+1;Frame<=End;++Frame){
                if(!Apply(Frame==Warm+1?Start:Step(Frame),Frame)||!Match(size_t(Frame-Warm-1))){
                    AddInfo(FString::Printf(TEXT("VAULT6_REPLAY_MISMATCH side=%d start=%.0f frame=%llu base=%llu"),Side,StartX,(unsigned long long)Frame,(unsigned long long)Base));
                    return false;
                }
            }
            return true;
        };
        bool Good=Apply(Start,Warm+1);if(Good)Save();
        if(Good)Good=TestTrue(TEXT("18 exact missing stale changed target geometry or inventory refusals without state mutation"),Negative());
        constexpr uint64 Split=Warm+75;
        uint64 Complete=0,HoldFrames=0,RetimedFrames=0,MovingHoldFrames=0;
        constexpr uint64 MaxHoldFrames=12;
        bool FirstReplay=false,SecondReplay=false;
        for(uint64 Frame=Warm+2;Good&&Frame<=Warm+250;++Frame){
            const auto Prior=Physics.traversalAction(Key);
            const auto Next=Step(Frame);Good=Apply(Next,Frame);
            if(Good&&Prior&&Prior->clip.position<P.length){
                const double Delta=Next.next.clip.position-Prior->clip.position;
                if(Delta==0.){
                    ++HoldFrames;
                    const auto After=Physics.pose(Key);
                    if(std::hypot(After.p.x-F.Center.x,After.p.z-F.Center.z)>.1)++MovingHoldFrames;
                }else if(Delta>0.&&Delta<1./60.-1.e-6&&Prior->clip.position>=0.&&Prior->clip.position<P.windows[2].begin)++RetimedFrames;
                else if(Delta<0.||Delta>1./60.+1.e-6)Good=false;
            }
            if(!Good){AddInfo(FString::Printf(TEXT("VAULT6_GATE_REFUSE side=%d start=%.0f frame=%llu status=%d drive=%d clip=%.6f pose=%.6f,%.6f"),Side,StartX,(unsigned long long)Frame,int32(Next.status),int32(Next.drive.status),Next.next.clip.position,F.Center.x,F.Center.z));break;}
            Save();if(Frame==Split){FirstReplay=ReplayRange(Warm,Split);Good=Good&&FirstReplay;}
            if(Next.status==ActionStatus::Ended){Complete=Frame;break;}
        }
        const auto End=Physics.pose(Key);
        const double Error=std::hypot(End.p.x-Landing.x,End.p.z-Landing.z);
        Good=Good&&Complete&&HoldFrames<=MaxHoldFrames&&RetimedFrames>=40&&Error<5.&&Physics.ground(Key).support==Floor&&!Physics.traversalAction(Key)->ticket.active;
        if(Good&&Complete>Split)SecondReplay=ReplayRange(Split,Complete);
        Good=Good&&FirstReplay&&SecondReplay;
        AddInfo(FString::Printf(TEXT("VAULT6_REPLAY side=%d start=%.0f split=%llu first=%d second=%d history=%d"),Side,StartX,(unsigned long long)Split,int32(FirstReplay),int32(SecondReplay),int32(Physics.historyCount())));
        AddInfo(FString::Printf(TEXT("VAULT6_GATE side=%d start=%.0f complete=%llu hold=%llu frames=%d end=%.6f,%.6f target=%.6f,%.6f error=%.6f pass=%d"),Side,StartX,(unsigned long long)Complete,(unsigned long long)HoldFrames,int32(History.size()),End.p.x,End.p.z,Landing.x,Landing.z,Error,int32(Good)));
        AddInfo(FString::Printf(TEXT("VAULT6_RETIME initial=%.6f side=%d reach=%.0f retimed=%llu hold=%llu moving_hold=%llu limit=%llu pass=%d"),SelectedStart,Side,StartX,(unsigned long long)RetimedFrames,(unsigned long long)HoldFrames,(unsigned long long)MovingHoldFrames,(unsigned long long)MaxHoldFrames,int32(Good)));
        TestTrue(TEXT("actual full montage, floor landing, bounded hold and exact owner replay"),Good);Passed+=int32(Good);
    }
    TestEqual(TEXT("both selected starts, directions and source ranges"),Cases,8);
    TestEqual(TEXT("retimed native physical completion"),Passed,8);return true;
}
#endif
// Real authored Hop chooser and actual catalogue. Isolated transient
// world only; this does not assert target geometry, physical admission,
// animation playback or gameplay success.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040HopCatalogueTest,"PWGv3.GP040.HopCatalogue",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040HopCatalogueTest::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,HopChooser);
    auto* Wrong=LoadObject<UChooserTable>(nullptr,AirChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!TestNotNull(TEXT("original hop chooser"),Table)||!TestNotNull(TEXT("original air chooser"),Wrong)||
       !TestNotNull(TEXT("actual AST library"),Library)||!TestNotNull(TEXT("actual game instance"),GIClass))return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("isolated world"),World))return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    TArray<UAnimMontage*> Catalogue;
    if(!TestTrue(TEXT("real authored montage catalogue"),OriginalCatalogue(Library,World,Catalogue)))return false;
    TArray<FNativeAstAirCandidate> Candidates;
    auto Read=[&](UChooserTable* T,const FNativeAstHopChooserInput& H){
        return ReadAstCandidatesInWorld(World,T,Library,H.NextClimbStyle,nullptr,Candidates,&H);
    };
    FNativeAstHopChooserInput H;
    TestTrue(TEXT("wrong chooser refused"),Read(Wrong,H)==EAstAirCapture::Invalid&&Candidates.IsEmpty());
    auto Bad=H;Bad.HopDegrees=181.;
    TestTrue(TEXT("out of range angle refused"),Read(Table,Bad)==EAstAirCapture::Invalid&&Candidates.IsEmpty());
    Bad=H;Bad.CurrentClimbStyle=255;
    TestTrue(TEXT("invalid old style refused"),Read(Table,Bad)==EAstAirCapture::SchemaChanged&&Candidates.IsEmpty());
    Bad=H;Bad.NextClimbStyle=255;
    TestTrue(TEXT("invalid next style refused"),Read(Table,Bad)==EAstAirCapture::SchemaChanged&&Candidates.IsEmpty());
    int32 Captured=0,Empty=0,Rejected=0;
    TSet<uint8> Seen;
    for(uint8 Current:{uint8(0),uint8(1)})for(uint8 Next:{uint8(0),uint8(1)})
        for(double Angle:{-180.,-135.,-90.,-45.,0.,45.,90.,135.,180.}){
        H={Angle,Current,Next};
        const auto Status=Read(Table,H);
        if(Status==EAstAirCapture::NoChoice){++Empty;continue;}
        if(Status!=EAstAirCapture::Captured){++Rejected;continue;}
        ++Captured;
        if(!TestTrue(TEXT("bounded nonempty actual rows"),Candidates.Num()>0&&Candidates.Num()<=MaxRows))continue;
        FString Types;
        for(const auto& C:Candidates){
            auto* M=C.Montage.Get();
            const bool Exact=C.ParkourType&&Catalogue.IsValidIndex(C.ParkourType-1)&&
                IsValid(M)&&M==Catalogue[C.ParkourType-1]&&C.ClimbStyle==Next;
            if(!TestTrue(TEXT("actual catalogue identity"),Exact))continue;
            TestTrue(TEXT("same first row states"),C.InState==Candidates[0].InState&&C.OutState==Candidates[0].OutState);
            Types+=FString::Printf(TEXT("%u,"),unsigned(C.ParkourType));
            if(Seen.Contains(C.ParkourType))continue;
            Seen.Add(C.ParkourType);
            TArray<FMotionWarpingWindowData> Windows;
            UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(M,Windows);
            AddInfo(FString::Printf(TEXT("HOP_ASSET type=%u asset=%s len=%.6f rate=%.6f in=%u out=%u windows=%d sections=%d"),
                unsigned(C.ParkourType),*M->GetPathName(),M->GetPlayLength(),M->RateScale,
                unsigned(C.InState),unsigned(C.OutState),Windows.Num(),M->GetNumSections()));
            for(const auto& W:Windows){
                const auto* Mod=W.AnimNotify?Cast<URootMotionModifier_SkewWarp>(W.AnimNotify->RootMotionModifier):nullptr;
                AddInfo(FString::Printf(TEXT("HOP_WINDOW type=%u from=%.6f to=%.6f target=%s bone=%s feet=%d provider=%d translation=%d rotation=%d ignore_z=%d subtract=%d"),
                    unsigned(C.ParkourType),W.StartTime,W.EndTime,Mod?*Mod->WarpTargetName.ToString():TEXT("unsupported"),
                    Mod?*Mod->WarpPointAnimBoneName.ToString():TEXT("none"),int32(Mod&&Mod->bWarpToFeetLocation),
                    Mod?int32(Mod->WarpPointAnimProvider):-1,int32(Mod&&Mod->bWarpTranslation),
                    int32(Mod&&Mod->bWarpRotation),int32(Mod&&Mod->bIgnoreZAxis),int32(Mod&&Mod->bSubtractRemainingRootMotion)));
            }
        }
        AddInfo(FString::Printf(TEXT("HOP_CHOOSER angle=%.0f old=%u next=%u rows=%d types=%s in=%u out=%u"),
            Angle,unsigned(Current),unsigned(Next),Candidates.Num(),*Types,unsigned(Candidates[0].InState),unsigned(Candidates[0].OutState)));
    }
    AddInfo(FString::Printf(TEXT("HOP_CHOOSER summary captured=%d empty=%d rejected=%d types=%d"),Captured,Empty,Rejected,Seen.Num()));
    TestTrue(TEXT("original Hop table yielded real authored montages"),Captured>0);
    TestEqual(TEXT("no ABI/schema refusals for finite fixture inputs"),Rejected,0);
    return true;
}
// W40-6 lower ledge Drop inventory. Distinct from ordinary release and
// AirCatch. Only the original table's actual candidate rows and immutable
// montage windows are evaluated; no target, live Pawn, PoseSearch or motor.
// CP260: actual two-stage original Vertical Run chooser and asset evidence.
// Selection-only integration: never force a live action or pose.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VerticalChooserTest,"PWGv3.GP040.VerticalChooser",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VerticalChooserTest::RunTest(const FString&){
    auto* Start=LoadObject<UChooserTable>(nullptr,VerticalChooser);
    auto* Success=LoadObject<UChooserTable>(nullptr,VerticalSuccessChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!TestTrue(TEXT("original vertical tables/library/GI"),Start&&Success&&Library&&GIClass))return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    World->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    for(int Side:{-1,1})for(double Distance:{99.,100.,101.}){
        FNativeAstVerticalChooserInput In;FVector Front;
        const FVector Center(Side*Distance,0,186),Impact(0,0,250),Normal(Side,0,0);
        TestTrue(TEXT("authored planar start mapping"),NativeAstVerticalStartInput(Center,86.,Impact,Normal,In,Front)&&
            In.bFar==(Distance>100.)&&!In.bSuccess&&In.DestinationStyle==0&&Front.Equals(FVector(0,0,160),1.e-6));
        TestFalse(TEXT("reject wall outside admitted plane"),NativeAstVerticalStartInput(Center,86.,FVector(0,10,250),Normal,In,Front));
        TestFalse(TEXT("reject upward surface as wall"),NativeAstVerticalStartInput(Center,86.,Impact,FVector(0,0,1),In,Front));
        TestFalse(TEXT("reject wall behind normal"),NativeAstVerticalStartInput(Center,86.,Impact,-Normal,In,Front));
    }
    TSet<uint8> Seen;
    for(int I=0;I<4;++I){
        FNativeAstVerticalChooserInput In;In.bSuccess=I>=2;In.bFar=I==1;In.DestinationStyle=I==3?1:0;
        auto* Table=In.bSuccess?Success:Start;
        TArray<FNativeAstAirCandidate> Rows;
        const auto status=ReadAstCandidatesInWorld(World,Table,Library,In.DestinationStyle,nullptr,Rows,nullptr,false,nullptr,&In);
        if(!TestTrue(TEXT("actual vertical chooser row"),status==EAstAirCapture::Captured&&Rows.Num()>0))continue;
        const TCHAR* Expected=I==0?TEXT("VerticalWallRunUp_Montage"):I==1?TEXT("DistanceVerticalWallRunUp_Montage"):
            I==2?TEXT("VerticalWallRunUpSuccess_Montage"):TEXT("VerticalWallRunUpFreeHangSuccess_Montage");
        for(const auto& R:Rows){
            auto* M=R.Montage.Get();
            if(!TestTrue(TEXT("exact authored vertical asset"),M&&M->GetName()==Expected&&R.ClimbStyle==In.DestinationStyle&&
                M->GetPlayLength()>0&&M->RateScale>0))continue;
            Seen.Add(R.ParkourType);
            TArray<FMotionWarpingWindowData> Windows;
            UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(M,Windows);
            const auto Root=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(M,0.f,M->GetPlayLength());
            TestTrue(TEXT("finite native root"),TransformValid(Root));
            AddInfo(FString::Printf(TEXT("VERTICAL_ROW phase=%d far=%d style=%u type=%u in=%u out=%u length=%.6f rate=%.6f root=%s windows=%d asset=%s"),
                int(In.bSuccess),int(In.bFar),unsigned(In.DestinationStyle),unsigned(R.ParkourType),unsigned(R.InState),unsigned(R.OutState),
                M->GetPlayLength(),M->RateScale,*Root.ToString(),Windows.Num(),*M->GetPathName()));
            for(const auto& W:Windows){
                const auto* Mod=W.AnimNotify?Cast<URootMotionModifier_SkewWarp>(W.AnimNotify->RootMotionModifier):nullptr;
                AddInfo(FString::Printf(TEXT("VERTICAL_WINDOW type=%u from=%.6f to=%.6f target=%s bone=%s feet=%d provider=%d translation=%d rotation=%d ignore_z=%d subtract=%d"),
                    unsigned(R.ParkourType),W.StartTime,W.EndTime,Mod?*Mod->WarpTargetName.ToString():TEXT("unsupported"),
                    Mod?*Mod->WarpPointAnimBoneName.ToString():TEXT("none"),int32(Mod&&Mod->bWarpToFeetLocation),
                    Mod?int32(Mod->WarpPointAnimProvider):-1,int32(Mod&&Mod->bWarpTranslation),int32(Mod&&Mod->bWarpRotation),
                    int32(Mod&&Mod->bIgnoreZAxis),int32(Mod&&Mod->bSubtractRemainingRootMotion)));
            }
            for(const auto& N:M->Notifies)AddInfo(FString::Printf(TEXT("VERTICAL_NOTIFY type=%u name=%s at=%.6f end=%.6f"),
                unsigned(R.ParkourType),*N.NotifyName.ToString(),N.GetTriggerTime(),N.GetEndTriggerTime()));
            auto* MeshAsset=M->GetPreviewMesh();if(!MeshAsset&&M->GetSkeleton())MeshAsset=M->GetSkeleton()->GetPreviewMesh(true);
            if(MeshAsset){
                auto* Pawn=World->SpawnActor<ACharacter>();
                if(!Pawn)return false;
                auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
                Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
                FNativeAstAirWarpProfile Profile;
                const bool Single=CaptureWarpProfile(M,Mesh,nullptr,Profile);
                AddInfo(FString::Printf(TEXT("VERTICAL_SINGLE_WARP type=%u compatible=%d root_to_attach=%s"),unsigned(R.ParkourType),int(Single),*Profile.RootRelativeToAttach.ToString()));
                Pawn->Destroy();
            }
        }
        TestTrue(TEXT("wrong vertical table rejected"),ReadAstCandidatesInWorld(World,In.bSuccess?Start:Success,Library,
            In.DestinationStyle,nullptr,Rows,nullptr,false,nullptr,&In)==EAstAirCapture::Invalid&&Rows.IsEmpty());
    }
    TestEqual(TEXT("four distinct original vertical rows"),Seen.Num(),4);
    FNativeAstVerticalChooserInput Invalid;Invalid.DestinationStyle=1;
    TArray<FNativeAstAirCandidate> Rows;
    TestTrue(TEXT("start cannot choose destination FreeHang"),ReadAstCandidatesInWorld(World,Start,Library,1,nullptr,Rows,nullptr,false,nullptr,&Invalid)==EAstAirCapture::Invalid&&Rows.IsEmpty());
    Invalid.bSuccess=true;Invalid.bFar=true;
    TestTrue(TEXT("success cannot accept start Far field"),ReadAstCandidatesInWorld(World,Success,Library,1,nullptr,Rows,nullptr,false,nullptr,&Invalid)==EAstAirCapture::Invalid&&Rows.IsEmpty());
    return true;
}
// CP263: real root evaluator and exact notify crossing, no physical
// ingress, no forced gameplay clip or Blueprint notify execution.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VerticalRootTest,"PWGv3.GP040.VerticalRoot",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VerticalRootTest::RunTest(const FString&){
    auto* StartTable=LoadObject<UChooserTable>(nullptr,VerticalChooser);
    auto* SuccessTable=LoadObject<UChooserTable>(nullptr,VerticalSuccessChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!StartTable||!SuccessTable||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    World->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    int32 Passed=0;
    for(int I=0;I<4;++I){
        FNativeAstVerticalChooserInput In;In.bSuccess=I>=2;In.bFar=I==1;In.DestinationStyle=I==3?1:0;
        TArray<FNativeAstAirCandidate> Rows;
        if(!TestTrue(TEXT("actual vertical row"),ReadAstCandidatesInWorld(World,In.bSuccess?SuccessTable:StartTable,
            Library,In.DestinationStyle,nullptr,Rows,nullptr,false,nullptr,&In)==EAstAirCapture::Captured&&Rows.Num()==1))return false;
        auto* M=Rows[0].Montage.Get();if(!M)return false;
        auto* MeshAsset=M->GetPreviewMesh();if(!MeshAsset&&M->GetSkeleton())MeshAsset=M->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        FNativeAstAirWarpProfile Warp;
        FNativeAstVerticalRunProfile P;
        if(!TestTrue(TEXT("actual exact profile and notify timings"),CaptureWarpProfile(M,Mesh,nullptr,Warp)&&BuildVerticalRunProfile(Rows[0],Warp,P)))return false;
        const FAnimNotifyEvent* BranchNotify=M->Notifies.FindByPredicate([](const auto& N){
            return N.NotifyName==TEXT("PoseSearchBranchIn");
        });
        if(!TestTrue(TEXT("actual authored branch interval equals engine PoseSearch sampling interval"),
            BranchNotify&&P.BranchStart==double(BranchNotify->GetTime())&&
            P.BranchEnd==double(BranchNotify->GetTime()+BranchNotify->GetDuration())))return false;
        if(I==0&&!TestTrue(TEXT("actual Near85 accepts exact time-zero without trigger offset"),
            P.BranchStart==0.&&BranchNotify->GetTriggerTime()>0.&&P.BranchEnd>0.))return false;
        auto Wrong=Rows[0];Wrong.OutState=255;
        FNativeAstVerticalRunProfile Rejected;
        TestFalse(TEXT("wrong action state cannot enable vertical projection"),BuildVerticalRunProfile(Wrong,Warp,Rejected));
        for(int Side:{-1,1}){
            const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
            const FTransform Feet=Warp.RootRelativeToAttach*FTransform(Facing,Warp.FrontWarpOffset);
            const FQuat ActorRot=Warp.AdditionalRotation*Feet.GetRotation();
            const FTransform Window(ActorRot,Feet.GetLocation()-ActorRot.RotateVector(Warp.VisualRelative.GetLocation()));
            const FTransform WindowMesh=Warp.VisualRelative*Window;
            const float Selected=I==0?0.f:float(P.BranchStart)+.002f;
            // Exact Near85 zero, otherwise selected fixture start within actual PoseSearch
            // branch. No claim of live PoseSearch. For success, reconstruct
            // its authored start relative to the upper ledge, for start use
            // actual near/far distance and original foot+60 interaction Z.
            const FTransform Prefix=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(M,Selected,float(Warp.WindowEnd));
            const FTransform SourcePose=Warp.VisualRelative.Inverse()*(Prefix.Inverse()*WindowMesh);
            FVector Pos=In.bSuccess?SourcePose.GetLocation():FVector(Side*(In.bFar?150.:80.),0,26.);
            Pos.Y=0;const FVector Initial=Pos;FQuat Rot=Facing;
            Scope S{1,2,3,4};Plan Plan;Plan.scope=S;Plan.sequence=1;Plan.profile=6;
            Plan.startTick=100;Plan.expiresTick=400;Plan.targets[0]={Source::Terrain,1,1,1,77};Plan.required[0]=bit(Role::Front);
            auto* BB=NewObject<UMoverBlackboard>();
            int32 Evaluated=0,Checks=0;double Peak=Pos.Z,AtCheck=0,MaxLateral=0,MaxSpeed=0;
            for(float F=Selected;F<float(Warp.Length);){
                const float To=FMath::Min(float(Warp.Length),F+1.f/60.f);
                if(To<=F||Evaluated>=180)return false;
                const uint64 Tick=100+uint64(Evaluated);View V{S,Tick,Plan.profile,77,true};
                Decision D;D.next={Plan,Phase::Approach,Tick,0,true};D.outcome=Outcome::Proceed;D.resolved=1;
                D.anchors[0]={0,0,double(Side),0,0,0};
                FMoverTickStartData Input;auto& Sync=Input.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
                Sync.SetTransforms_WorldSpace(Pos,Rot.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
                FMoverTimeStep Time;Time.ServerFrame=int32(Tick+50);Time.BaseSimTimeMs=int32(Tick*16);Time.StepMs=16;
                const FHistoricalWarpClock Clock{Tick,Time.ServerFrame,double(Time.BaseSimTimeMs),16,1./60};
                TArray<FWarpBinding> Bindings{{TEXT("FrontLedge"),Role::Front,Facing,Warp.FrontWarpOffset}};
                const auto Step=EvaluateNativeAstAirRootStep(M,F,To,D,V,Clock,Input,Time,FVector::ZeroVector,P.Warp,Bindings,*BB);
                if(!TestTrue(TEXT("actual vertical root interval"),Step.Status==ERootStep::Evaluated&&Step.HasActorRotation&&Step.Velocity.finite())){
                    AddError(FString::Printf(TEXT("VERTICAL_ROOT_REFUSE type=%u side=%d from=%.6f to=%.6f status=%d pos=%s"),
                        unsigned(Rows[0].ParkourType),Side,F,To,int32(Step.Status),*Pos.ToString()));return false;
                }
                Time.bIsResimulating=true;
                const auto Replay=EvaluateNativeAstAirRootStep(M,F,To,D,V,Clock,Input,Time,FVector::ZeroVector,P.Warp,Bindings,*BB);
                if(!TestTrue(TEXT("exact vertical root replay"),Replay.Status==Step.Status&&Replay.Velocity.x==Step.Velocity.x&&
                   Replay.Velocity.z==Step.Velocity.z&&Replay.ActorRotation==Step.ActorRotation))return false;
                Pos+=FVector(Step.Velocity.x/60.,0,Step.Velocity.z/60.);Rot=Step.ActorRotation;
                if(NativeAstVerticalLedgeCheckCrossed(P,F,To)){++Checks;AtCheck=Pos.Z;}
                Peak=FMath::Max(Peak,Pos.Z);MaxLateral=FMath::Max(MaxLateral,FMath::Abs(Step.DiscardedLateralCm));
                MaxSpeed=FMath::Max(MaxSpeed,std::hypot(Step.Velocity.x,Step.Velocity.z));
                ++Evaluated;F=To;
            }
            AddInfo(FString::Printf(TEXT("VERTICAL_ROOT type=%u side=%d intervals=%d checks=%d selected=%.6f authored_check=%.6f initial=%s end=%s peak=%.6f at_check=%.6f max_speed=%.6f max_lateral=%.6f"),
                unsigned(Rows[0].ParkourType),Side,Evaluated,Checks,Selected,P.CheckLedgeTime,*Initial.ToString(),*Pos.ToString(),Peak,AtCheck,MaxSpeed,MaxLateral));
            if(!TestTrue(TEXT("finite planar trajectory, exactly one check for start only"),Evaluated>0&&Pos.Y==0&&Checks==(In.bSuccess?0:1)&&Peak>Initial.Z+10.))return false;
            ++Passed;
        }
        Pawn->Destroy();
    }
    TestEqual(TEXT("four actual assets, mirrored"),Passed,8);
    return Passed==8;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040BackHopChooserTest,"PWGv3.GP040.BackHopChooser",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040BackHopChooserTest::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,BackHopChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    uint8 Mask=0;
    for(uint8 Style:{uint8(0),uint8(1)})for(bool Right:{false,true}){
        const FNativeAstBackHopChooserInput H{Style,Right};
        TArray<FNativeAstAirCandidate> C;
        if(!TestTrue(TEXT("Original BackHop chooser admits destination style/direction"),
            ReadAstCandidatesInWorld(World,Table,Library,Style,nullptr,C,nullptr,false,&H)==EAstAirCapture::Captured&&C.Num()>0))continue;
        for(const auto& X:C){
            auto* M=X.Montage.Get();
            if(!TestTrue(TEXT("Exact original backhop catalogue row"),NativeAstBackHopAsset(X.ParkourType)&&
                uint8(X.ParkourType>=82)==Style&&M))continue;
            Mask|=uint8(1u<<(X.ParkourType-80));
            TArray<FMotionWarpingWindowData> Windows;
            UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(M,Windows);
            AddInfo(FString::Printf(TEXT("BACKHOP_ROW style=%u right=%d type=%u in=%u out=%u length=%.6f rate=%.6f windows=%d asset=%s"),
                unsigned(Style),int32(Right),unsigned(X.ParkourType),unsigned(X.InState),unsigned(X.OutState),
                M->GetPlayLength(),M->RateScale,Windows.Num(),*M->GetPathName()));
            for(const auto& W:Windows){
                const auto* Mod=W.AnimNotify?Cast<URootMotionModifier_SkewWarp>(W.AnimNotify->RootMotionModifier):nullptr;
                AddInfo(FString::Printf(TEXT("BACKHOP_WINDOW type=%u start=%.6f end=%.6f target=%s bone=%s feet=%d provider=%d translation=%d rotation=%d ignore_z=%d subtract=%d"),
                    unsigned(X.ParkourType),W.StartTime,W.EndTime,Mod?*Mod->WarpTargetName.ToString():TEXT("unsupported"),
                    Mod?*Mod->WarpPointAnimBoneName.ToString():TEXT("none"),int32(Mod&&Mod->bWarpToFeetLocation),
                    Mod?int32(Mod->WarpPointAnimProvider):-1,int32(Mod&&Mod->bWarpTranslation),int32(Mod&&Mod->bWarpRotation),
                    int32(Mod&&Mod->bIgnoreZAxis),int32(Mod&&Mod->bSubtractRemainingRootMotion)));
            }
        }
    }
    TestEqual(TEXT("All four actual original BackHop montage identities"),int32(Mask),15);
    TArray<FNativeAstAirCandidate> Invalid;
    TestTrue(TEXT("BackHop table not interchangeable with ordinary Air"),
        ReadAstCandidatesInWorld(World,Table,Library,0,nullptr,Invalid)==EAstAirCapture::Invalid&&Invalid.IsEmpty());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040LowerDropCatalogueTest,"PWGv3.GP040.LowerDropCatalogue",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040LowerDropCatalogueTest::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,LowerDropChooser);
    auto* Air=LoadObject<UChooserTable>(nullptr,AirChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Air||!Library||!GIClass){AddError(TEXT("original lower-drop dependencies missing"));return false;}
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    TArray<UAnimMontage*> Catalogue;
    if(!OriginalCatalogue(Library,World,Catalogue))return false;
    TArray<FNativeAstAirCandidate> Candidates;
    auto Read=[&](UChooserTable* T,uint8 Style){
        return ReadAstCandidatesInWorld(World,T,Library,Style,nullptr,Candidates,nullptr,true);
    };
    TestTrue(TEXT("air table refused in distinct drop path"),Read(Air,0)==EAstAirCapture::Invalid&&Candidates.IsEmpty());
    TestTrue(TEXT("drop table refused by ordinary Air path"),
        ReadAstCandidatesInWorld(World,Table,Library,0,nullptr,Candidates)==EAstAirCapture::Invalid&&Candidates.IsEmpty());
    TestTrue(TEXT("invalid drop style refused"),Read(Table,255)==EAstAirCapture::SchemaChanged&&Candidates.IsEmpty());
    int32 Captured=0,Assets=0,WindowsCount=0;
    for(uint8 Style:{uint8(0),uint8(1)}){
        const auto Status=Read(Table,Style);
        if(!TestTrue(TEXT("actual style returned bounded rows"),Status==EAstAirCapture::Captured&&Candidates.Num()>0&&Candidates.Num()<=MaxRows))continue;
        ++Captured;
        for(const auto& C:Candidates){
            auto* M=C.Montage.Get();
            if(!TestTrue(TEXT("actual catalogue identity"),C.ParkourType&&Catalogue.IsValidIndex(C.ParkourType-1)&&
                IsValid(M)&&M==Catalogue[C.ParkourType-1]&&C.ClimbStyle==Style))continue;
            ++Assets;
            TestTrue(TEXT("original first row states"),C.InState==Candidates[0].InState&&C.OutState==Candidates[0].OutState);
            TArray<FMotionWarpingWindowData> Windows;
            UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(M,Windows);
            AddInfo(FString::Printf(TEXT("LOWER_DROP_ASSET style=%u type=%u asset=%s len=%.6f rate=%.6f in=%u out=%u windows=%d sections=%d"),
                unsigned(Style),unsigned(C.ParkourType),*M->GetPathName(),M->GetPlayLength(),M->RateScale,
                unsigned(C.InState),unsigned(C.OutState),Windows.Num(),M->GetNumSections()));
            for(const auto& W:Windows){
                ++WindowsCount;
                TestTrue(TEXT("finite authored window"),W.StartTime>=0&&W.EndTime>W.StartTime&&W.EndTime<=M->GetPlayLength());
                const auto* Mod=W.AnimNotify?Cast<URootMotionModifier_SkewWarp>(W.AnimNotify->RootMotionModifier):nullptr;
                AddInfo(FString::Printf(TEXT("LOWER_DROP_WINDOW style=%u type=%u from=%.6f to=%.6f target=%s bone=%s feet=%d provider=%d translation=%d rotation=%d ignore_z=%d subtract=%d"),
                    unsigned(Style),unsigned(C.ParkourType),W.StartTime,W.EndTime,Mod?*Mod->WarpTargetName.ToString():TEXT("unsupported"),
                    Mod?*Mod->WarpPointAnimBoneName.ToString():TEXT("none"),int32(Mod&&Mod->bWarpToFeetLocation),
                    Mod?int32(Mod->WarpPointAnimProvider):-1,int32(Mod&&Mod->bWarpTranslation),
                    int32(Mod&&Mod->bWarpRotation),int32(Mod&&Mod->bIgnoreZAxis),int32(Mod&&Mod->bSubtractRemainingRootMotion)));
            }
        }
    }
    AddInfo(FString::Printf(TEXT("LOWER_DROP summary styles=%d assets=%d windows=%d"),Captured,Assets,WindowsCount));
    TestEqual(TEXT("both original climb styles audited"),Captured,2);
    TestTrue(TEXT("nonempty actual drop assets"),Assets>0&&WindowsCount>0);
    return true;
}
#if PWGV3_WITH_BOX2D32
// CP111: CP97's historical held-source assumption was disproved by CP98-108.
// Preserve a regression for the actual negative transition. Positive Ground
// Lower Drop remains covered by the original asset/geometry/motor/start/replay
// tests below. Do not admit a fresh drop over an active old grip.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040LowerDropHeldRefusalTest,"PWGv3.GP040.LowerDropHeldRefusal",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040LowerDropHeldRefusalTest::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,LowerDropChooser);
    auto* Air=LoadObject<UChooserTable>(nullptr,AirChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Air||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    const Scope S{17,9,1,1};const d32::Key PawnKey{9,2};
    int32 Cases=0,Passed=0;
    for(uint8 TargetStyle:{uint8(0),uint8(1)}){
        TArray<FNativeAstAirCandidate> Targets;
        if(!TestTrue(TEXT("actual destination row"),ReadAstCandidatesInWorld(World,Table,Library,TargetStyle,nullptr,Targets,nullptr,true)==EAstAirCapture::Captured&&Targets.Num()==1))return false;
        const auto& C=Targets[0];auto* Asset=C.Montage.Get();if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        FNativeAstAirWarpProfile Profile;if(!CaptureWarpProfile(Asset,Mesh,nullptr,Profile))return false;
        for(uint8 SourceStyle:{uint8(0),uint8(1)}){
            TArray<FNativeAstAirCandidate> Sources;
            if(!TestTrue(TEXT("actual source row"),ReadAstCandidatesInWorld(World,Air,Library,SourceStyle,nullptr,Sources)==EAstAirCapture::Captured&&Sources.Num()==1))return false;
            FNativeAstAirWarpProfile OldProfile;if(!CaptureWarpProfile(Sources[0].Montage.Get(),Mesh,nullptr,OldProfile))return false;
            for(int Side:{-1,1}){
                ++Cases;FNativeAstCatchDefinition Old,Def,Wrong;
                if(!TestTrue(TEXT("actual definitions"),BuildNativeAstCatchDefinition(Sources[0],OldProfile,Side,30,86,80,Old)&&
                    BuildNativeAstLowerDropDefinition(C,Profile,Side,30,86,80,Def)))continue;
                auto Bad=C;Bad.ClimbStyle=uint8(1-TargetStyle);
                TestFalse(TEXT("wrong destination style cannot build"),BuildNativeAstLowerDropDefinition(Bad,Profile,Side,30,86,80,Wrong));
                const auto Make=[&](const FNativeAstCatchDefinition& D,uint64 Seq,uint64 Tick,uint64 Feature,ActionState& State){
                    Plan P;P.scope=S;P.sequence=Seq;P.startTick=Tick;P.expiresTick=400;P.profile=D.Definition.profile;
                    P.targets[0]={Source::Terrain,1,1,Feature,77};P.required=D.Required;P.grips=D.Grips;
                    FNativeAstAirSelection Selection;
                    if(!d32::catchmotor::ResolveCatchStart32(1,0.,1.,D,Selection))return false;
                    ClipSample Clip;const View V{S,Tick,P.profile,77,true};
                    if(!MakeAcceptedAstAirClip(Selection,D.Definition,D.Candidate.Montage.Get(),P,V,Clip))return false;
                    State={{P,Phase::Approach,Tick,P.grips[0],true},D.Definition,Clip,false};
                    return d32::validActionState(State,PawnKey,Tick);
                };
                ActionState Held,Fresh;
                if(!TestTrue(TEXT("valid admitted action shapes"),Make(Old,1,70,1,Held)&&Make(Def,2,101,2,Fresh)))continue;
                Held.ticket.phase=Phase::Attached;Held.ticket.held=Held.ticket.plan.grips[1];Held.ticket.lastTick=100;
                Held.clip.simTick=100;Held.clip.position=Old.Warp.WindowEnd;
                Held.clip.section=uint64(Old.Candidate.Montage->GetSectionIndexFromPosition(float(Held.clip.position)))+1;
                if(!TestTrue(TEXT("valid actual old held state"),d32::validActionState(Held,PawnKey,100)&&Held.ticket.held==bit(Role::Front)))continue;
                const auto Before=Held;
                auto Forged=Fresh;Forged.ticket.plan.predecessor=1;
                Forged.ticket.plan.targets[unsigned(Role::Support)]=Held.ticket.plan.targets[0];
                Forged.ticket.plan.required[0]|=bit(Role::Support);
                TestFalse(TEXT("Lower Drop cannot use held successor stamp"),d32::validActionState(Forged,PawnKey,101));
                TestFalse(TEXT("held plan cannot be replaced by fresh drop"),d32::continuesTraversal(Held,Fresh));
                TestFalse(TEXT("held plan cannot be replaced by forged drop"),d32::continuesTraversal(Held,Forged));
                TestTrue(TEXT("prior action untouched"),d32::sameAction(Held,Before));
                const auto Released=d32::abortTraversal(Held,100).state;
                TestTrue(TEXT("ordinary release remains valid"),d32::validActionState(Released,PawnKey,100));
                TestTrue(TEXT("inactive owner may accept a fresh valid drop shape"),d32::continuesTraversal(Released,Fresh));
                Passed+=int32(!d32::continuesTraversal(Held,Fresh)&&!d32::validActionState(Forged,PawnKey,101)&&d32::continuesTraversal(Released,Fresh));
            }
        }
        Pawn->Destroy();
    }
    TestEqual(TEXT("both old and destination styles and sides"),Cases,8);
    TestEqual(TEXT("all eight invalid held-source transitions denied"),Passed,8);
    return true;
}
#endif
// CP98 diagnostic: recover the authored root transform at clip start
// from the actual warp endpoint, including rotation. No synthetic gameplay
// source or relaxation of the planar contract.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040LowerDropProfileTest,"PWGv3.GP040.LowerDropProfile",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040LowerDropProfileTest::RunTest(const FString&){
    for(const TCHAR* Path:{
        TEXT("/AST_StateManager/Blueprints/Enums/E_ParkourState.E_ParkourState"),
        TEXT("/Game/Blueprints/Data/E_MovementMode.E_MovementMode"),
        TEXT("/AST_ParkourSystem/Blueprints/E_LedgeType.E_LedgeType")}){
        auto* E=LoadObject<UEnum>(nullptr,Path);
        if(!TestNotNull(TEXT("original enum"),E))continue;
        for(int32 I=0;I<E->NumEnums();++I)
            AddInfo(FString::Printf(TEXT("LOWER_DROP_ENUM path=%s ordinal=%d value=%lld name=%s display=%s"),
                Path,I,(long long)E->GetValueByIndex(I),*E->GetNameStringByIndex(I),*E->GetDisplayNameTextByIndex(I).ToString()));
    }
    auto* Table=LoadObject<UChooserTable>(nullptr,LowerDropChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass){AddError(TEXT("original lower-drop dependencies missing"));return false;}
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    int32 Count=0;
    for(uint8 Style:{uint8(0),uint8(1)}){
        TArray<FNativeAstAirCandidate> Targets;
        if(!TestTrue(TEXT("actual row"),ReadAstCandidatesInWorld(World,Table,Library,Style,nullptr,Targets,nullptr,true)==EAstAirCapture::Captured&&Targets.Num()==1))return false;
        const auto& C=Targets[0];auto* Asset=C.Montage.Get();
        if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();
        if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Pawn=World->SpawnActor<ACharacter>();
        if(!Pawn)return false;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        FNativeAstAirWarpProfile P;
        if(!TestTrue(TEXT("actual warp profile"),CaptureWarpProfile(Asset,Mesh,nullptr,P)))return false;
        for(int Side:{-1,1}){
            const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
            const FTransform Feet=P.RootRelativeToAttach*FTransform(Facing,P.FrontWarpOffset);
            const FQuat ActorRot=P.AdditionalRotation*Feet.GetRotation();
            const FTransform Window(ActorRot,Feet.GetLocation()-ActorRot.RotateVector(P.VisualRelative.GetLocation()));
            const FTransform WindowMesh=P.VisualRelative*Window;
            const auto Prefix=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,0.f,float(P.WindowEnd));
            const FTransform StartMesh=Prefix.Inverse()*WindowMesh;
            const FTransform Start=P.VisualRelative.Inverse()*StartMesh;
            const auto Tail=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,float(P.WindowEnd),float(P.Length));
            const FTransform End=Window.GetRelativeTransform(WindowMesh)*(Tail*WindowMesh);
            FNativeAstCatchDefinition Def;
            const bool Accepted=BuildNativeAstCatchDefinitionImpl(C,P,Side,30,86,80,false,Def,false,false,true);
            AddInfo(FString::Printf(TEXT("LOWER_DROP_PROFILE type=%u side=%d start=%s window=%s end=%s up=%s prefix=%s tail=%s strict_definition=%d"),
                unsigned(C.ParkourType),Side,*Start.ToString(),*Window.ToString(),*End.ToString(),
                *End.GetRotation().GetUpVector().ToString(),*Prefix.ToString(),*Tail.ToString(),int32(Accepted)));
            TestTrue(TEXT("finite authored transforms"),TransformValid(Start)&&TransformValid(Window)&&TransformValid(End));
            ++Count;
        }
        Pawn->Destroy();
    }
    TestEqual(TEXT("both profiles and sides measured"),Count,4);
    return true;
}
// CP101: Ground -> Lower Drop, as proven by CP98 enum/asset evidence.
// Start on the authored top surface facing outward, turn to hang on that
// same ledge. No previously held grip, no new input or NP admission.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040LowerDropGroundRootTest,"PWGv3.GP040.LowerDropGroundMotor",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040LowerDropGroundRootTest::RunTest(const FString&){
    struct FGroundFixture final:ClearanceGeometry {
        Bounds2 Box;std::vector<CollisionEdge> Edges;
        explicit FGroundFixture(Bounds2 B):Box(B){
            const Vec2 A=B.min,C=B.max,D{A.x,C.z},E{C.x,A.z};
            Edges={{A,E},{E,C},{C,D},{D,A}};
        }
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-500&&B.max.x<=500&&B.min.z>=-500&&B.max.z<=500?
                Availability::Valid:Availability::Unavailable;
        }
        Interior interior(Vec2 P,const View&)const override{
            return P.x>Box.min.x&&P.x<Box.max.x&&P.z>Box.min.z&&P.z<Box.max.z?Interior::Solid:Interior::Air;
        }
        const std::vector<CollisionEdge>& edges()const override{return Edges;}
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,LowerDropChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    int32 Cases=0,RootPassed=0,ClearPassed=0;
    for(uint8 Style:{uint8(0),uint8(1)}){
        TArray<FNativeAstAirCandidate> Targets;
        if(!TestTrue(TEXT("actual row"),ReadAstCandidatesInWorld(World,Table,Library,Style,nullptr,Targets,nullptr,true)==EAstAirCapture::Captured&&Targets.Num()==1))return false;
        const auto& C=Targets[0];auto* Asset=C.Montage.Get();if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();
        if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        FNativeAstAirWarpProfile P;
        if(!CaptureWarpProfile(Asset,Mesh,nullptr,P))return false;
        P.bPlanarLowerDrop=true;
        for(int Side:{-1,1}){
            ++Cases;
            const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
            const FTransform Feet=P.RootRelativeToAttach*FTransform(Facing,P.FrontWarpOffset);
            const FQuat ActorRot=P.AdditionalRotation*Feet.GetRotation();
            const FTransform Window(ActorRot,Feet.GetLocation()-ActorRot.RotateVector(P.VisualRelative.GetLocation()));
            const FTransform WindowMesh=P.VisualRelative*Window;
            const auto Prefix=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,0.f,float(P.WindowEnd));
            const FTransform Start=P.VisualRelative.Inverse()*(Prefix.Inverse()*WindowMesh);
            const auto Tail=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,float(P.WindowEnd),float(P.Length));
            const FTransform Terminal=Window.GetRelativeTransform(WindowMesh)*(Tail*WindowMesh);
            FVector Pos=Start.GetLocation();Pos.Y=0.;
            const FVector Initial=Pos;FQuat Rot=Start.GetRotation();
            const double Left=Side>0?-200.:0.,Right=Side>0?0.:200.;
            FGroundFixture Geometry({{Left,Style==0?-160.:-20.},{Right,0.}});
            const Scope S{1,2,3,4};Plan Plan;Plan.scope=S;Plan.sequence=2;Plan.startTick=100;Plan.expiresTick=400;Plan.profile=1;
            Plan.targets[0]={Source::Terrain,1,1,1,77};Plan.required[0]=bit(Role::Front);
            const CapsuleProfile Capsule{Plan.profile,30,86,.01};
            auto* BB=NewObject<UMoverBlackboard>();
            int32 Evaluated=0,Projected=0,Capped=0;bool AllClear=true;double MaxLateral=0,SumLateral=0,MaxSpeed=0;
            for(float F=0;F<P.Length;){
                const float To=FMath::Min(float(P.Length),F+1.f/60.f);if(To<=F)break;
                const uint64 Tick=100+uint64(Evaluated);
                const View V{S,Tick,Plan.profile,77,true};
                Decision D;D.next={Plan,Phase::Approach,Tick,0,true};D.outcome=Outcome::Proceed;D.resolved=bit(Role::Front);
                D.anchors[0]={0,0,0,1,0,0};
                FMoverTickStartData Input;auto& Sync=Input.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
                Sync.SetTransforms_WorldSpace(Pos,Rot.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
                FMoverTimeStep Time;Time.ServerFrame=int32(Tick+50);Time.BaseSimTimeMs=int32(Tick*16);Time.StepMs=16;
                const FHistoricalWarpClock Clock{Tick,Time.ServerFrame,double(Time.BaseSimTimeMs),16,1./60};
                TArray<FWarpBinding> Bindings{{TEXT("FrontLedge"),Role::Front,Facing,P.FrontWarpOffset}};
                const auto Step=EvaluateNativeAstAirRootStep(Asset,F,To,D,V,Clock,Input,Time,FVector::ZeroVector,P,Bindings,*BB);
                if(Step.Status!=ERootStep::Evaluated||!Step.HasActorRotation||!Step.Velocity.finite()){
                    AddError(FString::Printf(TEXT("LOWER_DROP_GROUND_ROOT_REFUSE type=%u side=%d from=%.6f to=%.6f status=%d pos=%s"),
                        unsigned(C.ParkourType),Side,F,To,int32(Step.Status),*Pos.ToString()));break;
                }
                Time.bIsResimulating=true;
                const auto Replay=EvaluateNativeAstAirRootStep(Asset,F,To,D,V,Clock,Input,Time,FVector::ZeroVector,P,Bindings,*BB);
                TestTrue(TEXT("exact isolated root replay"),Replay.Status==Step.Status&&Replay.Velocity.x==Step.Velocity.x&&
                    Replay.Velocity.z==Step.Velocity.z&&Replay.ActorRotation==Step.ActorRotation);
                Vec2 Wanted{Step.Velocity.x/60.,Step.Velocity.z/60.};
                const double Speed=std::hypot(Wanted.x,Wanted.z);
                if(Speed>10.){Wanted=Wanted*(10./Speed);++Capped;}
                const Vec2 Center{Pos.X,Pos.Z};
                const auto Clear=constrainLowerDrop(V,Capsule,Geometry,Center,Wanted,{0,0},Side);
                if(Clear.status!=Availability::Valid){
                    AllClear=false;
                    AddInfo(FString::Printf(TEXT("LOWER_DROP_MOTOR_REFUSE type=%u side=%d from=%.6f to=%.6f status=%d pos=%s wanted=(%.6f,%.6f)"),
                        unsigned(C.ParkourType),Side,F,To,int32(Clear.status),*Pos.ToString(),Wanted.x,Wanted.z));
                    break;
                }
                if(Clear.blocked)++Projected;
                const auto Again=constrainLowerDrop(V,Capsule,Geometry,Center,Wanted,{0,0},Side);
                TestTrue(TEXT("exact motor projection replay"),Again.status==Clear.status&&Again.blocked==Clear.blocked&&
                    Again.delta.x==Clear.delta.x&&Again.delta.z==Clear.delta.z);
                TestTrue(TEXT("bounded full capsule motor step"),std::hypot(Clear.delta.x,Clear.delta.z)<=10.001&&
                    sweepCapsulePath(V,Capsule,{{Center,0},{Center+Clear.delta,0}},Geometry,1).evidence.status==Availability::Valid);
                Pos+=FVector(Clear.delta.x,0,Clear.delta.z);Rot=Step.ActorRotation;F=To;++Evaluated;
                const double L=FMath::Abs(Step.DiscardedLateralCm);
                MaxLateral=FMath::Max(MaxLateral,L);SumLateral+=L;
                MaxSpeed=FMath::Max(MaxSpeed,60.*std::hypot(Clear.delta.x,Clear.delta.z));
            }
            const double Error=std::hypot(Pos.X-Terminal.GetLocation().X,Pos.Z-Terminal.GetLocation().Z);
            const bool Good=Evaluated>=int32(P.Length*60)-1&&Error<5.&&Pos.Y==0;
            AddInfo(FString::Printf(TEXT("LOWER_DROP_GROUND_ROOT type=%u side=%d intervals=%d initial=%s end=%s error=%.6f max_lateral=%.6f sum_lateral=%.6f max_speed=%.3f root=%d clear=%d projected=%d capped=%d"),
                unsigned(C.ParkourType),Side,Evaluated,*Initial.ToString(),*Pos.ToString(),Error,MaxLateral,SumLateral,MaxSpeed,int32(Good),int32(AllClear&&Good),Projected,Capped));
            TestTrue(TEXT("full projected root diagnostic"),Good);
            RootPassed+=int32(Good);ClearPassed+=int32(Good&&AllClear);
        }
        Pawn->Destroy();
    }
    AddInfo(FString::Printf(TEXT("LOWER_DROP_GROUND_ROOT summary cases=%d root=%d clear=%d"),Cases,RootPassed,ClearPassed));
    TestEqual(TEXT("both original styles and sides"),Cases,4);
    TestEqual(TEXT("full root profiles"),RootPassed,4);
    TestEqual(TEXT("capsule clearance in grounded fixture"),ClearPassed,4);
    return true;
}
// Scoped vertical braced -> braced original Hop root audit. Test vectors
// use the authored 90 cm reach input, not a fabricated accepted target.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040HopRootTest,"PWGv3.GP040.HopRoot",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040HopRootTest::RunTest(const FString&){
    // Separate opt-in fixture geometry audit. Default CP84 90cm root-only
    // test stays unchanged. These rectangles reproduce CP88's accepted
    // cross-section, but are not a live bound-field or gameplay receipt.
    const bool Fixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HopFixtureRoot"));
    struct FFixtureClearance final:ClearanceGeometry {
        std::vector<Bounds2> Boxes;
        std::vector<CollisionEdge> Edges;
        void Add(Bounds2 B){
            Boxes.push_back(B);
            const Vec2 A=B.min,C=B.max,D{A.x,C.z},E{C.x,A.z};
            Edges.insert(Edges.end(),{{A,E},{E,C},{C,D},{D,A}});
        }
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-400&&B.max.x<=400&&B.min.z>=-500&&B.max.z<=500?
                Availability::Valid:Availability::Unavailable;
        }
        Interior interior(Vec2 P,const View&)const override{
            for(const auto& B:Boxes)if(P.x>B.min.x&&P.x<B.max.x&&P.z>B.min.z&&P.z<B.max.z)return Interior::Solid;
            return Interior::Air;
        }
        const std::vector<CollisionEdge>& edges()const override{return Edges;}
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,HopChooser);
    auto* Air=LoadObject<UChooserTable>(nullptr,AirChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!TestNotNull(TEXT("original Hop table"),Table)||!TestNotNull(TEXT("original Air table"),Air)||
       !TestNotNull(TEXT("AST library"),Library)||!TestNotNull(TEXT("AST game instance"),GIClass))return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("isolated world"),World))return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    FNativeAstHopChooserInput Hop{0.,0,0};
    TArray<FNativeAstAirCandidate> Candidates,OldCandidates;
    if(!TestTrue(TEXT("real braced-up rows"),ReadAstCandidatesInWorld(World,Table,Library,0,nullptr,Candidates,&Hop)==EAstAirCapture::Captured&&Candidates.Num()==2)||
       !TestTrue(TEXT("real old braced row"),ReadAstCandidatesInWorld(World,Air,Library,0,nullptr,OldCandidates)==EAstAirCapture::Captured&&OldCandidates.Num()==1))return false;
    int32 Profiles=0,Passed=0;
    for(const auto& C:Candidates){
        auto* M=C.Montage.Get();
        if(!TestTrue(TEXT("verified vertical braced-up asset"),IsValid(M)&&(C.ParkourType==36||C.ParkourType==38)&&
            C.InState==7&&C.OutState==3&&M->RateScale==1.f))continue;
        auto* MeshAsset=M->GetPreviewMesh();
        if(!MeshAsset&&M->GetSkeleton())MeshAsset=M->GetSkeleton()->GetPreviewMesh(true);
        if(!TestNotNull(TEXT("actual compatible montage mesh"),MeshAsset))continue;
        auto* Pawn=World->SpawnActor<ACharacter>();
        if(!TestNotNull(TEXT("reference pawn"),Pawn))continue;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        FNativeAstAirWarpProfile Profile,OldProfile;
        if(!TestTrue(TEXT("strict native warp profile"),CaptureWarpProfile(M,Mesh,nullptr,Profile)&&
            CaptureWarpProfile(OldCandidates[0].Montage.Get(),Mesh,nullptr,OldProfile))){Pawn->Destroy();continue;}
        for(int Side:{-1,1}){
            ++Profiles;
            FNativeAstCatchDefinition Old;
            if(!TestTrue(TEXT("actual previous grip"),BuildNativeAstCatchDefinition(OldCandidates[0],OldProfile,Side,30,86,80,Old)))continue;
            const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
            const FTransform Feet=Profile.RootRelativeToAttach*FTransform(Facing,Profile.FrontWarpOffset);
            const FQuat ActorRot=Profile.AdditionalRotation*Feet.GetRotation();
            const FTransform AtWindow(ActorRot,Feet.GetLocation()-ActorRot.RotateVector(Profile.VisualRelative.GetLocation()));
            const FTransform AtMesh=Profile.VisualRelative*AtWindow;
            const auto Tail=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(M,float(Profile.WindowEnd),float(Profile.Length));
            const FTransform End=AtWindow.GetRelativeTransform(AtMesh)*(Tail*AtMesh);
            const FVector Offset=End.GetLocation();
            FNativeAstCatchDefinition Definition,Again;
            if(!TestTrue(TEXT("real Hop definition and exact role masks"),
                BuildNativeAstHopDefinition(C,Profile,Side,30,86,80,Definition)&&
                BuildNativeAstHopDefinition(C,Profile,Side,30,86,80,Again)&&
                Definition.Definition.revision==Again.Definition.revision&&
                Definition.Required[0]==uint8(bit(Role::Front)|bit(Role::Support))&&
                Definition.Required[1]==bit(Role::Front)&&Definition.Grips[1]==bit(Role::Front)&&
                !Definition.Warp.bPlanarHangUp))continue;
            TestTrue(TEXT("authored terminal grip in immutable Hop definition"),
                std::abs(Definition.Definition.gripOffsets[1].x-Offset.X)<=.0051&&
                std::abs(Definition.Definition.gripOffsets[1].z-Offset.Z)<=.0051);
            AddInfo(FString::Printf(TEXT("HOP_ROOT_PROFILE type=%u side=%d window=%s terminal=%s old=(%.3f,%.3f)"),
                unsigned(C.ParkourType),Side,*AtWindow.ToString(),*End.ToString(),
                Old.Definition.gripOffsets[1].x,Old.Definition.gripOffsets[1].z));
            // The destination is at local origin. CP88 fixture rise is
            // exactly 100cm; keep the original 90cm root-only audit default.
            const double Rise=Fixture?100.:90.;
            FFixtureClearance Geometry;
            const double Left=Side>0?-80.:0.,Right=Side>0?0.:80.;
            Geometry.Add({{Left,-310.},{Right,-100.}});
            Geometry.Add({{Left,-90.},{Right,0.}});
            const CapsuleProfile Capsule{Definition.Definition.profile,30,86,.01};
            FVector Pos(Old.Definition.gripOffsets[1].x,0,Old.Definition.gripOffsets[1].z-Rise);
            FQuat Rot=Facing;
            const FVector Initial=Pos;
            Scope S{1,2,3,4};Plan Plan;Plan.scope=S;Plan.sequence=2;Plan.profile=Fixture?Capsule.revision:Old.Definition.profile;
            Plan.startTick=100;Plan.expiresTick=400;Plan.targets[0]={Source::Terrain,1,1,1,77};Plan.required[0]=bit(Role::Front);
            auto* BB=NewObject<UMoverBlackboard>();
            int32 Evaluated=0;double MaxLateral=0,MaxSpeed=0;
            for(float F=0;F<Profile.Length;){
                const float To=FMath::Min(float(Profile.Length),F+1.f/60.f);if(To<=F)break;
                const uint64 Tick=100+uint64(Evaluated);
                View V{S,Tick,Plan.profile,77,true};
                Decision D;D.next={Plan,Phase::Approach,Tick,0,true};D.outcome=Outcome::Proceed;D.resolved=1;
                D.anchors[0]={0,0,0,1,0,0};
                FMoverTickStartData Start;auto& Sync=Start.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
                Sync.SetTransforms_WorldSpace(Pos,Rot.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
                FMoverTimeStep Time;Time.ServerFrame=int32(Tick+50);Time.BaseSimTimeMs=int32(Tick*16);Time.StepMs=16;
                const FHistoricalWarpClock Clock{Tick,Time.ServerFrame,double(Time.BaseSimTimeMs),16,1./60};
                TArray<FWarpBinding> Bindings{{TEXT("FrontLedge"),Role::Front,Facing,Profile.FrontWarpOffset}};
                const auto Step=EvaluateNativeAstAirRootStep(M,F,To,D,V,Clock,Start,Time,FVector::ZeroVector,Profile,Bindings,*BB);
                if(Step.Status!=ERootStep::Evaluated||!Step.HasActorRotation){
                    AddError(FString::Printf(TEXT("HOP_ROOT_REFUSE type=%u side=%d from=%.6f to=%.6f status=%d pos=%s"),
                        unsigned(C.ParkourType),Side,F,To,int32(Step.Status),*Pos.ToString()));break;
                }
                Time.bIsResimulating=true;
                const auto Replay=EvaluateNativeAstAirRootStep(M,F,To,D,V,Clock,Start,Time,FVector::ZeroVector,Profile,Bindings,*BB);
                TestTrue(TEXT("exact root replay"),Replay.Status==Step.Status&&Replay.Velocity.x==Step.Velocity.x&&
                    Replay.Velocity.z==Step.Velocity.z&&Replay.ActorRotation==Step.ActorRotation);
                const FVector NextPos=Pos+FVector(Step.Velocity.x/60,0,Step.Velocity.z/60);
                if(Fixture){
                    const std::vector<PathPoint> Path{{{Pos.X,Pos.Z},0},{{NextPos.X,NextPos.Z},0}};
                    const auto Clearance=sweepCapsulePath(V,Capsule,Path,Geometry,1);
                    if(Clearance.evidence.status!=Availability::Valid){
                        AddError(FString::Printf(TEXT("HOP_FIXTURE_CLEARANCE_REFUSE type=%u side=%d from=%.6f to=%.6f status=%d pos=%s next=%s"),
                            unsigned(C.ParkourType),Side,F,To,int32(Clearance.evidence.status),*Pos.ToString(),*NextPos.ToString()));
                        break;
                    }
                    if(Evaluated==0){
                        auto Blocked=Geometry;
                        Blocked.Add({{Pos.X-1,Pos.Z-1},{Pos.X+1,Pos.Z+1}});
                        TestTrue(TEXT("additional occupied corridor fails closed"),
                            sweepCapsulePath(V,Capsule,Path,Blocked,1).evidence.status==Availability::Removed);
                    }
                }
                Pos=NextPos;Rot=Step.ActorRotation;
                MaxLateral=FMath::Max(MaxLateral,FMath::Abs(Step.DiscardedLateralCm));
                MaxSpeed=FMath::Max(MaxSpeed,std::hypot(Step.Velocity.x,Step.Velocity.z));
                ++Evaluated;F=To;
            }
            const double Error=std::hypot(Pos.X-Offset.X,Pos.Z-Offset.Z);
            AddInfo(FString::Printf(TEXT("HOP_ROOT type=%u side=%d intervals=%d initial=%s end=%s error=%.6f max_lateral=%.6f max_speed=%.3f rise=%.1f fixture_clearance=%d"),
                unsigned(C.ParkourType),Side,Evaluated,*Initial.ToString(),*Pos.ToString(),Error,MaxLateral,MaxSpeed,Rise,int32(Fixture)));
            const bool Good=Evaluated>=int32(Profile.Length*60)-1&&Error<5.&&Pos.Y==0&&Side*Offset.X>30&&Offset.Z<0;
            TestTrue(TEXT("strict root trajectory reaches actual held endpoint"),Good);
            Passed+=int32(Good);
        }
        Pawn->Destroy();
    }
    AddInfo(FString::Printf(TEXT("HOP_ROOT summary profiles=%d passed=%d"),Profiles,Passed));
    TestEqual(TEXT("both original vertical variants and sides examined"),Profiles,4);
    TestEqual(TEXT("both original variants compatible with strict existing evaluator"),Passed,4);
    return true;
}
#if PWGV3_WITH_BOX2D32
// CP104: pre-start root and geometry witness for immutable selected ranges.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040LowerDropStartWitnessTest,"PWGv3.GP040.LowerDropStartWitness",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040LowerDropStartWitnessTest::RunTest(const FString&){
    struct FFixture final:Provider,ClearanceGeometry{
        Ref Target;Anchor A;Vec2 Center;CapsuleProfile Capsule;Bounds2 Box;
        std::vector<CollisionEdge> Edges;
        void Set(Bounds2 B){Box=B;const Vec2 P=B.min,Q=B.max,D{P.x,Q.z},E{Q.x,P.z};Edges={{P,E},{E,Q},{Q,D},{D,P}};}
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-500&&B.max.x<=500&&B.min.z>=-500&&B.max.z<=500?Availability::Valid:Availability::Unavailable;}
        Interior interior(Vec2 P,const View&)const override{
            return P.x>Box.min.x&&P.x<Box.max.x&&P.z>Box.min.z&&P.z<Box.max.z?Interior::Solid:Interior::Air;}
        const std::vector<CollisionEdge>& edges()const override{return Edges;}
        Evidence resolve(const Ref& R,const View& V)const override{
            return d32::sameRef(R,Target)?Evidence{Availability::Valid,V.tick,V.receipt,A}:Evidence{Availability::Invalid,V.tick,V.receipt,{}};}
        Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& V)const override{
            return sweepCapsulePath(V,Capsule,{{Center,0},{Center,0}},*this,1).evidence;}
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,LowerDropChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    int32 Cases=0,Passed=0,Denied=0;
    for(uint8 Style:{uint8(0),uint8(1)}){
        TArray<FNativeAstAirCandidate> Targets;
        if(!TestTrue(TEXT("actual row"),ReadAstCandidatesInWorld(World,Table,Library,Style,nullptr,Targets,nullptr,true)==EAstAirCapture::Captured&&Targets.Num()==1))return false;
        const auto& C=Targets[0];auto* Asset=C.Montage.Get();if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        FNativeAstAirWarpProfile Profile;if(!CaptureWarpProfile(Asset,Mesh,nullptr,Profile))return false;
        for(int Side:{-1,1}){
            ++Cases;
            FNativeAstCatchDefinition Def;
            if(!TestTrue(TEXT("trusted Ground Lower Drop definition"),BuildNativeAstLowerDropDefinition(C,Profile,Side,30,86,80,Def)))continue;
            FTransform Authored;if(!NativeAstLowerDropPoseAt(Asset,Def.Warp,Side,0.,Authored))return false;
            const Vec2 Initial{Authored.GetLocation().X,Authored.GetLocation().Z},Hang=Def.Definition.gripOffsets[1];
            d32::World Physics(9);const d32::Key Ground{9,1},Key{9,2};const Scope ScopeId{17,9,1,1};
            const double Depth=Style==0?160.:20.;
            if(!Physics.box(Ground,{float(-Side*100),float(-Depth*.5)},{100,float(Depth*.5)},0)||
               !Physics.capsule(Key,{float(Initial.x),float(Initial.z)},30,86,80)||!Physics.setPawn(Key)||!Physics.capture())return false;
            FFixture P;P.Target={Source::Terrain,1,1,1,77};P.A={0,0,0,1,0,0};P.Center=Initial;
            P.Capsule={Def.Definition.profile,30,86,.01};P.Set({{Side>0?-200.:0.,-Depth},{Side>0?0.:200.,0.}});
            Plan Plan;Plan.scope=ScopeId;Plan.sequence=1;Plan.startTick=101;Plan.expiresTick=401;
            Plan.profile=Def.Definition.profile;Plan.targets[0]=P.Target;Plan.required=Def.Required;Plan.grips=Def.Grips;
            FNativeAstAirSelection Selection;if(!d32::catchmotor::ResolveCatchStart32(1,0.,1.,Def,Selection))return false;
            ClipSample Clip;const View First{ScopeId,101,Plan.profile,77,true};
            if(!MakeAcceptedAstAirClip(Selection,Def.Definition,Asset,Plan,First,Clip))return false;
            const auto Start=beginAction(Plan,Def.Definition,Clip,First,P);
            auto* BB=NewObject<UMoverBlackboard>();
            FSimulationTickParams Params;Params.TimeStep.ServerFrame=150;Params.TimeStep.BaseSimTimeMs=1600;Params.TimeStep.StepMs=16;
            const auto Hash=Physics.stateHash();const auto Pose=Physics.pose(Key);
            auto Clear=[&](Vec2 From,Vec2 To){
                return sweepCapsulePath(First,P.Capsule,{{From,0},{To,0}},P,1).evidence.status==Availability::Valid;
            };
            const auto Witness=[&](const ActionStep& Step,const d32::Pose& Actual,auto&& Cb){
                return d32::catchmotor::LowerDropRootWitness32(Step,Def,Actual,First,Params,Asset,*BB,{0,0},P,Cb);
            };
            const bool Good=Witness(Start,Pose,Clear);
            TestTrue(TEXT("original zero start with actual grounded capsule"),Good);
            TestFalse(TEXT("complete obstacle inventory can deny"),Witness(Start,Pose,[](Vec2,Vec2){return false;}));
            auto Wrong=Pose;Wrong.p.x+=float(Side*150.);
            TestFalse(TEXT("source on wrong side denies"),Witness(Start,Wrong,Clear));
            Wrong=Pose;Wrong.p.z+=20.;
            TestFalse(TEXT("source not grounded at target top denies"),Witness(Start,Wrong,Clear));
            Wrong=Pose;Wrong.p.x-=float(Side*40.);
            TestFalse(TEXT("unrelated source pose denies"),Witness(Start,Wrong,Clear));
            FNativeAstAirSelection Check;
            const auto SectionAt=[&](double Pos){return uint64(Asset->GetSectionIndexFromPosition(float(Pos)))+1;};
            using d32::catchmotor::ResolveCatchStart32;
            TestFalse(TEXT("at warp end denied before ACK"),ResolveCatchStart32(SectionAt(Profile.WindowEnd),Profile.WindowEnd,1.,Def,Check));
            TestFalse(TEXT("wrong rate denied"),ResolveCatchStart32(1,0.,2.,Def,Check));
            TestFalse(TEXT("wrong section denied"),ResolveCatchStart32(999,0.,1.,Def,Check));
            TestFalse(TEXT("nonfinite start denied"),ResolveCatchStart32(1,std::numeric_limits<double>::quiet_NaN(),1.,Def,Check));
            int32 Early=0;
            for(double Time:{.02,.04,.06,.08,.10,.15,.25,.35,.45}){
                if(Time>=Profile.WindowEnd)continue;
                if(!ResolveCatchStart32(SectionAt(Time),Time,1.,Def,Check))return false;
                ClipSample Selected;
                if(!MakeAcceptedAstAirClip(Check,Def.Definition,Asset,Plan,First,Selected))return false;
                const auto Trial=beginAction(Plan,Def.Definition,Selected,First,P);
                const bool Allowed=Witness(Trial,Pose,Clear);
                Early+=int32(Allowed);Denied+=int32(!Allowed);
                AddInfo(FString::Printf(TEXT("LOWER_DROP_START_RANGE type=%u side=%d start=%.6f allowed=%d"),
                    unsigned(C.ParkourType),Side,Time,int32(Allowed)));
            }
            TestTrue(TEXT("nonzero selected range remains supported"),Early>0);
            TestTrue(TEXT("witness cannot mutate native owner"),Physics.stateHash()==Hash&&!Physics.traversalAction(Key));
            AddInfo(FString::Printf(TEXT("LOWER_DROP_START_WITNESS type=%u side=%d zero=%d early=%d"),unsigned(C.ParkourType),Side,int32(Good),Early));
            Passed+=int32(Good);
        }
        Pawn->Destroy();
    }
    TestEqual(TEXT("both assets and sides"),Cases,4);TestEqual(TEXT("all zero starts admitted"),Passed,4);
    AddInfo(FString::Printf(TEXT("LOWER_DROP_START_SUMMARY cases=%d passed=%d denied=%d"),Cases,Passed,Denied));
    return true;
}
#endif
#if PWGV3_WITH_BOX2D32
// CP102: real fixed-step Box2D owner with native motor, original assets,
// unchanged impulse limits and exact native state/action replay.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040LowerDropPhysicsTest,"PWGv3.GP040.LowerDropPhysics",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040LowerDropPhysicsTest::RunTest(const FString&){
    struct FFixture final:Provider,ClearanceGeometry{
        Ref Target;Anchor A;Vec2 Center;CapsuleProfile Capsule;Bounds2 Box;
        std::vector<CollisionEdge> Edges;
        void Set(Bounds2 B){Box=B;const Vec2 P=B.min,Q=B.max,D{P.x,Q.z},E{Q.x,P.z};Edges={{P,E},{E,Q},{Q,D},{D,P}};}
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-500&&B.max.x<=500&&B.min.z>=-500&&B.max.z<=500?Availability::Valid:Availability::Unavailable;}
        Interior interior(Vec2 P,const View&)const override{
            return P.x>Box.min.x&&P.x<Box.max.x&&P.z>Box.min.z&&P.z<Box.max.z?Interior::Solid:Interior::Air;}
        const std::vector<CollisionEdge>& edges()const override{return Edges;}
        Evidence resolve(const Ref& R,const View& V)const override{
            return d32::sameRef(R,Target)?Evidence{Availability::Valid,V.tick,V.receipt,A}:Evidence{Availability::Invalid,V.tick,V.receipt,{}};}
        Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& V)const override{
            return sweepCapsulePath(V,Capsule,{{Center,0},{Center,0}},*this,1).evidence;}
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,LowerDropChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    int32 Cases=0,Passed=0;
    for(uint8 Style:{uint8(0),uint8(1)}){
        TArray<FNativeAstAirCandidate> Targets;
        if(!TestTrue(TEXT("actual row"),ReadAstCandidatesInWorld(World,Table,Library,Style,nullptr,Targets,nullptr,true)==EAstAirCapture::Captured&&Targets.Num()==1))return false;
        const auto& C=Targets[0];auto* Asset=C.Montage.Get();if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        FNativeAstAirWarpProfile Profile;if(!CaptureWarpProfile(Asset,Mesh,nullptr,Profile))return false;
        for(int Side:{-1,1}){
            ++Cases;
            FNativeAstCatchDefinition Def;
            if(!TestTrue(TEXT("trusted Ground Lower Drop definition"),BuildNativeAstLowerDropDefinition(C,Profile,Side,30,86,80,Def)))continue;
            FTransform Authored;if(!NativeAstLowerDropPoseAt(Asset,Def.Warp,Side,0.,Authored))return false;
            const Vec2 Initial{Authored.GetLocation().X,Authored.GetLocation().Z},Hang=Def.Definition.gripOffsets[1];
            d32::World Physics(9);const d32::Key Ground{9,1},Key{9,2};const Scope ScopeId{17,9,1,1};
            const double Depth=Style==0?160.:20.;
            if(!Physics.box(Ground,{float(-Side*100),float(-Depth*.5)},{100,float(Depth*.5)},0)||
               !Physics.capsule(Key,{float(Initial.x),float(Initial.z)},30,86,80)||!Physics.setPawn(Key)||!Physics.capture())return false;
            FFixture P;P.Target={Source::Terrain,1,1,1,77};P.A={0,0,0,1,0,0};P.Center=Initial;
            P.Capsule={Def.Definition.profile,30,86,.01};P.Set({{Side>0?-200.:0.,-Depth},{Side>0?0.:200.,0.}});
            Plan Plan;Plan.scope=ScopeId;Plan.sequence=1;Plan.startTick=101;Plan.expiresTick=401;
            Plan.profile=Def.Definition.profile;Plan.targets[0]=P.Target;Plan.required=Def.Required;Plan.grips=Def.Grips;
            FNativeAstAirSelection Selection;if(!d32::catchmotor::ResolveCatchStart32(1,0.,1.,Def,Selection))return false;
            ClipSample Clip;const View First{ScopeId,101,Plan.profile,77,true};
            if(!MakeAcceptedAstAirClip(Selection,Def.Definition,Asset,Plan,First,Clip))return false;
            const auto Start=beginAction(Plan,Def.Definition,Clip,First,P);
            auto* BB=NewObject<UMoverBlackboard>();
            auto Apply=[&](const ActionStep& Step,uint64 Frame){
                if(Step.status!=ActionStatus::Ready||Step.recover||Step.drive.status!=DriveStatus::Ready)return false;
                const View V{ScopeId,100+Frame,Plan.profile,77,true};const auto Pose=Physics.pose(Key);
                const Vec2 Center{Pose.p.x,Pose.p.z};
                const auto End=d32::catchmotor::CatchStepDestination32(Step.drive.command,Hang,Center);
                if(sweepCapsulePath(V,P.Capsule,{{Center,0},{End,0}},P,1).evidence.status!=Availability::Valid)return false;
                const auto Local=d32::cm(b2Body_GetLocalPoint(Physics.nativeBody(Ground),d32::meters({0,0})));
                d32::AcceptedTraversalFrame Accepted{Step.next,d32::NativeTraversalDrive{Step.drive.command,Ground,Local}};
                if(!d32::validAcceptedTraversal(Accepted,Key,V.tick))return false;
                d32::Command Cmd;Cmd.type=d32::Command::Traversal;Cmd.key=Key;Cmd.domainTick=V.tick;
                Cmd.action=Accepted.state;Cmd.traversal=*Accepted.drive;Cmd.traversal.command.tick=Frame;
                return Physics.step(Frame,{Cmd})&&Physics.capture()&&!Physics.traversalGripLost(Key)&&Physics.freshPair(Key,Ground)>=-.05f;
            };
            auto Step=[&](uint64 Frame,bool Replay){
                const auto Pose=Physics.pose(Key);P.Center={Pose.p.x,Pose.p.z};
                const View V{ScopeId,100+Frame,Plan.profile,77,true};
                FSimulationTickParams Params;Params.TimeStep.ServerFrame=int32(V.tick+49);
                Params.TimeStep.BaseSimTimeMs=int32((V.tick-1)*16);Params.TimeStep.StepMs=16;Params.TimeStep.bIsResimulating=Replay;
                return d32::catchmotor::ContinueLowerDrop32(*Physics.traversalAction(Key),Def,Pose,{0,0},V,P,P,Params,Asset,*BB);
            };
            struct Record{uint64 Hash;d32::Pose Pose;ActionState State;};std::vector<Record> History;
            auto Save=[&](){History.push_back({Physics.stateHash(),Physics.pose(Key),*Physics.traversalAction(Key)});};
            bool Good=Apply(Start,1);if(Good)Save();
            uint64 Attached=0;
            for(uint64 F=2;Good&&F<=110;++F){
                const auto S=Step(F,false);Good=Apply(S,F);
                if(!Good){AddInfo(FString::Printf(TEXT("LOWER_DROP_PHYSICS_REFUSE type=%u side=%d frame=%llu status=%d drive=%d clip=%.6f pose=(%.5f,%.5f)"),
                    unsigned(C.ParkourType),Side,(unsigned long long)F,int32(S.status),int32(S.drive.status),S.next.clip.position,P.Center.x,P.Center.z));break;}
                Save();if(!Attached&&S.next.ticket.phase==Phase::Attached)Attached=F;
            }
            const auto End=Physics.pose(Key);const double Error=std::hypot(End.p.x-Hang.x,End.p.z-Hang.z);
            Good=Good&&Attached&&Error<5.;
            if(Good){
                Good=Physics.restore(0)&&Apply(Start,1);
                auto Match=[&](size_t I){const auto Pose=Physics.pose(Key);const auto& R=History[I];
                    return Physics.stateHash()==R.Hash&&Pose.p.x==R.Pose.p.x&&Pose.p.z==R.Pose.p.z&&Pose.v.x==R.Pose.v.x&&Pose.v.z==R.Pose.v.z&&d32::sameAction(*Physics.traversalAction(Key),R.State);};
                if(Good)Good=Match(0);
                for(uint64 I=2;Good&&I<=History.size();++I)Good=Apply(Step(I,true),I)&&Match(size_t(I-1));
            }
            AddInfo(FString::Printf(TEXT("LOWER_DROP_PHYSICS type=%u side=%d acquired=%llu error=%.6f frames=%d result=%d"),
                unsigned(C.ParkourType),Side,(unsigned long long)Attached,Error,int32(History.size()),int32(Good)));
            TestTrue(TEXT("actual physical acquisition and exact replay"),Good);Passed+=int32(Good);
        }
        Pawn->Destroy();
    }
    TestEqual(TEXT("both actual assets and sides"),Cases,4);TestEqual(TEXT("native acquisition and replay"),Passed,4);return true;
}
#endif
#if PWGV3_WITH_BOX2D32
// CP107: actual settled native ground contact, nonzero clip start and exact replay.
// Independent fixture; no real network or gameplay claimed.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040LowerDropGroundedRangeTest,"PWGv3.GP040.LowerDropGroundedRange",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040LowerDropGroundedRangeTest::RunTest(const FString&){
    struct FFixture final:Provider,ClearanceGeometry{
        Ref Target;Anchor A;Vec2 Center;CapsuleProfile Capsule;Bounds2 Box;
        std::vector<CollisionEdge> Edges;
        void Set(Bounds2 B){Box=B;const Vec2 P=B.min,Q=B.max,D{P.x,Q.z},E{Q.x,P.z};Edges={{P,E},{E,Q},{Q,D},{D,P}};}
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-500&&B.max.x<=500&&B.min.z>=-500&&B.max.z<=500?Availability::Valid:Availability::Unavailable;}
        Interior interior(Vec2 P,const View&)const override{
            return P.x>Box.min.x&&P.x<Box.max.x&&P.z>Box.min.z&&P.z<Box.max.z?Interior::Solid:Interior::Air;}
        const std::vector<CollisionEdge>& edges()const override{return Edges;}
        Evidence resolve(const Ref& R,const View& V)const override{
            return d32::sameRef(R,Target)?Evidence{Availability::Valid,V.tick,V.receipt,A}:Evidence{Availability::Invalid,V.tick,V.receipt,{}};}
        Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& V)const override{
            return sweepCapsulePath(V,Capsule,{{Center,0},{Center,0}},*this,1).evidence;}
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,LowerDropChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    int32 Cases=0,Passed=0;
    for(uint8 Style:{uint8(0),uint8(1)}){
        TArray<FNativeAstAirCandidate> Targets;
        if(!TestTrue(TEXT("actual row"),ReadAstCandidatesInWorld(World,Table,Library,Style,nullptr,Targets,nullptr,true)==EAstAirCapture::Captured&&Targets.Num()==1))return false;
        const auto& C=Targets[0];auto* Asset=C.Montage.Get();if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Pawn=World->SpawnActor<ACharacter>();if(!Pawn)return false;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        FNativeAstAirWarpProfile Profile;if(!CaptureWarpProfile(Asset,Mesh,nullptr,Profile))return false;
        for(int Side:{-1,1})for(double SelectedTime:{.02,.04,.06}){
            ++Cases;
            FNativeAstCatchDefinition Def;
            if(!TestTrue(TEXT("trusted Ground Lower Drop definition"),BuildNativeAstLowerDropDefinition(C,Profile,Side,30,86,80,Def)))continue;
            FTransform Authored;if(!NativeAstLowerDropPoseAt(Asset,Def.Warp,Side,0.,Authored))return false;
            const Vec2 Initial{Authored.GetLocation().X,Authored.GetLocation().Z},Hang=Def.Definition.gripOffsets[1];
            d32::World Physics(9);const d32::Key Ground{9,1},Key{9,2};const Scope ScopeId{17,9,1,1};
            const double Depth=Style==0?160.:20.;
            if(!Physics.box(Ground,{float(-Side*100),float(-Depth*.5)},{100,float(Depth*.5)},0)||
               !Physics.capsule(Key,{float(Initial.x),float(Initial.z)},30,86,80)||!Physics.setPawn(Key)||!Physics.capture())return false;
            constexpr uint64 Warm=30;
            for(uint64 F=1;F<=Warm;++F)if(!Physics.step(F,{})||!Physics.capture())return false;
            const auto Grounded=Physics.pose(Key);const auto Contact=Physics.ground(Key);
            if(!TestTrue(TEXT("actual native grounded contact"),Contact.support==Ground&&Contact.nz>=.9f&&
                std::hypot(Grounded.v.x,Grounded.v.z)<=20.&&std::abs(Contact.point.z)<3.))continue;
            FFixture P;P.Target={Source::Terrain,1,1,1,77};P.A={0,0,0,1,0,0};P.Center={Grounded.p.x,Grounded.p.z};
            P.Capsule={Def.Definition.profile,30,86,.01};P.Set({{Side>0?-200.:0.,-Depth},{Side>0?0.:200.,0.}});
            Plan Plan;Plan.scope=ScopeId;Plan.sequence=1;Plan.startTick=101+Warm;Plan.expiresTick=401+Warm;
            Plan.profile=Def.Definition.profile;Plan.targets[0]=P.Target;Plan.required=Def.Required;Plan.grips=Def.Grips;
            FNativeAstAirSelection Selection;if(!d32::catchmotor::ResolveCatchStart32(uint64(Asset->GetSectionIndexFromPosition(float(SelectedTime)))+1,SelectedTime,1.,Def,Selection))return false;
            ClipSample Clip;const View First{ScopeId,101+Warm,Plan.profile,77,true};
            if(!MakeAcceptedAstAirClip(Selection,Def.Definition,Asset,Plan,First,Clip))return false;
            const auto Start=beginAction(Plan,Def.Definition,Clip,First,P);
            auto* BB=NewObject<UMoverBlackboard>();
            FSimulationTickParams StartParams;StartParams.TimeStep.ServerFrame=int32(First.tick+49);
            StartParams.TimeStep.BaseSimTimeMs=int32((First.tick-1)*16);StartParams.TimeStep.StepMs=16;
            auto Clear=[&](Vec2 From,Vec2 To){return sweepCapsulePath(First,P.Capsule,{{From,0},{To,0}},P,1).evidence.status==Availability::Valid;};
            if(!TestTrue(TEXT("full witness from actual settled pose"),d32::catchmotor::LowerDropRootWitness32(Start,Def,Grounded,First,
                StartParams,Asset,*BB,{0,0},P,Clear)))continue;
            auto Apply=[&](const ActionStep& Step,uint64 Frame){
                if(Step.status!=ActionStatus::Ready||Step.recover||Step.drive.status!=DriveStatus::Ready)return false;
                const View V{ScopeId,100+Frame,Plan.profile,77,true};const auto Pose=Physics.pose(Key);
                const Vec2 Center{Pose.p.x,Pose.p.z};
                const auto End=d32::catchmotor::CatchStepDestination32(Step.drive.command,Hang,Center);
                if(sweepCapsulePath(V,P.Capsule,{{Center,0},{End,0}},P,1).evidence.status!=Availability::Valid)return false;
                const auto Local=d32::cm(b2Body_GetLocalPoint(Physics.nativeBody(Ground),d32::meters({0,0})));
                d32::AcceptedTraversalFrame Accepted{Step.next,d32::NativeTraversalDrive{Step.drive.command,Ground,Local}};
                if(!d32::validAcceptedTraversal(Accepted,Key,V.tick))return false;
                d32::Command Cmd;Cmd.type=d32::Command::Traversal;Cmd.key=Key;Cmd.domainTick=V.tick;
                Cmd.action=Accepted.state;Cmd.traversal=*Accepted.drive;Cmd.traversal.command.tick=Frame;
                return Physics.step(Frame,{Cmd})&&Physics.capture()&&!Physics.traversalGripLost(Key)&&Physics.freshPair(Key,Ground)>=-.05f;
            };
            auto Step=[&](uint64 Frame,bool Replay){
                const auto Pose=Physics.pose(Key);P.Center={Pose.p.x,Pose.p.z};
                const View V{ScopeId,100+Frame,Plan.profile,77,true};
                FSimulationTickParams Params;Params.TimeStep.ServerFrame=int32(V.tick+49);
                Params.TimeStep.BaseSimTimeMs=int32((V.tick-1)*16);Params.TimeStep.StepMs=16;Params.TimeStep.bIsResimulating=Replay;
                return d32::catchmotor::ContinueLowerDrop32(*Physics.traversalAction(Key),Def,Pose,{0,0},V,P,P,Params,Asset,*BB);
            };
            struct Record{uint64 Hash;d32::Pose Pose;ActionState State;};std::vector<Record> History;
            auto Save=[&](){History.push_back({Physics.stateHash(),Physics.pose(Key),*Physics.traversalAction(Key)});};
            bool Good=Apply(Start,Warm+1);if(Good)Save();
            uint64 Attached=0;
            for(uint64 F=Warm+2;Good&&F<=Warm+110;++F){
                const auto S=Step(F,false);Good=Apply(S,F);
                if(!Good){AddInfo(FString::Printf(TEXT("LOWER_DROP_GROUNDED_REFUSE type=%u side=%d frame=%llu status=%d drive=%d clip=%.6f pose=(%.5f,%.5f)"),
                    unsigned(C.ParkourType),Side,(unsigned long long)F,int32(S.status),int32(S.drive.status),S.next.clip.position,P.Center.x,P.Center.z));break;}
                Save();if(!Attached&&S.next.ticket.phase==Phase::Attached)Attached=F;
            }
            const auto End=Physics.pose(Key);const double Error=std::hypot(End.p.x-Hang.x,End.p.z-Hang.z);
            Good=Good&&Attached&&Error<5.;
            if(Good){
                Good=Physics.restore(Warm)&&Apply(Start,Warm+1);
                auto Match=[&](size_t I){const auto Pose=Physics.pose(Key);const auto& R=History[I];
                    return Physics.stateHash()==R.Hash&&Pose.p.x==R.Pose.p.x&&Pose.p.z==R.Pose.p.z&&Pose.v.x==R.Pose.v.x&&Pose.v.z==R.Pose.v.z&&d32::sameAction(*Physics.traversalAction(Key),R.State);};
                if(Good)Good=Match(0);
                for(uint64 I=2;Good&&I<=History.size();++I)Good=Apply(Step(Warm+I,true),Warm+I)&&Match(size_t(I-1));
            }
            AddInfo(FString::Printf(TEXT("LOWER_DROP_GROUNDED type=%u side=%d start=%.3f acquired=%llu error=%.6f frames=%d result=%d"),
                unsigned(C.ParkourType),Side,SelectedTime,(unsigned long long)Attached,Error,int32(History.size()),int32(Good)));
            TestTrue(TEXT("actual physical acquisition and exact replay"),Good);Passed+=int32(Good);
        }
        Pawn->Destroy();
    }
    TestEqual(TEXT("both actual assets and sides at three nonzero starts"),Cases,12);TestEqual(TEXT("native grounded acquisition and replay"),Passed,12);return true;
}
#endif
#if PWGV3_WITH_BOX2D32
// Actual original montage + same production motor function + actual Box2D
// owner. Deliberately isolated: no Blueprint invocation or network request,
// no fake runtime input, no writes to saved assets/field.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040HopMotorTest,"PWGv3.GP040.HopMotor",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040HopMotorTest::RunTest(const FString&){
    struct FStaticProvider final:Provider,ClearanceGeometry {
        Ref SourceRef,TargetRef;
        Anchor SourceAnchor,TargetAnchor;
        Vec2 Center;
        CapsuleProfile Capsule;
        std::vector<Bounds2> Boxes;
        std::vector<CollisionEdge> Edges;
        void Add(Bounds2 B){
            Boxes.push_back(B);
            const Vec2 A=B.min,C=B.max,D{A.x,C.z},E{C.x,A.z};
            Edges.insert(Edges.end(),{{A,E},{E,C},{C,D},{D,A}});
        }
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-400&&B.max.x<=400&&B.min.z>=-500&&B.max.z<=500?
                Availability::Valid:Availability::Unavailable;
        }
        Interior interior(Vec2 P,const View&)const override{
            for(const auto& B:Boxes)if(P.x>B.min.x&&P.x<B.max.x&&P.z>B.min.z&&P.z<B.max.z)return Interior::Solid;
            return Interior::Air;
        }
        const std::vector<CollisionEdge>& edges()const override{return Edges;}
        Evidence resolve(const Ref& R,const View& V)const override{
            if(d32::sameRef(R,SourceRef))return {Availability::Valid,V.tick,V.receipt,SourceAnchor};
            if(d32::sameRef(R,TargetRef))return {Availability::Valid,V.tick,V.receipt,TargetAnchor};
            return {Availability::Invalid,V.tick,V.receipt,{}};
        }
        Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& V)const override{
            auto P=Capsule;P.revision=V.profile;
            return sweepCapsulePath(V,P,{{Center,0},{Center,0}},*this,1).evidence;
        }
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,HopChooser);
    auto* Air=LoadObject<UChooserTable>(nullptr,AirChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Air||!Library||!GIClass){AddError(TEXT("original asset dependencies missing"));return false;}
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    FNativeAstHopChooserInput Hop{0.,0,0};
    TArray<FNativeAstAirCandidate> Candidates,OldCandidates;
    const bool Back=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHopMotorTest"));
    const bool Only57=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HopMotor57"));
    const bool Down=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HopMotorDown"));
    const bool Styles=Only57||FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HopMotorStyles"));
    const bool Far=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HopMotorFar"));
    if(Far&&(Back||Styles))return false;
    if(Down&&(Back||Styles))return false;
    if(Styles&&Back)return false;
    if(Back){
        Table=LoadObject<UChooserTable>(nullptr,BackHopChooser);if(!Table)return false;
        for(uint8 Style:{uint8(0),uint8(1)})for(bool Right:{false,true}){
            TArray<FNativeAstAirCandidate> Rows;const FNativeAstBackHopChooserInput H{Style,Right};
            if(ReadAstCandidatesInWorld(World,Table,Library,Style,nullptr,Rows,nullptr,false,&H)!=EAstAirCapture::Captured)return false;
            for(const auto& R:Rows)if(!Candidates.ContainsByPredicate([&](const auto& X){return X.ParkourType==R.ParkourType;}))Candidates.Add(R);
        }
        if(!TestEqual(TEXT("all real BackHop rows"),Candidates.Num(),4))return false;
    }else if(Down){
        for(uint8 Current:{uint8(0),uint8(1)})for(uint8 Next:{uint8(0),uint8(1)})for(double Angle:{-180.,180.}){
            FNativeAstHopChooserInput H{Angle,Current,Next};TArray<FNativeAstAirCandidate> Rows;
            if(ReadAstCandidatesInWorld(World,Table,Library,Next,nullptr,Rows,&H)!=EAstAirCapture::Captured||Rows.Num()!=1)return false;
            const auto& C=Rows[0];
            if(!nativeDownHopAsset(C.ParkourType)||nativeVerticalHopSourceStyle(C.ParkourType)!=Current||nativeVerticalHopDestinationStyle(C.ParkourType)!=Next)return false;
            Candidates.Add(C);
        }
        if(!TestEqual(TEXT("eight actual downward rows"),Candidates.Num(),8))return false;
    }else if(Styles){
        for(uint8 Current:{uint8(0),uint8(1)})for(uint8 Next:{uint8(0),uint8(1)}){
            if(!Current&&!Next)continue;
            FNativeAstHopChooserInput H{0.,Current,Next};TArray<FNativeAstAirCandidate> Rows;
            if(ReadAstCandidatesInWorld(World,Table,Library,Next,nullptr,Rows,&H)!=EAstAirCapture::Captured)return false;
            for(const auto& C:Rows){
                if(nativeVerticalHopSourceStyle(C.ParkourType)!=Current||nativeVerticalHopDestinationStyle(C.ParkourType)!=Next)return false;
                Candidates.Add(C);
            }
        }
        if(!TestEqual(TEXT("four additional real upward rows"),Candidates.Num(),4))return false;
        if(Only57)Candidates.RemoveAll([](const auto& C){return C.ParkourType!=57;});
    }else if(!TestTrue(TEXT("real braced-up rows"),ReadAstCandidatesInWorld(World,Table,Library,0,nullptr,Candidates,&Hop)==EAstAirCapture::Captured&&Candidates.Num()==2))return false;
    const bool Late=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HopMotorLate"));
    if(Far){if(Late)return false;Candidates.RemoveAll([&](const auto& C){return C.ParkourType!=(Down?40:36);});
        if(!TestEqual(TEXT("representative real far hop row"),Candidates.Num(),1))return false;}
    int32 Cases=0,Passed=0,Denied=0;
    for(const auto& C:Candidates){
        auto* Asset=C.Montage.Get();
        if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();
        if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Pawn=World->SpawnActor<ACharacter>();
        if(!Pawn)return false;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        FNativeAstAirWarpProfile Profile,OldProfile;
        if(ReadAstCandidatesInWorld(World,Air,Library,Back?C.ClimbStyle:uint8(nativeVerticalHopSourceStyle(C.ParkourType)),nullptr,OldCandidates)!=EAstAirCapture::Captured||OldCandidates.Num()!=1||
           !CaptureWarpProfile(Asset,Mesh,nullptr,Profile)||
           !CaptureWarpProfile(OldCandidates[0].Montage.Get(),Mesh,nullptr,OldProfile))return false;
        for(int Side:{-1,1}){
            FNativeAstCatchDefinition Old,Def;
            if(!TestTrue(TEXT("actual immutable hop definitions"),BuildNativeAstCatchDefinition(OldCandidates[0],OldProfile,Back?-Side:Side,30,86,80,Old)&&
               (Back?BuildNativeAstBackHopDefinition(C,Profile,Side,30,86,80,Def):BuildNativeAstHopDefinition(C,Profile,Side,30,86,80,Def))))return false;
            const double Window=Profile.WindowEnd-Profile.WindowStart;
            // Real asset section and immutable warp boundary at the same
            // pre-ACK selection helper used by authority and AP.
            FNativeAstAirSelection Checked;
            const double NearEnd=Profile.WindowEnd-Window*.05;
            const auto SectionAt=[&](double Position){return uint64(Asset->GetSectionIndexFromPosition(float(Position)))+1;};
            using d32::catchmotor::ResolveCatchStart32;
            TestTrue(TEXT("finite near-end clip selection still syntactically valid"),
                ResolveCatchStart32(SectionAt(NearEnd),NearEnd,1.,Def,Checked)&&Checked.StartTime==NearEnd);
            TestFalse(TEXT("at warp end rejected before ACK"),ResolveCatchStart32(SectionAt(Profile.WindowEnd),Profile.WindowEnd,1.,Def,Checked));
            const double Beyond=(Profile.WindowEnd+Profile.Length)*.5;
            TestFalse(TEXT("after warp end rejected before ACK"),ResolveCatchStart32(SectionAt(Beyond),Beyond,1.,Def,Checked));
            TestFalse(TEXT("completed montage rejected"),ResolveCatchStart32(SectionAt(Profile.Length),Profile.Length,1.,Def,Checked));
            TestFalse(TEXT("wrong section rejected"),ResolveCatchStart32(SectionAt(NearEnd)+1,NearEnd,1.,Def,Checked));
            TestFalse(TEXT("wrong rate rejected"),ResolveCatchStart32(SectionAt(NearEnd),NearEnd,2.,Def,Checked));
            TestFalse(TEXT("negative start rejected"),ResolveCatchStart32(1,-.01,1.,Def,Checked));
            TestFalse(TEXT("nonfinite start rejected"),ResolveCatchStart32(1,std::numeric_limits<double>::quiet_NaN(),1.,Def,Checked));
            AddInfo(FString::Printf(TEXT("HOP_START_BOUNDS type=%u side=%d window_end=%.6f checks=8"),unsigned(C.ParkourType),Side,Profile.WindowEnd));
            const TArray<double> Starts=Far?TArray<double>{0.}:Late?TArray<double>{Profile.WindowStart+Window*.25,Profile.WindowStart+Window*.5,
                Profile.WindowStart+Window*.75,Profile.WindowStart+Window*.95}:TArray<double>{0.,Profile.WindowStart*.5,Profile.WindowStart};
            for(double StartTime:Starts){
                ++Cases;
                d32::World Physics(9);
                const d32::Key Lower{9,1},Upper{9,2},Key{9,3};
                const Scope ScopeId{17,9,1,1};
                const Vec2 Hang=Def.Definition.gripOffsets[1];
                const double Rise=Far?128.:100.;
                const Vec2 SourceAnchor=Back?Vec2{Side*200.,0.}:Vec2{0,Down?Rise:-Rise};
                const Vec2 Initial=Old.Definition.gripOffsets[1]+SourceAnchor;
                const bool SourceFree=(Styles||Down)&&nativeVerticalHopSourceStyle(C.ParkourType)==1;
                const bool TargetFree=(Styles||Down)&&nativeVerticalHopDestinationStyle(C.ParkourType)==1;
                const float SourceHalf=SourceFree?15.f:(Down?45.f:105.f),TargetHalf=TargetFree?15.f:(Down?105.f:45.f);
                if(!Physics.box(Lower,Back?d32::XZ{float(Side*240),-155}:d32::XZ{float(-Side*40),float(SourceAnchor.z)-SourceHalf},Back?d32::XZ{40,155}:d32::XZ{40,SourceHalf},0)||
                   !Physics.box(Upper,Back?d32::XZ{float(-Side*40),-155}:d32::XZ{float(-Side*40),-TargetHalf},Back?d32::XZ{40,155}:d32::XZ{40,TargetHalf},0)||
                   !Physics.capsule(Key,{float(Initial.x),float(Initial.z)},30,86,80)||!Physics.setPawn(Key))return false;
                FStaticProvider Provider;
                const double Left=Side>0?-80.:0.,Right=Side>0?0.:80.;
                if(Back){Provider.Add({{std::min(Side*200.,Side*280.),-310.},{std::max(Side*200.,Side*280.),0.}});
                    Provider.Add({{Left,-310.},{Right,0.}});}
                else {Provider.Add({{Left,SourceAnchor.z-2.*SourceHalf},{Right,SourceAnchor.z}});Provider.Add({{Left,-2.*TargetHalf},{Right,0.}});}
                Provider.Capsule={Def.Definition.profile,30,86,.01};
                Provider.Center=Initial;
                Provider.SourceRef={Source::Terrain,1,1,1,77};
                Provider.TargetRef={Source::Terrain,1,1,2,77};
                Provider.SourceAnchor={SourceAnchor.x,SourceAnchor.z,0,1,0,0};Provider.TargetAnchor={0,0,0,1,0,0};
                Plan Previous;Previous.scope=ScopeId;Previous.sequence=17;Previous.startTick=50;Previous.expiresTick=400;
                Previous.profile=Old.Definition.profile;Previous.targets[0]=Provider.SourceRef;Previous.required=Old.Required;Previous.grips=Old.Grips;
                ClipSample PreviousClip;PreviousClip.scope=ScopeId;PreviousClip.action=17;PreviousClip.asset=Old.Definition.asset;
                PreviousClip.assetRevision=Old.Definition.assetRevision;PreviousClip.section=1;PreviousClip.simTick=100;
                PreviousClip.position=Old.Definition.length;PreviousClip.length=Old.Definition.length;
                ActionState Held{{Previous,Phase::Attached,100,bit(Role::Front),true},Old.Definition,PreviousClip,false};
                if(!Physics.seedTraversalAction(Key,Held,100)||!Physics.capture())return false;
                Plan Next=Previous;Next.sequence=19;Next.predecessor=17;Next.startTick=101;Next.expiresTick=401;
                Next.profile=Def.Definition.profile;Next.targets[0]=Provider.TargetRef;Next.targets[3]=Provider.SourceRef;
                Next.required=Def.Required;Next.grips=Def.Grips;
                FNativeAstAirSelection Selection;
                if(!ResolveCatchStart32(SectionAt(StartTime),StartTime,1.,Def,Selection))return false;
                ClipSample Clip;
                const View FirstView{ScopeId,101,Next.profile,77,true};
                if(!d32::permitsBracedHopSuccessor(Held,Next,Def.Definition,101)||
                   !MakeAcceptedAstAirClip(Selection,Def.Definition,Asset,Next,FirstView,Clip))return false;
                auto Start=beginAction(Next,Def.Definition,Clip,FirstView,Provider);
                auto* BB=NewObject<UMoverBlackboard>();
                FSimulationTickParams AdmissionParams;
                AdmissionParams.TimeStep.ServerFrame=150;AdmissionParams.TimeStep.BaseSimTimeMs=1600;
                AdmissionParams.TimeStep.StepMs=16;
                auto Clear=[&](Vec2 From,Vec2 To){
                    return sweepCapsulePath(FirstView,Provider.Capsule,{{From,0},{To,0}},Provider,1).evidence.status==Availability::Valid;
                };
                auto Blocked=Provider;Blocked.Add({{Initial.x-1,Initial.z-1},{Initial.x+1,Initial.z+1}});
                const auto HashBefore=Physics.stateHash();
                const bool Witness=d32::catchmotor::HopRootWitness32(Start,Def,Physics.pose(Key),FirstView,AdmissionParams,Asset,*BB,Hang,Clear);
                TestTrue(TEXT("occupied corridor denies actual admission witness"),
                    !d32::catchmotor::HopRootWitness32(Start,Def,Physics.pose(Key),FirstView,AdmissionParams,Asset,*BB,Hang,
                        [&](Vec2 From,Vec2 To){return sweepCapsulePath(FirstView,Blocked.Capsule,{{From,0},{To,0}},Blocked,1).evidence.status==Availability::Valid;}));
                TestTrue(TEXT("witness cannot mutate solver or old grip"),Physics.stateHash()==HashBefore&&d32::sameAction(*Physics.traversalAction(Key),Held));
                if(!Witness){
                    ++Denied;
                    AddInfo(FString::Printf(TEXT("HOP_MOTOR_ADMISSION_DENY type=%u side=%d start=%.6f window_end=%.6f old_retained=1"),
                        unsigned(C.ParkourType),Side,StartTime,Profile.WindowEnd));
                    TestTrue(TEXT("early previously validated start must remain admitted"),Late);
                    continue;
                }
                auto Apply=[&](const ActionStep& Step,uint64 Frame){
                    if(Step.status!=ActionStatus::Ready||Step.recover||Step.drive.status!=DriveStatus::Ready)return false;
                    const View V{ScopeId,100+Frame,Next.profile,77,true};
                    const auto P=Physics.pose(Key);
                    const Vec2 Center{P.p.x,P.p.z};
                    const auto End=d32::catchmotor::CatchStepDestination32(Step.drive.command,Hang,Center);
                    if(sweepCapsulePath(V,Provider.Capsule,{{Center,0},{End,0}},Provider,1).evidence.status!=Availability::Valid)return false;
                    const auto Local=d32::cm(b2Body_GetLocalPoint(Physics.nativeBody(Upper),d32::meters({0,0})));
                    d32::AcceptedTraversalFrame Accepted{Step.next,d32::NativeTraversalDrive{Step.drive.command,Upper,Local}};
                    if(!d32::validAcceptedTraversal(Accepted,Key,V.tick))return false;
                    d32::Command Cmd;Cmd.type=d32::Command::Traversal;Cmd.key=Key;Cmd.domainTick=V.tick;
                    Cmd.action=Accepted.state;Cmd.traversal=*Accepted.drive;Cmd.traversal.command.tick=Frame;
                    return Physics.step(Frame,{Cmd})&&Physics.capture()&&!Physics.traversalGripLost(Key)&&
                        Physics.freshPair(Key,Lower)>=-.05f&&Physics.freshPair(Key,Upper)>=-.05f;
                };
                auto Step=[&](uint64 Frame,bool Replay){
                    const auto P=Physics.pose(Key);
                    Provider.Center={P.p.x,P.p.z};
                    const View V{ScopeId,100+Frame,Next.profile,77,true};
                    FSimulationTickParams Params;
                    Params.TimeStep.ServerFrame=int32(V.tick+49);Params.TimeStep.BaseSimTimeMs=int32((V.tick-1)*16);
                    Params.TimeStep.StepMs=16;Params.TimeStep.bIsResimulating=Replay;
                    return d32::catchmotor::ContinueCatch32(*Physics.traversalAction(Key),Def,P,Hang,V,Provider,Params,Asset,*BB);
                };
                bool Good=Apply(Start,1);
                struct FRecord{uint64 Hash;d32::Pose Pose;ActionState Action;};
                std::vector<FRecord> History;
                auto Record=[&](){History.push_back({Physics.stateHash(),Physics.pose(Key),*Physics.traversalAction(Key)});};
                if(Good)Record();
                uint64 Attached=0,Frame=2;
                for(;Good&&Frame<=110;++Frame){
                    const auto S=Step(Frame,false);
                    Good=Apply(S,Frame);
                    if(!Good){
                        AddError(FString::Printf(TEXT("HOP_MOTOR_REFUSE type=%u side=%d start=%.6f frame=%llu status=%d drive=%d clip=%.6f pose=(%.3f,%.3f)"),
                            unsigned(C.ParkourType),Side,StartTime,(unsigned long long)Frame,int32(S.status),int32(S.drive.status),S.next.clip.position,
                            Provider.Center.x,Provider.Center.z));break;
                    }
                    Record();
                    if(!Attached&&S.next.ticket.phase==Phase::Attached)Attached=Frame;
                }
                const auto End=Physics.pose(Key);const double Error=std::hypot(End.p.x-Hang.x,End.p.z-Hang.z);
                Good=Good&&Attached&&Error<5.;
                // Replay from exact old held state; rebuild root commands
                // using saved native state, never re-run chooser/PoseSearch.
                Good=Good&&Physics.restore(0)&&d32::sameAction(*Physics.traversalAction(Key),Held)&&Apply(Start,1);
                auto Match=[&](size_t I){
                    const auto P=Physics.pose(Key);const auto& R=History[I];
                    return Physics.stateHash()==R.Hash&&P.p.x==R.Pose.p.x&&P.p.z==R.Pose.p.z&&P.v.x==R.Pose.v.x&&P.v.z==R.Pose.v.z&&
                        d32::sameAction(*Physics.traversalAction(Key),R.Action);
                };
                if(Good)Good=Match(0);
                for(uint64 I=2;Good&&I<=History.size();++I)Good=Apply(Step(I,true),I)&&Match(size_t(I-1));
                AddInfo(FString::Printf(TEXT("HOP_MOTOR type=%u side=%d start=%.6f window_start=%.6f acquired=%llu error=%.6f frames=%d result=%d"),
                    unsigned(C.ParkourType),Side,StartTime,Profile.WindowStart,(unsigned long long)Attached,Error,int32(History.size()),int32(Good)));
                TestTrue(TEXT("actual native motor reaches target and replays exactly"),Good);
                Passed+=int32(Good);
            }
        }
        Pawn->Destroy();
    }
    AddInfo(FString::Printf(TEXT("HOP_MOTOR summary cases=%d passed=%d denied=%d late=%d far=%d down=%d"),Cases,Passed,Denied,int32(Late),int32(Far),int32(Down)));
    TestEqual(TEXT("all original profiles and sampled start times"),Cases,Candidates.Num()*2*(Far?1:Late?4:3));
    TestEqual(TEXT("every admitted case passed motor and exact replay"),Passed+Denied,Cases);
    TestTrue(TEXT("nonempty admitted motor coverage"),Passed>0);
    return true;
}
#endif
// Exact real attached chooser inventory. This test is intentionally
// isolated from physics: it establishes the actual multi-window/terminal
// requirements before the existing NP action owner can admit a transition.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040HangChooserTest,"PWGv3.GP040.HangChooser",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040HangChooserTest::RunTest(const FString&){
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    auto* Result=LoadObject<UScriptStruct>(nullptr,TEXT("/AST_ParkourSystem/Blueprints/S_ParkourCheckResult.S_ParkourCheckResult"));
    if(!TestNotNull(TEXT("original attached chooser"),Table)||!TestNotNull(TEXT("actual AST library"),Library)||
       !TestNotNull(TEXT("actual game instance"),GIClass)||!TestNotNull(TEXT("original result schema"),Result))return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("isolated world"),World))return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    uint8 InState=0,OutState=0;
    if(!TestTrue(TEXT("actual authored result state literals"),
       NamedEnumByte(Result,TEXT("InState"),TEXT("NewEnumerator5"),InState)&&
       NamedEnumByte(Result,TEXT("OutState"),TEXT("NewEnumerator0"),OutState)))return false;
    int32 Captured=0,Empty=0,Rejected=0;
    TSet<uint8> Seen;
    for(double Height:{130.,165.,210.,250.})for(double Depth:{50.,80.,150.})for(uint8 Style:{uint8(0),uint8(1)}){
        FNativeAstGroundChooserInput G;G.bFromHang=true;G.WallHeight=Height;G.WallDepth=Depth;
        G.LedgeType=Depth>60?2:1;G.VaultHeight=G.LedgeType==1?210.:0.;G.NextClimbStyle=Style;
        TArray<FNativeAstAirCandidate> Candidates;
        const auto Status=ReadAstCandidatesInWorld(World,Table,Library,Style,&G,Candidates);
        if(Status==EAstAirCapture::NoChoice){++Empty;continue;}
        if(Status!=EAstAirCapture::Captured){++Rejected;continue;}
        ++Captured;
        FString Types;
        for(const auto& C:Candidates){
            auto* M=C.Montage.Get();
            TestTrue(TEXT("original attached result states"),M&&C.InState==InState&&C.OutState==OutState);
            if(!M)continue;
            Types+=FString::Printf(TEXT("%u,"),unsigned(C.ParkourType));
            if(Seen.Contains(C.ParkourType))continue;
            Seen.Add(C.ParkourType);
            auto* MeshAsset=M->GetPreviewMesh();
            if(!MeshAsset&&M->GetSkeleton())MeshAsset=M->GetSkeleton()->GetPreviewMesh(true);
            if(!TestNotNull(TEXT("actual attached montage mesh"),MeshAsset))return false;
            auto* Pawn=World->SpawnActor<ACharacter>();
            if(!TestNotNull(TEXT("reference pawn"),Pawn))return false;
            auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
            Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
            FNativeAstAirWarpProfile Profile;
            if(!TestTrue(TEXT("original attached warp profile supported"),CaptureWarpProfile(M,Mesh,nullptr,Profile)))return false;
            for(int Side:{-1,1}){
                FNativeAstCatchDefinition Def,Again;
                if(!TestTrue(TEXT("actual attached terminal definition"),BuildNativeAstHangUpDefinition(C,Profile,Side,30,86,80,Def)))continue;
                TestTrue(TEXT("stable immutable attached definition"),BuildNativeAstHangUpDefinition(C,Profile,Side,30,86,80,Again)&&
                    Def.Definition.revision==Again.Definition.revision&&Def.Definition.assetRevision==Again.Definition.assetRevision);
                TestTrue(TEXT("no hang grip during terminal action"),Def.Grips==std::array<uint8_t,PhaseCount>{0,0,0,0}&&
                    Def.Definition.modes[0]==DriveMode::Supported&&Def.Definition.modes[3]==DriveMode::Supported);
                // Actual original prior air-catch definition supplies the
                // initial hang geometry. Test the same runtime evaluator
                // from every contiguous 60Hz sample, then exact replay.
                TArray<FNativeAstAirCandidate> OldCandidates;
                auto* Air=LoadObject<UChooserTable>(nullptr,AirChooser);
                if(!TestTrue(TEXT("actual prior hang catalogue"),ReadAstCandidatesInWorld(World,Air,Library,Style,nullptr,OldCandidates)==EAstAirCapture::Captured&&OldCandidates.Num()==1))return false;
                FNativeAstAirWarpProfile OldProfile;
                FNativeAstCatchDefinition Old;
                if(!TestTrue(TEXT("original previous attached definition"),CaptureWarpProfile(OldCandidates[0].Montage.Get(),Mesh,nullptr,OldProfile)&&
                    BuildNativeAstCatchDefinition(OldCandidates[0],OldProfile,Side,30,86,80,Old)))return false;
                FVector Pos(Old.Definition.gripOffsets[1].x,0,Old.Definition.gripOffsets[1].z);
                const FVector Initial=Pos;
                const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
                Scope S{1,2,3,4};Plan Plan;Plan.scope=S;Plan.sequence=2;Plan.profile=Def.Definition.profile;
                Plan.startTick=100;Plan.expiresTick=400;Plan.targets[0]={Source::Terrain,1,1,1,77};Plan.required=Def.Required;
                auto* BB=NewObject<UMoverBlackboard>();
                int32 Evaluated=0;double MaxLateral=0,MaxSpeed=0;
                for(float F=0;F<Profile.Length;){
                    const float To=FMath::Min(float(Profile.Length),F+1.f/60.f);if(To<=F)break;
                    const uint64 Tick=100+uint64(Evaluated);
                    View V{S,Tick,Plan.profile,77,true};
                    Decision D;D.next={Plan,Phase::Approach,Tick,0,true};D.outcome=Outcome::Proceed;D.resolved=1;
                    D.anchors[0]={0,0,0,1,0,0};
                    FMoverTickStartData Start;auto& Sync=Start.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
                    Sync.SetTransforms_WorldSpace(Pos,Facing.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
                    FMoverTimeStep Time;Time.ServerFrame=int32(Tick+50);Time.BaseSimTimeMs=int32(Tick*16);Time.StepMs=16;
                    const FHistoricalWarpClock Clock{Tick,Time.ServerFrame,double(Time.BaseSimTimeMs),16,1./60};
                    TArray<FWarpBinding> Bindings{{TEXT("FrontLedge"),Role::Front,Facing,Profile.FrontWarpOffset}};
                    const auto Step=EvaluateNativeAstAirRootStep(M,F,To,D,V,Clock,Start,Time,FVector::ZeroVector,Def.Warp,Bindings,*BB);
                    if(!TestTrue(TEXT("actual planar authored interval evaluated"),Step.Status==ERootStep::Evaluated)){
                        AddError(FString::Printf(TEXT("HANG_ROOT_REFUSE type=%u side=%d from=%.6f to=%.6f status=%d pos=%s"),unsigned(C.ParkourType),Side,F,To,int32(Step.Status),*Pos.ToString()));break;
                    }
                    Time.bIsResimulating=true;
                    const auto Replay=EvaluateNativeAstAirRootStep(M,F,To,D,V,Clock,Start,Time,FVector::ZeroVector,Def.Warp,Bindings,*BB);
                    TestTrue(TEXT("exact authored replay"),Replay.Status==Step.Status&&Replay.Velocity.x==Step.Velocity.x&&Replay.Velocity.z==Step.Velocity.z);
                    Pos+=FVector(Step.Velocity.x/60,0,Step.Velocity.z/60);
                    MaxLateral=FMath::Max(MaxLateral,FMath::Abs(Step.DiscardedLateralCm));
                    MaxSpeed=FMath::Max(MaxSpeed,std::hypot(Step.Velocity.x,Step.Velocity.z));
                    ++Evaluated;F=To;
                }
                const auto End=Def.Definition.gripOffsets[3];
                const double Error=std::hypot(Pos.X-End.x,Pos.Z-End.z);
                AddInfo(FString::Printf(TEXT("HANG_ROOT type=%u side=%d intervals=%d initial=%s end=%s error=%.6f max_lateral=%.6f max_speed=%.3f"),
                    unsigned(C.ParkourType),Side,Evaluated,*Initial.ToString(),*Pos.ToString(),Error,MaxLateral,MaxSpeed));
                TestTrue(TEXT("all original intervals evaluated"),Evaluated>=int32(Profile.Length*60)-1);
                TestTrue(TEXT("planar terminal is near original projected endpoint"),Error<5.0&&Pos.Y==0);
                AddInfo(FString::Printf(TEXT("HANG_DEFINITION type=%u side=%d id=%llu revision=%llu window=(%.3f,%.3f) terminal=(%.3f,%.3f)"),
                    unsigned(C.ParkourType),Side,Def.Definition.id,Def.Definition.revision,
                    Def.Definition.gripOffsets[0].x,Def.Definition.gripOffsets[0].z,
                    Def.Definition.gripOffsets[3].x,Def.Definition.gripOffsets[3].z));
            }
            Pawn->Destroy();
            TArray<FMotionWarpingWindowData> Windows;
            UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(M,Windows);
            AddInfo(FString::Printf(TEXT("HANG_PROFILE type=%u asset=%s len=%.6f rate=%.6f in=%u out=%u windows=%d"),
                unsigned(C.ParkourType),*M->GetPathName(),M->GetPlayLength(),M->RateScale,unsigned(C.InState),unsigned(C.OutState),Windows.Num()));
            for(const auto& W:Windows){
                const auto* Mod=W.AnimNotify?Cast<URootMotionModifier_SkewWarp>(W.AnimNotify->RootMotionModifier):nullptr;
                AddInfo(FString::Printf(TEXT("HANG_WINDOW type=%u from=%.6f to=%.6f target=%s bone=%s feet=%d provider=%d translation=%d rotation=%d ignore_z=%d subtract=%d"),
                    unsigned(C.ParkourType),W.StartTime,W.EndTime,Mod?*Mod->WarpTargetName.ToString():TEXT("unsupported"),
                    Mod?*Mod->WarpPointAnimBoneName.ToString():TEXT("none"),int32(Mod&&Mod->bWarpToFeetLocation),
                    Mod?int32(Mod->WarpPointAnimProvider):-1,int32(Mod&&Mod->bWarpTranslation),
                    int32(Mod&&Mod->bWarpRotation),int32(Mod&&Mod->bIgnoreZAxis),int32(Mod&&Mod->bSubtractRemainingRootMotion)));
            }
        }
        AddInfo(FString::Printf(TEXT("HANG_CHOOSER h=%.0f d=%.0f ledge=%u style=%u rows=%d types=%s"),
            Height,Depth,unsigned(G.LedgeType),unsigned(Style),Candidates.Num(),*Types));
    }
    AddInfo(FString::Printf(TEXT("HANG_CHOOSER summary captured=%d empty=%d rejected=%d types=%d"),Captured,Empty,Rejected,Seen.Num()));
    TestTrue(TEXT("actual attached selector yielded original montages"),Captured>0);
    TestEqual(TEXT("no schema refusal for valid attached vectors"),Rejected,0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040GroundCatchProfileTest,"PWGv3.GP040.GroundCatchProfile",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040GroundCatchProfileTest::RunTest(const FString&){
    // Exercise actual selected assets; do not assume GroundCatch shares
    // the airborne Catch warp contract or substitute a montage.
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!TestNotNull(TEXT("original chooser"),Table)||!TestNotNull(TEXT("actual AST library"),Library)||
       !TestNotNull(TEXT("actual game instance class"),GIClass))return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("isolated world"),World))return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);
    World->SetGameInstance(GI);
    int32 Compatible=0;
    for(uint8 Style:{uint8(0),uint8(1)}){
        FNativeAstGroundChooserInput G;
        G.WallHeight=210;G.WallDepth=50;G.VaultHeight=300;G.CharacterMovementSpeed=250;
        G.NextClimbStyle=Style;G.LedgeType=2;
        TArray<FNativeAstAirCandidate> Candidates;
        const auto Status=ReadAstCandidatesInWorld(World,Table,Library,Style,&G,Candidates);
        if(!TestTrue(TEXT("actual high ground catch row"),Status==EAstAirCapture::Captured&&Candidates.Num()==1))return false;
        const auto& C=Candidates[0];
        auto* Asset=C.Montage.Get();
        if(!TestTrue(TEXT("actual selected ground catch identity"),IsValid(Asset)&&C.ParkourType==(Style?4:2)&&C.InState==4&&C.OutState==3))return false;
        AddInfo(FString::Printf(TEXT("GROUND_CATCH_PROFILE type=%u asset=%s len=%.6f rate=%.6f"),
            unsigned(C.ParkourType),*Asset->GetPathName(),Asset->GetPlayLength(),Asset->RateScale));
        TArray<FMotionWarpingWindowData> Windows;
        UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(Asset,Windows);
        for(const auto& W:Windows){
            const auto* M=W.AnimNotify?Cast<URootMotionModifier_SkewWarp>(W.AnimNotify->RootMotionModifier):nullptr;
            AddInfo(FString::Printf(TEXT("GROUND_CATCH_WINDOW type=%u from=%.6f to=%.6f target=%s bone=%s feet=%d translation=%d rotation=%d ignore_z=%d subtract=%d"),
                unsigned(C.ParkourType),W.StartTime,W.EndTime,M?*M->WarpTargetName.ToString():TEXT("unsupported"),
                M?*M->WarpPointAnimBoneName.ToString():TEXT("none"),int32(M&&M->bWarpToFeetLocation),
                int32(M&&M->bWarpTranslation),int32(M&&M->bWarpRotation),int32(M&&M->bIgnoreZAxis),int32(M&&M->bSubtractRemainingRootMotion)));
        }
        auto* MeshAsset=Asset->GetPreviewMesh();
        if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!TestNotNull(TEXT("actual montage compatible mesh"),MeshAsset))return false;
        auto* Pawn=World->SpawnActor<ACharacter>();
        if(!TestNotNull(TEXT("transient reference pawn"),Pawn))return false;
        auto* Mesh=Pawn->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        FNativeAstAirWarpProfile Profile;
        const bool Ok=CaptureWarpProfile(Asset,Mesh,nullptr,Profile);
        AddInfo(FString::Printf(TEXT("GROUND_CATCH_PROFILE result type=%u compatible=%d windows=%d root=%s"),
            unsigned(C.ParkourType),int32(Ok),Windows.Num(),*Profile.RootRelativeToAttach.ToString()));
        if(Ok){
            ++Compatible;
            FNativeAstCatchDefinition Wrong;
            TestFalse(TEXT("air-only builder refuses ground asset"),BuildNativeAstCatchDefinition(C,Profile,-1,30,86,80,Wrong));
            for(int Side:{-1,1}){
                FNativeAstCatchDefinition Def,Again;
                const bool Built=BuildNativeAstGroundCatchDefinition(C,Profile,Side,30,86,80,Def);
                TestTrue(TEXT("actual authored ground definition"),Built);
                if(Built){
                    TestTrue(TEXT("distinct grounded identity"),Def.Definition.id==uint64(C.ParkourType)*2+uint64(Side>0));
                    TestTrue(TEXT("deterministic actual asset revision"),BuildNativeAstGroundCatchDefinition(C,Profile,Side,30,86,80,Again)&&
                        Def.Definition.revision==Again.Definition.revision&&Def.Definition.assetRevision==Again.Definition.assetRevision);
                    TestTrue(TEXT("physical scope remains supported-to-grip"),Def.Definition.modes[0]==DriveMode::Supported&&Def.Definition.modes[1]==DriveMode::Grip&&
                        Def.Required[0]==bit(Role::Front)&&Def.Grips[1]==bit(Role::Front));
                    AddInfo(FString::Printf(TEXT("GROUND_CATCH_DEFINITION type=%u side=%d id=%llu assetrev=%llu dx=%.4f dz=%.4f"),
                        unsigned(C.ParkourType),Side,(unsigned long long)Def.Definition.id,(unsigned long long)Def.Definition.assetRevision,
                        Def.Definition.gripOffsets[1].x,Def.Definition.gripOffsets[1].z));
                }
            }
        }
        Pawn->Destroy();
    }
    AddInfo(FString::Printf(TEXT("GROUND_CATCH_PROFILE summary compatible=%d/2"),Compatible));
    // A negative is meaningful evidence and deliberately not counted as
    // compatibility PASS. The actual contract is required before reuse.
    TestEqual(TEXT("both actual ground variants fit existing single-window contract"),Compatible,2);
    return true;
}
}
#endif

#if WITH_DEV_AUTOMATION_TESTS && PWGV3_WITH_BOX2D32 && WITH_EDITOR
// New CP134 seam test, not a repeat of CP130. Actual local authored asset
// plus two admitted native capsules and canonical terrain/seed. No gameplay
// registration or RPC: validates the same offer/start functions planned for
// authority and AP, and explicitly checks that proofs do not step the solver.
namespace pwg::traversal {
namespace vault_owner_test {
namespace F=pwg::field;namespace A=F::a2;namespace J=pwg::j1;namespace D=d32;
namespace C=D::terrain::j3;namespace W=D::wire;namespace TW=C::traversalwire;
struct VaultOwnerBatch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
 using R=A::J1RenderOwner;
 uint64_t count=0;
 J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
 R::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<VaultOwnerBatch>()};}
 J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
 J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++count;return J::Code::Ok;}
 J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
 J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
 J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
static std::optional<TerrainTargetDescriptor> exactFront(const BoundFieldTraversal& frame,Vec2 point,int side){
    const auto& b=frame.lease();std::optional<TerrainTargetDescriptor> found;
    for(size_t i=0;i<b->source->owners.size();++i){
        const auto& o=b->source->owners[i];const auto c=b->finalRoot->derived(o.key);
        if(!c)return {};
        for(size_t k=0;k<c->runs.size();++k)for(double u:{0.,1.}){
            const Ref r{Source::Terrain,uint64_t(i+1),o.owner.revision,uint64_t(k+1),frame.view().receipt,u};
            const auto d=frame.describe(r);if(!d)return {};
            if(vaultOutwardSide(*d)!=side)continue;
            const auto e=frame.resolve(*d);
            if(e.status!=Availability::Valid)return {};
            if(e.anchor.x==point.x&&e.anchor.z==point.z){if(found)return {};found=*d;}
        }
    }
    return found;
}

}
// CP257: bridge the read-only local graph to the original 78/79 montage
// full-root witness on admitted J1 terrain and an actual native pawn.
// No gameplay input injection, new runtime owner, or asset writes.
// CP269: execute the new shared VerticalStart owner on actual native terrain.
// An isolated catalogue fixture, not a synthetic CheckParkour/MP acceptance.
static bool RunVerticalStartOwner(FAutomationTestBase& Test,bool Far,int SuccessStyle=-1,bool ActualRunFreeFixture=false){
    using namespace vault_owner_test;
    namespace N=F::traversal32;namespace O=d32::verticalowner;
#define VERTICAL_OWNER_CHECK(x) do{if(!Test.TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    VERTICAL_OWNER_CHECK(!ActualRunFreeFixture||(Far&&SuccessStyle==1));
    auto* Table=LoadObject<UChooserTable>(nullptr,VerticalChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    VERTICAL_OWNER_CHECK(Table&&Library&&GIClass);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);VERTICAL_OWNER_CHECK(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    FNativeAstVerticalChooserInput V;V.bFar=Far;
    TArray<FNativeAstAirCandidate> rows;
    VERTICAL_OWNER_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,0,nullptr,rows,nullptr,false,nullptr,&V)==EAstAirCapture::Captured&&rows.Num()==1);
    auto* Asset=rows[0].Montage.Get();VERTICAL_OWNER_CHECK(Asset&&rows[0].ParkourType==(Far?84:85));
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    VERTICAL_OWNER_CHECK(MeshAsset);
    auto* Actor=Scene->SpawnActor<ACharacter>();VERTICAL_OWNER_CHECK(Actor);
    auto* Mesh=Actor->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    FNativeAstAirWarpProfile warp;VERTICAL_OWNER_CHECK(CaptureWarpProfile(Asset,Mesh,nullptr,warp));
    FNativeAstAirCandidate SuccessRow;FNativeAstAirWarpProfile SuccessWarp;
    if(SuccessStyle>=0){
        auto* SuccessTable=LoadObject<UChooserTable>(nullptr,VerticalSuccessChooser);
        FNativeAstVerticalChooserInput In;In.bSuccess=true;In.DestinationStyle=uint8(SuccessStyle);
        TArray<FNativeAstAirCandidate> Candidates;
        VERTICAL_OWNER_CHECK(SuccessTable&&ReadAstCandidatesInWorld(Scene,SuccessTable,Library,In.DestinationStyle,nullptr,
            Candidates,nullptr,false,nullptr,&In)==EAstAirCapture::Captured&&Candidates.Num()==1);
        SuccessRow=Candidates[0];
        VERTICAL_OWNER_CHECK(SuccessRow.ParkourType==86+SuccessStyle&&CaptureWarpProfile(SuccessRow.Montage.Get(),Mesh,nullptr,SuccessWarp));
    }
    unsigned passed=0;
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(int side:{-1,1}){
        FNativeAstCatchDefinition def;
        VERTICAL_OWNER_CHECK(BuildNativeAstVerticalStartDefinition(rows[0],warp,side,30,86,80,def)&&def.VerticalStart);
        FNativeAstCatchDefinition SuccessDef;
        if(SuccessStyle>=0){
            VERTICAL_OWNER_CHECK(BuildNativeAstVerticalSuccessDefinition(SuccessRow,SuccessWarp,side,30,86,80,SuccessDef)&&SuccessDef.VerticalSuccess);
            VERTICAL_OWNER_CHECK(warp.VerticalCheckAttachZ);
        }
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
        const auto active=A::scaledfixture::SelectFixture(cfg,resolution);VERTICAL_OWNER_CHECK(active);
        auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        VERTICAL_OWNER_CHECK(reg);
        const int cm=int(cfg.cellCmNumerator);
        // Fixture geometry is chosen once from the previous proven peak
        // and the actual authored attach height. The runtime still must
        // discover its canonical target at the real completed notify.
        // CP15 proved the existing live Free fixture's Far ingress
        // geometry and native 375 gait through the unmodified lead.
        // This distinct owner test must now prove the actual root tail
        // and notify/terminal grip at those measured parameters.
        const int Upper=ActualRunFreeFixture?270:SuccessStyle<0?600:int(std::round(((Far?138.:180.)+warp.VerticalCheckAttachZ.value_or(0.)+200.)/10.))*10;
        const int BaseTop=SuccessStyle==1?Upper-100:Upper;
        const int Mid=ActualRunFreeFixture?-side*310:0;
        const int Left=Mid-100,Right=Mid+100,Face=Mid+side*100;
        Test.AddInfo(FString::Printf(TEXT("VERTICAL_SUCCESS_FIXTURE type=%u style=%d upper=%d base=%d attach_offset=%.5f"),
            unsigned(def.Definition.asset),SuccessStyle,Upper,BaseTop,warp.VerticalCheckAttachZ.value_or(0.)));
        F::Chunks chunks;
        for(auto k:active->resident()){
            std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
            for(int z=0;z<cfg.side;++z)for(int x=0;x<cfg.side;++x){
                const int wx=int(k.x)*1280+x*cm,wz=int(k.z)*1280+z*cm;
                const int LipInset=Far&&SuccessStyle==1?20:0;
                const bool baseWall=wx>=Left&&wx<Right&&wz>=30&&wz<BaseTop;
                const bool freeLip=SuccessStyle==1&&wx>=Left+LipInset&&wx<Right-LipInset&&wz>=Upper-30&&wz<Upper;
                cells[size_t(z)*cfg.side+x]=ActualRunFreeFixture?
                    (wz<30?(k.x<0?7:42):((baseWall||freeLip)?7:0)):
                    ((baseWall||freeLip||(wz>=20&&wz<30))?7:0);
            }
            auto ch=F::Chunk::create({k,1,1},cfg.side,std::move(cells),*reg);VERTICAL_OWNER_CHECK(ch);
            chunks.emplace(k,std::move(ch));
        }
        VERTICAL_OWNER_CHECK(chunks.size()==16);
        std::thread task;
        auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
        ON_SCOPE_EXIT {if(task.joinable())task.join();};
        VERTICAL_OWNER_CHECK(owner);auto initial=owner->diagnosticRoot();
        D::World world(9);D::Key p1{9,1},p2{9,2};
        VERTICAL_OWNER_CHECK(world.capsule(p1,{float(ActualRunFreeFixture?Face+side*600:side*(Far?550:180)),126},30,86,80)&&
            world.capsule(p2,{float(-side*(ActualRunFreeFixture?800:180)),126},30,86,80));
        VERTICAL_OWNER_CHECK(world.setPawn(p1)&&world.setPawn(p2));
        D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
        auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
        D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
            [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
            A::scaledfixture::FixtureLimits(*active),*active);
        const J::Origin origin{{0,0},1,2};
        VERTICAL_OWNER_CHECK(runtime.begin(9,1,origin));task.join();VERTICAL_OWNER_CHECK(runtime.pump()==J::Code::Ok);
        VERTICAL_OWNER_CHECK(runtime.initialReady()&&runtime.attach(clock));
        std::vector<D::Event> events;auto first=runtime.step(clock.nextNative(),events);
        VERTICAL_OWNER_CHECK(first.stepped&&first.committed&&runtime.healthy()&&runtime.pump()==J::Code::Ok);
        auto bundle=runtime.bundle();VERTICAL_OWNER_CHECK(bundle&&runtime.interactive());const auto b=bundle->bound;
        auto advance=[&](const D::Input& input){
            if(clock.submit(clock.nextNative(),input)!=D::SubmitResult::Accepted)return false;
            const auto next=runtime.step(clock.nextNative(),events);if(!next.stepped||!runtime.healthy())return false;
            const auto poll=runtime.pump();
            return (poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady)&&runtime.interactive()&&runtime.bundle()->bound==b;
        };
        for(unsigned i=0;i<60;++i)VERTICAL_OWNER_CHECK(advance({p1,0,0,false}));
        const float Speed=ActualRunFreeFixture?375.f:300.f;
        const double RequestGap=ActualRunFreeFixture?320.:265.;
        const D::Input lead{p1,Far?-side*Speed:0.f,0,Far};
        // Historical 300 gait unchanged. For the distinct CP15 live
        // Free geometry use the proven 375-gait window instead. Neither
        // the 30-tick ACK lead nor exact Far/Near recheck is bypassed.
        if(Far){
            for(unsigned i=0;i<180&&side*(world.pose(p1).p.x-Face)>RequestGap;++i)
                VERTICAL_OWNER_CHECK(advance(lead));
            VERTICAL_OWNER_CHECK(std::abs(world.pose(p1).v.x+side*Speed)<5.);
            if(ActualRunFreeFixture)VERTICAL_OWNER_CHECK(side*(world.pose(p1).p.x-Face)>=310.&&side*(world.pose(p1).p.x-Face)<=320.);
        }
        const Scope scope{17,9,1,1};const CapsuleProfile cap{def.Definition.profile,30,86,.01};
        const FeatureCoverage coverage{{-900,-300},{900,650}};
        auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
        auto field=[&](){return N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,materials);};
        auto receipt=[&]()->std::optional<W::Packet>{D::topology::Registry registry;registry.bodies={p1,p2};
            for(const auto& item:clock.lastUsed()){
                const auto& input=item.input;
                if(input.pawn!=p1&&input.pawn!=p2)return {};
                registry.members.push_back({input.pawn==p1?1u:2u,1,input.pawn,0,input,world.tick()});
            }
            if(registry.members.size()!=2)return {};
            return runtime.capture(std::move(registry),1,W::TraversalReceipt::Version1);};
        auto binding=[&](D::Key k){return world.bindingValid(k);};
        auto current=field();auto packet=receipt();VERTICAL_OWNER_CHECK(current.field&&packet);
        auto inv=N::movingFrame(current,packet->seed,p1,coverage,{},true,binding);VERTICAL_OWNER_CHECK(inv);
        const auto source=world.pose(p1);const auto wall=O::probe(current,*inv,packet->seed,p1,world.ground(p1),source,cap,side);
        Test.AddInfo(FString::Printf(TEXT("VERTICAL_OWNER_PROBE resolution=%u side=%d x=%.5f z=%.5f ground=%llu ok=%d"),
            resolution,side,double(source.p.x),double(source.p.z),(unsigned long long)world.ground(p1).support.id,int(bool(wall))));
        VERTICAL_OWNER_CHECK(wall&&wall->wall&&wall->far==Far);
        O::Offer offer;offer.scope=scope;offer.sequence=1;offer.start=world.tick()+NativeAstGroundOfferLeadTicks;offer.expires=offer.start+300;
        offer.definition=def.Definition.id;offer.definitionRevision=def.Definition.revision;offer.asset=def.Definition.asset;
        offer.assetRevision=def.Definition.assetRevision;offer.profile=def.Definition.profile;offer.targets[0]=*wall->wall;
        const double selected=def.VerticalStart->BranchStart+.002;
        offer.initial=C::TerrainStartClip{uint32(Asset->GetSectionIndexFromPosition(float(selected))+1),selected,1.};
        // Fixture-selected authentic clip, not evidence of live PoseSearch.
        auto* scratch=NewObject<UMoverBlackboard>();
        while(world.tick()+1<offer.start)VERTICAL_OWNER_CHECK(advance(lead));
        const auto atStart=world.pose(p1);
        Test.AddInfo(FString::Printf(TEXT("VERTICAL_OWNER_LEAD type=%u resolution=%u side=%d request_gap=%.5f start_gap=%.5f vx=%.5f"),
            unsigned(offer.asset),resolution,side,side*(source.p.x-Face),side*(atStart.p.x-Face),double(atStart.v.x)));
        VERTICAL_OWNER_CHECK((side*(atStart.p.x-Face)>100.)==Far);
        if(ActualRunFreeFixture)VERTICAL_OWNER_CHECK(std::abs(atStart.v.x+side*Speed)<5.);
        double peak=source.p.z;bool ended=false,held=false;unsigned intervals=0;
        std::optional<O::Offer> successor;
        const CapsuleProfile successCap{SuccessDef.Definition.profile,30,86,.01};
        const auto closure=C::GeometryClosure::deriveVerified(b,*active);VERTICAL_OWNER_CHECK(closure);
        for(;intervals<299&&!ended&&!held;++intervals){
            current=field();packet=receipt();VERTICAL_OWNER_CHECK(current.field&&packet);
            inv=N::movingFrame(current,packet->seed,p1,coverage,{},true,binding);VERTICAL_OWNER_CHECK(inv);
            const auto old=world.traversalAction(p1);
            FSimulationTickParams params;params.TimeStep.ServerFrame=int32(world.tick()+49);
            params.TimeStep.BaseSimTimeMs=int32((world.tick()-1)*16);params.TimeStep.StepMs=16;
            const auto before=world.stateHash();
            if(SuccessStyle>=0&&old&&!successor&&O::checkCrossedNow(def,*old)){
                const auto pose=world.pose(p1);const Vec2 center{pose.p.x,pose.p.z};
                const auto sf=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,successCap,coverage,materials);
                VERTICAL_OWNER_CHECK(sf.field);
                const LedgeProfile lp{{successCap.revision,1,1.,0,.99,{0,1}},successCap,
                    std::abs(SuccessDef.Definition.gripOffsets[1].x),-SuccessDef.Definition.gripOffsets[1].z,side};
                const double attach=center.z+*warp.VerticalCheckAttachZ;
                const auto candidates=sf.field->verticalSuccessLedges(lp,*offer.targets[0],center,attach,SuccessStyle);
                Test.AddInfo(FString::Printf(TEXT("VERTICAL_SUCCESS_CHECK style=%d profile=%u side=%d clip=%.5f x=%.5f z=%.5f attach=%.5f count=%d status=%d"),
                    SuccessStyle,resolution,side,old->clip.position,center.x,center.z,attach,int32(candidates.targets.size()),int32(candidates.status)));
                VERTICAL_OWNER_CHECK(candidates.status==LedgeStatus::Ready&&!candidates.targets.empty());
                const auto& target=candidates.targets.front();
                VERTICAL_OWNER_CHECK(O::successTarget(*sf.field,*offer.targets[0],target.descriptor,successCap,SuccessDef));
                O::Offer next;next.scope=scope;next.sequence=2;next.predecessor=1;
                next.start=world.tick()+O::SuccessLeadTicks;next.expires=next.start+300;
                next.definition=SuccessDef.Definition.id;next.definitionRevision=SuccessDef.Definition.revision;next.asset=SuccessDef.Definition.asset;
                next.assetRevision=SuccessDef.Definition.assetRevision;next.profile=SuccessDef.Definition.profile;
                next.targets[0]=target.descriptor;next.targets[unsigned(Role::Support)]=offer.targets[0];
                const double at=SuccessDef.VerticalSuccess->BranchStart+.002;
                next.initial=C::TerrainStartClip{uint32(SuccessRow.Montage->GetSectionIndexFromPosition(float(at))+1),at,1.};
                const auto bytes=TW::encode(next);VERTICAL_OWNER_CHECK(bytes);
                successor=TW::decode(*bytes);VERTICAL_OWNER_CHECK(successor&&TW::encode(*successor)==bytes);
                const auto priorBound=C::bindTerrainAction(offer,def.Definition,def.Required,def.Grips,*closure);
                const auto nextBound=C::bindTerrainAction(*successor,SuccessDef.Definition,SuccessDef.Required,SuccessDef.Grips,*closure);
                VERTICAL_OWNER_CHECK(priorBound&&nextBound&&D::compatibleVerticalSuccessPlans(priorBound->plan,priorBound->definition,nextBound->plan,nextBound->definition));
                auto wrong=*successor;wrong.predecessor=0;VERTICAL_OWNER_CHECK(!TW::encode(wrong));
                VERTICAL_OWNER_CHECK(world.stateHash()==before);
            }
            std::optional<O::Prepared> step;
            if(successor&&world.tick()+1>=successor->start){
                VERTICAL_OWNER_CHECK(old);
                const auto sf=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,successCap,coverage,materials);
                const auto si=N::movingFrame(sf,packet->seed,p1,coverage,{},true,binding);
                VERTICAL_OWNER_CHECK(sf.field&&si);
                step=O::prepareSuccess(SuccessDef,*successor,sf,*si,packet->seed,p1,world.ground(p1),successCap,*old,
                    world.tick()+1==successor->start?&def:nullptr,params,*scratch,binding);
                if(!step)Test.AddInfo(FString::Printf(TEXT("VERTICAL_SUCCESS_DENY style=%d profile=%u side=%d tick=%u clip=%.5f x=%.5f z=%.5f phase=%d ground=%d"),
                    SuccessStyle,resolution,side,intervals,old->clip.position,double(world.pose(p1).p.x),double(world.pose(p1).p.z),int32(old->ticket.phase),int(bool(world.ground(p1).support.id))));
            }else step=O::prepare(def,offer,current,*inv,packet->seed,p1,world.ground(p1),cap,old?&*old:nullptr,params,*scratch,binding);
            if(!step)Test.AddInfo(FString::Printf(TEXT("VERTICAL_OWNER_DENY resolution=%u side=%d tick=%u clip=%.5f x=%.5f z=%.5f"),
                resolution,side,intervals,old?old->clip.position:-1.,double(world.pose(p1).p.x),double(world.pose(p1).p.z)));
            VERTICAL_OWNER_CHECK(step&&world.stateHash()==before&&(SuccessStyle>=0||!step->step.next.ticket.held));
            D::AcceptedTraversalFrame accepted{step->step.next,{}};
            if(step->step.status==ActionStatus::Ready){
                const auto body=world.nativeBody(step->wall);
                VERTICAL_OWNER_CHECK(b2Body_IsValid(body)&&b2Body_GetType(body)==b2_staticBody);
                const auto local=D::cm(b2Body_GetLocalPoint(body,D::meters({float(step->anchor.x),float(step->anchor.z)})));
                accepted.drive=D::NativeTraversalDrive{step->step.drive.command,step->wall,local};
            }else ended=step->step.status==ActionStatus::Ended&&step->step.decision.outcome==Outcome::Complete;
            VERTICAL_OWNER_CHECK(D::validAcceptedTraversal(accepted,p1,world.tick()+1)&&advance({p1,0,0,false,accepted}));
            peak=std::max(peak,double(world.pose(p1).p.z));
            if(successor){
                const auto state=world.traversalAction(p1);
                held=state&&state->ticket.plan.sequence==2&&state->ticket.phase==Phase::Attached&&state->ticket.held==bit(Role::Front)&&
                    !world.traversalGripLost(p1)&&state->clip.position>=SuccessDef.Definition.length;
            }
        }
        if(SuccessStyle>=0){
            Test.AddInfo(FString::Printf(TEXT("VERTICAL_SUCCESS_FINAL style=%d profile=%u side=%d intervals=%u held=%d peak=%.5f"),
                SuccessStyle,resolution,side,intervals,int(held),peak));
            VERTICAL_OWNER_CHECK(successor&&held);++passed;continue;
        }
        for(unsigned i=0;i<120&&!world.ground(p1).support.id;++i)VERTICAL_OWNER_CHECK(advance({p1,0,0,false}));
        Test.AddInfo(FString::Printf(TEXT("VERTICAL_OWNER_FINAL resolution=%u side=%d intervals=%u rise=%.5f ended=%d grounded=%d"),
            resolution,side,intervals,peak-source.p.z,int(ended),int(bool(world.ground(p1).support.id))));
        VERTICAL_OWNER_CHECK(ended&&peak>source.p.z+20.&&world.ground(p1).support.id);
        ++passed;
    }
    Test.TestEqual(Far?TEXT("Far moving vertical start, native return, both profiles and sides"):TEXT("Near vertical start, native return, both profiles and sides"),passed,4u);
#undef VERTICAL_OWNER_CHECK
    return passed==4;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VerticalStartOwner,"PWGv3.GP040.VerticalStartOwner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VerticalStartOwner::RunTest(const FString&){return RunVerticalStartOwner(*this,false);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VerticalFarOwner,"PWGv3.GP040.VerticalFarOwner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VerticalFarOwner::RunTest(const FString&){return RunVerticalStartOwner(*this,true);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VerticalSuccessOwner,"PWGv3.GP040.VerticalSuccessOwner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VerticalSuccessOwner::RunTest(const FString&){return RunVerticalStartOwner(*this,false,0)&&RunVerticalStartOwner(*this,false,1);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VerticalFreeSuccessOwner,"PWGv3.GP040.VerticalFreeSuccessOwner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VerticalFreeSuccessOwner::RunTest(const FString&){return RunVerticalStartOwner(*this,false,1);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VerticalFarSuccessOwner,"PWGv3.GP040.VerticalFarSuccessOwner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VerticalFarSuccessOwner::RunTest(const FString&){
    const bool Braced=RunVerticalStartOwner(*this,true,0);
    const bool Free=RunVerticalStartOwner(*this,true,1);
    return Braced&&Free;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VerticalFarActualRunFreeOwner,"PWGv3.GP040.VerticalFarActualRunFreeOwner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VerticalFarActualRunFreeOwner::RunTest(const FString&){
    return RunVerticalStartOwner(*this,true,1,true);
}
// CP858: same existing native LowerDrop graph/root seam, using only the actual
// possessed original compact pawn's active dimensions, adapter and selector.
// This diagnostic makes no offer, starts no live action, changes no roster,
// and never installs a second owner in the original gameplay world.
bool ObserveNativeCompactDropGraph(APawn& Source){
    using namespace vault_owner_test;
    namespace N=F::traversal32;
#define CG(x) do{if(!(x)){UE_LOG(LogTemp,Display,TEXT("GP040_COMPACT_GRAPH_DENY check=%s line=%d"),TEXT(#x),__LINE__);return false;}}while(false)
    CG(IsInGameThread()&&Source.HasAuthority()&&Source.IsLocallyControlled()&&Source.HasActorBegunPlay());
    const auto* capSource=Source.FindComponentByClass<UCapsuleComponent>();
    const auto* mover=Source.FindComponentByClass<UCharacterMoverComponent>();
    const auto* common=mover?mover->FindSharedSettings<UCommonLegacyMovementSettings>():nullptr;
    const auto* stance=mover?mover->FindSharedSettings<UStanceSettings>():nullptr;
    const auto* sync=mover?mover->GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
    auto* warpComponent=Source.FindComponentByClass<UMotionWarpingComponent>();
    auto* adapter=warpComponent?warpComponent->GetOwnerAdapter():nullptr;
    auto* mesh=adapter?adapter->GetMesh():nullptr;
    CG(capSource&&mover&&common&&stance&&sync&&adapter&&mesh&&Ready(mesh->GetAnimInstance()));
    CG(mover->GetCrouchIntent()&&mover->IsCrouching()&&mover->GetHandleStanceChanges());
    const double r=capSource->GetScaledCapsuleRadius(),h=capSource->GetScaledCapsuleHalfHeight();
    CG(r>0&&h>=r&&FMath::IsNearlyEqual(h,double(stance->CrouchHalfHeight*capSource->GetShapeScale()),.01)&&
        FMath::IsNearlyEqual(double(common->MaxSpeed),double(stance->CrouchingMaxSpeed),.01)&&
        FMath::IsNearlyEqual(double(common->Acceleration),double(stance->CrouchingMaxAcceleration),.01));
    const auto origin3=sync->GetLocation_WorldSpace();
    const auto facing=sync->GetOrientation_WorldSpace().Vector();
    CG(FMath::Abs(facing.Z)<.01&&Source.GetActorLocation().Equals(origin3,.1)&&sync->GetVelocity_WorldSpace().IsNearlyZero(1.));
    const auto forward=facing.GetSafeNormal2D();CG(!forward.IsNearlyZero());
    const auto adapterOffset=adapter->GetBaseVisualTranslationOffset();
    const auto adapterRot=adapter->GetBaseVisualRotationOffset();
    // Same native Braced fixture as DropGraphOwnerSeam: a deep continuous
    // solid column. The original catalogue row is only enumeration.
    constexpr int side=1;constexpr uint8 style=0;constexpr double mass=80.;
    auto* table=LoadObject<UChooserTable>(nullptr,LowerDropChooser);
    auto* library=LoadObject<UClass>(nullptr,LibraryClass);CG(table&&library);
    TArray<FNativeAstAirCandidate> rows;
    CG(ReadAstCandidatesInWorld(Source.GetWorld(),table,library,style,nullptr,rows,nullptr,true)==EAstAirCapture::Captured&&rows.Num()==1);
    auto* asset=rows[0].Montage.Get();CG(asset&&rows[0].ParkourType==78);
    FNativeAstAirWarpProfile warp;CG(CaptureWarpProfile(asset,mesh,adapter,warp));
    CG(warp.VisualRelative.GetLocation().Equals(adapterOffset,.00001)&&warp.VisualRelative.GetRotation().Equals(adapterRot,.00001));
    FNativeAstCatchDefinition def;
    CG(BuildNativeAstLowerDropDefinition(rows[0],warp,side,r,h,mass,def));
    FTransform initialPose;CG(NativeAstLowerDropPoseAt(asset,def.Warp,side,0.,initialPose));
    const CapsuleProfile cap{def.Definition.profile,r,h,.01};
    const auto row=ledgeCapabilityForShape(def.Definition,cap,def.Required,def.Grips,side,style,def.RadiusCm,def.HalfHeightCm);CG(row);
    unsigned settled=0,accepted=0,refused=0;
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)}){
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
        const auto active=A::scaledfixture::SelectFixture(cfg,resolution);CG(active);
        const auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CG(reg);
        const int cm=int(cfg.cellCmNumerator);F::Chunks chunks;
        for(auto k:active->resident()){
            std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
            for(int z=0;z<cfg.side;++z)for(int x=0;x<cfg.side;++x){
                const int wx=int(k.x)*1280+x*cm,wz=int(k.z)*1280+z*cm;
                const bool platform=((wx>=-330&&wx<-130)||(wx>=130&&wx<330))&&wz>=30&&wz<240;
                cells[size_t(z)*cfg.side+x]=(platform||(wz>=20&&wz<30))?7:0;
            }
            auto ch=F::Chunk::create({k,1,1},cfg.side,std::move(cells),*reg);CG(ch);chunks.emplace(k,std::move(ch));
        }
        CG(chunks.size()==16);
        std::thread task;
        auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
        ON_SCOPE_EXIT {if(task.joinable())task.join();};CG(owner);auto initial=owner->diagnosticRoot();
        D::World world(9);const D::Key p1{9,1},p2{9,2};
        const auto loc=initialPose.GetLocation();
        CG(world.capsule(p1,{float(330.+loc.X),float(240.+h+10.)},float(r),float(h),float(mass))&&
           world.capsule(p2,{-230.f,float(240.+h+10.)},float(r),float(h),float(mass)));
        CG(double(b2Body_ComputeBounds(world.nativeBody(p1)).lowerBound.y)*100.>240.&&
           world.setPawn(p1)&&world.setPawn(p2));
        D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
        auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
        D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
            [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
            A::scaledfixture::FixtureLimits(*active),*active);
        const J::Origin origin{{0,0},1,2};
        CG(runtime.begin(9,1,origin));task.join();CG(runtime.pump()==J::Code::Ok&&runtime.initialReady()&&runtime.attach(clock));
        std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);
        CG(step.stepped&&step.committed&&runtime.healthy()&&runtime.pump()==J::Code::Ok);
        const auto bundle=runtime.bundle();CG(bundle&&runtime.interactive());const auto b=bundle->bound;
        for(int i=0;i<60;++i){const auto next=runtime.step(clock.nextNative(),events);CG(next.stepped&&runtime.healthy());
            const auto poll=runtime.pump();CG(poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady);}
        CG(runtime.bundle()->bound==b);
        const auto frame=world.tick(),before=world.stateHash();
        const Scope scope{17,9,1,1};const FeatureCoverage coverage{{-900,-300},{900,650}};
        auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
        const N::FrameRequest request{b,N::stampOf(b),frame};
        const auto current=N::hostField(request,runtime,p1,scope,cap,coverage,materials);CG(current.field);
        const auto front=exactFront(*current.field,{330.,240.},side);CG(front);
        const auto ground=world.ground(p1);const auto pose=world.pose(p1);
        const Vec2 center{pose.p.x,pose.p.z};const auto native=N::hostFieldSupport(*current.field,*front,runtime);
        CG(native&&ground.support==*native&&ground.nz>=.9f&&std::hypot(pose.v.x,pose.v.z)<=20.);
        auto support=*front;const auto t=encodeParameter((330.-center.x)/200.);CG(t);support.parameter=*t;
        D::topology::Registry ledger;ledger.bodies={p1,p2};ledger.terrain=*runtime.nativeCommittedKeys();
        for(const auto& u:clock.lastUsed())ledger.members.push_back({u.input.pawn==p1?1u:2u,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):frame});
        const auto packet=runtime.capture(ledger,1);const auto closure=C::GeometryClosure::deriveVerified(b,*active);
        CG(packet&&closure&&closure->matches(*packet));
        const C::Roster roster{{{1,1,p1,float(r),float(h),float(mass)},{2,1,p2,float(r),float(h),float(mass)}}};
        CG(C::matchesRoster(packet->seed,roster,1));
        const auto replica=D::topology::FrozenDomain::fromAuthority(packet->seed);CG(replica);
        auto hostBinding=[&](D::Key k){return world.bindingValid(k);};
        auto apBinding=[&](D::Key k){return replica->binding(k);};
        const auto remote=N::seedField(request,b,replica->receipt(),p1,scope,cap,coverage,materials,apBinding);CG(remote.field);
        CG(N::seedFieldSupport(*remote.field,*front,replica->receipt(),apBinding)==native);
        CG(std::hypot(remote.capsuleCenter.x-center.x,remote.capsuleCenter.z-center.z)<.001);
        const auto graph=LocalDropGraph::build(*current.field,*row,{{support,center}});
        const auto apGraph=LocalDropGraph::build(*remote.field,*row,{{support,remote.capsuleCenter}});
        CG(graph&&apGraph&&graph->nodes().size()==apGraph->nodes().size()&&graph->edges().size()==apGraph->edges().size());
        const auto geometry=lowerDropGeometry(*current.field,*row,center,ground.point.z);
        const auto apGeometry=lowerDropGeometry(*remote.field,*row,remote.capsuleCenter,ground.point.z);
        CG(geometry.status==apGeometry.status);
        if(geometry.status==Availability::Removed){
            CG(graph->edges().empty()&&graph->nodes().size()==1);
            ++refused;++settled;
            UE_LOG(LogTemp,Display,TEXT("GP040_COMPACT_GRAPH_RESULT resolution=%u outcome=geometry_refusal asset=78 profile=%llu half=%.6f host_ap=1"),unsigned(resolution),(unsigned long long)cap.revision,h);
            continue;
        }
        CG(geometry.status==Availability::Valid&&geometry.target&&apGeometry.target&&
            exactTerrainTarget(geometry.target->descriptor,apGeometry.target->descriptor)&&
            graph->edges().size()==1&&graph->nodes().size()==2&&
            lowerDropTargetGeometry(*current.field,*row,*front,center,ground.point.z));
        const auto target=geometry.target->anchor;
        // Exact fixture-relative ledge in the original pawn's actual
        // horizontal facing frame. Never reposition or resize that pawn.
        const FVector location=origin3+forward*(target.x-center.x)+FVector(0,0,target.z-center.z);
        FNativeAstAirSelection selection;
        const auto status=CaptureNativeAstLowerDropSelection(Source,location,forward,style,selection);
        UE_LOG(LogTemp,Display,TEXT("GP040_COMPACT_GRAPH_SELECT resolution=%u status=%d type=%u section=%llu pose=%.17g rate=%.9f offset_x=%.6f offset_z=%.6f profile=%llu"),
            unsigned(resolution),int32(status),unsigned(selection.ParkourType),(unsigned long long)selection.Section,selection.StartTime,selection.Rate,
            target.x-center.x,target.z-center.z,(unsigned long long)cap.revision);
        if(status==EAstAirCapture::NoChoice||status==EAstAirCapture::NoPose){
            ++refused;++settled;
            UE_LOG(LogTemp,Display,TEXT("GP040_COMPACT_GRAPH_RESULT resolution=%u outcome=original_selector_refusal asset=78 profile=%llu half=%.6f host_ap=1"),unsigned(resolution),(unsigned long long)cap.revision,h);
            continue;
        }
        CG(status==EAstAirCapture::Captured&&selection.Montage==asset&&selection.ParkourType==78);
        const auto hostInv=N::movingFrame(current,packet->seed,p1,coverage,{},true,hostBinding);
        const auto apInv=N::movingFrame(remote,replica->receipt(),p1,coverage,{},true,apBinding);
        CG(hostInv&&apInv&&hostInv->obstacles.size()==1&&apInv->obstacles.size()==1);
        auto prove=[&](const auto& g,const auto& f,const auto& inv,const Vec2 sourceCenter){
            auto clear=[&](Vec2 from,Vec2 to){return inv.sweepFrozenCapsulePair(cap,from,to)==Availability::Valid;};
            auto witness=[&](const LedgeCapability&,const StandSample&,const LedgeTarget& goal,const BoundFieldTraversal& field){
                const auto& view=field.view();
                IndexedProvider provider(field.geometry().features(),[&](const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& v){
                    return Clearance{clear(sourceCenter,sourceCenter)?Availability::Valid:Availability::Removed,v.tick,v.receipt};});
                Plan plan;plan.scope=scope;plan.sequence=1;plan.startTick=view.tick;plan.expiresTick=view.tick+300;
                plan.profile=cap.revision;plan.targets[0]=goal.ref;plan.required=def.Required;plan.grips=def.Grips;
                ClipSample clip;if(!MakeAcceptedAstAirClip(selection,def.Definition,asset,plan,view,clip))return Availability::Invalid;
                const auto start=beginAction(plan,def.Definition,clip,view,provider);
                auto* bb=NewObject<UMoverBlackboard>();
                FSimulationTickParams params;params.TimeStep.ServerFrame=int32(view.tick+49);
                params.TimeStep.BaseSimTimeMs=int32((view.tick-1)*16);params.TimeStep.StepMs=16;
                return d32::catchmotor::LowerDropRootWitness32(start,def,pose,view,params,asset,*bb,
                    {goal.anchor.x,goal.anchor.z},field.geometry(),clear)?Availability::Valid:Availability::Removed;
            };
            return g.revalidate(0,*f.field,{support,sourceCenter},witness);
        };
        const auto hostProof=prove(*graph,current,*hostInv,center);
        const auto apProof=prove(*apGraph,remote,*apInv,remote.capsuleCenter);
        CG(hostProof==apProof&&(hostProof==Availability::Valid||hostProof==Availability::Removed));
        CG(world.stateHash()==before&&world.tick()==frame&&runtime.bundle()->bound==b&&
            Source.GetActorLocation().Equals(origin3,.1)&&mover->IsCrouching()&&capSource->GetScaledCapsuleHalfHeight()==h&&adapter->GetBaseVisualTranslationOffset().Equals(adapterOffset,.00001));
        ++settled;if(hostProof==Availability::Valid)++accepted;else ++refused;
        UE_LOG(LogTemp,Display,TEXT("GP040_COMPACT_GRAPH_RESULT resolution=%u outcome=%s asset=78 profile=%llu radius=%.6f half=%.6f speed=%.6f accel=%.6f nodes=2 edges=1 deps=%llu host_ap=1"),
            unsigned(resolution),hostProof==Availability::Valid?TEXT("root_valid"):TEXT("root_refusal"),(unsigned long long)cap.revision,r,h,double(common->MaxSpeed),double(common->Acceleration),(unsigned long long)graph->edges()[0].dependencies.size());
    }
    UE_LOG(LogTemp,Display,TEXT("GP040_COMPACT_GRAPH_TOTAL settled=%u accepted=%u refused=%u source_only=1 native_live=0"),settled,accepted,refused);
#undef CG
    return settled==2;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040DropGraphOwnerSeam,"PWGv3.GP040.DropGraphOwnerSeam",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040DropGraphOwnerSeam::RunTest(const FString&){
    using namespace vault_owner_test;
    namespace N=F::traversal32;
#define DROP_GRAPH_CHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* Table=LoadObject<UChooserTable>(nullptr,LowerDropChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    DROP_GRAPH_CHECK(Table&&Library&&GIClass);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);DROP_GRAPH_CHECK(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    int32 Passed=0;
    for(uint8 style:{uint8(0),uint8(1)}){
        TArray<FNativeAstAirCandidate> rows;
        DROP_GRAPH_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,style,nullptr,rows,nullptr,true)==EAstAirCapture::Captured&&rows.Num()==1);
        auto* Asset=rows[0].Montage.Get();DROP_GRAPH_CHECK(Asset&&rows[0].ParkourType==78+style);
        auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        DROP_GRAPH_CHECK(MeshAsset);
        auto* Actor=Scene->SpawnActor<ACharacter>();DROP_GRAPH_CHECK(Actor);
        auto* Mesh=Actor->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        FNativeAstAirWarpProfile warp;DROP_GRAPH_CHECK(CaptureWarpProfile(Asset,Mesh,nullptr,warp));
        std::array<FNativeAstCatchDefinition,2> defs;
        std::array<FTransform,2> initialPose;
        for(int i=0;i<2;++i){
            const int side=i?1:-1;
            DROP_GRAPH_CHECK(BuildNativeAstLowerDropDefinition(rows[0],warp,side,30,86,80,defs[i]));
            DROP_GRAPH_CHECK(NativeAstLowerDropPoseAt(Asset,defs[i].Warp,side,0.,initialPose[i]));
        }
        for(uint16_t resolution:{uint16_t(128),uint16_t(256)}){
            F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
            auto active=A::scaledfixture::SelectFixture(cfg,resolution);DROP_GRAPH_CHECK(active);
            auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
            DROP_GRAPH_CHECK(reg);
            const int cm=int(cfg.cellCmNumerator),bottom=style?220:30;
            F::Chunks chunks;
            for(auto k:active->resident()){
                std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
                for(int z=0;z<cfg.side;++z)for(int x=0;x<cfg.side;++x){
                    const int wx=int(k.x)*1280+x*cm,wz=int(k.z)*1280+z*cm;
                    const bool platform=((wx>=-330&&wx<-130)||(wx>=130&&wx<330))&&wz>=bottom&&wz<240;
                    cells[size_t(z)*cfg.side+x]=(platform||(wz>=20&&wz<30))?7:0;
                }
                auto ch=F::Chunk::create({k,1,1},cfg.side,std::move(cells),*reg);DROP_GRAPH_CHECK(ch);
                chunks.emplace(k,std::move(ch));
            }
            DROP_GRAPH_CHECK(chunks.size()==16);
            std::thread task;
            auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
            ON_SCOPE_EXIT {if(task.joinable())task.join();};
            DROP_GRAPH_CHECK(owner);auto initial=owner->diagnosticRoot();
            D::World world(9);D::Key p1{9,1},p2{9,2};
            // The first-install guard uses the full native body AABB,
            // not the authored montage start. Start the isolated fixture
            // safely above the surface and let the existing solver settle.
            // Neither the runtime guard nor the full root witness changes.
            auto at=[&](int i){const auto& loc=initialPose[i].GetLocation();return D::XZ{float((i?330.:-330.)+loc.X),float(240.+86.+10.)};};
            DROP_GRAPH_CHECK(world.capsule(p1,at(0),30,86,80)&&world.capsule(p2,at(1),30,86,80));
            for(int i=0;i<2;++i){
                const auto k=i?p2:p1;const auto aabb=b2Body_ComputeBounds(world.nativeBody(k));
                AddInfo(FString::Printf(TEXT("DROP_GRAPH_INITIAL profile=%u style=%u side=%d authored_z=%.6f aabb_min_z=%.6f"),
                    unsigned(resolution),unsigned(style),i?1:-1,initialPose[i].GetLocation().Z+240.,double(aabb.lowerBound.y)*100.));
                DROP_GRAPH_CHECK(double(aabb.lowerBound.y)*100.>240.);
            }
            DROP_GRAPH_CHECK(world.setPawn(p1)&&world.setPawn(p2));
            D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
            auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
            D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
                [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
                A::scaledfixture::FixtureLimits(*active),*active);
            const J::Origin origin{{0,0},1,2};
            DROP_GRAPH_CHECK(runtime.begin(9,1,origin));task.join();DROP_GRAPH_CHECK(runtime.pump()==J::Code::Ok);
            DROP_GRAPH_CHECK(runtime.initialReady()&&runtime.attach(clock));
            std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);
            const auto renderPoll=step.committed?runtime.pump():J::Code::NotReady;
            AddInfo(FString::Printf(TEXT("DROP_GRAPH_INITIAL_COMMIT profile=%u style=%u code=%d stepped=%d committed=%d healthy=%d render=%d"),
                unsigned(resolution),unsigned(style),int32(step.code),int32(step.stepped),int32(step.committed),int32(runtime.healthy()),int32(renderPoll)));
            DROP_GRAPH_CHECK(step.stepped&&step.committed&&runtime.healthy()&&renderPoll==J::Code::Ok);
            auto bundle=runtime.bundle();DROP_GRAPH_CHECK(bundle&&runtime.interactive());
            const auto b=bundle->bound;
            for(int i=0;i<60;++i){
                auto next=runtime.step(clock.nextNative(),events);DROP_GRAPH_CHECK(next.stepped&&runtime.healthy());
                const auto poll=runtime.pump();DROP_GRAPH_CHECK(poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady);
            }
            DROP_GRAPH_CHECK(runtime.bundle()->bound==b);
            const FeatureCoverage coverage{{-900,-300},{900,650}};
            auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
            for(int i=0;i<2;++i){
                const int side=i?1:-1;const auto pawn=i?p2:p1;const uint64_t player=uint64_t(i+1);
                const auto& def=defs[i];
                const CapsuleProfile cap{def.Definition.profile,def.RadiusCm,def.HalfHeightCm,.01};
                const auto row=ledgeCapabilityForShape(def.Definition,cap,def.Required,def.Grips,side,style,def.RadiusCm,def.HalfHeightCm);
                DROP_GRAPH_CHECK(row);
                const Scope scope{17,9,player,1};
                const auto current=N::hostField({b,N::stampOf(b),world.tick()},runtime,pawn,scope,cap,coverage,materials);
                DROP_GRAPH_CHECK(current.field);
                const auto front=exactFront(*current.field,{side*330.,240.},side);DROP_GRAPH_CHECK(front);
                const auto ground=world.ground(pawn);const auto pose=world.pose(pawn);
                const Vec2 center{pose.p.x,pose.p.z};
                const auto native=N::hostFieldSupport(*current.field,*front,runtime);
                DROP_GRAPH_CHECK(native&&ground.support==*native&&ground.nz>=.9f&&std::hypot(pose.v.x,pose.v.z)<=20.);
                auto support=*front;const auto t=encodeParameter(side>0?(330.-center.x)/200.:(-130.-center.x)/200.);
                DROP_GRAPH_CHECK(t);support.parameter=*t;
                const auto graph=LocalDropGraph::build(*current.field,*row,{{support,center}});
                AddInfo(FString::Printf(TEXT("DROP_GRAPH_BUILD profile=%u side=%d style=%u center=(%.6f,%.6f) ok=%d edges=%llu"),
                    unsigned(resolution),side,unsigned(style),center.x,center.z,int(graph.has_value()),
                    (unsigned long long)(graph?graph->edges().size():0)));
                DROP_GRAPH_CHECK(graph&&graph->edges().size()==1&&graph->nodes().size()==2);
                DROP_GRAPH_CHECK(lowerDropTargetGeometry(*current.field,*row,*front,center,ground.point.z));
                D::topology::Registry ledger;ledger.bodies={p1,p2};ledger.terrain=*runtime.nativeCommittedKeys();
                for(const auto& u:clock.lastUsed()){
                    const auto id=u.input.pawn==p1?uint64_t(1):uint64_t(2);
                    ledger.members.push_back({id,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
                }
                const auto packet=runtime.capture(ledger,player);DROP_GRAPH_CHECK(packet);
                const auto inv=N::movingFrame(current,packet->seed,pawn,coverage,{},true,[&](D::Key k){return world.bindingValid(k);});
                DROP_GRAPH_CHECK(inv&&inv->obstacles.size()==1);
                const auto before=world.stateHash();
                const auto& view=current.field->view();
                auto clear=[&](Vec2 from,Vec2 to){return inv->sweepFrozenCapsulePair(cap,from,to)==Availability::Valid;};
                // Read-only proof using a selected fixture start, NOT a
                // live PoseSearch result or a network-approved offer.
                auto witness=[&](const LedgeCapability&,const StandSample&,const LedgeTarget& target,const BoundFieldTraversal& frame){
                    IndexedProvider provider(frame.geometry().features(),[&](const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& v){
                        return Clearance{clear(center,center)?Availability::Valid:Availability::Removed,v.tick,v.receipt};
                    });
                    Plan plan;plan.scope=scope;plan.sequence=1;plan.startTick=view.tick;plan.expiresTick=view.tick+300;
                    plan.profile=cap.revision;plan.targets[0]=target.ref;plan.required=def.Required;plan.grips=def.Grips;
                    constexpr double selected=.06666666666666667;
                    FNativeAstAirSelection selection;
                    if(!d32::catchmotor::ResolveCatchStart32(uint64(Asset->GetSectionIndexFromPosition(float(selected)))+1,selected,1.,def,selection))return Availability::Invalid;
                    ClipSample clip;if(!MakeAcceptedAstAirClip(selection,def.Definition,Asset,plan,view,clip))return Availability::Invalid;
                    const auto start=beginAction(plan,def.Definition,clip,view,provider);
                    auto* bb=NewObject<UMoverBlackboard>();
                    FSimulationTickParams params;params.TimeStep.ServerFrame=int32(view.tick+49);
                    params.TimeStep.BaseSimTimeMs=int32((view.tick-1)*16);params.TimeStep.StepMs=16;
                    return d32::catchmotor::LowerDropRootWitness32(start,def,pose,view,params,Asset,*bb,
                        {target.anchor.x,target.anchor.z},frame.geometry(),clear)?Availability::Valid:Availability::Removed;
                };
                DROP_GRAPH_CHECK(graph->revalidate(0,*current.field,{support,center},witness)==Availability::Valid);
                DROP_GRAPH_CHECK(world.stateHash()==before&&runtime.bundle()->bound==b&&world.tick()==view.tick);
                ++Passed;
                AddInfo(FString::Printf(TEXT("DROP_GRAPH_ACTUAL_ROOT profile=%u style=%u side=%d asset=%llu profile_revision=%llu PASS"),
                    unsigned(resolution),unsigned(style),side,(unsigned long long)def.Definition.asset,(unsigned long long)cap.revision));
            }
        }
        Actor->Destroy();
    }
    TestEqual(TEXT("Both actual Lower Drop rows, both sides and resolutions"),Passed,8);
#undef DROP_GRAPH_CHECK
    return Passed==8;
}
// CP648: same-area canonical density comparison, actual authored Lower Drop
// capability, native support and read-only local graph. No gameplay or GPU claim.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040LocalGraphCost,"PWGv3.GP040.C19.LocalGraphCost",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040LocalGraphCost::RunTest(const FString&){
    using namespace vault_owner_test;
    namespace N=F::traversal32;
#define COST_CHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* Table=LoadObject<UChooserTable>(nullptr,LowerDropChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    COST_CHECK(Table&&Library&&GIClass);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);COST_CHECK(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    TArray<FNativeAstAirCandidate> rows;
    COST_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,0,nullptr,rows,nullptr,true)==EAstAirCapture::Captured&&rows.Num()==1);
    auto* Asset=rows[0].Montage.Get();COST_CHECK(Asset&&rows[0].ParkourType==78);
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    COST_CHECK(MeshAsset);
    auto* Actor=Scene->SpawnActor<ACharacter>();COST_CHECK(Actor);
    auto* Mesh=Actor->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    FNativeAstAirWarpProfile warp;FNativeAstCatchDefinition def;FTransform initialPose;
    COST_CHECK(CaptureWarpProfile(Asset,Mesh,nullptr,warp)&&BuildNativeAstLowerDropDefinition(rows[0],warp,1,30,86,80,def)&&
        NativeAstLowerDropPoseAt(Asset,def.Warp,1,0.,initialPose));
    const CapsuleProfile cap{def.Definition.profile,def.RadiusCm,def.HalfHeightCm,.01};
    const auto row=ledgeCapabilityForShape(def.Definition,cap,def.Required,def.Grips,1,0,def.RadiusCm,def.HalfHeightCm);
    COST_CHECK(row);
    struct Timing {
        std::vector<double> samples;
        void add(double start){samples.push_back((FPlatformTime::Seconds()-start)*1.e6);}
        double pct(double p){std::sort(samples.begin(),samples.end());return samples[size_t(std::ceil(p*samples.size()))-1];}
    };
    struct Counts {size_t runs=0,visited=0,edgeVisits=0,bytes=0;Vec2 launch,terminal;};
    std::array<Counts,2> reference{};
    constexpr unsigned Warmup=8,Repeats=128;
    unsigned passed=0;
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(bool dense:{false,true}){
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
        const auto active=A::scaledfixture::SelectFixture(cfg,resolution);COST_CHECK(active);
        auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        COST_CHECK(reg);
        const int cm=int(cfg.cellCmNumerator);
        F::Chunks chunks;
        for(auto k:active->resident()){
            std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
            for(int z=0;z<cfg.side;++z)for(int x=0;x<cfg.side;++x){
                const int wx=int(k.x)*1280+x*cm,wz=int(k.z)*1280+z*cm;
                const bool platform=((wx>=-330&&wx<-130)||(wx>=130&&wx<330))&&wz>=30&&wz<240;
                // 36 disjoint 20x20cm islands in the same fixed coverage,
                // above the actual standing capsule and original route.
                const bool islands=dense&&wx>=-720&&wx<720&&(wx+720)%80<20&&
                    ((wz>=500&&wz<520)||(wz>=560&&wz<580));
                cells[size_t(z)*cfg.side+x]=(platform||(wz>=20&&wz<30)||islands)?7:0;
            }
            auto ch=F::Chunk::create({k,1,1},cfg.side,std::move(cells),*reg);COST_CHECK(ch);
            chunks.emplace(k,std::move(ch));
        }
        COST_CHECK(chunks.size()==16);
        std::thread task;
        auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
        ON_SCOPE_EXIT {if(task.joinable())task.join();};
        COST_CHECK(owner);auto initial=owner->diagnosticRoot();
        D::World world(9);D::Key p1{9,1},p2{9,2};
        COST_CHECK(world.capsule(p1,{float(330.+initialPose.GetLocation().X),336},30,86,80)&&world.capsule(p2,{-230,336},30,86,80));
        COST_CHECK(world.setPawn(p1)&&world.setPawn(p2));
        D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
        auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
        D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
            [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
            A::scaledfixture::FixtureLimits(*active),*active);
        const J::Origin origin{{0,0},1,2};
        COST_CHECK(runtime.begin(9,1,origin));task.join();COST_CHECK(runtime.pump()==J::Code::Ok);
        COST_CHECK(runtime.initialReady()&&runtime.attach(clock));
        std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);
        COST_CHECK(step.stepped&&step.committed&&runtime.healthy()&&runtime.pump()==J::Code::Ok);
        const auto bundle=runtime.bundle();COST_CHECK(bundle&&runtime.interactive());const auto b=bundle->bound;
        for(int i=0;i<60;++i){
            auto next=runtime.step(clock.nextNative(),events);COST_CHECK(next.stepped&&runtime.healthy());
            const auto poll=runtime.pump();COST_CHECK(poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady);
        }
        const FeatureCoverage coverage{{-900,-300},{900,650}};const Scope scope{17,9,1,1};
        auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
        auto makeField=[&](){return N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,materials);};
        auto current=makeField();COST_CHECK(current.field);
        const auto front=exactFront(*current.field,{330.,240.},1);COST_CHECK(front);
        const auto ground=world.ground(p1);const auto pose=world.pose(p1);const Vec2 center{pose.p.x,pose.p.z};
        const auto native=N::hostFieldSupport(*current.field,*front,runtime);
        COST_CHECK(native&&ground.support==*native&&ground.nz>=.9f);
        auto support=*front;const auto t=encodeParameter((330.-center.x)/200.);COST_CHECK(t);support.parameter=*t;
        const StandSample stand{support,center};
        const auto baseGraph=LocalDropGraph::build(*current.field,*row,{stand});
        COST_CHECK(baseGraph&&baseGraph->nodes().size()==2&&baseGraph->edges().size()==1);
        const auto& edge=baseGraph->edges()[0];
        auto retainedBytes=[](const LocalDropGraph& g){
            size_t bytes=sizeof(g)+g.nodes().capacity()*sizeof(LocalNode)+g.edges().capacity()*sizeof(LocalDropEdge);
            for(const auto& n:g.nodes())bytes+=n.dependencies.capacity()*sizeof(J::OwnerManifest);
            for(const auto& e:g.edges())bytes+=e.dependencies.capacity()*sizeof(J::OwnerManifest);
            return bytes;
        };
        auto& ref=reference[resolution==128?0:1];
        const auto q=current.field->lowerDropLedges(row->queryProfile(),center,75.,512,32,65536,0);
        COST_CHECK(q.status==LedgeStatus::Ready&&q.targets.size()==1);
        const size_t runs=b->source->totalRuns,bytes=retainedBytes(*baseGraph);
        if(!dense)ref={runs,q.visited,q.edgeVisits,bytes,edge.launch,edge.terminal};
        else {
            COST_CHECK(runs>ref.runs&&q.visited>ref.visited&&q.edgeVisits>=ref.edgeVisits&&bytes==ref.bytes);
            COST_CHECK(std::hypot(edge.launch.x-ref.launch.x,edge.launch.z-ref.launch.z)<.01&&
                std::hypot(edge.terminal.x-ref.terminal.x,edge.terminal.z-ref.terminal.z)<.01);
        }
        const auto hash=world.stateHash();const auto tick=world.tick();
        Timing fieldTime,queryTime,graphTime,freshTime;
        std::vector<LocalDropGraph> retained;retained.reserve(Repeats);
        for(unsigned n=0;n<Warmup+Repeats;++n){
            const auto start=FPlatformTime::Seconds();auto frame=makeField();if(n>=Warmup)fieldTime.add(start);
            COST_CHECK(frame.field);
            const auto queryStart=FPlatformTime::Seconds();
            const auto query=lowerDropGeometry(*frame.field,*row,center,ground.point.z);
            if(n>=Warmup)queryTime.add(queryStart);
            COST_CHECK(query.status==Availability::Valid&&query.target&&exactTerrainTarget(query.target->descriptor,*front));
            const auto graphStart=FPlatformTime::Seconds();
            auto graph=LocalDropGraph::build(*frame.field,*row,{stand});
            if(n>=Warmup)graphTime.add(graphStart);
            COST_CHECK(graph&&graph->edges().size()==1&&graph->nodes().size()==2&&retainedBytes(*graph)==bytes);
            const auto freshStart=FPlatformTime::Seconds();const auto fresh=graph->edgeFreshness(0,*frame.field);
            if(n>=Warmup)freshTime.add(freshStart);
            COST_CHECK(fresh==GraphFreshness::Current);
            std::weak_ptr<const BoundFieldTraversal> weak=frame.field;
            if(n>=Warmup)retained.push_back(std::move(*graph));
            frame.field.reset();COST_CHECK(weak.expired());
        }
        COST_CHECK(retained.size()==Repeats&&world.stateHash()==hash&&world.tick()==tick&&runtime.bundle()==bundle);
        AddInfo(FString::Printf(TEXT("C19_COST resolution=%u dense=%d runs=%llu edge_visits=%llu query_visits=%llu nodes=2 edges=1 graph_bytes=%llu retained_graphs=%u retained_graph_bytes=%llu field_p50_us=%.3f field_p95_us=%.3f query_p50_us=%.3f query_p95_us=%.3f graph_p50_us=%.3f graph_p95_us=%.3f freshness_p95_us=%.3f"),
            unsigned(resolution),int(dense),(unsigned long long)runs,(unsigned long long)q.edgeVisits,(unsigned long long)q.visited,
            (unsigned long long)bytes,Repeats,(unsigned long long)(bytes*Repeats),
            fieldTime.pct(.5),fieldTime.pct(.95),queryTime.pct(.5),queryTime.pct(.95),graphTime.pct(.5),graphTime.pct(.95),freshTime.pct(.95)));
        ++passed;
    }
#undef COST_CHECK
    return TestEqual(TEXT("same-area density cost across both canonical terrain profiles"),passed,4u);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault11OwnerSeam,"PWGv3.GP040.Vault11OwnerSeam",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
static bool RunStationaryVaultOwnerSeam(FAutomationTestBase& Test,bool GraphOnly){
    using namespace vault_owner_test;
    namespace O=d32::vaultowner;
#define VAULT_OWNER_CHECK(x) do{if(!Test.TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    VAULT_OWNER_CHECK(Table&&Library&&GIClass);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);VAULT_OWNER_CHECK(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=0;
    TArray<FNativeAstAirCandidate> Candidates;
    VAULT_OWNER_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,0,&G,Candidates)==EAstAirCapture::Captured);
    const auto* Candidate=Candidates.FindByPredicate([](const auto& Row){return Row.ParkourType==11;});
    VAULT_OWNER_CHECK(Candidate&&Candidate->InState==1&&Candidate->OutState==0);
    auto* Asset=Candidate->Montage.Get();VAULT_OWNER_CHECK(Asset);
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    VAULT_OWNER_CHECK(MeshAsset);
    auto* Actor=Scene->SpawnActor<ACharacter>();VAULT_OWNER_CHECK(Actor);
    auto* Mesh=Actor->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)}){
    constexpr int variant=0;
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,resolution);VAULT_OWNER_CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    VAULT_OWNER_CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));VAULT_OWNER_CHECK(chunks.size()==16);
    const int width=variant==1?80:50,top=variant==2?90:120;
    for(int kx:{-1,0}){
       F::Key key{kx,0};auto it=chunks.find(key);VAULT_OWNER_CHECK(it!=chunks.end()&&it->second);
       const auto& old=*it->second;
       std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
       const int left=kx<0?-210-width:210,right=left+width,cm=cfg.cellCmNumerator;
       const int ceilLeft=kx<0?-330:300,ceilRight=ceilLeft+30;
       for(uint16_t z=0;z<cfg.side;++z)for(uint16_t x=0;x<cfg.side;++x){
          const int wx=kx*1280+x*cm,wz=z*cm;
          auto m=old.at(x,z);
          if((wx>=left&&wx<right&&wz>=30&&wz<top)||
             (variant==2&&wx>=ceilLeft&&wx<ceilRight&&wz>=140&&wz<160)){
              VAULT_OWNER_CHECK(m==0);m=7;
          }
          cells[size_t(z)*cfg.side+x]=m;
       }
       auto next=F::Chunk::create(old.stamp(),cfg.side,std::move(cells),*reg);VAULT_OWNER_CHECK(next);
       it->second=std::move(next);
    }
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    VAULT_OWNER_CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    VAULT_OWNER_CHECK(world.capsule(p1,{-158,163},30,86,80)&&world.capsule(p2,{158,163},30,86,80));
    VAULT_OWNER_CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    const J::Origin origin{{0,0},1,2};
    VAULT_OWNER_CHECK(runtime.begin(9,1,origin));task.join();VAULT_OWNER_CHECK(runtime.pump()==J::Code::Ok);
    VAULT_OWNER_CHECK(runtime.initialReady());VAULT_OWNER_CHECK(runtime.attach(clock));
    std::vector<D::Event> events;
    auto step=runtime.step(clock.nextNative(),events);
    VAULT_OWNER_CHECK(step.stepped&&step.committed&&runtime.healthy());VAULT_OWNER_CHECK(runtime.pump()==J::Code::Ok);
    auto bundle=runtime.bundle();VAULT_OWNER_CHECK(bundle&&runtime.interactive());const auto b=bundle->bound;
    VAULT_OWNER_CHECK(b&&b->finalRoot->tick()==world.tick());
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);VAULT_OWNER_CHECK(closure);
    // Actual admitted native capsules start above the near floor.
    // Let the same coordinator/owner settle them, without new commands.
    if(variant==0)for(int i=0;i<60;++i){
        auto next=runtime.step(clock.nextNative(),events);
        VAULT_OWNER_CHECK(next.stepped&&runtime.healthy());const auto poll=runtime.pump();
        VAULT_OWNER_CHECK(poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady);
        VAULT_OWNER_CHECK(runtime.interactive());
    }
    VAULT_OWNER_CHECK(runtime.bundle()->bound==b);

    auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
    for(int side:{-1,1}){
        const auto def=O::Capture11(*Candidate,Mesh,side,30,86,80);VAULT_OWNER_CHECK(def);
        const auto pawn=side>0?p1:p2;const uint64_t player=side>0?1:2;
        const auto pose=world.pose(pawn).p;
        // Exact live CaptureVaultIngress envelope for the graph cases.
        const FeatureCoverage coverage=GraphOnly?FeatureCoverage{{pose.x-300.,pose.z-300.},{pose.x+300.,pose.z+300.}}:
            FeatureCoverage{{-600,-300},{600,650}};
        const Scope scope{17,9,player,1};
        const CapsuleProfile cap{def->trusted.action.profile,30,86,.01};
        auto field=[&](){return F::traversal32::hostField({b,F::traversal32::stampOf(b),world.tick()},
            runtime,pawn,scope,cap,coverage,materials);};
        auto receipt=[&](){D::topology::Registry registry;registry.bodies={p1,p2};
            registry.members={{1,1,p1,0,D::Input{p1,0,0,false},0},{2,1,p2,0,D::Input{p2,0,0,false},0}};
            return runtime.capture(std::move(registry),player,W::TraversalReceipt::Version1);};
        auto binding=[&](D::Key k){return world.bindingValid(k);};
        auto current=field();VAULT_OWNER_CHECK(current.field);
        auto packet=receipt();VAULT_OWNER_CHECK(packet);
        if(GraphOnly){
            const auto front=exactFront(*current.field,{side>0?-210.:210.,120.},side);VAULT_OWNER_CHECK(front);
            FNativeAstAirSelection chosen;chosen.Montage=Asset;chosen.ParkourType=11;
            chosen.InState=Candidate->InState;chosen.OutState=Candidate->OutState;chosen.ClimbStyle=Candidate->ClimbStyle;
            chosen.Section=1;chosen.StartTime=C::Vault11ObservedStart;chosen.Rate=1.;
            const auto before=world.stateHash();const auto start=world.tick()+30;
            const auto draft=O::Offer11(*def,chosen,*front,1,start,start+240,*closure,current,packet->seed,
                pawn,world.ground(pawn),cap,coverage,binding);
            VAULT_OWNER_CHECK(draft);
            const auto contact=world.ground(pawn);
            auto graph=O::VaultRouteGraph::fromSelection(*def,chosen,*front,1,start,start+240,*closure,current,packet->seed,
                pawn,contact,cap,coverage,binding);
            VAULT_OWNER_CHECK(graph&&graph->profile()==cap.revision&&graph->asset()==11&&graph->edge().from==0&&graph->edge().to==1);
            VAULT_OWNER_CHECK(TW::encode(graph->offer())==TW::encode(*draft));
            auto wrongClip=chosen;wrongClip.Rate=.9;
            VAULT_OWNER_CHECK(!O::VaultRouteGraph::fromSelection(*def,wrongClip,*front,1,start,start+240,*closure,current,
                packet->seed,pawn,contact,cap,coverage,binding));
            VAULT_OWNER_CHECK(graph->nodes()[0].kind==LocalNodeKind::Stand&&graph->nodes()[1].kind==LocalNodeKind::Stand&&
                graph->nodes()[0].native==contact.support&&graph->nodes()[1].native.id&&
                side*(graph->nodes()[1].center.x-graph->nodes()[0].center.x)<0.);
            VAULT_OWNER_CHECK(graph->terrainFreshness(current)==GraphFreshness::Current&&
                graph->witness(*def,*draft,*closure,current,packet->seed,pawn,contact,cap,coverage,binding));
            auto wrong=*draft;wrong.targets[2]=wrong.targets[0];
            VAULT_OWNER_CHECK(!graph->witness(*def,wrong,*closure,current,packet->seed,pawn,contact,cap,coverage,binding));
            VAULT_OWNER_CHECK(!O::VaultRouteGraph::build(*def,wrong,*closure,current,packet->seed,pawn,contact,cap,coverage,binding));
            VAULT_OWNER_CHECK(!graph->witness(*def,*draft,*closure,current,packet->seed,pawn,D::ContactView{},cap,coverage,binding));
            auto wrongCap=cap;wrongCap.halfHeightCm=60.;
            VAULT_OWNER_CHECK(!graph->witness(*def,*draft,*closure,current,packet->seed,pawn,contact,wrongCap,coverage,binding));
            VAULT_OWNER_CHECK(world.stateHash()==before&&!world.traversalAction(pawn));
            const auto tick=world.tick();std::weak_ptr<const BoundFieldTraversal> weak=current.field;
            current.field.reset();VAULT_OWNER_CHECK(weak.expired());
            auto graphStep=runtime.step(clock.nextNative(),events);
            const auto graphPoll=runtime.pump();
            Test.AddInfo(FString::Printf(TEXT("C18_VAULT_NEXT profile=%u side=%d stepped=%d healthy=%d poll=%d tick=%llu expected=%llu"),
                unsigned(resolution),side,int(graphStep.stepped),int(runtime.healthy()),int(graphPoll),
                (unsigned long long)world.tick(),(unsigned long long)(tick+1)));
            VAULT_OWNER_CHECK(graphStep.stepped&&runtime.healthy()&&
                (graphPoll==J::Code::Ok||graphPoll==J::Code::Pending||graphPoll==J::Code::NotReady)&&
                runtime.interactive()&&runtime.bundle()->bound==b&&world.tick()==tick+1);
            current=field();packet=receipt();VAULT_OWNER_CHECK(current.field&&packet);
            VAULT_OWNER_CHECK(graph->terrainFreshness(current)==GraphFreshness::NeedsRecheck&&
                !graph->witness(*def,*draft,*closure,current,packet->seed,pawn,world.ground(pawn),cap,coverage,binding));
            if(side==1){
                // Independent graph invalidation while no action is active.
                // Real isolated J1 transaction, not the C13 active-grip trial.
                J::Request req;req.key=b->id.content.request;req.key.id=1;req.authorityPlayer=player;
                req.intentTick=clock.tick();req.baseTransaction=1;
                const auto& cfg0=b->finalRoot->config();
                const auto address=A::addressFromLocalCm(cfg0,origin,-215.,115.);
                VAULT_OWNER_CHECK(address);
                const auto chunk=b->finalRoot->chunks().find(address->chunk);VAULT_OWNER_CHECK(chunk!=b->finalRoot->chunks().end());
                const auto material=chunk->second->at(address->x,address->z);
                VAULT_OWNER_CHECK(b->finalRoot->registry().find(material)&&b->finalRoot->registry().find(material)->solid);
                req.cells.push_back({*address,chunk->second->stamp(),material});
                VAULT_OWNER_CHECK(runtime.submit(req).code==J::Code::Pending);task.join();
                VAULT_OWNER_CHECK(runtime.pump()==J::Code::Ok&&runtime.readyForCommit());
                const auto cut=runtime.step(clock.nextNative(),events);
                VAULT_OWNER_CHECK(cut.stepped&&cut.committed&&runtime.healthy()&&runtime.pump()==J::Code::Ok);
                const auto changed=runtime.bundle()->bound;VAULT_OWNER_CHECK(changed&&changed->id.content.nextTx==2);
                const auto changedField=F::traversal32::hostField({changed,F::traversal32::stampOf(changed),world.tick()},
                    runtime,pawn,scope,cap,coverage,materials);
                const auto newClosure=C::GeometryClosure::deriveVerified(changed,*active);VAULT_OWNER_CHECK(newClosure&&changedField.field);
                const auto after=receipt();VAULT_OWNER_CHECK(after&&newClosure->matches(*after));
                VAULT_OWNER_CHECK(graph->terrainFreshness(changedField)==GraphFreshness::Dirty&&
                    !graph->witness(*def,*draft,*newClosure,changedField,after->seed,pawn,world.ground(pawn),cap,coverage,binding));
                Test.AddInfo(FString::Printf(TEXT("C18_VAULT_DIRTY profile=%u tx=2 no_active_action=1"),unsigned(resolution)));
            }
            Test.AddInfo(FString::Printf(TEXT("C18_VAULT_GRAPH asset=11 profile=%u side=%d nodes=2 edges=1 deps=%llu source=%.6f terminal=%.6f"),
                unsigned(resolution),side,(unsigned long long)graph->edge().dependencies.size(),
                graph->nodes()[0].center.x,graph->nodes()[1].center.x));
            continue;
        }
        // CP163: exercise the exact-frame batch against the real native replica
        // seeded from the existing authority/terrain fixture; no mocked binding.
        {
            const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
            const C::InstalledField installed{closure,b->finalRoot,b,C::FieldInstall::Snapshot};
            const auto tp=closure->transportProfile();
            const auto bytes=W::encode(*packet,W::Profile::Legacy,tp,W::TraversalReceipt::Version1);
            VAULT_OWNER_CHECK(bytes);
            const W::ActionResolver resolver=[](const W::GeometryStamp&,const D::topology::Member&,uint64_t,const W::ActionStamp&)
                ->std::optional<W::ActionDependency>{return {};};
            C::ClientDomain client(player,{},W::Profile::Legacy,W::Profile::Legacy,tp,
                W::TraversalReceipt::Version1,W::TraversalReceipt::Version1,resolver);
            VAULT_OWNER_CHECK(!client.terrainPairBindings(packet->seed,packet->geometry,roster,installed));
            VAULT_OWNER_CHECK(client.receive(*bytes,roster,installed)==C::Receive::Reseeded);
            const auto* local=client.gameplay(roster,installed);VAULT_OWNER_CHECK(local);
            const auto frame=local->frame;
            auto batch=client.terrainPairBindings(*local,packet->geometry,roster,installed);
            VAULT_OWNER_CHECK(batch&&batch->size()==local->bodies.size()+local->segments.size());
            for(const auto& body:local->bodies){
                VAULT_OWNER_CHECK(std::count(batch->begin(),batch->end(),body.key)==1&&client.supportBinding(body.key,roster,installed));
            }
            for(const auto& seg:local->segments){
                VAULT_OWNER_CHECK(std::count(batch->begin(),batch->end(),seg.key)==1&&client.supportBinding(seg.key,roster,installed));
            }
            const auto copied=*local;
            VAULT_OWNER_CHECK(!client.terrainPairBindings(copied,packet->geometry,roster,installed));
            auto wrongStamp=packet->geometry;++wrongStamp.job;
            VAULT_OWNER_CHECK(!client.terrainPairBindings(*local,wrongStamp,roster,installed));
            const auto* still=client.gameplay(roster,installed);
            VAULT_OWNER_CHECK(still&&still->frame==frame);
            VAULT_OWNER_CHECK(client.advance(D::Input{pawn,0,0,false},roster,installed));
            const auto* next=client.gameplay(roster,installed);VAULT_OWNER_CHECK(next&&next->frame==frame+1);
            VAULT_OWNER_CHECK(!client.terrainPairBindings(copied,packet->geometry,roster,installed));
            VAULT_OWNER_CHECK(client.terrainPairBindings(*next,packet->geometry,roster,installed));
            auto wrongRoster=roster;++wrongRoster[0].generation;
            VAULT_OWNER_CHECK(!client.terrainPairBindings(*next,packet->geometry,wrongRoster,installed));
            VAULT_OWNER_CHECK(!client.gameplay(roster,installed));
            C::ClientDomain other(player,{},W::Profile::Legacy,W::Profile::Legacy,tp,
                W::TraversalReceipt::Version1,W::TraversalReceipt::Version1,resolver);
            VAULT_OWNER_CHECK(other.receive(*bytes,roster,installed)==C::Receive::Reseeded);
            const auto* otherSeed=other.gameplay(roster,installed);VAULT_OWNER_CHECK(otherSeed);
            auto wrongField=installed;wrongField.observedRender.reset();
            VAULT_OWNER_CHECK(!other.terrainPairBindings(*otherSeed,packet->geometry,roster,wrongField));
            VAULT_OWNER_CHECK(!other.gameplay(roster,installed));
            Test.AddInfo(FString::Printf(TEXT("VAULT11_BATCH_NEGATIVE profile=%u side=%d keys=%llu PASS"),
                unsigned(resolution),side,(unsigned long long)batch->size()));
        }
        auto front=exactFront(*current.field,{side>0?-210.:210.,120.},side);VAULT_OWNER_CHECK(front);
        const auto inv=O::Inventory11(current,packet->seed,pawn,world.ground(pawn),coverage,binding);VAULT_OWNER_CHECK(inv);
        const auto probe=O::Probe11(*current.field,*inv,cap,side);VAULT_OWNER_CHECK(probe&&probe->style==0);
        VAULT_OWNER_CHECK(F::traversal32::vault11::sameTarget(probe->front,*front));
        VAULT_OWNER_CHECK(!O::Probe11(*current.field,*inv,cap,-side));
        FNativeAstAirSelection chosen;chosen.Montage=Asset;chosen.ParkourType=11;
        chosen.InState=Candidate->InState;chosen.OutState=Candidate->OutState;chosen.ClimbStyle=Candidate->ClimbStyle;
        chosen.Section=1;chosen.StartTime=C::Vault11ObservedStart;chosen.Rate=1.;
        // Fixture selected clip, NOT proof of live PoseSearch. Ensure the
        // new boundary refuses uncertified start instead of coercing zero.
        auto wrong=chosen;wrong.StartTime=.066667;VAULT_OWNER_CHECK(!O::Selection11(*def,wrong));
        const auto before=world.stateHash();
        const auto start=world.tick()+30;
        const auto offer=O::Offer11(*def,chosen,*front,1,start,start+240,*closure,current,packet->seed,
            pawn,world.ground(pawn),cap,coverage,binding);
        VAULT_OWNER_CHECK(offer&&offer->initial&&offer->initial->position==chosen.StartTime&&world.stateHash()==before);
        const auto proof=O::Prove11(*def,*offer,*closure,current,packet->seed,pawn,world.ground(pawn),cap,coverage,binding);
        VAULT_OWNER_CHECK(proof&&proof->intervals>0&&world.stateHash()==before);
        auto damaged=*offer;damaged.targets[2]=damaged.targets[0];
        VAULT_OWNER_CHECK(!O::Prove11(*def,damaged,*closure,current,packet->seed,pawn,world.ground(pawn),cap,coverage,binding));
        VAULT_OWNER_CHECK(!O::Step11(*def,*offer,*closure,current,packet->seed,pawn,world.ground(pawn),cap,coverage,nullptr,binding));
        while(world.tick()+1<start){
            auto next=runtime.step(clock.nextNative(),events);VAULT_OWNER_CHECK(next.stepped&&runtime.healthy());
            const auto poll=runtime.pump();VAULT_OWNER_CHECK(poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady);
        }
        current=field();packet=receipt();VAULT_OWNER_CHECK(current.field&&packet);
        const auto beforeStart=world.stateHash();
        const auto prepared=O::Step11(*def,*offer,*closure,current,packet->seed,pawn,world.ground(pawn),cap,coverage,nullptr,binding);
        VAULT_OWNER_CHECK(prepared&&prepared->step.status==ActionStatus::Ready&&prepared->step.drive.status==DriveStatus::Ready);
        VAULT_OWNER_CHECK(prepared->step.next.clip.position==chosen.StartTime);
        VAULT_OWNER_CHECK(prepared->step.drive.command.supportRole==Role::Landing&&prepared->floor==proof->exact.floor);
        VAULT_OWNER_CHECK(world.stateHash()==beforeStart);
        Test.AddInfo(FString::Printf(TEXT("VAULT11_OWNER_SEAM profile=%u side=%d intervals=%u holds=%u support=%llu PASS"),
            unsigned(resolution),side,proof->intervals,proof->holds,(unsigned long long)prepared->floor.id));
    }
    }
#undef VAULT_OWNER_CHECK
    return true;
}
bool FGP040Vault11OwnerSeam::RunTest(const FString&){return RunStationaryVaultOwnerSeam(*this,false);}
// CP646: actual canonical field and native two-pawn owner seam for type5.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault5TerrainOwner,"PWGv3.GP040.C05.VaultToBracedTerrainOwner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault5TerrainOwner::RunTest(const FString&){
    using namespace vault_owner_test;
    namespace O=d32::vaultbraced;
#define VAULT5_CHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    const bool BackSuccessor=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault5BackSuccessor"));
    const bool MeasureWitness=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault5MeasureWitness"));
    const bool ObservedStart=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault5ObservedStart"));
    VAULT5_CHECK(!ObservedStart||(!MeasureWitness&&!BackSuccessor));
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    VAULT5_CHECK(Table&&Library&&GIClass);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);VAULT5_CHECK(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=200;G.LedgeType=1;G.NextClimbStyle=1;
    TArray<FNativeAstAirCandidate> Candidates;
    VAULT5_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,1,&G,Candidates)==EAstAirCapture::Captured);
    const auto* Candidate=Candidates.FindByPredicate([](const auto& Row){return Row.ParkourType==5;});
    VAULT5_CHECK(Candidate);
    auto* Asset=Candidate->Montage.Get();VAULT5_CHECK(Asset);
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    VAULT5_CHECK(MeshAsset);
    auto* Actor=Scene->SpawnActor<ACharacter>();VAULT5_CHECK(Actor);
    auto* Mesh=Actor->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    unsigned Passed=0;
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(int sourceSide:{-1,1}){
        const auto def=O::Capture5(*Candidate,Mesh,-sourceSide,30.,86.,80.);VAULT5_CHECK(def);
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
        auto active=A::scaledfixture::SelectFixture(cfg,resolution);VAULT5_CHECK(active);
        auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        VAULT5_CHECK(reg);
        const auto factor=uint16_t(10/cfg.cellCmNumerator);
        auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));VAULT5_CHECK(chunks.size()==16);
        const int frontX=-sourceSide*210,rearX=frontX-sourceSide*50;
        for(auto& entry:chunks){
            const auto key=entry.first;const auto& old=*entry.second;
            std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
            const int cm=cfg.cellCmNumerator;
            for(uint16_t z=0;z<cfg.side;++z)for(uint16_t x=0;x<cfg.side;++x){
                const int wx=int(key.x)*1280+x*cm,wz=int(key.z)*1280+z*cm;
                const double midpoint=wx+cm*.5;
                const double rearDistance=-sourceSide*(midpoint-rearX);
                const int h=BackSuccessor&&rearDistance>=200.&&rearDistance<280.?120:
                    sourceSide*(midpoint-frontX)>0?30:sourceSide*(midpoint-rearX)<0?-80:120;
                // Measurement-only real front-foot recess. This is separate
                // from the admitted owner trial; no new eligibility or motor.
                const bool recess=(MeasureWitness||ObservedStart)&&sourceSide*(midpoint-frontX)<0&&
                    sourceSide*(midpoint-frontX)>=-20.&&wz>=30&&wz<50;
                cells[size_t(z)*cfg.side+x]=wz<h&&!recess?7:0;
            }
            auto next=F::Chunk::create(old.stamp(),cfg.side,std::move(cells),*reg);VAULT5_CHECK(next);
            entry.second=std::move(next);
        }
        std::thread task;
        auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
        VAULT5_CHECK(owner);auto initial=owner->diagnosticRoot();
        D::World world(9);D::Key p1{9,1},p2{9,2};
        VAULT5_CHECK(world.capsule(p1,{float(frontX+sourceSide*52),163},30,86,80)&&world.capsule(p2,{float(frontX+sourceSide*380),163},30,86,80));
        VAULT5_CHECK(world.setPawn(p1)&&world.setPawn(p2));
        D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
        auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
        D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
            [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
            A::scaledfixture::FixtureLimits(*active),*active);
        const J::Origin origin{{0,0},1,2};
        VAULT5_CHECK(runtime.begin(9,1,origin));task.join();VAULT5_CHECK(runtime.pump()==J::Code::Ok);
        VAULT5_CHECK(runtime.initialReady());VAULT5_CHECK(runtime.attach(clock));
        std::vector<D::Event> events;auto first=runtime.step(clock.nextNative(),events);
        VAULT5_CHECK(first.stepped&&first.committed&&runtime.healthy());VAULT5_CHECK(runtime.pump()==J::Code::Ok);
        auto bundle=runtime.bundle();VAULT5_CHECK(bundle&&runtime.interactive());const auto b=bundle->bound;
        const auto closure=C::GeometryClosure::deriveVerified(b,*active);VAULT5_CHECK(closure);
        auto advance=[&](const D::Input& input){
            if(clock.submit(clock.nextNative(),input)!=D::SubmitResult::Accepted)return false;
            const auto step=runtime.step(clock.nextNative(),events);
            if(!step.stepped||!runtime.healthy())return false;
            const auto poll=runtime.pump();return (poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady)&&runtime.interactive()&&runtime.bundle()->bound==b;
        };
        for(unsigned n=0;n<60;++n)VAULT5_CHECK(advance({p1,0,0,false}));
        const Scope scope{17,9,1,1};const CapsuleProfile cap{def->action.profile,30,86,.01};
        const FeatureCoverage coverage{{-700,-300},{700,650}};
        auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
        auto field=[&](){return F::traversal32::hostField({b,F::traversal32::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,materials);};
        auto receipt=[&]()->std::optional<W::Packet>{D::topology::Registry registry;registry.bodies={p1,p2};
            for(const auto& item:clock.lastUsed()){const auto& in=item.input;registry.members.push_back({in.pawn==p1?1u:2u,1,in.pawn,0,in,world.tick()});}
            if(registry.members.size()!=2)return {};
            return runtime.capture(std::move(registry),1,W::TraversalReceipt::Version1);};
        auto binding=[&](D::Key k){return world.bindingValid(k);};
        auto current=field();auto packet=receipt();VAULT5_CHECK(current.field&&packet);
        const auto front=exactFront(*current.field,{double(frontX),120.},sourceSide);VAULT5_CHECK(front);
        if(MeasureWitness){
            // Exact existing measurement functions and actual original chooser,
            // no altered Probe11 eligibility, no offer and no traversal start.
            const auto prior=world.stateHash();
            const auto center=current.capsuleCenter;
            const auto inventory=D::vaultowner::Inventory11(current,packet->seed,p1,world.ground(p1),coverage,binding);
            VAULT5_CHECK(inventory);
            const auto measured=measureNativeVaultLanding(*current.field,*front,center,cap);
            const auto interior=current.field->geometry().interior({double(frontX-sourceSide),120.-cap.halfHeightCm},current.field->view());
            const auto terminalInterior=current.field->geometry().interior({double(rearX+sourceSide),120.-cap.halfHeightCm},current.field->view());
            VAULT5_CHECK(measured.status==Availability::Valid&&measured.wallDepthCm==50.&&
                std::abs(measured.wallHeightCm-90.)<.05&&measured.vaultHeightCm==200.&&
                interior==Interior::Air&&terminalInterior==Interior::Solid);
            FNativeAstGroundChooserInput actual;
            actual.WallHeight=measured.wallHeightCm;actual.WallDepth=measured.wallDepthCm;actual.VaultHeight=measured.vaultHeightCm;
            actual.LedgeType=1;actual.NextClimbStyle=uint8(interior==Interior::Air);
            actual.CharacterMovementSpeed=std::abs(double(inventory->pose.v.x));
            TArray<FNativeAstAirCandidate> rows;
            const auto status=ReadAstCandidatesInWorld(Scene,Table,Library,actual.NextClimbStyle,&actual,rows);
            VAULT5_CHECK(status==EAstAirCapture::Captured&&rows.Num()>0);
            const auto* chosen=rows.FindByPredicate([](const auto& row){return row.ParkourType==5;});
            VAULT5_CHECK(chosen&&chosen->Montage==Candidate->Montage);
            const auto originalProbe=D::vaultowner::Probe11<5>(*current.field,*inventory,cap,sourceSide);
            VAULT5_CHECK(!originalProbe&&world.stateHash()==prior);
            AddInfo(FString::Printf(TEXT("VAULT5_MEASURE_WITNESS resolution=%u side=%d wall=%.6f depth=%.6f rear_floor_delta=%.6f style=%u rows=%d exact_type5=1 existing_probe_denied=1 no_offer=1"),
                unsigned(resolution),sourceSide,actual.WallHeight,actual.WallDepth,actual.VaultHeight,unsigned(actual.NextClimbStyle),rows.Num()));
            ++Passed;continue;
        }
        const uint64 start=world.tick()+30;const auto before=world.stateHash();
        FNativeAstAirSelection selected;selected.Montage=Candidate->Montage;
        selected.ParkourType=Candidate->ParkourType;selected.InState=Candidate->InState;selected.OutState=Candidate->OutState;selected.ClimbStyle=Candidate->ClimbStyle;
        selected.Section=1;selected.Rate=1.;selected.StartTime=ObservedStart?C::Vault5ObservedStart:0.;
        VAULT5_CHECK(O::Selection5(*def,selected));
        if(ObservedStart){
            const auto inventory=D::vaultowner::Inventory11(current,packet->seed,p1,world.ground(p1),coverage,binding);
            VAULT5_CHECK(inventory);
            const auto probe=D::vaultowner::Probe11<5>(*current.field,*inventory,cap,sourceSide);
            VAULT5_CHECK(probe&&probe->style==1&&exactTerrainTarget(probe->front,*front)&&probe->measured.vaultHeightCm==200.);
        }
        const auto offer=O::Draft5(*def,selected,*current.field,*front,1,start,start+300);VAULT5_CHECK(offer&&offer->initial->position==selected.StartTime);
        const auto proof=O::Prove5(*def,*offer,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding);
        VAULT5_CHECK(proof&&world.stateHash()==before);
        const auto bytes=TW::encode(*offer);VAULT5_CHECK(bytes);
        const auto decoded=TW::decode(*bytes);VAULT5_CHECK(decoded&&TW::encode(*decoded)==bytes);
        auto wrong=*offer;std::swap(wrong.targets[0],wrong.targets[3]);VAULT5_CHECK(!TW::encode(wrong));
        wrong=*offer;wrong.targets[1]=wrong.targets[0];VAULT5_CHECK(!TW::encode(wrong));
        wrong=*offer;wrong.initial->position=.01;VAULT5_CHECK(!TW::encode(wrong));
        wrong=*offer;--wrong.expires;VAULT5_CHECK(!TW::encode(wrong));
        wrong=*offer;++wrong.definitionRevision;VAULT5_CHECK(!O::Prove5(*def,wrong,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding));
        VAULT5_CHECK(!O::Step5(*def,*offer,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,nullptr,binding));
        auto ap=D::topology::FrozenDomain::fromAuthority(packet->seed);VAULT5_CHECK(ap);
        auto apBinding=[&](D::Key k){return ap->binding(k);};
        auto apField=[&](){const auto& seed=ap->receipt();return F::traversal32::seedField({b,F::traversal32::stampOf(b),seed.frame},b,seed,p1,scope,cap,coverage,materials,apBinding);};
        const auto coldView=apField();VAULT5_CHECK(coldView.field);
        VAULT5_CHECK(!ap->ground(p1).support.id);
        VAULT5_CHECK(!O::Prove5(*def,*decoded,*closure,coldView,ap->receipt(),p1,ap->ground(p1),cap,coverage,apBinding));
        // A freshly reconstructed seed has no completed native contact.
        // Observe two genuine completed intervals on both domains before ACK.
        for(unsigned n=0;n<2;++n){
            VAULT5_CHECK(ap->step(world.tick()+1,{D::Input{p1,0,0,false},D::Input{p2,0,0,false}}));
            VAULT5_CHECK(advance({p1,0,0,false}));
        }
        const auto ackView=apField();VAULT5_CHECK(ackView.field);
        const auto ackContact=ap->groundAt(p1,ap->receipt().frame);
        VAULT5_CHECK(ackContact&&ackContact->support.id);
        VAULT5_CHECK(O::Prove5(*def,*decoded,*closure,ackView,ap->receipt(),p1,*ackContact,cap,coverage,apBinding));
        while(world.tick()+1<start){
            VAULT5_CHECK(ap->step(world.tick()+1,{D::Input{p1,0,0,false},D::Input{p2,0,0,false}}));
            VAULT5_CHECK(advance({p1,0,0,false}));
        }
        struct ApRecord5 {uint64_t hash;D::Pose pose;D::AcceptedTraversalFrame accepted;};
        std::vector<ApRecord5> records;
        auto apPose=[&]()->std::optional<D::Pose>{
            const auto& seed=ap->receipt();
            const auto body=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& x){return x.key==p1;});
            return body==seed.bodies.end()?std::nullopt:std::optional<D::Pose>(body->pose);
        };
        auto prepareAP=[&]()->std::optional<D::AcceptedTraversalFrame>{
            const auto view=apField();const auto& seed=ap->receipt();
            const auto member=std::find_if(seed.members.begin(),seed.members.end(),[](const auto& m){return m.player==1;});
            if(!view.field||member==seed.members.end())return {};
            const auto hash=ap->hash();
            const auto step=O::Step5(*def,*decoded,*closure,view,seed,p1,ap->ground(p1),cap,coverage,member->action?&*member->action:nullptr,apBinding);
            if(!step||hash!=ap->hash()||step->step.status!=ActionStatus::Ready)return {};
            const auto local=ap->terrainLocalAnchor(step->support,{float(step->point.x),float(step->point.z)});
            if(!local)return {};
            D::AcceptedTraversalFrame result{step->step.next,D::NativeTraversalDrive{step->step.drive.command,step->support,*local}};
            return D::validAcceptedTraversal(result,p1,seed.frame+1)?std::optional<D::AcceptedTraversalFrame>(result):std::nullopt;
        };
        auto predict=[&](uint64_t tick,const D::AcceptedTraversalFrame& accepted){
            const auto prev=apPose();const auto view=apField();
            if(!prev||!view.field||!ap->step(tick,{D::Input{p1,0,0,false,accepted},D::Input{p2,0,0,false}}))return false;
            const auto now=apPose();const auto next=view.field->nextSameLease(b,b,tick);
            const auto& seed=ap->receipt();
            const auto member=std::find_if(seed.members.begin(),seed.members.end(),[](const auto& m){return m.player==1;});
            return now&&next&&member!=seed.members.end()&&member->action&&D::sameAction(*member->action,accepted.state)&&
                sweepCapsulePath(next->view(),cap,{{{prev->p.x,prev->p.z},0},{{now->p.x,now->p.z},0}},next->geometry(),1).evidence.status==Availability::Valid&&
                std::hypot(double(now->v.x),double(now->v.z))<=600.01;
        };
        uint64_t replayBase=start-1;unsigned replayed=0,corrections=0,held=0,frames=0;double peak=0.;
        for(unsigned n=0;n<299&&held<30;++n){
            current=field();packet=receipt();VAULT5_CHECK(current.field&&packet);
            const auto old=world.traversalAction(p1);
            const auto prep=O::Step5(*def,*offer,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,old?&*old:nullptr,binding);
            if(!prep){const auto pose=world.pose(p1);AddInfo(FString::Printf(TEXT("VAULT5_FIELD_DENY resolution=%u side=%d tick=%u x=%.5f z=%.5f clip=%.6f"),unsigned(resolution),sourceSide,n,pose.p.x,pose.p.z,old?old->clip.position:-1.));return false;}
            const auto apAccepted=prepareAP();VAULT5_CHECK(apAccepted);
            const auto body=world.nativeBody(prep->support);VAULT5_CHECK(b2Body_IsValid(body)&&b2Body_GetType(body)==b2_staticBody);
            const auto local=D::cm(b2Body_GetLocalPoint(body,D::meters({float(prep->point.x),float(prep->point.z)})));
            D::AcceptedTraversalFrame accepted{prep->step.next,D::NativeTraversalDrive{prep->step.drive.command,prep->support,local}};
            VAULT5_CHECK(accepted==*apAccepted&&D::validAcceptedTraversal(accepted,p1,world.tick()+1));
            const auto prev=world.pose(p1);const auto nextTick=world.tick()+1;
            VAULT5_CHECK(predict(nextTick,*apAccepted));
            const auto predicted=apPose();VAULT5_CHECK(predicted);
            records.push_back({ap->hash(),*predicted,*apAccepted});
            VAULT5_CHECK(advance({p1,0,0,false,accepted}));++frames;
            const auto pose=world.pose(p1);const auto action=world.traversalAction(p1);
            VAULT5_CHECK(action&&D::sameAction(*action,accepted.state)&&!world.traversalGripLost(p1));
            const auto& aSeed=ap->receipt();const auto aBody=std::find_if(aSeed.bodies.begin(),aSeed.bodies.end(),[&](const auto& b){return b.key==p1;});
            VAULT5_CHECK(aBody!=aSeed.bodies.end()&&std::hypot(aBody->pose.p.x-pose.p.x,aBody->pose.p.z-pose.p.z)<.1);
            const auto nextField=current.field->nextSameLease(b,b,world.tick());VAULT5_CHECK(nextField);
            VAULT5_CHECK(sweepCapsulePath(nextField->view(),cap,{{{prev.p.x,prev.p.z},0},{{pose.p.x,pose.p.z},0}},nextField->geometry(),1).evidence.status==Availability::Valid);
            peak=std::max(peak,std::hypot(double(pose.v.x),double(pose.v.z)));VAULT5_CHECK(peak<=600.01);
            const auto goal=proof->exact.geometry.rear+def->action.gripOffsets[1];
            if(action->ticket.active&&action->ticket.phase==Phase::Attached&&action->ticket.held==bit(Role::Front)&&
                !world.ground(p1).support.id&&std::hypot(pose.p.x-goal.x,pose.p.z-goal.z)<5.)++held;else held=0;
            if(nextTick-replayBase==40||held>=30){
                const auto* historic=ap->receiptAt(replayBase);
                VAULT5_CHECK(historic&&ap->restore(replayBase));
                for(uint64_t f=replayBase+1;f<=nextTick;++f){
                    const auto cmd=prepareAP();
                    const auto& expected=records[size_t(f-start)];
                    VAULT5_CHECK(cmd&&*cmd==expected.accepted&&predict(f,*cmd));
                    const auto actual=apPose();
                    VAULT5_CHECK(actual&&ap->hash()==expected.hash&&actual->p.x==expected.pose.p.x&&
                        actual->p.z==expected.pose.p.z&&actual->v.x==expected.pose.v.x&&actual->v.z==expected.pose.v.z);
                    ++replayed;
                }
                replayBase=nextTick;++corrections;
            }
        }
        VAULT5_CHECK(held>=30&&replayed==frames&&corrections>=3);
        // Exact terminal predecessor on the independently stepped authority/AP.
        const auto terminal=world.traversalAction(p1);
        const auto& apSeed=ap->receipt();
        const auto apMember=std::find_if(apSeed.members.begin(),apSeed.members.end(),[](const auto& m){return m.player==1;});
        VAULT5_CHECK(terminal&&apMember!=apSeed.members.end()&&apMember->action&&D::sameAction(*terminal,*apMember->action));
        VAULT5_CHECK(D::canonicalVault5Terminal(*terminal)&&D::canonicalVault5Terminal(*apMember->action));
        current=field();VAULT5_CHECK(current.field);
        const auto rear=proof->exact.geometry.rear;
        VAULT5_CHECK(current.field->geometry().interior({rear.x-def->side,rear.z-cap.halfHeightCm},current.field->view())==Interior::Solid);
        const auto hashBefore=world.stateHash(),apHashBefore=ap->hash();
        const auto exactAP=apField();VAULT5_CHECK(exactAP.field);
        using D::catchmotor::Vault5TerminalBraced32;
        const auto hostBraced=Vault5TerminalBraced32(*terminal,*current.field,*offer->targets[0],cap,def->side);
        const auto apBraced=Vault5TerminalBraced32(*apMember->action,*exactAP.field,*decoded->targets[0],cap,def->side);
        VAULT5_CHECK(hostBraced&&apBraced&&D::sameAnchor(*hostBraced,*apBraced)&&hostBraced->x==rear.x&&hostBraced->z==rear.z);
        VAULT5_CHECK(!Vault5TerminalBraced32(*terminal,*current.field,*offer->targets[3],cap,def->side));
        VAULT5_CHECK(!Vault5TerminalBraced32(*terminal,*current.field,*offer->targets[0],cap,-def->side));
        auto wrongCap=cap;wrongCap.halfHeightCm=60.;
        VAULT5_CHECK(!Vault5TerminalBraced32(*terminal,*current.field,*offer->targets[0],wrongCap,def->side));
        wrongCap=cap;++wrongCap.revision;
        VAULT5_CHECK(!Vault5TerminalBraced32(*terminal,*current.field,*offer->targets[0],wrongCap,def->side));
        auto unfinished=*terminal;unfinished.clip.position-=1.;
        VAULT5_CHECK(!Vault5TerminalBraced32(unfinished,*current.field,*offer->targets[0],cap,def->side));
        unfinished=*terminal;unfinished.suspended=true;
        VAULT5_CHECK(!Vault5TerminalBraced32(unfinished,*current.field,*offer->targets[0],cap,def->side));
        unfinished=*terminal;--unfinished.ticket.lastTick;--unfinished.clip.simTick;
        VAULT5_CHECK(!Vault5TerminalBraced32(unfinished,*current.field,*offer->targets[0],cap,def->side));
        auto nextField=current.field->nextSameLease(b,b,world.tick()+1);VAULT5_CHECK(nextField);
        VAULT5_CHECK(!Vault5TerminalBraced32(*terminal,*nextField,*offer->targets[0],cap,def->side));
        auto stale=*offer->targets[0];++stale.activation.content.job;
        VAULT5_CHECK(!Vault5TerminalBraced32(*terminal,*current.field,stale,cap,def->side));
        AddInfo(FString::Printf(TEXT("VAULT5_BRACED_GATE resolution=%u side=%d checks=10 host_ap=1 exact_rear=1"),unsigned(resolution),sourceSide));
        unsigned successorChecks=0;
        for(uint8 style:{uint8(0),uint8(1)}){
            FNativeAstGroundChooserInput hg;hg.bFromHang=true;hg.WallHeight=165;hg.WallDepth=150;hg.LedgeType=2;hg.NextClimbStyle=style;
            TArray<FNativeAstAirCandidate> rows;
            VAULT5_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,style,&hg,rows)==EAstAirCapture::Captured&&rows.Num()==1&&rows[0].ParkourType==25+style);
            FNativeAstAirWarpProfile warp;FNativeAstCatchDefinition next;
            VAULT5_CHECK(CaptureWarpProfile(rows[0].Montage.Get(),Mesh,nullptr,warp)&&BuildNativeAstHangUpDefinition(rows[0],warp,def->side,30,86,80,next));
            auto plan=terminal->ticket.plan;
            plan.sequence++;plan.startTick=world.tick()+1;plan.expiresTick=plan.startTick+300;plan.profile=next.Definition.profile;
            plan.required=next.Required;plan.grips=next.Grips;plan.targets[3]={};
            VAULT5_CHECK(D::permitsHangUpSuccessor(*terminal,plan,next.Definition,plan.startTick)==(style==0));
            VAULT5_CHECK(D::permitsHangUpSuccessor(*apMember->action,plan,next.Definition,plan.startTick)==(style==0));
            successorChecks+=2;
            if(style==0){
                auto bad=*terminal;bad.clip.position-=1.;VAULT5_CHECK(!D::permitsHangUpSuccessor(bad,plan,next.Definition,plan.startTick));
                bad=*terminal;bad.suspended=true;VAULT5_CHECK(!D::permitsHangUpSuccessor(bad,plan,next.Definition,plan.startTick));
                bad=*terminal;bad.ticket.plan.targets[3]=bad.ticket.plan.targets[0];VAULT5_CHECK(!D::permitsHangUpSuccessor(bad,plan,next.Definition,plan.startTick));
                auto wrongPlan=plan;wrongPlan.targets[0]=terminal->ticket.plan.targets[3];VAULT5_CHECK(!D::permitsHangUpSuccessor(*terminal,wrongPlan,next.Definition,wrongPlan.startTick));
                VAULT5_CHECK(!D::permitsHangUpSuccessor(*terminal,plan,next.Definition,plan.startTick+1));
                successorChecks+=5;
            }
        }
        VAULT5_CHECK(world.stateHash()==hashBefore&&ap->hash()==apHashBefore);
        AddInfo(FString::Printf(TEXT("VAULT5_TERMINAL_SOURCE resolution=%u side=%d checks=%u authority_ap=1 retained_pose=1"),unsigned(resolution),sourceSide,successorChecks));
        // New scenario: a second real contour across the rear gap. Do not
        // seed a synthetic Braced94 state or move the pawn after the vault.
        if(BackSuccessor){
            auto* backTable=LoadObject<UChooserTable>(nullptr,BackHopChooser);
            TArray<FNativeAstAirCandidate> rows;
            const FNativeAstBackHopChooserInput input{0,false};
            VAULT5_CHECK(backTable&&ReadAstCandidatesInWorld(Scene,backTable,Library,0,nullptr,rows,nullptr,false,&input)==EAstAirCapture::Captured&&rows.Num()==1);
            FNativeAstAirWarpProfile warp;FNativeAstCatchDefinition hop;
            auto* hopAsset=rows[0].Montage.Get();
            VAULT5_CHECK(hopAsset&&CaptureWarpProfile(hopAsset,Mesh,nullptr,warp)&&BuildNativeAstBackHopDefinition(rows[0],warp,sourceSide,30,86,80,hop));
            const CapsuleProfile hc{hop.Definition.profile,30,86,.01};
            auto hostHop=[&](){return F::traversal32::hostField({b,F::traversal32::stampOf(b),world.tick()},runtime,p1,scope,hc,coverage,materials);};
            auto apHop=[&](){const auto& seed=ap->receipt();return F::traversal32::seedField({b,F::traversal32::stampOf(b),seed.frame},b,seed,p1,scope,hc,coverage,materials,apBinding);};
            auto hf=hostHop();VAULT5_CHECK(hf.field);
            const auto target=exactFront(*hf.field,{double(rearX-sourceSide*200),120.},sourceSide);
            VAULT5_CHECK(target);
            const auto ref=hf.field->localRef(*target);VAULT5_CHECK(ref);
            const auto anchor=hf.field->resolve(*target);VAULT5_CHECK(anchor.status==Availability::Valid);
            const Vec2 hang{anchor.anchor.x+hop.Definition.gripOffsets[1].x,anchor.anchor.z+hop.Definition.gripOffsets[1].z};
            const auto row=ledgeCapabilityForShape(hop.Definition,hc,hop.Required,hop.Grips,sourceSide,0,30,86);
            VAULT5_CHECK(row);
            const auto q=hf.field->backHopLedges(row->queryProfile(),*offer->targets[0],hf.capsuleCenter,512,32,65536,0);
            VAULT5_CHECK(q.status==LedgeStatus::Ready&&!q.targets.empty()&&D::sameRef(q.targets.front().ref,*ref));
            auto dep=*offer;
            dep.sequence++;dep.predecessor=offer->sequence;dep.start=world.tick()+1;dep.expires=dep.start+300;
            dep.definition=hop.Definition.id;dep.definitionRevision=hop.Definition.revision;dep.asset=hop.Definition.asset;
            dep.assetRevision=hop.Definition.assetRevision;dep.profile=hop.Definition.profile;
            dep.targets={};dep.targets[0]=*target;dep.targets[3]=offer->targets[0];
            dep.initial=C::TerrainStartClip{1,0.,1.};
            const auto wire=TW::encode(dep);VAULT5_CHECK(wire);
            const auto received=TW::decode(*wire);VAULT5_CHECK(received&&TW::encode(*received)==wire);
            const auto bound=C::bindTerrainAction(*received,hop.Definition,hop.Required,hop.Grips,*closure);
            VAULT5_CHECK(bound&&D::permitsBracedHopSuccessor(*terminal,bound->plan,hop.Definition,dep.start));
            // Real dependency admission and canonical successor selection
            // under both existing receipt modes, not merely a wire roundtrip.
            const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
            const TW::Definition priorDef{def->action,O::Required,O::Grips};
            const TW::Definition hopDef{hop.Definition,hop.Required,hop.Grips};
            const auto apClosure=C::GeometryClosure::deriveVerified(b,*active);
            VAULT5_CHECK(apClosure&&apClosure->stamp()==closure->stamp());
            unsigned dependencyChecks=0;
            for(auto mode:{W::TraversalReceipt::Version1,W::TraversalReceipt::Version2Owners}){
                const auto firstBytes=TW::encode(*offer,mode),nextBytes=TW::encode(dep,mode);
                VAULT5_CHECK(firstBytes&&nextBytes);
                TW::Dependencies dependencies(mode);
                VAULT5_CHECK(dependencies.admit(*nextBytes,roster,*apClosure,hopDef)==TW::Admission::Rejected&&dependencies.size()==0);
                VAULT5_CHECK(dependencies.admit(*firstBytes,roster,*apClosure,priorDef)==TW::Admission::Accepted);
                auto wrongDep=dep;wrongDep.targets[3]=offer->targets[3];
                const auto wrongBytes=TW::encode(wrongDep,mode);
                VAULT5_CHECK(wrongBytes&&dependencies.admit(*wrongBytes,roster,*apClosure,hopDef)==TW::Admission::Rejected&&dependencies.size()==1);
                VAULT5_CHECK(dependencies.admit(*nextBytes,roster,*apClosure,hopDef)==TW::Admission::Accepted);
                VAULT5_CHECK(dependencies.admit(*nextBytes,roster,*apClosure,hopDef)==TW::Admission::Duplicate&&dependencies.size()==2);
                const auto scheduled=dependencies.canonicalSuccessorStart(apClosure->stamp(),*apMember,dep.start);
                VAULT5_CHECK(scheduled&&TW::encode(*scheduled,mode)==nextBytes);
                VAULT5_CHECK(!dependencies.canonicalSuccessorStart(apClosure->stamp(),*apMember,dep.start-1));
                VAULT5_CHECK(!dependencies.canonicalSuccessorStart(apClosure->stamp(),*apMember,dep.start+1));
                auto wrongMember=*apMember;wrongMember.generation++;
                VAULT5_CHECK(!dependencies.canonicalSuccessorStart(apClosure->stamp(),wrongMember,dep.start));
                wrongMember=*apMember;wrongMember.action->clip.position-=1.;
                VAULT5_CHECK(!dependencies.canonicalSuccessorStart(apClosure->stamp(),wrongMember,dep.start));
                wrongMember=*apMember;wrongMember.action->suspended=true;
                VAULT5_CHECK(!dependencies.canonicalSuccessorStart(apClosure->stamp(),wrongMember,dep.start));
                const auto resolved=dependencies.resolve(apClosure->stamp(),*apMember,terminal->ticket.lastTick,W::actionStamp(*terminal));
                VAULT5_CHECK(resolved&&D::sameRef(resolved->plan.targets[0],terminal->ticket.plan.targets[0])&&dependencies.size()==2);
                dependencyChecks+=12;
            }
            AddInfo(FString::Printf(TEXT("VAULT5_BACK_DEPENDENCIES resolution=%u side=%d checks=%u NP9=1 NP10=1"),unsigned(resolution),sourceSide,dependencyChecks));
            auto wrongPlan=bound->plan;wrongPlan.predecessor=0;
            VAULT5_CHECK(!D::permitsBracedHopSuccessor(*terminal,wrongPlan,hop.Definition,dep.start));
            wrongPlan=bound->plan;wrongPlan.targets[3]=terminal->ticket.plan.targets[3];
            VAULT5_CHECK(!D::permitsBracedHopSuccessor(*terminal,wrongPlan,hop.Definition,dep.start));
            auto* hostBB=NewObject<UMoverBlackboard>();auto* apBB=NewObject<UMoverBlackboard>();
            FNativeAstAirSelection selection;
            VAULT5_CHECK(D::catchmotor::ResolveCatchStart32(1,0.,1.,hop,selection));
            auto prepare=[&](const F::traversal32::FieldFrame& f,const D::topology::Seed& seed,const D::ContactView& ground,
                const ActionState& old,UMoverBlackboard& bb,auto&& bindingFn)->std::optional<O::Prepared5>{
                if(!f.field)return {};
                const auto inventory=D::vaultowner::Inventory11(f,seed,p1,ground,coverage,bindingFn);
                const auto support=F::traversal32::seedFieldSupport(*f.field,*target,seed,bindingFn);
                const auto source=F::traversal32::seedFieldSupport(*f.field,*offer->targets[0],seed,bindingFn);
                if(!inventory||!support||!source)return {};
                const auto nv=f.field->nextSameLease(b,b,seed.frame+1);if(!nv)return {};
                const auto& view=nv->view();const auto center=f.capsuleCenter;
                auto clear=[&](Vec2 from,Vec2 to){
                    return D::vaultowner::Clear11(*inventory,hc,from,to,view)&&
                        sweepCapsulePath(view,hc,{{from,0},{to,0}},nv->geometry(),1).evidence.status==Availability::Valid;
                };
                IndexedProvider provider(nv->geometry().features(),[&](const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& v){
                    return Clearance{clear(center,center)?Availability::Valid:Availability::Removed,v.tick,v.receipt};});
                FSimulationTickParams params;
                params.TimeStep.ServerFrame=int32(view.tick+49);params.TimeStep.BaseSimTimeMs=int32((view.tick-1)*16);
                params.TimeStep.StepMs=16;
                ActionStep step;
                if(view.tick==dep.start){
                    ClipSample clip;
                    if(!D::permitsBracedHopSuccessor(old,bound->plan,hop.Definition,view.tick)||
                       !MakeAcceptedAstAirClip(selection,hop.Definition,hopAsset,bound->plan,view,clip))return {};
                    step=beginAction(bound->plan,hop.Definition,clip,view,provider);
                    if(!D::catchmotor::HopRootWitness32(step,hop,inventory->pose,view,params,hopAsset,bb,hang,clear))return {};
                }else step=D::catchmotor::ContinueCatch32(old,hop,inventory->pose,hang,view,provider,params,hopAsset,bb);
                if(step.status!=ActionStatus::Ready||step.drive.status!=DriveStatus::Ready||
                   !clear(center,D::catchmotor::CatchStepDestination32(step.drive.command,hang,center)))return {};
                return O::Prepared5{step,*support,{anchor.anchor.x,anchor.anchor.z}};
            };
            auto prepareHopAP=[&]()->std::optional<D::AcceptedTraversalFrame>{
                const auto f=apHop();const auto& seed=ap->receipt();
                const auto m=std::find_if(seed.members.begin(),seed.members.end(),[](const auto& v){return v.player==1;});
                if(m==seed.members.end()||!m->action)return {};
                const auto prep=prepare(f,seed,ap->ground(p1),*m->action,*apBB,apBinding);if(!prep)return {};
                const auto local=ap->terrainLocalAnchor(prep->support,{float(prep->point.x),float(prep->point.z)});
                if(!local)return {};
                D::AcceptedTraversalFrame accepted{prep->step.next,D::NativeTraversalDrive{prep->step.drive.command,prep->support,*local}};
                return D::validAcceptedTraversal(accepted,p1,seed.frame+1)?std::optional<D::AcceptedTraversalFrame>(accepted):std::nullopt;
            };
            const uint64 hopBase=world.tick();uint64 hopReplayBase=hopBase;
            unsigned heldHop=0,hopFrames=0,hopReplayed=0,hopCorrections=0;
            std::vector<ApRecord5> hopHistory;
            auto stepAP=[&](const D::AcceptedTraversalFrame& accepted){
                const auto beforePose=apPose();const auto f=apHop();if(!beforePose||!f.field)return false;
                const auto tick=ap->receipt().frame+1;
                if(!ap->step(tick,{D::Input{p1,0,0,false,accepted},D::Input{p2,0,0,false}}))return false;
                const auto afterPose=apPose();const auto nv=f.field->nextSameLease(b,b,tick);
                return afterPose&&nv&&std::hypot(afterPose->p.x-beforePose->p.x,afterPose->p.z-beforePose->p.z)<=10.01&&
                    sweepCapsulePath(nv->view(),hc,{{{beforePose->p.x,beforePose->p.z},0},{{afterPose->p.x,afterPose->p.z},0}},nv->geometry(),1).evidence.status==Availability::Valid;
            };
            for(unsigned n=0;n<150&&heldHop<30;++n){
                hf=hostHop();packet=receipt();const auto prior=world.traversalAction(p1);
                VAULT5_CHECK(hf.field&&packet&&prior);
                const auto prep=prepare(hf,packet->seed,world.ground(p1),*prior,*hostBB,binding);
                const auto apCmd=prepareHopAP();
                if(!prep||!apCmd){AddError(FString::Printf(TEXT("VAULT5_BACK_REFUSE n=%u authority=%d ap=%d"),n,int32(bool(prep)),int32(bool(apCmd))));return false;}
                const auto native=world.nativeBody(prep->support);
                VAULT5_CHECK(b2Body_IsValid(native));
                const auto local=D::cm(b2Body_GetLocalPoint(native,D::meters({float(prep->point.x),float(prep->point.z)})));
                D::AcceptedTraversalFrame accepted{prep->step.next,D::NativeTraversalDrive{prep->step.drive.command,prep->support,local}};
                VAULT5_CHECK(accepted==*apCmd&&D::validAcceptedTraversal(accepted,p1,world.tick()+1));
                const auto prev=world.pose(p1);
                VAULT5_CHECK(stepAP(*apCmd)&&advance({p1,0,0,false,accepted}));
                const auto pose=world.pose(p1);const auto pp=apPose();const auto actual=world.traversalAction(p1);
                VAULT5_CHECK(pp&&actual&&D::sameAction(*actual,accepted.state)&&!world.traversalGripLost(p1)&&
                    std::hypot(pp->p.x-pose.p.x,pp->p.z-pose.p.z)<.1&&std::hypot(pose.p.x-prev.p.x,pose.p.z-prev.p.z)<=10.01);
                const auto nv=hf.field->nextSameLease(b,b,world.tick());VAULT5_CHECK(nv);
                VAULT5_CHECK(sweepCapsulePath(nv->view(),hc,{{{prev.p.x,prev.p.z},0},{{pose.p.x,pose.p.z},0}},nv->geometry(),1).evidence.status==Availability::Valid);
                hopHistory.push_back({ap->hash(),*pp,*apCmd});++hopFrames;
                if(actual->ticket.phase==Phase::Attached&&actual->ticket.held==bit(Role::Front)&&!world.ground(p1).support.id&&
                   std::hypot(pose.p.x-hang.x,pose.p.z-hang.z)<5.)++heldHop;else heldHop=0;
                // Production FrozenDomain retains only 61 receipts. Correct
                // within its actual budget rather than enlarging history.
                const uint64 tick=world.tick();
                if(tick-hopReplayBase==40||heldHop>=30){
                    VAULT5_CHECK(ap->receiptAt(hopReplayBase)&&ap->restore(hopReplayBase));
                    for(uint64 f=hopReplayBase+1;f<=tick;++f){
                        const auto& record=hopHistory[size_t(f-hopBase-1)];
                        const auto cmd=prepareHopAP();
                        VAULT5_CHECK(cmd&&*cmd==record.accepted&&stepAP(*cmd));
                        const auto replayPose=apPose();
                        VAULT5_CHECK(replayPose&&ap->hash()==record.hash&&replayPose->p.x==record.pose.p.x&&replayPose->p.z==record.pose.p.z&&replayPose->v.x==record.pose.v.x&&replayPose->v.z==record.pose.v.z);
                        ++hopReplayed;
                    }
                    hopReplayBase=tick;++hopCorrections;
                }
            }
            VAULT5_CHECK(heldHop>=30&&hopReplayed==hopFrames&&hopCorrections>=2);
            AddInfo(FString::Printf(TEXT("VAULT5_BACK_SUCCESSOR resolution=%u side=%d type=%u frames=%u held=%u replay=%u corrections=%u PASS"),unsigned(resolution),sourceSide,unsigned(hop.Definition.asset),hopFrames,heldHop,hopReplayed,hopCorrections));
        }

        AddInfo(FString::Printf(TEXT("VAULT5_FIELD resolution=%u side=%d frames=%u held=%u peak=%.6f authority_ap=1 replay=%u corrections=%u PASS"),unsigned(resolution),sourceSide,frames,held,peak,replayed,corrections));
        ++Passed;
    }
#undef VAULT5_CHECK
    return TestEqual(TEXT("four exact terrain-backed type5 owner cases"),Passed,4u);
}
// CP168: exact terrain and owner seam for the distinct Vault6 row.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault6OwnerSeam,"PWGv3.GP040.Vault6OwnerSeam",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
static bool RunVault6OwnerSeam(FAutomationTestBase& Test,bool GraphOnly){
    using namespace vault_owner_test;
    namespace O=d32::vaultowner;
#define VAULT_OWNER_CHECK(x) do{if(!Test.TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    VAULT_OWNER_CHECK(Table&&Library&&GIClass);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);VAULT_OWNER_CHECK(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=20;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=0;
    TArray<FNativeAstAirCandidate> Candidates;
    VAULT_OWNER_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,0,&G,Candidates)==EAstAirCapture::Captured);
    const auto* Candidate=Candidates.FindByPredicate([](const auto& Row){return Row.ParkourType==6;});
    VAULT_OWNER_CHECK(Candidate&&Candidate->InState==1&&Candidate->OutState==0);
    auto* Asset=Candidate->Montage.Get();VAULT_OWNER_CHECK(Asset);
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    VAULT_OWNER_CHECK(MeshAsset);
    auto* Actor=Scene->SpawnActor<ACharacter>();VAULT_OWNER_CHECK(Actor);
    auto* Mesh=Actor->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)}){
    constexpr int variant=0;
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,resolution);VAULT_OWNER_CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    VAULT_OWNER_CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));VAULT_OWNER_CHECK(chunks.size()==16);
    const int width=variant==1?80:20,top=variant==2?90:120;
    for(int kx:{-1,0}){
       F::Key key{kx,0};auto it=chunks.find(key);VAULT_OWNER_CHECK(it!=chunks.end()&&it->second);
       const auto& old=*it->second;
       std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
       const int left=kx<0?-210-width:210,right=left+width,cm=cfg.cellCmNumerator;
       const int ceilLeft=kx<0?-330:300,ceilRight=ceilLeft+30;
       for(uint16_t z=0;z<cfg.side;++z)for(uint16_t x=0;x<cfg.side;++x){
          const int wx=kx*1280+x*cm,wz=z*cm;
          auto m=old.at(x,z);
          if((wx>=left&&wx<right&&wz>=30&&wz<top)||
             (variant==2&&wx>=ceilLeft&&wx<ceilRight&&wz>=140&&wz<160)){
              VAULT_OWNER_CHECK(m==0);m=7;
          }
          cells[size_t(z)*cfg.side+x]=m;
       }
       auto next=F::Chunk::create(old.stamp(),cfg.side,std::move(cells),*reg);VAULT_OWNER_CHECK(next);
       it->second=std::move(next);
    }
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    VAULT_OWNER_CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    VAULT_OWNER_CHECK(world.capsule(p1,{-158,163},30,86,80)&&world.capsule(p2,{158,163},30,86,80));
    VAULT_OWNER_CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    const J::Origin origin{{0,0},1,2};
    VAULT_OWNER_CHECK(runtime.begin(9,1,origin));task.join();VAULT_OWNER_CHECK(runtime.pump()==J::Code::Ok);
    VAULT_OWNER_CHECK(runtime.initialReady());VAULT_OWNER_CHECK(runtime.attach(clock));
    std::vector<D::Event> events;
    auto step=runtime.step(clock.nextNative(),events);
    VAULT_OWNER_CHECK(step.stepped&&step.committed&&runtime.healthy());VAULT_OWNER_CHECK(runtime.pump()==J::Code::Ok);
    auto bundle=runtime.bundle();VAULT_OWNER_CHECK(bundle&&runtime.interactive());const auto b=bundle->bound;
    VAULT_OWNER_CHECK(b&&b->finalRoot->tick()==world.tick());
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);VAULT_OWNER_CHECK(closure);
    // Actual admitted native capsules start above the near floor.
    // Let the same coordinator/owner settle them, without new commands.
    if(variant==0)for(int i=0;i<60;++i){
        auto next=runtime.step(clock.nextNative(),events);
        VAULT_OWNER_CHECK(next.stepped&&runtime.healthy());const auto poll=runtime.pump();
        VAULT_OWNER_CHECK(poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady);
        VAULT_OWNER_CHECK(runtime.interactive());
    }
    VAULT_OWNER_CHECK(runtime.bundle()->bound==b);

    auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
    for(int side:{-1,1}){
        const auto def=O::Capture11<6>(*Candidate,Mesh,side,30,86,80);VAULT_OWNER_CHECK(def);
        const auto pawn=side>0?p1:p2;const uint64_t player=side>0?1:2;
        const Scope scope{17,9,player,1};
        const CapsuleProfile cap{def->trusted.action.profile,30,86,.01};
        const auto sourcePose=world.pose(pawn);
        const FeatureCoverage coverage=GraphOnly?FeatureCoverage{{sourcePose.p.x-300.,sourcePose.p.z-300.},
            {sourcePose.p.x+300.,sourcePose.p.z+300.}}:FeatureCoverage{{-600,-300},{600,650}};
        auto field=[&](){return F::traversal32::hostField({b,F::traversal32::stampOf(b),world.tick()},
            runtime,pawn,scope,cap,coverage,materials);};
        auto receipt=[&](){D::topology::Registry registry;registry.bodies={p1,p2};
            registry.members={{1,1,p1,0,D::Input{p1,0,0,false},0},{2,1,p2,0,D::Input{p2,0,0,false},0}};
            return runtime.capture(std::move(registry),player,W::TraversalReceipt::Version1);};
        auto binding=[&](D::Key k){return world.bindingValid(k);};
        auto current=field();VAULT_OWNER_CHECK(current.field);
        auto packet=receipt();VAULT_OWNER_CHECK(packet);
        auto front=exactFront(*current.field,{side>0?-210.:210.,120.},side);VAULT_OWNER_CHECK(front);
        const auto inv=O::Inventory11(current,packet->seed,pawn,world.ground(pawn),coverage,binding);VAULT_OWNER_CHECK(inv);
        const auto probe=O::Probe11<6>(*current.field,*inv,cap,side);VAULT_OWNER_CHECK(probe&&probe->style==0);
        VAULT_OWNER_CHECK(F::traversal32::vault11::sameTarget(probe->front,*front));
        VAULT_OWNER_CHECK(!O::Probe11<6>(*current.field,*inv,cap,-side));
        FNativeAstAirSelection chosen;chosen.Montage=Asset;chosen.ParkourType=6;
        chosen.InState=Candidate->InState;chosen.OutState=Candidate->OutState;chosen.ClimbStyle=Candidate->ClimbStyle;
        chosen.Section=1;chosen.StartTime=C::Vault11ObservedStart;chosen.Rate=1.;
        // Fixture selected clip, NOT proof of live PoseSearch. Ensure the
        // new boundary refuses uncertified start instead of coercing zero.
        auto wrong=chosen;wrong.StartTime=.066667;VAULT_OWNER_CHECK(!O::Selection11<6>(*def,wrong));
        const auto before=world.stateHash();
        const auto start=world.tick()+30;
        const auto offer=O::Offer11<6>(*def,chosen,*front,1,start,start+240,*closure,current,packet->seed,
            pawn,world.ground(pawn),cap,coverage,binding);
        VAULT_OWNER_CHECK(offer&&offer->initial&&offer->initial->position==chosen.StartTime&&world.stateHash()==before);
        VAULT_OWNER_CHECK(!C::vault11DependencyShape(*offer)&&C::vault11DependencyShape<6>(*offer));
        const auto encoded=TW::encode(*offer);VAULT_OWNER_CHECK(encoded);
        auto invalid=*offer;invalid.definition=22+uint64_t(side>0);VAULT_OWNER_CHECK(!TW::encode(invalid));
        invalid=*offer;invalid.initial.reset();VAULT_OWNER_CHECK(!TW::encode(invalid));
        const auto proof=O::Prove11<6>(*def,*offer,*closure,current,packet->seed,pawn,world.ground(pawn),cap,coverage,binding);
        VAULT_OWNER_CHECK(proof&&proof->intervals>0&&world.stateHash()==before);
        if(GraphOnly){
            const auto contact=world.ground(pawn);
            const auto graph=O::VaultRouteGraph::fromSelection(*def,chosen,*front,1,start,start+240,*closure,current,
                packet->seed,pawn,contact,cap,coverage,binding);
            VAULT_OWNER_CHECK(graph&&graph->asset()==6&&graph->profile()==cap.revision&&graph->edge().from==0&&graph->edge().to==1);
            VAULT_OWNER_CHECK(TW::encode(graph->offer())==encoded&&graph->nodes()[0].native==contact.support&&
                graph->nodes()[1].native==proof->exact.floor&&side*(graph->nodes()[1].center.x-graph->nodes()[0].center.x)<0.);
            VAULT_OWNER_CHECK(graph->terrainFreshness(current)==GraphFreshness::Current&&
                graph->witness(*def,*offer,*closure,current,packet->seed,pawn,contact,cap,coverage,binding));
            auto wrongClip=chosen;wrongClip.Rate=.9;
            VAULT_OWNER_CHECK(!O::VaultRouteGraph::fromSelection(*def,wrongClip,*front,1,start,start+240,*closure,current,
                packet->seed,pawn,contact,cap,coverage,binding));
            auto wrongCap=cap;wrongCap.halfHeightCm=60.;
            VAULT_OWNER_CHECK(!graph->witness(*def,*offer,*closure,current,packet->seed,pawn,contact,wrongCap,coverage,binding));
            auto wrongTarget=*offer;wrongTarget.targets[2]=wrongTarget.targets[0];
            VAULT_OWNER_CHECK(!graph->witness(*def,wrongTarget,*closure,current,packet->seed,pawn,contact,cap,coverage,binding));
            VAULT_OWNER_CHECK(world.stateHash()==before&&!world.traversalAction(pawn));
            const auto tick=world.tick();std::weak_ptr<const BoundFieldTraversal> weak=current.field;
            current.field.reset();VAULT_OWNER_CHECK(weak.expired());
            const auto next=runtime.step(clock.nextNative(),events);const auto poll=runtime.pump();
            VAULT_OWNER_CHECK(next.stepped&&runtime.healthy()&&runtime.interactive()&&runtime.bundle()->bound==b&&
                (poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady)&&world.tick()==tick+1);
            current=field();packet=receipt();VAULT_OWNER_CHECK(current.field&&packet);
            VAULT_OWNER_CHECK(graph->terrainFreshness(current)==GraphFreshness::NeedsRecheck&&
                !graph->witness(*def,*offer,*closure,current,packet->seed,pawn,world.ground(pawn),cap,coverage,binding));
            Test.AddInfo(FString::Printf(TEXT("C18_VAULT_GRAPH asset=6 profile=%u side=%d nodes=2 edges=1 deps=%llu"),
                unsigned(resolution),side,(unsigned long long)graph->edge().dependencies.size()));
            continue;
        }
        auto damaged=*offer;damaged.targets[2]=damaged.targets[0];
        VAULT_OWNER_CHECK(!O::Prove11<6>(*def,damaged,*closure,current,packet->seed,pawn,world.ground(pawn),cap,coverage,binding));
        VAULT_OWNER_CHECK(!O::Step11<6>(*def,*offer,*closure,current,packet->seed,pawn,world.ground(pawn),cap,coverage,nullptr,binding));
        while(world.tick()+1<start){
            auto next=runtime.step(clock.nextNative(),events);VAULT_OWNER_CHECK(next.stepped&&runtime.healthy());
            const auto poll=runtime.pump();VAULT_OWNER_CHECK(poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady);
        }
        current=field();packet=receipt();VAULT_OWNER_CHECK(current.field&&packet);
        const auto beforeStart=world.stateHash();
        const auto prepared=O::Step11<6>(*def,*offer,*closure,current,packet->seed,pawn,world.ground(pawn),cap,coverage,nullptr,binding);
        VAULT_OWNER_CHECK(prepared&&prepared->step.status==ActionStatus::Ready&&prepared->step.drive.status==DriveStatus::Ready);
        VAULT_OWNER_CHECK(prepared->step.next.clip.position==chosen.StartTime);
        VAULT_OWNER_CHECK(prepared->step.drive.command.supportRole==Role::Landing&&prepared->floor==proof->exact.floor);
        VAULT_OWNER_CHECK(world.stateHash()==beforeStart);
        Test.AddInfo(FString::Printf(TEXT("VAULT6_OWNER_SEAM profile=%u side=%d intervals=%u holds=%u support=%llu PASS"),
            unsigned(resolution),side,proof->intervals,proof->holds,(unsigned long long)prepared->floor.id));
    }
    }
#undef VAULT_OWNER_CHECK
    return true;
}
bool FGP040Vault6OwnerSeam::RunTest(const FString&){return RunVault6OwnerSeam(*this,false);}
// CP186: canonical terrain/owner admission experiment, no live registration.
// CP206: inspect original authored chooser at actual AST gaits.
// This is an asset/catalogue audit, NOT PoseSearch selection or motor admission.
// CP215: measure the native moving lead at real AST gaits. No clip/pose
// selection, production admission or speed tolerance is changed by this test.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultRunActualGaitLeadAudit,"PWGv3.GP040.VaultRunActualGaitLeadAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultRunActualGaitLeadAudit::RunTest(const FString&){
    constexpr uint64 Lead=NativeAstGroundOfferLeadTicks-1;
    static_assert(Lead>0);
    unsigned Cases=0,Passed=0;
    for(float Speed:{165.f,375.f}){
        unsigned ClearCases=0,BlockedCases=0;
        for(int Side:{-1,1})for(float Reach:{75.f,120.f,165.f,195.f,210.f,230.f,265.f,300.f}){
            ++Cases;
            const d32::Key Floor{9,1},Wall{9,2},Pawn{9,3};
            d32::World Physics(9);
            if(!Physics.box(Floor,{0,-50},{1000,50},0)||
               !Physics.box(Wall,{float(-Side*25),45},{25,45},0)||
               !Physics.capsule(Pawn,{float(Side*750),88},30,86,80)||
               !Physics.setPawn(Pawn)||!Physics.capture())return false;
            uint64 Tick=0;
            for(;Tick<30;)if(!Physics.step(++Tick,{})||!Physics.capture())return false;
            d32::Command Run;Run.type=d32::Command::Drive;Run.key=Pawn;
            Run.active=true;Run.value=-Side*Speed;
            // Natural native acceleration from rest; no velocity injection.
            for(unsigned I=0;I<480&&Side*Physics.pose(Pawn).p.x>Reach;++I)
                if(!Physics.step(++Tick,{Run})||!Physics.capture())return false;
            const auto Start=Physics.pose(Pawn);
            const auto Contact=Physics.ground(Pawn);
            const double SourceSpeed=-Side*Start.v.x,SourceReach=Side*Start.p.x;
            if(!TestTrue(TEXT("grounded actual gait source"),Contact.support==Floor&&Contact.nz>=.9f&&
                std::abs(SourceSpeed-Speed)<5.&&std::abs(Start.v.z)<1.&&
                SourceReach<=Reach&&SourceReach>=Reach-Speed/60.-.5f)){
                AddError(FString::Printf(TEXT("ACTUAL_LEAD_SOURCE_DENY side=%d gait=%.0f request=%.0f actual_reach=%.6f actual_speed=%.6f"),
                    Side,Speed,Reach,SourceReach,SourceSpeed));continue;
            }
            const uint64 Base=Tick;
            struct Row{uint64 Hash;d32::Pose Pose;bool Clear;};
            std::vector<Row> Rows;
            auto Trial=[&](bool Replay){
                if(!Physics.restore(Base))return false;
                for(uint64 I=1;I<=Lead;++I){
                    if(!Physics.step(Base+I,{Run})||!Physics.capture())return false;
                    const auto P=Physics.pose(Pawn);
                    const bool Clear=Side*P.p.x>31.&&Physics.ground(Pawn).support==Floor&&
                        Physics.freshPair(Pawn,Floor)>=-.05f&&Physics.freshPair(Pawn,Wall)>=-.05f;
                    const auto H=Physics.stateHash();
                    if(Replay){
                        const auto& R=Rows[I-1];
                        if(R.Hash!=H||R.Pose.p.x!=P.p.x||R.Pose.p.z!=P.p.z||
                           R.Pose.v.x!=P.v.x||R.Pose.v.z!=P.v.z||R.Clear!=Clear)return false;
                    }else Rows.push_back({H,P,Clear});
                }
                return true;
            };
            if(!TestTrue(TEXT("actual native lead history replays exactly"),Trial(false)&&Trial(true)))continue;
            const bool Clear=std::all_of(Rows.begin(),Rows.end(),[](const auto& R){return R.Clear;});
            const auto& End=Rows.back().Pose;
            const double Predicted=SourceReach-SourceSpeed*double(Lead)/60.;
            const double Actual=Side*End.p.x;
            ClearCases+=unsigned(Clear);BlockedCases+=unsigned(!Clear);
            AddInfo(FString::Printf(TEXT("VAULTRUN_ACTUAL_LEAD gait=%.0f side=%d requested_reach=%.0f source_reach=%.6f source_speed=%.6f lead_ticks=%llu predicted_reach=%.6f actual_reach=%.6f error=%.6f final_speed=%.6f clear=%d"),
                Speed,Side,Reach,SourceReach,SourceSpeed,(unsigned long long)Lead,Predicted,Actual,Actual-Predicted,-Side*End.v.x,int32(Clear)));
            ++Passed;
        }
        TestTrue(FString::Printf(TEXT("gait %.0f distinguishes clear from blocked lead"),Speed),ClearCases>0&&BlockedCases>0);
    }
    TestEqual(TEXT("actual gait / direction / source reach cases"),Cases,32u);
    TestEqual(TEXT("actual native lead replay cases"),Passed,32u);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultRunActualGaitChooserAudit,"PWGv3.GP040.VaultRunActualGaitChooserAudit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultRunActualGaitChooserAudit::RunTest(const FString&){
    namespace O=d32::vaultowner;
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!TestTrue(TEXT("original AST chooser and library"),Table&&Library&&GIClass))return false;
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestTrue(TEXT("isolated asset-audit world"),Scene!=nullptr))return false;
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    unsigned Captured=0;
    for(float Speed:{165.f,375.f}){
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;
        G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=Speed;
        TArray<FNativeAstAirCandidate> Candidates;
        if(!TestTrue(TEXT("original chooser captured at actual AST gait"),
            ReadAstCandidatesInWorld(Scene,Table,Library,1,&G,Candidates)==EAstAirCapture::Captured))continue;
        AddInfo(FString::Printf(TEXT("VAULTRUN_ACTUAL_CHOOSER speed=%.0f rows=%d"),Speed,Candidates.Num()));
        for(const auto& Row:Candidates){
            AddInfo(FString::Printf(TEXT("VAULTRUN_ACTUAL_ROW speed=%.0f type=%u style=%u in=%u out=%u asset=%s"),
                Speed,unsigned(Row.ParkourType),unsigned(Row.ClimbStyle),unsigned(Row.InState),unsigned(Row.OutState),
                *GetPathNameSafe(Row.Montage.Get())));
        }
        for(uint8 Type:{uint8(14),uint8(15)}){
            const auto* Candidate=Candidates.FindByPredicate([Type](const auto& Row){return Row.ParkourType==Type;});
            if(!TestTrue(FString::Printf(TEXT("original moving row %u at gait %.0f"),unsigned(Type),Speed),
                Candidate&&Candidate->InState==1&&Candidate->OutState==0))continue;
            auto* Asset=Candidate->Montage.Get();
            if(!TestTrue(TEXT("authored montage present"),Asset!=nullptr))continue;
            auto* MeshAsset=Asset->GetPreviewMesh();
            if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
            if(!TestTrue(TEXT("authored preview mesh"),MeshAsset!=nullptr))continue;
            auto* Actor=Scene->SpawnActor<ACharacter>();
            if(!TestTrue(TEXT("asset audit actor"),Actor!=nullptr))continue;
            auto* Mesh=Actor->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
            Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
            for(int Side:{-1,1}){
                const auto Run=Type==14?O::CaptureRun<14>(*Candidate,Mesh,Side,30,86,80):
                    O::CaptureRun<15>(*Candidate,Mesh,Side,30,86,80);
                if(!TestTrue(TEXT("authored warp/tail catalogue at actual gait"),bool(Run)))continue;
                const auto& D=Run->captured;
                AddInfo(FString::Printf(TEXT("VAULTRUN_ACTUAL_PROFILE speed=%.0f type=%u side=%d length=%.6f first_begin=%.6f last_end=%.6f landing=%.6f terminal=%.6f"),
                    Speed,unsigned(Type),Side,D.warp.length,D.warp.windows[0].begin,D.warp.windows[2].end,D.warpTravel,D.terminalTravel));
                ++Captured;
            }
        }
    }
    TestEqual(TEXT("actual gait/type/side catalogue cases"),Captured,8u);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultRunOwnerSeam,"PWGv3.GP040.VaultRunOwnerSeam",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
static bool RunVaultOwnerSeam(FAutomationTestBase& Test,bool Walk,bool WithObjects=false,int AuthoredLayout=0,uint8 WalkType=12,bool GraphOnly=false,bool FloatSampleOnly=false,bool ObservedWalkSample=false,bool WalkInteriorGrid=false,bool ThinRunGrid=false,bool BroadRunMissingGrid=false){
    using namespace vault_owner_test;
    namespace O=d32::vaultowner;
#define RUN_OWNER_CHECK(x) do{if(!Test.TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    RUN_OWNER_CHECK(Table&&Library&&GIClass);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);RUN_OWNER_CHECK(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    unsigned Cases=0,Passed=0;
    if(AuthoredLayout&&Walk&&!GraphOnly){
        // Sample actual 60 Hz walk approach phases. The old six-tick
        // cadence necessarily misses some of the exact 10 cm windows.
        unsigned oldMissed=0,newMissed=0;
        for(unsigned phase=0;phase<66;++phase){
            const double initial=215.+double(phase)/4.;
            bool oldHit=false,newHit=false;
            for(unsigned tick=0;tick<36;++tick){
                const double reach=initial-165.*double(tick)/60.;
                const bool valid=O::WalkLeadEntry(reach,30);
                oldHit|=valid&&tick%6==0;newHit|=valid;
            }
            oldMissed+=!oldHit;newMissed+=!newHit;
        }
        RUN_OWNER_CHECK(oldMissed>0&&newMissed==0);
        RUN_OWNER_CHECK(O::WalkLeadEntry(189.75,30)&&O::WalkLeadEntry(199.75,30)&&
            !O::WalkLeadEntry(189.74,30)&&!O::WalkLeadEntry(199.76,30)&&!O::WalkLeadEntry(195.,0));
        Test.AddInfo(FString::Printf(TEXT("VAULT12_LEAD_WINDOW old_missed=%u new_missed=%u total=66"),oldMissed,newMissed));
    }
    const bool ThinRun=WalkType==9||WalkType==10;
    const TArray<uint8> Types=BroadRunMissingGrid?TArray<uint8>{14}:(Walk||ThinRun)?TArray<uint8>{WalkType}:TArray<uint8>{14,15};
    const TArray<double> Starts=BroadRunMissingGrid?TArray<double>{double(9.f/30.f),double(11.f/30.f)}:ThinRunGrid?TArray<double>{double(7.f/30.f),double(8.f/30.f),double(9.f/30.f),double(10.f/30.f),double(11.f/30.f)}:WalkInteriorGrid&&WalkType==8?TArray<double>{double(8.f/30.f),double(9.f/30.f),double(10.f/30.f),double(11.f/30.f),double(.4f),double(13.f/30.f),double(14.f/30.f),double(.5f)}:WalkInteriorGrid&&WalkType==12?TArray<double>{double(9.f/30.f),double(10.f/30.f),double(11.f/30.f),double(.4f),double(13.f/30.f),double(14.f/30.f),double(.5f)}:WalkInteriorGrid?TArray<double>{double(9.f/30.f),double(10.f/30.f),double(11.f/30.f),double(13.f/30.f),double(14.f/30.f)}:ObservedWalkSample?TArray<double>{double(8.f/30.f)}:FloatSampleOnly?TArray<double>{double(.45f)}:ThinRun?TArray<double>{0.,.45}:Walk?TArray<double>{double(.4f),double(.5f)}:
        TArray<double>{0.,.45,C::VaultRunObserved375Early,C::VaultRunObserved375,
        C::VaultRunObserved375Type15Early,double(8.f/30.f),double(9.f/30.f),C::VaultRunObserved375Type15};
    for(uint8 Type:Types)for(double RunStart:Starts){
    if(GraphOnly&&RunStart!=(Walk?double(.4f):.45))continue;
    const float Speed=ThinRunGrid?375.f:ThinRun?300.f:Walk?165.f:RunStart==0.?150.f:(RunStart==.45||RunStart==double(.45f))?300.f:375.f;
    if(!BroadRunMissingGrid&&Speed==375.f&&(Type==14?(RunStart!=C::VaultRunObserved375Early&&RunStart!=C::VaultRunObserved375):
        !C::vaultRunObservedPose375Type15(RunStart)))continue;
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=(Type==7||Type==8||ThinRun)?20:50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=Speed;
    TArray<FNativeAstAirCandidate> Candidates;
    RUN_OWNER_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,1,&G,Candidates)==EAstAirCapture::Captured);
    const auto* Candidate=Candidates.FindByPredicate([Type](const auto& Row){return Row.ParkourType==Type;});
    RUN_OWNER_CHECK(Candidate&&Candidate->InState==1&&Candidate->OutState==0);
    auto* Asset=Candidate->Montage.Get();RUN_OWNER_CHECK(Asset);
    if(BroadRunMissingGrid){
        Test.AddInfo(FString::Printf(TEXT("VAULT14_MISSING_GRID_SAMPLE type=%u pose_start=%.17g asset=%s"),unsigned(Type),RunStart,*Asset->GetPathName()));
        for(const auto& N:Asset->Notifies)if(N.NotifyName==FName(TEXT("PoseSearchBranchIn")))
            Test.AddInfo(FString::Printf(TEXT("VAULT14_BRANCH_RANGE start=%.17g end=%.17g"),double(N.GetTime()),double(N.GetTime()+N.GetDuration())));
    }
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    RUN_OWNER_CHECK(MeshAsset);
    auto* Actor=Scene->SpawnActor<ACharacter>();RUN_OWNER_CHECK(Actor);
    auto* Mesh=Actor->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(int side:{-1,1}){
    ++Cases;
    const auto run=Type==9?O::CaptureRun<9>(*Candidate,Mesh,side,30,86,80):Type==10?O::CaptureRun<10>(*Candidate,Mesh,side,30,86,80):Type==7?O::CaptureRun<7>(*Candidate,Mesh,side,30,86,80):Type==8?O::CaptureRun<8>(*Candidate,Mesh,side,30,86,80):Type==13?O::CaptureRun<13>(*Candidate,Mesh,side,30,86,80):Walk?O::CaptureRun<12>(*Candidate,Mesh,side,30,86,80):Type==14?O::CaptureRun<14>(*Candidate,Mesh,side,30,86,80):O::CaptureRun<15>(*Candidate,Mesh,side,30,86,80);
    RUN_OWNER_CHECK(run);
    const auto& def=run->captured;
    const int width=(Type==7||Type==8||ThinRun)?20:50;
    const int frontX=-side*40,left=side<0?frontX:frontX-width,right=left+width;
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,resolution);RUN_OWNER_CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    RUN_OWNER_CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));
    RUN_OWNER_CHECK(chunks.size()==16);
    for(auto& [key,old]:chunks){
       RUN_OWNER_CHECK(old);
       std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
       const int cm=cfg.cellCmNumerator;
       for(uint16_t z=0;z<cfg.side;++z)for(uint16_t x=0;x<cfg.side;++x){
          const int wx=int(key.x)*1280+x*cm,wz=int(key.z)*1280+z*cm;
          // Real gap below the suspended obstacle: CP187 proved that the
          // solid column selects style 0, not these authored style 1 rows.
          cells[size_t(z)*cfg.side+x]=wz<30?(AuthoredLayout&&key.x>=0?42:7):
              ((wx>=left&&wx<right&&wz>=50&&wz<120)?7:0);
       }
       auto next=F::Chunk::create(old->stamp(),cfg.side,std::move(cells),*reg);RUN_OWNER_CHECK(next);
       old=std::move(next);
    }
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    RUN_OWNER_CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    RUN_OWNER_CHECK(world.capsule(p1,{float(frontX+side*(Speed==375.f?740:350)),163},30,86,80)&&world.capsule(p2,{float(side*900),163},30,86,80));
    RUN_OWNER_CHECK(world.setPawn(p1)&&world.setPawn(p2));
    const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    C::ObjectAdmission contract;contract.world=17;contract.fieldEpoch=1;contract.domainEpoch=9;
    if(AuthoredLayout){
        const auto authored=C::authoredNativeBodyAdmission32(17,9,roster,AuthoredLayout==1,AuthoredLayout==3);
        RUN_OWNER_CHECK(authored&&WithObjects);
        contract=*authored;contract.fieldEpoch=1; // actual independent isolated field epoch
        for(const auto& entry:contract.objects){
            const auto& body=entry.body;
            RUN_OWNER_CHECK(world.box(body.key,body.pose.p,body.half,body.mass,body.lock,body.friction));
        }
    }else if(WithObjects){
        // Independently authored distant moving objects. Actual Box2D
        // boxes and owner ledger, not injected fake obstacle measurements.
        for(int i:{-1,1}){
            D::topology::Body body;body.key={9,uint64_t(i<0?3:4)};body.shape=D::topology::Shape::Box;
            body.half=D::cm(D::meters({45,100}));body.mass=i<0?40.f:160.f;body.friction=.25f;
            body.pose.p=D::cm(D::meters({float(i*(ThinRun?1210:1120)),150}));
            contract.objects.push_back({{body.key,body.shape,body.half,1,1},body});
            RUN_OWNER_CHECK(world.box(body.key,body.pose.p,body.half,body.mass,false,body.friction));
        }
        RUN_OWNER_CHECK(contract.valid());
    }
    const O::VaultInventoryAdmission admission=WithObjects?O::VaultInventoryAdmission{&contract,&roster}:O::VaultInventoryAdmission{};
    const auto Mode=WithObjects?W::TraversalReceipt::Version2Owners:W::TraversalReceipt::Version1;
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    const J::Origin origin{{0,0},1,2};
    RUN_OWNER_CHECK(runtime.begin(9,1,origin));task.join();RUN_OWNER_CHECK(runtime.pump()==J::Code::Ok);
    RUN_OWNER_CHECK(runtime.initialReady());RUN_OWNER_CHECK(runtime.attach(clock));
    std::vector<D::Event> events;
    auto first=runtime.step(clock.nextNative(),events);
    RUN_OWNER_CHECK(first.stepped&&first.committed&&runtime.healthy());RUN_OWNER_CHECK(runtime.pump()==J::Code::Ok);
    auto bundle=runtime.bundle();RUN_OWNER_CHECK(bundle&&runtime.interactive());const auto b=bundle->bound;
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);RUN_OWNER_CHECK(closure);
    const D::Input drive{p1,-side*Speed,0,true};
    auto advance=[&](const D::Input& input){
        if(clock.submit(clock.nextNative(),input)!=D::SubmitResult::Accepted)return false;
        auto next=runtime.step(clock.nextNative(),events);
        if(!next.stepped||!runtime.healthy())return false;
        const auto poll=runtime.pump();
        return (poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady)&&runtime.interactive()&&runtime.bundle()->bound==b;
    };
    for(int i=0;i<60;++i)RUN_OWNER_CHECK(advance({p1,0,0,false}));
    const double requestReach=Walk?195.:Speed==150.f?195.:Speed==375.f?280.:230.;
    for(unsigned i=0;i<240&&side*(world.pose(p1).p.x-frontX)>requestReach;++i)RUN_OWNER_CHECK(advance(drive));
    const auto sourcePose=world.pose(p1);
    RUN_OWNER_CHECK(std::abs(-side*sourcePose.v.x-Speed)<5.);
    const Scope scope{17,9,1,1};const CapsuleProfile cap{def.trusted.action.profile,30,86,.01};
    const FeatureCoverage coverage{{-1250,-300},{1250,650}};
    auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
    auto field=[&](){return F::traversal32::hostField({b,F::traversal32::stampOf(b),world.tick()},
        runtime,p1,scope,cap,coverage,materials);};
    auto receipt=[&](uint64_t recipient=1)->std::optional<W::Packet>{D::topology::Registry registry;registry.bodies={p1,p2};
        for(const auto& x:contract.objects){registry.bodies.push_back(x.owner.key);registry.objectOwners.push_back(x.owner);}
        for(const auto& item:clock.lastUsed()){
            const auto& input=item.input;
            if(input.pawn!=p1&&input.pawn!=p2)return {};
            registry.members.push_back({input.pawn==p1?1u:2u,1,input.pawn,0,input,world.tick()});
        }
        if(registry.members.size()!=2)return {};
        return runtime.capture(std::move(registry),recipient,Mode);};
    auto binding=[&](D::Key k){return world.bindingValid(k);};
    auto current=field();RUN_OWNER_CHECK(current.field);auto packet=receipt();RUN_OWNER_CHECK(packet);
    const auto front=exactFront(*current.field,{double(frontX),120.},side);RUN_OWNER_CHECK(front);
    const auto inv=O::Inventory11(current,packet->seed,p1,world.ground(p1),coverage,binding,admission);RUN_OWNER_CHECK(inv);
    const auto probe=Type==9?O::Probe11<9>(*current.field,*inv,cap,side):Type==10?O::Probe11<10>(*current.field,*inv,cap,side):Type==7?O::Probe11<7>(*current.field,*inv,cap,side):Type==8?O::Probe11<8>(*current.field,*inv,cap,side):Type==13?O::Probe11<13>(*current.field,*inv,cap,side):Walk?O::Probe11<12>(*current.field,*inv,cap,side):Type==14?O::Probe11<14>(*current.field,*inv,cap,side):O::Probe11<15>(*current.field,*inv,cap,side);
    if(!Test.TestTrue(TEXT("original moving ground traces"),bool(probe))){
        Test.AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_DENY stage=probe type=%u speed=%.0f profile=%u side=%d reach=%.6f"),unsigned(Type),Speed,unsigned(resolution),side,side*(sourcePose.p.x-frontX)));continue;}
    RUN_OWNER_CHECK(F::traversal32::vault11::sameTarget(probe->front,*front));
    if(WithObjects){
        RUN_OWNER_CHECK(contract.descriptor(*packet,roster,1)&&inv->inventory.obstacles.size()==3);
        RUN_OWNER_CHECK(!O::Inventory11(current,packet->seed,p1,world.ground(p1),coverage,binding));
        auto badContract=contract;++badContract.objects[0].owner.shapeRevision;
        RUN_OWNER_CHECK(!O::Inventory11(current,packet->seed,p1,world.ground(p1),coverage,binding,O::VaultInventoryAdmission{&badContract,&roster}));
        RUN_OWNER_CHECK(!O::Inventory11(current,packet->seed,p1,world.ground(p1),coverage,[&](D::Key k){return k!=contract.objects[0].owner.key&&binding(k);},admission));
        // Reconstruct independent native state with an admitted dynamic
        // body in the approach. Original static trace must now refuse it.
        auto blocked=packet->seed;
        auto body=std::find_if(blocked.bodies.begin(),blocked.bodies.end(),[&](const auto& x){return x.key==contract.objects[0].owner.key;});
        RUN_OWNER_CHECK(body!=blocked.bodies.end());body->pose.p={float(frontX+side*100),130.f};
        auto domain=D::topology::FrozenDomain::fromAuthority(blocked);RUN_OWNER_CHECK(domain);
        auto local=[&](D::Key k){return domain->binding(k);};
        const auto& seed=domain->receipt();
        const auto blockedField=F::traversal32::seedField({b,F::traversal32::stampOf(b),seed.frame},b,seed,p1,scope,cap,coverage,materials,local);
        const auto blockedInv=O::Inventory11(blockedField,seed,p1,world.ground(p1),coverage,local,admission);
        RUN_OWNER_CHECK(blockedInv);
        const auto blockedProbe=Type==9?O::Probe11<9>(*blockedField.field,*blockedInv,cap,side):Type==10?O::Probe11<10>(*blockedField.field,*blockedInv,cap,side):Type==7?O::Probe11<7>(*blockedField.field,*blockedInv,cap,side):Type==8?O::Probe11<8>(*blockedField.field,*blockedInv,cap,side):Type==13?O::Probe11<13>(*blockedField.field,*blockedInv,cap,side):Walk?O::Probe11<12>(*blockedField.field,*blockedInv,cap,side):
            Type==14?O::Probe11<14>(*blockedField.field,*blockedInv,cap,side):O::Probe11<15>(*blockedField.field,*blockedInv,cap,side);
        RUN_OWNER_CHECK(!blockedProbe);
        RUN_OWNER_CHECK(!O::Clear11(*blockedInv,cap,blockedField.capsuleCenter,{double(frontX+side*40),blockedField.capsuleCenter.z},blockedField.field->view()));
        Test.AddInfo(FString::Printf(TEXT("VAULT_NP10_INVENTORY type=%u profile=%u side=%d objects=%d blocked=1 PASS"),unsigned(Type),unsigned(resolution),side,int(contract.objects.size())));
    }
    FNativeAstAirSelection selected;selected.Montage=Asset;selected.ParkourType=Type;
    selected.InState=Candidate->InState;selected.OutState=Candidate->OutState;selected.ClimbStyle=Candidate->ClimbStyle;
    selected.Section=1;selected.StartTime=RunStart;selected.Rate=1.;
    const uint64 start=world.tick()+30;const auto before=world.stateHash();
    const auto draft=O::RunDependency(*run,*current.field,*front,current.capsuleCenter,cap,1,start,start+300,selected.StartTime);
    RUN_OWNER_CHECK(draft&&C::vaultRunDependencyShape(*draft));
    const auto exact=O::ResolveRun(*run,*draft,*current.field,packet->seed,cap,binding);
    if(!Test.TestTrue(TEXT("exact canonical run-out corridor"),bool(exact))){
        Test.AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_DENY stage=resolve type=%u speed=%.0f profile=%u side=%d"),unsigned(Type),Speed,unsigned(resolution),side));continue;}
    const auto offer=O::OfferRun(*run,selected,*front,1,start,start+300,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding,admission);
    if(!Walk&&AuthoredLayout==3){
        const auto topCovers=[&](double x,double half){
            return std::any_of(packet->seed.segments.begin(),packet->seed.segments.end(),[&](const auto& seg){
                return seg.oneSided&&seg.a.z==30.f&&seg.b.z==30.f&&seg.a.x>seg.b.x&&seg.b.x<=x-half&&seg.a.x>=x+half;
            });
        };
        for(const auto& item:contract.objects){
            const auto pose=world.pose(item.owner.key);
            const bool floor=topCovers(pose.p.x,item.body.half.x);
            const bool oldFloor=topCovers(pose.p.x<0?-1500.:1500.,item.body.half.x);
            Test.AddInfo(FString::Printf(TEXT("VAULT_RUN_FIXTURE_FLOOR body=%llu pos=(%.3f,%.3f) vz=%.3f floor=%d old_1500_floor=%d"),(unsigned long long)item.owner.key.id,pose.p.x,pose.p.z,pose.v.z,int32(floor),int32(oldFloor)));
            const auto support=world.ground(item.owner.key);
            Test.AddInfo(FString::Printf(TEXT("VAULT_RUN_FIXTURE_NATIVE_SUPPORT body=%llu support=%llu normal=%.6f point=(%.3f,%.3f)"),(unsigned long long)item.owner.key.id,(unsigned long long)support.support.id,support.nz,support.point.x,support.point.z));
            RUN_OWNER_CHECK(support.support.id&&support.nz>.9f&&std::abs(pose.p.z-130.)<.1&&std::abs(pose.v.z)<1.);
        }
    }
    if(!Walk&&AuthoredLayout==1){
        // Diagnostic negative fixture from CP625. Measure every original
        // physical interval separately without changing the owner policy.
        const auto& g=exact->anchors.geometry;
        const auto center=current.capsuleCenter;
        const double predicted=side*(center.x-g.front.x)-double(Speed)*29./60.;
        const Vec2 entry{g.front.x+side*predicted,center.z};
        const Vec2 approach{g.front.x+side*40.,center.z},lift{approach.x,g.front.z+cap.halfHeightCm+8.};
        const Vec2 cross{g.back.x-side*(cap.radiusCm+12.),lift.z},overLanding{g.landing.x,lift.z};
        const Vec2 terminal{exact->grid.endX,g.landing.z};
        const std::array<Vec2,8> path{center,entry,approach,lift,cross,overLanding,g.landing,terminal};
        unsigned terrainFailures=0,objectFailures=0,boxFailures=0,tailFailures=0;
        for(unsigned i=0;i+1<path.size();++i){
            const auto terrain=sweepCapsulePath(current.field->view(),cap,{{path[i],0},{path[i+1],0}},current.field->geometry(),1).evidence.status;
            terrainFailures+=terrain!=Availability::Valid;
            for(const auto& body:inv->inventory.obstacles){
                auto one=inv->inventory;one.obstacles={body};
                const auto clear=one.sweepAtFrame(cap,path[i],path[i+1]);
                if(clear==Availability::Valid)continue;
                ++objectFailures;boxFailures+=body.shape==D::topology::Shape::Box;tailFailures+=i==6;
                Test.AddInfo(FString::Printf(TEXT("VAULT_NP10_SWEEP_BLOCK type=%u speed=%.0f profile=%u side=%d interval=%u body=%llu shape=%u body_x=%.3f body_z=%.3f from_x=%.3f from_z=%.3f to_x=%.3f to_z=%.3f status=%u"),unsigned(Type),Speed,unsigned(resolution),side,i,
                    (unsigned long long)body.key.id,unsigned(body.shape),body.pose.p.x,body.pose.p.z,path[i].x,path[i].z,path[i+1].x,path[i+1].z,unsigned(clear)));
            }
        }
        const TCHAR* reason=TEXT("unclassified");
        const auto proof=O::ProveRun(*run,*draft,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding,&reason,false,admission);
        Test.AddInfo(FString::Printf(TEXT("VAULT_NP10_SWEEP_DIAG type=%u speed=%.0f profile=%u side=%d terrain_fail=%u object_fail=%u box_fail=%u tail_fail=%u terminal_x=%.3f reason=%s"),unsigned(Type),Speed,unsigned(resolution),side,terrainFailures,objectFailures,boxFailures,tailFailures,terminal.x,reason));
        RUN_OWNER_CHECK(!offer&&!proof&&FCString::Strcmp(reason,TEXT("sweep"))==0&&terrainFailures==0&&objectFailures>0&&boxFailures==objectFailures&&tailFailures==objectFailures&&world.stateHash()==before);
        ++Passed;continue;
    }
    if(AuthoredLayout==2){
        const TCHAR* reason=TEXT("unclassified");
        const auto proof=O::ProveRun(*run,*draft,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding,&reason,false,admission);
        RUN_OWNER_CHECK(!offer&&!proof&&FCString::Strcmp(reason,TEXT("sweep"))==0&&world.stateHash()==before);
        if(GraphOnly)RUN_OWNER_CHECK(!O::VaultRouteGraph::fromSelection(*run,selected,*front,1,start,start+300,*closure,current,
            packet->seed,p1,world.ground(p1),cap,coverage,binding,admission));
        Test.AddInfo(FString::Printf(TEXT("VAULT12_NP10_DEFAULT_LAYOUT_BLOCKED profile=%u side=%d reason=%s PASS"),unsigned(resolution),side,reason));
        ++Passed;continue;
    }
    if(!Test.TestTrue(TEXT("actual source and lead corridor proof"),bool(offer))){
        const TCHAR* reason=TEXT("selection");
        const auto diag=O::ProveRun(*run,*draft,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding,&reason,false,admission);
        Test.AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_DENY stage=offer reason=%s proof=%d selection=%d type=%u speed=%.0f profile=%u side=%d style=%u candidate_style=%u reach=%.6f"),reason,int32(bool(diag)),int32(O::SelectionRun(*run,selected)),unsigned(Type),Speed,unsigned(resolution),side,unsigned(probe->style),unsigned(Candidate->ClimbStyle),side*(sourcePose.p.x-frontX)));continue;}
    RUN_OWNER_CHECK(world.stateHash()==before);
    if(GraphOnly){
        const auto contact=world.ground(p1);
        auto graph=O::VaultRouteGraph::fromSelection(*run,selected,*front,1,start,start+300,*closure,current,
            packet->seed,p1,contact,cap,coverage,binding,admission);
        RUN_OWNER_CHECK(graph&&graph->profile()==cap.revision&&graph->asset()==Type&&graph->edge().from==0&&graph->edge().to==1);
        RUN_OWNER_CHECK(TW::encode(graph->offer())==TW::encode(*offer));
        auto wrongClip=selected;wrongClip.Rate=.9;
        RUN_OWNER_CHECK(!O::VaultRouteGraph::fromSelection(*run,wrongClip,*front,1,start,start+300,*closure,current,
            packet->seed,p1,contact,cap,coverage,binding,admission));
        RUN_OWNER_CHECK(graph->nodes()[0].native==contact.support&&graph->nodes()[1].native==exact->anchors.floor&&
            graph->nodes()[1].center.x==exact->grid.endX&&
            graph->nodes()[1].center.x!=exact->anchors.geometry.landing.x);
        RUN_OWNER_CHECK(graph->terrainFreshness(current)==GraphFreshness::Current&&
            graph->witness(*run,*offer,*closure,current,packet->seed,p1,contact,cap,coverage,binding,admission));
        auto wrong=*offer;wrong.targets[2]=wrong.targets[0];
        RUN_OWNER_CHECK(!O::VaultRouteGraph::build(*run,wrong,*closure,current,packet->seed,p1,contact,cap,coverage,binding,admission));
        RUN_OWNER_CHECK(!graph->witness(*run,*offer,*closure,current,packet->seed,p1,D::ContactView{},cap,coverage,binding,admission));
        auto denied=[&](D::Key k){return k!=contact.support&&binding(k);};
        RUN_OWNER_CHECK(!graph->witness(*run,*offer,*closure,current,packet->seed,p1,contact,cap,coverage,denied,admission));
        auto wrongCap=cap;wrongCap.halfHeightCm=60.;
        RUN_OWNER_CHECK(!graph->witness(*run,*offer,*closure,current,packet->seed,p1,contact,wrongCap,coverage,binding,admission));
        RUN_OWNER_CHECK(world.stateHash()==before&&!world.traversalAction(p1));
        const auto oldTick=world.tick();std::weak_ptr<const BoundFieldTraversal> weak=current.field;
        current.field.reset();RUN_OWNER_CHECK(weak.expired());
        RUN_OWNER_CHECK(advance(drive)&&world.tick()==oldTick+1);
        current=field();packet=receipt();RUN_OWNER_CHECK(current.field&&packet);
        RUN_OWNER_CHECK(graph->terrainFreshness(current)==GraphFreshness::NeedsRecheck&&
            !graph->witness(*run,*offer,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding,admission));
        Test.AddInfo(FString::Printf(TEXT("C18_VAULT_GRAPH asset=%u profile=%u side=%d nodes=2 edges=1 deps=%llu source=%.6f terminal=%.6f native_objects=%d"),
            unsigned(Type),unsigned(resolution),side,(unsigned long long)graph->edge().dependencies.size(),
            graph->nodes()[0].center.x,graph->nodes()[1].center.x,int32(WithObjects)));
        ++Passed;continue;
    }
    // CP521 regression: remote command hold has expired in the latest
    // predictor state, but the original completed two-tick contact is
    // still valid historical evidence. The remote ACK must not step,
    // restore or borrow contact from the later speculative pose.
    if(!WithObjects&&Type==15&&RunStart==C::VaultRunObserved375Type15&&resolution==128&&side==1){
        const auto remotePacket=receipt(2);RUN_OWNER_CHECK(remotePacket);
        const C::InstalledField installed{closure,b->finalRoot,b,C::FieldInstall::Snapshot};
        const auto tp=closure->transportProfile();
        const auto bytes=W::encode(*remotePacket,W::Profile::Legacy,tp,W::TraversalReceipt::Version1);RUN_OWNER_CHECK(bytes);
        const W::ActionResolver resolver=[](const W::GeometryStamp&,const D::topology::Member&,uint64_t,const W::ActionStamp&)
            ->std::optional<W::ActionDependency>{return {};};
        C::ClientDomain observer(2,{},W::Profile::Legacy,W::Profile::Legacy,tp,
            W::TraversalReceipt::Version1,W::TraversalReceipt::Version1,resolver);
        RUN_OWNER_CHECK(observer.receive(*bytes,roster,installed)==C::Receive::Reseeded);
        RUN_OWNER_CHECK(!observer.remoteGroundFrame(1,1,start,roster,installed));
        for(int i=0;i<8;++i)RUN_OWNER_CHECK(observer.advance({p2,0,0,false},roster,installed));
        const auto* latest=observer.gameplay(roster,installed);RUN_OWNER_CHECK(latest&&latest->frame==remotePacket->seed.frame+8);
        const auto historic=observer.remoteGroundFrame(1,1,start,roster,installed);
        RUN_OWNER_CHECK(historic&&historic->seed->frame==remotePacket->seed.frame+2&&historic->ground.support.id);
        RUN_OWNER_CHECK(!observer.remoteGroundFrame(2,1,start,roster,installed)&&
            !observer.remoteGroundFrame(1,2,start,roster,installed)&&
            !observer.remoteGroundFrame(1,1,remotePacket->seed.frame+34,roster,installed));
        auto obsBinding=[&](D::Key k){return observer.supportBinding(k,roster,installed);};
        const auto& seed=*historic->seed;
        const auto view=F::traversal32::seedField({b,F::traversal32::stampOf(b),seed.frame},b,seed,p1,scope,cap,coverage,materials,obsBinding);
        const auto proof=O::ProveRun(*run,*offer,*closure,view,seed,p1,historic->ground,cap,coverage,obsBinding,nullptr,true);
        RUN_OWNER_CHECK(proof&&observer.gameplay(roster,installed)==latest&&world.stateHash()==before);
        Test.AddInfo(FString::Printf(TEXT("VAULTRUN_REMOTE_ACK_HISTORY confirmed=%llu historical=%llu latest=%llu PASS"),
            (unsigned long long)remotePacket->seed.frame,(unsigned long long)seed.frame,(unsigned long long)latest->frame));
    }
    const auto encoded=TW::encode(*offer,Mode);RUN_OWNER_CHECK(encoded);
    const auto decoded=TW::decode(*encoded,Mode);RUN_OWNER_CHECK(decoded&&TW::encode(*decoded,Mode)==encoded);
    if(WithObjects){
        TW::Dependencies deps(Mode);
        const auto witness=TW::StaticVaultWitness::prove(*offer,*run,*closure,contract,*packet,roster,1,current,coverage,world.ground(p1),binding);
        RUN_OWNER_CHECK(witness&&witness->authorizes(*encoded,b,packet->seed.frame));
        RUN_OWNER_CHECK(!witness->authorizes(*encoded,b,packet->seed.frame+1));
        RUN_OWNER_CHECK(deps.admit(*encoded,roster,*closure,def.trusted)==TW::Admission::Rejected);
        auto other=*offer;++other.sequence;const auto otherBytes=TW::encode(other,Mode);RUN_OWNER_CHECK(otherBytes);
        RUN_OWNER_CHECK(!witness->authorizes(*otherBytes,b,packet->seed.frame)&&deps.admit(*otherBytes,roster,*closure,def.trusted,nullptr,&*witness)==TW::Admission::Rejected);
        RUN_OWNER_CHECK(deps.admit(*encoded,roster,*closure,def.trusted,nullptr,&*witness)==TW::Admission::Accepted);
        RUN_OWNER_CHECK(deps.admit(*encoded,roster,*closure,def.trusted,nullptr,&*witness)==TW::Admission::Duplicate);
        const auto nativeBytes=W::encode(*packet,W::Profile::Legacy,closure->transportProfile(),Mode);RUN_OWNER_CHECK(nativeBytes);
        C::ClientDomain domain(1,{},W::Profile::Legacy,W::Profile::Legacy,closure->transportProfile(),Mode,Mode,
            [&](const W::GeometryStamp& g,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& action){return deps.resolve(g,m,tick,action);},
            std::make_shared<const C::ObjectAdmission>(contract));
        const C::InstalledField installed{closure,b->finalRoot,b,C::FieldInstall::Snapshot};
        RUN_OWNER_CHECK(domain.receive(*nativeBytes,roster,installed)==C::Receive::Reseeded);
        const auto* localSeed=domain.gameplay(roster,installed);RUN_OWNER_CHECK(localSeed);
        const auto keys=domain.nativeObjectBindings(*localSeed,packet->geometry,roster,installed);
        RUN_OWNER_CHECK(keys&&keys->size()==localSeed->bodies.size()+localSeed->segments.size());
        RUN_OWNER_CHECK(!domain.terrainPairBindings(*localSeed,packet->geometry,roster,installed));
        const auto remotePacket=receipt(2);RUN_OWNER_CHECK(remotePacket);
        const auto remoteBytes=W::encode(*remotePacket,W::Profile::Legacy,closure->transportProfile(),Mode);RUN_OWNER_CHECK(remoteBytes);
        C::ClientDomain observer(2,{},W::Profile::Legacy,W::Profile::Legacy,closure->transportProfile(),Mode,Mode,
            [&](const W::GeometryStamp& g,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& action){return deps.resolve(g,m,tick,action);},
            std::make_shared<const C::ObjectAdmission>(contract));
        RUN_OWNER_CHECK(observer.receive(*remoteBytes,roster,installed)==C::Receive::Reseeded);
        for(int i=0;i<8;++i)RUN_OWNER_CHECK(observer.advance({p2,0,0,false},roster,installed));
        const auto historic=observer.remoteGroundFrame(1,1,start,roster,installed);
        RUN_OWNER_CHECK(historic&&historic->seed->frame==remotePacket->seed.frame+2&&historic->ground.support.id);
        RUN_OWNER_CHECK(!observer.remoteGroundFrame(2,1,start,roster,installed)&&!observer.remoteGroundFrame(1,2,start,roster,installed));
        const auto& historicalSeed=*historic->seed;
        auto historicBinding=[&](D::Key k){return observer.supportBinding(k,roster,installed);};
        const auto historicalField=F::traversal32::seedField({b,F::traversal32::stampOf(b),historicalSeed.frame},b,historicalSeed,p1,scope,cap,coverage,materials,historicBinding);
        const auto latest=observer.gameplay(roster,installed);
        const auto remoteWitness=TW::StaticVaultWitness::prove(*offer,*run,*closure,contract,{closure->stamp(),historicalSeed,{}},roster,2,
            historicalField,coverage,historic->ground,historicBinding,true);
        RUN_OWNER_CHECK(remoteWitness&&observer.gameplay(roster,installed)==latest&&world.stateHash()==before);
        TW::Dependencies remoteDeps(Mode);
        RUN_OWNER_CHECK(remoteDeps.admit(*encoded,roster,*closure,def.trusted,nullptr,&*remoteWitness)==TW::Admission::Accepted);
        Test.AddInfo(FString::Printf(TEXT("VAULT_NP10_ACK_WITNESS type=%u side=%d profile=%u frame=%llu historical=%llu PASS"),unsigned(Type),side,unsigned(resolution),(unsigned long long)packet->seed.frame,(unsigned long long)historicalSeed.frame));
    }
    // Detached predictor reconstructed from actual authority receipt. No
    // raw solver snapshot is copied across worlds.
    auto ap=D::topology::FrozenDomain::fromAuthority(packet->seed);RUN_OWNER_CHECK(ap);
    const auto requestTick=packet->seed.frame;
    auto wrong=*offer;wrong.initial->position=.2;RUN_OWNER_CHECK(!TW::encode(wrong));
    wrong=*offer;wrong.expires=wrong.start+240;RUN_OWNER_CHECK(!TW::encode(wrong));
    wrong=*offer;wrong.targets[2]=wrong.targets[0];RUN_OWNER_CHECK(!O::ProveRun(*run,wrong,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding,nullptr,false,admission));
    auto deny=[&](const C::TerrainActionDependency& bad){const auto hash=world.stateHash();
        return !O::ProveRun(*run,bad,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding,nullptr,false,admission)&&world.stateHash()==hash;};
    wrong=*offer;++wrong.start;++wrong.expires;
    if(Speed!=375.f)RUN_OWNER_CHECK(deny(wrong));
    else{
        // An ACK on one older real completed seed can have a 31-tick
        // horizon. Verify it against independently restored native state;
        // the authority/motor must still reject this horizon.
        RUN_OWNER_CHECK(deny(wrong));
        // A newly reconstructed FrozenDomain has no live contact until
        // stepped. Use a separate predictor with a genuinely completed
        // frame, not a copied contact or fabricated seed. Shift the
        // proposed offer by two ticks so its horizon from that completed
        // frame is exactly 31; its projected corridor must still pass.
        auto ackAP=D::topology::FrozenDomain::fromAuthority(packet->seed);RUN_OWNER_CHECK(ackAP);
        RUN_OWNER_CHECK(ackAP->step(requestTick+1,{drive,D::Input{p2,0,0,false}}));
        auto ackBinding=[&](D::Key k){return ackAP->binding(k);};
        const auto& ackSeed=ackAP->receipt();
        const auto ackView=F::traversal32::seedField({b,F::traversal32::stampOf(b),ackSeed.frame},b,ackSeed,p1,scope,cap,coverage,materials,ackBinding);
        const auto ackHash=ackAP->hash();
        ++wrong.start;++wrong.expires;
        RUN_OWNER_CHECK(wrong.start-ackSeed.frame==31);
        const TCHAR* ackWhy=TEXT("unclassified");
        RUN_OWNER_CHECK(!O::ProveRun(*run,wrong,*closure,ackView,ackSeed,p1,ackAP->ground(p1),cap,coverage,ackBinding,&ackWhy,false,admission)&&FCString::Strcmp(ackWhy,TEXT("time"))==0);
        const auto oldAck=O::ProveRun(*run,wrong,*closure,ackView,ackSeed,p1,ackAP->ground(p1),cap,coverage,ackBinding,&ackWhy,true,admission);
        Test.AddInfo(FString::Printf(TEXT("VAULTRUN_ACK_HISTORY type=%u speed=%.0f profile=%u side=%d horizon=31 reason=%s ground=%llu proof=%d"),unsigned(Type),Speed,unsigned(resolution),side,ackWhy,(unsigned long long)ackAP->ground(p1).support.id,int32(bool(oldAck))));
        RUN_OWNER_CHECK(oldAck&&ackAP->hash()==ackHash&&world.stateHash()==before);
        ++wrong.start;++wrong.expires;
        RUN_OWNER_CHECK(!O::ProveRun(*run,wrong,*closure,ackView,ackSeed,p1,ackAP->ground(p1),cap,coverage,ackBinding,&ackWhy,true,admission)&&FCString::Strcmp(ackWhy,TEXT("time"))==0);
        wrong=*offer;wrong.start+=20;wrong.expires+=20;RUN_OWNER_CHECK(deny(wrong));
        wrong=*offer;wrong.asset=Type==14?15:14;
        // Wire binds definition ID to asset and outward side; a swapped
        // asset alone must fail even when its clip is syntactically valid.
        RUN_OWNER_CHECK(!TW::encode(wrong)&&deny(wrong));
        wrong.definition=2*wrong.asset+uint64_t(side>0);
        const bool OtherClip=bool(C::vaultRunStartSpeed(RunStart,wrong.asset));
        RUN_OWNER_CHECK(bool(TW::encode(wrong))==OtherClip&&deny(wrong));
        wrong=*offer;wrong.initial->position=.4;RUN_OWNER_CHECK(!TW::encode(wrong));
        wrong=*offer;wrong.initial->position=double(.43f);RUN_OWNER_CHECK(!TW::encode(wrong));
        wrong=*offer;wrong.initial->position=double(.29f);RUN_OWNER_CHECK(!TW::encode(wrong));
        RUN_OWNER_CHECK(C::vaultRunStartSpeed(RunStart,Type)==375.);
        RUN_OWNER_CHECK(C::vaultRunStartSpeed(double(.36666667f),14)==375.);
        for(int Sample=7;Sample<=11;++Sample){
            const float Pos=float(Sample)/30.f;
            RUN_OWNER_CHECK(C::vaultRunStartSpeed(double(Pos),15)==375.);
            RUN_OWNER_CHECK(!C::vaultRunStartSpeed(double(std::nextafter(Pos,1.f)),15));
        }
        RUN_OWNER_CHECK(!C::vaultRunStartSpeed(double(6.f/30.f),15));
        RUN_OWNER_CHECK(!C::vaultRunStartSpeed(C::VaultRunObserved375,15));
    }
    wrong=*offer;wrong.initial->position=ThinRun?std::nextafter(RunStart,1.):Speed==150.f?.45:0.;RUN_OWNER_CHECK(((Walk||ThinRun)?!TW::encode(wrong):bool(TW::encode(wrong)))&&deny(wrong));
    if(Walk){
        wrong=*offer;wrong.asset=14;RUN_OWNER_CHECK(!TW::encode(wrong)&&deny(wrong));
        wrong=*offer;wrong.initial->position=std::nextafter(RunStart,1.);RUN_OWNER_CHECK(!TW::encode(wrong)&&deny(wrong));
    }
    wrong=*offer;++wrong.definitionRevision;RUN_OWNER_CHECK(TW::encode(wrong)&&deny(wrong));
    wrong=*offer;++wrong.targets[2]->parameter;RUN_OWNER_CHECK(TW::encode(wrong)&&deny(wrong));
    RUN_OWNER_CHECK(!O::StepRun(*run,*offer,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,nullptr,binding,admission));
    // Do not change the actual lead policy to force acceptance.
    while(world.tick()+1<start)RUN_OWNER_CHECK(advance(drive));
    current=field();packet=receipt();RUN_OWNER_CHECK(current.field&&packet);
    const auto atStart=world.pose(p1);const auto beforeStart=world.stateHash();
    const auto prepared=O::StepRun(*run,*offer,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,nullptr,binding,admission);
    if(!Test.TestTrue(TEXT("exact moving scheduled start"),bool(prepared))){
        Test.AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_DENY stage=start type=%u speed=%.0f profile=%u side=%d reach=%.6f"),unsigned(Type),Speed,unsigned(resolution),side,side*(atStart.p.x-frontX)));continue;}
    RUN_OWNER_CHECK(prepared->step.status==ActionStatus::Ready&&prepared->step.drive.status==DriveStatus::Ready&&
        prepared->step.next.clip.position==selected.StartTime&&std::abs(prepared->step.drive.command.relativeVelocity.x-atStart.v.x)<.001&&world.stateHash()==beforeStart);
    Test.AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_SEAM type=%u speed=%.0f profile=%u side=%d request=%.6f start=%.6f end=%.6f floor=%llu PASS"),
        unsigned(Type),Speed,unsigned(resolution),side,side*(sourcePose.p.x-frontX),side*(atStart.p.x-frontX),exact->grid.endX,(unsigned long long)prepared->floor.id));
    // Full native authority action through the existing coordinator. Fresh
    // canonical receipts/obstacle inventory before each actual solver step.
    bool good=true,ended=false;unsigned holds=0,frames=0;
    double landingError=999.,tailError=999.,peak=0.,minSep=0.,maxPrepareMs=0.;
    const auto base=world.tick();
    for(unsigned i=0;i<299&&good&&!ended;++i){
        const auto old=world.traversalAction(p1);
        const auto prev=world.pose(p1);
        const auto hash=world.stateHash();
        const double t=FPlatformTime::Seconds();
        auto step=O::StepRun(*run,*offer,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,old?&*old:nullptr,binding,admission);
        maxPrepareMs=std::max(maxPrepareMs,1000.*(FPlatformTime::Seconds()-t));
        if(!step||hash!=world.stateHash()){
            Test.AddInfo(FString::Printf(TEXT("VAULTRUN_CANON_DENY stage=step type=%u speed=%.0f profile=%u side=%d tick=%u clip=%.6f x=%.6f z=%.6f vx=%.6f vz=%.6f support=%llu"),unsigned(Type),Speed,unsigned(resolution),side,i,old?old->clip.position:-1.,prev.p.x,prev.p.z,prev.v.x,prev.v.z,(unsigned long long)world.ground(p1).support.id));good=false;break;
        }
        D::AcceptedTraversalFrame accepted{step->step.next,{}};
        if(step->step.status==ActionStatus::Ready){
            const auto body=world.nativeBody(step->floor);
            if(!b2Body_IsValid(body)||b2Body_GetType(body)!=b2_staticBody){good=false;break;}
            const auto local=D::cm(b2Body_GetLocalPoint(body,D::meters({float(step->floorPoint.x),float(step->floorPoint.z)})));
            accepted.drive=D::NativeTraversalDrive{step->step.drive.command,step->floor,local};
        }
        if(!D::validAcceptedTraversal(accepted,p1,world.tick()+1)||!advance({p1,0,0,false,accepted})){
            Test.AddInfo(FString::Printf(TEXT("VAULTRUN_CANON_DENY stage=advance tick=%u"),i));good=false;break;
        }
        ++frames;
        const auto now=world.pose(p1);const auto actual=world.traversalAction(p1);
        if(!actual||!D::sameAction(*actual,accepted.state)||world.traversalGripLost(p1)){
            Test.AddInfo(FString::Printf(TEXT("VAULTRUN_CANON_DENY stage=native_state tick=%u"),i));good=false;break;
        }
        const auto nextField=current.field->nextSameLease(b,b,world.tick());
        const auto v=nextField?nextField->view():View{};
        const bool swept=nextField&&sweepCapsulePath(v,cap,{{{prev.p.x,prev.p.z},0},{{now.p.x,now.p.z},0}},nextField->geometry(),1).evidence.status==Availability::Valid;
        for(const auto& seg:packet->seed.segments)minSep=std::min(minSep,double(world.pair(p1,seg.key).minSepCm));
        minSep=std::min(minSep,double(world.freshPair(p1,p2)));
        peak=std::max(peak,std::hypot(double(now.v.x),double(now.v.z)));
        if(!swept||minSep<-.05||peak>600.01){
            Test.AddInfo(FString::Printf(TEXT("VAULTRUN_CANON_DENY stage=actual_sweep tick=%u swept=%d minsep=%.6f peak=%.6f"),i,int32(swept),minSep,peak));good=false;break;
        }
        if(old&&old->clip.position<def.warp.length&&actual->clip.position==old->clip.position)++holds;
        if(old&&old->clip.position<exact->grid.begin&&actual->clip.position>=exact->grid.begin)
            landingError=std::hypot(now.p.x-exact->anchors.geometry.landing.x,now.p.z-exact->anchors.geometry.landing.z);
        if(old&&old->clip.position<def.warp.length&&actual->clip.position==def.warp.length)
            tailError=std::abs(now.p.x-exact->grid.endX);
        ended=step->step.status==ActionStatus::Ended&&!actual->ticket.active;
        current=field();packet=receipt();
        if(!current.field||!packet){
            Test.AddInfo(FString::Printf(TEXT("VAULTRUN_CANON_DENY stage=receipt tick=%u field=%d packet=%d"),i,int32(bool(current.field)),int32(bool(packet))));
            for(const auto& obj:contract.objects){const auto q=world.pose(obj.owner.key);
                Test.AddInfo(FString::Printf(TEXT("VAULTRUN_RECEIPT_BODY key=%llu x=%.6f z=%.6f vx=%.6f vz=%.6f angle=%.9f omega=%.6f"),(unsigned long long)obj.owner.key.id,q.p.x,q.p.z,q.v.x,q.v.z,q.angle,q.omega));}
            good=false;break;
        }
    }
    const auto end=world.pose(p1);
    good=good&&ended&&holds<=12&&landingError<5.&&tailError<5.&&
        world.ground(p1).support==exact->anchors.floor&&world.ground(p1).nz>=.9f&&
        std::abs(end.v.x-exact->grid.exitV)<20.&&frames==world.tick()-base;
    Test.AddInfo(FString::Printf(TEXT("VAULTRUN_CANON type=%u speed=%.0f profile=%u side=%d frames=%u holds=%u landing_error=%.6f tail_error=%.6f peak=%.6f minsep=%.6f end=%.6f,%.6f exit=%.6f prep_max_ms=%.6f pass=%d"),
        unsigned(Type),Speed,unsigned(resolution),side,frames,holds,landingError,tailError,peak,minSep,end.p.x,end.p.z,end.v.x,maxPrepareMs,int32(good)));
    Test.TestTrue(TEXT("full canonical native moving action and terminal release"),good);
    if(!good)continue;
    auto apBinding=[&](D::Key k){return ap->binding(k);};
    auto apField=[&](){const auto& seed=ap->receipt();
        return F::traversal32::seedField({b,F::traversal32::stampOf(b),seed.frame},b,seed,p1,scope,cap,coverage,materials,apBinding);};
    auto apPose=[&](){const auto& seed=ap->receipt();
        auto it=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& x){return x.key==p1;});
        return it==seed.bodies.end()?D::Pose{}:it->pose;};
    bool apGood=true;unsigned apFrames=0,apHolds=0,apReplayed=0;uint64_t apEnd=0;
    for(uint64_t f=requestTick+1;apGood&&f<start;++f){
        apGood=ap->step(f,{drive,D::Input{p2,0,0,false}});
        if(apGood&&f==requestTick+2){
            const auto view=apField();const auto hash=ap->hash();
            apGood=view.field&&O::ProveRun(*run,*decoded,*closure,view,ap->receipt(),p1,ap->ground(p1),cap,coverage,apBinding,nullptr,false,admission)&&ap->hash()==hash;
        }
    }
    const auto apStart=apPose();
    struct ApRecord {uint64_t hash;D::Pose pose;ActionState action;};
    std::vector<ApRecord> records;
    auto predict=[&](uint64_t f)->bool{
        const auto& seed=ap->receipt();const auto view=apField();
        const auto m=std::find_if(seed.members.begin(),seed.members.end(),[&](const auto& x){return x.capsule==p1;});
        if(!view.field||m==seed.members.end())return false;
        const auto hash=ap->hash();const auto prev=apPose();
        const auto step=O::StepRun(*run,*decoded,*closure,view,seed,p1,ap->ground(p1),cap,coverage,m->action?&*m->action:nullptr,apBinding,admission);
        if(!step||hash!=ap->hash())return false;
        D::AcceptedTraversalFrame accepted{step->step.next,{}};
        if(step->step.status==ActionStatus::Ready){
            const auto local=ap->terrainLocalAnchor(step->floor,{float(step->floorPoint.x),float(step->floorPoint.z)});
            if(!local)return false;
            accepted.drive=D::NativeTraversalDrive{step->step.drive.command,step->floor,*local};
        }
        if(!D::validAcceptedTraversal(accepted,p1,f)||!ap->step(f,{D::Input{p1,0,0,false,accepted},D::Input{p2,0,0,false}}))return false;
        const auto now=apPose();const auto nextView=view.field->nextSameLease(b,b,f);
        if(!nextView||sweepCapsulePath(nextView->view(),cap,{{{prev.p.x,prev.p.z},0},{{now.p.x,now.p.z},0}},nextView->geometry(),1).evidence.status!=Availability::Valid||
           std::hypot(double(now.v.x),double(now.v.z))>600.01)return false;
        const auto& after=ap->receipt();
        const auto own=std::find_if(after.members.begin(),after.members.end(),[&](const auto& x){return x.capsule==p1;});
        if(own==after.members.end()||!own->action||!D::sameAction(*own->action,accepted.state))return false;
        return true;
    };
    auto record=[&]()->std::optional<ApRecord>{
        const auto& seed=ap->receipt();const auto m=std::find_if(seed.members.begin(),seed.members.end(),[&](const auto& x){return x.capsule==p1;});
        if(m==seed.members.end()||!m->action)return {};
        return ApRecord{ap->hash(),apPose(),*m->action};
    };
    uint64_t replayBase=start-1;double apLanding=999.,apTail=999.;
    for(uint64_t f=start;apGood&&f<start+299;++f){
        apGood=predict(f);
        if(!apGood){Test.AddInfo(FString::Printf(TEXT("VAULTRUN_AP_DENY type=%u speed=%.0f profile=%u side=%d tick=%llu"),unsigned(Type),Speed,unsigned(resolution),side,(unsigned long long)(f-start)));break;}
        const auto row=record();if(!row){apGood=false;break;}
        if(!records.empty()){
            const auto& prev=records.back().action;
            if(prev.clip.position<def.warp.length&&row->action.clip.position==prev.clip.position)++apHolds;
            if(prev.clip.position<exact->grid.begin&&row->action.clip.position>=exact->grid.begin)
                apLanding=std::hypot(row->pose.p.x-exact->anchors.geometry.landing.x,row->pose.p.z-exact->anchors.geometry.landing.z);
            if(prev.clip.position<def.warp.length&&row->action.clip.position==def.warp.length)
                apTail=std::abs(row->pose.p.x-exact->grid.endX);
        }
        records.push_back(*row);++apFrames;
        if(!row->action.ticket.active)apEnd=f;
        if(f-replayBase==40||apEnd){
            apGood=ap->restore(replayBase);
            for(uint64_t j=replayBase+1;apGood&&j<=f;++j){
                apGood=predict(j);const auto actual=apGood?record():std::nullopt;
                const auto& expected=records[size_t(j-start)];
                apGood=actual&&actual->hash==expected.hash&&actual->pose.p.x==expected.pose.p.x&&actual->pose.p.z==expected.pose.p.z&&
                    actual->pose.v.x==expected.pose.v.x&&actual->pose.v.z==expected.pose.v.z&&D::sameAction(actual->action,expected.action);
                if(apGood)++apReplayed;
            }
            replayBase=f;
        }
        if(apEnd)break;
    }
    const auto apFinal=apPose();const double divergence=std::hypot(apFinal.p.x-end.p.x,apFinal.p.z-end.p.z);
    apGood=apGood&&apEnd==world.tick()&&apFrames==apReplayed&&apHolds<=12&&apLanding<5.&&apTail<5.&&
        divergence<5.&&ap->ground(p1).support==exact->anchors.floor&&std::abs(apFinal.v.x-exact->grid.exitV)<20.;
    Test.AddInfo(FString::Printf(TEXT("VAULTRUN_AP type=%u speed=%.0f profile=%u side=%d frames=%u replayed=%u holds=%u start=%.6f landing=%.6f tail=%.6f divergence=%.6f exit=%.6f pass=%d"),
        unsigned(Type),Speed,unsigned(resolution),side,apFrames,apReplayed,apHolds,side*(apStart.p.x-frontX),apLanding,apTail,divergence,apFinal.v.x,int32(apGood)));
    Test.TestTrue(TEXT("independent cold predictor full native action and exact historical replay"),apGood);Passed+=unsigned(apGood);
    }
    }
#undef RUN_OWNER_CHECK
    const unsigned Expected=BroadRunMissingGrid?8u:ThinRunGrid?20u:WalkInteriorGrid&&WalkType==8?32u:WalkInteriorGrid&&WalkType==12?28u:WalkInteriorGrid?20u:ObservedWalkSample?4u:FloatSampleOnly?(ThinRun?4u:8u):GraphOnly?(Walk||ThinRun?4u:8u):(Walk||ThinRun)?8u:44u;
    Test.TestEqual(TEXT("both profiles, types, speeds, sides"),Cases,Expected);
    Test.TestEqual(TEXT("canonical moving owner scoped cases"),Passed,Expected);
    return true;
}
bool FGP040VaultRunOwnerSeam::RunTest(const FString&){return RunVaultOwnerSeam(*this,false);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultLocalGraph,"PWGv3.GP040.C18.VaultLocalGraph",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultLocalGraph::RunTest(const FString&){
    const bool stationary=RunStationaryVaultOwnerSeam(*this,true);
    const bool moving=RunVaultOwnerSeam(*this,true,true,1,12,true);
    const bool blocked=RunVaultOwnerSeam(*this,true,true,2,12,true);
    return stationary&&moving&&blocked;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultLocalGraphExtended,"PWGv3.GP040.C18.VaultLocalGraphExtended",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultLocalGraphExtended::RunTest(const FString&){
    // New graph projections only; CP652 already covers 11/12.
    // Use existing admitted owner layouts and one authored start per type.
    bool ok=RunVault6OwnerSeam(*this,true);
    for(uint8 type:{uint8(7),uint8(8),uint8(13)})
        ok=RunVaultOwnerSeam(*this,true,true,0,type,true)&&ok;
    for(uint8 type:{uint8(9),uint8(10)})
        ok=RunVaultOwnerSeam(*this,false,true,0,type,true)&&ok;
    // NP10 authored positive run fixture (both 14 and 15).
    ok=RunVaultOwnerSeam(*this,false,true,3,14,true)&&ok;
    return ok;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault12OwnerSeam,"PWGv3.GP040.C05.Vault12OwnerSeam",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault12OwnerSeam::RunTest(const FString&){return RunVaultOwnerSeam(*this,true);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault8NP10Owner,"PWGv3.GP040.C05.Vault8NP10Owner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault8NP10Owner::RunTest(const FString&){return RunVaultOwnerSeam(*this,true,true,0,8);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault7NP10Owner,"PWGv3.GP040.C05.Vault7NP10Owner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault7NP10Owner::RunTest(const FString&){return RunVaultOwnerSeam(*this,true,true,0,7);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault9NP10Owner,"PWGv3.GP040.C05.Vault9NP10Owner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault9NP10Owner::RunTest(const FString&){return RunVaultOwnerSeam(*this,false,true,0,9);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault10NP10Owner,"PWGv3.GP040.C05.Vault10NP10Owner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault10NP10Owner::RunTest(const FString&){return RunVaultOwnerSeam(*this,false,true,0,10);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultFloatSampleNP10,"PWGv3.GP040.C05.VaultFloatSampleNP10",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultFloatSampleNP10::RunTest(const FString&){
    const bool Nine=RunVaultOwnerSeam(*this,false,true,0,9,false,true);
    const bool Ten=RunVaultOwnerSeam(*this,false,true,0,10,false,true);
    const bool Broad=RunVaultOwnerSeam(*this,false,true,3,12,false,true);
    return Nine&&Ten&&Broad;
}
// Actual thin fixture geometry uses the existing material seam and
// extended NP10 authored boxes, not the uniform-floor owner fixture.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040ThinVaultNP10Fixture,"PWGv3.GP040.C05.ThinVaultNP10Fixture",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040ThinVaultNP10Fixture::RunTest(const FString&){
    const bool Seven=RunVaultOwnerSeam(*this,true,true,3,7);
    const bool Eight=RunVaultOwnerSeam(*this,true,true,3,8);
    const bool Nine=RunVaultOwnerSeam(*this,false,true,3,9);
    const bool Ten=RunVaultOwnerSeam(*this,false,true,3,10);
    return Seven&&Eight&&Nine&&Ten;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault10RunGrid,"PWGv3.GP040.C05.Vault10RunGrid",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault10RunGrid::RunTest(const FString&){
    namespace C=vault_owner_test::C;
    for(int i=7;i<=11;++i){
        const float p=float(i)/30.f;
        TestTrue(TEXT("exact actual run grid"),C::vaultRunStartSpeed(double(p),10)==375.);
        TestFalse(TEXT("neighbor below refused"),bool(C::vaultRunStartSpeed(double(std::nextafter(p,0.f)),10)));
        TestFalse(TEXT("neighbor above refused"),bool(C::vaultRunStartSpeed(double(std::nextafter(p,1.f)),10)));
        TestTrue(TEXT("independent Vault9 grid admitted"),C::vaultRunStartSpeed(double(p),9)==375.);
    }
    TestFalse(TEXT("outside lower bound refused"),bool(C::vaultRunStartSpeed(double(6.f/30.f),10)));
    TestFalse(TEXT("outside upper bound refused"),bool(C::vaultRunStartSpeed(double(12.f/30.f),10)));
    for(uint64_t a:{9u,10u}){
        TestTrue(TEXT("original 300 zero retained"),C::vaultRunStartSpeed(0.,a)==300.);
        TestTrue(TEXT("original 300 .45 retained"),C::vaultRunStartSpeed(.45,a)==300.);
        TestTrue(TEXT("original 300 float .45 retained"),C::vaultRunStartSpeed(double(.45f),a)==300.);
    }
    return RunVaultOwnerSeam(*this,false,false,0,10,false,false,false,false,true);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault9RunGrid,"PWGv3.GP040.C05.Vault9RunGrid",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault9RunGrid::RunTest(const FString&){
    namespace C=vault_owner_test::C;
    for(int i=7;i<=11;++i){
        const float p=float(i)/30.f;
        TestTrue(TEXT("exact actual Vault9 run grid"),C::vaultRunStartSpeed(double(p),9)==375.);
        TestFalse(TEXT("neighbor below refused"),bool(C::vaultRunStartSpeed(double(std::nextafter(p,0.f)),9)));
        TestFalse(TEXT("neighbor above refused"),bool(C::vaultRunStartSpeed(double(std::nextafter(p,1.f)),9)));
    }
    TestFalse(TEXT("outside lower bound refused"),bool(C::vaultRunStartSpeed(double(6.f/30.f),9)));
    TestFalse(TEXT("outside upper bound refused"),bool(C::vaultRunStartSpeed(double(12.f/30.f),9)));
    TestTrue(TEXT("original 300 zero retained"),C::vaultRunStartSpeed(0.,9)==300.);
    TestTrue(TEXT("original 300 .45 retained"),C::vaultRunStartSpeed(.45,9)==300.);
    TestTrue(TEXT("original 300 float .45 retained"),C::vaultRunStartSpeed(double(.45f),9)==300.);
    return RunVaultOwnerSeam(*this,false,false,0,9,false,false,false,false,true);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault14MissingRunGrid,"PWGv3.GP040.C05.Vault14MissingRunGrid",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault14MissingRunGrid::RunTest(const FString&){
    namespace C=vault_owner_test::C;
    // CP514/517 physically proved 10/30 and 12/30, CP478/483 selected 9/30.
    // Only the two missing authored 30Hz samples, both directions/profiles.
    for(int i=9;i<=12;++i)
        TestTrue(TEXT("previously admitted 375 sample"),C::vaultRunStartSpeed(double(float(i)/30.f),14)==375.);
    return RunVaultOwnerSeam(*this,false,false,0,14,false,false,false,false,false,true);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault12NP10Owner,"PWGv3.GP040.C05.Vault12NP10Owner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault12NP10Owner::RunTest(const FString&){return RunVaultOwnerSeam(*this,true,true);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault13NP10Owner,"PWGv3.GP040.C05.Vault13NP10Owner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault13NP10Owner::RunTest(const FString&){return RunVaultOwnerSeam(*this,true,true,0,13);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault13ObservedStart,"PWGv3.GP040.C05.Vault13ObservedStart",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault13ObservedStart::RunTest(const FString&){
    const float p=8.f/30.f;
    TestTrue(TEXT("exact actual CP812 start"),vault_owner_test::C::vaultRunStartSpeed(double(p),13)==165.);
    TestFalse(TEXT("neighbor below refused"),bool(vault_owner_test::C::vaultRunStartSpeed(double(std::nextafter(p,0.f)),13)));
    TestFalse(TEXT("neighbor above refused"),bool(vault_owner_test::C::vaultRunStartSpeed(double(std::nextafter(p,1.f)),13)));
    TestFalse(TEXT("other walk asset not widened"),bool(vault_owner_test::C::vaultRunStartSpeed(double(p),12)));
    TestFalse(TEXT("unrounded double refused"),bool(vault_owner_test::C::vaultRunStartSpeed(8./30.,13)));
    return RunVaultOwnerSeam(*this,true,false,0,13,false,false,true);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault7ObservedStart,"PWGv3.GP040.C05.Vault7ObservedStart",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault7ObservedStart::RunTest(const FString&){
    const float p=8.f/30.f;
    TestTrue(TEXT("exact actual CP815 start"),vault_owner_test::C::vaultRunStartSpeed(double(p),7)==165.);
    TestFalse(TEXT("neighbor below refused"),bool(vault_owner_test::C::vaultRunStartSpeed(double(std::nextafter(p,0.f)),7)));
    TestFalse(TEXT("neighbor above refused"),bool(vault_owner_test::C::vaultRunStartSpeed(double(std::nextafter(p,1.f)),7)));
    TestTrue(TEXT("independently proved Vault8 grid"),vault_owner_test::C::vaultRunStartSpeed(double(p),8)==165.);
    TestFalse(TEXT("unrounded double refused"),bool(vault_owner_test::C::vaultRunStartSpeed(8./30.,7)));
    return RunVaultOwnerSeam(*this,true,false,0,7,false,false,true);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultWalkInteriorGrid,"PWGv3.GP040.C05.VaultWalkInteriorGrid",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultWalkInteriorGrid::RunTest(const FString&){
    namespace C=vault_owner_test::C;
    for(uint64_t asset:{7u,13u}){
        for(int i=8;i<=15;++i){
            const float p=float(i)/30.f;
            TestTrue(TEXT("exact grid"),C::vaultRunStartSpeed(double(p),asset)==165.);
            TestFalse(TEXT("neighbor below refused"),bool(C::vaultRunStartSpeed(double(std::nextafter(p,0.f)),asset)));
            TestFalse(TEXT("neighbor above refused"),bool(C::vaultRunStartSpeed(double(std::nextafter(p,1.f)),asset)));
        }
        TestFalse(TEXT("outside lower bound refused"),bool(C::vaultRunStartSpeed(double(7.f/30.f),asset)));
        TestFalse(TEXT("outside upper bound refused"),bool(C::vaultRunStartSpeed(double(16.f/30.f),asset)));
    }
    for(int i:{8,9,10,11,13,14})
        TestTrue(TEXT("independently proved Vault8 grid"),C::vaultRunStartSpeed(double(float(i)/30.f),8)==165.);
    TestFalse(TEXT("unproved Vault12 below observed lower bound"),bool(C::vaultRunStartSpeed(double(8.f/30.f),12)));
    const bool seven=RunVaultOwnerSeam(*this,true,false,0,7,false,false,false,true);
    const bool thirteen=RunVaultOwnerSeam(*this,true,false,0,13,false,false,false,true);
    return seven&&thirteen;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault12WalkInteriorGrid,"PWGv3.GP040.C05.Vault12WalkInteriorGrid",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault12WalkInteriorGrid::RunTest(const FString&){
    namespace C=vault_owner_test::C;
    // CP820 selected 9/30 at 165 cm/s. Upper endpoint .5f already proved in CP616/617.
    for(int i=9;i<=15;++i){
        const float p=float(i)/30.f;
        TestTrue(TEXT("exact Vault12 grid"),C::vaultRunStartSpeed(double(p),12)==165.);
        TestFalse(TEXT("neighbor below refused"),bool(C::vaultRunStartSpeed(double(std::nextafter(p,0.f)),12)));
        TestFalse(TEXT("neighbor above refused"),bool(C::vaultRunStartSpeed(double(std::nextafter(p,1.f)),12)));
    }
    TestFalse(TEXT("lower unobserved sample refused"),bool(C::vaultRunStartSpeed(double(8.f/30.f),12)));
    TestFalse(TEXT("upper unproved sample refused"),bool(C::vaultRunStartSpeed(double(16.f/30.f),12)));
    for(int i:{8,9,10,11,13,14})
        TestTrue(TEXT("independently proved Vault8 grid"),C::vaultRunStartSpeed(double(float(i)/30.f),8)==165.);
    return RunVaultOwnerSeam(*this,true,false,0,12,false,false,false,true);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault8WalkInteriorGrid,"PWGv3.GP040.C05.Vault8WalkInteriorGrid",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault8WalkInteriorGrid::RunTest(const FString&){
    namespace C=vault_owner_test::C;
    // CP843 original AST selected 11/30; certify the whole finite sister walk grid.
    for(int i=8;i<=15;++i){
        const float p=float(i)/30.f;
        TestTrue(TEXT("exact Vault8 grid"),C::vaultRunStartSpeed(double(p),8)==165.);
        TestFalse(TEXT("neighbor below refused"),bool(C::vaultRunStartSpeed(double(std::nextafter(p,0.f)),8)));
        TestFalse(TEXT("neighbor above refused"),bool(C::vaultRunStartSpeed(double(std::nextafter(p,1.f)),8)));
    }
    TestFalse(TEXT("lower unproved sample refused"),bool(C::vaultRunStartSpeed(double(7.f/30.f),8)));
    TestFalse(TEXT("upper unproved sample refused"),bool(C::vaultRunStartSpeed(double(16.f/30.f),8)));
    return RunVaultOwnerSeam(*this,true,false,0,8,false,false,false,true);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault12NP10AuthoredFixture,"PWGv3.GP040.C05.Vault12NP10AuthoredFixture",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault12NP10AuthoredFixture::RunTest(const FString&){
    const bool blocked=RunVaultOwnerSeam(*this,true,true,2);
    return RunVaultOwnerSeam(*this,true,true,1)&&blocked;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultRunNP10AuthoredFixture,"PWGv3.GP040.C05.VaultRunNP10AuthoredFixture",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultRunNP10AuthoredFixture::RunTest(const FString&){
    const bool blocked=RunVaultOwnerSeam(*this,false,true,1);
    return RunVaultOwnerSeam(*this,false,true,3)&&blocked;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault15SourceSeam,"PWGv3.GP040.Vault15SourceSeam",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault15SourceSeam::RunTest(const FString&){
    using namespace vault_owner_test;
    namespace O=d32::vaultowner;
#define RUN_OWNER_CHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    RUN_OWNER_CHECK(Table&&Library&&GIClass);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);RUN_OWNER_CHECK(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    unsigned Cases=0,Passed=0;
    {
    constexpr uint8 Type=15;
    constexpr double RunStart=C::VaultRunObserved375Type15;
    constexpr float Speed=375.f;
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=Speed;
    TArray<FNativeAstAirCandidate> Candidates;
    RUN_OWNER_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,1,&G,Candidates)==EAstAirCapture::Captured);
    const auto* Candidate=Candidates.FindByPredicate([Type](const auto& Row){return Row.ParkourType==Type;});
    RUN_OWNER_CHECK(Candidate&&Candidate->InState==1&&Candidate->OutState==0);
    auto* Asset=Candidate->Montage.Get();RUN_OWNER_CHECK(Asset);
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    RUN_OWNER_CHECK(MeshAsset);
    auto* Actor=Scene->SpawnActor<ACharacter>();RUN_OWNER_CHECK(Actor);
    auto* Mesh=Actor->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(int side:{-1,1})for(bool gap:{false,true}){
    ++Cases;
    const auto run=Type==14?O::CaptureRun<14>(*Candidate,Mesh,side,30,86,80):O::CaptureRun<15>(*Candidate,Mesh,side,30,86,80);
    RUN_OWNER_CHECK(run);
    const auto& def=run->captured;
    const int frontX=-side*150,left=side<0?frontX:frontX-50,right=left+50;
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,resolution);RUN_OWNER_CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    RUN_OWNER_CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));
    RUN_OWNER_CHECK(chunks.size()==16);
    for(auto& [key,old]:chunks){
       RUN_OWNER_CHECK(old);
       std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
       const int cm=cfg.cellCmNumerator;
       for(uint16_t z=0;z<cfg.side;++z)for(uint16_t x=0;x<cfg.side;++x){
          const int wx=int(key.x)*1280+x*cm,wz=int(key.z)*1280+z*cm;
          // Real gap below the suspended obstacle: CP187 proved that the
          // solid column selects style 0, not these authored style 1 rows.
          cells[size_t(z)*cfg.side+x]=wz<30?((gap&&wx>=0&&wx<10)?0:(wx<0?7:42)):
              ((wx>=left&&wx<right&&wz>=50&&wz<120)?7:0);
       }
       auto next=F::Chunk::create(old->stamp(),cfg.side,std::move(cells),*reg);RUN_OWNER_CHECK(next);
       old=std::move(next);
    }
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    RUN_OWNER_CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    RUN_OWNER_CHECK(world.capsule(p1,{float(frontX+side*(Speed==375.f?740:350)),163},30,86,80)&&world.capsule(p2,{float(side*900),163},30,86,80));
    RUN_OWNER_CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    const J::Origin origin{{0,0},1,2};
    RUN_OWNER_CHECK(runtime.begin(9,1,origin));task.join();RUN_OWNER_CHECK(runtime.pump()==J::Code::Ok);
    RUN_OWNER_CHECK(runtime.initialReady());RUN_OWNER_CHECK(runtime.attach(clock));
    std::vector<D::Event> events;
    auto first=runtime.step(clock.nextNative(),events);
    RUN_OWNER_CHECK(first.stepped&&first.committed&&runtime.healthy());RUN_OWNER_CHECK(runtime.pump()==J::Code::Ok);
    auto bundle=runtime.bundle();RUN_OWNER_CHECK(bundle&&runtime.interactive());const auto b=bundle->bound;
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);RUN_OWNER_CHECK(closure);
    const D::Input drive{p1,-side*Speed,0,true};
    auto advance=[&](const D::Input& input){
        if(clock.submit(clock.nextNative(),input)!=D::SubmitResult::Accepted)return false;
        auto next=runtime.step(clock.nextNative(),events);
        if(!next.stepped||!runtime.healthy())return false;
        const auto poll=runtime.pump();
        return (poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady)&&runtime.interactive()&&runtime.bundle()->bound==b;
    };
    for(int i=0;i<60;++i)RUN_OWNER_CHECK(advance({p1,0,0,false}));
    const double requestReach=Speed==150.f?195.:Speed==375.f?280.:230.;
    for(unsigned i=0;i<240&&side*(world.pose(p1).p.x-frontX)>requestReach;++i)RUN_OWNER_CHECK(advance(drive));
    const auto sourcePose=world.pose(p1);
    RUN_OWNER_CHECK(std::abs(-side*sourcePose.v.x-Speed)<5.);
    const Scope scope{17,9,1,1};const CapsuleProfile cap{def.trusted.action.profile,30,86,.01};
    const FeatureCoverage coverage{{-1250,-300},{1250,650}};
    auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
    auto field=[&](){return F::traversal32::hostField({b,F::traversal32::stampOf(b),world.tick()},
        runtime,p1,scope,cap,coverage,materials);};
    auto receipt=[&](uint64_t recipient=1)->std::optional<W::Packet>{D::topology::Registry registry;registry.bodies={p1,p2};
        for(const auto& item:clock.lastUsed()){
            const auto& input=item.input;
            if(input.pawn!=p1&&input.pawn!=p2)return {};
            registry.members.push_back({input.pawn==p1?1u:2u,1,input.pawn,0,input,world.tick()});
        }
        if(registry.members.size()!=2)return {};
        return runtime.capture(std::move(registry),recipient,W::TraversalReceipt::Version1);};
    auto binding=[&](D::Key k){return world.bindingValid(k);};
    auto current=field();RUN_OWNER_CHECK(current.field);auto packet=receipt();RUN_OWNER_CHECK(packet);
    const auto front=exactFront(*current.field,{double(frontX),120.},side);RUN_OWNER_CHECK(front);
    const auto inv=O::Inventory11(current,packet->seed,p1,world.ground(p1),coverage,binding);RUN_OWNER_CHECK(inv);
    const auto probe=Type==14?O::Probe11<14>(*current.field,*inv,cap,side):O::Probe11<15>(*current.field,*inv,cap,side);
    if(!TestTrue(TEXT("original moving ground traces"),bool(probe))){
        AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_DENY stage=probe type=%u speed=%.0f profile=%u side=%d reach=%.6f"),unsigned(Type),Speed,unsigned(resolution),side,side*(sourcePose.p.x-frontX)));continue;}
    RUN_OWNER_CHECK(F::traversal32::vault11::sameTarget(probe->front,*front));
    FNativeAstAirSelection selected;selected.Montage=Asset;selected.ParkourType=Type;
    selected.InState=Candidate->InState;selected.OutState=Candidate->OutState;selected.ClimbStyle=Candidate->ClimbStyle;
    selected.Section=1;selected.StartTime=RunStart;selected.Rate=1.;
    const uint64 start=world.tick()+30;const auto before=world.stateHash();
    const auto draft=O::RunDependency(*run,*current.field,*front,current.capsuleCenter,cap,1,start,start+300,selected.StartTime);
    RUN_OWNER_CHECK(draft&&C::vaultRunDependencyShape(*draft));
    const auto exact=O::ResolveRun(*run,*draft,*current.field,packet->seed,cap,binding);
    if(!TestTrue(TEXT("exact canonical run-out corridor"),bool(exact))){
        AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_DENY stage=resolve type=%u speed=%.0f profile=%u side=%d"),unsigned(Type),Speed,unsigned(resolution),side));continue;}
    // Actual source reaches across the x0 material boundary. First
    // distinguish the prior single-run guard and actual disconnected floor.
    const auto contact=world.ground(p1);
    const auto source=std::find_if(packet->seed.segments.begin(),packet->seed.segments.end(),[&](const auto& q){return q.key==contact.support;});
    RUN_OWNER_CHECK(source!=packet->seed.segments.end());
    const double entry=sourcePose.p.x-side*375.*29./60.;
    RUN_OWNER_CHECK((sourcePose.p.x>0)!=(entry>0));
    RUN_OWNER_CHECK(std::min(double(sourcePose.p.x),entry)<source->b.x+cap.radiusCm||
        std::max(double(sourcePose.p.x),entry)>source->a.x-cap.radiusCm);
    const TCHAR* seamReason=TEXT("unclassified");
    const auto seamProof=O::ProveRun(*run,*draft,*closure,current,packet->seed,p1,contact,cap,coverage,binding,&seamReason);
    AddInfo(FString::Printf(TEXT("VAULT15_SOURCE_SEAM profile=%u side=%d gap=%d x=%.6f entry=%.6f support=%llu reason=%s proof=%d"),
        unsigned(resolution),side,int32(gap),sourcePose.p.x,entry,(unsigned long long)contact.support.id,seamReason,int32(bool(seamProof))));
    if(gap){
        RUN_OWNER_CHECK(!seamProof&&FCString::Strcmp(seamReason,TEXT("source_margin"))==0&&world.stateHash()==before);
        ++Passed;continue;
    }
    RUN_OWNER_CHECK(seamProof);
    const auto offer=O::OfferRun(*run,selected,*front,1,start,start+300,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding);
    if(!TestTrue(TEXT("actual source and lead corridor proof"),bool(offer))){
        const TCHAR* reason=TEXT("selection");
        const auto diag=O::ProveRun(*run,*draft,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding,&reason);
        AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_DENY stage=offer reason=%s proof=%d selection=%d type=%u speed=%.0f profile=%u side=%d style=%u candidate_style=%u reach=%.6f"),reason,int32(bool(diag)),int32(O::SelectionRun(*run,selected)),unsigned(Type),Speed,unsigned(resolution),side,unsigned(probe->style),unsigned(Candidate->ClimbStyle),side*(sourcePose.p.x-frontX)));continue;}
    RUN_OWNER_CHECK(world.stateHash()==before);
    const auto encoded=TW::encode(*offer);RUN_OWNER_CHECK(encoded);
    const auto decoded=TW::decode(*encoded);RUN_OWNER_CHECK(decoded&&TW::encode(*decoded)==encoded);
    // Detached predictor reconstructed from actual authority receipt. No
    // raw solver snapshot is copied across worlds.
    auto ap=D::topology::FrozenDomain::fromAuthority(packet->seed);RUN_OWNER_CHECK(ap);
    const auto requestTick=packet->seed.frame;
    RUN_OWNER_CHECK(!O::StepRun(*run,*offer,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,nullptr,binding));
    // Do not change the actual lead policy to force acceptance.
    while(world.tick()+1<start)RUN_OWNER_CHECK(advance(drive));
    current=field();packet=receipt();RUN_OWNER_CHECK(current.field&&packet);
    const auto atStart=world.pose(p1);const auto beforeStart=world.stateHash();
    const auto prepared=O::StepRun(*run,*offer,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,nullptr,binding);
    if(!TestTrue(TEXT("exact moving scheduled start"),bool(prepared))){
        AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_DENY stage=start type=%u speed=%.0f profile=%u side=%d reach=%.6f"),unsigned(Type),Speed,unsigned(resolution),side,side*(atStart.p.x-frontX)));continue;}
    RUN_OWNER_CHECK(prepared->step.status==ActionStatus::Ready&&prepared->step.drive.status==DriveStatus::Ready&&
        prepared->step.next.clip.position==selected.StartTime&&std::abs(prepared->step.drive.command.relativeVelocity.x-atStart.v.x)<.001&&world.stateHash()==beforeStart);
    AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_SEAM type=%u speed=%.0f profile=%u side=%d request=%.6f start=%.6f end=%.6f floor=%llu PASS"),
        unsigned(Type),Speed,unsigned(resolution),side,side*(sourcePose.p.x-frontX),side*(atStart.p.x-frontX),exact->grid.endX,(unsigned long long)prepared->floor.id));
    // Full native authority action through the existing coordinator. Fresh
    // canonical receipts/obstacle inventory before each actual solver step.
    bool good=true,ended=false;unsigned holds=0,frames=0;
    double landingError=999.,tailError=999.,peak=0.,minSep=0.,maxPrepareMs=0.;
    const auto base=world.tick();
    for(unsigned i=0;i<299&&good&&!ended;++i){
        const auto old=world.traversalAction(p1);
        const auto prev=world.pose(p1);
        const auto hash=world.stateHash();
        const double t=FPlatformTime::Seconds();
        auto step=O::StepRun(*run,*offer,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,old?&*old:nullptr,binding);
        maxPrepareMs=std::max(maxPrepareMs,1000.*(FPlatformTime::Seconds()-t));
        if(!step||hash!=world.stateHash()){
            AddInfo(FString::Printf(TEXT("VAULTRUN_CANON_DENY stage=step type=%u speed=%.0f profile=%u side=%d tick=%u clip=%.6f x=%.6f z=%.6f vx=%.6f vz=%.6f support=%llu"),unsigned(Type),Speed,unsigned(resolution),side,i,old?old->clip.position:-1.,prev.p.x,prev.p.z,prev.v.x,prev.v.z,(unsigned long long)world.ground(p1).support.id));good=false;break;
        }
        D::AcceptedTraversalFrame accepted{step->step.next,{}};
        if(step->step.status==ActionStatus::Ready){
            const auto body=world.nativeBody(step->floor);
            if(!b2Body_IsValid(body)||b2Body_GetType(body)!=b2_staticBody){good=false;break;}
            const auto local=D::cm(b2Body_GetLocalPoint(body,D::meters({float(step->floorPoint.x),float(step->floorPoint.z)})));
            accepted.drive=D::NativeTraversalDrive{step->step.drive.command,step->floor,local};
        }
        if(!D::validAcceptedTraversal(accepted,p1,world.tick()+1)||!advance({p1,0,0,false,accepted})){
            AddInfo(FString::Printf(TEXT("VAULTRUN_CANON_DENY stage=advance tick=%u"),i));good=false;break;
        }
        ++frames;
        const auto now=world.pose(p1);const auto actual=world.traversalAction(p1);
        if(!actual||!D::sameAction(*actual,accepted.state)||world.traversalGripLost(p1)){
            AddInfo(FString::Printf(TEXT("VAULTRUN_CANON_DENY stage=native_state tick=%u"),i));good=false;break;
        }
        const auto nextField=current.field->nextSameLease(b,b,world.tick());
        const auto v=nextField?nextField->view():View{};
        const bool swept=nextField&&sweepCapsulePath(v,cap,{{{prev.p.x,prev.p.z},0},{{now.p.x,now.p.z},0}},nextField->geometry(),1).evidence.status==Availability::Valid;
        for(const auto& seg:packet->seed.segments)minSep=std::min(minSep,double(world.pair(p1,seg.key).minSepCm));
        minSep=std::min(minSep,double(world.freshPair(p1,p2)));
        peak=std::max(peak,std::hypot(double(now.v.x),double(now.v.z)));
        if(!swept||minSep<-.05||peak>600.01){
            AddInfo(FString::Printf(TEXT("VAULTRUN_CANON_DENY stage=actual_sweep tick=%u swept=%d minsep=%.6f peak=%.6f"),i,int32(swept),minSep,peak));good=false;break;
        }
        if(old&&old->clip.position<def.warp.length&&actual->clip.position==old->clip.position)++holds;
        if(old&&old->clip.position<exact->grid.begin&&actual->clip.position>=exact->grid.begin)
            landingError=std::hypot(now.p.x-exact->anchors.geometry.landing.x,now.p.z-exact->anchors.geometry.landing.z);
        if(old&&old->clip.position<def.warp.length&&actual->clip.position==def.warp.length)
            tailError=std::abs(now.p.x-exact->grid.endX);
        ended=step->step.status==ActionStatus::Ended&&!actual->ticket.active;
        current=field();packet=receipt();
        if(!current.field||!packet){AddInfo(FString::Printf(TEXT("VAULTRUN_CANON_DENY stage=receipt tick=%u field=%d packet=%d"),i,int32(bool(current.field)),int32(bool(packet))));good=false;break;}
    }
    const auto end=world.pose(p1);
    good=good&&ended&&holds<=12&&landingError<5.&&tailError<5.&&
        world.ground(p1).support==exact->anchors.floor&&world.ground(p1).nz>=.9f&&
        std::abs(end.v.x-exact->grid.exitV)<20.&&frames==world.tick()-base;
    AddInfo(FString::Printf(TEXT("VAULTRUN_CANON type=%u speed=%.0f profile=%u side=%d frames=%u holds=%u landing_error=%.6f tail_error=%.6f peak=%.6f minsep=%.6f end=%.6f,%.6f exit=%.6f prep_max_ms=%.6f pass=%d"),
        unsigned(Type),Speed,unsigned(resolution),side,frames,holds,landingError,tailError,peak,minSep,end.p.x,end.p.z,end.v.x,maxPrepareMs,int32(good)));
    TestTrue(TEXT("full canonical native moving action and terminal release"),good);
    if(!good)continue;
    auto apBinding=[&](D::Key k){return ap->binding(k);};
    auto apField=[&](){const auto& seed=ap->receipt();
        return F::traversal32::seedField({b,F::traversal32::stampOf(b),seed.frame},b,seed,p1,scope,cap,coverage,materials,apBinding);};
    auto apPose=[&](){const auto& seed=ap->receipt();
        auto it=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& x){return x.key==p1;});
        return it==seed.bodies.end()?D::Pose{}:it->pose;};
    bool apGood=true;unsigned apFrames=0,apHolds=0,apReplayed=0;uint64_t apEnd=0;
    for(uint64_t f=requestTick+1;apGood&&f<start;++f){
        apGood=ap->step(f,{drive,D::Input{p2,0,0,false}});
        if(apGood&&f==requestTick+2){
            const auto view=apField();const auto hash=ap->hash();
            apGood=view.field&&O::ProveRun(*run,*decoded,*closure,view,ap->receipt(),p1,ap->ground(p1),cap,coverage,apBinding)&&ap->hash()==hash;
        }
    }
    const auto apStart=apPose();
    struct ApRecord {uint64_t hash;D::Pose pose;ActionState action;};
    std::vector<ApRecord> records;
    auto predict=[&](uint64_t f)->bool{
        const auto& seed=ap->receipt();const auto view=apField();
        const auto m=std::find_if(seed.members.begin(),seed.members.end(),[&](const auto& x){return x.capsule==p1;});
        if(!view.field||m==seed.members.end())return false;
        const auto hash=ap->hash();const auto prev=apPose();
        const auto step=O::StepRun(*run,*decoded,*closure,view,seed,p1,ap->ground(p1),cap,coverage,m->action?&*m->action:nullptr,apBinding);
        if(!step||hash!=ap->hash())return false;
        D::AcceptedTraversalFrame accepted{step->step.next,{}};
        if(step->step.status==ActionStatus::Ready){
            const auto local=ap->terrainLocalAnchor(step->floor,{float(step->floorPoint.x),float(step->floorPoint.z)});
            if(!local)return false;
            accepted.drive=D::NativeTraversalDrive{step->step.drive.command,step->floor,*local};
        }
        if(!D::validAcceptedTraversal(accepted,p1,f)||!ap->step(f,{D::Input{p1,0,0,false,accepted},D::Input{p2,0,0,false}}))return false;
        const auto now=apPose();const auto nextView=view.field->nextSameLease(b,b,f);
        if(!nextView||sweepCapsulePath(nextView->view(),cap,{{{prev.p.x,prev.p.z},0},{{now.p.x,now.p.z},0}},nextView->geometry(),1).evidence.status!=Availability::Valid||
           std::hypot(double(now.v.x),double(now.v.z))>600.01)return false;
        const auto& after=ap->receipt();
        const auto own=std::find_if(after.members.begin(),after.members.end(),[&](const auto& x){return x.capsule==p1;});
        if(own==after.members.end()||!own->action||!D::sameAction(*own->action,accepted.state))return false;
        return true;
    };
    auto record=[&]()->std::optional<ApRecord>{
        const auto& seed=ap->receipt();const auto m=std::find_if(seed.members.begin(),seed.members.end(),[&](const auto& x){return x.capsule==p1;});
        if(m==seed.members.end()||!m->action)return {};
        return ApRecord{ap->hash(),apPose(),*m->action};
    };
    uint64_t replayBase=start-1;double apLanding=999.,apTail=999.;
    for(uint64_t f=start;apGood&&f<start+299;++f){
        apGood=predict(f);
        if(!apGood){AddInfo(FString::Printf(TEXT("VAULTRUN_AP_DENY type=%u speed=%.0f profile=%u side=%d tick=%llu"),unsigned(Type),Speed,unsigned(resolution),side,(unsigned long long)(f-start)));break;}
        const auto row=record();if(!row){apGood=false;break;}
        if(!records.empty()){
            const auto& prev=records.back().action;
            if(prev.clip.position<def.warp.length&&row->action.clip.position==prev.clip.position)++apHolds;
            if(prev.clip.position<exact->grid.begin&&row->action.clip.position>=exact->grid.begin)
                apLanding=std::hypot(row->pose.p.x-exact->anchors.geometry.landing.x,row->pose.p.z-exact->anchors.geometry.landing.z);
            if(prev.clip.position<def.warp.length&&row->action.clip.position==def.warp.length)
                apTail=std::abs(row->pose.p.x-exact->grid.endX);
        }
        records.push_back(*row);++apFrames;
        if(!row->action.ticket.active)apEnd=f;
        if(f-replayBase==40||apEnd){
            apGood=ap->restore(replayBase);
            for(uint64_t j=replayBase+1;apGood&&j<=f;++j){
                apGood=predict(j);const auto actual=apGood?record():std::nullopt;
                const auto& expected=records[size_t(j-start)];
                apGood=actual&&actual->hash==expected.hash&&actual->pose.p.x==expected.pose.p.x&&actual->pose.p.z==expected.pose.p.z&&
                    actual->pose.v.x==expected.pose.v.x&&actual->pose.v.z==expected.pose.v.z&&D::sameAction(actual->action,expected.action);
                if(apGood)++apReplayed;
            }
            replayBase=f;
        }
        if(apEnd)break;
    }
    const auto apFinal=apPose();const double divergence=std::hypot(apFinal.p.x-end.p.x,apFinal.p.z-end.p.z);
    apGood=apGood&&apEnd==world.tick()&&apFrames==apReplayed&&apHolds<=12&&apLanding<5.&&apTail<5.&&
        divergence<5.&&ap->ground(p1).support==exact->anchors.floor&&std::abs(apFinal.v.x-exact->grid.exitV)<20.;
    AddInfo(FString::Printf(TEXT("VAULTRUN_AP type=%u speed=%.0f profile=%u side=%d frames=%u replayed=%u holds=%u start=%.6f landing=%.6f tail=%.6f divergence=%.6f exit=%.6f pass=%d"),
        unsigned(Type),Speed,unsigned(resolution),side,apFrames,apReplayed,apHolds,side*(apStart.p.x-frontX),apLanding,apTail,divergence,apFinal.v.x,int32(apGood)));
    TestTrue(TEXT("independent cold predictor full native action and exact historical replay"),apGood);Passed+=unsigned(apGood);
    }
    }
#undef RUN_OWNER_CHECK
    TestEqual(TEXT("both profiles, types, speeds, sides"),Cases,8u);
    TestEqual(TEXT("canonical moving owner scoped cases"),Passed,8u);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultLandingMutation,"PWGv3.GP040.C13.VaultLandingMutation",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultLandingMutation::RunTest(const FString&){
    using namespace vault_owner_test;
    namespace O=d32::vaultowner;
#define RUN_OWNER_CHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    RUN_OWNER_CHECK(Table&&Library&&GIClass);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);RUN_OWNER_CHECK(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    unsigned Cases=0,Passed=0;
    {
    constexpr uint8 Type=14;
    constexpr double RunStart=0.;
    constexpr float Speed=150.f;
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=Speed;
    TArray<FNativeAstAirCandidate> Candidates;
    RUN_OWNER_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,1,&G,Candidates)==EAstAirCapture::Captured);
    const auto* Candidate=Candidates.FindByPredicate([Type](const auto& Row){return Row.ParkourType==Type;});
    RUN_OWNER_CHECK(Candidate&&Candidate->InState==1&&Candidate->OutState==0);
    auto* Asset=Candidate->Montage.Get();RUN_OWNER_CHECK(Asset);
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    RUN_OWNER_CHECK(MeshAsset);
    auto* Actor=Scene->SpawnActor<ACharacter>();RUN_OWNER_CHECK(Actor);
    auto* Mesh=Actor->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(int side:{1}){
    ++Cases;
    const auto run=Type==14?O::CaptureRun<14>(*Candidate,Mesh,side,30,86,80):O::CaptureRun<15>(*Candidate,Mesh,side,30,86,80);
    RUN_OWNER_CHECK(run);
    const auto& def=run->captured;
    const int frontX=-side*40,left=side<0?frontX:frontX-50,right=left+50;
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,resolution);RUN_OWNER_CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    RUN_OWNER_CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));
    RUN_OWNER_CHECK(chunks.size()==16);
    for(auto& [key,old]:chunks){
       RUN_OWNER_CHECK(old);
       std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
       const int cm=cfg.cellCmNumerator;
       for(uint16_t z=0;z<cfg.side;++z)for(uint16_t x=0;x<cfg.side;++x){
          const int wx=int(key.x)*1280+x*cm,wz=int(key.z)*1280+z*cm;
          // Real gap below the suspended obstacle: CP187 proved that the
          // solid column selects style 0, not these authored style 1 rows.
          cells[size_t(z)*cfg.side+x]=(wz<30||(wx>=left&&wx<right&&wz>=50&&wz<120))?7:0;
       }
       auto next=F::Chunk::create(old->stamp(),cfg.side,std::move(cells),*reg);RUN_OWNER_CHECK(next);
       old=std::move(next);
    }
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    RUN_OWNER_CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    RUN_OWNER_CHECK(world.capsule(p1,{float(frontX+side*(Speed==375.f?740:350)),163},30,86,80)&&world.capsule(p2,{float(side*900),163},30,86,80));
    RUN_OWNER_CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    const J::Origin origin{{0,0},1,2};
    RUN_OWNER_CHECK(runtime.begin(9,1,origin));task.join();RUN_OWNER_CHECK(runtime.pump()==J::Code::Ok);
    RUN_OWNER_CHECK(runtime.initialReady());RUN_OWNER_CHECK(runtime.attach(clock));
    std::vector<D::Event> events;
    auto first=runtime.step(clock.nextNative(),events);
    RUN_OWNER_CHECK(first.stepped&&first.committed&&runtime.healthy());RUN_OWNER_CHECK(runtime.pump()==J::Code::Ok);
    auto bundle=runtime.bundle();RUN_OWNER_CHECK(bundle&&runtime.interactive());const auto b=bundle->bound;
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);RUN_OWNER_CHECK(closure);
    const D::Input drive{p1,-side*Speed,0,true};
    auto advance=[&](const D::Input& input){
        if(clock.submit(clock.nextNative(),input)!=D::SubmitResult::Accepted)return false;
        auto next=runtime.step(clock.nextNative(),events);
        if(!next.stepped||!runtime.healthy())return false;
        const auto poll=runtime.pump();
        return (poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady)&&runtime.interactive()&&runtime.bundle()->bound==b;
    };
    for(int i=0;i<60;++i)RUN_OWNER_CHECK(advance({p1,0,0,false}));
    const double requestReach=Speed==150.f?195.:Speed==375.f?280.:230.;
    for(unsigned i=0;i<240&&side*(world.pose(p1).p.x-frontX)>requestReach;++i)RUN_OWNER_CHECK(advance(drive));
    const auto sourcePose=world.pose(p1);
    RUN_OWNER_CHECK(std::abs(-side*sourcePose.v.x-Speed)<5.);
    const Scope scope{17,9,1,1};const CapsuleProfile cap{def.trusted.action.profile,30,86,.01};
    const FeatureCoverage coverage{{-1250,-300},{1250,650}};
    auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
    auto field=[&](){return F::traversal32::hostField({b,F::traversal32::stampOf(b),world.tick()},
        runtime,p1,scope,cap,coverage,materials);};
    auto receipt=[&](uint64_t recipient=1)->std::optional<W::Packet>{D::topology::Registry registry;registry.bodies={p1,p2};
        for(const auto& item:clock.lastUsed()){
            const auto& input=item.input;
            if(input.pawn!=p1&&input.pawn!=p2)return {};
            registry.members.push_back({input.pawn==p1?1u:2u,1,input.pawn,0,input,world.tick()});
        }
        if(registry.members.size()!=2)return {};
        return runtime.capture(std::move(registry),recipient,W::TraversalReceipt::Version1);};
    auto binding=[&](D::Key k){return world.bindingValid(k);};
    auto current=field();RUN_OWNER_CHECK(current.field);auto packet=receipt();RUN_OWNER_CHECK(packet);
    const auto front=exactFront(*current.field,{double(frontX),120.},side);RUN_OWNER_CHECK(front);
    const auto inv=O::Inventory11(current,packet->seed,p1,world.ground(p1),coverage,binding);RUN_OWNER_CHECK(inv);
    const auto probe=Type==14?O::Probe11<14>(*current.field,*inv,cap,side):O::Probe11<15>(*current.field,*inv,cap,side);
    if(!TestTrue(TEXT("original moving ground traces"),bool(probe))){
        AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_DENY stage=probe type=%u speed=%.0f profile=%u side=%d reach=%.6f"),unsigned(Type),Speed,unsigned(resolution),side,side*(sourcePose.p.x-frontX)));continue;}
    RUN_OWNER_CHECK(F::traversal32::vault11::sameTarget(probe->front,*front));
    FNativeAstAirSelection selected;selected.Montage=Asset;selected.ParkourType=Type;
    selected.InState=Candidate->InState;selected.OutState=Candidate->OutState;selected.ClimbStyle=Candidate->ClimbStyle;
    selected.Section=1;selected.StartTime=RunStart;selected.Rate=1.;
    const uint64 start=world.tick()+30;const auto before=world.stateHash();
    const auto draft=O::RunDependency(*run,*current.field,*front,current.capsuleCenter,cap,1,start,start+300,selected.StartTime);
    RUN_OWNER_CHECK(draft&&C::vaultRunDependencyShape(*draft));
    const auto exact=O::ResolveRun(*run,*draft,*current.field,packet->seed,cap,binding);
    if(!TestTrue(TEXT("exact canonical run-out corridor"),bool(exact))){
        AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_DENY stage=resolve type=%u speed=%.0f profile=%u side=%d"),unsigned(Type),Speed,unsigned(resolution),side));continue;}
    const auto offer=O::OfferRun(*run,selected,*front,1,start,start+300,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding);
    if(!TestTrue(TEXT("actual source and lead corridor proof"),bool(offer))){
        const TCHAR* reason=TEXT("selection");
        const auto diag=O::ProveRun(*run,*draft,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,binding,&reason);
        AddInfo(FString::Printf(TEXT("VAULTRUN_OWNER_DENY stage=offer reason=%s proof=%d selection=%d type=%u speed=%.0f profile=%u side=%d style=%u candidate_style=%u reach=%.6f"),reason,int32(bool(diag)),int32(O::SelectionRun(*run,selected)),unsigned(Type),Speed,unsigned(resolution),side,unsigned(probe->style),unsigned(Candidate->ClimbStyle),side*(sourcePose.p.x-frontX)));continue;}
    RUN_OWNER_CHECK(world.stateHash()==before);

    // Reproduce an actual selected, admitted Vault motor; no synthetic
    // action dependency or native contact, no new field writer.
    while(world.tick()+1<start)RUN_OWNER_CHECK(advance(drive));
    current=field();packet=receipt();RUN_OWNER_CHECK(current.field&&packet);
    auto motor=[&]()->std::optional<D::AcceptedTraversalFrame>{
        const auto old=world.traversalAction(p1);
        auto step=O::StepRun(*run,*offer,*closure,current,packet->seed,p1,world.ground(p1),cap,coverage,old?&*old:nullptr,binding);
        if(!step||step->step.status!=ActionStatus::Ready)return {};
        const auto body=world.nativeBody(step->floor);
        if(!b2Body_IsValid(body)||b2Body_GetType(body)!=b2_staticBody)return {};
        const auto local=D::cm(b2Body_GetLocalPoint(body,D::meters({float(step->floorPoint.x),float(step->floorPoint.z)})));
        D::AcceptedTraversalFrame accepted{step->step.next,D::NativeTraversalDrive{step->step.drive.command,step->floor,local}};
        return D::validAcceptedTraversal(accepted,p1,world.tick()+1)?std::optional<D::AcceptedTraversalFrame>(accepted):std::nullopt;
    };
    for(unsigned i=0;i<20;++i){
        auto accepted=motor();RUN_OWNER_CHECK(accepted&&advance({p1,0,0,false,*accepted}));
        current=field();packet=receipt();RUN_OWNER_CHECK(current.field&&packet);
    }
    const auto held=world.traversalAction(p1);
    RUN_OWNER_CHECK(held&&held->ticket.active&&held->clip.position<exact->grid.begin);
    const auto queued=motor();RUN_OWNER_CHECK(queued);
    // Remove a physical strip around the actual measured landing point.
    // The full old landing surface is gone, not just a forged revision.
    J::Request req;req.key=b->id.content.request;req.key.id=1;req.authorityPlayer=1;
    req.intentTick=clock.tick();req.baseTransaction=1;
    const auto& cfg0=b->finalRoot->config();
    const int cell=int(cfg0.cellCmNumerator);
    const int lo=int(std::floor((exact->anchors.floorPoint.x-40.)/cell));
    const int hi=int(std::floor((exact->anchors.floorPoint.x+40.)/cell));
    for(int x=lo;x<=hi;++x)for(int z=0;z<30;z+=cell){
        const auto address=A::addressFromLocalCm(cfg0,origin,double(x*cell)+.5,double(z)+.5);
        RUN_OWNER_CHECK(address);
        const auto chunk=b->finalRoot->chunks().find(address->chunk);RUN_OWNER_CHECK(chunk!=b->finalRoot->chunks().end());
        const auto material=chunk->second->at(address->x,address->z);
        RUN_OWNER_CHECK(b->finalRoot->registry().find(material)&&b->finalRoot->registry().find(material)->solid);
        req.cells.push_back({*address,chunk->second->stamp(),material});
    }
    // Match the existing canonical request contract: owner, row, column.
    std::sort(req.cells.begin(),req.cells.end(),[](const auto& a,const auto& b){return A::j1prep::addressLess(a.address,b.address);});
    RUN_OWNER_CHECK(!req.cells.empty()&&runtime.submit(req).code==J::Code::Pending);
    task.join();
    const auto preparation=runtime.pump();
    AddInfo(FString::Printf(TEXT("VAULT_LANDING_PREPARE profile=%u status=%d ready=%d cells=%d"),
        unsigned(resolution),int(preparation),int(runtime.readyForCommit()),int(req.cells.size())));
    RUN_OWNER_CHECK(preparation==J::Code::Ok&&runtime.readyForCommit());
    RUN_OWNER_CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,*queued})==D::SubmitResult::Accepted);
    const auto cut=runtime.step(clock.nextNative(),events);
    RUN_OWNER_CHECK(cut.stepped&&cut.committed&&cut.grips.empty()&&cut.nativeGrips.empty()&&runtime.healthy());
    RUN_OWNER_CHECK(!world.traversalAction(p1));
    for(const auto& item:clock.lastUsed())if(item.input.pawn==p1)RUN_OWNER_CHECK(!item.input.traversal);
    RUN_OWNER_CHECK(runtime.pump()==J::Code::Ok);
    const auto next=runtime.bundle()->bound;RUN_OWNER_CHECK(next&&next->id.content.nextTx==2);
    for(const auto& request:req.cells){
        const auto chunk=next->finalRoot->chunks().find(request.address.chunk);
        RUN_OWNER_CHECK(chunk!=next->finalRoot->chunks().end()&&chunk->second->at(request.address.x,request.address.z)==0);
    }
    const auto newClosure=C::GeometryClosure::deriveVerified(next,*active);RUN_OWNER_CHECK(newClosure);
    const auto actual=receipt();RUN_OWNER_CHECK(actual&&newClosure->matches(*actual));
    const auto newField=F::traversal32::hostField({next,F::traversal32::stampOf(next),world.tick()},
        runtime,p1,scope,cap,coverage,materials);
    RUN_OWNER_CHECK(newField.field&&!O::ResolveRun(*run,*offer,*newField.field,actual->seed,cap,binding));
    RUN_OWNER_CHECK(!O::StepRun(*run,*offer,*newClosure,newField,actual->seed,p1,world.ground(p1),cap,coverage,&*held,binding));
    const auto wire=W::encode(*actual,W::Profile::Legacy,newClosure->transportProfile(),W::TraversalReceipt::Version1);RUN_OWNER_CHECK(wire);
    const auto hydrated=W::decode(*wire,W::Profile::Legacy,newClosure->transportProfile(),W::TraversalReceipt::Version1);RUN_OWNER_CHECK(hydrated);
    auto ap=D::topology::FrozenDomain::fromAuthority(hydrated->seed);RUN_OWNER_CHECK(ap);
    RUN_OWNER_CHECK(!ap->receipt().members.front().action);
    const auto recovered=W::encode({actual->geometry,ap->receipt(),{}},W::Profile::Legacy,newClosure->transportProfile(),W::TraversalReceipt::Version1);
    RUN_OWNER_CHECK(recovered&&*recovered==*wire);
    AddInfo(FString::Printf(TEXT("VAULT_LANDING_MUTATION profile=%u sequence=%llu activation=%llu cells=%d stale_motor_retired=1 PASS"),
        unsigned(resolution),(unsigned long long)held->ticket.plan.sequence,(unsigned long long)next->id.activationTick,int(req.cells.size())));
    ++Passed;
    }
    }
#undef RUN_OWNER_CHECK
    TestEqual(TEXT("physical landing removal cases"),Cases,2u);
    TestEqual(TEXT("native CAS abort and corrected AP cases"),Passed,2u);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VaultDistinctContract,"PWGv3.GP040.C05.VaultDistinctContract",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VaultDistinctContract::RunTest(const FString&){
    namespace V=pwg::traversal::vault11;
    namespace M=d32::vaultmotor;
#define VC_CHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    VC_CHECK(Table&&Library&&GIClass);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);VC_CHECK(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    // The existing selector identifies a PoseSearch winner by its first
    // occurrence in Search, not by an invented duplicate asset ID.
    // Test actual chooser rows for the distinct grounded vs hang contract.
    unsigned AliasCases=0;
    for(double Speed:{165.,375.})for(double Landing:{90.,200.})for(uint8 Style:{uint8(0),uint8(1)}){
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=Landing;G.LedgeType=1;G.NextClimbStyle=Style;G.CharacterMovementSpeed=Speed;
        TArray<FNativeAstAirCandidate> Rows;
        VC_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,Style,&G,Rows)==EAstAirCapture::Captured);
        const auto* A=Rows.FindByPredicate([](const auto& R){return R.ParkourType==15;});
        const auto* B=Rows.FindByPredicate([](const auto& R){return R.ParkourType==16;});
        VC_CHECK(A&&B&&A->Montage.IsValid()&&A->Montage==B->Montage);
        TArray<UObject*> Search;for(const auto& R:Rows)Search.Add(R.Montage.Get());
        const int32 Index=Search.IndexOfByKey(B->Montage.Get());
        VC_CHECK(Index!=INDEX_NONE&&Rows[Index].ParkourType==15);
        VC_CHECK(A->InState==B->InState&&A->OutState==B->OutState);
        VC_CHECK(A->InState==(Landing==90.?1:4)&&A->OutState==(Landing==90.?0:3));
        AddInfo(FString::Printf(TEXT("VAULT_ALIAS gait=%.0f landing=%.0f style=%u first=%u state=%u/%u same_asset=1"),Speed,Landing,unsigned(Style),unsigned(Rows[Index].ParkourType),unsigned(A->InState),unsigned(A->OutState)));
        ++AliasCases;
    }
    // Measure the actual walk V2 left-foot asset (12), which has the same
    // three target names as running Vault, but a much longer tail.
    // No registration, altered lifetime, fake PoseSearch or new motor.
    FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=50;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=165;
    TArray<FNativeAstAirCandidate> Rows;
    VC_CHECK(ReadAstCandidatesInWorld(Scene,Table,Library,1,&G,Rows)==EAstAirCapture::Captured);
    const auto* C=Rows.FindByPredicate([](const auto& R){return R.ParkourType==12;});
    VC_CHECK(C&&C->InState==1&&C->OutState==0);
    auto* Asset=C->Montage.Get();VC_CHECK(Asset);
    auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
    VC_CHECK(MeshAsset);
    auto* Actor=Scene->SpawnActor<ACharacter>();VC_CHECK(Actor);
    auto* Mesh=Actor->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
    Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
    V::Profile Profile;
    constexpr TCHAR Walk12[]=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_walk_F_V2_Lfoot.AM_M_Neutral_Traversal_Hurdle_1_0_walk_F_V2_Lfoot");
    VC_CHECK(V::captureThreeWindow(Asset,Mesh,Profile,Walk12));
    const auto* Branch=Asset->Notifies.FindByPredicate([](const auto& N){return N.NotifyName==TEXT("PoseSearchBranchIn");});
    VC_CHECK(Branch);
    const double BranchStart=Branch->GetTriggerTime(),BranchEnd=Branch->GetEndTriggerTime();
    VC_CHECK(FMath::IsFinite(BranchStart)&&FMath::IsFinite(BranchEnd)&&BranchEnd>=BranchStart);
    const double Begin=Profile.windows[2].end;
    const unsigned TailFrames=unsigned(std::ceil((Profile.length-Begin)*60.));
    VC_CHECK(TailFrames>120&&TailFrames<300);
    // Evaluate every exact authored tail interval with the existing
    // root evaluator and independently check both mirrored sides.
    for(int Side:{-1,1}){
        M::RunTailGrid Grid;Grid.facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
        VC_CHECK(V::targets(Profile,{0,0,90},{-Side*50.,0,90},0.,Side,Grid.targets));
        Grid.begin=Begin;Grid.step=(Profile.length-Begin)/TailFrames;
        double X=0.,Prev=0.,MaxSpeed=0.,MinSpeed=1.e9,FirstSpeed=0.,LastSpeed=0.,MaxLateral=0.,MaxVertical=0.;
        VC_CHECK(M::RunTailX(Profile,Grid,Begin,Prev));
        for(unsigned I=1;I<=TailFrames;++I){
            const double Pos=I==TailFrames?Profile.length:Begin+Grid.step*I;
            VC_CHECK(M::RunTailX(Profile,Grid,Pos,X));
            const double Speed=-Side*(X-Prev)*60.;
            VC_CHECK(FMath::IsFinite(Speed));
            MaxSpeed=FMath::Max(MaxSpeed,Speed);MinSpeed=FMath::Min(MinSpeed,Speed);
            if(I==1)FirstSpeed=Speed;
            LastSpeed=Speed;Prev=X;
            FTransform Tail(Grid.facing,Grid.targets.feet[2].GetLocation()-Grid.facing.RotateVector(Profile.visual.GetLocation()));
            VC_CHECK(V::step(Profile,Grid.targets,float(Begin),float(Pos),Tail));
            MaxLateral=FMath::Max(MaxLateral,FMath::Abs(Tail.GetLocation().Y));
            MaxVertical=FMath::Max(MaxVertical,FMath::Abs(Tail.GetLocation().Z-88.));
        }
        // Lower bound for the currently installed retiming: approach
        // advances at most 1/60, descent at .2/60, tail at one grid step.
        const double Latest=FMath::Min(BranchEnd,double(Profile.windows[0].begin));
        const double MinTicks=FMath::CeilToDouble(FMath::Max(0.,double(Profile.windows[2].begin)-Latest)*60.)+
            FMath::CeilToDouble((Begin-double(Profile.windows[2].begin))*300.)+TailFrames+1.;
        AddInfo(FString::Printf(TEXT("VAULT12_CONTRACT side=%d length=%.6f branch=%.6f/%.6f first=%.6f landing=%.6f/%.6f tail=%u min_ticks=%.0f travel=%.6f terminal=%.6f min_speed=%.6f max_speed=%.6f first_speed=%.6f exit_speed=%.6f lateral=%.6f vertical=%.6f"),
            Side,Profile.length,BranchStart,BranchEnd,double(Profile.windows[0].begin),double(Profile.windows[2].begin),Begin,TailFrames,MinTicks,V::landingTravel(Profile),-Side*X-50.,MinSpeed,MaxSpeed,FirstSpeed,LastSpeed,MaxLateral,MaxVertical));
    }
#undef VC_CHECK
    TestEqual(TEXT("actual alias and first-row state cases"),AliasCases,8u);
    return AliasCases==8;
}
template<uint8 Type>
static bool RunVaultWalkPhysicalProof(FAutomationTestBase& Test){
    struct Fixture final:Provider,ClearanceGeometry{
        std::array<Ref,3> Refs;std::array<Anchor,3> Anchors;
        CapsuleProfile Cap;Vec2 Center;Bounds2 Obstacle;std::vector<CollisionEdge> E;
        Availability coverage(const Bounds2& B,const View&)const override{
            return B.min.x>=-2000&&B.max.x<=2000&&B.min.z>=-200&&B.max.z<=500?Availability::Valid:Availability::Unavailable;}
        Interior interior(Vec2 v,const View&)const override{
            return v.z<0||(v.x>Obstacle.min.x&&v.x<Obstacle.max.x&&v.z>0&&v.z<90)?Interior::Solid:Interior::Air;}
        const std::vector<CollisionEdge>& edges()const override{return E;}
        Evidence resolve(const Ref& R,const View& V)const override{
            for(size_t I=0;I<Refs.size();++I)if(d32::sameRef(R,Refs[I]))return {Availability::Valid,V.tick,V.receipt,Anchors[I]};
            return {Availability::Invalid,V.tick,V.receipt,{}};
        }
        Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& V)const override{
            return sweepCapsulePath(V,Cap,{{Center,0},{Center,0}},*this,1).evidence;}
    };
    auto* Table=LoadObject<UChooserTable>(nullptr,GroundChooser);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!Table||!Library||!GIClass)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);};
    auto* GI=NewObject<UGameInstance>(GetTransientPackage(),GIClass);World->SetGameInstance(GI);
    unsigned Cases=0,Passed=0;
    constexpr bool ThinRun=Type==9||Type==10;
    constexpr bool ThinDirect=Type==7||ThinRun;
    constexpr double Width=(ThinDirect||Type==8)?20.:50.;
    for(double StartPosition:ThinRun?TArray<double>{0.,.45}:TArray<double>{double(.4f),double(.5f)}){
        const float Speed=ThinRun?300.f:165.f;
        FNativeAstGroundChooserInput G;G.WallHeight=90;G.WallDepth=Width;G.VaultHeight=90;G.LedgeType=1;G.NextClimbStyle=1;G.CharacterMovementSpeed=Speed;
        TArray<FNativeAstAirCandidate> Candidates;
        const auto ChooserStatus=ReadAstCandidatesInWorld(World,Table,Library,1,&G,Candidates);
        if constexpr(ThinRun){
            FString Rows;for(const auto& Row:Candidates)Rows+=FString::Printf(TEXT(" %u(%u/%u)"),unsigned(Row.ParkourType),unsigned(Row.InState),unsigned(Row.OutState));
            Test.AddInfo(FString::Printf(TEXT("THINRUN_CHOOSER type=%u speed=%.0f depth=%.0f drop=%.0f status=%d rows=%s"),unsigned(Type),Speed,Width,G.VaultHeight,int32(ChooserStatus),*Rows));
        }
        if(!Test.TestTrue(TEXT("authored ground chooser captured"),ChooserStatus==EAstAirCapture::Captured))return false;
        const auto* C=Candidates.FindByPredicate([](const auto& Row){return Row.ParkourType==Type;});
        if(!Test.TestTrue(TEXT("exact authored row at measured speed and drop"),C&&C->InState==1&&C->OutState==0))return false;
        auto* Asset=C->Montage.Get();if(!Asset)return false;
        auto* MeshAsset=Asset->GetPreviewMesh();if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!MeshAsset)return false;
        auto* Visual=World->SpawnActor<ACharacter>();if(!Visual)return false;
        auto* Mesh=Visual->GetMesh();Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),FRotator(0,-90,0));
        vault11::Profile P;
        if constexpr(ThinDirect){
            vault11::LegacyHurdleProfile Legacy;
            if(!Test.TestTrue(TEXT("exact two-window asset without previous back curve"),vault11::captureLegacyHurdle(Asset,Mesh,Type,Legacy)&&!Legacy.backCurve&&Legacy.warp.windows.Num()==2))return false;
            double Travel=0.;if(!Test.TestTrue(TEXT("actual front-floor curve minus measured width"),vault11::thinDirectTravel(Legacy.warp,Type,Width,Travel)&&Travel==Legacy.warp.floorDistance-Width))return false;
            P=MoveTemp(Legacy.warp);
        }else if constexpr(Type==8){
            vault11::LegacyHurdleProfile Legacy;
            if(!Test.TestTrue(TEXT("exact self-contained legacy Walk8 profile"),vault11::captureLegacyHurdle(Asset,Mesh,8,Legacy)&&Legacy.backCurve.has_value()&&Legacy.warp.windows[2].rootRelative.Equals(FTransform::Identity,1.e-8)))return false;
            P=MoveTemp(Legacy.warp);
        }else if constexpr(Type==13){
            vault11::Profile Strict;
            if(!Test.TestFalse(TEXT("strict capture rejects overlapping Walk13"),vault11::captureThreeWindow(Asset,Mesh,Strict,vault11::AssetPath13)))return false;
            if(!Test.TestTrue(TEXT("explicit original Walk13 overlap capture"),vault11::captureThreeWindow<true>(Asset,Mesh,P,vault11::AssetPath13)))return false;
            Test.AddInfo(FString::Printf(TEXT("VAULT13_OVERLAP seconds=%.9f length=%.6f"),P.windows[1].end-P.windows[2].begin,P.length));
        }else if(!vault11::captureThreeWindow(Asset,Mesh,P,vault11::AssetPath12))return false;
        for(int Side:{-1,1}){
            ++Cases;
            const Scope S{17,9,1,1};
            const d32::Key Floor{9,1},Wall{9,2},Pawn{9,3};
            d32::World Physics(9);
            if(!Physics.box(Floor,{0,-50},{2000,50},0)||!Physics.box(Wall,{float(-Side*Width/2.),45},{float(Width/2.),45},0)||
               !Physics.capsule(Pawn,{float(Side*350),88},30,86,80)||!Physics.setPawn(Pawn)||!Physics.capture())return false;
            uint64 Base=0;for(;Base<30;)if(!Physics.step(++Base,{})||!Physics.capture())return false;
            d32::Command Run;Run.type=d32::Command::Drive;Run.key=Pawn;Run.active=true;Run.value=-Side*Speed;
            for(unsigned I=0;I<240&&Side*Physics.pose(Pawn).p.x>(ThinRun?230.:200.);++I)
                if(!Physics.step(++Base,{Run})||!Physics.capture())return false;
            for(unsigned I=0;I<30;++I)if(!Physics.step(++Base,{Run})||!Physics.capture())return false;
            const auto Initial=Physics.pose(Pawn);
            if(!Test.TestTrue(TEXT("native moving entry after exact 30-tick lead"),Physics.ground(Pawn).support==Floor&&
                Side*Initial.p.x>70.&&std::abs(-Side*Initial.v.x-Speed)<5.))continue;
            ActionDefinition Def;
            if(!Test.TestTrue(TEXT("exact trusted definition"),vault11::buildDefinition<Type>(*C,P,Side,30,86,80,Def)))return false;
            vault11::Targets Targets;
            if(!(ThinDirect?vault11::thinDirectTargets(P,Type,{0,0,90},{-Side*Width,0,90},0.,Side,Targets):vault11::targets(P,{0,0,90},{-Side*Width,0,90},0.,Side,Targets)))return false;
            const int32 LastWindow=P.windows.Num()-1;
            const Vec2 Landing{Targets.feet[LastWindow].GetLocation().X,86.02};
            const d32::vaultmotor::Binding11 Binding{{0,90},{-Side*Width,90},Landing,Side};
            const auto Grid=d32::vaultmotor::CaptureRunTail<Type==12,Type==13,Type==8,Type==7,ThinRun?Type:0>(P,Binding,0.);if(!Test.TestTrue(TEXT("exact authored tail grid"),Grid.has_value()))return false;
            const double TailBegin=Grid->begin,EndX=Grid->endX,ExitV=Grid->exitV;
            Fixture F;F.Cap={Def.profile,30,86,.01};F.Center={Initial.p.x,Initial.p.z};
            F.Refs={Ref{Source::Terrain,1,1,1,77},Ref{Source::Terrain,1,1,2,77},Ref{Source::Terrain,2,1,1,77}};
            F.Anchors={Anchor{0,90,0,1,0,0},Anchor{-Side*Width,90,0,1,0,0},Anchor{Landing.x,0,0,1,0,0}};
            F.Obstacle={{Side>0?-Width:0.,0},{Side>0?0.:Width,90}};
            const auto Lo=F.Obstacle.min.x,Hi=F.Obstacle.max.x;
            F.E={{{2000,0},{Hi,0}},{{Hi,0},{Hi,90}},{{Hi,90},{Lo,90}},{{Lo,90},{Lo,0}},{{Lo,0},{-2000,0}}};
            Plan Ticket;Ticket.scope=S;Ticket.sequence=1;Ticket.startTick=101+Base;Ticket.expiresTick=Ticket.startTick+300;Ticket.profile=Def.profile;
            std::copy(F.Refs.begin(),F.Refs.end(),Ticket.targets.begin());Ticket.required.fill(bit(Role::Front)|bit(Role::Back)|bit(Role::Landing));
            const View First{S,Ticket.startTick,Def.profile,77,true};
            // Explicit fixture starts, not a claim about live PoseSearch.
            FNativeAstAirSelection Selection;Selection.Montage=Asset;Selection.ParkourType=Type;Selection.InState=C->InState;Selection.OutState=C->OutState;
            Selection.ClimbStyle=C->ClimbStyle;Selection.Section=1;Selection.StartTime=StartPosition;Selection.Rate=1.;
            ClipSample Clip;if(!MakeAcceptedAstAirClip(Selection,Def,Asset,Ticket,First,Clip))return false;
            auto Start=beginAction(Ticket,Def,Clip,First,F);
            Start.drive=prepareDrive(Start.decision,First,DriveMode::Supported,Role::Landing,{Initial.v.x,Initial.v.z},{},Def.limits[0]);
            auto Clear=[&](const View& V,Vec2 A,Vec2 B){return sweepCapsulePath(V,F.Cap,{{A,0},{B,0}},F,1).evidence.status==Availability::Valid;};
            auto Apply=[&](const ActionStep& Step,uint64 Frame){
                const auto Pose=Physics.pose(Pawn);const Vec2 Center{Pose.p.x,Pose.p.z};const View V{S,100+Frame,Def.profile,77,true};
                if(Step.status!=ActionStatus::Ready&&Step.status!=ActionStatus::Ended)return false;
                d32::AcceptedTraversalFrame Accepted{Step.next,{}};
                if(Step.status==ActionStatus::Ready){
                    if(Step.drive.status!=DriveStatus::Ready)return false;
                    const auto& D=Step.drive.command;
                    if(!Clear(V,Center,Center+D.relativeVelocity*(1./60.)))return false;
                    const auto Local=d32::cm(b2Body_GetLocalPoint(Physics.nativeBody(Floor),d32::meters({float(Landing.x),0})));
                    Accepted.drive=d32::NativeTraversalDrive{D,Floor,Local};
                }
                if(!d32::validAcceptedTraversal(Accepted,Pawn,V.tick))return false;
                d32::Command Cmd;Cmd.type=d32::Command::Traversal;Cmd.key=Pawn;Cmd.domainTick=V.tick;Cmd.action=Accepted.state;
                if(Accepted.drive){Cmd.traversal=*Accepted.drive;Cmd.traversal.command.tick=Frame;}
                if(!Physics.step(Frame,{Cmd})||!Physics.capture())return false;
                const auto After=Physics.pose(Pawn);
                return !Physics.traversalGripLost(Pawn)&&Physics.freshPair(Pawn,Floor)>=-.05f&&
                    Physics.freshPair(Pawn,Wall)>=-.05f&&Clear(V,Center,{After.p.x,After.p.z});
            };
            auto Step=[&](uint64 Frame){
                const auto Old=Physics.traversalAction(Pawn);if(!Old)return ActionStep{};
                const auto Pose=Physics.pose(Pawn);F.Center={Pose.p.x,Pose.p.z};
                const auto Ground=Physics.ground(Pawn);const View V{S,100+Frame,Def.profile,77,true};
                auto Inventory=[&](Vec2 A,Vec2 B,const View& W){return A.finite()&&B.finite()&&W.coherent&&W.receipt==77&&W.scope==S&&W.profile==Def.profile;};
                return d32::vaultmotor::ContinueRunAudit<Type==12,Type==13,Type==8,Type==7,ThinRun?Type:0>(*Old,P,Binding,*Grid,Speed,Pose,Ground,Floor,V,F,F,F.Cap,Inventory);
            };
            struct Record{uint64 Hash;d32::Pose Pose;ActionState State;};std::vector<Record> History;
            auto Save=[&](){History.push_back({Physics.stateHash(),Physics.pose(Pawn),*Physics.traversalAction(Pawn)});};
            auto Replay=[&](uint64 Begin,uint64 End){
                if(End-Begin>=121||!Physics.restore(Begin))return false;
                for(uint64 I=Begin+1;I<=End;++I){
                    if(!Apply(I==Base+1?Start:Step(I),I))return false;
                    const auto& R=History[size_t(I-Base-1)];const auto A=Physics.pose(Pawn);
                    if(Physics.stateHash()!=R.Hash||A.p.x!=R.Pose.p.x||A.p.z!=R.Pose.p.z||A.v.x!=R.Pose.v.x||A.v.z!=R.Pose.v.z||
                        !d32::sameAction(*Physics.traversalAction(Pawn),R.State))return false;
                }
                return true;
            };
            bool Good=Apply(Start,Base+1);if(Good)Save();
            unsigned Holds=0,CrossHolds=0,LandHolds=0,TailHolds=0,CrossTicks=0,LandTicks=0;uint64 Last=Base,Complete=0;double LandingError=999.,TailError=999.;
            for(uint64 I=Base+2;Good&&I<=Base+299;++I){
                const auto Old=Physics.traversalAction(Pawn);const auto Before=Physics.pose(Pawn);const auto Next=Step(I);
                Good=Apply(Next,I);
                if(!Good){Test.AddInfo(FString::Printf(TEXT("VAULTWALK_PHYSICAL_DENY type=%u speed=%.0f side=%d tick=%llu clip=%.6f x=%.6f z=%.6f vx=%.6f vz=%.6f status=%d proposed=%.6f"),unsigned(Type),Speed,Side,(unsigned long long)(I-Base),Old?Old->clip.position:-1.,Before.p.x,Before.p.z,Before.v.x,Before.v.z,int32(Next.status),Next.next.clip.position));break;}
                if(Old){
                    const double Pos=Old->clip.position;
                    if(Pos<P.windows[LastWindow].begin)++CrossTicks;
                    else if(Pos<TailBegin)++LandTicks;
                    if(Pos<P.length&&Next.next.clip.position==Pos){
                        ++Holds;
                        if(Pos<P.windows[LastWindow].begin)++CrossHolds;
                        else if(Pos<TailBegin)++LandHolds;
                        else ++TailHolds;
                    }
                }
                if(Old&&Old->clip.position<TailBegin&&Next.next.clip.position>=TailBegin)LandingError=std::hypot(Physics.pose(Pawn).p.x-Landing.x,Physics.pose(Pawn).p.z-Landing.z);
                if(Old&&Old->clip.position<P.length&&Next.next.clip.position==P.length)TailError=std::abs(Physics.pose(Pawn).p.x-EndX);
                Save();
                if((I-Base)%80==0){Good=Replay(Last,I);Last=I;}
                if(Next.status==ActionStatus::Ended){Complete=I;break;}
            }
            if(Good&&Complete>Last)Good=Replay(Last,Complete);
            Good=Good&&Complete&&Holds<=12&&LandingError<5.&&TailError<5.&&
                Physics.ground(Pawn).support==Floor&&Physics.traversalAction(Pawn)&&!Physics.traversalAction(Pawn)->ticket.active&&std::abs(Physics.pose(Pawn).v.x-ExitV)<20.;
            const auto End=Physics.pose(Pawn);
            Test.AddInfo(FString::Printf(TEXT("VAULTWALK_PHYSICAL type=%u speed=%.0f side=%d entry=%.6f,%.6f clip_start=%.6f complete=%llu frames=%d holds=%u cross_holds=%u land_holds=%u tail_holds=%u cross_ticks=%u land_ticks=%u landing_error=%.6f tail_error=%.6f end=%.6f,%.6f exit=%.6f expected_exit=%.6f pass=%d"),unsigned(Type),Speed,Side,Initial.p.x,Initial.v.x,Selection.StartTime,(unsigned long long)(Complete?Complete-Base:0),int32(History.size()),Holds,CrossHolds,LandHolds,TailHolds,CrossTicks,LandTicks,LandingError,TailError,End.p.x,End.p.z,End.v.x,ExitV,int32(Good)));
            Test.TestTrue(TEXT("moving source, full capsule crossing and run-out, bounded holds, exact replay"),Good);Passed+=unsigned(Good);
        }
    }
    Test.TestEqual(TEXT("actual walk fixture starts and directions"),Cases,4u);
    Test.TestEqual(TEXT("scoped walk physical acceptance"),Passed,4u);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault12PhysicalProof,"PWGv3.GP040.C05.Vault12PhysicalProof",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault12PhysicalProof::RunTest(const FString&){return RunVaultWalkPhysicalProof<12>(*this);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault13PhysicalProof,"PWGv3.GP040.C05.Vault13PhysicalProof",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault13PhysicalProof::RunTest(const FString&){return RunVaultWalkPhysicalProof<13>(*this);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault8PhysicalProof,"PWGv3.GP040.C05.Vault8PhysicalProof",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault8PhysicalProof::RunTest(const FString&){return RunVaultWalkPhysicalProof<8>(*this);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault7PhysicalProof,"PWGv3.GP040.C05.Vault7PhysicalProof",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault7PhysicalProof::RunTest(const FString&){return RunVaultWalkPhysicalProof<7>(*this);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault9PhysicalProof,"PWGv3.GP040.C05.Vault9PhysicalProof",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault9PhysicalProof::RunTest(const FString&){return RunVaultWalkPhysicalProof<9>(*this);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault10PhysicalProof,"PWGv3.GP040.C05.Vault10PhysicalProof",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault10PhysicalProof::RunTest(const FString&){return RunVaultWalkPhysicalProof<10>(*this);}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040Vault12Catalogue,"PWGv3.GP040.C05.Vault12Catalogue",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040Vault12Catalogue::RunTest(const FString&){
    namespace O=d32::vaultowner;
#define WALK_CAT_CHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    WALK_CAT_CHECK(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRun")));
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    auto* PawnClass=LoadObject<UClass>(nullptr,TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"));
    WALK_CAT_CHECK(GIClass&&PawnClass&&GEngine);
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);WALK_CAT_CHECK(World);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Pawn=World->SpawnActor<APawn>(PawnClass,FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    WALK_CAT_CHECK(Pawn&&!Pawn->HasActorBegunPlay());
    TArray<FNativeAstCatchDefinition> Entries;
    auto* Warp=Pawn->FindComponentByClass<UMotionWarpingComponent>();
    auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
    auto* Mover=Pawn->FindComponentByClass<UMoverComponent>();
    auto* Mesh=Adapter?Adapter->GetMesh():(Mover?Mover->GetPrimaryVisualComponent<USkeletalMeshComponent>():nullptr);
    const auto Status=CaptureNativeAstCatchCatalogue(*Pawn,30.,86.,80.,Entries);
    AddInfo(FString::Printf(TEXT("VAULT12_CATALOGUE status=%d entries=%d adapter=%d mesh=%d ready=%d"),int32(Status),Entries.Num(),int32(bool(Adapter)),int32(bool(Mesh)),int32(Mesh&&Ready(Mesh->GetAnimInstance()))));
    WALK_CAT_CHECK(Status==EAstAirCapture::Busy&&Entries.IsEmpty());
    // Actual pawn has not initialized its Mover adapter in this isolated world.
    // Exercise the identical immutable catalogue builder without bypassing
    // the live wrapper's readiness gate. No input, actor motion or ABP writes.
    TInlineComponentArray<USkeletalMeshComponent*> Meshes(Pawn);Mesh=nullptr;
    for(auto* Candidate:Meshes){
        if(!IsValid(Candidate)||!Candidate->GetSkeletalMeshAsset()||Candidate->GetBoneIndex(TEXT("attach"))==INDEX_NONE)continue;
        WALK_CAT_CHECK(!Mesh);Mesh=Candidate;
    }
    WALK_CAT_CHECK(Mesh&&Mesh->GetOwner()==Pawn);
    auto* Library=LoadObject<UClass>(nullptr,LibraryClass);
    auto* Chooser=LoadObject<UChooserTable>(nullptr,AirChooser);
    WALK_CAT_CHECK(Library&&Chooser);
    for(uint8 Style:{uint8(0),uint8(1)}){
        TArray<FNativeAstAirCandidate> Candidates;
        WALK_CAT_CHECK(ReadAstCandidatesInWorld(World,Chooser,Library,Style,nullptr,Candidates)==EAstAirCapture::Captured&&Candidates.Num()==1);
        FNativeAstAirWarpProfile Profile;
        WALK_CAT_CHECK(CaptureWarpProfile(Candidates[0].Montage.Get(),Mesh,nullptr,Profile));
        for(int Side:{-1,1}){
            FNativeAstCatchDefinition D;
            WALK_CAT_CHECK(BuildNativeAstCatchDefinition(Candidates[0],Profile,Side,30.,86.,80.,D));
            Entries.Add(MoveTemp(D));
        }
    }
    WALK_CAT_CHECK(AppendNativeAstMovingVaultCatalogue(World,Library,Mesh,nullptr,30.,86.,80.,Entries)==EAstAirCapture::Captured);
    WALK_CAT_CHECK(Entries.Num()==20&&NativeAstCatchCatalogueValid(Entries));
    for(int Side:{-1,1}){
        for(uint8 Type:{uint8(7),uint8(8),uint8(9),uint8(10),uint8(12),uint8(13),uint8(14),uint8(15)}){
            const auto* D=Entries.FindByPredicate([&](const auto& X){return X.Definition.asset==Type&&X.OutwardSide==Side;});
            WALK_CAT_CHECK(D&&D->VaultRun&&D->Candidate.Montage.IsValid()&&NativeAstVaultRunAsset(Type));
            WALK_CAT_CHECK(D->Definition.id==2*Type+uint64(Side>0));
            FNativeAstAirSelection Selected;Selected.Montage=D->Candidate.Montage;
            Selected.ParkourType=Type;Selected.ClimbStyle=D->Candidate.ClimbStyle;Selected.InState=D->Candidate.InState;
            Selected.OutState=D->Candidate.OutState;Selected.Section=1;Selected.Rate=1.;
            Selected.StartTime=(Type==7||Type==8||Type==12||Type==13)?double(.4f):0.;
            WALK_CAT_CHECK(O::SelectionRun(*D->VaultRun,Selected));
            if(Type==7||Type==8||Type==12||Type==13){
                Selected.StartTime=double(.5f);WALK_CAT_CHECK(O::SelectionRun(*D->VaultRun,Selected));
                Selected.StartTime=std::nextafter(double(.4f),1.);WALK_CAT_CHECK(!O::SelectionRun(*D->VaultRun,Selected));
                Selected.StartTime=0.;WALK_CAT_CHECK(!O::SelectionRun(*D->VaultRun,Selected));
                Selected.StartTime=double(.4f);Selected.OutState=3;WALK_CAT_CHECK(!O::SelectionRun(*D->VaultRun,Selected));
                Selected.OutState=D->Candidate.OutState;
                const auto* Other=Entries.FindByPredicate([&](const auto& X){return X.Definition.asset==(Type==12?13:12)&&X.OutwardSide==Side;});
                WALK_CAT_CHECK(Other&&Other->Candidate.Montage!=D->Candidate.Montage);
                Selected.Montage=Other->Candidate.Montage;
                WALK_CAT_CHECK(!O::SelectionRun(*D->VaultRun,Selected));
            }
            if(Type==9||Type==10){
                Selected.StartTime=.45;WALK_CAT_CHECK(O::SelectionRun(*D->VaultRun,Selected));
                Selected.StartTime=std::nextafter(.45,1.);WALK_CAT_CHECK(!O::SelectionRun(*D->VaultRun,Selected));
                Selected.StartTime=double(.4f);WALK_CAT_CHECK(!O::SelectionRun(*D->VaultRun,Selected));
                Selected.StartTime=0.;const auto* Other=Entries.FindByPredicate([&](const auto& X){return X.Definition.asset==(Type==9?10:9)&&X.OutwardSide==Side;});
                WALK_CAT_CHECK(Other&&Other->Candidate.Montage!=D->Candidate.Montage);
                Selected.Montage=Other->Candidate.Montage;WALK_CAT_CHECK(!O::SelectionRun(*D->VaultRun,Selected));
            }
            AddInfo(FString::Printf(TEXT("VAULT12_CATALOGUE_ROW type=%u side=%d def=%llu asset=%s"),unsigned(Type),Side,(unsigned long long)D->Definition.id,*GetPathNameSafe(D->Candidate.Montage.Get())));
        }
    }
    auto Partial=Entries;Partial.RemoveAll([](const auto& X){return X.Definition.asset==12&&X.OutwardSide==1;});
    WALK_CAT_CHECK(!NativeAstCatchCatalogueValid(Partial));
    Partial=Entries;Partial.RemoveAll([](const auto& X){return X.Definition.asset==12;});
    WALK_CAT_CHECK(!NativeAstCatchCatalogueValid(Partial));
    Partial=Entries;Partial.Add(*Entries.FindByPredicate([](const auto& X){return X.Definition.asset==12&&X.OutwardSide==1;}));
    Partial.Add(*Entries.FindByPredicate([](const auto& X){return X.Definition.asset==12&&X.OutwardSide==-1;}));
    WALK_CAT_CHECK(!NativeAstCatchCatalogueValid(Partial));
    Partial=Entries;Partial.RemoveAll([](const auto& X){return X.Definition.asset==13&&X.OutwardSide==-1;});
    WALK_CAT_CHECK(!NativeAstCatchCatalogueValid(Partial));
    Partial=Entries;Partial.RemoveAll([](const auto& X){return X.Definition.asset==13;});
    WALK_CAT_CHECK(!NativeAstCatchCatalogueValid(Partial));
    Partial=Entries;Partial.RemoveAll([](const auto& X){return X.Definition.asset==8&&X.OutwardSide==1;});
    WALK_CAT_CHECK(!NativeAstCatchCatalogueValid(Partial));
    Partial=Entries;Partial.RemoveAll([](const auto& X){return X.Definition.asset==8;});
    WALK_CAT_CHECK(!NativeAstCatchCatalogueValid(Partial));
    Partial=Entries;Partial.RemoveAll([](const auto& X){return X.Definition.asset==7&&X.OutwardSide==1;});
    WALK_CAT_CHECK(!NativeAstCatchCatalogueValid(Partial));
    Partial=Entries;Partial.RemoveAll([](const auto& X){return X.Definition.asset==7;});
    WALK_CAT_CHECK(!NativeAstCatchCatalogueValid(Partial));
    for(uint64 Type:{9u,10u}){
        Partial=Entries;Partial.RemoveAll([&](const auto& X){return X.Definition.asset==Type&&X.OutwardSide==1;});
        WALK_CAT_CHECK(!NativeAstCatchCatalogueValid(Partial));
        Partial=Entries;Partial.RemoveAll([&](const auto& X){return X.Definition.asset==Type;});
        WALK_CAT_CHECK(!NativeAstCatchCatalogueValid(Partial));
    }
#undef WALK_CAT_CHECK
    return true;
}
// CP119: geometry-only capped contact projection experiment, no native owner admission.
// Never alter the authored clip/targets or accept a penetrating interval.
}
#endif
