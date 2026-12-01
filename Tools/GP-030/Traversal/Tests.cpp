#include "WorldField/Traversal/Query.h"
#include "../F6/Fixture.h"
#include <iostream>
#include <cstdlib>

namespace tr=pwg::field::traversal;
namespace j=pwg::j1;
using namespace pwg::field;
static size_t checks=0;
#define CHECK(expr) do { ++checks; if(!(expr)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#expr<<"\n";std::exit(1);} } while(false)

static tr::Request request(int64_t lo=-15,int64_t hi=15) {
    tr::Request q;
    q.context.fieldEpoch=1;q.context.domainEpoch=9;q.context.tick=1;q.context.job=5;
    q.context.origin=f6::origin();q.context.profile={tr::ProfileSource::J2PilotStandingCapsule,30,86,1};
    q.context.mode=tr::Mode::Grounded;q.context.directionX=1;
    q.ability=tr::Ability::StandingSupport;q.area={lo,hi,0,0};
    q.owners={{0,-1},{-1,-1}};q.expiresAt=4;return q;
}
static constexpr int N=32;
// Analytic field fixture, no copied canonical occupancy index. Uses the F6 material,
// config and origin contracts, with a seam-spanning floor, blocker and distant support.
static bool solidAt(int x,int z,bool cut=false,bool block=true){
    if(cut&&(x==-1||x==0)&&z==-1)return false;
    return (z==-1&&((x>=-N&&x<N)||(x>=68&&x<86)))||(block&&x==4&&z==1);
}
static std::unique_ptr<FieldStore> makeStore(int cm=10,bool block=true,uint64_t epoch=1,
                                             uint64_t world=6){
    auto r=f6::registry();auto cfg=f6::config(N,cm);cfg.world=world;
    Chunks chunks;
    for(int kx=-2;kx<=3;++kx)for(int kz=-2;kz<=1;++kz){
        std::vector<MaterialId> cells(size_t(N)*N);
        for(int z=0;z<N;++z)for(int x=0;x<N;++x)
            cells[size_t(z)*N+x]=solidAt(kx*N+x,kz*N+z,false,block)?7:0;
        Key k{kx,kz};auto c=Chunk::create({k,epoch,1},N,std::move(cells),*r);CHECK(c);
        chunks.emplace(k,std::move(c));
    }
    auto s=FieldStore::create(cfg,r,std::move(chunks));CHECK(s);
    auto p=s->prepare(s->read(),1,1,{},{{-1,-1},{0,-1},{2,-1}});
    CHECK(p.error==PublishError::None);CHECK(s->commit(p.prepared,1)==PublishError::None);return s;
}
// Independent closed-form oracle at 10 cm/cell. A 60cm width centered
// at a cell midpoint intersects x-3..x+3. 172cm height intersects z=0..17.
// This checks a conservative standing rectangle, not capsule swept movement.
static std::vector<int64_t> expected(bool cut,bool blocker,int lo,int hi){
    std::vector<int64_t> out;
    for(int x=lo;x<=hi;++x){
        bool ok=true;
        for(int dx=-3;dx<=3;++dx){
            if(!solidAt(x+dx,-1,cut,blocker))ok=false;
            if(blocker&&x+dx==4)ok=false;
        }
        if(ok)out.push_back(2*x+1);
    }
    return out;
}
static std::vector<int64_t> positions(const tr::Batch& b){
    std::vector<int64_t> v;
    for(const auto& c:b.candidates()){
        CHECK(c.z2==0&&c.key.direction==2);
        auto run=b.root()->resolve(c.feature);CHECK(run&&run->direction==2);
        CHECK(c.key.halo==b.root()->derived(c.key.owner)->dependencies);
        v.push_back(c.x2);
    }
    return v;
}
static size_t at(const tr::Batch& b,int64_t x2){
    for(size_t i=0;i<b.candidates().size();++i)if(b.candidates()[i].x2==x2)return i;
    CHECK(false);return 0;
}
static void failure(const tr::Result& x,tr::Status status){
    CHECK(x.status==status);CHECK(!x.batch);
}
// Contract test double only. Does not manufacture a J1 permit or claim real
// J1 owner acceptance. Exercises exact current-root/descriptor consumer gate.
struct OwnerGate final:j::IFieldOwner {
    j::Root active;bool corrupt=false;mutable size_t calls=0;
    j::Outcome beginInitial(uint64_t,j::Origin,const j::FixtureLimits&)override{return {};}
    j::Outcome submit(const j::Request&)override{return {};}
    j::CandidateResult poll(j::RequestKey)override{return {};}
    j::Code cancel(j::RequestKey)override{return j::Code::Invalid;}
    j::BindResult bind(const j::CommitPermit&,const j::ContentLease&)override{return {};}
    j::SealResult seal(const j::CommitPermit&,const j::BoundLease&,const j::ReadySet&)override{return {};}
    j::Code commit(const j::CommitPermit&,j::FieldCommitToken&)noexcept override{return j::Code::Invalid;}
    void finalizeCommitted(j::FieldCommitToken&)noexcept override{}
    void discard(j::FieldCommitToken&)noexcept override{}
    bool resolveFeature(const j::Root& root,const j::FeatureKey& key,Run& out)const noexcept override{
        ++calls;if(root!=active||!root)return false;
        auto d=root->derived(key.owner);
        if(!d||d->dependencies!=key.halo||d->owner.epoch!=key.fieldEpoch)return false;
        for(const auto& run:d->runs)if(run.a==key.start&&run.direction==key.direction){
            out=run;if(corrupt)++out.ghostAfter.x;return true;
        }
        return false;
    }
};
int main(){
    auto s=makeStore();auto old=s->read();auto q=request();
    auto result=tr::query(old,q);CHECK(result.batch&&result.status==tr::Status::GeometryOnly);
    const auto& batch=*result.batch;
    CHECK(positions(batch)==expected(false,true,-8,7));
    CHECK(at(batch,-1)<batch.candidates().size());CHECK(at(batch,1)<batch.candidates().size());
    CHECK(result.work.owners==2&&result.work.cellReads>0);
    CHECK(result.work.probes<=tr::Budget{}.probes&&result.work.cellReads<=tr::Budget{}.cellReads);
    auto reverse=q;reverse.context.directionX=-1;std::reverse(reverse.owners.begin(),reverse.owners.end());
    auto reversed=tr::query(old,reverse);CHECK(reversed.batch);
    auto want=expected(false,true,-8,7);std::reverse(want.begin(),want.end());
    CHECK(positions(*reversed.batch)==want);
    auto reordered=q;std::reverse(reordered.owners.begin(),reordered.owners.end());
    auto ordered=tr::query(old,reordered);CHECK(ordered.batch&&positions(*ordered.batch)==positions(batch));

    auto blocked=request(3,15);
    auto empty=tr::query(old,blocked);CHECK(empty.batch&&empty.batch->candidates().empty());
    auto clear=makeStore(10,false);auto full=tr::query(clear->read(),q);
    CHECK(full.batch&&positions(*full.batch)==expected(false,false,-8,7));
    auto diag=f6::Spec{};diag.shape=f6::Shape::Diagonal;diag.diagonal=9;
    auto diagonal=f6::makeStore(diag,f6::registry());
    auto dq=request(-5,5);dq.area.minZ2=-2;dq.area.maxZ2=4;dq.owners=f6::owners();
    auto dres=tr::query(diagonal->read(),dq);
    CHECK(dres.batch&&dres.batch->candidates().empty()); // corner contacts cannot support footprint

    for(auto ability:{tr::Ability::Vault,tr::Ability::Mantle,tr::Ability::Hang,tr::Ability::Unknown}){
        auto bad=q;bad.ability=ability;failure(tr::query(old,bad),tr::Status::Unsupported);
    }
    auto bad=q;bad.context.profile.radiusCm=31;failure(tr::query(old,bad),tr::Status::Unsupported);
    bad=q;bad.context.mode=tr::Mode::Unknown;failure(tr::query(old,bad),tr::Status::Unsupported);
    bad=q;bad.context.directionX=0;failure(tr::query(old,bad),tr::Status::Invalid);
    bad=q;bad.context.tick=0;failure(tr::query(old,bad),tr::Status::Invalid);
    bad=q;bad.context.fieldEpoch=2;failure(tr::query(old,bad),tr::Status::MissingHalo);
    bad=q;bad.owners.push_back({1,1});failure(tr::query(old,bad),tr::Status::MissingHalo);
    bad=q;bad.owners.push_back(bad.owners.front());failure(tr::query(old,bad),tr::Status::Invalid);
    bad=q;bad.context.origin.radius=0;failure(tr::query(old,bad),tr::Status::StaleContext);
    bad=q;bad.expiresAt=100;failure(tr::query(old,bad),tr::Status::BudgetExceeded);
    auto tiny=makeStore(1);failure(tr::query(tiny->read(),q),tr::Status::MissingHalo);
    tr::Budget budget;budget.owners=1;failure(tr::query(old,q,budget),tr::Status::BudgetExceeded);
    budget={};budget.runs=1;failure(tr::query(old,q,budget),tr::Status::BudgetExceeded);
    budget={};budget.probes=1;failure(tr::query(old,q,budget),tr::Status::BudgetExceeded);
    budget={};budget.cellReads=1;auto capped=tr::query(old,q,budget);
    failure(capped,tr::Status::BudgetExceeded);CHECK(capped.work.cellReads==1);
    budget={};budget.candidates=1;failure(tr::query(old,q,budget),tr::Status::BudgetExceeded);
    budget={};budget.candidates=2048;failure(tr::query(old,q,budget),tr::Status::Invalid);

    auto left=at(batch,-1),right=at(batch,1);
    auto active=q.context;active.mode=tr::Mode::InAction;
    CHECK(tr::validateStartGeometry(batch,left,old,q.context)==tr::Status::GeometryOnly);
    CHECK(tr::validateInActionGeometry(batch,right,old,active)==tr::Status::GeometryOnly);
    CHECK(tr::validateStartGeometry(batch,1000,old,q.context)==tr::Status::Invalid);
    auto stale=q.context;stale.job++;
    CHECK(tr::validateStartGeometry(batch,left,old,stale)==tr::Status::StaleContext);
    stale=q.context;stale.tick=5;
    CHECK(tr::validateStartGeometry(batch,left,old,stale)==tr::Status::Expired);
    stale=q.context;stale.directionX=-1;
    CHECK(tr::validateStartGeometry(batch,left,old,stale)==tr::Status::StaleContext);
    stale=active;stale.fieldEpoch++;
    CHECK(tr::validateInActionGeometry(batch,left,old,stale)==tr::Status::StaleContext);
    stale=active;stale.domainEpoch++;
    CHECK(tr::validateInActionGeometry(batch,left,old,stale)==tr::Status::StaleContext);
    stale=active;stale.origin.revision++;
    CHECK(tr::validateInActionGeometry(batch,left,old,stale)==tr::Status::StaleContext);
    stale=active;stale.profile.revision++;
    CHECK(tr::validateInActionGeometry(batch,left,old,stale)==tr::Status::StaleContext);
    CHECK(tr::validateInActionGeometry(batch,left,old,q.context)==tr::Status::StaleContext);
    auto different=makeStore(10,true,1,7);
    CHECK(tr::validateInActionGeometry(batch,left,different->read(),active)==tr::Status::StaleContext);
    different=makeStore(11);
    CHECK(tr::validateInActionGeometry(batch,left,different->read(),active)==tr::Status::StaleContext);
    different=makeStore();
    CHECK(tr::validateInActionGeometry(batch,left,different->read(),active)==tr::Status::LostHandle);

    OwnerGate gate;gate.active=old;
    CHECK(tr::validateLive(batch,left,old,q.context,gate,true)==tr::Status::GeometryOnly);
    gate.corrupt=true;CHECK(tr::validateLive(batch,left,old,active,gate,false)==tr::Status::OwnerRejected);
    gate.corrupt=false;
    // Unaffected owner's full halo does not touch either edited chunk.
    auto rq=request(151,151);rq.owners={{2,-1}};
    auto remote=tr::query(old,rq);CHECK(remote.batch&&remote.batch->candidates().size()==1);
    CHECK(tr::validateLive(*remote.batch,0,old,active,gate,false)==tr::Status::GeometryOnly);

    std::vector<Edit> edits{{old->chunks().at({-1,-1})->stamp(),{{N-1,N-1,0}}},
                            {old->chunks().at({0,-1})->stamp(),{{0,N-1,0}}}};
    auto p=s->prepare(old,2,2,edits);CHECK(p.error==PublishError::None);
    auto next=p.prepared.preview();CHECK(next&&s->read()==old);
    auto nextctx=active;nextctx.tick=2;nextctx.job++;
    CHECK(tr::validateLive(batch,left,old,active,gate,false)==tr::Status::GeometryOnly);
    CHECK(tr::validateInActionGeometry(batch,left,next,nextctx)==tr::Status::LostHandle);
    CHECK(tr::validateInActionGeometry(batch,right,next,nextctx)==tr::Status::LostHandle);
    CHECK(tr::validateLive(*remote.batch,0,next,nextctx,gate,false)==tr::Status::OwnerRejected);
    CHECK(s->commit(p.prepared,2)==PublishError::None);gate.active=s->read();
    CHECK(gate.active==next);
    CHECK(old->resolve(batch.candidates()[left].feature)); // retained historical read
    CHECK(!next->resolve(batch.candidates()[left].feature));
    CHECK(tr::validateLive(batch,left,old,active,gate,false)==tr::Status::OwnerRejected);
    CHECK(tr::validateLive(batch,left,next,nextctx,gate,false)==tr::Status::LostHandle);
    CHECK(tr::validateLive(*remote.batch,0,next,nextctx,gate,false)==tr::Status::GeometryOnly);
    auto nextStart=q;nextStart.context.tick=2;nextStart.context.job++;
    CHECK(tr::validateStartGeometry(*remote.batch,0,next,nextStart.context)==tr::Status::StaleContext);
    auto fresh=tr::query(next,nextStart);CHECK(fresh.batch&&positions(*fresh.batch)==expected(true,true,-8,7));
    CHECK(tr::validateInActionGeometry(batch,left,old,nextctx)==tr::Status::GeometryOnly); // historical, not live
    nextctx.tick=8;
    CHECK(tr::validateLive(*remote.batch,0,next,nextctx,gate,false)==tr::Status::GeometryOnly); // expiry only at start

    // F6 independent oracle supplies exact diagonal topology fixture; no broad F6 rerun.
    CHECK(diagonal->read()->transaction()==1);
    std::cout<<"PASS "<<checks<<" GP030-C targeted traversal checks; probes="<<result.work.probes
             <<" cell_reads="<<result.work.cellReads<<" candidates="<<batch.candidates().size()
             <<" owner_gate_calls="<<gate.calls<<"\n";
}
