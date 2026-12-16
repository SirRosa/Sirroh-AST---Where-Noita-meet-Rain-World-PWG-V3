#include "Physics2D/PWGv3DynamicPlayground.h"
#include "Physics2D/PWGv3PlanarMode.h"
#include "Traversal/NativeAstBlueprintBridge.h"
#include "PWGv3SandboxGameMode.h"
#include "Physics2D/GP020Terrain/J3DeveloperInitialLoginUE.h"
#include "SandboxPanel/PWGv3SandboxPanelService.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "UObject/UnrealType.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Dom/JsonObject.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "HAL/PlatformTime.h"
#include "Engine/NetConnection.h"
#include "NetworkPredictionReplicationProxy.h"
#include "GameFramework/Pawn.h"
#if PWGV3_WITH_BOX2D
#include <box2d/box2d.h>
#endif
namespace P=PWGv3Physics2D;
namespace A=PWGv3MoverPhysics2D;
DEFINE_LOG_CATEGORY_STATIC(LogGP020C,Log,All);
#if PWGV3_WITH_BOX2D32
#include "GameFramework/GameModeBase.h"
#include "Backends/MoverNetworkPredictionLiaison.h"
#include "NetworkPredictionWorldManager.h"
#include "Engine/NetDriver.h"
#include "NetworkPredictionProxyInit.h"
#include "NetworkPredictionModelDefRegistry.h"
#include "NetworkPredictionSimulation.h"
#include "Integration/GP050ToolIntake.h"
#include "Physics2D/PWGv3ContinuousStepPresentation.h"
#include "WorldField/GP050/IntentQueue.h"
#include "Instrumentation/ManualR3Witness.h"
#include "Physics2D/GP020D32/Runtime32.inl"
#include "Physics2D/GP020D32/GP040RideViewportUE.h"

// One local authority-only NP model per domain. It is not a second solver
// or a replicated pawn. Priority 1 precedes the actual Mover model (50).
struct FPWGv3D32ClockState {
    int32 Frame=INDEX_NONE;
    void NetSerialize(const FNetSerializeParams& P){P.Ar<<Frame;}
    bool ShouldReconcile(const FPWGv3D32ClockState& A)const{return Frame!=A.Frame;}
    void Interpolate(const FPWGv3D32ClockState* A,const FPWGv3D32ClockState* B,float Pct){*this=Pct<.5f?*A:*B;}
    void ToString(FAnsiStringBuilderBase& B)const{B.Appendf("D32 native=%d",Frame);}
};
using FD32ClockStates=TNetworkPredictionStateTypes<void,FPWGv3D32ClockState,void>;
struct FPWGv3D32Clock {
    FNetworkPredictionProxy Proxy;
    APWGv3DynamicPlayground* Owner=nullptr;
    void SimulationTick(const FNetSimTimeStep& T,const TNetSimInput<FD32ClockStates>&,const TNetSimOutput<FD32ClockStates>& Out){
        Out.Sync->Frame=T.Frame;
        if(Owner)Owner->TickD32Domain(T.Frame,T.StepMS);
    }
};
struct FPWGv3D32ClockDef : FNetworkPredictionModelDef {
    NP_MODEL_BODY();
    using StateTypes=FD32ClockStates;
    using Simulation=FPWGv3D32Clock;
    using Driver=APWGv3DynamicPlayground;
    static const TCHAR* GetName(){return TEXT("PWGv3D32DomainClock");}
    static constexpr int32 GetSortPriority(){return int32(ENetworkPredictionSortPriority::First);}
};
template<> struct FNetworkPredictionDriver<FPWGv3D32ClockDef>:FNetworkPredictionDriverBase<FPWGv3D32ClockDef>{
    static constexpr FNetworkPredictionModelDefCapabilities GetCapabilities(){
        FNetworkPredictionModelDefCapabilities C;C.SupportedTickingPolicies=ENetworkPredictionTickingPolicy::Fixed;return C;
    }
};
NP_MODEL_REGISTER(FPWGv3D32ClockDef);
void APWGv3DynamicPlayground::InitializeSimulationState(FPWGv3D32ClockState* State,void*){if(State)*State={};}
#elif PWGV3_WITH_BOX2D
namespace {
constexpr float Step=1.f/60.f;
constexpr float GroundToleranceM=.0075f;
constexpr float MotorAcceleration=22.f; // m/s^2; prototype bounded force, not gait.
constexpr float PawnMass=80.f;
// D is an isolated contact experiment; the C runtime and evidence remain intact.
// The cap is a traction budget, not a velocity clamp. Solver contacts determine
// the actual velocity. Air control cannot erase a free external impulse at idle.
constexpr float TractionCoefficient=1.1f, AirAcceleration=3.f;
bool ContactD(){return FParse::Param(FCommandLine::Get(),TEXT("PWGv3Physics2DContactD"));}
b2Vec2 Meters(P::V V){return {float(V.x*.01),float(V.z*.01)};}
P::V Cm(b2Vec2 V){return {double(V.x)*100.,double(V.y)*100.};}
b2Vec2 Meters(FVector V){return Meters(A::ToPlane(V));}
FVector ToUnreal(b2Vec2 V){return A::FromPlane(Cm(V));}
void* Tag(int32 Id){return reinterpret_cast<void*>(UPTRINT(Id));}
int32 Id(b2ShapeId S){return int32(reinterpret_cast<UPTRINT>(b2Shape_GetUserData(S)));}
struct FBody {b2BodyId Body=b2_nullBodyId; int32 Key=0; float HX=0,HZ=0;bool bBall=false;};
struct FJointProbe {b2JointId Joint=b2_nullJointId; b2BodyId A=b2_nullBodyId,B=b2_nullBodyId;int32 Key=0;};
struct FPawnBody {
    b2BodyId Body=b2_nullBodyId;
    float TargetX=0,Jump=0,MinGround=.7f;
    bool bGrounded=false,bJumpLatched=false;
    int32 Key=0;
    P::Hit Ground;
    float Impulse=0;
    int32 Contacts=0;
    bool bDriveIntent=false;
    b2BodyId SupportBody=b2_nullBodyId;
    b2Vec2 SupportPoint={0,0},SupportNormal={0,1};
    float SupportImpulse=0,DriveBudget=0,DriveApplied=0,PreVx=0,AfterMotorVx=0,MinSeparation=0;
};
void ReadContacts(b2BodyId Body,float MinGround,P::Hit& Ground,int32& Count,float& Impulse,FPawnBody* Pawn=nullptr,float* MinSeparation=nullptr){
    Ground={};Count=0;Impulse=0;
    if(Pawn){Pawn->SupportBody=b2_nullBodyId;Pawn->SupportImpulse=0;Pawn->MinSeparation=0;}
    if(MinSeparation)*MinSeparation=0;
    TArray<b2ContactData> Data;
    Data.SetNum(b2Body_GetContactCapacity(Body));
    if(Data.IsEmpty())return;
    const int32 N=b2Body_GetContactData(Body,Data.GetData(),Data.Num());
    for(int32 I=0;I<N;++I){
        const auto& C=Data[I];
        const bool bA=B2_ID_EQUALS(b2Shape_GetBody(C.shapeIdA),Body);
        const b2ShapeId Other=bA?C.shapeIdB:C.shapeIdA;
        const auto Normal=C.manifold.normal;
        const P::V Toward{bA?-Normal.x:Normal.x,bA?-Normal.y:Normal.y};
        for(int32 J=0;J<C.manifold.pointCount;++J){
            const auto& Point=C.manifold.points[J];
            if(Point.separation>GroundToleranceM)continue;
            ++Count;Impulse+=ContactD()?Point.totalNormalImpulse:Point.normalImpulse;
            if(MinSeparation)*MinSeparation=FMath::Min(*MinSeparation,Point.separation);
            if(Pawn){
                Pawn->MinSeparation=FMath::Min(Pawn->MinSeparation,Point.separation);
                if(Toward.z>=MinGround)
                    Pawn->SupportImpulse+=FMath::Max(0.f,Point.totalNormalImpulse)*float(Toward.z);
            }
            if(Toward.z>=MinGround&&(!Ground.hit||Toward.z>Ground.normal.z)){
                Ground.hit=true;Ground.fraction=0;Ground.normal=Toward;
                Ground.separation=double(Point.separation)*100.;
                Ground.key={uint64_t(Id(Other)),1};
                Ground.point=Cm(Point.point);
                Ground.bodyVelocity=Cm(b2Body_GetLinearVelocity(b2Shape_GetBody(Other)));
                if(Pawn){
                    Pawn->SupportBody=b2Shape_GetBody(Other);Pawn->SupportPoint=Point.point;
                    Pawn->SupportNormal={float(Toward.x),float(Toward.z)};
                }
            }
        }
    }
}
}
struct FPWGv3DynamicWorld {
    b2WorldId World=b2_nullWorldId;
    TArray<FBody> Objects;
    TArray<FJointProbe> Joints;
    b2BodyId StaticBody=b2_nullBodyId;
    TMap<TWeakObjectPtr<APawn>,FPawnBody> Pawns;
    double Accumulator=0;
    int32 NextPawn=100;
    ~FPWGv3DynamicWorld(){if(B2_IS_NON_NULL(World))b2DestroyWorld(World);}
    bool Init(){
        auto WD=b2DefaultWorldDef();WD.gravity={0,-9.81f};
        World=b2CreateWorld(&WD);
        if(B2_IS_NULL(World))return false;
        auto BD=b2DefaultBodyDef();
        auto Static=b2CreateBody(World,&BD);StaticBody=Static;
        for(const auto& S:P::SandboxFixture()){
            auto SD=b2DefaultShapeDef();SD.material.friction=.7f;SD.userData=Tag(int32(S.key.id));
            const b2Segment Shape{Meters(S.a),Meters(S.b)};
            b2CreateSegmentShape(Static,&SD,&Shape);
        }
        // D uses the same terrain; no new actor-per-edge or divergent world.
        if(ContactD()){
            Spawn(21,-680,42,40,40,false,0,35.f);
            Spawn(22,-430,52,52,50,false,0,100.f);
            // Left-wall trap, 2 cm initial gap. Right-wall hinged object has
            // 1 cm clearance; static terrain must still collide with it.
            Spawn(26,-1556,42,42,42,false,0,70.f);
            auto Fixed=Spawn(27,1007,42,42,42,false,0,85.f);
            Hinge(27,Static,Fixed,{10.07f,.84f},{0,.42f},true);
            // Two actual planar revolute joints, matching APOIPendulum's
            // native topology (300 cm rod, 3 kg). This is a derivative test
            // fixture, NOT a claim of native AST asset compatibility.
            // Anchor 530cm, payload half-height 100cm, floor clearance 30cm.
            auto Rod=Spawn(28,-1250,380,4,150,false,0,3.f,true);
            auto Payload=Spawn(29,-1250,130,45,100,false,0,80.f);
            Hinge(28,Static,Rod,{-12.5f,5.3f},{0,1.5f},false);
            Hinge(29,Rod,Payload,{0,-1.5f},{0,1.f},false);
            b2Body_SetLinearVelocity(Rod,{1.f,0});
            b2Body_SetLinearVelocity(Payload,{1.f,0});
            // Independent moving body for reverse impact; no pawn pose/velocity injection.
            auto Reverse=Spawn(25,-1450,42,38,38,true,0,100.f);
            b2Body_SetLinearVelocity(Reverse,{5.f,0});
            return B2_IS_NON_NULL(World);
        }
        // Physical geometry in meters; spawn above floor and on the real A slope.
        Spawn(21,-680,215,40,40,false,.31f,35.f);
        Spawn(22,-430,52,52,50,false,-.05f,100.f);
        Spawn(23,420,190,36,36,true,0.f,55.f);
        Spawn(24,-1280,190,32,32,true,0.f,20.f);
        // Bounded initial condition for reverse-impact probe, not scripted knockback.
        Spawn(25,-1520,42,42,42,true,0.f,180.f);
        b2Body_SetLinearVelocity(Objects.Last().Body,{6.f,0.f});
        return B2_IS_NON_NULL(World);
    }
    void Hinge(int32 Key,b2BodyId A,b2BodyId B,b2Vec2 LocalA,b2Vec2 LocalB,bool Collide){
        auto D=b2DefaultRevoluteJointDef();D.bodyIdA=A;D.bodyIdB=B;D.localAnchorA=LocalA;D.localAnchorB=LocalB;D.collideConnected=Collide;
        Joints.Add({b2CreateRevoluteJoint(World,&D),A,B,Key});
    }
    b2BodyId Spawn(int32 Key,float X,float Z,float HX,float HZ,bool Ball,float Angle,float Mass,bool NoContacts=false){
        auto BD=b2DefaultBodyDef();BD.type=b2_dynamicBody;
        BD.position={X*.01f,Z*.01f};BD.rotation=b2MakeRot(Angle);BD.isBullet=true;
        const auto Body=b2CreateBody(World,&BD);
        auto SD=b2DefaultShapeDef();SD.userData=Tag(Key);SD.material.friction=.65f;
        SD.material.restitution=.12f;SD.material.rollingResistance=Ball?.05f:0.f;
        const float Area=Ball?PI*FMath::Square(HX*.01f):4*HX*HZ*.0001f;
        SD.density=Mass/Area;
        if(NoContacts)SD.filter.maskBits=0; // native rod is non-colliding; payload is solid
        if(Ball){const b2Circle Shape{{0,0},HX*.01f};b2CreateCircleShape(Body,&SD,&Shape);}
        else{const auto Shape=b2MakeBox(HX*.01f,HZ*.01f);b2CreatePolygonShape(Body,&SD,&Shape);}
        Objects.Add({Body,Key,HX,HZ,Ball});return Body;
    }
    FPawnBody* Add(APawn* Pawn,UMoverComponent& M,const UCapsuleComponent& C){
        if(!Pawn||!Pawn->HasAuthority()||!Pawn->GetController())return nullptr;
        if(auto* Old=Pawns.Find(Pawn))return Old;
        const FVector Pos=C.GetComponentLocation();
        // Explicit 0.6 cm solver skin covers native 0.5 cm slop and A's 0.1 cm nominal skin.
        const float R=C.GetScaledCapsuleRadius()*.01f+.006f,H=C.GetScaledCapsuleHalfHeight()*.01f+.006f;
        if(FMath::Abs(Pos.Y)>.1||H<=R)return nullptr;
        auto BD=b2DefaultBodyDef();BD.type=b2_dynamicBody;
        BD.position=Meters(Pos);BD.linearVelocity=Meters(M.GetVelocity());
        BD.fixedRotation=true;BD.isBullet=true;BD.enableSleep=false;
        BD.gravityScale=float(-M.GetGravityAcceleration().Z/981.);
        if(!FMath::IsFinite(BD.gravityScale)||BD.gravityScale<0)return nullptr;
        auto SD=b2DefaultShapeDef();SD.material.friction=0;SD.material.restitution=0;
        SD.density=PawnMass/(4*R*(H-R)+PI*R*R);
        FPawnBody V;V.Body=b2CreateBody(World,&BD);V.Key=NextPawn++;SD.userData=Tag(V.Key);
        const b2Capsule Shape{{0,-(H-R)},{0,H-R},R};
        b2CreateCapsuleShape(V.Body,&SD,&Shape);
        V.bGrounded=false; // only post-step native contacts establish support.
        UE_LOG(LogGP020C,Display,TEXT("GP020C_PAWN id=%d pawn=%s gravity_scale=%.4f mass=%.3f"),V.Key,*GetNameSafe(Pawn),BD.gravityScale,b2Body_GetMass(V.Body));
        return &Pawns.Add(Pawn,V);
    }
    void Tick(float Dt,int32& Seq,float& Us,float& Backlog,int32& Bodies,int32& Contacts,TArray<FPWGv3DynamicSample>& Samples){
        for(auto It=Pawns.CreateIterator();It;++It){
            APawn* Pawn=It.Key().Get();
            // The unwrapped native ragdoll/traversal mode must never coexist
            // with an active solver capsule. Stop participating; a re-entry
            // needs a separate authorized lifecycle/pose transfer.
            const auto* M=Pawn?Pawn->FindComponentByClass<UMoverComponent>():nullptr;
            const FName Mode=M?M->GetMovementModeName():NAME_None;
            if(!Pawn||!Pawn->GetController()||!M||(Mode!=TEXT("Walking")&&Mode!=TEXT("Falling")&&Mode!=TEXT("Sliding"))){
                UE_LOG(LogGP020C,Warning,TEXT("GP020C_SUSPEND pawn=%s mode=%s"),*GetNameSafe(Pawn),*Mode.ToString());
                b2DestroyBody(It.Value().Body);It.RemoveCurrent();
            }
        }
        Accumulator+=Dt;
        int32 Steps=0;
        while(Accumulator+1.e-7>=Step&&Steps<4){
            for(auto& Pair:Pawns){
                auto& P=Pair.Value;
                const auto V=b2Body_GetLinearVelocity(P.Body);
                const float Mass=b2Body_GetMass(P.Body);
                float Dx=FMath::Clamp(P.TargetX-V.x,-MotorAcceleration*Step,MotorAcceleration*Step);
                P.PreVx=V.x;
                if(ContactD()){
                    const bool Supported=P.bGrounded&&B2_IS_NON_NULL(P.SupportBody);
                    const b2Vec2 Tangent=Supported?b2Vec2{P.SupportNormal.y,-P.SupportNormal.x}:b2Vec2{1,0};
                    const b2Vec2 SupportV=Supported?b2Body_GetWorldPointVelocity(P.SupportBody,P.SupportPoint):b2Vec2{0,0};
                    const float CurrentAlong=V.x*Tangent.x+V.y*Tangent.y;
                    // At idle on a moving support, brake relative to that support.
                    // Preserve native deceleration proposal on fixed terrain.
                    const float TargetAlong=!P.bDriveIntent&&FMath::Abs(P.TargetX)<.01f
                        ?SupportV.x*Tangent.x+SupportV.y*Tangent.y
                        :P.TargetX/FMath::Max(.7f,Tangent.x);
                    // A previous step's measured load bounds this step's traction.
                    // Clip impact spikes to twice nominal body weight. No load in
                    // air means no ground traction and only bounded active air input.
                    const float NominalLoad=Mass*9.81f*b2Body_GetGravityScale(P.Body)*Step;
                    P.DriveBudget=Supported?FMath::Min(Mass*MotorAcceleration*Step,TractionCoefficient*FMath::Clamp(P.SupportImpulse,0.f,2.f*NominalLoad))
                        :(P.bDriveIntent?Mass*AirAcceleration*Step:0.f);
                    P.DriveApplied=FMath::Clamp(Mass*(TargetAlong-CurrentAlong),-P.DriveBudget,P.DriveBudget);
                    const b2Vec2 J={P.DriveApplied*Tangent.x,P.DriveApplied*Tangent.y};
                    if(FMath::Abs(P.DriveApplied)>1.e-5f){
                        b2Body_ApplyLinearImpulseToCenter(P.Body,J,true);
                        if(Supported&&b2Body_GetType(P.SupportBody)==b2_dynamicBody)
                            b2Body_ApplyLinearImpulse(P.SupportBody,{-J.x,-J.y},P.SupportPoint,true);
                    }
                    Dx=0; // do not apply C's independent horizontal motor as well
                }
                // One gravity owner: Box2D. AST's vertical proposal is only
                // consumed as a grounded jump edge, not gravity each tick.
                const float Dz=P.Jump>0?FMath::Max(0.f,P.Jump-V.y):0.f;P.Jump=0;
                if(FMath::Abs(Dx)>1.e-5||Dz>0)b2Body_ApplyLinearImpulseToCenter(P.Body,{Mass*Dx,Mass*Dz},true);
                P.AfterMotorVx=b2Body_GetLinearVelocity(P.Body).x;
            }
            TMap<int32,b2Vec2> PreStep;
            for(const auto& Pair:Pawns)PreStep.Add(Pair.Value.Key,b2Body_GetLinearVelocity(Pair.Value.Body));
            const double T=FPlatformTime::Seconds();
            b2World_Step(World,Step,4);
            Us=float((FPlatformTime::Seconds()-T)*1.e6);
            ++Seq;++Steps;Accumulator-=Step;
            for(auto& Pair:Pawns){
                auto& P=Pair.Value;ReadContacts(P.Body,P.MinGround,P.Ground,P.Contacts,P.Impulse,ContactD()?&P:nullptr);
                P.bGrounded=P.Ground.hit;
                TArray<b2ContactData> CD;CD.SetNum(b2Body_GetContactCapacity(P.Body));
                const int32 N=CD.IsEmpty()?0:b2Body_GetContactData(P.Body,CD.GetData(),CD.Num());
                for(int32 I=0;I<N;++I){
                    const auto& Contact=CD[I];const bool IsA=B2_ID_EQUALS(b2Shape_GetBody(Contact.shapeIdA),P.Body);
                    const int32 Other=Id(IsA?Contact.shapeIdB:Contact.shapeIdA);
                    if(!ContactD()&&(Other<21||Other>25))continue;
                    for(int32 J=0;J<Contact.manifold.pointCount;++J){
                        const auto& Pt=Contact.manifold.points[J];if((ContactD()?Pt.totalNormalImpulse:Pt.normalImpulse)<=0.01f)continue;
                        const auto V=b2Body_GetLinearVelocity(P.Body),Before=PreStep[P.Key];
                        const float Nx=Contact.manifold.normal.x*(IsA?-1.f:1.f),Nz=Contact.manifold.normal.y*(IsA?-1.f:1.f);
                        if(ContactD())UE_LOG(LogGP020C,Display,TEXT("GP020D_CONTACT seq=%d pawn=%d other=%d target=%.4f pre=%.4f motor=%.4f post=%.4f drive_ns=%.5f budget_ns=%.5f nx=%.5f nz=%.5f total_normal_ns=%.5f tangent_ns=%.5f separation_m=%.5f"),Seq,P.Key,Other,P.TargetX,P.PreVx,P.AfterMotorVx,V.x,P.DriveApplied,P.DriveBudget,Nx,Nz,Pt.totalNormalImpulse,Pt.tangentImpulse,Pt.separation);
                        UE_LOG(LogGP020C,Display,TEXT("GP020C_PAIR seq=%d pawn=%d other=%d target=%.4f pre_vx=%.4f pre_vz=%.4f post_vx=%.4f post_vz=%.4f nx=%.5f nz=%.5f impulse=%.5f separation=%.5f"),Seq,P.Key,Other,P.TargetX,Before.x,Before.y,V.x,V.y,Nx,Nz,Pt.normalImpulse,Pt.separation);
                    }
                }
                if(!P.bGrounded)P.bJumpLatched=false;
                if(Seq%6==0||P.Impulse>10.f){
                    const auto Pos=ToUnreal(b2Body_GetPosition(P.Body)),Vel=ToUnreal(b2Body_GetLinearVelocity(P.Body));
                    UE_LOG(LogGP020C,Display,TEXT("GP020C_PAWN_STEP seq=%d id=%d x=%.3f z=%.3f vx=%.3f vz=%.3f target=%.3f ground=%llu contacts=%d impulse=%.5f"),Seq,P.Key,Pos.X,Pos.Z,Vel.X,Vel.Z,P.TargetX*100,(unsigned long long)P.Ground.key.id,P.Contacts,P.Impulse);
                }
            }
            UE_LOG(LogGP020C,Display,TEXT("GP020C_WORLD_STEP seq=%d us=%.3f"),Seq,Us);
        }
        Backlog=float(Accumulator*1000.);
        Bodies=1+Objects.Num()+Pawns.Num();
        Contacts=0;Samples.Reset();
        for(const auto& B:Objects){
            FPWGv3DynamicSample S;S.Id=B.Key;S.HalfX=B.HX;S.HalfZ=B.HZ;S.bBall=B.bBall;
            S.Position=ToUnreal(b2Body_GetPosition(B.Body));S.Velocity=ToUnreal(b2Body_GetLinearVelocity(B.Body));
            S.Angle=b2Rot_GetAngle(b2Body_GetRotation(B.Body));S.AngularVelocity=b2Body_GetAngularVelocity(B.Body);S.Mass=b2Body_GetMass(B.Body);
            P::Hit Ignore;ReadContacts(B.Body,.7f,Ignore,S.Contacts,S.Impulse,nullptr,&S.MinSeparation);Contacts+=S.Contacts;
            S.SnapshotSequence=Seq;
            if(ContactD())for(const auto& J:Joints)if(J.Key==B.Key){
                const auto A=b2Body_GetWorldPoint(J.A,b2Joint_GetLocalAnchorA(J.Joint));
                const auto Bp=b2Body_GetWorldPoint(J.B,b2Joint_GetLocalAnchorB(J.Joint));
                const auto F=b2Joint_GetConstraintForce(J.Joint);
                S.JointErrorCm=100.f*FMath::Sqrt(FMath::Square(A.x-Bp.x)+FMath::Square(A.y-Bp.y));
                S.ConstraintForceN=FMath::Sqrt(F.x*F.x+F.y*F.y);
            }
            Samples.Add(S);
        }
        if(ContactD())for(const auto& Pair:Pawns){
            const auto& B=Pair.Value;FPWGv3DynamicSample S;
            S.Id=B.Key;S.bPawn=true;S.SnapshotSequence=Seq;
            S.Position=ToUnreal(b2Body_GetPosition(B.Body));S.Velocity=ToUnreal(b2Body_GetLinearVelocity(B.Body));S.Mass=b2Body_GetMass(B.Body);
            S.Contacts=B.Contacts;S.Impulse=B.Impulse;S.MinSeparation=B.MinSeparation;
            S.DriveApplied=B.DriveApplied;S.DriveBudget=B.DriveBudget;S.PreVx=B.PreVx;S.AfterMotorVx=B.AfterMotorVx;S.TargetX=B.TargetX;S.bDriveIntent=B.bDriveIntent;
            Samples.Add(S);
        }
    }
};
#else
struct FPWGv3DynamicWorld {};
#endif

