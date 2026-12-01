#include "JointBoundary32.h"
#include <iostream>
using namespace d32;
namespace j=pwg::j1;namespace f=pwg::field;namespace a=f::a1;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t id){return {9,id};}
// Controlled portable owner double uses the actual FieldStore CAS, not A's
// new Lifecycle implementation. It intentionally supports no delayed bind;
// the combined A worker/binding tests are separate, not claimed by this test.
struct Field final:j::IFieldOwner{
    struct Token final:j::FieldCommitToken{Token(Field* o,j::BoundLease b,uint64_t serial):FieldCommitToken(o,b,serial){}};
    std::unique_ptr<f::FieldStore> store;
    f::Prepared prepared;
    j::ContentLease content;
    j::BoundLease bound;
    int commits=0,finals=0,discards=0;
    bool conflict=false,wrongBound=false,failSeal=false;
    explicit Field(std::unique_ptr<f::FieldStore> s):store(std::move(s)){}
    j::ContentLease make(uint64_t tick,uint64_t id,const std::vector<f::Edit>& edits,const std::shared_ptr<const terrain::ActiveBundle>& old={}){
        auto base=store->read();auto r=store->prepare(base,base->transaction()+1,tick,edits,id?std::vector<f::Key>{}:std::vector<f::Key>{{-1,0},{0,0}});
        if(r.error!=f::PublishError::None)return {};
        prepared=std::move(r.prepared);
        auto c=std::make_shared<j::ContentView>();c->base=base;c->unboundPreview=prepared.preview();
        c->id.request={17,1,9,id};c->id.baseTx=base->transaction();c->id.nextTx=c->unboundPreview->transaction();c->id.job=c->id.nextTx;
        c->id.geometryRevision=c->id.nextTx;c->id.origin={{0,0},1,2};c->id.digest[0]=uint8_t(c->id.nextTx);
        for(auto& [key,chunk]:c->unboundPreview->chunks()){
            auto d=c->unboundPreview->derived(key);if(!d)continue;
            c->owners.push_back({key,d->owner,d->dependencies});
            auto gp=a::geometry(c->unboundPreview,key,c->id.origin,c->id.job,128);
            auto rp=a::render(c->unboundPreview,key,c->id.origin,c->id.job,512*1024,65535);
            if(!gp.value||!rp.value)return {};
            c->totalRuns+=gp.value->runs.size();
            c->geometry.push_back(std::move(*gp.value));c->render.push_back(std::move(*rp.value));
        }
        c->totalCells=c->unboundPreview->chunks().size()*size_t(128)*128;
        std::map<f::MaterialId,uint64_t> sink;for(auto& edit:edits){auto ch=base->chunks().at(edit.expected.key);for(auto& cell:edit.cells)++sink[ch->at(cell.x,cell.z)];}
        for(auto& [id,count]:sink)c->sink.push_back({id,count});
        if(old)for(auto& x:old->features){
            auto d=c->unboundPreview->derived(x.feature.owner);
            if(!d||d->dependencies!=x.feature.halo)c->invalidated.push_back(x.feature);
        }
        content=c;return c;
    }
    j::Outcome beginInitial(uint64_t,j::Origin,const j::FixtureLimits&)override{return {};}
    j::Outcome submit(const j::Request&)override{return {};}
    j::CandidateResult poll(j::RequestKey)override{return {j::Code::Ok,content};}
    j::Code cancel(j::RequestKey)override{content.reset();bound.reset();return j::Code::Ok;}
    j::BindResult bind(const j::CommitPermit& p,const j::ContentLease& c)override{
        if(!p.live()||p.oldRoot()!=store->read()||c!=content||c->unboundPreview->tick()!=p.id().activationTick)return {j::Code::Stale,{}};
        auto b=std::make_shared<j::BoundView>();b->id=p.id();b->source=c;b->finalRoot=c->unboundPreview;
        if(wrongBound)++b->id.activationTick;
        bound=b;return {j::Code::Ok,b};
    }
    j::SealResult seal(const j::CommitPermit& p,const j::BoundLease& b,const j::ReadySet& ready)override{
        if(failSeal||!p.live()||bound!=b||ready.bound()!=b||ready.physics().bound!=b||
           ready.render().bound!=b||ready.traversal().bound!=b||ready.physics().colliderCount!=b->source->totalRuns||
           ready.render().ownerCount!=b->source->owners.size()||ready.physics().permitSerial!=p.serial())return {j::Code::NotReady,{}};
        return {j::Code::Ok,std::make_unique<Token>(this,b,p.serial())};
    }
    j::Code commit(const j::CommitPermit& p,j::FieldCommitToken& t)noexcept override{
        if(conflict)return j::Code::Conflict;
        if(t.owner()!=this||!p.live()||t.bound()!=bound||t.permitSerial()!=p.serial())return j::Code::Invalid;
        auto e=store->commit(prepared,p.id().activationTick);if(e!=f::PublishError::None)return j::Code::Conflict;
        ++commits;return j::Code::Ok;
    }
    void finalizeCommitted(j::FieldCommitToken&)noexcept override{++finals;content.reset();bound.reset();}
    void discard(j::FieldCommitToken&)noexcept override{++discards;bound.reset();}
    bool resolveFeature(const j::Root& root,const j::FeatureKey& k,f::Run& out)const noexcept override{
        if(root!=store->read())return false;
        auto d=root->derived(k.owner);if(!d||d->dependencies!=k.halo)return false;
        for(auto& x:d->runs)if(x.a==k.start&&x.direction==k.direction){out=x;return true;}return false;
    }
};
struct Render final:j::IRenderOwner{
    struct Token final:j::RenderToken{Token(Render* o,j::ContentLease c):RenderToken(o,c){}};
    j::RenderObservation visible;int published=0,discarded=0;
    bool pending=false,badReceipt=false,failPublish=false,resourcesOnly=false;
    j::RenderStageResult stage(const j::ContentLease& c)override{return {j::Code::Ok,std::make_unique<Token>(this,c)};}
    j::Code pollReady(j::RenderToken&)override{return pending?j::Code::Pending:j::Code::Ok;}
    j::RenderSealResult seal(j::RenderToken& t,const j::CommitPermit& p,const j::BoundLease& b)override{
        if(t.source()!=b->source||!p.live())return {};
        return {j::Code::Ok,{b,1,p.serial(),b->source->owners.size()+(badReceipt?1:0),resourcesOnly?j::RenderEvidence::ResourcesReady:j::RenderEvidence::PortableMock}};
    }
    bool publishCommitted(j::RenderToken&,const j::BoundLease& b)noexcept override{
        if(failPublish)return false;
        ++published;visible={j::Code::Ok,b->id,resourcesOnly?j::RenderEvidence::ResourcesReady:j::RenderEvidence::PortableMock,1,0};return true;
    }
    void discard(j::RenderToken&)noexcept override{++discarded;}
    j::RenderObservation observeCommitted()const noexcept override{return visible;}
    j::Code pollRetirement()override{return j::Code::Ok;}
};
static std::unique_ptr<f::FieldStore> field(){
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{1,1,1,1000,1,0,0,true}});
    if(!reg)return {};
    f::Chunks chunks;for(int z=-1;z<=1;++z)for(int x=-2;x<=1;++x){
        f::Key c{x,z};std::vector<f::MaterialId> cells(128*128);
        if(z==0&&(x==-1||x==0))for(int i=0;i<128;++i)cells[i]=1;
        auto chunk=f::Chunk::create({c,1,1},128,std::move(cells),*reg);if(!chunk)return {};
        chunks.emplace(c,chunk);
    }return f::FieldStore::create(cfg,reg,std::move(chunks));
}
static std::vector<f::Edit> cut(const j::Root& root){
    f::Edit l{root->chunks().at({-1,0})->stamp(),{}},r{root->chunks().at({0,0})->stamp(),{}};
    for(uint16_t i=108;i<128;++i)l.cells.push_back({i,0,0});
    for(uint16_t i=0;i<20;++i)r.cells.push_back({i,0,0});
    return {l,r};
}
struct Fixture{
    Field f;Render r;World w;Session* s=nullptr;Coordinator* c=nullptr;terrain::JointBoundary* b=nullptr;
    std::vector<Event> ev;
    Fixture():f(field()),w(9,4,8*1024*1024,61){
        if(!f.store||!w.capsule(k(1),{0,130},30,80,80)||!w.capsule(k(2),{400,130},30,80,80)||!w.setPawn(k(1))||!w.setPawn(k(2)))throw std::runtime_error("fixture");
        s=new Session(w,9,{k(1),k(2)});c=new Coordinator(*s,9,500);b=new terrain::JointBoundary(*c,f,r,f.store->read());
    }
    ~Fixture(){delete b;delete c;delete s;}
    terrain::JointStep step(j::ContentLease lease={},j::RenderToken* token=nullptr,bool fail=false){return b->step(c->nextNative(),lease,token,ev,nullptr,nullptr,fail);}
    bool initial(){auto p=f.make(1,0,{});auto t=r.stage(p);return step(p,t.token.get()).committed;}
};
int main(){
    Fixture x;
    check("data-only root not playable",!x.b->activeForGameplay()&&!x.step().stepped&&x.w.tick()==0);
    check("initial activation tick1 and exactly one native step",x.initial()&&x.w.tick()==1&&x.c->nextNative()==501&&x.f.commits==1&&x.f.finals==1&&x.r.published==1);
    auto old=x.b->activeForGameplay();if(!old)return 1;
    check("real collider/field/render bound to same activation",old->bound->finalRoot==x.f.store->read()&&old->bound->id.activationTick==1&&old->keys.size()==6&&x.b->geometryStamp()->activationTick==1);
    for(int i=0;i<59;++i)if(!x.step().stepped)return 1;
    auto pose=x.w.pose(k(1)),peer=x.w.pose(k(2));auto g=x.w.ground(k(1));
    check("actual seam support",g.support.id&&std::abs(pose.p.z-90)<2&&std::abs(peer.p.z-90)<2);
    auto feature=std::find_if(old->features.begin(),old->features.end(),[&](auto& y){return y.key==g.support;});
    if(feature==old->features.end())return 1;
    check("actual support resolves through exact active feature",x.b->support(feature->feature,old)==g.support);
    auto root=x.f.store->read();auto at=x.w.tick();
    auto p=x.f.make(at+1,1,cut(root),old);auto token=x.r.stage(p);
    x.r.pending=true;
    check("pending renderer keeps old field and steps once",x.step(p,token.token.get()).stepped&&x.w.tick()==at+1&&x.f.store->read()==root&&x.b->activeForGameplay()==old&&x.f.commits==1);
    x.r.pending=false;
    // Controlled owner double cannot rebind tick; stale attempt must fail cleanly.
    auto stale=x.step(p,token.token.get());
    check("stale activation rejected without publication",stale.stepped&&!stale.committed&&x.f.store->read()==root&&x.r.discarded==1);
    at=x.w.tick();
    // Compare against a healthy old-geometry step in equivalent snapshot
    // using existing journal replay; verify no key/revision changes.
    p=x.f.make(at+1,1,cut(root),old);token=x.r.stage(p);
    auto rev=x.w.rev(),high=x.w.highWater();auto calls=x.f.commits;
    auto failStep=x.step(p,token.token.get(),true);
    bool live=true;for(auto id:old->keys)live&=x.w.bindingValid(id);
    check("actual staged removal failure rolls back bindings and allocator",failStep.stepped&&!failStep.committed&&x.w.rev()==rev&&x.w.highWater()==high&&live&&x.f.store->read()==root&&x.f.commits==calls&&x.b->activeForGameplay()==old);
    at=x.w.tick();p=x.f.make(at+1,1,cut(root),old);token=x.r.stage(p);x.r.badReceipt=true;
    check("incomplete render receipt refused before CAS",x.step(p,token.token.get()).stepped&&x.f.commits==calls&&x.w.rev()==rev&&x.r.published==1);
    x.r.badReceipt=false;
    at=x.w.tick();p=x.f.make(at+1,1,cut(root),old);token=x.r.stage(p);x.f.failSeal=true;
    check("field seal failure rolls back actual staged native topology",x.step(p,token.token.get()).stepped&&x.w.highWater()==high&&x.w.rev()==rev&&x.f.store->read()==root&&x.f.commits==calls);
    x.f.failSeal=false;
    at=x.w.tick();p=x.f.make(at+1,1,cut(root),old);token=x.r.stage(p);
    check("queued peer command preserved",x.c->submit(x.c->nextNative(),{k(2),0,0,false})==SubmitResult::Accepted);
    auto committed=x.step(p,token.token.get());auto next=x.b->activeForGameplay();
    check("one actual CAS and one native output tick",committed.committed&&committed.stepped&&x.w.tick()==at+1&&x.f.commits==calls+1&&x.f.finals==x.f.commits&&x.r.published==2);
    check("old support lease rejected and geometry identity updated",next&&next!=old&&!x.b->support(feature->feature,old)&&x.b->geometryStamp()->transaction==2&&x.b->geometryStamp()->activationTick==at+1);
    check("old terrain IDs retired and monotonic new allocator",std::none_of(old->keys.begin(),old->keys.end(),[&](auto k){return x.w.valid(k);})&&x.w.highWater()>high);
    check("confirmed terrain history barrier and queued input consumed",x.s->confirmedTick()==at&&!x.w.restore(at-1)&&!x.c->lastUsed()[1].missing);
    std::vector<uint64_t> hashes;for(int i=0;i<20;++i){if(!x.step().stepped)return 1;hashes.push_back(x.w.stateHash());}
    check("real physical fall and unaffected peer",pose.p.z-x.w.pose(k(1)).p.z>30&&std::abs(x.w.pose(k(2)).p.z-peer.p.z)<2);
    std::vector<uint64_t> replay;
    check("actual same-world replay after geometry barrier",x.s->correct(at+2,{k(1),0,0,false},&replay)&&replay==hashes);
    Fixture y;if(!y.initial())return 1;
    auto yo=y.b->committed();auto yr=y.f.store->read();auto yp=y.f.make(2,1,cut(yr),yo);auto yt=y.r.stage(yp);auto yh=y.w.highWater();y.f.conflict=true;
    auto conflict=y.step(yp,yt.token.get());
    check("CAS conflict stops domain after rollback, no old tick falsely advanced",conflict.code==j::Code::Poisoned&&!conflict.stepped&&!conflict.committed&&y.w.tick()==1&&y.w.highWater()==yh&&y.f.store->read()==yr&&y.f.commits==1);
    Fixture z;if(!z.initial())return 1;
    auto zp=z.f.make(2,1,cut(z.f.store->read()),z.b->committed());auto zt=z.r.stage(zp);z.r.failPublish=true;
    auto fatal=z.step(zp,zt.token.get());
    check("post-CAS render failure reports irreversible commit and stops",fatal.code==j::Code::Poisoned&&fatal.committed&&!fatal.stepped&&!z.b->activeForGameplay()&&z.f.store->read()==zp->unboundPreview&&z.f.commits==2&&z.r.discarded==0);
    Fixture q;q.r.resourcesOnly=true;
    check("resource ready is not displayed frame",q.initial()&&q.b->committed()&&!q.b->activeForGameplay());
    q.r.visible.evidence=j::RenderEvidence::DisplayedFrame;q.r.visible.displayedFrame=2;
    check("explicit displayed identity unlocks interaction",bool(q.b->activeForGameplay()));
    std::cout<<"J1_BOUNDARY_RESULT "<<total-fail<<"/"<<total<<" PASS\n";return fail?1:0;
}
