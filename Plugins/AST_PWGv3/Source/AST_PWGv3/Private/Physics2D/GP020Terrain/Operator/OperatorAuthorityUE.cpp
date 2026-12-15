#include "OperatorAuthorityUE.h"
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
#include "PWGv3SandboxGameMode.h"
#include "Physics2D/GP020Terrain/J3DeveloperInitialLoginUE.h"
#include "OperatorGrantAtomicWin32.h"
#include "OperatorRequestBinding32.h"
#include "OperatorLocalConsentWin32.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/DateTime.h"
#include "Windows/WindowsHWrapper.h"
#include <bcrypt.h>

namespace PWGv3J3UE {
namespace O=pwg::gp050::operator_issue;
namespace G=O::G;
namespace {
void Status(const TCHAR* code){
    // No subject, selector, profile, account, session or file contents.
    UE_LOG(LogTemp,Display,TEXT("GP050_OPERATOR status=%s"),code);
}
bool RandomBytes(void* data,ULONG size){
    return ::BCryptGenRandom(nullptr,static_cast<PUCHAR>(data),size,
        BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0;
}
std::optional<G::Exact> Selector(){
    unsigned char bytes[24]{};
    if(!RandomBytes(bytes,sizeof(bytes)))return {};
    std::string text; text.reserve(sizeof(bytes)*2);
    for(const auto b:bytes){text+="0123456789abcdef"[b>>4];text+="0123456789abcdef"[b&15];}
    ::SecureZeroMemory(bytes,sizeof(bytes));
    const G::Exact id(text);return id.valid()?std::optional<G::Exact>(id):std::nullopt;
}
G::Time Now(){
    const auto utc=FDateTime::UtcNow().ToUnixTimestamp();
    return {utc>0?uint64_t(utc):0,G::Clock::now()};
}
std::optional<std::filesystem::path> RegistryPath(APWGv3SandboxGameMode& gm){
    if(!IsInGameThread()||!gm.GetWorld()||gm.GetWorld()->WorldType!=EWorldType::Game||
       !IsDeveloperAdmissionEnabled(gm)||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050LocalOperator"))||
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAllowLAN")))return {};
    FString run,bind;
    if(!FParse::Value(FCommandLine::Get(),TEXT("PWGv3Run="),run)||
       !run.StartsWith(TEXT("CP234-OPV2-"),ESearchCase::CaseSensitive)||
       !FParse::Value(FCommandLine::Get(),TEXT("MULTIHOME="),bind)||bind!=TEXT("127.0.0.1"))return {};
    // The existing IsIsolatedSandbox gate independently pins the actual
    // SavedDir, expected role path, project and bridge. Never accept a path
    // from a command, client, dialog, or grant document.
    FString saved=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
    FPaths::NormalizeDirectoryName(saved);
    const auto path=(std::filesystem::path(*saved)/L"GP050"/L"DeveloperGrants.json").lexically_normal();
    if(!path.is_absolute()||path.filename()!=L"DeveloperGrants.json"||
       path.parent_path().filename()!=L"GP050")return {};
    return path;
}
std::wstring Wide(std::string_view ascii){
    return std::wstring(ascii.begin(),ascii.end());
}
}
struct FOperatorSession::FImpl {
    TWeakObjectPtr<APWGv3SandboxGameMode> GM;
    TWeakPtr<FDeveloperInitialLoginUE> Owner;
    std::optional<O::Request> Request;
    std::optional<std::filesystem::path> Path;
    std::unique_ptr<O::LocalConsent> Consent;
    std::unique_ptr<O::OneShot> Gate;
    bool bPublished=false;
    explicit FImpl(APWGv3SandboxGameMode& gm):GM(&gm){}
    void clear(){
        if(Gate)Gate->consume();
        Gate.reset();Consent.reset();Request.reset();Path.reset();Owner.Reset();
    }
    std::optional<O::Request> actual()const{
        auto* gm=GM.Get();
        const auto owner=Owner.Pin();
        if(!gm||!owner||gm->GetDeveloperInitialLogin()!=owner||!Request||!Consent||!Path)return {};
        const auto path=RegistryPath(*gm);
        if(!path||*path!=*Path)return {};
        const auto facts=owner->SelectOperatorOwner(Request->kind);
        if(!facts)return {};
        return O::Request{facts->scope,facts->lifecycle,Consent->hostInstance(),
            facts->nativeRevision,facts->fieldRevision,Request->confirmation,
            Request->kind,facts->initial,Request->deadline};
    }
    struct Authority final:O::Authority {
        FImpl& S;
        explicit Authority(FImpl& session):S(session){}
        std::optional<O::Observation> observe() override{
            if(!S.Gate||!S.Consent)return {};
            const auto fact=S.actual();
            if(!fact||!S.Gate->usable(S.Consent->bindingCurrent(),*fact,G::Clock::now()))return {};
            // Owner and field revisions are independently compared by the
            // one-shot pin on EVERY observation; native revision is the
            // concrete monotonic owner identity in the transaction.
            return O::Observation{fact->scope,fact->lifecycle,Now(),
                fact->hostInstance,fact->confirmation,fact->nativeRevision};
        }
        std::optional<G::Exact> freshSelector() override{
            return observe()?Selector():std::nullopt;
        }
        bool validateLedger(const O::Bytes& baseline,std::string_view proposed) override{
            const auto live=observe();
            const auto owner=S.Owner.Pin();
            if(!live||!owner||!S.Request||bool(baseline)!=S.bPublished)return false;
            const auto view=baseline?std::optional<std::string_view>(*baseline):std::nullopt;
            return owner->OperatorLedgerCompatible(live->lifecycle.principal,S.Request->kind,view,proposed);
        }
    };
    void begin(bool reconnect){
        if(!IsInGameThread()||Request){Status(TEXT("BUSY_OR_WRONG_THREAD"));return;}
        auto* gm=GM.Get();if(!gm){Status(TEXT("DENIED_OWNER"));return;}
        auto owner=gm->GetDeveloperInitialLogin();
        const auto path=RegistryPath(*gm);
        const auto kind=reconnect?G::Kind::ReconnectExisting:G::Kind::JoinNew;
        const auto facts=owner?owner->SelectOperatorOwner(kind):std::nullopt;
        if(!facts||!path||!facts->nativeRevision){Status(TEXT("DENIED_OWNER"));return;}
        // Require an operator-prepared GP050 directory. Never create it or
        // access a prior registry before the actual OS confirmation.
        uint64_t confirmation=0;
        if(!RandomBytes(&confirmation,sizeof(confirmation))||!confirmation){Status(TEXT("DENIED_RANDOM"));return;}
        Consent=std::make_unique<O::LocalConsent>();
        const std::wstring message=L"PWG local Developer operator: approve "+
            std::wstring(reconnect?L"ReconnectExisting (latest genuinely retired player)":L"JoinNew (new player)")+
            L" for native subject "+std::to_wstring(facts->lifecycle.principal.subject)+
            L", domain "+std::to_wstring(facts->scope.domainEpoch)+L", field revision "+
            std::to_wstring(facts->fieldRevision)+L". This writes one scoped grant. Cancel to deny.";
        if(!Consent->begin(message)){clear();Status(TEXT("DENIED_OS_CONSENT_UNAVAILABLE"));return;}
        Owner=owner;Path=path;
        Request=O::Request{facts->scope,facts->lifecycle,Consent->hostInstance(),
            facts->nativeRevision,facts->fieldRevision,confirmation,kind,facts->initial,
            G::Clock::now()+std::chrono::seconds(60)};
        Gate=std::make_unique<O::OneShot>();
        if(!Gate->begin(*Request,G::Clock::now())){clear();Status(TEXT("DENIED_REQUEST"));return;}
        Status(TEXT("AWAITING_LOCAL_WINDOWS_CONFIRMATION"));
    }
    void poll(){
        if(!Request||!Consent||!Gate)return;
        if(!IsInGameThread()||G::Clock::now()>=Request->deadline){
            clear();Status(TEXT("DENIED_TIMEOUT"));return;
        }
        const auto result=Consent->poll();
        if(result==O::ConsentResult::Pending)return;
        const auto fact=actual();
        if(result!=O::ConsentResult::Verified||!fact||
           !Gate->confirm(true,Consent->bindingCurrent(),*fact,G::Clock::now())){
            clear();Status(TEXT("DENIED_OR_STALE"));return;
        }
        try{
            // The very first transaction of this exact host may not read
            // any pre-existing ledger. Subsequent writes use native prefix.
            if(!bPublished){
                std::error_code ec;
                const auto existing=std::filesystem::symlink_status(*Path,ec);
                if((ec&&ec!=std::errc::no_such_file_or_directory)||
                   existing.type()!=std::filesystem::file_type::not_found){
                    clear();Status(TEXT("DENIED_NOT_FRESH"));return;
                }
            }
            Authority authority(*this);O::WindowsStore store(*Path);
            const auto issued=O::issue(authority,store,Request->kind);
            Gate->consume(); // even a failed publication requires new OS consent
            if(issued.status==O::Status::Published&&issued.localOnly){
                bPublished=true;
                const auto receipt=L"Local operator only. Deliver to the authorized client without chat or logs.\n\n"
                    L"Grant selector: "+Wide(O::exactText(issued.localOnly->id))+
                    L"\nM1 profile: "+Wide(O::profileText(Request->scope.profile))+
                    L"\nExpires in at most 5 minutes. Close this window when recorded locally.";
                Status(TEXT("PUBLISHED_LOCAL_ONLY"));
                if(!Consent->showLocalReceipt(receipt))Status(TEXT("LOCAL_RECEIPT_UNAVAILABLE"));
            }else Status(TEXT("DENIED_TRANSACTION"));
        }catch(...){Status(TEXT("DENIED_STORAGE_OR_AUTHORITY"));}
        clear();
    }
};
FOperatorSession::FOperatorSession(APWGv3SandboxGameMode& gm):Impl(MakeUnique<FImpl>(gm)){}
FOperatorSession::~FOperatorSession()=default;
void FOperatorSession::Begin(bool reconnect){Impl->begin(reconnect);}
void FOperatorSession::Poll(){Impl->poll();}
}
#else
namespace PWGv3J3UE {
struct FOperatorSession::FImpl {};
FOperatorSession::FOperatorSession(APWGv3SandboxGameMode&):Impl(MakeUnique<FImpl>()){}
FOperatorSession::~FOperatorSession()=default;
void FOperatorSession::Begin(bool){}
void FOperatorSession::Poll(){}
}
#endif
