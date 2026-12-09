#include "Physics2D/GP020D32/World32.h"
#include <iostream>
#include <vector>
int main(){
    using namespace d32;
    // Exact section of CP509's actual source translated to native lane.
    // Probe only; UE source audit and live input are distinct.
    constexpr float Left=300,Right=400,Top=125,Bottom=120,Jump=484.320f;
    for(int dir:{-1,1}){
        World w(9);Key p{9,1},floor{9,2},beam{9,3};
        if(!w.capsule(p,{dir>0?Left-30:Right+30,117},30,86,80)||
           !w.box(floor,{350,-20},{1280,50},0,true,.7f)||
           !w.box(beam,{(Left+Right)*.5f,(Top+Bottom)*.5f},{(Right-Left)*.5f,(Top-Bottom)*.5f},0,true,.7f)||
           !w.setPawn(p)||!w.capture())return 1;
        auto step=[&](float speed,float jump){
            Command a;a.type=Command::Drive;a.key=p;a.value=speed;a.active=speed!=0;
            Command b;b.type=Command::Jump;b.key=p;b.value=jump;
            return w.step(w.tick()+1,{a,b})&&w.capture();
        };
        for(int i=0;i<30;++i)if(!step(0,0))return 2;
        if(w.ground(p).support!=floor)return 3;
        const auto start=w.tick();
        std::vector<std::pair<float,float>> cmds;std::vector<uint64_t> hashes;
        bool airborne=false,cleared=false,landed=false;float peak=-1000;
        for(int i=0;i<100&&!landed;++i){
            auto pos=w.pose(p);
            float speed=dir*(dir*(pos.p.x-350)<-4?165.f:0.f);
            const float j=i==0?Jump:0.f;
            if(!step(speed,j))return 4;
            cmds.push_back({speed,j});hashes.push_back(w.stateHash());
            auto now=w.pose(p);auto g=w.ground(p);
            airborne|=!g.support.id;cleared|=now.p.z-86>Top;peak=std::max(peak,now.p.z-86);
            if(i%5==0||g.support==beam)std::cout<<"tick "<<i<<" x "<<now.p.x<<" foot "<<now.p.z-86<<" vx "<<now.v.x<<" vz "<<now.v.z<<" ground "<<g.support.id<<"\n";
            landed=airborne&&cleared&&g.support==beam&&g.nz>.9f;
        }
        std::cout<<"dir "<<dir<<" peak "<<peak<<" landed "<<landed<<" x "<<w.pose(p).p.x<<"\n";
        if(!landed)return 5;
        int walk=0;
        for(;walk<90&&dir*(w.pose(p).p.x-350)<-20; ++walk){
            if(w.ground(p).support!=beam||!step(dir*60.f,0))return 8;
            cmds.push_back({dir*60.f,0.f});hashes.push_back(w.stateHash());
        }
        for(int i=0;i<20;++i){
            if(w.ground(p).support!=beam||!step(0,0))return 9;
            cmds.push_back({0.f,0.f});hashes.push_back(w.stateHash());
        }
        std::cout<<"WALK "<<walk<<" stop "<<w.pose(p).p.x<<" vx "<<w.pose(p).v.x<<" contact "<<w.ground(p).support.id<<"\\n";
        if(dir*(w.pose(p).p.x-350)<-25||std::abs(w.pose(p).v.x)>=1||w.ground(p).support!=beam)return 10;
        if(!w.restore(start))return 6;
        for(size_t i=0;i<cmds.size();++i)if(!step(cmds[i].first,cmds[i].second)||w.stateHash()!=hashes[i])return 7;
        std::cout<<"PASS replay "<<cmds.size()<<"\n";
    }
}
