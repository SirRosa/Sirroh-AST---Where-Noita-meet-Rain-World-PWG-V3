// Focused CP59 regression: identical world identity does not authorize
// a capture retained by a replaced F5 gate. No native run or WAL write.
#include "WorldField/GP050/CatchupCheckpoint.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include <iostream>
namespace C=pwg::gp050::catchup;
namespace F=pwg::field;
namespace Q=F::a2::f5;
namespace W=F::a2::j3wire;
int main(){
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=F::a2::scaledfixture::SelectFixture(cfg,128);
    if(!reg||!active)return 1;
    const W::Identity id{cfg,reg,1,1,{{0,0},1,2},*active,true};
    if(!id.valid())return 2;
    const auto first=std::make_shared<Q::RetentionFence>(id);
    const auto replacement=std::make_shared<Q::RetentionFence>(id);
    const C::Budget budget{32*1024*1024,512*1024,3};
    C::Capture actual(id,budget,first),standalone(id,budget);
    int checks=0,failures=0;
    auto check=[&](bool v){++checks;if(!v)++failures;};
    check(first->matches(id)&&replacement->matches(id));
    check(actual.usesRetentionFence(first));
    check(!actual.usesRetentionFence(replacement));
    check(!actual.usesRetentionFence({}));
    check(!standalone.usesRetentionFence(first));
    check(!standalone.usesRetentionFence(replacement));
    bool otherThreadAccepted=true;
    std::thread worker([&]{otherThreadAccepted=actual.usesRetentionFence(first);});
    worker.join();
    check(!otherThreadAccepted);
    check(actual.usesRetentionFence(first));
    std::cout<<"CP59_R4_FENCE_IDENTITY "<<checks-failures<<"/"<<checks<<(failures?" FAIL":" PASS")<<'\n';
    return failures?1:0;
}
