// W40-4: local immutable moving-target/obstacle view of an admitted domain frame.
// The domain and authored POI owner retain authority and history. No new writer.
#pragma once
#include "NativeTraversalField32.h"
#include "Traversal/MovingFeatureView.h"
namespace pwg::field::traversal32 {
// Native body identity is epoch + non-reused Key::id. Local shape revision is
// supplied by the existing owner; geometry is checked against the actual seed.
// POI ids/generations are authored owner values, never derived from a pointer.
struct MovingTargetBinding {
    T::Ref ref;
    d::Key body;
    d::topology::Shape shape=d::topology::Shape::Box;
    d::XZ half{};
    T::Vec2 a,b,normal;
    uint64_t capabilities=0;
};
struct MotionBound {
    d::Key body;
    T::Vec2 end;
    double angularExcursion=0,relativeChordError=0;
};
struct NativeMovingFrame {
    T::View view{};
    j::BoundLease lease;
    std::shared_ptr<const T::FeatureSnapshot> targets;
    std::vector<d::topology::Body> obstacles;
    std::vector<MovingTargetBinding> bindings;
    // Observability of the exact canonical inventory check; no retained
    // history or physics authority. Count sort comparisons + linear pairs.
    size_t terrainShapeCount=0,terrainIndexComparisons=0;
    // Lookup the exact native support key and body-local point. Never derive
    // a motor binding from nearest geometry or a POI owner number.
    std::optional<std::pair<d::Key,T::Vec2>> support(const T::Ref& ref,const T::View& exact)const{
        if(!targets||targets->resolve(ref,exact).status!=T::Availability::Valid)return {};
        auto it=std::find_if(bindings.begin(),bindings.end(),[&](const auto& t){
            return T::featureKey(t.ref)==T::featureKey(ref);});
        if(it==bindings.end())return {};
        return std::pair{it->body,it->a*(1-ref.parameter)+it->b*ref.parameter};
    }
    // CP115: a geometric path query against the exact *current* two-pawn
    // inventory, not a future moving-obstacle bound. Keep sweep(instant)
    // strict (zero-length only). Scheduled start and every motor interval
    // separately revalidate the actual restored frame/obstacles.
    T::Availability sweepFrozenCapsulePair(const T::CapsuleProfile& capsule,T::Vec2 a,T::Vec2 b)const{
        using A=T::Availability;
        if(!targets||!lease||!view.coherent||!capsule.valid()||capsule.revision!=view.profile||
           !a.finite()||!b.finite()||obstacles.size()!=1)return A::Invalid;
        const auto& o=obstacles.front();
        if(o.shape!=d::topology::Shape::Capsule||o.noContacts||
           !o.key.id||o.key.epoch!=view.scope.domainEpoch||
           !std::isfinite(o.half.x)||!std::isfinite(o.half.z)||o.half.x<=0||o.half.z<o.half.x||
           !std::isfinite(o.pose.angle)||std::abs(o.pose.angle)>1.e-5)return A::Unavailable;
        const T::Vec2 center{o.pose.p.x,o.pose.p.z};
        if(!center.finite())return A::Invalid;
        const double stem=capsule.halfHeightCm-capsule.radiusCm+double(o.half.z)-double(o.half.x);
        const double distance=T::detail::segmentDistance(a,b,{center.x,center.z-stem},{center.x,center.z+stem});
        return !std::isfinite(distance)?A::Invalid:distance<capsule.radiusCm+o.half.x?A::Removed:A::Valid;
    }
    // Spatial corridor on one actual completed frame. This is not a
    // motion certificate: the native owner checks actual relative sweep
    // after each real microstep before allowing more drive impulse.
    T::Availability sweepAtFrame(const T::CapsuleProfile& cap,T::Vec2 a,T::Vec2 b)const{
        using A=T::Availability;
        if(!targets||!lease||!view.coherent||!cap.valid()||cap.revision!=view.profile||!a.finite()||!b.finite())return A::Invalid;
        for(const auto& o:obstacles){
            const T::Vec2 p{o.pose.p.x,o.pose.p.z};A result=A::Invalid;
            switch(o.shape){
            case d::topology::Shape::Box:case d::topology::Shape::StaticBox:case d::topology::Shape::RidePlatform:
                result=T::sweepMovingBox(cap,a,b,p,p,{o.half.x,o.half.z},o.pose.angle,0,0);break;
            case d::topology::Shape::Circle:
                result=T::sweepMovingDisk(cap,a,b,p,p,o.half.z,0);break;
            case d::topology::Shape::Capsule:
                if(o.pose.angle!=0||o.pose.omega!=0)return A::Unavailable;
                result=T::sweepMovingCapsule(cap,a,b,p,p,{o.half.x,o.half.z},0);break;
            }
            if(result!=A::Valid)return result;
        }
        return A::Valid;
    }
    // Clearance must be combined with terrain clearance. Every contacting body
    // except the querying capsule is included, even if it has no traversal target.
    T::Availability sweep(const T::CapsuleProfile& capsule,T::Vec2 a,T::Vec2 b,
                          const std::vector<MotionBound>& motion,double pawnChordError,bool instant=false)const{
        using A=T::Availability;
        if(!targets||!lease||!capsule.valid()||capsule.revision!=view.profile||!a.finite()||!b.finite()||
           !std::isfinite(pawnChordError)||pawnChordError<0||
           (instant&&(a.x!=b.x||a.z!=b.z||!motion.empty()||pawnChordError!=0))||motion.size()>64)return A::Invalid;
        size_t used=0;
        for(const auto& o:obstacles){
            T::Vec2 start{o.pose.p.x,o.pose.p.z},end=start;
            double angular=0,error=pawnChordError;
            if(!instant&&o.shape!=d::topology::Shape::StaticBox){
                auto it=std::find_if(motion.begin(),motion.end(),[&](const auto& m){return m.body==o.key;});
                if(it==motion.end()||std::count_if(motion.begin(),motion.end(),[&](const auto& m){return m.body==o.key;})!=1)
                    return A::Unavailable;
                ++used;end=it->end;angular=it->angularExcursion;error=std::max(pawnChordError,it->relativeChordError);
                if(!std::isfinite(it->relativeChordError)||it->relativeChordError<0)return A::Invalid;
                if(!std::isfinite(angular)||angular<0)return A::Invalid;
            }
            A result=A::Invalid;
            switch(o.shape){
            case d::topology::Shape::Box:case d::topology::Shape::StaticBox:case d::topology::Shape::RidePlatform:
                result=T::sweepMovingBox(capsule,a,b,start,end,{o.half.x,o.half.z},o.pose.angle,angular,error);break;
            case d::topology::Shape::Circle:
                result=T::sweepMovingDisk(capsule,a,b,start,end,o.half.z,error);break;
            case d::topology::Shape::Capsule:
                // The native topology admits only upright capsules. An
                // inconsistent motion certificate cannot prove clearance.
                if(o.pose.angle!=0||o.pose.omega!=0||angular!=0)return A::Unavailable;
                result=T::sweepMovingCapsule(capsule,a,b,start,end,{o.half.x,o.half.z},error);break;
            }
            if(result!=A::Valid)return result;
        }
        return used==motion.size()?A::Valid:A::Unavailable;
    }
};
// Exact admitted frame only. bindings is a complete trusted authored target
// inventory for this frame; it may be empty (no authored targets). A missing
// or stale POI inventory must be supplied as incomplete, never as empty-complete.
// Actual seed is obtained from existing local domain owner, not a received packet.
template<class Binding>
std::optional<NativeMovingFrame> movingFrame(const FieldFrame& terrain,const d::topology::Seed& seed,
        d::Key pawn,T::FeatureCoverage coverage,const std::vector<MovingTargetBinding>& bindings,
        bool complete,Binding&& binding){
    if(!terrain.field||!complete||bindings.size()>256||!d::topology::valid(seed))return {};
    const auto& lease=terrain.field->lease();const auto& view=terrain.field->view();
    const auto& id=lease->id.content;
    if(seed.frame!=view.tick||seed.epoch!=view.scope.domainEpoch||seed.epoch!=pawn.epoch||
       seed.geometryRevision!=id.geometryRevision||seed.originId!=id.origin.revision||
       seed.segments.size()!=lease->source->totalRuns)return {};
    // All admitted segments map one-to-one to canonical terrain. Use the
    // exact same float conversion as matchesShape(), not a hash or spatial
    // tolerance. Sorted full signatures remove the old N*N search while
    // detecting duplicate physical shapes, ghosts and wrong orientation.
    using ShapeKey=std::array<float,8>;
    const auto key=[](d::XZ a,d::XZ b,d::XZ before,d::XZ after)->ShapeKey{
        return {a.x,a.z,b.x,b.z,before.x,before.z,after.x,after.z};
    };
    const auto finiteKey=[](const ShapeKey& k){
        return std::all_of(k.begin(),k.end(),[](float x){return std::isfinite(x);});
    };
    std::vector<ShapeKey> expected,actual;
    expected.reserve(lease->source->totalRuns);actual.reserve(seed.segments.size());
    for(const auto& o:lease->source->owners){
        auto g=a1::geometry(lease->finalRoot,o.key,id.origin,id.job,512);
        if(!g.value||g.value->runs.size()>512-expected.size())return {};
        for(const auto& run:g.value->runs){
            auto k=key(cm(run.a),cm(run.b),cm(run.ghostBefore),cm(run.ghostAfter));
            if(!finiteKey(k))return {};
            expected.push_back(k);
        }
    }
    if(expected.size()!=seed.segments.size())return {};
    for(const auto& s:seed.segments){
        if(!binding(s.key)||!s.oneSided||s.friction!=.7f)return {};
        auto k=key(s.a,s.b,s.ghostBefore,s.ghostAfter);
        if(!finiteKey(k))return {};
        actual.push_back(k);
    }
    size_t comparisons=0;
    auto less=[&](const ShapeKey& a,const ShapeKey& b){++comparisons;return a<b;};
    std::sort(expected.begin(),expected.end(),less);
    std::sort(actual.begin(),actual.end(),less);
    for(size_t i=0;i<expected.size();++i){
        if(expected[i]!=actual[i]||(i&&expected[i]==expected[i-1]))return {};
    }
    const auto member=std::find_if(seed.members.begin(),seed.members.end(),[&](const auto& m){
        return m.capsule==pawn&&m.player==view.scope.pawn&&m.generation==view.scope.pawnEpoch;});
    if(member==seed.members.end())return {};
    const auto capsule=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& o){return o.key==pawn;});
    if(capsule==seed.bodies.end()||capsule->shape!=d::topology::Shape::Capsule||
       !terrain.capsuleCenter.finite()||capsule->pose.p.x!=terrain.capsuleCenter.x||
       capsule->pose.p.z!=terrain.capsuleCenter.z)return {};
    NativeMovingFrame out;out.view=view;out.lease=lease;
    out.terrainShapeCount=expected.size();out.terrainIndexComparisons=comparisons;
    for(const auto& o:seed.bodies){
        if(!binding(o.key))return {};
        if(o.key!=pawn&&!o.noContacts)out.obstacles.push_back(o);
    }
    for(const auto& joint:seed.joints)if(!binding(joint.key))return {};
    std::vector<T::MovingFeature> features;
    std::vector<T::FeatureOwner> owners;
    for(const auto& target:bindings){
        const auto& r=target.ref;
        if(!r.valid()||r.parameter!=0||!target.capabilities||target.body==pawn||
           (r.source!=T::Source::Body&&r.source!=T::Source::POI))return {};
        auto it=std::find_if(out.obstacles.begin(),out.obstacles.end(),[&](const auto& o){return o.key==target.body;});
        if(it==out.obstacles.end()||it->shape!=target.shape||it->half.x!=target.half.x||
           it->half.z!=target.half.z||(it->shape!=d::topology::Shape::Box&&it->shape!=d::topology::Shape::StaticBox))return {};
        // Non-reused native Key identifies body generation. POI identity is
        // explicitly supplied by its authored owner; never substitute body ID.
        if(r.source==T::Source::Body&&(r.owner!=it->key.id||r.generation!=it->key.epoch))return {};
        const auto& n=target.normal;const auto& a=target.a;const auto& b=target.b;
        const bool point=r.source==T::Source::POI&&a.x==b.x&&a.z==b.z;
        if(!a.finite()||!b.finite()||!n.finite()||(!point&&std::hypot(b.x-a.x,b.z-a.z)<1)||
           std::abs(T::dot(n,n)-1)>1.e-6)return {};
        // Only actual rectangle surface segments, with outward normal.
        const double hx=it->half.x,hz=it->half.z;
        auto surface=[&](T::Vec2 p){
            if(std::abs(p.x)>hx+.001||std::abs(p.z)>hz+.001)return false;
            return (n.x==1&&n.z==0&&std::abs(p.x-hx)<.001)||
                   (n.x==-1&&n.z==0&&std::abs(p.x+hx)<.001)||
                   (n.z==1&&n.x==0&&std::abs(p.z-hz)<.001)||
                   (n.z==-1&&n.x==0&&std::abs(p.z+hz)<.001);
        };
        if(!surface(a)||!surface(b))return {};
        auto owner=std::find_if(owners.begin(),owners.end(),[&](const auto& x){return x.source==r.source&&x.owner==r.owner;});
        if(owner==owners.end())owners.push_back({r.source,r.owner,r.generation,r.bundle,true});
        else if(owner->generation!=r.generation||owner->bundle!=r.bundle)return {};
        const auto& p=it->pose;
        features.push_back({r,a,b,n,{p.p.x,p.p.z},{p.v.x,p.v.z},p.angle,p.omega,target.capabilities});
    }
    out.bindings=bindings;
    out.targets=T::movingFeatureView(view,lease,features,true,coverage,std::move(owners),256);
    return out.targets?std::optional<NativeMovingFrame>(std::move(out)):std::nullopt;
}
}
