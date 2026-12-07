#include <iomanip>
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "Physics2D/GP020Terrain/F5FreshStart32.h"
#include "Physics2D/GP020Terrain/J3ReplicaDomain32.h"
#include <fstream>
#include "WorldField/Visual/ShowcaseField.h"
#include "NativeStandingSupport32.h"
#include "WorldField/Visual/PreparedStyleA.h"
#include "Physics2D/GP020Terrain/J3RemovalAuthority32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J3ReplicaOwnerA.h"
#include <iostream>
#include <thread>
#include <cstdlib>
namespace F=pwg::field;namespace A=F::a2;namespace P=A::j1prep;
namespace J=pwg::j1;namespace D=d32;namespace T=F::traversal32;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<"\n";std::exit(1);}}while(false)
struct Batch:A::J1RenderOwner::Batch{std::shared_ptr<F::visual::PreparedStyle> style;};
struct Backend:A::J1RenderOwner::Backend {
    using R=A::J1RenderOwner;
    uint32_t version=1;
    uint64_t submittedFrame=0;
    J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::ResourcesReady;}
    uint32_t styleVersion()const noexcept override{return version;}
    R::Build buildHidden(const J::ContentLease& content)override{
        auto batch=std::make_unique<::Batch>();
        batch->style=std::make_shared<F::visual::PreparedStyle>(content);
        CHECK(!batch->style->done()&&!batch->style->pixels());
        std::thread worker([prep=batch->style]{prep->compute();});worker.join();
        CHECK(batch->style->done()&&batch->style->pixels()&&batch->style->cpuBytes()<=1024*1024);
        return {J::Code::Ok,std::move(batch)};
    }
    std::optional<J::RenderTexel> sample(const R::Batch& b,double x,double z)const noexcept override{
        return static_cast<const ::Batch&>(b).style->sample(x,z);
    }
    J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
    J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& frame)override{frame=++submittedFrame;return J::Code::Ok;}
    J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
    J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
    J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
