#include "TerrainBoundary32.h"
#include <iostream>
using namespace d32;
namespace f=pwg::field;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t id){return {9,id};}
int main(){
    f::Config cfg;cfg.world=1;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{1,1,1,1000,1,0,0,true}});
    if(!reg)return 1;
    f::Chunks chunks;
    for(int z=-2;z<=1;++z)for(int x=-1;x<=2;++x){
        f::Key c{x,z};std::vector<f::MaterialId> cells(128*128);
        if(z==-1&&(x==0||x==1))for(int i=0;i<128;++i)cells[127*128+i]=1;
        auto chunk=f::Chunk::create({c,1,1},128,std::move(cells),*reg);
        if(!chunk)return 1;chunks.emplace(c,chunk);
    }
    auto field=f::FieldStore::create(cfg,reg,std::move(chunks));if(!field)return 1;
    World world(9,4,8*1024*1024,61);
    if(!world.capsule(k(1),{1280,120},30,80,80)||!world.capsule(k(2),{400,120},30,80,80)||
       !world.setPawn(k(1))||!world.setPawn(k(2)))return 1;
    Session session(world,9,{k(1),k(2)});Coordinator clock(session,9,500);
    terrain::Boundary boundary(clock,*field,{{0,0},1,2});
    std::vector<Event> events;
    auto old=field->read();auto init=field->prepare(old,1,1,{},{{0,-1},{1,-1},{0,0},{1,0}});
    check("actual A3 canonical geometry prepared",init.error==f::PublishError::None);if(init.error!=f::PublishError::None)return 1;
    auto h0=world.stateHash();
    check("reject wrong job without world or field mutation",!boundary.install(init.prepared,0,events)&&world.stateHash()==h0&&field->read()==old);
    check("actual FieldStore and same-world one-sided collision installed",boundary.install(init.prepared,1,events)&&world.tick()==0&&clock.nextNative()==500&&field->read()==init.prepared.preview());
    auto original=boundary.collisionKeys();
    check("exact two chunks no duplicated shared edge",original.size()==6);
    bool bindings=true;for(auto id:original)bindings&=world.bindingValid(id);
    check("all generated solver records bound",bindings);
    check("duplicate transaction rejected",!boundary.install(init.prepared,1,events));
    bool ok=true;int contacts=0;
    for(int i=0;i<60;++i){if(!clock.advance(clock.nextNative(),events)){ok=false;break;}for(auto id:original)contacts+=world.pair(k(1),id).points;}
    auto before1=world.pose(k(1)),before2=world.pose(k(2));
    std::cout<<"supported_seam_z_cm="<<before1.p.z<<" supported_peer_z_cm="<<before2.p.z<<" contacts="<<contacts<<" runs="<<original.size()<<"\n";
    check("actual seam capsule supported by oriented floor",ok&&contacts>0&&std::abs(before1.p.z-80)<2&&world.ground(k(1)).support!=Key{});
    check("other capsule supported",std::abs(before2.p.z-80)<2&&world.ground(k(2)).support!=Key{});
    auto base=field->read();
    // Destroy 20 cells on each side of the actual chunk seam, a 4m gap.
    f::Edit left{base->chunks().at({0,-1})->stamp(),{}},right{base->chunks().at({1,-1})->stamp(),{}};
    for(uint16_t i=108;i<128;++i)left.cells.push_back({i,127,0});
    for(uint16_t i=0;i<20;++i)right.cells.push_back({i,127,0});
    const auto at=world.tick(),rev=world.rev(),hash=world.stateHash();
    const auto history=world.historyCount();const auto native=clock.nextNative();
    auto edit=field->prepare(base,2,at+1,{left,right});
    check("actual edit has both owners and halos rebuilt",edit.error==f::PublishError::None&&edit.prepared.preview()->derived({0,-1})!=base->derived({0,-1})&&edit.prepared.preview()->derived({1,-1})!=base->derived({1,-1}));
    auto oldEvents=events;
    check("queued peer input survives publication",clock.submit(native,{k(2),0,0,false})==SubmitResult::Accepted);
    check("injected removal rolls back actual world and canonical field",!boundary.install(edit.prepared,2,events,true)&&field->read()==base&&world.stateHash()==hash&&world.rev()==rev&&world.tick()==at&&world.historyCount()==history&&boundary.collisionKeys()==original&&events==oldEvents);
    bindings=true;for(auto id:original)bindings&=world.bindingValid(id);
    check("restored terrain record binding",bindings);
    check("real destruction publishes without extra solver tick",boundary.install(edit.prepared,2,events)&&field->read()==edit.prepared.preview()&&boundary.installedTransaction()==2&&world.tick()==at&&clock.nextNative()==native);
    bool removed=true;for(auto id:original)removed&=!world.valid(id);
    check("old collision keys retired and history barrier",removed&&world.historyCount()==1&&world.confirmedFrame()==at&&session.confirmedTick()==at&&!world.restore(at-1));
    check("same coordinator consumes queued peer",clock.advance(native,events)&&clock.lastUsed().size()==2&&!clock.lastUsed()[1].missing);
    std::vector<uint64_t> hashes;
    for(int i=0;i<20;++i){if(!clock.advance(clock.nextNative(),events))return 1;hashes.push_back(world.stateHash());}
    auto after1=world.pose(k(1)),after2=world.pose(k(2));
    std::cout<<"destroyed_floor_drop_cm="<<before1.p.z-after1.p.z<<" unaffected_peer_delta_cm="<<after2.p.z-before2.p.z<<" new_runs="<<boundary.collisionKeys().size()<<"\n";
    check("actual capsule falls through removed ground",before1.p.z-after1.p.z>30&&world.ground(k(1)).support==Key{});
    check("unaffected peer still supported",std::abs(after2.p.z-before2.p.z)<2&&world.ground(k(2)).support!=Key{});
    std::vector<uint64_t> replay;
    check("same-world exact post-destruction replay",session.correct(at+2,{k(1),0,0,false},&replay)&&replay==hashes);
    bindings=true;for(auto id:boundary.collisionKeys())bindings&=world.bindingValid(id);
    check("post-replay terrain bindings",bindings);
    // Adding the floor back is deliberately not supported by this scoped seam.
    auto root=field->read();f::Edit addBack{root->chunks().at({0,-1})->stamp(),{{127,127,1}}};
    auto denied=field->prepare(root,3,world.tick()+1,{addBack});auto h1=world.stateHash();
    check("unsupported solid addition fails closed",denied.error==f::PublishError::None&&!boundary.install(denied.prepared,3,events)&&world.stateHash()==h1&&field->read()==root);
    check("stale edit cannot republish",!boundary.install(edit.prepared,3,events)&&field->read()==root);
    std::cout<<"TERRAIN_SEAM_RESULT "<<total-fail<<"/"<<total<<" PASS\n";return fail?1:0;
}
