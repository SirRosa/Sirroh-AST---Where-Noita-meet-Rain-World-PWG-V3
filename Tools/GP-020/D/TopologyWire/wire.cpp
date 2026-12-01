#include "TopologyWire32.h"
#include <iostream>
using namespace d32;
using namespace d32::topology;
using namespace d32::wire;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t x){return {9,x};}
static Body box(uint64_t id,XZ p,XZ half,float mass,bool lock=false,bool no=false,float friction=.25f){
    return {k(id),mass==0?Shape::StaticBox:Shape::Box,half,mass,friction,lock,no,{p,{},0,0}};
}
static Packet fixture(){
    Packet p;p.geometry={17,2,4,8,90,-1,3,{}};p.geometry.digest[0]=0x71;p.geometry.digest[31]=0xa3;
    auto& s=p.seed;s.epoch=9;s.frame=100;s.nativeOrigin=1500;s.revision=33;s.geometryRevision=2;s.originId=1;s.high=20;s.ownPlayer=256;
    s.segments={{k(1),{5000,0},{-5000,0},true,{5100,0},{-5100,0},.7f}};
    s.bodies={{k(2),Shape::Capsule,{30,80},80,0,true,false,{{0,85},{},0,0}},
        box(3,{150,550},{5,5},0,true,true,0),
        box(4,{150,400},{4,150},3,false,true,0),box(5,{150,150},{100.1f,100.125f},60),
        box(8,{-800,75},{15,15},28),box(9,{-800,110},{18,20},40),box(10,{-800,145},{12,15},12),
        {k(13),Shape::Capsule,{30,80},80,0,true,false,{{800,85},{},0,0}}};
    s.joints={{k(6),k(3),k(4),{0,0},{0,150}},{k(7),k(4),k(5),{0,-150},{0,100}},
        {k(11),k(8),k(9),{0,15},{0,-20}},{k(12),k(9),k(10),{0,20},{0,-15}}};
    s.groups={{1,Assembly::NativePendulum,{k(3),k(4),k(5)},{k(6),k(7)}},{2,Assembly::PassiveRig,{k(8),k(9),k(10)},{k(11),k(12)}}};
    s.members={{256,1,k(2),0,{k(2),0,0,false},0},{257,3,{},2,{},0},{258,1,k(13),0,{k(13),0,0,false},0}};
    return p;
}
int main(){
    auto p=fixture();const auto trusted=fixture();
    auto b=encode(p);check("complete jointed field packet encodes",bool(b));if(!b)return 1;
    auto d=decode(*b);check("canonical byte exact roundtrip",d&&encode(*d)==b&&matches(*d,trusted));
    check("signed chunk origin preserved",d&&d->geometry.originChunkX==-1&&d->geometry.originChunkZ==3);
    check("actual ghost and rig closure preserved",d&&d->seed.segments[0].oneSided&&d->seed.segments[0].ghostBefore.x==5100&&d->seed.members[1].rig==2);
    auto world=d?FrozenDomain::fromAuthority(d->seed):nullptr;
    check("decoded descriptor builds actual complete solver",world&&world->binding(k(1))&&world->binding(k(6))&&world->binding(k(12)));
    check("actual decoded solver advances",world&&world->step(101,{{k(2),0,0,false},{k(13),0,0,false}}));
    bool all=true;for(size_t n=0;n<b->size();++n)all&=!decode(std::span<const uint8_t>(b->data(),n));
    check("every truncated prefix rejected",all);
    auto extra=*b;extra.push_back(0);check("trailing bytes rejected",!decode(extra));
    auto bad=*b;bad[4]=2;check("unknown version rejected",!decode(bad));
    bad=*b;bad[0]=0;check("wrong magic rejected",!decode(bad));
    bad=*b;bad[160]=255;check("excess segment count rejected",!decode(bad));
    bad=*b;bad[HeaderBytes+32]=2;check("noncanonical boolean rejected",!decode(bad));
    bad=*b;bad[HeaderBytes+16]=0;bad[HeaderBytes+17]=0;bad[HeaderBytes+18]=0xc0;bad[HeaderBytes+19]=0x7f;
    check("NaN rejected",!decode(bad));
    bad=*b;bad[HeaderBytes+16]=0;bad[HeaderBytes+17]=0;bad[HeaderBytes+18]=0;bad[HeaderBytes+19]=0x80;
    check("noncanonical negative zero rejected",!decode(bad));
    bad=*b;bad[HeaderBytes+SegmentBytes+16]=255;check("unknown body shape rejected",!decode(bad));
    auto minus=p;minus.seed.bodies[0].pose.v.x=-0.f;check("negative zero canonical encode",encode(minus)==b);
    Gate g;check("initial trusted packet requests reseed without mutating",g.inspect(*b,trusted)==Admission::RequiresReseed&&!g.receipt());
    check("cannot acknowledge initial packet as consecutive",!g.commit(*b,trusted,Admission::Consecutive)&&!g.receipt());
    check("explicit reseed acknowledgement installs receipt",g.commit(*b,trusted,Admission::RequiresReseed)&&g.receipt()->seed.frame==100);
    check("identical duplicate idempotent",g.inspect(*b,trusted)==Admission::Duplicate&&g.commit(*b,trusted,Admission::Duplicate));
    auto next=p;next.seed.frame=101;next.seed.bodies[0].pose.p.x=2;
    auto n=encode(next);check("consecutive same topology accepted",n&&g.inspect(*n,trusted)==Admission::Consecutive&&g.commit(*n,trusted,Admission::Consecutive));
    check("old packet rejected",g.inspect(*b,trusted)==Admission::Rejected);
    auto conflict=next;conflict.seed.bodies[0].pose.p.x=3;auto cb=encode(conflict);
    check("same frame conflicting pose rejected",cb&&g.inspect(*cb,trusted)==Admission::Rejected&&g.receipt()->seed.frame==101);
    auto gap=next;gap.seed.frame=110;auto gb=encode(gap);
    check("gap requires explicit reseed",gb&&g.inspect(*gb,trusted)==Admission::RequiresReseed&&!g.commit(*gb,trusted,Admission::Consecutive));
    auto wrong=gap;wrong.geometry.digest[0]^=1;auto wb=encode(wrong);
    check("digest not independently admitted rejected",wb&&g.inspect(*wb,trusted)==Admission::Rejected);
    wrong=gap;wrong.seed.segments[0].ghostAfter.x=-5200;wb=encode(wrong);
    check("mutated ghost with same digest rejected",wb&&g.inspect(*wb,trusted)==Admission::Rejected);
    wrong=gap;wrong.seed.groups.pop_back();wrong.seed.members.erase(wrong.seed.members.begin()+1);wrong.seed.joints.resize(2);wrong.seed.bodies.erase(wrong.seed.bodies.begin()+4,wrong.seed.bodies.begin()+7);wb=encode(wrong);
    check("valid-looking omitted rig rejected against trusted manifest",wb&&g.inspect(*wb,trusted)==Admission::Rejected);
    wrong=gap;wrong.seed.members[0].generation=2;wb=encode(wrong);
    check("wrong generation rejected",wb&&g.inspect(*wb,trusted)==Admission::Rejected);
    wrong=gap;wrong.seed.ownPlayer=258;wb=encode(wrong);
    check("wrong recipient rejected",wb&&g.inspect(*wb,trusted)==Admission::Rejected);
    wrong=gap;wrong.seed.bodies[0].mass=81;wb=encode(wrong);
    check("unapproved body descriptor rejected",wb&&g.inspect(*wb,trusted)==Admission::Rejected);
    wrong=gap;wrong.geometry.job++;wb=encode(wrong);
    check("geometry identity change without revision rejected even with new lease",wb&&g.inspect(*wb,wrong)==Admission::Rejected);
    auto changed=gap;changed.seed.frame=102;changed.seed.revision++;changed.seed.geometryRevision++;changed.geometry.transaction++;changed.geometry.job++;changed.geometry.activationTick=102;changed.geometry.digest[0]^=3;
    changed.seed.segments[0].key=k(21);changed.seed.high=21;
    auto reused=changed;reused.seed.segments[0].key=k(14);auto rb=encode(reused);
    check("previously allocated absent key cannot become new terrain",rb&&g.inspect(*rb,reused)==Admission::Rejected);
    auto category=changed;category.seed.segments[0].key=k(2);category.seed.bodies[0].key=k(22);
    category.seed.members[0].capsule=k(22);category.seed.members[0].last.pawn=k(22);category.seed.high=22;
    std::sort(category.seed.bodies.begin(),category.seed.bodies.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});
    auto cat=encode(category);
    check("retained body ID cannot become terrain",cat&&g.inspect(*cat,category)==Admission::Rejected);
    auto descriptor=changed;descriptor.seed.bodies[0].mass=81;auto db=encode(descriptor);
    check("descriptor mutation under retained ID refused",db&&g.inspect(*db,descriptor)==Admission::Rejected);
    auto early=changed;early.geometry.activationTick=101;auto eb=encode(early);
    check("new geometry cannot predate last old-geometry receipt",eb&&g.inspect(*eb,early)==Admission::Rejected);
    auto ch=encode(changed);
    check("new geometry requires trusted separate topology and reseed",ch&&g.inspect(*ch,trusted)==Admission::Rejected&&g.inspect(*ch,changed)==Admission::RequiresReseed);
    check("explicit new geometry commit",ch&&g.commit(*ch,changed,Admission::RequiresReseed)&&g.receipt()->seed.geometryRevision==3);
    check("stale previous geometry rejected even with old lease",g.inspect(*gb,trusted)==Admission::Rejected);
    auto retired=changed;retired.seed.frame=103;retired.seed.revision++;retired.seed.geometryRevision++;
    retired.geometry.transaction++;retired.geometry.job++;retired.geometry.activationTick=103;retired.geometry.digest[0]^=4;
    retired.seed.segments[0].key=k(1);auto retiredBytes=encode(retired);
    check("actually retired terrain ID cannot return in next revision",retiredBytes&&g.inspect(*retiredBytes,retired)==Admission::Rejected);
    auto other=changed;other.seed.frame=103;other.geometry.world++;auto ob=encode(other);
    check("foreign world requires explicit reset",ob&&g.inspect(*ob,other)==Admission::Rejected);
    g.reset();check("explicit reset clears authority floor",!g.receipt()&&ob&&g.inspect(*ob,other)==Admission::RequiresReseed);
    auto future=p;future.geometry.activationTick=101;check("future activation cannot be used",!encode(future));
    auto empty=p;empty.geometry.digest={};check("empty digest refused",!encode(empty));
    std::cout<<"packet_bytes="<<b->size()<<" max_packet_bytes="<<MaxPacket<<" truncated_prefixes="<<b->size()<<"\n";
    std::cout<<"TOPOLOGY_WIRE_RESULT "<<total-fail<<"/"<<total<<" PASS\n";return fail?1:0;
}
