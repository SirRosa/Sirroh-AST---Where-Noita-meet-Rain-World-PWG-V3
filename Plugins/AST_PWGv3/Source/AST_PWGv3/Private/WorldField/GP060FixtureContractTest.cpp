#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "WorldField/Plan/G3GeometryFixture.h"
#include "WorldField/Visual/V1ArtGrid.h"
#include "WorldField/Plan/G6CandidateSpawn.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP060LocalSpawnBudget,"PWGv3.GP060.LocalSpawnBudget",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP060LocalSpawnBudget::RunTest(const FString&) {
    namespace g=pwg::gp060;
    namespace t=pwg::traversal;
    struct Terrain final:t::ClearanceGeometry {
        bool published=true;
        std::vector<t::CollisionEdge> contour{{{100.,0.},{-100.,0.}}};
        t::Availability coverage(const t::Bounds2&,const t::View&)const override{
            return published?t::Availability::Valid:t::Availability::Unavailable;
        }
        t::Interior interior(t::Vec2 p,const t::View&)const override{
            return published?(p.z<0.?t::Interior::Solid:t::Interior::Air):t::Interior::Unknown;
        }
        const std::vector<t::CollisionEdge>& edges()const override{return contour;}
    } small;
    auto large=small;
    for(int i=0;i<1300;++i){
        const double x=2000.+i*10.;large.contour.push_back({{x+5.,0.},{x,0.}});
    }
    const t::View view{{601,1,256,2},1,1,1,true};
    const t::CapsuleProfile body{1,30.,86.,0.};
    const auto old=g::findStandingSpawn(view,body,small,{0.,86.05},25.);
    const auto wide=g::findStandingSpawn(view,body,large,{0.,86.05},25.);
    TestTrue(TEXT("Far contours do not change the witnessed standing location"),
        old&&wide&&old->capsuleCenter.x==wide->capsuleCenter.x&&old->capsuleCenter.z==wide->capsuleCenter.z);
    const auto drop=g::findDescentArrival(view,body,large,{0.,250.},75.,100.,200.);
    TestTrue(TEXT("Local descent retains full capsule validation"),bool(drop));
    large.published=false;
    TestTrue(TEXT("Unpublished occupancy still rejects a spawn"),
        !g::findStandingSpawn(view,body,large,{0.,86.05},25.));
    large.published=true;
    for(int i=0;i<1024;++i)large.contour.push_back({{60.,-20.},{-60.,-20.}});
    TestTrue(TEXT("Local edge limit is still enforced"),
        !g::findStandingSpawn(view,body,large,{0.,86.05},25.));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP060SignedChunkBoundary,"PWGv3.GP060.SignedChunkBoundary",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP060SignedChunkBoundary::RunTest(const FString&) {
    namespace f=pwg::field;
    for(const uint16_t Side:{128,256}){
        for(const int64_t Chunk:{-3,-2,-1,0,1,2}){
            const volatile int64_t Boundary=Chunk*Side;
            const auto At=f::split(Boundary,Side);
            const auto Before=f::split(Boundary-1,Side);
            const auto After=f::split(Boundary+1,Side);
            TestTrue(TEXT("Boundary maps to first cell of the signed owner"),At.first==Chunk&&At.second==0);
            TestTrue(TEXT("Negative and positive seam neighbors do not skip owners"),
                Before.first==Chunk-1&&Before.second==Side-1&&After.first==Chunk&&After.second==1);
        }
        const volatile int64_t Min=INT64_MIN;
        const volatile int64_t Max=INT64_MAX;
        const auto Low=f::split(Min,Side),High=f::split(Max,Side);
        TestTrue(TEXT("Signed bounds retain exact address"),
            Low.first==INT64_MIN/Side&&Low.second==0&&High.first==INT64_MAX/Side&&High.second==Side-1);
    }
    return true;
}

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
