#pragma once
#include "WorldField/Persistence/F5DurableOwner.h"
namespace pwg::field::a2::f5 {
class CommitGate final : public ICommitGate {
    DurableOwner& owner_;
    Receipt receipt_{};
    bool armed_=false;
public:
    explicit CommitGate(DurableOwner& owner):owner_(owner){}
    J::Code before(const J::CommitPermit& permit,const J::BoundLease& bound)noexcept override{
        if(armed_){owner_.poison();return J::Code::Poisoned;}
        try{
            const auto code=owner_.persist(P::Access::ServerInternal,permit,bound,receipt_);
            if(code==Status::Ok){armed_=true;return J::Code::Ok;}
            if(code==Status::Full)return J::Code::Backpressure;
            owner_.poison();return J::Code::Poisoned;
        }catch(...){owner_.poison();return J::Code::Poisoned;}
    }
    bool published(const J::BoundLease& bound,const J::Root& root)noexcept override{
        try{
            if(!armed_||owner_.observePublished(P::Access::ServerInternal,bound,root,receipt_)!=Status::Ok){
                owner_.poison();return false;
            }
            armed_=false;return true;
        }catch(...){owner_.poison();return false;}
    }
    void abandoned()noexcept override{if(armed_)owner_.poison();}
    bool replaying()const noexcept override{return owner_.replaying();}
    bool readyForAdmission()const noexcept override{return owner_.readyForAdmission();}
    std::optional<ReplayRecord> nextReplay()const override{return owner_.nextReplay(P::Access::ServerInternal);}
    const Receipt& receipt()const noexcept{return receipt_;}
    std::optional<Receipt> publishedReceipt(const J::BoundLease& b)const noexcept override{
        if(!owner_.matchesPublished(P::Access::ServerInternal,b)||armed_||receipt_.tx!=b->id.content.nextTx)return {};
        return receipt_;
    }
};
} // namespace pwg::field::a2::f5
