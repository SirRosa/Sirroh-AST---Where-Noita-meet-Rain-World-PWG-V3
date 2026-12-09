#!/usr/bin/env python3
"""Focused source-level C++ smoke test. Not Unreal/UBT, real MP or collision evidence."""
import pathlib
import subprocess
import tempfile
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = ROOT / "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3DynamicPlayground.cpp"
source = SOURCE.read_text(encoding="utf-8-sig")
begin = source.index("bool APWGv3DynamicPlayground::NativeAstInputAdmitted(")
end = source.index("bool APWGv3DynamicPlayground::RequestJ1Removal(", begin)
functions = source[begin:end]
facade = r'''
#include <cassert>
#include <cstdint>
#include <vector>
#include <memory>
#include <optional>
#include <iostream>
using uint8=uint8_t;using int32=int32_t;using uint64=uint64_t;
#define PWGV3_WITH_BOX2D32 1
#define TEXT(x) x
bool gameThread=true, visualFlag=true;
bool IsInGameThread(){return gameThread;}
struct FCommandLine{static const char* Get(){return "";}};
struct FParse{static bool Param(const char*,const char*){return visualFlag;}};
namespace d32::terrain::j3 {int npTraversal(uint8 p){return p==10?2:p==9?1:0;}}
namespace pwg::traversal {bool NativeAstCatchCatalogueValid(bool b){return b;}}
template<class T> struct Weak{T* p{};T* Get()const{return p;}};
template<class T> struct Array:std::vector<T>{using std::vector<T>::operator=;int32 Num()const{return this->size();}template<class F> const T* FindByPredicate(F f)const{for(const auto& x:*this)if(f(x))return &x;return nullptr;}};
struct APawn;
struct APWGv3SandboxPlayerState {APawn* p{};int PawnEpoch=1,Player=1;APawn* GetPawn()const{return p;}int GetPlayerId()const{return Player;}};
struct APawn {APWGv3SandboxPlayerState* ps{};bool local=true;int world=1;template<class T>const T* GetPlayerState()const{return ps;}bool IsLocallyControlled()const{return local;}int GetWorld()const{return world;}};
struct FPWGv3AstVisual {int value{};};
struct FCatchMontageConsumer{Weak<APawn> VisualPawn;FPWGv3AstVisual NativeVisual{42};};
struct Owner {int key,revision,caps;bool operator==(const Owner&)const=default;};
struct Record{Owner owner;};struct Contract{std::vector<Record> objects;};
struct Object{int Key;std::optional<struct Owner> Owner;};
struct PawnEntry{Weak<APawn> Pawn;bool bLocal=true,CatchCatalogue=true;int PawnEpoch=1;Weak<FCatchMontageConsumer> CatchVisual;};
struct Host{Array<PawnEntry> Pawns;Array<Object> Objects;std::shared_ptr<Contract> NativeObjectContract;int receiptMode=1;bool identity=true;int SelectedTraversalReceipt32()const{return receiptMode;}bool J3NativeMatches(const PawnEntry&)const{return identity;}};
struct Profile {std::shared_ptr<Contract> c;const auto& objects()const{return c;}};
struct Replica{Profile p;const Profile& ProfileContract()const{return p;}};
struct ClientEntry{uint64 Player=1,Generation=1;bool Attempted=true,Entries=true;Weak<FCatchMontageConsumer> CatchVisual;};
struct Client{uint8 TraversalProtocol=9;std::shared_ptr<struct Replica> Replica;Weak<APawn> LocalPawn;Array<ClientEntry> TraversalCatalogue;bool roster=true;bool CurrentRoster()const{return roster;}};
struct APWGv3DynamicPlayground{Host* Physics{};Client* J3Client{};uint8 protocol=9;bool authority=true,interactive=true;int world=1;uint8 TraversalNPProtocolRequested()const{return protocol;}bool TraversalNPRequested()const{return protocol!=0;}bool J1Interactive()const{return interactive;}bool HasAuthority()const{return authority;}int GetWorld()const{return world;}bool NativeAstInputAdmitted(const APawn&,int32*)const;bool NativeAstVisual(const APawn&,FPWGv3AstVisual&)const;};
'''
cases = r'''
int main(){
 int count=0;APWGv3SandboxPlayerState ps;APawn pawn{&ps},other;ps.p=&pawn;Host h;Client c;FCatchMontageConsumer v{{&pawn},{42}};h.Pawns.push_back({{&pawn},true,true,1,{&v}});h.Pawns.push_back({{&other},false,true,1,{}});c.LocalPawn={&pawn};c.Replica=std::make_shared<struct Replica>();c.TraversalCatalogue.push_back({1,1,true,true,{&v}});APWGv3DynamicPlayground p{&h,&c};auto input=[&](int expected){int gate=-1;assert(p.NativeAstInputAdmitted(pawn,&gate)==(expected==0));assert(gate==expected);++count;};auto visual=[&](bool ok,int value){FPWGv3AstVisual out{99};assert(p.NativeAstVisual(pawn,out)==ok);assert(out.value==value);++count;};
 input(0);visual(true,42);h.Objects.push_back({3,Owner{3,1,1}});input(4);h.Objects.clear();p.protocol=10;input(4);h.receiptMode=2;input(4);auto contract=std::make_shared<Contract>();contract->objects={{Owner{3,1,1}},{Owner{4,1,2}}};h.NativeObjectContract=contract;input(4);h.Objects={{3,Owner{3,1,1}},{4,Owner{4,1,2}}};input(0);visual(true,42);h.Objects[0].Owner.reset();input(4);h.Objects[0].Owner=Owner{3,2,1};input(4);h.Objects[0].Owner=Owner{3,1,1};h.Objects[0].Key=5;input(4);h.Objects[0].Key=3;h.identity=false;input(7);h.identity=true;h.Pawns[0].CatchCatalogue=false;input(6);h.Pawns[0].CatchCatalogue=true;p.interactive=false;input(2);p.interactive=true;
 p.authority=false;input(8);visual(false,0);c.TraversalProtocol=10;input(8);c.Replica->p.c=contract;input(0);visual(true,42);c.roster=false;visual(false,0);c.roster=true;c.TraversalCatalogue[0].Generation=2;input(10);visual(false,0);c.TraversalCatalogue[0].Generation=1;c.TraversalCatalogue[0].Attempted=false;input(9);c.TraversalCatalogue[0].Attempted=true;p.interactive=false;input(2);visual(true,0);p.interactive=true;p.protocol=9;c.TraversalProtocol=9;input(8);c.Replica->p.c.reset();input(0);visual(true,42);p.protocol=0;input(1);visual(false,0);std::cout<<"PASS "<<count<<" focused input/visual gate cases (mock UE only)\n";
}
'''
with tempfile.TemporaryDirectory(prefix="gp040-gates-") as temp:
    folder = pathlib.Path(temp)
    cpp = folder / "gate.cpp"
    binary = folder / ("gate.exe" if sys.platform == "win32" else "gate")
    cpp.write_text(facade + functions + cases, encoding="utf-8")
    subprocess.run(["g++", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-pedantic", str(cpp), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
