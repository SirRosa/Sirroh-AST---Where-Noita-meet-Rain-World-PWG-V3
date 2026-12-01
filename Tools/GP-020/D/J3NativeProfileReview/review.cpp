// CP77 changed-risk native seam tests, portable actual solver and field.
#include "fixture.h"
#include "StageFootprint32.h"
#include "J3FixedProfile32.h"
#include "J3ExactReceipt32.h"
#include "LegacyCodec.h"
using P=wire::Profile;
using namespace d32::topology;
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

static c::NPStamp stamp(const wire::Packet& p,bool authority=true){
    const auto& s=p.seed;auto m=std::find_if(s.members.begin(),s.members.end(),[&](const auto& a){return a.player==s.ownPlayer;});
    return {int32_t(s.epoch),int32_t(s.frame),int32_t(s.revision),int32_t(s.geometryRevision),int32_t(s.nativeOrigin),
            m==s.members.end()?0:int32_t(m->capsule.id),authority};
}
int main(){try{
    Fixture scout;
    check("actual canonical overhead setup",scout.init());
    auto legacy=scout.packet();check("legacy exact authority receipt setup",bool(legacy));
    auto active=scout.runtime->bundle();
    const terrain::FeatureBinding* feature=nullptr;XZ surface{};
    for(const auto& f:active->features){
        auto it=std::find_if(legacy->seed.segments.begin(),legacy->seed.segments.end(),[&](const auto& x){return x.key==f.key;});
        if(it!=legacy->seed.segments.end()&&std::abs(it->a.z-600)<.001f&&std::abs(it->b.z-600)<.001f&&it->b.x-it->a.x>100&&it->a.x<0){
            feature=&f;surface={(it->a.x+it->b.x)*.5f,it->a.z};break;
        }
    }
    check("actual canonical mount",feature&&scout.runtime->support(feature->feature,active)==feature->key);
    hybrid::Descriptor d;d.epoch=9;d.first=10;d.group=7;d.generation=3;d.feature=61;d.geometryRevision=1;
    d.anchor={surface.x,surface.z-5};
    auto coverage=active->bound->finalRoot;
    auto layout=hybrid::describe(d);auto footprints=hybrid::attachedFootprints(d);
    Fixture authority;
    check("attached actual staging setup",layout&&footprints&&authority.init(500,[&](World& w,const j::Root& staging){
        if(!clear(d,staging,coverage))return false;
        for(const auto& b:*footprints)for(const auto& p:legacy->seed.bodies){
            if(p.shape!=Shape::Capsule||!w.bindingValid(p.key))return false;
            const auto pose=w.pose(p.key);
            if(b.bounds.lo.x<pose.p.x+p.half.x&&b.bounds.hi.x>pose.p.x-p.half.x&&
               b.bounds.lo.z<pose.p.z+p.half.z&&b.bounds.hi.z>pose.p.z-p.half.z)return false;
        }
        return hybrid::stage(w,d,9);
    }));
    auto installed=authority.runtime->bundle();auto native=authority.runtime->support(feature->feature,installed);
    check("actual feature support available",bool(native));
    auto reg=authority.registry();
    for(const auto& b:layout->bodies)reg.bodies.push_back(b.key);
    for(const auto& q:layout->joints)reg.joints.push_back(q.key);
    auto group=layout->group;group.id=d.group;group.kind=Assembly::HybridPendulum;reg.groups.push_back(group);
    auto expected=std::make_shared<c::AttachedAdmission>(c::AttachedAdmission{
        installed->bound->id.content.request.world,installed->bound->id.content.request.fieldEpoch,9,
        installed->bound->id.content.origin.revision,{d.generation,*native},feature->feature,surface,group,layout->bodies,layout->joints,d.feature});
    check("attached authority owner selects exact profile",authority.runtime->admitAttached(reg,257,*expected,roster,P::Attached,P::Attached));
    auto packet=authority.runtime->captureSelected(authority.registry(),257,roster);
    auto plain=wire::encode(*legacy);
    auto bytes=packet?wire::encode(*packet,P::Attached):std::nullopt;
    check("authority selected capture fills admitted registry, no caller assembly",packet&&bytes&&plain&&
        packet->seed.groups.size()==1&&packet->seed.groups[0].id==d.group&&packet->assembly==expected->binding);
    auto base=authority.registry();base.bodies.push_back(layout->bodies[0].key);
    check("caller cannot add arbitrary assembly to selected registry",!authority.runtime->captureSelected(base,257,roster));
    auto base2=authority.registry();base2.bodies[0]=base2.bodies[1];
    check("duplicate native capsule registry rejected",!authority.runtime->captureSelected(base2,257,roster));
    auto legacyAgain=scout.runtime->captureSelected(scout.registry(),257,roster);
    const auto& g=legacy->geometry;
    legacy_wire::Packet prior{{g.world,g.fieldEpoch,g.transaction,g.job,g.activationTick,g.originChunkX,g.originChunkZ,g.digest},legacy->seed};
    check("ordinary authority and exact old v1 encoder stay byte-identical",legacyAgain&&
        wire::encode(*legacyAgain)==plain&&legacy_wire::encode(prior)==plain);
    c::TransferId channel{17,1,9,257,1,0,0};
    c::FixedProfile attached(channel,expected,P::Attached,P::Attached),legacyContract(channel);
    auto envelope=stamp(*packet),oldEnvelope=stamp(*legacy);
    check("explicit attached NP syntax and original v3 syntax",c::npSyntax(*bytes,c::AttachedNP,envelope)&&
        c::npSyntax(*plain,c::LegacyNP,oldEnvelope));
    check("unknown outer protocol and cross-profile syntax rejected",!c::npSyntax(*bytes,4,envelope)&&
        !c::npSyntax(*bytes,c::LegacyNP,envelope)&&!c::npSyntax(*plain,c::AttachedNP,oldEnvelope));
    check("legacy owner cannot adopt syntactically valid attached packet",!legacyContract.decodeNP(*bytes,c::AttachedNP,envelope,roster)&&
        !attached.decodeNP(*plain,c::LegacyNP,oldEnvelope,roster));
    check("exact independently selected owner parses attached receipt",attached.decodeNP(*bytes,c::AttachedNP,envelope,roster).has_value());
    bool mixed=false,wrongChannel=false;
    try{c::FixedProfile bad(channel,expected,P::Attached,P::Legacy);}catch(const std::invalid_argument&){mixed=true;}
    auto foreign=channel;foreign.domainEpoch++;
    try{c::FixedProfile bad(foreign,expected,P::Attached,P::Attached);}catch(const std::invalid_argument&){wrongChannel=true;}
    check("mixed and foreign owner admission refused before creation",mixed&&wrongChannel);
    ++expected->binding.generation;expected->semanticFeature=0;
    check("value owner independently deep copies expectation",attached.attached()->semanticFeature==d.feature&&
        attached.decodeNP(*bytes,c::AttachedNP,envelope,roster));
    auto badStamp=envelope;++badStamp.frame;
    check("outer frame mismatch denied before AP receipt",!attached.decodeNP(*bytes,c::AttachedNP,badStamp,roster));
    badStamp=envelope;badStamp.own=1;
    check("outer own capsule cannot identify another player",!attached.decodeNP(*bytes,c::AttachedNP,badStamp,roster));
    badStamp=envelope;badStamp.nativeOrigin=INT32_MAX;
    check("signed NP frame overflow denied",!attached.decodeNP(*bytes,c::AttachedNP,badStamp,roster));
    auto wrongRoster=roster;++wrongRoster[1].generation;
    check("exact roster generation and recipient independently pinned",!attached.decodeNP(*bytes,c::AttachedNP,envelope,wrongRoster));
    auto forged=*packet;forged.assembly->generation++;
    auto altered=wire::encode(forged,P::Attached);
    check("syntax is NOT admission: valid forged generation denied by owner",altered&&c::npSyntax(*altered,c::AttachedNP,envelope)&&
        !attached.decodeNP(*altered,c::AttachedNP,envelope,roster));
    auto headerId=channel;headerId.transaction=packet->geometry.transaction;headerId.serial=1;
    c::PartHeader header{headerId,128,0,1,{}};
    check("first part preflight accepts exact header and rejects forged or mixed profile",attached.acceptsFirst(header,*bytes,roster)&&
        !attached.acceptsFirst(header,*altered,roster)&&!attached.acceptsFirst(header,*plain,roster));
    auto other=header;other.id.pawnGeneration++;
    check("first part with wrong actual channel or tx fails",!attached.acceptsFirst(other,*bytes,roster)&&
        (++other.id.transaction,!attached.acceptsFirst(other,*bytes,roster)));
    using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
    auto snap=Codec::encode(installed->bound,Kind::Snapshot);
    f::a2::j3wire::Identity identity{installed->bound->finalRoot->config(),
        f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}}),
        1,9,{{0,0},1,2}};
    auto verified=snap?Codec::decode(*snap,identity,{},true):Codec::Decoded{};
    c::ClientReplica replica(257,std::make_unique<R>(std::make_unique<Mock>()),true,true,attached.attached(),P::Attached,P::Attached);
    check("actual replica stages and publishes with NP required",verified.value&&
        replica.stage(verified.value,*bytes,roster)==j::Code::Pending&&
        replica.pump(roster)==j::Code::Pending&&replica.pump(roster)==j::Code::Ok&&replica.presentationReady());
    check("renderer readiness alone does NOT open native prediction",!replica.interactive()&&!replica.gameplay(roster)&&
        !replica.advance({k(2),0,0,false},roster));
    check("wrong authority cannot open exact NP resume barrier",!replica.alignAuthority(*altered,roster)&&!replica.interactive());
    check("actual independent canonical geometry and exact NP align open attached domain",replica.matchesCommittedAuthority(*packet,roster)&&
        replica.alignAuthority(*bytes,roster)&&replica.interactive()&&replica.confirmExact(*bytes,roster));
    const auto bound=replica.committedBound();
    check("bad first receipt does not suspend previously admitted interactive domain",replica.stage(verified.value,*altered,roster)==j::Code::Stale&&
        replica.interactive()&&replica.committedBound()==bound);
    check("one actual existing prediction advance",replica.advance({k(2),0,0,false},roster));
    const auto* next=replica.gameplay(roster);
    auto predicted=next?attached.prediction(*packet,*next,roster):std::nullopt;
    auto np=predicted?wire::decode(*predicted,P::Attached):std::nullopt;
    check("prediction preserves exact binding and common native frame",np&&np->assembly==packet->assembly&&np->seed.frame==packet->seed.frame+1&&
        attached.decodeNP(*predicted,c::AttachedNP,stamp(*np,false),roster));
    auto invalidNext=*next;++invalidNext.geometryRevision;
    check("prediction refuses geometry drift before serialization",!attached.prediction(*packet,invalidNext,roster));
    auto invalidNext2=*next;++invalidNext2.nativeOrigin;
    check("prediction refuses changed native origin",!attached.prediction(*packet,invalidNext2,roster));
    check("exact local restore and re-align use existing NP path",replica.restore(packet->seed.frame,packet->geometry,roster)&&
        replica.alignExact(*bytes,roster));
    check("wrong observed actor generation closes actual gameplay",!replica.gameplay(wrongRoster)&&!replica.advance({k(2),0,0,false},wrongRoster));
    std::cout<<"CP77_NATIVE_PROFILE_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP77_NATIVE_PROFILE_ABORT "<<e.what()<<"\n";return 1;}}
