// Value-only sequencing for the SP native output writer. It cannot grant
// authority or a native lease. One domain advance and one writer per frame.
#pragma once
#include <cstdint>
#include <limits>
namespace d32::p3 {
struct DesignedOutputFrames {
    enum class Phase {Idle,Rig,Recovery,Released};
    Phase phase=Phase::Idle;
    int64_t frame=-1,issued=-1,observed=-1;
    bool request=false;
    bool held()const noexcept{return phase==Phase::Rig||phase==Phase::Recovery;}
    bool begin(int64_t f)noexcept{
        if(phase!=Phase::Idle||f<0||f==std::numeric_limits<int64_t>::max())return false;
        phase=Phase::Rig;frame=f;return true;
    }
    bool canWrite(int64_t f)const noexcept{return held()&&frame==f&&issued<f;}
    bool wrote(int64_t f,bool recoverRequest)noexcept{
        if(!canWrite(f))return false;
        issued=f;request=phase==Phase::Rig&&recoverRequest;return true;
    }
    bool canObserve(int64_t next)const noexcept{
        return held()&&issued==frame&&observed<issued&&issued>=0&&issued<std::numeric_limits<int64_t>::max()&&next==issued+1;
    }
    bool observe(int64_t next,bool exactReceipt)noexcept{
        if(!exactReceipt||!canObserve(next))return false;
        observed=issued;return true;
    }
    bool canAdvance(int64_t f)const noexcept{
        return phase==Phase::Rig&&observed==frame&&issued==frame&&frame<std::numeric_limits<int64_t>::max()&&f==frame+1;
    }
    bool nextRig(int64_t f)noexcept{
        if(!canAdvance(f))return false;
        frame=f;request=false;return true;
    }
    bool startRecovery(int64_t f)noexcept{
        if(!canAdvance(f)||!request)return false;
        phase=Phase::Recovery;frame=f;request=false;return true;
    }
    bool release(int64_t f)noexcept{
        if(phase!=Phase::Recovery||observed!=frame||issued!=frame||frame==std::numeric_limits<int64_t>::max()||f!=frame+1)return false;
        phase=Phase::Released;request=false;return true;
    }
};
}
