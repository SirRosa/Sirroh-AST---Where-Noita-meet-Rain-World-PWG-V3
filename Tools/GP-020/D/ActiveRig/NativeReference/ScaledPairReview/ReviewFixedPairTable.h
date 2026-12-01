// Review-only fixed-roster custom filter. One immutable owner context.
// No native handles on wire, no runtime topology admission, no second world.
#pragma once
#include <box2d/box2d.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <vector>

namespace d32 {
template<class Key> struct ReviewPairInput {
    enum class Decision:uint8_t{Unknown,Contact,Suppress};
    struct Pair {Key a{},b{};Decision decision=Decision::Unknown;};
    struct Group {uint64_t id=0,generation=0;std::vector<Key> members;std::vector<Pair> pairs;};
    std::vector<Group> groups;
    std::vector<Key> externalSolids;
};
template<class Key> class ReviewFixedPairTable {
public:
    using Input=ReviewPairInput<Key>;
    struct Bound {Key key{};b2ShapeId shape=b2_nullShapeId;b2Filter base{};bool custom=false;};
private:
    struct Row {uint64_t native=0;Key key{};int group=-1;unsigned ordinal=0;b2Filter base{};};
    struct Matrix {uint64_t id=0,generation=0;std::array<uint32_t,23> mask{};};
    std::vector<Row> rows_;
    std::vector<Matrix> groups_;
    mutable std::atomic<bool> fault_{false};
    uint64_t digest_=14695981039346656037ull;
    void mix(uint64_t n){for(int i=0;i<8;++i){digest_^=(n>>(8*i))&255;digest_*=1099511628211ull;}}
    const Row* row(b2ShapeId id)const noexcept{
        const auto n=b2StoreShapeId(id);
        const auto i=std::lower_bound(rows_.begin(),rows_.end(),n,[](const Row& x,uint64_t y){return x.native<y;});
        return i==rows_.end()||i->native!=n?nullptr:&*i;
    }
    static bool equalFilter(b2Filter a,b2Filter b){return a.categoryBits==b.categoryBits&&a.maskBits==b.maskBits&&a.groupIndex==b.groupIndex;}
    static bool baseContact(b2Filter a,b2Filter b){
        return a.groupIndex==0&&b.groupIndex==0&&(a.categoryBits&b.maskBits)&&(b.categoryBits&a.maskBits);
    }
    bool decide(b2ShapeId a,b2ShapeId b)const noexcept{
        const auto x=row(a),y=row(b);
        // Unknown/aliased endpoints are a terminal fault, not a policy
        // decision. The owner checks fault immediately after the solver.
        if(!x||!y||x==y||(x->group<0&&y->group<0)){
            fault_.store(true,std::memory_order_relaxed);return false;
        }
        if(x->group!=y->group)return true; // explicit review policy: cross-group/external solid contact
        return (groups_[size_t(x->group)].mask[x->ordinal]&(uint32_t(1)<<y->ordinal))!=0;
    }
public:
    static bool callback(b2ShapeId a,b2ShapeId b,void* context)noexcept{
        return context&&static_cast<const ReviewFixedPairTable*>(context)->decide(a,b);
    }
    bool faulted()const noexcept{return fault_.load(std::memory_order_relaxed);}
    uint64_t reviewFingerprint()const noexcept{return digest_;} // diagnostic only, NOT a wire digest
    static std::unique_ptr<ReviewFixedPairTable> build(Input input,const std::vector<Bound>& bindings){
        if(input.groups.empty()||input.groups.size()>8||input.externalSolids.empty()||bindings.empty()||bindings.size()>2048)return {};
        auto out=std::unique_ptr<ReviewFixedPairTable>(new ReviewFixedPairTable);
        const uint64_t epoch=bindings.front().key.epoch;std::map<uint64_t,Bound> by;
        std::set<uint64_t> native;
        for(auto& b:bindings)if(!epoch||b.key.epoch!=epoch||!b.key.id||B2_IS_NULL(b.shape)||
            !b.base.categoryBits||b.base.groupIndex!=0||!by.emplace(b.key.id,b).second||
            !native.insert(b2StoreShapeId(b.shape)).second)return {};
        auto resolve=[&](Key k)->const Bound*{auto i=by.find(k.id);return k.epoch==epoch&&i!=by.end()?&i->second:nullptr;};
        std::set<uint64_t> used;
        std::sort(input.groups.begin(),input.groups.end(),[](auto& a,auto& b){return a.id<b.id;});
        std::sort(input.externalSolids.begin(),input.externalSolids.end(),[](auto a,auto b){return a.id<b.id;});
        out->mix(epoch);out->mix(input.groups.size());out->mix(input.externalSolids.size());
        for(auto& k:input.externalSolids){
            auto b=resolve(k);if(!b||b->custom||!used.insert(k.id).second)return {};
            out->rows_.push_back({b2StoreShapeId(b->shape),k,-1,0,b->base});out->mix(k.id);
            out->mix(b->base.categoryBits);out->mix(b->base.maskBits);
        }
        uint64_t prior=0;
        for(auto& g:input.groups){
            if(!g.id||g.id<=prior||!g.generation||g.members.size()!=23||g.pairs.size()!=253)return {};
            prior=g.id;Matrix m{};m.id=g.id;m.generation=g.generation;
            std::sort(g.members.begin(),g.members.end(),[](auto a,auto b){return a.id<b.id;});
            std::map<uint64_t,unsigned> ord;
            out->mix(g.id);out->mix(g.generation);
            const int gi=int(out->groups_.size());
            for(unsigned i=0;i<23;++i){
                auto k=g.members[i];auto b=resolve(k);
                if(!b||!b->custom||!used.insert(k.id).second||!ord.emplace(k.id,i).second)return {};
                out->rows_.push_back({b2StoreShapeId(b->shape),k,gi,i,b->base});out->mix(k.id);
                out->mix(b->base.categoryBits);out->mix(b->base.maskBits);
            }
            std::set<std::pair<unsigned,unsigned>> seen;
            for(auto& p:g.pairs){
                if(p.a.epoch!=epoch||p.b.epoch!=epoch||p.a==p.b||!ord.contains(p.a.id)||!ord.contains(p.b.id)||
                    (p.decision!=Input::Decision::Contact&&p.decision!=Input::Decision::Suppress))return {};
                unsigned a=ord.at(p.a.id),b=ord.at(p.b.id);if(a>b)std::swap(a,b);
                if(!seen.emplace(a,b).second)return {};
                if(p.decision==Input::Decision::Contact){
                    if(!baseContact(resolve(p.a)->base,resolve(p.b)->base))return {};
                    m.mask[a]|=uint32_t(1)<<b;m.mask[b]|=uint32_t(1)<<a;
                }
            }
            for(auto mask:m.mask)out->mix(mask);
            out->groups_.push_back(m);
        }
        if(used.size()!=bindings.size())return {};
        // This review deliberately admits only all-solid cross-group and
        // external contact. A callback can never override a false base mask.
        for(auto& a:out->rows_)for(auto& b:out->rows_)
            if(a.group!=b.group&&!baseContact(a.base,b.base))return {};
        std::sort(out->rows_.begin(),out->rows_.end(),[](auto& a,auto& b){return a.native<b.native;});
        return out;
    }
    bool matches(const std::vector<Bound>& bindings)const{
        if(faulted()||bindings.size()!=rows_.size())return false;
        std::set<uint64_t> seen;
        for(auto& b:bindings){auto x=row(b.shape);
            if(!x||x->key!=b.key||!seen.insert(x->native).second||(x->group>=0)!=b.custom||!equalFilter(x->base,b.base))return false;}
        return true;
    }
};
}
