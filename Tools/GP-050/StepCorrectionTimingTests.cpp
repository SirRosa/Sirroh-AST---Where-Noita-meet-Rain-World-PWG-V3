// Replay actual CP108 plan availability/stance changes using the exact
// runtime timing/rate limiter. Goals are deliberately adversarial controls,
// not a replacement for live animation/foot contact acceptance.
#include "PWGStepCorrectionTiming.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <limits>
#include <map>
#include <string>
using namespace PWGStepPose;
int main(int argc,char** argv){
    assert(argc==2);
    std::ifstream in(argv[1]);assert(in);
    std::map<std::uint64_t,bool> actual;
    std::string line;
    const std::string marker="GP050_STEP_RENDER_FRAME frame=";
    while(std::getline(in,line)){
        const auto i=line.find(marker);if(i==std::string::npos)continue;
        const auto f=std::stoull(line.substr(i+marker.size()));
        const auto pos=line.find("stance=",i);
        assert(pos!=std::string::npos);
        assert(actual.emplace(f,line.compare(pos+7,6,"foot_r")==0).second);
    }
    assert(actual.size()==2045);
    FRenderCorrectionClock clock;double translation=0.,rotation=0.;
    std::uint64_t entries=0,exits=0,swaps=0,repeated=0;
    bool previous=false,lastSide=false;
    double maxTranslation=0.,maxRotation=0.;
    const auto first=actual.begin()->first,last=actual.rbegin()->first;
    for(auto frame=first;frame<=last+240;++frame){
        auto it=actual.find(frame);bool active=it!=actual.end();
        bool side=active?it->second:false;
        if(active&&!previous)++entries;
        if(!active&&previous)++exits;
        if(active&&previous&&side!=lastSide)++swaps;
        const double t=active?(side?24.:-24.):0.;
        const double a=active?(side?120.:-120.):0.;
        auto b=clock.Advance(frame,1./60.);
        assert(b.Seconds==1./60.);
        auto td=t-translation,ad=a-rotation;
        const double tc=td*b.TranslationFraction(std::abs(td));
        const double ac=ad*b.RotationFraction(std::abs(ad));
        assert(std::abs(tc)<=1.500001&&std::abs(ac)<=12.000001);
        translation+=tc;rotation+=ac;
        maxTranslation=std::max(maxTranslation,std::abs(tc));
        maxRotation=std::max(maxRotation,std::abs(ac));
        assert(clock.Advance(frame,1.).Seconds==0.);
        assert(clock.Advance(frame-1,1.).Seconds==0.);
        ++repeated;
        previous=active;lastSide=side;
    }
    assert(entries==70&&exits==70&&swaps>0);
    assert(std::abs(translation)<1e-8&&std::abs(rotation)<1e-8);
    auto h=clock.Advance(last+241,2.);
    assert(h.Seconds==FCorrectionBudget::MaxSeconds);
    assert(h.TranslationFraction(100.)==.03&&h.RotationFraction(120.)==.2);
    assert(clock.Advance(last+242,std::numeric_limits<double>::quiet_NaN()).Seconds==0.);
    assert(clock.Advance(last+243,-1.).Seconds==0.);
    std::printf("GP050_CP109_TIMING_REPLAY PASS observed=%zu entries=%llu exits=%llu swaps=%llu repeated=%llu max_cm=%.3f max_deg=%.3f neutral=1\n",
        actual.size(),(unsigned long long)entries,(unsigned long long)exits,(unsigned long long)swaps,(unsigned long long)repeated,maxTranslation,maxRotation);
}
