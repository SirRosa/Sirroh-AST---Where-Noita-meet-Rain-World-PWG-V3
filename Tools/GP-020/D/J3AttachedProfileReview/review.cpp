// CP72: new profile changed-risk evidence only. Existing solver and field,
// no UE transport, no live detach, no second gameplay owner.
#include "fixture.h"
#include "HybridPendulum.h"
#include "LegacyCodec.h"
using P=wire::Profile;
using namespace d32::topology;
int main(){try{
    Fixture scout;
    check("independent canonical fixture and legacy receipt",scout.init());
    auto legacy=scout.packet();
    check("legacy authority receipt",bool(legacy));
    const auto& g=legacy->geometry;
    legacy_wire::Packet prior{{g.world,g.fieldEpoch,g.transaction,g.job,g.activationTick,
        g.originChunkX,g.originChunkZ,g.digest},legacy->seed};
    auto old=legacy_wire::encode(prior),plain=wire::encode(*legacy);
    check("v1 bytes identical to exact unmodified encoder",old&&plain&&*old==*plain);
    check("unknown/mixed profile rejected before decode",
          !wire::decode(*plain,P::Attached)&&!wire::decode(*plain,P(99))&&
          !wire::compatibleProfile(P::Attached,P::Legacy)&&!wire::compatibleProfile(P(99),P(99)));
    auto initial=scout.runtime->bundle();
    // Select actual finite lower horizontal canonical edge, not a fabricated
    // feature/geometry stamp. The second world will independently resolve it.
    const terrain::FeatureBinding* feature=nullptr;
    XZ surface{};float minZ=100000;
    for(const auto& f:initial->features){
        auto it=std::find_if(legacy->seed.segments.begin(),legacy->seed.segments.end(),[&](const auto& x){return x.key==f.key;});
        if(it!=legacy->seed.segments.end()&&std::abs(it->a.z-it->b.z)<.001f&&
           it->b.x-it->a.x>100&&it->a.z<minZ){
            feature=&f;minZ=it->a.z;surface={(it->a.x+it->b.x)*.5f,it->a.z};
        }
    }
    check("independent real canonical feature selected",feature&&scout.runtime->support(feature->feature,initial)==feature->key);
    hybrid::Descriptor d;d.epoch=9;d.first=10;d.group=7;d.generation=3;
    d.feature=feature->key.id;d.geometryRevision=1;d.anchor={surface.x,surface.z-5.f};
    std::cout<<"CP72 canonical surface "<<surface.x<<","<<surface.z<<" pivot "<<d.anchor.x<<","<<d.anchor.z<<"\n";
    auto layout=hybrid::describe(d);check("owner-authored H layout",bool(layout));
    Fixture authority;
    check("common world and canonical field with attached H",authority.init(500,[&](World& w){return hybrid::stage(w,d,9);}));
    auto active=authority.runtime->bundle();
    auto nativeKey=authority.runtime->support(feature->feature,active);
    check("authority independently resolves exact actual feature",bool(nativeKey));
    auto reg=authority.registry();
    for(const auto& b:layout->bodies)reg.bodies.push_back(b.key);
    for(const auto& jn:layout->joints)reg.joints.push_back(jn.key);
    auto group=layout->group;group.id=d.group;group.kind=Assembly::HybridPendulum;reg.groups.push_back(group);
    auto contract=std::make_shared<const c::AttachedAdmission>(c::AttachedAdmission{
        active->bound->id.content.request.world,active->bound->id.content.request.fieldEpoch,9,
        active->bound->id.content.origin.revision,{d.generation,*nativeKey},feature->feature,surface,group,layout->bodies,layout->joints});
    auto wrongFeature=*contract;wrongFeature.feature.direction=(wrongFeature.feature.direction+1)%4;
    check("wrong canonical feature cannot claim authority",!authority.runtime->admitAttached(reg,257,wrongFeature,roster,P::Attached,P::Attached));
    check("mixed profile cannot claim authority",!authority.runtime->admitAttached(reg,257,*contract,roster,P::Attached,P::Legacy));
    check("attached owner admission pins independent immutable descriptor",authority.runtime->admitAttached(reg,257,*contract,roster,P::Attached,P::Attached));
    auto capture=[&]{return authority.runtime->captureAttached(reg,257,roster,P::Attached,P::Attached);};
    auto packet=capture();
    check("actual authority captures only explicitly admitted attached profile",bool(packet));
    auto bytes=wire::encode(*packet,P::Attached);
    check("new bounded receipt roundtrip",bytes&&wire::decode(*bytes,P::Attached)&&bytes->size()<=wire::MaxProfilePacket);
    check("no legacy encode/decode or authority fallback",!wire::encode(*packet)&&!wire::decode(*bytes)&&!authority.runtime->capture(reg,257)&&
          !authority.runtime->captureAttached(reg,257,roster,P::Attached,P::Legacy));
    auto bound=scout.installed(c::FieldInstall::Snapshot);
    check("independent client canonical field and feature association",bound.coherent()&&contract->geometry(*packet,*bound.closure));
    auto before=authority.w.stateHash();auto tick=authority.w.tick();auto lease=authority.runtime->bundle();
    auto wrong=*contract;wrong.binding.generation++;
    check("authority wrong immutable generation cannot be inferred from layout alone",!contract->descriptor(wire::Packet{packet->geometry,packet->seed,wrong.binding},roster,257));
    check("authority refuses a replacement generation after claim",!authority.runtime->admitAttached(reg,257,wrong,roster,P::Attached,P::Attached));
    check("authority refuses replacement feature after claim",!authority.runtime->admitAttached(reg,257,wrongFeature,roster,P::Attached,P::Attached));
    check("authority refusal does not mutate field or solver",authority.w.stateHash()==before&&authority.w.tick()==tick&&authority.runtime->bundle()==lease);
    bool mixed=false;try{c::ClientDomain forbidden(257,contract,P::Attached,P::Legacy);}catch(const std::invalid_argument&){mixed=true;}
    check("client negotiation is immutable and mixed rejected",mixed);
    c::ClientDomain client(257,contract,P::Attached,P::Attached);
    c::ClientDomain legacyClient(257);
    check("ordinary client refuses attached receipt",legacyClient.receive(*bytes,roster,bound)==c::Receive::Rejected);
    check("attached client refuses legacy receipt",client.receive(*plain,roster,bound)==c::Receive::Rejected);
    check("attached receive reconstructs full actual domain",client.receive(*bytes,roster,bound)==c::Receive::Reseeded&&client.ready());
    auto first=client.receipt()->frame;
    auto reject=[&](const char* label,auto change){
        auto x=*packet;change(x);
        auto data=wire::encode(x,P::Attached);
        check(label,data&&client.receive(*data,roster,bound)==c::Receive::Rejected&&
              client.ready()&&client.receipt()->frame==first);
    };
    reject("wrong generation rejected before client mutation",[](auto& x){++x.assembly->generation;});
    reject("wrong group ID rejected before client mutation",[](auto& x){++x.seed.groups.front().id;});
    reject("wrong mass rejected before client mutation",[](auto& x){x.seed.bodies.back().mass+=1;});
    reject("extra unadmitted body rejected",[](auto& x){
        auto b=x.seed.bodies.back();b.key={x.seed.epoch,++x.seed.high};b.pose.p.x+=100;
        x.seed.bodies.push_back(b);
    });
    auto hidden=*packet;hidden.seed.bodies[3].noContacts=true;
    check("hidden rod not admitted",!wire::encode(hidden,P::Attached));
    auto missing=*packet;missing.seed.joints.pop_back();
    check("missing joint not admitted",!wire::encode(missing,P::Attached));
    auto altered=*packet;
    for(const auto& s:altered.seed.segments)if(s.key!=altered.assembly->anchorFeature){altered.assembly->anchorFeature=s.key;break;}
    check("wrong actual segment rejected by independently pinned anchor",altered.assembly!=packet->assembly&&
          !contract->descriptor(altered,roster,257)&&!bound.closure->anchorMatches(contract->feature,altered.assembly->anchorFeature,surface,altered));
    // Geometry closure is independent of the wire binding; descriptor pins
    // the transmitted segment ID, while anchorMatches pins the actual feature.
    check("exact local confirm/align preserves admitted assembly",client.confirmExact(*bytes,roster,bound)&&client.alignExact(*bytes,roster,bound));
    check("existing prediction advances once with full attached group",client.advance({k(2),0,0,false},roster,bound)&&client.receipt()->frame==first+1);
    check("existing exact restore stays in admitted geometry",client.restoreLocal(first,packet->geometry,roster,bound));
    // Existing field codec, CAS and renderer owner (explicit portable mock),
    // not a second transport or a live runtime proof.
    using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
    auto snap=Codec::encode(active->bound,Kind::Snapshot);
    f::a2::j3wire::Identity identity{active->bound->finalRoot->config(),
        f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}}),
        1,9,{{0,0},1,2}};
    auto verified=snap?Codec::decode(*snap,identity,{},true):Codec::Decoded{};
    c::ClientReplica replica(257,std::make_unique<R>(std::make_unique<Mock>()),true,false,contract,P::Attached,P::Attached);
    check("existing replica CAS and presentation barrier accept H",verified.value&&
          replica.stage(verified.value,*bytes,roster)==j::Code::Pending&&
          replica.pump(roster)==j::Code::Pending&&replica.pump(roster)==j::Code::Ok&&replica.interactive());
    check("actual admitted replica uses existing confirm/align paths",replica.alignAuthority(*bytes,roster)&&replica.confirmExact(*bytes,roster)&&
          replica.gameplay(roster)&&replica.gameplay(roster)->groups.size()==1);
    auto badRoster=roster;++badRoster[1].generation;
    check("actual actor generation change closes attached gameplay",!replica.gameplay(badRoster)&&!replica.advance({k(2),0,0,false},badRoster));
    check("real independent field successor created",scout.remove(1));
    auto changed=scout.installed(c::FieldInstall::Delta);
    check("old attached receipt cannot stage against successor geometry",!client.prepareCutover(*bytes,roster,changed.closure,c::FieldInstall::Delta)&&!client.ready());
    check("no old gameplay after geometry barrier",!client.gameplay(roster,changed));
    std::cout<<"CP72_ATTACHED_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP72_ATTACHED_ABORT "<<e.what()<<"\n";return 1;}}
