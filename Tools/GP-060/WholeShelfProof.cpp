#include "WorldField/Plan/G6UnevenFootprint.h"
#include <iostream>
using namespace pwg::traversal;
using namespace pwg::gp060;
class Shelf final : public ClearanceGeometry {
    static constexpr int NotSolid=-999;
    std::array<int,7> top_;
    std::vector<CollisionEdge> edges_;
    bool ceiling_;
    int height(int c) const {return c>=0&&c<7?top_[size_t(c)]:NotSolid;}
public:
    Shelf(std::array<int,7> h,bool roof=false):top_(h),ceiling_(roof){
        for(int i=0;i<7;++i) if(height(i)>NotSolid)
            edges_.push_back({{double(10*(i+1)),double(height(i))},{double(10*i),double(height(i))}});
        for(int i=0;i<=7;++i){
            const int a=height(i-1),b=height(i);
            if(a!=b)edges_.push_back({{double(10*i),double(std::max(-300,std::min(a,b)))},
                                      {double(10*i),double(std::max(a,b))}});
        }
        if(ceiling_)edges_.push_back({{-80,160},{150,160}});
    }
    Availability coverage(const Bounds2&,const View&)const override{return Availability::Valid;}
    Interior interior(Vec2 v,const View&)const override{
        if(ceiling_&&v.z>=160.)return Interior::Solid;
        const int h=height(int(std::floor(v.x/10.)));return h>NotSolid&&v.z<=h&&v.z>=-300.?Interior::Solid:Interior::Air;
    }
    const std::vector<CollisionEdge>& edges()const override{return edges_;}
};
int caseRun(const char* label,const std::array<int,7>& h,bool ceiling=false,double normal=.9){
    const Shelf s(h,ceiling);
    const View v{{601,1,256,2},1,1,1,true};
    const CapsuleProfile b{1,30.,86.,.01};
    int passed=0;
    std::cout<<label;
    for(int i=0;i<7;++i){
        const double x=5.+10.*i,f=h[i];
        if(f==-999){std::cout<<" gap";continue;}
        const Vec2 p{x,f+b.halfHeightCm+.05};
        const bool flat=sweepCapsulePath(v,b,{{p,0.}},s,1,1024).evidence.status==Availability::Valid;
        const auto near=flat?std::optional<CandidateSpawn>{}:nearbyRoundedStand(s,v,b,x,f,normal);
        if(flat||near)++passed;
        std::cout<<" ["<<x<<":"<<(flat?"LEVEL":near?"ROUNDED":"REJECT");
        if(near)std::cout<<":"<<near->floor.a.z;
        std::cout<<"]";
    }
    std::cout<<" count="<<passed<<"/7\n";
    return passed;
}
int main(){
    const int flat=caseRun("flat",{40,40,40,40,40,40,40});
    const int proposal=caseRun("user",{10,20,20,30,30,40,40});
    const int mirrored=caseRun("mirrored",{40,40,30,30,20,20,10});
    const int roof=caseRun("low_roof",{10,20,20,30,30,40,40},true);
    const int gap=caseRun("gap",{40,40,40,-999,40,40,40});
    const int higher=caseRun("above_cap",{40,40,40,80,80,80,80});
    const int measuredProfile=caseRun("engine_default_candidate",{10,20,20,30,30,40,40},false,.71);
    const int measuredMirror=caseRun("engine_default_mirror",{40,40,30,30,20,20,10},false,.71);
    const Shelf connected({40,30,30,40,40,40,40});
    const View v{{601,1,256,2},1,1,1,true};const CapsuleProfile b{1,30.,86.,.01};
    const bool joins=bool(nearbyRoundedStand(connected,v,b,24.,30.,.71));
    const Shelf cut({30,30,-999,40,40,40,40});
    const bool gapLeaks=bool(nearbyRoundedStand(cut,v,b,18.,30.,.71));
    std::cout<<"supported="<<joins<<" gap_leaks="<<gapLeaks<<"\n";
    const Shelf user({10,20,20,30,30,40,40}),mirror({40,40,30,30,20,20,10});
    const Shelf gapShelf({10,20,20,-999,30,40,40}),roofShelf({10,20,20,30,30,40,40},true);
    const auto left=findUnevenFootprint(v,b,user,{0.,10.},1,35.,10.,.71);
    const auto right=findUnevenFootprint(v,b,mirror,{70.,10.},-1,35.,10.,.71);
    const auto gapFootprint=findUnevenFootprint(v,b,gapShelf,{0.,10.},1,35.,10.,.71);
    const auto roofFootprint=findUnevenFootprint(v,b,roofShelf,{0.,10.},1,35.,10.,.71);
    std::cout<<"continuous_left="<<(left?left->depth:0.)<<" continuous_right="<<(right?right->depth:0.)
       <<" relief="<<(left?left->relief:0.)<<" gap="<<bool(gapFootprint)<<" roof="<<bool(roofFootprint)<<"\n";
    return left&&right&&left->depth==70.&&right->depth==70.&&left->relief==30.&&!gapFootprint&&!roofFootprint&&measuredProfile==7&&measuredMirror==7&&joins&&!gapLeaks&&flat==7&&roof==0&&proposal==mirrored&&gap<7&&higher<7?0:1;
}