namespace V=D::terrain::viewport;
namespace Q=A::f5;
static bool policy(const Q::fs::path& p){
    auto a=::GetFileAttributesW(p.c_str());
    if(a==INVALID_FILE_ATTRIBUTES){auto e=::GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
    return !(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
static std::string hex(const Q::Digest& d){
    std::ostringstream s;for(auto b:d)s<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(b);return s.str();
}
static V::Plan plan(){
    V::Plan p;p.width=120;p.height=100;
    for(size_t i=0;i<15;++i)p.points[i]={10+int(i%5)*24,12+int(i/5)*32};
    return p;
}
static void patch(std::vector<V::Rgb>& image,const V::Plan& p,size_t i,V::Rgb color){
    auto q=p.points[i];
    for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)image[size_t(q.y+y)*p.width+q.x+x]=color;
}
template<class Sample>
static std::vector<V::Rgb> frame(const V::Plan& p,const V::Layout& l,Sample sample){
    std::vector<V::Rgb> image(size_t(p.width)*p.height,{0,0,0});
    for(size_t i=0;i<15;++i){
        auto t=sample(l.points[i].x,l.points[i].z);CHECK(t);
        if(t->a)patch(image,p,i,{t->r,t->g,t->b});
    }
    return image;
}
template<class Sample>
static void witness(const V::Layout& l,Sample sample){
    auto p=plan();CHECK(V::valid(p));auto pixels=frame(p,l,sample);
    CHECK(V::validateStyledPixels(p,l,pixels,sample).pass);
    auto wrong=pixels;patch(wrong,p,0,{255,255,255});
    CHECK(!V::validateStyledPixels(p,l,wrong,sample).pass);
    wrong=pixels;patch(wrong,p,12,{255,255,255});
    CHECK(!V::validateStyledPixels(p,l,wrong,sample).pass);
    wrong=pixels;patch(wrong,p,0,{0,0,0});
    CHECK(!V::validateStyledPixels(p,l,wrong,sample).pass);
    CHECK(!V::validateStyledPixels(p,l,pixels,[&](double x,double z)->std::optional<J::RenderTexel>{
        auto t=sample(x,z);if(t)t->a=uint8_t(255-t->a);return t;
    }).pass);
    CHECK(!V::validateStyledPixels(p,l,pixels,[](double,double)->std::optional<J::RenderTexel>{return {};}).pass);
    if(l.removed){
        wrong=pixels;auto v=sample(l.points[0].x,l.points[0].z);CHECK(v);patch(wrong,p,6,{v->r,v->g,v->b});
        CHECK(!V::validateStyledPixels(p,l,wrong,sample).pass);
    }
}


int main(int argc,char** argv){
    CHECK(argc==3);
 for(uint16_t side:{uint16_t(256),uint16_t(128)}){
    const int cm=side==128?10:5;const uint16_t bottom=uint16_t(20/cm),thickness=uint16_t(10/cm),half=uint16_t(120/cm);
    const uint32_t version=side==256?2:1;
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;
    cfg.seed=847;cfg.side=side;cfg.cellCmNumerator=cm;
    const auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    auto active=A::ActiveSet::create(cfg,{{-1,-1},{-1,0},{0,-1},{0,0}},512);CHECK(active);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,bottom,thickness,half);CHECK(chunks.size()==16);
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,chunks,1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},false,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(1);
    D::Key p1{1,1},p2{1,2};
    CHECK(world.capsule(p1,{-85,126},30,86,80)&&world.capsule(p2,{115,126},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,1,{p1,p2});
    const auto reserved=D::terrain::f5start::reserve(17003);CHECK(reserved);
    D::Coordinator clock(session,1,*reserved);
    A::j3wire::Identity identity{cfg,reg,1,1,{{0,0},1,2},*active};
    auto dir=Q::fs::absolute(argv[2])/std::to_string(side);
    CHECK(Q::fs::create_directory(dir));
    Q::AsyncCommitGate durable(dir,policy,identity,initial,90,std::chrono::milliseconds(180));
    CHECK(durable.startNew(PWGv3Persistence::Access::ServerInternal,initial)==Q::Status::Ok);
    auto hb=std::make_unique<Backend>();auto* hostBackend=hb.get();hb->version=version;
    auto render=std::make_unique<A::J1RenderOwner>(std::move(hb),*active);
    auto* observed=render.get();
    D::terrain::JointRuntime runtime(std::move(owner),std::move(render),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        J::FixtureLimits{4,16,512,active->cells(),1},*active,&durable);
    namespace N=D::terrain::j3;
    auto cb=std::make_unique<Backend>();auto* clientBackend=cb.get();cb->version=version;
    auto cr=std::make_unique<A::J1RenderOwner>(std::move(cb),*active);auto* clientObserved=cr.get();
    N::ClientReplica client(1,std::move(cr),false,true,{},D::wire::Profile::Legacy,D::wire::Profile::Legacy,*active);
    N::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    CHECK(runtime.begin(1,1,identity.origin));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.attach(clock));std::vector<D::Event> events;
    auto pump=[&](){auto c=runtime.pump();CHECK(c==J::Code::Ok||c==J::Code::Pending||c==J::Code::NotReady);};
    for(int i=17003;i<*reserved;++i){
        CHECK(D::terrain::f5start::atBoundary(i,clock.nextNative(),clock.tick(),true,runtime.initialStepReady())==D::terrain::f5start::Decision::Wait);
        pump();std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    CHECK(runtime.initialStepReady()&&clock.tick()==0);
    CHECK(runtime.step(clock.nextNative(),events).committed);
    CHECK(!runtime.bundle()&&!runtime.interactive()&&!durable.publishedReceipt({}));
    auto finishDurable=[&](){
        const auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        while(durable.publicationPending()){
            CHECK(std::chrono::steady_clock::now()<limit);
            pump();if(durable.publicationPending()){
                CHECK(!runtime.interactive()&&!runtime.bundle());
                CHECK(runtime.step(clock.nextNative(),events).stepped);
                std::this_thread::sleep_for(std::chrono::milliseconds(16));
            }
        }
        pump();CHECK(runtime.bundle()&&!runtime.interactive()&&durable.readyForAdmission());
    };
    finishDurable();
    auto packet=[&](){
        D::topology::Registry r;r.bodies={p1,p2};
        for(const auto& u:clock.lastUsed())r.members.push_back({u.input.pawn==p1?uint64_t(1):uint64_t(2),1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
        auto p=runtime.capture(std::move(r),1);CHECK(p);
        auto bytes=D::wire::encode(*p,D::wire::Profile::Legacy,runtime.transportProfile());CHECK(bytes);
        return *bytes;
    };
    uint64_t hs=0,cs=0;
    std::optional<V::Target> oldHost,oldClient;
    auto record=[&](auto& owner,auto& backend,auto& renderer,uint64_t& serial,const std::optional<V::Target>& old,const char* role,uint64_t tx){
        auto t=owner.viewportTarget();CHECK(t&&t->styleVersion==version);
        auto l=V::layout(t->bound,bottom,thickness,half);CHECK(l&&l->removed==(tx==2));
        auto sample=[&](double x,double z){return renderer.sampleCommitted(t->bound,x,z);};
        witness(*l,sample);
        V::Plan p=plan();auto pixels=frame(p,*l,sample);
        if(side==256&&tx==1){
            p.width=880;p.height=540;p.points={{{241,354},{299,354},{358,354},{523,354},{582,354},{640,354},{422,354},{428,354},{434,354},{447,354},{453,354},{459,354},{241,227},{299,227},{640,227}}};
            std::ifstream in(argv[1],std::ios::binary);
            std::string header(15,'\0');in.read(header.data(),15);CHECK(header=="P6\n880 540\n255\n");
            pixels.resize(size_t(p.width)*p.height);static_assert(sizeof(V::Rgb)==3);
            CHECK(bool(in.read(reinterpret_cast<char*>(pixels.data()),pixels.size()*3))&&in.peek()==std::char_traits<char>::eof());
            auto actual=V::captureMedians(p,pixels);
            for(size_t i=0;i<15;++i){
                auto e=sample(l->points[i].x,l->points[i].z);CHECK(e);
                std::cout<<"NATIVE_ARCHIVED_RGB "<<role<<" i="<<i<<" distance="<<V::distance(actual.medians[i],{e->r,e->g,e->b})<<"\n";
            }
            CHECK(V::validateStyledPixels(p,*l,pixels,sample).pass);
        }
        auto send=[&](const V::Target& target,uint64_t id,uint64_t request,uint64_t draw,std::span<const V::Rgb> data){
            return owner.recordViewport(target,id,request,draw,bottom,thickness,half,p,data);
        };
        auto invalid=*t;++invalid.submitted;CHECK(!send(invalid,++serial,t->submitted+1,t->submitted+1,pixels));
        invalid=*t;invalid.bound=std::make_shared<const J::BoundView>(*t->bound);CHECK(!send(invalid,++serial,t->submitted+1,t->submitted+1,pixels));
        invalid=*t;invalid.styleVersion=0;CHECK(!send(invalid,++serial,t->submitted+1,t->submitted+1,pixels));
        CHECK(!send(*t,++serial,t->submitted,t->submitted+1,pixels));
        CHECK(!send(*t,++serial,t->submitted+1,t->submitted,pixels));
        if(old)CHECK(!send(*old,++serial,t->submitted+1,t->submitted+1,pixels));
        auto wrong=pixels;patch(wrong,p,0,{0,0,0});CHECK(!send(*t,++serial,t->submitted+1,t->submitted+1,wrong));
        backend.version=3;auto unsupported=owner.viewportTarget();CHECK(unsupported&&unsupported->styleVersion==3);
        CHECK(!send(*unsupported,++serial,t->submitted+1,t->submitted+1,pixels));
        if(side==128){
            backend.version=2;unsupported=owner.viewportTarget();CHECK(unsupported&&unsupported->styleVersion==2);
            CHECK(!send(*unsupported,++serial,t->submitted+1,t->submitted+1,pixels));
        }
        backend.version=version;
        CHECK(!send(*t,serial,t->submitted+1,t->submitted+1,pixels));
        CHECK(!owner.interactive());
        const bool ok=send(*t,++serial,t->submitted+1,t->submitted+1,pixels);
        std::cout<<"ACTUAL_ENTRYPOINT "<<role<<" side="<<side<<" tx="<<tx<<" version="<<version<<" accepted="<<ok<<std::endl;
        CHECK(ok);
        return *t;
    };
    auto install=[&](uint64_t tx){
        CHECK(!runtime.interactive());
        oldHost=record(runtime,*hostBackend,*observed,hs,oldHost,"host",tx);
        CHECK(runtime.interactive());runtime.pump();
        auto bound=runtime.bundle()->bound;
        auto raw=A::J3FieldCodec::encode(bound,tx==1?A::j3wire::Kind::Snapshot:A::j3wire::Kind::Delta,*active);CHECK(raw);
        auto verified=A::J3FieldCodec::decode(*raw,identity,client.committedRoot(),tx==1);CHECK(verified.value);
        auto bytes=packet();
        CHECK(client.stage(verified.value,bytes,roster)==J::Code::Pending);
        for(int i=0;i<10&&!client.viewportTarget();++i)CHECK(client.pump(roster)==J::Code::Pending||client.viewportTarget());
        CHECK(client.viewportTarget()&&!client.presentationReady()&&!client.interactive());
        oldClient=record(client,*clientBackend,*clientObserved,cs,oldClient,"client",tx);
        CHECK(!client.interactive());
        CHECK(client.pump(roster)==J::Code::Ok&&client.presentationReady()&&!client.interactive());
        CHECK(runtime.step(clock.nextNative(),events).stepped);
        CHECK(client.alignAuthority(packet(),roster)&&client.interactive());
        CHECK(client.committedBound()->id==bound->id);
        auto ack=durable.publishedReceipt(bound);CHECK(ack&&ack->tx==tx);
        CHECK(!durable.publishedReceipt(std::make_shared<const J::BoundView>(*bound)));
        std::cout<<"WITNESS "<<ack->tx<<" "<<hex(ack->record)<<" "<<hex(ack->root)<<" "<<ack->ledger[0]<<" "<<ack->ledger[1]<<std::endl;
    };
    install(1);
    for(int i=0;i<60;++i){runtime.pump();CHECK(runtime.step(clock.nextNative(),events).stepped);}
    auto b1=runtime.bundle()->bound;
    J::Request req;req.key={17,1,1,1};req.authorityPlayer=1;req.baseTransaction=1;req.intentTick=clock.tick();
    for(auto k:active->owners())if(k.z==0){
        auto c=b1->finalRoot->chunks().at(k);
        for(uint16_t z=bottom;z<bottom+thickness;++z)
            for(uint16_t x=uint16_t(k.x<0?side-half:0);x<(k.x<0?side:half);++x)
                req.cells.push_back({{k,x,z},c->stamp(),c->at(x,z)});
    }
    CHECK(runtime.submit(req).code==J::Code::Pending);task.join();CHECK(runtime.pump()==J::Code::Ok);
    const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(15);
    unsigned old=0;
    for(;;){
        CHECK(std::chrono::steady_clock::now()<end);
        pump();auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped);
        if(step.committed)break;
        CHECK(runtime.bundle()&&runtime.bundle()->bound==b1&&durable.publishedReceipt(b1));
        ++old;std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    CHECK(old>=90&&!durable.publishedReceipt(b1));
    CHECK(!runtime.bundle()&&!runtime.interactive());
    finishDurable();
    install(2);
    CHECK(durable.receipt().ledger==Q::Ledger({uint64_t(12*(10/cm)*(10/cm)),uint64_t(12*(10/cm)*(10/cm))}));
    std::cout<<"DURABLE_V_BILATERAL side="<<side<<" old_steps="<<old<<" io_us="<<durable.ioMicros()<<"\n";
    std::cout<<"BILATERAL_ENTRYPOINT_PASS side="<<side<<" tx1_tx2\n";
 }
 std::cout<<"PASS "<<checks<<" checks\n";return 0;
}
