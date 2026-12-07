#pragma once
#include "J1DigestA.h"
#include "JointFixtureA.h"

namespace pwg::field::a2 {
// Admission for an entire immutable presentation bundle. No partial owner upload.
inline bool admitContent(const j1::ContentLease& c,const ActiveSet& active)noexcept{
        if(!c||!c->base||!c->unboundPreview||!c->id.job||!c->id.geometryRevision||
           !active.accepts(c->id.origin)||c->owners.size()!=active.owners().size()||c->render.size()!=active.owners().size()||
           c->geometry.size()!=active.owners().size()||c->totalRuns>active.maxRuns()||
           c->invalidated.size()>active.maxRuns()||c->sink.size()>c->unboundPreview->registry().materials().size()||
           c->totalCells!=active.cells()||
           c->id.baseTx!=c->base->transaction()||c->id.nextTx!=c->unboundPreview->transaction()||
           c->id.request.world!=c->unboundPreview->config().world||
           j1prep::validateRoot(*c->unboundPreview,c->id.request.fieldEpoch,active)!=j1prep::Error::None)
            return false;
        size_t runs=0;
        for(size_t i=0;i<active.owners().size();++i){
            const auto key=active.owners()[i];
            const auto& m=c->owners[i];const auto& p=c->render[i];const auto& g=c->geometry[i];
            auto contour=c->unboundPreview->derived(key);
            if(!contour||m.key!=key||!(m.owner==contour->owner)||m.halo!=contour->dependencies||
               p.version.owner!=key||g.version.owner!=key||
               !p.version.matches(c->unboundPreview,c->id.job,c->id.origin)||
               !g.version.matches(c->unboundPreview,c->id.job,c->id.origin)||
               g.runs.size()!=contour->runs.size()||g.runs.size()>active.maxRuns()-runs||
               p.side!=active.side()||p.channels.size()!=size_t(p.side)*p.side||
               p.palette.empty()||p.palette.size()>65536)return false;
            runs+=g.runs.size();
            auto x=relativeAxis(key.x,c->id.origin.chunk.x,0,p.side,c->id.origin.radius);
            auto z=relativeAxis(key.z,c->id.origin.chunk.z,0,p.side,c->id.origin.radius);
            if(!x||!z||p.localX!=*x||p.localZ!=*z)return false;
            const auto& cfg=c->unboundPreview->config();
            const double scale=double(cfg.cellCmNumerator)/double(cfg.cellCmDenominator)/100.0;
            auto point=[&](a1::Metres v,Point d){
                return v.x==double(*x+d.x)*scale&&v.z==double(*z+d.z)*scale;
            };
            for(size_t j=0;j<g.runs.size();++j){
                const auto& v=g.runs[j];const auto& d=contour->runs[j];
                if(v.direction!=d.direction||!point(v.a,d.a)||!point(v.b,d.b)||
                   !point(v.ghostBefore,d.ghostBefore)||!point(v.ghostAfter,d.ghostAfter))return false;
            }
            for(size_t j=0;j<p.palette.size();++j){
                const auto& e=p.palette[j];const auto* material=c->unboundPreview->registry().find(e.id);
                if(!material||material->family!=e.family||material->phase!=e.phase||
                   (j&&p.palette[j-1].id>=e.id))return false;
            }
            const auto chunk=c->unboundPreview->chunks().find(key);
            if(chunk==c->unboundPreview->chunks().end())return false;
            for(uint16_t z0=0;z0<p.side;++z0)for(uint16_t x0=0;x0<p.side;++x0){
                const auto idx=p.channels[size_t(z0)*p.side+x0];
                if(idx>=p.palette.size()||p.palette[idx].id!=chunk->second->at(x0,z0))return false;
            }
        }
        return runs==c->totalRuns&&j1prep::canonicalDigest(*c)==c->id.digest;
    }
}
