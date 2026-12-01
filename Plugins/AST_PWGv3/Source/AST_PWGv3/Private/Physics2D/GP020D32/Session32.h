// GP-020-D candidate: portable shared frame coordinator; one owner per world.
#pragma once
#include "World32.h"
#include <map>
#include <optional>
namespace d32 {
struct Input{Key pawn{};float targetX=0,jump=0;bool active=false;bool operator==(const Input&)const=default;};
struct Frame{uint64_t epoch=0,tick=0,revision=0;std::vector<Input> inputs;std::vector<Command> mutations;};
namespace p3 { class RigBoundary; }
namespace terrain { class Boundary; class JointBoundary; }
namespace topology { class AuthorityReceipt; }
class Session{
    friend class topology::AuthorityReceipt;
    friend class Coordinator;
    friend class terrain::JointBoundary;
    friend class terrain::Boundary; // isolated GP030 consumer candidate
    friend class p3::RigBoundary; // offline same-world boundary candidate
    World& world;uint64_t epoch;std::vector<Key> players;std::deque<Frame> journal;
    uint64_t confirmed=0;bool failed=false,sealed=false;size_t maxFrames=120;
    // Single native-admission owner. Retain the protected historical interval
    // after ACK: rollback must not insert motion before actual activation.
    std::optional<Key> admittedKey;
    std::optional<uint64_t> activatedAt;
    bool admissionPending()const noexcept{return admittedKey&&!activatedAt;}
    bool admissionPending(Key k)const noexcept{return admissionPending()&&*admittedKey==k;}
    bool dormantAt(Key k,uint64_t tick)const noexcept{return admittedKey&&*admittedKey==k&&(!activatedAt||tick<=*activatedAt);}
    bool activateJoined(Key k){
        if(!healthy()||!admissionPending(k)||!world.bindingValid(k)||std::find(players.begin(),players.end(),k)==players.end())return false;
        activatedAt=world.tick();return true;
    }
    bool valid(const Frame& f)const{
        if(f.epoch!=epoch||f.inputs.size()!=players.size()||f.mutations.size()>48)return false;
        for(size_t i=0;i<players.size();++i){auto& in=f.inputs[i];if(in.pawn!=players[i]||!std::isfinite(in.targetX)||std::abs(in.targetX)>1000||!std::isfinite(in.jump)||in.jump<0||in.jump>700)return false;}
        for(const auto& in:f.inputs)if(dormantAt(in.pawn,f.tick)&&in!=Input{in.pawn,0,0,false})return false;
        return std::all_of(f.mutations.begin(),f.mutations.end(),[](auto& c){return c.type==Command::Remove||c.type==Command::StaticBox||c.type==Command::DynamicCircle;});
    }
    bool apply(const Frame& f,std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr){
        if(f.revision!=world.rev())return false;
        std::vector<Command> c=f.mutations;
        for(auto& in:f.inputs){c.push_back({Command::Drive,in.pawn,in.targetX,{},{},in.active});c.push_back({Command::Jump,in.pawn,in.jump});}
        if(!world.step(f.tick,c,samples,probes)||!world.capture()){failed=true;return false;}return true;
    }
public:
    Session(World& w,uint64_t e,std::vector<Key> p):world(w),epoch(e),players(std::move(p)){
        std::sort(players.begin(),players.end(),[](auto a,auto b){return a.id<b.id;});
        if(players.empty()||players.size()>8||std::adjacent_find(players.begin(),players.end())!=players.end())throw std::invalid_argument("players");
        for(auto k:players)if(k.epoch!=epoch||!world.valid(k))throw std::invalid_argument("player key");
        if(!world.capture())throw std::runtime_error("initial snapshot");
    }
    bool healthy()const{return !failed&&!sealed&&world.healthy();}
    bool closed()const{return sealed;}
    bool advance(Frame f,std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr){
        if(!healthy()||f.tick!=world.tick()+1)return false;
        std::sort(f.inputs.begin(),f.inputs.end(),[](auto a,auto b){return a.pawn.id<b.pawn.id;});
        if(!valid(f)||!apply(f,samples,probes))return false;
        journal.push_back(std::move(f));while(!journal.empty()&&(journal.size()>maxFrames||journal.front().tick<=world.oldestFrame()))journal.pop_front();return true;
    }
    // Authority-only bounded correction of one recorded player intent. No replay across
    // confirmed frames or expired history, no transport of native snapshots/handles.
    bool correct(uint64_t tick,Input input,std::vector<uint64_t>* replayHashes=nullptr){
        if(!healthy()||tick<=confirmed||tick==0||tick-1<world.oldestFrame()||dormantAt(input.pawn,tick))return false;
        auto it=std::find_if(journal.begin(),journal.end(),[&](auto& f){return f.tick==tick;});if(it==journal.end())return false;
        auto modified=*it;auto in=std::find_if(modified.inputs.begin(),modified.inputs.end(),[&](auto& x){return x.pawn==input.pawn;});if(in==modified.inputs.end())return false;
        *in=input;if(!valid(modified))return false;
        if(!world.restore(tick-1)){failed=true;return false;}
        *it=std::move(modified);
        if(replayHashes)replayHashes->clear();
        for(;it!=journal.end();++it){if(!apply(*it)){failed=true;return false;}if(replayHashes)replayHashes->push_back(world.stateHash());}
        return true;
    }
    std::vector<Event> confirm(uint64_t t){if(sealed||t<confirmed||t>world.tick())throw std::invalid_argument("confirm");auto e=world.confirm(t);confirmed=t;return e;}
    bool retire(uint64_t at,const std::vector<Key>& keys,std::vector<Event>& events){
        if(!healthy()||at!=world.tick()||keys.empty()||keys.size()>=players.size())return false;
        if(admissionPending()&&(keys.size()!=1||keys.front()!=*admittedKey))return false;
        for(auto k:keys)if(std::find(players.begin(),players.end(),k)==players.end())return false;
        if(!world.retirePawns(at,keys,events)){if(!world.healthy())failed=true;return false;}
        std::erase_if(players,[&](auto k){return std::find(keys.begin(),keys.end(),k)!=keys.end();});
        if(admittedKey&&std::find(keys.begin(),keys.end(),*admittedKey)!=keys.end()){admittedKey.reset();activatedAt.reset();}
        confirmed=at;journal.clear();return true;
    }
    bool join(uint64_t at,const PawnAdmission& a,std::vector<Event>& events,const TerrainJoinPermit* permit=nullptr){
        if(!healthy()||admissionPending()||at!=world.tick()||players.size()>=8||a.key.epoch!=epoch||
            std::find(players.begin(),players.end(),a.key)!=players.end())return false;
        if(!world.joinPawn(at,a,events,permit)){if(!world.healthy())failed=true;return false;}
        players.push_back(a.key);std::sort(players.begin(),players.end(),[](auto l,auto r){return l.id<r.id;});
        admittedKey=permit?std::optional<Key>(a.key):std::nullopt;activatedAt.reset();
        confirmed=at;journal.clear();return true;
    }
    const std::vector<Key>& members()const{return players;}
    // An authorized fixture reset seals this session at the last completed
    // common frame. No integration step and no reuse of its command journal.
    bool seal(uint64_t at,std::vector<Event>& events){
        if(!healthy()||at!=world.tick())return false;
        events=confirm(at);
        journal.clear();admittedKey.reset();activatedAt.reset();sealed=true;
        return true;
    }
    uint64_t confirmedTick()const{return confirmed;}
    bool recordedInput(uint64_t t,Key pawn,Input& out)const{for(auto& f:journal)if(f.tick==t)for(auto& i:f.inputs)if(i.pawn==pawn){out=i;return true;}return false;}
    uint64_t tick()const{return world.tick();}
    uint64_t rev()const{return world.rev();}
    uint64_t hash()const{return world.stateHash();}
};
}
