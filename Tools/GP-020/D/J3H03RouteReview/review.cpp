// CP109 actual Box2D on the ORIGINAL row60 fixture, native-shaped B043
// starts. A route feasibility discriminator, not a replay of UE input timing.
#include "h03_fixture.h"
#include "J3AttachedFixture32.h"
using P=wire::Profile;
using namespace d32::topology;
int main(){try{
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    auto a=local?c::authoredAttachedFixture(local,spec,roster):std::nullopt;
    check("original canonical attached fixture unchanged",a&&spec.overhead==60&&spec.mountX==-640);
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
    check("actual B043 shaped initial capsules and owner",h.init(500,stage,reserve,true)&&h.clock->attachedPending());
    const auto host=k(1),client=k(2),rod=k(11),bob=k(12);
    auto tick=[&](Key who={},float speed=0,float jump=0){
        auto n=h.clock->nextNative();
        for(const auto& m:roster){
            Input in{m.capsule,m.capsule==who?speed:0.f,m.capsule==who?jump:0.f,m.capsule==who&&std::abs(speed)>0};
            if(h.clock->submit(n,in)!=SubmitResult::Accepted)throw std::runtime_error("real input admission");
        }
        if(!h.step(1))throw std::runtime_error("real common step");
    };
    for(int i=0;i<51;++i){tick();h.runtime->pump();}
    h.mock->holdVisibility=false;for(int i=0;i<4;++i)h.runtime->pump();
    check("actual original attached owner finalizes at common52",h.runtime->finalizeAttached(h.registry(),257,roster,h.ev)&&h.w.tick()==52);
    const auto mount=h.w.pose(bob).p.x;
    const auto floor=h.w.ground(client).support;
    check("both real capsules settled on same floor",floor.id&&h.w.ground(host).support==floor&&
         std::abs(h.w.pose(host).p.x+440)<.1f&&std::abs(h.w.pose(client).p.x+240)<.1f);
    const auto originalBob=h.w.pose(bob);
    bool unintended=false;
    auto checkNeutral=[&](){
        for(Key pawn:{host,client})for(Key body:{rod,bob}){
            const auto v=h.w.pair(pawn,body);unintended|=v.points>0&&v.impulse>0;
        }
        auto pair=h.w.pair(host,client);unintended|=pair.points>0&&pair.impulse>0;
    };
    auto move=[&](Key who,float lo,float hi){
        for(int p=0;p<20;++p){
            auto q=h.w.pose(who);
            if(q.p.x>=lo&&q.p.x<=hi&&std::abs(q.v.x)<=3&&std::abs(q.v.z)<=3)return true;
            if(q.p.x<lo||h.w.ground(who).support!=floor)return false;
            const int hold=std::max(6,std::min(18,int(std::ceil((q.p.x-hi)/375.f*60))));
            for(int i=0;i<hold;++i){
                tick(who,-375.f);
                checkNeutral();
                if(h.w.pose(who).p.x<=hi)break;
            }
            bool settled=false;
            for(int i=0;i<120;++i){
                tick();checkNeutral();
                auto v=h.w.pose(who).v;
                if(std::hypot(v.x,v.z)<=3&&h.w.ground(who).support==floor){settled=true;break;}
            }
            if(!settled||unintended)return false;
        }
        return false;
    };
    check("host clears corridor by ordinary floor movement under original payload",move(host,mount-460,mount-200));
    const auto parked=h.w.pose(host);
    check("client reaches directly below payload using ordinary floor movement",move(client,mount-70,mount+70));
    const auto takeoff=h.w.pose(client);
    check("separate stationary actors and no unintended contact before jump",!unintended&&
          takeoff.p.x-parked.p.x>=120&&std::abs(takeoff.p.x-mount)<=70&&
          std::abs(h.w.pose(bob).p.x-originalBob.p.x)<2&&std::abs(h.w.pose(bob).angle)<.02);
    bool hit=false;int hits=0;float impulse=0,motion=0,rise=0;uint64_t first=0;
    for(int i=0;i<120;++i){
        // 500 cm/s portable input, near observed B043 first completed
        // vz467.97; actual native test must use original AST SPACE only.
        tick(client,0,i==0?500.f:0.f);
        auto p=h.w.pose(client),b=h.w.pose(bob);
        rise=std::max(rise,p.p.z-takeoff.p.z);
        motion=std::max(motion,std::hypot(b.p.x-originalBob.p.x,b.p.z-originalBob.p.z));
        for(Key body:{rod,bob}){auto q=h.w.pair(client,body);
            if(q.points>0&&q.impulse>0){if(!first)first=h.w.tick();++hits;hit=true;impulse=std::max(impulse,q.impulse);}}
    }
    std::cout<<"CP109_ROUTE host_x="<<parked.p.x<<" client_takeoff_x="<<takeoff.p.x
        <<" client_takeoff_z="<<takeoff.p.z<<" first_contact="<<first<<" hits="<<hits
        <<" peak_impulse="<<impulse<<" bob_motion_cm="<<motion<<" rise_cm="<<rise<<std::endl;
    check("client ordinary jump creates actual positive assembly contact and response",hit&&impulse>0&&motion>1&&rise>10);
    check("one actual common owner remains healthy",h.runtime->healthy()&&h.clock->healthy()&&h.runtime->captureSelected(h.registry(),257,roster));
    std::cout<<"CP109_ROUTE_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;return 0;
}catch(const std::exception& e){std::cerr<<"CP109_ABORT "<<e.what()<<std::endl;return 1;}}
