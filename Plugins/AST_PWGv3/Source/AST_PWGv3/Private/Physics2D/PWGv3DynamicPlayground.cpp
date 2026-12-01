#include "Physics2D/PWGv3DynamicPlayground.h"
#include "Physics2D/PWGv3PlanarMode.h"
#include "PWGv3SandboxGameMode.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "UObject/UnrealType.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Dom/JsonObject.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "HAL/PlatformTime.h"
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
#include "Physics2D/GP020D32/Runtime32.inl"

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
bool APWGv3DynamicPlayground::J1Interactive()const{
#if PWGV3_WITH_BOX2D32
    if(J3Requested()&&!HasAuthority())return J3Client&&J3Client->Interactive();
    return bActive&&Physics&&Physics->JointInteractive();
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::RequestJ1Removal(AController* Controller){
#if PWGV3_WITH_BOX2D32
    return J1Requested()&&HasAuthority()&&GetNetMode()==NM_Standalone&&IsInGameThread()&&bActive&&Physics&&Physics->RequestJointRemoval(Controller);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::AcceptJ3Admission(APWGv3SandboxController& Controller,const FPWGv3J3Admission& Admission){
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!J3Requested()||HasAuthority()||GetNetMode()!=NM_Client||
       Controller.GetWorld()!=GetWorld()||!Controller.J3LocalWriterReady())return false;
    if(J3Client)return J3Client->Owner.Get()==&Controller&&J3Client->Admission==Admission&&J3Client->CurrentRoster().has_value();
    if(!FPWGv3J3Client::Describe(Controller,Admission))return false;
    try{J3Client=MakeShared<FPWGv3J3Client>(*this,Controller,Admission);return true;}
    catch(const std::exception& E){UE_LOG(LogGP020C,Warning,TEXT("J3_CLIENT_ADMISSION_WAIT %s"),UTF8_TO_TCHAR(E.what()));return false;}
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::ReceiveJ3Part(APWGv3SandboxController& Controller,const FPWGv3J3Part& Part){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3Requested()&&!HasAuthority()&&J3Client&&J3Client->Part(Controller,Part);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3Ready(APWGv3SandboxController& Controller,int32 Epoch){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3Requested()&&HasAuthority()&&bActive&&Physics&&Physics->J3Peer&&Physics->J3Peer->Ready(Controller,Epoch);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3PartAck(APWGv3SandboxController& Controller,int64 Serial,uint16 Index){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3Requested()&&HasAuthority()&&bActive&&Physics&&Physics->J3Peer&&Physics->J3Peer->AckPart(Controller,Serial,Index);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3Installed(APWGv3SandboxController& Controller,int64 Serial,int64 Transaction){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3Requested()&&HasAuthority()&&bActive&&Physics&&Physics->J3Peer&&Physics->J3Peer->AckInstalled(Controller,Serial,Transaction);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3Resync(APWGv3SandboxController& Controller,int64 Serial){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3Requested()&&HasAuthority()&&bActive&&Physics&&Physics->J3Peer&&Physics->J3Peer->Resync(Controller,Serial);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3Removal(APWGv3SandboxController& Controller,int64 Transaction,int64 Tick,int64 Nonce){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3Requested()&&HasAuthority()&&bActive&&Physics&&Physics->RequestJ3Removal(Controller,Transaction,Tick,Nonce);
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
bool APWGv3DynamicPlayground::Requested(){return NativeOnly()||FParse::Param(FCommandLine::Get(),TEXT("PWGv3Physics2DDynamic"));}
void APWGv3DynamicPlayground::BeginPlay(){
    Super::BeginPlay();if(HasAuthority()&&NativeOnly()){bReference=true;ForceNetUpdate();}
#if PWGV3_WITH_BOX2D32
    if(HasAuthority()&&Requested()&&!NativeOnly()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32"))){
        D32LogoutHandle=FGameModeEvents::OnGameModeLogoutEvent().AddUObject(this,&APWGv3DynamicPlayground::OnD32Logout);
        D32Clock=MakeShared<FPWGv3D32Clock>();D32Clock->Owner=this;
        D32Clock->Proxy.Init<FPWGv3D32ClockDef>(GetWorld(),FReplicationProxySet{},D32Clock.Get(),this);
        D32Clock->Proxy.InitForNetworkRole(ROLE_Authority,false);
    }
#endif
}
void APWGv3DynamicPlayground::OnD32Logout(AGameModeBase* Mode,AController* Exiting){
#if PWGV3_WITH_BOX2D32
    if(HasAuthority()&&bActive&&Physics&&Mode&&Mode->GetWorld()==GetWorld())Physics->QueueLogout(Exiting);
#endif
}
APWGv3DynamicPlayground* APWGv3DynamicPlayground::Find(UWorld* W){
    if(W)for(TActorIterator<APWGv3DynamicPlayground> It(W);It;++It)return *It;
    return nullptr;
}
bool APWGv3DynamicPlayground::PrepareD32FixtureReset(const APWGv3SandboxGameState& GS){
#if PWGV3_WITH_BOX2D32
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32"))||NativeOnly()||!Requested())return true;
    const auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
    if(!IsInGameThread()||!HasAuthority()||!GS.HasAuthority()||GS.GetWorld()!=GetWorld()||!GM||!GM->IsGateOpen()||!GS.bFixtureReady)return false;
    if(J1Requested())return false; // reset not admitted in J1 standalone
    if(!bActive)return !Physics;
    if(!Physics||ReadyEpoch!=GS.ReadyEpoch)return false;
    try{if(!Physics->SealForFixtureReset())return false;}
    catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("GP020D32_RESET_SEAL_FAIL %s"),UTF8_TO_TCHAR(E.what()));return false;}
    // No more authoritative solver callbacks from this generation. The
    // caller synchronously destroys/recreates pawns before another NP tick.
    D32ClosedReadyEpoch=ReadyEpoch;bActive=false;Physics.Reset();
    Samples.Reset();Sequence=BodyCount=ContactCount=0;StepUs=BacklogMs=0;
    ForceNetUpdate();
    return true;
#else
    return true; // unchanged K / 3.1.1 fixture lifecycle
#endif
}
bool APWGv3DynamicPlayground::Activate(){
#if PWGV3_WITH_BOX2D32
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32"))||!Requested()||!HasAuthority()||bActive||bReference)return false;
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();const auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
    const bool bJ1=J1Requested();
    if(!GM||!GM->IsGateOpen()||!GS||!GS->bFixtureReady||GS->ReadyEpoch<0||GS->ReadyEpoch<=D32ClosedReadyEpoch)return false;
    if(bJ1?(GS->bPersistenceEnabled||(J3Requested()?(GetNetMode()!=NM_ListenServer||GS->PlayerArray.Num()!=2):
       (GetNetMode()!=NM_Standalone||GS->PlayerArray.Num()!=1))):(GS->PlayerArray.Num()<2||GS->PlayerArray.Num()>8))return false;
    const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
    if(!D32Clock||!D32Clock->Proxy.ReadSyncState<FPWGv3D32ClockState>(ENetworkPredictionStateRead::Simulation)||!NP||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32FixedNP"))||NP->GetFixedTickState().Offset!=0||
       !FMath::IsNearlyEqual(NP->GetFixedTickState().FixedStepRealTimeMS,1000.f/60.f,.01f))return false;
    const int32 First=NP->GetFixedTickState().GetNextTimeStep().Frame;
    try{
        if(bJ1){
            if(!Physics){Physics=MakeShared<FPWGv3DynamicWorld>();if(!Physics->PrepareJoint(*this,*GS)){Physics.Reset();return false;}}
            if(!Physics->Joint||Physics->Epoch!=uint64_t(GS->ReadyEpoch)+1||!Physics->PumpJoint()){Physics.Reset();return false;}
            if(!Physics->Joint->initialReady())return true; // accepted asynchronous activation, no NP domain step yet
        }else Physics=MakeShared<FPWGv3DynamicWorld>();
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
bool APWGv3DynamicPlayground::ResolveD32(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,A::FResolvedTick& R,FPWGv3D32SyncState& Seed){
#if PWGV3_WITH_BOX2D32
    if(!bActive||!HasAuthority()||!Physics||!IsInGameThread())return false;
    try{return Physics->Resolve(M,Params,MinGroundNormal,R,Seed);}catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("GP020D32_RESOLVE %s"),UTF8_TO_TCHAR(E.what()));return false;}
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
    if(!GS||!GS->bFixtureReady||int64(GS->ReadyEpoch)+1!=Prior.Epoch)return Result::AwaitAuthority;
    if(Prior.LocalResyncTicks>0&&!Prior.bAuthorityBundle)return Result::AwaitAuthority;
    auto* Owner=Find(M.GetWorld());
    if(!Owner)return Result::AwaitAuthority;
    if(Owner->HasAuthority())return Result::Rejected;
    try{
        if(J3Requested()){
            if(Prior.ProtocolVersion!=3)return Result::Rejected;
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
bool APWGv3DynamicPlayground::IsPendingD32Pawn(UMoverComponent& M)const{
#if PWGV3_WITH_BOX2D32
    if(!HasAuthority()||!bActive||!Physics||!Physics->Clock||!Physics->Clock->healthy())return false;
    auto* Pn=Cast<APawn>(M.GetOwner());auto* PS=Pn?Pn->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    auto* C=Pn?Pn->FindComponentByClass<UCapsuleComponent>():nullptr;
    return Pn&&PS&&GS&&GS->bFixtureReady&&GS->ReadyEpoch==ReadyEpoch&&GS->PlayerArray.Contains(PS)&&PS->GetPawn()==Pn&&Pn->HasAuthority()&&C&&!C->IsSimulatingPhysics()&&!Physics->IsMember(Pn);
#else
    return false;
#endif
}
void APWGv3DynamicPlayground::TickD32Domain(int32 NativeFrame,int32 StepMs){
#if PWGV3_WITH_BOX2D32
    if(!HasAuthority()||!bActive||!Physics)return;
    const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    const double Start=FPlatformTime::Seconds();bool Ok=false;
    try{Ok=NP&&GS&&GS->bFixtureReady&&GS->ReadyEpoch==ReadyEpoch&&StepMs==16&&NP->GetFixedTickState().Offset==0&&
        NP->GetFixedTickState().PendingFrame==NativeFrame&&FMath::IsNearlyEqual(NP->GetFixedTickState().FixedStepRealTimeMS,1000.f/60.f,.01f)&&
        Physics->StepDomain(*GS,NativeFrame);}
    catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("GP020D32_DOMAIN_STEP %s"),UTF8_TO_TCHAR(E.what()));}
    StepUs=float((FPlatformTime::Seconds()-Start)*1e6);
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4CostProbe")))
        UE_LOG(LogGP020C,Display,TEXT("GP020D4_COST phase=domain_step epoch=%d native=%d us=%.3f ok=%d"),GS?GS->ReadyEpoch+1:INDEX_NONE,NativeFrame,StepUs,int32(Ok));
    if(!Ok){UE_LOG(LogGP020C,Error,TEXT("GP020D32_DENY domain_clock_or_ownership native_frame=%d"),NativeFrame);FPlatformMisc::RequestExitWithStatus(false,43,TEXT("GP020D32"));}
#endif
}
void APWGv3DynamicPlayground::Tick(float Dt){
    Super::Tick(Dt);
#if PWGV3_WITH_BOX2D32
    if(HasAuthority()&&J1Requested()&&!bActive&&Physics&&Physics->Joint){
        if(!Activate()){UE_LOG(LogGP020C,Error,TEXT("J1_DENY initial_owner_or_clock"));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J1"));}return;
    }
    if(!HasAuthority()&&J3Requested()&&J3Client){
        if(!J3Client->Pump()){UE_LOG(LogGP020C,Error,TEXT("J3_CLIENT_CLOSED replica_or_membership"));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J3"));return;}
    }
    if(HasAuthority()&&bActive&&Physics){
        if(Physics->Joint&&!Physics->JointInteractive())for(auto& V:Physics->Pawns)if(auto* PC=Cast<APlayerController>(V.Controller.Get()))PC->FlushPressedKeys();
        if(Physics->Joint&&!Physics->PumpJoint()){UE_LOG(LogGP020C,Error,TEXT("J1_DENY presentation_or_owner_timeout"));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J1"));return;}
        const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
        const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
        bool Ok=false;try{Ok=GS&&GS->bFixtureReady&&GS->ReadyEpoch==ReadyEpoch&&NP&&Physics->Clock&&Physics->Clock->healthy()&&Physics->Clock->nextNative()==NP->GetFixedTickState().GetNextTimeStep().Frame&&Physics->PumpJ3(*GS);
            if(Ok){BacklogMs=NP->GetFixedTickState().UnspentTimeMS;
                const double StartPublish=FPlatformTime::Seconds();Physics->Publish(Sequence,BodyCount,ContactCount,Samples);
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
    if(bActive)Draw();
}
void APWGv3DynamicPlayground::Draw() const{
    // Rendering only, using authoritative samples. No UE collision components.
    for(const auto& S:Samples){
        if(S.bPawn)continue;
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
#if PWGV3_WITH_BOX2D32
    if(D32LogoutHandle.IsValid())FGameModeEvents::OnGameModeLogoutEvent().Remove(D32LogoutHandle);
    if(D32Clock){D32Clock->Owner=nullptr;D32Clock->Proxy.EndPlay();D32Clock.Reset();}
    J3Client.Reset();D32Prediction.Reset();
#endif
    Physics.Reset();Super::EndPlay(Reason);
}
void APWGv3DynamicPlayground::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(APWGv3DynamicPlayground,bActive);DOREPLIFETIME(APWGv3DynamicPlayground,bReference);DOREPLIFETIME(APWGv3DynamicPlayground,Sequence);
    DOREPLIFETIME(APWGv3DynamicPlayground,Samples);DOREPLIFETIME(APWGv3DynamicPlayground,StepUs);
    DOREPLIFETIME(APWGv3DynamicPlayground,BacklogMs);DOREPLIFETIME(APWGv3DynamicPlayground,BodyCount);
    DOREPLIFETIME(APWGv3DynamicPlayground,ContactCount);DOREPLIFETIME(APWGv3DynamicPlayground,ReadyEpoch);
}
