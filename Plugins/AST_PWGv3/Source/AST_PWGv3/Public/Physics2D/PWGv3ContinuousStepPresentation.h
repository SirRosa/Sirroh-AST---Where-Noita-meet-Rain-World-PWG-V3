#pragma once
#include "CoreMinimal.h"
class APawn;

// Game-thread presentation sample from the sole native owner.
// A modeled stance is not a capsule contact or movement-mode authority.
struct FPWGv3ContinuousStepRead
{
    uint64 Epoch=0,Geometry=0,SourceKey=0,TargetKey=0,Frame=0;
    FVector2D SourceXZ=FVector2D::ZeroVector,TargetXZ=FVector2D::ZeroVector;
    float Progress=0;
    bool bTargetStance=false;
    uint8 Kind=0;
    bool bFloorOnly=false;
    float FloorDirection=0;
    bool bClearanceOnly=false;
};
// Local render readiness only; never grants gameplay access or physics authority.
enum class EPWGv3ContourStartup : uint8 { NotRequired, Waiting, Ready };
namespace PWGv3ContinuousStep
{
    AST_PWGV3_API EPWGv3ContourStartup ContourStartupState(const APawn& Pawn);
    AST_PWGV3_API bool StandaloneRequested();
    AST_PWGV3_API bool NetworkRequested();
    AST_PWGV3_API bool Requested();
    AST_PWGV3_API bool Read(const APawn& Pawn,FPWGv3ContinuousStepRead& Out);
    // Exact current native frame only, standalone, read-only static surface.
    AST_PWGV3_API bool ReadStaticFloor(const APawn& Pawn,uint64 Frame,double XCm,double& ZCm,uint64& Key);
}
