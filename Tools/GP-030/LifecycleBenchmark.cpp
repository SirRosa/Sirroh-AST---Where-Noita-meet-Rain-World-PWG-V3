#include "WorldField/LifecycleA2.h"
#include "WorldField/RasterA2.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
using namespace pwg::field;
using namespace pwg::field::a2;
using Clock=std::chrono::steady_clock;
static uint64_t ns(Clock::time_point t){return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-t).count());}
static void require(bool b){if(!b){std::cerr<<"lifecycle benchmark invariant failed\n";std::exit(1);}}
static auto fixture(const Registry& r,Key key,uint16_t n){
    std::vector<MaterialId> cells(size_t(n)*n);
    for(int z=0;z<n;++z)for(int x=0;x<n;++x){
        const int gx=int(key.x)*int(n)+x,gz=int(key.z)*int(n)+z;
        const int xx=(gx%96+96)%96,zz=(gz%64+64)%64;
        const int ridge=(xx<48?xx:96-xx)/3;
        cells[size_t(z)*n+size_t(x)]=(zz<8+ridge||zz>47+ridge/2)?MaterialId{7}:MaterialId{0};
    }
    return Chunk::create({key,1,1},n,std::move(cells),r);
}
static void sample(uint16_t n,int rep){
    auto r=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true}});
    Config cfg;cfg.world=1;cfg.generatorVersion=1;cfg.generatorHash=8;cfg.seed=17;
    cfg.side=n;cfg.cellCmNumerator=5;cfg.cellCmDenominator=2;
    auto owner=Lifecycle::create(cfg,r,{});require(bool(owner));
    uint64_t loadNs=0,loadCommitNs=0,deriveNs=0,derivedCommitNs=0;
    uint64_t rasterNs=0,editNs=0,retireNs=0,reloadNs=0,cancelNs=0;
    size_t maxInput=0,maxOutput=0,edges=0,runs=0;
    auto load=[&](Key k,uint64_t& workTime,uint64_t& commitTime){
        auto start=Clock::now();
        require(owner->request({k,1,1})==Code::Ok);
        auto work=owner->take();require(bool(work));auto id=work->generation;
        maxInput=std::max(maxInput,owner->inputBytes());maxOutput=std::max(maxOutput,owner->outputBytes());
        auto c=fixture(*r,k,n);work.reset();
        require(owner->complete({id,BuildError::None,std::move(c),{}})==Code::Ok);
        workTime+=ns(start);start=Clock::now();
        require(owner->commit(id,owner->read()->tick()+1)==Code::Ok);commitTime+=ns(start);
    };
    for(int z=-1;z<=1;++z)for(int x=-2;x<=1;++x)load({x,z},loadNs,loadCommitNs);
    for(Key k:std::array<Key,2>{{{-1,0},{0,0}}}){
        auto start=Clock::now();require(owner->requestDerived(k)==Code::Ok);
        auto work=owner->take();require(bool(work));auto id=work->generation;
        maxInput=std::max(maxInput,owner->inputBytes());maxOutput=std::max(maxOutput,owner->outputBytes());
        auto value=derive(*work);work.reset();require(owner->complete(std::move(value))==Code::Ok);
        deriveNs+=ns(start);start=Clock::now();
        require(owner->commit(id,owner->read()->tick()+1)==Code::Ok);derivedCommitNs+=ns(start);
    }
    auto before=owner->read();const auto retainedBefore=rootCharge(*before);
    auto start=Clock::now();
    for(Key k:std::array<Key,2>{{{-1,0},{0,0}}}){
        auto p=a1::render(before,k,owner->currentOrigin(),1,size_t(n)*n,2);require(bool(p.value));
        auto pixels=raster(*p.value,{{7,{48,58,66,255}}},size_t(n)*n);require(bool(pixels.value));
    }
    rasterNs=ns(start);
    const auto& a=before->chunks().at({-1,0});const auto& b=before->chunks().at({0,0});
    const uint16_t z=n/2,x=n-1;
    auto flip=[](MaterialId id)->MaterialId{return id?MaterialId{0}:MaterialId{7};};
    start=Clock::now();
    require(owner->editOffline({{a->stamp(),{{x,z,flip(a->at(x,z))}}},{b->stamp(),{{0,z,flip(b->at(0,z))}}}},before->tick()+1)==Code::Ok);
    editNs=ns(start);auto after=owner->read();
    for(Key k:std::array<Key,2>{{{-1,0},{0,0}}}){
        edges+=after->derived(k)->unitEdges;runs+=after->derived(k)->runs.size();
    }
    const size_t retainedEstimate=retainedBefore+rootCharge(*after);
    before.reset();after.reset();
    const Key edge{-2,-1};
    // Explicitly remove the only derived dependency before eviction.
    require(owner->beginRetire(edge)==Code::Referenced);
    require(owner->dropDerived({-1,0},owner->read()->tick()+1)==Code::Ok);
    auto old=owner->read();auto c=old->chunks().at(edge);
    require(owner->beginRetire(edge)==Code::Dirty);
    // Modeled receipt only, not disk IO.
    require(owner->recordDurableReceipt({c->stamp(),c->contentHash(),1})==Code::Ok);
    start=Clock::now();
    require(owner->beginRetire(edge)==Code::Ok&&owner->finishRetire(edge,owner->read()->tick()+1)==Code::Ok);
    retireNs=ns(start);require(old->chunks().count(edge)==1&&!owner->read()->chunks().count(edge));old.reset();c.reset();
    uint64_t rc=0;load(edge,reloadNs,rc);reloadNs+=rc;
    start=Clock::now();require(owner->requestDerived({-1,0})==Code::Ok);
    auto w=owner->take();require(bool(w));auto id=w->generation;
    require(owner->cancel(id)==Code::Ok);w.reset();
    require(owner->complete({id,BuildError::Invalid,{},{}})==Code::Stale);
    cancelNs=ns(start);
    std::cout<<n<<','<<rep<<','<<loadNs<<','<<loadCommitNs<<','<<deriveNs<<','<<derivedCommitNs
        <<','<<rasterNs<<','<<editNs<<','<<retireNs<<','<<reloadNs<<','<<cancelNs<<','<<edges<<','<<runs
        <<','<<maxInput<<','<<maxOutput<<','<<retainedEstimate<<'\n';
}
int main(){
    std::cout<<"side,rep,load12_work_ns,load12_commit_ns,derive2_work_ns,derive2_commit_ns,raster2_ns,edit_seam_ns,retire_ns,reload_ns,cancel_ns,edges,runs,max_input_charge,max_output_reservation,retained_two_root_charge\n";
    for(uint16_t n:{uint16_t(128),uint16_t(256)})for(int rep=0;rep<5;++rep)sample(n,rep);
}
