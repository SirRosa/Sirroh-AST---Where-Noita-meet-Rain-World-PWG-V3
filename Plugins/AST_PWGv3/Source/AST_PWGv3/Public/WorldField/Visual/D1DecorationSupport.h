#pragma once
#include "WorldField/Visual/ShowcaseField.h"
#include <tuple>

namespace pwg::field::visual::d1 {
// The initial canonical field determines candidate identities. A later
// committed root can only remove them. Never use a recovered live root
// as its own baseline: restore the verified TX1 base from the same world.
class BaselineDecorations {
    using Anchor=showcase::Anchor;
    Config identity_{};
    std::vector<Anchor> candidates_;
    static auto identity(const Config& x){
        return std::tuple{x.world,x.generatorVersion,x.generatorHash,x.seed,
            x.schema,x.cellCmNumerator,x.cellCmDenominator,x.side};
    }
    static bool supported(const Snapshot& r,const Anchor& a){
        if(!showcase::validAnchor(r,a))return false;
        // A hanging visual root can be removed entirely when either
        // its anchor or its small original air footprint is invalid.
        if(a.kind!=showcase::Kind::Root)return true;
        const int cm=int(r.config().cellCmNumerator);
        if(cm<=0||!std::isfinite(a.height)||a.height<=0||a.height>160.)return false;
        for(int i=1;i<=int(std::ceil(a.height/cm));++i){
            const auto p=offset(a.cell,0,-i,r.config().side);
            const auto support=p?showcase::occupied(r,*p):std::nullopt;
            if(!support||*support)return false;
        }
        return true;
    }
public:
    static std::optional<BaselineDecorations> capture(const Snapshot& verifiedBase){
        if(verifiedBase.transaction()!=1)return {};
        auto list=showcase::decorations(verifiedBase);
        if(!list||list->size()>320)return {};
        BaselineDecorations result;result.identity_=verifiedBase.config();
        for(const auto& a:*list)if(supported(verifiedBase,a))result.candidates_.push_back(a);
        return result;
    }
    std::optional<std::vector<Anchor>> project(const Snapshot& current)const{
        if(current.transaction()==0||identity(current.config())!=identity(identity_))return {};
        std::vector<Anchor> result;result.reserve(candidates_.size());
        for(const auto& a:candidates_)if(supported(current,a))result.push_back(a);
        return result;
    }
};
}
