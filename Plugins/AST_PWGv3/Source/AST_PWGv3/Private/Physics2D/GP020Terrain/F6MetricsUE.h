#pragma once
#include "CoreMinimal.h"
#include "WorldField/F6AccountingA.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
namespace PWGv3F6UE {
inline bool Enabled(){static const bool Yes=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP031Metrics"));return Yes;}
inline void Accounting(const TCHAR* Role,const pwg::j1::BoundLease& B,
        const std::optional<pwg::j1::FieldAccounting>& A,size_t History,size_t Wire,uint64_t Frame){
    if(!Enabled()||!A)return;
    const auto M=pwg::field::a2::f6Bytes(B);if(!M)return;
    UE_LOG(LogTemp,Display,TEXT("GP031_F6_ACCOUNT role=%s tx=%llu frame=%llu side=%u owners=%llu resident=%llu runs=%llu raw_cells=%llu raw_channels=%llu bgra_batch=%llu content_charge=%llu tracked_roots=%llu root_charge=%llu tracked_contents=%llu all_content_charge=%llu pending=%llu worker_job=%llu worker_us=%llu solver_history=%llu exact_wire=%llu"),
        Role,(unsigned long long)B->id.content.nextTx,(unsigned long long)Frame,unsigned(B->finalRoot->config().side),
        (unsigned long long)M->owners,(unsigned long long)M->resident,(unsigned long long)M->runs,
        (unsigned long long)M->rawCells,(unsigned long long)M->rawChannels,(unsigned long long)M->bgraPerBatch,
        (unsigned long long)M->chargedContent,(unsigned long long)A->rootCount,(unsigned long long)A->rootChargeBytes,
        (unsigned long long)A->contentCount,(unsigned long long)A->contentChargeBytes,(unsigned long long)A->pending,
        (unsigned long long)A->workerJob,(unsigned long long)A->workerMicros,(unsigned long long)History,(unsigned long long)Wire);
}
inline void Timing(const TCHAR* Role,const TCHAR* Phase,uint64_t Frame,double Ms,bool Commit){
    if(Enabled())UE_LOG(LogTemp,Display,TEXT("GP031_F6_TIME role=%s phase=%s frame=%llu ms=%.6f commit=%d"),
        Role,Phase,(unsigned long long)Frame,Ms,int32(Commit));
}
}
