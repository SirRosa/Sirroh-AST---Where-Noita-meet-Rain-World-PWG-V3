// GP-020-A candidate S: stateless native Box2D collision path for Mover.
// Box2D 3.1.1 at 8c661469c9507d3ad6fbd2fea3f1aa71669c2fe3 (MIT).
// B's dynamic world/step bridge remains independently tested; never step a
// separate world per predicted pawn or reset a dynamic capsule each frame.
// This alternate kinematic seam uses native GJK distance, shape cast, raycast
// and contact velocity clip. Future dynamic bodies need shared world rollback.
#pragma once
#include "Physics2D/PWGv3Physics2D.h"
#include <box2d/collision.h>
#include <box2d/math_functions.h>
namespace PWGv3Physics2D {
class Box2DQueries final : public IBackend {
    std::vector<Segment> segments_;
    uint64_t revision_=0;
    static constexpr double Tol=.02; // float query noise, cm
    static constexpr double Slop=.5; // pinned Box2D linear slop: 0.005 m
    static b2Vec2 M(V a){return {float(a.x*.01),float(a.z*.01)};}
    static V Cm(b2Vec2 a){return {double(a.x)*100.,double(a.y)*100.};}
    static V Normal(b2Vec2 a){return {a.x,a.y};}
    static bool Eligible(const Segment& s,Filter f){return (s.category&f.mask)&&(f.category&s.mask);}
    static b2ShapeProxy Terrain(const Segment& s,double time){
        V d=s.velocity*(time-s.epochSeconds);
        b2Vec2 p[2]={M(s.a+d),M(s.b+d)};
        return b2MakeProxy(p,2,0);
    }
    static b2ShapeProxy Spine(V p,Capsule c,double inflation){
        double h=c.halfHeight-c.radius;
        b2Vec2 v[2]={M(p+V{0,-h}),M(p+V{0,h})};
        return b2MakeProxy(v,h>1e-8?2:1,float((c.radius+inflation)*.01));
    }
    static Hit Distance(const Segment& s,V p,Capsule c,double time){
        b2DistanceInput in{};
        in.proxyA=Terrain(s,time);
        in.proxyB=Spine(p,c,0);
        in.transformA=in.transformB=b2Transform_identity;
        in.useRadii=false;
        b2SimplexCache cache{};
        auto q=b2ShapeDistance(&in,&cache,nullptr,0);
        Hit h;h.key=s.key;h.kind=s.kind;h.bodyVelocity=s.velocity;
        h.point=Cm(q.pointA);h.localAnchor=h.point-s.a-s.velocity*(time-s.epochSeconds);
        h.separation=double(q.distance)*100.-c.radius;
        if(q.distance>1e-7f)h.normal=Unit(Normal(q.normal));
        else h.normal={0,0}; // ambiguous deep overlap: fail closed, do not invent normal
        h.hit=h.separation<-Tol;h.initialOverlap=h.hit;
        return h;
    }
    static Hit Cast(const Segment& s,V p,V delta,Capsule c,double time,double dt){
        V relative=delta-s.velocity*dt;
        auto initial=Distance(s,p,c,time);
        if(initial.initialOverlap){initial.fraction=0;return initial;}
        if(initial.separation<=c.skin+Tol+.125){
            if(Dot(relative,initial.normal)<-1e-5){
                initial.hit=true;initial.fraction=0;return initial;
            }
            return {};
        }
        // Native shape cast stops at combined radius minus linear slop.
        // Inflate by that known slop so the nominal stop matches physical skin.
        b2ShapeCastPairInput in{};
        in.proxyA=Terrain(s,time);
        in.proxyB=Spine(p,c,c.skin+Slop);
        in.transformA=in.transformB=b2Transform_identity;
        in.translationB=M(relative);in.maxFraction=1;in.canEncroach=false;
        const auto q=b2ShapeCast(&in);
        if(!q.hit)return {};
        double t=std::clamp(double(q.fraction),0.,1.);
        Hit h=Distance(s,p+delta*t,c,time+dt*t);
        h.hit=true;h.initialOverlap=h.separation<-Tol;h.fraction=t;
        if(Len(Normal(q.normal))>.5)h.normal=Unit(Normal(q.normal));
        if(h.initialOverlap&&t>0){ // a late overlapping cast is not an accepted solution
            h.fraction=0;return h;
        }
        if(Dot(relative,h.normal)>=-1e-5&&!h.initialOverlap)return {};
        return h;
    }
public:
    bool Replace(uint64_t revision,std::vector<Segment> next){
        if(!revision||revision<=revision_)return false;
        std::sort(next.begin(),next.end(),[](const Segment&a,const Segment&b){return a.key.id<b.key.id;});
        for(size_t i=0;i<next.size();i++){
            const auto& s=next[i];
            if(!s.key||s.key.revision>revision||!Finite(s.a)||!Finite(s.b)||!Finite(s.velocity)||
               !std::isfinite(s.epochSeconds)||Len(s.b-s.a)<=1.0||
               s.kind==BodyKind::Dynamic||(s.kind==BodyKind::Static&&Len(s.velocity)>1e-7)||
               (i&&next[i-1].key.id==s.key.id))return false;
            auto old=std::lower_bound(segments_.begin(),segments_.end(),s.key.id,
                [](const Segment& q,uint64_t id){return q.key.id<id;});
            if(old==segments_.end()||old->key.id!=s.key.id){
                if(s.key.revision!=revision)return false;
            }else if(s.key.revision==old->key.revision){
                if(Len(s.a-old->a)>1e-7||Len(s.b-old->b)>1e-7||Len(s.velocity-old->velocity)>1e-7||
                   s.epochSeconds!=old->epochSeconds||s.category!=old->category||s.mask!=old->mask||s.kind!=old->kind)return false;
            }else if(s.key.revision!=revision)return false;
        }
        segments_=std::move(next);revision_=revision;return true;
    }
    bool IsCurrent(Handle k)const override{
        auto i=std::lower_bound(segments_.begin(),segments_.end(),k.id,
            [](const Segment&s,uint64_t id){return s.key.id<id;});
        return i!=segments_.end()&&i->key==k;
    }
    Hit Sweep(V p,V delta,Capsule c,Filter f,double time,double dt)const override{
        Hit best;
        if(!c.Valid()||c.radius<1.||!Finite(p)||!Finite(delta)||!std::isfinite(time)||!std::isfinite(dt)||dt<0)return best;
        for(const auto& s:segments_)if(Eligible(s,f)){
            V a=s.a+s.velocity*(time-s.epochSeconds),b=s.b+s.velocity*(time-s.epochSeconds);
            V q=p+delta-s.velocity*dt;
            double rx=c.radius+c.skin+.25,rz=c.halfHeight+c.skin+.25;
            if(std::max(p.x,q.x)+rx<std::min(a.x,b.x)||std::min(p.x,q.x)-rx>std::max(a.x,b.x)||
               std::max(p.z,q.z)+rz<std::min(a.z,b.z)||std::min(p.z,q.z)-rz>std::max(a.z,b.z))continue;
            Hit h=Cast(s,p,delta,c,time,dt);
            if(h.hit&&(!best.hit||h.fraction<best.fraction-1e-7||
               (std::abs(h.fraction-best.fraction)<=1e-7&&h.separation<best.separation)))best=h;
        }
        return best;
    }
    Hit Ray(V p,V delta,Filter f,double time)const override{
        Hit best;
        if(!Finite(p)||!Finite(delta)||!std::isfinite(time)||Len(delta)<1e-6)return best;
        b2RayCastInput in{M(p),M(delta),1};
        for(const auto& s:segments_)if(Eligible(s,f)){
            V d=s.velocity*(time-s.epochSeconds);
            b2Segment shape{M(s.a+d),M(s.b+d)};
            auto q=b2RayCastSegment(&in,&shape,false);
            if(!q.hit||(best.hit&&q.fraction>=best.fraction))continue;
            best.hit=true;best.fraction=q.fraction;best.point=Cm(q.point);best.normal=Unit(Normal(q.normal));
            best.key=s.key;best.kind=s.kind;best.bodyVelocity=s.velocity;best.localAnchor=best.point-s.a-d;
        }
        return best;
    }
    Hit Overlap(V p,Capsule c,Filter f,double time)const override{
        Hit best;
        if(!c.Valid()||!Finite(p)||!std::isfinite(time))return best;
        for(const auto& s:segments_)if(Eligible(s,f)){
            Hit h=Distance(s,p,c,time);h.fraction=0;
            if(h.hit&&(!best.hit||h.separation<best.separation))best=h;
        }
        return best;
    }
    MoveResult Move(const MoveRequest& r)const override{
        MoveResult out;out.center=r.center;
        if(!r.capsule.Valid()||r.capsule.radius<1||!Finite(r.center)||!Finite(r.velocity)||!std::isfinite(r.time)||
           !std::isfinite(r.dt)||r.dt<=0||r.dt>.1||!std::isfinite(r.groundProbe)||r.groundProbe<0||
           !std::isfinite(r.minGroundNormal)||r.minGroundNormal<0||r.minGroundNormal>1)return out;
        out.valid=true;
        Hit initial=Overlap(r.center,r.capsule,r.filter,r.time);
        if(initial.hit){out.initialOverlap=true;out.contacts[0]=initial;out.count=1;return out;}
        V vel=r.velocity;
        auto before=Sweep(r.center,{0,-r.groundProbe},r.capsule,r.filter,r.time,0);
        if(r.allowGroundSnap&&before.hit&&before.normal.z>=r.minGroundNormal&&vel.z<=1e-7){
            if(before.key==r.previousSupport)vel=vel+before.bodyVelocity;
            vel.z=before.bodyVelocity.z-(vel.x-before.bodyVelocity.x)*before.normal.x/before.normal.z;
        }
        double remaining=r.dt,elapsed=0;
        for(unsigned i=0;i<out.contacts.size()&&remaining>1e-10;i++){
            Hit h=Sweep(out.center,vel*remaining,r.capsule,r.filter,r.time+elapsed,remaining);
            if(!h.hit){out.center=out.center+vel*remaining;elapsed+=remaining;remaining=0;break;}
            out.contacts[out.count++]=h;
            if(h.initialOverlap){out.initialOverlap=true;break;}
            double used=remaining*std::clamp(h.fraction,0.,1.);
            out.center=out.center+vel*used;elapsed+=used;remaining-=used;
            V rel=vel-h.bodyVelocity;
            if(Dot(rel,h.normal)>=-1e-5){out.iterationLimit=true;break;}
            // Native Box2D plane velocity clipping, in SI coordinates.
            b2CollisionPlane plane{};
            plane.plane.normal={float(h.normal.x),float(h.normal.z)};
            plane.pushLimit=1e6f;plane.push=1;plane.clipVelocity=true;
            vel=Cm(b2ClipVector(M(rel),&plane,1))+h.bodyVelocity;
            // Box2D float residual can re-hit the same tangent; remove only
            // sub-tolerance numerical inward component (not extra dynamics).
            double inward=Dot(vel-h.bodyVelocity,h.normal);
            if(inward<0&&inward>-.02)vel=vel-h.normal*inward;
        }
        if(remaining>1e-10&&!out.initialOverlap)out.iterationLimit=true;
        auto floor=Sweep(out.center,{0,-r.groundProbe},r.capsule,r.filter,r.time+r.dt,0);
        if(floor.hit&&!floor.initialOverlap&&floor.normal.z>=r.minGroundNormal&&(r.velocity.z<=1e-7||r.allowGroundSnap)){
            out.ground=floor;
            if(r.allowGroundSnap&&r.velocity.z<=1e-7&&!out.iterationLimit&&!out.initialOverlap)
                out.center=out.center+V{0,-r.groundProbe*floor.fraction};
        }
        out.displacement=out.center-r.center;out.velocity=vel;
        return out;
    }
};
}
