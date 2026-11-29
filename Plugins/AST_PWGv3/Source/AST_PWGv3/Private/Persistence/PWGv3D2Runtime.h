#pragma once
#include "CoreMinimal.h"
#include "Persistence/PWGv3SandboxPersistence.h"
#include "SandboxPanel/PWGv3SandboxPanelService.h"
#include "PWGv3SandboxGameMode.h"

class FPWGv3D2Runtime final
{
public:
    explicit FPWGv3D2Runtime(APWGv3SandboxGameMode& InOwner);
    void Tick();
    void Logout(AController* Exiting);
    void Shutdown();
    FPWGv3SandboxPanelService* Panel() const { return Service.Get(); }
private:
    using FRequest = PWGv3Fixture::Request;
    using FSnapshot = PWGv3Persistence::Snapshot;
    using FPlayer = PWGv3Persistence::Player;
    using EStatus = PWGv3Persistence::Status;
    struct FPeer {
        TWeakObjectPtr<APWGv3SandboxController> PC;
        FTransform Old, Target;
        int32 OldMarker=0, TargetMarker=0;
        bool bMoveIgnored=false, bLookIgnored=false, bQuiesced=false;
    };
    bool Context() const;
    APWGv3SandboxController* LocalOperator() const;
    APWGv3SandboxController* FindPeer(const FString& Connection) const;
    EStatus Init(const FGuid& World);
    bool Prepare(const FRequest&, const FSnapshot*);
    bool Quiesce();
    bool Apply(const FRequest&, const FSnapshot*);
    bool Finish();
    bool Rollback();
    bool Gather(std::vector<FPlayer>& Out);
    bool Capture(APWGv3SandboxController& PC, FPlayer& Out) const;
    bool Respawn(APWGv3SandboxController& PC, const FTransform& Target);
    bool Clearance(const FPeer& Peer, const FTransform& Target, bool bIgnoreAll) const;
    void ProcessCommand();
    void CheckResetReady();
    bool WriteResetEvent(const FString& Id,const TCHAR* Event,double Time,const TCHAR* Status=nullptr);
    FString ResetId;
    int32 ResetReadyEpoch=INDEX_NONE;
    APWGv3SandboxGameMode& Owner;
    TUniquePtr<FPWGv3SandboxPersistence> Persistence;
    TUniquePtr<FPWGv3SandboxPanelService> Service;
    TArray<FPeer> TransactionPeers;
    std::map<std::string,FPlayer> Cache, OldCache;
    FString PrivateDir;
    double NextPoll=0;
    int64 LastCommand=0;
    int32 ReplySequence=0;
    TSharedPtr<FJsonObject> PendingReply;
    int32 ReplyRetries=0;
    bool bPilot=false, bAutoInitAttempted=false, bInitialAttempted=false, bImportedUnapplied=false;
};
