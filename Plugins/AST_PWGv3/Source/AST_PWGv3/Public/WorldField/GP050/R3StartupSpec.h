#pragma once
// Explicit local supervisor input. Never populated from RPC, the archive
// being recovered, or the peer. The actual host supplies its fresh session
// and actual NP next frame independently. No production recovery grant.
#include "WorldField/GP050/DomainBoundaryRecord.h"
#include <charconv>
namespace pwg::gp050::fresh {
struct R3StartupSpec {
    uint64_t fieldEpoch=0,archivedEpoch=0,archivedTick=0,requestHighWater=0;
    ExactIdentity archivedSession;
    catchup::F::Receipt head;
    static constexpr int32_t Lead=600,PairLead=1800;
    static std::optional<R3StartupSpec> parse(std::string_view text,const field::Registry& reg){
        constexpr size_t N=7;
        if(text.size()>2*catchup::F::ProductMarkerBytes+256)return {};
        std::array<std::string_view,N> f{};
        for(size_t n=0;n<N-1;++n){
            auto pos=text.find(',');
            if(pos==text.npos)return {};
            f[n]=text.substr(0,pos);text.remove_prefix(pos+1);
        }
        f.back()=text;
        if(f[0]!="R3V1"||text.find(',')!=text.npos)return {};
        auto number=[](std::string_view s,uint64_t& v){
            if(s.empty()||(s.size()>1&&s.front()=='0'))return false;
            auto p=std::from_chars(s.data(),s.data()+s.size(),v);
            return p.ec==std::errc{}&&p.ptr==s.data()+s.size();
        };
        R3StartupSpec out;
        if(!number(f[1],out.fieldEpoch)||!number(f[2],out.archivedEpoch)||
           !number(f[3],out.archivedTick)||!number(f[4],out.requestHighWater)||
           !out.fieldEpoch||out.fieldEpoch>=uint64_t(INT32_MAX)||
           !out.archivedEpoch||out.archivedEpoch>=uint64_t(INT32_MAX)-1||
           !out.archivedTick||out.archivedTick>=UINT64_MAX-uint64_t(INT32_MAX)-1||
           !out.requestHighWater||out.requestHighWater==UINT64_MAX)return {};
        out.archivedSession=ExactIdentity(f[5]);
        if(!out.archivedSession.valid()||text.empty()||text.size()%2||text.size()>2*catchup::F::ProductMarkerBytes)return {};
        auto nibble=[](char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;};
        catchup::F::Bytes raw;raw.reserve(text.size()/2);
        for(size_t i=0;i<text.size();i+=2){
            int a=nibble(text[i]),b=nibble(text[i+1]);if(a<0||b<0)return {};
            raw.push_back(uint8_t(a*16+b));
        }
        auto receipt=catchup::F::decodeWitnessV2(raw,reg);
        if(!receipt||receipt->tx<=2||receipt->tx>=catchup::F::MaxTransactions||
           out.requestHighWater<receipt->tx-1)return {};
        out.head=*receipt;return out;
    }
    Domain archived()const noexcept{return {archivedSession,archivedEpoch};}
    std::optional<Domain> live(const ExactIdentity& actualSession)const noexcept{
        Domain d{actualSession,archivedEpoch+1};
        return d.valid()&&d.session!=archivedSession?std::optional<Domain>(d):std::nullopt;
    }
    std::optional<FrameMap> map(const ExactIdentity& actualSession,int64_t actualNext,int32_t lead=Lead)const noexcept{
        auto d=live(actualSession);
        if(!d||(lead!=Lead&&lead!=PairLead)||actualNext<0||actualNext>=int64_t(INT32_MAX)-lead-1)return {};
        return FrameMap::create(archived(),*d,archivedTick,archivedTick+1,actualNext+lead);
    }
    std::shared_ptr<const VerifiedDomainBoundary> plan(const catchup::W::Identity& archiveIdentity,
             const FrameMap& liveMap)const{
        const auto expected=live(liveMap.domain().session);
        if(!expected||archiveIdentity.fieldEpoch!=fieldEpoch||archiveIdentity.domainEpoch!=archivedEpoch||
           liveMap.domain()!=*expected||liveMap.domainBase()!=archivedTick+1)return {};
        auto next=archiveIdentity;next.domainEpoch=liveMap.domain().epoch;
        return VerifiedDomainBoundary::createExpected(head,archiveIdentity,next,archived(),liveMap.domain(),
            archivedTick,liveMap.domainBase(),liveMap.nativeBase(),requestHighWater);
    }
};
}
