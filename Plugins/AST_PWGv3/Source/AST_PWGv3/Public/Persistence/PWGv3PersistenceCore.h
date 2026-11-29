#pragma once
// Shared, engine-independent production core of the opt-in Sandbox persistence adapter.
// C++17; no UE, platform save API, client RPC, or legacy slots.
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>
#include <utility>

namespace PWGv3Persistence
{
namespace fs = std::filesystem;
constexpr std::size_t MaxBytes = 65536;
constexpr std::size_t MaxPlayers = 64;
constexpr std::int64_t PositionLimitMm = 1000000000;
enum class Status { Ok, Disabled, Denied, BadId, BadVersion, BadData, BadPath,
    Conflict, NotFound, IoError, Corrupt, NotReady };
enum class Access { Client, ServerInternal, ServerOperator };
inline const char* StatusName(Status s)
{
    switch (s) {
    case Status::Ok: return "PASS";
    case Status::Disabled: return "DISABLED";
    case Status::Denied: return "DENIED";
    case Status::BadId: return "BAD_ID";
    case Status::BadVersion: return "BAD_VERSION";
    case Status::BadData: return "BAD_DATA";
    case Status::BadPath: return "BAD_PATH";
    case Status::Conflict: return "CONFLICT";
    case Status::NotFound: return "NOT_FOUND";
    case Status::IoError: return "IO_ERROR";
    case Status::Corrupt: return "CORRUPT";
    default: return "NOT_READY";
    }
}
inline bool SafeToken(const std::string& s)
{
    if (s.empty() || s.size()>80) return false;
    for (char c : s) if (!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
        (c>='0'&&c<='9')||c=='-'||c=='_')) return false;
    return true;
}
inline bool ValidId(const std::string& s)
{
    if (s.size()!=32 || s==std::string(32,'0')) return false;
    for (char c : s) if (!((c>='a'&&c<='f')||(c>='0'&&c<='9'))) return false;
    return true;
}
// One-time grant secret, externally generated with an OS CSPRNG (256 bits).
inline bool ValidGrant(const std::string& s)
{
    if (s.size()!=64 || s==std::string(64,'0')) return false;
    for (char c : s) if (!((c>='a'&&c<='f')||(c>='0'&&c<='9'))) return false;
    return true;
}
struct Player {
    std::string ProfileId, PersistentPlayerId;
    std::int64_t Xmm=0, Zmm=0; // 1 mm = 0.1 UE cm; never Y
    std::int32_t Marker=0;
};
struct Snapshot {
    std::string WorldId, SessionId, Scenario;
    std::int32_t Seed=0, FixtureMarker=0;
    std::vector<Player> Players;
};
inline Status Validate(const Snapshot& s)
{
    if (!ValidId(s.WorldId)||!ValidId(s.SessionId)||s.WorldId==s.SessionId) return Status::BadId;
    if (!SafeToken(s.Scenario)||s.Players.size()>MaxPlayers) return Status::BadData;
    std::set<std::string> ids{s.WorldId,s.SessionId};
    for (const auto& p:s.Players) {
        if (!ValidId(p.ProfileId)||!ValidId(p.PersistentPlayerId)||
            !ids.insert(p.ProfileId).second||!ids.insert(p.PersistentPlayerId).second)
            return Status::BadId;
        if (p.Xmm < -PositionLimitMm || p.Xmm > PositionLimitMm ||
            p.Zmm < -PositionLimitMm || p.Zmm > PositionLimitMm) return Status::BadData;
    }
    return Status::Ok;
}
// Accidental corruption detector, NOT an authentication mechanism.
// Restore transport must be independently authorized and SHA256-verified by trusted supervisor.
inline std::uint64_t Digest(const std::string& data)
{
    std::uint64_t h=14695981039346656037ull;
    for (unsigned char c:data) { h^=c; h*=1099511628211ull; }
    return h;
}
inline Status Encode(const Snapshot& s, std::string& out)
{
    out.clear();
    auto result=Validate(s); if(result!=Status::Ok) return result;
    std::ostringstream stream; stream.imbue(std::locale::classic());
    stream<<"PWG3TEST\n1\n"<<s.WorldId<<'\n'<<s.SessionId<<'\n'<<s.Seed<<'\n'
        <<s.Scenario<<'\n'<<s.FixtureMarker<<'\n'<<s.Players.size()<<'\n';
    for(const auto& p:s.Players) stream<<p.ProfileId<<' '<<p.PersistentPlayerId<<' '
        <<p.Xmm<<' '<<p.Zmm<<' '<<p.Marker<<'\n';
    const auto body=stream.str();
    out=body+std::to_string(Digest(body))+"\n";
    return Status::Ok;
}
inline Status Decode(const std::string& data, Snapshot& out)
{
    if(data.empty()||data.size()>MaxBytes) return Status::BadData;
    std::istringstream stream(data); stream.imbue(std::locale::classic());
    std::string magic, version;
    if(!(stream>>magic>>version)||magic!="PWG3TEST") return Status::Corrupt;
    if(version!="1") return Status::BadVersion;
    Snapshot s; std::size_t count=0;
    if(!(stream>>s.WorldId>>s.SessionId>>s.Seed>>s.Scenario>>s.FixtureMarker>>count)||
        count>MaxPlayers) return Status::Corrupt;
    for(std::size_t i=0;i<count;++i) {
        Player p;
        if(!(stream>>p.ProfileId>>p.PersistentPlayerId>>p.Xmm>>p.Zmm>>p.Marker))
            return Status::Corrupt;
        s.Players.push_back(p);
    }
    std::string canonical; auto result=Encode(s,canonical);
    if(result!=Status::Ok) return result;
    if(canonical!=data) return Status::Corrupt; // exact grammar, checksum, EOF
    out=std::move(s);
    return Status::Ok;
}
struct Root {
    fs::path Project, ActualSaved;
    std::string Run, Role;
    unsigned Attempt=0;
};
// Supplied by trusted native platform adapter. Must reject reparse points (incl. junctions),
// access errors and non-local filesystems; must allow nonexistent ordinary descendants.
using PhysicalPolicy = std::function<bool(const fs::path&)>;
inline bool IsAbsent(const fs::path& path)
{
    std::error_code ec;
    auto s=fs::symlink_status(path,ec);
    return s.type()==fs::file_type::not_found &&
        (!ec || ec==std::errc::no_such_file_or_directory);
}
inline bool SafePhysical(const fs::path& path,const PhysicalPolicy& policy)
{
    if(!policy||!path.is_absolute()||path.lexically_normal()!=path) return false;
    for(auto p=path;!p.empty();) {
        if(!policy(p)) return false;
        std::error_code ec; auto s=fs::symlink_status(p,ec);
        if(fs::is_symlink(s)|| (ec && ec!=std::errc::no_such_file_or_directory)) return false;
        auto parent=p.parent_path(); if(parent==p) break; p=parent;
    }
    return true;
}
inline Status ValidateRoot(const Root& r,const PhysicalPolicy& policy)
{
    if(!SafeToken(r.Run)||r.Attempt<1||r.Attempt>99||
        (r.Role!="host"&&r.Role!="standalone"&&r.Role!="client")||
        !r.Project.is_absolute()||r.Project.lexically_normal()!=r.Project)
        return Status::BadPath;
    const auto expected=r.Project/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/r.Run/
        "GP-010-B"/"roles"/r.Role/std::to_string(r.Attempt)/"Saved";
    if(expected!=r.ActualSaved||!SafePhysical(expected,policy)) return Status::BadPath;
    std::error_code ec;
    if(!fs::is_directory(expected,ec)||ec) return Status::BadPath;
    return Status::Ok;
}
struct Result {
    Status Code=Status::NotReady;
    std::size_t Bytes=0;
    fs::path PhysicalFile;
};
// Only a single trusted server game-thread owner. No locks, RPCs or autonomous writes.
// Hostile local concurrent filesystem changes are outside this test-only trust boundary.
class Store {
public:
    Store()=default;
    Store(const Store&)=delete;
    Store& operator=(const Store&)=delete;

