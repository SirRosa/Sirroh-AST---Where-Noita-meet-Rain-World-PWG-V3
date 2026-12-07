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
int main(){try{run(128,10,0);run(256,5,0);run(128,10,17);run(256,5,17);std::cout<<"SHOWCASE_FIELD_PASS\n";}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
