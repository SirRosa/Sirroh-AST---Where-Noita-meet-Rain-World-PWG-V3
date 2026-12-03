// CP114 changed-risk only: exact generated R07 resolver, attached + legacy.
#include "fixture.h"
#include "J3AttachedFixture32.h"
#include "J3FixedProfile32.h"
#include "CP114IndependentOracle.h"
using P=wire::Profile;
using namespace d32::topology;
using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;

static void inspect(c::ClientReplica& replica,const j::BoundLease& lease,const wire::Packet& packet,const char* label){
    auto witness=topology::FrozenDomain::fromAuthority(packet.seed);
    auto closure=c::GeometryClosure::deriveVerified(lease);
    check("setup separate native witness and closure",witness&&closure&&closure->matches(packet));
    size_t count=0;std::set<uint64_t> ids;
    for(const auto& [owner,chunk]:lease->finalRoot->chunks()){
        (void)chunk;
        auto contour=lease->finalRoot->derived(owner);if(!contour)continue;
        for(const auto& d:contour->runs){
            j::FeatureKey feature{lease->id.content.request.fieldEpoch,owner,contour->dependencies,
                d.a,d.direction,lease->id.content.origin.revision};
            auto expected=oracle(lease,feature,d,packet);
            auto actual=replica.support(lease,feature,d,roster);
            const auto* live=replica.gameplay(roster);
            check(label,expected&&actual==expected&&closure->exactSegment(feature,d,packet)==expected&&
                witness->binding(*expected)&&live&&std::count_if(live->segments.begin(),live->segments.end(),
                    [&](const auto& s){return s.key==*expected&&shapeEq(lease,owner,d,s);})==1&&ids.insert(expected->id).second);
            ++count;
        }
    }
    check("complete distinct canonical contour mapping",count==packet.seed.segments.size()&&ids.size()==count);
    std::cout<<"CP114_ORACLE_RUNS "<<label<<" count="<<count<<"\n";
}
static void attached(){
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    auto authored=c::authoredAttachedFixture(local,spec,roster);
    auto expected=authored?c::deriveInitialAttached(authored->unbound,local,roster):std::nullopt;
    check("setup independently derived fixed attached contract",expected&&expected->fixedContent);
    Fixture h;
    auto stage=[&](World& w,const j::Root& staging){
        if(!staging||staging->chunks().size()!=local->base->chunks().size())return false;
        for(const auto& [key,chunk]:staging->chunks()){
            auto old=local->base->chunks().find(key);
            if(old==local->base->chunks().end()||old->second->stamp()!=chunk->stamp())return false;
            for(uint16_t z=0;z<128;++z)for(uint16_t x=0;x<128;++x)
                if(old->second->at(x,z)!=chunk->at(x,z))return false;
        }
        return c::stageAuthoredAttached(w,*authored,roster);
    };
    auto reserve=[&](Fixture& x){return x.runtime->reserveAttached(authored->unbound,roster,P::Attached,P::Attached);};
    check("setup actual R07 common attached owner",h.init(500,stage,reserve,true));
    h.mock->holdVisibility=false;
    for(int i=0;i<4;++i)h.runtime->pump();
    check("setup existing neutral finalize",h.runtime->finalizeAttached(h.registry(),257,roster,h.ev));
    auto host=h.runtime->bundle()->bound;
    auto packet=h.runtime->captureSelected(h.registry(),257,roster);
    auto raw=Codec::encode(host,Kind::Snapshot);
    auto bytes=packet?wire::encode(*packet,P::Attached):std::nullopt;
    check("setup exact attached snapshot and packet",raw&&bytes&&packet->assembly&&
        packet->assembly->anchorFeature==expected->binding.anchorFeature&&host->id.content==local->id);
    auto contract=std::make_shared<const c::AttachedAdmission>(*expected);
    f::a2::j3wire::Identity id{host->finalRoot->config(),reg,1,9,{{0,0},1,2}};
    auto verified=Codec::decode(*raw,id,{},true);
    check("setup independent replica decoded field",verified.value&&verified.value->bound()!=host);
    const auto anchor=expected->feature;
    auto contour=host->finalRoot->derived(anchor.owner);
    auto run=std::find_if(contour->runs.begin(),contour->runs.end(),[&](const auto& x){return x.a==anchor.start&&x.direction==anchor.direction;});
    check("setup exact full anchor descriptor",run!=contour->runs.end());
    const auto d=*run;
    c::ClientReplica replica(257,std::make_unique<R>(std::make_unique<Mock>()),true,true,contract,P::Attached,P::Attached);
    check("no committed lease denies",!replica.support({},anchor,d,roster));
    auto altered=*packet;altered.geometry.digest[0]^=1;
    auto forged=wire::encode(altered,P::Attached);
    check("existing fixed digest denies otherwise wire-valid receipt",forged&&wire::decode(*forged,P::Attached)&&
        replica.stage(verified.value,*forged,roster)!=j::Code::Pending&&!replica.committedBound());
    check("stage exact attached profile",replica.stage(verified.value,*bytes,roster)==j::Code::Pending);
    check("before CAS remains closed",!replica.support({},anchor,d,roster));
    check("actual local CAS",replica.pump(roster)==j::Code::Pending);
    auto lease=replica.committedBound();
    check("current lease distinct from host, exact digest",lease&&lease!=host&&lease->finalRoot!=host->finalRoot&&
        replica.matchesCommittedAuthority(*packet,roster));
    check("before presentation denies current and foreign lease",!replica.support(lease,anchor,d,roster)&&!replica.support(host,anchor,d,roster));
    check("presentation alone still denies until portable NP",replica.pump(roster)==j::Code::Ok&&replica.presentationReady()&&
        !replica.npAuthorized()&&!replica.support(lease,anchor,d,roster));
    check("existing portable exact NP alignment",replica.alignAuthority(*bytes,roster)&&replica.interactive());
    const auto* live=replica.gameplay(roster);
    check("attached bodies and group remain admitted",live&&live->bodies.size()==5&&live->joints.size()==2&&live->groups.size()==1);
    auto before=wire::encode({packet->geometry,*live,packet->assembly},P::Attached);
    const auto hash=h.w.stateHash(),tick=h.w.tick();
    inspect(replica,lease,*packet,"attached exact full descriptor vs independent C oracle");
    auto closure=c::GeometryClosure::deriveVerified(lease);
    const auto anchorKey=replica.support(lease,anchor,d,roster);
    check("existing anchor and new resolver agree",anchorKey&&*anchorKey==expected->binding.anchorFeature&&
        closure->anchorMatches(anchor,*anchorKey,expected->surface,*packet));
    auto far=expected->surface;far.z+=10;
    check("anchor point gate preserved",!closure->anchorMatches(anchor,*anchorKey,far,*packet));
    auto wrong=d;wrong.ghostBefore.x++;
    check("full descriptor ghost mismatch rejected",!replica.support(lease,anchor,wrong,roster)&&!closure->exactSegment(anchor,wrong,*packet));
    wrong=d;wrong.ghostAfter.z++;
    check("full descriptor opposite ghost mismatch rejected",!replica.support(lease,anchor,wrong,roster));
    auto badKey=anchor;badKey.originRevision++;
    check("wrong origin rejected",!replica.support(lease,badKey,d,roster));
    check("foreign canonical-equal lease denied while ready",!replica.support(host,anchor,d,roster));
    const auto* after=replica.gameplay(roster);
    check("lookup does not advance or mutate live seed or authority",before&&after&&
        wire::encode({packet->geometry,*after,packet->assembly},P::Attached)==before&&h.w.stateHash()==hash&&h.w.tick()==tick);
    check("fixed content denies altered authority",!replica.matchesCommittedAuthority(altered,roster));
    // Fixed attached tx1 does not authorize removal/cutover; never emulate
    // destruction or call a legacy resolver to open this attached owner.
    auto successor=*packet;successor.geometry.transaction++;
    check("attached profile refuses changed transaction",!replica.matchesCommittedAuthority(successor,roster));
    auto stale=roster;stale[1].generation++;
    check("actual roster mismatch denies support and closes gameplay",!replica.support(lease,anchor,d,stale)&&!replica.gameplay(roster));
    check("retired owner cannot reopen lookup",!replica.support(lease,anchor,d,roster));
}
static void legacy(){
    Fixture h;check("setup generated R07 legacy compatibility",h.init());
    auto host=h.runtime->bundle()->bound;auto packet=h.packet();
    auto bytes=packet?wire::encode(*packet,P::Legacy):std::nullopt;
    auto raw=Codec::encode(host,Kind::Snapshot);
    check("setup legacy wire and snapshot",bytes&&raw);
    f::a2::j3wire::Identity id{host->finalRoot->config(),
        f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}}),1,9,{{0,0},1,2}};
    auto verified=Codec::decode(*raw,id,{},true);
    c::ClientReplica replica(257,std::make_unique<R>(std::make_unique<Mock>()),true,true);
    check("legacy exact admission unchanged",verified.value&&replica.stage(verified.value,*bytes,roster)==j::Code::Pending&&
        replica.pump(roster)==j::Code::Pending&&replica.pump(roster)==j::Code::Ok&&replica.alignAuthority(*bytes,roster));
    inspect(replica,replica.committedBound(),*packet,"legacy exact descriptor on generated R07");
    auto lease=replica.committedBound();const auto& selected=h.runtime->bundle()->features.front();
    replica.suspend();
    check("suspension denies previously valid lookup",!replica.support(lease,selected.feature,selected.descriptor,roster));
}
int main(){try{attached();legacy();std::cout<<"CP114_RESOLVER "<<total<<"/"<<total<<" PASS; exact generated R07; PortableMock; UE/AST/MP NOT_RUN\n";return 0;}
catch(const std::exception& e){std::cerr<<"CP114_ABORT "<<e.what()<<"\n";return 1;}}
