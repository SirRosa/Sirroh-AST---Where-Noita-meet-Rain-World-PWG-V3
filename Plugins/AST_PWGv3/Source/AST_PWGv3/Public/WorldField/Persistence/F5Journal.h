#pragma once
// F5 terrain-only bounded WAL, derived from accepted cf72867b donor.
// Journal stores immutable canonical transitions, never a second live FieldStore.
#include "WorldField/J3FieldWireA.h"
#include "WorldField/Persistence/F5CommitContract.h"
#include "Persistence/PWGv3PersistenceCore.h"
#include <cerrno>
#include <fcntl.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#pragma push_macro("near")
#pragma push_macro("far")
#if defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#else
#include <windows.h>
#endif
#pragma pop_macro("far")
#pragma pop_macro("near")
#include <share.h>
#include <io.h>
#include <sys/stat.h>
#else
#include <unistd.h>
#include <sys/file.h>
#include <sys/stat.h>
#endif

namespace pwg::field::a2::f5 {
namespace W=j3wire;
namespace J=pwg::j1;
namespace P=PWGv3Persistence;
namespace fs=std::filesystem;
using Bytes=std::vector<uint8_t>;
using Codec=J3FieldCodec;
inline constexpr uint64_t MaxTransactions=8; // admitted fixed terrain slice; explicit Full, no unsafe eviction
inline constexpr size_t MaxRecord=4*W::MaxMessage+256, MarkerBytes=4+2+8+32+32+16+32;
enum class Status { Ok, Denied, Invalid, Conflict, Duplicate, Full, Corrupt, Io, Interrupted, NotReady };
enum class Fault { None, BeforePrepare, PartialRecord, AfterPrepare, AfterCommit, AfterManifest, FlushError };
using Stop=std::function<void(Fault)>;
inline bool equal(std::span<const uint8_t> a,std::span<const uint8_t> b){
    return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin());
}
inline void seal(W::Writer& w){w.digest(W::hash(w.bytes));}
inline bool sealed(std::span<const uint8_t> b){
    if(b.size()<32)return false;
    const auto h=W::hash(b.first(b.size()-32));
    return equal(h,b.last(32));
}
struct IoMetrics {uint64_t flushMicros=0,renameMicros=0;uint32_t flushes=0,renames=0;};
inline thread_local IoMetrics* CurrentIoMetrics=nullptr;
class MeasureIo final {
    IoMetrics* prior_;
public:
    explicit MeasureIo(IoMetrics& metrics):prior_(CurrentIoMetrics){CurrentIoMetrics=&metrics;}
    ~MeasureIo(){CurrentIoMetrics=prior_;}
    MeasureIo(const MeasureIo&)=delete;MeasureIo& operator=(const MeasureIo&)=delete;
};
inline bool writeFile(const fs::path& p,std::span<const uint8_t> b,bool simulateFlushError=false){
#ifdef _WIN32
    int fd=-1;
    if(::_wsopen_s(&fd,p.c_str(),_O_WRONLY|_O_CREAT|_O_EXCL|_O_BINARY,_SH_DENYRW,_S_IREAD|_S_IWRITE)!=0)return false;
#else
    int fd=::open(p.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
#endif
    if(fd<0)return false;
    size_t off=0;
    while(off<b.size()){
#ifdef _WIN32
        int n=::_write(fd,b.data()+off,static_cast<unsigned>(b.size()-off));
#else
        auto n=::write(fd,b.data()+off,b.size()-off);
#endif
        if(n<0&&errno==EINTR)continue;
        if(n<=0)break;
        off+=static_cast<size_t>(n);
    }
    const auto flushStart=std::chrono::steady_clock::now();
#ifdef _WIN32
    const bool flushed=::_commit(fd)==0;const bool closed=::_close(fd)==0;
#else
    const bool flushed=::fsync(fd)==0;const bool closed=::close(fd)==0;
#endif
    if(CurrentIoMetrics){++CurrentIoMetrics->flushes;CurrentIoMetrics->flushMicros+=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-flushStart).count());}
    return off==b.size()&&flushed&&closed&&!simulateFlushError;
}
inline bool syncDirectory(const fs::path& p){
#ifdef _WIN32
    // MoveFileExW WRITE_THROUGH below; no portable Windows directory fsync.
    (void)p;return true;
#else
    int fd=::open(p.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if(fd<0)return false;
    const bool synced=::fsync(fd)==0;const bool closed=::close(fd)==0;
    return synced&&closed;
#endif
}
inline bool publish(const fs::path& from,const fs::path& to){
    if(!P::IsAbsent(to))return false;
    const auto renameStart=std::chrono::steady_clock::now();
#ifdef _WIN32
    const bool ok=::MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_WRITE_THROUGH)!=0;
#else
    std::error_code ec;fs::rename(from,to,ec);
    const bool ok=!ec&&syncDirectory(to.parent_path());
#endif
    if(CurrentIoMetrics){++CurrentIoMetrics->renames;CurrentIoMetrics->renameMicros+=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-renameStart).count());}
    return ok;
}
struct Envelope {
    J::BoundLease bound;
    Digest recordHash{};
    Ledger removed{};
};
inline std::optional<Bytes> encode(const J::BoundLease& b,const W::Identity& id){
    if(!b||!b->source||!b->source->base||!b->finalRoot||!id.valid())return {};
    const auto& a=b->id;const auto& old=*b->source->base;
    if(!W::validPrior(old,id)||!W::validPrior(*b->finalRoot,id)||!W::validId(a,id,old.tick()))return {};
    auto payload=Codec::encode(b,old.transaction()?W::Kind::Delta:W::Kind::Snapshot,id.active);
    if(!payload)return {};
    W::Writer w;w.u(0x35465750u,4);w.u(1,2);w.u(W::version(id.active),2);
    w.digest(W::identityHash(id.config,*id.registry));w.u(id.fieldEpoch,8);w.u(id.domainEpoch,8);
    w.u(old.transaction(),8);w.u(b->finalRoot->transaction(),8);w.u(b->finalRoot->tick(),8);
    w.digest(W::rootHash(old));w.digest(W::rootHash(*b->finalRoot));
    w.u(payload->size(),4);w.bytes.insert(w.bytes.end(),payload->begin(),payload->end());seal(w);
    return std::move(w.bytes);
}
inline std::optional<Envelope> decode(std::span<const uint8_t> b,const W::Identity& id,const J::Root& old){
    if(!old||!id.valid()||b.size()>W::messageLimit(id.active)+256||!sealed(b))return {};
    W::Reader r{b.first(b.size()-32)};
    if(r.u(4)!=0x35465750u||r.u(2)!=1||r.u(2)!=W::version(id.active)||
       r.digest()!=W::identityHash(id.config,*id.registry)||r.u(8)!=id.fieldEpoch||
       r.u(8)!=id.domainEpoch||r.u(8)!=old->transaction())return {};
    auto tx=r.u(8),tick=r.u(8);auto base=r.digest(),next=r.digest();auto n=r.u(4);
    if(!r.ok||n>W::messageLimit(id.active)||n!=r.bytes.size()-r.pos||base!=W::rootHash(*old))return {};
    auto d=Codec::decode(r.bytes.subspan(r.pos),id,old,!old->transaction());
    if(d.status!=W::Status::Ok||!d.value)return {};
    auto bound=d.value->bound();
    if(bound->source->base!=old||bound->finalRoot->transaction()!=tx||
       bound->finalRoot->tick()!=tick||W::rootHash(*bound->finalRoot)!=next)return {};
    auto canonical=encode(bound,id);
    if(!canonical||!equal(*canonical,b))return {};
    Ledger removed{};
    for(const auto& item:bound->source->sink){
        if((item.id!=7&&item.id!=42)||!item.removed)return {};
        removed[item.id==7?0:1]=item.removed;
    }
    return Envelope{bound,W::hash(b),removed};
}
inline Bytes marker(uint32_t magic,uint64_t tx,const Envelope& e,const Ledger& ledger){
    W::Writer w;w.u(magic,4);w.u(1,2);w.u(tx,8);w.digest(e.recordHash);
    w.digest(W::rootHash(*e.bound->finalRoot));for(auto v:ledger)w.u(v,8);
    seal(w);return std::move(w.bytes);
}
inline constexpr uint32_t CommitMagic=0x35434d50u,ManifestMagic=0x35464d50u;
struct Recovery {
    Status status=Status::Corrupt;
    J::Root root;Ledger ledger{};
    Digest lastRecord{};bool tail=false,needsManifest=false;uint64_t highestRequest=0;
};
// Persistent empty lock file; OS lock is released on process termination.
// No deleting a lock inode, no second writer even across cooperating processes.
class ExclusiveWriter {
    int fd_=-1;
public:
    ExclusiveWriter()=default;
    ExclusiveWriter(const ExclusiveWriter&)=delete;
    ExclusiveWriter& operator=(const ExclusiveWriter&)=delete;
    ~ExclusiveWriter(){
        if(fd_>=0){
#ifdef _WIN32
            ::_close(fd_);
#else
            ::close(fd_);
#endif
        }
    }
    bool acquire(const fs::path& p){
        if(fd_>=0)return true;
#ifdef _WIN32
        int fd=-1;
        if(::_wsopen_s(&fd,p.c_str(),_O_CREAT|_O_BINARY|_O_RDWR,_SH_DENYRW,_S_IREAD|_S_IWRITE)!=0)return false;
        struct _stat64 st{};
        if(::_fstat64(fd,&st)!=0||st.st_size!=0||(st.st_mode&_S_IFMT)!=_S_IFREG){::_close(fd);return false;}
#else
        int fd=::open(p.c_str(),O_CREAT|O_RDWR|O_NOFOLLOW,0600);
        if(fd<0)return false;
        struct stat st{};
        if(::flock(fd,LOCK_EX|LOCK_NB)!=0||::fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_size!=0){::close(fd);return false;}
#endif
        fd_=fd;return true;
    }
};
// Only an exclusive server-owned, separately provisioned test directory.
// GP010 SafePhysical and Access are reused; GP010's player path is not a terrain namespace.
// No client-controlled path or credentials. Policy must reject reparse/nonlocal paths.
class Journal {
    fs::path dir_;P::PhysicalPolicy policy_;W::Identity identity_;J::Root anchor_;
    bool enabled_;
    mutable ExclusiveWriter writer_;
    const std::thread::id ownerThread_=std::this_thread::get_id();
    fs::path path(uint64_t tx,const char* suffix)const{return dir_/(std::to_string(tx)+suffix);}
    bool safe(const fs::path& p)const{return P::SafePhysical(p,policy_);}
    bool gate(P::Access a)const{
        std::error_code ec;
        return std::this_thread::get_id()==ownerThread_&&enabled_&&a==P::Access::ServerInternal&&safe(dir_)&&fs::is_directory(dir_,ec)&&!ec&&
            anchor_&&identity_.valid()&&!anchor_->transaction()&&!anchor_->tick()&&W::validPrior(*anchor_,identity_)&&safe(dir_/".writer.lock")&&writer_.acquire(dir_/".writer.lock");
    }
    bool absent(const fs::path& p)const{return safe(p)&&P::IsAbsent(p);}
    std::optional<Bytes> read(const fs::path& p,size_t limit)const{
        std::error_code ec;
        if(!safe(p)||!fs::is_regular_file(p,ec)||ec)return {};
        auto n=fs::file_size(p,ec);if(ec||!n||n>limit)return {};
        Bytes b(static_cast<size_t>(n));std::ifstream in(p,std::ios::binary);
        if(!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(n))||
           in.peek()!=std::char_traits<char>::eof()||in.bad())return {};
        return b;
    }
    bool put(const fs::path& pending,const fs::path& final,const Bytes& b,bool flushError=false)const{
        if(!absent(pending)||!absent(final)||!writeFile(pending,b,flushError))return false;
        auto observed=read(pending,b.size());
        if(!observed||!equal(*observed,b)||!absent(final)||!publish(pending,final))return false;
        observed=read(final,b.size());return observed&&equal(*observed,b);
    }
    bool matches(const fs::path& p,const Bytes& expected)const{
        auto b=read(p,MarkerBytes);return b&&equal(*b,expected);
    }
    bool filesKnown()const{
        std::error_code ec;size_t count=0;
        fs::directory_iterator it(dir_,ec),end;
        for(;!ec&&it!=end;it.increment(ec)){
            if(++count>6*MaxTransactions+1)return false;
            const auto p=it->path();
            // The held lock's inode is intentionally not reopened under Windows deny sharing.
            if(p==dir_/".writer.lock")continue;
            bool known=false;
            for(uint64_t tx=1;tx<=MaxTransactions;++tx)
                for(auto s:{".record",".record.pending",".commit",".commit.pending",".manifest",".manifest.pending"})
                    if(p==path(tx,s))known=true;
            if(!known||!safe(p)||!fs::is_regular_file(p,ec)||ec)return false;
            const auto size=fs::file_size(p,ec);
            const auto name=p.filename().string();
            const auto limit=name.find(".record")!=std::string::npos?MaxRecord:MarkerBytes;
            if(ec||size>limit)return false;
        }
        return !ec;
    }
