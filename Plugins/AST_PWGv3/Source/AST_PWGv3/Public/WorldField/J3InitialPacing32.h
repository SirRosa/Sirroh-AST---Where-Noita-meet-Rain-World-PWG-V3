// Initial ordinary pair TX1 only: envelope bounds and credit admission.
#pragma once
#include <algorithm>
#include "J3TransportLimits.h"
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>
#include <span>
namespace d32::terrain::j3::gp050join {class Completed;}
namespace pwg::j3pace {
namespace transport=pwg::j3transport;
inline constexpr int32_t Slice=512, MinSlice=32, Quantum=8, LogicalHeader=81, MaxLogical=LogicalHeader+16*1024+8192;
inline constexpr int64_t RpcMarginBits=512, MoverReserveBits=3072;
inline bool scope(bool eligibleProfile,bool prepared,bool reset,int64_t serial,int64_t tx) noexcept {
    return eligibleProfile&&!prepared&&!reset&&serial==1&&tx==1;
}
inline bool shape(int32_t total,int32_t offset,int32_t bytes,transport::Profile profile=transport::Profile::Legacy) noexcept {
    return total>=LogicalHeader&&total<=transport::logical(profile)&&offset>=0&&offset<total&&offset%Quantum==0&&
        bytes>0&&bytes<=std::min(Slice,total-offset)&&
        (bytes==total-offset||(bytes>=MinSlice&&bytes%Quantum==0));
}
// UE FlushNet charges PacketBytes*8, not MaxPacket*8. Bound the
// measured envelope plus RPC/bunch margin, byte rounding and actual packet
// overhead; keep the single-packet cap and the independent Mover reserve.
// No positive J3 debt is permitted. The margin is a pilot policy and must
// be verified against actual net traces, not a claim of measured overhead.
inline bool budget(bool ready,int64_t queued,int64_t buffered,int64_t measured,
                   int64_t maxBunch,int64_t maxPacketBytes,int64_t packetOverhead) noexcept {
    if(!ready||queued>=0||queued<INT32_MIN||buffered<0||buffered>128||
       measured<=0||measured>8192||maxBunch<=0||maxBunch>65536||
       maxPacketBytes<=0||maxPacketBytes>8192||packetOverhead<0||packetOverhead>1024)return false;
    if(measured+RpcMarginBits+buffered>maxBunch)return false;
    const int64_t payloadBits=measured+RpcMarginBits+buffered;
    const int64_t packetCharge=((payloadBits+7)/8+packetOverhead)*8;
    return payloadBits<=maxPacketBytes*8&&
        packetCharge<=(maxPacketBytes+packetOverhead)*8&&
        -queued>=packetCharge+MoverReserveBits;
}
// Exact v6 envelope packs bounded positive identity/length fields and
// implies initial TX1/serial1. Caller measures the actual header for this
// offset (payload count remains fixed uint16), then measures chosen chunk.
inline constexpr int64_t MaxFragmentHeaderBits=696;
inline int32_t chooseSlice(int32_t total,int32_t offset,bool ready,int64_t queued,int64_t buffered,
                           int64_t maxBunch,int64_t maxPacketBytes,int64_t packetOverhead,int64_t headerBits,transport::Profile profile=transport::Profile::Legacy) noexcept {
    if(headerBits<=0||headerBits>MaxFragmentHeaderBits+(profile==transport::Profile::Scaled?128:0)||total<LogicalHeader||total>transport::logical(profile)||offset<0||offset>=total||offset%Quantum!=0||
       !ready||queued>=0||queued<INT32_MIN||buffered<0||buffered>128||
       maxBunch<=0||maxBunch>65536||maxPacketBytes<=0||maxPacketBytes>8192||
       packetOverhead<0||packetOverhead>1024)return 0;
    const int64_t credit=-queued-MoverReserveBits-packetOverhead*8;
    const int64_t bits=std::min({maxBunch,maxPacketBytes*8,(credit/8)*8})
        -RpcMarginBits-buffered-headerBits;
    if(bits<=0)return 0;
    const int32_t remaining=total-offset;
    int32_t n=int32_t(std::min<int64_t>({bits/8,Slice,remaining}));
    if(n!=remaining)n=(n/Quantum)*Quantum;
    return shape(total,offset,n,profile)&&budget(ready,queued,buffered,headerBits+int64_t(n)*8,
                                         maxBunch,maxPacketBytes,packetOverhead)?n:0;
}
struct Key {
    int32_t world=0,epoch=0,recipient=0,generation=0,total=0;
    int64_t serial=0,tx=0;
    uint16_t index=0,count=0;
    std::array<uint8_t,32> digest{};
    transport::Profile profile=transport::Profile::Legacy;
    bool operator==(const Key&)const=default;
    bool valid()const noexcept {
        return world>0&&epoch>0&&recipient>0&&generation>0&&(profile==transport::Profile::Scaled?(serial>0&&tx>0):(serial==1&&tx==1))&&total>0&&size_t(total)<=transport::field(profile)&&
            count>0&&count<=transport::parts(profile)&&index<count&&std::any_of(digest.begin(),digest.end(),[](auto b){return b!=0;});
    }
};
// Scoped scaled-transfer wait, not an authority or publication receipt.
// Only accepted contiguous fragments on the authenticated channel can move
// the idle clock. Retries never reset the absolute transaction deadline.
// After final fragment, a separate bounded decode/display/NP grace applies.
class ProgressWindow {
public:
    using Clock=std::chrono::steady_clock;
    static constexpr int InstallSeconds=30;
    static constexpr int HardSeconds=transport::lifetimeSeconds(transport::Profile::Scaled);
private:
    const int64_t initialTx_;
    std::optional<Key> key_;
    int32_t total_=0,end_=0;
    Clock::time_point start_{},last_{};
    bool finished_=false;
    bool complete()const noexcept{return key_&&end_==total_&&key_->index+1==key_->count;}
    friend class d32::terrain::j3::gp050join::Completed;
    bool adoptJ2(const Key& terminal,Clock::time_point now)noexcept{
        if(key_||finished_||terminal.profile!=transport::Profile::Scaled||!terminal.valid()||
           terminal.serial>=INT64_MAX||terminal.tx>=INT64_MAX||
           terminal.count!=(size_t(terminal.total)+transport::Part-1)/transport::Part||
           terminal.index+1!=terminal.count)return false;
        const auto remaining=size_t(terminal.total)-size_t(terminal.index)*transport::Part;
        if(!remaining||remaining>transport::Part)return false;
        key_=terminal;total_=end_=LogicalHeader+int32_t(remaining);
        start_=last_=now;finished_=true;return true;
    }
public:
    enum class Start {Fresh=1,RecoveredTX2=2};
    explicit ProgressWindow(Start start=Start::Fresh) noexcept:initialTx_(static_cast<int64_t>(start)){}
    // Existing fresh owner can adopt a terminal R3 checkpoint transfer
    // only after its independent field/pair owner validates installation.
    // This is a serial cursor, NOT an NP or gameplay grant.
    bool adoptCheckpoint(const Key& terminal,Clock::time_point now=Clock::now())noexcept{
        if(key_||finished_||terminal.profile!=transport::Profile::Scaled||
           !terminal.valid()||terminal.serial!=1||terminal.tx<=2||
           terminal.count!=(size_t(terminal.total)+transport::Part-1)/transport::Part||
           terminal.index+1!=terminal.count)return false;
        const auto remaining=size_t(terminal.total)-size_t(terminal.index)*transport::Part;
        if(!remaining||remaining>transport::Part)return false;
        key_=terminal;total_=end_=LogicalHeader+int32_t(remaining);
        start_=last_=now;finished_=true;return true;
    }
    bool pending()const noexcept{return key_&&!finished_;}
    uint64_t transaction()const noexcept{return key_?uint64_t(key_->tx):0;}
    uint64_t serial()const noexcept{return key_?uint64_t(key_->serial):0;}
    bool hardExpired(Clock::time_point now=Clock::now())const noexcept{
        return pending()&&now-start_>=std::chrono::seconds(HardSeconds);
    }
    bool allows(uint64_t tx,Clock::time_point now=Clock::now())const noexcept{
        return pending()&&tx==transaction()&&now>=last_&&
            now-start_<std::chrono::seconds(HardSeconds)&&
            now-last_<std::chrono::seconds(complete()?InstallSeconds:transport::IdleSeconds);
    }
    bool expired(Clock::time_point now=Clock::now())const noexcept{
        return pending()&&!allows(transaction(),now);
    }
    bool observe(const Key& k,int32_t total,int32_t offset,int32_t n,
                 bool newSerial,bool previousInstalled,Clock::time_point now=Clock::now(),
                 bool allowForwardSnapshot=false,bool authorizedRetry=false)noexcept{
        if(k.profile!=transport::Profile::Scaled||!k.valid()||!shape(total,offset,n,k.profile)||
           k.count!=(size_t(k.total)+transport::Part-1)/transport::Part)return false;
        if(key_&&(k.world!=key_->world||k.epoch!=key_->epoch||k.recipient!=key_->recipient||k.generation!=key_->generation))return false;
        if(!key_||k.tx!=key_->tx){
            if(!newSerial||k.index||offset||(!key_?(k.tx!=initialTx_||k.serial!=1):
                (!previousInstalled||k.tx<=key_->tx||
                 (k.tx-key_->tx!=1&&!allowForwardSnapshot)||k.serial<=key_->serial||k.serial-key_->serial!=1)))return false;
            start_=now;finished_=false;
        }else{
            // A locally requested replacement may restart after idle loss,
            // never after the original transaction's absolute deadline.
            const bool retry=authorizedRetry&&newSerial&&k.serial!=key_->serial&&
                now>=last_&&!hardExpired(now)&&pending();
            if(!allows(transaction(),now)&&!retry)return false;
            if(k.serial!=key_->serial){
                if(!newSerial||k.serial<=key_->serial||k.serial-key_->serial!=1||k.index||offset)return false;
                // A resync restarts only the byte cursor, never the deadline.
            }else if(k.index==key_->index){
                if(k!=*key_||total!=total_||offset!=end_)return false;
            }else{
                auto next=*key_;next.index=k.index;
                if(k!=next||k.index!=uint16_t(key_->index+1)||end_!=total_||offset)return false;
            }
        }
        key_=k;total_=total;end_=offset+n;last_=now;return true;
    }
    bool finish(uint64_t tx)noexcept{
        if(!pending()||tx!=transaction()||!complete())return false;
        finished_=true;return true;
    }
};
enum class Status {Reject,Pending,Complete,Duplicate};
class Assembly {
    std::optional<Key> key_;
    int32_t total_=0;
    std::vector<uint8_t> bytes_;
public:
    bool active()const noexcept{return key_.has_value();}
    size_t bufferCapacity()const noexcept{return bytes_.capacity();}
    Status push(const Key& key,int32_t total,int32_t offset,std::span<const uint8_t> bytes) {
        if(!key.valid()||bytes.size()>size_t(Slice)||!shape(total,offset,int32_t(bytes.size()),key.profile))return Status::Reject;
        if(!key_){
            if(offset)return Status::Reject;
            try{bytes_.reserve(size_t(total));}catch(...){return Status::Reject;}
            key_=key;total_=total;
        }
        if(*key_!=key||total_!=total)return Status::Reject;
        if(size_t(offset)<bytes_.size()){
            // Exact repeated byte range, no cursor or idle progress.
            if(bytes.size()<=bytes_.size()-size_t(offset)&&
               std::equal(bytes.begin(),bytes.end(),bytes_.begin()+offset))return Status::Duplicate;
            return Status::Reject;
        }
        if(size_t(offset)!=bytes_.size())return Status::Reject;
        bytes_.insert(bytes_.end(),bytes.begin(),bytes.end());
        return bytes_.size()==size_t(total_)?Status::Complete:Status::Pending;
    }
    std::optional<std::vector<uint8_t>> take(){
        if(!key_||bytes_.size()!=size_t(total_))return {};
        key_.reset();total_=0;auto out=std::move(bytes_);bytes_.clear();return out;
    }
};
} // namespace pwg::j3pace
