#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "WorldField/Persistence/F5DurableRotationSupervisor.h"
#include "WorldField/Persistence/F5RotationSupervisorWin32.h"
#include "WorldField/Persistence/F5ProductColdReceipt.h"
#include <charconv>

namespace pwg::field::a2::f5 {
// Explicit local test-process receipt and archived clock coordinates.
// Never populated from RPC or a client-supplied path. The historical clock
// is used only while live native admission remains closed.
struct FColdReplaySpec {
    uint64_t first=0,budget=0;
    Receipt head{};
    static std::optional<FColdReplaySpec> ParseProduct(const FString& text,const Registry& reg){
        const FTCHARToUTF8 utf8(*text);
        auto spec=ProductColdReceipt::Parse(std::string_view(utf8.Get(),size_t(utf8.Length())),reg);
        if(!spec)return {};
        return FColdReplaySpec{spec->first,spec->budget,std::move(spec->head)};
    }
    static std::optional<FColdReplaySpec> Parse(const FString& text){
        TArray<FString> parts;text.ParseIntoArray(parts,TEXT(","),false);
        if(parts.Num()!=7)return {};
        auto number=[](const FString& v,uint64_t& n){
            const std::string s(TCHAR_TO_UTF8(*v));
            auto result=std::from_chars(s.data(),s.data()+s.size(),n);
            return result.ec==std::errc{}&&result.ptr==s.data()+s.size();
        };
        auto digest=[](const FString& v,Digest& d){
            const std::string s(TCHAR_TO_UTF8(*v));
            if(s.size()!=64)return false;
            for(size_t i=0;i<32;++i){
                unsigned n=0;auto p=s.data()+2*i;auto result=std::from_chars(p,p+2,n,16);
                if(result.ec!=std::errc{}||result.ptr!=p+2||n>255)return false;
                d[i]=uint8_t(n);
            }
            return true;
        };
        FColdReplaySpec v;
        if(!number(parts[0],v.first)||!number(parts[1],v.budget)||!number(parts[2],v.head.tx)||
           !digest(parts[3],v.head.record)||!digest(parts[4],v.head.root)||
           !number(parts[5],v.head.ledger[0])||!number(parts[6],v.head.ledger[1])||
           v.first>=uint64_t(INT32_MAX)||!v.budget||v.budget>uint64_t(INT32_MAX)-v.first||
           v.head.tx!=2)return {};
        return v;
    }
};

// Test-only isolated native adapter, not an RPC endpoint. The actual
// authoritative GameMode and its existing CommitPermit must call this.
// No save path is accepted from a player, packet, or client command.
class FNativeTerrainDurability final : public ICommitGate {
    TWeakObjectPtr<AGameModeBase> Owner;
    const bool GeneralizedMaterials;
    TSharedPtr<IRotationTrustSupervisor> Supervisor;
    AsyncCommitGate Gate;
    std::unique_ptr<NativeRotationMaintenance> Maintenance;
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
    FNativeTerrainDurability(AGameModeBase& gm,fs::path dir,W::Identity identity,J::Root anchor,uint64_t lead,
        std::shared_ptr<const DomainBoundaryPolicy> transition,TSharedPtr<IRotationTrustSupervisor> supervisor,
        RotationTrustRecord trust):
        Owner(&gm),GeneralizedMaterials(identity.generalizedMaterials),Supervisor(std::move(supervisor)),
        Gate(std::move(dir),Physical,identity,std::move(anchor),lead,{},std::move(transition),trust){
        if(Supervisor)Maintenance=std::make_unique<NativeRotationMaintenance>(Gate,*Supervisor,std::move(identity),std::move(trust));
    }
public:
    FNativeTerrainDurability(const FNativeTerrainDurability&)=delete;
    FNativeTerrainDurability& operator=(const FNativeTerrainDurability&)=delete;
    static std::unique_ptr<FNativeTerrainDurability> Open(AGameModeBase& gm,bool explicitlyEnabled,
            const fs::path& isolatedRoot,W::Identity identity,J::Root anchor,uint64_t leadTicks,
            std::shared_ptr<const DomainBoundaryPolicy> transition={},
            TSharedPtr<IRotationTrustSupervisor> supervisor={}){
        if(!explicitlyEnabled||!IsHost(gm)||!anchor||!identity.valid()||!leadTicks||
           (transition&&(!identity.generalizedMaterials||!transition->matchesArchive(identity)))||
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
            RotationTrustRecord trust{};
            if(supervisor){
                if(!identity.generalizedMaterials||transition)return {};
                auto snapshot=supervisor->Load(identity);
                auto decoded=snapshot?DecodeSupervisorSnapshot(*snapshot,identity):std::nullopt;
                // Unresolved PREPARED is a cold reconciliation job, not
                // a fresh-game or live replay admission.
                if(!decoded||decoded->pins.prepared)return {};
                trust=std::move(*decoded);
            }
            return std::unique_ptr<FNativeTerrainDurability>(new FNativeTerrainDurability(
                gm,dir,std::move(identity),std::move(anchor),leadTicks,std::move(transition),std::move(supervisor),std::move(trust)));
        } catch (...) { return {}; }
    }
    // Trusted existing host composition only. No native caller is admitted
    // by a detached read; it must install and confirm the actual root.
    bool checkpointScope(const gp050::ExactIdentity& archived,uint64_t oldEpoch,const gp050::ExactIdentity& live,
                         uint64_t newEpoch,uint64_t base,int64_t native)const noexcept override{
        return Host()&&Gate.checkpointScope(archived,oldEpoch,live,newEpoch,base,native);
    }
    bool checkpointReady(const J::BoundLease& bound,const Receipt& witness)const noexcept override{
        return Host()&&Gate.checkpointReady(bound,witness);
    }
    bool QueueCheckpoint(const Receipt& witness){
        return Host()&&Gate.queueCheckpoint(P::Access::ServerInternal,witness);
    }
    std::optional<Recovery> PollCheckpoint(){
        return Host()?Gate.pollCheckpoint():std::optional<Recovery>(Recovery{Status::Denied});
    }
    bool QueueCheckpointInstall(const Receipt& witness,const J::Root& actualRoot){
        return Host()&&Gate.queueCheckpointInstall(P::Access::ServerInternal,witness,actualRoot);
    }
    std::optional<Status> PollCheckpointInstall(){
        return Host()?Gate.pollCheckpointInstall():std::optional<Status>(Status::Denied);
    }
    // Fresh startup only; independently pinned archives need explicit cold reconciliation.
    Status StartNew(const J::Root& anchor){
        return Host()&&(!Supervisor||Maintenance->trust().generation==0)?Gate.startNew(P::Access::ServerInternal,anchor):Status::Denied;
    }
    // Clean copied native journal only, owned by existing F5 worker.
    bool QueueColdReplay(const J::Root& anchor,const FColdReplaySpec& spec){
        return Host()&&Gate.queueVerifiedReplay(P::Access::ServerInternal,anchor,spec.head,spec.first,spec.budget);
    }
    std::optional<Recovery> PollColdReplay(){
        return Host()?Gate.pollVerifiedReplay():std::optional<Recovery>(Recovery{Status::Denied});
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
    bool ProductMode()const noexcept{return Host()&&GeneralizedMaterials;}
    // Exact current native owner only. A supervisor must have been bound
    // through the server C++ ingress; absence never authorizes rotation.
    bool RotationEnabled()const noexcept{return ProductMode()&&bool(Maintenance);}
    bool RotationPending()const noexcept{return ProductMode()&&Gate.rotationPending();}
    NativeRotationMaintenance::Phase RotationPhase()const noexcept{
        return RotationEnabled()?Maintenance->phase():NativeRotationMaintenance::Phase::Failed;
    }
    bool BeginRotation(const J::BoundLease& bound,const Receipt& witness){
        return RotationEnabled()&&Maintenance->begin(bound,witness);
    }
    NativeRotationMaintenance::Phase PumpRotation()noexcept{
        return RotationEnabled()?Maintenance->pump():NativeRotationMaintenance::Phase::Failed;
    }
    const RotationTrustRecord* RotationTrustObserved()const noexcept{
        return RotationEnabled()?&Maintenance->trust():nullptr;
    }
    // Cold exact-head inspection only. No gameplay or native installation.
    bool QueueCompactedOpen(const Receipt& witness){
        const auto* trust=RotationTrustObserved();
        return trust&&!trust->pins.prepared&&trust->pins.active&&trust->pins.active->head==witness&&
            Gate.queueCompactedOpen(P::Access::ServerInternal,witness);
    }
    std::optional<Recovery> PollCompactedOpen(){
        return RotationEnabled()?Gate.pollCompactedOpen():std::optional<Recovery>(Recovery{Status::Denied});
    }
    bool compactedReady(const J::BoundLease& actual,const Receipt& witness)const noexcept override{
        return RotationEnabled()&&Gate.compactedReady(actual,witness);
    }
    bool QueueCompactedInstall(const Receipt& witness,const J::BoundLease& displayed){
        return RotationEnabled()&&Gate.queueCompactedInstall(P::Access::ServerInternal,witness,displayed);
    }
    std::optional<Status> PollCompactedInstall(){
        return RotationEnabled()?Gate.pollCompactedInstall():std::optional<Status>(Status::Denied);
    }
    std::shared_ptr<RetentionFence> RetentionFenceForCapture()const noexcept{
        return ProductMode()?Gate.retentionFence():nullptr;
    }
    bool productViewport()const noexcept override{return ProductMode();}
    bool SetRequestMetadata(const RequestMetadata& m)noexcept{return ProductMode()&&Gate.setRequestMetadata(m);}
    bool DiscardRequestMetadata(J::RequestKey key)noexcept{return ProductMode()&&Gate.discardRequestMetadata(key);}
    std::optional<Receipt> publishedReceipt(const J::BoundLease& b)const noexcept override{return ReceiptForPublished(b);}
    std::optional<RequestMetadata> publishedMetadata(const J::BoundLease& b)const noexcept{
        return ProductMode()?Gate.publishedMetadata(b):std::nullopt;
    }
    uint64_t IoMicros()const noexcept{return Host()?Gate.ioMicros():0;}
    IoMetrics Metrics()const noexcept{return Host()?Gate.ioMetrics():IoMetrics{};}
};
} // namespace pwg::field::a2::f5