public:
    Journal(fs::path dir,P::PhysicalPolicy policy,W::Identity identity,J::Root anchor,bool enabled):
        dir_(std::move(dir)),policy_(std::move(policy)),identity_(std::move(identity)),anchor_(std::move(anchor)),enabled_(enabled){}
    Journal(const Journal&)=delete;Journal& operator=(const Journal&)=delete;
    Recovery recover(P::Access a,const Receipt* expected=nullptr)const{
        if(!gate(a))return {Status::Denied};
        if(!filesKnown())return {Status::Corrupt};
        Recovery out{Status::Ok,anchor_};bool ended=false,seenExpected=!expected;
        if(expected&&(!expected->tx||expected->tx>MaxTransactions))return {Status::Corrupt};
        for(uint64_t tx=1;tx<=MaxTransactions;++tx){
            auto rp=path(tx,".record"),cp=path(tx,".commit"),mp=path(tx,".manifest");
            bool rec=!absent(rp),com=!absent(cp),man=!absent(mp);
            bool rpnd=!absent(path(tx,".record.pending")),cpnd=!absent(path(tx,".commit.pending")),
                mpnd=!absent(path(tx,".manifest.pending"));
            if(ended){if(rec||com||man||rpnd||cpnd||mpnd)return {Status::Corrupt};continue;}
            if((rec&&rpnd)||(com&&cpnd)||(man&&mpnd)||(!rec&&(com||man||cpnd||mpnd))||(!com&&(man||mpnd)))
                return {Status::Corrupt};
            if(!rec){out.tail=rpnd;ended=true;continue;}
            auto bytes=read(rp,MaxRecord);if(!bytes)return {Status::Corrupt};
            auto e=decode(*bytes,identity_,out.root);if(!e||e->bound->finalRoot->transaction()!=tx)return {Status::Corrupt};
            const auto request=e->bound->id.content.request.id;
            if(tx>1&&request<=out.highestRequest)return {Status::Corrupt};
            if(!com){out.tail=true;ended=true;continue;}
            Ledger next=out.ledger;
            for(size_t n=0;n<2;++n){
                if(e->removed[n]>UINT64_MAX-next[n])return {Status::Corrupt};
                next[n]+=e->removed[n];
            }
            if(!matches(cp,marker(CommitMagic,tx,*e,next)))return {Status::Corrupt};
            if(man&&!matches(mp,marker(ManifestMagic,tx,*e,next)))return {Status::Corrupt};
            out.root=e->bound->finalRoot;out.ledger=next;out.lastRecord=e->recordHash;
            out.highestRequest=request;
            if(expected&&tx==expected->tx){
                seenExpected=(*expected==Receipt{tx,out.lastRecord,W::rootHash(*out.root),out.ledger});
                if(!seenExpected)return {Status::Corrupt};
            }
            if(!man){out.needsManifest=true;ended=true;}
        }
        if(!seenExpected)return {Status::Corrupt}; // acknowledged prefix missing or changed
        return out;
    }
    // Cold-start only: the pinned head was independently checked at admission.
    // Re-decode against the one actual live prior, not a detached shadow store.
    std::optional<ReplayRecord> readCommitted(P::Access a,const J::Root& prior,
                                    Ledger priorLedger,const Receipt& pinnedHead)const{
        auto head=recover(a,&pinnedHead);
        if(head.status!=Status::Ok||head.tail||head.needsManifest||!head.root||
           head.root->transaction()!=pinnedHead.tx||!prior||
           prior->transaction()>=pinnedHead.tx)return {};
        const auto tx=prior->transaction()+1;
        auto raw=read(path(tx,".record"),MaxRecord);
        if(!raw)return {};
        auto e=decode(*raw,identity_,prior);
        if(!e||e->bound->finalRoot->transaction()!=tx)return {};
        for(size_t n=0;n<priorLedger.size();++n){
            if(e->removed[n]>UINT64_MAX-priorLedger[n])return {};
            priorLedger[n]+=e->removed[n];
        }
        if(!matches(path(tx,".commit"),marker(CommitMagic,tx,*e,priorLedger))||
           !matches(path(tx,".manifest"),marker(ManifestMagic,tx,*e,priorLedger)))return {};
        Receipt result{tx,e->recordHash,W::rootHash(*e->bound->finalRoot),priorLedger};
        if(tx==pinnedHead.tx&&result!=pinnedHead)return {};
        return ReplayRecord{e->bound,result};
    }
    // Abort only a terminal uncommitted attempt. No committed bytes removed.
    Status abort(P::Access a){
        auto v=recover(a);if(v.status!=Status::Ok)return v.status;
        if(!v.tail)return Status::NotReady;
        auto tx=v.root->transaction()+1;
        for(auto s:{".commit.pending",".record",".record.pending"}){
            auto p=path(tx,s);if(absent(p))continue;
            std::error_code ec;if(!safe(p)||!fs::remove(p,ec)||ec)return Status::Io;
        }
        return syncDirectory(dir_)?Status::Ok:Status::Io;
    }
    // Owner-supplied real prior pointer is required; digest equality with recovery is
    // checked separately. This is a trusted-server seam, not a permit/authenticator.
    Status append(P::Access a,const J::Root& livePrior,const J::BoundLease& bound,
                  Receipt& receipt,Fault fault=Fault::None,const Stop& stop={}){
        receipt={};
        auto v=recover(a);if(v.status!=Status::Ok)return v.status;
        if(!livePrior||!bound||!bound->source||bound->source->base!=livePrior||!bound->finalRoot)return Status::Invalid;
        auto bytes=encode(bound,identity_);if(!bytes)return Status::Invalid;
        auto tx=bound->finalRoot->transaction();
        if(tx<=v.root->transaction()){
            if(!tx)return Status::Conflict;
            auto existing=read(path(tx,".record"),MaxRecord);
            // Old duplicates never change accounting, only latest yields a receipt.
            if(!existing||!equal(*existing,*bytes))return Status::Conflict;
            if(tx==v.root->transaction()&&!v.needsManifest){
                // If a prior rename was visible but its directory sync failed,
                // re-establish the barrier before issuing a duplicate receipt.
                if(!syncDirectory(dir_))return Status::Io;
                receipt={tx,v.lastRecord,W::rootHash(*v.root),v.ledger};
            }
            return Status::Duplicate;
        }
        if(v.tail||v.needsManifest)return Status::NotReady;
        if(tx>MaxTransactions)return Status::Full;
        if(tx!=v.root->transaction()+1||W::rootHash(*livePrior)!=W::rootHash(*v.root)||
           (tx>1&&bound->id.content.request.id<=v.highestRequest))return Status::Conflict;
        auto e=decode(*bytes,identity_,v.root);if(!e)return Status::Invalid;
        Ledger next=v.ledger;
        for(size_t n=0;n<2;++n){if(e->removed[n]>UINT64_MAX-next[n])return Status::Full;next[n]+=e->removed[n];}
        auto hit=[&](Fault stage){if(fault!=stage)return false;if(stop)stop(stage);return true;};
        if(hit(Fault::BeforePrepare))return Status::Interrupted;
        auto pending=path(tx,".record.pending");
        if(fault==Fault::PartialRecord){
            if(!absent(pending)||!writeFile(pending,std::span<const uint8_t>(*bytes).first(bytes->size()/2)))return Status::Io;
            hit(Fault::PartialRecord);return Status::Interrupted;
        }
        if(!put(pending,path(tx,".record"),*bytes,fault==Fault::FlushError))return Status::Io;
        if(hit(Fault::AfterPrepare))return Status::Interrupted;
        if(!put(path(tx,".commit.pending"),path(tx,".commit"),marker(CommitMagic,tx,*e,next)))return Status::Io;
        if(hit(Fault::AfterCommit))return Status::Interrupted;
        if(!put(path(tx,".manifest.pending"),path(tx,".manifest"),marker(ManifestMagic,tx,*e,next)))return Status::Io;
        if(hit(Fault::AfterManifest))return Status::Interrupted;
        receipt={tx,e->recordHash,W::rootHash(*e->bound->finalRoot),next};return Status::Ok;
    }
    // Missing terminal manifest is recoverable only after validating the durable
    // commit and its full predecessor chain. Pending manifest is never trusted.
    Status finishCheckpoint(P::Access a){
        auto v=recover(a);if(v.status!=Status::Ok)return v.status;
        if(!v.needsManifest)return Status::NotReady;
        auto tx=v.root->transaction();
        auto pending=path(tx,".manifest.pending");
        if(!absent(pending)){std::error_code ec;if(!safe(pending)||!fs::remove(pending,ec)||ec||!syncDirectory(dir_))return Status::Io;}
        W::Writer w;w.u(ManifestMagic,4);w.u(1,2);w.u(tx,8);w.digest(v.lastRecord);
        w.digest(W::rootHash(*v.root));for(auto n:v.ledger)w.u(n,8);seal(w);
        return put(pending,path(tx,".manifest"),w.bytes)?Status::Ok:Status::Io;
    }
};
} // namespace pwg::field::a2::f5
