// W40-6: actual AST hop chooser schema and graph-relative angle.
#include "Traversal/NativeAstAirSelection.h"
#include "Chooser.h"
#include "ChooserPropertyAccess.h"
#include "Misc/AutomationTest.h"
#include "UObject/EnumProperty.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040AstHopSchemaTest,"PWGv3.GP040.AstHopSchema",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040AstHopSchemaTest::RunTest(const FString&){
    using namespace pwg::traversal;
    double Angle=123.;
    const FTransform Old(FRotator(0,90,0),FVector(100,200,300),FVector::OneVector);
    auto Check=[&](const TCHAR* Name,const FVector& Local,double Expected){
        const bool b=NativeAstHopDegrees(Old,Old.TransformPosition(Local),Angle);
        TestTrue(Name,b&&FMath::IsNearlyEqual(Angle,Expected,1.e-6));
    };
    Check(TEXT("Up = zero"),FVector(0,0,100),0.);
    Check(TEXT("Positive lateral = +90"),FVector(0,100,0),90.);
    Check(TEXT("Negative lateral = -90"),FVector(0,-100,0),-90.);
    Check(TEXT("Diagonal = +45"),FVector(0,100,100),45.);
    Check(TEXT("Down = 180"),FVector(0,0,-100),180.);
    TestFalse(TEXT("No target displacement"),NativeAstHopDegrees(Old,Old.GetLocation(),Angle));
    auto Scaled=Old;Scaled.SetScale3D(FVector(2,1,1));
    TestFalse(TEXT("Reject non-original scale"),NativeAstHopDegrees(Scaled,Old.GetLocation()+FVector(0,0,1),Angle));
    auto* Chooser=LoadObject<UChooserTable>(nullptr,
        TEXT("/AST_ParkourSystem/Character/Animation/MotionMatchingData/CHT_ParkourHopMontages.CHT_ParkourHopMontages"));
    if(!TestNotNull(TEXT("Actual AST hop chooser"),Chooser))return false;
    const auto Data=Chooser->GetContextData();
    if(!TestEqual(TEXT("Two context records"),Data.Num(),2))return false;
    const UScriptStruct* Input=nullptr;const UScriptStruct* Output=nullptr;
    for(const auto& Entry:Data){
        const auto* C=Entry.GetPtr<FContextObjectTypeStruct>();
        if(!C||!C->Struct)continue;
        if(C->Direction==EContextObjectDirection::Read&&C->Struct->GetPathName()==
           TEXT("/AST_ParkourSystem/Blueprints/Structs/S_ParkourHopChooserInput.S_ParkourHopChooserInput"))Input=C->Struct;
        if(C->Direction!=EContextObjectDirection::Read&&C->Struct->GetPathName()==
           TEXT("/AST_ParkourSystem/Blueprints/Structs/NewPlugin/S_ParkourTypeOutput.S_ParkourTypeOutput"))Output=C->Struct;
    }
    if(!TestNotNull(TEXT("Exact input struct"),Input)||!TestNotNull(TEXT("Exact output struct"),Output))return false;
    auto Field=[](const UStruct* Struct,const TCHAR* Name)->FProperty*{
        FProperty* Found=nullptr;const FString Prefix=FString(Name)+TEXT("_");
        for(TFieldIterator<FProperty> It(Struct);It;++It){
            auto* P=*It;
            if(P->GetName()!=Name&&P->GetAuthoredName()!=Name&&!P->GetName().StartsWith(Prefix))continue;
            if(Found)return nullptr;Found=P;
        }
        return Found;
    };
    auto IsByte=[](FProperty* P){return CastField<FEnumProperty>(P)!=nullptr||CastField<FByteProperty>(P)!=nullptr;};
    TestNotNull(TEXT("HopDegrees is real<double>"),CastField<FDoubleProperty>(Field(Input,TEXT("HopDegrees"))));
    TestTrue(TEXT("CurrentClimbStyle enum"),IsByte(Field(Input,TEXT("CurrentClimbStyle"))));
    TestTrue(TEXT("NextClimbStyle enum"),IsByte(Field(Input,TEXT("NextClimbStyle"))));
    TestTrue(TEXT("ParkourTypeNumber output"),IsByte(Field(Output,TEXT("ParkourTypeNumber"))));
    TestTrue(TEXT("InState output"),IsByte(Field(Output,TEXT("InState"))));
    TestTrue(TEXT("OutState output"),IsByte(Field(Output,TEXT("OutState"))));
    // No synthetic GameInstance catalogue or PoseSearch result. Those are
    // tested only on the real admitted pawn in a later gameplay test.
    return true;
}
#endif
