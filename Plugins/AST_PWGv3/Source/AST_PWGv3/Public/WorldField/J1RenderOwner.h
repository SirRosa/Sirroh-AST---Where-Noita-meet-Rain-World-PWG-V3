#pragma once
#include "WorldField/J1DigestA.h"
#include "WorldField/JointFixtureA.h"
#include "WorldField/J3FieldWireA.h"
#include <thread>
#include <chrono>

namespace pwg::field::a2 {
// J1 renderer owner: only the D4-minted permit can seal. Actual backend work
// happens before CAS or in a gated presentation pump, never in logical publish.
class J1RenderOwner final : public j1::IRenderOwner {
public:
    using Code=j1::Code;
    struct Batch {virtual ~Batch()=default;};
    struct Build {Code code=Code::Invalid;std::unique_ptr<Batch> batch;};
    class Backend {
    public:
        virtual ~Backend()=default;
        virtual j1::RenderEvidence evidence()const noexcept=0;
        virtual Build buildHidden(const j1::ContentLease&)=0;
        virtual Code pollUpload(Batch&)=0;
        // Outside CAS: gameplay gate MUST remain closed. May enqueue/allocate.
        virtual Code submitVisibility(Batch& next,Batch* previous,uint64_t& submittedFrame)=0;
        virtual Code pollVisibility(Batch&)=0;
        // Hidden rejected/retired resources stay owned until fence completion.
        virtual Code beginRetire(Batch&)=0;
        virtual Code pollRetired(Batch&)=0;
    };
private:
    struct Life {J1RenderOwner* owner=nullptr;};
    struct Token final:j1::RenderToken {
        std::weak_ptr<Life> life;
        uint64_t generation=0,serial=0;
        j1::BoundLease sealed,replicaBound;
        j1::Root localBase;
        bool ready=false,consumed=false;
        Token(J1RenderOwner& owner,j1::ContentLease c,uint64_t gen,j1::Root old,j1::BoundLease replica):
            j1::RenderToken(&owner,std::move(c)),life(owner.life_),generation(gen),replicaBound(std::move(replica)),localBase(std::move(old)){}
        ~Token()override{if(auto l=life.lock();l&&l->owner)l->owner->abandon(*this);}
    };
    struct Slot {
        std::unique_ptr<Batch> batch;
        j1::ContentLease content;
        j1::BoundLease bound;
    };
    enum class Phase {Empty,NeedSubmit,AwaitVisibility,Visible,Poisoned};
    std::unique_ptr<Backend> backend_;
    const std::thread::id thread_=std::this_thread::get_id();
    std::shared_ptr<Life> life_=std::make_shared<Life>();
    Slot staged_,active_,retired_;
    Token* token_=nullptr;
    uint64_t generation_=0,lastPermit_=0,submittedFrame_=0;
    Phase phase_=Phase::Empty;
    bool retiring_=false;
    std::chrono::steady_clock::time_point deadline_;
    static constexpr auto Timeout=std::chrono::seconds(10);
    bool ownerThread()const noexcept{return std::this_thread::get_id()==thread_;}
    bool timeExpired()const noexcept{return std::chrono::steady_clock::now()>=deadline_;}
    Token* find(j1::RenderToken& t)noexcept{
        return token_==&t&&t.owner()==this?static_cast<Token*>(&t):nullptr;
    }
    static bool valid(const j1::ContentLease& c)noexcept{
        if(!c||!c->base||!c->unboundPreview||!c->id.job||!c->id.geometryRevision||
           !j1prep::validOrigin(c->id.origin)||c->owners.size()!=2||c->render.size()!=2||
           c->geometry.size()!=2||c->totalRuns>j1prep::MaxRuns||
           c->totalCells!=12*size_t(j1prep::Side)*j1prep::Side||
           c->id.baseTx!=c->base->transaction()||c->id.nextTx!=c->unboundPreview->transaction()||
           c->id.request.world!=c->unboundPreview->config().world||
           j1prep::validateRoot(*c->unboundPreview,c->id.request.fieldEpoch)!=j1prep::Error::None)
            return false;
        size_t runs=0;
        for(size_t i=0;i<2;++i){
            const auto key=j1prep::Owners[i];
            const auto& m=c->owners[i];const auto& p=c->render[i];const auto& g=c->geometry[i];
            auto contour=c->unboundPreview->derived(key);
            if(!contour||m.key!=key||!(m.owner==contour->owner)||m.halo!=contour->dependencies||
               p.version.owner!=key||g.version.owner!=key||
               !p.version.matches(c->unboundPreview,c->id.job,c->id.origin)||
               !g.version.matches(c->unboundPreview,c->id.job,c->id.origin)||
               g.runs.size()!=contour->runs.size()||g.runs.size()>j1prep::MaxRuns-runs||
               p.side!=j1prep::Side||p.channels.size()!=size_t(p.side)*p.side||
               p.palette.empty()||p.palette.size()>65536)return false;
            runs+=g.runs.size();
            auto x=relativeAxis(key.x,c->id.origin.chunk.x,0,p.side,c->id.origin.radius);
            auto z=relativeAxis(key.z,c->id.origin.chunk.z,0,p.side,c->id.origin.radius);
            if(!x||!z||p.localX!=*x||p.localZ!=*z)return false;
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
    static bool equivalent(const j1::ContentLease& c,const j1::BoundLease& b)noexcept{
        if(!c||!b||b->source!=c||!b->finalRoot||b->finalRoot==c->unboundPreview||
           !(b->id.content==c->id)||b->id.activationTick!=b->finalRoot->tick()||
           b->id.completedDomainTick==UINT64_MAX||b->id.activationTick!=b->id.completedDomainTick+1||
           b->finalRoot->transaction()!=c->unboundPreview->transaction()||
           &b->finalRoot->registry()!=&c->unboundPreview->registry()||
           b->finalRoot->chunks()!=c->unboundPreview->chunks())return false;
        const auto& x=b->finalRoot->config();const auto& y=c->unboundPreview->config();
        if(std::tie(x.world,x.generatorVersion,x.generatorHash,x.seed,x.schema,x.cellCmNumerator,x.cellCmDenominator,x.side)!=
           std::tie(y.world,y.generatorVersion,y.generatorHash,y.seed,y.schema,y.cellCmNumerator,y.cellCmDenominator,y.side))return false;
        for(const auto& item:b->finalRoot->chunks())
            if(b->finalRoot->derived(item.first)!=c->unboundPreview->derived(item.first))return false;
        return true;
    }
    void poison()noexcept{phase_=Phase::Poisoned;}
    void abandon(Token& t)noexcept{
        if(!ownerThread()||token_!=&t||t.consumed)return;
        // No backend calls in noexcept discard/token destruction. The pump
        // retires only this hidden batch. Active presentation is untouched.
        if(retired_.batch){poison();return;}
        retired_=std::move(staged_);token_=nullptr;retiring_=false;t.consumed=true;
        deadline_=std::chrono::steady_clock::now()+Timeout;
    }
public:
    explicit J1RenderOwner(std::unique_ptr<Backend> backend):backend_(std::move(backend)){life_->owner=this;if(!backend_)poison();}
    ~J1RenderOwner()override{life_->owner=nullptr;}
private:
    j1::RenderStageResult stageInternal(const j1::ContentLease& c,const j1::Root& localBase,const j1::BoundLease& replica){
        if(!ownerThread()||phase_==Phase::Poisoned)return {Code::Poisoned,{}};
        if(token_||retired_.batch||phase_==Phase::NeedSubmit||phase_==Phase::AwaitVisibility)return {Code::Busy,{}};
        if(!valid(c))return {Code::Invalid,{}};
        if(!localBase||(active_.bound&&active_.bound->finalRoot!=localBase))return {Code::Stale,{}};
        if(!replica&&(localBase!=c->base||(!active_.bound&&c->id.baseTx!=0)))return {Code::Stale,{}};
        if(replica&&!equivalent(c,replica))return {Code::Invalid,{}};
        if(generation_==UINT64_MAX)return {Code::Backpressure,{}};
        const auto e=backend_->evidence();
        if(e!=j1::RenderEvidence::PortableMock&&e!=j1::RenderEvidence::ResourcesReady)return {Code::Invalid,{}};
        auto token=std::make_unique<Token>(*this,c,++generation_,localBase,replica);
        auto b=backend_->buildHidden(c);
        if(b.code!=Code::Ok||!b.batch){
            if(b.batch){retired_.batch=std::move(b.batch);retired_.content=c;retiring_=false;deadline_=std::chrono::steady_clock::now()+Timeout;}
            return {b.code==Code::Ok?Code::Invalid:b.code,{}};
        }
        staged_.batch=std::move(b.batch);staged_.content=c;
        token_=token.get();deadline_=std::chrono::steady_clock::now()+Timeout;
        return {Code::Ok,std::move(token)};
    }
public:
    j1::RenderStageResult stage(const j1::ContentLease& c)override{
        return stageInternal(c,c?c->base:j1::Root{},{});
    }
    // Replica resync may jump over missing local revisions. The verified
    // historical proof root is NOT the actual local root being replaced.
    j1::RenderStageResult stageReplica(const J3FieldCodec::Lease& v,const j1::Root& localBase){
        if(!ownerThread()||phase_==Phase::Poisoned)return {Code::Poisoned,{}};
        if(!v||!v->bound()||!v->bound()->source||
           (v->expectedLocal()?v->expectedLocal()!=localBase:v->bound()->source->base!=localBase))
            return {Code::Stale,{}};
        if(bool(active_.bound)!=bool(v->expectedLocal()))return {Code::Stale,{}};
        return stageInternal(v->bound()->source,localBase,v->bound());
    }
    Code pollReady(j1::RenderToken& t)override{
        if(!ownerThread()||phase_==Phase::Poisoned)return Code::Poisoned;
        auto* v=find(t);if(!v||v->consumed)return Code::Stale;
        if(timeExpired()){abandon(*v);return Code::Cancelled;}
        if(v->ready)return Code::Ok;
        const auto code=backend_->pollUpload(*staged_.batch);
        if(code==Code::Ok)v->ready=true;
        else if(code!=Code::Pending&&code!=Code::NotReady)abandon(*v);
        return code==Code::NotReady?Code::Pending:code;
    }
    j1::RenderSealResult seal(j1::RenderToken& t,const j1::CommitPermit& p,const j1::BoundLease& b)override{
        if(!ownerThread()||phase_==Phase::Poisoned)return {Code::Poisoned,{}};
        auto* v=find(t);
        if(!v||v->consumed||!v->ready||timeExpired()||!p.live()||!p.serial()||
           p.oldRoot()!=v->localBase||(v->replicaBound&&v->replicaBound!=b)||!(p.id()==(b?b->id:j1::ActivationId{}))||
           !equivalent(v->source(),b))return {Code::NotReady,{}};
        if(v->sealed){
            if(v->sealed!=b||v->serial!=p.serial())return {Code::Conflict,{}};
        }else{
            if(p.serial()<=lastPermit_)return {Code::Stale,{}};
            v->sealed=b;v->serial=p.serial();lastPermit_=p.serial();
        }
        return {Code::Ok,{b,v->generation,p.serial(),v->source()->owners.size(),backend_->evidence()}};
    }
    bool publishCommitted(j1::RenderToken& t,const j1::BoundLease& b)noexcept override{
        if(!ownerThread()||phase_==Phase::Poisoned)return false;
        auto* v=find(t);
        if(!v||v->consumed||!v->sealed||v->sealed!=b||!v->ready||retired_.batch){poison();return false;}
        // No backend visibility call, allocation or destruction of old batch.
        // Old visible resources move into retirement; new remains hidden until pump.
        retired_=std::move(active_);active_=std::move(staged_);active_.bound=b;
        v->consumed=true;token_=nullptr;phase_=Phase::NeedSubmit;retiring_=false;submittedFrame_=0;
        deadline_=std::chrono::steady_clock::now()+Timeout;
        return true;
    }
    void discard(j1::RenderToken& t)noexcept override{if(ownerThread())if(auto* v=find(t))abandon(*v);}
    j1::RenderObservation observeCommitted()const noexcept override{
        if(!ownerThread()||phase_==Phase::Poisoned)return {Code::Poisoned,active_.bound?std::optional<j1::ActivationId>(active_.bound->id):std::nullopt,j1::RenderEvidence::None,submittedFrame_,0};
        if(!active_.bound)return {};
        if(phase_!=Phase::Visible)return {Code::NotReady,active_.bound->id,j1::RenderEvidence::None,submittedFrame_,0};
        return {Code::Ok,active_.bound->id,backend_->evidence(),submittedFrame_,0};
    }
    Code pollRetirement()override{
        if(!ownerThread()||phase_==Phase::Poisoned)return Code::Poisoned;
        if(phase_==Phase::NeedSubmit){
            if(timeExpired()){poison();return Code::Poisoned;}
            const auto code=backend_->submitVisibility(*active_.batch,retired_.batch.get(),submittedFrame_);
            if(code==Code::Pending)return Code::Pending;
            if(code!=Code::Ok){poison();return Code::Poisoned;}
            phase_=Phase::AwaitVisibility;
        }
        if(phase_==Phase::AwaitVisibility){
            if(timeExpired()){poison();return Code::Poisoned;}
            const auto code=backend_->pollVisibility(*active_.batch);
            if(code==Code::Pending)return Code::Pending;
            if(code!=Code::Ok){poison();return Code::Poisoned;}
            phase_=Phase::Visible;
        }
        if(retired_.batch){
            if(timeExpired()){poison();return Code::Poisoned;}
            if(!retiring_){
                const auto code=backend_->beginRetire(*retired_.batch);
                if(code==Code::Pending)return Code::Pending;
                if(code!=Code::Ok){poison();return Code::Poisoned;}
                retiring_=true;
            }
            const auto code=backend_->pollRetired(*retired_.batch);
            if(code==Code::Pending)return Code::Pending;
            if(code!=Code::Ok){poison();return Code::Poisoned;}
            retired_=Slot{};retiring_=false;
        }
        return Code::Ok;
    }
};
} // namespace pwg::field::a2
