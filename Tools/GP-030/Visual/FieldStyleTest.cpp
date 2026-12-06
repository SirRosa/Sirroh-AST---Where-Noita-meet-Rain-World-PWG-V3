#include "WorldField/Visual/FieldStyle.h"
#include "WorldField/ActiveSetA.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace pwg::field;
namespace V=pwg::field::visual;
using Pixel=a2::Pixel;
static void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
static bool same(Pixel a,Pixel b){return a.r==b.r&&a.g==b.g&&a.b==b.b&&a.a==b.a;}
using Images=std::map<Key,std::vector<Pixel>>;
static std::shared_ptr<const Registry> registry(){
    return Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
}
static MaterialId sample(int x,int z){
    // Authored test field only, common 10cm grid geometry across profiles.
    const int floor=260+int(50*std::sin(x*.004))+int(30*std::sin(x*.011));
    const int roof=2070+int(100*std::cos(x*.003));
    const bool pillar=x>-210&&x<-70&&z>floor&&z<720;
    const bool shelf=x>250&&x<650&&z>890&&z<1000;
    if(z<floor||z>roof||pillar||shelf)
        return (z<floor-95||z>roof+110)?7:42;
    return 0;
}
static Images draw(const std::shared_ptr<const Snapshot>& root,const a2::ActiveSet& active,a1::Origin origin){
    Images out;auto n=root->config().side;
    for(Key k:active.owners()){
        auto p=a1::render(root,k,origin,root->transaction(),size_t(n)*n,3);
        check(bool(p.value),"render packet");
        auto r=V::styledRaster(*p.value,root,size_t(n)*n);
        check(bool(r.value),"style raster");
        auto original=a2::raster(*p.value,{{7,{48,58,66,255}},{42,{43,91,137,255}}},size_t(n)*n);
        check(bool(original.value),"legacy raster");
        for(size_t i=0;i<r.value->size();++i)
            check((*original.value)[i].a==(*r.value)[i].a,"alpha differs");
        auto again=V::styledRaster(*p.value,root,size_t(n)*n);
        check(bool(again.value),"repeat");
        for(size_t i=0;i<again.value->size();++i)check(same((*again.value)[i],(*r.value)[i]),"nondeterministic");
        auto invalid=*p.value;invalid.channels[0]=65535;
        check(!V::styledRaster(invalid,root,size_t(n)*n).value,"channel tamper accepted");
        invalid=*p.value;++invalid.localX;
        check(!V::styledRaster(invalid,root,size_t(n)*n).value,"local transform tamper accepted");
        check(!V::styledRaster(*p.value,root,size_t(n)*n-1).value,"overbudget accepted");
        out.emplace(k,std::move(*r.value));
    }
    return out;
}
static void save(const Images& imgs,int n,const std::string& path){
    std::ofstream f(path,std::ios::binary);check(bool(f),"open ppm");
    f<<"P6\n"<<2*n<<" "<<2*n<<"\n255\n";
    for(int row=0;row<2*n;++row)for(int col=0;col<2*n;++col){
        Key k{col<n?-1:0,row<n?1:0};
        auto p=imgs.at(k)[size_t(row%n)*n+col%n];
        if(!p.a){
            double u=(col+.5)/(2*n),v=1-(row+.5)/(2*n);
            p=V::backdrop(0,u,v,17);
            for(int layer=1;layer<=2;++layer){auto b=V::backdrop(layer,u,v,17);if(b.a)p=b;}
        }
        f.put(char(p.r));f.put(char(p.g));f.put(char(p.b));
    }
}
static Images run(int n,int cm,const std::string& path){
    Config cfg;cfg.world=1;cfg.generatorVersion=1;cfg.generatorHash=8;cfg.seed=17;
    cfg.side=uint16_t(n);cfg.cellCmNumerator=cm;
    auto reg=registry();check(bool(reg),"registry");
    auto active=a2::ActiveSet::create(cfg,{{-1,0},{-1,1},{0,0},{0,1}},512);
    check(bool(active)&&active->resident().size()==16,"active set");
    Chunks chunks;
    for(Key k:active->resident()){
        std::vector<MaterialId> cells(size_t(n)*n);
        for(int z=0;z<n;++z)for(int x=0;x<n;++x){
            int xx=int(k.x)*1280+(x*cm/10)*10+5;
            int zz=int(k.z)*1280+(z*cm/10)*10+5;
            cells[size_t(z)*n+x]=sample(xx,zz);
        }
        auto ch=Chunk::create({k,1,1},uint16_t(n),std::move(cells),*reg);
        check(bool(ch),"chunk");chunks.emplace(k,ch);
    }
    auto store=FieldStore::create(cfg,reg,std::move(chunks),active->fieldLimits());
    check(bool(store),"store");
    auto initial=store->prepare(store->read(),1,1,{},active->owners());
    check(initial.error==PublishError::None,"derive");
    auto root=initial.prepared.preview();
    check(bool(root),"root");
    check(store->commit(initial.prepared,1)==PublishError::None,"commit1");
    a1::Origin origin{{0,0},1,2};
    auto start=std::chrono::steady_clock::now();
    auto before=draw(root,*active,origin);
    auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    // Draw with an alternate origin; world-space RGB must not move.
    auto rebased=a1::render(root,{-1,0},{{-1,0},2,2},1,size_t(n)*n,3);
    check(bool(rebased.value),"rebase render");
    auto r=V::styledRaster(*rebased.value,root,size_t(n)*n);
    check(bool(r.value),"rebase style");
    for(size_t i=0;i<r.value->size();++i)check(same((*r.value)[i],before.at({-1,0})[i]),"rebase changed art");
    save(before,n,path+"-before.ppm");
    // TX2 straddles the negative seam, removes only occupied cells.
    std::vector<Edit> edits;
    size_t removed=0;
    for(Key k:std::vector<Key>{{-1,0},{0,0}}){
        auto ch=root->chunks().at(k);Edit e{ch->stamp(),{}};
        for(int z=0;z<n;++z)for(int x=0;x<n;++x){
            const int xx=int(k.x)*1280+x*cm+cm/2,zz=z*cm+cm/2;
            if(xx*xx+(zz-260)*(zz-260)<110*110&&ch->at(x,z)){
                e.cells.push_back({uint16_t(x),uint16_t(z),0});++removed;
            }
        }
        check(!e.cells.empty(),"seam edit");edits.push_back(std::move(e));
    }
    auto tx=store->prepare(root,2,2,edits);
    check(tx.error==PublishError::None,"TX2 prepare");
    auto next=tx.prepared.preview();
    auto stale=a1::render(root,{-1,0},origin,1,size_t(n)*n,3);
    check(!V::styledRaster(*stale.value,next,size_t(n)*n).value,"stale root accepted");
    auto after=draw(next,*active,origin);
    size_t delta=0,changedRgb=0;
    for(Key k:active->owners())for(size_t i=0;i<before.at(k).size();++i){
        auto a=before.at(k)[i],b=after.at(k)[i];
        check(!(a.a==0&&b.a!=0),"false positive occupancy");
        if(a.a!=b.a)++delta;
        if(a.a&&b.a&&!same(a,b))++changedRgb;
    }
    check(delta==removed&&changedRgb>0,"destruction occupancy/rim");
    save(after,n,path+"-after.ppm");
    check(store->commit(tx.prepared,2)==PublishError::None,"commit2");
    std::cout<<"profile="<<n<<"/"<<cm<<" owners=4 resident=16 removed="<<removed
             <<" alpha_delta="<<delta<<" rim_rgb_delta="<<changedRgb
             <<" draw_validation_ms="<<ms<<" PASS\n";
    return before;
}
int main(int argc,char** argv){
    try{
        std::string p=argc>1?argv[1]:".";
        auto a=run(128,10,p+"/128");auto b=run(256,5,p+"/256");
        double sum=0;size_t count=0;
        for(auto& kv:a)for(int z=0;z<128;++z)for(int x=0;x<128;++x){
            auto c=kv.second[size_t(z)*128+x];
            int sr=0,sg=0,sb=0;
            for(int dz=0;dz<2;++dz)for(int dx=0;dx<2;++dx){
                auto d=b.at(kv.first)[size_t(2*z+dz)*256+2*x+dx];
                check(c.a==d.a,"matched physical occupancy");sr+=d.r;sg+=d.g;sb+=d.b;
            }
            if(c.a){sum+=std::abs(c.r-sr/4.)+std::abs(c.g-sg/4.)+std::abs(c.b-sb/4.);count+=3;}
        }
        check(count&&sum/count<12.,"physical color consistency");
        std::cout<<"matched_occupancy=PASS mean_abs_RGB="<<sum/count<<" PASS\n";
        std::cout<<"GP031V portable field-derived art PASS\n";
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
