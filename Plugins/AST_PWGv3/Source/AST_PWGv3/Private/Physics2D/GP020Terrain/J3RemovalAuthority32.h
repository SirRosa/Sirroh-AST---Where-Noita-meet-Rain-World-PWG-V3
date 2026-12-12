// J3 offline server-side intent admission. Call only on the owning game
// thread, with identity obtained from authenticated Controller/PlayerState.
// No client-provided player ID, position, material, cells, solver or mutation.
// Fixed two-owner seam fixture; not a general destruction/gameplay policy.
#pragma once
#include "J3ClientDomain32.h"
#include "J3ProductJoinPin32.h"
#include "JointRuntime32.h"
namespace d32::terrain::j3 {
struct RemovalIntent {
    uint64_t world=0,fieldEpoch=0,domainEpoch=0,baseTx=0,clientTick=0,nonce=0;
    bool operator==(const RemovalIntent&)const=default;
};
struct RemovalIdentity {uint64_t player=0,generation=0;Key capsule{};};
enum class RemovalStatus {Denied,Stale,Conflict,Busy,Cooldown,Pending,Committed,Aborted,Closed};
struct RemovalReply {RemovalStatus status=RemovalStatus::Denied;uint64_t request=0;std::optional<j::ActivationId> committed;};
template<class Handle> class NativeJoinOwner;
class RemovalAuthority final {
    template<class Handle> friend class NativeJoinOwner;
    friend class JoinAdmission;
    friend class PeerBinding;
    JointRuntime& runtime_;
    Roster roster_;
    // NP10 ordinary two-member owner contract, independently authored before admission.
    const std::shared_ptr<const ObjectAdmission> objects_;
    const uint16_t bottom_,thickness_,half_;
    struct Entry {RemovalIntent intent;uint64_t request=0,acceptedTick=0;RemovalReply reply;};
    std::array<std::optional<Entry>,2> entries_;
    uint64_t high_=0;
    bool closed_=false,nativeOwnerClaimed_=false;
    std::optional<size_t> retired_;
    std::optional<Participant> joining_;
    // Same Membership reservation, not another grant or native owner.
    std::optional<ProductJoinPin> joiningProduct_;
    bool joiningPin(const ProductJoinPin* product)const noexcept{
        return product?joiningProduct_&&*joiningProduct_==*product:!joiningProduct_;
    }
    static constexpr uint64_t MaxAge=30,Cooldown=15;
    static constexpr size_t MaxCells=512;
    static uint16_t cellCm(const f::Config& c,wire::transport::Profile profile)noexcept{
        if(!c.valid()||c.cellCmDenominator!=1)return 0;
        if(c.side==128&&c.cellCmNumerator==10)return 10;
        if(profile==wire::transport::Profile::Scaled&&c.side==256&&c.cellCmNumerator==5)return 5;
        return 0;
    }
    void refresh(){
        auto active=runtime_.bundle();
        for(auto& slot:entries_)if(slot&&slot->reply.status==RemovalStatus::Pending){
            if(active&&active->bound->id.content.request.id==slot->request&&
               active->bound->id.content.baseTx==slot->intent.baseTx){
                slot->reply={RemovalStatus::Committed,slot->request,active->bound->id};
            }else if(!runtime_.healthy()){
                slot->reply={RemovalStatus::Closed,slot->request,{}};closed_=true;
            }else if(!runtime_.busy()){
                slot->reply={RemovalStatus::Aborted,slot->request,{}};
            }
        }
    }
    // Freeze terrain intents during the native membership transition.
    // Once a cancelled dormant capsule is actually retired, the original
    // host ledger becomes available again without resetting its high-water.
    bool reserveJoin(const Participant& incoming,topology::Registry registry,const ProductJoinPin* product=nullptr){
        if(objects_||closed_||!retired_||!runtime_.interactive()||runtime_.busy())return false;
        const auto* w=runtime_.authorityWorld();if(!w)return false;
        if(joiningProduct_||(joining_&&w->valid(joining_->capsule)))return false;
        const auto& old=roster_[*retired_];const auto& host=roster_[1-*retired_];
        auto receipt=runtime_.capture(std::move(registry),host.player);
        if(!receipt||!matchesParticipants(receipt->seed,std::span<const Participant>(&host,1),host.player)||
           ((!product&&incoming.player!=old.player)||(product&&(!product->connection.valid()||
             !product->serial||product->generation!=incoming.generation||product->connection.epoch!=incoming.capsule.epoch||
             !incoming.player||incoming.player==host.player)))||incoming.generation<=old.generation||
           incoming.capsule.epoch!=old.capsule.epoch||incoming.capsule.id<=w->highWater())return false;
        joining_=incoming;if(product)joiningProduct_=*product;return true;
    }
    // Cancelled dormant join never owned the ledger slot. Confirm the
    // exact retired body and host-only topology; keep original tombstone,
    // host nonce/cooldown and global request high-water.
    bool finishCancelledJoin(const Participant& cancelled,topology::Registry registry,const ProductJoinPin* product=nullptr){
        if(objects_||closed_||!retired_||!joining_||!joiningPin(product)||!runtime_.healthy()||
           joining_->player!=cancelled.player||joining_->generation!=cancelled.generation||joining_->capsule!=cancelled.capsule)return false;
        const auto& old=roster_[*retired_];const auto& host=roster_[1-*retired_];
        const auto* w=runtime_.authorityWorld();
        if(!w||w->valid(cancelled.capsule)||w->valid(old.capsule)||!w->bindingValid(host.capsule)||
           (!product&&cancelled.player!=old.player)||cancelled.generation<=old.generation)return false;
        auto receipt=runtime_.capture(std::move(registry),host.player);
        if(!receipt||!matchesParticipants(receipt->seed,std::span<const Participant>(&host,1),host.player))return false;
        refresh();if(closed_)return false;
        joining_.reset();joiningProduct_.reset();return true;
    }
    // Product ledger preflight. Existing owner has just captured the
    // independent exact canonical native pair. Keep host ledger/high-water.
    bool canPublishProduct(const Participant& incoming,const ProductJoinPin& p){
        if(objects_||closed_||!retired_||!joining_||!joiningPin(&p)||
           joining_->player!=incoming.player||joining_->generation!=incoming.generation||
           joining_->capsule!=incoming.capsule||!runtime_.healthy()||
           !runtime_.interactive()||runtime_.busy())return false;
        const auto& old=roster_[*retired_];const auto* w=runtime_.authorityWorld();
        if(!w||incoming.generation<=old.generation||incoming.capsule.epoch!=old.capsule.epoch||
           incoming.capsule.id<=old.capsule.id||w->valid(old.capsule)||!w->bindingValid(incoming.capsule))return false;
        refresh();
        return !closed_&&(!entries_[*retired_]||entries_[*retired_]->reply.status!=RemovalStatus::Pending);
    }
    // Only after the same synchronous preflight: value assignments, no
    // allocation or fallible validation. Keep the product pin as terrain
    // fence until real input activation or ordinary published retirement.
    void publishProduct(const Participant& incoming)noexcept{
        const size_t index=*retired_;
        roster_[index]=incoming;entries_[index].reset();retired_.reset();joining_.reset();
    }
    // Only the owner-side join finalizer can rebind the retired slot.
    // Keep host nonce/cooldown and global request high-water, never construct
    // a new removal authority over already committed terrain.
    bool rebind(const Participant& incoming,topology::Registry registry){
        if(objects_||closed_||!retired_||!joining_||joiningProduct_||joining_->player!=incoming.player||joining_->generation!=incoming.generation||joining_->capsule!=incoming.capsule||!runtime_.healthy()||!runtime_.interactive()||runtime_.busy())return false;
        const size_t index=*retired_;
        const auto old=roster_[index];const auto* w=runtime_.authorityWorld();
        if(!w||incoming.player!=old.player||incoming.generation<=old.generation||
           incoming.capsule.epoch!=old.capsule.epoch||incoming.capsule.id<=old.capsule.id||
           w->valid(old.capsule)||!w->bindingValid(incoming.capsule))return false;
        auto next=roster_;next[index]=incoming;
        auto receipt=runtime_.capture(std::move(registry),incoming.player);
        if(!receipt||!matchesRoster(receipt->seed,next,incoming.player))return false;
        refresh();
        if(closed_||(entries_[index]&&entries_[index]->reply.status==RemovalStatus::Pending))return false;
        roster_=next;entries_[index].reset();retired_.reset();joining_.reset();return true;
    }
public:
    RemovalAuthority(JointRuntime& runtime,Roster roster,uint16_t bottom,uint16_t thickness,uint16_t half,
                     std::shared_ptr<const ObjectAdmission> objects={}):
        runtime_(runtime),roster_(std::move(roster)),objects_(objects?std::make_shared<const ObjectAdmission>(*objects):nullptr),
        bottom_(bottom),thickness_(thickness),half_(half){
        // Sole writer for the J3 epoch. No takeover after other edits.
        auto active=runtime_.bundle();
        const auto* cfg=active&&active->bound&&active->bound->finalRoot?&active->bound->finalRoot->config():nullptr;
        const auto cm=cfg?cellCm(*cfg,runtime_.transportProfile()):0;
        if(!cm||!active||
           !thickness_||uint32_t(bottom_)+thickness_>cfg->side||!half_||half_>cfg->side||
           size_t(half_)*2*thickness_>MaxCells*size_t(10/cm)*size_t(10/cm)||roster_[0].player==roster_[1].player||
           roster_[0].capsule==roster_[1].capsule){closed_=true;return;}
        const auto& id=active->bound->id.content;
        if(objects_&&(!objects_->valid()||runtime_.transportProfile()!=wire::transport::Profile::Scaled||
           objects_->world!=id.request.world||objects_->fieldEpoch!=id.request.fieldEpoch||
           objects_->domainEpoch!=id.request.domainEpoch)){closed_=true;return;}
        if(id.nextTx==1&&!id.request.id)return;
        auto recovered=runtime_.claimRecoveredRemovalHighWater();
        if(!recovered||*recovered!=id.request.id){closed_=true;return;}
        high_=*recovered;
    }
    std::optional<uint64_t> requestHighWater()const noexcept{return closed_?std::nullopt:std::optional<uint64_t>(high_);}
    RemovalAuthority(const RemovalAuthority&)=delete;RemovalAuthority& operator=(const RemovalAuthority&)=delete;
    // Retire one exact pre-admitted member after the native boundary. Keep
    // the surviving member's nonce ledger and request high-water unchanged.
    bool retire(const RemovalIdentity& departed,topology::Registry registry){
        if(objects_||closed_||!runtime_.healthy()||retired_)return false;
        auto at=std::find_if(roster_.begin(),roster_.end(),[&](const auto& m){
            return m.player==departed.player&&m.generation==departed.generation&&m.capsule==departed.capsule;
        });
        if(at==roster_.end()||(joiningProduct_&&(joining_||joiningProduct_->generation!=departed.generation)))return false;
        const size_t index=size_t(at-roster_.begin());const auto& host=roster_[1-index];
        auto receipt=runtime_.capture(std::move(registry),host.player);
        if(!receipt||!matchesParticipants(receipt->seed,std::span<const Participant>(&host,1),host.player)||
           !runtime_.authorityWorld()||runtime_.authorityWorld()->valid(departed.capsule))return false;
        refresh();retired_=index;
        // A published but still neutral product retires through this normal
        // Pair path, never finishCancelledJoin (which preserves old slot).
        if(joiningProduct_&&joiningProduct_->generation==departed.generation)joiningProduct_.reset();
        return true;
    }
    // Registry is assembled from current authority membership and actual
    // input ledger, not the incoming packet. Existing capture checks exact
    // native closure and authenticates which stable capsule owns the intent.
    RemovalReply submit(const RemovalIdentity& authenticated,const RemovalIntent& intent,
                        topology::Registry registry){
        if(nativeOwnerClaimed_)return {RemovalStatus::Denied};
        return submitOwned(authenticated,intent,std::move(registry));
    }
private:
    RemovalReply submitOwned(const RemovalIdentity& authenticated,const RemovalIntent& intent,
                             topology::Registry registry){
        if(closed_||!runtime_.healthy())return {RemovalStatus::Closed};
        refresh();
        auto member=std::find_if(roster_.begin(),roster_.end(),[&](const auto& m){
            return m.player==authenticated.player&&m.generation==authenticated.generation&&m.capsule==authenticated.capsule;
        });
        if(member==roster_.end()||!intent.nonce||(retired_&&size_t(member-roster_.begin())==*retired_))return {RemovalStatus::Denied};
        auto active=runtime_.bundle();const auto* w=runtime_.authorityWorld();
        if(!active||!w)return {runtime_.busy()?RemovalStatus::Busy:RemovalStatus::Closed};
        if(joiningProduct_)return {RemovalStatus::Busy};
        if(joining_){if(nativeOwnerClaimed_||w->valid(joining_->capsule))return {RemovalStatus::Busy};joining_.reset();}
        const auto& id=active->bound->id.content;
        if(intent.world!=id.request.world||intent.fieldEpoch!=id.request.fieldEpoch||
           intent.domainEpoch!=id.request.domainEpoch)return {RemovalStatus::Stale};
        const auto traversal=objects_?wire::TraversalReceipt::Version2Owners:wire::TraversalReceipt::Disabled;
        auto receipt=runtime_.capture(std::move(registry),authenticated.player,traversal);
        const auto live=retired_?std::span<const Participant>(&roster_[1-*retired_],1):std::span<const Participant>(roster_);
        // The entire admitted roster AND owner ledger must still match.
        // Never reconstruct the ledger from this receipt or admit extra bodies.
        const bool descriptor=receipt&&(objects_?(!retired_&&!joining_&&objects_->descriptor(*receipt,roster_,authenticated.player)):
            matchesParticipants(receipt->seed,live,authenticated.player));
        if(!descriptor||receipt->seed.frame!=w->tick()){
            closed_=true;return {RemovalStatus::Closed};
        }
        auto& entry=entries_[size_t(member-roster_.begin())];
        if(entry){
            if(intent.nonce<entry->intent.nonce)return {RemovalStatus::Stale};
            if(intent.nonce==entry->intent.nonce)
                return intent==entry->intent?entry->reply:RemovalReply{RemovalStatus::Conflict};
        }
        auto now=w->tick();
        if(intent.baseTx!=id.nextTx||intent.clientTick>now||now-intent.clientTick>MaxAge)return {RemovalStatus::Stale};
        if(entry&&(now<entry->acceptedTick||now-entry->acceptedTick<Cooldown))return {RemovalStatus::Cooldown};
        if(runtime_.busy()||!runtime_.interactive())return {RemovalStatus::Busy};
        if(high_==UINT64_MAX||id.request.id>high_){closed_=true;return {RemovalStatus::Closed};}
        try{
            const auto pose=w->pose(member->capsule);const auto g=w->ground(member->capsule);
            auto feature=std::find_if(active->features.begin(),active->features.end(),[&](const auto& f){return f.key==g.support;});
            if(!g.support.id||g.nz<.7f||feature==active->features.end()||
               runtime_.support(feature->feature,active)!=std::optional<Key>(g.support)||
               !w->bindingValid(g.support)||!finite(pose.p)||!finite(pose.v))return {RemovalStatus::Denied};
            auto root=active->bound->finalRoot;
            const auto& cfg=root->config();
            const auto cm=cellCm(cfg,runtime_.transportProfile());
            if(!cm||id.origin.chunk.x!=0||id.origin.chunk.z!=0||
               std::abs(pose.p.x)+member->radius+1>=double(half_)*cm||
               std::abs(pose.v.x)>3||std::abs(pose.p.z-member->half-double(bottom_+thickness_)*cm)>2)
                return {RemovalStatus::Denied};
            j::Request req;req.key=id.request;req.key.id=high_+1;
            req.authorityPlayer=authenticated.player;req.intentTick=now;req.baseTransaction=root->transaction();
            // Derive exact two-owner cells and stamps from the current root.
            req.cells.reserve(size_t(half_)*2*thickness_);
            for(int x=-1;x<=0;++x){
                f::Key key{x,0};auto it=root->chunks().find(key);
                if(it==root->chunks().end()||!root->derivedReady(key))return {RemovalStatus::Denied};
                const auto& ch=it->second;
                const uint16_t begin=x<0?uint16_t(cfg.side-half_):0,end=x<0?cfg.side:half_;
                for(uint16_t z=bottom_;z<bottom_+thickness_;++z)for(uint16_t i=begin;i<end;++i){
                    auto material=ch->at(i,z);auto* m=root->registry().find(material);
                    if(!m||!m->solid)return {RemovalStatus::Denied};
                    req.cells.push_back({{key,i,z},ch->stamp(),material});
                }
            }
            auto result=runtime_.submit(req);
            if(result.code!=j::Code::Pending)return {result.code==j::Code::Busy?RemovalStatus::Busy:RemovalStatus::Denied};
            high_=req.key.id;
            entry=Entry{intent,high_,now,{RemovalStatus::Pending,high_,{}}};
            return entry->reply;
        }catch(...){closed_=true;return {RemovalStatus::Closed};}
    }
};
} // namespace d32::terrain::j3
