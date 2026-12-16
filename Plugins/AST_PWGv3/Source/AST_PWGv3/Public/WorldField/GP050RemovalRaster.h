// GP-050 D2. Pure preparation against an immutable canonical field root.
// No publication, transaction allocation, tool charge or outcome ledger here.
#pragma once
#include "Integration/GP050ToolIntake.h"
#include "Integration/GP020GP030J1.h"
#include "WorldField/JointFixtureA.h"

namespace pwg::gp050 {
enum class RasterCode : uint8_t { Ready, NoChange, Invalid, Stale, MissingHalo, Bounds };
struct PreparedRemoval {
    RasterCode code=RasterCode::Invalid;
    std::optional<j1::Request> request;
    std::vector<j1::SinkCount> sink;
};

namespace raster_detail {
// Positive divisor; no negation of the dividend.
inline int64_t floorDiv(int64_t v,int64_t d) noexcept {
    const auto q=v/d,r=v%d;
    return q-(r<0);
}
inline int64_t ceilDiv(int64_t v,int64_t d) noexcept {
    const auto q=v/d,r=v%d;
    return q+(r>0);
}
inline constexpr size_t WriterCellCap=32768; // existing J1 removalPlan/owner cap
}

// D1 ToolDefinition id/revision 1/1: disk, inclusive centre-distance test;
// all registry solids removable, no loot, no charge (Sandbox v1).
// RequestId is supplied by the existing authority/dedup path (D3), not derived
// from client sequence here. NoChange returns no request and must not enter J1.
// D4 still owns closure/halo, ordering, retry and topology/run-budget admission.
inline PreparedRemoval prepareRemovalRequest(const ValidatedIntent& intent,
        const j1::Root& root,const field::a2::ActiveSet& active,j1::RequestId requestId) {
    using namespace field;
    using namespace raster_detail;
    const auto fail=[](RasterCode c){return PreparedRemoval{c,{},{}};};
    if(!root||!requestId||!intent.world||!intent.fieldEpoch||!intent.key.domainEpoch||
       !intent.key.principal||!intent.key.pawnGeneration||!intent.key.sequence||
       intent.key.connectionIncarnation.empty()||intent.key.sessionEpoch.empty()||
       !intent.acceptedTick||intent.tool.id!=SandboxRemovalV1.id||
       intent.tool.revision!=SandboxRemovalV1.revision||
       intent.tool.cost!=SandboxRemovalV1.cost||!intent.tool.maxCells||
       !intent.tool.radiusMm||intent.tool.radiusMm>intent.tool.rangeMm)
        return fail(RasterCode::Invalid);
    const auto& cfg=root->config();
    if(cfg.world!=intent.world||root->transaction()!=intent.baseTx)
        return fail(RasterCode::Stale);
    const auto valid=a2::j1prep::validateRoot(*root,intent.fieldEpoch,active);
    if(valid!=a2::j1prep::Error::None)
        return fail(valid==a2::j1prep::Error::MissingHalo?RasterCode::MissingHalo:
                    valid==a2::j1prep::Error::Stale?RasterCode::Stale:RasterCode::Invalid);
    // Only the two supported exact profiles (10 cm/128 and 5 cm/256).
    const int64_t mm=cfg.side==128?100:cfg.side==256?50:0;
    if(!mm||uint64_t(cfg.cellCmNumerator)*10!=uint64_t(mm)*cfg.cellCmDenominator)
        return fail(RasterCode::Invalid);
    const auto& target=intent.target;
    if(target.cell.x>=cfg.side||target.cell.z>=cfg.side||
       target.offsetXmm>=mm||target.offsetZmm>=mm)
        return fail(RasterCode::Invalid);
    const int64_t radius=intent.tool.radiusMm,half=mm/2;
    const int64_t loX=ceilDiv(int64_t(target.offsetXmm)-radius-half,mm);
    const int64_t hiX=floorDiv(int64_t(target.offsetXmm)+radius-half,mm);
    const int64_t loZ=ceilDiv(int64_t(target.offsetZmm)-radius-half,mm);
    const int64_t hiZ=floorDiv(int64_t(target.offsetZmm)+radius-half,mm);
    if(loX>hiX||loZ>hiZ)return fail(RasterCode::NoChange);
    const uint64_t width=uint64_t(hiX-loX+1),height=uint64_t(hiZ-loZ+1);
    // Bound the rectangular scan BEFORE allocating or squaring. A valid disk
    // has both dimensions ~2r/mm; explicit arithmetic guard independent of
    // that fact also protects future changes to the shape rule.
    const size_t cap=std::min({WriterCellCap,active.maxRemovals(),size_t(intent.tool.maxCells)});
    if(!cap||width>WriterCellCap||height>WriterCellCap/width||
       radius>int64_t(WriterCellCap)*mm||
       loX<INT32_MIN||hiX>INT32_MAX||loZ<INT32_MIN||hiZ>INT32_MAX)
        return fail(RasterCode::Bounds);
    const int64_t radius2=radius*radius;
    j1::Request request;
    request.key={intent.world,intent.fieldEpoch,intent.key.domainEpoch,requestId};
    request.authorityPlayer=intent.key.principal;
    request.intentTick=intent.acceptedTick; // server acceptance tick, not historical terrain rewind
    request.baseTransaction=intent.baseTx;
    std::map<MaterialId,uint64_t> counts;
    size_t selected=0;
    for(int64_t dz=loZ;dz<=hiZ;++dz)for(int64_t dx=loX;dx<=hiX;++dx){
        const int64_t x=dx*mm+half-target.offsetXmm,z=dz*mm+half-target.offsetZmm;
        if(x*x+z*z>radius2)continue;
        // Limit the complete shape, even if some selected cells are air.
        if(selected==cap)return fail(RasterCode::Bounds);
        ++selected;
        const auto addr=offset(target.cell,int32_t(dx),int32_t(dz),cfg.side);
        if(!addr)return fail(RasterCode::Bounds);
        // No clipping at the edge of active ownership, even if the halo is air.
        if(!active.owns(addr->chunk))return fail(RasterCode::Bounds);
        const auto it=root->chunks().find(addr->chunk);
        if(it==root->chunks().end()||!it->second)return fail(RasterCode::MissingHalo);
        const auto& chunk=*it->second;
        const auto id=chunk.at(addr->x,addr->z);
        const auto* material=root->registry().find(id);
        if(!material)return fail(RasterCode::Invalid);
        if(!material->solid)continue;
        if(chunk.stamp().revision==UINT64_MAX||intent.baseTx==UINT64_MAX||root->tick()==UINT64_MAX)
            return fail(RasterCode::Bounds);
        request.cells.push_back({*addr,chunk.stamp(),id});
        // At most cap increments in total, so uint64_t cannot overflow.
        ++counts[id];
    }
    if(request.cells.empty())return fail(RasterCode::NoChange);
    // Reuse the exact J1 ordering: chunk key, then local Z, then local X.
    const auto less=[](const j1::RemoveCell& a,const j1::RemoveCell& b){
        return a2::j1prep::addressLess(a.address,b.address);
    };
    std::sort(request.cells.begin(),request.cells.end(),less);
    // offset is injective for a bounded scan; fail closed if that invariant breaks.
    if(std::adjacent_find(request.cells.begin(),request.cells.end(),
          [&](const auto& a,const auto& b){return !less(a,b);})!=request.cells.end())
        return fail(RasterCode::Invalid);
    PreparedRemoval out{RasterCode::Ready,std::move(request),{}};
    for(const auto& [id,count]:counts)out.sink.push_back({id,count});
    return out;
}
} // namespace pwg::gp050
