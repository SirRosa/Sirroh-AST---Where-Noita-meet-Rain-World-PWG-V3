#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace pwg::gp050 {
// Trusted server lifecycle binds scopes, not RPCs. Session/domain are distinct;
// pawn generation changes within a connection must also retire the old scope.
struct ExactIdentity {
    static constexpr size_t MaxBytes=80;
    std::array<char,MaxBytes> value{};
    uint8_t bytes=0;
    ExactIdentity()=default;
    ExactIdentity(std::string_view input)noexcept {
        if(input.empty()||input.size()>MaxBytes)return;
        for(char c:input)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
                           (c>='0'&&c<='9')||c=='-'||c=='_'))return;
        std::copy(input.begin(),input.end(),value.begin());
        bytes=static_cast<uint8_t>(input.size());
    }
    ExactIdentity(const char* input)noexcept:ExactIdentity(std::string_view(input)){}
    bool valid()const noexcept {
        if(!bytes||bytes>MaxBytes)return false;
        for(size_t n=0;n<bytes;++n){
            char c=value[n];
            if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
                 (c>='0'&&c<='9')||c=='-'||c=='_'))return false;
        }
        for(size_t n=bytes;n<MaxBytes;++n)if(value[n])return false;
        return true;
    }
    bool operator==(const ExactIdentity&)const=default;
};
struct RequestScope {
    uint64_t principal=0;
    ExactIdentity connectionIncarnation;
    uint64_t pawnGeneration=0;
    ExactIdentity sessionEpoch;
    uint64_t domainEpoch=0;
    bool operator==(const RequestScope&) const = default;
};
struct RequestKey {
    RequestScope scope;
    uint64_t sequence=0;
    bool operator==(const RequestKey&) const = default;
};
// Conversion deliberately preserves exact D1 strings, not a hash or truncated
// GUID. Template depends on MAIN's GP050ToolIntake.h value shape without
// creating another copy of that shared declaration on this lane.
template<class GameplayKey>
RequestScope scopeOf(const GameplayKey& k)noexcept {
    return {k.principal,ExactIdentity(std::string_view(k.connectionIncarnation)),k.pawnGeneration,
            ExactIdentity(std::string_view(k.sessionEpoch)),k.domainEpoch};
}
template<class GameplayKey>
RequestKey keyOf(const GameplayKey& k)noexcept {return {scopeOf(k),k.sequence};}

// Exact little-endian payload for D1 v1. Signed chunk coordinates have their
// specified uint64 modulo representation. No padding, floats, locale, hashes,
// current base revision or server processing tick in duplicate comparison.
template<class Intent>
std::array<uint8_t,52> canonicalPayload(const Intent& i)noexcept {
    std::array<uint8_t,52> result{};size_t at=0;
    auto put=[&](uint64_t v,size_t bytes){
        for(size_t n=0;n<bytes;++n){result[at++]=uint8_t(v&255);v>>=8;}
    };
    put(uint64_t(i.target.cell.chunk.x),8);put(uint64_t(i.target.cell.chunk.z),8);
    put(i.target.cell.x,2);put(i.target.cell.z,2);
    put(i.target.offsetXmm,2);put(i.target.offsetZmm,2);
    put(i.tool.id,4);put(i.tool.revision,4);put(i.tool.rangeMm,4);put(i.tool.radiusMm,4);
    put(i.tool.cooldownTicks,4);put(i.tool.maxCells,4);put(i.tool.cost,4);
    return result;
}
}
