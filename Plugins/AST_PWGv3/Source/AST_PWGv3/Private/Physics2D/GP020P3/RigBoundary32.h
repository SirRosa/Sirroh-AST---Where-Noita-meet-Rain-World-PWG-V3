// Portable P3 same-world transaction for one tracked rig, another capsule
// remains active. Existing common World/Session/Coordinator, no second solver.
// Not yet wired to UE ownership, wire schema or runtime lifecycle.
#pragma once
#include "RigPlan32.h"
#include "ActiveRig32.h"
#include "SupportRig32.h"
#include "../GP020D32/Coordinator32.h"

namespace d32::p3 {
// Read-only, authority-provided canonical occupancy. Native chain manifolds
// alone cannot reject a body fully inside solid material. Unknown terrain
// still fails closed, and no new solver or second Material Field is created.
class TerrainClearance {
public:
    virtual ~TerrainClearance()=default;
    virtual bool owns(const World& world,Key key)const=0;
    virtual bool clearAabb(const World& world,const Stamp& stamp,XZ center,XZ half)const=0;
};
class RigBoundary {
    Coordinator& clock;
    Session& session;
    World& w;
    State state;
    const TerrainClearance* terrain=nullptr; // owner guarantees lifetime, same thread
    State observed()const{auto s=state;s.stamp.tick=w.frame;s.stamp.revision=w.revision;s.high=w.high;return s;}
    bool ready()const{
        if(!clock.healthy()||!clock.departures.empty()||w.history.empty()||w.history.back().frame!=w.frame||
           w.history.back().revision!=w.revision||session.confirmed!=w.confirmed)return false;
        if(state.owner==Owner::Capsule)return w.intentFor(state.capsule)&&w.bindingValid(state.capsule)&&
            std::find(session.players.begin(),session.players.end(),state.capsule)!=session.players.end();
        for(auto k:bodyKeys(state))if(!w.bindingValid(k)||w.intentFor(k))return false;
        for(auto k:jointKeys(state))if(!w.bindingValid(k))return false;
        return !session.players.empty();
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
    bool publish(State s,std::vector<Key> caps,Key retired,std::vector<Event>& events){
        auto e=snapshot();if(!e)return false;
        std::vector<Event> out;
        for(auto x:w.pending)if(x.frame>w.confirmed&&x.frame<=w.frame)out.push_back(x);
        std::sort(out.begin(),out.end());out.erase(std::unique(out.begin(),out.end()),out.end());
        std::erase_if(e->pending,[&](auto x){return x.frame<=w.frame;});
        std::deque<World::Entry> hist;hist.push_back(std::move(*e));
        auto bytes=hist.front().bytes();if(bytes>w.limit)return false;
        std::sort(caps.begin(),caps.end(),[](auto a,auto b){return a.id<b.id;});
        // All allocations complete; old history invalidated at actual topology
        // barrier, not a time advance. Confirm only on successful transition.
        std::erase_if(w.pending,[&](auto x){return x.frame<=w.frame;});
        w.confirmed=w.frame;w.history.swap(hist);w.bytes=bytes;
        session.confirmed=w.frame;session.journal.clear();session.players.swap(caps);
        if(retired!=Key{})clock.discard(retired);
        clock.used.clear();s.high=w.high;s.stamp.tick=w.frame;s.stamp.revision=w.revision;state=s;events.swap(out);
        return true;
    }
    static bool has(const std::vector<Key>& keys,Key k){return std::find(keys.begin(),keys.end(),k)!=keys.end();}
    bool foreign(const std::vector<Key>& bodies,const std::vector<Key>& joints)const{
        for(auto& r:w.records)if(B2_IS_NON_NULL(r.joint)&&(has(bodies,r.a)||has(bodies,r.b))&&!has(joints,r.key))return true;
        return false;
    }
    template<class Test> bool clear(const std::vector<Key>& ignore,Test test)const{
        for(auto& r:w.records){
            if(B2_IS_NULL(r.body)||has(ignore,r.key))continue;
            if(!b2Body_IsValid(r.body)||!b2Shape_IsValid(r.shape))return false;
            if(!b2Shape_GetFilter(r.shape).maskBits)continue;
            if(b2Shape_GetType(r.shape)==b2_chainSegmentShape){
                if(!terrain||!terrain->owns(w,r.key))return false;
                continue; // already checked canonical solid occupancy for this candidate
            }
            auto m=test(r.shape,b2Body_GetTransform(r.body));if(!m)return false;
            for(int i=0;i<m->pointCount;++i)if(m->points[i].separation<-.005f)return false;
        }
        return true;
    }
    bool boxClear(const Part& p,Key old)const{
        if(terrain){
            const float c=std::abs(std::cos(p.pose.angle)),z=std::abs(std::sin(p.pose.angle));
            XZ half{p.half.x*c+p.half.z*z,p.half.x*z+p.half.z*c};
            if(!terrain->clearAabb(w,observed().stamp,p.pose.p,half))return false;
        }
        auto h=meters(p.half);auto box=b2MakeBox(h.x,h.y);
        b2Transform x{meters(p.pose.p),b2MakeRot(p.pose.angle)};
        return clear({old},[&](b2ShapeId s,b2Transform y)->std::optional<b2LocalManifold>{
            switch(b2Shape_GetType(s)){
            case b2_polygonShape:{auto g=b2Shape_GetPolygon(s);return b2CollidePolygons(&g,&box,b2InvMulTransforms(y,x));}
            case b2_circleShape:{auto g=b2Shape_GetCircle(s);return b2CollidePolygonAndCircle(&box,&g,b2InvMulTransforms(x,y));}
            case b2_capsuleShape:{auto g=b2Shape_GetCapsule(s);return b2CollidePolygonAndCapsule(&box,&g,b2InvMulTransforms(x,y));}
            case b2_segmentShape:{auto g=b2Shape_GetSegment(s);return b2CollideSegmentAndPolygon(&g,&box,b2InvMulTransforms(y,x));}
            default:return {}; // unknown terrain chain not silently accepted
            }
        });
    }
    bool capsuleClear(const State& s,XZ center)const{
        if(terrain&&!terrain->clearAabb(w,s.stamp,center,{s.radius,s.halfHeight}))return false;
        float r=s.radius*.01f,h=(s.halfHeight-s.radius)*.01f;
        b2Capsule cap{{0,-h},{0,h},r};b2Transform x{meters(center),b2MakeRot(0)};
        return clear(bodyKeys(s),[&](b2ShapeId sh,b2Transform y)->std::optional<b2LocalManifold>{
            switch(b2Shape_GetType(sh)){
            case b2_polygonShape:{auto g=b2Shape_GetPolygon(sh);return b2CollidePolygonAndCapsule(&g,&cap,b2InvMulTransforms(y,x));}
            case b2_circleShape:{auto g=b2Shape_GetCircle(sh);return b2CollideCapsuleAndCircle(&cap,&g,b2InvMulTransforms(x,y));}
            case b2_capsuleShape:{auto g=b2Shape_GetCapsule(sh);return b2CollideCapsules(&g,&cap,b2InvMulTransforms(y,x));}
            case b2_segmentShape:{auto g=b2Shape_GetSegment(sh);return b2CollideSegmentAndCapsule(&g,&cap,b2InvMulTransforms(y,x));}
            default:return {};
            }
        });
    }
public:
    // Only an already validated authority registry may provide identity.
    RigBoundary(Coordinator& c,uint64_t player,uint64_t generation,Key capsule,const TerrainClearance* provider=nullptr):
        clock(c),session(c.session),w(c.session.world),terrain(provider){
        auto* record=w.find(capsule);
        if(!record||!w.intentFor(capsule)||!b2Shape_IsValid(record->shape)||b2Shape_GetType(record->shape)!=b2_capsuleShape)
            throw std::invalid_argument("rig member");
        auto cap=b2Shape_GetCapsule(record->shape);
        if(std::abs(cap.center1.x)>.0001f||std::abs(cap.center2.x)>.0001f||std::abs(cap.center1.y+cap.center2.y)>.0001f)
            throw std::invalid_argument("capsule centered");
        state={{w.epoch,w.frame,w.revision,player,generation,0},Owner::Capsule,capsule,{},{},w.high,cap.radius*100,
            (std::abs(cap.center1.y)+cap.radius)*100,b2Body_GetMass(record->body)};
        if(!validState(state)||!ready())throw std::invalid_argument("rig registry");
    }
    std::optional<State> member()const{return ready()?std::optional<State>(observed()):std::nullopt;}
    std::optional<std::array<Part,3>> actual()const{
        auto s=member();if(!s||s->owner!=Owner::Rig||supportRig(*s))return {};
        std::array<Part,3> out{};
        for(size_t i=0;i<3;++i){auto* r=w.find(s->links[i]);if(!r||!b2Body_IsValid(r->body)||!b2Shape_IsValid(r->shape)||b2Shape_GetType(r->shape)!=b2_polygonShape)return {};
            out[i]={r->key,w.pose(r->key),{},b2Body_GetMass(r->body),b2Body_GetRotationalInertia(r->body)};}
        return out;
    }
    std::optional<std::array<Part,5>> actualSupport()const{
        auto s=member();if(!s||s->owner!=Owner::Rig||!supportRig(*s))return {};
        const auto keys=bodyKeys(*s);std::array<Part,5> out{};
        for(size_t i=0;i<5;++i){auto* r=w.find(keys[i]);if(!r||!b2Body_IsValid(r->body)||!b2Shape_IsValid(r->shape)||b2Shape_GetType(r->shape)!=b2_polygonShape)return {};
            out[i]={r->key,w.pose(r->key),{},b2Body_GetMass(r->body),b2Body_GetRotationalInertia(r->body)};}
        return out;
    }
    // Same transaction/ownership, with all additional mass-bearing bodies
    // created at entry, all shapes collidable except native adjacent joint rule.
    bool enterSupportRig(const Stamp& expected,bool authority,std::vector<Event>& events,bool injectFailure=false){
        auto s=member();if(!s||s->owner!=Owner::Capsule||session.players.size()<2||w.records.size()+8>World::maxRecords||
            w.revision>UINT64_MAX-10||foreign({s->capsule},{}))return false;
        auto p=enterSupport(*s,expected,authority,w.pose(s->capsule));if(!p)return false;
        for(auto& b:p->parts)if(!boxClear(b,s->capsule))return false;
        auto before=snapshot();if(!before)return false;
        auto caps=session.players;std::erase(caps,s->capsule);
        try{
            if(!w.remove(s->capsule))return rollback(*before);
            for(size_t i=0;i<5;++i){auto& b=p->parts[i];
                if(!w.createBox(b.key,b.pose.p,b.half,b.mass,false,i==3?.85f:i==4?.55f:.35f))return rollback(*before);
                auto id=w.nativeBody(b.key);if(!b2Body_IsValid(id))return rollback(*before);b2Body_SetLinearVelocity(id,meters(b.pose.v));}
            if(injectFailure)return rollback(*before);
            for(size_t i=0;i<4;++i){auto& h=p->hinges[i];auto d=b2DefaultRevoluteJointDef();d.base.bodyIdA=w.nativeBody(h.a);d.base.bodyIdB=w.nativeBody(h.b);
                d.base.localFrameA.p=meters(h.localA);d.base.localFrameB.p=meters(h.localB);
                d.enableLimit=true;d.lowerAngle=-supportLimits[i];d.upperAngle=supportLimits[i];
                auto j=b2CreateRevoluteJoint(w.w,&d);if(!b2Joint_IsValid(j))return rollback(*before);
                w.add({h.key,b2_nullBodyId,b2_nullShapeId,j,h.a,h.b});}
            if(w.valid(s->capsule))return rollback(*before);
            for(auto k:bodyKeys(p->after))if(!w.bindingValid(k))return rollback(*before);
            for(auto k:jointKeys(p->after))if(!w.bindingValid(k)||w.jointErrorCm(k)>.05f)return rollback(*before);
            if(!publish(p->after,std::move(caps),s->capsule,events))return rollback(*before);
            return true;
        }catch(...){return rollback(*before);}
    }
    // Injection is portable verification only, never a network option.
    bool enterRig(const Stamp& expected,bool authority,std::vector<Event>& events,bool injectFailure=false,EntryProfile profile=EntryProfile::LegacyFixture){
        auto s=member();if(!s||s->owner!=Owner::Capsule||session.players.size()<2||w.records.size()+4>World::maxRecords||
            w.revision>UINT64_MAX-6||foreign({s->capsule},{}))return false;
        auto p=enter(*s,expected,authority,w.pose(s->capsule),profile);if(!p)return false;
        for(auto& b:p->parts)if(!boxClear(b,s->capsule))return false;
        auto before=snapshot();if(!before)return false;
        auto caps=session.players;std::erase(caps,s->capsule);
        try{
            if(!w.remove(s->capsule)||injectFailure)return rollback(*before);
            for(auto& b:p->parts){if(!w.createBox(b.key,b.pose.p,b.half,b.mass,false,.35f))return rollback(*before);
                auto id=w.nativeBody(b.key);if(!b2Body_IsValid(id))return rollback(*before);b2Body_SetLinearVelocity(id,meters(b.pose.v));}
            for(auto& h:p->hinges){auto d=b2DefaultRevoluteJointDef();d.base.bodyIdA=w.nativeBody(h.a);d.base.bodyIdB=w.nativeBody(h.b);
                d.base.localFrameA.p=meters(h.localA);d.base.localFrameB.p=meters(h.localB);
                if(profile==EntryProfile::StandingFixture||profile==EntryProfile::GetUpFixture){
                    const float limit=profile==EntryProfile::GetUpFixture?getUpJointLimit:1.1f;
                    d.enableLimit=true;d.lowerAngle=-limit;d.upperAngle=limit;
                }
                auto j=b2CreateRevoluteJoint(w.w,&d);if(!b2Joint_IsValid(j))return rollback(*before);
                w.add({h.key,b2_nullBodyId,b2_nullShapeId,j,h.a,h.b});}
            if(w.valid(s->capsule))return rollback(*before);
            for(auto k:p->after.links)if(!w.bindingValid(k))return rollback(*before);
            for(auto k:p->after.joints)if(!w.bindingValid(k)||w.jointErrorCm(k)>.05f)return rollback(*before);
            if(!publish(p->after,std::move(caps),s->capsule,events))return rollback(*before);
            return true;
        }catch(...){return rollback(*before);}
    }
    // Authority-only active tick through the EXISTING coordinator. The
    // commands are not in Frame/Wire yet: confirm and rebase history at each
    // successful active tick; replay cannot cross it. Explicitly refuse
    // unconfirmed preceding frames rather than silently confirming speculation.
    bool advanceActive(const ActiveCommand& cmd,bool authority,std::vector<Event>& events,
                       ActiveSample& sample,std::vector<PairSample>* probes=nullptr){
        auto s=member();auto parts=actual();
        if(!authority||!s||!parts||s->owner!=Owner::Rig||cmd.completed!=s->stamp||
           session.confirmed!=w.frame||w.confirmed!=w.frame||
           w.frame==UINT64_MAX||foreign({s->links[0],s->links[1],s->links[2]},{s->joints[0],s->joints[1]}))return false;
        std::array<b2BodyId,3> ids{};std::array<double,3> inertia{},omega{},original{};
        for(size_t i=0;i<3;++i){
            ids[i]=w.nativeBody(s->links[i]);
            const auto& p=(*parts)[i];
            if(!b2Body_IsValid(ids[i])||b2Body_GetType(ids[i])!=b2_dynamicBody||
               b2Body_GetMotionLocks(ids[i]).angularZ||!validPose(p.pose)||
               !std::isfinite(p.inertia)||p.inertia<=0)return false;
            inertia[i]=p.inertia;original[i]=omega[i]=p.pose.omega;
        }
        ActiveSample next{};
        if(cmd.envelope!=DriveEnvelope::Animation&&cmd.envelope!=DriveEnvelope::GetUp)return false;
        const float expectedLimit=cmd.envelope==DriveEnvelope::GetUp?getUpJointLimit:1.1f;
        // Preflight both joints before touching either. Fixed stable key order;
        // the middle body's velocity after pair 0 is included in pair 1 budget.
        for(size_t i=0;i<2;++i){
            auto* rec=w.find(s->joints[i]);
            if(!rec||rec->a!=s->links[i]||rec->b!=s->links[i+1]||
               !b2Joint_IsValid(rec->joint)||b2Joint_GetType(rec->joint)!=b2_revoluteJoint||
               b2RevoluteJoint_IsMotorEnabled(rec->joint)||b2RevoluteJoint_IsSpringEnabled(rec->joint)||
               !b2RevoluteJoint_IsLimitEnabled(rec->joint)||
               std::abs(b2RevoluteJoint_GetLowerLimit(rec->joint)+expectedLimit)>.0001f||
               std::abs(b2RevoluteJoint_GetUpperLimit(rec->joint)-expectedLimit)>.0001f)return false;
            // Deliberately only the opt-in limited fixture. Current authority
            // receipt rejects limited joints, so active state cannot escape
            // through the existing passive schema with missing command history.
            const auto rel=std::remainder((*parts)[i+1].pose.angle-(*parts)[i].pose.angle,6.283185307179586f);
            auto q=planImpulse(cmd.targets[i],rel,omega[i+1]-omega[i],1/inertia[i]+1/inertia[i+1],cmd.envelope);
            if(!q)return false;
            next.impulses[i]=q->impulse;next.torques[i]=float(q->impulse/activeDt);next.workBounds[i]=q->workBound;
            omega[i]-=q->impulse/inertia[i];omega[i+1]+=q->impulse/inertia[i+1];
        }
        // No normal failure after native mutation may be presented as a
        // successful transaction. Unexpected step/capture error poisons domain;
        // production integration must journal commands and stage failure recovery.
        try{
            for(size_t i=0;i<2;++i){
                const float j=next.impulses[i];
                if(j!=0){b2Body_ApplyAngularImpulse(ids[i],-j,true);b2Body_ApplyAngularImpulse(ids[i+1],j,true);}
            }
            double reaction=0;
            for(size_t i=0;i<3;++i)reaction+=inertia[i]*(b2Body_GetAngularVelocity(ids[i])-original[i]);
            next.reactionError=float(std::abs(reaction));
            if(!clock.advance(clock.nextNative(),events,nullptr,probes)){
                w.poisoned=true;session.failed=true;return false;
            }
            auto confirmed=session.confirm(w.frame);
            while(w.history.size()>1){w.bytes-=w.history.front().bytes();w.history.pop_front();}
            // Existing capture has the actual post-step image. Remove
            // confirmed events from the retained entry without replacing its image.
            std::erase_if(w.history.back().pending,[&](auto e){return e.frame<=w.frame;});
            session.journal.clear();
            events.swap(confirmed);sample=next;return true;
        }catch(...){w.poisoned=true;session.failed=true;return false;}
    }
    // All four internal actuators planned before native mutation. Pairs
    // ordered by stable joint key; shared angular velocities updated in plan.
    // Same authority-only history barrier as the three-link fixture.
    bool advanceSupport(const SupportCommand& cmd,bool authority,std::vector<Event>& events,SupportSample& sample,std::vector<PairSample>* probes=nullptr){
        auto s=member();auto parts=actualSupport();
        if(!authority||!s||!parts||cmd.completed!=s->stamp||session.confirmed!=w.frame||w.confirmed!=w.frame||
           w.frame==UINT64_MAX||foreign(bodyKeys(*s),jointKeys(*s)))return false;
        const auto keys=bodyKeys(*s),joints=jointKeys(*s);
        std::array<b2BodyId,5> ids{};std::array<double,5> inertia{},omega{},original{};
        for(size_t i=0;i<5;++i){ids[i]=w.nativeBody(keys[i]);const auto& p=(*parts)[i];
            if(!b2Body_IsValid(ids[i])||b2Body_GetType(ids[i])!=b2_dynamicBody||b2Body_GetMotionLocks(ids[i]).angularZ||
               !validPose(p.pose)||!std::isfinite(p.inertia)||p.inertia<=0)return false;
            inertia[i]=p.inertia;original[i]=omega[i]=p.pose.omega;}
        SupportSample next{};std::array<float,4> impulses{};
        // Read actual last completed native manifold. No caller-supplied
        // contact data or artificial reaction. Only the canonical static
        // floor scope is admitted here, so no unmodelled dynamic base.
        if(cmd.contactBalance){
            auto ms=supportMassState(*s,*parts);if(!ms)return false;
            const auto foot=ids[3];auto* ankle=w.find(joints[2]);
            if(!ankle||!b2Joint_IsValid(ankle->joint))return false;
            const auto pivot=b2Body_GetWorldPoint(foot,b2Joint_GetLocalFrameA(ankle->joint).p);
            const auto support=w.ground(keys[3]);
            if(terrain&&support.support!=Key{}&&terrain->owns(w,support.support)&&support.nz>=.95f&&support.normalImpulse>0){
                int count=b2Body_GetContactCapacity(foot);std::vector<b2ContactData> contacts(count);
                if(count)contacts.resize(b2Body_GetContactData(foot,contacts.data(),count));
                float lo=std::numeric_limits<float>::infinity(),hi=-lo,total=0,weighted=0;
                for(auto& c:contacts){
                    const bool a=B2_ID_EQUALS(b2Shape_GetBody(c.shapeIdA),foot);
                    const auto other=b2Shape_GetBody(a?c.shapeIdB:c.shapeIdA);
                    const auto* record=static_cast<const Record*>(b2Body_GetUserData(other));
                    const auto normal=a?b2Neg(c.manifold.normal):c.manifold.normal;
                    if(!record||!terrain->owns(w,record->key)||b2Body_GetType(other)!=b2_staticBody||normal.y<.95f)continue;
                    for(int i=0;i<c.manifold.pointCount;++i){
                        const auto pt=c.manifold.points[i];
                        if(pt.separation>.005f||pt.totalNormalImpulse<=0)continue;
                        const float x=b2OffsetPos(b2Body_GetWorldCenter(other),a?pt.anchorB:pt.anchorA).x-pivot.x;
                        lo=std::min(lo,x);hi=std::max(hi,x);total+=pt.totalNormalImpulse;weighted+=x*pt.totalNormalImpulse;
                    }
                }
                if(total>0&&std::abs((*parts)[3].pose.angle)<.25f){
                    // Center/velocity of the mass above the ankle, excluding
                    // the physical foot. Actual arm motion contributes.
                    const float mass=float(ms->mass)-(*parts)[3].mass;
                    const float x=(ms->center.x*float(ms->mass)-(*parts)[3].mass*(*parts)[3].pose.p.x)/mass;
                    const float z=(ms->center.z*float(ms->mass)-(*parts)[3].mass*(*parts)[3].pose.p.z)/mass;
                    const float vx=(ms->velocity.x*float(ms->mass)-(*parts)[3].mass*(*parts)[3].pose.v.x)/mass;
                    auto q=planBalance({mass,z*.01f-pivot.y,x*.01f-pivot.x,(vx-support.pointVelocity.x)*.01f,lo,hi,weighted/total,9.81f});
                    if(q){next.balanceLoaded=true;next.requestedAnkleNm=q->torque;next.actualCopM=weighted/total;
                        next.desiredCopM=q->desiredCopM;next.contactMinM=lo;next.contactMaxM=hi;}
                }
            }
        }
        for(size_t i=0;i<4;++i){auto a=supportPairs[i][0],b=supportPairs[i][1];auto* rec=w.find(joints[i]);
            if(!rec||rec->a!=keys[a]||rec->b!=keys[b]||!b2Joint_IsValid(rec->joint)||b2Joint_GetType(rec->joint)!=b2_revoluteJoint||
               b2RevoluteJoint_IsMotorEnabled(rec->joint)||b2RevoluteJoint_IsSpringEnabled(rec->joint)||!b2RevoluteJoint_IsLimitEnabled(rec->joint)||
               std::abs(b2RevoluteJoint_GetLowerLimit(rec->joint)+supportLimits[i])>.0001f||
               std::abs(b2RevoluteJoint_GetUpperLimit(rec->joint)-supportLimits[i])>.0001f||
               std::abs(cmd.targets[i].angle)>supportLimits[i]-.10f)return false;
            const auto rel=std::remainder((*parts)[b].pose.angle-(*parts)[a].pose.angle,6.283185307179586f);
            auto q=planImpulse(cmd.targets[i],rel,omega[b]-omega[a],1/inertia[a]+1/inertia[b],DriveEnvelope::GetUp);
            if(!q)return false;
            if(cmd.contactBalance&&i==2){
                // If support is lost, the contact controller contributes
                // zero torque; ordinary explicitly bounded pose action
                // remains available on other pairs.
                q=boundedAnkleImpulse(next.balanceLoaded?next.requestedAnkleNm:0,omega[b]-omega[a],1/inertia[a]+1/inertia[b]);
                if(!q)return false;
            }
            impulses[i]=q->impulse;next.torques[i]=float(q->impulse/activeDt);next.workBounds[i]=q->workBound;
            omega[a]-=q->impulse/inertia[a];omega[b]+=q->impulse/inertia[b];
        }
        try{
            for(size_t i=0;i<4;++i){auto a=supportPairs[i][0],b=supportPairs[i][1];const float j=impulses[i];
                if(j!=0){b2Body_ApplyAngularImpulse(ids[a],-j,true);b2Body_ApplyAngularImpulse(ids[b],j,true);}}
            double reaction=0;for(size_t i=0;i<5;++i)reaction+=inertia[i]*(b2Body_GetAngularVelocity(ids[i])-original[i]);
            next.reactionError=float(std::abs(reaction));
            if(!clock.advance(clock.nextNative(),events,nullptr,probes)){w.poisoned=true;session.failed=true;return false;}
            auto confirmed=session.confirm(w.frame);
            while(w.history.size()>1){w.bytes-=w.history.front().bytes();w.history.pop_front();}
            std::erase_if(w.history.back().pending,[&](auto e){return e.frame<=w.frame;});session.journal.clear();
            events.swap(confirmed);sample=next;return true;
        }catch(...){w.poisoned=true;session.failed=true;return false;}
    }
    bool recoverCapsule(const Stamp& expected,bool authority,double maxL,std::vector<Event>& events,bool injectFailure=false){
        auto s=member();if(!s||s->owner!=Owner::Rig||session.players.size()>=8||
           w.revision>UINT64_MAX-(supportRig(*s)?10:6)||foreign(bodyKeys(*s),jointKeys(*s)))return false;
        std::optional<RecoveryPlan> p;
        if(supportRig(*s)){
            auto parts=actualSupport();if(!parts)return false;
            auto floor=w.ground(s->supportLinks[0]);const auto keys=bodyKeys(*s);
            if(floor.support==Key{}||has(keys,floor.support)||floor.nz<.7f||floor.normalImpulse<=0)return false;
            p=recoverSupport(*s,expected,authority,*parts,maxL,[&](const Stamp& stamp,XZ center,float,float,const auto& ignore){
                return stamp==s->stamp&&ignore==keys&&capsuleClear(*s,center);});
        }else{
            auto parts=actual();if(!parts)return false;
            p=recover(*s,expected,authority,*parts,maxL,[&](const Stamp& stamp,XZ center,float,float,const auto& ignore){
                return stamp==s->stamp&&ignore==s->links&&capsuleClear(*s,center);});
        }
        if(!p)return false;
        auto before=snapshot();if(!before)return false;
        auto caps=session.players;caps.push_back(p->after.capsule);
        try{
            for(auto k:jointKeys(*s))if(!w.remove(k))return rollback(*before);
            for(auto k:bodyKeys(*s))if(!w.remove(k))return rollback(*before);
            if(injectFailure)return rollback(*before);
            auto k=p->after.capsule;
            if(!w.createCapsule(k,p->capsulePose.p,s->radius,s->halfHeight,s->mass)||!w.attachPawn(k))return rollback(*before);
            b2Body_SetLinearVelocity(w.nativeBody(k),meters(p->capsulePose.v));
            if(!w.bindingValid(k))return rollback(*before);
            for(auto old:bodyKeys(*s))if(w.valid(old))return rollback(*before);
            for(auto old:jointKeys(*s))if(w.valid(old))return rollback(*before);
            if(!publish(p->after,std::move(caps),{},events))return rollback(*before);
            return true;
        }catch(...){return rollback(*before);}
    }
};
}
