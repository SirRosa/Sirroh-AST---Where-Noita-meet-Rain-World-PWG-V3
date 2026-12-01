#include "Traversal/MontageTimeline.h"
#include <iostream>
#include <cstdlib>
using namespace pwg::traversal;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);}}while(false)
int main(){
    ClipSample s; s.scope={1,2,3,4};s.action=10;s.asset=20;s.assetRevision=1;s.section=1;s.simTick=100;s.length=3;s.position=.5;
    auto first=projectClip({},1,s,SampleKind::Forward);
    CHECK(first.command==ClipCommand::CreateAndSeek&&first.next.generation==1);
    CHECK(first.from==.5&&first.to==.5); // no retroactive events [0,start)
    auto c=first.next;
    s.simTick=101;s.position=.6;
    auto a=projectClip(c,2,s,SampleKind::Forward);
    CHECK(a.command==ClipCommand::AdvanceCosmeticRange&&a.from==.5&&a.to==.6);
    CHECK(c.last.position==.5); // old cursor was never overwritten
    CHECK(a.next.last.position==.6);
    CHECK(projectClip(a.next,2,s,SampleKind::Forward).command==ClipCommand::Ignored);
    CHECK(projectClip(a.next,0,s,SampleKind::Forward).command==ClipCommand::Ignored);
    auto bad=s;bad.position=4;
    CHECK(projectClip(a.next,3,bad,SampleKind::Forward).command==ClipCommand::Invalid);
    bad=s;bad.length=4;
    CHECK(projectClip(a.next,3,bad,SampleKind::Correction).command==ClipCommand::Invalid);
    bad=s;bad.simTick=99;bad.position=.4;
    CHECK(projectClip(a.next,3,bad,SampleKind::Forward).command==ClipCommand::Invalid);
    auto rewind=projectClip(a.next,3,bad,SampleKind::Correction);
    CHECK(rewind.command==ClipCommand::Seek&&rewind.from==.4&&rewind.to==.4);
    s.simTick=102;s.position=.7;
    CHECK(projectClip(rewind.next,4,s,SampleKind::Correction).command==ClipCommand::Seek);
    s.phase=ClipPhase::BlendingOut;s.blendSeconds=.2;
    auto blend=projectClip(a.next,3,s,SampleKind::Forward);
    CHECK(blend.beginBlend);
    s.simTick=103;s.position=.8;
    auto blend2=projectClip(blend.next,4,s,SampleKind::Forward);
    CHECK(!blend2.beginBlend);
    s.phase=ClipPhase::Playing;s.simTick=100;s.position=.5;
    CHECK(projectClip(blend2.next,5,s,SampleKind::Forward).command==ClipCommand::Invalid);
    auto undoBlend=projectClip(blend2.next,5,s,SampleKind::Correction);
    CHECK(undoBlend.command==ClipCommand::CreateAndSeek&&undoBlend.retireGeneration==1);
    CHECK(undoBlend.next.generation==2);
    CHECK(!ownsClipCallback(undoBlend.next,s.scope,s.action,1));
    CHECK(ownsClipCallback(undoBlend.next,s.scope,s.action,2));
    s.phase=ClipPhase::Finished;s.simTick=104;s.position=3;
    auto finish=projectClip(undoBlend.next,6,s,SampleKind::Forward);
    CHECK(finish.command==ClipCommand::StopOwned&&finish.retireGeneration==2&&!finish.next.hasInstance);
    CHECK(!ownsClipCallback(finish.next,s.scope,s.action,2));
    CHECK(projectClip(finish.next,7,s,SampleKind::Forward).retireGeneration==0);
    s.phase=ClipPhase::Playing;s.position=.5;s.simTick=100;
    CHECK(projectClip(finish.next,7,s,SampleKind::Forward).command==ClipCommand::Invalid);
    auto revive=projectClip(finish.next,7,s,SampleKind::Correction);
    CHECK(revive.command==ClipCommand::CreateAndSeek&&revive.next.generation==3);
    auto sameAsset=s;++sameAsset.action;sameAsset.simTick=105;
    auto newAction=projectClip(revive.next,8,sameAsset,SampleKind::Forward);
    CHECK(newAction.command==ClipCommand::CreateAndSeek&&newAction.retireGeneration==3);
    CHECK(newAction.next.generation==4);
    CHECK(!ownsClipCallback(newAction.next,s.scope,s.action,3));
    auto section=sameAsset;++section.section;++section.simTick;section.position=0;
    CHECK(projectClip(newAction.next,9,section,SampleKind::Forward).command==ClipCommand::Seek);
    section=sameAsset;++section.cycle;++section.simTick;section.position=.1;
    CHECK(projectClip(newAction.next,9,section,SampleKind::Forward).command==ClipCommand::Seek);
    section=sameAsset;++section.simTick;section.position=.1;
    CHECK(projectClip(newAction.next,9,section,SampleKind::Forward).command==ClipCommand::Seek);
    auto rate=sameAsset;rate.rate=-1;rate.position=2;
    auto revStart=projectClip({},1,rate,SampleKind::Forward);
    rate.position=1.9;++rate.simTick;
    auto rev=projectClip(revStart.next,2,rate,SampleKind::Forward);
    CHECK(rev.command==ClipCommand::AdvanceCosmeticRange&&rev.from==2&&rev.to==1.9);
    auto suspended=rate;suspended.phase=ClipPhase::Suspended;
    CHECK(projectClip(rev.next,3,suspended,SampleKind::Forward).command==ClipCommand::StopOwned);
    auto overflow=first.next;overflow.generation=UINT64_MAX;++s.action;
    CHECK(projectClip(overflow,2,s,SampleKind::Correction).command==ClipCommand::Invalid);
    auto reset=sameAsset;++reset.scope.pawnEpoch;
    CHECK(projectClip(newAction.next,9,reset,SampleKind::Correction).command==ClipCommand::CreateAndSeek);
    bad=s;bad.position=std::numeric_limits<double>::quiet_NaN();
    CHECK(projectClip(c,2,bad,SampleKind::Correction).command==ClipCommand::Invalid);
    std::cout<<"PASS "<<checks<<" timeline checks\n";
}
