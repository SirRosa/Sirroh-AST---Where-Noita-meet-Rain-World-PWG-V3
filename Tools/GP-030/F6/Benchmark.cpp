#include "Fixture.h"
#include <string>
using namespace f6;
using Clock=std::chrono::steady_clock;
static uint64_t elapsed(Clock::time_point t){return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-t).count());}
int main(int argc,char** argv){
    if(argc!=3)return 2;
    int side=std::stoi(argv[1]);std::string mode=argv[2];
    if((side!=128&&side!=256)||(mode!="thin"&&mode!="radial"))return 2;
    Spec s{uint16_t(side),side==128?10:5,mode=="thin"?Shape::Thin:Shape::Radial,false,9};
    auto r=registry();
    std::cout<<"side,cell_cm,fixture,rep,removed_cells,removed_area_cm2,changed_chunks,rebuilt_consumers,unit_edges,runs,prepare_ns,contour_reextract_ns,packet_ns,raster_ns,geometry_ns,commit_ns,old_root_charge,new_root_charge,two_root_charge,packet_bytes,pixel_bytes,geometry_bytes\n";
    for(int rep=-1;rep<12;++rep){
        auto store=makeStore(s,r);auto old=store->read();auto e=edits(old,s);
        auto start=Clock::now();auto p=store->prepare(old,2,2,e);auto prep=elapsed(start);
        F6_CHECK(p.error==PublishError::None);auto next=p.prepared.preview();
        size_t affected=0,edges=0,runs=0,packetBytes=0,pixelBytes=0,geometryBytes=0;
        uint64_t contourNs=0,packetNs=0,rasterNs=0,geometryNs=0;
        for(auto k:owners()){
            auto d=next->derived(k);F6_CHECK(d);
            if(d!=old->derived(k)){
                ++affected;start=Clock::now();auto extra=contours(next->chunks(),k,s.n,*r);contourNs+=elapsed(start);
                F6_CHECK(extra.value&&extra.value->unitEdges==d->unitEdges&&extra.value->runs.size()==d->runs.size());
            }
            edges+=d->unitEdges;runs+=d->runs.size();
            start=Clock::now();auto packet=A1::render(next,k,origin(),2,size_t(s.n)*s.n,3);packetNs+=elapsed(start);
            F6_CHECK(packet.value);
            packetBytes+=packet.value->channels.capacity()*sizeof(uint16_t)+packet.value->palette.capacity()*sizeof(A1::PaletteEntry);
            start=Clock::now();auto pixels=A2::raster(*packet.value,colors(),size_t(s.n)*s.n);rasterNs+=elapsed(start);
            F6_CHECK(pixels.value);pixelBytes+=pixels.value->capacity()*sizeof(A2::Pixel);
            start=Clock::now();auto g=A1::geometry(next,k,origin(),2,65536);geometryNs+=elapsed(start);
            F6_CHECK(g.value);geometryBytes+=g.value->runs.capacity()*sizeof(A1::MetreRun);
        }
        start=Clock::now();auto result=store->commit(p.prepared,2);auto commitNs=elapsed(start);
        F6_CHECK(result==PublishError::None&&store->read()==next&&old->transaction()==1);
        F6_CHECK(affected==4);
        const auto cells=editedCells(e);
        if(rep>=0)std::cout<<side<<','<<s.cm<<','<<mode<<','<<rep<<','<<cells<<','<<cells*size_t(s.cm)*s.cm
            <<','<<e.size()<<','<<affected<<','<<edges<<','<<runs<<','<<prep<<','<<contourNs<<','<<packetNs<<','<<rasterNs
            <<','<<geometryNs<<','<<commitNs<<','<<A2::rootCharge(*old)<<','<<A2::rootCharge(*next)<<','
            <<A2::rootCharge(*old)+A2::rootCharge(*next)<<','<<packetBytes<<','<<pixelBytes<<','<<geometryBytes<<'\n';
    }
}
