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
    J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
    uint32_t styleVersion()const noexcept override{return 1;}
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
    J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& frame)override{frame=1;return J::Code::Ok;}
    J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
    J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
    J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
namespace V=D::terrain::viewport;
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

int main(){
 for(uint16_t side:{uint16_t(128),uint16_t(256)}){
    const int cm=side==128?10:5;const uint16_t bottom=uint16_t(20/cm),thickness=uint16_t(10/cm),half=uint16_t(120/cm);
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;
    cfg.seed=847;cfg.side=side;cfg.cellCmNumerator=cm;
    const auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    auto active=A::ActiveSet::create(cfg,{{-1,-1},{-1,0},{0,-1},{0,0}},512);CHECK(active);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,bottom,thickness,half);CHECK(chunks.size()==16);
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,chunks,1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);
    D::Key p1{9,1},p2{9,2};
    CHECK(world.capsule(p1,{-85,126},30,86,80)&&world.capsule(p2,{115,126},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto render=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    auto* observed=render.get();
    D::terrain::JointRuntime runtime(std::move(owner),std::move(render),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        J::FixtureLimits{4,16,512,active->cells(),1},*active);
    CHECK(runtime.begin(9,1,{{0,0},1,2}));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.attach(clock));std::vector<D::Event> events;CHECK(runtime.step(clock.nextNative(),events).committed);
    for(int i=0;i<60;++i){runtime.pump();CHECK(runtime.step(clock.nextNative(),events).stepped);}
    auto b1=runtime.bundle()->bound;auto l1=V::layout(b1,bottom,thickness,half);CHECK(l1&&!l1->removed);
    for(size_t i=0;i<12;++i)CHECK(l1->points[i].z==25.);
    auto sample1=[&](double x,double z){return observed->sampleCommitted(b1,x,z);};
    witness(*l1,sample1);
    if(side==256){
        for(size_t i=6;i<12;++i){
            auto low=sample1(l1->points[i].x,22.5),high=sample1(l1->points[i].x,27.5);
            CHECK(low&&high&&low->a==255&&high->a==255);
            CHECK(low->r==high->r&&low->g==high->g&&low->b==high->b);
        }
    }
    // Projected footprint model using measured CP12 880x540 orthographic
    // scale, not a native pixel receipt. Nearest sample from actual upload.
    auto projected=[&](const V::Layout& l,auto sample){
        V::Plan p;p.width=880;p.height=540;
        const double scale=540./2680.;
        for(size_t i=0;i<15;++i)p.points[i]={int(std::lround(440+l.points[i].x*scale)),int(std::lround(270+(440-l.points[i].z)*scale))};
        CHECK(V::valid(p));
        std::vector<V::Rgb> pixels(size_t(p.width)*p.height);
        for(size_t i=0;i<15;++i){auto q=p.points[i];
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                const auto t=sample((q.x+dx+.5-440)/scale,440-(q.y+dy+.5-270)/scale);
                if(t&&t->a)pixels[size_t(q.y+dy)*p.width+q.x+dx]={t->r,t->g,t->b};
            }
        }
        auto proof=V::validateStyledPixels(p,l,pixels,sample);
        for(size_t i=0;i<15;++i){
            auto e=sample(l.points[i].x,l.points[i].z);CHECK(e);
            std::cout<<"PROJECTED side="<<side<<" removed="<<l.removed<<" i="<<i<<" d="<<V::distance(proof.medians[i],{e->r,e->g,e->b})<<'\n';
        }
        CHECK(proof.pass);
        auto wrong=pixels;patch(wrong,p,0,{0,0,0});CHECK(!V::validateStyledPixels(p,l,wrong,sample).pass);
        if(l.removed){auto e=sample(l.points[0].x,l.points[0].z);patch(wrong,p,6,{e->r,e->g,e->b});CHECK(!V::validateStyledPixels(p,l,wrong,sample).pass);}
    };
    projected(*l1,sample1);
    auto decorations=F::visual::showcase::decorations(*b1->finalRoot);CHECK(decorations&&decorations->size()==243);
    J::Request req;req.key={17,1,9,1};req.authorityPlayer=1;req.baseTransaction=1;req.intentTick=clock.tick();
    for(auto k:active->owners())if(k.z==0){
        auto c=b1->finalRoot->chunks().at(k);
        for(uint16_t z=bottom;z<bottom+thickness;++z)
            for(uint16_t x=uint16_t(k.x<0?side-half:0);x<(k.x<0?side:half);++x)
                req.cells.push_back({{k,x,z},c->stamp(),c->at(x,z)});
    }
    CHECK(req.cells.size()==size_t(24)*(10/cm)*(10/cm));
    CHECK(runtime.submit(req).code==J::Code::Pending);task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.step(clock.nextNative(),events).committed);runtime.pump();
    auto b2=runtime.bundle()->bound;auto l2=V::layout(b2,bottom,thickness,half);CHECK(l2&&l2->removed);
    auto sample2=[&](double x,double z){return observed->sampleCommitted(b2,x,z);};
    witness(*l2,sample2);projected(*l2,sample2);
    CHECK(!sample1(l1->points[0].x,25));
    auto after=F::visual::showcase::decorations(*b2->finalRoot);CHECK(after&&after->size()==216);
    auto p=plan();auto old=frame(p,*l2,sample2);patch(old,p,6,{120,130,120});CHECK(!V::validateStyledPixels(p,*l2,old,sample2).pass);
    std::cout<<"SHOWCASE_STYLE_PASS side="<<side<<" tx1_tx2 exact upload and modeled projection\n";
 }
 std::cout<<"PASS "<<checks<<" checks\n";return 0;
}
