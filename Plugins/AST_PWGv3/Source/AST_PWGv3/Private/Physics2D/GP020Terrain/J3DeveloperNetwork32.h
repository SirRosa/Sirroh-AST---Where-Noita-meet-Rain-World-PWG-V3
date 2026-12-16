// Development transport scope restriction only; NOT identity.
#pragma once
#include <array>
#include <charconv>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
namespace d32::terrain::j3::developer {
using IPv4=std::array<uint8_t,4>;
inline std::optional<IPv4> parseIPv4(std::string_view text)noexcept{
    IPv4 ip{};
    for(size_t n=0;n<4;++n){
        const auto end=text.find('.');
        if((n==3)!=(end==std::string_view::npos))return {};
        const auto word=text.substr(0,end);
        if(word.empty()||word.size()>3||(word.size()>1&&word[0]=='0'))return {};
        unsigned v=0;
        const auto r=std::from_chars(word.data(),word.data()+word.size(),v);
        if(r.ec!=std::errc{}||r.ptr!=word.data()+word.size()||v>255)return {};
        ip[n]=uint8_t(v);
        if(n!=3)text.remove_prefix(end+1);
    }
    return ip;
}
inline bool privateLAN(const IPv4& ip)noexcept{
    return ip[0]==10||(ip[0]==172&&ip[1]>=16&&ip[1]<=31)||(ip[0]==192&&ip[1]==168);
}
struct NetworkScope {
    std::array<IPv4,8> allowed{};
    size_t count=0;
    static std::optional<NetworkScope> make(bool allowLAN,std::string_view text)noexcept{
        NetworkScope out;
        if(!allowLAN)return text.empty()?std::optional<NetworkScope>(out):std::nullopt;
        if(text.empty()||text.size()>127)return {};
        for(;;){
            const auto end=text.find(';');
            const auto ip=parseIPv4(text.substr(0,end));
            if(!ip||!privateLAN(*ip)||out.count==out.allowed.size())return {};
            for(size_t n=0;n<out.count;++n)if(out.allowed[n]==*ip)return {};
            out.allowed[out.count++]=*ip;
            if(end==std::string_view::npos)break;
            text.remove_prefix(end+1);
        }
        return out;
    }
    bool accepts(std::span<const uint8_t> bytes)const noexcept{
        // Explicit ::1; also normalize IPv4-mapped IPv6 without allowing
        // arbitrary IPv6 or wildcard address ranges.
        if(bytes.size()==16){
            bool zero=true;
            for(size_t n=0;n<15;++n)if(bytes[n])zero=false;
            if(zero&&bytes[15]==1)return true;
            for(size_t n=0;n<10;++n)if(bytes[n])return false;
            if(bytes[10]!=255||bytes[11]!=255)return false;
            bytes=bytes.last(4);
        }
        if(bytes.size()!=4)return false;
        const IPv4 ip{bytes[0],bytes[1],bytes[2],bytes[3]};
        if(ip==IPv4{127,0,0,1})return true;
        if(!privateLAN(ip))return false;
        for(size_t n=0;n<count&&n<allowed.size();++n)if(ip==allowed[n])return true;
        return false;
    }
};
}
