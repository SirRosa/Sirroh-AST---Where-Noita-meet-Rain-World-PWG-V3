# DEC-021/022: disposable CI overlay only. Exact source preimages or abort.
from pathlib import Path
import subprocess
import sys

base = Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
out = Path(sys.argv[1]) / "generated"
out.mkdir(parents=True, exist_ok=True)
def pin(path, expected):
    got = subprocess.check_output(["git","hash-object",str(path)],text=True).strip()
    if got != expected: raise SystemExit(f"preimage {path}: {got} != {expected}")
def replace(s, old, new, n=1):
    if s.count(old)!=n: raise SystemExit(f"unexpected anchor count {s.count(old)} != {n}: {old[:130]}")
    return s.replace(old,new)
def read(rel, sha):
    p=base/rel; pin(p,sha); return p,p.read_text(encoding="utf-8")
def save(p,s): p.write_bytes(s.encode("utf-8"))

# Reuse H's reviewed exact local validator, not its v1 proposal.
p,s=read("GP020Topology/JointedSeed32.h","4bd38522c8f00e40732d268c07995bf4d49e3ec9")
s=replace(s,"NativePendulum, PassiveRig };","NativePendulum, PassiveRig, HybridPendulum };")
s=replace(s,"        }else if(g.kind==Assembly::PassiveRig){", """        }else if(g.kind==Assembly::HybridPendulum){
            if(bs[0]->shape!=Shape::StaticBox||!bs[0]->noContacts||bs[1]->shape!=Shape::Box||bs[1]->lock||bs[1]->noContacts||
               bs[2]->shape!=Shape::Box||bs[2]->lock||bs[2]->noContacts)return false;
        }else if(g.kind==Assembly::PassiveRig){""")
save(p,s)

p,s=read("GP020Wire/TopologyWire32.h","9b0d98aa761f35c88335aefd02edf619480f5447")
# Disposable oracle of unmodified v1 encoder, never linked into gameplay.
legacy=s.replace('#include "../GP020Topology/JointedSeed32.h"','#include "JointedSeed32.h"').replace("namespace d32::wire {","namespace d32::legacy_wire {")
save(out/"LegacyCodec.h",legacy)
s=replace(s,"struct Packet {GeometryStamp geometry;Seed seed;};", """// Proposed topology codec profile only, independent of session rejoin v4.
enum class Profile:uint32_t {Legacy=1, Attached=2};
inline bool compatibleProfile(Profile selected,Profile peer)noexcept{
    return (selected==Profile::Legacy||selected==Profile::Attached)&&selected==peer;
}
struct AssemblyBinding {
    uint64_t generation=0;Key anchorFeature{};
    bool operator==(const AssemblyBinding&)const=default;
};
struct Packet {GeometryStamp geometry;Seed seed;std::optional<AssemblyBinding> assembly;};""")
s=replace(s,"static_assert(sizeof(float)==4", "inline constexpr size_t BindingBytes=24,MaxProfilePacket=MaxPacket+BindingBytes;\nstatic_assert(sizeof(float)==4")
s=replace(s,"inline bool stampValid(const Packet& p){", """inline bool stampValid(const Packet& p,Profile profile=Profile::Legacy){
    if(!compatibleProfile(profile,profile))return false;
    if(profile==Profile::Legacy){
        if(p.assembly)return false;
        for(const auto& g:p.seed.groups)
            if(g.kind!=topology::Assembly::NativePendulum&&g.kind!=topology::Assembly::PassiveRig)return false;
    }else{
        if(!p.assembly||!p.assembly->generation||p.assembly->anchorFeature.epoch!=p.seed.epoch||
           !p.assembly->anchorFeature.id||p.seed.groups.size()!=1||
           p.seed.groups.front().kind!=topology::Assembly::HybridPendulum)return false;
        if(std::none_of(p.seed.segments.begin(),p.seed.segments.end(),[&](const auto& x){return x.key==p.assembly->anchorFeature;}))return false;
    }""")
s=replace(s,"inline std::optional<Bytes> encode(const Packet& p){\n    if(!stampValid(p)||!topology::valid(p.seed))return {};", """inline std::optional<Bytes> encode(const Packet& p,Profile profile=Profile::Legacy){
    if(!stampValid(p,profile)||!topology::valid(p.seed))return {};""")
