#include "WorldField/Plan/G6NaturalBasinRoute.h"
#include <iostream>
using namespace pwg::traversal;
struct Terrain final:ClearanceGeometry{
 struct Cell{double a,b,z;};
 std::vector<Cell> tops;std::vector<CollisionEdge> all;bool roof=false;
 explicit Terrain(std::vector<Cell> rows,bool lowRoof=false):tops(std::move(rows)),roof(lowRoof){
  for(size_t i=0;i<tops.size();++i){
   const auto& c=tops[i];
   all.push_back({{c.b,c.z},{c.a,c.z}});
   if(!i||tops[i-1].b!=c.a)all.push_back({{c.a,-2000},{c.a,c.z}});
   if(i+1==tops.size()||tops[i+1].a!=c.b)all.push_back({{c.b,c.z},{c.b,-2000}});
   else if(tops[i+1].z!=c.z)all.push_back({{c.b,c.z},{c.b,tops[i+1].z}});
  }
  if(roof){
   all.push_back({{300.,-40.},{620.,-40.}});
   all.push_back({{620.,-40.},{620.,-15.}});
   all.push_back({{620.,-15.},{300.,-15.}});
   all.push_back({{300.,-15.},{300.,-40.}});
  }
 }
 Availability coverage(const Bounds2&,const View&)const override{return Availability::Valid;}
 Interior interior(Vec2 p,const View&)const override{
  if(roof&&p.z>=-40.&&p.z<=-15.&&p.x>=300.&&p.x<620.)return Interior::Solid;
  for(const auto& r:tops)if(p.x>=r.a&&p.x<r.b&&p.z<=r.z)return Interior::Solid;
  return Interior::Air;
 }
 const std::vector<CollisionEdge>& edges()const override{return all;}
};

int main(){
 const View view{{601,1,256,2},1,1,1,true};
 const CapsuleProfile cap{1,30.,86.,.01};
 using pwg::gp060::findNaturalBasinRoute;
 const std::vector<Terrain::Cell> steps{{-650.,-220.,0.},{-220.,-70.,-80.},{-70.,80.,-160.},{80.,220.,-240.},{220.,650.,-320.}};
 const Terrain good(steps,true),noRoof(steps),deep({{-650.,-220.,0.},{-220.,650.,-550.}},true);
 using pwg::gp060::nearbyRoundedStand;
 const Terrain shoulder({{-120.,0.,0.},{0.,120.,20.}});
 const Terrain high({{-120.,0.,0.},{0.,120.,40.}});
 const Terrain gap({{-120.,-12.,0.},{0.,120.,20.}});
 const auto near=nearbyRoundedStand(shoulder,view,cap,-7.,0.);
 if(!near||near->floor.a.z!=20.||near->capsuleCenter.x!=-7.||
    nearbyRoundedStand(shoulder,view,cap,-15.,0.)||
    nearbyRoundedStand(high,view,cap,-7.,0.)||
    nearbyRoundedStand(gap,view,cap,-7.,0.))return 11;
 std::cout<<"rounded real adjacent footing PASS; gap, steep/lateral overreach reject\n";
 const Vec2 spawn{-395.,86.05};const Bounds2 area{{-580.,-800.},{600.,30.}};
 pwg::gp060::NaturalBasinRouteStats stats;
 const auto result=findNaturalBasinRoute(good,view,cap,spawn,area,300.,&stats);
 if(!result||result->descent.empty()||result->returnLeg.empty()||
    stats.greatestReversibleRoofedDepth<300.||stats.reachableFromStart<2||stats.returnsToStart<2)return 1;
 if(result->descent.front().from.x!=spawn.x||result->returnLeg.back().to.x!=spawn.x)return 2;
 if(findNaturalBasinRoute(noRoof,view,cap,spawn,area,300.)||
    findNaturalBasinRoute(deep,view,cap,spawn,area,300.))return 3;
 std::cout<<"bounded two-way cave witness; no-roof and overdeep blocked; descent="
          <<result->descent.size()<<" return="<<result->returnLeg.size()<<" scope=geometry_only\n";
}
