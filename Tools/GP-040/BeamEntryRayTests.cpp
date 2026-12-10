#include "BeamEntryRay32.h"
#include <cstdio>
using d32::FirstNativeBeamHit32;
int main(){
    auto WDef=b2DefaultWorldDef(); WDef.gravity={0,0};
    auto W=b2CreateWorld(&WDef);
    auto Box=[&](b2Vec2 p,b2Vec2 half,b2BodyType type,bool sensor=false){
        auto D=b2DefaultBodyDef();D.type=type;D.position=p;
        auto B=b2CreateBody(W,&D);auto S=b2DefaultShapeDef();S.isSensor=sensor;
        auto P=b2MakeBox(half.x,half.y);b2CreatePolygonShape(B,&S,&P);return B;
    };
    auto Beam=Box({0,0},{1,.1f},b2_staticBody);
    auto Pawn=Box({0,.25f},{.2f,.15f},b2_dynamicBody);
    const b2Vec2 Delta{0,-.35f};
    auto Ray=[&](float x,float z=.25f){return FirstNativeBeamHit32(Pawn,Beam,{x,z},Delta);};
    auto Check=[&](bool v,int n){if(!v)std::printf("FAIL %d\n",n);return v;};
    if(!Check(Ray(0),1)||!Check(Ray(.95f),2)||!Check(!Ray(1.05f),3))return 1;
    auto Block=Box({0,.18f},{.1f,.02f},b2_staticBody);
    if(!Check(!Ray(0),4)||!Check(Ray(.5f),5))return 2;
    b2DestroyBody(Block);
    auto Inside=Box({0,.25f},{.1f,.1f},b2_staticBody);
    if(!Check(!Ray(0),6))return 3;
    b2DestroyBody(Inside);
    auto Sensor=Box({0,.18f},{.1f,.02f},b2_staticBody,true);
    if(!Check(Ray(0),7))return 4;
    b2DestroyBody(Sensor);
    auto Tie=Box({0,0},{1,.1f},b2_staticBody);
    if(!Check(!Ray(0),8))return 5;
    b2DestroyBody(Tie);
    auto Below=Box({0,-.2f},{.5f,.05f},b2_staticBody);
    if(!Check(Ray(0),9))return 6;
    if(!Check(!FirstNativeBeamHit32(Pawn,Pawn,{0,.25f},Delta),10)||
       !Check(!FirstNativeBeamHit32(Pawn,Beam,{0,.25f},{0,.35f}),11))return 7;
    const auto Hash=b2World_GetStateHash(W);
    if(!Check(Ray(0),12)||!Check(b2World_GetStateHash(W)==Hash,13))return 8;
    b2DestroyBody(Below);b2DestroyWorld(W);
    std::puts("BEAM_NATIVE_RAY_PASS 13");
}
