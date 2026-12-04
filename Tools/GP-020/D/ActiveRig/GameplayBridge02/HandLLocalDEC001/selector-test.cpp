#include <array>
#include <vector>
#include <string>
#include <cmath>
#include <cstdio>
#include <bit>
#include <cstdint>
#include <limits>
#include <cstdlib>
// Portable value-type stubs, NOT UE or Box2D runtime.
using int32=int; using FName=std::string;
#define TEXT(x) x
struct FMath { static bool IsFinite(double x){return std::isfinite(x);} };
struct FVector { double X,Y,Z; FVector operator-(FVector b)const{return {X-b.X,Y-b.Y,Z-b.Z};} };
bool Finite(FVector v){return std::isfinite(v.X)&&std::isfinite(v.Y)&&std::isfinite(v.Z);}
FVector cross(FVector a,FVector b){return {a.Y*b.Z-a.Z*b.Y,a.Z*b.X-a.X*b.Z,a.X*b.Y-a.Y*b.X};}
struct FTransform { FVector t;std::array<double,4> q;bool rigid=true;
 FVector GetTranslation()const{return t;}
 FVector TransformPositionNoScale(FVector v)const{auto u=FVector{q[0],q[1],q[2]};auto c=cross(u,v);c={2*c.X,2*c.Y,2*c.Z};auto d=cross(u,c);return {v.X+q[3]*c.X+d.X+t.X,v.Y+q[3]*c.Y+d.Y+t.Y,v.Z+q[3]*c.Z+d.Z+t.Z};}
};
bool Rigid(const FTransform& t){return t.rigid&&Finite(t.t);}
template<class T> struct A:std::vector<T>{using std::vector<T>::vector;int Num()const{return int(this->size());}bool IsEmpty()const{return this->empty();}};
namespace Chaos{enum class ImplicitObjectType{Box=1,Sphere=2};}
struct FXZShape {int NativeIndex=0,LeafType=1;A<FTransform> Wrappers;A<FVector> HandLLocalCore49;};
struct FXZBody {FName Bone="hand_l";int AssetIndex=9;A<FXZShape> Shapes;FTransform BodyWorld,MassWorld;};
struct b2Vec2{float x,y;bool operator==(const b2Vec2&)const=default;};
namespace d32::p3{struct DisabledRigBodyProbe {int body=9,shape=0,count=6;float radius=float(0.27500000596046448*.01);std::array<b2Vec2,8> core{};float mass=.49999997f,inertia=.00116732172f,friction=3.0625f,restitution=0;unsigned filter=1024,sourceHandle=257;b2Vec2 center{1,2};bool operator==(const DisabledRigBodyProbe&)const=default;};}
#include "selector.inc"
using d32::p3::DisabledRigBodyProbe;
void check(bool b,const char* s){if(!b){std::printf("FAIL %s\n",s);std::exit(2);}}
int main(){
 const FVector lo={0.401474303150201,-2.4749999940424297,-4.474999978216064},hi={14.351474291228905,2.474999994040727,4.475000009861878};
 const A<FVector> corners={{lo.X,lo.Y,hi.Z},{hi.X,lo.Y,hi.Z},{hi.X,hi.Y,lo.Z},{lo.X,hi.Y,lo.Z}};
 const FTransform body[2]={{{-957.4206357545488,-25.54150440183534,85.23292798267008},{0.7624142169952393,0.09382639825344086,-0.5841740965843201,0.2620339095592499}},{{-956.171985772881,-25.765409250911148,85.40683103928548},{0.7617587447166443,0.09841012954711914,-0.5795483589172363,0.2723284661769867}}};
 const FVector mass[2]={{-955.208619493694,-26.74444276075649,78.29950930157096},{-953.893553002943,-26.987878986781684,78.49838060782051}};
 const uint32_t bits[2][4][2]={{{0xbd8ebc9a,0x3d4e1f1d},{0xbce44152,0xbda579b3},{0x3d8ebc9a,0xbd4e1f1d},{0x3ce44152,0x3da579b3}},{{0xbd8fbb0e,0x3d4c17da},{0xbcddf109,0xbda585c4},{0x3d8fbb0e,0xbd4c17da},{0x3cddf109,0x3da585c4}}};
 FXZShape s;s.HandLLocalCore49=corners;FXZBody b;b.Shapes.push_back(s);
 for(int pose=0;pose<2;++pose){b.BodyWorld=body[pose];b.MassWorld={mass[pose],body[pose].q};DisabledRigBodyProbe x;auto old=x;check(SelectHandLQuad49(true,b,s,x),"pose selection");check(x.count==4,"count");for(int k=0;k<4;++k){check(std::bit_cast<uint32_t>(x.core[k].x)==bits[pose][k][0]&&std::bit_cast<uint32_t>(x.core[k].y)==bits[pose][k][1],"observed float32 bits");}auto y=x;y.count=old.count;y.core=old.core;check(y==old,"nongeometry preserved");std::printf("pose%d exact_float32_quad=PASS nongeometry=PASS\n",pose);}
 int neg=0;
 for(int i=0;i<13;++i){auto bb=b;auto ss=s;DisabledRigBodyProbe x;bool flag=true;switch(i){case 0:flag=false;break;case 1:bb.Bone="hand_r";break;case 2:bb.AssetIndex=10;break;case 3:bb.Shapes.push_back(s);break;case 4:x.body=8;break;case 5:x.shape=1;break;case 6:ss.NativeIndex=1;break;case 7:ss.Wrappers.push_back(body[0]);break;case 8:ss.LeafType=2;break;case 9:ss.HandLLocalCore49.pop_back();break;case 10:x.radius=.003f;break;case 11:bb.BodyWorld.rigid=false;break;case 12:ss.HandLLocalCore49[3].X=std::numeric_limits<double>::quiet_NaN();break;}auto before=x;check(!SelectHandLQuad49(flag,bb,ss,x)&&x==before,"negative unchanged");++neg;}
 std::printf("negative_unchanged=%d/13\n",neg);return 0;
}
