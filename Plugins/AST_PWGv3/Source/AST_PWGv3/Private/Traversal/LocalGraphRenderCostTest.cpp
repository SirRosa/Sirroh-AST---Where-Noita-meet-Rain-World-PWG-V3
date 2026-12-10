#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS && PWGV3_WITH_BOX2D32 && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "RenderingThread.h"
#include "WorldField/PWGv3J1RenderUE.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include "WorldField/Visual/SceneMode.h"

// C19 resource-only test using the real UE renderer and exact same
// physical layout as CP648. Hidden stage / ready / discard / retire;
// deliberately never requests a commit permit or gameplay activation.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGv3LocalGraphRenderCost,
    "PWGv3.GP040.C19.LocalGraphRenderCost",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPWGv3LocalGraphRenderCost::RunTest(const FString&){
    namespace F=pwg::field;namespace A=F::a2;namespace J=pwg::j1;
#define RC(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    RC(IsInGameThread()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstVisual")));
    constexpr unsigned Repeats=8;
    unsigned passed=0;
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(bool dense:{false,true}){
        auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);RC(Scene);
        ON_SCOPE_EXIT {Scene->DestroyWorld(false);};
        auto* Actor=Scene->SpawnActor<AActor>();RC(Actor);
        auto* Root=NewObject<USceneComponent>(Actor);RC(Root);
        Actor->SetRootComponent(Root);Actor->AddInstanceComponent(Root);Root->RegisterComponent();
        auto actorCount=[&](){int count=0;for(TActorIterator<AActor> it(Scene);it;++it)++count;return count;};
        auto componentCount=[&](){TInlineComponentArray<UActorComponent*> components(Actor);return components.Num();};
        const auto actorsBefore=actorCount(),componentsBefore=componentCount();
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
        const auto active=A::scaledfixture::SelectFixture(cfg,resolution);RC(active);
        const auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});RC(reg);
        const int cm=int(cfg.cellCmNumerator);
        F::Chunks chunks;
        for(auto k:active->resident()){
            std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
            for(int z=0;z<cfg.side;++z)for(int x=0;x<cfg.side;++x){
                const int wx=int(k.x)*1280+x*cm,wz=int(k.z)*1280+z*cm;
                const bool platform=((wx>=-330&&wx<-130)||(wx>=130&&wx<330))&&wz>=30&&wz<240;
                const bool islands=dense&&wx>=-720&&wx<720&&(wx+720)%80<20&&
                    ((wz>=500&&wz<520)||(wz>=560&&wz<580));
                cells[size_t(z)*cfg.side+x]=(platform||(wz>=20&&wz<30)||islands)?7:0;
            }
            auto ch=F::Chunk::create({k,1,1},cfg.side,std::move(cells),*reg);RC(ch);
            chunks.emplace(k,std::move(ch));
        }
        std::thread task;
        auto field=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},false,{},10000,*active);
        ON_SCOPE_EXIT {if(task.joinable())task.join();};
        RC(field);
        const auto initial=field->diagnosticRoot();
        const J::Origin origin{{0,0},1,2};
        const J::RequestKey key{17,1,9,0};
        RC(field->beginInitial(9,origin,A::scaledfixture::FixtureLimits(*active)).code==J::Code::Pending);
        task.join();
        auto candidate=field->poll(key);RC(candidate.code==J::Code::Ok&&candidate.lease);
        const auto runs=candidate.lease->totalRuns;
        RC(runs==(dense?156u:12u));
        auto render=PWGv3J1UE::CreateReplicaRenderer(*Actor,*active);RC(render);
        std::vector<double> stageTimes,readyTimes,retireTimes;
        size_t textureBytes=0,meshBytes=0,textureResourceBytes=0;
        int32 triangles=0,visibleComponents=0;
        for(unsigned n=0;n<Repeats+1;++n){
            const auto begin=FPlatformTime::Seconds();
            auto stage=render->stage(candidate.lease);
            const double stageMs=(FPlatformTime::Seconds()-begin)*1000.;
            RC(stage.code==J::Code::Ok&&stage.token);
            // Synchronous fence only in this isolated automation measurement,
            // never in the runtime renderer. No display receipt is minted.
            const auto readyBegin=FPlatformTime::Seconds();
            FlushRenderingCommands();
            const auto ready=render->pollReady(*stage.token);
            const double readyMs=(FPlatformTime::Seconds()-readyBegin)*1000.;
            RC(ready==J::Code::Ok);
            RC(render->observeCommitted().code==J::Code::NotReady);
            TInlineComponentArray<UStaticMeshComponent*> comps(Actor);
            RC(comps.Num()==int32(active->owners().size()+1)&&actorCount()==actorsBefore);
            RC(componentCount()==componentsBefore+comps.Num());
            size_t tex=0,mesh=0,texResource=0;int32 tri=0,queryCount=0,quads=0;
            for(auto* c:comps){
                RC(c&&c->IsRegistered()&&!c->IsVisible()&&c->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
                if(c->ComponentHasTag(TEXT("PWGv3AstQuery"))){
                    UStaticMesh* m=c->GetStaticMesh();RC(m&&m->GetBodySetup());
                    ++queryCount;tri=m->GetNumTriangles(0);mesh=m->GetResourceSizeBytes(EResourceSizeMode::Exclusive);
                }else{
                    ++quads;UTexture* raw=nullptr;auto* mat=c->GetMaterial(0);
                    RC(mat&&mat->GetTextureParameterValue(FHashedMaterialParameterInfo(FName(TEXT("TerrainColor"))),raw));
                    auto* t=Cast<UTexture2D>(raw);
                    RC(t&&t->GetSizeX()==resolution&&t->GetSizeY()==resolution&&t->GetPlatformData()&&t->GetPlatformData()->Mips.Num()==1);
                    tex+=size_t(t->GetPlatformData()->Mips[0].BulkData.GetBulkDataSize());
                    texResource+=t->GetResourceSizeBytes(EResourceSizeMode::Exclusive);
                }
            }
            RC(queryCount==1&&quads==int32(active->owners().size())&&tri==int32(2*runs));
            RC(tex==size_t(resolution)*resolution*4*active->owners().size());
            textureBytes=tex;meshBytes=mesh;textureResourceBytes=texResource;triangles=tri;visibleComponents=comps.Num();
            const auto retireBegin=FPlatformTime::Seconds();
            render->discard(*stage.token);stage.token.reset();
            auto retired=render->pollRetirement();
            if(retired==J::Code::Pending){FlushRenderingCommands();retired=render->pollRetirement();}
            RC(retired==J::Code::Ok&&actorCount()==actorsBefore&&componentCount()==componentsBefore);
            for(auto* c:comps)RC(!c->IsRegistered());
            RC(render->observeCommitted().code==J::Code::NotReady);
            if(n){stageTimes.push_back(stageMs);readyTimes.push_back(readyMs);retireTimes.push_back((FPlatformTime::Seconds()-retireBegin)*1000.);}
        }
        const auto accounting=field->accounting();RC(accounting&&accounting->contentCount==1);
        const auto contentBytes=candidate.lease->chargedBytes;
        std::weak_ptr<const J::ContentView> weak=candidate.lease;
        render.reset();candidate.lease.reset();
        RC(field->cancel(key)==J::Code::Cancelled&&weak.expired());
        const auto after=field->accounting();RC(after&&after->contentCount==0&&field->diagnosticRoot()==initial);
        auto p95=[](std::vector<double>& values){std::sort(values.begin(),values.end());return values[size_t(std::ceil(.95*values.size()))-1];};
        AddInfo(FString::Printf(TEXT("C19_RENDER resolution=%u dense=%d runs=%llu actors=%d components_base=%d components_added=%d query_triangles=%d texture_bulk_bytes=%llu texture_resource_bytes=%llu mesh_resource_bytes=%llu content_charge_bytes=%llu root_charge_bytes=%llu samples=%u stage_p95_ms=%.6f fence_p95_ms=%.6f retire_p95_ms=%.6f retained_components=0 retained_content=0"),
            unsigned(resolution),int(dense),(unsigned long long)runs,actorsBefore,componentsBefore,visibleComponents,triangles,
            (unsigned long long)textureBytes,(unsigned long long)textureResourceBytes,(unsigned long long)meshBytes,
            (unsigned long long)contentBytes,(unsigned long long)accounting->rootChargeBytes,Repeats,
            p95(stageTimes),p95(readyTimes),p95(retireTimes)));
        ++passed;
    }
#undef RC
    return TestEqual(TEXT("same-area UE resource staging and retirement, both profiles"),passed,4u);
}
#endif