APWGv3DynamicPlayground::APWGv3DynamicPlayground(){
    bReplicates=true;bAlwaysRelevant=true;SetReplicateMovement(false);SetNetUpdateFrequency(30);
    PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PrePhysics;
}
bool APWGv3DynamicPlayground::NativeOnly(){return FParse::Param(FCommandLine::Get(),TEXT("PWGv3Physics2DNativeRef"))&&!FParse::Param(FCommandLine::Get(),TEXT("PWGv3Physics2DDynamic"));}
bool APWGv3DynamicPlayground::J1Requested(){return FParse::Param(FCommandLine::Get(),TEXT("PWGv3J1Terrain"));}
bool APWGv3DynamicPlayground::J3Requested(){return J1Requested()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3TerrainMP"));}
bool APWGv3DynamicPlayground::J3AttachedRequested(){return J3Requested()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3AttachedPilot"));}
bool APWGv3DynamicPlayground::GP050ProductRequested(){return FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050Product"));}
bool APWGv3DynamicPlayground::TraversalNPRequested(){return TraversalNPProtocolRequested()!=0;}
uint8 APWGv3DynamicPlayground::TraversalNPProtocolRequested(){
#if PWGV3_WITH_BOX2D32
    const auto Side=PWGv3J3UE::LocalScaledSide();
    const bool Requested=J3Requested()&&!J3AttachedRequested()&&Side&&*Side&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040TraversalNP"))&&
        !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP031F5Resume"));
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ContinuousStepMP"))){
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        const TCHAR* Cmd=FCommandLine::Get();
        FString Role;
        return J3Requested()&&!J3AttachedRequested()&&Side&&*Side&&
            FParse::Param(Cmd,TEXT("PWGv3GP050StepCourse"))&&
            FParse::Param(Cmd,TEXT("PWGv3Harness"))&&FParse::Param(Cmd,TEXT("PWGv3Sandbox"))&&
            FParse::Param(Cmd,TEXT("PWGv3D2WriterPilot"))&&
            !FParse::Param(Cmd,TEXT("PWGv3GP050ContinuousStepSP"))&&
            !FParse::Param(Cmd,TEXT("PWGv3GP050Product"))&&
            !FParse::Param(Cmd,TEXT("PWGv3GP040TraversalOwnersNP"))&&
            !FParse::Param(Cmd,TEXT("PWGv3GP040TraversalNP"))&&
            !FParse::Param(Cmd,TEXT("PWGv3Persistence"))&&
            !FString(Cmd).Contains(TEXT("PWGv3GP031F5Root="))&&
            FParse::Value(Cmd,TEXT("PWGv3Role="),Role)&&(Role==TEXT("host")||Role==TEXT("client"))?
            d32::terrain::j3::TraversalStepsScaledNP:0;
#else
        return 0;
#endif
    }
    if(!Requested)return 0;
    // Local request only, not a peer grant or an independently authored object admission.
    return FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040TraversalOwnersNP"))?10:9;
#else
    return 0;
#endif
}
bool APWGv3DynamicPlayground::J1Interactive()const{
    if(J3ResetBlocked())return false;
#if PWGV3_WITH_BOX2D32
    if(J3Requested()&&!HasAuthority())return J3Client&&J3Client->Interactive();
    return bActive&&Physics&&Physics->JointInteractive();
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::NativeAstInputAdmitted(const APawn& Pawn,int32* Reason)const{
    auto Result=[&](int32 Gate){if(Reason)*Reason=Gate;return Gate==0;};
#if PWGV3_WITH_BOX2D32
    const uint8 Protocol=TraversalNPProtocolRequested();
    if(!Protocol&&HasAuthority()&&GetNetMode()==NM_Standalone&&Physics&&IsInGameThread()&&
       Pawn.GetWorld()==GetWorld()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstLive"))){
        const auto* V=Physics->Pawns.FindByPredicate([&](const auto& X){return X.Pawn.Get()==&Pawn;});
        return Result(V&&Physics->GuidedBasinAstOwnerMatches32(*V)&&
            pwg::traversal::NativeAstCatchCatalogueValid(V->CatchCatalogue)?0:11);
    }
    if(!IsInGameThread()||!Protocol||Protocol==11||!Pawn.IsLocallyControlled()||
       Pawn.GetWorld()!=GetWorld())return Result(1);
    if(!J1Interactive())return Result(2);
    const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
    if(!PS||PS->GetPawn()!=&Pawn||PS->PawnEpoch<=0)return Result(3);
    if(HasAuthority()){
        if(!Physics||Physics->Pawns.Num()!=2||
           Physics->SelectedTraversalReceipt32()!=d32::terrain::j3::npTraversal(Protocol))return Result(4);
        // NP9 has no object owners; NP10 requires the exact pinned native owner ledger.
        if(Protocol==10){
            const auto& Contract=Physics->NativeObjectContract;
            if(!Contract||Contract->objects.empty()||Contract->objects.size()!=size_t(Physics->Objects.Num()))return Result(4);
            for(int32 I=0;I<Physics->Objects.Num();++I){
                const auto& O=Physics->Objects[I];const auto& Expected=Contract->objects[size_t(I)].owner;
                if(!O.Owner||O.Key!=Expected.key||!(*O.Owner==Expected))return Result(4);
            }
        }else if(Physics->NativeObjectContract||Physics->Objects.Num()!=0)return Result(4);
        const auto* V=Physics->Pawns.FindByPredicate([&](const auto& X){return X.Pawn.Get()==&Pawn;});
        if(!V||!V->bLocal)return Result(5);
        if(!pwg::traversal::NativeAstCatchCatalogueValid(V->CatchCatalogue))return Result(6);
        return Result(Physics->J3NativeMatches(*V)?0:7);
    }
    if(!J3Client||J3Client->TraversalProtocol!=Protocol||!J3Client->Replica||
       bool(J3Client->Replica->ProfileContract().objects())!=(Protocol==10)||
       J3Client->LocalPawn.Get()!=&Pawn)return Result(8);
    for(const auto& Entry:J3Client->TraversalCatalogue)
        if(Entry.Player==uint64(PS->GetPlayerId())&&Entry.Generation==uint64(PS->PawnEpoch))
            return Result(Entry.Attempted&&pwg::traversal::NativeAstCatchCatalogueValid(Entry.Entries)?0:9);
#endif
    return Result(10);
}
bool APWGv3DynamicPlayground::NativeAstBeam(const APawn& Pawn,double Right,double Forward,FPWGv3AstBeamRead& Out,bool bPresentationOnly)const{
    Out={};
#if PWGV3_WITH_BOX2D32
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040AuthoredBeam"))||
       TraversalNPProtocolRequested()!=10||!IsInGameThread()||
       Pawn.GetWorld()!=GetWorld()||!J1Interactive()||
       (!bPresentationOnly&&!NativeAstInputAdmitted(Pawn)))return false;
    const auto* M=Pawn.FindComponentByClass<UMoverComponent>();
    const auto* Settings=M?M->FindSharedSettings<UCommonLegacyMovementSettings>():nullptr;
    const auto* Capsule=M?Cast<UCapsuleComponent>(M->GetUpdatedComponent()):nullptr;
    if(!Settings||!Capsule||Capsule->IsSimulatingPhysics()||
       !FMath::IsFinite(Settings->MaxWalkSlopeCosine))return false;
    const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
    if(!PS||PS->GetPawn()!=&Pawn||PS->PawnEpoch<=0)return false;
    using LaneType=pwg::field::traversal32::authored::FBeamLane;
    const LaneType* Lane=nullptr;
    d32::Key Own{},Beam{};
    d32::Pose Pose{};
    d32::ContactView Ground;
    std::optional<FPWGv3J3Client::Roster> Roster;
    bool bAction=false;
    uint64 Frame=0,Revision=0,GeometryRevision=0;
    int64 NativeOrigin=-1;
    if(HasAuthority()){
        if(!Physics||!Physics->BeamLane||!Physics->NativeObjectContract||!Physics->Solver||!Physics->Clock||
           !Physics->Session||!Physics->Joint||!Physics->Clock->healthy()||!Physics->Solver->healthy()||
           Physics->NativeObjectContract->objects.size()!=1)return false;
        const auto Bundle=Physics->Joint->bundle();
        if(!Bundle||!Bundle->bound)return false;
        Frame=Physics->Session->tick();Revision=Physics->Session->rev();
        GeometryRevision=Bundle->bound->id.content.geometryRevision;NativeOrigin=Physics->Clock->origin();
        if(Frame!=Physics->Clock->tick())return false;
        const auto* V=Physics->Pawns.FindByPredicate([&](const auto& X){return X.Pawn.Get()==&Pawn&&X.PawnEpoch==PS->PawnEpoch;});
        if(!V||!Physics->J3NativeMatches(*V)||V->CommittedFrame<=0||uint64(V->CommittedFrame)!=Frame||
           (!bPresentationOnly&&!V->CommittedPosition.Equals(Capsule->GetComponentLocation(),.1))||
           !FMath::IsNearlyEqual(V->HX,Capsule->GetScaledCapsuleRadius(),.01f)||
           !FMath::IsNearlyEqual(V->HZ,Capsule->GetScaledCapsuleHalfHeight(),.01f))return false;
        Lane=&*Physics->BeamLane;Own=V->Key;Beam=Physics->NativeObjectContract->objects.front().owner.key;
        if(!Physics->Solver->bindingValid(Own)||!Physics->Solver->bindingValid(Beam))return false;
        Pose=Physics->Solver->pose(Own);Ground=Physics->Solver->ground(Own);
        const auto Action=Physics->Solver->traversalAction(Own);bAction=Action&&Action->ticket.active;
    }else{
        if(!J3Client||!J3Client->BeamLane||!J3Client->Replica)return false;
        Roster=J3Client->CurrentRoster();if(!Roster)return false;
        auto& Replica=*J3Client->Replica;
        const auto& Contract=Replica.ProfileContract().objects();
        const auto* Game=Replica.Gameplay(*Roster);
        if(!Contract||Contract->objects.size()!=1||!Game||Game->epoch!=uint64(J3Client->Admission.Epoch))return false;
        Frame=Game->frame;Revision=Game->revision;GeometryRevision=Game->geometryRevision;NativeOrigin=Game->nativeOrigin;
        const auto Member=std::find_if(Game->members.begin(),Game->members.end(),[&](const auto& V){
            return V.player==uint64(PS->GetPlayerId())&&V.generation==uint64(PS->PawnEpoch);});
        if(Member==Game->members.end())return false;
        Lane=&*J3Client->BeamLane;Own=Member->capsule;Beam=Contract->objects.front().owner.key;
        const auto Body=std::find_if(Game->bodies.begin(),Game->bodies.end(),[&](const auto& B){return B.key==Own;});
        if(Body==Game->bodies.end()||!Replica.SupportBinding(Own,*Roster)||!Replica.SupportBinding(Beam,*Roster))return false;
        Pose=Body->pose;Ground=Replica.Ground(Own,*Roster);bAction=Member->action&&Member->action->ticket.active;
    }
    const FVector Center(Pose.p.x,0,Pose.p.z);
    if(!Own.epoch||!Own.id||!Beam.id||Beam.epoch!=Own.epoch||!Frame||!Revision||!GeometryRevision||
       NativeOrigin<0||Center.ContainsNaN()||(!bPresentationOnly&&!Center.Equals(Capsule->GetComponentLocation(),.1)))return false;
    // The Mover presentation cache may lag behind the last completed fixed
    // NP interval (several fixed ticks can run in one engine frame).
    // Only the exact native committed sample is eligible. Try cached first;
    // otherwise read the real pending sync state, never infer from a pose.
    auto Matches=[&](const FMoverSyncState& Sync){
        const auto* S=Sync.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* N=Sync.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        return S&&N&&N->ProtocolVersion==10&&!N->LocalResyncTicks&&
            N->Epoch>0&&uint64(N->Epoch)==Own.epoch&&N->OwnId>0&&uint64(N->OwnId)==Own.id&&
            N->Frame>0&&uint64(N->Frame)==Frame&&N->Revision>0&&uint64(N->Revision)==Revision&&
            N->GeometryRevision>0&&uint64(N->GeometryRevision)==GeometryRevision&&N->NativeOrigin==NativeOrigin&&
            (!HasAuthority()||N->bAuthorityBundle)&&
            S->GetLocation_WorldSpace().Equals(Center,.1)&&
            S->GetVelocity_WorldSpace().Equals(FVector(Pose.v.x,0,Pose.v.z),.1);
    };
    if(!bPresentationOnly&&!Matches(M->GetSyncState())){
        auto* Liaison=Pawn.FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
        FMoverSyncState Pending;
        if(!Liaison||!Liaison->ReadPendingSyncState(Pending)||!Matches(Pending))return false;
    }
    const auto Value=Lane->MovementValue(Right,Forward,Pawn.GetControlRotation().Yaw);
    if(!Value)return false;
    const bool bNativeSupport=!bAction&&Ground.support==Beam&&FMath::IsFinite(Ground.nz)&&Ground.nz>=Settings->MaxWalkSlopeCosine;
    // Both original callers use the same actual contact/endpoint policy.
    return pwg::field::traversal32::authored::ReadBeamContact(*Lane,Center,*Value,bNativeSupport,Out,
        [&](d32::XZ Start,d32::XZ Delta){
            return HasAuthority()?Physics->Solver->beamEntryRay(Own,Beam,Start,Delta):
                J3Client->Replica->BeamEntryRay(Own,Beam,Start,Delta,*Roster);
        });
#else
    return false;
#endif
}
bool PWGv3ContinuousStep::StandaloneRequested(){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32
    return FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ContinuousStepSP"));
#else
    return false;
#endif
}
bool PWGv3ContinuousStep::NetworkRequested(){return APWGv3DynamicPlayground::TraversalNPProtocolRequested()==11;}
bool PWGv3ContinuousStep::Requested(){return StandaloneRequested()||NetworkRequested();}
EPWGv3ContourStartup PWGv3ContinuousStep::ContourStartupState(const APawn& Pawn){
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||(Pawn.GetNetMode()!=NM_Client&&Pawn.GetNetMode()!=NM_ListenServer))
        return EPWGv3ContourStartup::NotRequired;
    const auto Side=PWGv3J3UE::LocalScaledSide();
    const bool Verified=Side&&(*Side==128||*Side==256);
    const bool Product=APWGv3DynamicPlayground::GP050ProductRequested()&&
        APWGv3DynamicPlayground::TraversalNPProtocolRequested()==9&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstVisual"));
    if(!Verified||(!NetworkRequested()&&!Product))return EPWGv3ContourStartup::NotRequired;
    const auto* World=APWGv3DynamicPlayground::Find(Pawn.GetWorld());
    // The local joint/replica gate opens only after its field presentation is installed.
    // Do not infer readiness from replicated fixture state, a timer, or a pawn spawn.
    if(World&&World->J1Interactive())return EPWGv3ContourStartup::Ready;
    return EPWGv3ContourStartup::Waiting;
#else
    return EPWGv3ContourStartup::NotRequired;
#endif
}
bool PWGv3ContinuousStep::Read(const APawn& Pawn,FPWGv3ContinuousStepRead& Out){
    Out={};
    if(!IsInGameThread()||!Requested())return false;
    const auto* World=APWGv3DynamicPlayground::Find(Pawn.GetWorld());
    return World&&World->ReadContinuousStep(Pawn,Out);
}
bool APWGv3DynamicPlayground::ReadContinuousStep(const APawn& Pawn,FPWGv3ContinuousStepRead& Out)const{
    Out={};
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!PWGv3ContinuousStep::Requested()||Pawn.GetWorld()!=GetWorld())return false;
    if(PWGv3ContinuousStep::NetworkRequested()&&GetNetMode()==NM_Client){
        if(!Pawn.IsLocallyControlled()){
            const auto V=J3Client?J3Client->RemoteStepVisual(Pawn):std::nullopt;
            if(!V)return false;
            if(V->floorOnly){
                Out.Epoch=V->pawn.epoch;Out.Geometry=V->geometry;Out.Frame=V->frame;
                Out.bFloorOnly=true;Out.FloorDirection=V->floorDirection;Out.bClearanceOnly=V->clearanceOnly;
                return true; // no native anchors or step phase in this sample
            }
            const auto& Plan=V->plan;const auto& State=V->state;
            const auto Source=Plan.onTarget?Plan.otherPoint:Plan.stancePoint;
            const auto Target=Plan.onTarget?Plan.stancePoint:Plan.otherPoint;
            Out.Epoch=V->pawn.epoch;Out.Geometry=State.geometry;Out.SourceKey=State.lower.id;Out.TargetKey=State.upper.id;
            Out.Frame=V->frame;Out.SourceXZ=FVector2D(Source.x,Source.z);Out.TargetXZ=FVector2D(Target.x,Target.z);
            Out.Progress=Plan.progress;Out.Kind=Plan.kind;Out.bTargetStance=Plan.onTarget;return true;
        }
        if(!J3Client||J3Client->TraversalProtocol!=11||!J3Client->Interactive()||
           J3Client->LocalPawn.Get()!=&Pawn||!Pawn.IsLocallyControlled())return false;
        const auto R=J3Client->CurrentRoster();
        const auto* M=Pawn.FindComponentByClass<UMoverComponent>();
        if(!R||!M)return false;
        const auto* Sync=M->GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* NP=M->GetSyncState().SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto* S=J3Client->Replica->Gameplay(*R);
        if(!S||!NP||!Sync||NP->ProtocolVersion!=11||!NP->Valid())return false;
        if(NP->LocalResyncTicks){
            const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
            const auto Center=Pawn.GetActorLocation();
            if(!PS||PS->GetPawn()!=&Pawn||PS->GetPlayerId()<=0||PS->PawnEpoch<=0||
               NP->bAuthorityBundle||NP->PendingJump!=0||NP->PendingAstTransition!=FPWGv3D32SyncState::AstNone||
               NP->LocalResyncTicks<1||NP->LocalResyncTicks>30||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050FloorPose"))||
               Center.ContainsNaN()||FMath::Abs(Center.Y)>.1||!Center.Equals(Sync->GetLocation_WorldSpace(),.2))return false;
            const auto V=J3Client->Replica->HeldFloorVisual(std::span<const uint8_t>(NP->J3Topology.GetData(),size_t(NP->J3Topology.Num())),
                {NP->Epoch,NP->Frame,NP->Revision,NP->GeometryRevision,NP->NativeOrigin,NP->OwnId,false},
                uint64(PS->GetPlayerId()),uint64(PS->PawnEpoch),Plane32(Center),uint64(NP->LocalResyncTicks),*R);
            if(!V)return false;
            Out.Epoch=V->pawn.epoch;Out.Geometry=V->geometry;Out.Frame=V->frame;
            Out.bFloorOnly=true;Out.FloorDirection=V->direction;return true;
        }
        if(uint64(NP->Frame)!=S->frame||uint64(NP->Epoch)!=S->epoch||uint64(NP->GeometryRevision)!=S->geometryRevision)return false;
        const d32::Key K{S->epoch,uint64(NP->OwnId)};
        const auto B=std::find_if(S->bodies.begin(),S->bodies.end(),[&](const auto& X){return X.key==K;});
        if(B==S->bodies.end()||!Sync->GetLocation_WorldSpace().Equals(FVector(B->pose.p.x,0,B->pose.p.z),.2)||
           !Pawn.GetActorLocation().Equals(Sync->GetLocation_WorldSpace(),.2))return false;
        const auto Plan=J3Client->Replica->CurrentFootPlan(*S,K,*R);
        const auto Steps=J3Client->Replica->CurrentSteps(*S,*R);
        if(!Steps)return false;
        if(!Plan){
            if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050FloorPose")))return false;
            const auto Member=std::find_if(S->members.begin(),S->members.end(),[&](const auto& X){return X.capsule==K;});
            float Height=0;d32::Key Surface{};
            if(Member==S->members.end()||Member->rig||Member->action||Member->last.traversal||Member->last.jump||
               B->shape!=d32::topology::Shape::Capsule||B->noContacts||FMath::Abs(B->pose.v.z)>100.f||
               (FMath::Abs(B->pose.v.x)<=5.f&&FMath::Abs(Member->last.targetX)<=5.f)||
               !J3Client->Replica->CurrentStaticFloor(*S,K,B->pose.p.x,Height,Surface,*R)||Surface.epoch!=S->epoch||
               FMath::Abs(B->pose.p.z-B->half.z-Height)>6.f)return false;
            Out.Epoch=S->epoch;Out.Geometry=S->geometryRevision;Out.Frame=S->frame;Out.bFloorOnly=true;
            Out.FloorDirection=FMath::Sign(FMath::Abs(B->pose.v.x)>5.f?B->pose.v.x:Member->last.targetX);
            return true;
        }
        const auto I=std::find_if(Steps->plans.begin(),Steps->plans.end(),[&](const auto& X){return X.first==K;});
        if(I==Steps->plans.end()||!I->second.phase)return false;
        const auto& State=I->second;
        const auto Source=Plan->onTarget?Plan->otherPoint:Plan->stancePoint;
        const auto Target=Plan->onTarget?Plan->stancePoint:Plan->otherPoint;
        Out.Epoch=S->epoch;Out.Geometry=State.geometry;Out.SourceKey=State.lower.id;Out.TargetKey=State.upper.id;
        Out.Frame=S->frame;Out.SourceXZ=FVector2D(Source.x,Source.z);Out.TargetXZ=FVector2D(Target.x,Target.z);
        Out.Progress=Plan->progress;Out.Kind=Plan->kind;Out.bTargetStance=Plan->onTarget;
        return true;
    }
    if((GetNetMode()!=NM_Standalone&&!(PWGv3ContinuousStep::NetworkRequested()&&GetNetMode()==NM_ListenServer))||
       !Pawn.HasAuthority()||!bActive||!Physics||!Physics->Solver||
       !Physics->Session||!Physics->Clock||!Physics->Clock->healthy()||Physics->DesignedOwner58&&Physics->DesignedOwner58->active())return false;
    const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
    const auto* M=Pawn.FindComponentByClass<UMoverComponent>();
    const auto* V=Physics->Pawns.FindByPredicate([&](const auto& X){return X.Pawn.Get()==&Pawn&&PS&&X.PawnEpoch==PS->PawnEpoch;});
    if(!V||!PS||PS->GetPawn()!=&Pawn||!M||!Physics->Solver->healthy()||
       V->CommittedFrame!=int32(Physics->Session->tick())||V->LastNativeFrame<0||
       int64(V->LastNativeFrame)+1!=Physics->Clock->nextNative())return false;
    const auto* Sync=M->GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    const auto Actual=Physics->Solver->pose(V->Key);
    if(!Sync||!Sync->GetLocation_WorldSpace().Equals(V->CommittedPosition,.2)||
       !Pawn.GetActorLocation().Equals(V->CommittedPosition,.2)||
       !V->CommittedPosition.Equals(FVector(Actual.p.x,0,Actual.p.z),.2))return false;
    const auto Plan=Physics->Solver->continuousFootPlan(V->Key);
    if(!Plan){
        if(!PWGv3ContinuousStep::NetworkRequested()||!J1Interactive()||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050FloorPose"))||
           V->LastApplied.jump||V->LastApplied.traversal||Physics->Solver->traversalAction(V->Key)||
           FMath::Abs(Actual.v.z)>100.f||(FMath::Abs(Actual.v.x)<=5.f&&FMath::Abs(V->LastApplied.targetX)<=5.f))return false;
        float Height=0;d32::Key Surface{};
        if(!Physics->Solver->continuousStaticFloor(V->Key,Actual.p.x,Height,Surface)||Surface.epoch!=V->Key.epoch||
           FMath::Abs(Actual.p.z-V->HZ-Height)>6.f)return false;
        Out.Epoch=V->Key.epoch;Out.Geometry=Physics->Solver->rev();Out.Frame=Physics->Session->tick();
        Out.bFloorOnly=true;Out.FloorDirection=FMath::Sign(FMath::Abs(Actual.v.x)>5.f?Actual.v.x:V->LastApplied.targetX);
        return true;
    }
    const auto State=Physics->Solver->continuousStep(V->Key);
    const auto Source=Plan->onTarget?Plan->otherPoint:Plan->stancePoint;
    const auto Target=Plan->onTarget?Plan->stancePoint:Plan->otherPoint;
    Out.Epoch=State.lower.epoch;Out.Geometry=State.geometry;Out.SourceKey=State.lower.id;Out.TargetKey=State.upper.id;
    Out.Frame=Physics->Session->tick();Out.SourceXZ=FVector2D(Source.x,Source.z);Out.TargetXZ=FVector2D(Target.x,Target.z);
    Out.Progress=Plan->progress;Out.Kind=Plan->kind;Out.bTargetStance=Plan->onTarget;
    return true;
#else
    return false;
#endif
}
bool PWGv3ContinuousStep::ReadStaticFloor(const APawn& Pawn,uint64 Frame,double XCm,double& ZCm,uint64& SurfaceKey){
    ZCm=0;SurfaceKey=0;
    if(!IsInGameThread()||!Requested())return false;
    const auto* World=APWGv3DynamicPlayground::Find(Pawn.GetWorld());
    return World&&World->ReadContinuousStaticFloor(Pawn,Frame,XCm,ZCm,SurfaceKey);
}
bool APWGv3DynamicPlayground::ReadContinuousStaticFloor(const APawn& Pawn,uint64 Frame,double XCm,double& ZCm,uint64& SurfaceKey)const{
    ZCm=0;SurfaceKey=0;
#if PWGV3_WITH_BOX2D32
    FPWGv3ContinuousStepRead Step;
    if(!FMath::IsFinite(XCm)||!ReadContinuousStep(Pawn,Step)||Step.Frame!=Frame)return false;
    if(PWGv3ContinuousStep::NetworkRequested()&&GetNetMode()==NM_Client){
        const auto R=J3Client?J3Client->CurrentRoster():std::nullopt;
        if(!R)return false;
        if(!Pawn.IsLocallyControlled()){
            const auto V=J3Client->RemoteStepVisual(Pawn);
            if(!V||V->frame!=Frame||V->pawn.epoch!=Step.Epoch)return false;
            float Height=0;d32::Key Surface{};
            if(!J3Client->Replica->RemoteStepFloor(*V,float(XCm),Height,Surface,*R))return false;
            ZCm=Height;SurfaceKey=Surface.id;return true;
        }
        const auto* S=J3Client->Replica->Gameplay(*R);
        const auto* M=Pawn.FindComponentByClass<UMoverComponent>();
        const auto* NP=M?M->GetSyncState().SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
        if(!S||!NP)return false;
        if(NP->LocalResyncTicks){
            const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
            if(!PS||!Step.bFloorOnly||NP->Frame<=0||uint64(NP->Frame)!=Frame)return false;
            const auto V=J3Client->Replica->HeldFloorVisual(std::span<const uint8_t>(NP->J3Topology.GetData(),size_t(NP->J3Topology.Num())),
                {NP->Epoch,NP->Frame,NP->Revision,NP->GeometryRevision,NP->NativeOrigin,NP->OwnId,false},
                uint64(PS->GetPlayerId()),uint64(PS->PawnEpoch),Plane32(Pawn.GetActorLocation()),uint64(NP->LocalResyncTicks),*R);
            float Height=0;d32::Key Surface{};
            if(!V||V->frame!=Frame||V->pawn.epoch!=Step.Epoch||
               !J3Client->Replica->HeldStepFloor(*V,uint64(NP->LocalResyncTicks),float(XCm),Height,Surface,*R))return false;
            ZCm=Height;SurfaceKey=Surface.id;return true;
        }
        if(S->frame!=Frame||S->epoch!=Step.Epoch)return false;
        float Height=0;d32::Key Surface{};
        if(!J3Client->Replica->CurrentStaticFloor(*S,{S->epoch,uint64(NP->OwnId)},float(XCm),Height,Surface,*R)||Surface.epoch!=Step.Epoch)return false;
        ZCm=Height;SurfaceKey=Surface.id;return true;
    }
    const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
    const auto* V=Physics->Pawns.FindByPredicate([&](const auto& X){return X.Pawn.Get()==&Pawn&&PS&&X.PawnEpoch==PS->PawnEpoch;});
    if(!V)return false;
    float Height=0;d32::Key Surface{};
    if(!Physics->Solver->continuousStaticFloor(V->Key,float(XCm),Height,Surface)||Surface.epoch!=Step.Epoch)return false;
    ZCm=Height;SurfaceKey=Surface.id;return true;
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::NativeAstVisual(const APawn& Pawn,FPWGv3AstVisual& Out,bool bPresentationOnly)const{
    Out={};
#if PWGV3_WITH_BOX2D32
    const bool LocalBasin=!TraversalNPRequested()&&HasAuthority()&&GetNetMode()==NM_Standalone&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstLive"));
    if(!IsInGameThread()||(!TraversalNPRequested()&&!LocalBasin)||Pawn.GetWorld()!=GetWorld()||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstVisual")))return false;
    const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
    if(!PS||PS->GetPawn()!=&Pawn||PS->PawnEpoch<=0)return false;
    const FCatchMontageConsumer* Consumer=nullptr;
    const bool bInteractive=J1Interactive();
    bool bRetainedPresentation=false;
    if(HasAuthority()){
        if(!Physics)return false;
        const auto* V=Physics->Pawns.FindByPredicate([&](const auto& X){return X.Pawn.Get()==&Pawn&&X.PawnEpoch==PS->PawnEpoch;});
        if(!V||(LocalBasin?!Physics->GuidedBasinAstOwnerMatches32(*V):!Physics->J3NativeMatches(*V)))return false;
        Consumer=V->CatchVisual.Get();
        bRetainedPresentation=bPresentationOnly&&!bInteractive&&bActive&&!J3ResetBlocked()&&
            Physics->RetainedNativeGripVisual(*V);
    }else if(J3Client&&J3Client->TraversalProtocol==TraversalNPProtocolRequested()&&J3Client->CurrentRoster()){
        for(const auto& E:J3Client->TraversalCatalogue)
            if(E.Player==uint64(PS->GetPlayerId())&&E.Generation==uint64(PS->PawnEpoch)){
                Consumer=E.CatchVisual.Get();break;
            }
    }
    if(!Consumer||Consumer->VisualPawn.Get()!=&Pawn)return false;
    if(bInteractive||bRetainedPresentation)Out=Consumer->NativeVisual;
    return true; // owned even after clear: no stale legacy IK/State
#endif
    return false;
}
bool APWGv3DynamicPlayground::RequestJ1Removal(AController* Controller){
#if PWGV3_WITH_BOX2D32
    return J1Requested()&&HasAuthority()&&GetNetMode()==NM_Standalone&&IsInGameThread()&&bActive&&Physics&&Physics->RequestJointRemoval(Controller);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::AcceptJ3AttachedAdmission(APWGv3SandboxController& Controller,const FPWGv3J3AttachedOffer& Offer){
    const bool bReset=J3ResetBlocked();
    if(bReset&&!CanReceiveJ3ResetOffer(Controller,Offer))return false;
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!J3AttachedRequested()||HasAuthority()||GetNetMode()!=NM_Client||
       Controller.GetWorld()!=GetWorld()||!Controller.J3LocalWriterReady()||!Offer.Valid())return false;
    if(J3Client)return J3Client->Owner.Get()==&Controller&&J3Client->AttachedOffer&&*J3Client->AttachedOffer==Offer&&J3Client->CurrentRoster().has_value();
    if(!FPWGv3J3Client::Describe(Controller,Offer.Admission))return false;
    try{J3Client=MakeShared<FPWGv3J3Client>(*this,Controller,Offer.Admission,nullptr,d32::wire::Profile::Legacy,d32::wire::Profile::Legacy,Offer);
        if(bReset){J3Client->ResetId=J3ResetId;J3ResetPhase=EJ3ResetPhase::ClientBootstrap;}
        UE_LOG(LogGP020C,Display,TEXT("J3H_CLIENT_AGREEMENT epoch=%d player=%d protocol=5"),Offer.Admission.Epoch,Offer.Admission.Recipient);return true;}
    catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("J3H_ADMISSION_REFUSED %s"),UTF8_TO_TCHAR(E.what()));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J3H"));return false;}
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3AttachedReady(APWGv3SandboxController& Controller,const FPWGv3J3AttachedOffer& Offer){
    if(J3ResetBlocked())return false;
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3AttachedRequested()&&HasAuthority()&&bActive&&Physics&&Physics->J3Peer&&Physics->J3Peer->ReadyAttached(Controller,Offer);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::R3PairRequested(){
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && PWGV3_WITH_BOX2D32
    return FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R3PairDormant"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))&&
        J3Requested()&&!J3AttachedRequested()&&GP050ProductRequested()&&TraversalNPProtocolRequested()==9;
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::R3PairLiveRequested(){
    return R3PairRequested()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R3PairLive"));
}
bool APWGv3DynamicPlayground::AcceptJ3R3Offer(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer){
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!R3PairRequested()||J3ResetBlocked()||HasAuthority()||GetNetMode()!=NM_Client||
       Controller.GetWorld()!=GetWorld()||!Controller.IsLocalController()||!Controller.J3LocalWriterReady()||
       J3Client||!Offer.Valid())return false;
    auto* W=GetWorld();auto* Net=W?W->GetNetDriver():nullptr;auto* Conn=Net?Net->ServerConnection.Get():nullptr;
    const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
    if(!GS||!Conn||Conn->GetDriver()!=Net||Conn->IsClosingOrClosed()||
       !PWGv3J3UE::R3Pin(Offer,*GS)||!FPWGv3J3Client::Describe(Controller,Offer.Admission,Offer.FixtureEpoch))return false;
    try{
        const auto Limit=std::chrono::steady_clock::now()+std::chrono::seconds(30);
        auto Candidate=MakeShared<FPWGv3J3Client>(*this,Controller,Offer.Admission,nullptr,d32::wire::Profile::Legacy,
            d32::wire::Profile::Legacy,std::nullopt,std::nullopt,Conn,Limit,9,nullptr,&Offer);
        if(!Candidate->CurrentRoster())return false;
        J3Client=MoveTemp(Candidate);return true;
    }catch(const std::exception& E){UE_LOG(LogGP020C,Warning,TEXT("GP050_R3_CLIENT_ADMISSION_WAIT %s"),UTF8_TO_TCHAR(E.what()));return false;}
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3R3Ready(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer){
#if PWGV3_WITH_BOX2D32
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&R3PairRequested()&&!J3ResetBlocked()&&HasAuthority()&&!bActive&&Physics&&GS&&
        Controller.GetWorld()==GetWorld()&&Physics->R3OfferReady(Controller,*GS,Offer);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3R3Presented(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer){
#if PWGV3_WITH_BOX2D32
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&R3PairRequested()&&!J3ResetBlocked()&&HasAuthority()&&!bActive&&Physics&&GS&&
        Controller.GetWorld()==GetWorld()&&Physics->R3Presented(Controller,*GS,Offer);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3R3PermitNeutral(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&R3PairLiveRequested()&&!HasAuthority()&&J3Client&&!J3ResetBlocked()&&J3Client->R3PermitNeutral(Controller,Offer);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3R3Aligned(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer,const FPWGv3J3PreparedPairTag& Authority,const FPWGv3J3PreparedPairTag& Output){
#if PWGV3_WITH_BOX2D32
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&R3PairLiveRequested()&&HasAuthority()&&bActive&&Physics&&GS&&!J3ResetBlocked()&&
        Physics->R3Aligned(*GS,Controller,Offer,Authority,Output);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3R3Activated(APWGv3SandboxController& Controller,const FPWGv3J3R3Offer& Offer,const FPWGv3J3PreparedPairTag& Authority,const FPWGv3J3PreparedPairTag& Output){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&R3PairLiveRequested()&&!HasAuthority()&&J3Client&&!J3ResetBlocked()&&J3Client->R3Activated(Controller,Offer,Authority,Output);
#else
    return false;
#endif
}
// Keep active Login CLOSED by default. Only the isolated host pilot may
// enter existing native Developer grant and exact J2 owner checks.
// Remote URL options cannot enable the local command-line pilot.
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
static bool J2NativeAdmissionReady(){
    FString Role;
    return FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050J2Host"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAdmission"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))&&
        FParse::Value(FCommandLine::Get(),TEXT("PWGv3Role="),Role)&&Role==TEXT("host");
}
#endif
bool APWGv3DynamicPlayground::J2LivePreflight(const PWGv3J3UE::FDeveloperInitialLoginUE& Login,const FString& Options)const{
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return J2NativeAdmissionReady()&&IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&!J3ResetBlocked()&&
        Physics->DeveloperLogin.Get()==&Login&&Login.PreflightLive(Options,Physics->J2ReservationAvailable(*GS));
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2LiveReserve(PWGv3J3UE::FDeveloperInitialLoginUE& Login,UNetConnection& Conn,const FString& Options){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(!J2LivePreflight(Login,Options))return false;
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    if(!GS||Conn.GetDriver()!=GetWorld()->GetNetDriver()||Conn.IsClosingOrClosed()||!Conn.Children.IsEmpty())return false;
    return Login.TryReserveLive(Conn,Options,Physics->J2ReservationAvailable(*GS),
        [&](const auto& Registry,const auto& Id,const auto& Channel){return Physics->ReserveJ2Product(*GS,Registry,Id,Channel);},
        [&](const auto& Pin){return Physics->CancelJ2BeforeBody(Pin);});
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2LiveSpawnTransform(PWGv3J3UE::FDeveloperInitialLoginUE& Login,APWGv3SandboxController& PC,const APawn& PawnClassDefault,const FTransform& Proposed,FTransform& Out){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    using namespace d32::terrain::j3;
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    const auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogGP020C,Display,TEXT("GP050_J2_SPAWN_DENY reason=%s"),Reason);return false;
    };
    if(!J2NativeAdmissionReady()||!IsInGameThread()||!HasAuthority()||!bActive||!Physics||!GS||J3ResetBlocked()||
       Physics->DeveloperLogin.Get()!=&Login||!Login.ActivePin())return Fail(TEXT("scope"));
    if(!Login.SpawnAllowed(PC)||PC.GetPawn())return Fail(TEXT("reservation_or_existing_pawn"));
    const TCHAR* Reason=TEXT("hostonly");
    if(!Physics->J2ExactHostOnly(*GS,&Reason))return Fail(Reason);
    if(!Physics->Joint||!Physics->Solver||!Physics->F5||!Physics->J1Scale)return Fail(TEXT("owner"));
    const auto B=Physics->Joint->bundle();
    const auto* DefaultCapsule=PawnClassDefault.FindComponentByClass<UCapsuleComponent>();
    const auto* Host=Physics->Pawns[0].Pawn.Get();
    const auto* HostCapsule=Host?Host->FindComponentByClass<UCapsuleComponent>():nullptr;
    if(!B||!Physics->F5->ReceiptForPublished(B->bound))return Fail(TEXT("durable_bundle"));
    if(!HostCapsule||Host->GetClass()!=PawnClassDefault.GetClass())return Fail(TEXT("actual_host_capsule_or_class"));
    if(!Physics->J2Pending||Physics->J2Pending->Pin!=*Login.ActivePin()||Physics->J2Pending->SpawnShape)
        return Fail(TEXT("spawn_reservation"));
    // Blueprint SCS components are not necessarily instantiated on the CDO.
    // The existing same-class host is an independently observed physical
    // witness. Only use its established, unchanged canonical shape. The
    // constructed candidate must match before attachment; no guessed radius.
    const auto* Capsule=DefaultCapsule?DefaultCapsule:HostCapsule;
    const auto Start=Proposed.GetLocation();const auto HostPos=HostCapsule->GetComponentLocation();
    const double Radius=Capsule->GetScaledCapsuleRadius(),Half=Capsule->GetScaledCapsuleHalfHeight();
    if(!FMath::IsNearlyEqual(Radius,double(Physics->Pawns[0].HX),.001)||
       !FMath::IsNearlyEqual(Half,double(Physics->Pawns[0].HZ),.001)||
       !FMath::IsNearlyEqual(double(HostCapsule->GetScaledCapsuleRadius()),Radius,.001)||
       !FMath::IsNearlyEqual(double(HostCapsule->GetScaledCapsuleHalfHeight()),Half,.001))
        return Fail(TEXT("host_shape_changed"));
    UE_LOG(LogGP020C,Display,TEXT("GP050_J2_SPAWN_REFERENCE cdo=%d host_class_match=1 radius=%.3f half=%.3f"),
        DefaultCapsule!=nullptr,Radius,Half);
    const double Top=double(Physics->J1FloorBottom+Physics->J1FloorThickness)*10./Physics->J1Scale;
    // Server-selected authored PlayerStart X, scaled canonical floor top.
    // No client coordinates or stale departed-pawn transform. Deny a
    // blocked start; AttachLive/owner re-observe actual native shape.
    if(Start.ContainsNaN()||HostPos.ContainsNaN()||!Proposed.GetScale3D().Equals(FVector::OneVector,.001)||
       FMath::Abs(Start.Y)>.01||!FMath::IsFinite(Radius)||!FMath::IsFinite(Half)||Radius<1||Half-Radius<1||
       FMath::Abs(Start.X)<=double(Physics->J1RemovalHalf)*10./Physics->J1Scale+Radius+1||
       FMath::Abs(Start.X)+Radius>=1280||
       FMath::Abs(Start.X-HostPos.X)<Radius+HostCapsule->GetScaledCapsuleRadius()+1){
        UE_LOG(LogGP020C,Display,TEXT("GP050_J2_SPAWN_SHAPE x=%.3f y=%.3f z=%.3f host_x=%.3f radius=%.3f half=%.3f top=%.3f"),
            Start.X,Start.Y,Start.Z,HostPos.X,Radius,Half,Top);
        return Fail(TEXT("start_shape"));
    }
    const FVector Target(Start.X,0,Top+Half+2);
    const d32::PawnAdmission Shape{{Physics->Epoch,Physics->Solver->highWater()+1},
        Plane32(Target),{0,0},float(Radius),float(Half),80};
    if(!JoinAdmission::clearProductSpawn(B->bound,Shape))return Fail(TEXT("canonical_clearance"));
    Physics->J2Pending->SpawnShape=Shape;
    Out=Proposed;Out.SetLocation(Target);
    UE_LOG(LogGP020C,Display,TEXT("GP050_J2_SPAWN_APPROVED serial=%llu x=%.3f z=%.3f radius=%.3f half=%.3f"),
        (unsigned long long)Login.ActivePin()->serial,Target.X,Target.Z,Radius,Half);
    return true;
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2LiveBind(PWGv3J3UE::FDeveloperInitialLoginUE& Login,APWGv3SandboxController& PC){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    if(!J2NativeAdmissionReady()||!IsInGameThread()||!HasAuthority()||!bActive||!Physics||!GS||J3ResetBlocked()||
       Physics->DeveloperLogin.Get()!=&Login||PC.GetWorld()!=GetWorld()||!Login.ActivePin())return false;
    const bool Attached=Login.AttachLive(PC,[&](const auto& Pin,const auto& Registry,const auto& Actual,const auto& Proof){
        const TCHAR* Reason=TEXT("hostonly");
        if(!Physics->J2ExactHostOnly(*GS,&Reason)){
            UE_LOG(LogGP020C,Display,TEXT("GP050_J2_BIND_DENY reason=%s"),Reason);return false;
        }
        // The spawn reference never authenticates the real actor. Validate
        // the constructed capsule after native quarantine and before binding
        // the same possession to Membership.
        const auto Fail=[](const TCHAR* Why){UE_LOG(LogGP020C,Display,TEXT("GP050_J2_BIND_DENY reason=%s"),Why);return false;};
        const auto* D=Physics->J2Pending?&*Physics->J2Pending:nullptr;
        auto* Pawn=PC.GetPawn().Get();
        const auto* Host=Physics->Pawns[0].Pawn.Get();
        const auto* Capsule=Pawn?Pawn->FindComponentByClass<UCapsuleComponent>():nullptr;
        const auto* HostCapsule=Host?Host->FindComponentByClass<UCapsuleComponent>():nullptr;
        const auto B=Physics->Joint?Physics->Joint->bundle():nullptr;
        if(!D||D->Pin!=Pin||!D->SpawnShape||!Pawn||!Host||Pawn->GetClass()!=Host->GetClass()||
           !Capsule||!HostCapsule||!B||!Physics->F5||!Physics->F5->ReceiptForPublished(B->bound)||
           !Physics->Solver||!Physics->J1Scale)return Fail(TEXT("constructed_capsule_scope"));
        const auto& S=*D->SpawnShape;
        const auto Pos=Capsule->GetComponentLocation();
        const double Radius=Capsule->GetScaledCapsuleRadius(),Half=Capsule->GetScaledCapsuleHalfHeight();
        const double Top=double(Physics->J1FloorBottom+Physics->J1FloorThickness)*10./Physics->J1Scale;
        if(Pos.ContainsNaN()||FMath::Abs(Pos.Y)>.1||!Capsule->GetUpVector().Equals(FVector::UpVector,.001)||
           Capsule->IsSimulatingPhysics()||!FMath::IsNearlyEqual(Radius,double(S.radius),.001)||
           !FMath::IsNearlyEqual(Half,double(S.halfHeight),.001)||FMath::Abs(Pos.X-S.position.x)>.1||
           Pos.Z-Half<Top||Pos.Z-Half>Top+100||
           FMath::Abs(Pos.X-HostCapsule->GetComponentLocation().X)<Radius+HostCapsule->GetScaledCapsuleRadius()+1||
           S.key!=d32::Key{Physics->Epoch,Physics->Solver->highWater()+1})return Fail(TEXT("constructed_capsule_shape"));
        const d32::PawnAdmission Observed{S.key,Plane32(Pos),{0,0},float(Radius),float(Half),80};
        if(!d32::terrain::j3::JoinAdmission::clearProductSpawn(B->bound,Observed))return Fail(TEXT("constructed_capsule_clearance"));
        if(!Physics->BindJ2Product(Pin,Registry,Actual,Proof))return Fail(TEXT("owner_possession"));
        UE_LOG(LogGP020C,Display,TEXT("GP050_J2_CONSTRUCTED_SHAPE serial=%llu x=%.3f z=%.3f radius=%.3f half=%.3f"),
            (unsigned long long)Pin.serial,Pos.X,Pos.Z,Radius,Half);
        return true;
    });
    if(Attached)UE_LOG(LogGP020C,Display,TEXT("GP050_J2_BOUND serial=%llu"),(unsigned long long)Login.ActivePin()->serial);
    return Attached;
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2LiveCancel(PWGv3J3UE::FDeveloperInitialLoginUE& Login,const PWGv3J3UE::FWeakNativeObject& Channel){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    // Cleanup must remain reachable even after the admission gate closes.
    if(!IsInGameThread()||!HasAuthority()||!Physics||Physics->DeveloperLogin.Get()!=&Login)return false;
    const auto Pin=Login.ActivePin();
    return Pin&&Login.CancelLive(*Pin,Channel,[&](const auto& Exact){return Physics->CancelJ2Owner(Exact);});
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2LiveCancelController(PWGv3J3UE::FDeveloperInitialLoginUE& Login,APWGv3SandboxController& PC){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(!Login.ActivePin()||!Login.OwnsController(PC)||PC.GetWorld()!=GetWorld())return false;
    const auto* H=Login.ActiveHandoff();if(!H)return false;
    const auto Channel=H->ticket().channel;
    return J2LiveCancel(Login,Channel);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2HostOfferAck(APWGv3SandboxController& Controller,const FPWGv3J3J2Offer& Offer){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&!J3ResetBlocked()&&
        Controller.GetWorld()==GetWorld()&&Physics->J2HostOfferAck(*GS,Controller,Offer);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2ClientOffer(APWGv3SandboxController& Controller,const FPWGv3J3J2Offer& Offer){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(!IsInGameThread()||HasAuthority()||GetNetMode()!=NM_Client||J3ResetBlocked()||
       Controller.GetWorld()!=GetWorld()||!Controller.IsLocalController()||!Controller.J3LocalWriterReady()||
       !J3Requested()||!GP050ProductRequested()||TraversalNPProtocolRequested()!=9||
       J3AttachedRequested()||R3PairRequested()||!Offer.Valid()||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050J2Client")))return false;
    auto* Net=GetWorld()->GetNetDriver();auto* Server=Net?Net->ServerConnection.Get():nullptr;
    if(!Server||Server->GetDriver()!=Net||Server->IsClosingOrClosed())return false;
    if(J3Client)return J3Client->J2MatchesOffer(Controller,Offer);
    if(!FPWGv3J3Client::Describe(Controller,Offer.Admission))return false;
    try{
        J3Client=MakeShared<FPWGv3J3Client>(*this,Controller,Offer.Admission,nullptr,d32::wire::Profile::Legacy,
            d32::wire::Profile::Legacy,std::nullopt,std::nullopt,Server,std::chrono::steady_clock::time_point{},9,&Offer.Profile,nullptr,&Offer);
        return true;
    }catch(const std::exception& E){UE_LOG(LogGP020C,Warning,TEXT("GP050_J2_AP_OFFER_DENIED %s"),UTF8_TO_TCHAR(E.what()));return false;}
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2ClientBarrier(APWGv3SandboxController& Controller,const FPWGv3J3J2Control& Msg){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    return IsInGameThread()&&!HasAuthority()&&GetNetMode()==NM_Client&&!J3ResetBlocked()&&J3Client&&
        Controller.GetWorld()==GetWorld()&&J3Client->J2ReceiveBarrier(Controller,Msg);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2HostAligned(APWGv3SandboxController& Controller,const FPWGv3J3J2Alignment& Alignment){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&!J3ResetBlocked()&&
        Controller.GetWorld()==GetWorld()&&Physics->J2HostAligned(*GS,Controller,Alignment);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2ClientReleased(APWGv3SandboxController& Controller,const FPWGv3J3J2Alignment& Alignment){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    return IsInGameThread()&&!HasAuthority()&&GetNetMode()==NM_Client&&!J3ResetBlocked()&&J3Client&&
        Controller.GetWorld()==GetWorld()&&J3Client->J2Released(Controller,Alignment);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2HostControl(APWGv3SandboxController& Controller,const FPWGv3J3J2Control& Msg){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&!J3ResetBlocked()&&
        Controller.GetWorld()==GetWorld()&&Physics->J2HostControl(*GS,Controller,Msg);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J2ClientFragment(APWGv3SandboxController& Controller,const FPWGv3J3J2Fragment& Fragment){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    return IsInGameThread()&&!HasAuthority()&&GetNetMode()==NM_Client&&!J3ResetBlocked()&&J3Client&&
        Controller.GetWorld()==GetWorld()&&J3Client->J2Part(Controller,Fragment);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::AcceptJ3Admission(APWGv3SandboxController& Controller,const FPWGv3J3Admission& Admission,uint8 TraversalProtocol,const FPWGv3J3ProductOffer* Product){
    if(J3ResetBlocked()||FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050J2Client")))return false;
    if(R3PairRequested()||J3AttachedRequested()||TraversalProtocol!=TraversalNPProtocolRequested()||GP050ProductRequested()!=bool(Product))return false;
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!J3Requested()||HasAuthority()||GetNetMode()!=NM_Client||
       Controller.GetWorld()!=GetWorld()||!Controller.J3LocalWriterReady())return false;
    if(J3Client)return J3Client->Owner.Get()==&Controller&&J3Client->Admission==Admission&&J3Client->TraversalProtocol==TraversalProtocol&&J3Client->MatchesProduct(Product)&&J3Client->CurrentRoster().has_value();
    if(!FPWGv3J3Client::Describe(Controller,Admission))return false;
    try{J3Client=MakeShared<FPWGv3J3Client>(*this,Controller,Admission,nullptr,d32::wire::Profile::Legacy,d32::wire::Profile::Legacy,std::nullopt,std::nullopt,nullptr,std::chrono::steady_clock::time_point{},TraversalProtocol,Product);return true;}
    catch(const std::exception& E){UE_LOG(LogGP020C,Warning,TEXT("J3_CLIENT_ADMISSION_WAIT %s"),UTF8_TO_TCHAR(E.what()));return false;}
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::ReceiveJ3Part(APWGv3SandboxController& Controller,const FPWGv3J3Part& Part){
    if(J3ResetBlocked()&&!IsJ3ResetClientTransfer(Controller,Part.Epoch))return false;
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3Requested()&&!HasAuthority()&&J3Client&&J3Client->Part(Controller,Part);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3Ready(APWGv3SandboxController& Controller,int32 Epoch,uint8 TraversalProtocol,const FPWGv3J3ProductOffer* Product){
    if(J3ResetBlocked())return false;
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3Requested()&&HasAuthority()&&bActive&&Physics&&Physics->J3Peer&&Physics->J3Peer->Ready(Controller,Epoch,TraversalProtocol,Product);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::ReceiveJ3TraversalDependency(APWGv3SandboxController& Controller,const FPWGv3J3TraversalDependencyOffer& Offer){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&TraversalNPRequested()&&!J3ResetBlocked()&&!HasAuthority()&&J3Client&&J3Client->TraversalDependency(Controller,Offer);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::AckJ3TraversalDependency(APWGv3SandboxController& Controller,const FPWGv3J3TraversalDependencyAck& Ack){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&TraversalNPRequested()&&!J3ResetBlocked()&&HasAuthority()&&bActive&&Physics&&Physics->J3Peer&&Physics->J3Peer->AckTraversal(Controller,Ack);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3PartAck(APWGv3SandboxController& Controller,int64 Serial,uint16 Index){
    if(J3ResetBlocked())return false;
#if PWGV3_WITH_BOX2D32
    if(R3PairRequested()&&!bActive){
        const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
        return IsInGameThread()&&HasAuthority()&&!bActive&&Physics&&GS&&Controller.GetWorld()==GetWorld()&&
            Physics->R3PartAck(Controller,*GS,Serial,Index);
    }
    return IsInGameThread()&&J3Requested()&&HasAuthority()&&bActive&&Physics&&Physics->J3Peer&&Physics->J3Peer->AckPart(Controller,Serial,Index);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::AcceptJ3VerifiedConnection(APWGv3SandboxGameMode& Mode,
        const d32::terrain::j3::VerifiedConnection<PWGv3J3UE::FWeakNativeObject>& Proof){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    auto* W=GetWorld();const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&W->GetAuthGameMode()==&Mode&&
        Mode.IsGateOpen()&&GS->ReadyEpoch==ReadyEpoch&&Physics->ReceiveAttachedVerifiedConnection(*GS,Proof);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::DescribeJ3PreparedClient(APWGv3SandboxController& Controller,int64 Serial,
        PWGv3J3UE::FPreparedClientContract& Out)const{
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&Serial>0&&
        Controller.GetWorld()==GetWorld()&&Physics->DescribePreparedClient(*GS,Controller,uint64_t(Serial),Out);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::ReceiveJ3PreparedContract(APWGv3SandboxController& Controller,
        const FPWGv3J3PreparedContractOffer& Offer){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    auto* W=GetWorld();auto* Net=W?W->GetNetDriver():nullptr;
    auto* Server=Net?Net->ServerConnection.Get():nullptr;
    const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
    if(!IsInGameThread()||HasAuthority()||GetNetMode()!=NM_Client||!J3AttachedRequested()||
       J3Client||!Offer.Valid()||!GS||!GS->bFixtureReady||!Controller.IsLocalController()||
       Controller.GetWorld()!=W||!Server||Server->GetDriver()!=Net||Server->IsClosingOrClosed()||
       Server->PlayerController.Get()!=&Controller)return false;
    // The existing owning-client RPC is the source of the reservation
    // contract; actual replicated actor state is independently observed.
    // Remaining duration is capped by the transmitted original deadline.
    const double Remaining=(Offer.ExpiresAt-GS->GetServerWorldTimeSeconds())*1000.;
    if(!FMath::IsFinite(Remaining)||Remaining<1.||Remaining>30000.)return false;
    auto V=PWGv3J3UE::DecodePreparedContract(
        std::span<const uint8_t>(Offer.Contract.GetData(),size_t(Offer.Contract.Num())));
    if(!V||!FPWGv3J3Client::Describe(Controller,V->Actors)||
       !AcceptJ3PreparedClient(Controller,*Server,*V,int32(Remaining)))return false;
    Controller.ServerJ3PreparedContractReady(int64(V->Field.id.serial));
    return true;
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3PreparedContractReady(APWGv3SandboxController& Controller,int64 Serial){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&Serial>0&&
        Controller.GetWorld()==GetWorld()&&Physics->AckPreparedContract(*GS,Controller,uint64_t(Serial));
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3PreparedPresented(APWGv3SandboxController& Controller,int64 Serial){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&Serial>0&&
        Controller.GetWorld()==GetWorld()&&Physics->AckPreparedPresented(*GS,Controller,uint64_t(Serial));
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::ReceiveJ3PreparedPair(APWGv3SandboxController& Controller,const FPWGv3J3PreparedPairOffer& Offer){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    return IsInGameThread()&&!HasAuthority()&&J3Client&&Controller.GetWorld()==GetWorld()&&J3Client->PreparedPair(Controller,Offer);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3PreparedPairStaged(APWGv3SandboxController& Controller,const FPWGv3J3PreparedPairTag& Tag){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&Tag.Valid()&&
        Controller.GetWorld()==GetWorld()&&Physics->AckPreparedPairStaged(*GS,Controller,Tag);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::PermitJ3PreparedPairCommit(APWGv3SandboxController& Controller,const FPWGv3J3PreparedPairTag& Tag,int32 LiveFrame){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    return IsInGameThread()&&!HasAuthority()&&J3Client&&Tag.Valid()&&LiveFrame>=Tag.Frame&&Controller.GetWorld()==GetWorld()&&
        J3Client->PermitPreparedPairCommit(Controller,Tag,LiveFrame);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3PreparedAligned(APWGv3SandboxController& Controller,const FPWGv3J3PreparedAlignedReceipt& Receipt){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&Receipt.Valid()&&
        Controller.GetWorld()==GetWorld()&&Physics->AckPreparedAligned(*GS,Controller,Receipt);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3PreparedActivated(APWGv3SandboxController& Controller,const FPWGv3J3PreparedAlignedReceipt& Receipt){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    return IsInGameThread()&&!HasAuthority()&&J3Client&&Receipt.Valid()&&Controller.GetWorld()==GetWorld()&&
        J3Client->AcceptPreparedActivated(Controller,Receipt);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::AcceptJ3PreparedClient(APWGv3SandboxController& Controller,UNetConnection& VerifiedServer,
        const PWGv3J3UE::FPreparedClientContract& Contract,int32 RemainingMs){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    // The verified owner event, NOT ClientJ3Part or a peer-supplied identity,
    // must supply this contract independently on this exact server channel.
    if(!IsInGameThread()||HasAuthority()||GetNetMode()!=NM_Client||!J3AttachedRequested()||
       J3Client||Controller.GetWorld()!=GetWorld()||!Controller.J3LocalWriterReady()||
       !Contract.Valid()||RemainingMs<=0||RemainingMs>30000||
       !FPWGv3J3Client::Describe(Controller,Contract.Actors))return false;
    try{
        const auto Deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(RemainingMs);
        auto Candidate=MakeShared<FPWGv3J3Client>(*this,Controller,Contract.Actors,nullptr,
            d32::wire::Profile::Attached,d32::wire::Profile::Attached,std::nullopt,Contract,&VerifiedServer,Deadline);
        if(!Candidate->CurrentRoster())return false;
        J3Client=std::move(Candidate);return true;
    }catch(const std::exception&){return false;}
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3PreparedFieldPresented(APWGv3SandboxController& Controller,int64 Serial)const{
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    return IsInGameThread()&&!HasAuthority()&&J3Client&&Serial>0&&Controller.GetWorld()==GetWorld()&&
        J3Client->PreparedFieldPresented(Controller,uint64_t(Serial));
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3PreparedResourcesReady(APWGv3SandboxController& Controller,int64 Serial)const{
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    return IsInGameThread()&&!HasAuthority()&&J3Client&&Serial>0&&Controller.GetWorld()==GetWorld()&&
        J3Client->PreparedResourcesReady(Controller,uint64_t(Serial));
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::BeginJ3PreparedTransfer(APWGv3SandboxController& Controller,int64 Serial){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&Serial>0&&
        Controller.GetWorld()==GetWorld()&&Physics->BeginPreparedTransfer(*GS,Controller,uint64_t(Serial));
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3PreparedPartAck(APWGv3SandboxController& Controller,int64 Serial,uint16 Index){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&HasAuthority()&&bActive&&Physics&&GS&&Serial>0&&
        Controller.GetWorld()==GetWorld()&&Physics->AckPreparedPart(*GS,Controller,uint64_t(Serial),Index);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::ReceiveJ3PreparedPart(APWGv3SandboxController& Controller,const FPWGv3J3PreparedPart& Part){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    return IsInGameThread()&&!HasAuthority()&&J3Client&&Controller.GetWorld()==GetWorld()&&
        J3Client->PreparedPart(Controller,Part);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3Installed(APWGv3SandboxController& Controller,int64 Serial,int64 Transaction){
    if(J3ResetBlocked())return false;
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!J3Requested()||!HasAuthority()||!bActive||!Physics)return false;
    if(Physics->bAttached&&Physics->J3Members&&
       Physics->J3Members->phase()==d32::terrain::j3::MembershipPhase::Joining)
        return Physics->AckAttachedDormantInstalled(Controller,Serial,Transaction);
    return Physics->J3Peer&&Physics->J3Peer->AckInstalled(Controller,Serial,Transaction);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3Resync(APWGv3SandboxController& Controller,int64 Serial){
    if(J3ResetBlocked())return false;
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3Requested()&&HasAuthority()&&bActive&&Physics&&Physics->J3Peer&&Physics->J3Peer->Resync(Controller,Serial);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3Removal(APWGv3SandboxController& Controller,int64 Transaction,int64 Tick,int64 Nonce){
    if(J3ResetBlocked())return false;
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3Requested()&&HasAuthority()&&bActive&&Physics&&Physics->RequestJ3Removal(Controller,Transaction,Tick,Nonce);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::GP050Tool(APWGv3SandboxController& Controller,const FPWGv3GP050ToolRequest& Request){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3Requested()&&HasAuthority()&&bActive&&!J3ResetBlocked()&&Physics&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050Tool"))&&Physics->ValidateGP050Tool(Controller,Request);
#else
    return false;
#endif
}
// Local outcome observation only. Do not derive the fresh physics domain
// from fixture ReadyEpoch or the historical field activation.
bool APWGv3DynamicPlayground::GP050R3OutcomeDomainMatches(const APWGv3SandboxController& Controller,int64 DomainEpoch)const{
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!R3PairLiveRequested()||J3ResetBlocked()||DomainEpoch<=0||
       Controller.GetWorld()!=GetWorld()||!Controller.IsLocalController())return false;
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    if(!GS||!GS->bFixtureReady)return false;
    if(HasAuthority()){
        if(!bActive||!Physics||!Physics->R3Spec||!Physics->R3Map||!Physics->bR3ActivatedSent||
           !Physics->FixtureEpochMatches(*GS)||Physics->Epoch!=uint64_t(DomainEpoch)||
           Physics->R3Map->domain().session!=pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS->SessionId)))return false;
        const auto* V=Physics->Pawns.FindByPredicate([&](const auto& X){return X.Controller.Get()==&Controller;});
        return V&&V->bLocal&&Physics->J3NativeMatches(*V);
    }
    return J3Client&&J3Client->R3Offer&&J3Client->bR3Activated&&
        J3Client->Owner.Get()==&Controller&&J3Client->Admission.Epoch==DomainEpoch&&bool(J3Client->CurrentRoster());
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::GP050BuildToolRequest(const APWGv3SandboxController& Controller,FPWGv3GP050ToolRequest& Request,bool bAdjacent)const{
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!Controller.IsLocalController()||!J3RemovalStamp(Request.Tx,Request.Tick))return false;
    const auto* PS=Controller.GetPlayerState<APWGv3SandboxPlayerState>();
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    const auto* Pawn=Controller.GetPawn().Get();
    const auto* Capsule=Pawn?Pawn->FindComponentByClass<UCapsuleComponent>():nullptr;
    if(!PS||PS->PawnEpoch<=0||!GS||!FGuid::Parse(GS->SessionId,Request.Session)||!Capsule)return false;
    pwg::j1::BoundLease Bound;std::optional<uint64_t> Domain;
    if(HasAuthority()){
        auto B=Physics->Joint->bundle();if(!B)return false;Bound=B->bound;
        Domain=Physics->GP050ToolDomainEpoch(Bound);
    }else{
        if(!J3Client||!J3Client->Replica)return false;Bound=J3Client->Replica->Bound();
        Domain=J3Client->Replica->GP050ToolDomainEpoch();
    }
    if(!Bound||!Bound->finalRoot||!Domain||*Domain>uint64_t(MAX_int64))return false;
    const auto& Id=Bound->id.content;
    const auto& Cfg=Bound->finalRoot->config();
    // Initial Sandbox tool keeps the original F10 underfoot targeting semantics.
    // Aim two cm below the locally presented capsule foot; never send a list of cells.
    const auto Pos=Capsule->GetComponentLocation();
    double X=Pos.X+(bAdjacent?45.:0.),Z=Pos.Z-Capsule->GetScaledCapsuleHalfHeight()+(bAdjacent?12.:-2.);
#if UE_BUILD_DEVELOPMENT
    // Isolated D6 fixture aim: the ordinary F6 key and actual presented
    // capsule are still the input. No offer/anchor/authority injection.
    // The server does not read this flag; the same LOS, range, cooldown,
    // permission, raster and durable admission apply to the requested point.
    if(bAdjacent&&GP050ProductRequested()&&Controller.HasAuthority()&&
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050GripAimPilot"))){
        X=Pos.X-54.;Z=Pos.Z+73.;
    }
#endif
    const auto Target=pwg::field::a2::addressFromLocalCm(Cfg,Id.origin,X,Z);
    if(!Target||Cfg.cellCmDenominator!=1)return false;
    auto RX=pwg::field::relativeAxis(Target->chunk.x,Id.origin.chunk.x,Target->x,Cfg.side,Id.origin.radius);
    auto RZ=pwg::field::relativeAxis(Target->chunk.z,Id.origin.chunk.z,Target->z,Cfg.side,Id.origin.radius);
    if(!RX||!RZ)return false;
    const double Cell=Cfg.cellCmNumerator;
    Request.World=int64(Id.request.world);Request.FieldEpoch=int64(Id.request.fieldEpoch);Request.DomainEpoch=int64(*Domain);
    Request.PawnGeneration=PS->PawnEpoch;Request.ChunkX=Target->chunk.x;Request.ChunkZ=Target->chunk.z;
    Request.CellX=Target->x;Request.CellZ=Target->z;
    // In the integrated cave, the native foothold can be exactly on a
    // cell boundary. Aim one millimetre inside the selected cell instead
    // of rounding onto that boundary. The server still performs its
    // strict supercover, range and other-body checks against this point.
    const int32 Inset=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060IntegratedTerrain"))?1:0;
    Request.OffsetXmm=FMath::Clamp(FMath::FloorToInt((X-double(*RX)*Cell)*10.),Inset,int32(Cell*10)-1);
    Request.OffsetZmm=FMath::Clamp(FMath::FloorToInt((Z-double(*RZ)*Cell)*10.),Inset,int32(Cell*10)-1);
    return true;
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3RemovalStamp(int64& Transaction,int64& Tick)const{
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!J3Requested()||!J1Interactive())return false;
    if(HasAuthority()){
        auto B=Physics->Joint->bundle();
        if(!B||!Physics->Clock)return false;
        Transaction=int64(B->bound->id.content.nextTx);Tick=int64(Physics->Clock->tick());
    }else{
        auto B=J3Client->Replica->Bound();if(!B)return false;
        Transaction=int64(B->id.content.nextTx);Tick=int64(J3Client->Replica->AuthorityFrame());
    }
    return Transaction>0&&Tick>0;
#else
    return false;
#endif
}
bool FPWGv3RigPose78::Valid()const{
    if(!bActive)return Packed.IsEmpty()&&Epoch>=0&&Frame>=0&&Revision>=0;
    if(Epoch<=0||Frame<=0||Revision<=0||Player<=0||Generation<=0||Packed.Num()!=207)return false;
    for(int32 I=0;I<23;++I)for(int32 Axis=6;Axis<9;++Axis)
        if(Packed[I*9+Axis]==0)return false;
    return true;
}
bool FPWGv3RigPose78::NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
    if(Ar.IsSaving()&&!Valid()){bOutSuccess=false;return false;}
    uint8 Active=uint8(bActive);Ar<<Active<<Epoch<<Frame<<Revision<<Player<<Generation;
    if(Active>1){bOutSuccess=false;return false;}
    if(Ar.IsLoading()){bActive=Active==1;if(bActive)Packed.SetNum(207);else Packed.Reset();}
    if(bActive)for(auto& V:Packed)Ar<<V;
    bOutSuccess=!Ar.IsError()&&Valid();return bOutSuccess;
}
void APWGv3DynamicPlayground::ReleaseRigReplica78(){
#if PWGV3_WITH_BOX2D32
    if(auto* V=RigReplicaView78.Get();V&&bRigReplicaOwnsTag78)
        V->ComponentTags.Remove(FName(TEXT("PWGv3.DesignedRigPose71")));
    bRigReplicaOwnsTag78=false;
    RigReplicaView78.Reset();RigReplicaPawn78.Reset();RigReplicaLocal78.Reset();
#endif
}
void APWGv3DynamicPlayground::PresentRigReplica78(){
#if PWGV3_WITH_BOX2D32
    if(HasAuthority()||GetNetMode()!=NM_Client||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigMP77"))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigMPPose78")))return;
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();const auto& R=RigPose78;
    if(!GS||!GS->bFixtureReady||!R.Valid()||int64(GS->ReadyEpoch)+1!=R.Epoch){
        ReleaseRigReplica78();return;}
    if(R.Epoch<RigReplicaEpoch78||(R.Epoch==RigReplicaEpoch78&&
       (R.Revision<RigReplicaRevision78||R.Frame<RigReplicaFrame78)))return;
    if(!R.bActive){
        if(RigReplicaView78.IsValid())UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_MP78_RX_RELEASE app=%d rev=%d player=%d"),R.Frame,R.Revision,R.Player);
        ReleaseRigReplica78();RigReplicaEpoch78=R.Epoch;RigReplicaRevision78=R.Revision;RigReplicaFrame78=R.Frame;return;
    }
    const bool bNew=RigReplicaEpoch78!=R.Epoch||RigReplicaFrame78!=R.Frame||RigReplicaRevision78!=R.Revision;
    // Do not keep an old visual lease indefinitely after authority stops.
    // Retry an unaccepted fresh packet when the actual pawn/view arrives.
    if(!bNew&&(!bRigReplicaOwnsTag78||FPlatformTime::Seconds()-RigReplicaLastRx78>1.0)){
        ReleaseRigReplica78();return;
    }
    APawn* P=nullptr;int32 Matches=0;
    for(const auto& PS:GS->PlayerArray){
        const auto* S=Cast<APWGv3SandboxPlayerState>(PS.Get());
        if(S&&S->GetPlayerId()==R.Player&&S->PawnEpoch==R.Generation){P=S->GetPawn();++Matches;}
    }
    const bool bOwnReplica=P&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigMPClientOwner77"))&&
        P->GetLocalRole()==ROLE_AutonomousProxy&&P->IsLocallyControlled()&&P->GetController()&&P->GetController()->GetPawn()==P;
    const bool bSimReplica=P&&P->GetLocalRole()==ROLE_SimulatedProxy&&!P->IsLocallyControlled();
    if(Matches!=1||!P||P->GetWorld()!=GetWorld()||(!bSimReplica&&!bOwnReplica)||
       P->HasAuthority()||P->GetClass()->GetPathName()!=PWGv3RigPrepare02::PawnClass){
        ReleaseRigReplica78();return;}
    // Existing client-side view only. No native body or physics creation.
    TArray<UPoseableMeshComponent*> Views;P->GetComponents(Views);
    UPoseableMeshComponent* V=nullptr;
    for(auto* X:Views)if(IsValid(X)&&X->GetFName()==FName(TEXT("Sirroh3DVisualMesh"))){if(V)return;V=X;}
    if(!V||!V->IsRegistered()||!V->IsVisible()||V->GetOwner()!=P||V->IsSimulatingPhysics()||
       V->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)return;
    auto* A=Cast<USkeletalMesh>(V->GetSkinnedAsset());
    if(!A||A->GetPathName()!=PWGv3RigPrepare02::MeshPath)return;
    const FName Tag(TEXT("PWGv3.DesignedRigPose71"));
    if(RigReplicaPawn78.Get()!=P||RigReplicaView78.Get()!=V||RigReplicaEpoch78!=R.Epoch){
        ReleaseRigReplica78();
        if(V->ComponentHasTag(Tag))return;
        RigReplicaLocal78=V->BoneSpaceTransforms;RigReplicaPawn78=P;RigReplicaView78=V;
    }else if(V->ComponentHasTag(Tag)!=bRigReplicaOwnsTag78){
        ReleaseRigReplica78();return;
    }
    // A native simulated proxy root can interpolate between pose packets.
    // Re-express the same received world transforms in the current component
    // transform each render tick, rather than dragging the old pose with it.
    const auto& Ref=A->GetRefSkeleton();
    using Pose=FPWGv3DynamicWorld::FDesignedPose70;
    if(RigReplicaLocal78.Num()!=Ref.GetNum()||!Pose::Valid(V->GetComponentTransform()))return;
    TArray<int32> Slot;Slot.Init(INDEX_NONE,Ref.GetNum());std::array<int32,23> Bones{};
    std::array<FTransform,23> Expected{};
    for(int32 I=0;I<23;++I){
        const auto& Name=d32::p3::designedSP::bones[I];
        const int32 J=Ref.FindBoneIndex(FName(UTF8_TO_TCHAR(Name.data())));
        if(J<0||J>=Slot.Num()||Slot[J]!=INDEX_NONE)return;
        Bones[I]=J;Slot[J]=I;
        const auto* Q=R.Packed.GetData()+I*9;
        const auto Rot=FRotator(FRotator::DecompressAxisFromShort(uint16(Q[3])),
            FRotator::DecompressAxisFromShort(uint16(Q[4])),FRotator::DecompressAxisFromShort(uint16(Q[5])));
        Expected[I]=FTransform(Rot.Quaternion(),FVector(Q[0]*.5,Q[1]*.5,Q[2]*.5),FVector(Q[6]*.001,Q[7]*.001,Q[8]*.001));
        if(!Pose::Valid(Expected[I]))return;
    }
    const auto CT=V->GetComponentTransform();TArray<FTransform> CS;CS.SetNum(Ref.GetNum());
    auto Next=RigReplicaLocal78;
    for(int32 I=0;I<Next.Num();++I){
        const int32 Parent=Ref.GetParentIndex(I),B=Slot[I];
        if(I==0?Parent!=INDEX_NONE:Parent<0||Parent>=I)return;
        if(B!=INDEX_NONE){
            if(Parent!=INDEX_NONE&&!Pose::Valid(CS[Parent]))return;
            const auto T=Expected[B].GetRelativeTransform(CT);
            Next[I]=Parent==INDEX_NONE?T:T.GetRelativeTransform(CS[Parent]);
        }
        CS[I]=Parent==INDEX_NONE?Next[I]:Next[I]*CS[Parent];
        if(!Pose::FinitePose(Next[I])||!Pose::FinitePose(CS[I])||(B!=INDEX_NONE&&!Pose::Valid(CS[I])))return;
    }
    V->BoneSpaceTransforms=MoveTemp(Next);V->RefreshBoneTransforms(nullptr);
    double Error=0;
    for(int32 I=0;I<23;++I){
        const auto T=V->GetBoneTransform(Bones[I]);
        if(!Pose::Valid(T)||!T.GetRotation().Equals(Expected[I].GetRotation(),.001)||
           !T.GetScale3D().Equals(Expected[I].GetScale3D(),.001)){ReleaseRigReplica78();return;}
        Error=FMath::Max(Error,FVector::Dist(T.GetLocation(),Expected[I].GetLocation()));
    }
    if(Error>.1){ReleaseRigReplica78();return;}
    V->ComponentTags.AddUnique(Tag);bRigReplicaOwnsTag78=true;
    RigReplicaEpoch78=R.Epoch;RigReplicaRevision78=R.Revision;RigReplicaFrame78=R.Frame;
    if(bNew){
        RigReplicaLastRx78=FPlatformTime::Seconds();
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_MP78_RX app=%d rev=%d player=%d generation=%d role=%d bones=23 max_error_cm=%.6f collision=0"),
            R.Frame,R.Revision,R.Player,R.Generation,int32(P->GetLocalRole()),Error);
    }
#endif
}
bool APWGv3DynamicPlayground::Requested(){return NativeOnly()||FParse::Param(FCommandLine::Get(),TEXT("PWGv3Physics2DDynamic"));}
void APWGv3DynamicPlayground::BeginPlay(){
    Super::BeginPlay();if(HasAuthority()&&NativeOnly()){bReference=true;ForceNetUpdate();}
#if PWGV3_WITH_BOX2D32
    if(HasAuthority()&&Requested()&&!NativeOnly()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32"))){
        D32LogoutHandle=FGameModeEvents::OnGameModeLogoutEvent().AddUObject(this,&APWGv3DynamicPlayground::OnD32Logout);
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050J2Host")))
            J2PostFlushHandle=FWorldDelegates::OnWorldTickEnd.AddUObject(this,&APWGv3DynamicPlayground::PumpJ2AfterNetwork);
#endif
        D32Clock=MakeShared<FPWGv3D32Clock>();D32Clock->Owner=this;
        D32Clock->Proxy.Init<FPWGv3D32ClockDef>(GetWorld(),FReplicationProxySet{},D32Clock.Get(),this);
        D32Clock->Proxy.InitForNetworkRole(ROLE_Authority,false);
    }
#endif
}
void APWGv3DynamicPlayground::PumpJ2AfterNetwork(UWorld* World,ELevelTick,float){
#if PWGV3_WITH_BOX2D32 && UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
    if(!IsInGameThread()||World!=GetWorld()||!HasAuthority()||!bActive||!Physics||J3ResetBlocked()||!Physics->J2Pending)return;
    const auto& D=*Physics->J2Pending;
    if(!D.GameplayReleased&&(!D.NativeAdmitted||D.RetirementQueued))return;
    const auto* GS=World->GetGameState<APWGv3SandboxGameState>();
    const auto* NP=World->GetSubsystem<UNetworkPredictionWorldManager>();
    bool Ok=false;
    try{
        Ok=GS&&GS->bFixtureReady&&GS->ReadyEpoch==ReadyEpoch&&NP&&Physics->Clock&&Physics->Clock->healthy()&&
            Physics->Clock->nextNative()==NP->GetFixedTickState().GetNextTimeStep().Frame&&
            (D.GameplayReleased?Physics->PumpJ2Released(*GS):Physics->PumpJ2NativePair(*GS,true));
    }catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("GP050_J2_POSTFLUSH %s"),UTF8_TO_TCHAR(E.what()));}
    if(!Ok){UE_LOG(LogGP020C,Error,TEXT("GP050_J2_POSTFLUSH_DENY"));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("GP050J2"));}
#endif
}
void APWGv3DynamicPlayground::OnD32Logout(AGameModeBase* Mode,AController* Exiting){
#if PWGV3_WITH_BOX2D32
    if(HasAuthority()&&Mode&&Mode->GetWorld()==GetWorld()){
        if(J3ResetBlocked()){
            // Reset owns the held pair; ordinary HostOnly retirement cannot
            // replace the missing participant or release the frozen epoch.
            auto* PC=Cast<APWGv3SandboxController>(Exiting);
            if(PC&&J3ResetParticipants.ContainsByPredicate([&](const FResetParticipant& P){
                return P.PC.HasSameIndexAndSerialNumber(TWeakObjectPtr<APWGv3SandboxController>(PC));
            }))FailJ3Reset(TEXT("participant_logout_during_reset"));
            return;
        }
        if(bActive&&Physics)Physics->QueueLogout(Exiting);
    }
#endif
}
APWGv3DynamicPlayground* APWGv3DynamicPlayground::Find(UWorld* W){
    if(W)for(TActorIterator<APWGv3DynamicPlayground> It(W);It;++It)return *It;
    return nullptr;
}
// Do not reopen the public fixture reset until the new-epoch barrier is wired.
// A successful old ACK is NOT permission to run the new solver.
bool APWGv3DynamicPlayground::J3ResetRosterCurrent(bool bNew)const{
#if PWGV3_WITH_BOX2D32
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    if(!HasAuthority()||!GS||!GS->bFixtureReady||GS->PlayerArray.Num()!=2||
       J3ResetParticipants.Num()!=2||!J3ResetOffer.IsSet())return false;
    const auto& A=J3ResetOffer.GetValue().Admission;
    if(GS->EffectiveSeed!=A.Seed||GS->EffectiveScenario!=J3ResetScenario||
       int64(GS->ReadyEpoch)+1!=int64(A.Epoch)+(bNew?1:0))return false;
    int32 Locals=0,Remotes=0;
    for(const auto& Pin:J3ResetParticipants){
        auto* PC=Pin.PC.Get();auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
        if(!PC||!PS||PS!=Pin.PS.Get()||!GS->PlayerArray.Contains(PS)||PS->ConnectionId!=Pin.Connection||
           PS->GetPlayerId()!=Pin.Player||PS->PawnEpoch!=Pin.Generation+(bNew?1:0)||
           PC->IsLocalController()!=Pin.bLocal)return false;
        const auto Actual=PWGv3J3UE::ObserveNativePossession(*PC);
        if(!Actual||!Actual->connection.Object.HasSameIndexAndSerialNumber(Pin.Channel))return false;
        const bool bOldPawn=Actual->pawn.Object.HasSameIndexAndSerialNumber(Pin.Pawn);
        if(bNew==bOldPawn)return false;
        if(Pin.bLocal)++Locals;
        else{
            const auto* Conn=PC->GetNetConnection();
            if(PC!=J3ResetPeer.Get()||!IsValid(Conn)||Conn->GetConnectionState()!=USOCK_Open)return false;
            ++Remotes;
        }
    }
    return Locals==1&&Remotes==1;
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::CanApplySealedJ3Fixture(const APWGv3SandboxController& Operator)const{
    return IsInGameThread()&&HasAuthority()&&J3AttachedRequested()&&
        J3ResetPhase==EJ3ResetPhase::ApplyingFixture&&!bJ3ResetFixtureConsumed&&
        FPlatformTime::Seconds()<J3ResetDeadline&&J3ResetPairCurrent()&&
        J3ResetParticipants.ContainsByPredicate([&](const FResetParticipant& P){return P.bLocal&&P.PC.Get()==&Operator;});
}
bool APWGv3DynamicPlayground::StartJ3NewFixture(){
#if PWGV3_WITH_BOX2D32
    if(J3ResetPhase!=EJ3ResetPhase::OldClosed||FPlatformTime::Seconds()>=J3ResetDeadline||!J3ResetPairCurrent())return false;
    auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
    auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    auto* Service=GM&&GM->IsGateOpen()?GM->GetPanelService():nullptr;
    APWGv3SandboxController* Host=nullptr;
    for(const auto& Pin:J3ResetParticipants)if(Pin.bLocal)Host=Pin.PC.Get();
    if(!Service||!GS||!Host||GS->bPersistenceEnabled)return false;
    J3ResetPhase=EJ3ResetPhase::ApplyingFixture;
    // F/D2 owns respawn and fixture application. Its synchronous transaction
    // consumes the sealed old domain once, before changing either pawn.
    if(Service->ResetSealedJ3(*Host,*this)!=PWGv3Fixture::Status::Ok||
       !bJ3ResetFixtureConsumed||Physics||FPlatformTime::Seconds()>=J3ResetDeadline||
       !J3ResetRosterCurrent(true))return false;
    ReadyEpoch=GS->ReadyEpoch;
    J3ResetPhase=EJ3ResetPhase::NewFixtureReady;
    ForceNetUpdate();
    UE_LOG(LogGP020C,Display,TEXT("J3_RESET_NEW_FIXTURE_READY epoch=%d seed=%d id=%s players=2"),
        ReadyEpoch+1,GS->EffectiveSeed,*J3ResetId.ToString());
    // Give the new field/renderer/transfer a bounded phase of its own.
    // No duplicate ACK can extend either deadline.
    J3ResetDeadline=FPlatformTime::Seconds()+30.;
    return true;
#else
    return false;
#endif
}
// One new domain, using the existing J3 startup owner and actual NP origin.
// This does not open normal Activate, Resolve or Predict paths.
bool APWGv3DynamicPlayground::PumpJ3ResetBootstrap(){
#if PWGV3_WITH_BOX2D32
    if(!J3ResetRosterCurrent(true)||FPlatformTime::Seconds()>=J3ResetDeadline)return false;
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
    if(!GS||!NP||!D32Clock||!D32Clock->Proxy.ReadSyncState<FPWGv3D32ClockState>(ENetworkPredictionStateRead::Simulation)||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32FixedNP"))||NP->GetFixedTickState().Offset!=0||
       !FMath::IsNearlyEqual(NP->GetFixedTickState().FixedStepRealTimeMS,1000.f/60.f,.01f))return false;
    if(J3ResetPhase==EJ3ResetPhase::NewFixtureReady){
        if(!Physics){Physics=MakeShared<FPWGv3DynamicWorld>();if(!Physics->PrepareJoint(*this,*GS))return false;}
        if(!Physics->Joint||Physics->Epoch!=uint64_t(GS->ReadyEpoch)+1||!Physics->PumpJoint())return false;
        if(!Physics->Joint->initialReady())return true;
        if(!Physics->Init(*this,*GS,NP->GetFixedTickState().GetNextTimeStep().Frame)||
           !Physics->Clock||!Physics->Clock->attachedPending()||Physics->Clock->tick()!=0)return false;
        J3ResetPhase=EJ3ResetPhase::BootstrapPending;
        return true;
    }
    if(!Physics||!Physics->Clock||!Physics->Clock->healthy()||!Physics->Joint||!Physics->bAttached)return false;
    if(J3ResetPhase==EJ3ResetPhase::BootstrapPending)return Physics->Clock->tick()==0;
    // Freeze the exact first completed snapshot. No further solver step is
    // allowed during transfer or after ACK until NP continuation is wired.
    if(Physics->Clock->tick()!=1||!Physics->PumpJoint())return false;
    if(J3ResetPhase==EJ3ResetPhase::SnapshotTransfer)return Physics->PumpJ3(*GS,true);
    return J3ResetPhase==EJ3ResetPhase::SnapshotInstalled&&Physics->JointInteractive();
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::CanReceiveJ3ResetOffer(const APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Offer)const{
    if(HasAuthority()||J3ResetPhase!=EJ3ResetPhase::ClientClosed||J3ResetPeer.Get()!=&PC||
       !J3ResetOffer.IsSet()||!Offer.Valid()||FPlatformTime::Seconds()>=J3ResetDeadline)return false;
    const auto& Old=J3ResetOffer.GetValue().Admission;const auto& New=Offer.Admission;
    return int64(New.Epoch)==int64(Old.Epoch)+1&&New.World==Old.World&&New.Seed==Old.Seed&&
        New.Recipient==Old.Recipient&&New.Bottom==Old.Bottom&&New.Thickness==Old.Thickness&&New.Half==Old.Half&&
        New.First.Player==Old.First.Player&&New.Second.Player==Old.Second.Player&&
        int64(New.First.Generation)==int64(Old.First.Generation)+1&&int64(New.Second.Generation)==int64(Old.Second.Generation)+1;
}
bool APWGv3DynamicPlayground::IsJ3ResetClientTransfer(const APWGv3SandboxController& PC,int32 Epoch)const{
    return !HasAuthority()&&J3ResetPhase==EJ3ResetPhase::ClientBootstrap&&J3ResetPeer.Get()==&PC&&
        J3ResetOffer.IsSet()&&int64(Epoch)==int64(J3ResetOffer.GetValue().Admission.Epoch)+1&&
        FPlatformTime::Seconds()<J3ResetDeadline;
}
void APWGv3DynamicPlayground::AckJ3ResetReady(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Offer,const FGuid& Id){
#if PWGV3_WITH_BOX2D32
    if(J3ResetPhase==EJ3ResetPhase::SnapshotTransfer&&J3ResetPeer.Get()==&PC&&Id==J3ResetId&&
       FPlatformTime::Seconds()<J3ResetDeadline&&J3ResetRosterCurrent(true)&&Physics&&Physics->J3Peer&&
       !Physics->J3Peer->AttachedReady())Physics->J3Peer->ReadyAttached(PC,Offer);
#endif
}
void APWGv3DynamicPlayground::AckJ3ResetPart(APWGv3SandboxController& PC,const FGuid& Id,int32 Epoch,int64 Serial,uint16 Index){
#if PWGV3_WITH_BOX2D32
    if(J3ResetPhase==EJ3ResetPhase::SnapshotTransfer&&J3ResetPeer.Get()==&PC&&Id==J3ResetId&&
       int64(Epoch)==int64(ReadyEpoch)+1&&FPlatformTime::Seconds()<J3ResetDeadline&&J3ResetRosterCurrent(true)&&
       Physics&&Physics->J3Peer)Physics->J3Peer->AckPart(PC,Serial,Index);
#endif
}
void APWGv3DynamicPlayground::AckJ3ResetInstalled(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Offer,const FGuid& Id,int64 Serial,int64 Tx,const TArray<uint8>& Field,const TArray<uint8>& Receipt){
#if PWGV3_WITH_BOX2D32
    if(J3ResetPhase!=EJ3ResetPhase::SnapshotTransfer||J3ResetPeer.Get()!=&PC||Id!=J3ResetId||
       int64(Offer.Admission.Epoch)!=int64(ReadyEpoch)+1||FPlatformTime::Seconds()>=J3ResetDeadline||
       !J3ResetRosterCurrent(true)||!Physics||!Physics->Clock||!Physics->Clock->healthy()||Physics->Clock->attachedPending()||
       Physics->Clock->tick()!=1||!Physics->J3Peer)return;
    if(!Physics->J3Peer->AckResetSnapshot(PC,Offer,Serial,Tx,Field,Receipt))return;
    if(!Physics->JointInteractive()){FailJ3Reset(TEXT("snapshot_owner_not_ready"));return;}
    J3ResetPhase=EJ3ResetPhase::SnapshotInstalled;
    UE_LOG(LogGP020C,Display,TEXT("J3_RESET_SNAPSHOT_INSTALLED epoch=%d serial=%lld tx=%lld id=%s"),Offer.Admission.Epoch,Serial,Tx,*Id.ToString());
    // The physical NP output clock kept running during transfer. Do not
    // rewrite the receipt's origin or step past any logical common frame.
    const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
    const int64 Origin=Physics->Clock->origin();
    const int64 Now=NP?NP->GetFixedTickState().GetNextTimeStep().Frame:-1;
    if(!NP||NP->GetFixedTickState().Offset!=0||Now<0||Now<=Origin||Now>MAX_int32-120||
       Origin<0||Origin>=MAX_int32||FPlatformTime::Seconds()+2.>=J3ResetDeadline){FailJ3Reset(TEXT("resume_window_unavailable"));return;}
    FPWGv3J3ResetResumePoint Point;
    Point.ResetId=Id;Point.Offer=Offer;Point.Serial=Serial;Point.Transaction=Tx;
    Point.SnapshotOrigin=int32(Origin);Point.FirstCommonFrame=2;Point.FirstServerFrame=int32(Now+120);
    Point.Field=Field;Point.Receipt=Receipt;
    if(!Physics->FreezeResetSeeds(Point)||!ResetResumeHostCurrent(Point)){FailJ3Reset(TEXT("resume_seed_pair_invalid"));return;}
    // Snapshot ACK runs on the game thread. Capture both current native views
    // before NP selects its next output frame; the priority clock must then
    // arm exactly that frame before either Mover output can change.
    if(!Physics->ArmResetPublication(int32(Now))){FailJ3Reset(TEXT("native_pair_preflight"));return;}
    J3ResetResumePoint=Point;J3ResetPhase=EJ3ResetPhase::ResumeProposed;
    // Proposal becomes visible to the client only after both native outputs
    // have been observed at the next authority tick; no ACK on half a pair.
    bJ3ResetResumeSent=false;
    UE_LOG(LogGP020C,Display,TEXT("J3_RESET_RESUME_STAGED epoch=%d common=%d native=%d origin=%d id=%s"),
        Offer.Admission.Epoch,Point.FirstCommonFrame,Point.FirstServerFrame,Point.SnapshotOrigin,*Id.ToString());
#endif
}
bool APWGv3DynamicPlayground::ResetResumeHostCurrent(const FPWGv3J3ResetResumePoint& Point,int32 ActiveNativeFrame)const{
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!HasAuthority()||!Point.Valid()||Point.ResetId!=J3ResetId||
       int64(Point.Offer.Admission.Epoch)!=int64(ReadyEpoch)+1||FPlatformTime::Seconds()>=J3ResetDeadline||
       !J3ResetRosterCurrent(true)||!Physics||!Physics->Clock||!Physics->Clock->healthy()||
       Physics->Clock->tick()!=1||Physics->Clock->origin()!=Point.SnapshotOrigin||
       Physics->Clock->nextNative()!=int64(Point.SnapshotOrigin)+Point.FirstCommonFrame-1||
       !Physics->FrozenResetSeeds.IsSet()||!(Physics->FrozenResetSeeds.GetValue().Point==Point)||
       !Physics->JointInteractive()||!Physics->J3Peer)return false;
    auto* Peer=J3ResetPeer.Get();const auto Offer=Peer?Physics->J3Peer->ResetOffer(*Peer):std::nullopt;
    const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
    return Offer&&*Offer==Point.Offer&&NP&&NP->GetFixedTickState().Offset==0&&
        FMath::IsNearlyEqual(NP->GetFixedTickState().FixedStepRealTimeMS,1000.f/60.f,.01f)&&
        // UE fixed tick increments PendingFrame before dispatching its services.
        // Inside the priority clock callback, validate the actual current output
        // frame. Outside it (RPC/pump/preflight), still require the NEXT frame.
        (ActiveNativeFrame==INDEX_NONE
            ? NP->GetFixedTickState().GetNextTimeStep().Frame<=Point.FirstServerFrame
            : ActiveNativeFrame>=0&&NP->GetFixedTickState().PendingFrame==ActiveNativeFrame&&
              ActiveNativeFrame<=Point.FirstServerFrame);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::ResetResumeClientCurrent(const FPWGv3J3ResetResumePoint& Point,int32& LastServerFrame)const{
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||HasAuthority()||GetNetMode()!=NM_Client||!Point.Valid()||Point.ResetId!=J3ResetId||
       FPlatformTime::Seconds()>=J3ResetDeadline||!J3ResetOffer.IsSet()||
       int64(Point.Offer.Admission.Epoch)!=int64(J3ResetOffer.GetValue().Admission.Epoch)+1||
       !J3Client||J3Client->ResetId!=Point.ResetId||!J3Client->AttachedOffer||!(*J3Client->AttachedOffer==Point.Offer)||
       J3Client->Owner.Get()!=J3ResetPeer.Get()||!J3Client->CurrentRoster()||!J3Client->Replica||
       J3Client->AckedSerial!=1||J3Client->Replica->InstalledSerial()!=1||
       J3Client->ResetSnapshotOrigin!=Point.SnapshotOrigin||J3Client->ResetFieldDigest!=Point.Field||
       J3Client->ResetCutoverDigest!=Point.Receipt)return false;
    const auto* Pawn=J3Client->LocalPawn.Get();const auto* M=Pawn?Pawn->FindComponentByClass<UMoverComponent>():nullptr;
    if(!M||Pawn->GetLocalRole()!=ROLE_AutonomousProxy||!Pawn->IsLocallyControlled())return false;
    LastServerFrame=M->GetLastTimeStep().ServerFrame;
    return LastServerFrame>=Point.SnapshotOrigin&&(J3ResetPhase==EJ3ResetPhase::ClientAwaitAuthority||LastServerFrame<Point.FirstServerFrame);
#else
    return false;
#endif
}
void APWGv3DynamicPlayground::PrepareJ3ResetResume(APWGv3SandboxController& PC,const FPWGv3J3ResetResumePoint& Point){
    // One proposal per transaction. An old/duplicate proposal cannot replace
    // the accepted point or renew a timeout. No AP alignment is claimed here.
    if(J3ResetPhase!=EJ3ResetPhase::ClientSnapshotInstalled||J3ResetResumePoint.IsSet()||J3ResetPeer.Get()!=&PC)return;
    int32 Last=INDEX_NONE;
    if(!ResetResumeClientCurrent(Point,Last)||int64(Point.FirstServerFrame)-Last<30||
       int64(Point.FirstServerFrame)-Last>240)return;
    J3ResetResumePoint=Point;J3ResetPhase=EJ3ResetPhase::ClientResumePrepared;
    // A transfer receipt alone is not the native AP seed. Await the actual
    // NP StartState (not RPC payload or cached synthetic movement state).
    UE_LOG(LogGP020C,Display,TEXT("J3_RESET_RESUME_WAIT_NATIVE_AP epoch=%d common=%d native=%d id=%s"),
        Point.Offer.Admission.Epoch,Point.FirstCommonFrame,Point.FirstServerFrame,*Point.ResetId.ToString());
}
void APWGv3DynamicPlayground::PublishJ3ResetHeldAuthority(UMoverComponent& M,const FSimulationTickParams& Params,FMoverTickEndData& Out,
                                                       double MinGroundNormal,bool bWalking,FName WalkMode,FName AirMode){
#if PWGV3_WITH_BOX2D32
    if(!HasAuthority()||(J3ResetPhase!=EJ3ResetPhase::ResumeProposed&&J3ResetPhase!=EJ3ResetPhase::ResumeAgreed&&J3ResetPhase!=EJ3ResetPhase::ResumeCommitted))return;
    try{
        if(!J3ResetResumePoint.IsSet()||!ResetResumeHostCurrent(J3ResetResumePoint.GetValue())||!Physics||
           Physics->ResetPublishFrame==INDEX_NONE||!Physics->PublishResetMover(M,Params,Out,MinGroundNormal,bWalking,WalkMode,AirMode)){
            FailJ3Reset(TEXT("native_pair_output_failed"));
            Out.SyncState=Params.StartState.SyncState;Out.AuxState=Params.StartState.AuxState;
        }
    }catch(...){FailJ3Reset(TEXT("native_pair_output_exception"));Out.SyncState=Params.StartState.SyncState;Out.AuxState=Params.StartState.AuxState;}
#endif
}
bool APWGv3DynamicPlayground::ObserveJ3ResetHeldAP(UMoverComponent& M,const FSimulationTickParams& Params){
#if PWGV3_WITH_BOX2D32
    if(HasAuthority()||!J3ResetResumePoint.IsSet()||!J3Client||!J3ResetPeer.IsValid())return false;
    const auto& Point=J3ResetResumePoint.GetValue();int32 Last=INDEX_NONE;
    try{
        if(!ResetResumeClientCurrent(Point,Last))return false;
        if(J3ResetPhase==EJ3ResetPhase::ClientAwaitAuthority){
            if(!J3Client->ReleaseResetAP(M,Params,Point))return false;
            J3ResetPhase=EJ3ResetPhase::Idle;
            UE_LOG(LogGP020C,Display,TEXT("J3_RESET_AP_RELEASE epoch=%d native=%d id=%s"),Point.Offer.Admission.Epoch,Params.TimeStep.ServerFrame,*Point.ResetId.ToString());
            return true;
        }
        if(!J3Client->ObserveFrozenResetAP(M,Params,Point))return false;
        if(J3ResetPhase==EJ3ResetPhase::ClientResumePrepared&&!bJ3ResetNativeAPEchoed){
            bJ3ResetNativeAPEchoed=true;J3ResetPeer->ServerJ3ResetResumePrepared(Point);
        }else if(J3ResetPhase==EJ3ResetPhase::ClientReleasePrepared&&bJ3ResetNativeAPEchoed){
            J3ResetPhase=EJ3ResetPhase::ClientAwaitAuthority;
            J3ResetPeer->ServerJ3ResetReleaseAck(Point);
        }
    }catch(...){FailJ3Reset(TEXT("native_ap_observation_exception"));}
#endif
    return false;
}
void APWGv3DynamicPlayground::AckJ3ResetResumePrepared(APWGv3SandboxController& PC,const FPWGv3J3ResetResumePoint& Point){
    if(J3ResetPhase!=EJ3ResetPhase::ResumeProposed||J3ResetPeer.Get()!=&PC||!J3ResetResumePoint.IsSet()||
       !(J3ResetResumePoint.GetValue()==Point)||!bJ3ResetResumeSent)return;
#if PWGV3_WITH_BOX2D32
    if(!Physics||!Physics->bResetPairObserved){FailJ3Reset(TEXT("resume_ack_without_pair"));return;}
#else
    return;
#endif
    if(!ResetResumeHostCurrent(Point)){FailJ3Reset(TEXT("resume_ack_expired_or_owner_lost"));return;}
    const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
    if(!NP||int64(Point.FirstServerFrame)-NP->GetFixedTickState().GetNextTimeStep().Frame<30){FailJ3Reset(TEXT("resume_ack_late"));return;}
    J3ResetPhase=EJ3ResetPhase::ResumeAgreed;
    PC.ClientJ3ResetPrepareRelease(Point); // still held; require a fresh exact native AP echo
    UE_LOG(LogGP020C,Display,TEXT("J3_RESET_RESUME_AGREED epoch=%d common=%d native=%d id=%s"),
        Point.Offer.Admission.Epoch,Point.FirstCommonFrame,Point.FirstServerFrame,*Point.ResetId.ToString());
}
void APWGv3DynamicPlayground::PrepareJ3ResetRelease(APWGv3SandboxController& PC,const FPWGv3J3ResetResumePoint& Point){
    if(J3ResetPhase!=EJ3ResetPhase::ClientResumePrepared||!bJ3ResetNativeAPEchoed||J3ResetPeer.Get()!=&PC||
       !J3ResetResumePoint.IsSet()||!(J3ResetResumePoint.GetValue()==Point))return;
    int32 Last=INDEX_NONE;
    if(!ResetResumeClientCurrent(Point,Last)||int64(Point.FirstServerFrame)-Last<30)return;
    J3ResetPhase=EJ3ResetPhase::ClientReleasePrepared;
}
void APWGv3DynamicPlayground::AckJ3ResetRelease(APWGv3SandboxController& PC,const FPWGv3J3ResetResumePoint& Point){
    if(J3ResetPhase!=EJ3ResetPhase::ResumeAgreed||J3ResetPeer.Get()!=&PC||!J3ResetResumePoint.IsSet()||
       !(J3ResetResumePoint.GetValue()==Point))return;
    const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
    if(!ResetResumeHostCurrent(Point)||!NP||int64(Point.FirstServerFrame)-NP->GetFixedTickState().GetNextTimeStep().Frame<30){
        FailJ3Reset(TEXT("final_release_ack_late_or_invalid"));return;
    }
    J3ResetPhase=EJ3ResetPhase::ResumeCommitted;
}
bool APWGv3DynamicPlayground::J3ResetPairCurrent()const{
#if PWGV3_WITH_BOX2D32
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    auto* Peer=J3ResetPeer.Get();
    if(!HasAuthority()||!GS||!GS->bFixtureReady||GS->ReadyEpoch!=ReadyEpoch||!J3ResetOffer.IsSet()||
       int64(ReadyEpoch)+1!=J3ResetOffer.GetValue().Admission.Epoch||!Peer||!Physics||
       GS->PlayerArray.Num()!=2||Physics->Pawns.Num()!=2)return false;
    const auto* Conn=Peer->GetNetConnection();
    if(!IsValid(Conn)||Conn->GetConnectionState()!=USOCK_Open)return false;
    int32 Remotes=0;
    for(const auto& V:Physics->Pawns){
        if(!Physics->J3NativeMatches(V)||!GS->PlayerArray.Contains(V.PlayerState.Get()))return false;
        if(!V.bLocal){if(V.Controller.Get()!=Peer)return false;++Remotes;}
    }
    return Remotes==1&&J3ResetRosterCurrent(false);
#else
    return false;
#endif
}
void APWGv3DynamicPlayground::FailJ3Reset(const TCHAR* Reason){
    if(J3ResetPhase==EJ3ResetPhase::Failed)return;
    J3ResetPhase=EJ3ResetPhase::Failed;
#if PWGV3_WITH_BOX2D32
    if(HasAuthority()&&Physics){
        if(Physics->J3Peer)Physics->J3Peer->Close();
        if(Physics->J3Members)Physics->J3Members->close();
        if(Physics->Joint)Physics->Joint->stop();
    }
    if(J3Client){J3Client->bClosed=true;if(J3Client->Replica)J3Client->Replica->CloseMembership();J3Client->ExactInbox.Reset();J3Client.Reset();}
#endif
    UE_LOG(LogGP020C,Error,TEXT("J3_RESET_FAIL_CLOSED reason=%s id=%s"),Reason,*J3ResetId.ToString());
    FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J3Reset"));
}
void APWGv3DynamicPlayground::PumpJ3ResetBarrier(){
    if(J3ResetPhase==EJ3ResetPhase::Failed)return;
    if(FPlatformTime::Seconds()>=J3ResetDeadline){FailJ3Reset(TEXT("deadline"));return;}
    if(HasAuthority()){
        if(J3ResetPhase==EJ3ResetPhase::ResumeProposed||J3ResetPhase==EJ3ResetPhase::ResumeAgreed||J3ResetPhase==EJ3ResetPhase::ResumeCommitted){
            // No clock mapping/actual AP readiness yet. The candidate point
            // is a hard end of the hold; never silently roll to another frame.
            if(!J3ResetResumePoint.IsSet()||!ResetResumeHostCurrent(J3ResetResumePoint.GetValue()))
                FailJ3Reset(TEXT("resume_point_expired_or_owner_lost"));
            return;
        }
        if(J3ResetPhase==EJ3ResetPhase::NewFixtureReady||J3ResetPhase==EJ3ResetPhase::BootstrapPending||
           J3ResetPhase==EJ3ResetPhase::SnapshotTransfer||J3ResetPhase==EJ3ResetPhase::SnapshotInstalled){
            try{if(!PumpJ3ResetBootstrap())FailJ3Reset(TEXT("new_bootstrap_or_pair_failed"));}
            catch(...){FailJ3Reset(TEXT("new_bootstrap_exception"));}
            return;
        }
        if(!J3ResetPairCurrent()){FailJ3Reset(TEXT("old_pair_lost"));return;}
        if(J3ResetPhase==EJ3ResetPhase::OldClosed){
            try{if(!StartJ3NewFixture())FailJ3Reset(TEXT("new_fixture_failed"));}
            catch(...){FailJ3Reset(TEXT("new_fixture_exception"));}
            return;
        }
        if(J3ResetPhase!=EJ3ResetPhase::AwaitOldAck)FailJ3Reset(TEXT("invalid_host_phase"));
        return;
    }
#if PWGV3_WITH_BOX2D32
    if(!HasAuthority()){
        const auto* Net=GetWorld()->GetNetDriver();
        if(!J3ResetPeer.IsValid()||!Net||!Net->ServerConnection||Net->ServerConnection->GetConnectionState()!=USOCK_Open){
            FailJ3Reset(TEXT("client_connection_lost"));return;
        }
        if(J3ResetPhase==EJ3ResetPhase::ClientResumePrepared||J3ResetPhase==EJ3ResetPhase::ClientReleasePrepared||J3ResetPhase==EJ3ResetPhase::ClientAwaitAuthority){
            int32 Last=INDEX_NONE;
            if(!J3ResetResumePoint.IsSet()||!ResetResumeClientCurrent(J3ResetResumePoint.GetValue(),Last))
                FailJ3Reset(TEXT("client_resume_point_expired_or_owner_lost"));
            return;
        }
        if(J3ResetPhase==EJ3ResetPhase::ClientBootstrap||J3ResetPhase==EJ3ResetPhase::ClientSnapshotInstalled){
            try{
                if(!J3Client||!J3Client->Pump()){FailJ3Reset(TEXT("client_snapshot_failed"));return;}
                if(J3Client->AckedSerial)J3ResetPhase=EJ3ResetPhase::ClientSnapshotInstalled;
            }catch(...){FailJ3Reset(TEXT("client_snapshot_exception"));}
        }
    }
#endif
}
void APWGv3DynamicPlayground::TryJ3ResetPilot(APWGv3SandboxController& Host){
#if PWGV3_WITH_BOX2D32
    const int64 OldEpoch=int64(ReadyEpoch)+1;
    auto Refuse=[&](const TCHAR* Why){
        UE_LOG(LogGP020C,Warning,TEXT("J3_RESET_PILOT_REFUSED epoch=%lld reason=%s"),OldEpoch,Why);
    };
    // Not replicated, not a UFUNCTION, and never reset by fixture/world replacement.
    // All reads/writes of this process-local latch are on the game thread.
    if(!IsInGameThread()||!HasAuthority()||GetNetMode()!=NM_ListenServer||
       !Host.HasAuthority()||!Host.IsLocalController()||Host.GetWorld()!=GetWorld()||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3ResetPilot"))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32Diagnostics"))||
       !J3AttachedRequested()||NativeOnly()){Refuse(TEXT("opt_in_or_host"));return;}
    FString PilotRole,IsolationReason;
    if(!FParse::Value(FCommandLine::Get(),TEXT("PWGv3Role="),PilotRole)||PilotRole!=TEXT("host")||
       !APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(),IsolationReason)){
        Refuse(TEXT("isolated_host_required"));return;
    }
    static bool bUsed=false;
    if(bUsed){Refuse(TEXT("already_used"));return;}
    // Consume on the first eligible physical press, even if preflight denies it.
    // No implicit retry, timer, remote start, or second reset in this process.
    bUsed=true;
    UE_LOG(LogGP020C,Display,TEXT("J3_RESET_PILOT_USED epoch=%lld"),OldEpoch);
    const auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
    try{
        if(!GM||!GM->IsGateOpen()||!GS||!GS->HasAuthority()||!GS->bFixtureReady||GS->bPersistenceEnabled||
           !Host.J3LocalWriterReady()||J3ResetBlocked()||!bActive||!Physics||!Physics->bJ3||!Physics->bAttached||
           !Physics->Clock||!Physics->Clock->healthy()||Physics->Clock->attachedPending()||
           !Physics->J3Peer||!Physics->JointInteractive()||!Physics->J3KnownPlayers(*GS)||
           !NP||NP->GetFixedTickState().Offset!=0||
           !FMath::IsNearlyEqual(NP->GetFixedTickState().FixedStepRealTimeMS,1000.f/60.f,.01f)||
           Physics->Clock->nextNative()!=NP->GetFixedTickState().GetNextTimeStep().Frame||
           ReadyEpoch<0||ReadyEpoch>=MAX_int32-1||GS->ReadyEpoch!=ReadyEpoch||
           Physics->Epoch!=uint64_t(OldEpoch)||Physics->Clock->tick()<2||
           Physics->Clock->tick()>uint64_t(MAX_int32)||GS->PlayerArray.Num()!=2||Physics->Pawns.Num()!=2){
            Refuse(TEXT("not_active_exact_epoch_pair"));return;
        }
        const auto& Pair=Physics->Pawns;
        if(Pair[0].PlayerId==Pair[1].PlayerId||Pair[0].Key.id==Pair[1].Key.id||
           Pair[0].Pawn.Get()==Pair[1].Pawn.Get()||Pair[0].bLocal==Pair[1].bLocal){
            Refuse(TEXT("non_distinct_pair"));return;
        }
        int32 Locals=0,Remotes=0;
        for(const auto& V:Pair){
            auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
            auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
            const auto* Pawn=V.Pawn.Get();
            const auto* M=Pawn?Pawn->FindComponentByClass<UMoverComponent>():nullptr;
            if(!PC||!PS||!Pawn||!Pawn->HasAuthority()||!PC->HasAuthority()||
               PC->GetPawn()!=Pawn||PS->GetPawn()!=Pawn||!GS->PlayerArray.Contains(PS)||
               !Physics->J3NativeMatches(V)||V.PawnEpoch<0||V.PawnEpoch>=MAX_int32||
               V.Key.id==0||V.Key.id>uint64_t(MAX_int32)||!M){
                Refuse(TEXT("native_possession"));return;
            }
            if(V.bLocal){
                if(PC!=&Host||!Pawn->IsLocallyControlled()){Refuse(TEXT("wrong_local_host"));return;}
                ++Locals;
            }else{
                const auto* Conn=PC->GetNetConnection();
                if(PC->IsLocalController()||!IsValid(Conn)||Conn->GetConnectionState()!=USOCK_Open){
                    Refuse(TEXT("remote_connection"));return;
                }
                ++Remotes;
            }
            const auto& Sync=M->GetSyncState();
            const auto* Seed=Sync.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
            if(!Seed||!Seed->Valid()||!Seed->bAuthorityBundle||Seed->ProtocolVersion!=5||
               Seed->Epoch!=OldEpoch||Seed->Frame!=int32(Physics->Clock->tick())||
               Seed->NativeOrigin!=Physics->Clock->origin()||Seed->OwnId!=int32(V.Key.id)){
                Refuse(TEXT("native_np5_seed"));return;
            }
        }
        if(Locals!=1||Remotes!=1){Refuse(TEXT("pair_roles"));return;}
        for(const auto& V:Pair)
            UE_LOG(LogGP020C,Display,TEXT("J3_RESET_PILOT_BEFORE epoch=%lld player=%d generation=%d capsule=%llu local=%d common=%llu next_native=%lld"),
                OldEpoch,V.PlayerId,V.PawnEpoch,(unsigned long long)V.Key.id,int32(V.bLocal),
                (unsigned long long)Physics->Clock->tick(),(long long)Physics->Clock->nextNative());
        if(!BeginJ3ResetBarrier(*GS)){Refuse(TEXT("barrier_rejected"));return;}
        UE_LOG(LogGP020C,Display,TEXT("J3_RESET_PILOT_STARTED epoch=%lld id=%s"),OldEpoch,*J3ResetId.ToString());
    }catch(...){
        if(J3ResetBlocked())FailJ3Reset(TEXT("pilot_exception"));
        Refuse(TEXT("pilot_exception"));
    }
#else
    UE_LOG(LogGP020C,Warning,TEXT("J3_RESET_PILOT_REFUSED reason=box2d32_required"));
#endif
}
bool APWGv3DynamicPlayground::BeginJ3ResetBarrier(const APWGv3SandboxGameState& GS){
#if PWGV3_WITH_BOX2D32
    const auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
    if(!IsInGameThread()||!HasAuthority()||!J3AttachedRequested()||J3ResetBlocked()||
       !GM||!GM->IsGateOpen()||!GS.HasAuthority()||GS.GetWorld()!=GetWorld()||!GS.bFixtureReady||
       !bActive||!Physics||Physics->AttachedLogout||!Physics->JointInteractive()||!Physics->J3Peer||ReadyEpoch!=GS.ReadyEpoch||
       GS.ReadyEpoch<0||GS.ReadyEpoch>=MAX_int32-1||GS.PlayerArray.Num()!=2)return false;
    APWGv3SandboxController* Peer=nullptr;
    for(const auto& V:Physics->Pawns)if(!V.bLocal){if(Peer)return false;Peer=Cast<APWGv3SandboxController>(V.Controller.Get());}
    const auto Offer=Peer?Physics->J3Peer->ResetOffer(*Peer):std::nullopt;
    if(!Offer||int64(ReadyEpoch)+1!=Offer->Admission.Epoch||GS.EffectiveSeed!=Offer->Admission.Seed||
       GS.bPersistenceEnabled||Physics->Pawns.Num()!=2)return false;
    TArray<FResetParticipant> Participants;
    for(const auto& V:Physics->Pawns){
        auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
        auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
        if(!PS||!V.NativeIdentity||!Physics->J3NativeMatches(V)||V.PawnEpoch>=MAX_int32)return false;
        const auto& A=Offer->Admission;
        const auto& M=V.PlayerId==A.First.Player?A.First:A.Second;
        if(M.Player!=V.PlayerId||M.Generation!=V.PawnEpoch||uint64_t(M.Capsule)!=V.Key.id)return false;
        Participants.Add(FResetParticipant{PC,PS,V.NativeIdentity->pawn.Object,V.NativeIdentity->connection.Object,
            PS->ConnectionId,V.PlayerId,V.PawnEpoch,V.bLocal});
    }
    const FGuid Id=FGuid::NewGuid();if(!Id.IsValid())return false;
    J3ResetOffer=(*Offer);J3ResetId=Id;J3ResetPeer=Peer;
    J3ResetParticipants=MoveTemp(Participants);J3ResetScenario=GS.EffectiveScenario;bJ3ResetFixtureConsumed=false;
    J3ResetResumePoint.Reset();
    J3ResetDeadline=FPlatformTime::Seconds()+10.;J3ResetPhase=EJ3ResetPhase::AwaitOldAck;
    // From here no ordinary game path may step, accept input, or restart.
    try{
        if(!J3ResetPairCurrent()||!Physics->SealForFixtureReset()){
            FailJ3Reset(TEXT("seal_failed"));return false;
        }
        for(const auto& V:Physics->Pawns)if(auto* PC=Cast<APlayerController>(V.Controller.Get()))PC->FlushPressedKeys();
    }catch(...){FailJ3Reset(TEXT("seal_exception"));return false;}
    D32ClosedReadyEpoch=ReadyEpoch;
    // Keep bActive/old owner pinned to preserve admission denial until phase 2.
    // Tick/NP/gameplay use the reset phase, not this replicated bit, as the hold.
    Peer->ClientJ3ResetClose(*Offer,Id);
    UE_LOG(LogGP020C,Display,TEXT("J3_RESET_AWAIT_OLD_ACK epoch=%d id=%s"),Offer->Admission.Epoch,*Id.ToString());
    return true;
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::CloseJ3ResetClient(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Offer,const FGuid& Id){
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||HasAuthority()||GetNetMode()!=NM_Client||!J3AttachedRequested()||J3ResetBlocked()||
       !Id.IsValid()||!Offer.Valid()||!J3Client||J3Client->Owner.Get()!=&PC||!J3Client->AttachedOffer||
       !(Offer==*J3Client->AttachedOffer)||!J3Client->Interactive())return false;
    J3ResetOffer=Offer;J3ResetId=Id;J3ResetPeer=&PC;J3ResetResumePoint.Reset();bJ3ResetNativeAPEchoed=false;
    J3ResetDeadline=FPlatformTime::Seconds()+40.;J3ResetPhase=EJ3ResetPhase::ClientClosed;
    J3Client->bClosed=true;J3Client->Replica->CloseMembership();J3Client->ExactInbox.Reset();J3Client.Reset();
    D32Prediction.Reset();PC.FlushPressedKeys();
    UE_LOG(LogGP020C,Display,TEXT("J3_RESET_CLIENT_OLD_CLOSED epoch=%d id=%s"),Offer.Admission.Epoch,*Id.ToString());
    return true;
#else
    return false;
#endif
}
void APWGv3DynamicPlayground::AckJ3ResetClosed(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Offer,const FGuid& Id){
    if(!IsInGameThread()||!HasAuthority()||J3ResetPhase!=EJ3ResetPhase::AwaitOldAck||
       J3ResetPeer.Get()!=&PC||!Id.IsValid()||Id!=J3ResetId||!J3ResetOffer.IsSet()||!(Offer==J3ResetOffer.GetValue()))return;
    if(FPlatformTime::Seconds()>=J3ResetDeadline||!J3ResetPairCurrent()){FailJ3Reset(TEXT("ack_expired_or_owner_lost"));return;}
    J3ResetPhase=EJ3ResetPhase::OldClosed;
    UE_LOG(LogGP020C,Display,TEXT("J3_RESET_OLD_ACK epoch=%d id=%s"),Offer.Admission.Epoch,*Id.ToString());
    // Do not renew deadline or accept duplicate ACKs. Actor Tick consumes this once.
}
bool APWGv3DynamicPlayground::PrepareD32FixtureReset(const APWGv3SandboxGameState& GS){
#if PWGV3_WITH_BOX2D32
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32"))||NativeOnly()||!Requested())return true;
    const auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
    if(!IsInGameThread()||!HasAuthority()||!GS.HasAuthority()||GS.GetWorld()!=GetWorld()||!GM||!GM->IsGateOpen()||!GS.bFixtureReady)return false;
    if(J1Requested()){
        // Keep the public reset denied. Only F's synchronous continuation of
        // the acknowledged old-epoch transaction may consume this permit.
        if(!J3AttachedRequested()||J3ResetPhase!=EJ3ResetPhase::ApplyingFixture||
           bJ3ResetFixtureConsumed||FPlatformTime::Seconds()>=J3ResetDeadline||
           D32ClosedReadyEpoch!=ReadyEpoch||!Physics||!Physics->Clock||Physics->Clock->healthy()||
           !J3ResetPairCurrent())return false;
        bJ3ResetFixtureConsumed=true;
        Physics.Reset();Samples.Reset();RigPose78={};Sequence=BodyCount=ContactCount=0;StepUs=BacklogMs=0;
        // bActive remains a deny-login latch during the hold; no solver exists.
        ForceNetUpdate();return true;
    }
    if(!bActive)return !Physics;
    if(!Physics||ReadyEpoch!=GS.ReadyEpoch||IsDesignedRigActive66())return false;
    try{if(!Physics->SealForFixtureReset())return false;}
    catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("GP020D32_RESET_SEAL_FAIL %s"),UTF8_TO_TCHAR(E.what()));return false;}
    // No more authoritative solver callbacks from this generation. The
    // caller synchronously destroys/recreates pawns before another NP tick.
    D32ClosedReadyEpoch=ReadyEpoch;bActive=false;Physics.Reset();
    Samples.Reset();RigPose78={};Sequence=BodyCount=ContactCount=0;StepUs=BacklogMs=0;
    ForceNetUpdate();
    return true;
#else
    return true; // unchanged K / 3.1.1 fixture lifecycle
#endif
}
bool APWGv3DynamicPlayground::InitialStepCourseClockReady() const
{
#if PWGV3_WITH_BOX2D32
    // Same native clock prerequisites as Activate, with no side effects.
    const auto* NP=GetWorld()?GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>():nullptr;
    return NP&&D32Clock&&D32Clock->Proxy.ReadSyncState<FPWGv3D32ClockState>(ENetworkPredictionStateRead::Simulation)&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32FixedNP"))&&NP->GetFixedTickState().Offset==0&&
        FMath::IsNearlyEqual(NP->GetFixedTickState().FixedStepRealTimeMS,1000.f/60.f,.01f);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::Activate(){
    if(J3ResetBlocked())return false;
#if PWGV3_WITH_BOX2D32
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32"))||!Requested()||!HasAuthority()||bActive||bReference)return false;
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();const auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
    const bool bJ1=J1Requested();
    if(!GM||!GM->IsGateOpen()||!GS||!GS->bFixtureReady||GS->ReadyEpoch<0||GS->ReadyEpoch<=D32ClosedReadyEpoch)return false;
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAdmission"))){
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        const auto Login=GM->GetDeveloperInitialLogin();
        if(!Login||!Login->PairReady())return false;
#else
        return false;
#endif
    }
    // Only the explicit original-pawn standalone RIG preparation pilot.
    // The existing J1/J3 and ordinary 2..8-player admission are unchanged.
    const bool bRigPrepareSP=GetNetMode()==NM_Standalone&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigPrepare02"));
    if(bRigPrepareSP){
        FString ProcessRole;
        if(bJ1||GS->bPersistenceEnabled||GS->PlayerArray.Num()!=1||
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3TerrainMP"))||
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3AttachedPilot"))||
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32NativePendulum"))||
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3Physics2DNativeRef"))||
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"))||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3Role="),ProcessRole)||ProcessRole!=TEXT("standalone"))return false;
        const auto* PS=Cast<APWGv3SandboxPlayerState>(GS->PlayerArray[0].Get());
        auto* Pawn=PS?PS->GetPawn():nullptr;
        auto* PC=Pawn?Cast<APWGv3SandboxController>(Pawn->GetController()):nullptr;
        if(!PS||!Pawn||!PC||!PS->HasAuthority()||PS->GetPlayerId()<=0||
           PS->PawnEpoch<=0||PS->ConnectionId.IsEmpty()||!Pawn->HasAuthority()||
           !Pawn->IsLocallyControlled()||Pawn->GetClass()->GetPathName()!=TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C")||
           !PC->HasAuthority()||!PC->IsLocalController()||PC->GetPawn()!=Pawn||
           PC->GetPlayerState<APWGv3SandboxPlayerState>()!=PS||PC->GetWorld()!=GetWorld())return false;
        int32 Controllers=0;
        for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
            if(It->Get()!=PC)return false;
            ++Controllers;
        }
        if(Controllers!=1)return false;
    }else if(bJ1?(GS->bPersistenceEnabled||(J3Requested()?(GetNetMode()!=NM_ListenServer||GS->PlayerArray.Num()!=2):
       (GetNetMode()!=NM_Standalone||GS->PlayerArray.Num()!=1))):(GS->PlayerArray.Num()<2||GS->PlayerArray.Num()>8))return false;
    const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
    if(!D32Clock||!D32Clock->Proxy.ReadSyncState<FPWGv3D32ClockState>(ENetworkPredictionStateRead::Simulation)||!NP||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32FixedNP"))||NP->GetFixedTickState().Offset!=0||
       !FMath::IsNearlyEqual(NP->GetFixedTickState().FixedStepRealTimeMS,1000.f/60.f,.01f))return false;
    const int32 First=NP->GetFixedTickState().GetNextTimeStep().Frame;
    try{
        if(bJ1){
            if(!Physics){Physics=MakeShared<FPWGv3DynamicWorld>();if(!Physics->PrepareJoint(*this,*GS,First)){Physics.Reset();return false;}}
            if(!Physics->Joint||!Physics->FixtureEpochMatches(*GS)||!Physics->PumpJoint()){Physics.Reset();return false;}
            if(Physics->R4RestoreHead){
                if(!Physics->Clock){
                    if(!Physics->bR4StagePrepared)return true;
                    if(!Physics->Init(*this,*GS,First)){Physics.Reset();return false;}
                }
                if(!Physics->PumpR4Dormant(*GS)){Physics->Joint->stop();return false;}
                return true;
            }
            if(Physics->R3Spec){
                if(!Physics->R3Map)return false;
                if(!Physics->Clock){
                    if(First>=Physics->R3Map->nativeBase()){Physics->Joint->stop();return false;}
                    if(!Physics->bR3StagePrepared)return true;
                    if(!Physics->Init(*this,*GS,Physics->R3Map->nativeBase())){Physics.Reset();return false;}
                }
                if(!Physics->bR3HostWitness&&First>Physics->R3Map->nativeBase()){Physics->Joint->stop();return false;}
                if(!Physics->PumpR3Pair(*GS,First)){Physics->Joint->stop();return false;}
                return true; // explicit dormant path never activates regular startup
            }
            if(Physics->F5Cold&&Physics->Clock){
                if(!Physics->PumpColdReplay(*GS))return false;
                if(Physics->bF5ColdResume&&First>Physics->F5Cold->first+Physics->F5ColdHeadTick){
                    UE_LOG(LogGP020C,Error,TEXT("GP031_F5_RESUME_DENIED reason=missed_archived_boundary actual=%d target=%lld"),First,(long long)(Physics->F5Cold->first+Physics->F5ColdHeadTick));
                    Physics->Joint->stop();return false;
                }
                return true;
            }
            if(Physics->F5&&Physics->Clock){
                // The exact initial permit has been scheduled on the one
                // worker. Only the reserved actual NP callback may release.
                if(!Physics->Clock->healthy()||Physics->Clock->tick()!=0||
                   First>Physics->Clock->nextNative()){Physics->Joint->stop();return false;}
                return true;
            }
            if(!Physics->Joint->initialReady())return true; // accepted asynchronous activation, no NP domain step yet
        }else Physics=MakeShared<FPWGv3DynamicWorld>();
        if(Physics->F5Cold){
            if(!Physics->Init(*this,*GS,int32(Physics->F5Cold->first))){Physics.Reset();return false;}
            UE_LOG(LogGP020C,Display,TEXT("GP031_F5_REPLAY_ORIGIN archived_first=%llu actual_next=%d gameplay=0"),
                (unsigned long long)Physics->F5Cold->first,First);
            return true;
        }
        if(Physics->F5){
            const auto Future=d32::terrain::f5start::reserve(First);
            if(!Future||!Physics->Init(*this,*GS,*Future)){Physics.Reset();return false;}
            UE_LOG(LogGP020C,Display,TEXT("GP031_F5_START_RESERVED native_now=%d native_first=%d epoch=%llu"),
                First,*Future,(unsigned long long)Physics->Epoch);
            // bActive remains false; ordinary pre-admission Mover holds the
            // actual pose. No logical frames, seed or gameplay are minted.
            return true;
        }
        if(!Physics->Init(*this,*GS,First)){Physics.Reset();return false;}
        Physics->Publish(Sequence,BodyCount,ContactCount,Samples);
    }
    catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("GP020D32_INIT %s"),UTF8_TO_TCHAR(E.what()));Physics.Reset();return false;}
    bActive=true;ReadyEpoch=GS->ReadyEpoch;ForceNetUpdate();return true;
#elif PWGV3_WITH_BOX2D
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    const auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
    if(!Requested()||!HasAuthority()||!GM||!GM->IsGateOpen()||!GS||!GS->bFixtureReady||GS->PlayerArray.Num()!=2||bActive||bReference)return false;
    for(const auto& PS:GS->PlayerArray){
        const auto* Pawn=PS?PS->GetPawn():nullptr;
        const auto* M=Pawn?Pawn->FindComponentByClass<UMoverComponent>():nullptr;
        if(!Pawn||!M||!Pawn->HasAuthority()||FMath::Abs(Pawn->GetActorLocation().Y)>.1||
            Pawn->GetActorLocation().X<-1250||Pawn->GetActorLocation().X>-750||M->GetVelocity().Size()>3.)return false;
    }
    Physics=MakeShared<FPWGv3DynamicWorld>();
    if(!Physics->Init()){Physics.Reset();return false;}
    for(const auto& PS:GS->PlayerArray){
        auto* Pawn=PS?PS->GetPawn():nullptr;
        auto* M=Pawn?Pawn->FindComponentByClass<UMoverComponent>():nullptr;
        auto* C=Pawn?Pawn->FindComponentByClass<UCapsuleComponent>():nullptr;
        if(!M||!C||!Physics->Add(Pawn,*M,*C)){Physics.Reset();return false;}
    }
    // Initial shared settling step, before enabling the authoritative seam.
    Physics->Tick(Step,Sequence,StepUs,BacklogMs,BodyCount,ContactCount,Samples);
    bActive=true;ReadyEpoch=GS->ReadyEpoch;ForceNetUpdate();
    UE_LOG(LogGP020C,Display,TEXT("GP020C_ACTIVE epoch=%d world=Box2D_3.1.1 step_hz=60"),ReadyEpoch);
    return true;
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::SpawnNativeReference(){
    auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    if(!NativeOnly()||!HasAuthority()||bActive||!bReference||bSpawnedReference||!GS||!GS->bFixtureReady||GS->ReadyEpoch<=ReadyEpoch)return false;
    auto* Class=LoadClass<AActor>(nullptr,TEXT("/Game/POIKit/Underground/Actors/BP_Pendulum.BP_Pendulum_C"));
    if(!Class)return false;
    FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Native=GetWorld()->SpawnActor<AActor>(Class,FVector(-620,0,500),FRotator::ZeroRotator,Params);
    if(!Native)return false;
    bSpawnedReference=true;
    UE_LOG(LogGP020C,Display,TEXT("GP020C_NATIVE_PENDULUM class=%s actor=%s"),*Native->GetClass()->GetPathName(),*Native->GetName());
    return true;
}
bool APWGv3DynamicPlayground::Resolve(UMoverComponent& M,const FSimulationTickParams& Params,bool bWalking,double MinGroundNormal,A::FResolvedTick& R){
#if PWGV3_WITH_BOX2D32
    if(!bActive||!HasAuthority()||!Physics||!IsInGameThread())return false;
    FPWGv3D32SyncState Seed;try{return Physics->Resolve(M,Params,MinGroundNormal,R,Seed);}catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("GP020D32_RESOLVE %s"),UTF8_TO_TCHAR(E.what()));return false;}
#elif PWGV3_WITH_BOX2D
    if(!bActive||!HasAuthority()||!Physics||Params.TimeStep.bIsResimulating||!IsInGameThread())return false;
    auto* Pawn=Cast<APawn>(M.GetOwner());
    auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
    const auto* S=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    if(!C||!S||!Pawn||!Pawn->HasAuthority())return false;
    const FVector Pos=S->GetLocation_WorldSpace();
    if(Pos.ContainsNaN()||FMath::Abs(Pos.Y)>.1||!Pos.Equals(C->GetComponentLocation(),.1))return false;
    auto* B=Physics->Add(Pawn,M,*C);
    if(!B)return false;
    const FVector Proposed=Params.ProposedMove.LinearVelocity;
    if(Proposed.ContainsNaN())return false;
    B->TargetX=float(Proposed.X*.01);B->MinGround=float(MinGroundNormal);
    B->bDriveIntent=Params.ProposedMove.bHasDirIntent&&FMath::Abs(Params.ProposedMove.DirectionIntent.X)>.01;
    if(B->bGrounded&&!B->bJumpLatched&&Proposed.Z>50.){
        B->Jump=float(Proposed.Z*.01);B->bJumpLatched=true;
        UE_LOG(LogGP020C,Display,TEXT("GP020C_JUMP pawn=%d proposed_z=%.3f"),B->Key,Proposed.Z);
    }
    R.Start=A::ToPlane(Pos);
    R.Move.valid=true;R.Move.center=Cm(b2Body_GetPosition(B->Body));R.Move.velocity=Cm(b2Body_GetLinearVelocity(B->Body));
    R.Move.displacement=R.Move.center-R.Start;R.Move.ground=B->Ground;
    R.Move.count=0; // contacts observed independently through native manifold telemetry
    // Before the initial native step do not fabricate contact data.
    R.AngularVelocity=Params.ProposedMove.AngularVelocityDegrees;
    R.TargetRotation=UMovementUtils::ApplyAngularVelocityToRotator(S->GetOrientation_WorldSpace(),R.AngularVelocity,Params.TimeStep.StepMs*.001).Quaternion();
    R.TargetRotation=FRotationMatrix::MakeFromZX(FVector::UpVector,R.TargetRotation.GetForwardVector()).ToQuat();
    R.bReady=true;return true;
#else
    return false;
#endif
}
void APWGv3DynamicPlayground::UnbindDesignedSPFinalize64(){
    if(auto* M=DesignedFinalizeMover64.Get())
        M->OnPostFinalize.RemoveDynamic(this,&APWGv3DynamicPlayground::OnDesignedSPFinalize64);
    DesignedFinalizeMover64.Reset();
}
void APWGv3DynamicPlayground::ObserveDesignedSPCommit64(UMoverComponent& M,const FMoverSyncState& Actual,int32 NativeFrame){
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!HasAuthority()||!bActive||!Physics||J3ResetBlocked())return;
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    // A peer's ordinary commit must never clear the host's receipt.
    if(!GS||!Physics->DesignedHost77()||Physics->DesignedHost77()->Pawn.Get()!=M.GetOwner())return;
    if(!Physics->StageNativeCommit64(*GS,M,Actual,NativeFrame)){UnbindDesignedSPFinalize64();return;}
    if(DesignedFinalizeMover64.Get()!=&M){
        UnbindDesignedSPFinalize64();DesignedFinalizeMover64=&M;
        M.OnPostFinalize.AddUniqueDynamic(this,&APWGv3DynamicPlayground::OnDesignedSPFinalize64);
    }
#endif
}
void APWGv3DynamicPlayground::OnDesignedSPFinalize64(const FMoverSyncState& SyncState,const FMoverAuxStateContext& AuxState){
#if PWGV3_WITH_BOX2D32
    auto* M=DesignedFinalizeMover64.Get();
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    if(!IsInGameThread()||!HasAuthority()||!bActive||!M||!GS||!Physics||J3ResetBlocked())return;
    Physics->ObserveNativeFinalize64(*GS,*M,SyncState);
#endif
}
bool APWGv3DynamicPlayground::IsDesignedRigActive66()const{
#if PWGV3_WITH_BOX2D32
    return Physics&&Physics->DesignedOwner58&&Physics->DesignedOwner58->active();
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::IsDesignedRigMover77(const UMoverComponent& M)const{
#if PWGV3_WITH_BOX2D32
    return HasAuthority()&&IsDesignedRigActive66()&&Physics->DesignedLease58&&Physics->DesignedLease58->Mover.Get()==&M;
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::PublishDesignedRigOutput66(UMoverComponent& M,const FSimulationTickParams& Params,FMoverTickEndData& Out){
#if PWGV3_WITH_BOX2D32
    return HasAuthority()&&bActive&&Physics&&Physics->PublishDesignedOutput66(M,Params,Out);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::ResolveD32(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,A::FResolvedTick& R,FPWGv3D32SyncState& Seed,bool& HostOnlyLocal,const FMoverSyncState& NativeOutput){
    HostOnlyLocal=false;
    if(J3ResetBlocked())return false;
#if PWGV3_WITH_BOX2D32
    if(!bActive||!HasAuthority()||!Physics||!IsInGameThread())return false;
    try{return Physics->Resolve(M,Params,MinGroundNormal,R,Seed,&HostOnlyLocal,&NativeOutput);}catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("GP020D32_RESOLVE %s"),UTF8_TO_TCHAR(E.what()));return false;}
#else
    return false;
#endif
}
EPWGv3D32PredictResult APWGv3DynamicPlayground::PredictD32(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,const FPWGv3D32SyncState& Prior,A::FResolvedTick& R,FPWGv3D32SyncState& Seed){
    using Result=EPWGv3D32PredictResult;
#if PWGV3_WITH_BOX2D32
    auto* Pawn=Cast<APawn>(M.GetOwner());
    if(!IsInGameThread()||!Pawn||Pawn->GetLocalRole()!=ROLE_AutonomousProxy||!Pawn->IsLocallyControlled()||!Prior.Valid())return Result::Rejected;
    const auto* GS=M.GetWorld()->GetGameState<APWGv3SandboxGameState>();
    if(!GS||!GS->bFixtureReady||(!R3PairLiveRequested()&&int64(GS->ReadyEpoch)+1!=Prior.Epoch))return Result::AwaitAuthority;
    if(Prior.LocalResyncTicks>0&&!Prior.bAuthorityBundle)return Result::AwaitAuthority;
    auto* Owner=Find(M.GetWorld());
    if(!Owner)return Result::AwaitAuthority;
    if(Owner->HasAuthority())return Result::Rejected;
    if(Owner->J3ResetBlocked())return Result::AwaitAuthority;
    try{
        if(J3Requested()){
            if(Prior.ProtocolVersion!=3&&Prior.ProtocolVersion!=5&&Prior.ProtocolVersion!=6&&Prior.ProtocolVersion!=9&&Prior.ProtocolVersion!=10&&Prior.ProtocolVersion!=11)return Result::Rejected;
            if(!Owner->J3Client)return Result::AwaitAuthority;
            return Owner->J3Client->Predict(M,Params,MinGroundNormal,Prior,R,Seed);
        }
        if(Prior.ProtocolVersion!=2)return Result::Rejected;
        if(!Owner->D32Prediction){
            if(!Prior.bAuthorityBundle)return Result::AwaitAuthority;
            Owner->D32Prediction=MakeShared<FPWGv3D32Prediction>();
        }
        auto& Cache=*Owner->D32Prediction;
        // Current fixture has exactly one local AP per world; do not create
        // a second competing predictor. Same-epoch identity transfer needs
        // explicit lifecycle admission; a fresh epoch must come from authority.
        if(Cache.Epoch!=INDEX_NONE){
            if(Prior.Epoch==Cache.Epoch&&Cache.LocalPawn.Get()!=Pawn)return Result::Rejected;
            if(Prior.Epoch<Cache.Epoch||(Prior.Epoch>Cache.Epoch&&!Prior.bAuthorityBundle))return Result::AwaitAuthority;
        }
        const auto Outcome=PredictPersistent32(Cache.Domain,M,Params,MinGroundNormal,Prior,R,Seed);
        if(Outcome==Result::Solved){Cache.LocalPawn=Pawn;Cache.Epoch=Prior.Epoch;}
        return Outcome;
    }catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("GP020D32_PREDICT %s"),UTF8_TO_TCHAR(E.what()));return Result::Rejected;}
#else
    return Result::Rejected;
#endif
}
bool APWGv3DynamicPlayground::AllowsScaledTransferWait(UMoverComponent& M,const FPWGv3D32SyncState& Prior){
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||(Prior.ProtocolVersion!=6&&Prior.ProtocolVersion!=9&&Prior.ProtocolVersion!=10&&Prior.ProtocolVersion!=11)||Prior.Epoch<=0||Prior.OwnId<=0)return false;
    auto* Pawn=Cast<APawn>(M.GetOwner());
    auto* Owner=Find(M.GetWorld());
    if(!Pawn||Pawn->GetLocalRole()!=ROLE_AutonomousProxy||!Pawn->IsLocallyControlled()||
       !Owner||Owner->HasAuthority()||Owner->J3ResetBlocked()||!Owner->J3Client)return false;
    auto& Client=*Owner->J3Client;
    const auto& A=Client.Admission;const auto& Member=A.Recipient==A.First.Player?A.First:A.Second;
    return Client.LocalPawn.Get()==Pawn&&A.Epoch==Prior.Epoch&&Member.Capsule==Prior.OwnId&&
        !Client.PreparedContract&&!Client.ResetId.IsValid()&&Client.CurrentRoster().has_value()&&
        Client.Replica&&Client.Replica->AllowsScaledWait();
#else
    return false;
#endif
}
void APWGv3DynamicPlayground::ObservePreparedAlignedMoverOutput(UMoverComponent& M,const FMoverSyncState& Actual,int32 NativeFrame,bool bResim){
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return;
    if(IsInGameThread()&&!HasAuthority()&&J3Client&&M.GetWorld()==GetWorld())
        J3Client->ObservePreparedAlignedMoverOutput(M,Actual,NativeFrame,bResim);
#endif
}
bool APWGv3DynamicPlayground::IsRetiredJoiningD32Pawn(UMoverComponent& M,const FPWGv3D32SyncState* Prior)const{
#if PWGV3_WITH_BOX2D32
    if(J3ResetBlocked())return false;
    return HasAuthority()&&bActive&&Physics&&Physics->IsRetiredJoiningPawn(M,Prior);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::IsPendingD32Pawn(UMoverComponent& M)const{
#if PWGV3_WITH_BOX2D32
    if(!HasAuthority()||!bActive||!Physics||!Physics->Clock||!Physics->Clock->healthy())return false;
    auto* Pn=Cast<APawn>(M.GetOwner());auto* PS=Pn?Pn->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    auto* C=Pn?Pn->FindComponentByClass<UCapsuleComponent>():nullptr;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
    if(Physics->DeveloperLogin&&Physics->DeveloperLogin->Published()&&Physics->bJ3&&!Physics->bAttached&&
       Physics->J3Members&&Physics->J3Members->phase()==d32::terrain::j3::MembershipPhase::HostOnly)
        return GS&&Physics->J2PendingNativePawn(M,*GS);
#endif
    if(Physics->bAttached&&Physics->J3Members&&Physics->J3Members->phase()==d32::terrain::j3::MembershipPhase::HostOnly)
        return GS&&Physics->AttachedPrepared&&Physics->AttachedPrepared->Candidate.Pawn.Get()==Pn&&
            Physics->AttachedHostContext(*GS)&&Physics->PreparedPawnQuarantined(Physics->AttachedPrepared->Candidate)&&!Physics->IsMember(Pn);
    return Pn&&PS&&GS&&GS->bFixtureReady&&GS->ReadyEpoch==ReadyEpoch&&GS->PlayerArray.Contains(PS)&&PS->GetPawn()==Pn&&Pn->HasAuthority()&&C&&!C->IsSimulatingPhysics()&&!Physics->IsMember(Pn);
#else
    return false;
#endif
}
void APWGv3DynamicPlayground::TickD32Domain(int32 NativeFrame,int32 StepMs){
    if(J3ResetBlocked()){
#if PWGV3_WITH_BOX2D32
        if(HasAuthority()&&(J3ResetPhase==EJ3ResetPhase::ResumeProposed||J3ResetPhase==EJ3ResetPhase::ResumeAgreed||J3ResetPhase==EJ3ResetPhase::ResumeCommitted)){
            const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
            try{
                if(!J3ResetResumePoint.IsSet()||!ResetResumeHostCurrent(J3ResetResumePoint.GetValue(),NativeFrame)||!NP||StepMs!=16||
                   NP->GetFixedTickState().PendingFrame!=NativeFrame||!Physics||!Physics->CheckResetPublication(NativeFrame)){
                    FailJ3Reset(TEXT("native_pair_incomplete"));return;
                }
                if(Physics->bResetPairObserved&&!bJ3ResetResumeSent){
                    const auto& Point=J3ResetResumePoint.GetValue();
                    if(!J3ResetPeer.IsValid()||int64(Point.FirstServerFrame)-NativeFrame<30){FailJ3Reset(TEXT("native_pair_too_late"));return;}
                    bJ3ResetResumeSent=true;J3ResetPeer->ClientJ3ResetPrepareResume(Point);
                    UE_LOG(LogGP020C,Display,TEXT("J3_RESET_NATIVE_PAIR_OBSERVED epoch=%d publish=%d observed=%d id=%s"),
                        Point.Offer.Admission.Epoch,Physics->ResetPublishFrame,NativeFrame-1,*Point.ResetId.ToString());
                }
                if(NativeFrame==J3ResetResumePoint.GetValue().FirstServerFrame){
                    const auto& Point=J3ResetResumePoint.GetValue();
                    if(J3ResetPhase!=EJ3ResetPhase::ResumeCommitted||!Physics->ReleaseResetAuthority(Point,NativeFrame)){
                        FailJ3Reset(TEXT("release_boundary_not_committed"));return;
                    }
                    J3ResetPhase=EJ3ResetPhase::Idle;
                    UE_LOG(LogGP020C,Display,TEXT("J3_RESET_AUTH_RELEASE epoch=%d native=%d id=%s"),Point.Offer.Admission.Epoch,NativeFrame,*Point.ResetId.ToString());
                }
            }catch(...){FailJ3Reset(TEXT("native_pair_exception"));return;}
            if(J3ResetBlocked())return;
        }
        if(HasAuthority()&&J3ResetPhase==EJ3ResetPhase::BootstrapPending){
            const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
            const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
            try{
                if(FPlatformTime::Seconds()>=J3ResetDeadline||!J3ResetRosterCurrent(true)||!NP||!GS||!Physics||
                   !Physics->Clock||!Physics->Clock->attachedPending()||Physics->Clock->tick()!=0||StepMs!=16||
                   NP->GetFixedTickState().Offset!=0||NP->GetFixedTickState().PendingFrame!=NativeFrame||
                   !FMath::IsNearlyEqual(NP->GetFixedTickState().FixedStepRealTimeMS,1000.f/60.f,.01f)||
                   !Physics->StepDomain(*GS,NativeFrame)||Physics->Clock->tick()!=1){FailJ3Reset(TEXT("bootstrap_step"));return;}
                const auto& Used=Physics->Clock->lastUsed();
                const auto Bundle=Physics->Joint->bundle();
                if(Used.size()!=2||!std::all_of(Used.begin(),Used.end(),[](const auto& U){return U.missing&&!U.input.active&&U.input.targetX==0&&U.input.jump==0;})||
                   !Bundle||Bundle->bound->id.content.nextTx!=1){FailJ3Reset(TEXT("bootstrap_not_neutral"));return;}
                J3ResetPhase=EJ3ResetPhase::SnapshotTransfer;
                UE_LOG(LogGP020C,Display,TEXT("J3_RESET_BOOTSTRAP epoch=%d native=%d frame=1 neutral=2"),ReadyEpoch+1,NativeFrame);
            }catch(...){FailJ3Reset(TEXT("bootstrap_exception"));}
        }
#endif
        if(J3ResetBlocked())return;
    }
#if PWGV3_WITH_BOX2D32
    if(!HasAuthority()||!Physics||(Physics->F5Cold&&!Physics->bF5ColdResume))return;
    const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    const double Start=FPlatformTime::Seconds();bool Ok=false;
    bool F5Release=false,F5RecoveredRelease=false;
    try{
        const bool NativeContext=NP&&GS&&GS->bFixtureReady&&StepMs==16&&NP->GetFixedTickState().Offset==0&&
            NP->GetFixedTickState().PendingFrame==NativeFrame&&
            FMath::IsNearlyEqual(NP->GetFixedTickState().FixedStepRealTimeMS,1000.f/60.f,.01f);
        // R4 restore has no gameplay release contract in this scope.
        if(Physics->R4RestoreHead)return;
        if(Physics->R3Spec&&!Physics->bR3NeutralStarted){
            if(!Physics->R3Map||Physics->bR3HostWitness)return;
            if(NativeFrame<Physics->R3Map->nativeBase())return;
            const auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
            if(!NativeContext||!GM||!GM->IsGateOpen()||NativeFrame!=Physics->R3Map->nativeBase()||
               !Physics->R3DormantContext(*GS,NativeFrame)){
                UE_LOG(LogGP020C,Error,TEXT("GP050_R3_DORMANT_DENY native=%d"),NativeFrame);
                if(Physics->Joint)Physics->Joint->stop();
                FPlatformMisc::RequestExitWithStatus(false,43,TEXT("R3Dormant"));return;
            }
            if(!R3PairLiveRequested())return;
            if(!Physics->BeginR3Neutral(*GS,NativeFrame)||!Physics->StepDomain(*GS,NativeFrame)||Physics->Clock->tick()!=1){
                UE_LOG(LogGP020C,Error,TEXT("GP050_R3_NEUTRAL_DENY native=%d"),NativeFrame);
                Physics->Joint->stop();FPlatformMisc::RequestExitWithStatus(false,43,TEXT("R3Neutral"));return;
            }
            bActive=true;ReadyEpoch=GS->ReadyEpoch;ForceNetUpdate();
            UE_LOG(LogGP020C,Display,TEXT("GP050_R3_NEUTRAL_NATIVE_START native=%d frame=1 gameplay=0"),NativeFrame);
            return; // first actual native step, AP alignment and gameplay still closed
        }
        if(!bActive){
            if(!Physics->F5||!Physics->Clock)return;
            const auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
            if(Physics->bF5ColdResume){
                namespace Q=d32::terrain::f5recovered;
                if(!Physics->F5Cold)return;
                const auto D=Q::decision(NativeFrame,Physics->F5Cold->first,Physics->F5ColdHeadTick,Physics->bF5ColdComplete);
                if(D==Q::Decision::Wait)return;
                if(D!=Q::Decision::Release||!NativeContext||!GM||!GM->IsGateOpen()||!Physics->F5RecoveredContext(*GS,NativeFrame)){
                    UE_LOG(LogGP020C,Error,TEXT("GP031_F5_RESUME_DENIED reason=boundary_or_context native=%d"),NativeFrame);
                    if(Physics->Joint)Physics->Joint->stop();
                    FPlatformMisc::RequestExitWithStatus(false,43,TEXT("F5Resume"));return;
                }
                F5RecoveredRelease=true;
            }else{
            const auto Decision=d32::terrain::f5start::atBoundary(NativeFrame,Physics->Clock->nextNative(),
                Physics->Clock->tick(),NativeContext&&GM&&GM->IsGateOpen()&&Physics->Joint&&Physics->Joint->healthy()&&
                Physics->Clock->healthy()&&GS->ReadyEpoch>=0&&uint64_t(GS->ReadyEpoch)+1==Physics->Epoch,
                Physics->Joint&&Physics->Joint->initialStepReady());
            if(Decision==d32::terrain::f5start::Decision::Wait)return;
            if(Decision!=d32::terrain::f5start::Decision::Release||!Physics->F5FreshContext(*GS)){
                UE_LOG(LogGP020C,Error,TEXT("GP031_F5_START_DENIED native=%d reserved=%lld"),NativeFrame,(long long)Physics->Clock->nextNative());
                if(Physics->Joint)Physics->Joint->stop();
                FPlatformMisc::RequestExitWithStatus(false,43,TEXT("F5Start"));return;
            }
            F5Release=true;
            }
        }
        Ok=NativeContext&&(F5Release||F5RecoveredRelease||GS->ReadyEpoch==ReadyEpoch)&&Physics->StepDomain(*GS,NativeFrame);
        if(Ok&&F5RecoveredRelease){
            if(Physics->Clock->tick()!=Physics->F5ColdHeadTick+1){Physics->Joint->stop();Ok=false;}
            else{
                Physics->bF5ColdLive=true;bActive=true;ReadyEpoch=GS->ReadyEpoch;ForceNetUpdate();
                UE_LOG(LogGP020C,Display,TEXT("GP031_F5_RESUME_RELEASE native=%d logical=%llu origin=%lld tx=2 fresh_pair=1"),NativeFrame,(unsigned long long)Physics->Clock->tick(),(long long)Physics->Clock->origin());
            }
        }
        if(Ok&&F5Release){
            if(Physics->Clock->tick()!=1){Physics->Joint->stop();Ok=false;}
            else{
                bActive=true;ReadyEpoch=GS->ReadyEpoch;ForceNetUpdate();
                UE_LOG(LogGP020C,Display,TEXT("GP031_F5_START_RELEASE native=%d logical=1 epoch=%llu"),
                    NativeFrame,(unsigned long long)Physics->Epoch);
            }
        }
    }
    catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("GP020D32_DOMAIN_STEP %s"),UTF8_TO_TCHAR(E.what()));}
    StepUs=float((FPlatformTime::Seconds()-Start)*1e6);
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4CostProbe")))
        UE_LOG(LogGP020C,Display,TEXT("GP020D4_COST phase=domain_step epoch=%d native=%d us=%.3f ok=%d"),GS?GS->ReadyEpoch+1:INDEX_NONE,NativeFrame,StepUs,int32(Ok));
    if(!Ok){UE_LOG(LogGP020C,Error,TEXT("GP020D32_DENY domain_clock_or_ownership native_frame=%d"),NativeFrame);FPlatformMisc::RequestExitWithStatus(false,43,TEXT("GP020D32"));}
#endif
}
void APWGv3DynamicPlayground::Tick(float Dt){
    Super::Tick(Dt);
    if(J3ResetBlocked()){ClearRidePlatform();PumpJ3ResetBarrier();return;}
#if PWGV3_WITH_BOX2D32
    // Read-only independent GT observation, not an actual replication send
    // receipt. Only explicit attached trace; bounded 160 samples/world.
    if(bActive&&J3AttachedRequested()&&IsInGameThread()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3PhaseTrace"))&&
       J3SendTraceSamples<160&&FPlatformTime::Seconds()>=J3SendTraceNext){
        const double Now=FPlatformTime::Seconds();J3SendTraceNext=Now+.25;++J3SendTraceSamples;
        const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
        const auto* Net=GetWorld()->GetNetDriver();
        const auto* T=NP?&NP->GetFixedTickState():nullptr;
        UE_LOG(LogGP020C,Display,TEXT("J3H_NP_TICK sample=%d authority=%d active=%d sequence=%d pending=%d offset=%d confirmed=%d latest_ap=%d latest_sp=%d in_total=%lld out_total=%lld monotonic=%.6f"),
            J3SendTraceSamples,int32(HasAuthority()),int32(bActive),Sequence,T?T->PendingFrame:INDEX_NONE,T?T->Offset:INDEX_NONE,
            T?T->ConfirmedFrame:INDEX_NONE,T?T->Interpolation.LatestRecvFrameAP:INDEX_NONE,T?T->Interpolation.LatestRecvFrameSP:INDEX_NONE,
            Net?(long long)Net->InTotalBytes:-1LL,Net?(long long)Net->OutTotalBytes:-1LL,Now);
        // CP99 read-only readiness observation, const overload only.
        // No debt mutation, force update or serializer invocation.
        const bool bTraceAuthority=HasAuthority();
        const int32 ConnCount=Net?(bTraceAuthority?Net->ClientConnections.Num():(Net->ServerConnection?1:0)):0;
        const UNetConnection* Conn=nullptr;
        if(Net&&ConnCount==1)Conn=bTraceAuthority?Net->ClientConnections[0].Get():Net->ServerConnection.Get();
        UE_LOG(LogGP020C,Display,TEXT("J3H_NP_CONN sample=%d authority=%d count=%d present=%d state=%d ready=%d queued_bits=%lld send_buffer_bits=%lld net_speed=%d"),
            J3SendTraceSamples,int32(bTraceAuthority),ConnCount,int32(Conn!=nullptr),
            Conn?int32(Conn->GetConnectionState()):INDEX_NONE,Conn?int32(Conn->IsNetReady()):INDEX_NONE,
            Conn?(long long)Conn->QueuedBits:-1LL,Conn?(long long)Conn->SendBuffer.GetNumBits():-1LL,
            Conn?Conn->CurrentNetSpeed:INDEX_NONE);
        if(const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>())for(const auto& PS:GS->PlayerArray){
            const auto* Pawn=PS?PS->GetPawn():nullptr;if(!Pawn)continue;
            const auto* M=Pawn->FindComponentByClass<UMoverComponent>();
            auto* L=Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
            auto Observe=[&](const TCHAR* Kind,const FMoverSyncState& Sync){
                const auto* Seed=Sync.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
                FString Types;for(const auto& Item:Sync.SyncStateCollection.GetDataArray()){
                    if(!Types.IsEmpty())Types+=TEXT(",");
                    Types+=Item&&Item->GetScriptStruct()?Item->GetScriptStruct()->GetName():FString(TEXT("null"));
                }
                UE_LOG(LogGP020C,Display,TEXT("J3H_NP_VIEW sample=%d role=%d remote=%d player=%d kind=%s view=%d last=%d count=%d types=%s seed=%d protocol=%d epoch=%d frame=%d own=%d raw=%d"),
                    J3SendTraceSamples,int32(Pawn->GetLocalRole()),int32(Pawn->GetRemoteRole()),PS->GetPlayerId(),Kind,
                    L?L->GetCurrentSimFrame():INDEX_NONE,M?M->GetLastTimeStep().ServerFrame:INDEX_NONE,
                    Sync.SyncStateCollection.GetDataArray().Num(),*Types,int32(Seed!=nullptr),
                    Seed?int32(Seed->ProtocolVersion):INDEX_NONE,Seed?Seed->Epoch:INDEX_NONE,Seed?Seed->Frame:INDEX_NONE,
                    Seed?Seed->OwnId:INDEX_NONE,Seed?Seed->J3Topology.Num():INDEX_NONE);
            };
            if(M)Observe(TEXT("cached"),M->GetSyncState());
            FMoverSyncState Pending,Presentation;
            if(L){
                // Exact reflected UPROPERTY instance, not private offsets
                // or protected getter; cached frame is NOT actual NetSend.
                auto ObserveProxy=[&](const TCHAR* Kind,const TCHAR* Name){
                    const FStructProperty* Prop=FindFProperty<FStructProperty>(L->GetClass(),FName(Name));
                    const bool bTyped=Prop&&Prop->HasAnyPropertyFlags(CPF_Net)&&Prop->Struct==FReplicationProxy::StaticStruct();
                    const auto* Proxy=bTyped?Prop->ContainerPtrToValuePtr<FReplicationProxy>(L):nullptr;
                    UE_LOG(LogGP020C,Display,TEXT("J3H_NP_PROXY sample=%d player=%d role=%d remote=%d kind=%s typed=%d present=%d cached=%d callback=%d sim_proxy=%d"),
                        J3SendTraceSamples,PS->GetPlayerId(),int32(Pawn->GetLocalRole()),int32(Pawn->GetRemoteRole()),Kind,
                        int32(bTyped),int32(Proxy!=nullptr),Proxy?Proxy->GetCachedPendingFrame():INDEX_NONE,
                        Proxy?int32(bool(Proxy->NetSerializeFunc)):INDEX_NONE,Proxy?int32(Proxy->NetSimProxy!=nullptr):INDEX_NONE);
                };
                ObserveProxy(TEXT("ap"),TEXT("ReplicationProxy_Autonomous"));
                ObserveProxy(TEXT("sp"),TEXT("ReplicationProxy_Simulated"));
                if(L->ReadPendingSyncState(Pending))Observe(TEXT("pending"),Pending);
                if(L->ReadPresentationSyncState(Presentation))Observe(TEXT("presentation"),Presentation);
                if(J3SendTraceSamples<=2){
                    for(TFieldIterator<FProperty> It(L->GetClass());It;++It)if(It->HasAnyPropertyFlags(CPF_Net))
                        UE_LOG(LogGP020C,Display,TEXT("J3H_NP_REP_PROPERTY player=%d role=%d property=%s type=%s"),
                            PS->GetPlayerId(),int32(Pawn->GetLocalRole()),*It->GetName(),*It->GetCPPType());
                }
            }
        }
    }
    if(HasAuthority()&&J1Requested()&&!bActive&&Physics&&Physics->Joint){
        if(!Activate()){UE_LOG(LogGP020C,Error,TEXT("J1_DENY initial_owner_or_clock"));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J1"));}return;
    }
    if(!HasAuthority()&&J3Requested()&&J3Client){
        if(!J3Client->Pump()){UE_LOG(LogGP020C,Error,TEXT("J3_CLIENT_CLOSED replica_or_membership"));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J3"));return;}
        J3Client->PresentCatchMontages(this);
    }
    if(HasAuthority()&&bActive&&Physics){
        if(Physics->Joint&&!Physics->AttachedLogout&&!Physics->JointInteractive())for(auto& V:Physics->Pawns){
            // Preserve only the exact original live host's input during the
            // CP26-owned Joining handoff, never the reserved remote's.
            if(V.bLocal&&Physics->AttachedDormant&&Physics->AttachedDormant->PairTag&&
               Physics->AttachedHost()==&V&&Physics->Clock&&Physics->Clock->healthy())continue;
            if(auto* PC=Cast<APlayerController>(V.Controller.Get()))PC->FlushPressedKeys();
        }
        if(Physics->Joint&&!Physics->PumpJoint()){UE_LOG(LogGP020C,Error,TEXT("J1_DENY presentation_or_owner_timeout"));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J1"));return;}
        const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
        const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
        bool Ok=false;try{Ok=GS&&GS->bFixtureReady&&GS->ReadyEpoch==ReadyEpoch&&NP&&Physics->Clock&&Physics->Clock->healthy()&&Physics->Clock->nextNative()==NP->GetFixedTickState().GetNextTimeStep().Frame&&Physics->PumpJ3(*GS);
            if(Ok&&!Physics->AttachedLogout){BacklogMs=NP->GetFixedTickState().UnspentTimeMS;
                const double StartPublish=FPlatformTime::Seconds();Physics->Publish(Sequence,BodyCount,ContactCount,Samples);
                Physics->PresentCatchMontages(this);
                if(!Physics->PresentDesigned70(*this)){UE_LOG(LogGP020C,Error,TEXT("GP020_RIG_SP70_POSE_REFUSED"));Ok=false;}
                if(Ok&&!Physics->PublishRigPose78(RigPose78)){UE_LOG(LogGP020C,Error,TEXT("GP020_RIG_MP78_POSE_REFUSED"));Ok=false;}
                if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4CostProbe")))
                    UE_LOG(LogGP020C,Display,TEXT("GP020D4_COST phase=publish epoch=%d frame=%d us=%.3f"),GS->ReadyEpoch+1,Sequence,(FPlatformTime::Seconds()-StartPublish)*1e6);
            }}
        catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("GP020D32_PUBLISH %s"),UTF8_TO_TCHAR(E.what()));}
        if(!Ok){UE_LOG(LogGP020C,Error,TEXT("GP020D32_DENY domain_frame_or_epoch"));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("GP020D32"));return;}
    }
#elif PWGV3_WITH_BOX2D
    if(HasAuthority()&&bActive&&Physics){
        const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
        if(!GS||!GS->bFixtureReady||GS->ReadyEpoch!=ReadyEpoch){
            UE_LOG(LogGP020C,Error,TEXT("GP020C_DENY fixture_epoch_changed"));
            FPlatformMisc::RequestExitWithStatus(false,43,TEXT("GP020C"));return;
        }
        Physics->Tick(Dt,Sequence,StepUs,BacklogMs,BodyCount,ContactCount,Samples);
    }
#endif
    PresentBeamMesh();
    PresentRidePlatform();
    if(bActive){PresentRigReplica78();Draw();}else ReleaseRigReplica78();
}
void APWGv3DynamicPlayground::PresentBeamMesh(){
#if PWGV3_WITH_BOX2D32
    // Actual authored mesh, local render-only view of the existing
    // independently admitted static owner. Never install UE collision.
    auto Hide=[&](){if(BeamMeshView)BeamMeshView->SetVisibility(false);};
    if(!bActive||!J1Interactive()||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040AuthoredBeam"))){Hide();return;}
    using namespace pwg::field::traversal32::authored;
    const FBeamLane* Lane=nullptr;d32::Key Key{};
    if(HasAuthority()){
        if(!Physics||!Physics->BeamLane||!Physics->NativeObjectContract||Physics->NativeObjectContract->objects.size()!=1){Hide();return;}
        Lane=&*Physics->BeamLane;Key=Physics->NativeObjectContract->objects.front().owner.key;
    }else{
        if(!J3Client||!J3Client->BeamLane||!J3Client->Replica){Hide();return;}
        const auto& Contract=J3Client->Replica->ProfileContract().objects();
        if(!Contract||Contract->objects.size()!=1){Hide();return;}
        Lane=&*J3Client->BeamLane;Key=Contract->objects.front().owner.key;
    }
    const auto Section=Lane->ExactStaticSection();
    const auto* Sample=Samples.FindByPredicate([&](const auto& S){return uint64(S.Id)==Key.id&&uint64(S.WorldEpoch)==Key.epoch&&!S.bPawn&&S.Mass==0;});
    if(!Section||!Sample||!FMath::IsNearlyEqual(double(Sample->Position.X),(Section->MinX+Section->MaxX)/2.,.01)||
       !FMath::IsNearlyEqual(double(Sample->Position.Z),(Section->TopZ+Section->BottomZ)/2.,.01)||
       !FMath::IsNearlyEqual(double(Sample->HalfX),(Section->MaxX-Section->MinX)/2.,.01)||
       !FMath::IsNearlyEqual(double(Sample->HalfZ),(Section->TopZ-Section->BottomZ)/2.,.01)){Hide();return;}
    if(!BeamMeshView){
        auto* Asset=LoadObject<UStaticMesh>(nullptr,TEXT("/AST_ParkourSystem/Meshes/BeamMesh.BeamMesh"));
        if(!Asset)return;
        const auto Bounds=Asset->GetBounds();
        if(Bounds.BoxExtent.X<=0.||Bounds.BoxExtent.Y<=0.||Bounds.BoxExtent.Z<=0.)return;
        auto* View=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        if(!View)return;
        View->SetMobility(EComponentMobility::Movable);
        View->SetStaticMesh(Asset);
        View->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        View->SetGenerateOverlapEvents(false);
        View->SetCanEverAffectNavigation(false);
        View->SetIsReplicated(false);
        // Original authored horizontal lane; exact projected X/Z bounds.
        // Preserve the actual authored 32.5cm transverse collision extent.
        const FVector Scale(double(Sample->HalfX)/Bounds.BoxExtent.X,16.25/Bounds.BoxExtent.Y,double(Sample->HalfZ)/Bounds.BoxExtent.Z);
        const FVector Center(Sample->Position.X,0,Sample->Position.Z);
        View->SetWorldTransform(FTransform(FQuat::Identity,Center-Bounds.Origin*Scale,Scale));
        AddInstanceComponent(View);View->RegisterComponent();
        BeamMeshView=View;
        UE_LOG(LogGP020C,Display,TEXT("GP040_BEAM_MESH role=%s key=%llu asset=%s visible=%d collision=%d center=%s extent=%s"),
            HasAuthority()?TEXT("authority"):TEXT("client"),(unsigned long long)Key.id,*Asset->GetPathName(),
            int32(View->IsRegistered()&&View->IsVisible()),int32(View->GetCollisionEnabled()),*View->Bounds.Origin.ToString(),*View->Bounds.BoxExtent.ToString());
    }
    if(BeamMeshView)BeamMeshView->SetVisibility(true);
#endif
}
void APWGv3DynamicPlayground::ClearRidePlatform(){
    if(RidePlatformView)RidePlatformView->SetVisibility(false);
    RideViewport.Reset();RideVisualEpoch=0;RideVisualFrame=0;
}
void APWGv3DynamicPlayground::PresentRidePlatform(){
#if PWGV3_WITH_BOX2D32
    using Shape=d32::topology::Shape;
    using Contract=d32::terrain::j3::ObjectAdmission;
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040MovingPlatform")))return;
    auto Hide=[&](){if(RidePlatformView)RidePlatformView->SetVisibility(false);if(RideViewport)RideViewport->Pump(nullptr,nullptr,RideVisualEpoch,0,FVector::ZeroVector,false,false,false);};
    if(!bActive||!J1Interactive()||TraversalNPProtocolRequested()!=10){Hide();return;}
    const Contract* AdmissionContract=nullptr;d32::Pose Pose{};uint64 Epoch=0,Frame=0;
    APawn* Rider=nullptr;bool Riding=false,Neutral=false,Matched=false;
    FVector RiderRoot=FVector::ZeroVector;
    if(HasAuthority()){
        if(!Physics||!Physics->NativeObjectContract||!Physics->Solver||!Physics->Session||!Physics->Clock||
           !Physics->Clock->healthy()||!Physics->Solver->healthy()||Physics->Session->tick()!=Physics->Clock->tick()){Hide();return;}
        AdmissionContract=&*Physics->NativeObjectContract;
        Epoch=Physics->Epoch;Frame=Physics->Session->tick();
        if(AdmissionContract->objects.size()!=1||AdmissionContract->objects.front().owner.shape!=Shape::RidePlatform||
           !Physics->Solver->bindingValid(AdmissionContract->objects.front().owner.key)){Hide();return;}
        const auto Key=AdmissionContract->objects.front().owner.key;
        Pose=Physics->Solver->pose(Key);
        // Actual remote rider for the AP-origin fixture. Capture only an
        // independently committed authority pawn; mesh itself is not gated by rider.
        for(const auto& V:Physics->Pawns)if(!V.bLocal&&V.Pawn.IsValid()&&Physics->J3NativeMatches(V)&&
            V.CommittedFrame>0&&uint64(V.CommittedFrame)==Frame){
            Rider=V.Pawn.Get();const auto R=Physics->Solver->pose(V.Key);
            RiderRoot=FVector(R.p.x,0,R.p.z);
            Riding=Physics->Solver->ground(V.Key).support==Key;Neutral=!V.LastApplied.active;
            Matched=Rider->GetActorLocation().Equals(RiderRoot,.1);
            break;
        }
    }else{
        if(!J3Client||!J3Client->Replica||!J3Client->Interactive()){Hide();return;}
        const auto R=J3Client->CurrentRoster();
        auto& Replica=*J3Client->Replica;const auto Closure=Replica.TraversalClosure();
        const auto& Objects=Replica.ProfileContract().objects();
        auto* PC=J3Client->Owner.Get();Rider=PC?PC->GetPawn():nullptr;
        auto* PS=Rider?Rider->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
        auto* L=Rider?Rider->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        FMoverSyncState Presentation;
        if(!R||!Closure||!Objects||!PC||!PS||!Rider->IsLocallyControlled()||Rider->GetLocalRole()!=ROLE_AutonomousProxy||
           !L||!L->ReadPresentationSyncState(Presentation)){Hide();return;}
        const auto* NP=Presentation.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto* Root=Presentation.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* Carry=Presentation.SyncStateCollection.FindDataByType<FPWGv3PlanarSyncState>();
        if(!NP||!Root||NP->ProtocolVersion!=10||NP->Epoch!=J3Client->Admission.Epoch||NP->LocalResyncTicks||
           NP->Frame<=0||NP->OwnId<=0){Hide();return;}
        // Decode the actual native presentation receipt, never the latest
        // replicated sample or a guessed trajectory. Existing admission,
        // closure, owner and NP syntax validation are reused in full.
        const auto Mode=d32::terrain::j3::npTraversal(10);
        auto Packet=d32::wire::decode(std::span<const uint8_t>(NP->J3Topology.GetData(),size_t(NP->J3Topology.Num())),
            d32::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled,Mode,
            [this](const d32::wire::GeometryStamp& G,const d32::topology::Member& M,uint64_t Tick,const d32::wire::ActionStamp& A){
                return J3Client->TraversalDependencies->current->resolve(G,M,Tick,A);
            });
        if(!Packet||!Closure->matches(*Packet)||!Objects->descriptor(*Packet,*R,uint64(PS->GetPlayerId()))||
           !d32::terrain::j3::npSyntax(*Packet,{NP->Epoch,NP->Frame,NP->Revision,NP->GeometryRevision,NP->NativeOrigin,NP->OwnId,NP->bAuthorityBundle},
                d32::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled,Mode)||
           Packet->seed.ownPlayer!=uint64(PS->GetPlayerId())||Objects->objects.size()!=1){Hide();return;}
        AdmissionContract=Objects.get();Epoch=Packet->seed.epoch;Frame=Packet->seed.frame;
        const auto Key=AdmissionContract->objects.front().owner.key;
        const auto Body=std::find_if(Packet->seed.bodies.begin(),Packet->seed.bodies.end(),[&](const auto& B){return B.key==Key;});
        const auto Member=std::find_if(Packet->seed.members.begin(),Packet->seed.members.end(),[&](const auto& M){
            return M.player==uint64(PS->GetPlayerId())&&M.generation==uint64(PS->PawnEpoch)&&M.capsule.id==uint64(NP->OwnId);});
        if(Body==Packet->seed.bodies.end()||Body->shape!=Shape::RidePlatform||Member==Packet->seed.members.end()){Hide();return;}
        Pose=Body->pose;RiderRoot=Root->GetLocation_WorldSpace();
        Riding=Carry&&Carry->SupportId==int64(Key.id)&&Carry->SupportRevision==NP->Revision;
        Neutral=!Member->last.active;
        Matched=Rider->GetActorLocation().Equals(RiderRoot,.1);
    }
    if(!AdmissionContract||!AdmissionContract->valid()||AdmissionContract->domainEpoch!=Epoch||!Frame||Frame>MAX_int32||
       AdmissionContract->objects.size()!=1||AdmissionContract->objects.front().owner.key.id!=3||
       AdmissionContract->objects.front().owner.shape!=Shape::RidePlatform||!d32::ride32::poseValid(Pose.p,Pose.v)||
       Pose.angle!=0||Pose.omega!=0){Hide();return;}
    const auto Half=AdmissionContract->objects.front().body.half;
    const FVector Center(Pose.p.x,0,Pose.p.z);
    const FVector Extent(Half.x,30.,Half.z); // independent 60cm visual depth, planar physics unchanged
    if(!RidePlatformView){
        auto* Asset=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
        if(!Asset){Hide();return;}
        const auto B=Asset->GetBounds();
        if(B.BoxExtent.X<=0||B.BoxExtent.Y<=0||B.BoxExtent.Z<=0){Hide();return;}
        auto* V=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        if(!V){Hide();return;}
        V->SetMobility(EComponentMobility::Movable);V->SetStaticMesh(Asset);
        V->SetCollisionEnabled(ECollisionEnabled::NoCollision);V->SetGenerateOverlapEvents(false);
        V->SetCanEverAffectNavigation(false);V->SetIsReplicated(false);
        AddInstanceComponent(V);V->RegisterComponent();RidePlatformView=V;
    }
    const auto B=RidePlatformView->GetStaticMesh()->GetBounds();
    const FVector Scale=Extent/B.BoxExtent;
    RidePlatformView->SetWorldTransform(FTransform(FQuat::Identity,Center-B.Origin*Scale,Scale));
    RidePlatformView->SetVisibility(true);
    if(!RidePlatformView->Bounds.Origin.Equals(Center,.01)||!RidePlatformView->Bounds.BoxExtent.Equals(Extent,.01)||
       RidePlatformView->GetCollisionEnabled()!=ECollisionEnabled::NoCollision){Hide();return;}
    const int32 F=int32(Frame),E=int32(Epoch);
    if(E!=RideVisualEpoch||F<RideVisualFrame||F>=RideVisualFrame+15){
        UE_LOG(LogGP020C,Display,TEXT("GP040_RIDE_VIEW role=%s epoch=%d frame=%d replicated_frame=%d key=3 center=%s extent=%s collision=%d riding=%d neutral=%d matched=%d root=%s"),
            HasAuthority()?TEXT("host"):TEXT("AP"),E,F,Sequence,*Center.ToString(),*Extent.ToString(),
            int32(RidePlatformView->GetCollisionEnabled()),int32(Riding),int32(Neutral),int32(Matched),*RiderRoot.ToString());
        RideVisualEpoch=E;RideVisualFrame=F;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040PlatformCapture"))){
        if(!RideViewport)RideViewport=MakeShared<FGP040RideViewport>();
        RideViewport->Pump(RidePlatformView,Rider,E,F,Center,Riding,Neutral,Matched);
    }
#endif
}
void APWGv3DynamicPlayground::Draw() const{
#if PWGV3_WITH_BOX2D32
    if(HasAuthority()&&Physics)Physics->DrawDesigned66(GetWorld());
#endif
    // Rendering only, using authoritative samples. No UE collision components.
    for(const auto& S:Samples){
        if(S.bPawn||(S.Id==3&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040MovingPlatform"))))continue;
#if PWGV3_WITH_BOX2D32
        if(S.Id==4&&PWGv3AstBodyQuery32::HasBody4Visual(*this,{uint64(S.WorldEpoch),uint64(S.Id)}))continue;
#endif
        FVector P=S.Position;P.Y=-70;
        const float C=FMath::Cos(S.Angle),Q=FMath::Sin(S.Angle);
        auto At=[&](float X,float Z){return P+FVector(C*X-Q*Z,0,Q*X+C*Z);};
        const FColor Color=S.bBall?FColor::Yellow:FColor::Orange;
        if(S.bBall){
            for(int32 I=0;I<24;++I){
                const float A=2*PI*I/24,B=2*PI*(I+1)/24;
                DrawDebugLine(GetWorld(),At(S.HalfX*FMath::Cos(A),S.HalfX*FMath::Sin(A)),At(S.HalfX*FMath::Cos(B),S.HalfX*FMath::Sin(B)),Color,false,.05f,0,4.f);
            }
            DrawDebugLine(GetWorld(),P,At(S.HalfX,0),FColor::White,false,.05f,0,4.f);
        }else{
            const FVector Corners[]={At(-S.HalfX,-S.HalfZ),At(S.HalfX,-S.HalfZ),At(S.HalfX,S.HalfZ),At(-S.HalfX,S.HalfZ)};
            for(int32 I=0;I<4;++I)DrawDebugLine(GetWorld(),Corners[I],Corners[(I+1)%4],Color,false,.05f,0,5.f);
            DrawDebugLine(GetWorld(),Corners[0],Corners[2],Color,false,.05f,0,3.f);
        }
    }
}
void APWGv3DynamicPlayground::Observe(FJsonObject& State) const{
    auto J=MakeShared<FJsonObject>();J->SetBoolField(TEXT("active"),bActive);J->SetBoolField(TEXT("authority"),HasAuthority());J->SetBoolField(TEXT("native_reference"),bReference);
    J->SetNumberField(TEXT("sequence"),Sequence);J->SetNumberField(TEXT("step_us"),StepUs);J->SetNumberField(TEXT("backlog_ms"),BacklogMs);
    J->SetNumberField(TEXT("bodies"),BodyCount);J->SetNumberField(TEXT("contacts"),ContactCount);
    TArray<TSharedPtr<FJsonValue>> Rows;
    for(const auto& S:Samples){
        auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("id"),S.Id);
        R->SetNumberField(TEXT("x"),S.Position.X);R->SetNumberField(TEXT("y"),S.Position.Y);R->SetNumberField(TEXT("z"),S.Position.Z);
        R->SetNumberField(TEXT("vx"),S.Velocity.X);R->SetNumberField(TEXT("vz"),S.Velocity.Z);
        R->SetNumberField(TEXT("angle_rad"),S.Angle);R->SetNumberField(TEXT("omega"),S.AngularVelocity);
        R->SetNumberField(TEXT("contacts"),S.Contacts);R->SetNumberField(TEXT("impulse_ns"),S.Impulse);R->SetNumberField(TEXT("mass_kg"),S.Mass);
        R->SetNumberField(TEXT("snapshot_sequence"),S.SnapshotSequence);R->SetBoolField(TEXT("pawn"),S.bPawn);
        R->SetNumberField(TEXT("player_id"),S.PlayerId);R->SetNumberField(TEXT("world_frame"),S.WorldFrame);R->SetNumberField(TEXT("world_epoch"),S.WorldEpoch);R->SetNumberField(TEXT("world_revision"),S.WorldRevision);
        R->SetNumberField(TEXT("peak_force_n"),S.PeakForceN);R->SetNumberField(TEXT("peak_budget_n"),S.PeakBudgetN);R->SetNumberField(TEXT("peak_speed_cmps"),S.PeakSpeedCm);R->SetNumberField(TEXT("support_id"),S.SupportId);R->SetNumberField(TEXT("committed_world_frame"),S.CommittedWorldFrame);R->SetNumberField(TEXT("native_frame"),S.NativeFrame);R->SetNumberField(TEXT("committed_x"),S.CommittedPosition.X);R->SetNumberField(TEXT("committed_z"),S.CommittedPosition.Z);
        R->SetNumberField(TEXT("min_separation_m"),S.MinSeparation);R->SetNumberField(TEXT("joint_error_cm"),S.JointErrorCm);R->SetNumberField(TEXT("constraint_force_n"),S.ConstraintForceN);
        R->SetNumberField(TEXT("drive_ns"),S.DriveApplied);R->SetNumberField(TEXT("drive_budget_ns"),S.DriveBudget);R->SetNumberField(TEXT("pre_vx_mps"),S.PreVx);R->SetNumberField(TEXT("after_motor_vx_mps"),S.AfterMotorVx);R->SetNumberField(TEXT("target_x_mps"),S.TargetX);R->SetBoolField(TEXT("drive_intent"),S.bDriveIntent);
        Rows.Add(MakeShared<FJsonValueObject>(R));
    }
    J->SetArrayField(TEXT("objects"),Rows);
#if PWGV3_WITH_BOX2D32
    // Actual peer-local roots: not the replicated solver sample. Record frame/age
    // separately; do not call this a same-frame client prediction error.
    TArray<TSharedPtr<FJsonValue>> Roots;
    const bool bDiag=FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32Diagnostics"));
    if(bDiag){
        J->SetStringField(TEXT("np_observation_utc"),FDateTime::UtcNow().ToIso8601());
        J->SetNumberField(TEXT("np_observation_monotonic_s"),FPlatformTime::Seconds());
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4CostProbe")))
            if(const auto* Net=GetWorld()->GetNetDriver()){
                J->SetNumberField(TEXT("net_in_total_bytes"),Net->InTotalBytes);
                J->SetNumberField(TEXT("net_out_total_bytes"),Net->OutTotalBytes);
            }
        if(const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>()){
            const auto& T=NP->GetFixedTickState();const auto& I=T.Interpolation;
            auto N=MakeShared<FJsonObject>();
            N->SetNumberField(TEXT("pending_local_frame"),T.PendingFrame);
            N->SetNumberField(TEXT("server_frame_offset"),T.Offset);
            N->SetNumberField(TEXT("confirmed_local_frame"),T.ConfirmedFrame);
            N->SetNumberField(TEXT("step_ms"),T.FixedStepMS);
            N->SetNumberField(TEXT("step_real_ms"),T.FixedStepRealTimeMS);
            N->SetNumberField(TEXT("interp_to_frame"),I.ToFrame);
            N->SetNumberField(TEXT("interp_pct"),I.PCT);
            N->SetNumberField(TEXT("interp_time_ms"),I.InterpolatedTimeMS);
            N->SetNumberField(TEXT("latest_recv_ap_global_frame"),I.LatestRecvFrameAP);
            N->SetNumberField(TEXT("latest_recv_sp_global_frame"),I.LatestRecvFrameSP);
            N->SetNumberField(TEXT("configured_buffer_ms"),NP->GetSettings().FixedTickInterpolationBufferedMS);
            N->SetNumberField(TEXT("configured_sim_proxy_lod"),int32(NP->GetSettings().SimulatedProxyNetworkLOD));
            J->SetObjectField(TEXT("np_global"),N);
        }
    }
    if(const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>())for(const auto& PS:GS->PlayerArray){
        const auto* Pawn=PS?PS->GetPawn():nullptr;if(!Pawn)continue;
        const auto* M=Pawn->FindComponentByClass<UMoverComponent>();
        auto O=MakeShared<FJsonObject>();const FVector P=Pawn->GetActorLocation(),V=M?M->GetVelocity():Pawn->GetVelocity();
        O->SetNumberField(TEXT("player_id"),PS->GetPlayerId());O->SetNumberField(TEXT("role"),int32(Pawn->GetLocalRole()));
        O->SetNumberField(TEXT("x"),P.X);O->SetNumberField(TEXT("y"),P.Y);O->SetNumberField(TEXT("z"),P.Z);O->SetNumberField(TEXT("vx"),V.X);O->SetNumberField(TEXT("vz"),V.Z);
        O->SetNumberField(TEXT("observed_rep_sequence"),Sequence);O->SetNumberField(TEXT("local_world_s"),GetWorld()->GetTimeSeconds());O->SetNumberField(TEXT("server_clock_s"),GS->GetServerWorldTimeSeconds());
        if(bDiag){
            O->SetNumberField(TEXT("playerstate_ping_ms"),PS->GetPingInMilliseconds());
            auto PutPose=[&](const TCHAR* Name,const FMoverSyncState& Sync){
                auto N=MakeShared<FJsonObject>();
                if(const auto* S=Sync.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>()){
                    const FVector Q=S->GetLocation_WorldSpace();
                    N->SetNumberField(TEXT("x"),Q.X);N->SetNumberField(TEXT("y"),Q.Y);N->SetNumberField(TEXT("z"),Q.Z);
                }
                if(const auto* Seed=Sync.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>()){
                    N->SetNumberField(TEXT("seed_epoch"),Seed->Epoch);N->SetNumberField(TEXT("seed_world_frame"),Seed->Frame);
                    N->SetNumberField(TEXT("seed_own_id"),Seed->OwnId);N->SetNumberField(TEXT("seed_body_count"),Seed->Bodies.Num());
                }
                O->SetObjectField(Name,N);
            };
            if(M){
                PutPose(TEXT("mover_cached_sync"),M->GetSyncState());
                O->SetNumberField(TEXT("mover_last_tick_frame"),M->GetLastTimeStep().ServerFrame);
                if(const auto* C=M->GetUpdatedComponent()){
                    const FVector Q=C->GetComponentLocation();
                    O->SetNumberField(TEXT("updated_x"),Q.X);O->SetNumberField(TEXT("updated_y"),Q.Y);O->SetNumberField(TEXT("updated_z"),Q.Z);
                }
                if(const auto* C=M->GetPrimaryVisualComponent()){
                    const FVector Q=C->GetComponentLocation();
                    O->SetNumberField(TEXT("visual_x"),Q.X);O->SetNumberField(TEXT("visual_y"),Q.Y);O->SetNumberField(TEXT("visual_z"),Q.Z);
                }
            }
            if(auto* L=Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>()){
                O->SetNumberField(TEXT("np_view_frame"),L->GetCurrentSimFrame());
                O->SetNumberField(TEXT("np_view_time_ms"),L->GetCurrentSimTimeMs());
                FMoverSyncState Pending,Presentation;
                if(L->ReadPendingSyncState(Pending))PutPose(TEXT("np_pending_sync"),Pending);
                if(L->ReadPresentationSyncState(Presentation))PutPose(TEXT("np_presentation_sync"),Presentation);
            }
        }
        Roots.Add(MakeShared<FJsonValueObject>(O));
    }
    J->SetArrayField(TEXT("actual_roots"),Roots);
#endif
    State.SetObjectField(TEXT("dynamic2d"),J);
    if(bReference){
        for(TActorIterator<AActor> It(GetWorld());It;++It){
            if(It->GetClass()->GetPathName()!=TEXT("/Game/POIKit/Underground/Actors/BP_Pendulum.BP_Pendulum_C"))continue;
            auto Ref=MakeShared<FJsonObject>();Ref->SetStringField(TEXT("class"),It->GetClass()->GetPathName());
            const FVector Anchor=It->GetActorLocation();
            const auto* Prop=FindFProperty<FObjectPropertyBase>(It->GetClass(),TEXT("Payload"));
            auto* Payload=Prop?Cast<AActor>(Prop->GetObjectPropertyValue_InContainer(*It)):nullptr;
            const auto* Body=Payload?Cast<UPrimitiveComponent>(Payload->GetRootComponent()):nullptr;
            auto Vec=[](FVector V){auto O=MakeShared<FJsonObject>();O->SetNumberField(TEXT("x"),V.X);O->SetNumberField(TEXT("y"),V.Y);O->SetNumberField(TEXT("z"),V.Z);return O;};
            Ref->SetObjectField(TEXT("anchor"),Vec(Anchor));
            if(Body){Ref->SetObjectField(TEXT("payload"),Vec(Body->GetComponentLocation()));Ref->SetObjectField(TEXT("payload_v"),Vec(Body->GetPhysicsLinearVelocity()));Ref->SetBoolField(TEXT("payload_sim"),Body->IsSimulatingPhysics());Ref->SetStringField(TEXT("payload_class"),Payload->GetClass()->GetPathName());}
            TArray<UStaticMeshComponent*> Meshes;It->GetComponents(Meshes);
            for(const auto* M:Meshes)if(M->GetFName()==TEXT("PhysicsRod")){
                Ref->SetObjectField(TEXT("rod"),Vec(M->GetComponentLocation()));Ref->SetNumberField(TEXT("rod_anchor_cm"),FVector::Dist(Anchor,M->GetComponentLocation()));Ref->SetBoolField(TEXT("rod_sim"),M->IsSimulatingPhysics());
            }
            TArray<UPhysicsConstraintComponent*> Joints;It->GetComponents(Joints);
            Ref->SetNumberField(TEXT("constraints"),Joints.Num());
            State.SetObjectField(TEXT("native_pendulum"),Ref);break;
        }
    }
}
void APWGv3DynamicPlayground::EndPlay(const EEndPlayReason::Type Reason){
    ClearRidePlatform();
    ReleaseRigReplica78();
    UnbindDesignedSPFinalize64();
#if PWGV3_WITH_BOX2D32
    if(D32LogoutHandle.IsValid())FGameModeEvents::OnGameModeLogoutEvent().Remove(D32LogoutHandle);
    if(J2PostFlushHandle.IsValid())FWorldDelegates::OnWorldTickEnd.Remove(J2PostFlushHandle);
    if(D32Clock){D32Clock->Owner=nullptr;D32Clock->Proxy.EndPlay();D32Clock.Reset();}
    J3Client.Reset();D32Prediction.Reset();
#endif
    Physics.Reset();Super::EndPlay(Reason);
}
void APWGv3DynamicPlayground::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(APWGv3DynamicPlayground,bActive);DOREPLIFETIME(APWGv3DynamicPlayground,bReference);DOREPLIFETIME(APWGv3DynamicPlayground,Sequence);
    DOREPLIFETIME(APWGv3DynamicPlayground,Samples);DOREPLIFETIME(APWGv3DynamicPlayground,RigPose78);DOREPLIFETIME(APWGv3DynamicPlayground,StepUs);
    DOREPLIFETIME(APWGv3DynamicPlayground,BacklogMs);DOREPLIFETIME(APWGv3DynamicPlayground,BodyCount);
    DOREPLIFETIME(APWGv3DynamicPlayground,ContactCount);DOREPLIFETIME(APWGv3DynamicPlayground,ReadyEpoch);
}

#if PWGV3_WITH_BOX2D32 && WITH_DEV_AUTOMATION_TESTS
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/Package.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040RetainedGripVisualPublication,"PWGv3.GP040.C13.RetainedGripVisualPublication",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040RetainedGripVisualPublication::RunTest(const FString&){
    namespace T=pwg::traversal;
    TStrongObjectPtr<USkeleton> Skeleton(NewObject<USkeleton>());
    TStrongObjectPtr<USkeletalMesh> MeshAsset(NewObject<USkeletalMesh>());
    MeshAsset->SetSkeleton(Skeleton.Get());
    {
        FReferenceSkeletonModifier Bones(MeshAsset->GetRefSkeleton(),Skeleton.Get());
        Bones.Add(FMeshBoneInfo(TEXT("root"),TEXT("root"),INDEX_NONE),FTransform::Identity);
    }
    if(!TestTrue(TEXT("Compatible transient skeleton"),Skeleton->MergeAllBonesToBoneTree(MeshAsset.Get(),false)))return false;
    TStrongObjectPtr<USkeletalMeshComponent> Mesh(NewObject<USkeletalMeshComponent>());
    Mesh->SetSkeletalMesh(MeshAsset.Get(),false);
    TStrongObjectPtr<UAnimInstance> Anim(NewObject<UAnimInstance>(Mesh.Get()));
    Anim->InitializeAnimation();
    auto* Package=CreatePackage(TEXT("/Temp/GP040RetainedGripVisualPublication"));
    Package->SetPackageFlags(PKG_Cooked);
    TStrongObjectPtr<UAnimMontage> Asset(NewObject<UAnimMontage>(Package,NAME_None,RF_Transient));
    Asset->SetSkeleton(Skeleton.Get());Asset->SetCompositeLength(2.f);
    Asset->SlotAnimTracks.Reset();FSlotAnimationTrack Slot;Slot.SlotName=TEXT("DefaultSlot");Asset->SlotAnimTracks.Add(Slot);
    T::ClipSample Clip;Clip.scope={17,9,1,1};Clip.action=7;Clip.asset=94;Clip.assetRevision=1;Clip.section=1;
    Clip.simTick=100;Clip.length=2.;Clip.position=1.;
    pwg::j1::ActivationId Old{},Current{};Old.content.nextTx=1;Current.content.nextTx=2;
    Old.content.geometryRevision=1;Current.content.geometryRevision=2;Old.activationTick=1;Current.activationTick=100;
    FCatchMontageConsumer Consumer;
    T::ClipUpdate Update;
    if(!TestTrue(TEXT("Actual native montage published"),Consumer.Montage.Publish(Anim.Get(),Asset.Get(),1,Clip,T::SampleKind::Correction,1.f,Update)==T::EClipPublish::Published))return false;
    Consumer.bVisible=true;Consumer.NativeVisual.bValid=true;Consumer.NativeVisual.IKWeight=1.f;
    Consumer.VisualAnchor=T::Anchor{80,250,0,1,0,0};
    Consumer.VisualActivation=Old;Consumer.VisualSequence=Consumer.LastSequence=Clip.action;Consumer.LastFrame=Clip.simTick;
    auto Matches=[&](const pwg::j1::ActivationId& B,const T::ClipSample& C){return Consumer.MatchesPublishedNativeGrip(B,C,Anim.Get(),Asset.Get());};
    TestFalse(TEXT("Pre-CAS anchor cannot be read on new activation"),Matches(Current,Clip));
    Consumer.VisualActivation=Current;
    TestTrue(TEXT("Exact current publication and new activation"),Matches(Current,Clip));
    auto Wrong=Clip;++Wrong.simTick;TestFalse(TEXT("New tick without publication"),Matches(Current,Wrong));
    Wrong=Clip;Wrong.position=.75;TestFalse(TEXT("Same-frame corrected position not current"),Matches(Current,Wrong));
    Wrong=Clip;++Wrong.action;TestFalse(TEXT("Different action cannot inherit IK"),Matches(Current,Wrong));
    Wrong=Clip;++Wrong.scope.pawnEpoch;TestFalse(TEXT("Different pawn incarnation cannot inherit IK"),Matches(Current,Wrong));
    Consumer.NativeVisual={};TestFalse(TEXT("Busy publication clears validity before return"),Matches(Current,Clip));
    Consumer.NativeVisual.bValid=true;Consumer.VisualAnchor.reset();TestFalse(TEXT("Missing anchor cannot publish IK"),Matches(Current,Clip));
    Consumer.VisualAnchor=T::Anchor{80,250,0,1,0,0};--Consumer.LastSequence;TestFalse(TEXT("Wrong visible sequence"),Matches(Current,Clip));++Consumer.LastSequence;
    Clip.position=.75;
    TestTrue(TEXT("Corrected same-tick native publication"),Consumer.Montage.Publish(Anim.Get(),Asset.Get(),2,Clip,T::SampleKind::Correction,1.f,Update)==T::EClipPublish::Published);
    TestTrue(TEXT("Current correction exposed without new gameplay"),Matches(Current,Clip));
    Anim->UninitializeAnimation();Anim->InitializeAnimation();
    TestFalse(TEXT("Reinitialized actual AnimInstance no longer matches"),Matches(Current,Clip));
    TestTrue(TEXT("Reinitialized owner corrected"),Consumer.Montage.Publish(Anim.Get(),Asset.Get(),3,Clip,T::SampleKind::Correction,1.f,Update)==T::EClipPublish::Published);
    TestTrue(TEXT("Current reinit publication"),Matches(Current,Clip));
    Consumer.Clear();
    TestFalse(TEXT("Cleared publication unavailable"),Matches(Current,Clip));
    TestEqual(TEXT("Owned montage removed"),Anim->MontageInstances.Num(),0);
    return true;
}
#endif

#if PWGV3_WITH_BOX2D32 && WITH_DEV_AUTOMATION_TESTS
#include "GameFramework/DefaultPawn.h"
// Local consumer regression only: no installed fake Visual hook and no
// gameplay/AnimBP field writes. Native owner/linked pose acceptance is separate.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040FirstNativeVisualOwnership,"PWGv3.GP040.C03.FirstNativeVisualOwnership",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040FirstNativeVisualOwnership::RunTest(const FString&){
    namespace T=pwg::traversal;
    const bool bNativeVisual=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstVisual"));
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Isolated world"),World))return false;
    FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Pawn=World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(),FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    auto* Other=World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(),FVector(100,0,0),FRotator::ZeroRotator,Spawn);
    if(!Pawn||!Other){AddError(TEXT("Transient pawn spawn failed"));World->DestroyWorld(false);return false;}
    {
        FCatchMontageConsumer Consumer;
        TArray<T::FNativeAstCatchDefinition> EmptyCatalogue;
        Consumer.Present(*Pawn,std::nullopt,EmptyCatalogue,nullptr);
        TestNull(TEXT("Idle never claims native presentation"),Consumer.VisualPawn.Get());
        std::optional<T::ActionState> Active{T::ActionState{}};
        Active->ticket.active=true;Active->suspended=false;Active->clip.phase=T::ClipPhase::Playing;
        Active->ticket.plan.targets[0].source=T::Source::Terrain;
        // First presentation has no usable montage or mesh: actual refusal path.
        Consumer.Present(*Pawn,Active,EmptyCatalogue,nullptr);
        TestTrue(TEXT("First refusal binds owner only in native mode"),Consumer.VisualPawn.Get()==(bNativeVisual?Pawn:nullptr));
        TestFalse(TEXT("Refused publication never fabricates IK"),Consumer.NativeVisual.bValid);
        TestFalse(TEXT("Refused publication has no visible montage"),Consumer.bVisible);
        Consumer.Present(*Pawn,std::nullopt,EmptyCatalogue,nullptr);
        TestTrue(TEXT("Release retains explicit cleared native sample; opt-out stays unowned"),Consumer.VisualPawn.Get()==(bNativeVisual?Pawn:nullptr)&&!Consumer.NativeVisual.bValid);
        Active->suspended=true;
        Consumer.Present(*Other,Active,EmptyCatalogue,nullptr);
        TestTrue(TEXT("Replacement cannot retain old pawn; opt-out stays unowned"),Consumer.VisualPawn.Get()==(bNativeVisual?Other:nullptr)&&!Consumer.NativeVisual.bValid);
        TestFalse(TEXT("Replacement leaves no stale anchor"),Consumer.VisualAnchor.has_value());
    }
    World->DestroyWorld(false);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040NativeVisualTerrainKey,"PWGv3.GP040.C03.NativeVisualTerrainKey",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040NativeVisualTerrainKey::RunTest(const FString&){
    namespace T=pwg::traversal;
    FCatchMontageConsumer Consumer;
    T::Ref Ref{T::Source::Terrain,1,2,3,4,0.};
    T::TerrainTargetDescriptor Desc{};
    Desc.activation.activationTick=10;Desc.feature.fieldEpoch=1;
    TestFalse(TEXT("Unresolved target has no cached identity"),Consumer.MatchesTerrainVisualKey(Ref,Desc));
    // Exercise only the cache predicate, not fake terrain admission.
    Consumer.VisualTerrainRef=Ref;Consumer.VisualTerrainDescriptor=Desc;
    TestTrue(TEXT("Exact immutable descriptor and local ref"),Consumer.MatchesTerrainVisualKey(Ref,Desc));
    auto OtherRef=Ref;OtherRef.parameter=.5;
    TestFalse(TEXT("Same sequence corrected accepted local parameter"),Consumer.MatchesTerrainVisualKey(OtherRef,Desc));
    auto Other=Desc;Other.parameter=T::ParameterOne;
    TestFalse(TEXT("Same sequence corrected offer parameter"),Consumer.MatchesTerrainVisualKey(Ref,Other));
    Other=Desc;Other.feature.originRevision=2;
    TestFalse(TEXT("Different canonical feature"),Consumer.MatchesTerrainVisualKey(Ref,Other));
    Other=Desc;Other.run.direction=1;
    TestFalse(TEXT("Mismatched canonical run"),Consumer.MatchesTerrainVisualKey(Ref,Other));
    Other=Desc;++Other.activation.activationTick;
    TestFalse(TEXT("Different exact activation"),Consumer.MatchesTerrainVisualKey(Ref,Other));
    Consumer.ResetVisualAnchor();
    TestFalse(TEXT("Clearing target clears exact key"),Consumer.MatchesTerrainVisualKey(Ref,Desc));
    return true;
}
#include "Physics2D/GP020Terrain/J3CutoverCompressionUE.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040CutoverZlibFixture,"PWGv3.GP040.C13.CutoverZlibFixture",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040CutoverZlibFixture::RunTest(const FString&){
    namespace C=d32::terrain::j3;namespace W=d32::wire;namespace Z=PWGv3J3UE::cutcompact;
    constexpr auto Mode=W::TraversalReceipt::Version2Owners;
    constexpr auto Transport=W::transport::Profile::Scaled;
    constexpr auto Profile=W::Profile::Legacy;
#define ZCHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    FString Dir;
    ZCHECK(FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP040CutoverFixtureDir="),Dir)&&!Dir.IsEmpty());
    unsigned Passed=0;
    for(int Side:{128,256}){
        TArray<uint8> Data;
        const FString Name=FPaths::Combine(Dir,FString::Printf(TEXT("%d-cutover.bin"),Side));
        ZCHECK(FFileHelper::LoadFileToArray(Data,*Name));
        const auto Raw=std::span<const uint8_t>(Data.GetData(),size_t(Data.Num()));
        const auto Hash=C::payloadHash(Raw);FString Hex;
        for(auto Byte:Hash)Hex+=FString::Printf(TEXT("%02x"),uint32(Byte));
        ZCHECK(Hex==(Side==128?TEXT("3050f4e52cc9aa76544b32a13c05687d59c78d82735b762a41981c81b517ec55"):
            TEXT("8b3ea8d90f2ddd5553243245cf2ed075ef765f404b7fd8e64923728befbaded8")));
        const auto Native=C::gripcutover::decodeNative(Raw,Profile,Transport,Mode);ZCHECK(Native);
        const auto Cap=W::transport::cutover(Transport);
        const auto V3=C::npcompact::packTransfer(Raw,C::npcompact::CutoverMagic,W::HeaderBytes,Cap);ZCHECK(V3);
        const auto Packed=Z::Pack(Raw,Cap);ZCHECK(Packed&&Packed->size()<V3->size());
        const auto Back=Z::Unpack(*Packed,Cap);ZCHECK(Back&&Back->size()==Raw.size()&&std::equal(Raw.begin(),Raw.end(),Back->begin()));
        const auto Decoded=C::gripcutover::decodeNative(*Back,Profile,Transport,Mode);
        ZCHECK(Decoded&&Decoded->completed==Native->completed&&Decoded->topology==Native->topology);
        auto Bad=*Packed;Bad[7]=255;ZCHECK(!Z::Unpack(Bad,Cap));
        Bad=*Packed;Bad[3]=3;ZCHECK(!Z::Unpack(Bad,Cap));
        Bad=*Packed;Bad.push_back(0);ZCHECK(!Z::Unpack(Bad,Cap));
        ZCHECK(!Z::Unpack(*Packed,Raw.size()-1));
        ZCHECK(!Z::Pack(Raw,Raw.size()-1));
        AddInfo(FString::Printf(TEXT("CUTOVER_ZLIB profile=%d raw=%d v3=%d v4=%d PASS"),
            Side,int32(Raw.size()),int32(V3->size()),int32(Packed->size())));
        ++Passed;
    }
#undef ZCHECK
    TestEqual(TEXT("both exact archived native cutover receipts"),Passed,2u);
    return true;
}
#endif
