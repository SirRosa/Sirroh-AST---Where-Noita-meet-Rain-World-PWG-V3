// Standalone inert verifier. No live authority adapter in exact CP227.
// Never read a real host log, registry, token or session through this CLI.
#define PWG_GP050_PORTABLE_TEST 1
#include "OperatorGrantAtomicWin32.h"
#include "OperatorLocalIdentityWin32.h"
#include "Physics2D/GP020Terrain/J3NativeRegistry32.h"
#include <iostream>
#include <fstream>
#include <cstdlib>

namespace O=pwg::gp050::operator_issue;
namespace G=O::G;
namespace J=O::J;
namespace fs=std::filesystem;
struct H{
    uint64_t id=0;
    bool valid()const noexcept{return id!=0;}
    bool operator==(const H&)const=default;
};
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<"\n";std::exit(1);}}while(false)

static G::Scope fixtureScope(){
    G::Profile p{'G','P','5','0',1,0,1,0,2,0,2,0,1,0,0,0,9,1};
    return {G::Exact("inert-scope"),1,p};
}
static G::Time fixtureTime(){
    return {1000,G::Clock::time_point(std::chrono::seconds(100))};
}
// Deliberately test-only authority. Never construct this from CLI or live
// inputs. Lifecycle comes from the actual native registry in this fixture.
struct FixtureAuthority final:O::Authority{
    J::NativePeerRegistry<H>& native;
    G::GrantRegistry<H>& accepted;
    G::Scope scope=fixtureScope();
    G::Time now=fixtureTime();
    uint64_t subject=2,revision=1,instance=1,confirmation=1,serial=0;
    bool operatorAuthenticated=false,confirmed=false,hostLive=false,slot=true;
    unsigned reads=0,denyAt=0,changeAt=0,changeMode=0;
    FixtureAuthority(J::NativePeerRegistry<H>& n,G::GrantRegistry<H>& g):native(n),accepted(g){}
    void enable(){operatorAuthenticated=confirmed=hostLive=true;reads=0;}
    std::optional<O::Observation> observe() override{
        ++reads;
        if(!operatorAuthenticated||!confirmed||!hostLive||reads==denyAt)return {};
        if(reads==changeAt){
            switch(changeMode){case 1:++instance;break;case 2:++confirmation;break;
                case 3:++scope.domainEpoch;break;case 4:now.utc+=6;break;
                case 5:now.steady-=std::chrono::seconds(1);break;
                default:++revision;break;}
        }
        return O::Observation{scope,native.developerLifecycle<G::Lifecycle>({G::DeveloperIssuer,subject},slot),
            now,instance,confirmation,revision};
    }
    std::optional<G::Exact> freshSelector() override{
        return G::Exact("inert-selector-"+std::to_string(++serial));
    }
    bool validateLedger(const O::Bytes& baseline,std::string_view proposed) override{
        const auto view=baseline?std::optional<std::string_view>(*baseline):std::nullopt;
        return accepted.operatorDocumentCompatible(view,now)&&
            accepted.operatorDocumentCompatible(proposed,now);
    }
};
struct MemoryStore final:O::Store{
    O::Bytes data;
    bool locked=false,fail=false,conflict=false;
    unsigned acquires=0,writes=0;
    bool acquire() override{++acquires;if(locked)return false;locked=true;return true;}
    void release() noexcept override{locked=false;}
    bool read(O::Bytes& out) override{if(!locked||fail)return false;out=data;return true;}
    O::Status replaceExact(const O::Bytes& old,const std::string& next,
                           const std::function<bool()>& stillAuthorized) override{
        if(!locked||fail)return O::Status::StorageFailure;
        if(conflict||old!=data)return O::Status::Conflict;
        if(!stillAuthorized())return O::Status::Stale;
        data=next;++writes;return O::Status::Published;
    }
};
static void deniedAndStale(){
    J::NativePeerRegistry<H> native(1,64,J::DeveloperNativePolicy{});
    G::GrantRegistry<H> registry(fixtureScope(),1,true);
    FixtureAuthority a(native,registry);MemoryStore s;
    const auto host=native.reserveDeveloperHost(registry,{1});
    CHECK(host&&native.attach(*host,{{1},{2},{3},{4}}));
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::AuthorityUnavailable);
    CHECK(s.acquires==0&&!s.data);
    a.enable();a.confirmed=false;
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::AuthorityUnavailable);
    a.enable();a.hostLive=false;
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::AuthorityUnavailable);
    a.enable();a.slot=false;
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::InvalidState);
    a.slot=true;a.subject=1;
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::InvalidState);
    a.subject=2;a.scope.profile[16]=10;
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::InvalidState);
    a.scope=fixtureScope();a.confirmation=0;
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::InvalidState);
    a.confirmation=1;
    CHECK(O::issue(a,s,G::Kind::ReconnectExisting).status==O::Status::InvalidState);
    a.reads=0;a.changeAt=2;
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::Stale&&!s.locked&&!s.data);
    for(unsigned mode=1;mode<=5;++mode){
        a.reads=0;a.changeAt=3;a.changeMode=mode;
        CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::Stale&&!s.data);
        a.scope=fixtureScope();a.now=fixtureTime();
    }
    a.reads=0;a.changeAt=0;a.changeMode=0;a.denyAt=4;
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::Stale&&!s.data);
    a.reads=0;a.denyAt=0;s.conflict=true;
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::Conflict&&!s.data);
    s.conflict=false;s.fail=true;
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::StorageFailure&&!s.locked);
    s.fail=false;s.data="invalid-inert-document";
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::InvalidLedger&&s.writes==0);
    G::Document wrong;wrong.scope=fixtureScope();wrong.scope.domainEpoch=2;
    s.data=O::serialize(wrong);
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::InvalidLedger&&s.writes==0);
    G::Document full;full.scope=fixtureScope();
    for(size_t i=0;i<G::MaxDeveloperGrants;++i)
        full.grants[full.count++]={G::Exact("inert-full-"+std::to_string(i)),uint64_t(i+10),
            uint64_t(i+1),0,1100,G::Kind::JoinNew,false};
    s.data=O::serialize(full);
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::InvalidLedger&&s.writes==0);
    G::Document overflow;overflow.scope=fixtureScope();
    overflow.grants[overflow.count++]={G::Exact("inert-overflow"),9,
        (std::numeric_limits<uint64_t>::max)(),0,1100,G::Kind::JoinNew,false};
    s.data=O::serialize(overflow);
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::InvalidLedger&&s.writes==0);
    s.data.reset();a.now.utc=(std::numeric_limits<uint64_t>::max)()-100;
    CHECK(O::issue(a,s,G::Kind::JoinNew).status==O::Status::InvalidLedger&&!s.data);
}
static O::Bytes read(O::WindowsStore& s){
    CHECK(s.acquire());O::Bytes bytes;CHECK(s.read(bytes));s.release();return bytes;
}
static void actualAtomicFixture(){
    // Only a new process-owned non-game temporary directory, no user path
    // arguments. No credentials or real scope in this fixture.
    const auto root=fs::temp_directory_path()/(
        L"PWG-CP234-inert-"+std::to_wstring(::GetCurrentProcessId())+
        L"-"+std::to_wstring(::GetTickCount64()));
    CHECK(fs::create_directory(root));
    const auto target=root/L"inert-registry.json";
    O::WindowsStore store(target);
    J::NativePeerRegistry<H> native(1,64,J::DeveloperNativePolicy{});
    G::GrantRegistry<H> registry(fixtureScope(),1,true);
    FixtureAuthority a(native,registry);a.enable();
    const auto host=native.reserveDeveloperHost(registry,{1});
    CHECK(host&&native.attach(*host,{{1},{2},{3},{4}}));
    O::WindowsStore competing(target);
    CHECK(competing.acquire());
    CHECK(O::issue(a,store,G::Kind::JoinNew).status==O::Status::Conflict);
    CHECK(!fs::exists(target));competing.release();
    a.reads=0;a.denyAt=4;
    CHECK(O::issue(a,store,G::Kind::JoinNew).status==O::Status::Stale);
    CHECK(!fs::exists(target)&&fs::is_empty(root));a.reads=0;a.denyAt=0;
    const auto first=O::issue(a,store,G::Kind::JoinNew);
    CHECK(first.status==O::Status::Published&&first.localOnly);
    const auto original=read(store);
    CHECK(original&&registry.load(*original,a.now));
    const auto originalDoc=G::Parser(*original).parse();
    CHECK(originalDoc&&originalDoc->count==1&&originalDoc->grants[0]==*first.localOnly);
    CHECK(O::issue(a,store,G::Kind::JoinNew).status==O::Status::InvalidState);
    CHECK(read(store)==original);
    const auto life=[&]{return native.developerLifecycle<G::Lifecycle>({G::DeveloperIssuer,2},true);};
    const auto bind=registry.bind(first.localOnly->id,H{5},a.scope,life(),a.now);
    CHECK(bind.code==G::BindCode::Fresh&&bind.ticket);
    const auto peer=native.reserveDeveloper(registry,*bind.ticket,H{5},a.now);
    CHECK(peer);
    const J::NativeObjects<H> objects{{5},{6},{7},{8}};
    const auto pos=native.attach(*peer,objects);
    CHECK(pos&&registry.consume(*bind.ticket,H{5},a.now)&&native.publishDeveloper(*peer,objects));
    CHECK(O::issue(a,store,G::Kind::ReconnectExisting).status==O::Status::InvalidState);
    CHECK(native.close(*peer,H{5}));
    CHECK(O::issue(a,store,G::Kind::ReconnectExisting).status==O::Status::InvalidState);
    CHECK(native.confirmDeveloperRetired(*peer,H{5}));
    CHECK(life().state==G::Life::Retired&&life().lastPawnGeneration==pos->pawn);
    MemoryStore missing;
    CHECK(O::issue(a,missing,G::Kind::ReconnectExisting).status==O::Status::InvalidLedger&&!missing.data);
    CHECK(O::issue(a,store,G::Kind::JoinNew).status==O::Status::InvalidState);
    const auto reconnect=O::issue(a,store,G::Kind::ReconnectExisting);
    CHECK(reconnect.status==O::Status::Published&&reconnect.localOnly);
    CHECK(reconnect.localOnly->subject==first.localOnly->subject&&
          reconnect.localOnly->previousPawnGeneration==pos->pawn&&
          reconnect.localOnly->grantGeneration==2&&reconnect.localOnly->id!=first.localOnly->id);
    const auto second=read(store);CHECK(second&&registry.load(*second,a.now));
    const auto secondDoc=G::Parser(*second).parse();CHECK(secondDoc&&secondDoc->count==2);
    auto old=originalDoc->grants[0];old.revoked=true;
    CHECK(secondDoc->grants[0]==old&&secondDoc->grants[1]==*reconnect.localOnly);
    CHECK(!registry.load(*original,a.now)); // cannot remove or reopen older rows
    CHECK(!registry.bind(first.localOnly->id,H{9},a.scope,life(),a.now).ticket);
    CHECK(registry.bind(reconnect.localOnly->id,H{9},a.scope,life(),a.now).ticket);
    a.subject=3;
    const auto next=O::issue(a,store,G::Kind::JoinNew);
    CHECK(next.status==O::Status::Published&&next.localOnly&&next.localOnly->grantGeneration==3);
    const auto third=read(store);CHECK(third&&registry.load(*third,a.now));
    const auto thirdDoc=G::Parser(*third).parse();CHECK(thirdDoc&&thirdDoc->count==3);
    CHECK(thirdDoc->grants[0]==old&&thirdDoc->grants[1]==*reconnect.localOnly);
    // New delta: actual live ledger is stronger than a freshly parsed file.
    // Neither absent nor truncated/revived disk state is an issuance baseline.
    CHECK(!registry.operatorDocumentCompatible(std::nullopt,a.now));
    CHECK(!registry.operatorDocumentCompatible(*original,a.now));
    CHECK(!registry.operatorDocumentCompatible(*second,a.now));
    CHECK(registry.operatorDocumentCompatible(*third,a.now));
    const auto lastPublishedSerial=a.serial;
    a.subject=4;
    MemoryStore rollback;
    CHECK(O::issue(a,rollback,G::Kind::JoinNew).status==O::Status::InvalidLedger);
    CHECK(!rollback.data&&rollback.writes==0);
    rollback.data=*second;
    CHECK(O::issue(a,rollback,G::Kind::JoinNew).status==O::Status::InvalidLedger);
    CHECK(rollback.data==second&&rollback.writes==0);
    auto altered=*thirdDoc;altered.grants[0].revoked=false;
    rollback.data=O::serialize(altered);
    CHECK(O::issue(a,rollback,G::Kind::JoinNew).status==O::Status::InvalidLedger);
    CHECK(rollback.writes==0);
    const auto future=G::Time{a.now.utc+30,a.now.steady+std::chrono::seconds(30)};
    CHECK(registry.operatorDocumentCompatible(*third,future));
    CHECK(registry.size()==3&&registry.load(*third,a.now)); // observation is not clock mutation
    const auto past=G::Time{a.now.utc-1,a.now.steady-std::chrono::seconds(1)};
    CHECK(!registry.operatorDocumentCompatible(*third,past));
    auto forbidden=*thirdDoc;forbidden.grants[0].revoked=false;
    CHECK(!registry.load(O::serialize(forbidden),a.now));
    a.subject=4;a.serial=lastPublishedSerial-1;
    CHECK(O::issue(a,store,G::Kind::JoinNew).status==O::Status::InvalidLedger);
    CHECK(read(store)==third);
    CHECK(store.acquire());
    CHECK(store.replaceExact(original,*third,[]{return true;})==O::Status::Conflict);
    CHECK(store.replaceExact(third,*second,[]{return false;})==O::Status::Stale);
    store.release();
    CHECK(read(store)==third);
    O::WindowsStore unsafe(root/L".."/root.filename()/L"inert-registry.json");
    CHECK(!unsafe.acquire());
    CHECK(store.acquire());
    CHECK(store.replaceExact(third,*second,[&]{
        // An intentional non-cooperating mutation of this INERT fixture.
        std::ofstream out(target,std::ios::binary|std::ios::trunc);
        out<<"inert-conflict";out.close();return bool(out);
    })==O::Status::Conflict);
    store.release();
    CHECK(read(store)==O::Bytes("inert-conflict"));
    // Verify that no lock or temporary file survived either failure.
    unsigned files=0;
    for(const auto& item:fs::directory_iterator(root)){++files;CHECK(item.path()==target);}
    CHECK(files==1);
    // Only this test's known inert file and new empty directory.
    CHECK(fs::remove(target)&&fs::remove(root));
}
static void actualIdentityPrimitives(){
    namespace I=O::winidentity;
    const auto process=::GetCurrentProcess();
    const auto image=I::imagePath(process);const auto stamp=I::creation(process);
    CHECK(!image.empty()&&stamp);
    CHECK(I::sameLogon(process,process));
    CHECK(!I::sameLogon(process,nullptr));
    CHECK(I::exactLiveProcess(process,image,stamp));
    CHECK(!I::exactLiveProcess(process,image,stamp+1));
    CHECK(!I::exactLiveProcess(process,L"X:\\inert-mismatch.exe",stamp));
    CHECK(!I::exactLiveProcess(nullptr,image,stamp));
    CHECK(!I::localConsoleSession(nullptr));
    // Query only our actual process, never claim operator authorization
    // from token equality or console eligibility.
    const bool local=I::localConsoleSession(process);
    const bool console=I::hasLocalConsoleInput();
    CHECK(!console||local);
}
int main(int argc,char** argv){
    if(argc!=2||std::string_view(argv[1])!="--self-test"){
        std::cerr<<"LIVE_AUTHORITY_UNAVAILABLE: no authenticated native host adapter in CP227\n";
        return 2;
    }
    try{
        actualIdentityPrimitives();deniedAndStale();actualAtomicFixture();
        std::cout<<"CP234_OPERATOR_INERT "<<checks<<"/"<<checks<<" PASS\n";
        return 0;
    }catch(...){std::cerr<<"INERT_TEST_FAILED\n";return 1;}
}
