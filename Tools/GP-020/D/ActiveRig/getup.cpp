// DEC-003 bounded offline feasibility probe: no production planner, no
// direct pose/velocity writes, each trial reproduces the accepted real fall.
#include "RigBoundary32.h"
#include "TerrainBoundary32.h"
#include <iostream>
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>
#include <tuple>
#include <limits>
using namespace d32;using namespace d32::p3;
namespace f=pwg::field;
static Key k(uint64_t id){return {9,id};}
using Path=std::vector<int>;
static constexpr int phaseTicks=8, depth=12, width=18;
static constexpr std::array<float,3> targets{-getUpTargetLimit,0,getUpTargetLimit};
static ActiveCommand action(const State& s,int code){
    return {s.stamp,{{{targets[code/3],900,35,getUpTorqueLimit,getUpWorkLimit},{targets[code%3],900,35,getUpTorqueLimit,getUpWorkLimit}}},DriveEnvelope::GetUp};
}
struct Result {
    bool valid=false,recovered=false,blocked=false,footSupport=false;
    float score=-1e9f,z=0,angle=0,vz=0,x=0,omega=0,peakZ=0,peakTorque=0,peakWork=0,peakReaction=0,peakJoint=0,pen=0;
    int tick=0,contacts=0,propContacts=0;
    double work=0;
    std::array<float,3> angles{};
    Path path;
};
static auto makeField(){
    f::Config cfg;cfg.world=1;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{1,1,1,1000,1,0,0,true}});
    f::Chunks chunks;
    if(!reg)throw std::runtime_error("registry");
    for(int z=-2;z<=1;++z)for(int x=-1;x<=2;++x){
        f::Key c{x,z};std::vector<f::MaterialId> cells(128*128);
        if(z==-1&&(x==0||x==1))for(int i=0;i<128;++i)cells[127*128+i]=1;
        auto chunk=f::Chunk::create({c,1,1},128,std::move(cells),*reg);
        if(!chunk)throw std::runtime_error("chunk");chunks.emplace(c,chunk);
    }
    return f::FieldStore::create(cfg,reg,std::move(chunks));
}
static Result trial(const Path& path,bool verbose=false){
    Result out;out.path=path;
    auto field=makeField();if(!field)return out;
    World w(9,4,16*1024*1024,121);
    if(!w.capsule(k(1),{1280,105},30,80,80)||!w.capsule(k(2),{400,120},30,80,80)||
       !w.circle(k(3),{1315,210},8,5)||!w.setPawn(k(1))||!w.setPawn(k(2)))return out;
    Session session(w,9,{k(1),k(2)});Coordinator clock(session,9,500);
    terrain::Boundary terrain(clock,*field,{{0,0},1,2});
    std::vector<Event> ev;
    auto init=field->prepare(field->read(),1,1,{},{{0,-1},{1,-1},{0,0},{1,0}});
    if(init.error!=f::PublishError::None||!terrain.install(init.prepared,1,ev))return out;
    RigBoundary rig(clock,256,1,k(1),&terrain);auto s=rig.member();
    if(!s||!rig.enterRig(s->stamp,true,ev,false,EntryProfile::GetUpFixture)){if(path.size()==1&&path[0]==0)std::cout<<"GETUP_START_REJECT entry\n";return out;}
    // Same physical DEC-001 terrain/capsule/prop scenario with an opt-in
    // knee/hip geometry present before the fall. No mid-fall body swap.
    for(int i=0;i<240;++i){
        if(!clock.advance(clock.nextNative(),ev))return out;
        auto now=rig.member();if(!now)return out;
        if(!out.blocked&&w.pose(k(3)).p.z>85&&w.pose(k(3)).p.z<120){
            auto h=w.stateHash();out.blocked=!rig.recoverCapsule(now->stamp,true,.1,ev)&&w.stateHash()==h;
        }
    }
    s=rig.member();auto p=rig.actual();if(!s||!p||!out.blocked){if(path.size()==1&&path[0]==0)std::cout<<"GETUP_START_REJECT obstruction or live rig\n";return out;}
    auto m=massState(*s,*p);if(!m||m->center.z>44||std::abs((*p)[2].pose.angle)<1||std::abs(m->angular)>.1){if(path.size()==1&&path[0]==0&&m)std::cout<<"GETUP_START_REJECT z="<<m->center.z<<" angles="<<(*p)[0].pose.angle<<","<<(*p)[1].pose.angle<<","<<(*p)[2].pose.angle<<" L="<<m->angular<<"\n";return out;}
    const auto fallen=*s;const auto initialCom=m->center;
    if(rig.recoverCapsule(s->stamp,true,.1,ev))return out;
    if(verbose)std::cout<<"GETUP_EXTENDED_PROFILE initial angles="<<(*p)[0].pose.angle<<","<<(*p)[1].pose.angle<<","<<(*p)[2].pose.angle<<"\n";
    // Actual passive frames are confirmed by authority before the existing
    // scoped active barrier, not silently by an active command.
    ev=session.confirm(w.tick());
    out.peakZ=initialCom.z;
    auto terrainKeys=terrain.collisionKeys();
    if(verbose)std::cout<<"GETUP_FALL z="<<m->center.z<<" angle="<<(*p)[1].pose.angle<<" tick="<<w.tick()<<"\n";
    for(size_t phase=0;phase<path.size();++phase){
        for(int i=0;i<phaseTicks;++i){
            auto before=rig.member();if(!before||before->links!=fallen.links||before->joints!=fallen.joints||
                before->stamp.player!=fallen.stamp.player||before->stamp.pawnGeneration!=fallen.stamp.pawnGeneration||
                before->stamp.sequence!=fallen.stamp.sequence)return out;
            const auto tick=w.tick();const auto next=clock.nextNative();
            if(clock.submit(next,{k(2),0,0,false})!=SubmitResult::Accepted)return out;
            ActiveSample sample;std::vector<PairSample> probes;
            for(auto link:before->links){for(auto t:terrainKeys)probes.push_back({link,t});probes.push_back({link,k(3)});}
            if(!rig.advanceActive(action(*before,path[phase]),true,ev,sample,&probes))return out;
            if(w.tick()!=tick+1||clock.nextNative()!=next+1||w.oldestFrame()!=w.tick()||
               session.confirmedTick()!=w.tick()||w.historyCount()!=1||w.valid(k(1))||
               session.members().size()!=1||clock.lastUsed().size()!=1||clock.lastUsed()[0].missing)return out;
            for(int j=0;j<2;++j){
                out.peakTorque=std::max(out.peakTorque,std::abs(sample.torques[j]));
                out.peakWork=std::max(out.peakWork,sample.workBounds[j]);out.work+=sample.workBounds[j];
                out.peakJoint=std::max(out.peakJoint,w.jointErrorCm(before->joints[j]));
            }
            out.peakReaction=std::max(out.peakReaction,sample.reactionError);
            for(auto& q:probes){if(q.b==k(3))out.propContacts+=q.contact.points;else out.contacts+=q.contact.points;out.pen=std::min(out.pen,q.contact.minSepCm);}
            auto now=rig.member();p=rig.actual();if(!now||!p)return out;
            m=massState(*now,*p);if(!m)return out;
            out.z=m->center.z;out.x=m->center.x;out.vz=m->velocity.z;out.peakZ=std::max(out.peakZ,out.z);out.angle=out.omega=0;out.tick=int(w.tick());
            for(int j=0;j<3;++j){out.angles[j]=(*p)[j].pose.angle;out.angle=std::max(out.angle,std::abs(out.angles[j]));out.omega=std::max(out.omega,std::abs((*p)[j].pose.omega));}
            const auto floor=w.ground(now->links[0]).support;
            out.footSupport=terrain.owns(w,floor);
            if(out.z>75&&out.angle<.25&&out.omega<.5&&std::abs(m->angular)<=.1&&
               terrain.owns(w,floor)&&std::hypot(m->velocity.x,m->velocity.z)<10&&
               terrain.clearAabb(w,now->stamp,m->center,{now->radius,now->halfHeight})){
                auto h=w.stateHash();auto hist=w.historyCount();auto prior=ev;
                if(rig.recoverCapsule(now->stamp,true,.1,ev,true)||w.stateHash()!=h||w.historyCount()!=hist||rig.member()!=now||ev!=prior)return out;
                if(rig.recoverCapsule(now->stamp,true,.1,ev)){
                    auto cap=rig.member();if(!cap)return out;
                    auto pose=w.pose(cap->capsule);
                    out.recovered=cap->stamp.player==fallen.stamp.player&&cap->stamp.pawnGeneration==fallen.stamp.pawnGeneration&&
                        cap->stamp.sequence==fallen.stamp.sequence+1&&cap->stamp.tick==now->stamp.tick&&
                        std::abs(pose.p.x-m->center.x)<.01f&&std::abs(pose.p.z-m->center.z)<.01f&&
                        std::abs(pose.v.x-m->velocity.x)<.01f&&std::abs(pose.v.z-m->velocity.z)<.01f&&
                        session.members().size()==2&&w.oldestFrame()==w.tick();
                    for(auto l:now->links)out.recovered&=!w.valid(l);
                    for(auto j:now->joints)out.recovered&=!w.valid(j);
                    for(int t=0;t<10;++t)if(!clock.advance(clock.nextNative(),ev))return out;
                    out.recovered&=terrain.owns(w,w.ground(cap->capsule).support)&&terrain.owns(w,w.ground(k(2)).support);
                    out.valid=out.recovered&&out.peakTorque<=getUpTorqueLimit+.001f&&out.peakWork<=getUpWorkLimit+.0001f&&out.peakReaction<.001f&&out.peakJoint<8&&out.pen>-8;
                    return out;
                }
            }
        }
        if(verbose)std::cout<<"GETUP_PHASE "<<phase<<" command="<<path[phase]<<" z="<<out.z<<" angles="<<out.angles[0]<<","<<out.angles[1]<<","<<out.angles[2]<<" vz="<<out.vz<<" omega="<<out.omega<<"\n";
    }
    // A real height/orientation objective, with modest rising momentum term;
    // no solver state changes. Diversity by actual angular pose below.
    out.score=out.z-14*std::abs(out.angles[0])-15*std::abs(out.angles[1])-35*std::abs(out.angles[2])+.055f*std::clamp(out.vz,-180.f,180.f)-.35f*out.omega+(out.footSupport?10:0);
    out.valid=out.peakTorque<=getUpTorqueLimit+.001f&&out.peakWork<=getUpWorkLimit+.0001f&&out.peakReaction<.001f&&out.peakJoint<8&&out.pen>-8;
    return out;
}
static void print(const Result& r){
    std::cout<<"GETUP_PROBE valid="<<r.valid<<" recovered="<<r.recovered<<" path=";
    for(int p:r.path)std::cout<<p;
    std::cout<<" score="<<r.score<<" z="<<r.z<<" peak_z="<<r.peakZ<<" x="<<r.x<<" angle="<<r.angle<<" angles="<<r.angles[0]<<","<<r.angles[1]<<","<<r.angles[2]<<" vz="<<r.vz<<" omega="<<r.omega<<" work="<<r.work<<" peak_torque="<<r.peakTorque<<" peak_work="<<r.peakWork<<" reaction="<<r.peakReaction<<" joint="<<r.peakJoint<<" penetration="<<r.pen<<" floor="<<r.contacts<<" prop="<<r.propContacts<<" tick="<<r.tick<<"\n";
}
int main(){
    // Measured Linux run 46609563842: COM 59.8 cm, trunk -0.075 rad,
    // thighs 0.636 rad and shank 1.900 rad. Targeted extension rather
    // than another gain sweep. Reproduce the actual prefix in each trial.
    Path seed;for(char c:std::string("263308871544003355331114"))seed.push_back(c-'0');
    auto start=trial(seed,true);print(start);
    if(!start.valid)return 1;
    if(start.recovered)return 0;
    std::vector<Path> beam{seed};Result best;int trials=0;
    for(int layer=0;layer<depth;++layer){
        std::vector<Result> candidates;
        for(auto path:beam)for(int code=0;code<9;++code){
            auto next=path;next.push_back(code);auto r=trial(next);++trials;
            if(r.recovered&&r.valid){print(r);auto replay=trial(next,true);print(replay);std::cout<<"GETUP_SEARCH trials="<<trials<<" success="<<replay.recovered<<"\n";return replay.valid&&replay.recovered?0:1;}
            if(r.valid){
                // If actual posture approaches upright, test a fixed
                // neutral/damped settle segment (no pose correction).
                if(r.z>72&&r.angle<.65f){
                    auto hold=next;hold.insert(hold.end(),12,4);auto settled=trial(hold,true);++trials;
                    if(settled.recovered&&settled.valid){print(settled);std::cout<<"GETUP_SEARCH trials="<<trials<<" success=1\n";return 0;}
                }
                if(r.score>best.score)best=r;candidates.push_back(std::move(r));
            }
        }
        if(candidates.empty())break;
        std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){if(a.score!=b.score)return a.score>b.score;return a.path<b.path;});
        beam.clear();std::vector<std::array<int,4>> bins;
        for(auto& r:candidates){
            const std::array<int,4> bin{int(std::floor(r.angles[0]/.25f)),int(std::floor(r.angles[1]/.25f)),int(std::floor(r.angles[2]/.25f)),int(std::floor(r.vz/50))};
            if(std::find(bins.begin(),bins.end(),bin)!=bins.end())continue;
            bins.push_back(bin);beam.push_back(r.path);if(int(beam.size())>=width)break;
        }
        std::cout<<"GETUP_SEARCH layer="<<layer+1<<" trials="<<trials<<" retained="<<beam.size()<<"\n";print(candidates.front());
    }
    print(best);std::cout<<"GETUP_SEARCH trials="<<trials<<" success=0 bounded exploration; not proof of impossibility\n";
    return 1;
}
