// Existing runtime-owned J2 content transfer. One exact Membership reservation,
// the existing F5 retention fence, J1 Capture and B Sender. No native admission,
// registry, world, NP writer or second timer here.
#pragma once
#include "J2OwnerBarrier32.h"
namespace d32::terrain::j3::gp050join {
class HostCapture final {
    const j2owner::Scope scope_;
    const Pin pin_;
    const W::Identity identity_;
    C::Capture capture_;
    std::unique_ptr<Sender> sender_; // destroyed before Capture
    J::BoundLease latest_;
    bool terminal_=false;
    HostCapture(j2owner::Scope scope,Pin pin,W::Identity identity,
        std::shared_ptr<F::RetentionFence> fence,C::Budget budget):
        scope_(std::move(scope)),pin_(std::move(pin)),identity_(std::move(identity)),
        capture_(identity_,budget,std::move(fence)){}
    bool inTime(Clock::time_point now)const noexcept{
        return scope_.product&&now>=scope_.product->deadline-Lifetime&&now<scope_.product->deadline;
    }
    bool fail()noexcept{
        if(sender_)sender_->abort(pin_);
        if(capture_.open())capture_.release(pin_.scope);
        latest_.reset();terminal_=true;return false;
    }
    bool begin(const J::BoundLease& bound,const F::Receipt& head,const J::FieldAccounting& accounting,
               Clock::time_point now){
        if(!inTime(now)||!C::receiptMatches(bound,head,identity_)||
           capture_.capture(pin_.scope,bound,head,accounting)!=C::Result::Accepted)return false;
        // Exact immutable canonical snapshot from the current published
        // lease, not from disk, network or the departing peer's transfer.
        auto bytes=C::Codec::encode(bound,W::Kind::Snapshot,identity_.active,true);
        if(!bytes||capture_.snapshot(pin_.scope,std::make_shared<const Bytes>(std::move(*bytes)))!=C::Result::Accepted)
            return fail();
        sender_=std::make_unique<Sender>(pin_,identity_,capture_,scope_.product->deadline-Lifetime);
        latest_=bound;return true;
    }
public:
    HostCapture(const HostCapture&)=delete;HostCapture& operator=(const HostCapture&)=delete;
    ~HostCapture(){if(capture_.open())fail();}
    static std::unique_ptr<HostCapture> open(const j2owner::Scope& scope,const Pin& pin,
        const W::Identity& identity,const J::BoundLease& published,const F::Receipt& receipt,
        const J::FieldAccounting& accounting,std::shared_ptr<F::RetentionFence> fence,
        Clock::time_point now=Clock::now(),C::Budget budget={32*1024*1024,512*1024,3}){
        if(!scope.valid()||!scope.product||!fence||!pin.matches(identity)||
           scope.transfer!=pin.scope||scope.possession.connection!=pin.connection||
           scope.product->connection!=pin.connection||scope.player!=pin.player||
           scope.product->generation!=pin.pawnGeneration||scope.product->serial!=pin.scope.serial||
           !fence->matches(identity))return {};
        try{
            std::unique_ptr<HostCapture> out(new HostCapture(scope,pin,identity,std::move(fence),budget));
            if(!out->begin(published,receipt,accounting,now))return {};
            return out;
        }catch(...){return {};}
    }
    const Pin& pin()const noexcept{return pin_;}
    const j2owner::Scope& scope()const noexcept{return scope_;}
    const W::Identity& identity()const noexcept{return identity_;}
    const C::Capture& capture()const noexcept{return capture_;}
    bool usesRetentionFence(const std::shared_ptr<F::RetentionFence>& expected)const noexcept{
        return capture_.usesRetentionFence(expected);
    }
    Sender& sender()noexcept{return *sender_;}
    const J::BoundLease& latest()const noexcept{return latest_;}
    bool ownerCommitted()const noexcept{return sender_&&sender_->ownerCommitted();}
    bool active()const noexcept{return !terminal_&&sender_&&capture_.open()&&
        sender_->state()!=State::Aborted&&sender_->state()!=State::Finished;}
    bool cancel(const ProductJoinPin& actual,const PeerPossession& proof)noexcept{
        if(!scope_.product||actual!=*scope_.product||proof!=scope_.possession||terminal_)return false;
        fail();return true;
    }
    // Call at the existing owner's publication pump with exact F5 receipt
    // observed independently from the current canonical bundle. Successive
    // heads must be contiguous. No use of network READY as the source.
    bool publication(const ProductJoinPin& actual,const PeerPossession& proof,
            const J::BoundLease& bound,const F::Receipt& head,Clock::time_point now=Clock::now()){
        if(!scope_.product||actual!=*scope_.product||proof!=scope_.possession)return false;
        if(!active()||!inTime(now))return fail();
        if(head==capture_.head())return bound==latest_?true:fail();
        // After irreversible publication no new terrain head may overtake
        // the pinned activation. Owner must retire on failure, not cancel.
        if(ownerCommitted()||head.tx!=capture_.head().tx+1||
           !C::receiptMatches(bound,head,identity_))return fail();
        try{
            auto bytes=C::Codec::encode(bound,W::Kind::Delta,identity_.active,true);
            if(!bytes||capture_.observe(pin_.scope,bound,head,std::make_shared<const Bytes>(std::move(*bytes)))!=C::Result::Accepted)
                return fail();
            latest_=bound;return true;
        }catch(...){return fail();}
    }
    Result pump(const ProductJoinPin& actual,const PeerPossession& proof,Clock::time_point now=Clock::now()){
        if(!scope_.product||actual!=*scope_.product||proof!=scope_.possession)return Result::Stale;
        if(!active()||!inTime(now)){fail();return Result::Abort;}
        if(ownerCommitted())return Result::Pending;
        const auto result=sender_->pumpContent(pin_,now);
        if(result==Result::Abort||result==Result::Rejected){fail();return Result::Abort;}
        return result;
    }
    // The existing native owner independently checks the exact READY
    // against current bound/head and uses this ContentPin at StepDomain.
    std::optional<j2owner::ContentPin> ready(const Ready& claimed,const J::BoundLease& actual,
                const F::Receipt& published,Clock::time_point now=Clock::now())const{
        if(!active()||!inTime(now)||actual!=latest_)return {};
        return j2owner::ContentPin::ready(scope_,capture_,*sender_,claimed,actual,published,identity_,now);
    }
};
}
