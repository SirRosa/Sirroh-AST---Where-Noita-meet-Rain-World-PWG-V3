from pathlib import Path
import hashlib,json
r=Path(r'D:/0 Sirro/Reports/GP-040-A');p=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3');out=r/'CP79-staged'
pre=json.loads((r/'CP78-live-post.json').read_text())
def blob(b):return hashlib.sha1(f'blob {len(b)}\0'.encode()+b).hexdigest()
assert all(blob((p/f).read_bytes())==v for f,v in pre.items())
post=dict(pre)
def edit(rel,changes):
    raw=(p/rel).read_bytes()
    if rel not in pre:pre[rel]=blob(raw)
    s=raw.decode().replace('\r\n','\n')
    for a,b in changes:
        assert s.count(a)==1,(rel,a,s.count(a))
        s=s.replace(a,b,1)
    data=s.replace('\n','\r\n' if b'\r\n' in raw else '\n').encode()
    dst=out/rel;dst.parent.mkdir(parents=True,exist_ok=True);dst.write_bytes(data);post[rel]=blob(data)
edit('Private/Physics2D/GP020Terrain/J3RemovalAuthority32.h',[
('enum class RemovalStatus','enum class GripProbe:uint8_t {Near,Far}; // local harness owner only\nenum class RemovalStatus'),
('''                        topology::Registry registry){
        if(nativeOwnerClaimed_)return {RemovalStatus::Denied};
        return submitOwned(authenticated,intent,std::move(registry));
    }
private:''','''                        topology::Registry registry,wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled){
        if(nativeOwnerClaimed_)return {RemovalStatus::Denied};
        return submitOwned(authenticated,intent,std::move(registry),traversal);
    }
    RemovalReply submitGripProbe(const RemovalIdentity& authenticated,const RemovalIntent& intent,
                        topology::Registry registry,GripProbe probe){
        if(nativeOwnerClaimed_||retired_||joining_)return {RemovalStatus::Denied};
        return submitOwned(authenticated,intent,std::move(registry),wire::TraversalReceipt::Version1,probe);
    }
private:'''),
('''                             topology::Registry registry){
        if(closed_||!runtime_.healthy())return {RemovalStatus::Closed};''','''                             topology::Registry registry,wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled,
                             std::optional<GripProbe> probe={}){
        if(closed_||!runtime_.healthy())return {RemovalStatus::Closed};'''),
('''auto receipt=runtime_.capture(std::move(registry),authenticated.player);''','''auto receipt=runtime_.capture(std::move(registry),authenticated.player,traversal);'''),
('''        try{
            const auto pose=w->pose(member->capsule);const auto g=w->ground(member->capsule);''','''        try{
            auto root=active->bound->finalRoot;
            const auto& cfg=root->config();
            const auto cm=cellCm(cfg,runtime_.transportProfile());
            if(!cm||id.origin.chunk.x!=0||id.origin.chunk.z!=0)return {RemovalStatus::Denied};
            j::Request req;req.key=id.request;req.key.id=high_+1;
            req.authorityPlayer=authenticated.player;req.intentTick=now;req.baseTransaction=root->transaction();
            if(probe){
                // Derive exactly one canonical cell from the real OTHER
                // admitted capsule's held Front descriptor. No cell or
                // pawn is supplied by the RPC, and no new request ledger.
                const auto& other=roster_[size_t(member-roster_.begin())^1u];
                const auto held=w->traversalAction(other.capsule);
                if(!held||!held->ticket.active||held->suspended||held->ticket.phase!=tr::Phase::Attached||
                   held->ticket.held!=tr::bit(tr::Role::Front)||w->traversalGripLost(other.capsule)||
                   held->ticket.plan.scope.pawn!=other.player||held->ticket.plan.scope.pawnEpoch!=other.generation)return {RemovalStatus::Denied};
                const auto position=w->pose(other.capsule).p;
                const tr::FeatureCoverage coverage{{position.x-300,position.z-300},{position.x+300,position.z+300}};
                const auto field=tr::BoundFieldTraversal::build({held->ticket.plan.scope,now,held->ticket.plan.profile,id.job,true},
                    active->bound,active->bound,now,coverage,[](const f::Material& m){return m.solid?uint64_t(m.traversal):0;});
                if(!field)return {RemovalStatus::Denied};
                const auto desc=field->describe(held->ticket.plan.targets[0]);
                if(!desc||!field->retainsStaticGrip(*held,*desc)||!runtime_.support(desc->feature,active)||
                   desc->run.a.z!=desc->run.b.z||desc->run.a.x==desc->run.b.x||
                   (desc->parameter!=0&&desc->parameter!=tr::ParameterOne))return {RemovalStatus::Denied};
                const auto e=field->resolve(*desc);
                if(e.status!=tr::Availability::Valid||e.anchor.nz!=1)return {RemovalStatus::Denied};
                const double dx=double(desc->run.b.x)-double(desc->run.a.x);
                const double inward=(dx>0?1.:-1.)*(desc->parameter==0?1.:-1.);
                const double length=std::abs(dx)*cm;
                if(*probe==GripProbe::Far&&length<other.radius*2+cm)return {RemovalStatus::Denied};
                const double x=e.anchor.x+inward*(*probe==GripProbe::Near?.1:length-.1);
                const auto address=f::a2::addressFromLocalCm(cfg,id.origin,x,e.anchor.z-.1);
                if(!address)return {RemovalStatus::Denied};
                const auto it=root->chunks().find(address->chunk);
                if(it==root->chunks().end()||!root->derivedReady(address->chunk))return {RemovalStatus::Denied};
                const auto material=it->second->at(address->x,address->z);
                const auto* mat=root->registry().find(material);
                if(!mat||!mat->solid)return {RemovalStatus::Denied};
                req.cells.push_back({*address,it->second->stamp(),material});
            }else{
            const auto pose=w->pose(member->capsule);const auto g=w->ground(member->capsule);'''),
('''            auto root=active->bound->finalRoot;
            const auto& cfg=root->config();
            const auto cm=cellCm(cfg,runtime_.transportProfile());
            if(!cm||id.origin.chunk.x!=0||id.origin.chunk.z!=0||
               std::abs(pose.p.x)+member->radius+1>=double(half_)*cm||''','''            if(std::abs(pose.p.x)+member->radius+1>=double(half_)*cm||'''),
('''            j::Request req;req.key=id.request;req.key.id=high_+1;
            req.authorityPlayer=authenticated.player;req.intentTick=now;req.baseTransaction=root->transaction();
            // Derive exact two-owner cells''','''            // Derive exact two-owner cells'''),
('''            auto result=runtime_.submit(req);''','''            }
            auto result=runtime_.submit(req);''')])
