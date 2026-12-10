// CP764 geometry-only differential at the recorded rejected witness point.
// Root delta was NOT logged: exercise a bounded family, not a reconstruction.
#include "Traversal/GroundObstacleMeasure.h"
#include <iostream>
using namespace pwg::traversal;
struct Fixture final:ClearanceGeometry {
    // Exact local CP764 cells: floor top30, lower wall x210..410,z30..170,
    // free lip x230..390,z240..270. Oriented contour, solid on left.
    std::vector<CollisionEdge> e{
        {{210,30},{-1000,30}},{{210,170},{210,30}},{{410,170},{210,170}},
        {{410,30},{410,170}},{{1000,30},{410,30}},
        {{230,270},{230,240}},{{230,240},{390,240}},
        {{390,240},{390,270}},{{390,270},{230,270}}
    };
    Availability coverage(const Bounds2& b,const View&)const override {
        return b.min.x>=-1000&&b.max.x<=1000&&b.min.z>=-200&&b.max.z<=600?
            Availability::Valid:Availability::Unavailable;
    }
    Interior interior(Vec2 p,const View&)const override{
        return p.z<30||(p.x>=210&&p.x<410&&p.z>=30&&p.z<170)||
            (p.x>=230&&p.x<390&&p.z>=240&&p.z<270)?Interior::Solid:Interior::Air;
    }
    const std::vector<CollisionEdge>& edges()const override{return e;}
};
int main(){
    const Fixture g;
    const View v{{17,1,257,2},397,6,1,true};
    const CapsuleProfile cap{6,30,86,.01};
    const Vec2 p{179.69570,176.56065},hang{177.9,192.52};
    const Vec2 target{230,270},source{210,89.993179};
    const double limit=std::sqrt(2.*981.*std::hypot(p.x-hang.x,p.z-hang.z))/60.;
    auto clear=[&](Vec2 a,Vec2 b){return sweepCapsulePath(v,cap,{{a,0},{b,0}},g,1).evidence.status;};
    if(clear(p,p)!=Availability::Valid)return 1;
    unsigned tested=0,blocked=0,recovered=0,other=0;
    for(int x=-30;x<=30;++x)for(int z=-30;z<=30;++z){
        Vec2 d{x*.1,z*.1};if(std::hypot(d.x,d.z)>limit)continue;
        ++tested;
        const auto old=constrainGroundApproach(v,cap,g,p,d,target,-1,true,true);
        const auto face=constrainGroundApproach(v,cap,g,p,d,source,-1,false,false);
        if(old.status==Availability::Removed){
            ++blocked;
            if(face.status==Availability::Valid&&face.blocked==1&&face.delta.x==0&&
               face.delta.z==d.z&&clear(p,p+face.delta)==Availability::Valid)++recovered;
            else ++other;
        }
    }
    const auto old=constrainGroundApproach(v,cap,g,p,{1,1},target,-1,true,true);
    const auto face=constrainGroundApproach(v,cap,g,p,{1,1},source,-1,false,false);
    std::cout<<"CAPTURED_POS=("<<p.x<<","<<p.z<<") max_delta="<<limit
             <<" sampled="<<tested<<" old_removed="<<blocked<<" source_wall_clear="<<recovered
             <<" other="<<other<<" sample_old="<<int(old.status)
             <<" sample_source="<<int(face.status)<<" source_blocked="<<unsigned(face.blocked)
             <<" source_delta=("<<face.delta.x<<","<<face.delta.z<<")\n";
    return blocked&&recovered==blocked&&old.status==Availability::Removed&&face.status==Availability::Valid&&
        face.blocked==1&&face.delta.x==0&&face.delta.z==1?0:2;
}
