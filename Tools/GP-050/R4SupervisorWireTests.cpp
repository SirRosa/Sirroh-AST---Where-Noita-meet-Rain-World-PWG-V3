// Isolated wire serialization/dispatch tests. No production pipe, trust store,
// WAL, provisioning, privilege change or authenticated exchange is used.
#include "WorldField/Persistence/F5RotationSupervisorWin32.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include <iostream>
#include <cstdlib>
namespace F=pwg::field;namespace Q=F::a2::f5;
namespace W=Q::W;namespace Wire=Q::supervisorwire;namespace Win=Q::supervisorwin;
using Snap=Wire::Snapshot;using Result=Wire::Result;using Reply=Wire::Reply;
static int checks=0;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<"\n";return 1;}++checks;}while(false)
struct MemoryCodecFixture final:Q::IRotationTrustSupervisor {
 Snap current{},next{};int loads=0,submits=0,polls=0;
 bool reject=false,wrongReadback=false;
 std::optional<Snapshot> Load(const W::Identity&)override{++loads;return current;}
 bool SubmitCAS(const W::Identity&,const Snapshot& expected,const Snapshot& desired)override{
   ++submits;if(reject||expected!=current)return false;next=desired;return true;
 }
 Reply PollCAS()override{++polls;if(wrongReadback)return {Result::Verified,current};
   current=next;return {Result::Verified,current};}
};
int main(){
 W::Identity id;id.config.world=17;id.config.generatorVersion=1;
 id.config.generatorHash=F::visual::ShowcaseGeneratorHash;id.config.seed=847;
 id.fieldEpoch=id.domainEpoch=1;id.origin={{0,0},1,2};
 id.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto active=F::a2::scaledfixture::SelectFixture(id.config,128);
 CHECK(active);id.active=*active;id.generalizedMaterials=true;CHECK(id.valid());
 Q::Receipt witness;witness.tx=2;witness.record[0]=1;witness.root[0]=2;witness.ledger=Q::Ledger::v2();
 Q::RotationPin pin{witness,{}};pin.checkpoint[0]=3;
 auto prepared=Q::EncodeSupervisorSnapshot({1,{std::nullopt,pin}},id);
 auto committed=Q::EncodeSupervisorSnapshot({2,{pin,std::nullopt}},id);
 CHECK(prepared&&committed);
 Wire::Request load{Wire::Op::Load,{},{}},prepare{Wire::Op::CAS,{},*prepared},activate{Wire::Op::CAS,*prepared,*committed};
 auto l=Wire::encodeRequest(id,load),p=Wire::encodeRequest(id,prepare),a=Wire::encodeRequest(id,activate);
 CHECK(l&&p&&a);CHECK(Wire::decodeRequest(id,*l));CHECK(Wire::decodeRequest(id,*p));CHECK(Wire::decodeRequest(id,*a));
 MemoryCodecFixture fixture;
 auto answer=Wire::dispatch(id,fixture,*l);CHECK(answer);
 auto r=Wire::decodeReply(id,load,*l,*answer);CHECK(r&&r->result==Result::Verified&&r->observed==Snap{});
 CHECK(fixture.loads==1&&fixture.submits==0);
 auto wrong=id;wrong.config.world=18;CHECK(wrong.valid());
 CHECK(!Wire::decodeRequest(wrong,*l));CHECK(!Wire::decodeReply(wrong,load,*l,*answer));
 wrong=id;wrong.domainEpoch=2;CHECK(!Wire::decodeRequest(wrong,*p));
 wrong=id;wrong.origin.revision=2;CHECK(!Wire::decodeRequest(wrong,*p));
 wrong=id;auto otherProfile=F::a2::scaledfixture::SelectFixture(wrong.config,256);CHECK(otherProfile);wrong.active=*otherProfile;CHECK(wrong.valid()&&!Wire::decodeRequest(wrong,*p));
 wrong=id;wrong.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true},{123,3,1,1500,15,2,0,true}});CHECK(!Wire::decodeRequest(wrong,*p));
 auto extra=*l;extra.push_back(0);CHECK(!Wire::dispatch(id,fixture,extra));
 auto reserved=*l;reserved[7]=1;CHECK(!Wire::dispatch(id,fixture,reserved));
 auto op=*l;op[6]=3;CHECK(!Wire::dispatch(id,fixture,op));
 Q::Bytes huge(Wire::Limit+1,0);CHECK(!Wire::dispatch(id,fixture,huge));
 auto truncated=*p;truncated.pop_back();CHECK(!Wire::dispatch(id,fixture,truncated));
 auto corrupt=*p;corrupt.back()^=1;CHECK(!Wire::dispatch(id,fixture,corrupt));
 auto invalidGeneration=prepare;invalidGeneration.next.generation=2;CHECK(!Wire::encodeRequest(id,invalidGeneration));
 CHECK(!Wire::encodeRequest(id,{Wire::Op::Load,{},*prepared}));
 CHECK(fixture.loads==1&&fixture.submits==0);
 answer=Wire::dispatch(id,fixture,*p);CHECK(answer);
 r=Wire::decodeReply(id,prepare,*p,*answer);CHECK(r&&r->result==Result::Verified&&r->observed==*prepared);
 CHECK(fixture.current==*prepared&&fixture.submits==1&&fixture.polls==1);
 CHECK(!Wire::decodeReply(id,activate,*a,*answer));
 auto altered=*answer;altered[40]^=1;CHECK(!Wire::decodeReply(id,prepare,*p,altered));
 altered=*answer;altered.push_back(0);CHECK(!Wire::decodeReply(id,prepare,*p,altered));
 auto wrongAck=Wire::encodeReply(id,Wire::Op::CAS,W::hash(*p),{Result::Verified,*committed});
 CHECK(!Wire::decodeReply(id,prepare,*p,wrongAck));
 answer=Wire::dispatch(id,fixture,*p);CHECK(answer);
 r=Wire::decodeReply(id,prepare,*p,*answer);CHECK(r&&r->result==Result::ConflictOrUnknown&&fixture.submits==1);
 fixture.reject=true;answer=Wire::dispatch(id,fixture,*a);CHECK(answer);
 r=Wire::decodeReply(id,activate,*a,*answer);CHECK(r&&r->result==Result::ConflictOrUnknown&&fixture.current==*prepared);
 fixture.reject=false;fixture.wrongReadback=true;answer=Wire::dispatch(id,fixture,*a);CHECK(answer);
 r=Wire::decodeReply(id,activate,*a,*answer);CHECK(r&&r->result==Result::ConflictOrUnknown);
 fixture.wrongReadback=false;answer=Wire::dispatch(id,fixture,*a);CHECK(answer);
 r=Wire::decodeReply(id,activate,*a,*answer);CHECK(r&&r->result==Result::Verified&&r->observed==*committed);
 CHECK(fixture.current==*committed);
 // Actual local OS negative peer check on a private unrelated test pipe.
 // No production endpoint name, no authentication impersonation, no payload.
 CHECK(!Win::systemProcess(::GetCurrentProcess()));
 const auto name=std::wstring(L"\\\\.\\pipe\\PWG.GP050.WireTests.")+std::to_wstring(::GetCurrentProcessId());
 Win::Handle server(::CreateNamedPipeW(name.c_str(),PIPE_ACCESS_DUPLEX|FILE_FLAG_FIRST_PIPE_INSTANCE,
   PIPE_TYPE_MESSAGE|PIPE_READMODE_MESSAGE|PIPE_WAIT|PIPE_REJECT_REMOTE_CLIENTS,1,128,128,1000,nullptr));
 CHECK(server.valid());
 Win::Handle client(::CreateFileW(name.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr));
 CHECK(client.valid());ULONG pid=0,session=0;
 CHECK(::GetNamedPipeServerProcessId(client,&pid)&&pid==::GetCurrentProcessId());
 CHECK(::GetNamedPipeServerSessionId(client,&session));
 CHECK(!Win::serverTrusted(client));
 std::cout<<"CP89_R4_WIRE_PASS checks="<<checks<<" mock_only=1 unrelated_negative_peer=1 production_endpoint=NOT_RUN\n";
 return 0;
}
