#pragma once
// Test-only adapter. Exact F6 fixture functions extracted from Fixture.h at d5e1fcf000d1cc093a638a8c07b3ea76c479c444.
// CI checks textual parity; only fail-closed chunk construction replaces the standalone test assertion.
#include "WorldField/LifecycleA2.h"
#include "WorldField/RasterA2.h"
#include <chrono>
namespace f6render {
using namespace pwg::field;
namespace A1=pwg::field::a1;namespace A2=pwg::field::a2;
using Root=std::shared_ptr<const Snapshot>;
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
        Key k{kx,kz};auto c=Chunk::create({k,1,1},s.n,std::move(cells),r);if(!c)return {};
        result.emplace(k,std::move(c));
    }
    return result;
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

using Clock=std::chrono::steady_clock;
inline double ms(Clock::time_point a,Clock::time_point b){return std::chrono::duration<double,std::milli>(b-a).count();}
struct InitTimes {double construction=0,request=0,derive=0,commit=0;};
inline std::unique_ptr<A2::Lifecycle> make(const Spec& s,InitTimes& times){
    auto start=Clock::now();
    auto reg=registry();if(!reg)return {};
    auto initial=chunks(s,*reg);if(initial.size()!=16)return {};
    auto f=A2::Lifecycle::create(config(s.n,s.cm),reg,std::move(initial));
    times.construction=ms(start,Clock::now());if(!f)return {};
    for(auto k:owners()){
        start=Clock::now();if(f->requestDerived(k)!=A2::Code::Ok)return {};
        auto w=f->take();if(!w)return {};
        times.request+=ms(start,Clock::now());
        auto id=w->generation;start=Clock::now();auto v=A2::derive(*w);w.reset();
        times.derive+=ms(start,Clock::now());start=Clock::now();
        if(f->complete(std::move(v))!=A2::Code::Ok||f->commit(id,f->read()->tick()+1)!=A2::Code::Ok)return {};
        times.commit+=ms(start,Clock::now());
    }
    return f;
}
struct Facts {size_t removed=0,changed=0,rebuilt=0,runs=0,charge=0;uint64_t digest=14695981039346656037ULL;};
// The digest below is diagnostic aggregation of canonical per-chunk hashes and stamps, not a J3 wire digest.
inline bool facts(const Root& root,const Spec& s,bool edited,const Root& prior,Facts& out){
    if(!root||root->chunks().size()!=16||root->config().side!=s.n||
        root->config().cellCmNumerator!=uint32_t(s.cm)||root->config().cellCmDenominator!=1)return false;
    out={};out.charge=A2::rootCharge(*root);
    for(const auto& item:root->chunks()){
        auto k=item.first;const auto& c=item.second;
        if(!c||k.x< -2||k.x>1||k.z< -2||k.z>1||c->side()!=s.n||c->stamp().epoch!=1)return false;
        uint64_t expected=14695981039346656037ULL;hashWord(expected,s.n);
        bool changed=false;
        for(uint16_t z=0;z<s.n;++z)for(uint16_t x=0;x<s.n;++x){
            int gx=int(k.x)*int(s.n)+x,gz=int(k.z)*int(s.n)+z;
            auto before=s.before(gx,gz),want=edited?s.after(gx,gz):before;
            if(c->at(x,z)!=want)return false;
            hashWord(expected,want);
            if(before!=want){changed=true;++out.removed;}
        }
        if(c->contentHash()!=expected||c->stamp().revision!=(changed?2u:1u))return false;
        if(changed)++out.changed;
        if(prior&&((prior->chunks().at(k)!=c)!=changed))return false;
        for(uint64_t word:{uint64_t(k.x),uint64_t(k.z),c->stamp().epoch,c->stamp().revision,expected})hashWord(out.digest,word);
    }
    for(auto k:owners()){
        auto d=root->derived(k);if(!d||!(d->owner==root->chunks().at(k)->stamp()))return false;
        for(int z=-1;z<=1;++z)for(int x=-1;x<=1;++x)
            if(!(d->dependencies[size_t((z+1)*3+x+1)]==root->chunks().at({k.x+x,k.z+z})->stamp()))return false;
        out.runs+=d->runs.size();
        if(prior&&prior->derived(k)!=d)++out.rebuilt;
    }
    if(!edited)return out.removed==0&&out.changed==0;
    const bool thin=s.shape==Shape::Thin;
    return prior&&out.removed==(thin?(s.n==128?1u:4u):(s.n==128?1804u:7232u))&&
        out.changed==(thin?1u:4u)&&out.rebuilt==4&&out.runs==(thin?26u:(s.n==128?128u:240u))&&
        root->transaction()==prior->transaction()+1&&root->tick()==prior->tick()+1;
}
struct EditTimes {double request=0,edit=0;};
inline bool cut(A2::Lifecycle& field,const Spec& s,const Root& prior,std::vector<Edit>& request,EditTimes& times){
    auto start=Clock::now();request=edits(prior,s);times.request=ms(start,Clock::now());
    start=Clock::now();auto result=field.editOffline(request,prior->tick()+1);times.edit=ms(start,Clock::now());
    return result==A2::Code::Ok;
}
} // namespace f6render
