#pragma once
#include "WorldField/Plan/G3BoundedCandidate.h"
#include "WorldField/Plan/G6GuidedCave.h"

namespace pwg::gp060 {

struct GuidedWindow128 {
    static constexpr int side=128,left=-2,bottom=-2,columns=4,rows=3,w=columns*side,h=rows*side;
    std::vector<uint8_t> voxels;
    int throatCells=0;
    uint8_t entryChoice=0;
    int64_t entranceRegionX=0;
    uint64_t fingerprint=0;
};
// The existing recipe keeps its original default layout. A guarded caller may
// reject an otherwise valid layout and check the next entrance of the same seed.
template<class Evaluate>
inline std::optional<GuidedWindow128> buildGuidedWindow128With(const field::Config& recipe,
    const field::Registry& registry,const BiomeConfig& biome,uint64_t epoch,uint64_t rev,
    Evaluate&& evaluate,size_t maxCompletedLayouts=32,bool alternateEntranceFirst=false){
    if(!maxCompletedLayouts||maxCompletedLayouts>32)return {};
    size_t completed=0;
    using W=GuidedWindow128;
    auto f=recipe;
    // Renderer identity must not feed back into the approved recipe.
    f.generatorHash=0x52363047454e31ULL;
    if(f.side!=128||f.cellCmNumerator!=10||f.cellCmDenominator!=1)return {};
    std::vector<uint8_t> native(size_t(W::w)*W::h);
    for(int x=0;x<W::w;++x){
        const auto top=baseSurface(f,biome,W::left+x/W::side,uint16_t((x%W::side)*20+10));
        if(!top)return {};
        const auto ztop=top->chunkZ*2560+top->zQ;
        for(int z=0;z<W::h;++z)native[size_t(z)*W::w+x]=W::bottom*2560+z*20+10<=ztop;
    }
    const auto hasUnderground=[&](const std::vector<uint8_t>& cells){
        // This is a cave preview. A surface ravine alone must not count
        // as a cave. Count substantial open space underneath a roof, not
        // whether a pawn can traverse it or whether it has a specific style.
        int area=0,columns=0;
        for(int x=5;x<W::w-5;++x){
            int rockAbove=0,run=0,under=0;
            for(int z=W::h-1;z>=4;--z){
                const auto p=size_t(z)*W::w+x;
                if(cells[p]){++rockAbove;run=0;continue;}
                if(rockAbove<12||!native[p]||cells[p-5]||cells[p+5]){run=0;continue;}
                if(++run==10)under+=10;else if(run>10)++under;
            }
            area+=under;columns+=under>0;
        }
        return area>=1500&&columns>=48;
    };
    const int64_t first=int64_t(f.seed%2)-1;
    // Keep an already successful primary layout exactly as generated.
    // Retry entrances on the same seed only where the cave does not survive
    // the existing reachability and wall-shape passes.
    const std::array<int64_t,4> regions{first,first==-1?0:-1,-2,1};
    GeometryWeatherScratch weather(f);
    for(const auto entrance:regions)for(uint8_t choice=0;choice<8;++choice){
        if(completed==maxCompletedLayouts)return {};
        RegionConfig region{{1,1,200,232,42},11,12,13,650,CaveSurfaceBoundary{0,entrance},true};
        region.carveApproach=true;region.entryChoice=choice;
        const GeometryFixtureInput input{region,7,42,epoch,rev,148,610,false,false};
        GuidedWindow128 out;out.entryChoice=choice;out.entranceRegionX=entrance;
        auto& cells=out.voxels;cells.resize(native.size());
        bool complete=true;
        for(int z=0;z<W::rows&&complete;++z)for(int x=0;x<W::columns;++x){
            const auto part=buildGeometryFixtureChunk(f,registry,biome,input,{W::left+x,W::bottom+z},&weather);
            if(!part){complete=false;break;}
            for(int j=0;j<W::side;++j)for(int i=0;i<W::side;++i)
                cells[(z*W::side+j)*W::w+x*W::side+i]=(*part)->at(uint16_t(i),uint16_t(j))?1:0;
        }
        if(!complete)continue;
        guided::prepareGuide(cells,native,W::w,W::h);
        if(!hasUnderground(cells))continue;
        out.throatCells=guided::relaxExistingThroats(cells,W::w,W::h,7);
        guided::keepReadableEntrances(cells,native,W::w,W::h,6);
        guided::prepareGuide(cells,native,W::w,W::h);
        guided::contourField(cells,native,W::w,W::h,W::left*2560,W::bottom*2560,20,f.seed);
        out.throatCells+=guided::relaxExistingThroats(cells,W::w,W::h,7);
        guided::keepReadableEntrances(cells,native,W::w,W::h,6);
        guided::prepareGuide(cells,native,W::w,W::h);
        if(!hasUnderground(cells))continue;
        const auto sky=guided::boundaryReach(cells,W::w,W::h,false);
        const auto rock=guided::boundaryReach(cells,W::w,W::h,true);
        out.fingerprint=14695981039346656037ULL;
        for(size_t p=0;p<cells.size();++p){
            if((!cells[p]&&!sky[p])||(cells[p]&&!rock[p])){complete=false;break;}
            out.fingerprint=(out.fingerprint^cells[p])*1099511628211ULL;
        }
        if(complete){
            ++completed;
            if(auto accepted=evaluate(std::move(out)))return accepted;
            if(alternateEntranceFirst||completed==maxCompletedLayouts)break;
        }
    }
    return {};
}
inline std::optional<GuidedWindow128> buildGuidedWindow128(const field::Config& recipe,
    const field::Registry& registry,const BiomeConfig& biome,uint64_t epoch,uint64_t rev){
    return buildGuidedWindow128With(recipe,registry,biome,epoch,rev,
        [](GuidedWindow128 candidate)->std::optional<GuidedWindow128>{return candidate;},1);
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
