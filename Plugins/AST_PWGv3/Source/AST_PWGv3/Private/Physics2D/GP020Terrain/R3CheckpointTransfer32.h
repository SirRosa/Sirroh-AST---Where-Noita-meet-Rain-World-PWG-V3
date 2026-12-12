#pragma once
// R3 specific bounded payload on the existing J3 FieldAssembler/TransferWindow
// and authenticated owner channel. Not a second transport, decoder owner or
// NP admission. The independent offer has already bound the exact fresh pair.
#include "R3ClientCheckpoint32.h"
#include "J3TransferWindow32.h"
#include "J3RepairPacking32.h"
namespace d32::terrain::j3 {
namespace r3transfer {
namespace W=pwg::gp050::catchup::W;
namespace F=pwg::gp050::catchup::F;
namespace R=pwg::gp050::fresh;
using Scope=pwg::gp050::catchup::TransferScope;
using Time=std::chrono::steady_clock;
inline constexpr auto Profile=transport::Profile::Scaled;
inline constexpr uint32_t Magic=0x33524350u;
inline constexpr uint16_t Version=1;
inline constexpr size_t EnvelopeLimit=4096,Header=16;
struct Pin {
    TransferId id;
    Scope scope;
    bool valid()const noexcept{
        return id.valid()&&scope.valid()&&id.transaction>2&&
            id.fieldEpoch==scope.field&&id.domainEpoch==scope.domain&&
            id.pawnGeneration==scope.generation&&id.serial==scope.serial;
    }
    bool operator==(const Pin&)const=default;
};
inline std::optional<F::Bytes> pack(std::span<const uint8_t> snapshot,std::span<const uint8_t> activation){
    if(activation.empty()||activation.size()>EnvelopeLimit)return {};
    auto bytes=packRepairField(snapshot,true,Profile);
    if(!bytes||bytes->empty()||bytes->size()>transport::field(Profile)-Header-activation.size())return {};
    W::Writer out;out.u(Magic,4);out.u(Version,2);out.u(0,2);out.u(activation.size(),4);out.u(bytes->size(),4);
    out.bytes.insert(out.bytes.end(),activation.begin(),activation.end());
    out.bytes.insert(out.bytes.end(),bytes->begin(),bytes->end());return std::move(out.bytes);
}
inline R3ClientCheckpoint::Lease decode(std::vector<uint8_t> bytes,const Pin& pin,
        const W::Identity& id,const F::Receipt& receipt,const R::Domain& old,const R::FrameMap& map){
    if(!pin.valid()||pin.id.transaction!=receipt.tx||pin.id.world!=id.config.world||
       bytes.size()<Header||bytes.size()>transport::field(Profile))return {};
    W::Reader r{bytes};
    if(r.u(4)!=Magic||r.u(2)!=Version||r.u(2))return {};
    const auto a=r.u(4),n=r.u(4);
    if(!r.ok||!a||a>EnvelopeLimit||a>bytes.size()-r.pos||!n||n!=bytes.size()-r.pos-a)return {};
    const auto activation=r.bytes.subspan(r.pos,size_t(a));r.pos+=size_t(a);
    auto raw=unpackRepairField(std::vector<uint8_t>(bytes.begin()+r.pos,bytes.end()),true,Profile);
    if(!raw)return {};
    return R3ClientCheckpoint::decode(*raw,activation,id,receipt,old,map,pin.scope,pin.id.player);
}
class Sender final{
    Pin pin_;
    F::Bytes bytes_;
    pwg::j1::Digest digest_{};
    TransferWindow window_{Profile};
    Time::time_point deadline_;
    uint16_t count_=0;
public:
    static std::optional<Sender> start(const Pin& pin,std::span<const uint8_t> snapshot,
                std::span<const uint8_t> activation,Time::time_point expiry,Time::time_point now=Time::now()){
        if(!pin.valid()||expiry<=now||expiry-now>std::chrono::seconds(30))return {};
        auto packed=pack(snapshot,activation);if(!packed)return {};
        Sender s;s.pin_=pin;s.bytes_=std::move(*packed);s.digest_=payloadHash(s.bytes_);s.deadline_=expiry;
        s.count_=uint16_t((s.bytes_.size()+PartMax-1)/PartMax);
        if(!s.window_.begin(pin.id.serial,s.count_))return {};
        return s;
    }
    const Pin& pin()const noexcept{return pin_;}
    bool complete()const noexcept{return window_.complete();}
    uint16_t outstanding()const noexcept{return window_.outstanding();}
    // Native sender advances the existing logical window only after all
    // credit-paced fragments of this exact part were sent. Peek is read-only.
    struct View {PartHeader header;std::span<const uint8_t> bytes;};
    bool expired(Time::time_point now=Time::now())const noexcept{return now>=deadline_;}
    std::optional<View> peek(Time::time_point now=Time::now())const noexcept{
        auto next=window_.peek();if(!next||expired(now))return {};
        PartHeader h{pin_.id,uint32_t(bytes_.size()),*next,count_,digest_,Profile};
        return View{h,std::span<const uint8_t>(bytes_).subspan(size_t(*next)*PartMax,std::min(PartMax,bytes_.size()-size_t(*next)*PartMax))};
    }
    bool sent(const PartHeader& h,Time::time_point now=Time::now())noexcept{
        auto v=peek(now);return v&&v->header==h&&window_.next()==std::optional<uint16_t>(h.index);
    }
    template<class Emit> bool pump(Emit&& emit,Time::time_point now=Time::now()){
        if(now>=deadline_)return false;
        for(uint16_t i=0;i<FieldWindow;++i){
            auto v=peek(now);if(!v)return true;
            if(!partValid(v->header,v->bytes.size(),Profile)||!emit(v->header,v->bytes)||!sent(v->header,now))return false;
        }
        return true;
    }
    AckProgress ack(uint64_t serial,uint16_t part,Time::time_point now=Time::now())noexcept{
        return now>=deadline_||serial!=pin_.id.serial?AckProgress::Invalid:window_.ack(serial,part);
    }
};
class Receiver final{
    const Pin pin_;
    const W::Identity identity_;
    const F::Receipt expected_;
    const R::Domain old_;
    const R::FrameMap map_;
    const Time::time_point deadline_;
    FieldAssembler assembly_;
    std::optional<F::Bytes> complete_;
    struct Ticket final{};
    std::shared_ptr<const Ticket> ticket_;
    bool closed_=false,handedOff_=false;
public:
    class Job;
    class Result final{
        friend class Receiver;friend class Job;
        std::shared_ptr<const Ticket> ticket_;
        R3ClientCheckpoint::Lease decoded_;
        Result(std::shared_ptr<const Ticket> t,R3ClientCheckpoint::Lease d):ticket_(std::move(t)),decoded_(std::move(d)){}
    public:
        Result(Result&&)=default;Result& operator=(Result&&)=default;
        Result(const Result&)=delete;Result& operator=(const Result&)=delete;
    };
    class Job final{
        friend class Receiver;
        std::shared_ptr<const Ticket> ticket_;
        F::Bytes bytes_;
        Pin pin_;W::Identity identity_;F::Receipt expected_;R::Domain old_;R::FrameMap map_;
        Job(std::shared_ptr<const Ticket> t,F::Bytes b,Pin p,W::Identity i,F::Receipt e,R::Domain old,R::FrameMap map):
            ticket_(std::move(t)),bytes_(std::move(b)),pin_(std::move(p)),identity_(std::move(i)),expected_(std::move(e)),old_(std::move(old)),map_(std::move(map)){}
    public:
        Job(Job&&)=default;Job& operator=(Job&&)=default;
        Job(const Job&)=delete;Job& operator=(const Job&)=delete;
        Result run()&&{
            auto t=std::move(ticket_);
            try{return Result(t,t?decode(std::move(bytes_),pin_,identity_,expected_,old_,map_):nullptr);}
            catch(...){return Result(std::move(t),{});}
        }
    };
    Receiver(Pin pin,W::Identity identity,F::Receipt expected,R::Domain old,R::FrameMap map,Time::time_point deadline):
        pin_(std::move(pin)),identity_(std::move(identity)),expected_(std::move(expected)),old_(std::move(old)),
        map_(std::move(map)),deadline_(deadline),assembly_(pin_.id,Profile){
        const auto now=Time::now();
        if(!pin_.valid()||!identity_.valid()||!identity_.generalizedMaterials||identity_.active.isLegacy()||
           pin_.id.transaction!=expected_.tx||pin_.id.world!=identity_.config.world||
           pin_.id.fieldEpoch!=identity_.fieldEpoch||identity_.domainEpoch!=old_.epoch||
           pin_.scope.session!=map_.domain().session||pin_.id.domainEpoch!=map_.domain().epoch||
           !F::encodeWitnessV2(expected_,*identity_.registry)||deadline_<=now||deadline_-now>std::chrono::seconds(30))
            throw std::invalid_argument("R3 checkpoint receive scope");
    }
    const Pin& pin()const noexcept{return pin_;}
    Time::time_point deadline()const noexcept{return deadline_;}
    bool expired(Time::time_point now=Time::now()){
        if(now>=deadline_||assembly_.expire(now)){close();return true;}return false;
    }
    void close()noexcept{closed_=true;assembly_.discard();complete_.reset();ticket_.reset();}
    PartStatus accept(const Pin& actual,const PartHeader& h,std::span<const uint8_t> part,Time::time_point now=Time::now()){
        if(closed_||actual!=pin_||h.id!=pin_.id||h.profile!=Profile||handedOff_||ticket_||complete_)return PartStatus::Rejected;
        if(expired(now))return PartStatus::Expired;
        const auto status=assembly_.accept(h,part,now);
        if(status==PartStatus::Conflict||status==PartStatus::Expired){close();return status;}
        if(status==PartStatus::Complete){
            auto raw=assembly_.take();if(!raw){close();return PartStatus::Conflict;}
            complete_=std::move(raw);
        }
        return status;
    }
    std::optional<Job> take(const Pin& actual,Time::time_point now=Time::now()){
        if(closed_||actual!=pin_||handedOff_||ticket_||!complete_||expired(now))return {};
        auto t=std::make_shared<const Ticket>();
        Job job(t,std::move(*complete_),pin_,identity_,expected_,old_,map_);
        complete_.reset();ticket_=std::move(t);return std::optional<Job>(std::move(job));
    }
    R3ClientCheckpoint::Lease finish(const Pin& actual,Result&& r,Time::time_point now=Time::now()){
        if(closed_||actual!=pin_||handedOff_||!ticket_||r.ticket_!=ticket_||expired(now))return {};
        r.ticket_.reset();ticket_.reset();
        if(!r.decoded_||r.decoded_->scope()!=pin_.scope||r.decoded_->recipient()!=pin_.id.player){close();return {};}
        handedOff_=true;return std::move(r.decoded_);
    }
};
}
}
