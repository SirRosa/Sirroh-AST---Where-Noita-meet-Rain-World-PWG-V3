
#include <box2d/box2d.h>
#include <bit>
#include <cstdint>
#include <cstdio>
static_assert(sizeof(float)==4);
static_assert(sizeof(b2Vec2)==8);
static bool vecEqual(b2Vec2 a,b2Vec2 b){return a.x==b.x&&a.y==b.y;}
static bool pointsEqual(const b2Vec2* a,const b2Vec2* b,int n){
    for(int i=0;i<n;++i){int found=0;for(int j=0;j<n;++j)found+=vecEqual(a[i],b[j]);if(found!=1)return false;}
    return true;
}
static const double cm[6][2]={{-6.9695665861570433,5.0322639605300452},{-2.7863178205398071,-8.0798525577585281},{4.74594736825577,-6.4674414798925568},{6.9695665861569296,-5.0322639605300594},{2.7863178205396935,8.0798525577585139},{-4.7459473682558837,6.4674414798925426}};
static const double radiusCm=0.27500000596046448;
static b2Vec2 all[6];
static int original(b2Vec2 p){for(int i=0;i<6;++i)if(vecEqual(p,all[i]))return i;return -1;}
static void row(const char* type,int i,b2Vec2 p){
 std::printf("%s i=%d original=%d x=%.9g y=%.9g bits=%08x,%08x\n",type,i,original(p),double(p.x),double(p.y),std::bit_cast<uint32_t>(p.x),std::bit_cast<uint32_t>(p.y));
}
static void run(const char* label,const b2Vec2* in,int n,float r){
 std::printf("CASE %s input_count=%d radius=%.9g radius_bits=%08x\n",label,n,double(r),std::bit_cast<uint32_t>(r));
 for(int i=0;i<n;++i)row("input",i,in[i]);
 const auto hull=b2ComputeHull(in,n);
 std::printf("hull_count=%d\n",hull.count);
 for(int i=0;i<hull.count;++i)row("hull",i,hull.points[i]);
 const bool hullExact=hull.count==n&&pointsEqual(in,hull.points,n);
 std::printf("strict_hull_gate=%d\n",int(hullExact));
 if(hull.count<3){std::printf("polygon=NOT_RUN_INVALID_HULL\n");return;}
 // Diagnostic observation only. The project would stop before this call
 // on a hull mismatch; do not treat a resulting polygon as admission.
 const auto poly=b2MakePolygon(&hull,r);
 for(int i=0;i<poly.count;++i)row("polygon",i,poly.vertices[i]);
 const bool polyExact=poly.count==n&&poly.radius==r&&pointsEqual(in,poly.vertices,n);
 std::printf("polygon_count=%d polygon_radius=%.9g radius_bits=%08x strict_polygon_gate=%d strict_project_gate=%d\n",poly.count,double(poly.radius),std::bit_cast<uint32_t>(poly.radius),int(polyExact),int(hullExact&&polyExact));
}
int main(){
 const auto version=b2GetVersion();
 std::printf("version=%d.%d.%d float_bytes=%zu vec_bytes=%zu\n",version.major,version.minor,version.revision,sizeof(float),sizeof(b2Vec2));
 if(version.major!=3||version.minor!=2||version.revision!=0)return 3;
 for(int i=0;i<6;++i)all[i]={float(cm[i][0]*.01),float(cm[i][1]*.01)};
 const float r=float(radiusCm*.01);
 run("real_hand_l_6",all,6,r);
 const b2Vec2 four[]={all[0],all[1],all[3],all[4]};
 const b2Vec2 rotated[]={all[1],all[3],all[4],all[0]};
 std::printf("cyclic_input_exact=%d\n",int(pointsEqual(four,rotated,4)));
 run("control_4",four,4,r);
 run("control_4_rotated",rotated,4,r);
 return 0;
}
