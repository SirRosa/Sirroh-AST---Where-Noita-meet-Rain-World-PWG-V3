// Offline/review-only descriptor for the observed crate's two simple shapes.
// Proves the X/Z union is one centered rectangle, not arbitrary bounding-box
// approximation. Authored mass is not live inertia/COM evidence.
#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
#include <limits>
#include <optional>
namespace d32::native {
struct XYZ {double x=0,y=0,z=0;};
struct Bounds {XYZ min{},max{};};
struct Projection {XYZ half{},center{};double authoredMass=0,planarInertia=0;};
inline bool finite(XYZ p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
inline std::optional<Bounds> bounds(const std::vector<XYZ>& points){
    if(points.size()<4||points.size()>128)return {};
    Bounds b{points.front(),points.front()};
    for(auto p:points){
        if(!finite(p)||std::abs(p.x)>1000||std::abs(p.y)>1000||std::abs(p.z)>1000)return {};
        b.min.x=std::min(b.min.x,p.x);b.max.x=std::max(b.max.x,p.x);
        b.min.y=std::min(b.min.y,p.y);b.max.y=std::max(b.max.y,p.y);
        b.min.z=std::min(b.min.z,p.z);b.max.z=std::max(b.max.z,p.z);
    }
    if(b.max.x-b.min.x<2||b.max.y-b.min.y<2||b.max.z-b.min.z<2)return {};
    return b;
}
// Exact plane section of a convex hull. Every edge-plane crossing is
// included by all vertex pairs; extra pair intersections remain inside
// the convex. No need to depend on triangle ordering or the mesh bounds.
inline std::vector<XYZ> laneSection(const std::vector<XYZ>& vertices){
    std::vector<XYZ> out;
    if(!bounds(vertices))return out;
    for(size_t i=0;i<vertices.size();++i){
        const auto a=vertices[i];if(a.y==0.)out.push_back(a);
        for(size_t j=i+1;j<vertices.size();++j){
            const auto b=vertices[j];
            if((a.y<0&&b.y>0)||(a.y>0&&b.y<0)){
                const auto t=-a.y/(b.y-a.y);
                out.push_back({a.x+(b.x-a.x)*t,0.,a.z+(b.z-a.z)*t});
            }
        }
    }
    return out;
}
inline std::optional<Bounds> laneBounds(const std::vector<XYZ>& vertices){
    auto points=laneSection(vertices);if(points.size()<4)return {};
    Bounds b{points.front(),points.front()};
    for(auto p:points){
        if(!finite(p))return {};
        b.min.x=std::min(b.min.x,p.x);b.max.x=std::max(b.max.x,p.x);
        b.min.z=std::min(b.min.z,p.z);b.max.z=std::max(b.max.z,p.z);
    }
    if(b.max.x-b.min.x<2||b.max.z-b.min.z<2)return {};
    return b;
}
inline std::optional<Projection> crate(const std::vector<XYZ>& box,const std::vector<XYZ>& convex,double mass){
    if(box.size()!=8||convex.size()!=8||!std::isfinite(mass)||mass<=0||mass>500)return {};
    auto b=bounds(box),c=bounds(convex);if(!b||!c)return {};
    constexpr double E=.001;
    // A convex projected polygon with all four outer corners actually present
    // contains the full rectangle. Check the same single convex, never combine
    // extrema from disconnected shapes.
    for(double x:{c->min.x,c->max.x})for(double z:{c->min.z,c->max.z}){
        if(std::none_of(convex.begin(),convex.end(),[&](XYZ p){return std::abs(p.x-x)<=E&&std::abs(p.z-z)<=E;}))return {};
    }
    // Box's projected union is already contained by that convex rectangle.
    if(b->min.x<c->min.x-E||b->max.x>c->max.x+E||b->min.z<c->min.z-E||b->max.z>c->max.z+E)return {};
    Bounds u=*c;u.min.y=std::min(b->min.y,c->min.y);u.max.y=std::max(b->max.y,c->max.y);
    XYZ center{(u.max.x+u.min.x)*.5,(u.max.y+u.min.y)*.5,(u.max.z+u.min.z)*.5};
    XYZ half{(u.max.x-u.min.x)*.5,(u.max.y-u.min.y)*.5,(u.max.z-u.min.z)*.5};
    // Do not silently relocate the solver center relative to the real asset.
    if(std::abs(center.x)>E||std::abs(center.z)>E||std::abs(center.y)>.05||half.x>=150||half.z>=200)return {};
    // Uniform planar rectangle inertia (kg m^2), not Chaos measured inertia.
    return Projection{half,center,mass,mass*(half.x*half.x+half.z*half.z)*.0001/3};
}
} // namespace d32::native
