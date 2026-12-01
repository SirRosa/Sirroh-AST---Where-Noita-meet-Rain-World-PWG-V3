// Independent portable codec proposal; NOT a negotiated UE wire format.
// No native handles, pointers, snapshots or implicit authority trust.
#pragma once
#include "../GP020Topology/JointedSeed32.h"
#include <bit>
#include <span>
#include <array>
#include <cstdint>
#include <limits>
namespace d32::wire {
using topology::Seed;
using Bytes=std::vector<uint8_t>;
struct GeometryStamp {
    uint64_t world=0,fieldEpoch=0,transaction=0,job=0,activationTick=0;
    int64_t originChunkX=0,originChunkZ=0;
    std::array<uint8_t,32> digest{}; // opaque digest from independently validated field/geometry lease
    bool operator==(const GeometryStamp&)const=default;
};
struct Packet {GeometryStamp geometry;Seed seed;};
inline constexpr uint32_t Magic=0x33574750u,Version=1;
inline constexpr size_t HeaderBytes=180,SegmentBytes=53,BodyBytes=59,JointBytes=64,GroupBytes=89,MemberBytes=73;
inline constexpr size_t MaxPacket=HeaderBytes+128*SegmentBytes+64*BodyBytes+32*JointBytes+8*GroupBytes+8*MemberBytes;
static_assert(sizeof(float)==4&&std::numeric_limits<float>::is_iec559);
inline bool stampValid(const Packet& p){
    const auto& g=p.geometry;
    // Activation is the first physics tick that may use this field. Tick 0
    // initial staged geometry is allowed; later receipts cannot predate activation.
    return g.world&&g.fieldEpoch&&g.transaction&&g.job&&g.activationTick<=p.seed.frame&&
        std::any_of(g.digest.begin(),g.digest.end(),[](auto b){return b!=0;});
}
class Writer {
public:
    Bytes b;
    explicit Writer(size_t n){b.reserve(n);}
    void u(uint64_t x,size_t n){for(size_t i=0;i<n;++i)b.push_back(uint8_t(x>>(8*i)));}
    void f(float x){u(std::bit_cast<uint32_t>(x==0?0.f:x),4);}
    void flag(bool x){u(x?1:0,1);}
    void key(Key k){u(k.epoch,8);u(k.id,8);}
    void xz(XZ x){f(x.x);f(x.z);}
    void pose(const Pose& p){xz(p.p);xz(p.v);f(p.angle);f(p.omega);}
    void input(const Input& x){key(x.pawn);f(x.targetX);f(x.jump);flag(x.active);}
};
class Reader {
    std::span<const uint8_t> b;size_t p=0;bool good=true;
public:
    explicit Reader(std::span<const uint8_t> bytes):b(bytes){}
    uint64_t u(size_t n){
        if(!good||n>b.size()-p){good=false;return 0;}
        uint64_t x=0;for(size_t i=0;i<n;++i)x|=uint64_t(b[p++])<<(8*i);return x;
    }
    float f(){
        auto x=uint32_t(u(4));auto v=std::bit_cast<float>(x);
        if(!std::isfinite(v)||x==0x80000000u)good=false;
        return v;
    }
    bool flag(){auto x=u(1);if(x>1)good=false;return x==1;}
    Key key(){return {u(8),u(8)};}
    XZ xz(){return {f(),f()};}
    Pose pose(){return {xz(),xz(),f(),f()};}
    Input input(){return {key(),f(),f(),flag()};}
    bool ok()const{return good;}
    bool done()const{return good&&p==b.size();}
};
inline size_t bytesFor(size_t a,size_t b,size_t c,size_t d,size_t e){
    return HeaderBytes+a*SegmentBytes+b*BodyBytes+c*JointBytes+d*GroupBytes+e*MemberBytes;
}
inline std::optional<Bytes> encode(const Packet& p){
    if(!stampValid(p)||!topology::valid(p.seed))return {};
    const auto& s=p.seed;const auto& g=p.geometry;
    Writer w(bytesFor(s.segments.size(),s.bodies.size(),s.joints.size(),s.groups.size(),s.members.size()));
    w.u(Magic,4);w.u(Version,4);
    for(auto x:{g.world,g.fieldEpoch,g.transaction,g.job,g.activationTick,std::bit_cast<uint64_t>(g.originChunkX),std::bit_cast<uint64_t>(g.originChunkZ)})w.u(x,8);
    for(auto b:g.digest)w.u(b,1);
    for(auto x:{s.epoch,s.frame,s.revision,s.geometryRevision,s.originId,s.high,s.ownPlayer,uint64_t(s.nativeOrigin)})w.u(x,8);
    for(auto n:{s.segments.size(),s.bodies.size(),s.joints.size(),s.groups.size(),s.members.size()})w.u(n,4);
    for(auto& x:s.segments){w.key(x.key);w.xz(x.a);w.xz(x.b);w.flag(x.oneSided);w.xz(x.ghostBefore);w.xz(x.ghostAfter);w.f(x.friction);}
    for(auto& x:s.bodies){w.key(x.key);w.u(uint8_t(x.shape),1);w.xz(x.half);w.f(x.mass);w.f(x.friction);w.flag(x.lock);w.flag(x.noContacts);w.pose(x.pose);}
    for(auto& x:s.joints){w.key(x.key);w.key(x.a);w.key(x.b);w.xz(x.localA);w.xz(x.localB);}
    for(auto& x:s.groups){w.u(x.id,8);w.u(uint8_t(x.kind),1);for(auto k:x.bodies)w.key(k);for(auto k:x.joints)w.key(k);}
    for(auto& x:s.members){w.u(x.player,8);w.u(x.generation,8);w.key(x.capsule);w.u(x.rig,8);w.input(x.last);w.u(x.lastCommand,8);}
    if(w.b.size()!=bytesFor(s.segments.size(),s.bodies.size(),s.joints.size(),s.groups.size(),s.members.size())||w.b.size()>MaxPacket)return {};
    return std::move(w.b);
}
inline std::optional<Packet> decode(std::span<const uint8_t> b){
    if(b.size()<HeaderBytes||b.size()>MaxPacket)return {};
    Reader r(b);if(r.u(4)!=Magic||r.u(4)!=Version)return {};
    Packet p;auto& g=p.geometry;auto& s=p.seed;
    g.world=r.u(8);g.fieldEpoch=r.u(8);g.transaction=r.u(8);g.job=r.u(8);g.activationTick=r.u(8);
    g.originChunkX=std::bit_cast<int64_t>(r.u(8));g.originChunkZ=std::bit_cast<int64_t>(r.u(8));
    for(auto& d:g.digest)d=uint8_t(r.u(1));
    s.epoch=r.u(8);s.frame=r.u(8);s.revision=r.u(8);s.geometryRevision=r.u(8);s.originId=r.u(8);s.high=r.u(8);s.ownPlayer=r.u(8);
    auto native=r.u(8);if(native>uint64_t(INT32_MAX))return {};s.nativeOrigin=int64_t(native);
    auto a=r.u(4),c=r.u(4),d=r.u(4),e=r.u(4),f=r.u(4);
    // Validate length/counts BEFORE vector allocations. No unbounded decode.
    if(!r.ok()||!a||a>128||!c||c>64||d>32||e>8||!f||f>8||
       b.size()!=bytesFor(size_t(a),size_t(c),size_t(d),size_t(e),size_t(f)))return {};
    s.segments.reserve(size_t(a));s.bodies.reserve(size_t(c));s.joints.reserve(size_t(d));s.groups.reserve(size_t(e));s.members.reserve(size_t(f));
    for(uint64_t i=0;i<a;++i){topology::Segment x;x.key=r.key();x.a=r.xz();x.b=r.xz();x.oneSided=r.flag();x.ghostBefore=r.xz();x.ghostAfter=r.xz();x.friction=r.f();s.segments.push_back(x);}
    for(uint64_t i=0;i<c;++i){topology::Body x;x.key=r.key();x.shape=topology::Shape(r.u(1));x.half=r.xz();x.mass=r.f();x.friction=r.f();x.lock=r.flag();x.noContacts=r.flag();x.pose=r.pose();s.bodies.push_back(x);}
    for(uint64_t i=0;i<d;++i){topology::Joint x;x.key=r.key();x.a=r.key();x.b=r.key();x.localA=r.xz();x.localB=r.xz();s.joints.push_back(x);}
    for(uint64_t i=0;i<e;++i){topology::Group x;x.id=r.u(8);x.kind=topology::Assembly(r.u(1));for(auto& k:x.bodies)k=r.key();for(auto& k:x.joints)k=r.key();s.groups.push_back(x);}
    for(uint64_t i=0;i<f;++i){topology::Member x;x.player=r.u(8);x.generation=r.u(8);x.capsule=r.key();x.rig=r.u(8);x.last=r.input();x.lastCommand=r.u(8);s.members.push_back(x);}
    if(!r.done()||!stampValid(p)||!topology::valid(s))return {};
    return p;
}
inline bool eq(XZ a,XZ b){return a.x==b.x&&a.z==b.z;}
// expected is a separately admitted topology descriptor/geometry lease, not
// decoded from the packet under review. No pose or input equality required.
inline bool matches(const Packet& p,const Packet& expected){
    const auto& a=p.seed;const auto& b=expected.seed;
    if(p.geometry!=expected.geometry||!stampValid(expected)||!topology::valid(b)||
       a.epoch!=b.epoch||a.revision!=b.revision||a.geometryRevision!=b.geometryRevision||
       a.originId!=b.originId||a.high!=b.high||a.ownPlayer!=b.ownPlayer||a.nativeOrigin!=b.nativeOrigin||
       a.segments.size()!=b.segments.size()||a.bodies.size()!=b.bodies.size()||a.joints.size()!=b.joints.size()||
       a.groups.size()!=b.groups.size()||a.members.size()!=b.members.size())return false;
    for(size_t i=0;i<a.segments.size();++i){auto& x=a.segments[i];auto& y=b.segments[i];
        if(x.key!=y.key||x.oneSided!=y.oneSided||!eq(x.a,y.a)||!eq(x.b,y.b)||!eq(x.ghostBefore,y.ghostBefore)||!eq(x.ghostAfter,y.ghostAfter)||x.friction!=y.friction)return false;}
    for(size_t i=0;i<a.bodies.size();++i){auto& x=a.bodies[i];auto& y=b.bodies[i];
        if(x.key!=y.key||x.shape!=y.shape||!eq(x.half,y.half)||x.mass!=y.mass||x.friction!=y.friction||x.lock!=y.lock||x.noContacts!=y.noContacts||
           (x.shape==topology::Shape::StaticBox&&!eq(x.pose.p,y.pose.p)))return false;}
    for(size_t i=0;i<a.joints.size();++i){auto& x=a.joints[i];auto& y=b.joints[i];
        if(x.key!=y.key||x.a!=y.a||x.b!=y.b||!eq(x.localA,y.localA)||!eq(x.localB,y.localB))return false;}
    for(size_t i=0;i<a.groups.size();++i){auto& x=a.groups[i];auto& y=b.groups[i];
        if(x.id!=y.id||x.kind!=y.kind||x.bodies!=y.bodies||x.joints!=y.joints)return false;}
    for(size_t i=0;i<a.members.size();++i){auto& x=a.members[i];auto& y=b.members[i];
        if(x.player!=y.player||x.generation!=y.generation||x.capsule!=y.capsule||x.rig!=y.rig)return false;}
    return true;
}
// In one epoch an existing ID may keep its descriptor, or be retired.
// A genuinely new object must be above the previous committed high-water.
// No descriptor mutation under a retained ID (fixed-origin candidate).
inline bool identityTransition(const Seed& next,const Seed& old){
    auto find=[](const auto& items,Key k){return std::find_if(items.begin(),items.end(),[&](const auto& x){return x.key==k;});};
    for(auto& x:next.segments){
        auto y=find(old.segments,x.key);
        if(y==old.segments.end()){if(x.key.id<=old.high)return false;continue;}
        if(x.oneSided!=y->oneSided||!eq(x.a,y->a)||!eq(x.b,y->b)||!eq(x.ghostBefore,y->ghostBefore)||!eq(x.ghostAfter,y->ghostAfter)||x.friction!=y->friction)return false;
    }
    for(auto& x:next.bodies){
        auto y=find(old.bodies,x.key);
        if(y==old.bodies.end()){if(x.key.id<=old.high)return false;continue;}
        if(x.shape!=y->shape||!eq(x.half,y->half)||x.mass!=y->mass||x.friction!=y->friction||x.lock!=y->lock||x.noContacts!=y->noContacts||
           (x.shape==topology::Shape::StaticBox&&!eq(x.pose.p,y->pose.p)))return false;
    }
    for(auto& x:next.joints){
        auto y=find(old.joints,x.key);
        if(y==old.joints.end()){if(x.key.id<=old.high)return false;continue;}
        if(x.a!=y->a||x.b!=y->b||!eq(x.localA,y->localA)||!eq(x.localB,y->localB))return false;
    }
    return true;
}
enum class Admission {Rejected,Duplicate,Consecutive,RequiresReseed};
class Gate {
    std::optional<Packet> last;Bytes exact;
public:
    // Non-mutating classification. Reseed must be explicitly installed only
    // AFTER the caller has built and validated its replacement local world.
    Admission inspect(std::span<const uint8_t> data,const Packet& trusted)const{
        auto p=decode(data);if(!p||!matches(*p,trusted))return Admission::Rejected;
        if(!last)return Admission::RequiresReseed;
        const auto& s=p->seed;const auto& old=last->seed;
        if(p->geometry.world!=last->geometry.world||p->geometry.fieldEpoch!=last->geometry.fieldEpoch||
           s.epoch!=old.epoch||s.ownPlayer!=old.ownPlayer||s.nativeOrigin!=old.nativeOrigin||
           s.frame<old.frame||s.revision<old.revision||s.geometryRevision<old.geometryRevision||
           s.originId<old.originId||s.high<old.high||p->geometry.transaction<last->geometry.transaction||
           p->geometry.job<last->geometry.job)return Admission::Rejected;
        if(s.frame==old.frame)return std::equal(data.begin(),data.end(),exact.begin(),exact.end())?Admission::Duplicate:Admission::Rejected;
        if(s.revision==old.revision&&!matches(*p,*last))return Admission::Rejected;
        if(s.geometryRevision==old.geometryRevision&&(p->geometry!=last->geometry||s.originId!=old.originId))return Admission::Rejected;
        if(s.geometryRevision>old.geometryRevision&&
           (s.revision==old.revision||p->geometry.activationTick<=old.frame))return Admission::Rejected;
        if(!identityTransition(s,old))return Admission::Rejected;
        return s.frame==old.frame+1&&s.revision==old.revision?Admission::Consecutive:Admission::RequiresReseed;
    }
    bool commit(std::span<const uint8_t> data,const Packet& trusted,Admission installed){
        auto a=inspect(data,trusted);
        if(a==Admission::Duplicate)return installed==a;
        if(a==Admission::Rejected||installed!=a)return false;
        auto p=decode(data);if(!p)return false;
        Bytes bytes(data.begin(),data.end());last=std::move(*p);exact.swap(bytes);return true;
    }
    void reset(){last.reset();exact.clear();}
    const Packet* receipt()const{return last?&*last:nullptr;}
};
}
