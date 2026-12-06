#pragma once
#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "UObject/StrongObjectPtr.h"

namespace PWGv3Visual {
// Optional cosmetic overlay on the actual pawn mesh, not a proxy or second rig.
// Never changes base materials, animation, physics, collision or replication.
// A selects the local view's actual opaque main mesh, after camera admission.
class FCharacterRim final {
    TWeakObjectPtr<USkeletalMeshComponent> Mesh;
    TStrongObjectPtr<UMaterialInterface> Applied;
public:
    FCharacterRim()=default;
    FCharacterRim(const FCharacterRim&)=delete;
    FCharacterRim& operator=(const FCharacterRim&)=delete;
    ~FCharacterRim(){Reset();}
    bool Init(APawn& ActualPawn,USkeletalMeshComponent& ActualMesh,UMaterialInterface& Rim){
        if(!IsInGameThread()||Applied.Get()||ActualMesh.GetOwner()!=&ActualPawn||
           !ActualMesh.IsRegistered()||Rim.GetBlendMode()!=BLEND_Translucent||
           ActualMesh.GetOverlayMaterial()||ActualMesh.GetNumMaterials()<=0)return false;
        // Do not fill holes in masked/translucent clothing or replace an
        // overlay already in use by the game (including per-slot overrides).
        TArray<TObjectPtr<UMaterialInterface>> Slots;
        ActualMesh.GetMaterialSlotsOverlayMaterial(Slots);
        for(const auto& Slot:Slots)if(Slot)return false;
        for(int32 I=0;I<ActualMesh.GetNumMaterials();++I){
            const auto* M=ActualMesh.GetMaterial(I);
            if(!M||M->GetBlendMode()!=BLEND_Opaque)return false;
        }
        Mesh=&ActualMesh;Applied.Reset(&Rim);
        ActualMesh.SetOverlayMaterial(&Rim);
        if(ActualMesh.GetOverlayMaterial()!=&Rim){Reset();return false;}
        return true;
    }
    void Reset(){
        check(IsInGameThread());
        if(auto* C=Mesh.Get())if(C->GetOverlayMaterial()==Applied.Get())C->SetOverlayMaterial(nullptr);
        Mesh.Reset();Applied.Reset();
    }
};
} // namespace PWGv3Visual
