// Eight fixed synthetic 23-part rosters; NOT eight assembled active rigs.
// Actual Box2D filtering and same-world replay, not native Unreal/MP.
#include "Coordinator32.h"
#include <iostream>
using namespace d32;
using PolicyInput=ReviewPairInput<Key>;
using Table=ReviewFixedPairTable<Key>;
static int total=0,failed=0;
static void check(const char* label,bool pass){++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t n){return {9,n};}
static Key member(unsigned g,unsigned i){return k(4+23*g+i);}
static PolicyInput descriptor(){
    PolicyInput p;p.externalSolids={k(1),k(2),k(3)};
    for(unsigned g=0;g<8;++g){
        PolicyInput::Group row;row.id=g+1;row.generation=7;
        for(unsigned i=0;i<23;++i)row.members.push_back(member(g,i));
        for(unsigned i=0;i<23;++i)for(unsigned j=i+1;j<23;++j)
            row.pairs.push_back({member(g,i),member(g,j),i==0&&j==1||i==1&&j==2?PolicyInput::Decision::Suppress:PolicyInput::Decision::Contact});
        p.groups.push_back(row);
    }
    return p;
}
static void tableChecks(){
    auto p=descriptor();std::vector<Table::Bound> bindings;
    for(uint64_t i=1;i<=187;++i)bindings.push_back({k(i),{int32_t(i),0,1},b2DefaultFilter(),i>=4});
    auto t=Table::build(p,bindings);
    check("exact 8x23 identities and 2024 pair decisions fit same native category",t&&t->matches(bindings));
    if(!t)return;
    const auto f=t->reviewFingerprint();
    std::reverse(p.groups.begin(),p.groups.end());std::reverse(bindings.begin(),bindings.end());
    for(auto& g:p.groups){std::reverse(g.members.begin(),g.members.end());std::reverse(g.pairs.begin(),g.pairs.end());}
    auto reordered=Table::build(p,bindings);
    check("stable policy fingerprint independent of input order",reordered&&reordered->reviewFingerprint()==f);
    auto bad=p;bad.groups[0].pairs[0].decision=PolicyInput::Decision::Unknown;check("unknown decision cannot suppress or admit",!Table::build(bad,bindings));
    bad=p;bad.groups[0].pairs.pop_back();check("incomplete matrix refused",!Table::build(bad,bindings));
    bad=p;bad.groups[0].pairs[1]=bad.groups[0].pairs[0];check("duplicate pair refused",!Table::build(bad,bindings));
    bad=p;bad.groups[0].generation=0;check("missing structural generation refused",!Table::build(bad,bindings));
    bad=p;++bad.groups[0].generation;auto newer=Table::build(bad,bindings);
    check("different structural generation changes fingerprint",newer&&newer->reviewFingerprint()!=f);
    auto drift=bindings;drift[0].shape.generation++;check("native incarnation drift detected before step",!t->matches(drift));
    drift=bindings;drift[0].base.maskBits=0;check("external base-mask conflict cannot be overridden",!Table::build(p,drift));
    drift=bindings;drift[1].shape=drift[0].shape;check("native shape alias refused",!Table::build(p,drift));
    auto id=[](Key k){return b2ShapeId{int32_t(k.id),0,1};};
    bool rules=true;
    for(unsigned g=0;g<8;++g)rules&=!Table::callback(id(member(g,0)),id(member(g,1)),t.get())&&
        Table::callback(id(member(g,0)),id(member(g,2)),t.get())&&Table::callback(id(member(g,0)),id(k(1)),t.get());
    for(unsigned g=0;g<7;++g)rules&=Table::callback(id(member(g,0)),id(member(g+1,1)),t.get());
    check("all internal and cross-roster decisions with identical base categories",rules&&!t->faulted());
    check("unknown native generation terminal fault, never silent filter policy",!Table::callback({4,0,2},id(k(1)),t.get())&&t->faulted()&&!t->matches(bindings));
}
static void native(){
    World w(9,4,128*1024*1024,121);
    if(!w.box(k(1),{5000,-20},{10000,20},0)||!w.capsule(k(2),{-600,80.3f},30,80,80)||
       !w.capsule(k(3),{-900,80.3f},30,80,80)||!w.setPawn(k(2))||!w.setPawn(k(3))){check("fixture",false);return;}
    bool created=true;
    for(unsigned g=0;g<8;++g)for(unsigned i=0;i<23;++i){
        float base=float(1600*g),x=base+50*i;
        if(i==1)x=base+12;if(i==2)x=base-12;
        if(i==21&&g>0)x=base-288;if(i==22&&g<7)x=base+1300;
        created&=w.reviewCircle(member(g,i),{x,100},10,4);
    }
    check("184 real native shapes share one default base category",created);
    if(!created)return;
    auto p=descriptor();auto invalid=p;invalid.groups[0].pairs[0].decision=PolicyInput::Decision::Unknown;
    const auto pre=w.stateHash(),high=w.highWater(),rev=w.rev();
    check("cold unknown policy leaves world and owner unmodified",!w.installReviewPolicy(invalid)&&w.reviewPolicyFingerprint()==0&&w.stateHash()==pre&&w.highWater()==high&&w.rev()==rev);
    check("native immutable policy installed",w.installReviewPolicy(p)&&w.reviewPolicyHealthy());
    if(!w.reviewPolicyHealthy())return;
    const auto fingerprint=w.reviewPolicyFingerprint();
    Session s(w,9,{k(2),k(3)});Coordinator clock(s,9,500);std::vector<Event> ev;
    std::array<size_t,8> within{},suppressed{};std::array<size_t,7> across{};std::array<size_t,184> floor{};
    bool good=true;std::vector<uint64_t> hashes;
    for(int i=0;i<60;++i){
        auto n=clock.nextNative();
        if(clock.submit(n,{k(2),0,0,false})!=SubmitResult::Accepted||
           clock.submit(n,{k(3),0,0,false})!=SubmitResult::Accepted||!clock.advance(n,ev)){good=false;break;}
        hashes.push_back(w.stateHash());good&=w.reviewPolicyHealthy()&&w.reviewPolicyFingerprint()==fingerprint;
        for(unsigned g=0;g<8;++g){
            within[g]+=w.pair(member(g,0),member(g,2)).points;
            suppressed[g]+=w.pair(member(g,0),member(g,1)).points+w.pair(member(g,1),member(g,2)).points;
            if(g<7)across[g]+=w.pair(member(g,22),member(g+1,21)).points;
            for(unsigned j=0;j<23;++j)floor[23*g+j]+=w.pair(member(g,j),k(1)).points;
        }
    }
    auto positive=[](auto& v){return std::all_of(v.begin(),v.end(),[](auto x){return x>0;});};
    auto sum=[](auto& v){size_t out=0;for(auto x:v)out+=x;return out;};
    check("60 actual shared clock ticks and policy identity",good&&w.tick()==60&&clock.nextNative()==560);
    check("all eight internal enabled pairs have actual contacts",positive(within));
    check("all sixteen explicit suppressed pairs have zero actual contacts",sum(suppressed)==0);
    check("all seven cross-roster pairs retain actual collisions",positive(across));
    check("all 184 parts retain actual floor contact",positive(floor));
    if(w.tick()!=60)return;
    const auto hash=w.stateHash();std::vector<uint64_t> replay;
    bool ok=s.correct(51,{k(3),0,0,false},&replay)&&replay.size()==10&&
        std::equal(replay.begin(),replay.end(),hashes.begin()+50)&&w.stateHash()==hash;
    check("actual same-world restore and ten replay frames preserve policy and hash",ok&&w.reviewPolicyHealthy()&&w.reviewPolicyFingerprint()==fingerprint);
    check("cannot replace immutable policy after history exists",!w.installReviewPolicy(p)&&w.reviewPolicyHealthy()&&w.stateHash()==hash);
    std::cout<<"SCALED_NATIVE ticks="<<w.tick()<<" internal="<<sum(within)<<" suppressed="<<sum(suppressed)
        <<" cross="<<sum(across)<<" floor="<<sum(floor)<<" replay="<<replay.size()<<" history_bytes="<<w.historyBytes()<<"\n";
}
int main(){tableChecks();native();std::cout<<"SCALED_PAIR_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;}
