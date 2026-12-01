// CP77 changed-risk native seam tests, portable actual solver and field.
#include "fixture.h"
#include "StageFootprint32.h"
#include "J3FixedProfile32.h"
#include "J3AttachedAgreement32.h"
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
    auto group=layout->group;group.id=d.group;group.kind=Assembly::HybridPendulum;
    c::AttachedAdmission desired{17,1,9,1,{d.generation,{}},feature->feature,surface,group,layout->bodies,layout->joints,d.feature};
    Fixture authority;
    Key predictedKey{};
    auto stage=[&](World& w,const j::Root& staging){
        if(!clear(d,staging,coverage))return false;
        for(const auto& b:*footprints)for(const auto& p:legacy->seed.bodies){
            if(p.shape!=Shape::Capsule||!w.bindingValid(p.key))return false;
            const auto pose=w.pose(p.key);
            if(b.bounds.lo.x<pose.p.x+p.half.x&&b.bounds.hi.x>pose.p.x-p.half.x&&
               b.bounds.lo.z<pose.p.z+p.half.z&&b.bounds.hi.z>pose.p.z-p.half.z)return false;
        }
        return hybrid::stage(w,d,9);
    };
    // Real owner reservation and independently reconstructed initial field.
    auto reserve=[&](Fixture& x){
        if(!x.runtime->reserveAttached(desired,roster,P::Attached,P::Attached))return false;
        predictedKey=x.runtime->reservedAttached()->binding.anchorFeature;
        return true;
    };
    check("actual owner reserves fresh attached fixture",layout&&footprints&&authority.init(500,stage,reserve,true));
    const auto hostBound=authority.runtime->bundle()->bound;
    const auto localBound=scout.runtime->bundle()->bound;
    check("separately built canonical fields agree on initial content",
        hostBound!=localBound&&hostBound->source!=localBound->source&&hostBound->id.content==localBound->id.content);
    auto independent=c::deriveInitialAttached(desired,localBound->source,roster);
    auto actual=desired;actual.binding.anchorFeature=predictedKey;
    check("independent local field traversal derives actual native mount key without receipt",
        independent&&independent->binding.anchorFeature==predictedKey&&predictedKey.id!=d.feature);
    c::TransferId ch{17,1,9,257,1,0,0};
    auto offer=c::attachedAgreement(ch,actual,roster,hostBound->source);
    auto local=c::attachedAgreement(ch,*independent,roster,localBound->source);
    check("exact agreement across independent initial field preparations",offer&&local&&*offer==*local);
    std::cout<<"CP80_AGREEMENT_DIGEST ";
    for(auto byte:offer->contract)std::cout<<std::hex<<std::setw(2)<<std::setfill('0')<<int(byte);
    std::cout<<std::dec<<"\n";
    auto wrong=desired;wrong.feature.halo[0].revision++;
    check("forged canonical halo does not derive local expectation",!c::deriveInitialAttached(wrong,localBound->source,roster));
    wrong=desired;wrong.binding.anchorFeature=predictedKey;
    check("local expected key cannot be supplied by incoming receipt",!c::deriveInitialAttached(wrong,localBound->source,roster));
    wrong=desired;wrong.group.joints[0]=wrong.group.bodies[0];wrong.joints[0].key=wrong.group.bodies[0];
    check("duplicate authored body or joint key refused",!c::deriveInitialAttached(wrong,localBound->source,roster));
    auto mismatch=[&](const char* label,auto change){
        auto x=*independent;change(x);
        auto different=c::attachedAgreement(ch,x,roster,localBound->source);
        check(label,!different||*different!=*offer);
    };
    mismatch("different semantic feature digest",[](auto& x){++x.semanticFeature;});
    mismatch("different mount generation digest",[](auto& x){++x.binding.generation;});
    mismatch("different surface digest",[](auto& x){x.surface.x+=1;});
    mismatch("different mass digest",[](auto& x){x.bodies[2].mass+=1;});
    mismatch("different initial pose digest",[](auto& x){x.bodies[1].pose.p.x+=1;});
    mismatch("different local joint anchor digest",[](auto& x){x.joints[0].localB.x+=1;});
    mismatch("nonfinite descriptor fails before digest",[](auto& x){x.bodies[1].mass=std::numeric_limits<float>::quiet_NaN();});
    auto stale=roster;++stale[1].generation;
    check("channel generation cannot be silently replaced",!c::attachedAgreement(ch,*independent,stale,localBound->source));
    auto wrongRecipient=ch;wrongRecipient.player=256;
    auto hostOffer=c::attachedAgreement(wrongRecipient,*independent,roster,localBound->source);
    check("digest bound to exact recipient not reusable for other player",hostOffer&&*hostOffer!=*offer&&
        !c::exactAttachedReady(*offer,*hostOffer,ch));
    // Portable handles test value semantics only, NOT actual UE observation.
    struct Handle{uint64_t id;bool valid()const noexcept{return id!=0;}bool operator==(const Handle&)const=default;};
    c::ClientRosterObservation<Handle> observed{{{{256,1,{101},{102},false},{257,1,{103},{104},true}}}};
    check("exact independently expected profile and actor observations",c::acceptAttachedAgreement(*offer,*local,roster,observed));
    auto wrongActor=observed;wrongActor.members[1].generation++;
    check("stale actual actor incarnation values deny admission",!c::acceptAttachedAgreement(*offer,*local,roster,wrongActor));
    wrongActor=observed;wrongActor.members[0].local=true;wrongActor.members[1].local=false;
    check("wrong actual local role denies admission",!c::acceptAttachedAgreement(*offer,*local,roster,wrongActor));
    auto forged=*offer;forged.contract[0]^=1;
    check("forged profile or contract echo refused",!c::acceptAttachedAgreement(forged,*local,roster,observed)&&
         !c::exactAttachedReady(*offer,forged,ch));
    forged=*offer;forged.protocol=3;
    check("no legacy acknowledgement downgrade",!c::acceptAttachedAgreement(forged,*local,roster,observed)&&
        !c::exactAttachedReady(*offer,forged,ch));
    check("exact ready value correlation only",c::exactAttachedReady(*offer,*local,ch));
    auto foreign=ch;++foreign.pawnGeneration;
    check("ready cannot cross actual owner incarnation",!c::exactAttachedReady(*offer,*local,foreign));
    // No publication is possible yet: offer correlation is NOT actual
    // renderer readiness or NP permission. Existing reserve remains owner.
    check("valid echo alone cannot release pending common world",authority.clock->attachedPending()&&
         !authority.runtime->captureSelected(authority.registry(),257,roster)&&!authority.runtime->interactive());
    authority.mock->holdVisibility=false;
    for(int i=0;i<4;++i)authority.runtime->pump();
    check("actual owner finalizes using existing field/render/clock barrier",authority.runtime->finalizeAttached(authority.registry(),257,roster,authority.ev));
    auto packet=authority.runtime->captureSelected(authority.registry(),257,roster);
    c::FixedProfile contract(ch,std::make_shared<const c::AttachedAdmission>(*independent),P::Attached,P::Attached);
    auto bytes=packet?wire::encode(*packet,P::Attached):std::nullopt;
    check("independent negotiated contract admits actual published full assembly",
         packet&&bytes&&contract.decodeNP(*bytes,c::AttachedNP,stamp(*packet),roster));
    auto altered=*packet;++altered.assembly->generation;
    auto forgedBytes=wire::encode(altered,P::Attached);
    check("accepted exact agreement is not a waiver of later receipt identity",forgedBytes&&
         !contract.decodeNP(*forgedBytes,c::AttachedNP,stamp(altered),roster));
    std::cout<<"CP80_AGREEMENT_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP80_AGREEMENT_ABORT "<<e.what()<<"\n";return 1;}}