    Status Open(Access actor,bool enabled,const Root& root,const std::string& world,
        const std::string& session,PhysicalPolicy policy)
    {
        if(actor!=Access::ServerInternal||root.Role=="client") return Status::Denied;
        if(Opened) return Status::Conflict;
        if(!ValidId(world)||!ValidId(session)||world==session) return Status::BadId;
        auto status=ValidateRoot(root,policy); if(status!=Status::Ok) return status;
        Config=root; World=world; Session=session; Policy=std::move(policy);
        Namespace=root.ActualSaved/"PWGv3Persistence";
        Directory=Namespace/"v1"/world;
        if(enabled) {
            // A stale namespace, even empty, is a hard refusal. No cleanup or reuse.
            if(!SafePhysical(Directory,Policy)||!IsAbsent(Namespace)) return Status::BadPath;
            for(const auto& p:{Namespace,Namespace/"v1",Directory}) {
                std::error_code ec;
                if(!SafePhysical(p,Policy)||!fs::create_directory(p,ec)||ec)
                    return Status::IoError;
            }
        }
        Enabled=enabled; Opened=true; return Status::Ok;
    }
    // Issuer is the trusted D2 supervisor/broker, not a remote controller or URL.
    // Grant is bound to this Store (world/session), exact current connection and
    // persistent pair. Never store or log tokens in snapshots or bridge files.
    Status IssueGrant(Access actor,const std::string& token,const std::string& connection,
        const std::string& profile,const std::string& player)
    {
        if(actor!=Access::ServerInternal) return Status::Denied;
        if(!Opened) return Status::NotReady;
        if(!ValidGrant(token)||!ValidId(connection)||!ValidId(profile)||!ValidId(player)||
            connection==profile||connection==player||connection==World||connection==Session||
            profile==player||profile==World||profile==Session||player==World||player==Session)
            return Status::BadId;
        if(IssuedTokens.size()>=1024||IssuedTokens.count(token)||Active.count(connection))
            return Status::Conflict;
        for(const auto& x:Grants)
            if(x.second.Connection==connection||x.second.Profile==profile) return Status::Conflict;
        IssuedTokens.insert(token);
        Grants[token]={connection,profile,player};
        return Status::Ok;
    }
    Status RedeemGrant(Access actor,const std::string& token,const std::string& connection)
    {
        if(actor!=Access::ServerInternal) return Status::Denied;
        if(!Opened) return Status::NotReady;
        if(!ValidGrant(token)||!ValidId(connection)) return Status::BadId;
        auto found=Grants.find(token);
        if(found==Grants.end()||found->second.Connection!=connection) return Status::Denied;
        auto grant=found->second;
        Grants.erase(found); // consume even if binding conflicts; explicit reissue required
        return BindVerified(actor,connection,grant.Profile,grant.Player);
    }
    // Called ONLY after independent server-side verification of a provisioned principal.
    // The client must never supply a trusted profile/player pair directly.
    Status BindVerified(Access actor,const std::string& connection,
        const std::string& profile,const std::string& player)
    {
        if(actor!=Access::ServerInternal) return Status::Denied;
        if(!Opened) return Status::NotReady;
        if(!ValidId(connection)||!ValidId(profile)||!ValidId(player)||
            connection==profile||connection==player||connection==World||connection==Session||
            profile==player||profile==World||profile==Session||player==World||player==Session)
            return Status::BadId;
        if(Known.size()>=MaxPlayers&&Known.count(profile)==0) return Status::Conflict;
        for(const auto& x:Known) if((x.first==profile&&x.second!=player)||
            (x.first!=profile&&(x.second==player||x.second==profile||x.first==player))||
            x.first==connection||x.second==connection) return Status::Conflict;
        for(const auto& x:Active) if(x.first==connection||x.second==profile||
            x.first==profile||x.first==player) return Status::Conflict;
        Known[profile]=player; Active[connection]=profile; return Status::Ok;
    }
    Status Unbind(Access actor,const std::string& connection)
    {
        if(actor!=Access::ServerInternal) return Status::Denied;
        if(!Opened) return Status::NotReady;
        bool removed=Active.erase(connection)==1;
        for(auto it=Grants.begin();it!=Grants.end();) {
            if(it->second.Connection==connection) { it=Grants.erase(it); removed=true; }
            else ++it;
        }
        return removed?Status::Ok:Status::NotFound;
    }
    Status Resolve(Access actor,const std::string& connection,Player& out) const
    {
        if(actor!=Access::ServerInternal) return Status::Denied;
        if(!Opened) return Status::NotReady;
        auto i=Active.find(connection); if(i==Active.end()) return Status::NotFound;
        auto k=Known.find(i->second); if(k==Known.end()) return Status::NotFound;
        out=Player{k->first,k->second,0,0,0}; return Status::Ok;
    }
    Result Save(Access actor,const Snapshot& s)
    {
        auto status=Gate(actor); if(status!=Status::Ok) return {status};
        if(s.WorldId!=World||s.SessionId!=Session) return {Status::BadId};
        if(s.Players.size()!=Known.size()) return {Status::Conflict};
        for(const auto& p:s.Players) {
            auto k=Known.find(p.ProfileId);
            if(k==Known.end()||k->second!=p.PersistentPlayerId) return {Status::Denied};
        }
        std::string bytes; status=Encode(s,bytes);
        if(status!=Status::Ok) return {status};
        return Publish(bytes);
    }
    Result Load(Access actor,Snapshot& out) const
    {
        auto status=Gate(actor); if(status!=Status::Ok) return {status};
        if(!Generation) return {Status::NotFound};
        const auto file=File(Generation);
        std::string bytes; status=Read(file,bytes);
        if(status!=Status::Ok) return {status};
        Snapshot s; status=Decode(bytes,s);
        if(status!=Status::Ok) return {status};
        if(s.WorldId!=World) return {Status::BadId};
        // Do not hand a stale identity set to F for mutation of a live world.
        // New profiles after a checkpoint require a new explicit save or fresh import.
        if(s.Players.size()!=Known.size()) return {Status::Conflict};
        for(const auto& p:s.Players) {
            const auto k=Known.find(p.ProfileId);
            if(k==Known.end()||k->second!=p.PersistentPlayerId) return {Status::Conflict};
        }
        out=std::move(s); return {Status::Ok,bytes.size(),file};
    }
    // Explicit, one-time import into a fresh namespace. Bytes MUST be received via
    // trusted supervisor, after independent source-run/role/world + SHA256 verification.
    // Never reads the old physical root, a client path or production data.
    Result ImportVerified(Access actor,const std::string& bytes)
    {
        auto status=Gate(actor); if(status!=Status::Ok) return {status};
        if(Generation||!Known.empty()||!Active.empty()||!IssuedTokens.empty()) return {Status::Conflict};
        Snapshot s; status=Decode(bytes,s);
        if(status!=Status::Ok) return {status};
        if(s.WorldId!=World||s.SessionId==Session) return {Status::BadId};
        for(const auto& p:s.Players)
            if(p.ProfileId==Session||p.PersistentPlayerId==Session) return {Status::BadId};
        auto result=Publish(bytes);
        if(result.Code==Status::Ok) for(const auto& p:s.Players) Known[p.ProfileId]=p.PersistentPlayerId;
        return result;
    }
    const fs::path& LogicalDirectory() const { return Directory; }
private:
    Status Gate(Access actor) const
    {
        if(actor!=Access::ServerOperator) return Status::Denied;
        if(!Opened) return Status::NotReady;
        if(!Enabled) return Status::Disabled;
        if(ValidateRoot(Config,Policy)!=Status::Ok||!SafePhysical(Directory,Policy))
            return Status::BadPath;
        std::error_code ec;
        if(!fs::is_directory(Directory,ec)||ec) return Status::BadPath;
        return Status::Ok;
    }
    fs::path File(unsigned n) const { return Directory/("snapshot-"+std::to_string(n)+".pwg"); }
    Status Read(const fs::path& file,std::string& bytes) const
    {
        if(!SafePhysical(file,Policy)) return Status::BadPath;
        if(IsAbsent(file)) return Status::NotFound;
        std::error_code ec;
        if(!fs::is_regular_file(file,ec)||ec) return Status::BadPath;
        const auto size=fs::file_size(file,ec);
        if(ec||size==0||size>MaxBytes) return Status::Corrupt;
        std::ifstream input(file,std::ios::binary);
        if(!input) return Status::IoError;
        bytes.resize(static_cast<std::size_t>(size));
        if(!input.read(&bytes[0],static_cast<std::streamsize>(size))||
            input.peek()!=std::char_traits<char>::eof()||input.bad()) return Status::Corrupt;
        return Status::Ok;
    }
    Result Publish(const std::string& bytes)
    {
        if(Generation>=9999) return {Status::Conflict};
        const auto final=File(Generation+1);
        auto pending=final; pending+=".pending";
        if(!SafePhysical(final,Policy)||!SafePhysical(pending,Policy)||
            !IsAbsent(final)||!IsAbsent(pending)) return {Status::BadPath};
        // Previous generations are immutable. Never truncate a committed file.
        std::ofstream output(pending,std::ios::binary|std::ios::out|std::ios::trunc);
        if(!output) return {Status::IoError};
        output.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));
        output.flush(); output.close();
        if(!output) return {Status::IoError};
        std::string observed;
        if(Read(pending,observed)!=Status::Ok||observed!=bytes) return {Status::IoError};
        if(!SafePhysical(final,Policy)||!IsAbsent(final)) return {Status::Conflict};
        std::error_code ec;
        fs::rename(pending,final,ec);
        if(ec) return {Status::IoError};
        if(Read(final,observed)!=Status::Ok||observed!=bytes) return {Status::IoError};
        ++Generation;
        return {Status::Ok,bytes.size(),final};
    }
    Root Config;
    fs::path Namespace,Directory;
    PhysicalPolicy Policy;
    std::string World,Session;
    struct Grant { std::string Connection,Profile,Player; };
    std::map<std::string,std::string> Known,Active;
    std::map<std::string,Grant> Grants;
    std::set<std::string> IssuedTokens; // bounded, in memory only, replay/duplicate issue refusal
    unsigned Generation=0;
    bool Opened=false,Enabled=false;
};
}