s=replace(s,"w.u(Magic,4);w.u(Version,4);","w.u(Magic,4);w.u(uint32_t(profile),4);")
s=replace(s,"    if(w.b.size()!=bytesFor(s.segments.size(),s.bodies.size(),s.joints.size(),s.groups.size(),s.members.size())||w.b.size()>MaxPacket)return {};", """    if(p.assembly){w.u(p.assembly->generation,8);w.key(p.assembly->anchorFeature);}
    const size_t extra=profile==Profile::Attached?BindingBytes:0;
    if(w.b.size()!=bytesFor(s.segments.size(),s.bodies.size(),s.joints.size(),s.groups.size(),s.members.size())+extra||w.b.size()>MaxPacket+extra)return {};""")
s=replace(s,"inline std::optional<Packet> decode(std::span<const uint8_t> b){\n    if(b.size()<HeaderBytes||b.size()>MaxPacket)return {};\n    Reader r(b);if(r.u(4)!=Magic||r.u(4)!=Version)return {};", """inline std::optional<Packet> decode(std::span<const uint8_t> b,Profile profile=Profile::Legacy){
    if(!compatibleProfile(profile,profile))return {};
    const size_t extra=profile==Profile::Attached?BindingBytes:0;
    if(b.size()<HeaderBytes+extra||b.size()>MaxPacket+extra)return {};
    Reader r(b);if(r.u(4)!=Magic||r.u(4)!=uint32_t(profile))return {};""")
s=replace(s,"b.size()!=bytesFor(size_t(a),size_t(c),size_t(d),size_t(e),size_t(f)))return {};","b.size()!=bytesFor(size_t(a),size_t(c),size_t(d),size_t(e),size_t(f))+extra)return {};")
s=replace(s,"    if(!r.done()||!stampValid(p)||!topology::valid(s))return {};", """    if(profile==Profile::Attached)p.assembly=AssemblyBinding{r.u(8),r.key()};
    if(!r.done()||!stampValid(p,profile)||!topology::valid(s))return {};""")
s=replace(s,"inline bool matches(const Packet& p,const Packet& expected){","inline bool matches(const Packet& p,const Packet& expected,Profile profile=Profile::Legacy){")
s=replace(s,"if(p.geometry!=expected.geometry||!stampValid(expected)||!topology::valid(b)||","if(p.geometry!=expected.geometry||p.assembly!=expected.assembly||!stampValid(p,profile)||!stampValid(expected,profile)||!topology::valid(b)||")
s=replace(s,"    std::optional<Packet> last;Bytes exact;\npublic:","    std::optional<Packet> last;Bytes exact;\n    Profile profile_;\npublic:\n    explicit Gate(Profile profile=Profile::Legacy):profile_(profile){}")
s=replace(s,"auto p=decode(data);if(!p||!matches(*p,trusted))","auto p=decode(data,profile_);if(!p||!matches(*p,trusted,profile_))")
s=replace(s,"if(s.revision==old.revision&&!matches(*p,*last))","if(s.revision==old.revision&&!matches(*p,*last,profile_))")
s=replace(s,"        if(!identityTransition(s,old))return Admission::Rejected;", """        if(profile_==Profile::Attached){
            const auto& g=s.groups.front();const auto& prev=old.groups.front();
            if(p->assembly!=last->assembly||g.id!=prev.id||g.kind!=prev.kind||g.bodies!=prev.bodies||g.joints!=prev.joints)return Admission::Rejected;
        }
        if(!identityTransition(s,old))return Admission::Rejected;""")
s=replace(s,"auto p=decode(data);if(!p)return false;","auto p=decode(data,profile_);if(!p)return false;")
save(p,s)

