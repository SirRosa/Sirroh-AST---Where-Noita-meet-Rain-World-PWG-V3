// Bounded owner-channel pacing; reliable UE transport remains responsible for
// delivery/order. ACKs are pacing claims, never evidence of canonical state.
#pragma once
#include "J3FieldFraming32.h"
namespace d32::terrain::j3::gp050join {class Completed;}
namespace d32::terrain::j3 {
inline constexpr uint16_t FieldWindow=4; // pilot; <=64 KiB outstanding payload
enum class AckProgress{Ignored,Invalid,Progress,Complete};
class TransferWindow final {
    const transport::Profile profile_;
    uint64_t serial_=0;
    uint16_t count_=0,sent_=0,acked_=0;
public:
    explicit TransferWindow(transport::Profile profile=transport::Profile::Legacy):profile_(profile){}
    bool begin(uint64_t serial,uint16_t count)noexcept{
        if(count_||!serial||serial<=serial_||!count||count>transport::parts(profile_))return false;
        serial_=serial;count_=count;sent_=acked_=0;return true;
    }
    std::optional<uint16_t> peek()const noexcept{
        if(!count_||sent_==count_||sent_-acked_>=FieldWindow)return {};
        return sent_;
    }
    std::optional<uint16_t> next()noexcept{
        auto i=peek();if(i)++sent_;return i;
    }
    AckProgress ack(uint64_t serial,uint16_t index)noexcept{
        if(!serial||serial>serial_)return AckProgress::Invalid;
        if(serial<serial_||!count_||index<acked_)return AckProgress::Ignored;
        if(index!=acked_||index>=sent_||index>=count_)return AckProgress::Invalid;
        ++acked_;return acked_==count_?AckProgress::Complete:AckProgress::Progress;
    }
    bool complete()const noexcept{return count_&&acked_==count_;}
    uint16_t outstanding()const noexcept{return sent_-acked_;}
    void retire()noexcept{count_=sent_=acked_=0;} // high-water retained
};
// One in-flight recovery, exact serial retirement, bounded wait for replacement.
// Same-generation stale messages can drain harmlessly; never ACK/reassemble them.
// The owner separately checks channel, transaction, root and display.
class TransferRecovery final {
    using Clock=std::chrono::steady_clock;
    uint64_t current_=0,retired_=0,installed_=0;
    uint8_t attempts_=0;
    bool waiting_=false,closed_=false;
    Clock::time_point deadline_{},absolute_{};
    transport::Profile profile_;
    friend class gp050join::Completed;
    bool adoptJ2(uint64_t serial)noexcept{
        if(profile_!=transport::Profile::Scaled||closed_||waiting_||current_||retired_||installed_||
           attempts_||!serial||serial>=uint64_t(INT64_MAX))return false;
        current_=installed_=serial;return true;
    }
public:
    explicit TransferRecovery(transport::Profile profile=transport::Profile::Legacy)noexcept:profile_(profile){}
    enum class Admit{Current,New,Stale,Rejected};
    Admit classify(uint64_t serial)const noexcept{
        if(closed_||!serial)return Admit::Rejected;
        if(serial<=retired_||serial<current_||serial==installed_)return Admit::Stale;
        if(serial==current_)return waiting_?Admit::Stale:Admit::Current;
        if(current_==UINT64_MAX||serial!=current_+1||(current_&&!waiting_&&current_!=installed_))return Admit::Rejected;
        return Admit::New;
    }
    bool start(uint64_t serial,Clock::time_point now=Clock::now())noexcept{
        if(classify(serial)!=Admit::New||expired(now))return false;
        current_=serial;waiting_=false;return true;
    }
    bool request(Clock::time_point now=Clock::now())noexcept{
        if(closed_||waiting_||!current_||current_==installed_||attempts_>=2)return false;
        retired_=current_;++attempts_;waiting_=true;
        deadline_=now+std::chrono::seconds(transport::IdleSeconds);
        absolute_=now+std::chrono::seconds(transport::lifetimeSeconds(profile_));
        return true;
    }
    // First logical part may be lost after authenticated fragments. Only
    // the owner passes that accepted serial, never a speculative future id.
    bool requestAccepted(uint64_t serial,Clock::time_point now=Clock::now())noexcept{
        if(closed_||waiting_||attempts_>=2||!serial)return false;
        if(serial!=current_&&!start(serial,now))return false;
        return request(now);
    }
    // Actual accepted fragments of the specifically requested next serial
    // may keep its idle wait alive. ProgressWindow owns the hard tx cap.
    bool replacementProgress(uint64_t serial,Clock::time_point now=Clock::now())noexcept{
        if(!waiting_||now>=deadline_||now>=absolute_||classify(serial)!=Admit::New)return false;
        deadline_=std::min(absolute_,now+std::chrono::seconds(transport::IdleSeconds));return true;
    }
    bool expired(Clock::time_point now=Clock::now())const noexcept{return waiting_&&(now>=deadline_||now>=absolute_);}
    bool waiting()const noexcept{return waiting_;}
    uint64_t current()const noexcept{return current_;}
    void installed()noexcept{if(!waiting_&&!closed_&&current_){installed_=current_;attempts_=0;}}
    void close()noexcept{closed_=true;waiting_=false;retired_=current_;}
};
} // namespace d32::terrain::j3
