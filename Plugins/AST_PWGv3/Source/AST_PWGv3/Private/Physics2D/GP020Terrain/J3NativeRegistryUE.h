// UE observation bridge for the J3 owner. No authentication provider is
// implemented here. Current post-activation Login gate stays closed.
#pragma once
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
#include "J3DeveloperGrants32.h" // Complete types before UE template instantiation.
#endif
#include "J3NativeRegistry32.h"
#include "PWGv3SandboxGameMode.h"
#include "Engine/Player.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
namespace PWGv3J3UE {
struct FWeakNativeObject {
    TWeakObjectPtr<UObject> Object;
    FWeakNativeObject()=default;
    explicit FWeakNativeObject(UObject* In):Object(In){}
    bool valid()const noexcept{return Object.IsValid();}
    bool operator==(const FWeakNativeObject& Other)const noexcept{
        return Object.HasSameIndexAndSerialNumber(Other.Object);
    }
};
using FNativeObjects=d32::terrain::j3::NativeObjects<FWeakNativeObject>;
using FNativeRegistry=d32::terrain::j3::NativePeerRegistry<FWeakNativeObject>;
// Read only, on the server game thread. The channel object is the actual
// local player or network connection, not a PlayerState field or URL option.
inline std::optional<FNativeObjects> ObserveNativePossession(APWGv3SandboxController& PC){
    if(!IsInGameThread()||!IsValid(&PC)||!PC.HasAuthority()||PC.GetNetMode()!=NM_ListenServer)return {};
    auto* PS=PC.GetPlayerState<APWGv3SandboxPlayerState>();
    APawn* Pawn=PC.GetPawn().Get();
    auto* World=PC.GetWorld();
    UPlayer* Channel=PC.IsLocalController()?static_cast<UPlayer*>(PC.GetLocalPlayer()):static_cast<UPlayer*>(PC.GetNetConnection());
    if(!IsValid(World)||!IsValid(Channel)||!IsValid(PS)||!IsValid(Pawn)||
       PS->GetWorld()!=World||Pawn->GetWorld()!=World||!PS->HasAuthority()||!Pawn->HasAuthority()||
       Pawn->GetController()!=&PC||PS->GetPawn()!=Pawn||Pawn->GetPlayerState()!=PS||
       Channel->PlayerController!=&PC)return {};
    FNativeObjects R{FWeakNativeObject(Channel),FWeakNativeObject(&PC),FWeakNativeObject(PS),FWeakNativeObject(Pawn)};
    if(!R.valid())return {};
    return R;
}
// Server possession callback may consume only an EXISTING verified row.
 // No proof construction, alternate registry, or credential interpretation.
inline std::optional<d32::terrain::j3::PeerPossession> AttachReservedPossession(
        FNativeRegistry& Registry,const d32::terrain::j3::PeerConnection& Id,
        APWGv3SandboxController& PC,const FNativeObjects& Expected){
    if(!Id.valid())return {};
    auto Actual=ObserveNativePossession(PC);
    if(!Actual||*Actual!=Expected)return {};
    auto Attached=Registry.attachment(Id,Actual->connection);
    if(!Attached)return {};
    if(*Attached)return Registry.observe(Id,*Actual);
    return Registry.attach(Id,*Actual);
}
// A future owner calls NativePeerRegistry::reserve only from a real verified
// provider result bound to the exact UPlayer/UNetConnection and epoch. At
// possession and every RPC, pass this fresh server observation to attach or
// observe. Do not construct VerifiedConnection from GetUniqueId(), PlayerId,
// a client option or the diagnostic D2 broker. No login grant follows merely
// from ObserveNativePossession. Native generation remains PeerBinding's job.
}
