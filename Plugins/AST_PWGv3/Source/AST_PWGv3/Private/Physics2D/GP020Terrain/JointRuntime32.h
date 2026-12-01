// Owner-thread runtime composition. One existing world/session/clock.
// A owns canonical field and renderer. This layer has no UE or transport dependency.
#pragma once
#include "JointBoundary32.h"
#include "../GP020Topology/AuthorityReceipt32.h"
#include <chrono>
#include <functional>
namespace d32::terrain {
namespace j3 {class PeerBinding;}
class JointRuntime final {
    friend class j3::PeerBinding;
    // One future trusted peer binding per actual runtime epoch; never reset
    // incarnation high-water by reconstructing a portable binding wrapper.
    bool peerBindingClaimed_=false;
    using Time=std::chrono::steady_clock;
    std::unique_ptr<j::IFieldOwner> field_;
    std::unique_ptr<j::IRenderOwner> renderer_;
    j::Root initial_;
    j::FixtureLimits limits_;
    std::unique_ptr<JointBoundary> boundary_;
    Coordinator* clock_=nullptr;
    std::optional<j::RequestKey> request_;
    j::ContentLease content_;
    std::unique_ptr<j::RenderToken> token_;
    std::function<bool(const j::ContentView&)> verify_;
    Time::time_point deadline_{},displayDeadline_{};
    bool renderReady_=false,failed_=false,waitingDisplay_=false;
    j::Code last_=j::Code::NotReady;
    static constexpr auto Timeout=std::chrono::seconds(15);
    void discard() noexcept{
        if(token_)renderer_->discard(*token_);
        token_.reset();content_.reset();request_.reset();renderReady_=false;
    }
    void fail() noexcept{
        if(request_)try{field_->cancel(*request_);}catch(...){}
        discard();failed_=true;last_=j::Code::Poisoned;
        if(boundary_)boundary_->stop();
    }
    j::Code reject(j::Code c){
        if(request_)field_->cancel(*request_);
        discard();last_=c;
        if(!boundary_||!boundary_->committed()||c==j::Code::Poisoned){fail();return last_;}
        return c;
    }
public:
    JointRuntime(std::unique_ptr<j::IFieldOwner> f,std::unique_ptr<j::IRenderOwner> r,j::Root initial,
                 std::function<bool(const j::ContentView&)> verify,j::FixtureLimits limits={}):
        field_(std::move(f)),renderer_(std::move(r)),initial_(std::move(initial)),limits_(limits),verify_(std::move(verify)){
        if(!field_||!renderer_||!initial_||!verify_||initial_->tick()||initial_->transaction())
            throw std::invalid_argument("joint runtime owner");
    }
    ~JointRuntime(){if(request_)try{field_->cancel(*request_);}catch(...){}discard();}
    bool healthy()const noexcept{return !failed_&&(!boundary_||boundary_->healthy());}
    j::Code status()const noexcept{return last_;}
    bool begin(uint64_t domainEpoch,uint64_t fieldEpoch,j::Origin origin){
        if(failed_||request_||boundary_||!domainEpoch||!fieldEpoch)return false;
        try{
            auto out=field_->beginInitial(domainEpoch,origin,limits_);
            if(out.code!=j::Code::Pending){fail();return false;}
            request_=j::RequestKey{initial_->config().world,fieldEpoch,domainEpoch,0};
            deadline_=Time::now()+Timeout;last_=j::Code::Pending;return true;
        }catch(...){fail();return false;}
    }
    // Game-thread pump: asynchronous work and actual render resources are
    // prepared here, outside the fixed simulation callback. Never waits.
    j::Code pump(){
        if(!healthy())return j::Code::Poisoned;
        try{
            auto present=renderer_->pollRetirement();
            if(present!=j::Code::Ok&&present!=j::Code::Pending&&present!=j::Code::NotReady){fail();return last_;}
            if(waitingDisplay_){
                if(interactive())waitingDisplay_=false;
                else if(Time::now()>=displayDeadline_){fail();return last_;}
            }
            if(!request_)return present==j::Code::Pending||present==j::Code::NotReady?present:last_;
            if(Time::now()>=deadline_)return reject(j::Code::Cancelled);
            if(!content_){
                auto p=field_->poll(*request_);
                if(p.code==j::Code::Pending||p.code==j::Code::NotReady)return last_=p.code;
                if(p.code!=j::Code::Ok||!p.lease||!(p.lease->id.request==*request_)||!verify_(*p.lease))
                    return reject(p.code==j::Code::Ok?j::Code::Invalid:p.code);
                content_=std::move(p.lease);
            }
            if(!token_){
                auto staged=renderer_->stage(content_);
                if(staged.code==j::Code::Busy||staged.code==j::Code::Pending||staged.code==j::Code::NotReady)return last_=staged.code;
                if(staged.code!=j::Code::Ok||!staged.token||staged.token->owner()!=renderer_.get()||staged.token->source()!=content_)
                    return reject(staged.code==j::Code::Ok?j::Code::Invalid:staged.code);
                token_=std::move(staged.token);
            }
            auto c=renderer_->pollReady(*token_);
            if(c==j::Code::Pending||c==j::Code::NotReady)return last_=c;
            if(c!=j::Code::Ok)return reject(c);
            renderReady_=true;return last_=j::Code::Ok;
        }catch(...){fail();return last_;}
    }
    bool initialReady()const noexcept{return healthy()&&!boundary_&&renderReady_&&request_&&request_->id==0&&content_&&token_;}
    bool attach(Coordinator& clock){
        if(!initialReady()||clock.tick()!=0)return false;
        try{boundary_=std::make_unique<JointBoundary>(clock,*field_,*renderer_,initial_,limits_);clock_=&clock;return true;}
        catch(...){fail();return false;}
    }
    std::shared_ptr<const ActiveBundle> bundle()const noexcept{return boundary_?boundary_->committed():nullptr;}
    bool interactive()const noexcept{return boundary_&&bool(boundary_->activeForGameplay());}
    // Read-only versioned feature lookup; same gameplay gate as the boundary.
    std::optional<Key> support(const j::FeatureKey& feature,const std::shared_ptr<const ActiveBundle>& lease)const noexcept{
        return healthy()&&boundary_?boundary_->support(feature,lease):std::nullopt;
    }
    // J3 authority gate reads the actual already-owned native world; never
    // accepts a second world supplied by a network caller.
    bool ownsClock(const Coordinator& clock)const noexcept{return clock_==&clock;}
    const World* authorityWorld()const noexcept{return healthy()&&boundary_?&boundary_->w:nullptr;}
    bool busy()const noexcept{return request_.has_value();}
    // A membership boundary wins over an uncommitted terrain edit. No CAS
    // rollback, no geometry revision fabrication. The original intent ledger
    // will observe Aborted and retain its consumed request ID.
    bool cancelForMembership(){
        if(!healthy()||!bundle())return false;
        if(!request_)return true;
        if(!request_->id)return false;
        try{
            const auto code=field_->cancel(*request_);
            if(code!=j::Code::Cancelled&&code!=j::Code::Stale){fail();return false;}
            discard();last_=j::Code::Cancelled;return true;
        }catch(...){fail();return false;}
    }
    bool readyForCommit()const noexcept{return renderReady_&&content_&&token_;}
    std::optional<viewport::Target> viewportTarget()const noexcept{return healthy()&&boundary_?boundary_->viewportTarget():std::nullopt;}
    bool recordViewport(const viewport::Target& target,uint64_t serial,uint64_t requestFrame,uint64_t captureFrame,
        uint16_t bottom,uint16_t thickness,uint16_t half,const viewport::Plan& plan,std::span<const viewport::Rgb> pixels){
        return healthy()&&boundary_&&boundary_->recordViewport(target,serial,requestFrame,captureFrame,bottom,thickness,half,plan,pixels);
    }
    // Authority supplies validated player ID, request tick and exact cell
    // stamps; never accepts a remote client geometry packet or mutable root.
    j::Outcome submit(const j::Request& r){
        if(!healthy()||!interactive()||!clock_||!bundle()||r.intentTick>clock_->tick()||
           r.key.domainEpoch!=bundle()->bound->id.content.request.domainEpoch||!r.authorityPlayer)
            return {j::Code::NotReady,{}};
        if(clock_->admissionPending())return {j::Code::Busy,{}};
        try{
            auto result=field_->submit(r);
            if(result.code==j::Code::Pending&&!request_){
                request_=r.key;deadline_=Time::now()+Timeout;last_=j::Code::Pending;
            }
            return result;
        }catch(...){fail();return {last_,{}};}
    }
    JointStep step(int64_t native,std::vector<Event>& events,
                   std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr,bool inject=false){
        if(!healthy()||!boundary_)return {j::Code::Poisoned};
        const bool candidate=renderReady_&&content_&&token_;
        auto result=boundary_->step(native,candidate?content_:j::ContentLease{},candidate?token_.get():nullptr,events,samples,probes,inject,true);
        if(result.committed){
            token_.reset();content_.reset();request_.reset();renderReady_=false;
            waitingDisplay_=!result.interactive;displayDeadline_=Time::now()+Timeout;
        }else if(candidate&&result.code!=j::Code::Pending&&result.code!=j::Code::NotReady){
            // JointBoundary already discarded the rejected token; drop only our lease.
            token_.reset();content_.reset();request_.reset();renderReady_=false;
            // Negative real-render probe requires fresh evidence of retained old
            // floor, not reuse of the previously accepted viewport receipt.
            if(boundary_->viewportTarget()){
                boundary_->viewportReceipt_.reset();waitingDisplay_=true;displayDeadline_=Time::now()+Timeout;
                result.interactive=false;
            }
        }
        last_=result.code;
        if(!result.stepped||!boundary_->healthy()){fail();result.code=j::Code::Poisoned;}
        return result;
    }
    // Current real solver receipt, geometry identity from the committed
    // bundle; never uses hard-coded primitive geometry revision or a fake seed.
    std::optional<wire::Packet> capture(topology::Registry registry,uint64_t player)const{
        auto active=bundle();if(!active||!clock_||!healthy())return {};
        auto geometry=boundary_->geometryStamp();if(!geometry)return {};
        registry.terrain=active->keys;
        registry.geometryRevision=active->bound->id.content.geometryRevision;
        registry.originId=active->bound->id.content.origin.revision;
        auto seed=topology::AuthorityReceipt::capture(*clock_,registry,player);
        if(!seed)return {};
        wire::Packet p{*geometry,std::move(*seed)};
        if(!wire::encode(p))return {};
        return p;
    }
    void stop()noexcept{fail();}
};
}
