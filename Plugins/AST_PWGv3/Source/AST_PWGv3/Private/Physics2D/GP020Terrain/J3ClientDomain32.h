// J3 offline client domain foundation. Trusted caller is the authenticated
// authority receipt channel + local field/render owner, not a remote client.
// No second topology codec, no native handles on wire, no legacy fixture.
// Fixed two-capsule, removal-only, fixed-origin slice; UE transport not wired.
#pragma once
#include "JointContentDigest32.h"
#include "WorldField/GP050/FreshCheckpointMap.h"
#include "../GP020Topology/AuthorityReceipt32.h"
#include "../GP020Wire/TopologyWire32.h"
#include <memory>
#include <optional>
#include <string>
#include "Traversal/BoundFieldTraversal.h"
namespace d32::terrain::j3 {
namespace j=pwg::j1;namespace f=pwg::field;
enum class FieldInstall {Snapshot,Delta};
struct Participant {
    uint64_t player=0,generation=0;Key capsule{};float radius=0,half=0,mass=0;
};
using Roster=std::array<Participant,2>;
// Construct from independently reconstructed local canonical field, NOT from
// topology packet. Owner supplies a local immutable bound lease; verify
// canonical bytes, complete derived owners/halo and regenerate one-sided runs.
class GeometryClosure final {
    j::BoundLease bound_;
    f::a2::ActiveSet active_=f::a2::ActiveSet::legacy();
    wire::GeometryStamp stamp_{};
    std::optional<pwg::gp050::fresh::CheckpointPin> projection_;
    std::vector<topology::Segment> runs_;
    std::vector<j::FeatureKey> features_;
    std::vector<f::Run> descriptors_;
    GeometryClosure()=default;
    static XZ toCm(f::a1::Metres p){return cm({float(p.x),float(p.z)});}
    static bool sameShape(const topology::Segment& a,const topology::Segment& b){
        return a.oneSided&&b.oneSided&&a.friction==b.friction&&wire::eq(a.a,b.a)&&wire::eq(a.b,b.b)&&
            wire::eq(a.ghostBefore,b.ghostBefore)&&wire::eq(a.ghostAfter,b.ghostAfter);
    }
public:
    static std::shared_ptr<const GeometryClosure> deriveVerified(const j::BoundLease& b,const f::a2::ActiveSet& active=f::a2::ActiveSet::legacy(),
            const pwg::gp050::fresh::CheckpointPin* projection=nullptr){
        try{
            if(!b||!b->source||!b->finalRoot||!b->source->unboundPreview)return {};
            const auto& c=*b->source;const auto& id=b->id.content;
            const auto& root=b->finalRoot;const auto& preview=c.unboundPreview;
            if(!(id==c.id)||!id.request.world||!id.request.fieldEpoch||!id.request.domainEpoch||!id.job||
               !id.origin.revision||id.origin.radius<0||id.origin.radius>8||!id.geometryRevision||
               id.baseTx==UINT64_MAX||id.nextTx!=id.baseTx+1||!b->id.activationTick||
               b->id.completedDomainTick!=b->id.activationTick-1||b->id.nativeOutputFrame<0||
               root->transaction()!=id.nextTx||preview->transaction()!=id.nextTx||root->tick()!=b->id.activationTick||
               root->config().world!=id.request.world||!active.acceptsRoot(*root,id.request.fieldEpoch)||
               root->chunks()!=preview->chunks()||&root->registry()!=&preview->registry()||
               c.owners.size()!=active.owners().size()||c.totalRuns==0||c.totalRuns>active.maxRuns())return {};
            const auto& x=root->config();const auto& y=preview->config();
            if(x.world!=y.world||x.generatorVersion!=y.generatorVersion||x.generatorHash!=y.generatorHash||
               x.seed!=y.seed||x.schema!=y.schema||x.cellCmNumerator!=y.cellCmNumerator||
               x.cellCmDenominator!=y.cellCmDenominator||x.side!=y.side||!x.cellCmDenominator)return {};
            size_t owner=0,cells=0;
            auto out=std::shared_ptr<GeometryClosure>(new GeometryClosure);
            for(const auto& [key,chunk]:root->chunks()){
                if(!chunk||chunk->stamp().epoch!=id.request.fieldEpoch||chunk->stamp().key!=key||
                   chunk->side()!=active.side())return {};
                cells+=size_t(chunk->side())*chunk->side();
                auto contour=root->derived(key);
                if(contour!=preview->derived(key))return {};
                if(!contour)continue;
                if(owner>=c.owners.size())return {};
                const auto& manifest=c.owners[owner++];
                if(manifest.key!=key||manifest.owner!=chunk->stamp()||manifest.owner!=contour->owner||
                   manifest.halo!=contour->dependencies)return {};
                auto geometry=f::a1::geometry(root,key,id.origin,id.job,active.maxRuns()-out->runs_.size());
                if(!geometry.value||geometry.value->runs.size()!=contour->runs.size())return {};
                for(size_t i=0;i<geometry.value->runs.size();++i){
                    const auto& r=geometry.value->runs[i];const auto& d=contour->runs[i];
                    topology::Segment s;s.oneSided=true;s.friction=.7f;
                    s.a=toCm(r.a);s.b=toCm(r.b);s.ghostBefore=toCm(r.ghostBefore);s.ghostAfter=toCm(r.ghostAfter);
                    if(!topology::bounded(s.a)||!topology::bounded(s.b)||!topology::bounded(s.ghostBefore)||
                       !topology::bounded(s.ghostAfter)||r.direction>3)return {};
                    out->runs_.push_back(s);
                    out->features_.push_back({id.request.fieldEpoch,key,manifest.halo,d.a,d.direction,id.origin.revision});
                    out->descriptors_.push_back(d);
                }
            }
            if(owner!=c.owners.size()||cells!=c.totalCells||out->runs_.size()!=c.totalRuns||
               !digest::validateContent(c,active))return {};
            const auto local=projection?projection->localActivation(b->id):std::optional<uint64_t>(b->id.activationTick);
            if(!local||(projection&&b->id==projection->archivedActivation&&b->finalRoot!=projection->archivedRoot))return {};
            if(projection)out->projection_=*projection;
            out->active_=active;out->bound_=b;
            out->stamp_={id.request.world,id.request.fieldEpoch,id.nextTx,id.job,*local,
                id.origin.chunk.x,id.origin.chunk.z,id.digest};
            return out;
        }catch(...){return {};}
    }
    // Initial tx1 field only: create real native static shapes from the
    // canonical local J1 closure. IDs here are LOCAL to this non-stepping
    // staging world, never authoritative application IDs or wire topology.
    std::unique_ptr<World> prepareTerrainOnly()const{
        if(!bound_||!bound_->source)return {};
        const auto& c=bound_->id.content;
        if(c.baseTx||c.nextTx!=1||c.request.id||!bound_->source->invalidated.empty()||runs_.empty())return {};
        return prepareTerrainAt(c.request.domainEpoch);
    }
    std::unique_ptr<World> prepareCheckpointTerrain(const pwg::gp050::fresh::CheckpointPin& pin)const{
        if(!checkpointMatches(pin))return {};
        return prepareTerrainAt(pin.liveMap.domain().epoch);
    }
    template<class Resolve> std::optional<topology::AuthorityReceipt::TerrainOnly>
    proveTerrainOnly(const World& world,Resolve&& resolve)const{
        if(!bound_||!bound_->source||!bound_->source->invalidated.empty())return {};
        return proveTerrainAt(world,bound_->id.content.request.domainEpoch,std::forward<Resolve>(resolve));
    }
    template<class Resolve> std::optional<topology::AuthorityReceipt::TerrainOnly>
    proveCheckpointTerrain(const World& world,const pwg::gp050::fresh::CheckpointPin& pin,Resolve&& resolve)const{
        if(!checkpointMatches(pin))return {};
        return proveTerrainAt(world,pin.liveMap.domain().epoch,std::forward<Resolve>(resolve));
    }
private:
    bool checkpointMatches(const pwg::gp050::fresh::CheckpointPin& pin)const noexcept{
        return bound_&&bound_->source&&bound_->finalRoot&&pin.archivedRoot==bound_->finalRoot&&
            pin.archivedActivation==bound_->id&&pin.archivedReceipt.tx==bound_->id.content.nextTx&&
            bound_->id.content.nextTx>2&&pin.liveMap.domain().epoch>bound_->id.content.request.domainEpoch&&
            pin.liveMap.domainBase()>bound_->finalRoot->tick()&&!runs_.empty();
    }
    std::unique_ptr<World> prepareTerrainAt(uint64_t epoch)const{
        auto world=std::make_unique<World>(epoch);
        for(size_t i=0;i<runs_.size();++i){
            const auto& s=runs_[i];
            if(!world->chainSegment({epoch,i+1},s.ghostBefore,s.a,s.b,s.ghostAfter,s.friction))return {};
        }
        return world;
    }
    template<class Resolve> std::optional<topology::AuthorityReceipt::TerrainOnly>
    proveTerrainAt(const World& world,uint64_t epoch,Resolve&& resolve)const{
        auto proof=topology::AuthorityReceipt::captureTerrainOnly(world,transportProfile());
        if(!proof||proof->epoch!=epoch||
           proof->segments.size()!=runs_.size()||features_.size()!=runs_.size()||descriptors_.size()!=runs_.size())return {};
        for(size_t i=0;i<runs_.size();++i){
            // Exact native cm -> m -> cm representation used by the existing
            // chainSegment creation; no geometry tolerance or fake contacts.
            auto expected=runs_[i];expected.a=cm(meters(expected.a));expected.b=cm(meters(expected.b));
            expected.ghostBefore=cm(meters(expected.ghostBefore));expected.ghostAfter=cm(meters(expected.ghostAfter));
            const auto& actual=proof->segments[i];
            if(actual.key!=Key{proof->epoch,i+1}||!sameShape(actual,expected)||
               std::count(features_.begin(),features_.end(),features_[i])!=1)return {};
            f::Run resolved;
            if(!resolve(features_[i],resolved))return {};
            const auto& d=descriptors_[i];
            if(resolved.a!=d.a||resolved.b!=d.b||resolved.ghostBefore!=d.ghostBefore||
               resolved.ghostAfter!=d.ghostAfter||resolved.direction!=d.direction)return {};
        }
        return proof;
    }
public:
    wire::transport::Profile transportProfile()const{return active_.isLegacy()?wire::transport::Profile::Legacy:wire::transport::Profile::Scaled;}
    const j::BoundLease& bound()const noexcept{return bound_;}
    const wire::GeometryStamp& stamp()const noexcept{return stamp_;}
    uint64_t revision()const noexcept{return bound_->id.content.geometryRevision;}
    // Bind only the complete canonical descriptor to its exact admitted
    // activation. No native key or peer-local ordinal is supplied by wire.
    std::optional<tr::Ref> targetRef(const tr::TerrainTargetDescriptor& desc)const{
        if(desc.activation!=bound_->id||desc.parameter>tr::ParameterOne)return {};
        const auto it=std::find(features_.begin(),features_.end(),desc.feature);
        if(it==features_.end()||std::count(features_.begin(),features_.end(),desc.feature)!=1)return {};
        const size_t index=size_t(it-features_.begin());
        if(!tr::equalRun(desc.run,descriptors_[index]))return {};
        const auto& owners=bound_->source->owners;
        size_t ordinal=0,base=0;
        for(const auto& owner:owners){
            ++ordinal;auto contour=bound_->finalRoot->derived(owner.key);
            if(!contour)return {};
            if(owner.key==desc.feature.owner){
                if(index<base||index-base>=contour->runs.size()||
                   !tr::equalRun(contour->runs[index-base],desc.run))return {};
                return tr::Ref{tr::Source::Terrain,uint64_t(ordinal),owner.owner.revision,uint64_t(index-base+1),
                    bound_->id.content.job,tr::decodeParameter(desc.parameter)};
            }
            base+=contour->runs.size();
        }
        return {};
    }
    // Exact independently reconstructed canonical feature + segment ID;
    // a point must lie on that actual finite segment, not a nearby fallback.
    bool anchorMatches(const j::FeatureKey& feature,Key key,XZ point,const wire::Packet& p)const{
        if(!matches(p)||!topology::bounded(point)||key.epoch!=p.seed.epoch)return false;
        auto it=std::find(features_.begin(),features_.end(),feature);
        if(it==features_.end()||std::count(features_.begin(),features_.end(),feature)!=1)return false;
        const auto& r=runs_[size_t(it-features_.begin())];
        auto native=std::find_if(p.seed.segments.begin(),p.seed.segments.end(),[&](const auto& x){return x.key==key;});
        if(native==p.seed.segments.end()||!sameShape(*native,r))return false;
        const auto dx=r.b.x-r.a.x,dz=r.b.z-r.a.z,len2=dx*dx+dz*dz;
        if(!(len2>0))return false;
        const auto t=((point.x-r.a.x)*dx+(point.z-r.a.z)*dz)/len2;
        return t>=0&&t<=1&&std::hypot(point.x-r.a.x-t*dx,point.z-r.a.z-t*dz)<=.01f;
    }
    // Independently installed canonical field must show loss of both cells
    // adjacent to the exact authored mount coordinate (including cell seam).
    // A changed contour key alone is not destruction of the mount.
    bool anchorLost(const j::FeatureKey& feature,Key previous,XZ surface,const wire::Packet& p)const{
        if(!matches(p)||!topology::bounded(surface)||previous.epoch!=p.seed.epoch||
           std::find(features_.begin(),features_.end(),feature)!=features_.end()||
           std::any_of(p.seed.segments.begin(),p.seed.segments.end(),[&](const auto& x){return x.key==previous;}))return false;
        const auto& root=bound_->finalRoot;const auto& cfg=root->config();
        for(float offset:{-.01f,.01f}){
            auto address=f::a2::addressFromLocalCm(cfg,bound_->id.content.origin,surface.x+offset,surface.z+.01f);
            if(!address)return false;
            auto it=root->chunks().find(address->chunk);
            if(it==root->chunks().end()||!root->derivedReady(it->first)||it->second->at(address->x,address->z)!=0)return false;
        }
        return true;
    }
    bool matches(const wire::Packet& p)const{
        if(p.seed.transportProfile!=transportProfile())return false;
        const auto& id=bound_->id;
        if(p.geometry!=stamp_||p.seed.geometryRevision!=id.content.geometryRevision||p.seed.originId!=id.content.origin.revision||
           p.seed.segments.size()!=runs_.size())return false;
        if(projection_){
            const auto local=projection_->localActivation(id);
            if(!local||p.seed.epoch!=projection_->liveMap.domain().epoch||
               p.seed.nativeOrigin!=projection_->liveMap.nativeBase()||p.seed.frame<*local||
               p.geometry.activationTick!=*local)return false;
        }else if(p.seed.epoch!=id.content.request.domainEpoch||
            uint64_t(p.seed.nativeOrigin)+id.activationTick-1!=uint64_t(id.nativeOutputFrame))return false;
        // Exact geometry bijection independent of received app IDs. Stable ID
        // transitions are separately checked by existing wire::Gate.
        std::array<bool,512> seen{};
        for(const auto& s:p.seed.segments){
            size_t found=runs_.size();
            for(size_t i=0;i<runs_.size();++i)if(!seen[i]&&sameShape(s,runs_[i])){
                if(found!=runs_.size())return false;
                found=i;
            }
            if(found==runs_.size())return false;
            seen[found]=true;
        }
        return true;
    }
};
// Full dependency sent once on the existing authenticated owner channel
// at action admission/rebind/checkpoint. The local definition and required
// masks come from the trusted AST catalogue, NOT from the peer's stamp.
// This value binds an already approved action; it does not admit a request,
// allocate an ActionId or replace the existing owner's history.
struct TerrainStartClip {
    uint64_t section=0;
    double position=0,rate=1;
    bool valid()const{
        return section&&section<=INT32_MAX&&std::isfinite(position)&&position>=0&&rate==1.;
    }
};
// NP10 target identity is not a terrain contour. The immutable owner and
// exact body-local anchor must be verified against native history before ACK.
struct NativeActionTarget32 {
    j::ActivationId activation;
    tr::Ref ref;
    Key body;
    uint64_t shapeRevision=0,capabilities=0;
    tr::Vec2 localAnchor;
    bool valid()const noexcept{
        return ref.valid()&&(ref.source==tr::Source::Body||ref.source==tr::Source::POI)&&
            body.id&&body.epoch&&shapeRevision&&capabilities&&localAnchor.finite()&&
            std::abs(localAnchor.x)<=1000&&std::abs(localAnchor.z)<=1000&&
            (ref.source!=tr::Source::Body||(ref.owner==body.id&&ref.generation==body.epoch&&
                ref.bundle==shapeRevision));
    }
};
struct TerrainActionDependency {
    tr::Scope scope;
    uint64_t sequence=0,start=0,expires=0,definition=0,definitionRevision=0,asset=0,assetRevision=0,profile=0;
    std::array<std::optional<tr::TerrainTargetDescriptor>,tr::RoleCount> targets{};
    // Only the captured initial chooser result, not a second action owner.
    std::optional<TerrainStartClip> initial;
    uint64_t predecessor=0; // authenticated exact prior action for vertical Hop
    std::optional<NativeActionTarget32> nativeFront; // NP10 single-front target, never a terrain descriptor
};
// CP131: reject malformed Hurdle11 dependencies at the common receiver
// boundary even when a caller supplies a matching catalogue ID. This is
// the static proven subset, not admission of a live action. Exact pose,
// terrain reach, profile and full root witness remain owner requirements.
inline constexpr uint8_t Vault11RoleMask=tr::bit(tr::Role::Front)|tr::bit(tr::Role::Back)|tr::bit(tr::Role::Landing);
// Preserve the actual float PoseSearch sample; never round it to zero.
// Only zero and the observed 2/60 second sample are eligible for the
// full independently recomputed owner proof, not an arbitrary interval.
inline constexpr double Vault11ObservedStart=double(2.f/60.f);
inline bool vault11StartPosition(double p){return p==0.||p==Vault11ObservedStart;}
// CP186: fixture-proven initial clip/approach policy. NOT a claim of live PoseSearch.
inline bool vaultRunAsset(uint64_t a){return a==7||a==8||a==9||a==10||a==12||a==13||a==14||a==15;}
// Actual original type14 PoseSearch selected 0.4f (CP474/476 R04)
// and approximately 1/3s (R05) at the same natural run gait.
// Admit the bounded float-valued start window, preserving the exact
// selected value, not forcing a frame. Actual original selection,
// first warp window, measured 375 gait, exact native geometry,
// ACK lead and actual start/sweep proof remain independent gates.
inline constexpr double VaultRunObserved375=double(.4f);
inline constexpr double VaultRunObserved375Early=double(1.f/3.f);
// CP508/516 actual host selector type15 at measured 375 gait chose
// 11/30 and 7/30 seconds. Certify the finite 30Hz float grid between
// these two observed endpoints, not an arbitrary continuous interval.
// Exact asset, first warp, native measured gait and full motor proof
// remain independent authority and AP checks.
inline constexpr double VaultRunObserved375Type15=double(11.f/30.f);
inline constexpr double VaultRunObserved375Type15Early=double(7.f/30.f);
inline bool vaultRunObservedPose375Type15(double p){
    for(int sample=7;sample<=11;++sample)if(p==double(float(sample)/30.f))return true;
    return false;
}
inline bool vaultRunObservedPose375(double p){
    return p>=double(.30f)&&p<=double(.42f)&&double(float(p))==p;
}
// CP818 candidate: exact finite grid between CP812/815 (8/30) and
// previously physically proved .5f (15/30). Every interior sample
// is independently exercised by VaultWalkInteriorGrid before use.
inline bool vaultWalkObservedGrid(double p){
    for(int sample=8;sample<=15;++sample)if(p==double(float(sample)/30.f))return true;
    return false;
}
inline std::optional<double> vaultRunStartSpeed(double p,uint64_t asset=0){
    // CP616/630 exact physical proof samples. CP812 type13 and CP815 type7
    // actually selected float(8/30) at 165 cm/s; retain that exact sample with the existing
    // independently recomputed owner, geometry, lead and motor proof.
    // PoseSearch SelectedTime is float. Preserve its exact binary value
    // as well as the existing double proof sample; never round it.
    const bool sample45=p==.45||p==double(.45f);
    // CP833 actual Vault10 and CP837 actual Vault9 at authored 375 cm/s, float(7/30).
    // Both assets must independently pass the full finite 30 Hz owner/AP grid.
    if((asset==9||asset==10)&&vaultRunObservedPose375Type15(p))return 375.;
    if(asset==9||asset==10)return (p==0.||sample45)?std::optional<double>(300.):std::nullopt;
    if(asset==7||asset==8||asset==12||asset==13)return (p==double(.4f)||p==double(.5f)||((asset==13||asset==7||asset==8)&&vaultWalkObservedGrid(p))||(asset==12&&p>=double(9.f/30.f)&&vaultWalkObservedGrid(p)))?std::optional<double>(165.):std::nullopt;
    if(p==0.)return 150.;
    if(sample45)return 300.;
    if(asset==14&&vaultRunObservedPose375(p))return 375.;
    if(asset==15&&vaultRunObservedPose375Type15(p))return 375.;
    return {};
}
template<unsigned Type=11>
inline bool vault11DependencyShape(const TerrainActionDependency& d){
    static_assert(Type==11||Type==6||Type==7||Type==8||Type==9||Type==10||Type==12||Type==13||Type==14||Type==15);
    constexpr bool Run=Type==7||Type==8||Type==9||Type==10||Type==12||Type==13||Type==14||Type==15;
    if(d.asset!=Type||!d.initial||d.initial->section!=1||
       (Run?!vaultRunStartSpeed(d.initial->position,d.asset).has_value():!vault11StartPosition(d.initial->position))||
       d.initial->rate!=1.||d.predecessor||!d.targets[0]||!d.targets[1]||!d.targets[2]||d.targets[3]||
       d.expires<=d.start||d.expires-d.start<180||d.expires-d.start>300||
       (Run&&d.expires-d.start!=300))return false;
    auto side=[](const tr::TerrainTargetDescriptor& t){
        const auto& r=t.run;
        if(r.direction!=2||r.a.z!=r.b.z||r.a.x<=r.b.x)return 0;
        if(t.parameter==0&&r.ghostBefore.x==r.a.x&&r.ghostBefore.z<r.a.z)return 1;
        if(t.parameter==tr::ParameterOne&&r.ghostAfter.x==r.b.x&&r.ghostAfter.z<r.b.z)return -1;
        return 0;
    };
    const int outward=side(*d.targets[0]);
    const auto& floor=*d.targets[2];
    return outward&&side(*d.targets[1])==-outward&&d.definition==2*Type+uint64_t(outward>0)&&
        d.targets[0]->feature==d.targets[1]->feature&&tr::equalRun(d.targets[0]->run,d.targets[1]->run)&&
        floor.run.direction==2&&floor.run.a.z==floor.run.b.z&&floor.run.a.x>floor.run.b.x&&
        floor.parameter>0&&floor.parameter<tr::ParameterOne&&floor.feature!=d.targets[0]->feature;
}
inline bool vaultRunDependencyShape(const TerrainActionDependency& d){
    return d.asset==7?vault11DependencyShape<7>(d):d.asset==8?vault11DependencyShape<8>(d):d.asset==9?vault11DependencyShape<9>(d):d.asset==10?vault11DependencyShape<10>(d):d.asset==12?vault11DependencyShape<12>(d):d.asset==13?vault11DependencyShape<13>(d):d.asset==14?vault11DependencyShape<14>(d):d.asset==15&&vault11DependencyShape<15>(d);
}
// Type5 is a turning vault to a held rear ledge, not a grounded hurdle.
// Both endpoints of the same top run, with the destination in Front.
// DEC062 actual AP128 PoseSearch sample (float 4/30), not a rounded substitute.
inline constexpr double Vault5ObservedStart=double(4.f/30.f);
inline constexpr bool vault5StartPosition(double p){return p==0.||p==Vault5ObservedStart;}
inline bool vault5DependencyShape(const TerrainActionDependency& d){
    if(d.asset!=5||d.nativeFront||d.predecessor||!d.initial||d.initial->section!=1||
       !vault5StartPosition(d.initial->position)||d.initial->rate!=1.||!d.targets[0]||!d.targets[3]||
       d.targets[1]||d.targets[2]||d.expires<=d.start||d.expires-d.start!=300)return false;
    auto side=[](const tr::TerrainTargetDescriptor& t){
        const auto& r=t.run;
        if(r.direction!=2||r.a.z!=r.b.z||r.a.x<=r.b.x)return 0;
        if(t.parameter==0&&r.ghostBefore.x==r.a.x&&r.ghostBefore.z<r.a.z)return 1;
        if(t.parameter==tr::ParameterOne&&r.ghostAfter.x==r.b.x&&r.ghostAfter.z<r.b.z)return -1;
        return 0;
    };
    const auto& rear=*d.targets[0];const auto& source=*d.targets[3];
    const int outward=side(rear);
    return outward&&side(source)==-outward&&d.definition==10+uint64_t(outward>0)&&
        rear.activation==source.activation&&rear.feature==source.feature&&tr::equalRun(rear.run,source.run);
}
inline std::optional<wire::ActionDependency> bindTerrainAction(const TerrainActionDependency& received,
        const tr::ActionDefinition& trusted,const std::array<uint8_t,tr::PhaseCount>& required,
        const std::array<uint8_t,tr::PhaseCount>& grips,const GeometryClosure& closure){
    const auto& id=closure.bound()->id;
    if(received.nativeFront||!trusted.valid()||received.definition!=trusted.id||received.definitionRevision!=trusted.revision||
       received.asset!=trusted.asset||received.assetRevision!=trusted.assetRevision||received.profile!=trusted.profile||
       received.scope.world!=id.content.request.world||received.scope.domainEpoch!=id.content.request.domainEpoch||
       received.start<id.activationTick||bool(received.predecessor)!=tr::nativeExplicitSuccessorAsset(received.asset)||
       (received.initial&&(!received.initial->valid()||received.initial->position>trusted.length))||
       ((tr::nativeExplicitSuccessorAsset(received.asset)||tr::nativeLowerDropAsset(received.asset))&&(!received.initial||received.initial->position>=trusted.length)))return {};
    if(tr::nativeVerticalStartAsset(received.asset)){
        constexpr auto front=tr::bit(tr::Role::Front);
        if(!received.initial||received.initial->position>=trusted.length||!received.targets[0]||
           received.targets[0]->run.direction!=(trusted.id%2?1:3)||
           trusted.id/2!=trusted.asset||trusted.velocitySpace!=tr::RootVelocitySpace::World)return {};
        for(unsigned i=0;i<tr::PhaseCount;++i)
            if(required[i]!=front||grips[i]||trusted.modes[i]!=tr::DriveMode::Supported||
               trusted.supportRoles[i]!=tr::Role::Front||trusted.gripOffsets[i].x!=0||trusted.gripOffsets[i].z!=0)return {};
    }
    if(tr::nativeVerticalSuccessAsset(received.asset)){
        constexpr auto front=tr::bit(tr::Role::Front),source=tr::bit(tr::Role::Support);
        if(!received.targets[0]||!received.targets[unsigned(tr::Role::Support)]||
           received.targets[0]->run.direction!=2||
           received.targets[0]->parameter!=(trusted.id%2?0:tr::ParameterOne)||
           received.targets[unsigned(tr::Role::Support)]->run.direction!=(trusted.id%2?1:3)||
           trusted.id/2!=trusted.asset||trusted.velocitySpace!=tr::RootVelocitySpace::World||
           required!=std::array<uint8_t,tr::PhaseCount>{uint8_t(front|source),front,0,0}||
           grips!=std::array<uint8_t,tr::PhaseCount>{0,front,0,0}||
           trusted.modes!=std::array<tr::DriveMode,tr::PhaseCount>{tr::DriveMode::Supported,tr::DriveMode::Grip,tr::DriveMode::None,tr::DriveMode::None}||
           trusted.supportRoles[0]!=tr::Role::Front||trusted.supportRoles[1]!=tr::Role::Front)return {};
    }
    if(tr::nativeLowerDropAsset(received.asset)){
        constexpr auto front=tr::bit(tr::Role::Front);
        if(required!=std::array<uint8_t,tr::PhaseCount>{front,front,0,0}||
           grips!=std::array<uint8_t,tr::PhaseCount>{0,front,0,0}||
           trusted.modes!=std::array<tr::DriveMode,tr::PhaseCount>{tr::DriveMode::Supported,tr::DriveMode::Grip,tr::DriveMode::None,tr::DriveMode::None}||
           trusted.supportRoles[0]!=tr::Role::Front||trusted.supportRoles[1]!=tr::Role::Front)return {};
    }
    if(received.asset==5){
        constexpr auto front=tr::bit(tr::Role::Front),source=tr::bit(tr::Role::Support);
        if(!vault5DependencyShape(received)||trusted.velocitySpace!=tr::RootVelocitySpace::World||
           required!=std::array<uint8_t,tr::PhaseCount>{uint8_t(front|source),front,0,0}||
           grips!=std::array<uint8_t,tr::PhaseCount>{0,front,0,0}||
           trusted.modes!=std::array<tr::DriveMode,tr::PhaseCount>{tr::DriveMode::Supported,tr::DriveMode::Grip,tr::DriveMode::None,tr::DriveMode::None}||
           trusted.supportRoles[0]!=tr::Role::Support||trusted.supportRoles[1]!=tr::Role::Front||
           trusted.limits[0].maxSpeedCmS!=600.||!sameLimits(trusted.limits[0],trusted.limits[1])||
           trusted.gripOffsets[0].x!=0.||trusted.gripOffsets[0].z!=0.||
           (trusted.id%2?1.:-1.)*trusted.gripOffsets[1].x<=30.||trusted.gripOffsets[1].z>=0.)return {};
    }
    if(received.asset==11||received.asset==6||vaultRunAsset(received.asset)){
        const bool shape=vaultRunAsset(received.asset)?vaultRunDependencyShape(received):
            received.asset==6?vault11DependencyShape<6>(received):vault11DependencyShape(received);
        if(!shape||trusted.velocitySpace!=tr::RootVelocitySpace::World)return {};
        for(unsigned i=0;i<tr::PhaseCount;++i)
            if(required[i]!=Vault11RoleMask||grips[i]||trusted.modes[i]!=tr::DriveMode::Supported||
               trusted.supportRoles[i]!=tr::Role::Landing||trusted.limits[i].maxSpeedCmS!=600.||
               trusted.gripOffsets[i].x!=0.||trusted.gripOffsets[i].z!=0.)return {};
    }
    wire::ActionDependency out;
    out.definition=trusted;auto& p=out.plan;
    p.scope=received.scope;p.sequence=received.sequence;p.startTick=received.start;p.expiresTick=received.expires;
    p.profile=received.profile;p.required=required;p.grips=grips;p.predecessor=received.predecessor;
    uint8_t all=0;for(auto mask:required)all|=mask;
    for(unsigned i=0;i<tr::RoleCount;++i){
        if(bool(received.targets[i])!=bool(all&(1u<<i)))return {};
        if(received.targets[i]){
            auto ref=closure.targetRef(*received.targets[i]);if(!ref)return {};
            p.targets[i]=*ref;
        }
    }
    return p.valid()?std::optional<wire::ActionDependency>(out):std::nullopt;
}
// Exact identity from the admitted server roster / actual local AST descriptor.
// Never fill this trusted contract from the unverified physics packet itself.
inline bool matchesCapsuleMembers(const topology::Seed& s,std::span<const Participant> r,uint64_t recipient){
    if(!recipient||s.ownPlayer!=recipient||r.empty()||r.size()>2||s.members.size()!=r.size()||
       (r.size()==2&&(r[0].player==r[1].player||r[0].capsule==r[1].capsule)))return false;
    // Actual Box2D float metre/cm and density/mass round trips need the
    // existing AST descriptor tolerance (0.01 cm/kg). Identity, revision,
    // topology shape and canonical terrain run coordinates remain exact.
    auto near=[](float a,float b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=.01f;};
    bool own=false;
    for(const auto& x:r){
        if(!x.player||!x.generation||x.capsule.epoch!=s.epoch||!x.capsule.id)return false;
        const auto m=std::find_if(s.members.begin(),s.members.end(),[&](const auto& v){return v.player==x.player;});
        const auto b=std::find_if(s.bodies.begin(),s.bodies.end(),[&](const auto& v){return v.key==x.capsule;});
        if(m==s.members.end()||b==s.bodies.end()||m->generation!=x.generation||m->capsule!=x.capsule||m->rig||
           b->shape!=topology::Shape::Capsule||!near(b->half.x,x.radius)||!near(b->half.z,x.half)||!near(b->mass,x.mass))return false;
        own|=x.player==recipient;
    }
    return own;
}
inline bool matchesParticipants(const topology::Seed& s,std::span<const Participant> r,uint64_t recipient){
    return s.bodies.size()==r.size()&&s.joints.empty()&&s.groups.empty()&&matchesCapsuleMembers(s,r,recipient);
}
// Client admission is still strictly two actual members. The one-member
// descriptor is used only by the authenticated surviving authority.
inline bool matchesRoster(const topology::Seed& s,const Roster& r,uint64_t recipient){return matchesParticipants(s,r,recipient);}
// Independently authored/admitted native owner descriptors. Immutable for
// the current channel; cannot be populated from the receipt being checked.
struct ObjectAdmission {
    uint64_t world=0,fieldEpoch=0,domainEpoch=0;
    struct Entry {topology::NativeObjectOwnerRecord owner;topology::Body body;};
    std::vector<Entry> objects;
    // Explicit, independently authored generator namespace. The POI owner
    // mints a numeric Ref and binds it to its full placement/local identity
    // and shape-local authored feature. Neither a packet nor a Body feature
    // may manufacture this record. Empty means no admitted POI features.
    struct POIFeature {
        std::string instanceId,localId;
        tr::Ref ref;
        Key body;
        uint64_t shapeRevision=0,capabilities=0;
        tr::Vec2 a,b,normal;
        // Exact source spline anchor, distinct from physical contact.
        struct LaneSource {
            std::string componentId;
            uint8_t kind=0,style=0;
            tr::Vec2 authoredPoint;
        };
        std::optional<LaneSource> lane{};
    };
    std::vector<POIFeature> poiFeatures;
    const POIFeature* poiFeature(const tr::Ref& ref)const noexcept{
        if(ref.source!=tr::Source::POI||!ref.valid())return nullptr;
        const auto i=std::find_if(poiFeatures.begin(),poiFeatures.end(),[&](const auto& p){
            return p.ref.source==ref.source&&p.ref.owner==ref.owner&&p.ref.generation==ref.generation&&
                   p.ref.feature==ref.feature&&p.ref.bundle==ref.bundle;});
        return i==poiFeatures.end()?nullptr:&*i;
    }
    // Validate the immutable independent contract before accepting any wire data.
    bool valid()const noexcept{
        if(!world||!fieldEpoch||!domainEpoch||objects.empty()||objects.size()>62)return false;
        uint64_t previous=0;
        for(const auto& x:objects){
            const auto& o=x.owner;const auto& b=x.body;
            if(o.key.epoch!=domainEpoch||o.key.id<=previous||!o.shapeRevision||
               b.key!=o.key||b.shape!=o.shape||!wire::eq(b.half,o.half)||
               !topology::motion(b.pose)||!d32::finite(b.half)||b.half.x<1||b.half.z<1||
               b.half.x>1000||b.half.z>1000||b.noContacts||
               !std::isfinite(b.mass)||b.mass<0||b.mass>500||
               !std::isfinite(b.friction)||b.friction<0||b.friction>2)return false;
            using S=topology::Shape;
            if(b.shape==S::StaticBox){if(b.mass!=0||!b.lock||!topology::zero(b.pose.v)||b.pose.angle!=0||b.pose.omega!=0)return false;}
            else if(b.shape==S::Box){if(b.mass<=0||(b.lock&&b.pose.omega!=0))return false;}
            else if(b.shape==S::RidePlatform){if(objects.size()!=1||o.ledgeCapabilities||b.mass!=0||!b.lock||b.friction!=.25f||b.pose.angle!=0||b.pose.omega!=0||!ride32::poseValid(b.pose.p,b.pose.v)||!wire::eq(b.half,cm(meters(ride32::half))))return false;}
            else if(b.shape==S::Circle){if(b.mass<=0||b.half.x!=b.half.z||b.lock||b.friction!=0||o.ledgeCapabilities)return false;}
            else return false;
            previous=o.key.id;
        }
        if(poiFeatures.size()>256)return false;
        for(size_t i=0;i<poiFeatures.size();++i){
            const auto& p=poiFeatures[i];const auto& r=p.ref;
            if(p.instanceId.empty()||p.localId.empty()||p.instanceId.size()>128||p.localId.size()>128||
               p.instanceId.find('\0')!=std::string::npos||p.localId.find('\0')!=std::string::npos||
               r.source!=tr::Source::POI||!r.valid()||r.parameter!=0||!p.capabilities||
               !p.shapeRevision||!p.a.finite()||!p.b.finite()||!p.normal.finite()||
               (std::hypot(p.b.x-p.a.x,p.b.z-p.a.z)<1.&&
                (p.a.x!=p.b.x||p.a.z!=p.b.z)))return false;
            // A transverse authored POI spline intersects the planar lane
            // at a single point. Equal endpoints represent exactly that
            // point; a sub-centimeter fabricated segment is still invalid.
            const auto body=std::find_if(objects.begin(),objects.end(),[&](const auto& x){return x.owner.key==p.body;});
            if(body==objects.end()||p.shapeRevision!=body->owner.shapeRevision||
               (body->owner.shape!=topology::Shape::Box&&body->owner.shape!=topology::Shape::StaticBox))return false;
            const double hx=body->owner.half.x,hz=body->owner.half.z;
            auto surface=[&](tr::Vec2 v){
                if(std::abs(v.x)>hx+.001||std::abs(v.z)>hz+.001)return false;
                const auto n=p.normal;
                return (n.x==1&&n.z==0&&std::abs(v.x-hx)<.001)||
                       (n.x==-1&&n.z==0&&std::abs(v.x+hx)<.001)||
                       (n.x==0&&n.z==1&&std::abs(v.z-hz)<.001)||
                       (n.x==0&&n.z==-1&&std::abs(v.z+hz)<.001);
            };
            if(!surface(p.a)||!surface(p.b))return false;
            const bool point=p.a.x==p.b.x&&p.a.z==p.b.z;
            // A point must identify its actual authored source and capability.
            if(point!=bool(p.lane))return false;
            if(p.lane){
                const auto& l=*p.lane;
                if(l.componentId.empty()||l.componentId.size()>128||l.componentId.find('\0')!=std::string::npos||
                   l.kind>2||l.style>1||p.capabilities!=(uint64_t(1)<<l.kind)||
                   !l.authoredPoint.finite()||p.normal.x!=0.||p.normal.z!=1.||
                   l.authoredPoint.x!=p.a.x||p.a.z-l.authoredPoint.z<0.||
                   p.a.z-l.authoredPoint.z>.25)return false;
            }
            for(size_t j=0;j<i;++j){
                const auto& q=poiFeatures[j];
                const bool names=p.instanceId==q.instanceId&&p.localId==q.localId;
                const bool owner=r.owner==q.ref.owner;
                if(names!=owner||(p.body==q.body)!=owner)return false;
                if(owner&&(p.body!=q.body||r.generation!=q.ref.generation||r.bundle!=q.ref.bundle||
                           r.feature==q.ref.feature||
                           (p.lane&&q.lane&&p.lane->componentId==q.lane->componentId)))return false;
            }
        }
        return true;
    }
    bool matchesOwners(const wire::Packet& p)const{
        const auto& s=p.seed;
        if(!valid()||
           p.geometry.world!=world||p.geometry.fieldEpoch!=fieldEpoch||s.epoch!=domainEpoch||
           !wire::stampValid(p,wire::Profile::Legacy)||!topology::valid(s)||
           !s.joints.empty()||!s.groups.empty()||s.bodies.size()!=s.members.size()+objects.size()||
           s.objectOwners.size()!=objects.size())return false;
        auto near=[](float a,float b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=.01f;};
        for(size_t i=0;i<objects.size();++i){
            const auto& x=objects[i];
            if(!(x.owner==s.objectOwners[i])||x.body.key!=x.owner.key||x.body.shape!=x.owner.shape||
               !wire::eq(x.body.half,x.owner.half))return false;
            const auto y=std::find_if(s.bodies.begin(),s.bodies.end(),[&](const auto& b){return b.key==x.body.key;});
            if(y==s.bodies.end()||x.body.lock!=y->lock||x.body.noContacts!=y->noContacts||
               !near(x.body.mass,y->mass)||!near(x.body.friction,y->friction)||
               (x.body.shape==topology::Shape::StaticBox&&!wire::eq(x.body.pose.p,y->pose.p)))return false;
        }
        return true;
    }
    bool descriptor(const wire::Packet& p,const Roster& roster,uint64_t recipient)const{
        return matchesOwners(p)&&matchesCapsuleMembers(p.seed,roster,recipient);
    }
};
// Trusted independently admitted fixed attached layout; no receipt-derived
// authority, no dynamic detach, no active rig or reconnect capability.
struct AttachedAdmission {
    uint64_t world=0,fieldEpoch=0,domainEpoch=0,origin=0;
    wire::AssemblyBinding binding;
    j::FeatureKey feature;
    XZ surface; // actual canonical mount point, independent of physical pivot
    topology::Group group;
    std::array<topology::Body,3> bodies;
    std::array<topology::Joint,2> joints;
    uint64_t semanticFeature=0; // independently admitted, never wire segment ID
    std::optional<j::Digest> fixedContent;
    bool descriptor(const wire::Packet& p,const Roster& roster,uint64_t recipient)const{
        const auto& s=p.seed;
        if(!semanticFeature||!wire::stampValid(p,wire::Profile::Attached)||!topology::valid(s)||
           p.geometry.world!=world||p.geometry.fieldEpoch!=fieldEpoch||s.epoch!=domainEpoch||s.originId!=origin||
           feature.fieldEpoch!=fieldEpoch||feature.originRevision!=origin||
           !matchesCapsuleMembers(s,roster,recipient)||group.kind!=topology::Assembly::HybridPendulum)return false;
        const auto& g=s.groups.front();
        const bool detached=g.kind==topology::Assembly::DetachedHybridPendulum;
        if(detached){
            auto next=topology::detachedHybrid(group);
            if(!next||!topology::sameGroup(g,*next)||!fixedContent||
               p.assembly!=wire::AssemblyBinding{binding.generation,{}}||p.geometry.digest==*fixedContent||
               std::any_of(s.bodies.begin(),s.bodies.end(),[&](const auto& b){return b.key==group.bodies[0];})||
               std::any_of(s.joints.begin(),s.joints.end(),[&](const auto& j){return j.key==group.joints[0];}))return false;
        }else if(!topology::sameGroup(g,group)||p.assembly!=binding||
                 (fixedContent&&(p.geometry.transaction!=1||p.geometry.digest!=*fixedContent)))return false;
        auto near=[](float a,float b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=.001f;};
        auto nearXZ=[&](XZ a,XZ b){return near(a.x,b.x)&&near(a.z,b.z);};
        for(size_t i=detached?1:0;i<bodies.size();++i){
            const auto& x=bodies[i];
            if(x.key!=group.bodies[i])return false;
            auto y=std::find_if(s.bodies.begin(),s.bodies.end(),[&](const auto& b){return b.key==x.key;});
            if(y==s.bodies.end()||x.shape!=y->shape||x.lock!=y->lock||x.noContacts!=y->noContacts||
               !nearXZ(x.half,y->half)||!near(x.mass,y->mass)||!near(x.friction,y->friction)||
               (i==0&&!nearXZ(x.pose.p,y->pose.p)))return false;
        }
        for(size_t i=detached?1:0;i<joints.size();++i){
            const auto& x=joints[i];
            if(x.key!=group.joints[i])return false;
            auto y=std::find_if(s.joints.begin(),s.joints.end(),[&](const auto& jn){return jn.key==x.key;});
            if(y==s.joints.end()||x.a!=y->a||x.b!=y->b||!nearXZ(x.localA,y->localA)||!nearXZ(x.localB,y->localB))return false;
        }
        return true;
    }
    bool geometry(const wire::Packet& p,const GeometryClosure& closure)const{
        if(p.seed.groups.size()==1&&p.seed.groups.front().kind==topology::Assembly::DetachedHybridPendulum)
            return closure.anchorLost(feature,binding.anchorFeature,surface,p);
        if(!closure.anchorMatches(feature,binding.anchorFeature,surface,p))return false;
        auto it=std::find_if(p.seed.segments.begin(),p.seed.segments.end(),[&](const auto& x){return x.key==binding.anchorFeature;});
        if(it==p.seed.segments.end()||!it->oneSided)return false;
        const auto dx=it->b.x-it->a.x,dz=it->b.z-it->a.z,length=std::hypot(dx,dz);
        if(!(length>0))return false;
        const auto x=bodies[0].pose.p.x-surface.x,z=bodies[0].pose.p.z-surface.z;
        // Exact independently authored mounting standoff; reject tangential
        // displacement or placement into the solid. Max10cm is fixture scope.
        const auto normal=(x*dz-z*dx)/length,tangent=(x*dx+z*dz)/length;
        return std::isfinite(normal)&&std::isfinite(tangent)&&normal>=0&&normal<=10.f&&std::abs(tangent)<=.01f;
    }
};
enum class Receive {Rejected,WaitingGeometry,NeedSnapshot,Duplicate,Reused,Restored,Reseeded};
// The owner provides the *actual* local field current root and exact rendered
// bound lease after its publication/witness. ResourcesReady alone is NOT
// sufficient. Tests supply PortableMock explicitly; UE adapter is pending.
struct InstalledField {
    std::shared_ptr<const GeometryClosure> closure;
    j::Root committedRoot;
    j::BoundLease observedRender;
    FieldInstall kind=FieldInstall::Delta;
    bool coherent()const noexcept{
        return closure&&committedRoot==closure->bound()->finalRoot&&observedRender==closure->bound();
    }
};
class ClientDomain final {
    const std::shared_ptr<const AttachedAdmission> attached_;
    const std::shared_ptr<const ObjectAdmission> objects_;
    const wire::Profile profile_;
    const wire::transport::Profile transport_;
    const wire::TraversalReceipt traversal_;
    const wire::ActionResolver resolve_;
    wire::Gate gate_;
    std::unique_ptr<topology::FrozenDomain> world_;
    std::shared_ptr<const GeometryClosure> geometry_;
    struct Pending{wire::GeometryStamp stamp;uint64_t revision=0,frame=0,epoch=0,origin=0;int64_t nativeOrigin=-1;};
    std::optional<Pending> pending_;
    bool blocked_=true, membershipClosed_=false;
    uint64_t recipient_=0;
    static constexpr uint64_t RemoteHold=2;
    // Pilot bound, not a production latency target; below the 61-frame history.
    static constexpr uint64_t MaxLead=30;
    static bool fixedMembers(const topology::Seed& a,const topology::Seed& b){
        if(a.members.size()!=b.members.size())return false;
        for(size_t i=0;i<a.members.size();++i){
            const auto& x=a.members[i];const auto& y=b.members[i];
            if(x.player!=y.player||x.generation!=y.generation||x.capsule!=y.capsule||x.rig!=y.rig)return false;
        }
        return true;
    }
    bool descriptor(const wire::Packet& p,const Roster& roster)const{
        return attached_?attached_->descriptor(p,roster,recipient_):objects_?objects_->descriptor(p,roster,recipient_):matchesRoster(p.seed,roster,recipient_);
    }
    bool geometryMatches(const wire::Packet& p,const GeometryClosure& closure)const{
        return closure.matches(p)&&(!attached_||attached_->geometry(p,closure));
    }
    // The local native history is the sole source of step plans when
    // comparing authority receipts. Never borrow the incoming sidecar.
    std::optional<wire::Bytes> exactHistory(const wire::Packet& p)const{
        if(!world_)return {};
        const auto* at=world_->receiptAt(p.seed.frame);
        if(!at)return {};
        wire::Packet local{p.geometry,*at,p.assembly};
        if(wire::hasSteps(traversal_)){
            const auto* steps=world_->experimentalStepsAt(p.seed.frame);
            if(!steps)return {};
            local.steps=*steps;
        }
        return wire::encode(local,profile_,transport_,traversal_);
    }
    std::unique_ptr<topology::FrozenDomain> reconstruct(const wire::Packet& p)const{
        if(bool(p.steps)!=wire::hasSteps(traversal_))return {};
        return topology::FrozenDomain::fromAuthority(p.seed,p.steps?&*p.steps:nullptr);
    }
    bool checkLocal(const Roster& roster,const InstalledField& installed){
        const auto* old=gate_.receipt();
        if(membershipClosed_)return false;
        if(old&&!descriptor(*old,roster)){
            membershipClosed_=true;blocked_=true;return false;
        }
        if(geometry_&&(!installed.coherent()||installed.closure->bound()!=geometry_->bound())){
            blocked_=true;return false;
        }
        if(old&&geometry_&&!geometryMatches(*old,*geometry_)){blocked_=true;return false;}
        return ready();
    }
    static bool sameSession(const wire::Packet& a,const wire::Packet& b){
        return a.geometry.world==b.geometry.world&&a.geometry.fieldEpoch==b.geometry.fieldEpoch&&
            a.seed.epoch==b.seed.epoch&&a.seed.ownPlayer==b.seed.ownPlayer&&
            a.seed.nativeOrigin==b.seed.nativeOrigin&&a.seed.originId==b.seed.originId&&
            a.geometry.originChunkX==b.geometry.originChunkX&&a.geometry.originChunkZ==b.geometry.originChunkZ;
    }
    bool remember(const wire::Packet& p){
        if(pending_){
            if(p.geometry.world!=pending_->stamp.world||p.geometry.fieldEpoch!=pending_->stamp.fieldEpoch||
               p.geometry.originChunkX!=pending_->stamp.originChunkX||p.geometry.originChunkZ!=pending_->stamp.originChunkZ||
               p.seed.epoch!=pending_->epoch||p.seed.originId!=pending_->origin||p.seed.nativeOrigin!=pending_->nativeOrigin||
               p.seed.geometryRevision<pending_->revision||p.seed.frame<pending_->frame)return false;
            if(p.seed.geometryRevision==pending_->revision&&p.geometry!=pending_->stamp)return false;
            if(p.seed.geometryRevision>pending_->revision&&p.geometry.transaction<=pending_->stamp.transaction)return false;
        }
        pending_=Pending{p.geometry,p.seed.geometryRevision,p.seed.frame,p.seed.epoch,p.seed.originId,p.seed.nativeOrigin};blocked_=true;return true;
    }
public:
    explicit ClientDomain(uint64_t recipient,std::shared_ptr<const AttachedAdmission> attached={},
                          wire::Profile selected=wire::Profile::Legacy,wire::Profile peer=wire::Profile::Legacy,wire::transport::Profile tp=wire::transport::Profile::Legacy,
                          wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled,
                          wire::TraversalReceipt peerTraversal=wire::TraversalReceipt::Disabled,wire::ActionResolver resolve={},
                          std::shared_ptr<const ObjectAdmission> objects={}):
        attached_(attached?std::make_shared<const AttachedAdmission>(*attached):nullptr),objects_(objects?std::make_shared<const ObjectAdmission>(*objects):nullptr),profile_(selected),transport_(tp),
        traversal_(traversal),resolve_(std::move(resolve)),gate_(profile_,tp,traversal_,resolve_),recipient_(recipient){
        if(!wire::compatibleProfile(selected,peer)||!wire::validTraversalReceipt(traversal_)||traversal_!=peerTraversal||
           (wire::hasActions(traversal_)&&!resolve_)||bool(attached_)!=(selected==wire::Profile::Attached)||
           bool(objects_)!=(traversal_==wire::TraversalReceipt::Version2Owners)||(objects_&&(!objects_->valid()||attached_||!wire::profileCap(selected,tp,traversal_))))
            throw std::invalid_argument("topology profile negotiation");
    }
    const ObjectAdmission* objectContract()const noexcept{return objects_.get();}
    wire::Profile profile()const noexcept{return profile_;}
    wire::TraversalReceipt traversalReceipt()const noexcept{return traversal_;}
    std::optional<wire::Packet> decodeReceipt(std::span<const uint8_t> data)const{
        return wire::decode(data,profile_,transport_,traversal_,resolve_);
    }
    size_t receiptCap()const noexcept{return wire::profileCap(profile_,transport_,traversal_);}
    bool admits(const wire::Packet& p,const Roster& roster,const GeometryClosure& closure)const{
        if(!descriptor(p,roster)||!geometryMatches(p,closure))return false;
        for(const auto& m:p.seed.members)if(m.action){
            if(!wire::hasActions(traversal_))return false;
            auto checked=wire::hydrateAction(p.geometry,m,p.seed.frame,wire::actionStamp(*m.action),resolve_);
            if(!checked||!sameAction(*checked,*m.action))return false;
        }
        return true;
    }
    // Prepare a new physics/history closure while the real field and renderer
    // are still staged. NO gameplay is exposed until the actual CAS and
    // matching local presentation. Allocation and native binding validation
    // finish before the field owner commits.
    std::unique_ptr<ClientDomain> prepareCutover(std::span<const uint8_t> data,const Roster& roster,
            const std::shared_ptr<const GeometryClosure>& target,FieldInstall kind,wire::ActionResolver candidateResolve={},const char** rejection=nullptr){
        auto note=[&](const char* why){if(rejection)*rejection=why;};
        blocked_=true;
        try{
            note("cutover_membership");
            if(membershipClosed_||!target)return {};
            const auto* old=gate_.receipt();
            if(old&&!descriptor(*old,roster)){membershipClosed_=true;return {};}
            const auto& resolver=candidateResolve?candidateResolve:resolve_;
            auto stagedGate=gate_.withResolver(resolver);
            auto p=wire::decode(data,profile_,transport_,traversal_,resolver);
            note("cutover_decode");if(!p)return {};
            note("cutover_descriptor");if(!descriptor(*p,roster))return {};
            note("cutover_geometry");if(!geometryMatches(*p,*target))return {};
            note("cutover_initial");if(!old&&profile_==wire::Profile::Attached&&p->geometry.transaction!=1)return {};
            if(old){
                note("cutover_session");if(!sameSession(*p,*old))return {};
                note("cutover_fixed_members");if(!fixedMembers(p->seed,old->seed))return {};
                note("cutover_revision");if(p->seed.geometryRevision<=old->seed.geometryRevision||
                    p->geometry.transaction<=old->geometry.transaction||p->geometry.job<=old->geometry.job)return {};
                note("cutover_activation");if(p->geometry.activationTick<=old->seed.frame)return {};
            }
            const bool gap=!old||p->geometry.transaction-old->geometry.transaction!=1||
                p->seed.geometryRevision-old->seed.geometryRevision!=1;
            note("cutover_gap");if(gap&&kind!=FieldInstall::Snapshot)return {};
            note("cutover_base");if(old&&kind==FieldInstall::Delta&&target->bound()->id.content.baseTx!=old->geometry.transaction)return {};
            note("cutover_remember");if(!remember(*p))return {};
            note("cutover_gate");auto admission=stagedGate.inspect(data,*p);
            if(admission==wire::Admission::Rejected||admission==wire::Admission::Duplicate)return {};
            note("cutover_reconstruct");auto replacement=reconstruct(*p);
            if(!replacement)return {};
            note("cutover_bindings");for(const auto& x:p->seed.segments)if(!replacement->binding(x.key))return {};
            for(const auto& x:p->seed.bodies)if(!replacement->binding(x.key))return {};
            auto out=std::make_unique<ClientDomain>(recipient_,attached_,profile_,profile_,transport_,traversal_,traversal_,resolver,objects_);
            out->gate_=std::move(stagedGate);
            note("cutover_commit");if(!out->gate_.commit(data,*p,admission))return {};
            out->geometry_=target;out->world_=std::move(replacement);
            out->pending_=pending_;out->blocked_=true;
            return out;
        }catch(...){return {};}
    }
    // PREPARED has no previous pair. Build in an independent unopened
    // value owner so a rejected candidate cannot alter even our gate.
    std::unique_ptr<ClientDomain> prepareDetachedInitial(std::span<const uint8_t> data,const Roster& roster,
            const std::shared_ptr<const GeometryClosure>& target)const{
        if(membershipClosed_||gate_.receipt()||world_||!blocked_||profile_!=wire::Profile::Attached)return {};
        try{
            ClientDomain temporary(recipient_,attached_,profile_,profile_,transport_,traversal_,traversal_,resolve_);
            return temporary.prepareCutover(data,roster,target,FieldInstall::Snapshot);
        }catch(...){return {};}
    }
    // R3: initial fresh topology, but a historical immutable field root.
    // All topology and roster checks are the same as ordinary cutover.
    std::unique_ptr<ClientDomain> prepareDetachedCheckpoint(std::span<const uint8_t> data,const Roster& roster,
            const std::shared_ptr<const GeometryClosure>& target,const pwg::gp050::fresh::CheckpointPin& pin)const{
        if(membershipClosed_||gate_.receipt()||world_||!blocked_||profile_!=wire::Profile::Legacy||!target||
           target->bound()->finalRoot!=pin.archivedRoot||target->bound()->id!=pin.archivedActivation||
           target->stamp().activationTick!=1)return {};
        try{
            const auto packet=decodeReceipt(data);
            if(!packet||packet->seed.epoch!=pin.liveMap.domain().epoch||
               packet->seed.nativeOrigin!=pin.liveMap.nativeBase()||!packet->seed.frame||
               !target->matches(*packet)||!descriptor(*packet,roster))return {};
            ClientDomain temporary(recipient_,attached_,profile_,profile_,transport_,traversal_,traversal_,resolve_,objects_);
            return temporary.prepareCutover(data,roster,target,FieldInstall::Snapshot);
        }catch(...){return {};}
    }
    // Only the coordinator calls after the actual local CAS and exact render
    // observation. No allocation, no physics advance, no artificial witness.
    bool openCutover(const Roster& roster,const InstalledField& installed){
        if(membershipClosed_||!geometry_||!world_||!gate_.receipt()||
           !installed.coherent()||installed.closure->bound()!=geometry_->bound()||
           !descriptor(*gate_.receipt(),roster)||!geometryMatches(*gate_.receipt(),*geometry_))return false;
        pending_.reset();blocked_=false;return true;
    }
    void closeForCutover()noexcept{blocked_=true;}
    bool ready()const noexcept{return !membershipClosed_&&!blocked_&&world_&&geometry_&&gate_.receipt();}
    // Diagnostics only; gameplay must use the live owner view below.
    const topology::Seed* receipt()const noexcept{return ready()?&world_->receipt():nullptr;}
    const topology::Seed* gameplay(const Roster& roster,const InstalledField& installed){return checkLocal(roster,installed)?&world_->receipt():nullptr;}
    static constexpr uint64_t maxLead()noexcept{return MaxLead;}
    struct RemoteGroundFrame {const topology::Seed* seed=nullptr;ContactView ground;};
    // ACK only for another player's moving ground offer. Do not certify
    // the remote velocity after the existing two-tick command hold has
    // expired. Consume a retained *completed* native contact within that
    // hold, rooted at the latest independently verified authority frame.
    // No restore, extra step, altered input or changed simulation owner.
    std::optional<RemoteGroundFrame> remoteGroundFrame(uint64_t player,uint64_t generation,uint64_t start,
            const Roster& roster,const InstalledField& installed){
        if(player==recipient_||(traversal_!=wire::TraversalReceipt::Version1&&
           (traversal_!=wire::TraversalReceipt::Version2Owners||!objects_))||!checkLocal(roster,installed))return {};
        const auto& auth=gate_.receipt()->seed;
        if(start<=auth.frame||start-auth.frame>31+RemoteHold||auth.frame==UINT64_MAX)return {};
        const auto m=std::find_if(auth.members.begin(),auth.members.end(),[&](const auto& x){return x.player==player&&x.generation==generation&&!x.rig;});
        if(m==auth.members.end()||m->action&&m->action->ticket.active||!m->lastCommand||m->lastCommand>auth.frame||
           auth.frame-m->lastCommand>=RemoteHold||!m->last.active||m->last.jump!=0||m->last.traversal)return {};
        for(uint64_t offset=RemoteHold;offset>0;--offset){
            const uint64_t frame=auth.frame+offset;
            if(frame>=start||start-frame>31||frame-m->lastCommand>RemoteHold)continue;
            const auto* at=world_->receiptAt(frame);const auto contact=world_->groundAt(m->capsule,frame);
            if(!at||!contact||!contact->support.id||contact->nz<.9f||!world_->binding(contact->support))continue;
            const auto held=std::find_if(at->members.begin(),at->members.end(),[&](const auto& x){return x.player==player&&x.generation==generation&&x.capsule==m->capsule;});
            if(held==at->members.end()||held->lastCommand!=frame||held->last.targetX!=m->last.targetX||held->last.active!=m->last.active||held->last.jump!=0||held->last.traversal)continue;
            if(objects_&&!objects_->descriptor({geometry_->stamp(),*at,{}},roster,recipient_))continue;
            return RemoteGroundFrame{at,*contact};
        }
        return {};
    }
    const wire::Packet* authority()const noexcept{return gate_.receipt();}
    size_t frames()const noexcept{return ready()?world_->frames():0;}
    size_t historyBytes()const noexcept{return ready()?world_->snapshotBytes():0;}
    void reset(){world_.reset();geometry_.reset();gate_.reset();pending_.reset();blocked_=true;membershipClosed_=false;}
    // Called with bytes from authenticated server only. No queue of incoming
    // packets: retain one newest pending identity; request a fresh receipt
    // after field installation, never replay a receipt against newer geometry.
    Receive receive(std::span<const uint8_t> data,const Roster& roster,const InstalledField& installed){
        try{
            const auto* old=gate_.receipt();
            if(membershipClosed_)return Receive::Rejected;
            if(old&&!descriptor(*old,roster)){
                membershipClosed_=true;blocked_=true;return Receive::Rejected;
            }
            // Even malformed/stale incoming data cannot leave prediction open
            // when the independently supplied current local field has changed.
            if(geometry_&&(!installed.coherent()||installed.closure->bound()!=geometry_->bound()))blocked_=true;
            auto p=decodeReceipt(data);
            // An authenticated traversal receipt with unavailable dependency
            // cannot be treated as ordinary motion on a prior action state.
            // Keep the installed world/history but close prediction until
            // a fully hydrated authority frame is received.
            if(!p&&wire::hasActions(traversal_)){blocked_=true;return Receive::Rejected;}
            if(!p||!descriptor(*p,roster)||(old&&!fixedMembers(p->seed,old->seed))||
               (!old&&profile_==wire::Profile::Attached&&p->geometry.transaction!=1))return Receive::Rejected;
            if(old&&(!sameSession(*p,*old)||p->seed.frame<old->seed.frame||
               p->seed.revision<old->seed.revision||p->seed.geometryRevision<old->seed.geometryRevision||
               p->geometry.transaction<old->geometry.transaction||p->geometry.job<old->geometry.job||
               p->seed.high<old->seed.high||!wire::identityTransition(p->seed,old->seed)))return Receive::Rejected;
            if(old&&p->seed.geometryRevision==old->seed.geometryRevision&&p->geometry!=old->geometry)return Receive::Rejected;
            const bool change=!old||p->seed.geometryRevision!=old->seed.geometryRevision;
            if(old&&change&&(p->seed.frame<=old->seed.frame||p->geometry.activationTick<=old->seed.frame||
               p->geometry.transaction<=old->geometry.transaction||p->geometry.job<=old->geometry.job||
               p->seed.revision<=old->seed.revision))return Receive::Rejected;
            const bool gap=!old||(change&&(p->geometry.transaction-old->geometry.transaction!=1||
                p->seed.geometryRevision-old->seed.geometryRevision!=1));
            if(pending_&&!remember(*p))return Receive::Rejected;
            if(change&&!remember(*p))return Receive::Rejected;
            if(!installed.coherent()||!geometryMatches(*p,*installed.closure)){
                if(!remember(*p))return Receive::Rejected;
                return gap?Receive::NeedSnapshot:Receive::WaitingGeometry;
            }
            if(gap&&installed.kind!=FieldInstall::Snapshot)return Receive::NeedSnapshot;
            if(old&&change&&installed.kind==FieldInstall::Delta&&
               installed.closure->bound()->id.content.baseTx!=old->geometry.transaction)return Receive::NeedSnapshot;
            // After independent geometry/roster verification, the server's
            // validated app IDs and dynamic receipt are the trusted descriptor
            // for the existing gate. No peer can submit this to authority.
            const auto admission=gate_.inspect(data,*p);
            if(admission==wire::Admission::Rejected)return Receive::Rejected;
            if(admission==wire::Admission::Duplicate){
                if(!world_||!geometry_||geometry_->bound()!=installed.closure->bound())return Receive::WaitingGeometry;
                if(blocked_)return Receive::WaitingGeometry; // require a fresh authority receipt after any barrier
                return Receive::Duplicate;
            }
            wire::Gate staged=gate_;
            if(!staged.commit(data,*p,admission))return Receive::Rejected;
            const bool same=world_&&geometry_&&geometry_->bound()==installed.closure->bound()&&!change;
            Receive result=Receive::Reseeded;
            std::unique_ptr<topology::FrozenDomain> replacement;
            if(same){
                auto exact=exactHistory(*p);
                if(exact&&exact->size()==data.size()&&std::equal(data.begin(),data.end(),exact->begin())){
                    if(world_->receipt().frame==p->seed.frame)result=Receive::Reused;
                    else if(world_->restore(p->seed.frame))result=Receive::Restored;
                    else {blocked_=true;return Receive::Rejected;}
                }
            }
            if(result==Receive::Reseeded){
                replacement=reconstruct(*p);
                if(!replacement){blocked_=true;return Receive::Rejected;}
            }
            if(replacement)world_=std::move(replacement); // discard old geometry history at cutover
            geometry_=installed.closure;gate_=std::move(staged);pending_.reset();blocked_=false;
            return result;
        }catch(...){blocked_=true;return Receive::Rejected;}
    }
    // A matched NP authority receipt need not rewind a still-exact local
    // history. Advance the authenticated watermark only after independent
    // closure and retained native snapshot equality. Never reconstruct,
    // extrapolate, or reopen a suspended/retired domain here.
    bool confirmExact(std::span<const uint8_t> data,const Roster& roster,const InstalledField& installed){
        try{
            if(!checkLocal(roster,installed))return false;
            auto p=decodeReceipt(data);const auto* old=gate_.receipt();
            if(!p||!old||!sameSession(*p,*old)||!fixedMembers(p->seed,old->seed)||
               !descriptor(*p,roster)||!geometryMatches(*p,*geometry_)||
               p->seed.frame<old->seed.frame||p->seed.frame>world_->receipt().frame)return false;
            auto exact=exactHistory(*p);
            if(!exact||exact->size()!=data.size()||!std::equal(data.begin(),data.end(),exact->begin()))return false;
            const auto admission=gate_.inspect(data,*p);
            if(admission==wire::Admission::Rejected)return false;
            return gate_.commit(data,*p,admission);
        }catch(...){return false;}
    }
    // Local AST input + at most two ticks of last AUTHORITATIVE remote input,
    // never extrapolate remote jump. No durable events emitted by prediction.
    bool advance(const Input& local,const Roster& roster,const InstalledField& installed){
        if(!checkLocal(roster,installed))return false;
        const auto& s=world_->receipt();const auto& auth=gate_.receipt()->seed;
        if(s.frame<auth.frame||s.frame-auth.frame>=MaxLead)return false;
        const auto own=std::find_if(s.members.begin(),s.members.end(),[&](const auto& m){return m.player==recipient_;});
        if(own==s.members.end()||!topology::validInput(local,own->capsule))return false;
        if(local.traversal){
            if(!wire::hasActions(traversal_)||!validTraversalInput(local,s.frame+1))return false;
            const auto& state=local.traversal->state;
            auto checked=wire::hydrateAction(geometry_->stamp(),*own,s.frame+1,wire::actionStamp(state),resolve_);
            if(!checked||!sameAction(*checked,state))return false;
            if(own->action&&!continuesTraversal(*own->action,state))return false;
            if((!own->action||!own->action->ticket.active)&&state.ticket.active&&state.ticket.plan.startTick!=s.frame+1)return false;
        }else if(own->action&&own->action->ticket.active)return false;
        std::vector<Input> inputs;inputs.reserve(2);
        for(const auto& m:auth.members){
            if(m.player==recipient_){inputs.push_back(local);continue;}
            // No extrapolation of another player's traversal motor. Hold
            // prediction at this boundary until its authoritative correction.
            const auto current=std::find_if(s.members.begin(),s.members.end(),[&](const auto& x){return x.player==m.player;});
            if(current==s.members.end()||(current->action&&current->action->ticket.active))return false;
            Input i{m.capsule,0,0,false};
            if(m.lastCommand&&s.frame+1>=m.lastCommand&&s.frame+1-m.lastCommand<=RemoteHold){
                i.targetX=m.last.targetX;i.active=m.last.active;
            }
            inputs.push_back(i);
        }
        if(!world_->step(s.frame+1,std::move(inputs))){blocked_=true;return false;}
        return true;
    }
    // NP local history is not authority: restore only an exact already
    // retained seed in the current revision, never rebuild from local bytes.
    bool alignExact(std::span<const uint8_t> bytes,const Roster& roster,const InstalledField& installed){
        if(!checkLocal(roster,installed))return false;
        auto p=decodeReceipt(bytes);
        if(!p||!descriptor(*p,roster)||!geometryMatches(*p,*geometry_)||
           p->seed.frame<gate_.receipt()->seed.frame)return false;
        auto exact=exactHistory(*p);
        if(!exact||exact->size()!=bytes.size()||!std::equal(bytes.begin(),bytes.end(),exact->begin()))return false;
        return world_->receipt().frame==p->seed.frame||restoreLocal(p->seed.frame,p->geometry,roster,installed);
    }
    bool restoreLocal(uint64_t frame,const wire::GeometryStamp& expected,const Roster& roster,const InstalledField& installed){
        if(!checkLocal(roster,installed)||geometry_->stamp()!=expected||frame<gate_.receipt()->seed.frame||
           !world_->receiptAt(frame))return false;
        if(!world_->restore(frame)){blocked_=true;return false;}
        return true;
    }
    // Exact current native history, copied before any subsequent simulation.
    // No received plan or stale frame can be used as predicted output.
    std::optional<topology::ContinuousDomainState> currentSteps(const topology::Seed& expected,const Roster& roster,const InstalledField& installed){
        if(!wire::hasSteps(traversal_)||!checkLocal(roster,installed)||&world_->receipt()!=&expected)return {};
        const auto* side=world_->experimentalStepsAt(expected.frame);
        if(!side||side->epoch!=expected.epoch||side->frame!=expected.frame||side->geometryRevision!=expected.geometryRevision)return {};
        return *side;
    }
    std::optional<ContinuousFootPlan> currentFootPlan(const topology::Seed& expected,Key k,const Roster& roster,const InstalledField& installed){
        if(!wire::hasSteps(traversal_)||!checkLocal(roster,installed)||&world_->receipt()!=&expected)return {};
        return world_->experimentalFootPlan(k);
    }
    bool currentStaticFloor(const topology::Seed& expected,Key k,float x,float& z,Key& surface,const Roster& roster,const InstalledField& installed){
        return wire::hasSteps(traversal_)&&checkLocal(roster,installed)&&&world_->receipt()==&expected&&
            world_->experimentalStaticFloor(k,x,z,surface);
    }
    struct RemoteStepVisual {
        uint64_t player=0,generation=0,frame=0,revision=0,geometry=0;
        Key pawn{}; XZ center{}; ContinuousStepState state{}; ContinuousFootPlan plan{};
        // Distinct presentation-only receipt. No fabricated native step.
        bool floorOnly=false;float floorDirection=0;
        bool clearanceOnly=false;
    };
    // Presentation receipt belongs to the other admitted pawn, not the
    // local AP. It may be older than our prediction, but only on the exact
    // current geometry/revision and within the bounded NP presentation window.
    std::optional<RemoteStepVisual> remoteStepVisual(const wire::Packet& p,uint64_t player,uint64_t generation,
            XZ center,const Roster& roster,const InstalledField& installed,bool allowFloorOnly=false){
        if(!wire::hasSteps(traversal_)||transport_!=wire::transport::Profile::Scaled||player==recipient_||
           !checkLocal(roster,installed)||!wire::stampValid(p,profile_)||!topology::valid(p.seed)||
           !wire::validStepSidecar(p)||!matchesRoster(p.seed,roster,player)||!geometryMatches(p,*geometry_)||
           !p.seed.objectOwners.empty()||!finite(center))return {};
        const auto& a=gate_.receipt()->seed;const auto& s=p.seed;
        const uint64_t distance=s.frame>a.frame?s.frame-a.frame:a.frame-s.frame;
        if(distance>MaxLead||s.epoch!=a.epoch||s.nativeOrigin!=a.nativeOrigin||s.revision!=a.revision||
           s.geometryRevision!=a.geometryRevision||s.high!=a.high||s.segments.size()!=a.segments.size()||
           std::any_of(s.members.begin(),s.members.end(),[](const auto& m){return m.rig||m.action||m.last.traversal;}))return {};
        // Independent closure proves shape; exact current authority keys
        // also prove stable ID mapping for the native anchor rays.
        for(size_t i=0;i<s.segments.size();++i){
            const auto& x=s.segments[i];const auto& y=a.segments[i];
            if(x.key!=y.key||x.oneSided!=y.oneSided||x.friction!=y.friction||
               !wire::eq(x.a,y.a)||!wire::eq(x.b,y.b)||!wire::eq(x.ghostBefore,y.ghostBefore)||
               !wire::eq(x.ghostAfter,y.ghostAfter))return {};
        }
        const auto m=std::find_if(s.members.begin(),s.members.end(),[&](const auto& x){return x.player==player&&x.generation==generation;});
        if(m==s.members.end())return {};
        const auto b=std::find_if(s.bodies.begin(),s.bodies.end(),[&](const auto& x){return x.key==m->capsule;});
        const auto st=std::find_if(p.steps->plans.begin(),p.steps->plans.end(),[&](const auto& x){return x.first==m->capsule;});
        // Mover selects the nearest discrete NP sample while interpolating
        // the root. Reject excessive drift rather than posing a stale leg.
        if(b==s.bodies.end()||std::abs(center.z-b->pose.p.z)>12.f)return {};
        const float dx=std::abs(center.x-b->pose.p.x);
        if(dx<=20.f&&st!=p.steps->plans.end()&&st->second.phase){
            const auto plan=world_->experimentalPresentedFootPlan(m->capsule,st->second,center);
            if(plan)return RemoteStepVisual{player,generation,s.frame,s.revision,s.geometryRevision,m->capsule,center,st->second,*plan};
        }
        // While a real step is absent or not render-admissible, an ordinary
        // moving supported capsule can still sample its actual static floor.
        // This is NOT a native plan, contact, mode grant or AP replay input.
        // Keep the exact same authenticated receipt, geometry, roster and
        // interpolation bounds; independently prove near-floor at both roots.
        // The discrete step still has its original 20cm bound. Floor
        // samples can span a short interpolation gap (at most 45cm) ONLY
        // on the exact installed geometry with independent support checks.
        if(!allowFloorOnly||dx>45.f||b->shape!=topology::Shape::Capsule||b->noContacts||
           m->last.jump!=0||std::abs(b->pose.v.z)>100.f||
           (std::abs(b->pose.v.x)<=5.f&&std::abs(m->last.targetX)<=5.f))return {};
        float z=0,authZ=0;Key floor{},authFloor{};
        if(!world_->experimentalPresentedFloor(m->capsule,center,center.x,z,floor)||
           !world_->experimentalPresentedFloor(m->capsule,b->pose.p,b->pose.p.x,authZ,authFloor)||
           floor.epoch!=s.epoch||authFloor.epoch!=s.epoch||
           std::abs(b->pose.p.z-b->half.z-authZ)>6.f)return {};
        const float gap=center.z-b->half.z-z;
        // A displayed root interpolating over a lower, different tread
        // is not grounded. Preserve the existing strict floor-only test.
        // On this authenticated descent alone permit vertical anti-clip
        // sampling, with no plant, plan, pelvis shift or gameplay support.
        const bool clearance=gap>6.f&&gap<=40.5f&&floor!=authFloor&&z<authZ&&authZ-z<=40.5f;
        if(std::abs(gap)>6.f&&!clearance)return {};
        RemoteStepVisual v{player,generation,s.frame,s.revision,s.geometryRevision,m->capsule,center};
        v.floorOnly=true;v.clearanceOnly=clearance;
        const float vx=std::abs(b->pose.v.x)>5.f?b->pose.v.x:m->last.targetX;
        v.floorDirection=vx>0?1.f:-1.f;
        return v;
    }
    bool remoteStepFloor(const RemoteStepVisual& view,float x,float& z,Key& surface,
            const Roster& roster,const InstalledField& installed){
        z=0;surface={};
        if(!wire::hasSteps(traversal_)||view.player==recipient_||!checkLocal(roster,installed))return false;
        const auto& a=gate_.receipt()->seed;
        const auto distance=view.frame>a.frame?view.frame-a.frame:a.frame-view.frame;
        if(distance>MaxLead||view.pawn.epoch!=a.epoch||view.revision!=a.revision||view.geometry!=a.geometryRevision||
           std::none_of(roster.begin(),roster.end(),[&](const auto& m){return m.player==view.player&&m.generation==view.generation&&m.capsule==view.pawn;}))return false;
        return world_->experimentalPresentedFloor(view.pawn,view.center,x,z,surface)&&surface.epoch==a.epoch;
    }
    // AP hold is a presentation-only view of its exact retained local
    // receipt. Never use a held gait plan, advance/restore, or open a gate.
    struct HeldFloorVisual {
        uint64_t player=0,generation=0,frame=0,revision=0,geometry=0;
        Key pawn{}; XZ center{}; float direction=0;
    };
    std::optional<HeldFloorVisual> heldFloorFromHistory(uint64_t frame,uint64_t player,uint64_t generation,Key pawn,
            XZ center,uint64_t ticks,const Roster& roster,const InstalledField& installed){
        if(!wire::hasSteps(traversal_)||transport_!=wire::transport::Profile::Scaled||
           player!=recipient_||ticks==0||ticks>MaxLead||!finite(center)||!checkLocal(roster,installed))return {};
        const auto& a=gate_.receipt()->seed;
        const auto* s=world_->receiptAt(frame);
        const uint64_t distance=frame>a.frame?frame-a.frame:a.frame-frame;
        if(!s||distance>MaxLead||s->epoch!=a.epoch||s->nativeOrigin!=a.nativeOrigin||s->revision!=a.revision||
           s->geometryRevision!=a.geometryRevision||s->high!=a.high||s->ownPlayer!=player||
           !fixedMembers(*s,a)||!s->objectOwners.empty()||pawn.epoch!=a.epoch||
           std::any_of(s->members.begin(),s->members.end(),[](const auto& m){return m.rig||m.action||m.last.traversal;}))return {};
        const auto m=std::find_if(s->members.begin(),s->members.end(),[&](const auto& x){return x.player==player&&x.generation==generation&&x.capsule==pawn;});
        const auto b=std::find_if(s->bodies.begin(),s->bodies.end(),[&](const auto& x){return x.key==pawn;});
        if(m==s->members.end()||b==s->bodies.end()||b->shape!=topology::Shape::Capsule||b->noContacts||
           m->last.jump!=0||std::abs(b->pose.v.z)>100.f||
           (std::abs(b->pose.v.x)<=5.f&&std::abs(m->last.targetX)<=5.f)||
           std::abs(center.x-b->pose.p.x)>.5f||std::abs(center.z-b->pose.p.z)>.5f)return {};
        float z=0;Key floor{};
        if(!world_->experimentalPresentedFloor(pawn,center,center.x,z,floor)||floor.epoch!=a.epoch||
           std::abs(center.z-b->half.z-z)>6.f)return {};
        const float vx=std::abs(b->pose.v.x)>5.f?b->pose.v.x:m->last.targetX;
        return HeldFloorVisual{player,generation,frame,s->revision,s->geometryRevision,pawn,center,vx>0?1.f:-1.f};
    }
    std::optional<HeldFloorVisual> heldFloorVisual(std::span<const uint8_t> bytes,uint64_t player,uint64_t generation,Key pawn,
            XZ center,uint64_t ticks,const Roster& roster,const InstalledField& installed){
        if(!checkLocal(roster,installed)||ticks==0||ticks>MaxLead)return {};
        auto p=decodeReceipt(bytes);
        if(!p||!descriptor(*p,roster)||!geometryMatches(*p,*geometry_)||p->seed.ownPlayer!=player)return {};
        const auto exact=exactHistory(*p);
        if(!exact||exact->size()!=bytes.size()||!std::equal(bytes.begin(),bytes.end(),exact->begin()))return {};
        return heldFloorFromHistory(p->seed.frame,player,generation,pawn,center,ticks,roster,installed);
    }
    bool heldStepFloor(const HeldFloorVisual& v,uint64_t ticks,float x,float& z,Key& surface,
            const Roster& roster,const InstalledField& installed){
        z=0;surface={};
        const auto now=heldFloorFromHistory(v.frame,v.player,v.generation,v.pawn,v.center,ticks,roster,installed);
        return now&&now->revision==v.revision&&now->geometry==v.geometry&&now->direction==v.direction&&
            world_->experimentalPresentedFloor(v.pawn,v.center,x,z,surface)&&surface.epoch==v.pawn.epoch;
    }
    ContactView ground(Key k,const Roster& roster,const InstalledField& installed){return checkLocal(roster,installed)?world_->ground(k):ContactView{};}
    bool beamEntryRay(Key pawn,Key beam,XZ start,XZ delta,const Roster& roster,const InstalledField& installed){
        return checkLocal(roster,installed)&&world_->beamEntryRay(pawn,beam,start,delta);
    }
    // CP158: one exact-frame gate for the bounded terrain-only two-capsule
    // inventory. Consumed synchronously; no retained or cross-frame proof.
    std::optional<std::vector<Key>> terrainPairBindings(const topology::Seed& expected,
            const wire::GeometryStamp& stamp,const Roster& roster,const InstalledField& installed){
        if(!checkLocal(roster,installed)||geometry_->stamp()!=stamp||
           &world_->receipt()!=&expected||expected.bodies.size()!=2||
           expected.segments.empty()||expected.segments.size()>512||
           !expected.joints.empty()||!expected.groups.empty())return {};
        std::vector<Key> keys;keys.reserve(expected.bodies.size()+expected.segments.size());
        auto add=[&](Key key){
            if(!world_->binding(key)||std::find(keys.begin(),keys.end(),key)!=keys.end())return false;
            keys.push_back(key);return true;
        };
        for(const auto& b:expected.bodies)
            if(b.shape!=topology::Shape::Capsule||!add(b.key))return {};
        for(const auto& s:expected.segments)if(!add(s.key))return {};
        return keys;
    }
    // NP10 native objects: batch the same exact local roster/geometry gate
    // once, then verify every actual native key. The returned list is a
    // synchronous frame-local proof, never retained or reused after a step.
    std::optional<std::vector<Key>> nativeObjectBindings(const topology::Seed& expected,
            const wire::GeometryStamp& stamp,const Roster& roster,const InstalledField& installed){
        if(!objects_||traversal_!=wire::TraversalReceipt::Version2Owners||
           !checkLocal(roster,installed)||geometry_->stamp()!=stamp||
           &world_->receipt()!=&expected||expected.bodies.size()>64||
           expected.segments.empty()||expected.segments.size()>512||
           !expected.joints.empty()||!expected.groups.empty())return {};
        const wire::Packet p{stamp,expected,{}};
        if(!objects_->descriptor(p,roster,recipient_)||!geometry_->matches(p))return {};
        std::vector<Key> keys;keys.reserve(expected.bodies.size()+expected.segments.size());
        auto add=[&](Key key){
            if(!world_->binding(key)||std::find(keys.begin(),keys.end(),key)!=keys.end())return false;
            keys.push_back(key);return true;
        };
        for(const auto& b:expected.bodies)if(!add(b.key))return {};
        for(const auto& s:expected.segments)if(!add(s.key))return {};
        return keys;
    }
    // Existing local solver binding, available only behind the exact local field/roster gate.
    bool supportBinding(Key k,const Roster& roster,const InstalledField& installed){
        return checkLocal(roster,installed)&&world_->binding(k);
    }
    std::optional<XZ> terrainLocalAnchor(Key k,XZ point,uint64_t frame,const wire::GeometryStamp& stamp,
                                         const Roster& roster,const InstalledField& installed){
        if(!checkLocal(roster,installed)||geometry_->stamp()!=stamp||world_->receipt().frame!=frame)return {};
        return world_->terrainLocalAnchor(k,point);
    }
};
} // namespace d32::terrain::j3
