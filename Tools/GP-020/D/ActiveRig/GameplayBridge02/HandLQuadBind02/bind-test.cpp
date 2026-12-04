#include <box2d/box2d.h>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstring>
namespace d32::p3 {
#include "body-probe.inc"
}
#include "selected-helper.inc"
using d32::p3::DisabledRigBodyProbe;
struct Receipt{const char* gap="PROBE_REACHED";};
static Receipt route(bool bHandLQuad49,int SelectedHandLQuad49){
    Receipt Reject;
#include "guard.inc"
    return {};
}
static bool eq(b2Vec2 a,b2Vec2 b){return a.x==b.x&&a.y==b.y;}
static bool same(const DisabledRigBodyProbe& a,const DisabledRigBodyProbe& b,bool geom=true){
 if(a.body!=b.body||a.shape!=b.shape||a.sourceHandle!=b.sourceHandle||!eq(a.center,b.center)||a.radius!=b.radius||
 a.mass!=b.mass||a.inertia!=b.inertia||a.friction!=b.friction||a.restitution!=b.restitution||
 a.filter.categoryBits!=b.filter.categoryBits||a.filter.maskBits!=b.filter.maskBits||a.filter.groupIndex!=b.filter.groupIndex)return false;
 if(geom){if(a.count!=b.count)return false;for(int i=0;i<8;++i)if(!eq(a.core[i],b.core[i]))return false;}
 return true;
}
static bool gate(bool flag,int n){return std::strcmp(route(flag,n).gap,"PROBE_REACHED")==0;}
static bool refused(bool flag,int n){return std::strcmp(route(flag,n).gap,"D32_DISABLED_HAND_L_QUAD49_SOURCE_BINDING")==0;}
static int fail(const char* x){std::printf("FAIL %s\n",x);return 2;}
int main(){
 DisabledRigBodyProbe a;
 a.body=9;a.shape=0;a.sourceHandle=257;a.center={float(-955.20861949369396*.01),float(78.299509301570964*.01)};
 a.count=6;a.radius=float(0.27500000596046448*.01);a.mass=float(0.49999997);a.inertia=float(0.00116732172);
 a.friction=3.0625f;a.filter.categoryBits=0x400;
 a.core={{{float(-6.9695665861570433*.01),float(5.0322639605300452*.01)},
 {float(-2.7863178205398071*.01),float(-8.0798525577585281*.01)},
 {float(4.74594736825577*.01),float(-6.4674414798925568*.01)},
 {float(6.9695665861569296*.01),float(-5.0322639605300594*.01)},
 {float(2.7863178205396935*.01),float(8.0798525577585139*.01)},
 {float(-4.7459473682558837*.01),float(6.4674414798925426*.01)}}};
 int hits=0,neg=0;const int idx[]={0,1,3,4};
 for(int start=0;start<6;++start){auto b=a;for(int j=0;j<6;++j)b.core[j]=a.core[(start+j)%6];
 auto before=b;int n=int(SelectHandLQuad49(true,true,true,b));
 if(n!=1||!gate(true,n)||b.count!=4||!same(before,b,false))return fail("cyclic exact");
 for(int j=0;j<4;++j)if(!eq(b.core[j],a.core[idx[j]]))return fail("quad output");++hits;}
 // One ULP changed on each of all twelve coordinates, rotation, reverse order,
 // duplicate point, different identity, flag off; no mutation on nonmatch.
 for(int c=0;c<16;++c){auto b=a;
 if(c<12){float& v=c%2?b.core[c/2].y:b.core[c/2].x;v=std::nextafter(v,1.f);}
 else if(c==12){for(int j=0;j<6;++j){auto q=b.core[j];b.core[j]={-q.y,q.x};}}
 else if(c==13){for(int j=0;j<6;++j)b.core[j]=a.core[5-j];}
 else if(c==14)b.core[5]=b.core[4];else b.body=8;
 auto before=b;int n=int(SelectHandLQuad49(true,true,true,b));
 if(n!=0||!same(before,b)||!refused(true,n))return fail("nonmatch");++neg;}
 for(bool changed:{false,true}){auto b=a;if(changed)b.core[0].x=0;auto before=b;
 int n=int(SelectHandLQuad49(false,true,true,b));if(n||!same(before,b)||!gate(false,n))return fail("flag off");}
 if(!refused(true,2)||!refused(true,0))return fail("count guard");
 std::printf("exact_cyclic=%d different_geometry_or_identity_refused=%d flag_off_unchanged=2 zero_and_duplicate_refused=2 quad_unchanged=1\n",hits,neg);
 return 0;
}
