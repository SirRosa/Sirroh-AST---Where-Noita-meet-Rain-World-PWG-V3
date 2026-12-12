#include "Physics2D/GP020Terrain/J2RetiredCallbackFence32.h"
#include <iostream>
using namespace d32::terrain::j3::j2callback;
int main(){
    int n=0,f=0;
    auto check=[&](const char* name,bool ok){++n;if(!ok){++f;std::cout<<"FAIL "<<name<<'\n';}};
    const Stamp retired{9,51,7,3,200,100,true,9};
    const Stamp pre{};
    check("queued live old member",allows(true,true,true,true,retired,retired));
    check("retired exact old actor",allows(true,false,false,false,retired,retired));
    check("foreign actor",!allows(false,false,false,false,retired,retired));
    check("live member cannot hold",!allows(true,true,false,true,retired,retired));
    check("nonmember with body",!allows(true,false,false,true,retired,retired));
    check("prebody no member",allows(true,false,false,false,pre,std::nullopt));
    check("prebody cannot strip seed",!allows(true,false,false,false,pre,retired));
    check("seed-free member without capsule cannot hold",!allows(true,true,true,true,pre,std::nullopt));
    check("queued seed-free actor",allows(true,true,true,true,retired,std::nullopt));
    check("foreign seed-free actor",!allows(false,false,false,false,retired,std::nullopt));
    auto s=retired;s.epoch++;check("foreign epoch",!allows(true,false,false,false,retired,s));
    s=retired;s.capsule++;check("successor capsule",!allows(true,false,false,false,retired,s));
    s=retired;s.revision++;check("foreign roster revision",!allows(true,false,false,false,retired,s));
    s=retired;s.geometry++;check("foreign geometry revision",!allows(true,false,false,false,retired,s));
    s=retired;s.nativeOrigin++;check("foreign native origin",!allows(true,false,false,false,retired,s));
    s=retired;s.frame++;check("future frame",!allows(true,false,false,false,retired,s));
    s=retired;s.frame=0;check("zero frame",!allows(true,false,false,false,retired,s));
    s=retired;s.frame--;check("earlier exact frame",allows(true,false,false,false,retired,s));
    s=retired;s.authority=false;check("predicted seed",!allows(true,false,false,false,retired,s));
    s=retired;s.protocol=5;check("attached NP5",!allows(true,false,false,false,retired,s));
    s=retired;s.protocol=10;check("unsupported NP10",!allows(true,false,false,false,retired,s));
    s=retired;s.geometry=0;check("no geometry witness",!allows(true,false,false,false,s,s));
    std::cout<<"J2_CALLBACK_FENCE "<<(n-f)<<"/"<<n<<" "<<(f?"FAIL":"PASS")<<'\n';
    return f?1:0;
}
