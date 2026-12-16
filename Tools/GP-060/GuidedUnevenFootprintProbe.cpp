#include "WorldField/Plan/G6UnevenFootprint.h"
#include <iostream>
using namespace pwg::traversal;
struct Terrain final:ClearanceGeometry{
 struct Cell{double a,b,z;};
 std::vector<Cell> tops;std::vector<CollisionEdge> all;bool roof=false;
 explicit Terrain(std::vector<Cell> rows,bool lowRoof=false):tops(std::move(rows)),roof(lowRoof){
  for(size_t i=0;i<tops.size();++i){
   const auto& c=tops[i];
   all.push_back({{c.b,c.z},{c.a,c.z}});
   if(!i||tops[i-1].b!=c.a)all.push_back({{c.a,-200},{c.a,c.z}});
   if(i+1==tops.size()||tops[i+1].a!=c.b)all.push_back({{c.b,c.z},{c.b,-200}});
   else if(tops[i+1].z!=c.z)all.push_back({{c.b,c.z},{c.b,tops[i+1].z}});
  }
  if(roof)all.push_back({{-10,140},{90,140}});
 }
 Availability coverage(const Bounds2&,const View&)const override{return Availability::Valid;}
 Interior interior(Vec2 p,const View&)const override{
  if(roof&&p.z>=140.&&p.x>=-10.&&p.x<90.)return Interior::Solid;
  for(const auto& r:tops)if(p.x>=r.a&&p.x<r.b&&p.z<=r.z)return Interior::Solid;
  return Interior::Air;
 }
 const std::vector<CollisionEdge>& edges()const override{return all;}
};
int main(){
 const View v{{601,1,256,2},1,1,1,true};
 const CapsuleProfile capsule{1,30.,86.,.01};
 using pwg::gp060::findUnevenFootprint;
 const std::vector<Terrain::Cell> user{{0,10,10},{10,30,20},{30,50,30},{50,70,40}};
 Terrain ramp(user),roof(user,true),gap({{0,10,10},{20,30,20},{30,50,30},{50,70,40}});
 Terrain high({{0,10,10},{10,30,30},{30,50,40},{50,70,50}}),flat({{0,100,10}});
 for(double desired:{43.768,60.732}){
   const auto result=findUnevenFootprint(v,capsule,ramp,{0,10},1,desired,10.);
   if(!result||result->depth!=70.||result->relief!=30.||result->stand.floor.a.z!=40.)return 1;
   std::cout<<"profile="<<desired<<" accepted_connected_width="<<result->depth<<" relief="<<result->relief
            <<" support_z="<<result->stand.floor.a.z<<" actual_center_x="<<result->stand.capsuleCenter.x<<'\n';
 }
 if(findUnevenFootprint(v,capsule,roof,{0,10},1,43.768,10.))return 2;
 if(findUnevenFootprint(v,capsule,gap,{0,10},1,43.768,10.))return 3;
 if(findUnevenFootprint(v,capsule,high,{0,10},1,43.768,10.))return 4;
 if(!findUnevenFootprint(v,capsule,flat,{0,10},1,43.768,10.))return 5;
 std::vector<Terrain::Cell> mirror;for(const auto& r:user)mirror.push_back({-r.b,-r.a,r.z});
 std::reverse(mirror.begin(),mirror.end());const Terrain other(std::move(mirror));
 const auto flip=findUnevenFootprint(v,capsule,other,{0,10},-1,43.768,10.);
 if(!flip||flip->depth!=70.||flip->stand.capsuleCenter.x>=0.)return 6;
 std::cout<<"flat_ok=1 mirrored_ok=1 gap_rejected=1 roof_rejected=1 big_step_rejected=1 scope=collision_geometry_only\n";
}
