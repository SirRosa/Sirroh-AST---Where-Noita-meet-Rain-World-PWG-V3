#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"

namespace pwg::field::a2::f5 {
// Test-only isolated native adapter, not an RPC endpoint. The actual
// authoritative GameMode and its existing CommitPermit must call this.
// No save path is accepted from a player, packet, or client command.
class FAsyncNativeTerrainDurability final : public ICommitGate {
    TWeakObjectPtr<AGameModeBase> Owner;
    AsyncCommitGate Gate;
    static bool IsHost(const AGameModeBase& gm) noexcept {
        if(!IsInGameThread()||!gm.HasAuthority())return false;
        const auto* world=gm.GetWorld();
        return world&&world->GetAuthGameMode()==&gm&&world->GetNetMode()==NM_ListenServer;
    }
    bool Host()const noexcept {
        if(!IsInGameThread())return false;
        const auto* gm=Owner.Get();
        return gm&&IsHost(*gm);
    }
    static bool Physical(const fs::path& p) {
#if PLATFORM_WINDOWS
        if(::GetDriveTypeW(p.root_path().c_str())!=DRIVE_FIXED)return false;
        const auto attr=::GetFileAttributesW(p.c_str());
        if(attr==INVALID_FILE_ATTRIBUTES){
            const auto err=::GetLastError();
            return err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND;
        }
        return !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
#else
        // Native path policy must be explicitly implemented for another platform.
        (void)p;return false;
#endif
    }
    static bool IsSeparate(const fs::path& p,const fs::path& protectedRoot) {
        std::error_code ec;
        if(!fs::is_directory(protectedRoot,ec)||ec)return false;
        for(auto q=p;;q=q.parent_path()){
            const bool same=fs::equivalent(q,protectedRoot,ec);
            if(ec||same)return false;
            if(q==q.parent_path())break;
        }
        return true;
    }
    static bool IsTesterRoot(const fs::path& p) {
        std::error_code ec;
        const fs::path allowed(L"D:/PWGT");
        if(!p.is_absolute()||!fs::is_directory(allowed,ec)||ec)return false;
        // Every component was already checked by SafePhysical, including
        // ancestors. No arbitrary path inside the project, even in a pilot.
        for(auto q=p;;q=q.parent_path()){
            if(fs::equivalent(q,allowed,ec)&&!ec)return q!=p;
            if(ec||q==q.parent_path())return false;
        }
    }
    FAsyncNativeTerrainDurability(AGameModeBase& gm,fs::path dir,W::Identity identity,J::Root anchor,uint64_t lead):
        Owner(&gm),Gate(std::move(dir),Physical,std::move(identity),std::move(anchor),lead){}
public:
    FAsyncNativeTerrainDurability(const FAsyncNativeTerrainDurability&)=delete;
    FAsyncNativeTerrainDurability& operator=(const FAsyncNativeTerrainDurability&)=delete;
    static std::unique_ptr<FAsyncNativeTerrainDurability> Open(AGameModeBase& gm,bool explicitlyEnabled,
            const fs::path& isolatedRoot,W::Identity identity,J::Root anchor,uint64_t leadTicks){
        if(!explicitlyEnabled||!IsHost(gm)||!anchor||!identity.valid()||!leadTicks||
           isolatedRoot.filename()!=fs::path("F5-Isolated"))return {};
        try {
            const auto dir=isolatedRoot/"TerrainJournal";
            std::error_code ec;
            if(!P::SafePhysical(dir,Physical)||!fs::is_directory(dir,ec)||ec||!IsTesterRoot(dir))return {};
            // The tester provisions the directory OUTSIDE the project and actual Saved.
            // No creation in or fallback to an existing real user-save namespace.
            const FString project=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
            const FString saved=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
            if(!IsSeparate(dir,fs::path(*project))||!IsSeparate(dir,fs::path(*saved)))return {};
            return std::unique_ptr<FAsyncNativeTerrainDurability>(new FAsyncNativeTerrainDurability(gm,dir,std::move(identity),std::move(anchor),leadTicks));
        } catch (...) { return {}; }
    }
    // All cold operations only before native frame admission, not in fixed-step.
    Recovery Inspect(const Receipt* witness=nullptr)const{
        return Host()?Gate.inspect(P::Access::ServerInternal,witness):Recovery{Status::Denied};
    }
    Status StartNew(const J::Root& anchor){
        return Host()?Gate.startNew(P::Access::ServerInternal,anchor):Status::Denied;
    }
    Status BeginReplay(const J::Root& anchor,const Receipt* witness,bool knownNoAck=false){
        return Host()?Gate.beginReplay(P::Access::ServerInternal,anchor,witness,knownNoAck):Status::Denied;
    }
    bool deferred()const noexcept override{return true;}
    uint64_t leadTicks()const noexcept override{return Gate.leadTicks();}
    bool schedule(const J::BoundLease& b)override{return Host()&&Gate.schedule(b);}
    bool pollIO()noexcept override{return Host()&&Gate.pollIO();}
    bool prepared(const J::BoundLease& b)const noexcept override{return Host()&&Gate.prepared(b);}
    bool publicationPending()const noexcept override{return Host()&&Gate.publicationPending();}
    bool recoveredHead(const J::BoundLease& b)const noexcept override{return Host()&&Gate.recoveredHead(b);}
    bool replaying()const noexcept override{return Host()&&Gate.replaying();}
    bool readyForAdmission()const noexcept override{return Host()&&Gate.readyForAdmission();}
    std::optional<ReplayRecord> nextReplay()const override{return Host()?Gate.nextReplay():std::nullopt;}
    J::Code before(const J::CommitPermit& p,const J::BoundLease& b)noexcept override{return Host()?Gate.before(p,b):J::Code::Poisoned;}
    bool published(const J::BoundLease& b,const J::Root& r)noexcept override{return Host()&&Gate.published(b,r);}
    void abandoned()noexcept override{Gate.abandoned();} // game thread, even if GM ended
    std::optional<Receipt> ReceiptForPublished(const J::BoundLease& b)const noexcept{
        return Host()?Gate.publishedReceipt(b):std::nullopt;
    }
    uint64_t IoMicros()const noexcept{return Host()?Gate.ioMicros():0;}
    IoMetrics Metrics()const noexcept{return Host()?Gate.ioMetrics():IoMetrics{};}
};
} // namespace pwg::field::a2::f5
