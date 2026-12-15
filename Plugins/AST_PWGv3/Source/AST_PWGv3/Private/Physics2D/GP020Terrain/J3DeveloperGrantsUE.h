// A1: development-only server-side adapter; no UFUNCTION or client issuance.
// MAIN owns the GameMode integration and sole reservation lifecycle.
#pragma once
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
#include "J3DeveloperGrants32.h"
#include "J3DeveloperNetwork32.h"
#include "J3DeveloperGrantFileWin32.h"
#include "J3NativeRegistryUE.h"
#include "Physics2D/PWGv3DynamicPlayground.h"
#include "Engine/ChildConnection.h"
#include "Engine/NetDriver.h"
#include "IPAddress.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/DateTime.h"

namespace PWGv3J3UE {
namespace Dev=d32::terrain::j3::developer;
inline constexpr uint64_t DeveloperHostSubject=1; // local authoritative role, never grantable
inline bool IsDeveloperAdmissionEnabled(const APWGv3SandboxGameMode& GM){
    FString Role,Reason;
    auto* W=GM.GetWorld();
    return IsInGameThread()&&GM.HasAuthority()&&GM.IsGateOpen()&&W&&W->GetAuthGameMode()==&GM&&
        GM.GetNetMode()==NM_ListenServer&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAdmission"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050Product"))&&
        FParse::Value(FCommandLine::Get(),TEXT("PWGv3Role="),Role)&&Role==TEXT("host")&&
        APWGv3DynamicPlayground::J3Requested()&&APWGv3DynamicPlayground::TraversalNPRequested()&&
        !APWGv3DynamicPlayground::J3AttachedRequested()&&
        APWGv3SandboxGameMode::IsIsolatedSandbox(W,Reason);
}
inline std::optional<Dev::TravelSelection> ParseDeveloperOptions(const FString& Options){
    if(Options.Len()>4096)return {};
    const FTCHARToUTF8 Narrow(*Options);
    return Dev::parseTravel(std::string_view(Narrow.Get(),size_t(Narrow.Length())));
}
class FDeveloperGrantRegistry final {
public:
    using Ticket=Dev::Ticket<FWeakNativeObject>;
    using BindResult=Dev::BindResult<FWeakNativeObject>;
    using Lifecycle=Dev::Lifecycle;
    using Scope=Dev::Scope;
private:
    TWeakObjectPtr<APWGv3SandboxGameMode> Owner;
    Dev::GrantRegistry<FWeakNativeObject> Grants;
    const Dev::NetworkScope Network;
    FDeveloperGrantRegistry(APWGv3SandboxGameMode& GM,const Scope& S,Dev::NetworkScope N):
        Owner(&GM),Grants(S,DeveloperHostSubject,true),Network(N){}
    static Dev::Time Now(){
        const auto Utc=FDateTime::UtcNow().ToUnixTimestamp();
        return {Utc>0?uint64_t(Utc):0,Dev::Clock::now()};
    }
    static bool ScopeCurrent(const APWGv3SandboxGameMode& GM,const Scope& S){
        if(!IsDeveloperAdmissionEnabled(GM)||!S.valid())return false;
        const auto* GS=GM.GetWorld()->GetGameState<APWGv3SandboxGameState>();
        if(!GS||GS->ReadyEpoch<0||!GS->bFixtureReady||GS->bPersistenceEnabled||
            S.domainEpoch!=uint64_t(GS->ReadyEpoch)+1||
            S.profile[16]!=APWGv3DynamicPlayground::TraversalNPProtocolRequested())return false;
        const FTCHARToUTF8 Session(*GS->SessionId);
        return Dev::Exact(std::string_view(Session.Get(),size_t(Session.Length())))==S.session;
    }
    bool Context(const Scope& S)const{
        const auto* GM=Owner.Get();
        return GM&&Grants.scope()==S&&ScopeCurrent(*GM,S);
    }
    bool ActualRemote(UNetConnection& Conn)const{
        const auto* GM=Owner.Get();auto* W=GM?GM->GetWorld():nullptr;
        if(!IsInGameThread()||!W||!IsValid(&Conn)||Conn.IsA<UChildConnection>()||
           Conn.IsClosingOrClosed()||!Conn.Children.IsEmpty()||!Conn.GetDriver()||Conn.GetDriver()!=W->GetNetDriver()||
           Conn.GetDriver()->ServerConnection)return false;
        const auto Address=Conn.GetRemoteAddr();
        if(!Address||!Address->IsValid())return false;
        const auto Raw=Address->GetRawIp();
        return Network.accepts(std::span<const uint8_t>(Raw.GetData(),size_t(Raw.Num())));
    }
public:
    FDeveloperGrantRegistry(const FDeveloperGrantRegistry&)=delete;
    FDeveloperGrantRegistry& operator=(const FDeveloperGrantRegistry&)=delete;
    // The existing owner provides the independently reconstructed M1 scope.
    // Never initialize the registry from the file or URL.
    static TSharedPtr<FDeveloperGrantRegistry> Open(APWGv3SandboxGameMode& GM,const Scope& S){
        if(!ScopeCurrent(GM,S))return {};
        const bool LAN=FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAllowLAN"));
        FString Text;
        FParse::Value(FCommandLine::Get(),TEXT("PWGv3DeveloperLANAddresses="),Text,false);
        const FTCHARToUTF8 Addresses(*Text);
        const auto N=Dev::NetworkScope::make(LAN,std::string_view(Addresses.Get(),size_t(Addresses.Length())));
        if(!N)return {};
        return MakeShareable(new FDeveloperGrantRegistry(GM,S,*N));
    }
    // Internal operator preflight only. No import or write; the accepted
    // native ledger stays authoritative even if the on-disk file rolls back.
    bool OperatorDocumentCompatible(const Scope& S,std::optional<std::string_view> Bytes)const{
        return Context(S)&&Grants.operatorDocumentCompatible(Bytes,Now());
    }
    // Only the already isolated host Saved dir is a source. The operator
    // can atomically replace the file; all earlier rows remain immutable.
    bool LoadLocalGrants(const Scope& S){
        if(!Context(S))return false;
        const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("GP050/DeveloperGrants.json"));
        try{
            const auto Bytes=Dev::readGrantFile(std::filesystem::path(*Path));
            return Bytes&&Grants.load(*Bytes,Now());
        }catch(...){return false;}
    }
    template<class ObserveLife>
    BindResult TryBind(UNetConnection& Conn,const FString& Options,const Scope& S,ObserveLife&& Observe){
        if(!Context(S)||!ActualRemote(Conn))return {};
        const auto Selection=ParseDeveloperOptions(Options);
        if(!Selection||Selection->profile!=S.profile||!LoadLocalGrants(S))return {};
        const auto Principal=Grants.principalFor(Selection->grant);
        if(!Principal)return {};
        const auto Life=Observe(*Principal); // actual existing owner; not URL data
        return Grants.bind(Selection->grant,FWeakNativeObject(&Conn),S,Life,Now());
    }
    // A2 proposal: instantiate only against the existing native registry
    // with the Developer policy delta applied. No additional registry here.
    template<class Registry>
    std::optional<d32::terrain::j3::PeerConnection> ReserveNativeHost(Registry& R,APWGv3SandboxController& PC){
        const auto* GM=Owner.Get();
        if(!GM||!Context(Grants.scope())||PC.GetWorld()!=GM->GetWorld()||!PC.IsLocalController())return {};
        const auto Actual=ObserveNativePossession(PC);
        if(!Actual)return {};
        const auto Id=R.reserveDeveloperHost(Grants,Actual->connection);
        if(!Id)return {};
        if(!R.attach(*Id,*Actual)){R.close(*Id,Actual->connection);return {};}
        return Id;
    }
    template<class Registry>
    std::optional<d32::terrain::j3::PeerConnection> ReserveNative(Registry& R,const Ticket& T,UNetConnection& Conn){
        if(!Context(T.scope)||!ActualRemote(Conn)||!LoadLocalGrants(T.scope))return {};
        return R.reserveDeveloper(Grants,T,FWeakNativeObject(&Conn),Now());
    }
    // Use immediately before attachment and at the existing activation
    // barrier. File error or operator revocation must fail closed.
    bool AdmissionLive(const Ticket& T,UNetConnection& Conn){
        return Context(T.scope)&&ActualRemote(Conn)&&LoadLocalGrants(T.scope)&&
            Grants.admissionLive(T,FWeakNativeObject(&Conn),Now());
    }
    bool Consume(const Ticket& T,UNetConnection& Conn){
        return AdmissionLive(T,Conn)&&Grants.consume(T,FWeakNativeObject(&Conn),Now());
    }
    // Cheap expiry poll between events. Periodic revocation poll belongs to
    // MAIN's existing owner; do not allocate another runtime owner here.
    bool LiveWithoutReload(const Ticket& T,UNetConnection& Conn){
        return Context(T.scope)&&ActualRemote(Conn)&&Grants.admissionLive(T,FWeakNativeObject(&Conn),Now());
    }
    bool Revoke(const Ticket& T,const FWeakNativeObject& ExactChannel){
        return IsInGameThread()&&Owner.IsValid()&&Grants.revoke(T,ExactChannel);
    }
    const Scope& GetScope()const noexcept{return Grants.scope();}
    void Close(){if(IsInGameThread())Grants.close();}
};
}
#endif