p,s=read("GP020Terrain/J3ClientDomain32.h","d218b9f825fb5700bdf8a4736c0005681cbabaa8")
s=replace(s,"    std::vector<topology::Segment> runs_;","    std::vector<topology::Segment> runs_;\n    std::vector<j::FeatureKey> features_;")
s=replace(s,"                for(const auto& r:geometry.value->runs){","                for(size_t i=0;i<geometry.value->runs.size();++i){\n                    const auto& r=geometry.value->runs[i];const auto& d=contour->runs[i];")
s=replace(s,"                    out->runs_.push_back(s);","                    out->runs_.push_back(s);\n                    out->features_.push_back({id.request.fieldEpoch,key,manifest.halo,d.a,d.direction,id.origin.revision});")
s=replace(s,"    bool matches(const wire::Packet& p)const{", """    // Exact independently reconstructed canonical feature + segment ID;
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
    bool matches(const wire::Packet& p)const{""")
# Reuse strict capsule identity check, retaining legacy exact counts wrapper.
s=replace(s,"inline bool matchesParticipants(const topology::Seed& s,std::span<const Participant> r,uint64_t recipient){\n    if(!recipient||s.ownPlayer!=recipient||r.empty()||r.size()>2||s.members.size()!=r.size()||s.bodies.size()!=r.size()||\n       !s.joints.empty()||!s.groups.empty()||(r.size()==2&&(r[0].player==r[1].player||r[0].capsule==r[1].capsule)))return false;", """inline bool matchesCapsuleMembers(const topology::Seed& s,std::span<const Participant> r,uint64_t recipient){
    if(!recipient||s.ownPlayer!=recipient||r.empty()||r.size()>2||s.members.size()!=r.size()||
       (r.size()==2&&(r[0].player==r[1].player||r[0].capsule==r[1].capsule)))return false;""")
s=replace(s,"// Client admission is still strictly two actual members.", """inline bool matchesParticipants(const topology::Seed& s,std::span<const Participant> r,uint64_t recipient){
    return s.bodies.size()==r.size()&&s.joints.empty()&&s.groups.empty()&&matchesCapsuleMembers(s,r,recipient);
}
// Client admission is still strictly two actual members.""")
s=replace(s,"enum class Receive {", """// Trusted independently admitted fixed attached layout; no receipt-derived
// authority, no dynamic detach, no active rig or reconnect capability.
struct AttachedAdmission {
    uint64_t world=0,fieldEpoch=0,domainEpoch=0,origin=0;
    wire::AssemblyBinding binding;
    j::FeatureKey feature;
    XZ surface; // actual canonical mount point, independent of physical pivot
    topology::Group group;
    std::array<topology::Body,3> bodies;
    std::array<topology::Joint,2> joints;
    bool descriptor(const wire::Packet& p,const Roster& roster,uint64_t recipient)const{
        const auto& s=p.seed;
        if(!wire::stampValid(p,wire::Profile::Attached)||!topology::valid(s)||
           p.geometry.world!=world||p.geometry.fieldEpoch!=fieldEpoch||s.epoch!=domainEpoch||s.originId!=origin||
           p.assembly!=binding||feature.fieldEpoch!=fieldEpoch||feature.originRevision!=origin||
           s.groups.size()!=1||s.bodies.size()!=5||s.joints.size()!=2||
           !matchesCapsuleMembers(s,roster,recipient)||group.kind!=topology::Assembly::HybridPendulum)return false;
        const auto& g=s.groups.front();
        if(g.id!=group.id||g.kind!=group.kind||g.bodies!=group.bodies||g.joints!=group.joints)return false;
        auto near=[](float a,float b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=.01f;};
        auto nearXZ=[&](XZ a,XZ b){return near(a.x,b.x)&&near(a.z,b.z);};
        for(size_t i=0;i<bodies.size();++i){
            const auto& x=bodies[i];
            if(x.key!=group.bodies[i])return false;
            auto y=std::find_if(s.bodies.begin(),s.bodies.end(),[&](const auto& b){return b.key==x.key;});
            if(y==s.bodies.end()||x.shape!=y->shape||x.lock!=y->lock||x.noContacts!=y->noContacts||
               !nearXZ(x.half,y->half)||!near(x.mass,y->mass)||!near(x.friction,y->friction)||
               (i==0&&!nearXZ(x.pose.p,y->pose.p)))return false;
        }
        for(size_t i=0;i<joints.size();++i){
            const auto& x=joints[i];
            if(x.key!=group.joints[i])return false;
            auto y=std::find_if(s.joints.begin(),s.joints.end(),[&](const auto& jn){return jn.key==x.key;});
            if(y==s.joints.end()||x.a!=y->a||x.b!=y->b||!nearXZ(x.localA,y->localA)||!nearXZ(x.localB,y->localB))return false;
        }
        return true;
    }
    bool geometry(const wire::Packet& p,const GeometryClosure& closure)const{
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
enum class Receive {""")
s=replace(s,"    wire::Gate gate_;","    const std::shared_ptr<const AttachedAdmission> attached_;\n    const wire::Profile profile_;\n    wire::Gate gate_;")
s=replace(s,"    bool checkLocal(const Roster& roster,const InstalledField& installed){","""    bool descriptor(const wire::Packet& p,const Roster& roster)const{
        return attached_?attached_->descriptor(p,roster,recipient_):matchesRoster(p.seed,roster,recipient_);
    }
    bool geometryMatches(const wire::Packet& p,const GeometryClosure& closure)const{
        return closure.matches(p)&&(!attached_||attached_->geometry(p,closure));
    }
    bool checkLocal(const Roster& roster,const InstalledField& installed){""")
