// CP101 isolated experiment: actual native Box2D, no production owner changes.
// A predictive continuous step motor, not a finished locomotion or IK system.
#include <box2d/box2d.h>
#include <box2d/math_functions.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <vector>
#include <cstdlib>

constexpr float g=9.81f, radius=.30f, half=.86f, dt=1.f/240.f, skin=.003f;
struct P {float x=0,y=0;};
struct Hit {float t=2; P n{}; bool solid=false;b2ShapeId shape=b2_nullShapeId;};
struct Fixture {
    b2WorldId world=b2_nullWorldId;
    b2BodyId pawn=b2_nullBodyId;
    b2ShapeId capsule=b2_nullShapeId;
    std::vector<b2BodyId> terrain;
    Fixture(float rise,float dir,bool ceiling){
        auto wd=b2DefaultWorldDef();wd.gravity={0,-g};wd.workerCount=1;world=b2CreateWorld(&wd);
        auto pd=b2DefaultBodyDef();pd.type=b2_dynamicBody;pd.position={-4.8f*dir,half};
        pd.motionLocks.angularZ=true;pd.enableSleep=false;pd.enableContactRecycling=false;
        pawn=b2CreateBody(world,&pd);auto sd=b2DefaultShapeDef();sd.density=80.f/(4*radius*(half-radius)+3.14159265f*radius*radius);
        sd.material.friction=0;sd.enableContactEvents=true;
        const b2Capsule c{{0,-(half-radius)},{0,half-radius},radius};capsule=b2CreateCapsuleShape(pawn,&sd,&c);
        std::vector<P> v{{6,rise},{0,rise},{0,0},{-6,0}};
        if(dir<0){for(auto& x:v)x.x=-x.x;std::reverse(v.begin(),v.end());}
        for(size_t i=0;i+1<v.size();++i){
            auto a=v[i],b=v[i+1],before=i?v[i-1]:P{a.x+dir,a.y},after=i+2<v.size()?v[i+2]:P{b.x-dir,b.y};
            auto def=b2DefaultBodyDef();auto body=b2CreateBody(world,&def);
            terrain.push_back(body);
            auto s=b2DefaultShapeDef();s.material.friction=0;s.enableContactEvents=true;
            b2ChainSegment chain{{before.x,before.y},{{a.x,a.y},{b.x,b.y}},{after.x,after.y},-1};
            b2CreateChainSegmentShape(body,&s,&chain);
        }
        if(ceiling){
            auto def=b2DefaultBodyDef();def.position={-.10f*dir,1.88f};
            auto body=b2CreateBody(world,&def);terrain.push_back(body);
            auto s=b2DefaultShapeDef();auto box=b2MakeBox(.45f,.08f);b2CreatePolygonShape(body,&s,&box);
        }
    }
    ~Fixture(){b2DestroyWorld(world);}
    Hit ray(P origin,P delta)const{
        struct Q{b2BodyId pawn;Hit hit;};Q q{pawn,{}};
        b2World_CastRay(world,{origin.x,origin.y},{delta.x,delta.y},b2DefaultQueryFilter(),
            [](b2ShapeId s,b2Pos,b2Vec2 n,float f,void* raw)->float{
                auto& q=*static_cast<Q*>(raw);
                if(B2_ID_EQUALS(b2Shape_GetBody(s),q.pawn)||b2Shape_IsSensor(s))return -1;
                if(f<q.hit.t){q.hit={f,{n.x,n.y},b2Body_GetType(b2Shape_GetBody(s))==b2_staticBody,s};}
                return f;
            },&q);return q.hit;
    }
    bool floor(float x,float base,float& z,b2ShapeId* id=nullptr)const{
        auto hit=ray({x,base+.52f},{0,-.55f});
        if(!hit.solid||hit.t>1||hit.n.y<.7f)return false;
        z=base+.52f-.55f*hit.t;if(id)*id=hit.shape;return true;
    }
    bool pathClear(P a,P b)const{
        struct Q{b2BodyId pawn; b2Vec2 d;bool blocked=false;};
        Q q{pawn,{b.x-a.x,b.y-a.y},false};
        const b2Vec2 points[]={{0,-(half-radius)},{0,half-radius}};
        const auto shape=b2MakeProxy(points,2,radius-skin);
        b2World_CastShape(world,{a.x,a.y},&shape,q.d,b2DefaultQueryFilter(),
          [](b2ShapeId s,b2Pos,b2Vec2 n,float f,void* raw)->float{
            auto& q=*static_cast<Q*>(raw);
            if(B2_ID_EQUALS(b2Shape_GetBody(s),q.pawn)||b2Shape_IsSensor(s))return -1;
            if(f>0&&b2Dot(q.d,n)>=0)return -1;
            // Do not admit touching the top before the intended path ends.
            if(f<.99f){q.blocked=true;return 0;}return f;
          },&q);
        return !q.blocked;
    }
    bool grounded()const{
        int n=b2Body_GetContactCapacity(pawn);std::vector<b2ContactData> c(n);
        if(n)c.resize(b2Body_GetContactData(pawn,c.data(),n));
        for(auto& d:c){
            auto normal=B2_ID_EQUALS(b2Shape_GetBody(d.shapeIdA),pawn)?b2Neg(d.manifold.normal):d.manifold.normal;
            if(normal.y<.7f)continue;
            for(int i=0;i<d.manifold.pointCount;++i)if(d.manifold.points[i].totalNormalImpulse>0&&d.manifold.points[i].separation<.005f)return true;
        }return false;
    }
};
struct Plan {bool active=false;float x0=0,edge=0,base=0,rise=0,dir=1,lowerX=0,upperX=0,speedLimit=0;b2ShapeId lower=b2_nullShapeId,upper=b2_nullShapeId;};
static float blend(float u){u=std::clamp(u,0.f,1.f);return u*u*u*(10.f+u*(-15.f+6.f*u));}
static float derivative(float u){u=std::clamp(u,0.f,1.f);return 30.f*u*u*(1.f-u)*(1.f-u);}
static bool acquire(Fixture& f,Plan& p,float speed,float dir){
    if(!f.grounded())return false;
    const auto pos=b2Body_GetPosition(f.pawn);
    float base=0;if(!f.floor(pos.x,pos.y-half,base)||std::abs(base-(pos.y-half))>.02f)return false;
    // Look ahead enough to accelerate and brake vertically; longer at run speed.
    const float horizon=std::max(.90f,speed*.62f);
    float top=0,lo=0,hi=0;
    for(float d=.06f;d<=horizon;d+=.03f){
        float z=0;if(!f.floor(pos.x+dir*d,base,z))return false;
        if(z-base>.025f){top=z;hi=d;lo=d-.03f;break;}
    }
    if(!hi||top-base>.402f||hi<.55f)return false;
    for(int k=0;k<8;++k){float z=0,m=(hi+lo)*.5f;if(!f.floor(pos.x+dir*m,base,z))return false;if(z-base>.025f)hi=m;else lo=m;}
    const float rise=top-base,span=std::min(hi,.55f+.75f*rise);
    const float edge=pos.x+dir*hi,start=edge-dir*span;
    // Geometry-limited ascent distance, with an earlier speed transition
    // rather than raising the capsule a metre before the obstacle.
    const float limit=std::min(speed,span*std::sqrt(g/(6.f*rise))*.95f);
    p={true,start,edge,base,rise,dir,start+dir*.05f,edge+dir*.08f,limit};
    float a=0,b=0;
    if(!f.floor(p.lowerX,p.base,a,&p.lower)||!f.floor(p.upperX,p.base,b,&p.upper)||
       std::abs(a-p.base)>.01f||std::abs(b-(p.base+p.rise))>.01f){p.active=false;return false;}
    // Full proposed path in small linear segments: collision authority stays native.
    P last{start,base+half+.003f};
    if(!f.pathClear({pos.x,pos.y},last)){p.active=false;return false;}
    for(int i=1;i<=32;++i){float u=float(i)/32;P next{p.x0+(p.edge-p.x0)*u,p.base+half+p.rise*blend(u)+.003f};
        if(!f.pathClear(last,next)){p.active=false;return false;}last=next;}
    return true;
}
// Approximate reach screen using the measured UEFN thigh/calf length
// (~81.5cm), ankle height and a provisional <=20cm pelvis dip. This is
// not an actual animated foot witness; production needs a solved stance.
static bool reachable(P root,float x,float ground){
    const float vertical=std::max(0.f,root.y+.045f-ground-.094f-.20f);
    return std::hypot(root.x-x,vertical)<=.825f;
}
static bool run(float rise,float speed,float dir,bool ceiling,int mutation=0){
    Fixture f(rise,dir,ceiling);
    Plan plan;bool pendingLanding=false,removed=false;int started=0,completed=0,aborted=0,unsupported=0;
    float maxDz=0,maxVChange=0,maxSpeedLoss=0,maxZ=0,maxFrameDz=0,maxFrameVxChange=0,prePlanSpeed=0;
    b2Vec2 framePos{},frameVel{};int nativeAir=0,postAbortForce=0;
    const float m=b2Body_GetMass(f.pawn);
    for(int i=0;i<3600;++i){
        auto pos=b2Body_GetPosition(f.pawn),v=b2Body_GetLinearVelocity(f.pawn);
        if(i%4==0){framePos=pos;frameVel=v;}
        if(i>100&&!plan.active&&!pendingLanding&&!removed&&pos.x*dir<-.25f&&acquire(f,plan,speed,dir)){++started;prePlanSpeed=std::abs(v.x);}
        if(pendingLanding&&f.grounded()&&std::abs(pos.y-(plan.base+half+plan.rise))<.015f){pendingLanding=false;++completed;}
        float ax=std::clamp((dir*speed-v.x)/dt,-8.75f,8.75f),ay=0;
        if(i<100)ax=std::clamp(-v.x/dt,-8.75f,8.75f);
        if(plan.active){
            if(mutation&&!removed&&(pos.x-plan.x0)*dir>.15f){
                b2DestroyBody(f.terrain[dir>0?0:2]);removed=true;
                if(mutation==2){
                    auto def=b2DefaultBodyDef();auto body=b2CreateBody(f.world,&def);
                    auto s=b2DefaultShapeDef();s.material.friction=0;
                    b2ChainSegment chain{{7,rise},{{6,rise},{0,rise}},{0,0},-1};
                    b2CreateChainSegmentShape(body,&s,&chain);
                }
            }
            float a=0,b=0;b2ShapeId low=b2_nullShapeId,high=b2_nullShapeId;
            if(!f.floor(plan.lowerX,plan.base,a,&low)||!f.floor(plan.upperX,plan.base,b,&high)||
               !B2_ID_EQUALS(low,plan.lower)||!B2_ID_EQUALS(high,plan.upper)||
               std::abs(a-plan.base)>.01f||std::abs(b-(plan.base+plan.rise))>.01f){
                plan.active=false;++aborted;
            }else{
                float length=std::abs(plan.edge-plan.x0),u=std::clamp((pos.x-plan.x0)*dir/length,0.f,1.f);
                // Brake with ordinary acceleration, never zero or overwrite
                // horizontal velocity at the obstacle.
                ax=std::clamp((dir*plan.speedLimit-v.x)/dt,-8.75f,8.75f);
                if(u>=1.f){plan.active=false;pendingLanding=true;ay=0;}
                else if((pos.x-plan.x0)*dir>=0.f){
                    const bool reach=reachable({pos.x,pos.y},plan.lowerX,plan.base)||reachable({pos.x,pos.y},plan.upperX,plan.base+plan.rise);
                    if(!reach){++unsupported;plan.active=false;++aborted;}
                    else{
                        float desired=plan.base+half+plan.rise*blend(u)+.003f;
                        float vv=plan.rise*derivative(u)/length*std::max(0.f,v.x*dir);
                        float target=vv+20.f*(desired-pos.y);
                        // Bounded leg-like motor: native gravity and integration remain active.
                        // No SetTransform, no direct position or velocity writes.
                        ay=std::clamp((target-v.y)/dt+g,0.f,40.f);
                    }
                }
            }
        }
        // A newly occupied path must not retain an admitted upward motor.
        // This is an actual native capsule sweep for the next microstep.
        if(plan.active&&ay>0&&!f.pathClear({pos.x,pos.y},
             {pos.x+(v.x+ax*dt)*dt,pos.y+(v.y+(ay-g)*dt)*dt})){
            plan.active=false;++aborted;ay=0;
        }
        if(removed&&ay>0)++postAbortForce;
        if(plan.active&&!f.grounded())++nativeAir;
        b2Body_ApplyLinearImpulseToCenter(f.pawn,{m*ax*dt,m*ay*dt},true);
        b2World_Step(f.world,dt,1);
        auto after=b2Body_GetPosition(f.pawn),vv=b2Body_GetLinearVelocity(f.pawn);
        if(i>100){
            if(i%4==3){maxFrameDz=std::max(maxFrameDz,std::abs(after.y-framePos.y));maxFrameVxChange=std::max(maxFrameVxChange,std::abs(vv.x-frameVel.x));}
            maxDz=std::max(maxDz,std::abs(after.y-pos.y));
            maxVChange=std::max(maxVChange,std::abs(vv.x-v.x));
            maxZ=std::max(maxZ,after.y-half);
            if(pos.x*dir>-.5f&&pos.x*dir<.3f)maxSpeedLoss=std::max(maxSpeedLoss,speed-std::abs(vv.x));
        }
        if(after.x*dir>1.f)break;
    }
    const auto a=b2Body_GetPosition(f.pawn);
    bool ok;
    if(mutation)ok=started==1&&completed==0&&aborted==1&&postAbortForce==0;
    else if(ceiling||rise>.4f)ok=started==0&&a.x*dir<-.25f&&std::abs(a.y-half)<.02f;
    else ok=started==1&&completed==1&&aborted==0&&unsupported==0&&f.grounded()&&a.x*dir>=1&&
        std::abs(a.y-half-rise)<.01f&&prePlanSpeed>=speed*.99f&&maxFrameDz<.03f&&maxFrameVxChange<.16f&&
        (speed<=1.2f?maxSpeedLoss<.01f: speed-maxSpeedLoss>=1.4f);
    std::cout<<(ok?"PASS_SCOPED ":"FAIL ")<<"rise="<<rise<<" speed="<<speed<<" dir="<<dir<<" ceiling="<<ceiling<<" mutation="<<mutation<<" start="<<started<<" completed="<<completed<<" abort="<<aborted<<" reachFail="<<unsupported<<" x="<<a.x<<" height="<<a.y-half<<" ground="<<f.grounded()<<" nativeAirMicrosteps="<<nativeAir<<" maxDzCm="<<maxDz*100<<" maxFrameDzCm="<<maxFrameDz*100<<" maxFrameVxDeltaCmS="<<maxFrameVxChange*100<<" prePlanSpeedCmS="<<prePlanSpeed*100<<" maxSpeedLossCmS="<<maxSpeedLoss*100<<" postAbortForce="<<postAbortForce<<" maxZ="<<maxZ<<std::endl;
    return ok;
}
int main(){
    int n=0,pass=0;
    auto test=[&](float h,float s,float d,bool c,int m=0){++n;pass+=run(h,s,d,c,m);};
    for(float d:{1.f,-1.f})for(float s:{.6f,1.2f,3.f,4.f})for(float h:{.1f,.2f,.3f,.4f})test(h,s,d,false);
    test(.8f,1.2f,1,false);test(.3f,1.2f,1,true);test(.3f,1.2f,1,false,1);test(.3f,1.2f,1,false,2);
    std::cout<<"CONTINUOUS_STEP_NATIVE_PROBE "<<pass<<"/"<<n<<" (not integrated)"<<std::endl;
    return pass==n?0:1;
}
