#pragma once
#include "WorldField/Persistence/F5RotationSupervisor.h"
#include <set>

namespace pwg::field::a2::f5 {
// The normal path walk is unchanged. For explicit Windows GUID-addressed
// test storage, the actual filesystem root is Volume{...}\\, not the
// synthetic Win32 device prefix \\\\?\\. Walk all real ancestors including
// that volume root with the same trusted policy and symlink-status checks.
inline std::optional<std::vector<fs::path>> GuidVolumePhysicalChain(const fs::path& path,const fs::path& volumeRoot){
#if defined(_WIN32)
    const auto name=volumeRoot.wstring();
    if(!path.is_absolute()||path.lexically_normal()!=path||
       name.size()!=48||name.compare(0,11,L"\\\\?\\Volume{")!=0||name.back()!=L'}')return {};
    bool nonzero=false;
    for(size_t i=11;i<47;++i){
        const auto c=name[i];
        if(i==19||i==24||i==29||i==34){if(c!=L'-')return {};}
        else{
            if(!((c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f')||(c>=L'A'&&c<=L'F')))return {};
            nonzero|=c!=L'0';
        }
    }
    if(!nonzero)return {};
    std::vector<fs::path> chain;
    for(auto p=path;!p.empty();){
        if(p==volumeRoot){chain.emplace_back(name+L"\\");return chain;}
        chain.push_back(p);
        auto parent=p.parent_path();if(parent==p)break;p=parent;
    }
#else
    (void)path;(void)volumeRoot;
#endif
    return {};
}
inline bool SafeGuidVolumePhysical(const fs::path& path,const P::PhysicalPolicy& policy,const fs::path& volumeRoot){
    auto chain=GuidVolumePhysicalChain(path,volumeRoot);
    if(!policy||!chain)return false;
    for(const auto& physical:*chain){
        if(!policy(physical))return false;
        std::error_code ec;auto status=fs::symlink_status(physical,ec);
        if(fs::is_symlink(status)||(ec&&ec!=std::errc::no_such_file_or_directory))return false;
        if(physical==chain->back()&&(ec||!fs::is_directory(status)))return false;
    }
    return true;
}
// File-backed implementation for an independently provisioned supervisor
// namespace. The authority must protect this directory and its generation
// history against WAL writers, clients and rollback; ordinary file hashes
// are NOT authentication. No default directory, auto-genesis, ACL change or
// WAL-derived pin. Caller supplies a trusted physical/provisioning policy.
// One protected append-only generation marker per canonical pin record.
class DurableRotationTrustSupervisor final : public IRotationTrustSupervisor {
    static constexpr uint32_t Magic=0x34534750;
    static constexpr uint64_t MaxGenerations=256;
    static constexpr size_t MarkerLimit=256;
    const fs::path dir_;
    const P::PhysicalPolicy policy_;
    const W::Identity identity_;
    const fs::path guidVolumeRoot_;
    ExclusiveWriter lock_;
    bool locked_=false,failed_=false;
    std::future<Reply> work_;
    struct State {Snapshot snapshot;Digest marker;};
    bool safe(const fs::path& p)const{
        return guidVolumeRoot_.empty()?P::SafePhysical(p,policy_):SafeGuidVolumePhysical(p,policy_,guidVolumeRoot_);
    }
    fs::path file(uint64_t n,const char* suffix)const{return dir_/(std::to_string(n)+suffix);}
    static Bytes marker(const W::Identity& id,uint64_t n,const Digest& previous,std::span<const uint8_t> canonical){
        W::Writer w;w.u(Magic,4);w.u(1,2);w.u(0,2);w.u(n,8);
        w.digest(W::identityHash(id.config,*id.registry));w.u(id.fieldEpoch,8);w.u(id.domainEpoch,8);
        w.key(id.origin.chunk);w.u(id.origin.revision,8);w.u(uint32_t(id.origin.radius),4);
        w.u(id.active.side(),2);w.digest(previous);w.digest(W::hash(canonical));seal(w);
        return std::move(w.bytes);
    }
    bool acquire(){
        if(locked_)return true;
        std::error_code ec;
        if(!identity_.valid()||!identity_.generalizedMaterials||!dir_.is_absolute()||
           dir_!=dir_.lexically_normal()||dir_.filename()!="R4-Trust"||
           !safe(dir_)||!fs::is_directory(dir_,ec)||ec||
           !safe(dir_/".writer.lock"))return false;
        locked_=lock_.acquire(dir_/".writer.lock");return locked_;
    }
    bool absent(const fs::path& p)const{return safe(p)&&P::IsAbsent(p);}
    std::optional<Bytes> read(const fs::path& p,size_t limit)const{
        std::error_code ec;
        if(!safe(p)||!fs::is_regular_file(p,ec)||ec)return {};
        auto n=fs::file_size(p,ec);if(ec||!n||n>limit)return {};
        Bytes b(static_cast<size_t>(n));std::ifstream in(p,std::ios::binary);
        if(!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(n))||
           in.peek()!=std::char_traits<char>::eof()||in.bad())return {};
        return b;
    }
    bool put(uint64_t n,const char* suffix,const Bytes& bytes)const{
        const auto final=file(n,suffix),pending=file(n,(std::string(suffix)+".pending").c_str());
        if(!absent(final)||!absent(pending)||!writeFile(pending,bytes))return false;
        auto observed=read(pending,bytes.size());
        if(!observed||*observed!=bytes||!publish(pending,final))return false;
        observed=read(final,bytes.size());return observed&&*observed==bytes;
    }
    // Scan the generation ledger independently of the canonical pin bytes.
    // Every generation is retained; missing, orphaned or pending data denies
    // startup rather than silently reverting to an older generation.
    std::optional<State> scan()const{
        if(!locked_||!safe(dir_))return {};
        std::set<fs::path> expected{dir_/".writer.lock"};
        State result{};
        for(uint64_t n=0;n<=MaxGenerations;++n){
            const auto m=file(n,".generation");
            if(absent(m)){if(!n)return {};break;}
            Bytes bytes;
            if(n){
                auto pin=read(file(n,".pins"),RotationTrustLimit);
                if(!pin)return {};
                bytes=std::move(*pin);expected.insert(file(n,".pins"));
                const auto old=DecodeSupervisorSnapshot(result.snapshot,identity_);
                const auto next=DecodeSupervisorSnapshot({n,bytes},identity_);
                if(!old||!next||!validTransition(*old,*next))return {};
            }
            auto actual=read(m,MarkerLimit);
            const auto canonical=marker(identity_,n,result.marker,bytes);
            if(!actual||*actual!=canonical)return {};
            result={{n,std::move(bytes)},W::hash(canonical)};expected.insert(m);
        }
        std::error_code ec;
        for(fs::directory_iterator it(dir_,ec),end;!ec&&it!=end;it.increment(ec))
            if(!expected.erase(it->path()))return {};
        if(ec||!expected.empty())return {};
        return result;
    }
    bool sameIdentity(const W::Identity& id)const{
        return identity_.valid()&&identity_.generalizedMaterials&&id.valid()&&id.generalizedMaterials&&
            marker(id,0,{}, {})==marker(identity_,0,{}, {});
    }
    static bool validTransition(const RotationTrustRecord& old,const RotationTrustRecord& next)noexcept{
        if(old.generation>=MaxGenerations||next.generation!=old.generation+1)return false;
        if(!old.pins.prepared)return next.pins.active==old.pins.active&&bool(next.pins.prepared);
        // The second branch is only requested by cold reconciliation after
        // exact independent ACK and verified old chain. No arbitrary pin.
        return !next.pins.prepared&&
            (next.pins.active==old.pins.prepared||next.pins.active==old.pins.active);
    }
    Reply cas(const Snapshot& expected,const Snapshot& next)const{
        try{
            const auto old=scan();
            const auto before=DecodeSupervisorSnapshot(expected,identity_);
            const auto after=DecodeSupervisorSnapshot(next,identity_);
            if(!old||old->snapshot!=expected||!before||!after||!validTransition(*before,*after))return {Result::ConflictOrUnknown,{}};
            const auto m=marker(identity_,next.generation,old->marker,next.canonical);
            if(!put(next.generation,".pins",next.canonical)||!put(next.generation,".generation",m))
                return {Result::ConflictOrUnknown,{}};
            auto observed=scan();
            return observed&&observed->snapshot==next?Reply{Result::Verified,observed->snapshot}:Reply{Result::ConflictOrUnknown,{}};
        }catch(...){return {Result::ConflictOrUnknown,{}};}
    }
public:
    DurableRotationTrustSupervisor(fs::path provisioned,P::PhysicalPolicy trustedPolicy,W::Identity identity,
                                   fs::path guidVolumeRoot={}):
        dir_(std::move(provisioned)),policy_(std::move(trustedPolicy)),identity_(std::move(identity)),
        guidVolumeRoot_(std::move(guidVolumeRoot)){}
    ~DurableRotationTrustSupervisor()override{if(work_.valid())work_.wait();}
    DurableRotationTrustSupervisor(const DurableRotationTrustSupervisor&)=delete;
    // Explicit supervisor-side provisioning ONLY; never invoked by game
    // startup. Caller attests this is a genuinely new independent namespace.
    bool ProvisionFresh(){
        try{
            if(failed_||work_.valid()||!acquire())return false;
            std::error_code ec;
            for(fs::directory_iterator it(dir_,ec),end;!ec&&it!=end;it.increment(ec))
                if(it->path()!=dir_/".writer.lock")return false;
            if(ec||!put(0,".generation",marker(identity_,0,{},{})))return false;
            auto actual=scan();return actual&&actual->snapshot==Snapshot{};
        }catch(...){return false;}
    }
    std::optional<Snapshot> Load(const W::Identity& id)override{
        try{
            if(failed_||work_.valid()||!sameIdentity(id)||!acquire())return {};
            auto state=scan();return state?std::optional<Snapshot>(std::move(state->snapshot)):std::nullopt;
        }catch(...){return {};}
    }
    bool SubmitCAS(const W::Identity& id,const Snapshot& expected,const Snapshot& next)override{
        try{
            if(failed_||work_.valid()||!locked_||!sameIdentity(id))return false;
            work_=std::async(std::launch::async,[this,expected,next]{return cas(expected,next);});return true;
        }catch(...){failed_=true;return false;}
    }
    Reply PollCAS()override{
        if(failed_||!work_.valid())return {Result::ConflictOrUnknown,{}};
        if(work_.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return {};
        try{auto r=work_.get();failed_=r.result!=Result::Verified;return r;}
        catch(...){failed_=true;return {Result::ConflictOrUnknown,{}};}
    }
};
} // namespace pwg::field::a2::f5
