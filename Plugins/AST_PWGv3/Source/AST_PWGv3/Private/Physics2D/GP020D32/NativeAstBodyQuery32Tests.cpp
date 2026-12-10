#include "CoreMinimal.h"
#if PWGV3_WITH_BOX2D32 && WITH_DEV_AUTOMATION_TESTS
#include "Physics2D/GP020D32/NativeAstBodyQuery32.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040NativeAstBodyQuery,"PWGv3.GP040.C03.NativeAstBodyQuery",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040NativeAstBodyQuery::RunTest(const FString&){
    using namespace PWGv3AstBodyQuery32;
    namespace T=pwg::traversal;
    using Shape=d32::topology::Shape;
#define CHECK_BODY_QUERY(X) do{if(!TestTrue(TEXT(#X),bool(X)))return false;}while(false)
    // Geometry-only fixture. Does not fabricate or admit a gameplay action.
    d32::wire::Packet Packet;
    Packet.seed.epoch=1;Packet.seed.frame=688;
    d32::topology::Body Body;
    Body.key={1,4};Body.shape=Shape::Box;Body.half={45,100};
    Body.pose.p={700,130};Body.pose.angle=.2f;
    Packet.seed.bodies.push_back(Body);
    Packet.seed.objectOwners.push_back({Body.key,Body.shape,Body.half,1,1});
    d32::terrain::j3::TerrainActionDependency Offer;
    auto& Target=Offer.nativeFront.emplace();
    Target.body=Body.key;Target.ref={T::Source::Body,4,1,1,1,0};
    Target.shapeRevision=1;Target.capabilities=1;Target.localAnchor={-45,100};
    Target.activation.content.nextTx=2;
    const double Angle=Body.pose.angle,C=std::cos(Angle),S=std::sin(Angle);
    T::Anchor Anchor{700-45*C-100*S,130-45*S+100*C,-S,C,0,0};
    const auto Sample=FromAccepted(Offer,Anchor,Packet);
    CHECK_BODY_QUERY(Sample&&Sample->Body==Body.key&&Sample->Tick==688&&Sample->Tx==2);
    CHECK_BODY_QUERY(Sample->Center.Equals(FVector(700,0,130))&&Sample->Half.Equals(FVector(45,128,100)));
    auto Bad=Anchor;Bad.x+=1.;CHECK_BODY_QUERY(!FromAccepted(Offer,Bad,Packet));
    Bad=Anchor;Bad.nx=0;Bad.nz=1;CHECK_BODY_QUERY(!FromAccepted(Offer,Bad,Packet));
    auto Wrong=Offer;Wrong.nativeFront->shapeRevision=2;CHECK_BODY_QUERY(!FromAccepted(Wrong,Anchor,Packet));
    Wrong=Offer;Wrong.nativeFront->capabilities=2;CHECK_BODY_QUERY(!FromAccepted(Wrong,Anchor,Packet));
    Wrong=Offer;Wrong.nativeFront->ref.source=T::Source::POI;CHECK_BODY_QUERY(!FromAccepted(Wrong,Anchor,Packet));
    Packet.seed.bodies[0].noContacts=true;CHECK_BODY_QUERY(!FromAccepted(Offer,Anchor,Packet));
    Packet.seed.bodies[0].noContacts=false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    CHECK_BODY_QUERY(World);
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Presenter=World->SpawnActor<AActor>(AActor::StaticClass(),FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    CHECK_BODY_QUERY(Presenter);
    FLease A,B;
    CHECK_BODY_QUERY(A.Publish(Presenter,Sample));
    auto* Query=A.Record->Component.Get();
    CHECK_BODY_QUERY(Query&&Query->IsRegistered()&&Query->GetCollisionEnabled()==ECollisionEnabled::QueryOnly);
    CHECK_BODY_QUERY(!Query->IsSimulatingPhysics()&&!Query->GetGenerateOverlapEvents()&&!Query->GetIsReplicated()&&!Query->IsVisible());
    const auto Channel=UEngineTypes::ConvertToCollisionChannel(TraceTypeQuery1);
    for(int32 I=0;I<ECC_MAX;++I)
        CHECK_BODY_QUERY(Query->GetCollisionResponseToChannel(ECollisionChannel(I))==(I==int32(Channel)?ECR_Block:ECR_Ignore));
    // Same bTraceComplex and sphere radii as original CR_ParkourIK.
    FCollisionQueryParams Params(SCENE_QUERY_STAT(PWG040NativeBodyQueryTest),true);
    auto Probe=[&](const FSample& V,bool bTop,double Y,bool bSphere,double Radius){
        const FVector Normal=V.Rotation.RotateVector(bTop?FVector::UpVector:-FVector::ForwardVector);
        const FVector Point=V.Center+Normal*(bTop?V.Half.Z:V.Half.X)+FVector(0,Y,0);
        FHitResult Hit;
        const FVector Start=Point+Normal*25,End=Point-Normal*25;
        const bool bHit=bSphere?World->SweepSingleByChannel(Hit,Start,End,FQuat::Identity,Channel,FCollisionShape::MakeSphere(float(Radius)),Params):
            World->LineTraceSingleByChannel(Hit,Start,End,Channel,Params);
        return bHit&&Hit.GetComponent()==Query&&Hit.ImpactPoint.Equals(Point,.2)&&FVector::DotProduct(Hit.ImpactNormal,Normal)>.98;
    };
    CHECK_BODY_QUERY(Probe(*Sample,true,-30,false,0)&&Probe(*Sample,false,30,false,0));
    CHECK_BODY_QUERY(Probe(*Sample,true,-30,true,3.)&&Probe(*Sample,false,30,true,2.));
    CHECK_BODY_QUERY(B.Publish(Presenter,Sample)&&A.Record==B.Record&&A.Record->Component.Get()==Query);
    auto Moved=*Sample;Moved.Center.X+=400.;Moved.Rotation=FQuat(FVector(0,-1,0),-.35);++Moved.Tick;
    CHECK_BODY_QUERY(!A.Publish(Presenter,Moved)&&Query->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
    CHECK_BODY_QUERY(B.Publish(Presenter,Moved)&&A.Record==B.Record&&Query->GetCollisionEnabled()==ECollisionEnabled::QueryOnly);
    CHECK_BODY_QUERY(Probe(Moved,true,-30,true,3.)&&Probe(Moved,false,30,true,2.));
    CHECK_BODY_QUERY(!Probe(*Sample,true,0,false,0));
    B.Release();CHECK_BODY_QUERY(Query->GetCollisionEnabled()==ECollisionEnabled::QueryOnly);
    const TWeakObjectPtr<UStaticMeshComponent> Retired(Query);
    A.Release();CHECK_BODY_QUERY(!Retired.IsValid()||!Retired->IsRegistered());
    FHitResult Hit;
    CHECK_BODY_QUERY(!World->LineTraceSingleByChannel(Hit,Moved.Center+FVector(0,0,200),Moved.Center,Channel,Params));
#undef CHECK_BODY_QUERY
    return true;
}
#endif
