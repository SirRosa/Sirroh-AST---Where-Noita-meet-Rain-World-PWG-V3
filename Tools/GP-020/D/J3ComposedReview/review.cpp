// Real canonical resident overhead fixture; still portable, no UE/MP.
#include "fixture.h"
#include "StageFootprint32.h"
#include "Presentation32.h"
#include "RigBoundary32.h"
#include "J3ExactReceipt32.h"
#include "J3CutoverReceipt32.h"
#include "J3NativeJoinOwner32.h"
using P=wire::Profile;
using namespace d32::topology;
// Read-only actual current owner data + independently committed coverage.
// No new field owner or solver. Reject unknown/non-derived coverage.
static bool clear(const hybrid::Descriptor& d,const j::Root& actual,const j::Root& coverage){
    auto boxes=hybrid::attachedFootprints(d);
    if(!boxes||!actual||!coverage||actual->config().world!=coverage->config().world||
       actual->config().side!=128||coverage->config().side!=128||
       uint64_t(actual->config().cellCmNumerator)!=10ULL*actual->config().cellCmDenominator||
       uint64_t(coverage->config().cellCmNumerator)!=10ULL*coverage->config().cellCmDenominator)return false;
    size_t visited=0,solid=0;
    for(const auto& b:*boxes){
        int64_t x0=int64_t(std::floor(b.bounds.lo.x/10)),x1=int64_t(std::floor(b.bounds.hi.x/10)),
                z0=int64_t(std::floor(b.bounds.lo.z/10)),z1=int64_t(std::floor(b.bounds.hi.z/10));
        for(auto z=z0;z<=z1;++z)for(auto x=x0;x<=x1;++x){
            if(++visited>65536)return false;
            auto sx=f::split(x,128),sz=f::split(z,128);f::Key key{sx.first,sz.first};
            if(!coverage->derivedReady(key))return false;
            auto a=actual->chunks().find(key),c=coverage->chunks().find(key);
            if(a==actual->chunks().end()||c==coverage->chunks().end()||a->second->stamp()!=c->second->stamp())return false;
            auto id=a->second->at(sx.second,sz.second);
            if(id!=c->second->at(sx.second,sz.second))return false;
            const auto* mat=actual->registry().find(id);if(!mat)return false;
            if(mat->solid){
                ++solid;auto dep=hybrid::solidCellPenetrationCm(b,{{float(x*10),float(z*10)},{float((x+1)*10),float((z+1)*10)}});
                if(!dep||*dep>.01f)return false;
            }
        }
    }
    std::cout<<"CP74 actual resident cells "<<visited<<" solid "<<solid<<"\n";return visited>0;
}
static void rigPolicy(){
    World w(9,4,16*1024*1024,121);
    check("actual isolated rig and two other capsules",w.box(k(1),{0,-20},{1000,20},0)&&
          w.capsule(k(2),{0,350},30,80,80)&&w.capsule(k(3),{600,80.3f},30,80,80)&&
          w.capsule(k(4),{-600,80.3f},30,80,80)&&w.setPawn(k(2))&&w.setPawn(k(3))&&w.setPawn(k(4)));
    Session session(w,9,{k(2),k(3),k(4)});Coordinator clock(session,9,500);
    p3::RigBoundary rig(clock,256,1,k(2));std::vector<Event> ev;
    auto cap=rig.member();
    check("composed discriminant claims limited rig and not attached H",cap&&rig.enterRig(cap->stamp,true,ev,false,p3::EntryProfile::StandingFixture)&&
          clock.structuralOccupied()&&clock.rigOccupied()&&!clock.attachedOccupied());
    auto stamp=rig.member();auto hash=w.stateHash();auto at=w.tick();
    check("active RIG cannot use fixed attached/ordinary clock or retire route",stamp&&
          !clock.advance(clock.nextNative(),ev)&&!clock.queueRetire(k(3))&&w.stateHash()==hash&&w.tick()==at);
    check("real exact clear recovery releases single occupation",rig.recoverCapsule(stamp->stamp,true,.1,ev)&&!clock.structuralOccupied()&&clock.topologyStable());
}
int main(){try{
    rigPolicy();
    Fixture scout;check("canonical two-slab fixture installed",scout.init());
    auto legacy=scout.packet();check("actual canonical authority geometry",bool(legacy));
    auto active=scout.runtime->bundle();
    const terrain::FeatureBinding* feature=nullptr;XZ surface{};
    for(const auto& f:active->features){
        auto it=std::find_if(legacy->seed.segments.begin(),legacy->seed.segments.end(),[&](const auto& x){return x.key==f.key;});
        if(it!=legacy->seed.segments.end()&&std::abs(it->a.z-600)<.001f&&std::abs(it->b.z-600)<.001f&&
           it->b.x-it->a.x>100&&it->a.x<0){feature=&f;surface={(it->a.x+it->b.x)*.5f,it->a.z};break;}
    }
    check("actual overhead feature independently resolved",feature&&scout.runtime->support(feature->feature,active)==feature->key);
    hybrid::Descriptor d;d.epoch=9;d.first=10;d.group=7;d.generation=3;d.feature=61;d.geometryRevision=1;
    d.anchor={surface.x,surface.z-5};
    auto coverage=active->bound->finalRoot;
    check("entire authored rod/payload footprint is in verified derived cells",clear(d,coverage,coverage));
    auto buried=d;buried.anchor.z=605;
    check("buried rod against actual overhead rejected",!clear(buried,coverage,coverage));
    auto outside=d;outside.anchor.z=15;
    check("old CP72 below-derived footprint correctly rejected",!clear(outside,coverage,coverage));
    auto layout=hybrid::describe(d);check("authored layout",bool(layout));
    auto footprints=hybrid::attachedFootprints(d);
    check("payload lies in actual two-owner domain above floor",footprints&&(*footprints)[1].bounds.lo.z>30&&(*footprints)[1].bounds.hi.z<600);
    Fixture authority;
    check("actual staging owner clears exact cell bytes and actual pawn bounds before creating H",
        authority.init(500,[&](World& w,const j::Root& staging){
            if(!clear(d,staging,coverage))return false;
            for(const auto& b:*footprints)for(const auto& p:legacy->seed.bodies){
                if(p.shape!=Shape::Capsule||!w.bindingValid(p.key))return false;
                const auto pose=w.pose(p.key);
                if(b.bounds.lo.x<pose.p.x+p.half.x&&b.bounds.hi.x>pose.p.x-p.half.x&&
                   b.bounds.lo.z<pose.p.z+p.half.z&&b.bounds.hi.z>pose.p.z-p.half.z)return false;
            }
            return hybrid::stage(w,d,9);
        }));
    auto installed=authority.runtime->bundle();
    auto native=authority.runtime->support(feature->feature,installed);
    check("actual H world resolves same feature with independent native key",bool(native)&&native->id!=d.feature);
    auto reg=authority.registry();
    for(const auto& b:layout->bodies)reg.bodies.push_back(b.key);
    for(const auto& q:layout->joints)reg.joints.push_back(q.key);
    auto group=layout->group;group.id=d.group;group.kind=Assembly::HybridPendulum;reg.groups.push_back(group);
    auto contract=std::make_shared<const c::AttachedAdmission>(c::AttachedAdmission{
        installed->bound->id.content.request.world,installed->bound->id.content.request.fieldEpoch,9,
        installed->bound->id.content.origin.revision,{d.generation,*native},feature->feature,surface,group,layout->bodies,layout->joints,d.feature});
    auto noSemantic=*contract;noSemantic.semanticFeature=0;
    check("independent semantic feature mandatory for admission",!authority.runtime->admitAttached(reg,257,noSemantic,roster,P::Attached,P::Attached));
    check("common authority admits actual overhead closure",authority.runtime->admitAttached(reg,257,*contract,roster,P::Attached,P::Attached));
    check("same structural occupation holds attached H not active RIG",authority.clock->structuralOccupied()&&
          authority.clock->attachedOccupied()&&!authority.clock->rigOccupied()&&!authority.clock->topologyStable());
    const auto initialHash=authority.w.stateHash(),initialFrame=authority.w.tick(),initialHigh=authority.w.highWater();
    bool rigDenied=false;try{p3::RigBoundary r(*authority.clock,256,1,k(1));}catch(const std::invalid_argument&){rigDenied=true;}
    check("incompatible rig cannot enter attached domain",rigDenied&&authority.w.stateHash()==initialHash&&authority.w.highWater()==initialHigh);
    PawnAdmission add{k(initialHigh+1),{900,160},{},30,80,80};
    check("fixed roster attached profile rejects join at both owner layers",
          !authority.clock->join(add,authority.ev)&&!authority.session->join(initialFrame,add,authority.ev)&&
          authority.w.stateHash()==initialHash&&!authority.w.valid(add.key));
    check("ordinary membership retirement and seal refuse while attached",
          !authority.clock->queueRetire(k(2))&&!authority.session->retire(initialFrame,{k(2)},authority.ev)&&
          !authority.clock->seal(authority.ev)&&authority.w.stateHash()==initialHash);
    const auto originalBound=installed->bound;
    auto root=authority.owner->diagnosticRoot();
    j::Request edit;edit.key={17,1,9,1};edit.authorityPlayer=256;edit.intentTick=initialFrame;edit.baseTransaction=root->transaction();
    edit.cells={{{{-1,0},64,60},root->chunks().at({-1,0})->stamp(),7},
                {{{0,0},0,60},root->chunks().at({0,0})->stamp(),42}};
    check("terrain edit refused before worker, request consumption or CAS",authority.runtime->submit(edit).code==j::Code::Busy&&
          !authority.pending&&!authority.runtime->busy()&&authority.owner->diagnosticRoot()==root&&authority.runtime->bundle()->bound==originalBound&&
          authority.w.stateHash()==initialHash);
    check("ordinary membership cancellation cannot bypass H field barrier",!authority.runtime->cancelForMembership());
    Frame mutation{9,initialFrame+1,authority.w.rev(),{{k(1),0,0,false},{k(2),0,0,false}},
                   {{Command::Remove,layout->bodies[0].key}}};
    check("direct Session structural mutation refused without advancing",!authority.session->advance(mutation)&&authority.w.tick()==initialFrame&&authority.w.stateHash()==initialHash);
    // Actual portable peer owner cannot take over a fixed attached profile.
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority ledger(*authority.runtime,roster,2,1,20);
    const c::PeerPossession hp{{9,{1,101},1},1,1,1},rp{{9,{1,102},2},2,2,2};
    bool peerDenied=false;try{c::PeerBinding binding(m,*authority.runtime,*authority.clock,ledger,reg,hp,rp);}
    catch(const std::invalid_argument&){peerDenied=true;}
    check("existing peer binding refuses before ownership claim",peerDenied&&authority.w.stateHash()==initialHash);

    auto packet=authority.runtime->captureAttached(reg,257,roster,P::Attached,P::Attached);
    auto bytes=packet?wire::encode(*packet,P::Attached):std::nullopt;
    c::ClientDomain client(257,contract,P::Attached,P::Attached);
    auto local=scout.installed(c::FieldInstall::Snapshot);
    check("independent canonical client admits complete attached overhead domain",bytes&&client.receive(*bytes,roster,local)==c::Receive::Reseeded);
    check("no synthetic semantic ID used as actual native segment key",packet&&packet->assembly->anchorFeature==*native&&d.feature!=native->id);
    // Actual H2 projection from independent installed identity, not from
    // raw unauthenticated receipt metadata. Semantic feature is owner-pinned.
    hybrid::CommittedIdentity identity{9,packet->seed.frame,packet->seed.revision,1,1,
        d.group,d.generation,contract->semanticFeature,257,500};
    check("compiled H2 projection accepts exact installed common attached receipt",
          hybrid::projectCommitted(d,*client.receipt(),identity,Assembly::HybridPendulum).has_value());
    auto wrongIdentity=identity;wrongIdentity.feature=native->id;
    check("H2 semantic identity cannot be replaced by segment ID",
          !hybrid::projectCommitted(d,*client.receipt(),wrongIdentity,Assembly::HybridPendulum));
    check("fixed attached cap fits existing 8192 byte cutover envelope",
          wire::FixedAttachedMax<=c::CutoverReceiptMax&&bytes->size()<=wire::FixedAttachedMax&&wire::profileCap(P(99))==0);
    c::ExactReceiptInbox inbox(P::Attached,P::Attached),legacyInbox;
    check("legacy mailbox refuses attached bytes before buffering",!legacyInbox.offer(packet->seed.frame,*bytes,*bytes));
    check("attached mailbox refuses wrong frame and legacy bytes",!inbox.offer(packet->seed.frame+1,*bytes,*bytes)&&
          !inbox.offer(legacy->seed.frame,*wire::encode(*legacy),*wire::encode(*legacy)));
    check("exact attached mailbox offers one actual packet",inbox.offer(packet->seed.frame,*bytes,*bytes)&&
          !inbox.takeThrough(packet->seed.frame-1)&&inbox.takeThrough(packet->seed.frame)==bytes);
    c::TransferId transfer{17,1,9,257,1,1,packet->geometry.transaction};
    c::PartHeader header{transfer,128,0,1,{}};
    c::CutoverReceipt cutover(transfer,contract,P::Attached,P::Attached),legacyCutover(transfer);
    check("existing cutover receipt profile refuses attached legacy mismatch",
          !legacyCutover.part(header,*bytes,roster)&&legacyCutover.forTransfer(transfer).empty());
    auto changed=*packet;changed.seed.groups.front().id++;
    auto altered=wire::encode(changed,P::Attached);
    check("wrong group refused by cutover before buffer mutation",
          altered&&!cutover.part(header,*altered,roster)&&cutover.forTransfer(transfer).empty());
    check("attached transfer-local receipt checks exact identity and descriptor",
          cutover.part(header,*bytes,roster)&&cutover.forTransfer(transfer).size()==bytes->size()&&
          cutover.part(header,*bytes,roster));
    // Reject a native inertia override (same dimensions/mass/pose) that the
    // packet schema cannot reconstruct. Only disposable world, not gameplay.
    const auto body=authority.w.nativeBody(layout->bodies[2].key);
    auto mass=b2Body_GetMassData(body),wrongMass=mass;wrongMass.rotationalInertia*=1.1f;
    b2Body_SetMassData(body,wrongMass);
    check("authority refuses actual custom inertia absent from schema",
          !authority.runtime->captureAttached(reg,257,roster,P::Attached,P::Attached));
    b2Body_SetMassData(body,mass);
    check("exact uniform mass restoration reopens capture",
          bool(authority.runtime->captureAttached(reg,257,roster,P::Attached,P::Attached)));
    check("attached common clock continues without geometry mutation",authority.step(6)&&authority.w.tick()==initialFrame+6&&
          authority.runtime->bundle()->bound==originalBound&&authority.runtime->interactive());
    auto later=authority.runtime->captureAttached(authority.registry(),257,roster,P::Attached,P::Attached);
    check("missing native assembly registry rejected, never silently primitive",!later);
    auto current=authority.registry();
    current.groups=reg.groups;current.joints=reg.joints;
    for(const auto& b:layout->bodies)current.bodies.push_back(b.key);
    later=authority.runtime->captureAttached(current,257,roster,P::Attached,P::Attached);
    check("actual later authority retains complete exact assembly",later&&later->seed.frame==initialFrame+6);
    auto b=later?wire::encode(*later,P::Attached):std::nullopt;
    check("same client gate accepts newer attached authority",b&&client.receive(*b,roster,local)!=c::Receive::Rejected&&client.ready());
    auto at=authority.w.tick();auto high=authority.w.highWater();
    authority.runtime.reset();
    check("attached owner destruction terminally closes epoch with actual bodies retained",
          !authority.clock->healthy()&&authority.clock->structuralOccupied()&&authority.w.tick()==at&&
          authority.w.highWater()==high&&authority.w.bindingValid(layout->bodies[2].key));
    std::cout<<"CP75_COMPOSED_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP75_COMPOSED_ABORT "<<e.what()<<"\n";return 1;}}
