// GP-040: pure presentation reconciliation policy. No RPC, gameplay notify or movement effects.
#pragma once
#include "Traversal/TargetTicket.h"
#include <limits>
namespace pwg::traversal {
enum class ClipPhase:uint8_t {Playing,BlendingOut,Finished,Suspended};
enum class SampleKind:uint8_t {Forward,Correction};
struct ClipSample {
    Scope scope;
    uint64_t action=0,asset=0,assetRevision=0,section=0,cycle=0,simTick=0;
    double position=0,length=0,rate=1,blendSeconds=0;
    ClipPhase phase=ClipPhase::Playing;
    bool valid()const {
        return scope.valid()&&action&&asset&&assetRevision&&section&&
            unsigned(phase)<=unsigned(ClipPhase::Suspended)&&
            std::isfinite(position)&&std::isfinite(length)&&std::isfinite(rate)&&
            std::isfinite(blendSeconds)&&length>0&&position>=0&&position<=length&&rate!=0&&blendSeconds>=0;
    }
};
inline bool sameClip(const ClipSample& a,const ClipSample& b) {
    return a.scope==b.scope&&a.action==b.action&&a.asset==b.asset&&a.assetRevision==b.assetRevision;
}
inline bool visible(ClipPhase p) {return p==ClipPhase::Playing||p==ClipPhase::BlendingOut;}
struct ClipCursor {
    ClipSample last;
    uint64_t serial=0,generation=0; // LOCAL presentation identity, never rewind with NP
    bool hasSample=false,hasInstance=false;
};
enum class ClipCommand:uint8_t {Invalid,Ignored,CreateAndSeek,Seek,AdvanceCosmeticRange,StopOwned};
struct ClipUpdate {
    ClipCursor next;
    ClipCommand command=ClipCommand::Invalid;
    uint64_t retireGeneration=0;
    double from=0,to=0;
    bool beginBlend=false;
    // AdvanceCosmeticRange is data for the approved cosmetic dispatcher. It does NOT
    // authorize arbitrary AST montage notifies, StateManager writes or native traversal RPC.
};
// Caller submits only FINAL admitted simulation/presentation snapshots. Correction includes
// rollback, hard resync and authoritative action/clip replacement, even when its tick is newer.
// Dispatch/cleanup callbacks carry generation; never identify a montage instance by asset alone.
inline ClipUpdate projectClip(const ClipCursor& old,uint64_t serial,const ClipSample& sample,SampleKind kind) {
    ClipUpdate out;out.next=old;
    if(!serial||serial<=old.serial){out.command=ClipCommand::Ignored;return out;}
    if(!sample.valid()||unsigned(kind)>unsigned(SampleKind::Correction))return out;
    const bool same=old.hasSample&&sameClip(old.last,sample);
    if(same&&sample.length!=old.last.length)return out; // content changed without revision
    if(same&&kind==SampleKind::Forward&&sample.simTick<old.last.simTick)return out;
    if(same&&kind==SampleKind::Forward&&old.last.phase==ClipPhase::BlendingOut&&sample.phase==ClipPhase::Playing)return out;
    const bool wantsInstance=visible(sample.phase);
    // Finish/suspend is terminal for this instance. Correction may resurrect the ACTION,
    // but receives a fresh presentation generation so callbacks from before rewind are stale.
    if(same&&!old.hasInstance&&old.hasSample&&wantsInstance&&kind==SampleKind::Forward)return out;
    const bool replace=wantsInstance&&(!old.hasInstance||!same||
        (kind==SampleKind::Correction&&old.last.phase==ClipPhase::BlendingOut&&sample.phase==ClipPhase::Playing));
    if(replace&&old.generation==std::numeric_limits<uint64_t>::max())return out;
    // Snapshot before assignment: avoid aliasing a map entry that is overwritten with sample.
    const ClipSample previous=old.last;
    out.next.last=sample;out.next.serial=serial;out.next.hasSample=true;
    out.to=sample.position;out.from=sample.position;
    if(!wantsInstance){
        out.command=ClipCommand::StopOwned;
        if(old.hasInstance)out.retireGeneration=old.generation;
        out.next.hasInstance=false;
        return out;
    }
    out.next.hasInstance=true;
    if(replace){
        if(old.hasInstance)out.retireGeneration=old.generation;
        ++out.next.generation;out.command=ClipCommand::CreateAndSeek;
    }else{
        const bool sameRange=previous.section==sample.section&&previous.cycle==sample.cycle&&
            ((previous.rate>0)==(sample.rate>0));
        const bool ordered=sample.rate>0?sample.position>=previous.position:sample.position<=previous.position;
        const bool forward=kind==SampleKind::Forward&&sample.simTick>previous.simTick&&sameRange&&ordered;
        out.command=forward?ClipCommand::AdvanceCosmeticRange:ClipCommand::Seek;
        if(forward)out.from=previous.position;
    }
    out.beginBlend=sample.phase==ClipPhase::BlendingOut&&(replace||previous.phase!=ClipPhase::BlendingOut);
    return out;
}
inline bool ownsClipCallback(const ClipCursor& c,const Scope& scope,uint64_t action,uint64_t generation) {
    return c.hasInstance&&c.last.scope==scope&&c.last.action==action&&c.generation==generation;
}
} // namespace pwg::traversal
