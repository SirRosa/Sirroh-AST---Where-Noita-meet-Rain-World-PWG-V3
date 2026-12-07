#include "WorldField/Visual/ShowcaseField.h"
#include "WorldField/Visual/FieldStyle.h"
#include "Physics2D/GP020Terrain/JointViewportWitness32.h"
#include <iostream>
#include <stdexcept>
#include <set>
using namespace pwg::field;
namespace S=pwg::field::visual::showcase;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
namespace V=d32::terrain::viewport;
namespace F=pwg::field::visual;
// Actual authored root / raster / CP11 landmark layout; synthetic CPU samples
// only, explicitly NOT GPU capture or a native acceptance receipt.
void gate(const std::shared_ptr<const Snapshot>& root,const a2::ActiveSet& active,int cm,bool removed){
    auto source=std::make_shared<pwg::j1::ContentView>();
    source->id.nextTx=root->transaction();
    source->id.origin={{0,0},1,2};
    auto b=std::make_shared<pwg::j1::BoundView>();
    b->source=source;b->finalRoot=root;b->id.content=source->id;
    auto layout=V::layout(b,uint16_t(20/cm),uint16_t(10/cm),uint16_t(120/cm));
    check(layout&&layout->removed==removed,"CP11 layout");
    std::vector<a1::RenderPacket> packets;
    for(Key k:active.owners()){
        auto q=a1::render(root,k,{{0,0},1,2},root->transaction(),size_t(root->config().side)*root->config().side,3);
        check(bool(q.value),"CP11 packet");packets.push_back(std::move(*q.value));
    }
    auto batch=F::styledBatch(packets,root,size_t(4)*root->config().side*root->config().side);
    check(bool(batch.value),"CP11 batch");
    auto texel=[&](double x,double z)->std::optional<a2::Pixel>{
        for(size_t i=0;i<packets.size();++i)
            if(auto t=F::expectedTexel(packets[i],(*batch.value)[i],x,z,cm))return t;
        return {};
    };
    constexpr int W=880,H=540;
    constexpr double px=2680./W;
    V::Plan plan;plan.width=W;plan.height=H;
    std::vector<V::Rgb> pixels(size_t(W)*H);
    for(size_t i=0;i<layout->points.size();++i){
        auto q=layout->points[i];int x=int(std::round(W/2.+q.x/px)),y=int(std::round(H/2.-(q.z-440.)/px));
        plan.points[i]={x,y};
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
            auto t=texel((x+dx-W/2.)*px,440.-(y+dy-H/2.)*px);
            check(bool(t),"CP11 sample bounds");
            if(t->a)pixels[size_t(y+dy)*W+x+dx]={t->r,t->g,t->b};
        }
    }
    check(V::valid(plan),"CP11 distinct projected landmarks");
    auto result=V::validateStyledPixels(plan,*layout,pixels,texel);
    check(result.pass,"CP11 synthetic style gate");
}
void run(int n,int cm){
    Config cfg;cfg.world=101;cfg.generatorVersion=1;cfg.generatorHash=8;cfg.seed=17;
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
    gate(root,*active,cm,false);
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
    gate(next,*active,cm,true);
    sample(*next,-40,25,false);sample(*next,40,25,false);sample(*next,0,-350,false);sample(*next,0,-650,true);
    auto after=S::decorations(*next);check(bool(after),"after decor");
    size_t invalid=0,grass=0,roots=0;
    for(const auto& a:*before)if(!S::validAnchor(*next,a)){++invalid;if(a.kind==S::Kind::Grass)++grass;if(a.kind==S::Kind::Root)++roots;}
    for(const auto& a:*after)check(S::validAnchor(*next,a),"stale decorative anchor");
    check(grass>0&&roots>0&&after->size()<before->size(),"destruction not reflected");
    std::cout<<"profile="<<n<<"/"<<cm<<" runs="<<runs<<" counts grass="<<counts[0]<<" roots="<<counts[1]<<" stones="<<counts[2]<<" fungi="<<counts[3]<<" fire="<<counts[4]<<" removed_cells="<<removed<<" invalidated_grass="<<grass<<" invalidated_roots="<<roots<<" after="<<after->size()<<" PASS\n";
}
int main(){try{run(128,10);run(256,5);std::cout<<"SHOWCASE_FIELD_AND_CP11_SYNTHETIC_STYLE_GATE_PASS\n";}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
