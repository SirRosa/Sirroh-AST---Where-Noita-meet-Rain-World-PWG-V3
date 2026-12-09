from pathlib import Path
import hashlib,json
root=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
o=Path(r'D:/0 Sirro/Reports/GP-040-A/CP461');o.mkdir(exist_ok=False)
rel='Private/Physics2D/GP020D32/Runtime32.inl';raw=(root/rel).read_bytes();s=raw.decode().replace('\r\n','\n')
def repl(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
repl('#include "DefaultMovementSet/MovementModifiers/StanceModifier.h"','#include "DefaultMovementSet/MovementModifiers/StanceModifier.h"\n#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"\n#include "EngineUtils.h"\n#include "HAL/PlatformMemory.h"')
repl('namespace {\n// Same exact obstacle inventory', '''namespace {
// Opt-in evidence from the admitted pawn's actual Mover settings and
// captured catalogue, never from defaults or terrain resolution. No state
// is written, no profile ID is minted here, no persistent graph is retained.
void TraceGP040Capability32(APawn& Pawn,uint64 Player,uint64 Generation,
    const TArray<pwg::traversal::FNativeAstCatchDefinition>& Entries){
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CapabilityMetrics")))return;
    const auto* M=Pawn.FindComponentByClass<UMoverComponent>();
    const auto* Settings=M?M->FindSharedSettings<UCommonLegacyMovementSettings>():nullptr;
    const auto* Cap=Pawn.FindComponentByClass<UCapsuleComponent>();
    const bool Valid=Settings&&Cap&&FMath::IsFinite(Settings->MaxSpeed)&&FMath::IsFinite(Settings->JumpUpwardsSpeed);
    if(!Valid){
        UE_LOG(LogGP020C,Display,TEXT("GP040_CAPABILITY_UNAVAILABLE player=%llu generation=%llu role=%d"),Player,Generation,int32(Pawn.GetLocalRole()));
        return;
    }
    UE_LOG(LogGP020C,Display,TEXT("GP040_CAPABILITY pawn=%s player=%llu generation=%llu role=%d settings=%s radius_cm=%.6f half_cm=%.6f max_speed=%.6f jump=%.6f slope_cos=%.6f step_cm=%.6f floor_cm=%.6f perch_cm=%.6f accel=%.6f decel=%.6f friction=%.6f upright=%d base_rotation_ignored=%d"),
        *Pawn.GetName(),Player,Generation,int32(Pawn.GetLocalRole()),*Settings->GetClass()->GetPathName(),
        Cap->GetScaledCapsuleRadius(),Cap->GetScaledCapsuleHalfHeight(),Settings->MaxSpeed,Settings->JumpUpwardsSpeed,
        Settings->MaxWalkSlopeCosine,Settings->MaxStepHeight,Settings->FloorSweepDistance,Settings->PerchRadiusThreshold,
        Settings->Acceleration,Settings->Deceleration,Settings->GroundFriction,int32(Settings->bShouldRemainVertical),int32(Settings->bIgnoreBaseRotation));
    for(const auto& Row:Entries){
        const auto& D=Row.Definition;
        UE_LOG(LogGP020C,Display,TEXT("GP040_CAPABILITY_ROW player=%llu role=%d id=%llu profile=%llu revision=%llu asset=%llu asset_rev=%llu side=%d style=%u radius_cm=%.6f half_cm=%.6f reach_x=%.6f reach_z=%.6f clip_length=%.6f warp_start=%.6f warp_end=%.6f force=%.6f max_error=%.6f"),
            Player,int32(Pawn.GetLocalRole()),D.id,D.profile,D.revision,D.asset,D.assetRevision,Row.OutwardSide,
            unsigned(Row.Candidate.ClimbStyle),Row.RadiusCm,Row.HalfHeightCm,D.gripOffsets[1].x,D.gripOffsets[1].z,
            D.length,Row.Warp.WindowStart,Row.Warp.WindowEnd,D.limits[1].maxForceKgCmS2,D.limits[1].maxGripErrorCm);
    }
    uint64 Actors=0,Components=0,Primitives=0,Registered=0;
    for(TActorIterator<AActor> It(Pawn.GetWorld());It;++It){
        if(!IsValid(*It)||It->IsActorBeingDestroyed())continue;
        ++Actors;TInlineComponentArray<UActorComponent*> All(*It);
        for(const auto* C:All)if(IsValid(C)){
            ++Components;Registered+=uint64(C->IsRegistered());
            Primitives+=uint64(C->IsA<UPrimitiveComponent>());
        }
    }
    const auto Mem=FPlatformMemory::GetStats();
    UE_LOG(LogGP020C,Display,TEXT("GP040_WORLD_CENSUS player=%llu role=%d actors=%llu components=%llu primitives=%llu registered=%llu used_physical=%llu peak_physical=%llu used_virtual=%llu"),
        Player,int32(Pawn.GetLocalRole()),Actors,Components,Primitives,Registered,
        (unsigned long long)Mem.UsedPhysical,(unsigned long long)Mem.PeakUsedPhysical,(unsigned long long)Mem.UsedVirtual);
}
// Same exact obstacle inventory''')
repl('        V.CatchCaptureAttempted=true;\n        UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_CATALOGUE role=authority','        V.CatchCaptureAttempted=true;\n        TraceGP040Capability32(*Pawn,uint64(V.PlayerId),uint64(V.PawnEpoch),V.CatchCatalogue);\n        UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_CATALOGUE role=authority')
repl('            Out.Attempted=true;Out.Player=M.player;Out.Generation=M.generation;\n            UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_CATALOGUE role=client','            Out.Attempted=true;Out.Player=M.player;Out.Generation=M.generation;\n            TraceGP040Capability32(*Pawn,M.player,M.generation,Out.Entries);\n            UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_CATALOGUE role=client')
repl('        auto Binding=[&](d32::Key K){return Solver->bindingValid(K);};\n        if(Grounded){','''        auto Binding=[&](d32::Key K){return Solver->bindingValid(K);};
        const bool Metrics=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CapabilityMetrics"));
        auto TraceGraph=[&](const std::optional<W::NativeCatchGraph>& Graph,const T::ActionDefinition& Def,double Start){
            if(!Metrics)return;
            uint64 Nodes=0,Edges=0,Deps=0,VisibleBytes=0;
            if(Graph){
                Nodes=Graph->nodes().size();Edges=Graph->edges().size();
                VisibleBytes=Graph->nodes().capacity()*sizeof(W::NativeCatchGraph::Node)+Graph->edges().capacity()*sizeof(W::NativeCatchGraph::Edge);
                for(const auto& Edge:Graph->edges()){Deps+=Edge.dependencies.size();VisibleBytes+=Edge.dependencies.capacity()*sizeof(pwg::j1::OwnerManifest);}
            }
            UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_GRAPH_COST player=%d tick=%llu profile=%llu asset=%llu segments=%u bodies=%u nodes=%llu edges=%llu deps=%llu graph_visible_bytes=%llu query_ms=%.6f valid=%d"),
                V.PlayerId,Tick,Def.profile,Def.asset,unsigned(Receipt->seed.segments.size()),unsigned(Receipt->seed.bodies.size()),
                Nodes,Edges,Deps,VisibleBytes,(FPlatformTime::Seconds()-Start)*1000.,int32(bool(Graph)));
        };
        if(Grounded){''')
repl('''                const auto Graph=W::NativeCatchGraph::build({Row.Definition,Row.Required,Row.Grips},*Closure,
                    *NativeObjectContract,*Receipt,Roster,uint64(V.PlayerId),Field,Coverage,Binding,Ground.support);
                if(!Graph)continue;''','''                const double Start=Metrics?FPlatformTime::Seconds():0.;
                const auto Graph=W::NativeCatchGraph::build({Row.Definition,Row.Required,Row.Grips},*Closure,
                    *NativeObjectContract,*Receipt,Roster,uint64(V.PlayerId),Field,Coverage,Binding,Ground.support);
                TraceGraph(Graph,Row.Definition,Start);
                if(!Graph)continue;''')
repl('''            const auto Graph=W::NativeCatchGraph::build({Def->Definition,Def->Required,Def->Grips},*Closure,
                *NativeObjectContract,*Receipt,Roster,uint64(V.PlayerId),Field,Coverage,Binding);
            if(!Graph)continue;''','''            const double Start=Metrics?FPlatformTime::Seconds():0.;
            const auto Graph=W::NativeCatchGraph::build({Def->Definition,Def->Required,Def->Grips},*Closure,
                *NativeObjectContract,*Receipt,Roster,uint64(V.PlayerId),Field,Coverage,Binding);
            TraceGraph(Graph,Def->Definition,Start);
            if(!Graph)continue;''')
a=o/'preimage'/rel;b=o/'staged'/rel
a.parent.mkdir(parents=True,exist_ok=True);b.parent.mkdir(parents=True,exist_ok=True)
a.write_bytes(raw);b.write_bytes((s.replace('\n','\r\n') if b'\r\n' in raw else s).encode())
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
(o/'staged-pins.json').write_text(json.dumps({rel:{'preimage':sha(a),'staged':sha(b)}},indent=2))
print('CP461 read-only instrumentation staged, not installed or compiled')
