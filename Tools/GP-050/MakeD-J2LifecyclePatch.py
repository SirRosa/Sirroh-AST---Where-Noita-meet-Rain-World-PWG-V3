# D CP07: exact CP37 shared-header proposal, never edits D:/PWG.
import base64, difflib, hashlib, pathlib, subprocess
root=pathlib.Path(__file__).resolve().parents[2]
base="ab606905d1c12bafa424f70d3e8220a7bbdfa3a2"
prefix="Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/"
out=root/"Tools/GP-050/D-J2-Generated"
out.mkdir(exist_ok=True)
diff=[]
def edit(name,fn):
    path=prefix+name
    old=subprocess.check_output(["git","-C",str(root),"show",base+":"+path]).decode("utf-8")
    new=fn(old.replace("\r\n","\n"))
    lines=old.splitlines(keepends=True)
    desired=new.splitlines(keepends=True)
    norm=[x.replace("\r\n","\n") for x in lines]
    result=[]
    for tag,i,j,k,l in difflib.SequenceMatcher(None,norm,desired,autojunk=False).get_opcodes():
        if tag=="equal":result.extend(lines[i:j])
        else:
            eol="\r\n" if i<len(lines) and lines[i].endswith("\r\n") else "\n"
            result.extend(x.replace("\n",eol) for x in desired[k:l])
    diff.extend(difflib.unified_diff(lines,result,"a/"+path,"b/"+path))
    (out/name).write_bytes("".join(result).encode("utf-8"))
    p=out/"Base"/path;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(old.encode("utf-8"))
def repl(s,a,b):
    if s.count(a)!=1:raise RuntimeError(f"anchor count {s.count(a)}: {a[:80]}")
    return s.replace(a,b)
