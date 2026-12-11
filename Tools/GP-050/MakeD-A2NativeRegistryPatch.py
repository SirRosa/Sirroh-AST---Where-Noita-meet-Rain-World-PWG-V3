# Proposal only: generate exact native-registry delta, not modifying shared sources.
import base64, difflib, pathlib, subprocess, hashlib
root=pathlib.Path(__file__).resolve().parents[2]
base="7bf2b67c89115c0377a7af9eeb454f8b3b644ca4"
path="Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3NativeRegistry32.h"
raw=subprocess.check_output(["git","-C",str(root),"show",base+":"+path])
old=raw.decode("utf-8")
s=old.replace("\r\n","\n")
def edit(a,b):
    global s
    if s.count(a)!=1: raise RuntimeError(a)
    s=s.replace(a,b)
edit("namespace d32::terrain::j3 {", """namespace d32::terrain::j3 {
enum class NativeConnectionSource:uint8_t {VerifiedProvider,DeveloperLocalHost,DeveloperGrant};
#if (defined(UE_BUILD_DEVELOPMENT) && UE_BUILD_DEVELOPMENT && defined(PWGV3_WITH_BOX2D32) && PWGV3_WITH_BOX2D32 && defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS) || defined(PWG_GP050_PORTABLE_TEST)
struct DeveloperNativePolicy {};
namespace developer {template<class Handle>class GrantRegistry;template<class Handle>struct Ticket;struct Time;}
#define PWG_GP050_NATIVE_DEV_GATE 1
#endif""")
edit("        bool open=true;", "        bool open=true;\n        NativeConnectionSource source=NativeConnectionSource::VerifiedProvider;")
edit("    uint64_t high_=0,proofHigh_=0;", """    uint64_t high_=0,proofHigh_=0;
#if defined(PWG_GP050_NATIVE_DEV_GATE)
    bool developer_=false;
#endif""")
edit("public:\n    NativePeerRegistry", """    std::optional<PeerConnection> reserveRow(PeerPrincipal principal,const Handle& channel,NativeConnectionSource source){
        if(!principal.valid()||!channel.valid()||rows_.size()>=limit_||
           high_==(std::numeric_limits<uint64_t>::max)()||seen(channel))return {};
        size_t active=0;
        for(const auto& r:rows_)if(r.open){
            if(r.id.principal==principal)return {};
            ++active;
        }
        if(active>=2)return {};
        const PeerConnection id{epoch_,principal,high_+1};
        rows_.push_back(Row{id,channel,true,source,{},{}});
        high_=id.incarnation;return id;
    }
public:
    NativePeerRegistry""")
edit("    NativePeerRegistry(const NativePeerRegistry&)=delete;", """#if defined(PWG_GP050_NATIVE_DEV_GATE)
    NativePeerRegistry(uint64_t epoch,size_t maxIncarnations,DeveloperNativePolicy):
        NativePeerRegistry(epoch,maxIncarnations){developer_=true;}
    // Trusted local host bootstrap; caller independently observes the actual
    // ULocalPlayer/authority and uses the same registry for the remote.
    std::optional<PeerConnection> reserveDeveloperHost(developer::GrantRegistry<Handle>& grants,const Handle& local){
        if(!developer_||!rows_.empty()||grants.scope().domainEpoch!=epoch_)return {};
        const auto host=grants.hostPrincipal();
        return host?reserveRow(*host,local,NativeConnectionSource::DeveloperLocalHost):std::nullopt;
    }
    // Never manufacture a VerifiedConnection. Exact already-bound Developer
    // grant is checked at the single identity allocation. No second row on
    // duplicate callback. Membership reservation remains with its owner.
    std::optional<PeerConnection> reserveDeveloper(developer::GrantRegistry<Handle>& grants,
            const developer::Ticket<Handle>& ticket,const Handle& actual,const developer::Time& now){
        if(!developer_||rows_.empty()||!rows_.front().open||
           rows_.front().source!=NativeConnectionSource::DeveloperLocalHost||
           grants.scope().domainEpoch!=epoch_||!grants.pending(ticket,actual,now))return {};
        return reserveRow(ticket.principal,actual,NativeConnectionSource::DeveloperGrant);
    }
#endif
    NativePeerRegistry(const NativePeerRegistry&)=delete;""")
edit("        if(proof.epoch!=epoch_", """#if defined(PWG_GP050_NATIVE_DEV_GATE)
        if(developer_)return {};
#endif
        if(proof.epoch!=epoch_""")
start=s.index("        if(rows_.size()>=limit_",s.index("proofHigh_=proof.proofSequence;"))
end=s.index("    // A possession is attached only once",start)
s=s[:start]+"""        return reserveRow(proof.principal,proof.connection,NativeConnectionSource::VerifiedProvider);
    }
    std::optional<NativeConnectionSource> source(const PeerConnection& id,const Handle& exactChannel)const noexcept{
        const auto* r=row(id);
        if(!r||r->connection!=exactChannel)return {};
        return r->source;
    }
"""+s[end:]
s+="\n#if defined(PWG_GP050_NATIVE_DEV_GATE)\n#undef PWG_GP050_NATIVE_DEV_GATE\n#endif\n"
# preserve the baseline file's newline convention
new=s.replace("\n","\r\n") if "\r\n" in old else s
patch="".join(difflib.unified_diff(old.splitlines(keepends=True),new.splitlines(keepends=True),"a/"+path,"b/"+path)).encode("utf-8")
out=root/"Tools/GP-050/D-A2-Generated"
out.mkdir(exist_ok=True)
(out/"J3NativeRegistry32.h").write_bytes(new.encode("utf-8"))
(out/"NativeRegistry.patch").write_bytes(patch)
handoff=root/pathlib.Path(path).parent/"J3DeveloperLoginHandoff32.h"
if handoff.exists():
    (out/handoff.name).write_bytes(handoff.read_bytes())
(root/"Tools/GP-050/D-A2-NativeRegistry.patch.b64").write_bytes(base64.encodebytes(patch))
print("PATCH_SHA256",hashlib.sha256(patch).hexdigest())
