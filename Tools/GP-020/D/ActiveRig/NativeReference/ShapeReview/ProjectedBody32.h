// Review-only geometry and COM mapping. No native admission or second solver.
// Source: exact B010 authored X/Z geometry; mass must be independently supplied.
#pragma once
#include "RigPlan32.h"
#include <array>
#include <limits>
#include <optional>
#include <vector>

namespace d32::p3 {
enum class ProjectedKind{Circle,Capsule,Convex};
struct ProjectedGeometry{ProjectedKind kind;std::vector<XZ> pointsCm;float radiusCm=0;};
struct ProjectedShape{
    ProjectedKind kind;
    b2Circle circle{};b2Capsule capsule{};b2Polygon polygon{};
    int inputVertices=0,nativeVertices=0;
    double inwardLossCm=0,conservativeExpansionCm=0;
};
inline double segmentDistance(b2Vec2 p,b2Vec2 a,b2Vec2 b){
    const double x=double(b.x)-a.x,y=double(b.y)-a.y,px=double(p.x)-a.x,py=double(p.y)-a.y;
    const double length=x*x+y*y;
    if(length<=0)return std::hypot(px,py);
    const double t=std::clamp((px*x+py*y)/length,0.,1.);
    return std::hypot(px-t*x,py-t*y);
}
inline double outsideHull(b2Vec2 p,const b2Hull& h){
    bool outside=false;double best=std::numeric_limits<double>::infinity();
    for(int i=0;i<h.count;++i){const auto a=h.points[i],b=h.points[(i+1)%h.count];
        outside|=(double(b.x)-a.x)*(double(p.y)-a.y)-(double(b.y)-a.y)*(double(p.x)-a.x)<0;
        best=std::min(best,segmentDistance(p,a,b));
    }
    return outside?best:0.;
}
inline std::optional<ProjectedShape> prepareProjected(const ProjectedGeometry& g,double reviewedExpansionCm){
    // No implicit tolerance or hull shrink: caller explicitly approves a
    // conservative outward rounding budget. Zero = unchanged vertex hull.
    if(!std::isfinite(reviewedExpansionCm)||reviewedExpansionCm<0||reviewedExpansionCm>1.||
       !std::isfinite(g.radiusCm)||g.radiusCm<0||g.pointsCm.empty()||g.pointsCm.size()>B2_MAX_POLYGON_VERTICES||
       !std::all_of(g.pointsCm.begin(),g.pointsCm.end(),[](XZ x){return finite(x)&&std::abs(x.x)<=200&&std::abs(x.z)<=200;}))return {};
    ProjectedShape out{};out.kind=g.kind;out.inputVertices=int(g.pointsCm.size());
    if(g.kind==ProjectedKind::Circle){
        if(g.pointsCm.size()!=1||g.radiusCm<=0||g.radiusCm>100)return {};
        out.circle={meters(g.pointsCm[0]),g.radiusCm*.01f};out.nativeVertices=1;return out;
    }
    if(g.kind==ProjectedKind::Capsule){
        if(g.pointsCm.size()!=2||g.radiusCm<=0||g.radiusCm>100)return {};
        const auto a=meters(g.pointsCm[0]),b=meters(g.pointsCm[1]);
        // Pinned b2CreateCapsuleShape rejects center distance <= linear slop.
        if(b2Length(b2Sub(a,b))<=B2_LINEAR_SLOP)return {};
        out.capsule={a,b,g.radiusCm*.01f};out.nativeVertices=2;return out;
    }
    if(g.kind!=ProjectedKind::Convex||g.radiusCm!=0||g.pointsCm.size()<3)return {};
    std::array<b2Vec2,B2_MAX_POLYGON_VERTICES> v{};
    for(size_t i=0;i<g.pointsCm.size();++i)v[i]=meters(g.pointsCm[i]);
    // Original descriptor is a CCW convex polygon, not arbitrary points.
    for(size_t i=0;i<g.pointsCm.size();++i){
        auto a=v[i],b=v[(i+1)%g.pointsCm.size()];
        if(b2Length(b2Sub(a,b))<=1e-7f)return {};
        for(size_t j=0;j<g.pointsCm.size();++j)if(j!=i&&j!=(i+1)%g.pointsCm.size()){
            if((double(b.x)-a.x)*(double(v[j].y)-a.y)-(double(b.y)-a.y)*(double(v[j].x)-a.x)<=0)return {};
        }
    }
    const auto h=b2ComputeHull(v.data(),out.inputVertices);
    if(h.count<3||!b2ValidateHull(&h))return {};
    // Native hull must contain only original vertices. The exact geometric
    // directed Hausdorff loss of a convex polygon to its sub-hull is the
    // maximum of original vertex distances. Round outward by that amount.
    for(int i=0;i<h.count;++i){
        bool found=false;for(int j=0;j<out.inputVertices;++j)found|=h.points[i].x==v[j].x&&h.points[i].y==v[j].y;
        if(!found)return {};
    }
    double loss=0;for(int i=0;i<out.inputVertices;++i)loss=std::max(loss,outsideHull(v[i],h));
    out.nativeVertices=h.count;out.inwardLossCm=100*loss;
    if(h.count!=out.inputVertices&&reviewedExpansionCm==0)return {};
    const float radius=loss>0?std::nextafter(float(loss+1e-7),std::numeric_limits<float>::infinity()):0.f;
    out.conservativeExpansionCm=100*double(radius);
    if(!std::isfinite(radius)||out.conservativeExpansionCm>reviewedExpansionCm)return {};
    out.polygon=b2MakePolygon(&h,radius);
    // Check native representation covers every original vertex.
    for(int i=0;i<out.inputVertices;++i)if(outsideHull(v[i],h)>double(out.polygon.radius))return {};
    return out;
}
using Vec3=std::array<double,3>;
inline double dot3(const Vec3& a,const Vec3& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
inline Vec3 cross3(const Vec3& a,const Vec3& b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
inline bool finite3(const Vec3& a){return std::all_of(a.begin(),a.end(),[](double x){return std::isfinite(x);});}
inline bool basis3(const std::array<Vec3,3>& a){
    for(int i=0;i<3;++i){if(!finite3(a[i])||std::abs(dot3(a[i],a[i])-1)>1e-6)return false;
        for(int j=0;j<i;++j)if(std::abs(dot3(a[i],a[j]))>1e-6)return false;}
    return std::abs(dot3(cross3(a[0],a[1]),a[2])-1)<1e-6;
}
struct MassProjectionInput{
    double massKg=0;
    Vec3 bodyOriginWorldCm{},comWorldCm{},principalInertiaKgCm2{};
    std::array<Vec3,3> plane{},principalAxesWorld{};
    double solverAngleRad=0;
};
struct ProjectedMass{double massKg=0;XZ localComCm{};double inertiaKgM2=0;};
inline std::optional<ProjectedMass> projectEffectiveMass(const MassProjectionInput& x){
    if(!std::isfinite(x.massKg)||x.massKg<=0||x.massKg>500||!finite3(x.bodyOriginWorldCm)||!finite3(x.comWorldCm)||
       !finite3(x.principalInertiaKgCm2)||!basis3(x.plane)||!basis3(x.principalAxesWorld)||
       !std::isfinite(x.solverAngleRad))return {};
    double I=0;for(int i=0;i<3;++i){if(x.principalInertiaKgCm2[i]<=0)return {};
        const double n=dot3(x.plane[2],x.principalAxesWorld[i]);I+=x.principalInertiaKgCm2[i]*n*n*1e-4;}
    const Vec3 delta{x.comWorldCm[0]-x.bodyOriginWorldCm[0],x.comWorldCm[1]-x.bodyOriginWorldCm[1],x.comWorldCm[2]-x.bodyOriginWorldCm[2]};
    const double u=dot3(delta,x.plane[0]),v=dot3(delta,x.plane[1]),c=std::cos(x.solverAngleRad),s=std::sin(x.solverAngleRad);
    const XZ local{float(c*u+s*v),float(-s*u+c*v)};
    if(!finite(local)||std::hypot(local.x,local.z)>200||!std::isfinite(I)||I<=0||I>1e5)return {};
    return ProjectedMass{x.massKg,local,I};
}
inline bool validProjectedMass(const ProjectedMass& m){
    return std::isfinite(m.massKg)&&m.massKg>0&&m.massKg<=500&&finite(m.localComCm)&&
        std::hypot(m.localComCm.x,m.localComCm.z)<=200&&std::isfinite(m.inertiaKgM2)&&
        m.inertiaKgM2>0&&m.inertiaKgM2<=1e5&&float(m.massKg)>0&&float(m.inertiaKgM2)>0&&
        std::isfinite(1.f/float(m.massKg))&&std::isfinite(1.f/float(m.inertiaKgM2));
}
} // namespace d32::p3