def registry(s):
    s=repl(s,'namespace developer {template<class Handle>class GrantRegistry;template<class Handle>struct Ticket;struct Time;}',
    'namespace developer {template<class Handle>class GrantRegistry;template<class Handle>struct Ticket;struct Time;struct Lifecycle;enum class Life:uint8_t;enum class Kind:uint8_t;}')
    s=repl(s,'        std::optional<PeerPossession> possession;','''        std::optional<PeerPossession> possession;
#if defined(PWG_GP050_NATIVE_DEV_GATE)
        bool published=false,retired=false;
#endif''')
    s=repl(s,'        return reserveRow(ticket.principal,actual,NativeConnectionSource::DeveloperGrant);','''        const auto life=developerLifecycle(ticket.principal,true);
        if(!life.slotAvailable||life.lastPawnGeneration!=ticket.previousPawnGeneration||
           (ticket.kind==developer::Kind::JoinNew?life.state!=developer::Life::NeverAdmitted:
             life.state!=developer::Life::Retired))return {};
        return reserveRow(ticket.principal,actual,NativeConnectionSource::DeveloperGrant);''')
    # use dependent return type to allow existing include order without
    # non-dependent use of an incomplete developer enum/struct
    s=repl(s,'        const auto life=developerLifecycle(ticket.principal,true);\n        if(!life.slotAvailable||life.lastPawnGeneration!=ticket.previousPawnGeneration||\n           (ticket.kind==developer::Kind::JoinNew?life.state!=developer::Life::NeverAdmitted:\n             life.state!=developer::Life::Retired))return {};','''        if(!developerTicketLifecycle(ticket))return {};''')
    s=repl(s,'#endif\n    NativePeerRegistry(const NativePeerRegistry&)=delete;', '''    // Publication is witnessed ONLY after the existing common activation.
    // close() alone is not retirement. No grant/lifecycle inference from UE IDs.
    template<class LifeRecord> LifeRecord developerLifecycle(PeerPrincipal principal,bool ownerFree)const noexcept{
        using Life=decltype(LifeRecord{}.state);
        LifeRecord out{principal,Life::Unknown,0,false};
        if(!developer_||!principal.valid()||rows_.empty()||!rows_.front().open||
           principal==rows_.front().id.principal)return out;
        const Row* last=nullptr;
        bool occupied=false;
        for(const auto& r:rows_){
            if(r.id.principal!=principal||r.source!=NativeConnectionSource::DeveloperGrant)continue;
            if(r.open)occupied=true;
            if(r.published)last=&r;
        }
        if(last&&last->possession)out.lastPawnGeneration=last->possession->pawn;
        if(occupied||(last&&!last->retired)){out.state=Life::Occupied;return out;}
        out.state=last?Life::Retired:Life::NeverAdmitted;out.slotAvailable=ownerFree;
        return out;
    }
    template<class GrantTicket> bool developerTicketLifecycle(const GrantTicket& t)const noexcept{
        // Kind values are from the independently parsed trusted grant.
        // Dependent type avoids requiring the full developer header here.
        using Kind=decltype(t.kind);
        bool hasPublished=false;
        uint64_t previous=0;
        for(const auto& r:rows_)if(r.id.principal==t.principal){
            if(r.open||(r.published&&!r.retired))return false;
            if(r.published){if(!r.possession)return false;hasPublished=true;previous=r.possession->pawn;}
        }
        return t.kind==Kind::JoinNew?(!hasPublished&&!t.previousPawnGeneration):
            (t.kind==Kind::ReconnectExisting&&hasPublished&&previous==t.previousPawnGeneration);
    }
    bool canPublishDeveloper(const PeerConnection& id,const NativeObjects<Handle>& actual)const noexcept{
        const auto* r=row(id);
        return developer_&&r&&r->source==NativeConnectionSource::DeveloperGrant&&!r->published&&
            r->possession&&r->objects&&actual.valid()&&*r->objects==actual;
    }
    bool publishDeveloper(const PeerConnection& id,const NativeObjects<Handle>& actual)noexcept{
        if(!canPublishDeveloper(id,actual))return false;
        row(id)->published=true;return true;
    }
    // Called after the existing Membership::finish or equivalent verified
    // owner retirement boundary. Old callback cannot touch another row.
    bool confirmDeveloperRetired(const PeerConnection& id,const Handle& exactChannel)noexcept{
        if(!developer_)return false;
        for(auto& r:rows_)if(r.id==id&&r.connection==exactChannel){
            if(r.open||r.source!=NativeConnectionSource::DeveloperGrant||!r.published||r.retired)return false;
            r.retired=true;return true;
        }
        return false;
    }
#endif
    NativePeerRegistry(const NativePeerRegistry&)=delete;''')
    return s
edit("J3NativeRegistry32.h",registry)
def membership(s):
    s=repl(s,'#include "J3ClientDomain32.h"','#include "J3ClientDomain32.h"\n#include "J3ProductJoinPin32.h"')
    s=repl(s,'    std::optional<PreparedAdmission> prepared_;','''    std::optional<PreparedAdmission> prepared_;
    std::optional<ProductJoinPin> productReserved_;
    std::optional<PeerPossession> productPossession_;''')
    s=repl(s,'void close()noexcept{phase_=MembershipPhase::Closed;joining_.reset();prepared_.reset();preparedConfirmed_=false;}','void close()noexcept{phase_=MembershipPhase::Closed;joining_.reset();prepared_.reset();productReserved_.reset();productPossession_.reset();preparedConfirmed_=false;}')
    return s
