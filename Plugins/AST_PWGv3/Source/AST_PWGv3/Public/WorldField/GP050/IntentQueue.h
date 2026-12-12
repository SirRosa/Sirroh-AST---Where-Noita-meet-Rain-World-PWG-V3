#pragma once
#include "WorldField/GP050/RequestIdentity.h"
#include "WorldField/GP050RemovalRaster.h"
#include <array>
#include <optional>
#include <thread>

namespace pwg::gp050 {
// D4 admission-only queue. No root leases retained while waiting, no second
// transaction allocator, no CAS. Fixed slots and bounded dynamic string bytes.
template<size_t MaxCount=8,size_t PerPrincipal=2,size_t MaxBytes=8192>
class IntentQueue final {
public:
    static constexpr uint64_t MaxWaitTicks=180;
    static constexpr unsigned MaxRetry=3;
    struct Entry {
        ValidatedIntent intent;
        RequestKey key;
        J::RequestKey request;
        uint64_t enqueuedTick=0;
        unsigned retries=0;
        size_t bytes=0;
    };
private:
    std::array<std::optional<Entry>,MaxCount> queue_{};
    size_t count_=0,bytes_=0;
    const std::thread::id thread_=std::this_thread::get_id();
    bool owner()const noexcept{return std::this_thread::get_id()==thread_;}
    static size_t charge(const ValidatedIntent& i)noexcept{
        return sizeof(Entry)+i.key.connectionIncarnation.size()+i.key.sessionEpoch.size();
    }
public:
    static_assert(MaxCount>0&&PerPrincipal>0&&PerPrincipal<=MaxCount);
    size_t count()const noexcept{return count_;}
    size_t bytes()const noexcept{return bytes_;}
    const Entry* front()const noexcept{return owner()&&count_?&*queue_[0]:nullptr;}
    bool room(const ValidatedIntent& i)const noexcept{
        if(!owner()||count_>=MaxCount||!scopeOf(i.key).connectionIncarnation.valid()||
           !scopeOf(i.key).sessionEpoch.valid()||!i.key.principal||!i.acceptedTick)return false;
        size_t own=0;
        for(size_t n=0;n<count_;++n)if(queue_[n]->intent.key.principal==i.key.principal)++own;
        const auto c=charge(i);
        return own<PerPrincipal&&bytes_<=MaxBytes&&c<=MaxBytes-bytes_;
    }
    bool push(ValidatedIntent i,const RequestAdmission& a){
        if(!room(i)||!a.execute||a.outcome.status!=RequestStatus::Pending||
           a.outcome.acceptedTick!=i.acceptedTick||
           a.outcome.j1.world!=i.world||a.outcome.j1.fieldEpoch!=i.fieldEpoch||
           a.outcome.j1.domainEpoch!=i.key.domainEpoch||!a.outcome.j1.id||
           (count_&&a.outcome.j1.id<=queue_[count_-1]->request.id))return false;
        const auto c=charge(i);auto key=keyOf(i.key);const auto tick=i.acceptedTick;
        queue_[count_++].emplace(Entry{std::move(i),key,a.outcome.j1,tick,0,c});
        bytes_+=c;return true;
    }
    bool expired(uint64_t now)const noexcept{
        auto f=front();return f&&(now<f->enqueuedTick||now-f->enqueuedTick>MaxWaitTicks);
    }
    // Call only before the writer accepted its immutable request. Once
    // submitted, J1 owns exact payload and cancellation/commit semantics.
    bool retry(uint64_t now)noexcept{
        if(!front()||expired(now)||queue_[0]->retries>=MaxRetry)return false;
        ++queue_[0]->retries;return true;
    }
    PreparedRemoval prepare(const J::Root& root,const field::a2::ActiveSet& active)const{
        auto f=front();if(!f||!root)return {};
        auto i=f->intent;i.baseTx=root->transaction();
        return prepareRemovalRequest(i,root,active,f->request.id);
    }
    bool pop(J::RequestKey exact)noexcept{
        if(!front()||front()->request!=exact)return false;
        bytes_-=queue_[0]->bytes;
        for(size_t n=1;n<count_;++n)queue_[n-1]=std::move(queue_[n]);
        queue_[--count_].reset();return true;
    }
};
}
