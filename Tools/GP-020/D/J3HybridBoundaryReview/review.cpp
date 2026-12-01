// CP71: only new cross-boundary evidence, not H1 replay or accepted J3 replay.
#include "fixture.h"
#include "HybridPendulum.h"
int main(){
    try{
        Fixture a;
        hybrid::Descriptor d;
        d.epoch=9;d.first=10;d.group=7;d.generation=1;d.feature=42;
        d.geometryRevision=1;d.anchor={200,600};
        auto layout=hybrid::describe(d);
        check("authored full-contact fixture available",bool(layout));
        check("existing field/clock/solver commit with staged H assembly",
              a.init(500,[&](World& w){return hybrid::stage(w,d,9);}));
        auto active=a.runtime->bundle();
        check("actual canonical committed geometry lease",bool(active)&&
              active->bound->id.content.geometryRevision==d.geometryRevision);
        auto r=a.registry();
        r.terrain=active->keys;
        r.geometryRevision=active->bound->id.content.geometryRevision;
        r.originId=active->bound->id.content.origin.revision;
        for(auto& b:layout->bodies)r.bodies.push_back(b.key);
        for(auto& jn:layout->joints)r.joints.push_back(jn.key);
        auto group=layout->group;
        group.id=d.group;group.kind=topology::Assembly::HybridPendulum;
        r.groups.push_back(group);
        auto seed=topology::AuthorityReceipt::capture(*a.clock,r,257);
        check("actual authority captures complete H closure under review patch",bool(seed));
        check("captured group and full-contact body identities",seed->groups.size()==1&&
              seed->groups[0].kind==topology::Assembly::HybridPendulum&&
              seed->bodies.size()==5&&seed->joints.size()==2);
        auto installed=a.installed(c::FieldInstall::Snapshot);
        check("coherent actual field plus portable render witness",installed.coherent());
        wire::Packet p{installed.closure->stamp(),*seed};
        check("actual geometry closure matches complete captured H seed",installed.closure->matches(p));
        const auto frame=a.w.tick(),high=a.w.highWater(),hash=a.w.stateHash();
        const auto boundBefore=a.runtime->bundle();
        check("v1 encode rejects otherwise valid actual H receipt",!wire::encode(p));
        check("existing JointRuntime capture refuses H rather than weakening v1",!a.runtime->capture(r,257));
        check("existing client roster rejects additional unadmitted assembly",!c::matchesRoster(*seed,roster,257));
        auto omitted=r;omitted.groups.clear();
        check("authority refuses orphaned assembly",!topology::AuthorityReceipt::capture(*a.clock,omitted,257));
        // Refusals must not mutate the existing authoritative simulation.
        check("refusals leave clock/world/bound lease intact",a.runtime->healthy()&&a.w.tick()==frame&&
              a.w.highWater()==high&&a.w.stateHash()==hash&&a.runtime->bundle()==boundBefore);
        check("existing common runtime continues after rejected publication",a.step(1)&&a.w.tick()==frame+1);
        std::cout<<"J3_H_BOUNDARY_RESULT "<<total<<"/"<<total<<" PASS\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\nJ3_H_BOUNDARY_FAIL\n";return 1;}
}
