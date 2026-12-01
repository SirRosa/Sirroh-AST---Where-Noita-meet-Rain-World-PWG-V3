#pragma once
#include "WorldField/LifecycleA2.h"
#include "WorldField/RasterA2.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <queue>
#include <tuple>

namespace f6 {
using namespace pwg::field;
namespace A1=pwg::field::a1;namespace A2=pwg::field::a2;
using Root=std::shared_ptr<const Snapshot>;
inline uint64_t checks=0;
inline void check(bool ok,const char* expr,int line){
    ++checks;if(!ok){std::cerr<<"F6 FAIL line "<<line<<": "<<expr<<'\n';std::exit(1);}
}
#define F6_CHECK(x) ::f6::check(bool(x),#x,__LINE__)
enum class Shape {Thin,Radial,Full,Diagonal};
inline std::shared_ptr<const Registry> registry(){
    return Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
}
inline Config config(uint16_t side,int cm){
    Config c;c.world=6;c.generatorVersion=1;c.generatorHash=0x4636;c.seed=17;c.side=side;c.cellCmNumerator=uint32_t(cm);return c;
}
inline std::vector<Key> owners(bool remote=false){
    std::vector<Key> v{{-1,-1},{-1,0},{0,-1},{0,0}};if(remote)v.push_back({2,0});return v;
}
inline bool between(int v,int lo,int hi){return lo<=v&&v<hi;}
struct Spec {
    uint16_t n=128;int cm=10;Shape shape=Shape::Thin;bool remote=false;unsigned diagonal=9;
    MaterialId before(int x,int z)const noexcept{
        // Cell centers in half-centimetre units. Same physical domain at 128/10 and 256/5.
        const int xx=(2*x+1)*cm,zz=(2*z+1)*cm;
        auto rect=[&](int a,int b,int c,int d){return between(xx,2*a,2*b)&&between(zz,2*c,2*d);};
        bool solid=false;
        switch(shape){
        case Shape::Thin:
            solid=rect(-400,-200,-300,300)||rect(200,400,-300,300)||
                  rect(-200,200,-10,0)||rect(-200,-10,100,200)||rect(10,200,100,200);
            break;
        case Shape::Radial:solid=rect(-480,480,-480,480);break;
        case Shape::Full:solid=between(x,-int(n),int(n))&&between(z,-int(n),int(n));break;
        case Shape::Diagonal:
            if(x>=-1&&x<=0&&z>=-1&&z<=0)solid=(diagonal&(1u<<unsigned((z+1)*2+x+1)))!=0;
            break;
        }
        if(remote&&between(x,2*int(n)+int(n)/4,2*int(n)+int(n)/2)&&
           between(z,int(n)/4,int(n)/2))solid=true;
        return solid?(x<0?MaterialId{7}:MaterialId{42}):MaterialId{0};
    }
    bool removed(int x,int z)const noexcept{
        const int xx=(2*x+1)*cm,zz=(2*z+1)*cm;
        if(shape==Shape::Thin)return between(xx,0,20)&&between(zz,-20,0);
        if(shape==Shape::Radial)return int64_t(xx)*xx+int64_t(zz)*zz<=int64_t(480)*480;
        return false;
    }
    MaterialId after(int x,int z)const noexcept{return removed(x,z)?MaterialId{0}:before(x,z);}
};
inline Chunks chunks(const Spec& s,const Registry& r){
    Chunks result;
    for(int kx=-2;kx<=(s.remote?3:1);++kx)for(int kz=-2;kz<=1;++kz){
        std::vector<MaterialId> cells(size_t(s.n)*s.n);
        for(int z=0;z<s.n;++z)for(int x=0;x<s.n;++x)
            cells[size_t(z)*s.n+size_t(x)]=s.before(kx*int(s.n)+x,kz*int(s.n)+z);
        Key k{kx,kz};auto c=Chunk::create({k,1,1},s.n,std::move(cells),r);F6_CHECK(c);
        result.emplace(k,std::move(c));
    }
    return result;
}
inline std::unique_ptr<FieldStore> makeStore(const Spec& s,const std::shared_ptr<const Registry>& r,Limits limits={}){
    auto store=FieldStore::create(config(s.n,s.cm),r,chunks(s,*r),limits);F6_CHECK(store);
    auto p=store->prepare(store->read(),1,1,{},owners(s.remote));F6_CHECK(p.error==PublishError::None);
    F6_CHECK(store->commit(p.prepared,1)==PublishError::None);return store;
}
inline std::vector<Edit> edits(const Root& root,const Spec& s){
    std::vector<Edit> out;
    // Actual edit list uses integer global cell centers and canonical material
    // IDs from the current root; all edits are solid->air, no implicit air load.
    for(const auto& [key,ch]:root->chunks()){
        Edit e{ch->stamp(),{}};
        for(uint16_t z=0;z<s.n;++z)for(uint16_t x=0;x<s.n;++x){
            int gx=int(key.x)*int(s.n)+x,gz=int(key.z)*int(s.n)+z;
            bool cut=false;
            if(s.shape==Shape::Thin){
                cut=gx>=0&&gx<10/s.cm&&gz>=-10/s.cm&&gz<0;
            }else if(s.shape==Shape::Radial){
                const int ax=(gx*2+1)*s.cm,az=(gz*2+1)*s.cm;
                cut=int64_t(ax)*ax+int64_t(az)*az<=230400;
            }
            if(cut&&ch->at(x,z)!=0)e.cells.push_back({x,z,0});
        }
        if(!e.cells.empty())out.push_back(std::move(e));
    }
    return out;
}
inline size_t editedCells(const std::vector<Edit>& e){size_t n=0;for(const auto& x:e)n+=x.cells.size();return n;}
inline A1::Origin origin(){return {{0,0},1,4};}
inline const std::vector<A2::Tint>& colors(){
    static const std::vector<A2::Tint> v{{7,{48,58,66,255}},{42,{43,91,137,255}}};return v;
}
using Unit=std::tuple<int,int,int>;
using Vertex=std::pair<int,int>;
inline constexpr int DX[4]={1,0,-1,0},DZ[4]={0,1,0,-1};
inline Vertex start(const Unit& e){return {std::get<0>(e),std::get<1>(e)};}
inline Vertex end(const Unit& e){auto [x,z,d]=e;return {x+DX[d],z+DZ[d]};}
inline Unit unit(Vertex a,Vertex b){
    for(int d=0;d<4;++d)if(a.first+DX[d]==b.first&&a.second+DZ[d]==b.second)return {a.first,a.second,d};
    F6_CHECK(false);return {};
}
inline std::set<Unit> expectedEdges(const Spec& s,bool edited){
    // Independent analytic raster oracle on a finite test fixture whose
    // solids are strictly inside the explicitly resident halo.
    std::set<Unit> result;
    auto solid=[&](int x,int z){return (edited?s.after(x,z):s.before(x,z))!=0;};
    for(int x=-2*int(s.n);x<(s.remote?4:2)*int(s.n);++x)
        for(int z=-2*int(s.n);z<2*int(s.n);++z)if(solid(x,z)){
            if(!solid(x,z-1))result.emplace(x,z,0);
            if(!solid(x+1,z))result.emplace(x+1,z,1);
            if(!solid(x,z+1))result.emplace(x+1,z+1,2);
            if(!solid(x-1,z))result.emplace(x,z+1,3);
        }
    return result;
}
inline Key solidOwner(const Unit& e,uint16_t n){
    auto [x,z,d]=e;
    if(d==1||d==2)--x;
    if(d==2||d==3)--z;
    // Independent signed floor division, small bounded fixture coordinates.
    auto divide=[&](int v){return v>=0?v/int(n):-((-v+int(n)-1)/int(n));};
    return {divide(x),divide(z)};
}
inline Unit successor(const Unit& e,const std::set<Unit>& edges){
    const Vertex b=end(e);const int d=std::get<2>(e);
    std::vector<Unit> candidates;
    for(int j=0;j<4;++j){Unit next{b.first,b.second,j};if(edges.count(next))candidates.push_back(next);}
    F6_CHECK(candidates.size()==1||candidates.size()==2);
    if(candidates.size()==1)return candidates.front();
    // At a diagonal pinch two outgoing edges exist. Keep the same solid
    // cell on the left, rather than switching to the diagonally touching cell.
    // Compute solid cell coordinates independently of Contour::Halo.
    auto cell=[](const Unit& u){auto [x,z,k]=u;return Vertex{x-(k==1||k==2),z-(k==2||k==3)};};
    for(const auto& c:candidates)if(cell(c)==cell(e))return c;
    (void)d;F6_CHECK(false);return {};
}
inline void oracle(const Root& root,const Spec& s,bool edited){
    auto all=expectedEdges(s,edited);std::set<Unit> seen,expected;
    const auto active=owners(s.remote);
    for(const auto& e:all)if(std::find(active.begin(),active.end(),solidOwner(e,s.n))!=active.end())expected.insert(e);
    size_t cells=0,solid=0;
    for(const auto& [k,c]:root->chunks()){
        for(uint16_t z=0;z<s.n;++z)for(uint16_t x=0;x<s.n;++x){
            const int gx=int(k.x)*int(s.n)+x,gz=int(k.z)*int(s.n)+z;
            auto want=edited?s.after(gx,gz):s.before(gx,gz);
            F6_CHECK(c->at(x,z)==want);++cells;solid+=want!=0;
        }
    }
    F6_CHECK(cells==(s.remote?24u:16u)*size_t(s.n)*s.n);
    F6_CHECK(solid>0);
    for(auto k:active){
        auto c=root->derived(k);F6_CHECK(c&&c->owner==root->chunks().at(k)->stamp());
        for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx)
            F6_CHECK(c->dependencies[size_t((dz+1)*3+dx+1)]==root->chunks().at({k.x+dx,k.z+dz})->stamp());
        size_t count=0;
        auto world=[&](Point p){return Vertex{int(k.x)*int(s.n)+p.x,int(k.z)*int(s.n)+p.z};};
        for(const auto& r:c->runs){
            F6_CHECK(r.direction<4);
            auto a=world(r.a),b=world(r.b),g0=world(r.ghostBefore),g1=world(r.ghostAfter);
            auto p=a;Unit first{},last{};size_t length=0;
            while(p!=b){
                F6_CHECK(++length<=s.n);
                Unit e{p.first,p.second,int(r.direction)};
                F6_CHECK(expected.count(e)&&solidOwner(e,s.n)==k&&seen.insert(e).second);
                if(length==1)first=e;else F6_CHECK(successor(last,all)==e);
                last=e;p=end(e);
            }
            F6_CHECK(length>0);
            auto prev=unit(g0,a),next=unit(b,g1);
            F6_CHECK(all.count(prev)&&all.count(next));
            F6_CHECK(successor(prev,all)==first&&successor(last,all)==next);
            // Straight runs are maximal within their owning chunk, not across ownership seam.
            F6_CHECK(std::get<2>(prev)!=int(r.direction)||solidOwner(prev,s.n)!=k);
            F6_CHECK(std::get<2>(next)!=int(r.direction)||solidOwner(next,s.n)!=k);
            count+=length;
        }
        F6_CHECK(count==c->unitEdges);
        auto p=A1::render(root,k,origin(),2,size_t(s.n)*s.n,3);F6_CHECK(p.value&&p.value->version.matches(root,2,origin()));
        auto pixels=A2::raster(*p.value,colors(),size_t(s.n)*s.n);F6_CHECK(pixels.value);
        auto g=A1::geometry(root,k,origin(),2,65536);F6_CHECK(g.value&&g.value->runs.size()==c->runs.size());
        for(size_t j=0;j<c->runs.size();++j){
            const auto& a=c->runs[j];const auto& b=g.value->runs[j];
            auto match=[&](Point v,A1::Metres m){auto q=world(v);return std::abs(m.x-double(q.first)*s.cm/100.0)<1e-10&&
                std::abs(m.z-double(q.second)*s.cm/100.0)<1e-10;};
            F6_CHECK(a.direction==b.direction&&match(a.a,b.a)&&match(a.b,b.b)&&match(a.ghostBefore,b.ghostBefore)&&match(a.ghostAfter,b.ghostAfter));
        }
        for(uint16_t z=0;z<s.n;++z)for(uint16_t x=0;x<s.n;++x){
            auto id=root->chunks().at(k)->at(x,z);auto channel=p.value->channels[size_t(z)*s.n+x];
            F6_CHECK(channel<p.value->palette.size()&&p.value->palette[channel].id==id);
            auto color=pixels.value->at(size_t(s.n-1-z)*s.n+x);
            F6_CHECK((id==0&&color.a==0&&color.r==0&&color.g==0&&color.b==0)||
                (id==7&&color.a==255&&color.b==48&&color.g==58&&color.r==66)||
                (id==42&&color.a==255&&color.b==43&&color.g==91&&color.r==137));
        }
    }
    F6_CHECK(seen==expected);
}
inline bool connected(const Root& r,Vertex from,Vertex to,bool solid){
    // Four-connected occupancy query, not an AST traversal/capsule proof.
    const int n=r->config().side,span=2*n;
    std::vector<uint8_t> visited(size_t(span)*span);
    auto allowed=[&](Vertex p){
        if(p.first< -n||p.first>=n||p.second< -n||p.second>=n)return false;
        auto a=address(p.first,p.second,uint16_t(n));if(!a)return false;
        return (r->chunks().at(a->chunk)->at(a->x,a->z)!=0)==solid;
    };
    if(!allowed(from)||!allowed(to))return false;
    std::queue<Vertex> q;
    auto push=[&](Vertex p){if(!allowed(p))return;auto idx=size_t(p.second+n)*span+size_t(p.first+n);
        if(!visited[idx]){visited[idx]=1;q.push(p);}};
    push(from);
    while(!q.empty()){
        auto p=q.front();q.pop();if(p==to)return true;
        for(int d=0;d<4;++d)push({p.first+DX[d],p.second+DZ[d]});
    }
    return false;
}
} // namespace f6
