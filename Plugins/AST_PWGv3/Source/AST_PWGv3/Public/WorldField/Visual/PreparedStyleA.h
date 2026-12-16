#pragma once
#include "WorldField/Visual/FieldStyle.h"
#include "WorldField/Visual/V2RasterDelta.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "WorldField/Biome/G1Biome.h"
#include "Integration/GP020GP030J1.h"
#include <atomic>

namespace pwg::field::visual {
// Exact immutable upload data, owned by the existing renderer staging slot.
// One worker, one terminal publication; no separate field owner or cache.
class PreparedStyle final {
    const j1::ContentLease content_;
    std::atomic_flag started_{};
    std::atomic<bool> done_{false};
    using Pixels=std::vector<std::vector<a2::Pixel>>;
    std::optional<Pixels> pixels_;
public:
    explicit PreparedStyle(j1::ContentLease c):content_(std::move(c)){}
    const j1::ContentLease& content()const noexcept{return content_;}
    bool done()const noexcept{return done_.load(std::memory_order_acquire);}
    void compute(bool guidedV2=false,bool completeBasin=false)noexcept{
        if(started_.test_and_set(std::memory_order_relaxed))return;
        try{
            if(content_&&content_->unboundPreview){
                const size_t count=size_t(content_->unboundPreview->config().side)*content_->unboundPreview->config().side;
                if(completeBasin){
                    const auto& root=content_->unboundPreview;
                    const auto& packets=content_->render;
                    // The exact ten-owner, 128-cell local plan uses fewer
                    // pixels than the old four-owner, 256-cell worker cap.
                    // Keep all results private until the entire batch matches.
                    if(count==128*128&&(packets.size()==10||(packets.size()==12&&
                        root->config().generatorHash==pwg::gp060::GuidedEgressWorldHash))){
                        Pixels result;result.reserve(packets.size());bool valid=true;
                        const auto weight=[&](Key key,uint16_t xQ,uint16_t){
                            const auto w=pwg::gp060::regionalFamilyWeightB(root->config(),key.x,xQ);
                            valid=valid&&bool(w);return w.value_or(0);
                        };
                        size_t remaining=4u*256u*256u;
                        for(size_t i=0;i<packets.size();++i){
                            const auto& p=packets[i];
                            if(i&&(!(packets[i-1].version.owner<p.version.owner)||
                                p.version.job!=packets[0].version.job||
                                p.version.origin!=packets[0].version.origin)){valid=false;break;}
                            auto r=guidedV2?v2::styledRasterV2(p,root,remaining,weight):styledRaster(p,root,remaining);
                            if(!r.value||!valid||r.value->size()!=count){valid=false;break;}
                            remaining-=r.value->size();result.push_back(std::move(*r.value));
                        }
                        if(valid)pixels_=std::move(result);
                    }
                }else if(count&&count<=256*256&&!content_->render.empty()&&content_->render.size()<=4){
                    if(guidedV2){
                        const auto& root=content_->unboundPreview;
                        const auto& cfg=root->config();
                        Pixels result;result.reserve(content_->render.size());
                        bool valid=true;
                        const auto weight=[&](Key key,uint16_t xQ,uint16_t){
                            const auto w=pwg::gp060::regionalFamilyWeightB(cfg,key.x,xQ);
                            valid=valid&&bool(w);return w.value_or(0);
                        };
                        for(const auto& packet:content_->render){
                            auto r=v2::styledRasterV2(packet,root,count,weight);
                            if(!r.value||!valid){valid=false;break;}
                            result.push_back(std::move(*r.value));
                        }
                        if(valid)pixels_=std::move(result);
                        done_.store(true,std::memory_order_release);return;
                    }
                    auto r=styledBatch(content_->render,content_->unboundPreview,count*content_->render.size());
                    if(r.value)pixels_=std::move(r.value);
                }
            }
        }catch(...){}
        done_.store(true,std::memory_order_release);
    }
    const Pixels* pixels()const noexcept{return done()&&pixels_?&*pixels_:nullptr;}
    size_t cpuBytes()const noexcept{
        size_t bytes=0;
        if(auto p=pixels())for(const auto& item:*p)bytes+=item.size()*sizeof(a2::Pixel);
        return bytes;
    }
    std::optional<j1::RenderTexel> sample(double x,double z)const noexcept{
        const auto* p=pixels();
        if(!p||!content_||!content_->unboundPreview||p->size()!=content_->render.size())return {};
        const auto& cfg=content_->unboundPreview->config();
        const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
        std::optional<j1::RenderTexel> out;
        for(size_t i=0;i<p->size();++i){
            if(auto pixel=expectedTexel(content_->render[i],(*p)[i],x,z,cell)){
                if(out)return {};
                out=j1::RenderTexel{pixel->r,pixel->g,pixel->b,pixel->a};
            }
        }
        return out;
    }
};
}
