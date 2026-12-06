// D4 independent canonical serialization; no native handles or mutable field.
// SHA primitive is the shared A implementation; independently checked against
// Python hashlib in combined CI. Root/halo/raster/native closure checked separately.
#pragma once
#include "WorldField/J1DigestA.h"
#include "WorldField/ActiveSetA.h"
#include <string>
namespace d32::terrain::digest {
namespace j=pwg::j1;namespace f=pwg::field;
// Independent D-owned serialization of the canonical v1 byte stream.
// Hash primitive reused from A; CI checks independent Python hashlib digest.
inline std::vector<uint8_t> canonicalBytes(const j::ContentView& c){
    std::vector<uint8_t> b;auto u=[&](uint64_t x,size_t n){for(size_t i=0;i<n;++i)b.push_back(uint8_t(x>>(8*i)));};
    auto key=[&](f::Key x){u(uint64_t(x.x),8);u(uint64_t(x.z),8);};
    auto stamp=[&](const f::Stamp& s){key(s.key);u(s.epoch,8);u(s.revision,8);};
    auto point=[&](f::Point p){u(uint32_t(p.x),4);u(uint32_t(p.z),4);};
    for(char ch:std::string("PWG-J1-CONTENT-V1"))u(uint8_t(ch),1);
    auto& root=*c.unboundPreview;auto& cfg=root.config();auto& id=c.id;
    for(uint64_t x:{cfg.world,cfg.generatorVersion,cfg.generatorHash,cfg.seed})u(x,8);
    u(cfg.schema,4);u(cfg.cellCmNumerator,4);u(cfg.cellCmDenominator,4);u(cfg.side,2);
    for(auto x:{id.request.world,id.request.fieldEpoch,id.request.domainEpoch,id.request.id,id.baseTx,id.nextTx,id.geometryRevision})u(x,8);
    key(id.origin.chunk);u(id.origin.revision,8);u(uint32_t(id.origin.radius),4);
    u(root.registry().materials().size(),8);
    for(auto& [mid,m]:root.registry().materials()){
        u(mid,2);u(m.family,2);u(m.phase,2);u(m.density,4);u(m.resistance,4);u(m.traversal,4);u(m.reaction,4);u(m.solid,1);
    }
    u(root.chunks().size(),8);
    for(auto& [ck,ch]:root.chunks()){
        stamp(ch->stamp());u(ch->side(),2);
        for(size_t i=0;i<size_t(ch->side())*ch->side();++i)u(ch->at(uint16_t(i%ch->side()),uint16_t(i/ch->side())),2);
    }
    u(c.owners.size(),8);
    for(auto& owner:c.owners){
        stamp(owner.owner);for(auto& h:owner.halo)stamp(h);
        auto contour=root.derived(owner.key);u(contour->runs.size(),8);
        for(auto& run:contour->runs){point(run.ghostBefore);point(run.a);point(run.b);point(run.ghostAfter);u(run.direction,1);}
    }
    u(c.sink.size(),8);for(auto s:c.sink){u(s.id,2);u(s.removed,8);}
    u(c.invalidated.size(),8);
    for(auto& x:c.invalidated){u(x.fieldEpoch,8);key(x.owner);for(auto& h:x.halo)stamp(h);point(x.start);u(x.direction,1);u(x.originRevision,8);}
    return b;
}

inline bool validateContent(const j::ContentView& c,const f::a2::ActiveSet& active=f::a2::ActiveSet::legacy()){
    if(!c.unboundPreview||!active.acceptsRoot(*c.unboundPreview,c.id.request.fieldEpoch)||c.owners.size()!=active.owners().size()||
       c.totalCells!=active.cells()||c.totalRuns>active.maxRuns()||c.invalidated.size()>active.maxRuns()||c.sink.size()>32768)return false;
    for(const auto& owner:c.owners)if(!c.unboundPreview->derived(owner.key))return false;
    auto b=canonicalBytes(c);f::a2::j1prep::Sha256 h;for(auto v:b)h.byte(v);return h.finish()==c.id.digest;
}
}
