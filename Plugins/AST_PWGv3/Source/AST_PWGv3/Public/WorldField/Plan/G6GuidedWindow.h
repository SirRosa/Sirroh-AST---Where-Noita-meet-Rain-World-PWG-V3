#pragma once
#include "WorldField/Plan/G3BoundedCandidate.h"
#include "WorldField/Plan/G6GuidedCave.h"

namespace pwg::gp060 {

struct GuidedWindow128 {
    static constexpr int side=128,left=-2,bottom=-2,columns=4,rows=3,w=columns*side,h=rows*side;
    std::vector<uint8_t> voxels;
    int throatCells=0;
    uint8_t entryChoice=0;
    uint64_t fingerprint=0;
};
inline std::optional<GuidedWindow128> buildGuidedWindow128(const field::Config& recipe,
    const field::Registry& registry,const BiomeConfig& biome,uint64_t epoch,uint64_t rev){
    using W=GuidedWindow128;
    auto f=recipe;
    // Renderer identity must not feed back into the approved recipe.
    f.generatorHash=0x52363047454e31ULL;
    if(f.side!=128||f.cellCmNumerator!=10||f.cellCmDenominator!=1)return {};
    GuidedWindow128 out;
    auto& cells=out.voxels;cells.resize(W::w*W::h);
    RegionConfig region{{1,1,200,232,42},11,12,13,650,CaveSurfaceBoundary{0,int64_t(f.seed%2)-1},true};
    region.carveApproach=true;
    bool complete=false;
    for(uint8_t choice=0;choice<8&&!complete;++choice){
        region.entryChoice=choice;
        const GeometryFixtureInput input{region,7,42,epoch,rev,148,610,false,false};
        complete=true;
        for(int z=0;z<W::rows&&complete;++z)for(int x=0;x<W::columns;++x){
            const auto part=buildGeometryFixtureChunk(f,registry,biome,input,{W::left+x,W::bottom+z});
            if(!part){complete=false;break;}
            for(int j=0;j<W::side;++j)for(int i=0;i<W::side;++i)
                cells[(z*W::side+j)*W::w+x*W::side+i]=(*part)->at(uint16_t(i),uint16_t(j))?1:0;
        }
        if(complete)out.entryChoice=choice;
    }
    if(!complete)return {};
    std::vector<uint8_t> native(cells.size());
    for(int x=0;x<W::w;++x){
        const auto top=baseSurface(f,biome,W::left+x/W::side,uint16_t((x%W::side)*20+10));
        if(!top)return {};
        const auto ztop=top->chunkZ*2560+top->zQ;
        for(int y=0;y<W::h;++y)native[size_t(y)*W::w+x]=W::bottom*2560+y*20+10<=ztop;
    }
    guided::prepareGuide(cells,native,W::w,W::h);
    out.throatCells=guided::relaxExistingThroats(cells,W::w,W::h,7);
    guided::keepReadableEntrances(cells,native,W::w,W::h,6);
    guided::prepareGuide(cells,native,W::w,W::h);
    guided::contourField(cells,native,W::w,W::h,W::left*2560,W::bottom*2560,20,f.seed);
    out.throatCells+=guided::relaxExistingThroats(cells,W::w,W::h,7);
    guided::keepReadableEntrances(cells,native,W::w,W::h,6);
    guided::prepareGuide(cells,native,W::w,W::h);
    const auto sky=guided::boundaryReach(cells,W::w,W::h,false);
    const auto rock=guided::boundaryReach(cells,W::w,W::h,true);
    out.fingerprint=14695981039346656037ULL;
    for(size_t p=0;p<cells.size();++p){
        if((!cells[p]&&!sky[p])||(cells[p]&&!rock[p]))return {};
        out.fingerprint=(out.fingerprint^cells[p])*1099511628211ULL;
    }
    return out;
}
inline std::optional<BoundedGeometryCandidate> admitGuided128(const field::Config& f,
    std::shared_ptr<const field::Registry> registry,const GuidedWindow128& shape,
    const field::a2::ActiveSet& active,uint64_t epoch,uint64_t rev,int& lift,int* reason=nullptr){
    const auto set=[&](int code){if(reason)*reason=code;};
    set(10);
    using W=GuidedWindow128;
    if(!registry||!active.accepts(f)||f.side!=128||shape.voxels.size()!=size_t(W::w)*W::h)return {};
    constexpr int startX=-40-W::left*W::side;
    int originFloor=-10000;
    for(int y=W::h-1;y>=0;--y)if(shape.voxels[size_t(y)*W::w+startX]){
        originFloor=y+W::bottom*W::side+1;break;
    }
    if(originFloor==-10000){set(20);return {};}
    // Presentation origin only: move the entire mask by the same number
    // of cells to align its surface with the existing pawn start. The
    // shape/fingerprint remain exactly as generated, not flattened.
    lift=1-originFloor;
    field::Chunks chunks;
    for(const auto key:active.resident()){
        std::vector<field::MaterialId> cells(size_t(W::side)*W::side);
        const auto baseX=(key.x-W::left)*W::side,baseZ=(key.z-W::bottom)*W::side-lift;
        for(int z=0;z<W::side;++z)for(int x=0;x<W::side;++x){
            const auto gx=baseX+x,gz=baseZ+z;
            const bool solid=gx>=0&&gx<W::w&&(gz<0||(gz<W::h&&shape.voxels[size_t(gz)*W::w+size_t(gx)]));
            cells[size_t(z)*W::side+x]=solid?7:0;
        }
        auto ch=field::Chunk::create({key,epoch,rev},f.side,std::move(cells),*registry);
        if(!ch){set(30);return {};}
        chunks.emplace(key,std::move(ch));
    }
    auto store=field::FieldStore::create(f,registry,chunks,active.fieldLimits());
    if(!store){set(40);return {};}
    const auto terrain=store->prepare(store->read(),1,1,{},active.owners());
    if(terrain.error!=field::PublishError::None){set(100+int(terrain.error));return {};}
    const auto root=terrain.prepared.preview();
    if(!root||!active.acceptsRoot(*root,epoch)){set(50);return {};}
    size_t runs=0;
    for(auto key:active.owners()){
        const auto c=root->derived(key);if(!c){set(60);return {};}runs+=c->runs.size();
    }
    if(!runs||runs>active.maxRuns()){set(70);return {};}
    set(0);
    return BoundedGeometryCandidate{std::move(chunks),148,610,runs};
}
}
