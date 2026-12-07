// GP-020 P2 primitive-domain client prediction. Local pinned snapshots never leave this process.
// Application bundles are descriptors, not native snapshots. Explicitly approximate reseed
// on authority correction; exact local restore when a known frame matches.
// Scope: entire bounded primitive domain (one local AP); reject incomplete/unknown topology.
#pragma once
#include "Session32.h"
#include <memory>
namespace d32 {
struct PredictionSegment {
    uint64_t id=0;XZ a{},b{};
};
struct PredictionStaticBox {uint64_t id=0;XZ center{},half{};};
struct PredictionGeometry {
    uint64_t revision=0;std::vector<PredictionSegment> segments;
    std::vector<PredictionStaticBox> boxes;
};
struct PredictionBody {
    enum Kind:uint8_t{Box=0,Circle=1,Pawn=2};
    Key key{};Kind kind=Box;float hx=0,hz=0,mass=0;Pose pose{};
    Input applied{};uint64_t lastCommand=0; // domain tick of last received input, 0=none
};
struct PredictionSeed {
    uint64_t epoch=0,frame=0,revision=0,geometryRevision=0;
    int64_t nativeOrigin=-1;Key own{};
    std::vector<PredictionBody> bodies;
    Input pending{}; // actual local AST intent for next output frame
};
enum class SeedOrigin{LocalHistory,AuthorityCorrection};
enum class PredictionAlign{Reused,Restored,Reseeded,Rejected};
struct PredictionMetrics {
    uint64_t steps=0,rebuilds=0,restores=0,rejected=0;
    size_t snapshotBytes=0,historyFrames=0,nativeBytes=0,applicationBytes=0;
};
class PredictionDomain {
    static constexpr size_t MaxBodies=16,MaxSegments=128,MaxFrames=61;
    static constexpr size_t SnapshotBudget=8*1024*1024;
    static constexpr uint64_t RemoteHoldTicks=2;
    std::unique_ptr<World> world;
    PredictionGeometry geometry;
    std::deque<PredictionSeed> history;
    uint64_t base=0;bool cold=false;
    // Keep the accepted authority floor even if a local snapshot allocation
    // fails. Only an explicit domain reset/disconnect clears this identity.
    uint64_t authorityEpoch=0,authorityFrame=0,authorityRevision=0,authorityGeometry=0;
    Key authorityOwn{};int64_t authorityNativeOrigin=-1;
    PredictionMetrics stats{};
    static bool eq(XZ a,XZ b){return a.x==b.x&&a.z==b.z;}
    static bool eq(Pose a,Pose b){return eq(a.p,b.p)&&eq(a.v,b.v)&&a.angle==b.angle&&a.omega==b.omega;}
    static bool eq(const PredictionGeometry& a,const PredictionGeometry& b){
        if(a.revision!=b.revision||a.segments.size()!=b.segments.size()||a.boxes.size()!=b.boxes.size())return false;
        for(size_t i=0;i<a.segments.size();++i){auto& x=a.segments[i];auto& y=b.segments[i];if(x.id!=y.id||!eq(x.a,y.a)||!eq(x.b,y.b))return false;}
        for(size_t i=0;i<a.boxes.size();++i){auto& x=a.boxes[i];auto& y=b.boxes[i];if(x.id!=y.id||!eq(x.center,y.center)||!eq(x.half,y.half))return false;}
        return true;
    }
    static bool sameTopology(const PredictionSeed& a,const PredictionSeed& b){
        if(a.epoch!=b.epoch||a.revision!=b.revision||a.geometryRevision!=b.geometryRevision||a.nativeOrigin!=b.nativeOrigin||a.own!=b.own||a.bodies.size()!=b.bodies.size())return false;
        for(size_t i=0;i<a.bodies.size();++i){auto& x=a.bodies[i];auto& y=b.bodies[i];if(x.key!=y.key||x.kind!=y.kind||x.hx!=y.hx||x.hz!=y.hz||x.mass!=y.mass)return false;}
        return true;
    }
    static bool samePhysical(const PredictionSeed& a,const PredictionSeed& b){
        if(a.frame!=b.frame||!sameTopology(a,b))return false;
        for(size_t i=0;i<a.bodies.size();++i){auto& x=a.bodies[i];auto& y=b.bodies[i];if(!eq(x.pose,y.pose)||x.applied!=y.applied||x.lastCommand!=y.lastCommand)return false;}return true;
    }
    static bool validInput(const Input& i,Key k){
        return !i.traversal&&i.pawn==k&&std::isfinite(i.targetX)&&std::abs(i.targetX)<=1000&&std::isfinite(i.jump)&&i.jump>=0&&i.jump<=700;
    }
    static bool bounded(XZ v){return finite(v)&&std::hypot(v.x,v.z)<=10000;}
    static bool valid(const PredictionSeed& s,const PredictionGeometry& g){
        if(!s.epoch||!s.frame||!s.revision||!s.geometryRevision||s.geometryRevision!=g.revision||
           s.nativeOrigin<0||s.frame>uint64_t(std::numeric_limits<int32_t>::max())||
           uint64_t(s.nativeOrigin)>uint64_t(std::numeric_limits<int32_t>::max())-s.frame||
           s.own.epoch!=s.epoch||!s.own.id||!validInput(s.pending,s.own)||
           s.bodies.empty()||s.bodies.size()>MaxBodies||g.segments.empty()||g.segments.size()+g.boxes.size()>MaxSegments)return false;
        uint64_t id=0;for(auto& x:g.segments){
            if(x.id<=id||!bounded(x.a)||!bounded(x.b)||std::hypot(x.a.x-x.b.x,x.a.z-x.b.z)<1)return false;id=x.id;
        }
        for(auto& x:g.boxes){
            if(x.id<=id||!bounded(x.center)||!bounded(x.half)||x.half.x<1||x.half.z<1)return false;id=x.id;
        }
        size_t pawns=0;bool own=false;
        for(auto& x:s.bodies){
            if(x.key.epoch!=s.epoch||x.key.id<=id||x.kind>PredictionBody::Pawn||!bounded(x.pose.p)||!bounded(x.pose.v)||
               !std::isfinite(x.pose.angle)||!std::isfinite(x.pose.omega)||!std::isfinite(x.hx)||!std::isfinite(x.hz)||
               !std::isfinite(x.mass)||x.hx<1||x.hz<1||x.hx>1000||x.hz>1000||x.mass<=0||x.mass>500)return false;
            id=x.key.id;
            if(x.kind==PredictionBody::Pawn){
                if(++pawns>8||x.hz-x.hx<1||!validInput(x.applied,x.key)||x.lastCommand>s.frame)return false;
                own|=x.key==s.own;
            }else if(x.key==s.own||x.lastCommand||x.applied.pawn.id||x.applied.targetX||x.applied.jump||x.applied.active)return false;
        }
        return own;
    }
    PredictionAlign reject(){++stats.rejected;return PredictionAlign::Rejected;}
    void measure(){
        stats.snapshotBytes=world?world->historyBytes():0;stats.historyFrames=history.size();stats.nativeBytes=world?world->nativeBytes():0;
        stats.applicationBytes=geometry.segments.capacity()*sizeof(PredictionSegment)+geometry.boxes.capacity()*sizeof(PredictionStaticBox);
        for(auto& s:history)stats.applicationBytes+=sizeof(PredictionSeed)+s.bodies.capacity()*sizeof(PredictionBody);
    }
    void clearCache(){world.reset();history.clear();geometry={};base=0;cold=false;measure();}
    void acceptedAuthority(const PredictionSeed& s){
        if(s.epoch>authorityEpoch){authorityEpoch=s.epoch;authorityFrame=0;}
        authorityFrame=std::max(authorityFrame,s.frame);authorityRevision=s.revision;
        authorityGeometry=s.geometryRevision;authorityOwn=s.own;authorityNativeOrigin=s.nativeOrigin;
    }
    bool rebuild(const PredictionSeed& s,const PredictionGeometry& g){
        // Build replacement first. Failure cannot destroy the previous healthy cache.
        auto w=std::make_unique<World>(s.epoch,4,SnapshotBudget,MaxFrames);
        for(auto& x:g.segments)if(!w->segment({s.epoch,x.id},x.a,x.b))return false;
        for(auto& x:g.boxes)if(!w->box({s.epoch,x.id},x.center,x.half,0,true,.7f))return false;
        for(auto& x:s.bodies){
            bool ok=x.kind==PredictionBody::Pawn?w->capsule(x.key,x.pose.p,x.hx,x.hz,x.mass):
                x.kind==PredictionBody::Circle?w->circle(x.key,x.pose.p,x.hx,x.mass):w->box(x.key,x.pose.p,{x.hx,x.hz},x.mass,true,.25f);
            if(!ok||!w->initialMotion(x.key,x.pose.v,x.pose.angle,x.pose.omega))return false;
            if(x.kind==PredictionBody::Pawn&&(!w->setPawn(x.key)||!w->seedJumpHeld(x.key,x.applied.jump>0)))return false;
        }
        if(!w->capture())return false;
        world=std::move(w);geometry=g;base=s.frame;history.clear();history.push_back(s);cold=true;++stats.rebuilds;measure();return true;
    }
public:
    const PredictionMetrics& metrics()const{return stats;}
    bool ready()const{return world&&world->healthy()&&!history.empty();}
    uint64_t frame()const{return ready()?history.back().frame:0;}
    void reset(){clearCache();authorityEpoch=authorityFrame=authorityRevision=authorityGeometry=0;authorityOwn={};authorityNativeOrigin=-1;}
    // A changed/missing history state requires a trusted authority correction,
    // never a fabricated local seed. Old membership/geometry is not replayed
    // using the latest geometry. A fresh epoch is allowed only from authority.
    PredictionAlign align(const PredictionSeed& s,const PredictionGeometry& g,SeedOrigin source){
        if(!valid(s,g))return reject();
        if(s.epoch<authorityEpoch||
           (s.epoch==authorityEpoch&&(s.own!=authorityOwn||s.nativeOrigin!=authorityNativeOrigin||
             s.revision<authorityRevision||s.geometryRevision<authorityGeometry)))return reject();
        if(ready()){
            const auto& latest=history.back();
            if(s.epoch<latest.epoch)return reject();
            if(s.epoch==latest.epoch){
                if(s.own!=latest.own||s.nativeOrigin!=latest.nativeOrigin||s.revision<latest.revision||
                   s.geometryRevision<latest.geometryRevision)return reject();
                // Same revision cannot silently reinterpret geometry or topology.
                if(s.revision==latest.revision&&(!sameTopology(s,latest)||!eq(g,geometry)))return reject();
                // A real membership change can arrive at an authority frame earlier than
                // the predicted head, but cannot predate the current authority baseline.
                if(s.revision>latest.revision&&s.frame<base)return reject();
                auto it=std::find_if(history.begin(),history.end(),[&](const auto& h){return h.frame==s.frame&&samePhysical(s,h);});
                if(it!=history.end()){
                    if(s.frame==latest.frame){
                        if(source==SeedOrigin::AuthorityCorrection)acceptedAuthority(s);
                        return PredictionAlign::Reused;
                    }
                    if(s.frame<base||!world->restore(s.frame-base)){clearCache();return reject();}
                    const size_t keep=size_t(std::distance(history.begin(),it))+1;
                    while(history.size()>keep)history.pop_back();
                    cold=world->tick()==0;++stats.restores;measure();
                    if(source==SeedOrigin::AuthorityCorrection)acceptedAuthority(s);
                    return PredictionAlign::Restored;
                }
            }
        }
        if(source!=SeedOrigin::AuthorityCorrection)return reject();
        // A previously cached exact state may be replayed above; an unknown
        // old authority packet must not replace a more recently accepted base.
        if(s.epoch==authorityEpoch&&s.frame<authorityFrame)return reject();
        if(!rebuild(s,g))return reject();
        acceptedAuthority(s);
        return PredictionAlign::Reseeded;
    }
    // Consume previous pending local command and bounded last remote command.
    // Caller computes next local AST intent from completed pose/support. Pending
    // does not change the cached physical state; changing it on replay is legal.
    bool step(const PredictionSeed& prior,PredictionSeed& out,ContactView& ownGround){
        if(!ready()||!samePhysical(prior,history.back())||!validInput(prior.pending,prior.own)||
           prior.frame>=uint64_t(std::numeric_limits<int32_t>::max())-uint64_t(prior.nativeOrigin))return false;
        PredictionSeed next=prior;++next.frame;
        next.pending={prior.own,0,0,false};
        std::vector<Command> cmds;cmds.reserve(prior.bodies.size()*2);
        for(auto& b:next.bodies)if(b.kind==PredictionBody::Pawn){
            Input input{b.key,0,0,false};
            if(b.key==prior.own){input=prior.pending;b.lastCommand=next.frame;}
            else if(b.lastCommand&&next.frame-b.lastCommand<=RemoteHoldTicks){
                input.targetX=b.applied.targetX;input.active=b.applied.active; // never repeat remote jump
            }
            b.applied=input;
            cmds.push_back({Command::Drive,b.key,input.targetX,{},{},input.active});
            cmds.push_back({Command::Jump,b.key,input.jump});
        }
        if(!world->step(world->tick()+1,cmds,nullptr,nullptr,cold)||!world->capture()){clearCache();return false;}
        cold=false;
        for(auto& b:next.bodies)b.pose=world->pose(b.key);
        if(!valid(next,geometry)){clearCache();return false;}
        ownGround=world->ground(prior.own);
        history.push_back(next);
        while(history.size()>MaxFrames||history.front().frame<base+world->oldestFrame())history.pop_front();
        // Predictor never dispatches irreversible gameplay events. Prune only
        // frames outside its local restore window; authority owns confirmation.
        world->confirm(world->oldestFrame());
        ++stats.steps;measure();out=std::move(next);return true;
    }
};
}
