#pragma once
// Engine-independent F1 fixture definitions and transaction policy. C++17.
#include <cstdint>
#include <string>
#include <vector>
#include <optional>

namespace PWGv3Fixture {
enum class Scenario { Control, Climb };
enum class Profile { Neutral, Cave, Ruins };
enum class Status { Ok, Denied, BadRequest, Busy, NotReady, ApplyFailed, RollbackFailed };
inline const char* Name(Scenario s) {
    switch(s) { case Scenario::Control:return "GP010A_Control"; case Scenario::Climb:return "GP010F_Climb"; }
    return "";
}
inline std::optional<Scenario> ParseScenario(const std::string& s) {
    if(s==Name(Scenario::Control)) return Scenario::Control;
    if(s==Name(Scenario::Climb)) return Scenario::Climb;
    return {};
}
struct Request {
    std::int32_t Seed=0;
    Scenario Scene=Scenario::Control;
    // In cm, test metadata only for depth/profile. Start refers to first player.
    int StartX=-960, StartZ=115, Depth=0;
    Profile Biome=Profile::Neutral;
};
inline bool Valid(const Request& r) {
    return *Name(r.Scene) && r.StartX>=-1100 && r.StartX<=800 &&
        r.StartZ>=100 && r.StartZ<=500 && r.Depth>=0 && r.Depth<=10000 &&
        (r.Biome==Profile::Neutral || r.Biome==Profile::Cave || r.Biome==Profile::Ruins);
}
struct Block {
    int X,Z,Width,Height; // center and full extents, Y always 0, depth 240 cm
    bool operator==(const Block& b) const {
        return X==b.X && Z==b.Z && Width==b.Width && Height==b.Height;
    }
};
struct Plan { std::vector<Block> Blocks; std::int32_t Marker=0; };
inline std::uint32_t Mix(std::uint32_t v) {
    v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15;
    v *= 0x846ca68bu; return v ^ (v >> 16);
}
// Additive control geometry, not a generator. Existing A map remains unchanged.
// Seed alters actual block dimensions and positions, independent of global RNG.
inline std::optional<Plan> Build(const Request& r,bool clearancePilot=false) {
    if(!Valid(r)) return {};
    auto h=Mix(static_cast<std::uint32_t>(r.Seed) ^
        (r.Scene==Scenario::Control?0x91e10da5u:0x7c2d01b3u));
    const int dx=static_cast<int>(h%41u)-20;
    const int w=80+static_cast<int>((h>>8)%41u);
    const int height=35+2*static_cast<int>((h>>16)%21u); // odd: integer midpoint below
    Plan p;
    if(r.Scene==Scenario::Control) {
        p.Blocks={{-435+dx,height/2,w,height-1},{140-dx,20,110,40}};
    } else {
        p.Blocks={{-435+dx,35,w,70},{-300,75,95,150},{140-dx,90,110,180},
                  {245,150,90,60}};
    }
    // Explicit isolated RIG clearance witness; not a new default scenario.
    if(clearancePilot){
        if(r.Scene!=Scenario::Control||r.Seed!=0)return {};
        p.Blocks.push_back({-1100,160,100,40}); // bottom 140: crouch fits, standing does not
    }
    // Marker fingerprints the effective geometry, not the UI draft or profile label.
    std::uint32_t m=2166136261u;
    for(const auto& b:p.Blocks) for(int v:{b.X,b.Z,b.Width,b.Height})
        { m^=static_cast<std::uint32_t>(v); m*=16777619u; }
    p.Marker=static_cast<std::int32_t>(m & 0x7fffffffu);
    return p;
}
struct Access { bool Isolated=false, Authority=false, LocalOperator=false; };
inline bool Allowed(const Access& a) { return a.Isolated&&a.Authority&&a.LocalOperator; }
// Used by native adapter. Failed mutation invalidates readiness; never synthesize
// a success on rollback. Hook rollback must restore old geometry/player state;
// adapter must retain an unready retry or require explicit session restart.
class Transaction {
    bool Busy=false, Poisoned=false;
public:
    bool IsBusy() const { return Busy; }
    bool IsPoisoned() const { return Poisoned; }
    template<class Hooks>
    Status Apply(const Access& a,const Request& r,Hooks& h,bool clearancePilot=false) {
        if(!Allowed(a)) return Status::Denied;
        if(Busy) return Status::Busy;
        if(Poisoned) return Status::NotReady;
        auto p=Build(r,clearancePilot); if(!p) return Status::BadRequest;
        struct Guard { bool& B; explicit Guard(bool& b):B(b){B=true;} ~Guard(){B=false;} } guard(Busy);
        if(!h.Preflight(r,*p)) return Status::NotReady;
        if(!h.Begin()) return Status::NotReady;
        if(h.Apply(r,*p) && h.Observe(r,*p) && h.Finalize() && h.Commit(r,*p))
            return Status::Ok;
        // Do not call commit on failed operation; C remains not-ready.
        if(!h.Rollback()) { Poisoned=true; return Status::RollbackFailed; }
        return Status::ApplyFailed;
    }
};
}
