// Included only in opt-in 3.2 build by PWGv3DynamicPlayground.cpp.
// UE-specific integration source. Must be compiled/tested with actual 5.8.1 before acceptance.
#include "Physics2D/GP020D32/Session32.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
namespace {
d32::XZ Plane32(FVector v){return {float(v.X),float(v.Z)};}
FVector Vector32(d32::XZ v){return {v.x,0,v.z};}
struct FPawn32{
    TWeakObjectPtr<APawn> Pawn;d32::Key Key{};int32 PlayerId=INDEX_NONE;
    int32 FirstNativeFrame=INDEX_NONE,LastNativeFrame=INDEX_NONE;
    uint64_t Submitted=0;d32::Input Input{};
};
struct FObject32{d32::Key Key{};float HX=0,HZ=0;bool bBall=false;};
}
struct FPWGv3DynamicWorld {
    TUniquePtr<d32::World> Solver;TUniquePtr<d32::Session> Session;
    TArray<FPawn32> Pawns;TArray<FObject32> Objects;
    uint64_t Epoch=0,NextId=0;double BarrierWait=0;bool bReplayDone=false;
    // Native asset activation is conditional on reviewed shared hook/payload capability.
    // No unsafe post-BeginPlay switch. Default scoped fixture uses solver primitives.
    TWeakObjectPtr<AActor> Pendulum,Payload;
    d32::Key Rod{},Bob{},HingeA{},HingeB{},Anchor{};
    d32::Key NewKey(){return {Epoch,++NextId};}
    bool SpawnBox(float X,float Z,float HX,float HZ,float Mass,bool Lock=true){
        auto K=NewKey();if(!Solver->box(K,{X,Z},{HX,HZ},Mass,Lock,.25f))return false;
        Objects.Add({K,HX,HZ,false});return true;
    }
    bool Init(APWGv3DynamicPlayground& Owner,const APWGv3SandboxGameState& GS){
        Epoch=uint64_t(GS.ReadyEpoch)+1;Solver=MakeUnique<d32::World>(Epoch,4,16*1024*1024,121);
        for(auto& S:P::SandboxFixture()){auto K=NewKey();if(!Solver->segment(K,{float(S.a.x),float(S.a.z)},{float(S.b.x),float(S.b.z)}))return false;}
        if(!SpawnBox(-680,100,45,100,35)||!SpawnBox(-430,100,45,100,100)||!SpawnBox(-1555,100,45,100,100))return false;
        auto K=NewKey();if(!Solver->circle(K,{-1450,45},45,120)||!Solver->initialMotion(K,{500,0}))return false;
        Objects.Add({K,45,45,true});
        TArray<APlayerState*> Players;for(const auto& PS:GS.PlayerArray)if(PS)Players.Add(PS.Get());
        Players.Sort([](const APlayerState& L,const APlayerState& R){return L.GetPlayerId()<R.GetPlayerId();});
        std::vector<d32::Key> Keys;
        for(auto* PS:Players){
            auto* Pn=PS->GetPawn();auto* M=Pn?Pn->FindComponentByClass<UMoverComponent>():nullptr;auto* C=Pn?Pn->FindComponentByClass<UCapsuleComponent>():nullptr;
            if(!Pn||!M||!C||!Pn->HasAuthority()||!Pn->GetController()||M->IsBackendAsync()||C->IsSimulatingPhysics()||FMath::Abs(Pn->GetActorLocation().Y)>.1||M->GetVelocity().Size()>3||!C->GetUpVector().Equals(FVector::UpVector,.001))return false;
            if(Pawns.ContainsByPredicate([&](const FPawn32& V){return V.PlayerId==PS->GetPlayerId();}))return false;
            auto Key=NewKey();if(!Solver->capsule(Key,Plane32(C->GetComponentLocation()),C->GetScaledCapsuleRadius(),C->GetScaledCapsuleHalfHeight(),80)||!Solver->setPawn(Key))return false;
            FPawn32 V;V.Pawn=Pn;V.Key=Key;V.PlayerId=PS->GetPlayerId();V.Input.pawn=Key;Pawns.Add(V);Keys.push_back(Key);
        }
        // Gate real native asset until approved bridge is present; never silently
        // substitute a derivative in a native acceptance run.
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32NativePendulum"))&&!PrepareNative(Owner))return false;
        Session=MakeUnique<d32::Session>(*Solver,Epoch,std::move(Keys));
        return true;
    }
    bool Resolve(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,A::FResolvedTick& R){
        auto* Pn=Cast<APawn>(M.GetOwner());auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
        const auto* S=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        auto* Slot=Pawns.FindByPredicate([&](const FPawn32& V){return V.Pawn.Get()==Pn;});
        const int32 F=Params.TimeStep.ServerFrame;
        if(!Slot||!C||!S||!Session||!Session->healthy()||!Pn->HasAuthority()||Params.TimeStep.bIsResimulating||F<0||FMath::Abs(Params.TimeStep.StepMs-1000./60.)>1.2)return false;
        const FVector Pos=S->GetLocation_WorldSpace(),Intent=Params.ProposedMove.LinearVelocity;
        if(Pos.ContainsNaN()||Intent.ContainsNaN()||FMath::Abs(Pos.Y)>.1||!Pos.Equals(C->GetComponentLocation(),.1))return false;
        auto G=Solver->ground(Slot->Key);
        // Original GenerateMove owns proposed velocity. The adapter receives
        // support-relative intent; do not add support carry a second time.
        float Target=float(Intent.X);bool bActive=Params.ProposedMove.bHasDirIntent&&FMath::Abs(Params.ProposedMove.DirectionIntent.X)>.01;
        if(!bActive)Target=0;
        const float Jump=G.support.id&&Intent.Z>50?float(Intent.Z):0;
        d32::Input In{Slot->Key,Target,Jump,bActive};
        if(Slot->FirstNativeFrame==INDEX_NONE)Slot->FirstNativeFrame=F;
        const uint64_t Next=Session->tick()+1;
        if(Slot->Submitted==Next){if(Slot->LastNativeFrame!=F||!(Slot->Input==In))return false;}
        else{
            if(Slot->LastNativeFrame!=INDEX_NONE&&F!=Slot->LastNativeFrame+1)return false;
            // Each pawn's native frame numbering may have a different origin.
            // Common activation fixes offset; every subsequent callback must
            // produce exactly one input for the same shared application frame.
            if(uint64_t(F-Slot->FirstNativeFrame+1)!=Next)return false;
            Slot->LastNativeFrame=F;Slot->Submitted=Next;Slot->Input=In;
        }
        const auto Pose=Solver->pose(Slot->Key);
        R.Start=A::ToPlane(Pos);R.Move.valid=true;R.Move.center={Pose.p.x,Pose.p.z};R.Move.velocity={Pose.v.x,Pose.v.z};R.Move.displacement=R.Move.center-R.Start;
        if(G.support.id&&G.nz>=MinGroundNormal){R.Move.ground.hit=true;R.Move.ground.key={G.support.id,uint32_t(Session->rev())};R.Move.ground.normal={G.nx,G.nz};R.Move.ground.point={G.point.x,G.point.z};R.Move.ground.bodyVelocity={G.pointVelocity.x,G.pointVelocity.z};}
        R.AngularVelocity=Params.ProposedMove.AngularVelocityDegrees;
        R.TargetRotation=UMovementUtils::ApplyAngularVelocityToRotator(S->GetOrientation_WorldSpace(),R.AngularVelocity,Params.TimeStep.StepMs*.001).Quaternion();
        R.TargetRotation=FRotationMatrix::MakeFromZX(FVector::UpVector,R.TargetRotation.GetForwardVector()).ToQuat();
        R.Substeps=4;R.Revision=int32(Session->rev());R.bReady=true;return true;
    }
    bool Advance(const APWGv3SandboxGameState& GS,float Dt,float& Backlog){
        if(!Session||!Session->healthy()||GS.PlayerArray.Num()!=Pawns.Num())return false;
        uint64_t Next=Session->tick()+1;bool Ready=true;
        for(auto& V:Pawns){
            auto* Pn=V.Pawn.Get();auto* M=Pn?Pn->FindComponentByClass<UMoverComponent>():nullptr;
            if(!Pn||!Pn->HasAuthority()||!Pn->GetController()||!M)return false;
            const auto Mode=M->GetMovementModeName();
            if(Mode!=TEXT("Walking")&&Mode!=TEXT("Falling")&&Mode!=TEXT("Sliding"))return false; // no dual authority; Ragdoll/traversal transfer remains explicit gate
            Ready&=V.Submitted==Next;
        }
        if(!Ready){BarrierWait+=Dt;Backlog=float(BarrierWait*1000);return BarrierWait<.25;}
        BarrierWait=0;Backlog=0;
        d32::Frame Frame{Epoch,Next,Session->rev()};for(auto& V:Pawns)Frame.inputs.push_back(V.Input);
        if(!Session->advance(std::move(Frame)))return false;
        // Real owner journal replay probe, same inputs, no client-controlled correction.
        if(!bReplayDone&&Next==120&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32ReplayProbe"))){
            d32::Input Input;auto Before=Session->hash();std::vector<uint64_t> Hashes;
            if(!Session->recordedInput(91,Pawns[0].Key,Input)||!Session->correct(91,Input,&Hashes)||Hashes.size()!=30||Session->hash()!=Before)return false;
            bReplayDone=true;UE_LOG(LogGP020C,Display,TEXT("GP020D32_REPLAY frames=30 match=1 epoch=%llu frame=%llu"),(unsigned long long)Epoch,(unsigned long long)Next);
        }
        if(Next>60){auto Events=Session->confirm(Next-60);if(!Events.empty())UE_LOG(LogGP020C,Display,TEXT("GP020D32_CONFIRMED events=%d through=%llu"),int32(Events.size()),(unsigned long long)(Next-60));}
        if(Pendulum.IsValid()&&!PresentNative())return false;
        return true;
    }
    void Publish(int32& Seq,int32& Bodies,int32& Contacts,TArray<FPWGv3DynamicSample>& Samples){
        Seq=int32(Session->tick());Samples.Reset();Contacts=0;
        auto Fill=[&](d32::Key Key,FPWGv3DynamicSample& S){auto P=Solver->pose(Key);S.Id=int32(Key.id);S.Position=Vector32(P.p);S.Velocity=Vector32(P.v);S.Angle=P.angle;S.AngularVelocity=P.omega;S.SnapshotSequence=Seq;S.WorldFrame=Seq;S.WorldRevision=int32(Session->rev());S.WorldEpoch=int32(Epoch);S.Mass=b2Body_GetMass(Solver->nativeBody(Key));};
        for(auto& V:Objects){FPWGv3DynamicSample S;Fill(V.Key,S);S.HalfX=V.HX;S.HalfZ=V.HZ;S.bBall=V.bBall;Samples.Add(S);}
        for(auto& V:Pawns){FPWGv3DynamicSample S;Fill(V.Key,S);S.bPawn=true;S.PlayerId=V.PlayerId;S.bDriveIntent=V.Input.active;S.TargetX=V.Input.targetX*.01f;Samples.Add(S);}
        Bodies=Samples.Num();
    }
    // Reflection bridge avoids a plugin -> game-module link dependency. Exact
    // UFunction signatures are an unapplied native patch contract. No call when absent.
    bool PrepareNative(APWGv3DynamicPlayground& Owner){
        auto* Cls=LoadClass<AActor>(nullptr,TEXT("/Game/POIKit/Underground/Actors/BP_Pendulum.BP_Pendulum_C"));
        if(!Cls||!Cls->FindFunctionByName(TEXT("ConfigureExternalPlanarPrepared"))||!Cls->FindFunctionByName(TEXT("ApplyExternalPlanarPose"))){UE_LOG(LogGP020C,Error,TEXT("GP020D32_NATIVE_HOOK_NOT_APPLIED"));return false;}
        auto* PayloadProp=FindFProperty<FClassProperty>(Cls,TEXT("PayloadClass"));
        auto* Default=Cls->GetDefaultObject<AActor>();auto* PayloadClass=PayloadProp?Cast<UClass>(PayloadProp->GetObjectPropertyValue_InContainer(Default)):nullptr;
        // The parent PullPushObject lifecycle is not yet verified. Require a real
        // pre-BeginPlay preparation hook on the actual class; do not spawn otherwise.
        if(!PayloadClass||!PayloadClass->FindFunctionByName(TEXT("PrepareExternalPlanarPayload"))){UE_LOG(LogGP020C,Error,TEXT("GP020D32_PAYLOAD_PREACTIVATION_MISSING"));return false;}
        // This is a deliberately closed capability gate until reviewed asset hook
        // and reflected parameter layout are proven on both roles. See exact patch
        // contract and pilot inspection. Do not claim native asset is integrated.
        UE_LOG(LogGP020C,Error,TEXT("GP020D32_NATIVE_FACTORY_REQUIRES_APPROVED_PAYLOAD_CONTRACT"));
        return false;
    }
    bool PresentNative(){return false;} // blocked until factory contract approved
};
