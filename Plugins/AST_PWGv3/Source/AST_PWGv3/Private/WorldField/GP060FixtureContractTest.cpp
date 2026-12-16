#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "WorldField/Plan/G3GeometryFixture.h"
#include "WorldField/Visual/V1ArtGrid.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP060FixtureContract,"PWGv3.GP060.FixtureContract",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP060FixtureContract::RunTest(const FString&) {
    namespace g=pwg::gp060;
    namespace f=pwg::field;
    const auto biome=g::BiomeConfig::create({1,11,12,100,{7}}, {2,21,22,400,{42}}, 1,200,40,320);
    if (!TestTrue(TEXT("Fixture biome config"),bool(biome))) return false;
    const g::RegionConfig config{{1,2,200,300,42},11,12,13,900};
    f::Config a{1,1,1,20261216,1,10,1,128},b{1,1,1,20261216,1,5,1,256};
    const auto left=g::planRegion(a,config,{-1,-2}), right=g::planRegion(b,config,{0,-2});
    if(!TestTrue(TEXT("Plan both sides in different profiles"),bool(left)&&bool(right))) return false;
    const auto edge=g::canonicalEdge({0,-2},{-1,-2});
    if(!TestTrue(TEXT("Canonical boundary"),bool(edge))) return false;
    const auto portal=g::planPortal(a,config.portals,*edge,0);
    if(!TestTrue(TEXT("Shared portal planned"),bool(portal))) return false;
    TestTrue(TEXT("Shared physical portal appears in both plans"),
        std::count(left->portals.begin(),left->portals.end(),*portal)==1&&
        std::count(right->portals.begin(),right->portals.end(),*portal)==1);
    const auto sa=g::sampleBiome(a,*biome,portal->center.chunk,portal->center.xQ,portal->center.zQ);
    const auto sb=g::sampleBiome(b,*biome,portal->center.chunk,portal->center.xQ,portal->center.zQ);
    TestTrue(TEXT("Same biome sample at portal center"),
        sa&&sb&&sa->depthQ==sb->depthQ&&sa->weightB==sb->weightB);
    const auto larger=g::artGrid(a,{3,10,1}), finer=g::artGrid(b,{3,5,2});
    TestTrue(TEXT("Two visual pitches share the same 1280cm extent"),
        larger&&finer&&larger->pixelsPerChunk==256&&finer->pixelsPerChunk==512);
    const auto registry=f::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    if(!TestTrue(TEXT("Fixture registry"),bool(registry))) return false;
    const g::GeometryFixtureInput terrain{config,7,42,1,1};
    for(const auto& profile:{a,b}) {
        const auto key=portal->center.chunk;
        const auto preceding=g::buildGeometryFixtureChunk(profile,*registry,*biome,terrain,{key.x-1,key.z});
        const auto following=g::buildGeometryFixtureChunk(profile,*registry,*biome,terrain,key);
        const uint16_t at=uint16_t(uint32_t(portal->center.zQ)*profile.side/2560);
        TestTrue(TEXT("Generated terrain has an opening under the surface on both sides"),
            preceding&&following&&(*preceding)->at(profile.side-1,at)==0&&(*following)->at(0,at)==0);
    }
    AddInfo(TEXT("Technical fixture only: no gameplay, authored world, render acceptance or persistence."));
    return true;
}
#endif
