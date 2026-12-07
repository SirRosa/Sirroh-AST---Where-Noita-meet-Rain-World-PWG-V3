// Independent read-only verifier for CP14 native fresh catch fixture.
#include "WorldField/Persistence/F5Journal.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include "WorldField/Visual/SceneMode.h"
#include <iostream>
#include <iomanip>
#include <set>
#include <charconv>
namespace F=pwg::field;namespace A=F::a2;namespace Q=A::f5;namespace W=Q::W;
#define CHECK(x) do{if(!(x)){std::cerr<<"DENIED line "<<__LINE__<<" "<<#x<<"\n";return 2;}}while(false)
static bool physical(const Q::fs::path& p){
    auto a=::GetFileAttributesW(p.c_str());
    return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
static std::optional<Q::Bytes> read(const Q::fs::path& p,size_t limit){
    std::error_code ec;
    if(!Q::P::SafePhysical(p,physical)||!Q::fs::is_regular_file(p,ec)||ec)return {};
    const auto n=Q::fs::file_size(p,ec);
    if(ec||!n||n>limit)return {};
    Q::Bytes bytes(static_cast<size_t>(n));std::ifstream in(p,std::ios::binary);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(n))||
       in.peek()!=std::char_traits<char>::eof()||in.bad())return {};
    return bytes;
}
static std::optional<uint64_t> number(std::string_view s){
    uint64_t n=0;auto r=std::from_chars(s.data(),s.data()+s.size(),n);
    return r.ec==std::errc{}&&r.ptr==s.data()+s.size()?std::optional<uint64_t>(n):std::nullopt;
}
static std::optional<Q::Digest> digest(std::string_view s){
    if(s.size()!=64)return {};
    Q::Digest d{};
    for(size_t n=0;n<32;++n){unsigned v=0;auto p=s.data()+2*n;auto r=std::from_chars(p,p+2,v,16);
        if(r.ec!=std::errc{}||r.ptr!=p+2||v>255)return {};d[n]=uint8_t(v);}
    return d;
}
int main(int argc,char** argv){
    // Evidence only: dir, trusted side/effective seed/epoch/world, exact first
    // actual native frame, independently retained text with WITNESS lines.
    CHECK(argc==10);
    const std::string mode=argv[8];const auto txCount=number(argv[9]);
    CHECK((mode=="catch"||mode=="showcase")&&txCount&&(*txCount==1||*txCount==2));
    auto side=number(argv[2]),seed=number(argv[3]),epoch=number(argv[4]),world=number(argv[5]),first=number(argv[6]);
    CHECK(side&&(*side==128||*side==256)&&seed&&*seed<=UINT32_MAX&&epoch&&*epoch&&world&&*world&&first&&*first<INT32_MAX);
    const auto dir=Q::fs::absolute(argv[1]).lexically_normal();
    CHECK(Q::P::SafePhysical(dir,physical)&&Q::fs::is_directory(dir));
    auto evidence=read(Q::fs::absolute(argv[7]).lexically_normal(),4096);CHECK(evidence);
    std::istringstream input(std::string(evidence->begin(),evidence->end()));
    std::array<Q::Receipt,2> expected{};
    for(size_t i=0;i<*txCount;++i){
        std::string tag,r,h;CHECK(bool(input>>tag>>expected[i].tx>>r>>h>>expected[i].ledger[0]>>expected[i].ledger[1]));
        auto rec=digest(r),root=digest(h);CHECK(tag=="WITNESS"&&expected[i].tx==i+1&&rec&&root);
        expected[i].record=*rec;expected[i].root=*root;
    }
    std::string extra;CHECK(!(input>>extra));
    W::Identity id;id.config.world=*world;id.config.generatorVersion=1;id.config.generatorHash=mode=="showcase"?F::visual::ShowcaseGeneratorHash:0x4a314632;
    id.config.seed=*seed;id.fieldEpoch=*epoch;id.domainEpoch=*epoch;id.origin={{0,0},1,2};
    id.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    auto active=A::scaledfixture::SelectFixture(id.config,uint16_t(*side));CHECK(active);id.active=*active;
    const auto scale=uint16_t(10/id.config.cellCmNumerator);
    auto chunks=mode=="showcase"?F::visual::showcase::chunks(id.config,*id.registry,*epoch,id.active,uint16_t(2*scale),scale,uint16_t(12*scale)):
        A::j1prep::fixture(id.config,*id.registry,*epoch,uint16_t(2*scale),scale,7,42,id.active);
    CHECK(chunks.size()==16);
    if(mode=="catch")for(int x=-2;x<=1;++x){
        F::Key k{x,0};auto it=chunks.find(k);CHECK(it!=chunks.end()&&it->second);
        const auto& old=*it->second;std::vector<F::MaterialId> cells(size_t(*side)*size_t(*side));
        for(uint16_t z=0;z<*side;++z)for(uint16_t i=0;i<*side;++i)cells[size_t(z)*size_t(*side)+i]=old.at(i,z);
        for(uint16_t z=0;z<scale;++z)for(uint16_t i=0;i<*side;++i){
            CHECK(cells[size_t(z)*size_t(*side)+i]==0&&cells[size_t(z+scale)*size_t(*side)+i]==0);
            cells[size_t(z)*size_t(*side)+i]=x<0?7:42;
        }
        it->second=F::Chunk::create(old.stamp(),uint16_t(*side),std::move(cells),*id.registry);CHECK(it->second);
    }
    auto store=F::FieldStore::create(id.config,id.registry,std::move(chunks),id.active.fieldLimits());CHECK(store);
    auto prior=store->read();CHECK(prior&&W::validPrior(*prior,id));
    // No writer lock acquired, no Journal::recover/repair, no file creation.
    // Exact fresh terminal record set, independent ACK witness both tx.
    std::set<std::string> files{".writer.lock"};
    for(size_t n=1;n<=*txCount;++n)for(auto ext:{".record",".commit",".manifest"})files.insert(std::to_string(n)+ext);
    for(const auto& item:Q::fs::directory_iterator(dir)){
        CHECK(Q::P::SafePhysical(item.path(),physical)&&item.is_regular_file());
        CHECK(files.erase(item.path().filename().string())==1);
        if(item.path().filename()==".writer.lock")CHECK(item.file_size()==0);
    }
    CHECK(files.empty());
    Q::Ledger ledger{};uint64_t lastRequest=0;
    for(size_t i=0;i<*txCount;++i){
        auto prefix=std::to_string(i+1);
        auto bytes=read(dir/(prefix+".record"),Q::MaxRecord);CHECK(bytes);
        auto e=Q::decode(*bytes,id,prior);CHECK(e&&e->bound&&e->bound->finalRoot);
        const auto& b=*e->bound;CHECK(b.id.content.baseTx==i&&b.id.content.nextTx==i+1);
        CHECK(b.id.nativeOutputFrame>=0&&uint64_t(b.id.nativeOutputFrame)==*first+b.id.completedDomainTick);
        CHECK(i?b.id.content.request.id>lastRequest:b.id.content.request.id==0);
        lastRequest=b.id.content.request.id;
        for(size_t n=0;n<2;++n){CHECK(e->removed[n]<=UINT64_MAX-ledger[n]);ledger[n]+=e->removed[n];}
        CHECK((i?ledger==Q::Ledger{12ull*scale*scale,12ull*scale*scale}:ledger==Q::Ledger{}));
        auto commit=read(dir/(prefix+".commit"),Q::MarkerBytes);
        auto manifest=read(dir/(prefix+".manifest"),Q::MarkerBytes);
        CHECK(commit&&manifest&&Q::equal(*commit,Q::marker(Q::CommitMagic,i+1,*e,ledger))&&Q::equal(*manifest,Q::marker(Q::ManifestMagic,i+1,*e,ledger)));
        CHECK(expected[i]==(Q::Receipt{uint64_t(i+1),e->recordHash,W::rootHash(*b.finalRoot),ledger}));
        prior=b.finalRoot;
        std::cout<<"VERIFIED_ACK tx="<<i+1<<" tick="<<b.id.activationTick<<" native="<<b.id.nativeOutputFrame<<" ledger7="<<ledger[0]<<" ledger42="<<ledger[1]<<'\n';
    }
    std::cout<<"F5_NATIVE_JOURNAL_VERIFIED side="<<*side<<" mode="<<mode<<" exact_tx="<<*txCount<<" read_only=1\n";return 0;
}