edit("J3Membership32.h",membership)
def join(s):
    s=repl(s,'#include "J3Membership32.h"','#include "J3Membership32.h"\n#include "J3NativeRegistry32.h"\n#include "WorldField/ScaledFixtureA.h"')
    s=repl(s,'    static constexpr auto budget()noexcept{return JoinBudget;}','''    static constexpr auto budget()noexcept{return JoinBudget;}
#if (defined(UE_BUILD_DEVELOPMENT) && UE_BUILD_DEVELOPMENT && defined(PWGV3_WITH_BOX2D32) && PWGV3_WITH_BOX2D32 && defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS) || defined(PWG_GP050_PORTABLE_TEST)
    // The existing owner calls this on its actual HostOnly boundary.
    // Product NP9/10 uses scaled Legacy wire, NOT the NP5 Attached wire.
    // No relaxation of the native structural gate or legacy provider path.
    static bool productSlotFree(const Membership& m,const JointRuntime& rt,const Coordinator& clock)noexcept{
        const auto* w=rt.authorityWorld();
        return m.phase_==MembershipPhase::HostOnly&&!m.joining_&&!m.prepared_&&!m.productReserved_&&
            rt.healthy()&&rt.interactive()&&!rt.busy()&&rt.ownsClock(clock)&&clock.healthy()&&
            !clock.structuralOccupied()&&!clock.attachedPending()&&!clock.admissionPending()&&
            !clock.nativeOwnerClaimed&&!clock.peerOwnerClaimed_&&clock.topologyStable()&&
            rt.selectedProfile()==wire::Profile::Legacy&&rt.transportProfile()==wire::transport::Profile::Scaled&&
            w&&w->tick()==clock.tick()&&w->bindingValid(m.host_.capsule)&&!w->valid(m.remote_.capsule);
    }
    template<class Handle> static std::optional<ProductJoinPin> reserveProductLogin(
            Membership& m,const JointRuntime& rt,const Coordinator& clock,
            const NativePeerRegistry<Handle>& native,const PeerConnection& connection,
            const Handle& channel,Clock::time_point now=Clock::now()){
        if(!productSlotFree(m,rt,clock)||!connection.valid()||!channel.valid()||
           connection.epoch!=m.host_.capsule.epoch||
           native.source(connection,channel)!=NativeConnectionSource::DeveloperGrant||
           native.attachment(connection,channel)!=false||m.preparedSerial_>=ProjectionIdMax||
           std::max(m.preparedGeneration_,m.remote_.generation)>=ProjectionIdMax)return {};
        // Burn serial and logical generation now, even on failure before pawn.
        ProductJoinPin pin{connection,++m.preparedSerial_,std::max(m.preparedGeneration_,m.remote_.generation)+1,now+JoinBudget};
        m.preparedGeneration_=pin.generation;m.productReserved_=pin;return pin;
    }
    static bool productReserved(const Membership& m,const ProductJoinPin& p,Clock::time_point now=Clock::now())noexcept{
        return m.productReserved_&&*m.productReserved_==p&&now<p.deadline&&now>=p.deadline-JoinBudget&&
            (m.phase_==MembershipPhase::HostOnly||m.phase_==MembershipPhase::Joining);
    }
    // Bind actual native possession to the SAME reservation. No second
    // reserveAttached call; no snapshot, body, roster or input mutation.
    template<class Handle> static bool bindProductPossession(Membership& m,const ProductJoinPin& pin,
            const NativePeerRegistry<Handle>& native,const NativeObjects<Handle>& actual,
            const PeerPossession& proof,Clock::time_point now=Clock::now()){
        if(!productReserved(m,pin,now)||m.phase_!=MembershipPhase::HostOnly||m.productPossession_||
           proof.connection!=pin.connection||native.observe(pin.connection,actual)!=proof||
           native.source(pin.connection,actual.connection)!=NativeConnectionSource::DeveloperGrant)return false;
        m.productPossession_=proof;return true;
    }
    static bool productPossessionMatches(const Membership& m,const ProductJoinPin& p,const PeerPossession& proof,
            Clock::time_point now=Clock::now())noexcept{
        return productReserved(m,p,now)&&m.productPossession_&&*m.productPossession_==proof;
    }
    // The existing Attached-style prepared owner materializes the same
    // pin from actual validated shape/clearance at its current boundary.
    // A new PreparedAdmission is NOT a second reservation: serial and
    // generation are allocated above, deadline unchanged. Content may
    // advance while staging; final owner must independently verify it.
    static bool clearProductSpawn(const j::BoundLease& bound,const PawnAdmission& a){
        if(!bound||!bound->finalRoot||!bound->source||
           !topology::bounded(a.position)||!topology::bounded(a.velocity))return false;
        const auto& root=bound->finalRoot;const auto& cfg=root->config();
        auto fixture=cfg;const auto active=f::a2::scaledfixture::SelectFixture(fixture,cfg.side);
        if(!active||!GeometryClosure::deriveVerified(bound,*active))return false;
        if(cfg.cellCmDenominator!=1||!((cfg.side==128&&cfg.cellCmNumerator==10)||
            (cfg.side==256&&cfg.cellCmNumerator==5)))return false;
        const auto origin=bound->id.content.origin;const double cm=cfg.cellCmNumerator;
        const double x=a.position.x,z=a.position.z,h=double(a.halfHeight)-a.radius,r=double(a.radius)+.5;
        if(!std::isfinite(r)||!std::isfinite(h)||h<1||r<1||r+h>1001)return false;
        const int64_t loX=int64_t(std::floor((x-r)/cm)),hiX=int64_t(std::floor((x+r)/cm));
        const int64_t loZ=int64_t(std::floor((z-h-r)/cm)),hiZ=int64_t(std::floor((z+h+r)/cm));
        if(hiX-loX>401||hiZ-loZ>401)return false;
        auto split=[&](int64_t n){int64_t q=n/cfg.side,v=n%cfg.side;if(v<0){--q;v+=cfg.side;}return std::pair{q,uint16_t(v)};};
        // Fixture has a bounded local origin. Require actual derived owner
        // membership and matching stamp for every touched solid/air cell.
        for(int64_t iz=loZ;iz<=hiZ;++iz)for(int64_t ix=loX;ix<=hiX;++ix){
            const double dx=std::max({cm*double(ix)-x,0.0,x-cm*double(ix+1)});
            const double dz=std::max({cm*double(iz)-(z+h),0.0,(z-h)-cm*double(iz+1)});
            if(dx*dx+dz*dz>r*r)continue;
            const auto [cx,lx]=split(ix);const auto [cz,lz]=split(iz);
            // Bound before adding to origin to avoid signed overflow.
            if(std::abs(cx)>origin.radius||std::abs(cz)>origin.radius||
               origin.chunk.x>INT64_MAX-origin.radius||origin.chunk.x<INT64_MIN+origin.radius||
               origin.chunk.z>INT64_MAX-origin.radius||origin.chunk.z<INT64_MIN+origin.radius)return false;
            const f::Key k{origin.chunk.x+cx,origin.chunk.z+cz};
            const auto it=root->chunks().find(k);
            if(it==root->chunks().end()||!root->derivedReady(k)||
               std::none_of(bound->source->owners.begin(),bound->source->owners.end(),
                   [&](const auto& owner){return owner.key==k&&owner.owner==it->second->stamp();}))return false;
            const auto* material=root->registry().find(it->second->at(lx,lz));
            if(!material||material->solid)return false;
        }
        return true;
    }
    static std::optional<PreparedAdmission> stageProductPrepared(Membership& m,const JointRuntime& rt,
            const Coordinator& clock,const ProductJoinPin& p,const PeerPossession& proof,
            const JoinExpectation& expected,const Participant& observed,const PawnAdmission& actual,Clock::time_point now=Clock::now()){
        const auto* w=rt.authorityWorld();const auto bundle=rt.bundle();
        if(!productPossessionMatches(m,p,proof,now)||m.phase_!=MembershipPhase::HostOnly||m.prepared_||m.joining_||
           !rt.healthy()||!rt.interactive()||rt.busy()||!rt.ownsClock(clock)||!clock.healthy()||
           clock.structuralOccupied()||clock.attachedPending()||clock.admissionPending()||
           !clock.topologyStable()||!w||!bundle||!expected.bound||expected.bound!=bundle->bound||
           expected.frame!=w->tick()||expected.frame!=clock.tick()||expected.revision!=w->rev()||
           expected.high!=w->highWater()||expected.high>=ProjectionCapsuleMax||
           !w->bindingValid(m.host_.capsule)||w->valid(m.remote_.capsule)||
           !observed.player||observed.player==m.host_.player||observed.player>ProjectionIdMax||
           observed.generation!=p.generation||observed.capsule!=Key{p.connection.epoch,expected.high+1}||
           !std::isfinite(observed.radius)||!std::isfinite(observed.half)||!std::isfinite(observed.mass)||
           observed.radius<1||observed.half-observed.radius<1||observed.half>1000||observed.mass<=0||observed.mass>500||
           actual.key!=observed.capsule||actual.radius!=observed.radius||actual.halfHeight!=observed.half||actual.mass!=observed.mass||
           !clearProductSpawn(expected.bound,actual))return {};
        m.prepared_=PreparedAdmission{observed,expected.bound,p.serial,expected.revision,expected.high,p.deadline};
        m.preparedConfirmed_=false;return m.prepared_;
    }
    // Before native dormant body creation only. If owner already entered
    // Joining use its existing exact retirement, never erase a live body.
    static bool cancelProductLogin(Membership& m,const ProductJoinPin& p)noexcept{
        if(!m.productReserved_||*m.productReserved_!=p||m.phase_!=MembershipPhase::HostOnly||
           m.joining_||(m.prepared_&&m.prepared_->serial!=p.serial))return false;
        if(m.prepared_)cancelPrepared(m,p.serial);
        m.productPossession_.reset();m.productReserved_.reset();return true;
    }
    // Sole owner invokes AFTER actual common barrier or completed retirement,
    // with exact prior pin. Never from peer READY or transport completion.
    static bool finishProductLogin(Membership& m,const ProductJoinPin& p,const PeerPossession& proof,
            const Participant& published)noexcept{
        if(!m.productReserved_||*m.productReserved_!=p||!m.productPossession_||
           *m.productPossession_!=proof||m.phase_!=MembershipPhase::Pair||m.joining_||
           !m.isRemote(published.player,p.generation,published.capsule)||
           published.generation!=p.generation||!published.capsule.id||published.capsule.epoch!=p.connection.epoch||
           (m.prepared_&&m.prepared_->serial!=p.serial))return false;
        m.prepared_.reset();m.preparedConfirmed_=false;m.productPossession_.reset();m.productReserved_.reset();return true;
    }
    static bool finishProductRetirement(Membership& m,const ProductJoinPin& p)noexcept{
        if(!m.productReserved_||*m.productReserved_!=p||m.phase_!=MembershipPhase::HostOnly||m.joining_||
           (m.prepared_&&m.prepared_->serial!=p.serial))return false;
        return cancelProductLogin(m,p);
    }
#endif''')
    s=repl(s,'        if(m.prepared_||m.preparedSerial_>=ProjectionIdMax)return {};','        if(m.prepared_||m.productReserved_||m.preparedSerial_>=ProjectionIdMax)return {};')
    # preserve production path, prohibit accidental parallel legacy join
    s=repl(s,'        if(&removal.runtime_!=&runtime||!verifyNativeExpectation(membership,runtime,clock,registry,expected,incoming,a)||','        if(membership.productReserved_||&removal.runtime_!=&runtime||!verifyNativeExpectation(membership,runtime,clock,registry,expected,incoming,a)||')
    return s
edit("J3JoinAdmission32.h",join)
def handoff(s):
    # The owner's logical pawn generation is NOT the registry's native pawn
    # incarnation. Reconnect monotonic native generation is checked at attach.
    s=repl(s,'           (ticket_.kind==Kind::ReconnectExisting&&generation_<=ticket_.previousPawnGeneration))',
             '           (ticket_.kind==Kind::ReconnectExisting&&mode_!=LoginMode::LiveDomain))')
    s=repl(s,'           !actual.valid()||!proof.valid()||proof.connection!=reservation_)return false;',
             '           !actual.valid()||!proof.valid()||proof.connection!=reservation_||\n           (ticket_.kind==Kind::ReconnectExisting&&proof.pawn<=ticket_.previousPawnGeneration))return false;')
    return s
edit("J3DeveloperLoginHandoff32.h",handoff)
data="".join(diff).encode("utf-8")
(out/"Lifecycle.patch").write_bytes(data)
(root/"Tools/GP-050/D-J2-Lifecycle.patch.b64").write_bytes(base64.encodebytes(data))
print("PATCH_SHA256",hashlib.sha256(data).hexdigest())