s=replace(s,"!matchesRoster(old->seed,roster,recipient_)","!descriptor(*old,roster)",3)
s=replace(s,"!matchesRoster(p->seed,roster,recipient_)","!descriptor(*p,roster)",4)
s=replace(s,"!target->matches(*p)","!geometryMatches(*p,*target)")
s=replace(s,"!installed.closure->matches(*p)","!geometryMatches(*p,*installed.closure)")
s=replace(s,"!geometry_->matches(*p)","!geometryMatches(*p,*geometry_)",2)
s=replace(s,"!matchesRoster(gate_.receipt()->seed,roster,recipient_)","!descriptor(*gate_.receipt(),roster)||!geometryMatches(*gate_.receipt(),*geometry_)")
s=replace(s,"auto p=wire::decode(data);","auto p=wire::decode(data,profile_);",3)
s=replace(s,"auto p=wire::decode(bytes);","auto p=wire::decode(bytes,profile_);")
s=replace(s,"wire::encode({p->geometry,*at})","wire::encode({p->geometry,*at,p->assembly},profile_)",3)
s=replace(s,"    explicit ClientDomain(uint64_t recipient):recipient_(recipient){}", """    explicit ClientDomain(uint64_t recipient,std::shared_ptr<const AttachedAdmission> attached={},
                          wire::Profile selected=wire::Profile::Legacy,wire::Profile peer=wire::Profile::Legacy):
        attached_(attached?std::make_shared<const AttachedAdmission>(*attached):nullptr),profile_(selected),gate_(profile_),recipient_(recipient){
        if(!wire::compatibleProfile(selected,peer)||bool(attached_)!=(selected==wire::Profile::Attached))
            throw std::invalid_argument("topology profile negotiation");
    }
    wire::Profile profile()const noexcept{return profile_;}
    bool admits(const wire::Packet& p,const Roster& roster,const GeometryClosure& closure)const{
        return descriptor(p,roster)&&geometryMatches(p,closure);
    }""")
s=replace(s,"std::make_unique<ClientDomain>(recipient_)","std::make_unique<ClientDomain>(recipient_,attached_,profile_,profile_)")
# Prevent old geometry use after a new profile/feature fails. checkLocal verifies
# current field identity before motion; openCutover checks new exact anchor.
s=replace(s,"        return ready();\n    }\n    static bool sameSession", """        if(old&&geometry_&&!geometryMatches(*old,*geometry_)){blocked_=true;return false;}
        return ready();
    }
    static bool sameSession""")
save(p,s)

