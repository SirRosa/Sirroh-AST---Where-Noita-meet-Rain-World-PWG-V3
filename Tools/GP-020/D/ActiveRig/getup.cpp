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
static constexpr int phaseTicks=10;
// Small family of physically distinct postures, not a gain search:
// curl, plant arm/foot, extend knees, balance. Mirrored signs explore
// both contact sides. Last command is a neutral settle.
static constexpr std::array<std::array<float,4>,25> postures{{
    {0,0,0,0},
    {2.1f,-2.1f,-1.2f,2.1f},{-2.1f,2.1f,1.2f,-2.1f},
    {2.1f,-2.1f,-1.2f,-2.1f},{-2.1f,2.1f,1.2f,2.1f},
    {2.1f,0,-1.2f,2.1f},{-2.1f,0,1.2f,-2.1f},
    {0,2.1f,0,-2.1f},{0,-2.1f,0,2.1f},
    {2.1f,2.1f,-1.2f,0},{-2.1f,-2.1f,1.2f,0},
    {1.1f,-1.1f,-.6f,2.1f},{-1.1f,1.1f,.6f,-2.1f},
    {0,0,-1.2f,2.1f},{0,0,1.2f,-2.1f},
    {0,0,-1.2f,-2.1f},{0,0,1.2f,2.1f},
    {0,0,0,2.1f},{0,0,0,-2.1f},
    {0,-1.1f,0,0},{0,1.1f,0,0},
    {1.1f,0,-.6f,0},{-1.1f,0,.6f,0},
    {0,0,-.6f,0},{0,0,.6f,0}
}};
static SupportCommand action(const State& s,int code,const std::array<Part,5>* parts=nullptr,const MassState* mass=nullptr){
    SupportCommand c;c.completed=s.stamp;
    std::array<float,4> target{};
    if(code<int(postures.size()))target=postures.at(code);
    else {
        if(!parts||!mass)throw std::runtime_error("balance state unavailable");
        if(code==40||code==41){
            // Deliberately use the same pose gains/caps as prior fixture,
            // but give the ankle a true contact-derived torque request.
            // Fold arm slowly (max .05 rad target progression each tick)
            // to avoid destabilizing the remaining mass over the foot.
            c.contactBalance=true;
            const float rel=std::remainder((*parts)[4].pose.angle-(*parts)[2].pose.angle,6.283185307179586f);
            const float step=code==40?.05f:.02f;
            target={0,0,0,std::clamp(rel-std::clamp(rel,-step,step),-2.2f,2.2f)};
            for(size_t i=0;i<4;++i)c.targets[i]={target[i],i<2?900.f:180.f,i<2?35.f:8.f,i<2?getUpTorqueLimit:140.f,i<2?getUpWorkLimit:5.f};
            return c;
        }
        // Grounded balance from actual foot-relative COM position and velocity.
        // A positive solver angle tilts the body toward -X. Lean into a
        // restoring direction rather than command any body position.
        const auto& foot=(*parts)[3].pose;
        const float h=std::max(30.f,mass->center.z-foot.p.z);
        const float lead=std::atan2(mass->center.x-foot.p.x+mass->velocity.x*.18f,h);
        const float lean=std::clamp(lead*1.6f,-.85f,.85f);
        const float shoulder=std::remainder((*parts)[4].pose.angle-(*parts)[2].pose.angle,6.283185307179586f);
        const float fold=std::clamp(shoulder,-2.1f,2.1f);
        const int mode=code-25;
        target={0,0,std::clamp(lean-foot.angle,-1.2f,1.2f),0};
        if(mode%3==1)target[3]=fold;
        if(mode%3==2)target[3]=fold*.5f;
        if(mode/3==1)target[1]=.35f;
        if(mode/3==2)target[1]=-.35f;
        if(mode/3==3)target[2]=std::clamp(target[2]+.35f,-1.2f,1.2f);
        if(mode/3==4)target[2]=std::clamp(target[2]-.35f,-1.2f,1.2f);
    }
    for(size_t i=0;i<4;++i)c.targets[i]={target[i],i<2?900.f:180.f,i<2?35.f:8.f,i<2?getUpTorqueLimit:140.f,i<2?getUpWorkLimit:5.f};
    return c;
}
struct Result {
    bool valid=false,recovered=false,blocked=false,footSupport=false;
    float score=-1e9f,z=0,angle=0,vz=0,x=0,omega=0,peakZ=0,peakTorque=0,peakWork=0,peakReaction=0,peakJoint=0,pen=0;
    int tick=0,contacts=0,propContacts=0,footContacts=0,armContacts=0,balanceLoaded=0,balanceLost=0;
    float balancePeakNm=0,balancePeakWork=0,closest=1000;
    double work=0;
    std::array<float,5> angles{};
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
    if(!s)return out;
    auto h0=w.stateHash();auto hist0=w.historyCount();auto ev0=ev;
    if(rig.enterSupportRig(s->stamp,true,ev,true)||w.stateHash()!=h0||w.historyCount()!=hist0||ev!=ev0||rig.member()!=s)return out;
    auto capPose=w.pose(s->capsule);
    if(!rig.enterSupportRig(s->stamp,true,ev)){if(path.size()==1&&path[0]==0)std::cout<<"GETUP_START_REJECT entry\n";return out;}
    auto entry=rig.member();auto ep=rig.actualSupport();if(!entry||!ep||rig.actual())return out;
    auto em=supportMassState(*entry,*ep);
    if(!em||std::abs(em->center.x-capPose.p.x)>.01f||std::abs(em->center.z-capPose.p.z)>.01f||std::abs(em->velocity.x-capPose.v.x)>.01f||std::abs(em->velocity.z-capPose.v.z)>.01f||std::abs(em->angular)>.001)return out;
    // Same physical DEC-001 terrain/capsule/prop scenario with an opt-in
    // knee/hip geometry present before the fall. No mid-fall body swap.
    for(int i=0;i<240;++i){
        if(!clock.advance(clock.nextNative(),ev))return out;
        auto now=rig.member();if(!now)return out;
        if(!out.blocked&&w.pose(k(3)).p.z>85&&w.pose(k(3)).p.z<120){
            auto h=w.stateHash();out.blocked=!rig.recoverCapsule(now->stamp,true,.1,ev)&&w.stateHash()==h;
        }
    }
    s=rig.member();auto p=rig.actualSupport();if(!s||!p||!out.blocked){if(path.size()==1&&path[0]==0)std::cout<<"GETUP_START_REJECT obstruction or live rig\n";return out;}
    auto m=supportMassState(*s,*p);if(!m||m->center.z>48||std::abs((*p)[2].pose.angle)<1||std::abs(m->angular)>.1){if(path.size()==1&&path[0]==0&&m)std::cout<<"GETUP_START_REJECT z="<<m->center.z<<" angles="<<(*p)[0].pose.angle<<","<<(*p)[1].pose.angle<<","<<(*p)[2].pose.angle<<","<<(*p)[3].pose.angle<<","<<(*p)[4].pose.angle<<" L="<<m->angular<<"\n";return out;}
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
            auto before=rig.member();if(!before||bodyKeys(*before)!=bodyKeys(fallen)||jointKeys(*before)!=jointKeys(fallen)||
                before->stamp.player!=fallen.stamp.player||before->stamp.pawnGeneration!=fallen.stamp.pawnGeneration||
                before->stamp.sequence!=fallen.stamp.sequence)return out;
            const auto tick=w.tick();const auto next=clock.nextNative();
            if(clock.submit(next,{k(2),0,0,false})!=SubmitResult::Accepted)return out;
            SupportSample sample;std::vector<PairSample> probes;
            for(auto link:bodyKeys(*before)){for(auto t:terrainKeys)probes.push_back({link,t});probes.push_back({link,k(3)});}
            if(phase==0&&i==0){
                auto cmd=action(*before,path[phase]);cmd.targets[3].angle=std::numeric_limits<float>::quiet_NaN();
                auto h=w.stateHash();auto hist=w.historyCount();auto prior=ev;
                if(rig.advanceSupport(cmd,true,ev,sample)||rig.advanceSupport(action(*before,path[phase]),false,ev,sample)||
                   w.stateHash()!=h||w.historyCount()!=hist||ev!=prior||rig.member()!=before)return out;
            }
            auto current=rig.actualSupport();if(!current)return out;
            auto currentMass=supportMassState(*before,*current);if(!currentMass)return out;
            const auto cmd=action(*before,path[phase],&*current,&*currentMass);
            if(!rig.advanceSupport(cmd,true,ev,sample,&probes))return out;
            if(cmd.contactBalance){
                if(sample.balanceLoaded){
                    ++out.balanceLoaded;
                    if(sample.desiredCopM<sample.contactMinM-.0001f||sample.desiredCopM>sample.contactMaxM+.0001f)return out;
                }else{++out.balanceLost;if(sample.torques[2]!=0)return out;}
                out.balancePeakNm=std::max(out.balancePeakNm,std::abs(sample.torques[2]));
                out.balancePeakWork=std::max(out.balancePeakWork,sample.workBounds[2]);
                if(out.balancePeakNm>140.001f||out.balancePeakWork>5.0001f)return out;
                if(verbose&&(i==0||i==9))std::cout<<"BALANCE tick="<<w.tick()<<" loaded="<<sample.balanceLoaded<<" desiredNm="<<sample.requestedAnkleNm<<" actualNm="<<sample.torques[2]<<" cop="<<sample.actualCopM<<" desiredCop="<<sample.desiredCopM<<" bounds="<<sample.contactMinM<<","<<sample.contactMaxM<<"\n";
            }
            if(w.tick()!=tick+1||clock.nextNative()!=next+1||w.oldestFrame()!=w.tick()||
               session.confirmedTick()!=w.tick()||w.historyCount()!=1||w.valid(k(1))||
               session.members().size()!=1||clock.lastUsed().size()!=1||clock.lastUsed()[0].missing)return out;
            for(int j=0;j<4;++j){
                out.peakTorque=std::max(out.peakTorque,std::abs(sample.torques[j]));
                out.peakWork=std::max(out.peakWork,sample.workBounds[j]);out.work+=sample.workBounds[j];
                out.peakJoint=std::max(out.peakJoint,w.jointErrorCm(jointKeys(*before)[j]));
            }
            out.peakReaction=std::max(out.peakReaction,sample.reactionError);
            for(auto& q:probes){if(q.b==k(3))out.propContacts+=q.contact.points;else{
                out.contacts+=q.contact.points;
                if(q.a==before->supportLinks[0])out.footContacts+=q.contact.points;
                if(q.a==before->supportLinks[1])out.armContacts+=q.contact.points;
            }out.pen=std::min(out.pen,q.contact.minSepCm);}
            auto now=rig.member();p=rig.actualSupport();if(!now||!p)return out;
            m=supportMassState(*now,*p);if(!m)return out;
            out.z=m->center.z;out.x=m->center.x;out.vz=m->velocity.z;out.peakZ=std::max(out.peakZ,out.z);out.angle=out.omega=0;out.tick=int(w.tick());
            for(int j=0;j<5;++j){out.angles[j]=(*p)[j].pose.angle;out.angle=std::max(out.angle,std::abs(out.angles[j]));out.omega=std::max(out.omega,std::abs((*p)[j].pose.omega));}
            const auto floor=w.ground(now->supportLinks[0]).support;
            out.footSupport=terrain.owns(w,floor);
            if(cmd.contactBalance&&out.footSupport&&out.z>75)out.closest=std::min(out.closest,out.angle);
            if(cmd.contactBalance&&out.z<45&&phase>path.size()-12){ // bounded failure, do not pretend another fall is recovery
                out.valid=out.peakTorque<=getUpTorqueLimit+.001f&&out.peakWork<=getUpWorkLimit+.0001f&&out.peakReaction<.001f&&out.peakJoint<8&&out.pen>-8;
                return out;
            }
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
                    for(auto l:bodyKeys(*now))out.recovered&=!w.valid(l);
                    for(auto j:jointKeys(*now))out.recovered&=!w.valid(j);
                    for(int t=0;t<20;++t)if(!clock.advance(clock.nextNative(),ev))return out;
                    out.recovered&=terrain.owns(w,w.ground(cap->capsule).support)&&terrain.owns(w,w.ground(k(2)).support);
                    out.valid=out.recovered&&out.footContacts>0&&out.armContacts>0&&out.peakTorque<=getUpTorqueLimit+.001f&&out.peakWork<=getUpWorkLimit+.0001f&&out.peakReaction<.001f&&out.peakJoint<8&&out.pen>-8;
                    return out;
                }
            }
        }
        if(verbose)std::cout<<"GETUP_PHASE "<<phase<<" command="<<path[phase]<<" z="<<out.z<<" angles="<<out.angles[0]<<","<<out.angles[1]<<","<<out.angles[2]<<" vz="<<out.vz<<" omega="<<out.omega<<"\n";
    }
    // A real height/orientation objective, with modest rising momentum term;
    // no solver state changes. Diversity by actual angular pose below.
    out.score=out.z-12*std::abs(out.angles[0])-12*std::abs(out.angles[1])-22*std::abs(out.angles[2])-12*std::abs(out.angles[3])-6*std::abs(out.angles[4])-.06f*std::abs(out.vz)-.8f*out.omega+(out.footSupport?12:0);
    out.valid=out.peakTorque<=getUpTorqueLimit+.001f&&out.peakWork<=getUpWorkLimit+.0001f&&out.peakReaction<.001f&&out.peakJoint<8&&out.pen>-8;
    return out;
}
static void print(const Result& r){
    std::cout<<"GETUP_PROBE valid="<<r.valid<<" recovered="<<r.recovered<<" path=";
    for(int p:r.path)std::cout<<p<<",";
    std::cout<<" score="<<r.score<<" z="<<r.z<<" peak_z="<<r.peakZ<<" x="<<r.x<<" angle="<<r.angle<<" angles="<<r.angles[0]<<","<<r.angles[1]<<","<<r.angles[2]<<","<<r.angles[3]<<","<<r.angles[4]<<" vz="<<r.vz<<" omega="<<r.omega<<" work="<<r.work<<" peak_torque="<<r.peakTorque<<" peak_work="<<r.peakWork<<" reaction="<<r.peakReaction<<" joint="<<r.peakJoint<<" penetration="<<r.pen<<" floor="<<r.contacts<<" foot="<<r.footContacts<<" arm="<<r.armContacts<<" prop="<<r.propContacts<<" balance_loaded="<<r.balanceLoaded<<" balance_lost="<<r.balanceLost<<" ankle_peak_Nm="<<r.balancePeakNm<<" ankle_peak_J="<<r.balancePeakWork<<" closest_upright="<<r.closest<<" tick="<<r.tick<<"\n";
}
int main(){
    // Pure controller invariants plus actual supported native impulses below.
    const auto right=planBalance({74,.79f,.06f,.1f,-.2f,.2f,0,9.81f});
    const auto left=planBalance({74,.79f,-.06f,-.1f,-.2f,.2f,0,9.81f});
    auto invalid=planBalance({74,.79f,.06f,.1f,.2f,-.2f,0,9.81f});
    auto sat=boundedAnkleImpulse(140,12,8);
    if(!right||!left||right->torque<=0||left->torque>=0||invalid||!sat||sat->workBound>5.0001f||
       boundedAnkleImpulse(141,0,8)||boundedAnkleImpulse(140,0,-1)){std::cout<<"BALANCE_INVARIANTS FAIL\n";return 1;}
    std::cout<<"BALANCE_INVARIANTS PASS\n";
    // Actual measured prefixes, platform divergence preserved. Two arm
    // fold rates are explicit timing cases, not broad gain optimization.
    Path linuxPath{20,22,1,2,9,1,5,16,19,13,7,13,7,17,24,21,4,13,8,20,8,0,0,15,18,16};
    Path windowsPath{20,22,1,2,9,1,5,16,19,13,7,13,7,17,24,21,4,13,8,20,8,0,0,15,15,32};
    int trials=0;bool passed=false;
    for(auto prefix:{linuxPath,windowsPath})for(int code:{40,41}){
        auto path=prefix;path.insert(path.end(),12,code);
        auto r=trial(path,true);print(r);++trials;
        if(r.valid&&r.recovered&&r.balanceLoaded>0){passed=true;break;}
    }
    std::cout<<"BALANCE_RESULT trials="<<trials<<" success="<<passed<<"\n";
    return passed?0:1;
}
