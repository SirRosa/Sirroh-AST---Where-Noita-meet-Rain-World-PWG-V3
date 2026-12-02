// CP92: actual canonical field CAS and independent replica geometry reconstruction.
#include "fixture.h"
#include "../J3CanonicalKeyReview/CanonicalKeys.h"
namespace kr=c::keyreview;
static std::optional<kr::Plan> independent(const j::BoundLease& b){
    using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
    auto bytes=Codec::encode(b,Kind::Snapshot);
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    f::a2::j3wire::Identity id{b->finalRoot->config(),reg,1,9,{{0,0},1,2}};
    auto verified=bytes?Codec::decode(*bytes,id,{},true):Codec::Decoded{};
    if(!verified.value)return {};
    auto plan=kr::derive(verified.value->bound());
    if(!plan||plan->closure->bound()==b)return {};
    return plan;
}
static bool exact(const wire::Packet& authority,const kr::Plan& p,const wire::Bytes& ids){
    auto s=kr::expand(p,ids,authority.seed.high);if(!s)return false;
    auto rebuilt=authority;rebuilt.seed.segments=*s;
    return p.closure->matches(rebuilt)&&wire::encode(rebuilt)==wire::encode(authority)&&bool(wire::encode(authority));
}
int main(){try{
    Fixture h;check("real ordinary common field and overhead installed",h.init());
    auto oldBundle=h.runtime->bundle();auto a=h.packet();
    auto old=kr::derive(oldBundle->bound),local=independent(oldBundle->bound);
    check("actual and independently decoded canonical closures",a&&old&&local&&old->rows.size()==local->rows.size());
    auto ids=kr::capture(*old,oldBundle,*a);
    check("actual stable key order regenerates exact existing encoded authority",ids&&exact(*a,*local,*ids)&&ids->size()==8*a->seed.segments.size());
    auto keys=kr::readIDs(*ids,old->rows.size(),a->seed.high);
    check("all actual feature-key pairs match canonical common support binding",
          keys&&std::all_of(oldBundle->features.begin(),oldBundle->features.end(),[&](const auto& x){
              auto at=std::find_if(old->rows.begin(),old->rows.end(),[&](const auto& row){return row.feature==x.feature;});
              return at!=old->rows.end()&&(*keys)[size_t(at-old->rows.begin())]==x.key.id&&h.runtime->support(x.feature,oldBundle)==x.key;
          }));
    auto root=h.owner->diagnosticRoot();
    j::Request req;req.key={17,1,9,1};req.authorityPlayer=256;req.intentTick=h.w.tick();req.baseTransaction=root->transaction();
    auto add=[&](f::Key k,uint16_t x){auto chunk=root->chunks().at(k);req.cells.push_back({{k,x,2},chunk->stamp(),chunk->at(x,2)});};
    add({-1,0},30);add({0,0},100);
    check("real canonical A worker prepares a successor with changed halos",h.runtime->submit(req).code==j::Code::Pending&&h.drain()&&h.runtime->pump()==j::Code::Ok);
    auto done=h.runtime->step(h.clock->nextNative(),h.ev);
    check("existing field/solver transaction commits one real common frame",done.committed&&done.stepped&&h.present()&&h.w.tick()==a->seed.frame+1);
    auto nextBundle=h.runtime->bundle();auto b=h.packet();auto next=kr::derive(nextBundle->bound),remote=independent(nextBundle->bound);
    check("independent new field closure",b&&next&&remote&&nextBundle->bound->id.content.nextTx==oldBundle->bound->id.content.nextTx+1);
    auto nextIDs=kr::capture(*next,nextBundle,*b);
    check("actual successor exact reconstructed authority bytes",nextIDs&&exact(*b,*remote,*nextIDs));
    check("independent contiguous full feature-key transition",kr::transition(*local,*ids,a->seed.high,*remote,*nextIDs,b->seed.high));
    auto newKeys=kr::readIDs(*nextIDs,next->rows.size(),b->seed.high);
    check("actual next key roster decoded",bool(newKeys));
    // Find physical shape unchanged but feature invalidated by new halo.
    size_t oldI=old->rows.size(),newI=next->rows.size();
    for(size_t i=0;i<old->rows.size()&&oldI==old->rows.size();++i)
        for(size_t q=0;q<next->rows.size();++q)
            if(kr::sameShape(old->rows[i].shape,next->rows[q].shape)&&old->rows[i].feature!=next->rows[q].feature&&
               (*newKeys)[q]>a->seed.high){oldI=i;newI=q;break;}
    check("actual unchanged physical run was assigned new ID after halo invalidation",oldI<old->rows.size()&&newI<next->rows.size());
    auto altered=*newKeys;altered[newI]=(*keys)[oldI];
    auto stale=kr::packIDs(altered,b->seed.high);
    check("stale semantic ID reusing retired identical shape is syntactically valid but refused by full feature transition",
          stale&&!kr::transition(*local,*ids,a->seed.high,*remote,*stale,b->seed.high));
    // Explicitly observe existing geometry/identity-only checks, without
    // delivering a forged packet to a live owner or claiming a runtime bug.
    auto reconstructed=stale?kr::expand(*remote,*stale,b->seed.high):std::nullopt;
    auto stalePacket=*b;if(reconstructed)stalePacket.seed.segments=*reconstructed;
    check("existing geometry and physical ID transition alone cannot distinguish halo-retired identical run",
          reconstructed&&remote->closure->matches(stalePacket)&&wire::identityTransition(stalePacket.seed,a->seed)&&
          bool(wire::encode(stalePacket)));
    auto previousBytes=wire::encode(*a),newBytes=wire::encode(*b),badBytes=wire::encode(stalePacket);
    check("exact complete original and altered bytes",previousBytes&&newBytes&&badBytes);
    auto installed=[](const kr::Plan& p,c::FieldInstall kind){
        auto bound=p.closure->bound();
        return c::InstalledField{p.closure,bound->finalRoot,bound,kind};
    };
    auto initial=installed(*local,c::FieldInstall::Snapshot);
    auto successor=installed(*remote,c::FieldInstall::Delta);
    check("strict existing closure accepts exact successor and rejects retired semantic key",
          remote->closure->matchesSuccessor(*local->closure,*b,*a)&&
          !remote->closure->matchesSuccessor(*local->closure,stalePacket,*a));
    c::ClientDomain direct(257);
    check("real receiver accepts initial authority",direct.receive(*previousBytes,roster,initial)==c::Receive::Reseeded&&direct.ready());
    check("real receiver rejects stale ID before authority commit and closes gameplay",
          direct.receive(*badBytes,roster,successor)==c::Receive::Rejected&&!direct.ready()&&direct.authority()&&
          direct.authority()->geometry.transaction==a->geometry.transaction);
    check("same receiver admits actual corrected successor",direct.receive(*newBytes,roster,successor)==c::Receive::Reseeded&&
          direct.ready()&&direct.authority()->geometry.transaction==b->geometry.transaction);
    for(auto kind:{c::FieldInstall::Delta,c::FieldInstall::Snapshot}){
        c::ClientDomain stage(257);
        check("separate exact initial receiver",stage.receive(*previousBytes,roster,initial)==c::Receive::Reseeded);
        check("actual staged cutover rejects stale ID for delta and contiguous snapshot",
              !stage.prepareCutover(*badBytes,roster,remote->closure,kind)&&!stage.ready()&&
              stage.authority()->geometry.transaction==a->geometry.transaction);
        auto replacement=stage.prepareCutover(*newBytes,roster,remote->closure,kind);
        check("actual correct cutover reconstructs owner without premature gameplay",
              replacement&&!replacement->ready()&&replacement->openCutover(roster,installed(*remote,kind))&&replacement->ready()&&
              replacement->authority()->geometry.transaction==b->geometry.transaction);
    }
    std::cout<<"CP93_SUCCESSOR_RECEIVER_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP93_ABORT "<<e.what()<<"\n";return 1;}}