edit('Private/Physics2D/GP020D32/Runtime32.inl',[
('''        // Reuse the accepted J2 native support audit, but arm it only for''','''        // Opt-in isolated harness probe only. F10 is still the existing
        // authenticated host intent; no arbitrary client cells or writer.
        FString GripProbe;
        if(FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP040GripCutoverProbe="),GripProbe)){
            using namespace d32::terrain::j3;
            if(!V->bLocal||!Controller.IsLocalController()||F5||!J3Members||
               J3Members->phase()!=MembershipPhase::Pair||Pawns.Num()!=2||
               !APWGv3DynamicPlayground::TraversalNPRequested()||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))||
               (GripProbe!=TEXT("Near")&&GripProbe!=TEXT("Far")))return false;
            const auto Reply=J3RemovalGate->submitGripProbe({uint64_t(V->PlayerId),uint64_t(V->PawnEpoch),V->Key},
                {id.world,id.fieldEpoch,id.domainEpoch,uint64_t(Tx),uint64_t(Tick),uint64_t(Nonce)},std::move(*R),
                GripProbe==TEXT("Near")?d32::terrain::j3::GripProbe::Near:d32::terrain::j3::GripProbe::Far);
            UE_LOG(LogGP020C,Display,TEXT("GP040_GRIP_PROBE_REQUEST mode=%s tx=%lld tick=%lld status=%d request=%llu"),
                *GripProbe,Tx,Tick,int32(Reply.status),(unsigned long long)Reply.request);
            return Reply.status==RemovalStatus::Pending||Reply.status==RemovalStatus::Committed;
        }
        // Reuse the accepted J2 native support audit, but arm it only for'''),
('''{id.world,id.fieldEpoch,id.domainEpoch,uint64_t(Tx),uint64_t(Tick),uint64_t(Nonce)},std::move(*R));
        UE_LOG(LogGP020C,Display,TEXT("J3_SERVER_REMOVAL''','''{id.world,id.fieldEpoch,id.domainEpoch,uint64_t(Tx),uint64_t(Tick),uint64_t(Nonce)},std::move(*R),
            APWGv3DynamicPlayground::TraversalNPRequested()?d32::wire::TraversalReceipt::Version1:d32::wire::TraversalReceipt::Disabled);
        UE_LOG(LogGP020C,Display,TEXT("J3_SERVER_REMOVAL''')])
(out/'pre.json').write_text(json.dumps(pre,indent=2));(out/'post.json').write_text(json.dumps(post,indent=2))
print('CP79 staged only', [f for f in post if pre.get(f)!=post[f]])
