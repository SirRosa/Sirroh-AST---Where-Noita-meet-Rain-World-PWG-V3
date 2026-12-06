// Designed 23/22 owner; mixed two-member domain requires explicit external lease.
// Same World, Session and Coordinator. Requires an external sole-owner lease
// and authoritative terrain/clearance provider; no permissive default.
#pragma once
#include "RigPolicy32.h"
#include "RigDesignedTerrain32.h"
#include "RigDesignedPlanar32.h"
#include "RigBoundary32.h"

namespace d32::p3 {
class DesignedRigBoundary final {
public:
    using Plan=designedSP::Plan;
    using Vec=designedSP::Vec;
    // The UE adapter must implement this at the existing safe authority tick.
    // prepare is read-only; commit is nonthrowing, false leaves old owner
    // unchanged. There are no fallible native operations after commit.
    class Lease {
    public:
        virtual ~Lease()=default;
        virtual bool allowsAtomicHistoryCut(const Stamp&,Key)const noexcept{return false;}
        // The native MP owner must prove an already-confirmed structural
        // barrier and exact admitted roster. No existing SP lease grants this.
        virtual bool allowsMixedMembers(const Stamp&,Key,const std::vector<Key>&)const noexcept{return false;}
        virtual bool prepare(const Stamp&,Key,bool toRig)const noexcept=0;
        virtual bool commit(const Stamp&,Key,bool toRig)noexcept=0;
    };
    struct Action73 {
        bool applied=false;double impulse=0,work=0,residual=0,beforeAngle=0,afterAngle=0,relativeSpeed=0;
    };
    struct Receipt {
        const char* gap="NOT_RUN";int index=-1,bodies=0,joints=0;
        bool committed=false,restored=false,fatal=false;
        double mass=0;Vec momentum{};double angular=0;
    };
private:
    Coordinator& clock;Session& session;World& w;
    Lease& lease;const TerrainClearance& terrain;
    State capsule;
    std::array<Key,23> links{};std::array<Key,22> joints{};
    std::vector<Key> terrainKeys,memberRoster;
    b2Filter originalFilter{},rigFilter{};
    DesignedTerrainRoute contactRoute{};
    Intent originalIntent{};
    bool occupied=false,supported=false;
    std::array<Vec,23> standingOffsets{};
    double standingZ=0;
    std::optional<double> getupX;
    static constexpr double maxRecoveryL=1.0; // authored passive recovery budget kg m²/s
    static bool eq(b2Vec2 a,b2Vec2 b){return a.x==b.x&&a.y==b.y;}
    static bool eq(b2Filter a,b2Filter b){return a.categoryBits==b.categoryBits&&a.maskBits==b.maskBits&&a.groupIndex==b.groupIndex;}
    static bool samePoints(const b2Vec2* a,const b2Vec2* b,int n){
        for(int i=0;i<n;++i){int found=0;for(int j=0;j<n;++j)found+=eq(a[i],b[j]);if(found!=1)return false;}return true;
    }
    static bool finite2(b2Vec2 p){return std::isfinite(p.x)&&std::isfinite(p.y);}
    static b2Vec2 native(Vec p){return {float(p.x),float(p.z)};}
    Stamp stamp()const{auto s=capsule.stamp;s.tick=w.frame;s.revision=w.revision;return s;}
    bool sameCapsules(bool rigActive)const{
        if(memberRoster.empty()||memberRoster.size()>2||
           std::count(memberRoster.begin(),memberRoster.end(),capsule.capsule)!=1||
           (memberRoster.size()==2&&!lease.allowsMixedMembers(stamp(),capsule.capsule,memberRoster)))return false;
        const size_t count=memberRoster.size()-(rigActive?1:0);
        if(session.players.size()!=count||w.intents.size()!=count)return false;
        size_t i=0;
        for(auto k:memberRoster){
            if(rigActive&&k==capsule.capsule)continue;
            if(session.players[i++]!=k||!w.detachedPawnForRetirement(k)||
               !b2Body_IsEnabled(w.nativeBody(k)))return false;
        }
        return true;
    }
    bool stable(bool bEntryHistoryCut=false)const{
        // A one-pawn SP history cut must not confirm another member's
        // pending history. Mixed entry requires current confirmation.
        if(memberRoster.size()!=1)bEntryHistoryCut=false;
        if(!clock.healthy()||clock.nativeOwnerClaimed||clock.peerOwnerClaimed_||clock.jointRuntimeClaimed_||
           clock.admissionPending()||!clock.departures.empty()||clock.attachedDeparture_||
           w.history.empty()||w.history.back().frame!=w.frame||w.history.back().revision!=w.revision||
           session.confirmed!=w.confirmed||session.confirmed>w.frame||
           (session.confirmed!=w.frame&&(!bEntryHistoryCut||occupied)))return false;
        if(!occupied)return !session.rigOccupation_&&sameCapsules(false);
        const auto& c=session.rigOccupation_;
        if(!c||c->designedOwner!=this||c->owner||c->attachedOwner||!c->limited||
           c->player!=capsule.stamp.player||c->generation!=capsule.stamp.pawnGeneration||c->sequence!=capsule.stamp.sequence||
           !sameCapsules(true)||w.intentFor(capsule.capsule)||!w.bindingValid(capsule.capsule)||
           b2Body_IsEnabled(w.nativeBody(capsule.capsule)))return false;
        for(auto k:links){const auto* r=w.find(k);if(!r||!w.bindingValid(k)||!b2Body_IsEnabled(r->body)||!eq(b2Shape_GetFilter(r->shape),rigFilter))return false;}
        for(auto k:joints)if(!w.bindingValid(k))return false;
        return routeReadback(contactRoute,true);
    }
    std::optional<World::Entry> snapshot()const{
        const int n=b2World_GetSnapshot(w.w,nullptr,0);
        if(n<=0||size_t(n)+sizeof(World::Entry)>w.limit/2)return {};
        World::Entry e;e.epoch=w.epoch;e.frame=w.frame;e.revision=w.revision;e.high=w.high;
        e.records=w.records;e.intents=w.intents;e.pending=w.pending;e.image.resize(n);
        if(e.bytes()>w.limit/2||b2World_GetSnapshot(w.w,e.image.data(),n)!=n)return {};
        return e;
    }
    void poison(Receipt& r){w.poisoned=true;session.failed=true;r.fatal=true;r.gap="DESIGNED_ROLLBACK_FATAL";}
    void restore(World::Entry& e,uint64_t hash,Receipt& r,bool bEntryHistoryCut=false)noexcept{
        try{
            if(!b2World_RestoreFromSnapshot(w.w,e.image.data(),int(e.image.size())))throw std::runtime_error("restore");
            w.frame=e.frame;w.revision=e.revision;w.high=e.high;w.records.swap(e.records);
            w.intents.swap(e.intents);w.pending.swap(e.pending);w.rebind();w.poisoned=false;
            if(w.stateHash()!=hash||!stable(bEntryHistoryCut))throw std::runtime_error("restore identity");
            r.restored=true;
        }catch(...){poison(r);}
    }
    // Stage history/event allocations before handing over the external lease.
    struct Publication {std::deque<World::Entry> history;std::vector<Event> events;std::vector<Key> players;size_t bytes=0;};
    std::optional<Publication> preparePublish(bool toRig){
        auto e=snapshot();if(!e)return {};
        Publication p;
        for(auto x:w.pending)if(x.frame>w.confirmed&&x.frame<=w.frame)p.events.push_back(x);
        std::sort(p.events.begin(),p.events.end());p.events.erase(std::unique(p.events.begin(),p.events.end()),p.events.end());
        std::erase_if(e->pending,[&](auto x){return x.frame<=w.frame;});
        p.history.push_back(std::move(*e));p.bytes=p.history.front().bytes();
        if(p.bytes>w.limit)return {};
        p.players=session.players;
        if(toRig){if(std::erase(p.players,capsule.capsule)!=1)return {};}
        else{
            if(std::find(p.players.begin(),p.players.end(),capsule.capsule)!=p.players.end())return {};
            p.players.push_back(capsule.capsule);
            std::sort(p.players.begin(),p.players.end(),[](auto a,auto b){return a.id<b.id;});
            if(p.players!=memberRoster)return {};
        }
        return p;
    }
    void publish(Publication& p,bool toRig,std::vector<Event>& events)noexcept{
        std::erase_if(w.pending,[&](auto x){return x.frame<=w.frame;});
        w.confirmed=w.frame;w.history.swap(p.history);w.bytes=p.bytes;
        session.confirmed=w.frame;session.journal.clear();session.players.swap(p.players);
        // The structural cut invalidates only this pawn's old commands.
        // The other admitted capsule's immutable commands remain queued.
        if(memberRoster.size()==1)clock.inbox.clear();
        else{
            clock.discard(capsule.capsule);
            std::erase_if(clock.inbox,[](const auto& item){return item.second.empty();});
        }
        clock.used.clear();
        ++capsule.stamp.sequence;capsule.stamp.tick=w.frame;capsule.stamp.revision=w.revision;
        if(toRig){
            Session::StructuralOccupation c{};c.player=capsule.stamp.player;c.generation=capsule.stamp.pawnGeneration;
            c.sequence=capsule.stamp.sequence;c.limited=true;c.designedOwner=this;session.rigOccupation_=c;
        }else session.rigOccupation_.reset();
        occupied=toRig;events.swap(p.events);
    }
    bool isTerrain(Key k)const{return std::find(terrainKeys.begin(),terrainKeys.end(),k)!=terrainKeys.end();}
    bool isOwn(Key k)const{return k==capsule.capsule||std::find(links.begin(),links.end(),k)!=links.end();}
    // Actual captured keys and native shapes, never an assumed terrain bit.
    std::optional<DesignedTerrainRoute> contactGraph(const RigD32PolicySnapshot& source)const{
        for(auto k:terrainKeys)if(!terrain.owns(w,k))return {};
        return designTerrainRoute(source,terrainKeys);
    }
    bool routeReadback(const DesignedTerrainRoute& route,bool after)const{
        for(const auto& row:route.rows){
            const auto* rec=w.find(row.key);
            if(!rec||!b2Shape_IsValid(rec->shape)||!w.bindingValid(row.key)||
               !eq(b2Shape_GetFilter(rec->shape),after?row.after:row.before))return false;
        }
        return true;
    }
    bool applyRoute(const DesignedTerrainRoute& route,bool after){
        if(!routeReadback(route,!after))return false;
        for(const auto& row:route.rows)if(!eq(row.before,row.after)){
            if(!isTerrain(row.key))return false;
            const auto* rec=w.find(row.key);
            b2Shape_SetFilter(rec->shape,after?row.after:row.before);
        }
        return routeReadback(route,after);
    }
    struct Geometry {int count=0;float radius=0;std::array<b2Vec2,8> core{};b2Polygon polygon{};};
    static bool geometry(const DisabledRigBodyProbe& b,Geometry& g){
        if(b.count<1||b.count>8||!std::isfinite(b.radius)||b.radius<0||(b.count<3&&b.radius<=0))return false;
        g.count=b.count;g.radius=b.radius;g.core=b.core;
        for(int i=0;i<g.count;++i){
            if(!finite2(g.core[i]))return false;
            for(int j=0;j<i;++j)if(eq(g.core[i],g.core[j]))return false;
        }
        if(g.count>=3){
            auto hull=b2ComputeHull(g.core.data(),g.count);
            if(hull.count!=g.count||!samePoints(g.core.data(),hull.points,g.count))return false;
            g.polygon=b2MakePolygon(&hull,g.radius);
            if(g.polygon.count!=g.count||g.polygon.radius!=g.radius||!samePoints(g.core.data(),g.polygon.vertices,g.count))return false;
        }
        return true;
    }
    // Conservative actual native penetration test. Chains require the
    // canonical terrain provider as well as a two-sided edge test.
    bool clear(const Geometry& g,b2Vec2 center,bool recovering)const{
        const b2Transform x{center,b2MakeRot(0)};
        float hx=0,hz=0;
        for(int i=0;i<g.count;++i){hx=std::max(hx,std::abs(g.core[i].x)+g.radius);hz=std::max(hz,std::abs(g.core[i].y)+g.radius);}
        if(!terrain.clearAabb(w,stamp(),cm(center),{100*hx,100*hz}))return false;
        for(const auto& r:w.records){
            if(B2_IS_NULL(r.body)||r.key==capsule.capsule||(recovering&&isOwn(r.key)))continue;
            if(!b2Body_IsValid(r.body)||!b2Shape_IsValid(r.shape))return false;
            if(!b2Body_IsEnabled(r.body))return false;
            const auto y=b2Body_GetTransform(r.body);const auto s=r.shape;
            const auto type=b2Shape_GetType(s);
            b2LocalManifold m{};b2Segment seg{};
            if(type==b2_segmentShape)seg=b2Shape_GetSegment(s);
            else if(type==b2_chainSegmentShape){if(!isTerrain(r.key)||!terrain.owns(w,r.key))return false;seg=b2Shape_GetChainSegment(s).segment;}
            const bool edge=type==b2_segmentShape||type==b2_chainSegmentShape;
            if(g.count==1){
                b2Circle a{g.core[0],g.radius};
                if(edge)m=b2CollideSegmentAndCircle(&seg,&a,b2InvMulTransforms(y,x));
                else if(type==b2_circleShape){auto b=b2Shape_GetCircle(s);m=b2CollideCircles(&a,&b,b2InvMulTransforms(x,y));}
                else if(type==b2_capsuleShape){auto b=b2Shape_GetCapsule(s);m=b2CollideCapsuleAndCircle(&b,&a,b2InvMulTransforms(y,x));}
                else if(type==b2_polygonShape){auto b=b2Shape_GetPolygon(s);m=b2CollidePolygonAndCircle(&b,&a,b2InvMulTransforms(y,x));}
                else return false;
            }else if(g.count==2){
                b2Capsule a{g.core[0],g.core[1],g.radius};
                if(edge)m=b2CollideSegmentAndCapsule(&seg,&a,b2InvMulTransforms(y,x));
                else if(type==b2_circleShape){auto b=b2Shape_GetCircle(s);m=b2CollideCapsuleAndCircle(&a,&b,b2InvMulTransforms(x,y));}
                else if(type==b2_capsuleShape){auto b=b2Shape_GetCapsule(s);m=b2CollideCapsules(&a,&b,b2InvMulTransforms(x,y));}
                else if(type==b2_polygonShape){auto b=b2Shape_GetPolygon(s);m=b2CollidePolygonAndCapsule(&b,&a,b2InvMulTransforms(y,x));}
                else return false;
            }else{
                const auto& a=g.polygon;
                if(edge)m=b2CollideSegmentAndPolygon(&seg,&a,b2InvMulTransforms(y,x));
                else if(type==b2_circleShape){auto b=b2Shape_GetCircle(s);m=b2CollidePolygonAndCircle(&a,&b,b2InvMulTransforms(x,y));}
                else if(type==b2_capsuleShape){auto b=b2Shape_GetCapsule(s);m=b2CollidePolygonAndCapsule(&a,&b,b2InvMulTransforms(x,y));}
                else if(type==b2_polygonShape){auto b=b2Shape_GetPolygon(s);m=b2CollidePolygons(&a,&b,b2InvMulTransforms(x,y));}
                else return false;
            }
            for(int i=0;i<m.pointCount;++i)if(!std::isfinite(m.points[i].separation)||m.points[i].separation<-.005f)return false;
        }
        return true;
    }
    bool contactReadback()const{
        for(auto k:links){const auto id=w.nativeBody(k);const int n=b2Body_GetContactCapacity(id);
            if(n<0||n>int(World::maxRecords))return false;
            std::vector<b2ContactData> cs(size_t(n),b2ContactData{});const int got=n?b2Body_GetContactData(id,cs.data(),n):0;
            for(int i=0;i<got;++i){const auto& c=cs[i];
                const bool a=B2_ID_EQUALS(b2Shape_GetBody(c.shapeIdA),id),b=B2_ID_EQUALS(b2Shape_GetBody(c.shapeIdB),id);
                if(a==b)return false;const auto other=a?c.shapeIdB:c.shapeIdA;
                const auto* rec=static_cast<const Record*>(b2Shape_GetUserData(other));
                if(!rec||!isTerrain(rec->key)||!terrain.owns(w,rec->key))return false;
            }
        }return true;
    }
    bool massState(Receipt& r,Vec& center)const{
        r.mass=0;r.momentum={};r.angular=0;center={};
        for(auto k:links){
            auto id=w.nativeBody(k);if(!b2Body_IsValid(id)||!b2Body_IsEnabled(id))return false;
            const auto m=b2Body_GetMassData(id);const auto p=b2Body_GetWorldCenter(id),v=b2Body_GetLinearVelocity(id);
            if(!finite2(p)||!finite2(v)||!std::isfinite(m.mass)||m.mass<=0||
               !std::isfinite(m.rotationalInertia)||m.rotationalInertia<=0||!eq(m.center,{0,0}))return false;
            r.mass+=m.mass;center=center+Vec{p.x,p.y}*m.mass;r.momentum=r.momentum+Vec{v.x,v.y}*m.mass;
        }
        if(std::abs(r.mass-capsule.mass)>.01)return false;
        center=center*(1/r.mass);
        for(auto k:links){
            auto id=w.nativeBody(k);auto p=b2Body_GetWorldCenter(id),v=b2Body_GetLinearVelocity(id);
            const auto omega=b2Body_GetAngularVelocity(id);
            if(!std::isfinite(omega))return false;
            r.angular+=b2Body_GetRotationalInertia(id)*double(omega)+
                designedSP::cross(Vec{p.x,p.y}-center,Vec{v.x,v.y}*b2Body_GetMass(id));
        }
        return designedSP::finite(center)&&designedSP::finite(r.momentum)&&std::isfinite(r.angular);
    }
public:
    DesignedRigBoundary(Coordinator& c,const State& member,Lease& l,const TerrainClearance& t,std::vector<Key> keys):
        clock(c),session(c.session),w(session.world),lease(l),terrain(t),capsule(member),terrainKeys(std::move(keys)),memberRoster(session.players){}
    DesignedRigBoundary(const DesignedRigBoundary&)=delete;
    DesignedRigBoundary& operator=(const DesignedRigBoundary&)=delete;
    ~DesignedRigBoundary(){if(occupied){w.poisoned=true;session.failed=true;if(session.rigOccupation_)session.rigOccupation_->designedOwner=nullptr;}}
    bool active()const noexcept{return occupied;}
    Stamp current()const{return stamp();}
    // Refresh only an unoccupied observation of the same original capsule.
    bool bind(const State& observed){
        if(occupied||!stable()||!validState(observed)||observed.owner!=Owner::Capsule||observed.capsule!=capsule.capsule||
           observed.stamp.player!=capsule.stamp.player||observed.stamp.pawnGeneration!=capsule.stamp.pawnGeneration||
           observed.stamp.epoch!=w.epoch||observed.stamp.tick!=w.frame||observed.stamp.revision!=w.revision||observed.high!=w.high||
           observed.mass!=capsule.mass||observed.radius!=capsule.radius||observed.halfHeight!=capsule.halfHeight)return false;
        capsule.stamp.tick=w.frame;capsule.stamp.revision=w.revision;capsule.high=w.high;return true;
    }
    const std::array<Key,23>& bodies()const{return links;}
    const std::array<Key,22>& jointKeys()const{return joints;}
    bool hasTerrainSupport()const noexcept{return occupied&&supported;}
    Receipt enter(const Stamp& expected,bool authority,const RigD32PolicySnapshot& capture,
        const designedSP::CapsuleInput& cap,const std::array<designedSP::BodyInput,23>& b,
        const std::array<designedSP::JointInput,22>& j,const std::array<DisabledRigBodyProbe,23>& shapes,
        std::vector<Event>& events,int inject=-1){
        Receipt r;auto fail=[&](const char* gap,int index=-1){r.gap=gap;r.index=index;return r;};
        const bool HistoryCut=lease.allowsAtomicHistoryCut(expected,capsule.capsule);
        if(!authority||occupied||!stable(HistoryCut)||expected!=stamp()||!validState(capsule)||capsule.stamp!=expected||
           w.records.size()+45>World::maxRecords||w.high>UINT64_MAX-45||w.revision>UINT64_MAX-46||
           capsule.stamp.sequence==UINT64_MAX||!lease.prepare(expected,capsule.capsule,true))return fail("DESIGNED_ENTRY_BOUNDARY");
        const auto observed=RigPolicyBoundary::read(w,capsule,memberRoster.size()==2?&memberRoster:nullptr);
        if(!observed||observed->stamp!=capture.stamp||observed->capsule!=capture.capsule||
           observed->highWater!=capture.highWater||observed->worldStateHash!=capture.worldStateHash)return fail("DESIGNED_STALE_CAPTURE");
        auto capId=w.nativeBody(capsule.capsule);const auto cp=b2Body_GetPosition(capId),cv=b2Body_GetLinearVelocity(capId);
        if(!eq(native(cap.center),cp)||!eq(native(cap.velocity),cv)||float(cap.mass)!=b2Body_GetMass(capId)||
           cap.angle!=0||cap.omega!=0||b2Body_GetRotation(capId).s!=0||b2Body_GetAngularVelocity(capId)!=0)return fail("DESIGNED_CAPSULE_BINDING");
        const auto plan=designedSP::build(cap,b,j);if(!plan.ok)return fail(plan.gap,plan.index);
        if(!eq(b2Body_GetLocalCenter(capId),{0,0}))return fail("DESIGNED_CAPSULE_COM");
        auto route=contactGraph(*observed);if(!route)return fail("DESIGNED_CONTACT_GRAPH_UNREPRESENTABLE");
        const b2Filter filter=route->rig;
        std::array<Geometry,23> g{};
        for(int i=0;i<23;++i){
            if(shapes[i].body!=i||shapes[i].shape!=0||!shapes[i].sourceHandle||
               !eq(shapes[i].center,native(plan.plan.bodies[i].center)))return fail("DESIGNED_SHAPE_BINDING",i);
            if(!geometry(shapes[i],g[i])||(i==9&&g[i].count!=4))return fail("DESIGNED_SHAPE_GEOMETRY",i);
            if(!clear(g[i],shapes[i].center,false))return fail("DESIGNED_SHAPE_CLEARANCE",i);
            const auto& p=plan.plan.bodies[i];
            if(!finite2(native(p.velocity))||!std::isfinite(float(p.mass))||float(p.mass)<=0||
               !std::isfinite(float(p.inertia))||float(p.inertia)<=0||!std::isfinite(float(p.omega)))return fail("DESIGNED_FLOAT_BODY",i);
        }
        auto before=snapshot();if(!before)return fail("DESIGNED_SNAPSHOT");
        const auto hash=w.stateHash();const auto initial=b2World_GetCounters(w.w);
        originalFilter=b2Shape_GetFilter(w.find(capsule.capsule)->shape);originalIntent=*w.intentFor(capsule.capsule);
        std::array<Key,23> newLinks{};std::array<Key,22> newJoints{};
        auto abort=[&](const char* why,int index=-1){r.gap=why;r.index=index;restore(*before,hash,r,HistoryCut);return r;};
        try{
            for(int i=0;i<23;++i){
                const auto& p=plan.plan.bodies[i];const auto& a=g[i];
                auto bd=b2DefaultBodyDef();bd.type=b2_dynamicBody;bd.position=native(p.center);
                bd.isEnabled=false;bd.enableSleep=false;bd.enableContactRecycling=false;
                bd.linearDamping=float(designedSP::linearDamping);bd.angularDamping=float(designedSP::angularDamping);
                const auto id=b2CreateBody(w.w,&bd);if(!b2Body_IsValid(id)||b2Body_IsEnabled(id))return abort("DESIGNED_BODY_CREATE",i);
                auto sd=b2DefaultShapeDef();sd.filter=filter;sd.filter.maskBits=0;sd.material.friction=float(designedSP::friction);
                sd.material.restitution=float(designedSP::restitution);sd.density=0;sd.updateBodyMass=false;sd.enableContactEvents=true;
                b2ShapeId sh=b2_nullShapeId;
                if(a.count==1){b2Circle c{a.core[0],a.radius};sh=b2CreateCircleShape(id,&sd,&c);}
                else if(a.count==2){b2Capsule c{a.core[0],a.core[1],a.radius};sh=b2CreateCapsuleShape(id,&sd,&c);}
                else sh=b2CreatePolygonShape(id,&sd,&a.polygon);
                if(!b2Shape_IsValid(sh))return abort("DESIGNED_SHAPE_CREATE",i);
                bool same=false;
                if(a.count==1&&b2Shape_GetType(sh)==b2_circleShape){auto c=b2Shape_GetCircle(sh);same=eq(c.center,a.core[0])&&c.radius==a.radius;}
                else if(a.count==2&&b2Shape_GetType(sh)==b2_capsuleShape){auto c=b2Shape_GetCapsule(sh);b2Vec2 pts[]{c.center1,c.center2};same=c.radius==a.radius&&samePoints(a.core.data(),pts,2);}
                else if(a.count>=3&&b2Shape_GetType(sh)==b2_polygonShape){auto c=b2Shape_GetPolygon(sh);same=c.count==a.count&&c.radius==a.radius&&samePoints(a.core.data(),c.vertices,a.count);}
                b2MassData md{};md.mass=float(p.mass);md.rotationalInertia=float(p.inertia);b2Body_SetMassData(id,md);
                auto actual=b2Body_GetMassData(id);
                const auto m=b2Shape_GetSurfaceMaterial(sh);
                if(!same||!eq(b2Body_GetPosition(id),native(p.center))||!eq(b2Shape_GetFilter(sh),sd.filter)||
                   actual.mass!=md.mass||actual.rotationalInertia!=md.rotationalInertia||!eq(actual.center,{0,0})||
                   m.friction!=sd.material.friction||m.restitution!=sd.material.restitution||
                   b2Body_GetLinearDamping(id)!=bd.linearDamping||b2Body_GetAngularDamping(id)!=bd.angularDamping||
                   b2Body_GetContactCapacity(id)!=0||b2Shape_IsSensor(sh))return abort("DESIGNED_BODY_READBACK",i);
                newLinks[i]={w.epoch,w.high+1};w.add({newLinks[i],id,sh});++r.bodies;
                if(inject==i)return abort("INJECT_BODY",i);
            }
            for(int i=0;i<22;++i){
                const auto& p=plan.plan.joints[i];auto a=newLinks[p.rule.child],bkey=newLinks[p.rule.parent];
                auto def=b2DefaultRevoluteJointDef();def.base.bodyIdA=w.nativeBody(a);def.base.bodyIdB=w.nativeBody(bkey);
                def.base.localFrameA={native(p.anchorA),b2MakeRot(0)};def.base.localFrameB={native(p.anchorB),b2MakeRot(0)};
                def.base.collideConnected=false;def.enableLimit=true;def.lowerAngle=-float(p.rule.halfRange);def.upperAngle=float(p.rule.halfRange);
                def.enableMotor=false;def.enableSpring=false;
                auto id=b2CreateRevoluteJoint(w.w,&def);
                if(!b2Joint_IsValid(id)||b2Joint_GetType(id)!=b2_revoluteJoint||
                   !B2_ID_EQUALS(b2Joint_GetBodyA(id),def.base.bodyIdA)||!B2_ID_EQUALS(b2Joint_GetBodyB(id),def.base.bodyIdB)||
                   !eq(b2Joint_GetLocalFrameA(id).p,def.base.localFrameA.p)||!eq(b2Joint_GetLocalFrameB(id).p,def.base.localFrameB.p)||
                   b2Joint_GetCollideConnected(id)||!b2RevoluteJoint_IsLimitEnabled(id)||b2RevoluteJoint_IsMotorEnabled(id)||
                   b2RevoluteJoint_IsSpringEnabled(id)||b2RevoluteJoint_GetLowerLimit(id)!=def.lowerAngle||
                   b2RevoluteJoint_GetUpperLimit(id)!=def.upperAngle)return abort("DESIGNED_JOINT_READBACK",i);
                newJoints[i]={w.epoch,w.high+1};w.add({newJoints[i],b2_nullBodyId,b2_nullShapeId,id,a,bkey});++r.joints;
                if(inject==23+i)return abort("INJECT_JOINT",i);
            }
            const auto n=b2World_GetCounters(w.w);
            if(n.bodyCount!=initial.bodyCount+23||n.shapeCount!=initial.shapeCount+23||n.jointCount!=initial.jointCount+22)return abort("DESIGNED_COUNTERS");
            // Remove capsule drive/collision BEFORE enabling any limb. No step
            // and no external observer between stage and no-fail publication.
            b2Body_Disable(capId);
            if(std::erase_if(w.intents,[&](const Intent& i){return i.pawn==capsule.capsule;})!=1||
               w.intents.size()+1!=memberRoster.size())return abort("DESIGNED_CAPSULE_INTENT");
            ++w.revision;
            if(b2Body_IsEnabled(capId))return abort("DESIGNED_CAPSULE_DISABLE");
            if(inject==45)return abort("INJECT_CAPSULE");
            // Only changed verified terrain rows are touched. This belongs
            // to the same snapshot as the disabled capsule and new limbs.
            if(!applyRoute(*route,true)||inject==70)return abort("DESIGNED_TERRAIN_ROUTE_READBACK");
            for(int i=0;i<23;++i){
                auto* rec=w.find(newLinks[i]);const auto& p=plan.plan.bodies[i];
                b2Shape_SetFilter(rec->shape,filter);b2Body_Enable(rec->body);
                b2Body_SetLinearVelocity(rec->body,native(p.velocity));b2Body_SetAngularVelocity(rec->body,float(p.omega));
                if(!b2Body_IsEnabled(rec->body)||!eq(b2Shape_GetFilter(rec->shape),filter)||
                   !eq(b2Body_GetLinearVelocity(rec->body),native(p.velocity))||b2Body_GetAngularVelocity(rec->body)!=float(p.omega))return abort("DESIGNED_ENABLE_READBACK",i);
                if(inject==46+i)return abort("INJECT_ENABLE",i);
            }
            double mass=0,L=0;Vec momentum{};
            for(auto k:newLinks){
                auto id=w.nativeBody(k);const auto p=b2Body_GetWorldCenter(id),v=b2Body_GetLinearVelocity(id);
                const double m=b2Body_GetMass(id);const Vec q{m*v.x,m*v.y};
                mass+=m;momentum=momentum+q;L+=b2Body_GetRotationalInertia(id)*double(b2Body_GetAngularVelocity(id))+designedSP::cross(Vec{p.x,p.y}-cap.center,q);
            }
            if(std::abs(mass-cap.mass)>.01||designedSP::norm(momentum-cap.velocity*cap.mass)>.01||std::abs(L)>.01)return abort("DESIGNED_NATIVE_MOMENTUM");
            auto pub=preparePublish(true);if(!pub||inject==69)return abort("DESIGNED_PUBLISH_STAGE");
            if(!lease.commit(expected,capsule.capsule,true))return abort("DESIGNED_OLD_OWNER_REFUSED");
            links=newLinks;joints=newJoints;rigFilter=filter;contactRoute=std::move(*route);
            for(size_t i=0;i<links.size();++i)standingOffsets[i]=plan.plan.bodies[i].center-plan.plan.center;
            standingZ=std::max(plan.plan.center.z,double(capsule.halfHeight)*.01+.002);
            getupX.reset();supported=false;publish(*pub,true,events);
            r.committed=true;r.gap="DESIGNED_RIG_ACTIVE";r.mass=mass;r.momentum=momentum;r.angular=L;return r;
        }catch(...){return abort("DESIGNED_ENTRY_EXCEPTION");}
    }
    // Only the occupied owner can advance this one existing clock. Other
    // admitted capsules keep the common coordinator's immutable commands.
    // No auxiliary world or history crossing the structural barrier.
    bool advance(const Stamp& expected,int64_t nativeFrame,bool authority,std::vector<Event>& events,bool getup=false,double arm=0,Action73* receipt=nullptr){
        if(receipt)*receipt={};
        if(!std::isfinite(arm)||std::abs(arm)>1)return false;
        if(!authority||!occupied||!stable()||expected!=stamp()||nativeFrame!=clock.nextNative()||
           (memberRoster.size()==1&&!clock.inbox.empty())||w.frame==UINT64_MAX)return false;
        std::optional<World::Entry> before;std::deque<World::Entry> savedHistory;uint64_t hash=0;size_t bytes=0;
        Frame f{w.epoch,w.frame+1,w.revision};
        std::vector<UsedInput> nextUsed;
        try{
            for(const auto& [frame,inputs]:clock.inbox){
                if(frame<nativeFrame||frame-nativeFrame>Coordinator::FutureWindow)return false;
                for(const auto& in:inputs)if(!clock.member(in.pawn)||in.pawn==capsule.capsule)return false;
            }
            const auto it=clock.inbox.find(nativeFrame);
            for(auto k:session.players){
                Input in{k,0,0,false};bool missing=true;
                if(it!=clock.inbox.end()){
                    const auto cmd=std::find_if(it->second.begin(),it->second.end(),[&](const auto& x){return x.pawn==k;});
                    if(cmd!=it->second.end()){in=*cmd;missing=false;}
                }
                f.inputs.push_back(in);nextUsed.push_back({in,missing?-1:nativeFrame,missing});
            }
            if(!session.valid(f))return false;
            before=snapshot();if(!before)return false;hash=w.stateHash();savedHistory=w.history;bytes=w.bytes;
        }catch(...){return false;}
        const auto confirmed=w.confirmed;const bool oldSupport=supported;const auto oldGetup=getupX;
        auto abort=[&](){w.history.swap(savedHistory);w.bytes=bytes;w.confirmed=confirmed;session.confirmed=confirmed;session.failed=false;supported=oldSupport;getupX=oldGetup;Receipt r;restore(*before,hash,r);return false;};
        try{
            Action73 action;
            // Right elbow, authored rule 11. Opposite impulses at COM
            // produce relative angular motion without net angular impulse.
            // Cap torque and conservative kinetic work BEFORE applying.
            if(!getup&&arm!=0){
                constexpr auto Rule=designedSP::rules[11];
                static_assert(Rule.parent==11&&Rule.child==12);
                auto a=w.nativeBody(links[Rule.parent]),b=w.nativeBody(links[Rule.child]);
                const double ia=b2Body_GetRotationalInertia(a),ib=b2Body_GetRotationalInertia(b);
                const double va=b2Body_GetAngularVelocity(a),vb=b2Body_GetAngularVelocity(b);
                const double rel=vb-va,inv=1/ia+1/ib;
                const double angle=std::remainder(double(b2Rot_GetAngle(b2Body_GetRotation(b)))-double(b2Rot_GetAngle(b2Body_GetRotation(a))),6.283185307179586);
                if(!std::isfinite(inv)||ia<=0||ib<=0||!std::isfinite(rel)||!std::isfinite(angle))return abort();
                const double target=arm*.70;
                const double desired=std::clamp((target-angle)*8.,-4.,4.);
                const double byWork=2*Rule.maxWork/(std::abs(rel)+std::sqrt(rel*rel+2*inv*Rule.maxWork));
                const double cap=std::min(Rule.maxTorque/60.,byWork)*.999;
                const float j=float(std::clamp((desired-rel)/inv,-cap,cap));
                if(!std::isfinite(j))return abort();
                if(std::abs(j)>1.e-6f){
                    b2Body_ApplyAngularImpulse(a,-j,true);b2Body_ApplyAngularImpulse(b,j,true);
                    const double xa=b2Body_GetAngularVelocity(a),xb=b2Body_GetAngularVelocity(b);
                    action.applied=true;action.impulse=j;action.beforeAngle=angle;action.relativeSpeed=xb-xa;
                    action.work=.5*(ia*(xa*xa-va*va)+ib*(xb*xb-vb*vb));
                    action.residual=ia*(xa-va)+ib*(xb-vb);
                    if(!std::isfinite(action.work)||!std::isfinite(action.residual)||!std::isfinite(action.relativeSpeed)||
                       std::abs(action.residual)>1.e-4||action.work>Rule.maxWork+1.e-4||
                       std::abs(double(j))*60>Rule.maxTorque)return abort();
                }
            }
            if(getup){
                Receipt measured;Vec com{};
                if(!massState(measured,com))return abort();
                if(!getupX)getupX=com.x;
                // SI controller: bounded acceleration and spin braking. The
                // original captured standing offsets are targets, not poses.
                // Feet receive downward-only vertical support intent, other
                // bodies receive finite assistance against gravity.
                for(size_t i=0;i<links.size();++i){
                    const auto id=w.nativeBody(links[i]);const auto p=b2Body_GetWorldCenter(id),v=b2Body_GetLinearVelocity(id);
                    const auto angle=b2Rot_GetAngle(b2Body_GetRotation(id)),omega=b2Body_GetAngularVelocity(id);
                    const double mass=b2Body_GetMass(id),inertia=b2Body_GetRotationalInertia(id);
                    const Vec target=Vec{*getupX,standingZ}+standingOffsets[i];
                    const double ax=std::clamp(35*(target.x-p.x)-9*v.x,-18.,18.);
                    double az=std::clamp(35*(target.z-p.y)-9*v.y+9.81,-18.,24.);
                    if(i==18||i==21)az=std::min(az,0.);
                    const double aa=std::clamp(-40*std::remainder(double(angle),6.283185307179586)-10*omega,-60.,60.);
                    if(!std::isfinite(ax)||!std::isfinite(az)||!std::isfinite(aa)||mass<=0||inertia<=0)return abort();
                    b2Body_ApplyLinearImpulseToCenter(id,{float(mass*ax/60),float(mass*az/60)},true);
                    b2Body_ApplyAngularImpulse(id,float(inertia*aa/60),true);
                }
            }
            if(!session.apply(f)||!contactReadback())return abort();
            bool nextSupport=false;
            for(auto k:links){auto v=w.ground(k);if(isTerrain(v.support)&&v.nz>.5f&&v.normalImpulse>0)nextSupport=true;}
            auto done=w.confirm(w.frame);session.confirmed=w.frame;session.journal.clear();
            while(w.history.size()>1){w.bytes-=w.history.front().bytes();w.history.pop_front();}
            std::erase_if(w.history.back().pending,[&](auto e){return e.frame<=w.frame;});
            if(action.applied){
                constexpr auto Rule=designedSP::rules[11];
                const auto a=w.nativeBody(links[Rule.parent]),b=w.nativeBody(links[Rule.child]);
                action.afterAngle=std::remainder(double(b2Rot_GetAngle(b2Body_GetRotation(b)))-double(b2Rot_GetAngle(b2Body_GetRotation(a))),6.283185307179586);
                if(!std::isfinite(action.afterAngle))return abort();
            }
            clock.inbox.erase(nativeFrame);clock.used.swap(nextUsed);
            for(const auto& in:clock.used)clock.missingCount+=in.missing;
            events.swap(done);supported=nextSupport;
            if(receipt)*receipt=action;
            return true;
        }catch(...){return abort();}
    }
    Receipt recover(const Stamp& expected,bool authority,std::vector<Event>& events,int inject=-1){
        Receipt r;auto fail=[&](const char* why){r.gap=why;return r;};
        if(!authority||!occupied||!stable()||expected!=stamp()||!supported||
           capsule.stamp.sequence==UINT64_MAX||w.revision>UINT64_MAX-46||
           !lease.prepare(expected,capsule.capsule,false))return fail("DESIGNED_RECOVERY_BOUNDARY");
        Vec center{};if(!massState(r,center)||std::abs(r.angular)>maxRecoveryL)return fail("DESIGNED_RECOVERY_MOMENTUM");
        // No forced standing pose. Require current head above pelvis, pelvis
        // above both feet, and low angular velocity before capsule conversion.
        const auto pelvis=w.pose(links[0]),head=w.pose(links[15]),lf=w.pose(links[18]),rf=w.pose(links[21]);
        if(head.p.z-pelvis.p.z<20||pelvis.p.z-std::max(lf.p.z,rf.p.z)<20||
           std::abs(pelvis.angle)>.35||std::abs(pelvis.omega)>1)return fail("DESIGNED_RECOVERY_NOT_UPRIGHT");
        auto* cap=w.find(capsule.capsule);const auto id=cap->body;
        auto nativeCap=b2Shape_GetCapsule(cap->shape);Geometry g{};g.count=2;g.radius=nativeCap.radius;g.core[0]=nativeCap.center1;g.core[1]=nativeCap.center2;
        if(!clear(g,native(center),true))return fail("DESIGNED_RECOVERY_BLOCKED");
        // Reject foreign constraints before removing our exact owned roster.
        for(const auto& v:w.records)if(B2_IS_NON_NULL(v.joint)&&(isOwn(v.a)||isOwn(v.b))&&
            std::find(joints.begin(),joints.end(),v.key)==joints.end())return fail("DESIGNED_FOREIGN_JOINT");
        auto before=snapshot();if(!before)return fail("DESIGNED_RECOVERY_SNAPSHOT");const auto hash=w.stateHash();
        auto abort=[&](const char* why){r.gap=why;restore(*before,hash,r);return r;};
        try{
            for(int i=0;i<22;++i){if(!w.remove(joints[i])||inject==i)return abort("DESIGNED_RECOVERY_JOINT");}
            for(int i=0;i<23;++i){if(!w.remove(links[i])||inject==22+i)return abort("DESIGNED_RECOVERY_BODY");}
            if(w.intents.size()+1!=memberRoster.size()||w.intentFor(capsule.capsule)||
               b2Body_IsEnabled(id))return abort("DESIGNED_RECOVERY_OLD_OWNER");
            if(!applyRoute(contactRoute,false)||inject==47)return abort("DESIGNED_RECOVERY_TERRAIN_RESTORE");
            // Position comes from actual rig COM, not a fixed recovery teleport.
            const auto v=native(r.momentum*(1/r.mass));
            b2Body_SetTransform(id,native(center),b2MakeRot(0));b2Shape_SetFilter(w.find(capsule.capsule)->shape,originalFilter);
            b2Body_Enable(id);b2Body_SetLinearVelocity(id,v);b2Body_SetAngularVelocity(id,0);
            if(!w.attachPawn(capsule.capsule))return abort("DESIGNED_RECOVERY_INTENT");
            auto* in=w.intentFor(capsule.capsule);*in=originalIntent;
            in->relativeSpeedCm=0;in->active=false;in->jumpCm=0;in->jumpThisFrame=false;in->jumpHeld=false;
            ++w.revision;
            if(!b2Body_IsEnabled(id)||!eq(b2Body_GetLinearVelocity(id),v)||!eq(b2Body_GetPosition(id),native(center))||
               !eq(b2Shape_GetFilter(w.find(capsule.capsule)->shape),originalFilter)||inject==45)return abort("DESIGNED_RECOVERY_READBACK");
            auto pub=preparePublish(false);if(!pub||inject==46)return abort("DESIGNED_RECOVERY_PUBLISH");
            if(!lease.commit(expected,capsule.capsule,false))return abort("DESIGNED_RECOVERY_LEASE");
            publish(*pub,false,events);links={};joints={};supported=false;contactRoute={};
            capsule.high=w.high;r.committed=true;r.gap="DESIGNED_CAPSULE_RECOVERED";return r;
        }catch(...){return abort("DESIGNED_RECOVERY_EXCEPTION");}
    }
};
} // namespace d32::p3
