#include "Physics2D/GP020Terrain/JointViewportWitness32.h"
#include "WorldField/Visual/FieldStyle.h"
#include <algorithm>
#include "WorldField/Visual/ShowcaseField.h"
#include <iostream>
#include <stdexcept>
#include <set>
using namespace pwg::field;
namespace S=pwg::field::visual::showcase;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
void run(int n,int cm,uint64_t seed){
    Config cfg;cfg.world=101;cfg.generatorVersion=1;cfg.generatorHash=8;cfg.seed=seed;
    cfg.side=uint16_t(n);cfg.cellCmNumerator=cm;
    auto reg=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    auto active=a2::ActiveSet::create(cfg,{{-1,-1},{-1,0},{0,-1},{0,0}},512);
    check(bool(active),"active");
    auto data=S::chunks(cfg,*reg,1,*active,uint16_t(20/cm),uint16_t(10/cm),uint16_t(120/cm));
    check(data.size()==16,"chunks");
    auto store=FieldStore::create(cfg,reg,std::move(data),active->fieldLimits());
    check(bool(store),"store");
    auto one=store->prepare(store->read(),1,1,{},active->owners());
    check(one.error==PublishError::None,"derive");
    auto root=one.prepared.preview();
    check(store->commit(one.prepared,1)==PublishError::None,"commit1");

    namespace V=d32::terrain::viewport;namespace A=pwg::field::visual;
    const auto origin=pwg::j1::Origin{{0,0},1,2};
    std::vector<std::pair<a1::RenderPacket,std::vector<a2::Pixel>>> packets;
    for(const auto key:active->owners()){
        auto rp=a1::render(root,key,origin,1,size_t(n)*n,65535);
        check(bool(rp.value),"render packet");
        auto px=A::styledRaster(*rp.value,root,size_t(n)*n);check(bool(px.value),"style");
        packets.emplace_back(std::move(*rp.value),std::move(*px.value));
    }
    auto sampleTexel=[&](double x,double z)->std::optional<pwg::j1::RenderTexel>{
        for(const auto& [p,b]:packets)if(auto q=A::expectedTexel(p,b,x,z,cm))return pwg::j1::RenderTexel{q->r,q->g,q->b,q->a};return {};
    };
    V::Layout l;for(int i=0;i<3;++i){
        int half=120/cm;
        int li=(n-half)*(i+1)/4,ri=half+(n-half)*(i+1)/4;
        int a=n-half+half*(i+1)/4,c=half*(i+1)/4;
        auto point=[&](bool right,int x,int z){return V::WorldPoint{(x+(right?0:-n)+.5)*cm,(z+.5)*cm};};
        const int z=20/cm+(10/cm)/2,air=30/cm+(n-1-30/cm)/2;
        l.points[i]=point(false,li,z);l.points[3+i]=point(true,ri,z);
        l.points[6+i]=point(false,a,z);l.points[9+i]=point(true,c,z);
        l.points[12+i]=point(i==2,i==2?ri:li,air);
    }
    const std::array<V::Rgb,15> actual={V::Rgb{92,105,102},V::Rgb{87,99,96},V::Rgb{102,113,111},V::Rgb{145,109,74},V::Rgb{132,96,62},V::Rgb{137,101,66},V::Rgb{74,87,86},V::Rgb{76,87,87},V::Rgb{67,79,78},V::Rgb{117,82,51},V::Rgb{125,89,58},V::Rgb{126,90,59},V::Rgb{0,0,0},V::Rgb{0,0,0},V::Rgb{0,0,0}};
    std::array<V::Rgb,15> expected{};
    for(int i=0;i<15;++i){
        auto p=l.points[i];auto q=sampleTexel(p.x,p.z);check(bool(q),"sample");
        expected[i]={q->r,q->g,q->b};
        std::cout<<"MEDIAN i="<<i<<" world="<<p.x<<","<<p.z<<" expected="<<int(q->r)<<","<<int(q->g)<<","<<int(q->b)<<" actual="<<int(actual[i].r)<<","<<int(actual[i].g)<<","<<int(actual[i].b)<<" distance="<<V::distance(actual[i],expected[i])<<'\n';
        if(i<12&&V::distance(actual[i],expected[i])>38)std::cout<<"FAIL_TEXEL "<<i<<'\n';
        for(int k=0;k<i&&i<12;++k)if(V::distance(expected[i],expected[k])>=48&&V::distance(actual[i],actual[k])<24)std::cout<<"FAIL_PAIR "<<i<<","<<k<<'\n';
    }
    size_t runs=0;for(Key k:active->owners())runs+=root->derived(k)->runs.size();
    check(runs<=512,"runs");
    auto sample=[&](const Snapshot& r,int x,int z,bool expected){
        auto s=S::solidAt(r,x,z);check(s&&*s==expected,"sample");
    };
    for(int x:{-1000,-600,-40,40,600,1000}){
        sample(*root,x,25,true);sample(*root,x,650,false);
    }
    sample(*root,-650,900,true);sample(*root,650,900,false);
    sample(*root,-650,-90,true);sample(*root,650,-90,true);
    sample(*root,0,-90,false);sample(*root,0,-350,false);sample(*root,0,-650,true);
    auto before=S::decorations(*root);
    check(bool(before),"before decorations");
    size_t counts[5]{};for(const auto& a:*before){check(S::validAnchor(*root,a),"invalid anchor");++counts[int(a.kind)];}
    for(size_t c:counts)check(c>0,"missing kind");
    auto second=S::decorations(*root);check(second&&second->size()==before->size(),"repeat");
    for(size_t i=0;i<before->size();++i)check((*before)[i].salt==(*second)[i].salt&&(*before)[i].x==(*second)[i].x&&(*before)[i].z==(*second)[i].z,"repeat salt");
    std::vector<Edit> edits;
    size_t removed=0;
    for(Key k:std::vector<Key>{{-1,0},{0,0}}){
        auto ch=root->chunks().at(k);Edit e{ch->stamp(),{}};
        for(int x=0;x<n;++x)for(int z=20/cm;z<30/cm;++z){
            int xx=int(k.x)*1280+x*cm+cm/2;
            if(xx>=-120&&xx<120){check(ch->at(uint16_t(x),uint16_t(z))!=0,"missing strip");e.cells.push_back({uint16_t(x),uint16_t(z),0});++removed;}
        }
        edits.push_back(std::move(e));
    }
    auto two=store->prepare(root,2,2,edits);
    check(two.error==PublishError::None,"prepare2");auto next=two.prepared.preview();
    check(store->commit(two.prepared,2)==PublishError::None,"commit2");
    sample(*next,-40,25,false);sample(*next,40,25,false);sample(*next,0,-350,false);sample(*next,0,-650,true);
    auto after=S::decorations(*next);check(bool(after),"after decor");
    size_t invalid=0,grass=0,roots=0;
    for(const auto& a:*before)if(!S::validAnchor(*next,a)){++invalid;if(a.kind==S::Kind::Grass)++grass;if(a.kind==S::Kind::Root)++roots;}

    auto same=[](const S::Anchor& a,const S::Anchor& b){return a.kind==b.kind&&a.cell.chunk==b.cell.chunk&&a.cell.x==b.cell.x&&a.cell.z==b.cell.z&&a.x==b.x&&a.z==b.z&&a.salt==b.salt;};
    size_t lost[5]{},added[5]{},kept[5]{},afterCounts[5]{};
    for(const auto& a:*after){
        check(S::validAnchor(*next,a),"stale decorative anchor");
        ++afterCounts[int(a.kind)];
        if(std::none_of(before->begin(),before->end(),[&](const auto& b){return same(a,b);}))++added[int(a.kind)];
    }
    for(const auto& a:*before){
        if(std::none_of(after->begin(),after->end(),[&](const auto& b){return same(a,b);})){
            ++lost[int(a.kind)];
            if(S::validAnchor(*next,a))std::cout<<"VALID_BUT_NOT_REGENERATED kind="<<int(a.kind)<<" x="<<a.x<<" z="<<a.z<<" salt="<<a.salt<<'\n';
        }else ++kept[int(a.kind)];
    }
    for(int k=0;k<5;++k){
        check(counts[k]==lost[k]+kept[k],"before ledger");
        check(afterCounts[k]==added[k]+kept[k],"after ledger");
        std::cout<<"ANCHOR_LEDGER seed="<<seed<<" side="<<n<<" kind="<<k<<" before="<<counts[k]<<" after="<<afterCounts[k]<<" lost="<<lost[k]<<" added="<<added[k]<<" kept="<<kept[k]<<'\n';
    }

    check(grass>0&&roots>0&&after->size()<before->size(),"destruction not reflected");
    std::cout<<"profile="<<n<<"/"<<cm<<" runs="<<runs<<" counts grass="<<counts[0]<<" roots="<<counts[1]<<" stones="<<counts[2]<<" fungi="<<counts[3]<<" fire="<<counts[4]<<" removed_cells="<<removed<<" invalidated_grass="<<grass<<" invalidated_roots="<<roots<<" after="<<after->size()<<" PASS\n";
}
int main(){run(256,5,847);return 0;}