p,s=read("GP020Terrain/J3ReplicaDomain32.h","85ec2e0dc1cbe60a0efa49f9aa8fdc6bb5e567cf")
s=replace(s,"bool portableMock=false,bool requireNP=false):","bool portableMock=false,bool requireNP=false,\n                  std::shared_ptr<const AttachedAdmission> attached={},wire::Profile selected=wire::Profile::Legacy,wire::Profile peer=wire::Profile::Legacy):")
s=replace(s,"std::make_unique<ClientDomain>(recipient)","std::make_unique<ClientDomain>(recipient,std::move(attached),selected,peer)")
s=replace(s,"topologyBytes.size()>wire::MaxPacket","topologyBytes.size()>(active_->profile()==wire::Profile::Attached?wire::MaxProfilePacket:wire::MaxPacket)")
s=replace(s,"!matchesRoster(packet->seed,roster,recipient_)","!prepared_->admits(*packet,roster,*stagedClosure_)")
s=replace(s,"auto p=wire::decode(bytes);","auto p=wire::decode(bytes,active_->profile());")
save(p,s)

p,s=read("GP020Terrain/JointRuntime32.h","7f97d2bddae5d247cd6103cf90c1532acd2702f0")
s=replace(s,'#include "JointBoundary32.h"','#include "JointBoundary32.h"\n#include "J3ClientDomain32.h"')
s=replace(s,"    bool peerBindingClaimed_=false;","    bool peerBindingClaimed_=false;\n    std::shared_ptr<const j3::AttachedAdmission> attachedProfile_;")
s=replace(s,"    std::optional<wire::Packet> capture(topology::Registry registry,uint64_t player)const{", """private:
    std::optional<wire::Packet> captureRaw(topology::Registry registry,uint64_t player)const{""")
s=replace(s,"        if(!wire::encode(p))return {};\n        return p;\n    }\n    void stop()", """        return p;
    }
public:
    std::optional<wire::Packet> capture(topology::Registry registry,uint64_t player)const{
        auto p=captureRaw(std::move(registry),player);
        return p&&wire::encode(*p)?p:std::nullopt;
    }
private:
    std::optional<wire::Packet> checkedAttached(topology::Registry registry,uint64_t player,
          const j3::AttachedAdmission& admitted,const j3::Roster& roster)const{
        const auto active=bundle();
        if(!active||support(admitted.feature,active)!=admitted.binding.anchorFeature)return {};
        auto p=captureRaw(std::move(registry),player);
        if(!p)return {};
        p->assembly=admitted.binding;
        const auto geometry=j3::GeometryClosure::deriveVerified(active->bound);
        if(!geometry||!admitted.descriptor(*p,roster,player)||!admitted.geometry(*p,*geometry)||
           !wire::encode(*p,wire::Profile::Attached))return {};
        return p;
    }
public:
    // Only the trusted common owner may select an immutable attached profile.
    // The test seam does not implement a native negotiation or admission RPC.
    bool admitAttached(topology::Registry registry,uint64_t player,const j3::AttachedAdmission& admitted,
                       const j3::Roster& roster,wire::Profile selected,wire::Profile peer){
        if(attachedProfile_||selected!=wire::Profile::Attached||!wire::compatibleProfile(selected,peer)||
           !checkedAttached(std::move(registry),player,admitted,roster))return false;
        attachedProfile_=std::make_shared<const j3::AttachedAdmission>(admitted);return true;
    }
    std::optional<wire::Packet> captureAttached(topology::Registry registry,uint64_t player,
          const j3::Roster& roster,wire::Profile selected,wire::Profile peer)const{
        if(!attachedProfile_||selected!=wire::Profile::Attached||!wire::compatibleProfile(selected,peer))return {};
        return checkedAttached(std::move(registry),player,*attachedProfile_,roster);
    }
    void stop()""")
save(p,s)

# Reuse exact CP71 fixture with only pre-Session staging seam.
fixture=Path("Tools/GP-020/D/J3Followthrough/fixture.h")
pin(fixture,"81a0c9c0e422783cb959f2f1f12af4563d183506")
s=fixture.read_text(encoding="utf-8")
s=replace(s,"bool init(int64_t nativeOrigin=500){","bool init(int64_t nativeOrigin=500,const std::function<bool(World&)>& staged={}){")
s=replace(s,"        owner=own.get();auto root=owner->diagnosticRoot();","        if(staged&&!staged(w))return false;\n        owner=own.get();auto root=owner->diagnosticRoot();")
save(out/"fixture.h",s)
print("CP72_EXACT_DISPOSABLE_PROFILE_OVERLAY_READY")
