// Portable GP-030 core. No UObject, solver, file IO or implicit global origin.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace pwg::field {
struct Key {
    int64_t x=0,z=0;
    friend bool operator==(Key a,Key b){return a.x==b.x&&a.z==b.z;}
    friend bool operator!=(Key a,Key b){return !(a==b);}
    friend bool operator<(Key a,Key b){return a.x<b.x||(a.x==b.x&&a.z<b.z);}
};
inline bool add(int64_t a,int64_t b,int64_t& out){
    if((b>0&&a>INT64_MAX-b)||(b<0&&a<INT64_MIN-b))return false;
    out=a+b;return true;
}
inline std::optional<Key> neighbor(Key k,int dx,int dz){
    Key r;if(!add(k.x,dx,r.x)||!add(k.z,dz,r.z))return {};return r;
}
struct Address {Key chunk;uint16_t x=0,z=0;};
inline bool validSide(uint16_t n){return n>=4&&n<=512&&(n&(n-1))==0;}
inline std::pair<int64_t,uint16_t> split(int64_t cell,uint16_t n){
    // validSide(n) guarantees a power of two. Remove the nonnegative
    // remainder before dividing; this also works at INT64_MIN and at
    // exact negative chunk boundaries in optimized MSVC builds.
    const auto r=uint16_t(uint64_t(cell)&uint64_t(n-1));
    return {(cell-int64_t(r))/n,r};
}
inline std::optional<Address> address(int64_t x,int64_t z,uint16_t n){
    if(!validSide(n))return {};
    auto a=split(x,n),b=split(z,n);
    return Address{{a.first,b.first},a.second,b.second};
}
inline std::optional<Address> offset(Address a,int32_t dx,int32_t dz,uint16_t n){
    if(!validSide(n)||a.x>=n||a.z>=n)return {};
    auto x=split(int64_t(a.x)+dx,n),z=split(int64_t(a.z)+dz,n);Key k;
    if(!add(a.chunk.x,x.first,k.x)||!add(a.chunk.z,z.first,k.z))return {};
    return Address{k,x.second,z.second};
}
// Convert ONLY a bounded local difference. Never multiply a global chunk coordinate.
inline std::optional<int64_t> relativeAxis(int64_t chunk,int64_t origin,uint16_t local,
                                           uint16_t side,int32_t radius){
    if(!validSide(side)||local>=side||radius<0)return {};
    if(chunk>=origin){
        uint64_t distance=uint64_t(chunk)-uint64_t(origin);
        if(distance>uint64_t(radius))return {};
        return int64_t(distance)*side+local;
    }
    uint64_t distance=uint64_t(origin)-uint64_t(chunk);
    if(distance>uint64_t(radius))return {};
    return -int64_t(distance)*side+local;
}
using MaterialId=uint16_t;
struct Material {
    MaterialId id=0;
    uint16_t family=0,phase=0;
    uint32_t density=0,resistance=0,traversal=0,reaction=0; // density: kg/m^3
    bool solid=false;
};
inline void hashWord(uint64_t& h,uint64_t value){
    // Stable little-endian FNV-1a, not a cryptographic/network trust primitive.
    for(unsigned i=0;i<8;++i){h^=uint8_t(value>>(8*i));h*=1099511628211ULL;}
}
class Registry {
    std::map<MaterialId,Material> values_;
    uint64_t hash_=14695981039346656037ULL;
public:
    static std::shared_ptr<const Registry> create(std::vector<Material> input){
        auto r=std::shared_ptr<Registry>(new Registry);
        for(auto m:input){
            if(!r->values_.emplace(m.id,m).second)return {};
            if(m.solid&&m.density==0)return {};
        }
        auto air=r->values_.find(0);
        if(air==r->values_.end()||air->second.solid||air->second.density!=0)return {};
        for(const auto& item:r->values_){
            const auto& m=item.second;
            for(uint64_t v:{uint64_t(m.id),uint64_t(m.family),uint64_t(m.phase),
                uint64_t(m.density),uint64_t(m.resistance),uint64_t(m.traversal),
                uint64_t(m.reaction),uint64_t(m.solid)})hashWord(r->hash_,v);
        }
        return r;
    }
    const Material* find(MaterialId id)const{auto i=values_.find(id);return i==values_.end()?nullptr:&i->second;}
    // Canonical sorted read-only registry for J1 content identity.
    const std::map<MaterialId,Material>& materials()const noexcept{return values_;}
    uint64_t hash()const{return hash_;}
};
struct Config {
    uint64_t world=0,generatorVersion=0,generatorHash=0,seed=0;
    uint32_t schema=1,cellCmNumerator=1,cellCmDenominator=1;
    uint16_t side=128;
    bool valid()const{return world!=0&&schema==1&&generatorVersion!=0&&
        validSide(side)&&cellCmNumerator>0&&cellCmDenominator>0;}
};
struct Stamp {
    Key key;uint64_t epoch=0,revision=0;
    friend bool operator==(const Stamp& a,const Stamp& b){return a.key==b.key&&a.epoch==b.epoch&&a.revision==b.revision;}
};
class Chunk {
    Stamp stamp_;uint16_t side_=0;MaterialId uniform_=0;
    std::vector<MaterialId> dense_; // empty means homogeneous, including air
    Chunk()=default;
public:
    static std::shared_ptr<const Chunk> create(Stamp s,uint16_t side,
                  std::vector<MaterialId> cells,const Registry& registry){
        if(!validSide(side)||!s.epoch||!s.revision||cells.size()!=size_t(side)*side)return {};
        for(auto id:cells)if(!registry.find(id))return {};
        auto c=std::shared_ptr<Chunk>(new Chunk);c->stamp_=s;c->side_=side;c->uniform_=cells[0];
        if(!std::all_of(cells.begin(),cells.end(),[&](MaterialId id){return id==cells[0];}))
            c->dense_=std::move(cells);
        return c;
    }
    const Stamp& stamp()const{return stamp_;}
    uint16_t side()const{return side_;}
    MaterialId at(uint16_t x,uint16_t z)const{return dense_.empty()?uniform_:dense_[size_t(z)*side_+x];} // validated local indices
    size_t cellBytes()const{return dense_.empty()?sizeof(uniform_):dense_.size()*sizeof(MaterialId);}
    // Allocated dense capacity, distinct from canonical logical cell bytes.
    size_t allocatedCellBytes()const{return dense_.capacity()*sizeof(MaterialId);}
    std::vector<MaterialId> copyCells()const{
        return dense_.empty()?std::vector<MaterialId>(size_t(side_)*side_,uniform_):dense_;
    }
    uint64_t contentHash()const{
        uint64_t h=14695981039346656037ULL;hashWord(h,side_);
        for(uint16_t z=0;z<side_;++z)for(uint16_t x=0;x<side_;++x)hashWord(h,at(x,z));
        return h; // canonical logical content, independent of uniform/dense representation
    }
};
using Chunks=std::map<Key,std::shared_ptr<const Chunk>>;
// Integer-only CONTROL fixture, not the organic GP-060 generator.
// Depends on address tuple, never generation order or global coordinate multiplication.
inline uint64_t sampleHash(const Config& c,Key k,uint16_t x,uint16_t z){
    uint64_t h=14695981039346656037ULL;
    for(uint64_t v:{c.seed,c.generatorVersion,c.generatorHash,uint64_t(k.x),uint64_t(k.z),uint64_t(x),uint64_t(z)})
        hashWord(h,v);
    h^=h>>30;h*=0xbf58476d1ce4e5b9ULL;h^=h>>27;h*=0x94d049bb133111ebULL;return h^(h>>31);
}
inline std::shared_ptr<const Chunk> controlBase(const Config& c,Stamp s,const Registry& r,MaterialId solid){
    if(!c.valid()||!r.find(solid)||!r.find(solid)->solid)return {};
    std::vector<MaterialId> cells(size_t(c.side)*c.side);
    for(uint16_t z=0;z<c.side;++z)for(uint16_t x=0;x<c.side;++x)
        cells[size_t(z)*c.side+x]=(sampleHash(c,s.key,x,z)&7)==0?solid:0;
    return Chunk::create(s,c.side,std::move(cells),r);
}
} // namespace pwg::field
