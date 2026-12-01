#include "Fixture.h"
using namespace f6;
static void caseShape(Spec s){
    auto r=registry();auto store=makeStore(s,r);auto before=store->read();oracle(before,s,false);
    auto e=edits(before,s);F6_CHECK(!e.empty());
    F6_CHECK(e.size()==(s.shape==Shape::Thin?1u:4u));
    if(s.shape==Shape::Thin){
        F6_CHECK(editedCells(e)==size_t(10/s.cm)*(10/s.cm));
        F6_CHECK(connected(before,{-300/s.cm,-1},{300/s.cm,-1},true));
        F6_CHECK(connected(before,{-1,150/s.cm},{0,150/s.cm},false));
    }else{
        F6_CHECK(!connected(before,{-1,-1},{0,0},false));
    }
    auto p=store->prepare(before,2,2,e);F6_CHECK(p.error==PublishError::None);
    auto next=p.prepared.preview();F6_CHECK(next&&store->read()==before);
    oracle(next,s,true);
    size_t dirty=0;
    for(const auto& [key,ch]:before->chunks()){
        auto found=std::find_if(e.begin(),e.end(),[&](const Edit& x){return x.expected.key==key;});
        auto newChunk=next->chunks().at(key);
        if(found==e.end())F6_CHECK(ch==newChunk);
        else F6_CHECK(ch!=newChunk&&newChunk->stamp().revision==ch->stamp().revision+1);
        auto d=before->derived(key);if(!d)continue;
        bool affected=false;
        for(const auto& st:d->dependencies)for(const auto& edit:e)if(st.key==edit.expected.key)affected=true;
        auto feature=before->feature(key,0);F6_CHECK(before->resolve(feature));
        if(affected){
            ++dirty;F6_CHECK(d!=next->derived(key)&&!next->resolve(feature));
        }else F6_CHECK(d==next->derived(key)&&next->resolve(feature));
    }
    F6_CHECK(dirty==4);
    if(s.shape==Shape::Thin){
        F6_CHECK(!connected(next,{-300/s.cm,-1},{300/s.cm,-1},true));
        F6_CHECK(connected(next,{-1,150/s.cm},{0,150/s.cm},false));
        F6_CHECK(connected(next,{0,-20/s.cm},{0,20/s.cm},false));
    }else{
        F6_CHECK(connected(next,{-1,-1},{0,0},false));
        F6_CHECK(!connected(next,{0,0},{0,500/s.cm},false)); // enclosed radial void
        F6_CHECK(connected(next,{-400/s.cm,-400/s.cm},{400/s.cm,400/s.cm},true));
    }
    A1::Staged stage(before,p.prepared,origin(),2);
    auto keys=owners(s.remote);
    F6_CHECK(stage.prepare(keys,keys.size(),keys.size()*size_t(s.n)*s.n,3,65536)==A1::Error::None);
    F6_CHECK(!stage.committedRender(before,origin(),2));
    stage.acknowledgeForOfflineTest(true,false,true);
    F6_CHECK(stage.commitOffline(*store,p.prepared,2,origin(),2)==A1::Error::NotReady&&store->read()==before);
    auto stale=store->prepare(before,3,3,e);F6_CHECK(stale.error==PublishError::None);
    stage.acknowledgeForOfflineTest(true,true,true);
    F6_CHECK(stage.commitOffline(*store,p.prepared,2,origin(),2)==A1::Error::None&&store->read()==next);
    F6_CHECK(store->commit(stale.prepared,3)==PublishError::Conflict&&store->read()==next);
    F6_CHECK(stage.committedRender(next,origin(),2)&&!stage.committedRender(before,origin(),2));
    oracle(before,s,false); // externally retained immutable root unchanged
    std::cout<<"F6 shape="<<(s.shape==Shape::Thin?"thin":"radial")<<" side="<<s.n<<" cm="<<s.cm
             <<" removed="<<editedCells(e)<<" changed="<<e.size()<<" rebuilt="<<dirty<<" PASS\n";
}
static void negative(){
    auto r=registry();Spec s{128,10,Shape::Radial,false,9};
    Limits limited;limited.editedChunks=2;
    auto store=makeStore(s,r,limited);auto base=store->read();auto e=edits(base,s);
    F6_CHECK(e.size()==4&&store->prepare(base,2,2,e).error==PublishError::Invalid&&store->read()==base);
    auto data=chunks(s,*r);data.erase({-2,-2});
    auto missing=FieldStore::create(config(s.n,s.cm),r,std::move(data));F6_CHECK(missing);
    auto old=missing->read();F6_CHECK(missing->prepare(old,1,1,{},owners()).error==PublishError::MissingHalo&&missing->read()==old);
    // Destruction creates pathological boundaries. Default budgets only;
    // reject a 4-owner run overflow at 128, and per-chunk edge overflow at 256.
    for(uint16_t n:{uint16_t(128),uint16_t(256)}){
        Spec full{n,n==128?10:5,Shape::Full,false,9};
        auto st=makeStore(full,r);auto before=st->read();std::vector<Edit> changes;
        for(auto key:owners()){
            auto c=before->chunks().at(key);Edit edit{c->stamp(),{}};
            for(uint16_t z=0;z<n;++z)for(uint16_t x=0;x<n;++x)
                if((x+z)%2==0)edit.cells.push_back({x,z,0});
            changes.push_back(std::move(edit));if(n==256)break;
        }
        auto reject=st->prepare(before,2,2,changes);
        F6_CHECK(reject.error==PublishError::Budget&&!reject.prepared.preview()&&st->read()==before);
        for(const auto& edit:changes)F6_CHECK(before->chunks().at(edit.expected.key)->at(0,0)!=0);
        if(n==256){
            auto altered=before->chunks();auto c=altered.at(changes[0].expected.key);auto cells=c->copyCells();
            for(const auto& v:changes[0].cells)cells[size_t(v.z)*n+v.x]=0;
            auto stamp=c->stamp();++stamp.revision;
            altered[stamp.key]=Chunk::create(stamp,n,std::move(cells),*r);
            F6_CHECK(contours(altered,stamp.key,n,*r).error==BuildError::EdgeBudget);
        }
        std::cout<<"F6 complexity side="<<n<<" edits="<<changes.size()<<" cells="<<editedCells(changes)<<" BUDGET_REJECT_PASS\n";
    }
}
static void lifecycle(){
    auto r=registry();Spec s{128,10,Shape::Thin,false,9};
    auto life=A2::Lifecycle::create(config(s.n,s.cm),r,chunks(s,*r));F6_CHECK(life);
    auto before=life->read();const Key owner{-1,-1};
    F6_CHECK(life->requestDerived(owner,life->currentOrigin())==A2::Code::Ok);
    auto w=life->take();F6_CHECK(w&&life->running()==1);
    auto input=life->inputBytes(),output=life->outputBytes();F6_CHECK(input&&output);
    auto value=A2::derive(*w);auto gen=w->generation;w.reset();F6_CHECK(value.contour);
    F6_CHECK(life->cancel(gen)==A2::Code::Ok&&life->inputBytes()==input&&life->outputBytes()==output);
    F6_CHECK(life->complete(std::move(value))==A2::Code::Stale&&life->read()==before);
    F6_CHECK(!life->pending()&&!life->running()&&!life->inputBytes()&&!life->outputBytes());
    F6_CHECK(life->requestDerived(owner,life->currentOrigin())==A2::Code::Ok);
    w=life->take();F6_CHECK(w);value=A2::derive(*w);w.reset();
    auto e=edits(before,s);F6_CHECK(e.size()==1&&e[0].expected.key!=owner);
    F6_CHECK(life->editOffline(e,1)==A2::Code::Ok);
    auto edited=life->read();F6_CHECK(edited!=before);
    F6_CHECK(life->complete(std::move(value))==A2::Code::Stale&&life->read()==edited);
    F6_CHECK(!life->pending()&&!life->running()&&!life->inputBytes()&&!life->outputBytes());
    F6_CHECK(life->requestDerived(owner,life->currentOrigin())==A2::Code::Ok);
    w=life->take();F6_CHECK(w);gen=w->generation;value=A2::derive(*w);w.reset();
    F6_CHECK(life->complete(std::move(value))==A2::Code::Ok&&life->commit(gen,2)==A2::Code::Ok);
    F6_CHECK(life->read()->derived(owner)->dependencies[5]==life->read()->chunks().at({0,-1})->stamp());
    F6_CHECK(before->chunks().at({0,-1})->at(0,127)!=0&&life->read()->chunks().at({0,-1})->at(0,127)==0);
}
int main(){
    for(uint16_t n:{uint16_t(128),uint16_t(256)}){
        caseShape({n,n==128?10:5,Shape::Thin,true,9});
        caseShape({n,n==128?10:5,Shape::Radial,true,9});
    }
    for(unsigned mask:{6u,9u}){
        Spec s{8,10,Shape::Diagonal,false,mask};
        auto store=makeStore(s,registry());oracle(store->read(),s,false);
        F6_CHECK(!connected(store->read(),mask==9?Vertex{-1,-1}:Vertex{0,-1},mask==9?Vertex{0,0}:Vertex{-1,0},true));
    }
    negative();lifecycle();
    std::cout<<"F6 PASS "<<checks<<" assertions; portable field only, no UE/Box2D/traversal proof\n";
}
