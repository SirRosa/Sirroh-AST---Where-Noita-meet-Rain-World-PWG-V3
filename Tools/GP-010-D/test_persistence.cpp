#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
#include "Persistence/PWGv3PersistenceCore.h"
#include <chrono>
#include <cstdlib>
#include <iostream>

using namespace PWGv3Persistence;
static int Passed=0;
static void Require(bool good,const char* name)
{
    if(!good) { std::cerr<<"FAIL "<<name<<'\n'; std::exit(1); }
    ++Passed; std::cout<<"PASS "<<name<<'\n';
}
static bool PlatformPolicy(const fs::path& path)
{
#ifdef _WIN32
    DWORD attr=GetFileAttributesW(path.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES) {
        auto err=GetLastError();
        return err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND;
    }
    return !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
#else
    std::error_code ec;
    auto s=fs::symlink_status(path,ec);
    return !fs::is_symlink(s)&&(!ec||ec==std::errc::no_such_file_or_directory);
#endif
}
static std::string Id(char c) { return std::string(32,c); }
static Root MakeRoot(const fs::path& project,std::string role,unsigned attempt,std::string run="test-run")
{
    Root r{project,{},run,role,attempt};
    r.ActualSaved=project/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/run/"GP-010-B"/"roles"/role/std::to_string(attempt)/"Saved";
    fs::create_directories(r.ActualSaved);
    return r;
}
static std::string ReadFile(const fs::path& p)
{
    std::ifstream f(p,std::ios::binary);
    return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};
}
static void WriteFile(const fs::path& p,const std::string& data)
{
    std::ofstream f(p,std::ios::binary); f<<data; f.close();
    if(!f) std::exit(2);
}
int main()
{
    const auto project=(fs::temp_directory_path()/("GP010D-"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()))).lexically_normal();
    Require(fs::create_directory(project),"fresh scratch project (not UE)");
    const auto host=MakeRoot(project,"host",1);
    const auto client=MakeRoot(project,"client",1);
    const auto standalone=MakeRoot(project,"standalone",1);
    const auto restart=MakeRoot(project,"standalone",2);
    const auto independent=MakeRoot(project,"host",2);
    const auto prod=project/"Saved"/"SaveGames"/"sentinel.sav";
    fs::create_directories(prod.parent_path()); WriteFile(prod,"synthetic-production-sentinel");
    Snapshot s{Id('1'),Id('2'),"fixture-847",847,12,
        {{Id('3'),Id('4'),-1234,5678,101},{Id('5'),Id('6'),8901,-3210,202}}};
    std::string bytes;
    Require(Encode(s,bytes)==Status::Ok&&!bytes.empty(),"encode actual production core");
    Snapshot decoded;
    Require(Decode(bytes,decoded)==Status::Ok,"decode actual production core");
    std::string again;
    Require(Encode(decoded,again)==Status::Ok&&again==bytes,"canonical round trip");
    Require(decoded.Players.size()==2&&decoded.Players[0].Xmm==-1234&&
        decoded.Players[1].Marker==202&&decoded.Players[0].PersistentPlayerId!=decoded.Players[1].PersistentPlayerId,
        "distinct identities positions markers");
    auto wrong=bytes; wrong.replace(9,1,"2");
    Require(Decode(wrong,decoded)==Status::BadVersion,"unsupported version");
    Require(Decode(bytes.substr(0,bytes.size()-3),decoded)==Status::Corrupt,"truncated bytes");
    Require(Decode(bytes+"x",decoded)==Status::Corrupt,"trailing bytes");
    auto corrupt=bytes; corrupt[corrupt.find("847")]='9';
    Require(Decode(corrupt,decoded)==Status::Corrupt,"checksum mutation");
    auto invalid=s; invalid.WorldId="../world";
    Require(Encode(invalid,again)==Status::BadId,"path-like world ID");
    invalid=s; invalid.Players[1].PersistentPlayerId=invalid.Players[0].PersistentPlayerId;
    Require(Encode(invalid,again)==Status::BadId,"duplicate player ID");
    invalid=s; invalid.Players[1].ProfileId=invalid.Players[0].PersistentPlayerId;
    Require(Encode(invalid,again)==Status::BadId,"cross-namespace ID collision");
    invalid=s; invalid.Scenario="../fixture";
    Require(Encode(invalid,again)==Status::BadData,"scenario token");
    invalid=s; invalid.Players[0].Zmm=PositionLimitMm+1;
    Require(Encode(invalid,again)==Status::BadData,"position bound");
    Require(Decode(std::string(MaxBytes+1,'x'),decoded)==Status::BadData,"size bound");
    auto bad=host; bad.Run="../test";
    Require(ValidateRoot(bad,PlatformPolicy)==Status::BadPath,"invalid run path");
    bad=host; bad.ActualSaved=project/"Saved";
    Require(ValidateRoot(bad,PlatformPolicy)==Status::BadPath,"production root denied");
    bad=host; bad.ActualSaved=client.ActualSaved;
    Require(ValidateRoot(bad,PlatformPolicy)==Status::BadPath,"role root mismatch");
    bad=host; bad.Attempt=100;
    Require(ValidateRoot(bad,PlatformPolicy)==Status::BadPath,"attempt bound");
    bad=host; bad.ActualSaved=host.ActualSaved/".."/"Saved";
    Require(ValidateRoot(bad,PlatformPolicy)==Status::BadPath,"lexical traversal denied");
    Require(ValidateRoot(host,[&](const fs::path& p){return p!=host.ActualSaved&&PlatformPolicy(p);})==Status::BadPath,
        "native physical policy denial");
    // Real symlink where supported; never points to real production.
    std::error_code linkError;
    auto linkRoot=MakeRoot(project,"host",3);
    fs::remove(linkRoot.ActualSaved);
    fs::create_directory_symlink(host.ActualSaved,linkRoot.ActualSaved,linkError);
    if(!linkError) Require(ValidateRoot(linkRoot,PlatformPolicy)==Status::BadPath,"real filesystem symlink denied");
    else std::cout<<"SKIP symlink creation unavailable: "<<linkError.message()<<'\n';
    Store ephemeral;
    Require(ephemeral.Open(Access::ServerInternal,false,standalone,s.WorldId,s.SessionId,PlatformPolicy)==Status::Ok,"ephemeral open");
    Require(ephemeral.Save(Access::ServerOperator,s).Code==Status::Disabled&&
        ephemeral.Load(Access::ServerOperator,decoded).Code==Status::Disabled&&
        !fs::exists(standalone.ActualSaved/"PWGv3Persistence"),"ephemeral no IO");
    Store blocked;
    Require(blocked.Open(Access::Client,true,client,s.WorldId,s.SessionId,PlatformPolicy)==Status::Denied,"client open denied");
    Require(blocked.Open(Access::ServerInternal,true,client,s.WorldId,s.SessionId,PlatformPolicy)==Status::Denied,"client physical role denied");
    Store store;
    Require(store.Open(Access::ServerInternal,true,host,s.WorldId,s.SessionId,PlatformPolicy)==Status::Ok,"explicit server open");
    Require(store.LogicalDirectory()==host.ActualSaved/"PWGv3Persistence"/"v1"/s.WorldId,"logical namespace");
    Require(store.BindVerified(Access::Client,Id('7'),Id('3'),Id('4'))==Status::Denied,"untrusted identity");
    const std::string grantA(64,'a'),grantB(64,'b'),grantR(64,'c'),grantX(64,'d');
    Require(store.IssueGrant(Access::Client,grantA,Id('7'),Id('3'),Id('4'))==Status::Denied,"client cannot issue grant");
    Require(store.IssueGrant(Access::ServerInternal,"short",Id('7'),Id('3'),Id('4'))==Status::BadId,"invalid grant");
    Require(store.IssueGrant(Access::ServerInternal,grantA,Id('7'),Id('3'),Id('4'))==Status::Ok,"issue grant A");
    Require(store.IssueGrant(Access::ServerInternal,grantA,Id('8'),Id('5'),Id('6'))==Status::Conflict,"duplicate grant denied");
    Require(store.RedeemGrant(Access::Client,grantA,Id('7'))==Status::Denied,"client cannot bind directly");
    Require(store.RedeemGrant(Access::ServerInternal,grantA,Id('8'))==Status::Denied,"grant bound to actual connection");
    Require(store.RedeemGrant(Access::ServerInternal,grantA,Id('7'))==Status::Ok,"bind verified profile A");
    Require(store.RedeemGrant(Access::ServerInternal,grantA,Id('7'))==Status::Denied,"grant replay denied");
    Require(store.IssueGrant(Access::ServerInternal,grantB,Id('8'),Id('5'),Id('6'))==Status::Ok&&
        store.RedeemGrant(Access::ServerInternal,grantB,Id('8'))==Status::Ok,"bind verified profile B");
    Require(store.IssueGrant(Access::ServerInternal,grantX,Id('f'),Id('a'),Id('b'))==Status::Ok&&
        store.Unbind(Access::ServerInternal,Id('f'))==Status::Ok&&
        store.RedeemGrant(Access::ServerInternal,grantX,Id('f'))==Status::Denied,"disconnect revokes pending grant");
    Require(store.BindVerified(Access::ServerInternal,Id('9'),Id('3'),Id('4'))==Status::Conflict,"simultaneous duplicate profile denied");
    Require(store.BindVerified(Access::ServerInternal,Id('7'),Id('a'),Id('b'))==Status::Conflict,"connection reuse denied");
    Player identity;
    Require(store.Resolve(Access::ServerInternal,Id('7'),identity)==Status::Ok&&identity.PersistentPlayerId==Id('4'),"resolve A by connection");
    Require(store.Unbind(Access::ServerInternal,Id('7'))==Status::Ok&&store.Resolve(Access::ServerInternal,Id('7'),identity)==Status::NotFound,
        "logout invalidates connection");
    Require(store.BindVerified(Access::ServerInternal,Id('9'),Id('3'),Id('a'))==Status::Conflict,"cannot change durable player ID");
    Require(store.IssueGrant(Access::ServerInternal,grantA,Id('9'),Id('3'),Id('4'))==Status::Conflict,"consumed token cannot be reissued");
    Require(store.IssueGrant(Access::ServerInternal,grantR,Id('9'),Id('3'),Id('4'))==Status::Ok&&
        store.RedeemGrant(Access::ServerInternal,grantR,Id('9'))==Status::Ok,"reconnect with new connection ID");
    Require(store.Save(Access::Client,s).Code==Status::Denied&&store.Load(Access::Client,decoded).Code==Status::Denied,"client save and load denied");
    Require(store.Save(Access::ServerInternal,s).Code==Status::Denied,"internal event is not operator save");
    Require(store.Load(Access::ServerOperator,decoded).Code==Status::NotFound,"no implicit checkpoint");
    invalid=s; invalid.Players[0].PersistentPlayerId=Id('a');
    Require(store.Save(Access::ServerOperator,invalid).Code==Status::Denied,"unregistered player write denied");
    invalid=s; invalid.SessionId=Id('a');
    Require(store.Save(Access::ServerOperator,invalid).Code==Status::BadId,"wrong session denied");
    auto first=store.Save(Access::ServerOperator,s);
    Require(first.Code==Status::Ok&&first.Bytes==bytes.size()&&ReadFile(first.PhysicalFile)==bytes,"actual first save and byte count");
    Require(store.Load(Access::ServerOperator,decoded).Code==Status::Ok&&decoded.Players[0].Marker==101,"actual first load");
    auto newer=s; newer.Players[0].Marker=303; newer.FixtureMarker=99;
    auto second=store.Save(Access::ServerOperator,newer);
    Require(second.Code==Status::Ok&&second.PhysicalFile!=first.PhysicalFile&&ReadFile(first.PhysicalFile)==bytes,"immutable committed generations");
    auto pending=store.LogicalDirectory()/"snapshot-3.pwg.pending";
    WriteFile(pending,"interrupted write");
    Require(store.Save(Access::ServerOperator,s).Code==Status::BadPath,"interrupted pending generation refused");
    Require(store.Load(Access::ServerOperator,decoded).Code==Status::Ok&&decoded.Players[0].Marker==303,"previous valid save remains after partial write");
    Store stale;
    Require(stale.Open(Access::ServerInternal,true,host,s.WorldId,Id('a'),PlatformPolicy)==Status::BadPath,"old attempt reuse denied");
    Store other;
    Require(other.Open(Access::ServerInternal,true,independent,Id('b'),Id('c'),PlatformPolicy)==Status::Ok&&
        other.LogicalDirectory()!=store.LogicalDirectory(),"separate physical and logical roots");
    Require(other.ImportVerified(Access::ServerOperator,bytes).Code==Status::BadId,"cross-world import denied");
    Store restored;
    Require(restored.Open(Access::ServerInternal,true,restart,s.WorldId,Id('a'),PlatformPolicy)==Status::Ok,"fresh different role and session");
    Require(restored.ImportVerified(Access::Client,bytes).Code==Status::Denied,"client import denied");
    Require(restored.ImportVerified(Access::ServerOperator,wrong).Code==Status::BadVersion,"bad version import denied");
    auto imported=restored.ImportVerified(Access::ServerOperator,ReadFile(second.PhysicalFile));
    Require(imported.Code==Status::Ok&&imported.PhysicalFile!=second.PhysicalFile&&
        ReadFile(imported.PhysicalFile)==ReadFile(second.PhysicalFile),"explicit verified-byte import into fresh root");
    Require(restored.ImportVerified(Access::ServerOperator,bytes).Code==Status::Conflict,"import replay denied");
    Require(restored.RedeemGrant(Access::ServerInternal,grantR,Id('9'))==Status::Denied,"old-session grant not persisted");
    Require(restored.IssueGrant(Access::ServerInternal,std::string(64,'e'),Id('d'),Id('5'),Id('6'))==Status::Ok&&
        restored.RedeemGrant(Access::ServerInternal,std::string(64,'e'),Id('d'))==Status::Ok&&
        restored.IssueGrant(Access::ServerInternal,std::string(64,'f'),Id('e'),Id('3'),Id('4'))==Status::Ok&&
        restored.RedeemGrant(Access::ServerInternal,std::string(64,'f'),Id('e'))==Status::Ok,"reverse connection order stable");
    Require(restored.Load(Access::ServerOperator,decoded).Code==Status::Ok&&decoded.Seed==847&&
        decoded.FixtureMarker==99&&decoded.Players[0].Marker==303&&decoded.Players[1].Marker==202&&
        decoded.Players[1].Zmm==-3210,"restored actual contents");
    decoded.SessionId=Id('a');
    Require(restored.Save(Access::ServerOperator,decoded).Code==Status::Ok,"new session save after restore");
    Require(restored.BindVerified(Access::ServerInternal,Id('7'),Id('8'),Id('9'))==Status::Ok&&
        restored.Load(Access::ServerOperator,decoded).Code==Status::Conflict,"stale identity set load denied");
    WriteFile(second.PhysicalFile,"broken");
    Require(store.Load(Access::ServerOperator,decoded).Code==Status::Corrupt&&ReadFile(first.PhysicalFile)==bytes,"corrupt latest explicit refusal older checkpoint intact");
    Require(!fs::exists(client.ActualSaved/"PWGv3Persistence")&&ReadFile(prod)=="synthetic-production-sentinel","synthetic production and client sentinel isolation");
    std::cout<<"TOTAL "<<Passed<<" PASS\n";
    fs::remove_all(project);
}
