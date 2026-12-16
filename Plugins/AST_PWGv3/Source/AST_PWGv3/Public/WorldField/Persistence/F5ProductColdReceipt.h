#pragma once
#include "WorldField/Persistence/F5Journal.h"
#include <charconv>
#include <string_view>

namespace pwg::field::a2::f5 {
// Local operator's explicit v2 archived receipt. Not a wire protocol or
// permission to resume old gameplay. Canonical marker bytes are decoded by
// the existing F5 codec against the independently configured registry.
struct ProductColdReceipt {
    uint64_t first=0,budget=0;
    Receipt head{};
    static std::optional<ProductColdReceipt> Parse(std::string_view s,const Registry& reg){
        const auto a=s.find(',');
        if(a==s.npos)return {};
        const auto b=s.find(',',a+1);
        if(b==s.npos||s.find(',',b+1)!=s.npos)return {};
        auto number=[](std::string_view text,uint64_t& v){
            if(text.empty()||(text.size()>1&&text.front()=='0'))return false;
            const auto result=std::from_chars(text.data(),text.data()+text.size(),v);
            return result.ec==std::errc{}&&result.ptr==text.data()+text.size();
        };
        ProductColdReceipt out;
        if(!number(s.substr(0,a),out.first)||!number(s.substr(a+1,b-a-1),out.budget)||
           out.first>=uint64_t(INT32_MAX)||!out.budget||out.budget>uint64_t(INT32_MAX)-out.first)return {};
        const auto encoded=s.substr(b+1);
        if(encoded.size()<2||encoded.size()>2*ProductMarkerBytes||encoded.size()%2)return {};
        auto nibble=[](char c)->int{
            if(c>='0'&&c<='9')return c-'0';
            if(c>='a'&&c<='f')return c-'a'+10;
            return -1;
        };
        Bytes bytes;bytes.reserve(encoded.size()/2);
        for(size_t n=0;n<encoded.size();n+=2){
            const auto hi=nibble(encoded[n]),lo=nibble(encoded[n+1]);
            if(hi<0||lo<0)return {};
            bytes.push_back(uint8_t(16*hi+lo));
        }
        auto receipt=decodeWitnessV2(bytes,reg);
        // This historical replay scope requires at least one committed
        // removal; the current owner claims the last removal high-water.
        if(!receipt||receipt->tx<2)return {};
        out.head=std::move(*receipt);return out;
    }
};
}
