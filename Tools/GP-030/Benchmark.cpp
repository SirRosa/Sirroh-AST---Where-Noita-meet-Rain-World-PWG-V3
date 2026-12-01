#include "WorldField/ConsumerA1.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
using namespace pwg::field;
using namespace pwg::field::a1;
using Clock=std::chrono::steady_clock;
static uint64_t ns(Clock::time_point start){
    return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count());
}
static void require(bool ok){if(!ok){std::cerr<<"benchmark invariant failed\n";std::exit(1);}}
static const char* status(PublishError e){
    switch(e){case PublishError::None:return "OK";case PublishError::Budget:return "BUDGET";
    case PublishError::Conflict:return "CONFLICT";default:return "UNEXPECTED";}
}
struct Memory {
    size_t rootEstimate=0,cellBytes=0,chunkEstimate=0,contourEstimate=0,edges=0,runs=0;
};
static Memory memory(const std::vector<std::shared_ptr<const Snapshot>>& roots){
    Memory m;std::set<const Snapshot*> seenRoots;std::set<const Chunk*> seenChunks;std::set<const Contour*> seenContours;
    for(const auto& root:roots){
        if(!root||!seenRoots.insert(root.get()).second)continue;
        m.rootEstimate+=sizeof(Snapshot);
        for(const auto& item:root->chunks()){
            // Map payload lower estimate; excludes node links, allocator/control blocks and registry.
            m.rootEstimate+=sizeof(item);
            const auto* c=item.second.get();
            if(seenChunks.insert(c).second){
                m.cellBytes+=c->cellBytes();
                m.chunkEstimate+=sizeof(Chunk)+c->cellBytes();
            }
            auto contour=root->derived(item.first);
            if(contour){
                m.rootEstimate+=sizeof(Key)+sizeof(std::shared_ptr<const Contour>);
                if(seenContours.insert(contour.get()).second){
                    m.contourEstimate+=sizeof(Contour)+contour->runs.capacity()*sizeof(Run);
                    m.edges+=contour->unitEdges;m.runs+=contour->runs.size();
                }
            }
        }
    }
    return m;
}
static MaterialId fixture(int pattern,int gx,int gz){
    if(pattern==0)return 7; // all 12 chunks filled
    if(pattern==2)return ((gx+gz)%2==0)?7:0;
    // Fixed integer cave-like band, period 96x64; coherent across seams.
    const int x=(gx%96+96)%96,z=(gz%64+64)%64;
    const int ridge=(x<48?x:96-x)/3;
    return (z<8+ridge||z>47+ridge/2)?7:0;
}
static bool sample(uint16_t n,int pattern,bool stress,int rep){
    auto r=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true}});
    Config cfg;cfg.world=1;cfg.generatorVersion=1;cfg.generatorHash=8;cfg.seed=17;
    cfg.side=n;cfg.cellCmNumerator=5;cfg.cellCmDenominator=2;
    Limits limits;
    if(stress){limits.unitEdgesPerChunk=2*size_t(n)*n+4*size_t(n);limits.totalRuns=2*limits.unitEdgesPerChunk;}
    auto start=Clock::now();Chunks chunks;size_t occupied=0,activeOccupied=0;
    for(int z=-1;z<=1;++z)for(int x=-2;x<=1;++x){
        Key k{x,z};std::vector<MaterialId> cells(size_t(n)*n);
        for(int j=0;j<n;++j)for(int i=0;i<n;++i){
            const auto id=fixture(pattern,x*int(n)+i,z*int(n)+j);
            cells[size_t(j)*n+size_t(i)]=id;
            if(id){++occupied;if(z==0&&(x==-1||x==0))++activeOccupied;}
        }
        chunks[k]=Chunk::create({k,1,1},n,std::move(cells),*r);require(bool(chunks[k]));
    }
    auto store=FieldStore::create(cfg,r,std::move(chunks),limits);require(bool(store));
    auto initial=store->read();const auto createNs=ns(start);
    start=Clock::now();auto activation=store->prepare(initial,1,1,{},{{-1,0},{0,0}});
    const auto activateNs=ns(start);
    uint64_t activateCommitNs=0,editNs=0,editCommitNs=0,staleNs=0,renderNs=0,geometryNs=0;
    size_t renderBytes=0,geometryBytes=0;
    std::string editStatus="NOT_RUN",staleStatus="NOT_RUN";
    Memory current=memory({initial}),retained=current;
    if(activation.error==PublishError::None){
        start=Clock::now();require(store->commit(activation.prepared,1)==PublishError::None);activateCommitNs=ns(start);
        auto old=store->read();
        auto makeEdit=[&](Key k,uint16_t x){
            const auto& c=old->chunks().at(k);const uint16_t z=uint16_t(n/2);
            const MaterialId id=c->at(x,z)?0:7;
            return Edit{c->stamp(),{{x,z,id}}};
        };
        std::vector<Edit> edits{makeEdit({-1,0},uint16_t(n-1)),makeEdit({0,0},0)};
        // Both candidate preparations use the same immutable root.
        start=Clock::now();auto edited=store->prepare(old,2,2,edits);editNs=ns(start);
        editStatus=status(edited.error);
        if(edited.error==PublishError::None){
            auto stale=store->prepare(old,3,3,edits);require(stale.error==PublishError::None);
            start=Clock::now();require(store->commit(edited.prepared,2)==PublishError::None);editCommitNs=ns(start);
            start=Clock::now();auto rejected=store->commit(stale.prepared,3);staleNs=ns(start);
            staleStatus=status(rejected);require(rejected==PublishError::Conflict);
            auto now=store->read();require(now->transaction()==2&&old->transaction()==1);
            for(const auto& edit:edits){
                auto c=now->chunks().at(edit.expected.key);require(c->stamp().revision==2);
                require(c->at(edit.cells[0].x,edit.cells[0].z)==edit.cells[0].material);
            }
            current=memory({now});retained=memory({old,now});
            // Only two retained gameplay history roots; losing candidate/initial omitted.
            Origin origin{{0,0},1,2};
            start=Clock::now();
            auto l=render(now,{-1,0},origin,1,size_t(n)*n,2);
            auto rr=render(now,{0,0},origin,1,size_t(n)*n,2);renderNs=ns(start);
            require(l.value.has_value()&&rr.value.has_value());
            renderBytes=(l.value->channels.size()+rr.value->channels.size())*sizeof(uint16_t)+
                (l.value->palette.size()+rr.value->palette.size())*sizeof(PaletteEntry);
            start=Clock::now();
            auto gl=geometry(now,{-1,0},origin,1,limits.unitEdgesPerChunk);
            auto gr=geometry(now,{0,0},origin,1,limits.unitEdgesPerChunk);geometryNs=ns(start);
            require(gl.value.has_value()&&gr.value.has_value());
            geometryBytes=(gl.value->runs.size()+gr.value->runs.size())*sizeof(MetreRun);
        }else{require(edited.error==PublishError::Budget);require(store->read()==old);current=memory({old});retained=memory({initial,old});}
    }else{require(activation.error==PublishError::Budget);require(store->read()==initial);}
    std::cout<<n<<','<<(pattern==0?"uniform":pattern==1?"cave":"checker")<<','<<(stress?"stress":"default")<<','<<rep
        <<','<<occupied<<','<<activeOccupied<<','<<limits.unitEdgesPerChunk<<','<<limits.totalRuns
        <<','<<status(activation.error)<<','<<editStatus<<','<<staleStatus<<','<<createNs<<','<<activateNs
        <<','<<activateCommitNs<<','<<editNs<<','<<editCommitNs<<','<<staleNs<<','<<renderNs<<','<<geometryNs
        <<','<<current.edges<<','<<current.runs<<','<<current.cellBytes<<','<<current.chunkEstimate
        <<','<<current.contourEstimate<<','<<current.rootEstimate<<','<<retained.cellBytes<<','<<retained.chunkEstimate
        <<','<<retained.contourEstimate<<','<<retained.rootEstimate<<','<<renderBytes<<','<<geometryBytes<<'\n';
    return activation.error==PublishError::Budget||editStatus=="BUDGET";
}
int main(){
    std::cout<<"side,fixture,limits,rep,halo_solid_cells,active_solid_cells,edge_limit,run_limit,activation,edit,stale,create_ns,activate_prepare_ns,activate_commit_ns,edit_prepare_ns,edit_commit_ns,stale_commit_ns,render_ns,geometry_ns,unit_edges,runs,cell_bytes,chunk_est_bytes,contour_est_bytes,root_est_bytes,retained_cell_bytes,retained_chunk_est_bytes,retained_contour_est_bytes,retained_root_est_bytes,render_payload_bytes,geometry_payload_bytes\n";
    for(uint16_t n:{uint16_t(128),uint16_t(256),uint16_t(512)})for(int p=0;p<3;++p){
        bool rejected=false;
        for(int rep=0;rep<5;++rep)rejected=sample(n,p,false,rep)||rejected;
        if(rejected)for(int rep=0;rep<5;++rep)require(!sample(n,p,true,rep));
    }
}
