// CP100 candidate: verified upper convex corner slide, not a second solver.
// Standalone portable test using the real clearance query. NOT integrated.
#include "Traversal/GroundObstacleMeasure.h"
#include <iostream>
using namespace pwg::traversal;
GroundApproachStep constrainLowerDrop(const View& v,const CapsuleProfile& capsule,
    const ClearanceGeometry& g,Vec2 center,Vec2 delta,Vec2 front,int side){
    GroundApproachStep out;
    if(!capsule.valid()||!center.finite()||!delta.finite()||!front.finite()||
       (side!=-1&&side!=1)||std::hypot(delta.x,delta.z)>10.001)return out;
    auto clear=[&](Vec2 step){return sweepCapsulePath(v,capsule,{{center,0},{center+step,0}},g,1).evidence.status;};
    out.status=clear(delta);
    if(out.status==Availability::Valid){out.delta=delta;return out;}
    if(out.status!=Availability::Removed||delta.z>=0||side*delta.x<0)return out;
    const auto start=clear({});
    if(start!=Availability::Valid){out.status=start;return out;}
    if(g.edges().size()>512){out.status=Availability::Unavailable;return out;}
    bool top=false,wall=false;
    for(const auto& e:g.edges()){
        if(e.a.z==front.z&&e.b.z==front.z&&e.a.x>e.b.x&&
            (side>0?e.a.x==front.x:e.b.x==front.x))top=true;
        if(e.a.x==front.x&&e.b.x==front.x&&std::max(e.a.z,e.b.z)==front.z&&
            std::min(e.a.z,e.b.z)<front.z)wall=true;
    }
    if(!top||!wall)return out;
    const auto inner=g.interior({front.x-side*.1,front.z-.1},v);
    const auto outer=g.interior({front.x+side*.1,front.z-.1},v);
    const auto ai=g.interior({front.x-side*.1,front.z+.1},v);
    const auto ao=g.interior({front.x+side*.1,front.z+.1},v);
    if(inner==Interior::Unknown||outer==Interior::Unknown||ai==Interior::Unknown||ao==Interior::Unknown){
        out.status=Availability::Unavailable;return out;
    }
    if(inner!=Interior::Solid||outer!=Interior::Air||ai!=Interior::Air||ao!=Interior::Air)return out;
    const double r=capsule.radiusCm,stem=capsule.halfHeightCm-r,eps=capsule.contactToleranceCm;
    const Vec2 offset{center.x-front.x,center.z-stem-front.z};
    const double x=side*offset.x;
    Vec2 normal;
    if(x<=0.&&offset.z>=r-eps&&offset.z<=r+std::hypot(delta.x,delta.z)+eps)normal={0,1};
    else if(x>0.&&offset.z>=0.){
        const double len=std::hypot(offset.x,offset.z);
        if(len<r-eps||len>r+std::hypot(delta.x,delta.z)+eps)return out;
        normal=offset*(1./len);
    }else return out;
    const double into=dot(delta,normal);
    if(into>=0)return out;
    const Vec2 slide=delta-normal*into;
    if(std::hypot(slide.x,slide.z)>std::hypot(delta.x,delta.z)+1.e-6)return out;
    out.status=clear(slide);
    if(out.status==Availability::Valid){out.delta=slide;out.blocked=2;}
    return out;
}
struct Geometry final:ClearanceGeometry{
    std::vector<Bounds2> boxes;std::vector<CollisionEdge> es;
    void add(Bounds2 b){boxes.push_back(b);const Vec2 a=b.min,c=b.max,d{a.x,c.z},e{c.x,a.z};es.insert(es.end(),{{a,e},{e,c},{c,d},{d,a}});}
    Availability coverage(const Bounds2&,const View&)const override{return Availability::Valid;}
    Interior interior(Vec2 p,const View&)const override{for(const auto& b:boxes)if(p.x>b.min.x&&p.x<b.max.x&&p.z>b.min.z&&p.z<b.max.z)return Interior::Solid;return Interior::Air;}
    const std::vector<CollisionEdge>& edges()const override{return es;}
};
int main(){
    const View v{{1,2,3,4},100,1,77,true};const CapsuleProfile c{1,30,86,.01};
    int checks=0,fails=0;
    auto ck=[&](bool ok,const char* label){++checks;if(!ok){++fails;std::cout<<"FAIL "<<label<<"\n";}};
    for(int side:{-1,1})for(int style:{0,1}){
        Geometry g;g.add({{side>0?-200.:0.,style==0?-160.:-20.},{side>0?0.:200.,0.}});
        const Vec2 p{side*(style==0?-2.930:-5.702),style==0?86.541:86.253};
        const Vec2 d{side*(style==0?4.862:4.857),-2.012};
        const auto raw=sweepCapsulePath(v,c,{{p,0},{p+d,0}},g,1).evidence.status;
        ck(raw==Availability::Removed,"CP99 exact failed interval");
        auto a=constrainLowerDrop(v,c,g,p,d,{0,0},side);
        ck(a.status==Availability::Valid&&a.blocked==2&&a.delta.z>=-1.e-6,"bounded floor slide");
        ck(sweepCapsulePath(v,c,{{p,0},{p+a.delta,0}},g,1).evidence.status==Availability::Valid,"real projected sweep");
        const Vec2 q{side*15.,56.+std::sqrt(30.*30.-15.*15.)+.02};
        const auto b=constrainLowerDrop(v,c,g,q,{side*2.,-6.},{0,0},side);
        ck(b.status==Availability::Valid&&b.blocked==2,"radial corner slide");
        ck(std::hypot(b.delta.x,b.delta.z)<=std::hypot(2.,6.)+1.e-6,"bounded step");
        Geometry blocked=g;blocked.add({{p.x-1,p.z-1},{p.x+1,p.z+1}});
        ck(constrainLowerDrop(v,c,blocked,p,d,{0,0},side).status!=Availability::Valid,"occupied start refuses");
        ck(constrainLowerDrop(v,c,g,p,d,{0,50},side).status!=Availability::Valid,"wrong corner refuses");
    }
    std::cout<<"checks="<<checks<<" fails="<<fails<<"\n";return fails?1:0;
}
