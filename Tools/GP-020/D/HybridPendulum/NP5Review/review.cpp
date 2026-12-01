// H reciprocal B022 triage; exact CP85 generated portable common owner.
// No UE archive/transport emulation, no second runtime authority, no fake
// frame or client game result. Focus late first receipt and payload cost.
#include "fixture.h"
#include "J3AttachedFixture32.h"
#include "J3FixedProfile32.h"
#include "NPCompact32.h"
#include "Physics2D/GP020HybridPendulum/Presentation32.h"
using P=wire::Profile;
using namespace d32::topology;
static c::NPStamp stamp(const wire::Packet& p,bool authority=true){
    const auto& s=p.seed;auto m=std::find_if(s.members.begin(),s.members.end(),[&](const auto& a){return a.player==s.ownPlayer;});
    return {int32_t(s.epoch),int32_t(s.frame),int32_t(s.revision),int32_t(s.geometryRevision),int32_t(s.nativeOrigin),
            m==s.members.end()?0:int32_t(m->capsule.id),authority};
}
static size_t report(const char* role,const wire::Packet& p,const wire::Bytes& bytes,uint8_t protocol){
    const auto& s=p.seed;
    std::cout<<"NP_PAYLOAD role="<<role<<" protocol="<<unsigned(protocol)<<" frame="<<s.frame<<" recipient="<<s.ownPlayer
             <<" segments="<<s.segments.size()<<" bodies="<<s.bodies.size()<<" joints="<<s.joints.size()<<" groups="<<s.groups.size()
             <<" members="<<s.members.size()<<" bytes="<<bytes.size()<<" bits="<<bytes.size()*8<<"\n";
    return bytes.size();
}
int main(){try{
    // Ordinary control uses the already generated fixture with overhead;
    // compare identical terrain size, not actual B021 floor-only log bytes.
    Fixture ordinary;
    check("actual ordinary portable authority fixture",ordinary.init(500));
    check("ordinary common frame52 reached",ordinary.step(51)&&ordinary.w.tick()==52);
    auto legacy=ordinary.packet();
    auto old=legacy?wire::encode(*legacy,P::Legacy):std::nullopt;
    check("actual legacy control exact NP3 syntax",legacy&&old&&c::npSyntax(*old,c::LegacyNP,stamp(*legacy)));
    auto oldSize=report("ordinary_same_overhead",*legacy,*old,c::LegacyNP);
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    auto a=c::authoredAttachedFixture(local,spec,roster);
    auto expected=a?c::deriveInitialAttached(a->unbound,local,roster):std::nullopt;
    check("independent exact authored profile and geometry",expected&&expected->fixedContent);
    Fixture h;
    auto stage=[&](World& w,const j::Root& staging){
        if(!staging||staging->chunks().size()!=local->base->chunks().size())return false;
        for(const auto& [key,chunk]:staging->chunks()){
            auto old=local->base->chunks().find(key);
            if(old==local->base->chunks().end()||old->second->stamp()!=chunk->stamp())return false;
            for(uint16_t z=0;z<128;++z)for(uint16_t x=0;x<128;++x)
                if(old->second->at(x,z)!=chunk->at(x,z))return false;
        }
        return c::stageAuthoredAttached(w,*a,roster);
    };
    auto reserve=[&](Fixture& x){return x.runtime->reserveAttached(a->unbound,roster,P::Attached,P::Attached);};
    check("one actual pending attached authority",h.init(500,stage,reserve,true)&&h.clock->attachedPending());
    bool noEarly=true;
    // B022 finalized at common52. Keep actual field visibility held and
    // submit actual neutral two-member intents on the existing clock.
    for(uint64_t f=2;f<=52;++f){
        auto n=h.clock->nextNative();
        for(auto& m:roster)if(h.clock->submit(n,{m.capsule,0,0,false})!=SubmitResult::Accepted)throw std::runtime_error("neutral input");
        if(!h.step(1))throw std::runtime_error("real pending step");
        h.runtime->pump();
        noEarly &= !h.runtime->captureSelected(h.registry(),257,roster);
    }
    check("no attached NP receipt before actual delayed finalize52",noEarly&&h.w.tick()==52&&h.clock->attachedPending());
    h.mock->holdVisibility=false;
    for(int i=0;i<4;++i)h.runtime->pump();
    check("actual finalize52 after render mock releases",h.runtime->finalizeAttached(h.registry(),257,roster,h.ev)&&h.w.tick()==52);
    c::TransferId ch{17,1,9,257,1,0,0};
    c::FixedProfile contract(ch,std::make_shared<const c::AttachedAdmission>(*expected),P::Attached,P::Attached);
    size_t minSize=SIZE_MAX,maxSize=0;bool all=true,mixed=false;
    for(uint64_t f=52;f<=112;++f){
        if(f>52){
            auto n=h.clock->nextNative();
            for(auto& m:roster)if(h.clock->submit(n,{m.capsule,0,0,false})!=SubmitResult::Accepted)throw std::runtime_error("neutral input after finalize");
            if(!h.step(1))throw std::runtime_error("actual post-finalize step");
        }
        for(uint64_t player:{256ull,257ull}){
            auto packet=h.runtime->captureSelected(h.registry(),player,roster);
            auto bytes=packet?wire::encode(*packet,P::Attached):std::nullopt;
            if(!packet||!bytes||!c::npSyntax(*bytes,c::AttachedNP,stamp(*packet))||packet->seed.frame!=f){all=false;continue;}
            if(player==257){
                all&=bool(contract.decodeNP(*bytes,c::AttachedNP,stamp(*packet),roster));
                mixed|=bool(contract.decodeNP(*bytes,c::LegacyNP,stamp(*packet),roster));
            }
            minSize=std::min(minSize,bytes->size());maxSize=std::max(maxSize,bytes->size());
            if(f==52||f==53||f==112)report(player==256?"attached_host":"attached_remote",*packet,*bytes,c::AttachedNP);
        }
    }
    check("actual 61 frames and both recipients exact NP5 syntax, remote independent admission",all&&h.w.tick()==112);
    check("no accidental legacy acceptance after delayed startup",!mixed);
    check("actual topology payload size stable and larger than same terrain NP3",minSize==maxSize&&minSize>oldSize&&maxSize<=wire::profileCap(P::Attached));
    std::cout<<"NP_PAYLOAD_DELTA topology_only_legacy_bytes="<<oldSize<<" topology_only_attached_bytes="<<minSize<<" delta_bytes="<<(minSize-oldSize)
             <<" attached_bits="<<minSize*8<<" cap="<<wire::profileCap(P::Attached)<<"\n";
    // Independent jump-height control on the already constructed actual
    // ordinary world with the SAME floor/overhead/capsule. Do not alter H
    // authority or the approved native pilot. This measures a straight
    // vertical floor launch; not a theorem about moving/corner contacts,
    // a claim of native AST jump magnitude, or a proposed SLA.
    const auto jumper=k(2);
    const auto takeoff=ordinary.w.pose(jumper);
    const auto floor=ordinary.w.ground(jumper);
    check("actual same-terrain neutral capsule has floor support before vertical probe",
        floor.support.id&&floor.nz>=.7f&&std::abs(takeoff.v.z)<.1f);
    const float pawnHalf=roster[1].half;
    float peakZ=takeoff.p.z,peakVz=0;
    bool leftSupport=false,landedAgain=false;
    for(int i=0;i<100;++i){
        auto n=ordinary.clock->nextNative();
        if(ordinary.clock->submit(n,{k(1),0,0,false})!=SubmitResult::Accepted||
           ordinary.clock->submit(n,{jumper,0,i==0?700.f:0.f,false})!=SubmitResult::Accepted||
           !ordinary.step(1))throw std::runtime_error("real vertical control step");
        const auto q=ordinary.w.pose(jumper);
        peakZ=std::max(peakZ,q.p.z);peakVz=std::max(peakVz,q.v.z);
        const auto support=ordinary.w.ground(jumper);
        if(!support.support.id)leftSupport=true;
        if(leftSupport&&support.support.id&&std::abs(q.v.z)<.1f)landedAgain=true;
    }
    const auto neutralBob=h.w.pose(k(12));
    const auto half=a->descriptor.payloadHalf;
    // At this near-horizontal neutral pose, centered upright capsule top
    // landing requires center = payload top + capsule half-height.
    const float top=neutralBob.p.z+std::abs(std::sin(neutralBob.angle))*half.x+
                    std::abs(std::cos(neutralBob.angle))*half.z;
    const float centeredLanding=top+pawnHalf;
    const float deficit=centeredLanding-peakZ;
    check("actual maximum bounded vertical input launches and returns to floor",
        peakVz>100&&peakZ>takeoff.p.z+100&&leftSupport&&landedAgain);
    check("neutral H payload actual top measured, same terrain and capsule height",
        std::abs(neutralBob.angle)<.01f&&std::isfinite(top)&&std::isfinite(deficit)&&pawnHalf==80);
    std::cout<<"H_VERTICAL_REACH_CONTROL takeoff_center_cm="<<takeoff.p.z
             <<" peak_center_cm="<<peakZ<<" actual_peak_vz_cmps="<<peakVz
             <<" payload_top_cm="<<top<<" centered_landing_center_cm="<<centeredLanding
             <<" centered_landing_deficit_cm="<<deficit<<" landed_again="<<landedAgain<<"\n";
    // No PASS/FAIL threshold for reach: this is a measured geometric
    // sensitivity on one neutral layout, not a rider support test.
    // Changed-risk: CP87 peer packer on actual moving and contacting
    // assembly. Do not copy or replace D8's encoding implementation.
    // Test oracle uses actual world positions only to choose ordinary bounded
    // two-member input commands; not AST/real network MP.
    namespace compact=c::npcompact;
    size_t minPacked=SIZE_MAX,maxPacked=0,maxContactPacked=0,packedSamples=0;
    float impulses[2]={},maxBobSpeed=0,maxBobOmega=0;
    bool roundTrip=true;
    const auto rod=k(11),bob=k(12);
    // Independent portable receiver / presentation coherence measurement.
    // The UE H2 visual path uses latest admitted authority, not speculative
    // body state. A 12-tick sample is a deliberate sensitivity probe, NOT
    // measured network latency or a proposed gameplay error tolerance.
    std::unique_ptr<c::ClientReplica> replica;
    std::optional<hybrid::PresentationPair> displayed;
    wire::Bytes displayedBytes;
    uint64_t startFrame=0;
    int phaseRole=-1,leadSamples=0;
    bool projectedAll=true,finishedLead=false;
    float maxPredRodError=0,maxPredBobError=0,maxDisplayBobGap=0,maxDisplayRodGap=0;
    float maxSupportVelocityError=0;
    int supportSamples=0;
    auto ownerIdentity=[&](uint64_t player){
        const auto bound=h.runtime->bundle()->bound;
        return hybrid::CommittedIdentity{a->descriptor.epoch,h.w.tick(),h.w.rev(),bound->id.content.geometryRevision,
            bound->id.content.origin.revision,expected->group.id,expected->binding.generation,
            expected->semanticFeature,player,h.clock->origin()};
    };
    auto poseIn=[](const topology::Seed& seed,Key body)->std::optional<Pose>{
        auto it=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& b){return b.key==body;});
        return it==seed.bodies.end()?std::nullopt:std::optional<Pose>(it->pose);
    };
    auto distance=[](XZ a,XZ b){return std::hypot(a.x-b.x,a.z-b.z);};
    auto stepMotion=[&](Input host,Input client){
        std::optional<Pose> predRod,predBob;
        if(replica&&!finishedLead){
            if(!replica->advance(client,roster))throw std::runtime_error("portable client next prediction");
            const auto* pred=replica->gameplay(roster);
            if(!pred||pred->frame!=h.w.tick()+1)throw std::runtime_error("prediction common frame");
            predRod=poseIn(*pred,rod);predBob=poseIn(*pred,bob);
            if(!predRod||!predBob)throw std::runtime_error("predicted bodies");
            auto ground=replica->ground(k(2),roster);
            if(ground.support==rod||ground.support==bob){
                const auto& q=ground.support==rod?*predRod:*predBob;
                const XZ offset{ground.point.x-q.p.x,ground.point.z-q.p.z};
                const XZ velocity{q.v.x-q.omega*offset.z,q.v.z+q.omega*offset.x};
                maxSupportVelocityError=std::max(maxSupportVelocityError,distance(velocity,ground.pointVelocity));
                ++supportSamples;
            }
        }
        const auto n=h.clock->nextNative();
        if(h.clock->submit(n,host)!=SubmitResult::Accepted||h.clock->submit(n,client)!=SubmitResult::Accepted)
            throw std::runtime_error("motion input admission");
        std::vector<PairSample> pairs{{k(1),rod},{k(1),bob},{k(2),rod},{k(2),bob}};
        if(!h.runtime->step(n,h.ev,nullptr,&pairs).stepped)throw std::runtime_error("motion common step");
        bool contact=false,clientContact=false;
        for(size_t i=0;i<pairs.size();++i){
            impulses[i/2]+=pairs[i].contact.impulse;
            const bool hit=pairs[i].contact.points>0&&pairs[i].contact.impulse>0;
            contact|=hit;clientContact|=i>=2&&hit;
        }
        auto body=h.w.pose(bob);
        maxBobSpeed=std::max(maxBobSpeed,std::hypot(body.v.x,body.v.z));
        maxBobOmega=std::max(maxBobOmega,std::abs(body.omega));
        auto registry=h.registry();for(auto& m:registry.members)m.lastCommand=h.w.tick();
        for(uint64_t player:{256ull,257ull}){
            auto packet=h.runtime->captureSelected(registry,player,roster);
            auto raw=packet?wire::encode(*packet,P::Attached):std::nullopt;
            auto packed=raw?compact::pack(*raw):std::nullopt;
            auto unpacked=packed?compact::unpack(*packed,raw->size()):std::nullopt;
            if(!packet||!raw||!packed||!unpacked||*raw!=*unpacked||
               !c::npSyntax(*unpacked,c::AttachedNP,stamp(*packet))||
               (player==257&&!contract.decodeNP(*unpacked,c::AttachedNP,stamp(*packet),roster))){roundTrip=false;continue;}
            minPacked=std::min(minPacked,packed->size());maxPacked=std::max(maxPacked,packed->size());++packedSamples;
            if(contact)maxContactPacked=std::max(maxContactPacked,packed->size());
            const auto current=ownerIdentity(player);
            auto view=hybrid::projectCommitted(a->descriptor,packet->seed,current,Assembly::HybridPendulum);
            projectedAll &= view&&hybrid::nearXZ(view->rod.p,h.w.pose(rod).p)&&hybrid::nearXZ(view->payload.p,body.p)&&
                            hybrid::nearXZ(view->payload.v,body.v)&&hybrid::nearScalar(view->payload.angle,body.angle);
            if(player!=257)continue;
            if(!replica&&phaseRole==1&&clientContact&&std::hypot(body.v.x,body.v.z)>20){
                using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
                auto bound=h.runtime->bundle()->bound;
                auto snap=Codec::encode(bound,Kind::Snapshot);
                f::a2::j3wire::Identity identity{bound->finalRoot->config(),reg,1,9,{{0,0},1,2}};
                auto verified=snap?Codec::decode(*snap,identity,{},true):Codec::Decoded{};
                replica=std::make_unique<c::ClientReplica>(257,std::make_unique<R>(std::make_unique<Mock>()),true,true,
                    contract.attached(),P::Attached,P::Attached);
                check("actual moving compressed receipt stages independent canonical client replica",verified.value&&view&&
                    replica->stage(verified.value,*unpacked,roster)==j::Code::Pending&&
                    replica->pump(roster)==j::Code::Pending&&replica->pump(roster)==j::Code::Ok&&replica->presentationReady());
                check("display readiness alone does not permit client prediction or ground query",
                    !replica->interactive()&&!replica->gameplay(roster)&&!replica->ground(k(2),roster).support.id);
                check("actual moving receipt admits explicit portable NP alignment",replica->matchesCommittedAuthority(*packet,roster)&&
                    replica->alignAuthority(*unpacked,roster)&&replica->interactive()&&replica->confirmedFrame()==h.w.tick());
                displayed=*view;displayedBytes=*unpacked;startFrame=h.w.tick();
            }else if(predBob&&predRod&&!finishedLead){
                ++leadSamples;
                maxPredRodError=std::max(maxPredRodError,distance(predRod->p,h.w.pose(rod).p));
                maxPredBobError=std::max(maxPredBobError,distance(predBob->p,body.p));
                maxDisplayRodGap=std::max(maxDisplayRodGap,distance(predRod->p,displayed->rod.p));
                maxDisplayBobGap=std::max(maxDisplayBobGap,distance(predBob->p,displayed->payload.p));
                if(leadSamples==12){
                    auto oldPacket=contract.decode(displayedBytes,roster);
                    check("retained historical presentation cannot satisfy current owner frame",oldPacket&&
                        !hybrid::projectCommitted(a->descriptor,oldPacket->seed,current,Assembly::HybridPendulum));
                    check("real later compressed authority realigns existing replica",replica->alignAuthority(*unpacked,roster)&&
                        replica->confirmedFrame()==h.w.tick()&&replica->interactive());
                    const auto* at=replica->gameplay(roster);
                    auto now=at?poseIn(*at,bob):std::nullopt;
                    check("post-correction predicted body agrees with fresh actual authority presentation",
                        view&&at&&at->frame==h.w.tick()&&now&&hybrid::nearXZ(now->p,view->payload.p));
                    replica->closeMembership();
                    check("closed membership disables portable motion and support",
                        !replica->interactive()&&!replica->gameplay(roster)&&!replica->advance(client,roster)&&
                        !replica->ground(k(2),roster).support.id);
                    finishedLead=true;
                }
            }
        }
    };
    auto neutral=[](Key who){return Input{who,0,0,false};};
    auto move=[&](Key who,float target,float jump=0.f){
        const float dx=target-h.w.pose(who).p.x;
        const float speed=std::clamp(dx*4.f,-350.f,350.f);
        return Input{who,std::abs(dx)>2?speed:0.f,jump,std::abs(dx)>2};
    };
    auto act=[&](int role,int frames,bool approach,bool doJump){
        phaseRole=role;auto who=k(role+1);bool jumped=false;
        for(int i=0;i<frames;++i){
            auto target=approach?h.w.pose(bob).p.x+40.f:-1070.f;
            const auto pose=h.w.pose(who);
            const bool canJump=doJump&&!jumped&&std::abs(pose.p.x-target)<30&&h.w.ground(who).support.id;
            auto in=move(who,target,canJump?550.f:0.f);jumped|=canJump;
            if(role==0)stepMotion(in,neutral(k(2)));else stepMotion(neutral(k(1)),in);
        }
        if(doJump)std::cout<<"H_CONTACT_PHASE role="<<role<<" jumped="<<jumped<<" pawn_x="<<h.w.pose(who).p.x
                            <<" bob_x="<<h.w.pose(bob).p.x<<" accumulated_impulse="<<impulses[role]<<"\\n";
        return !doJump||jumped;
    };
    const bool hostJump=act(0,240,true,true);
    const bool hostRetreat=act(0,220,false,false);
    const bool clientJump=act(1,360,true,true);
    check("actual two separate member jump/contact campaigns using existing common owner",
          hostJump&&hostRetreat&&clientJump&&impulses[0]>0&&impulses[1]>0&&maxBobSpeed>1&&maxBobOmega>.001f);
    check("all actual moving/contact receipt bytes survive exact CP87 roundtrip both recipients",
          roundTrip&&packedSamples==2*(240+220+360)&&maxContactPacked>0);
    check("actual moving receipts remain smaller than raw attached bytes",
          maxPacked<minSize&&minPacked<=maxPacked);
    std::cout<<"H_CP87_MOTION samples="<<packedSamples<<" raw="<<minSize<<" packed_min="<<minPacked
             <<" packed_max="<<maxPacked<<" contact_packed_max="<<maxContactPacked
             <<" host_impulse_ns="<<impulses[0]<<" client_impulse_ns="<<impulses[1]
             <<" max_bob_speed_cmps="<<maxBobSpeed<<" max_bob_omega="<<maxBobOmega<<"\\n";
    check("all actual authority receipts project exact owned rod/payload poses",projectedAll);
    check("completed 12 actual predictive forward samples and real correction",finishedLead&&leadSamples==12&&startFrame>0&&
        std::isfinite(maxPredRodError)&&std::isfinite(maxPredBobError)&&std::isfinite(maxDisplayBobGap)&&std::isfinite(maxDisplayRodGap));
    // No fabricated H02/H03 acceptance: presentation offset is measured
    // without setting a tolerance. Support samples may be absent.
    if(supportSamples)check("predicted support point velocity comes from actual retained body state",maxSupportVelocityError<=.01f);
    std::cout<<"H_PRESENTATION_LEAD start_frame="<<startFrame<<" samples="<<leadSamples
             <<" max_pred_rod_error_cm="<<maxPredRodError<<" max_pred_bob_error_cm="<<maxPredBobError
             <<" max_stale_visual_rod_gap_cm="<<maxDisplayRodGap<<" max_stale_visual_bob_gap_cm="<<maxDisplayBobGap
             <<" support_samples="<<supportSamples<<" max_support_velocity_error_cmps="<<maxSupportVelocityError<<"\n";
    std::cout<<"HYBRID_NP5_REVIEW_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"HYBRID_NP5_REVIEW_ABORT "<<e.what()<<"\n";return 1;}}
