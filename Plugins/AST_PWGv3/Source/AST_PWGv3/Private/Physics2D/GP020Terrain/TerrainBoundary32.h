// REVIEW/OFFLINE ONLY. Exact GP030-A3 ConsumerA1 contract.
// One actual existing solver + one canonical FieldStore; no alternate field.
// Sole coordinator, synchronous boundary, no readers/physics tick during staging.
// Destruction-only, fixed origin, bounded full replacement. Not production atomicity.
#pragma once
#include "../GP020D32/Coordinator32.h"
#include "../GP020P3/RigBoundary32.h"
#include "WorldField/ConsumerA1.h"
#include <set>
#include <optional>

namespace d32::terrain {
namespace field=pwg::field;
namespace a1=pwg::field::a1;
class JointBoundary;
class Boundary final : public p3::TerrainClearance {
    friend class JointBoundary;
    Coordinator& clock;
    Session& session;
    World& w;
    field::FieldStore& store;
    a1::Origin origin;
    std::shared_ptr<const field::Snapshot> installed;
    std::vector<Key> keys;
    uint64_t generation=0;
    static constexpr size_t MaxRuns=256,MaxCells=512*1024;
    struct Run { b2ChainSegment shape; uint8_t direction; };
    static bool metres(a1::Metres p,b2Vec2& out){
        if(!std::isfinite(p.x)||!std::isfinite(p.z)||std::abs(p.x)>100||std::abs(p.z)>100)return false;
        out={float(p.x),float(p.z)};return true;
    }
    static std::optional<Run> convert(const a1::MetreRun& r){
        Run v{};v.direction=r.direction;
        auto& s=v.shape;
        if(r.direction>3||!metres(r.ghostBefore,s.ghost1)||!metres(r.a,s.segment.point1)||
           !metres(r.b,s.segment.point2)||!metres(r.ghostAfter,s.ghost2))return {};
        s.chainId=-1;
        const auto d=b2Sub(s.segment.point2,s.segment.point1);
        constexpr float tol=.00001f;
        const bool direction=r.direction==0?(d.x>0&&std::abs(d.y)<tol):
            r.direction==1?(d.y>0&&std::abs(d.x)<tol):
            r.direction==2?(d.x<0&&std::abs(d.y)<tol):(d.y<0&&std::abs(d.x)<tol);
        if(!direction||b2Length(d)<=.006f||b2Length(b2Sub(s.ghost1,s.segment.point1))<=.006f||
           b2Length(b2Sub(s.ghost2,s.segment.point2))<=.006f)return {};
        return v;
    }
    static bool overlap(const Run& a,const Run& b){
        const auto p=a.shape.segment,q=b.shape.segment;
        const bool ax=(a.direction%2)==0,bx=(b.direction%2)==0;
        if(ax!=bx)return false;
        if(ax&&std::abs(p.point1.y-q.point1.y)<.00001f)
            return std::max(std::min(p.point1.x,p.point2.x),std::min(q.point1.x,q.point2.x))<
                   std::min(std::max(p.point1.x,p.point2.x),std::max(q.point1.x,q.point2.x))-.00001f;
        if(!ax&&std::abs(p.point1.x-q.point1.x)<.00001f)
            return std::max(std::min(p.point1.y,p.point2.y),std::min(q.point1.y,q.point2.y))<
                   std::min(std::max(p.point1.y,p.point2.y),std::max(q.point1.y,q.point2.y))-.00001f;
        return false;
    }
    bool ready()const{
        if(!clock.healthy()||!clock.departures.empty()||store.read()!=installed||
           w.history.empty()||w.history.back().frame!=w.frame||w.history.back().revision!=w.revision||
           session.confirmed!=w.confirmed)return false;
        for(auto k:keys)if(!w.bindingValid(k)||!w.find(k)||b2Shape_GetType(w.find(k)->shape)!=b2_chainSegmentShape)return false;
        return true;
    }
    std::optional<World::Entry> snapshot()const{
        int n=b2World_GetSnapshot(w.w,nullptr,0);
        if(n<=0||size_t(n)+sizeof(World::Entry)>w.limit)return {};
        World::Entry e;e.epoch=w.epoch;e.frame=w.frame;e.revision=w.revision;e.high=w.high;
        e.records=w.records;e.intents=w.intents;e.pending=w.pending;e.image.resize(n);
        if(e.bytes()>w.limit||b2World_GetSnapshot(w.w,e.image.data(),n)!=n)return {};
        return e;
    }
    bool rollback(const World::Entry& e){
        if(!b2World_RestoreFromSnapshot(w.w,e.image.data(),int(e.image.size()))){w.poisoned=true;session.failed=true;return false;}
        try{w.frame=e.frame;w.revision=e.revision;w.high=e.high;w.records=e.records;w.intents=e.intents;w.pending=e.pending;w.rebind();}
        catch(...){w.poisoned=true;session.failed=true;return false;}
        w.poisoned=false;return false;
    }
    // A conservative first-install guard: reject any solid cell overlapping
    // existing colliding bodies' bounds. Later transactions permit removal only.
    // Unknown/residency/origin/solid addition are not admitted by this prototype.
    static bool cellsSafeFor(const World& w,const std::shared_ptr<const field::Snapshot>& installed,const a1::Origin& origin,uint64_t generation,const field::Snapshot& next,size_t cellBudget=MaxCells){
        if(&installed->registry()!=&next.registry()||installed->chunks().size()!=next.chunks().size())return false;
        const auto& cfg=next.config();
        if(cfg.side!=installed->config().side||cfg.cellCmNumerator!=installed->config().cellCmNumerator||
           cfg.cellCmDenominator!=installed->config().cellCmDenominator)return false;
        const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator/100.0;
        if(cell<=.006||cell>2||!cellBudget||cellBudget>1024*1024||size_t(cfg.side)*cfg.side*next.chunks().size()>cellBudget)return false;
        for(const auto& [key,chunk]:next.chunks()){
            auto old=installed->chunks().find(key);
            if(old==installed->chunks().end()||old->second->stamp().epoch!=chunk->stamp().epoch)return false;
            if(installed->derivedReady(key)&&!next.derivedReady(key))return false;
            if(generation&&next.derivedReady(key)!=installed->derivedReady(key))return false;
            auto x=field::relativeAxis(key.x,origin.chunk.x,0,cfg.side,origin.radius);
            auto z=field::relativeAxis(key.z,origin.chunk.z,0,cfg.side,origin.radius);
            if(!x||!z)return false;
            for(uint16_t j=0;j<cfg.side;++j)for(uint16_t i=0;i<cfg.side;++i){
                auto* m=next.registry().find(chunk->at(i,j));auto* before=installed->registry().find(old->second->at(i,j));
                if(!m||!before)return false;
                if(generation){if(m->solid&&!before->solid)return false;continue;}
                if(chunk!=old->second)return false; // first install is residency/derive only
                if(!m->solid)continue;
                double left=(*x+i)*cell,bottom=(*z+j)*cell;
                for(auto& rec:w.records){
                    if(B2_IS_NULL(rec.body))continue;
                    if(!b2Body_IsValid(rec.body)||!b2Shape_IsValid(rec.shape))return false;
                    if(!b2Shape_GetFilter(rec.shape).maskBits)continue;
                    auto b=b2Body_ComputeBounds(rec.body);
                    if(left<b.upperBound.x&&left+cell>b.lowerBound.x&&bottom<b.upperBound.y&&bottom+cell>b.lowerBound.y)return false;
                }
            }
        }
        return true;
    }
public:
    Boundary(Coordinator& c,field::FieldStore& f,a1::Origin o):clock(c),session(c.session),w(c.session.world),store(f),origin(o),installed(f.read()){
        if(!installed||!o.revision||o.radius<0||o.radius>8||installed->tick()!=0||installed->transaction()!=0||!ready())throw std::invalid_argument("terrain initial boundary");
    }
    const std::vector<Key>& collisionKeys()const{return keys;}
    uint64_t installedTransaction()const{return installed->transaction();}
    bool owns(const World& world,Key key)const override{
        return &world==&w&&generation&&ready()&&std::find(keys.begin(),keys.end(),key)!=keys.end();
    }
    bool clearAabb(const World& world,const p3::Stamp& stamp,XZ center,XZ half)const override{
        if(&world!=&w||!generation||!ready()||stamp.epoch!=w.epoch||stamp.tick!=w.frame||
           stamp.revision!=w.revision||!finite(center)||!finite(half)||half.x<=.5f||half.z<=.5f)return false;
        // Conservative occupied-cell test. Use the same 0.5cm penetration
        // tolerance as the existing shape-clearance gate. Never infer air
        // from missing chunks, unknown materials or non-derived owners.
        const auto& cfg=installed->config();
        const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
        if(!std::isfinite(cell)||cell<=.6)return false;
        const double l=double(center.x)-half.x+.5,r=double(center.x)+half.x-.5,
                     b=double(center.z)-half.z+.5,t=double(center.z)+half.z-.5;
        if(std::max({std::abs(l),std::abs(r),std::abs(b),std::abs(t)})>10000||l>r||b>t)return false;
        const int64_t x0=int64_t(std::floor(l/cell)),x1=int64_t(std::floor(r/cell)),
                      z0=int64_t(std::floor(b/cell)),z1=int64_t(std::floor(t/cell));
        if(uint64_t(x1-x0+1)*uint64_t(z1-z0+1)>MaxCells)return false;
        for(int64_t z=z0;z<=z1;++z)for(int64_t x=x0;x<=x1;++x){
            auto sx=field::split(x,cfg.side),sz=field::split(z,cfg.side);
            if(std::abs(sx.first)>origin.radius||std::abs(sz.first)>origin.radius)return false;
            field::Key key;
            if(!field::add(origin.chunk.x,sx.first,key.x)||!field::add(origin.chunk.z,sz.first,key.z)||
               !installed->derivedReady(key))return false;
            auto chunk=installed->chunks().find(key);
            if(chunk==installed->chunks().end())return false;
            const auto* material=installed->registry().find(chunk->second->at(sx.second,sz.second));
            if(!material||material->solid)return false;
        }
        return true;
    }
    // Offline failure injection only. CAS is LAST fallible operation. Prior
    // changes cannot be observed under this single-thread fixture contract.
    bool install(const field::Prepared& p,uint64_t job,std::vector<Event>& events,bool injectFailure=false){
        auto next=p.preview();
        if(clock.structuralOccupied()||!ready()||!next||!job||job<=generation||w.frame==UINT64_MAX||next->tick()!=w.frame+1||
           next->transaction()<=installed->transaction()||!cellsSafeFor(w,installed,origin,generation,*next))return false;
        std::vector<Run> runs;size_t owners=0;
        for(const auto& [key,chunk]:next->chunks()){
            if(!next->derivedReady(key))continue;
            ++owners;
            auto packet=a1::geometry(next,key,origin,job,MaxRuns-runs.size());
            if(!packet.value||!packet.value->version.matches(next,job,origin))return false;
            for(const auto& m:packet.value->runs){
                auto r=convert(m);if(!r||runs.size()>=MaxRuns)return false;
                for(auto& old:runs)if(overlap(old,*r))return false;
                runs.push_back(*r);
            }
        }
        if(!owners||w.records.size()-keys.size()+runs.size()>World::maxRecords||
           w.high>UINT64_MAX-runs.size()||w.revision>UINT64_MAX-keys.size()-runs.size())return false;
        // Never retire a terrain feature that is referenced by a live joint.
        for(auto& r:w.records)if(B2_IS_NON_NULL(r.joint)&&
            (std::find(keys.begin(),keys.end(),r.a)!=keys.end()||std::find(keys.begin(),keys.end(),r.b)!=keys.end()))return false;
        auto before=snapshot();if(!before)return false;
        std::vector<Key> fresh;fresh.reserve(runs.size());
        try{
            for(auto k:keys)if(!w.remove(k))return rollback(*before);
            if(injectFailure)return rollback(*before);
            for(auto& run:runs){
                Key k{w.epoch,w.high+1};
                auto d=b2DefaultBodyDef();auto b=b2CreateBody(w.w,&d);
                if(!b2Body_IsValid(b))return rollback(*before);
                auto def=b2DefaultShapeDef();def.material.friction=.7f;def.enableContactEvents=true;
                auto sh=b2CreateChainSegmentShape(b,&def,&run.shape);
                if(!b2Shape_IsValid(sh))return rollback(*before);
                w.add({k,b,sh});fresh.push_back(k);
                if(!w.bindingValid(k))return rollback(*before);
            }
            auto after=snapshot();if(!after)return rollback(*before);
            std::vector<Event> out;
            for(auto x:w.pending)if(x.frame>w.confirmed&&x.frame<=w.frame)out.push_back(x);
            std::sort(out.begin(),out.end());out.erase(std::unique(out.begin(),out.end()),out.end());
            std::erase_if(after->pending,[&](auto x){return x.frame<=w.frame;});
            std::deque<World::Entry> hist;hist.push_back(std::move(*after));
            const auto bytes=hist.front().bytes();if(bytes>w.limit)return rollback(*before);
            if(store.commit(p,w.frame+1)!=field::PublishError::None)return rollback(*before);
            // No allocations beyond this point. Only this fixture's coordinator
            // owns publication. External readers / renderer / durability NOT proven.
            std::erase_if(w.pending,[&](auto x){return x.frame<=w.frame;});
            w.confirmed=w.frame;w.history.swap(hist);w.bytes=bytes;
            session.confirmed=w.frame;session.journal.clear();clock.used.clear();
            keys.swap(fresh);installed=std::move(next);generation=job;events.swap(out);
            return true;
        }catch(...){return rollback(*before);}
    }
};
}
