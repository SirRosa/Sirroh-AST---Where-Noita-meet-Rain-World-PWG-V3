#include "TerrainBoundary32.h"
#include <iostream>
using namespace d32;
namespace f=pwg::field;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t id){return {9,id};}
int main(){
    f::Config cfg;cfg.world=1;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{1,1,1,1000,1,0,0,true}});
    if(!reg)return 1;
    f::Chunks chunks;
    for(int z=-2;z<=1;++z)for(int x=-1;x<=2;++x){
        f::Key c{x,z};std::vector<f::MaterialId> cells(128*128);
        if(z==-1&&(x==0||x==1))for(int i=0;i<128;++i)cells[127*128+i]=1;
        auto chunk=f::Chunk::create({c,1,1},128,std::move(cells),*reg);
        if(!chunk)return 1;chunks.emplace(c,chunk);
    }
    auto field=f::FieldStore::create(cfg,reg,std::move(chunks));if(!field)return 1;
    World w(9,4,8*1024*1024,61);
    if(!w.capsule(k(1),{1280,300},30,80,80)||!w.capsule(k(2),{400,120},30,80,80)||
       !w.setPawn(k(1))||!w.setPawn(k(2)))return 1;
    Session session(w,9,{k(1),k(2)});Coordinator clock(session,9,500);
    terrain::Boundary terrain(clock,*field,{{0,0},1,2});
    std::vector<Event> events;
    auto init=field->prepare(field->read(),1,1,{},{{0,-1},{1,-1},{0,0},{1,0}});
    if(init.error!=f::PublishError::None||!terrain.install(init.prepared,1,events))return 1;
    p3::RigBoundary noProvider(clock,256,1,k(1));
    auto initial=noProvider.member();if(!initial)return 1;
    auto before=w.stateHash();
    check("unknown chain refuses transition without occupancy provider",!noProvider.enterRig(initial->stamp,true,events)&&w.stateHash()==before);
    p3::RigBoundary rig(clock,256,1,k(1),&terrain);
    auto s=rig.member();if(!s)return 1;
    check("canonical air accepts exact candidate",terrain.clearAabb(w,s->stamp,{1280,300},{30,80}));
    check("solid cell interior refused even without touching surface",!terrain.clearAabb(w,s->stamp,{1280,-5},{2,2}));
    check("unknown unactivated cell refused",!terrain.clearAabb(w,s->stamp,{-300,300},{30,80}));
    auto wrong=s->stamp;++wrong.revision;
    check("wrong occupancy revision refused",!terrain.clearAabb(w,wrong,{1280,300},{30,80}));
    auto tick=w.tick();
    check("same-world rig enters above actual field",rig.enterRig(s->stamp,true,events)&&w.tick()==tick);
    auto a=rig.member();if(!a||a->owner!=p3::Owner::Rig)return 1;
    check("same-world recovery above field",rig.recoverCapsule(a->stamp,true,.1,events)&&w.tick()==tick);
    auto cap=rig.member();if(!cap||cap->owner!=p3::Owner::Capsule)return 1;
    check("identity retained through both transitions",cap->stamp.player==256&&cap->stamp.pawnGeneration==1&&cap->stamp.sequence==2&&session.members().size()==2);
    check("second rig entry",rig.enterRig(cap->stamp,true,events));
    int contacts=0;float maxJoint=0;
    for(int i=0;i<100;++i){
        if(!clock.advance(clock.nextNative(),events))return 1;
        auto now=rig.member();if(!now)return 1;
        for(auto link:now->links)for(auto id:terrain.collisionKeys())contacts+=w.pair(link,id).points;
        for(auto j:now->joints)maxJoint=std::max(maxJoint,w.jointErrorCm(j));
    }
    auto settled=rig.member();auto parts=rig.actual();if(!settled||!parts)return 1;
    auto m=p3::massState(*settled,*parts);if(!m)return 1;
    const auto peer=w.pose(k(2));
    std::cout<<"settled_rig_com_z_cm="<<m->center.z<<" floor_contacts="<<contacts<<" max_joint_cm="<<maxJoint<<"\n";
    check("actual rig contacts terrain",contacts>0&&maxJoint<5&&m->center.z<100);
    check("actual grounded rig cannot occupy upright capsule at COM",!terrain.clearAabb(w,settled->stamp,m->center,{settled->radius,settled->halfHeight}));
    before=w.stateHash();
    check("blocked recovery leaves solver and rig intact",!rig.recoverCapsule(settled->stamp,true,.1,events)&&w.stateHash()==before&&rig.member()==settled);
    auto root=field->read();
    f::Edit left{root->chunks().at({0,-1})->stamp(),{}},right{root->chunks().at({1,-1})->stamp(),{}};
    for(uint16_t i=108;i<128;++i)left.cells.push_back({i,127,0});
    for(uint16_t i=0;i<20;++i)right.cells.push_back({i,127,0});
    auto edit=field->prepare(root,2,w.tick()+1,{left,right});if(edit.error!=f::PublishError::None)return 1;
    check("destruction while live rig present",terrain.install(edit.prepared,2,events));
    auto changed=rig.member();if(!changed)return 1;
    check("rig joint and identity closure survived terrain transaction",changed->links==settled->links&&changed->joints==settled->joints&&changed->stamp.player==256&&w.bindingValid(changed->joints[0])&&w.bindingValid(changed->joints[1]));
    check("stale pre-destruction occupancy and recovery rejected",!terrain.clearAabb(w,settled->stamp,m->center,{30,80})&&!rig.recoverCapsule(settled->stamp,true,.1,events));
    std::vector<uint64_t> hashes;const auto first=w.tick()+1;
    for(int i=0;i<20;++i){if(!clock.advance(clock.nextNative(),events))return 1;hashes.push_back(w.stateHash());}
    auto final=rig.member();auto finalParts=rig.actual();if(!final||!finalParts)return 1;
    auto drop=p3::massState(*final,*finalParts);if(!drop)return 1;
    std::cout<<"rig_drop_cm="<<m->center.z-drop->center.z<<" peer_delta_cm="<<w.pose(k(2)).p.z-peer.p.z<<"\n";
    check("actual rig falls through removed field",m->center.z-drop->center.z>30);
    check("other player remains supported",std::abs(w.pose(k(2)).p.z-peer.p.z)<2&&w.ground(k(2)).support!=Key{});
    std::vector<uint64_t> replay;
    check("jointed terrain history replays exact same world",session.correct(first,{k(2),0,0,false},&replay)&&replay==hashes&&w.bindingValid(final->joints[0])&&w.bindingValid(final->joints[1]));
    std::cout<<"RIG_TERRAIN_RESULT "<<total-fail<<"/"<<total<<" PASS\n";return fail?1:0;
}
