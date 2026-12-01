#include "JointedSeed32.h"
#include <iostream>
using namespace d32;
using namespace d32::topology;
static int fails=0,total=0;
static void check(const char* label,bool pass){++total;fails+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t n){return {9,n};}
static Body box(uint64_t id,XZ p,XZ half,float mass,bool lock=false,bool no=false,float friction=.25f,XZ v={}){
    return {k(id),mass==0?Shape::StaticBox:Shape::Box,half,mass,friction,lock,no,{p,v,0,0}};
}
static Body pawn(uint64_t id,XZ p){return {k(id),Shape::Capsule,{30,80},80,0,true,false,{p,{},0,0}};}
static Seed fixture(){
    Seed s;s.epoch=9;s.frame=100;s.nativeOrigin=1500;s.revision=33;s.geometryRevision=2;s.originId=1;s.high=20;s.ownPlayer=256;
    s.segments={{k(1),{-5000,0},{5000,0}}};
    s.bodies={pawn(2,{0,85}),box(3,{150,550},{5,5},0,true,true,0),
        box(4,{150,400},{4,150},3,false,true,0,{100,0}),box(5,{150,150},{100.1f,100.125f},60,false,false,.25f,{100,0}),
        box(8,{-800,75},{15,15},28),box(9,{-800,110},{18,20},40),box(10,{-800,145},{12,15},12),
        pawn(13,{800,85})};
    s.bodies[0].pose.v={400,0}; // controlled incoming actual contact, initial gap ~20 cm
    s.joints={{k(6),k(3),k(4),{0,0},{0,150}},{k(7),k(4),k(5),{0,-150},{0,100}},
        {k(11),k(8),k(9),{0,15},{0,-20}},{k(12),k(9),k(10),{0,20},{0,-15}}};
    s.groups={{1,Assembly::NativePendulum,{k(3),k(4),k(5)},{k(6),k(7)}},{2,Assembly::PassiveRig,{k(8),k(9),k(10)},{k(11),k(12)}}};
    s.members={{256,1,k(2),0,{k(2),0,0,false},0},{257,3,{},2,{},0},{258,1,k(13),0,{k(13),0,0,false},0}};return s;
}
int main(){
    const auto s=fixture();
    check("complete native and passive rig seed",valid(s));
    auto d=FrozenDomain::fromAuthority(s);check("real complete jointed world",bool(d));if(!d)return 1;
    auto invalid=[&](const char* name,auto change){auto x=s;change(x);check(name,!valid(x)&&!FrozenDomain::fromAuthority(x));};
    invalid("missing joint closure",[](auto& x){x.joints.erase(x.joints.begin());});
    invalid("orphan joint",[](auto& x){x.groups.pop_back();x.members.erase(x.members.begin()+1);});
    invalid("wrong joint endpoint",[](auto& x){x.joints[0].b=k(5);});
    invalid("joint ID collision",[](auto& x){x.joints[0].key=k(5);});
    invalid("wrong epoch",[](auto& x){x.joints[0].key.epoch++;});
    invalid("wrong native shape",[](auto& x){x.bodies[2].lock=true;});
    invalid("incorrect collision ownership",[](auto& x){x.bodies[2].noContacts=false;});
    invalid("unowned capsule",[](auto& x){x.members.pop_back();});
    invalid("dual rig/capsule membership",[](auto& x){x.members[1].capsule=k(2);});
    invalid("duplicate rig ownership",[](auto& x){x.members[2].capsule={};x.members[2].rig=2;x.members[2].last={};});
    invalid("invalid geometry revision",[](auto& x){x.geometryRevision=0;});
    invalid("invalid origin",[](auto& x){x.originId=0;});
    invalid("wrong join generation",[](auto& x){x.members[0].generation=0;});
    invalid("joint anchor not closed",[](auto& x){x.joints[0].localB.z+=30;});
    invalid("unbounded velocity",[](auto& x){x.bodies[3].pose.v.x=10001;});
    invalid("missing own identity",[](auto& x){x.ownPlayer=999;});
    invalid("native frame overflow",[](auto& x){x.nativeOrigin=std::numeric_limits<int32_t>::max();});
    check("body and joint user data bound",d->binding(k(2))&&d->binding(k(6))&&d->binding(k(12))&&d->binding(k(13)));
    auto commands=[](uint64_t f){return std::vector<Input>{{k(2),f<140?400.f:0.f,0,f<140},{k(13),0,0,false}};};
    auto before=d->hash();check("no partial or duplicate input advance",!d->step(101,{{k(2),400,0,true}})&&!d->step(101,{{k(2),400,0,true},{k(2),0,0,false}})&&d->hash()==before&&d->receipt().frame==100);
    check("no capsule command for passive rig",!d->step(101,{{k(2),400,0,true},{k(8),0,0,false},{k(13),0,0,false}}));
    std::vector<uint64_t> hashes;float error=0,impulse=0;int contacts=0;bool ok=true;
    for(uint64_t f=101;f<=160;++f){
        if(!d->step(f,commands(f))){ok=false;std::cout<<"step_failure_frame="<<f<<"\n";break;}
        hashes.push_back(d->hash());
        for(auto& j:s.joints)error=std::max(error,d->jointError(j.key));
        auto c=d->contact(k(2),k(5));contacts+=c.points;impulse+=c.impulse;
    }
    check("60 common steps through same jointed solver",ok&&hashes.size()==60);if(!ok)return 1;
    const auto end=d->receipt();
    std::cout<<"native_contacts="<<contacts<<" native_impulse_ns="<<impulse<<" max_joint_cm="<<error<<" pawn_x="<<end.bodies[0].pose.p.x<<" bob_x="<<end.bodies[3].pose.p.x<<" history_bytes="<<d->snapshotBytes()<<" frames="<<d->frames()<<"\n";
    check("actual pawn native bob contact",contacts>0&&impulse>0);
    check("all actual joint anchors bounded",error<=5);
    check("bounded snapshots",d->snapshotBytes()<=8*1024*1024&&d->frames()<=61);
    check("exact local restore and all bindings",d->restore(140)&&d->hash()==hashes[39]&&d->binding(k(6))&&d->binding(k(12))&&d->binding(k(13)));
    bool same=true;for(uint64_t f=141;f<=160;++f){if(!d->step(f,commands(f))||d->hash()!=hashes[f-101]){same=false;break;}}
    check("20/20 exact local jointed replay hashes",same);
    check("authority receipt preserves identities",d->receipt().members[1].generation==3&&d->receipt().members[1].rig==2&&d->receipt().high==20&&d->receipt().revision==33);
    auto cold=FrozenDomain::fromAuthority(end);
    check("complete approximate authority reseed with joints",cold&&cold->receipt().frame==160&&cold->binding(k(7))&&cold->binding(k(11)));
    if(cold)check("cold reseed can advance without raw remote snapshot",cold->step(161,commands(161)));
    check("reject nonhistory frame",!d->restore(99));
    std::cout<<"TOPOLOGY_RESULT "<<total-fails<<"/"<<total<<" PASS\n";return fails?1:0;
}
