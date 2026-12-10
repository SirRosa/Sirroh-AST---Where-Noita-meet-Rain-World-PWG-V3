// Opt-in observation of the original evaluated rig, not a second IK writer.
// Included inside NativeAstBlueprintBridge.cpp's anonymous namespace.
// The exact UE 5.8 reflected schema avoids a new ControlRig module dependency.
constexpr TCHAR OriginalRigClass[]=TEXT("/AST_ParkourSystem/Character/Animation/Rigs/CR_ParkourIK.CR_ParkourIK_C");
constexpr TCHAR OriginalRigNode[]=TEXT("/Script/ControlRig.AnimNode_ControlRig");
constexpr TCHAR RigHierarchyClass[]=TEXT("/Script/ControlRig.RigHierarchy");
constexpr TCHAR RigElementKeyType[]=TEXT("/Script/ControlRig.RigElementKey");
const FStructProperty* OriginalRigNodeField(const UClass* Class){
    const FStructProperty* Found=nullptr;
    for(TFieldIterator<FStructProperty> It(Class);It;++It){
        const auto* P=*It;
        if(!P->Struct||P->Struct->GetPathName()!=OriginalRigNode)continue;
        if(Found||P->ArrayDim!=1)return nullptr;
        Found=P;
    }
    return Found;
}
const UFunction* NativeGetter(const UClass* Class,const TCHAR* Name,int32 NumParms){
    const auto* F=Class?Class->FindFunctionByName(Name):nullptr;
    return F&&F->NumParms==NumParms&&F->HasAnyFunctionFlags(FUNC_Native)&&
        !F->HasAnyFunctionFlags(FUNC_Net)?F:nullptr;
}
struct FRigWitnessSchema {
    const UFunction* Index=nullptr;
    const UFunction* Transform=nullptr;
    const FStructProperty* Key=nullptr;
    const FNameProperty* KeyName=nullptr;
    const FProperty* KeyKind=nullptr;
    const FIntProperty* IndexOut=nullptr;
    const FIntProperty* TransformIndex=nullptr;
    const FBoolProperty* Initial=nullptr;
    const FStructProperty* TransformOut=nullptr;
    bool Read(const UClass* Class){
        if(!Class||Class->GetPathName()!=RigHierarchyClass)return false;
        Index=NativeGetter(Class,TEXT("GetIndex_ForBlueprint"),2);
        Transform=NativeGetter(Class,TEXT("GetGlobalTransformByIndex"),3);
        if(!Index||!Transform)return false;
        Key=FindFProperty<FStructProperty>(Index,TEXT("InKey"));
        IndexOut=CastField<FIntProperty>(Index->GetReturnProperty());
        TransformIndex=FindFProperty<FIntProperty>(Transform,TEXT("InElementIndex"));
        Initial=FindFProperty<FBoolProperty>(Transform,TEXT("bInitial"));
        TransformOut=CastField<FStructProperty>(Transform->GetReturnProperty());
        if(!Key||!Key->Struct||Key->Struct->GetPathName()!=RigElementKeyType||!IndexOut||
           !TransformIndex||!Initial||!TransformOut||TransformOut->Struct!=TBaseStructure<FTransform>::Get())return false;
        KeyName=FindFProperty<FNameProperty>(Key->Struct,TEXT("Name"));
        KeyKind=FindFProperty<FProperty>(Key->Struct,TEXT("Type"));
        return KeyName&&EnumNamed(const_cast<FProperty*>(KeyKind),TEXT("Control"))==4&&
            EnumNamed(const_cast<FProperty*>(KeyKind),TEXT("Bone"))==1;
    }
    bool Get(UObject& Hierarchy,FName Name,uint8 Kind,FTransform& Out)const{
        FStructOnScope IndexArgs(Index);
        void* Data=Key->ContainerPtrToValuePtr<void>(IndexArgs.GetStructMemory());
        KeyName->SetPropertyValue_InContainer(Data,Name);
        if(const auto* E=CastField<FEnumProperty>(KeyKind))
            E->GetUnderlyingProperty()->SetIntPropertyValue(E->ContainerPtrToValuePtr<void>(Data),uint64(Kind));
        else if(const auto* B=CastField<FByteProperty>(KeyKind))B->SetPropertyValue_InContainer(Data,Kind);
        else return false;
        Hierarchy.ProcessEvent(const_cast<UFunction*>(Index),IndexArgs.GetStructMemory());
        const int32 Id=IndexOut->GetPropertyValue_InContainer(IndexArgs.GetStructMemory());
        if(Id<0)return false; // absent element never becomes identity evidence
        FStructOnScope TransformArgs(Transform);
        TransformIndex->SetPropertyValue_InContainer(TransformArgs.GetStructMemory(),Id);
        Initial->SetPropertyValue_InContainer(TransformArgs.GetStructMemory(),false);
        Hierarchy.ProcessEvent(const_cast<UFunction*>(Transform),TransformArgs.GetStructMemory());
        Out=*TransformOut->ContainerPtrToValuePtr<FTransform>(TransformArgs.GetStructMemory());
        return !Out.ContainsNaN()&&Out.GetRotation().IsNormalized();
    }
};
bool ReadRigScalar(const UStruct* Type,const void* Container,const TCHAR* Name,double& Value){
    const auto* P=FindFProperty<FNumericProperty>(Type,Name);
    if(!P||!P->IsFloatingPoint())return false;
    Value=P->GetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(Container));
    return FMath::IsFinite(Value);
}
bool ReadRigVector(const UObject& Rig,const TCHAR* Name,FVector& Value){
    const auto* P=FindFProperty<FStructProperty>(Rig.GetClass(),Name);
    if(!P||P->Struct!=TBaseStructure<FVector>::Get())return false;
    Value=*P->ContainerPtrToValuePtr<FVector>(&Rig);return !Value.ContainsNaN();
}
UObject* OriginalRigInstance(UAnimInstance& Anim,const FStructProperty*& Node,const void*& NodeData){
    Node=OriginalRigNodeField(Anim.GetClass());
    if(!Node)return nullptr;
    NodeData=Node->ContainerPtrToValuePtr<void>(&Anim);
    const auto* Object=FindFProperty<FObjectPropertyBase>(Node->Struct,TEXT("ControlRig"));
    auto* Rig=Object?Object->GetObjectPropertyValue_InContainer(NodeData):nullptr;
    return IsValid(Rig)&&Rig->GetClass()->GetPathName()==OriginalRigClass?Rig:nullptr;
}
bool ReadRigClock(UObject* Rig,double& Time){
    const auto* Fn=IsValid(Rig)?NativeGetter(Rig->GetClass(),TEXT("GetAbsoluteTime"),1):nullptr;
    const auto* Ret=Fn?CastField<FNumericProperty>(Fn->GetReturnProperty()):nullptr;
    if(!Ret||!Ret->IsFloatingPoint())return false;
    FStructOnScope Args(Fn);
    Rig->ProcessEvent(const_cast<UFunction*>(Fn),Args.GetStructMemory());
    Time=Ret->GetFloatingPointPropertyValue(Ret->ContainerPtrToValuePtr<void>(Args.GetStructMemory()));
    return FMath::IsFinite(Time);
}
// The authored main graph runs Procedural_Feet AFTER ABP_ParkourIK.
// Read its actual configured LegIK targets; never write a downstream node
// or infer active evaluation solely from its alpha. The mesh's final FK,
// IK and distal foot bones distinguish later pose transfer from solver error.
void ObserveNativeFootTransfer(UAnimInstance& Anim,const USkeletalMeshComponent& Mesh,
    UObject& Hierarchy,const FRigWitnessSchema& Schema,FName Foot,const FTransform& RigFoot,const FTransform& MeshFoot){
    const auto World=Mesh.GetComponentTransform();
    const FName Ball(Foot==FName(TEXT("foot_l"))?TEXT("ball_l"):TEXT("ball_r"));
    const bool bMeshBall=Mesh.GetBoneIndex(Ball)!=INDEX_NONE;
    FTransform RigBall;
    const bool bRigBall=Schema.Get(Hierarchy,Ball,1,RigBall);
    const auto MeshBall=bMeshBall?Mesh.GetSocketTransform(Ball,RTS_Component):FTransform::Identity;
    UE_LOG(LogTemp,Display,TEXT("GP040_AST_FOOT_CHAIN pawn=%s frame=%llu limb=%s ball=%s rig_ball_valid=%d mesh_ball_valid=%d rig_ankle_world=%s mesh_ankle_world=%s rig_ball_world=%s mesh_ball_world=%s ball_output_cm=%.6f"),
        *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)GFrameCounter,*Foot.ToString(),*Ball.ToString(),
        int32(bRigBall),int32(bMeshBall),*World.TransformPosition(RigFoot.GetLocation()).ToString(),*World.TransformPosition(MeshFoot.GetLocation()).ToString(),
        *(bRigBall?World.TransformPosition(RigBall.GetLocation()):FVector::ZeroVector).ToString(),
        *(bMeshBall?World.TransformPosition(MeshBall.GetLocation()):FVector::ZeroVector).ToString(),
        bRigBall&&bMeshBall?FVector::Dist(RigBall.GetLocation(),MeshBall.GetLocation()):-1.);
    TArray<const UAnimInstance*> Owners;
    if(const auto* Main=Mesh.GetAnimInstance())Owners.AddUnique(Main);
    for(const auto* Linked:Mesh.GetLinkedAnimInstances())if(Linked)Owners.AddUnique(Linked);
    int32 Matches=0;
    for(const auto* Owner:Owners){
        if(!IsValid(Owner)||Owner==&Anim)continue;
        for(TFieldIterator<FStructProperty> It(Owner->GetClass());It;++It){
            const auto* Node=*It;
            if(!Node->Struct||Node->ArrayDim!=1||Node->Struct->GetPathName()!=TEXT("/Script/AnimGraphRuntime.AnimNode_LegIK"))continue;
            const auto* Legs=FindFProperty<FArrayProperty>(Node->Struct,TEXT("LegsDefinition"));
            const auto* Leg=Legs?CastField<FStructProperty>(Legs->Inner):nullptr;
            const auto* FK=Leg?FindFProperty<FStructProperty>(Leg->Struct,TEXT("FKFootBone")):nullptr;
            const auto* IK=Leg?FindFProperty<FStructProperty>(Leg->Struct,TEXT("IKFootBone")):nullptr;
            const auto* FKName=FK?FindFProperty<FNameProperty>(FK->Struct,TEXT("BoneName")):nullptr;
            const auto* IKName=IK?FindFProperty<FNameProperty>(IK->Struct,TEXT("BoneName")):nullptr;
            if(!FKName||!IKName)continue;
            const void* Data=Node->ContainerPtrToValuePtr<void>(Owner);
            FScriptArrayHelper Array(Legs,Legs->ContainerPtrToValuePtr<void>(Data));
            if(Array.Num()>16)continue;
            double Alpha=-1.,ActualAlpha=-1.;
            const bool bAlpha=ReadRigScalar(Node->Struct,Data,TEXT("Alpha"),Alpha);
            const bool bActual=ReadRigScalar(Node->Struct,Data,TEXT("ActualAlpha"),ActualAlpha);
            for(int32 I=0;I<Array.Num();++I){
                const auto* Row=Array.GetRawPtr(I);
                const auto FKValue=FKName->GetPropertyValue_InContainer(FK->ContainerPtrToValuePtr<void>(Row));
                if(FKValue!=Foot)continue;
                const auto IKValue=IKName->GetPropertyValue_InContainer(IK->ContainerPtrToValuePtr<void>(Row));
                ++Matches;
                const bool bMeshIK=!IKValue.IsNone()&&Mesh.GetBoneIndex(IKValue)!=INDEX_NONE;
                const auto MeshIK=bMeshIK?Mesh.GetSocketTransform(IKValue,RTS_Component):FTransform::Identity;
                FTransform RigIK;
                const bool bRigIK=!IKValue.IsNone()&&Schema.Get(Hierarchy,IKValue,1,RigIK);
                UE_LOG(LogTemp,Display,TEXT("GP040_AST_FOOT_LEGIK pawn=%s frame=%llu limb=%s owner=%s node=%s ik_bone=%s alpha_valid=%d alpha=%.6f actual_alpha_valid=%d actual_alpha=%.6f rig_ik_valid=%d mesh_ik_valid=%d rig_ik_world=%s mesh_ik_world=%s rig_fk_to_ik_cm=%.6f mesh_fk_to_ik_cm=%.6f rig_ik_to_mesh_fk_cm=%.6f"),
                    *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)GFrameCounter,*Foot.ToString(),
                    *Owner->GetClass()->GetPathName(),*Node->GetName(),*IKValue.ToString(),int32(bAlpha),Alpha,int32(bActual),ActualAlpha,
                    int32(bRigIK),int32(bMeshIK),
                    *(bRigIK?World.TransformPosition(RigIK.GetLocation()):FVector::ZeroVector).ToString(),
                    *(bMeshIK?World.TransformPosition(MeshIK.GetLocation()):FVector::ZeroVector).ToString(),
                    bRigIK?FVector::Dist(RigFoot.GetLocation(),RigIK.GetLocation()):-1.,
                    bMeshIK?FVector::Dist(MeshFoot.GetLocation(),MeshIK.GetLocation()):-1.,
                    bRigIK?FVector::Dist(RigIK.GetLocation(),MeshFoot.GetLocation()):-1.);
            }
        }
    }
    if(!Matches)UE_LOG(LogTemp,Display,TEXT("GP040_AST_FOOT_LEGIK_UNAVAILABLE pawn=%s frame=%llu limb=%s reason=no_configured_fk_binding"),
        *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)GFrameCounter,*Foot.ToString());
}
bool ObserveOriginalRig(UAnimInstance& Anim,const FPWGv3AstVisual& Visual,const TCHAR*& Reason){
    const auto* Mesh=Anim.GetSkelMeshComponent();
    Reason=TEXT("linked_owner_or_evaluation");
    if(!IsInGameThread()||!Mesh||Mesh->IsRunningParallelEvaluation()||!Anim.IsInitialized()||
       !Mesh->GetLinkedAnimInstances().Contains(&Anim)||!Visual.bAttached||Visual.IKWeight!=1.f)return false;
    const FStructProperty* Node=nullptr;const void* NodeData=nullptr;
    auto* Rig=OriginalRigInstance(Anim,Node,NodeData);
    Reason=TEXT("original_rig_instance");
    if(!Rig)return false;
    // Compare the actual consumed root to the sample submitted for THIS
    // finalization, not to the subsequent physics anchor of a moving body.
    Reason=TEXT("root_schema_or_sample_mismatch");
    const auto* Root=FindFProperty<FStructProperty>(Rig->GetClass(),TEXT("Climb Point Transform"));
    if(!Root||Root->Struct!=TBaseStructure<FTransform>::Get())return false;
    const auto ActualRoot=*Root->ContainerPtrToValuePtr<FTransform>(Rig);
    UE_LOG(LogTemp,Display,TEXT("GP040_AST_RIG_ROOT pawn=%s frame=%llu submitted=%s actual=%s delta_cm=%.6f"),
        *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)GFrameCounter,*Visual.ClimbPoint.ToString(),
        *ActualRoot.ToString(),FVector::Dist(Visual.ClimbPoint.GetLocation(),ActualRoot.GetLocation()));
    if(!ActualRoot.Equals(Visual.ClimbPoint,.01))return false;
    Reason=TEXT("hierarchy_getter");
    const auto* Get=NativeGetter(Rig->GetClass(),TEXT("GetHierarchy"),1);
    const auto* Ret=Get?CastField<FObjectPropertyBase>(Get->GetReturnProperty()):nullptr;
    if(!Ret||!Ret->PropertyClass||Ret->PropertyClass->GetPathName()!=RigHierarchyClass)return false;
    FStructOnScope Args(Get);Rig->ProcessEvent(const_cast<UFunction*>(Get),Args.GetStructMemory());
    auto* Hierarchy=Ret->GetObjectPropertyValue_InContainer(Args.GetStructMemory());
    FRigWitnessSchema Schema;
    Reason=TEXT("hierarchy_schema");
    if(!IsValid(Hierarchy)||!Schema.Read(Hierarchy->GetClass()))return false;
    Reason=TEXT("limb_incomplete");
    double NodeAlpha=-1.;
    const bool bAlpha=ReadRigScalar(Node->Struct,NodeData,TEXT("Alpha"),NodeAlpha);
    const auto MeshWorld=Mesh->GetComponentTransform();
    struct FLimb {const TCHAR* Bone;const TCHAR* Control;const TCHAR* Target;const TCHAR* Curve;};
    const FLimb Limbs[]{
        {TEXT("hand_l"),TEXT("hand_l_ctrl"),TEXT("Left Hand Target Point"),TEXT("LeftHandCurve")},
        {TEXT("hand_r"),TEXT("hand_r_ctrl"),TEXT("Right Hand Target Point"),TEXT("RightHandCurve")},
        {TEXT("foot_l"),TEXT("foot_l_ctrl"),TEXT("Left Foot Target Point"),TEXT("LeftFootCurve")},
        {TEXT("foot_r"),TEXT("foot_r_ctrl"),TEXT("Right Foot Target Point"),TEXT("RightFootCurve")}
    };
    bool bLimbsComplete=true;
    for(const auto& Limb:Limbs){
        FTransform Control,Bone;
        const bool bMeshBone=Mesh->GetBoneIndex(Limb.Bone)!=INDEX_NONE;
        const bool bControl=Schema.Get(*Hierarchy,Limb.Control,4,Control);
        const bool bRigBone=Schema.Get(*Hierarchy,Limb.Bone,1,Bone);
        if(!bMeshBone||!bControl||!bRigBone){
            UE_LOG(LogTemp,Display,TEXT("GP040_AST_RIG_LIMB_UNAVAILABLE pawn=%s frame=%llu limb=%s mesh_bone=%d rig_control=%d rig_bone=%d"),
                *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)GFrameCounter,Limb.Bone,int32(bMeshBone),int32(bControl),int32(bRigBone));
            bLimbsComplete=false;continue;
        }
        FVector Target=FVector::ZeroVector;double Curve=-1.;
        const bool bTarget=ReadRigVector(*Rig,Limb.Target,Target);
        const bool bCurve=ReadRigScalar(Rig->GetClass(),Rig,Limb.Curve,Curve);
        const auto MeshBone=Mesh->GetSocketTransform(Limb.Bone,RTS_Component);
        const auto ControlWorld=MeshWorld.TransformPosition(Control.GetLocation());
        const auto BoneWorld=MeshWorld.TransformPosition(Bone.GetLocation());
        const auto TargetWorld=bTarget?MeshWorld.TransformPosition(Target):FVector::ZeroVector;
        UE_LOG(LogTemp,Display,TEXT("GP040_AST_RIG_CONTACT pawn=%s frame=%llu limb=%s anchor=%s alpha_valid=%d alpha=%.6f curve_valid=%d curve=%.6f target_valid=%d target_cs=%s target_world=%s control_cs=%s control_world=%s rig_bone_world=%s mesh_bone_cs=%s target_control_cm=%.6f solve_cm=%.6f output_cm=%.6f solve_deg=%.6f output_deg=%.6f"),
            *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)GFrameCounter,Limb.Bone,*Visual.ClimbPoint.GetLocation().ToString(),
            int32(bAlpha),NodeAlpha,int32(bCurve),Curve,int32(bTarget),*Target.ToString(),*TargetWorld.ToString(),*Control.GetLocation().ToString(),
            *ControlWorld.ToString(),*BoneWorld.ToString(),*MeshBone.GetLocation().ToString(),
            bTarget?FVector::Dist(Target,Control.GetLocation()):-1.,
            FVector::Dist(Control.GetLocation(),Bone.GetLocation()),FVector::Dist(Bone.GetLocation(),MeshBone.GetLocation()),
            FMath::RadiansToDegrees(Control.GetRotation().AngularDistance(Bone.GetRotation())),
            FMath::RadiansToDegrees(Bone.GetRotation().AngularDistance(MeshBone.GetRotation())));
        if(Visual.WitnessBody&&(FName(Limb.Bone)==FName(TEXT("foot_l"))||FName(Limb.Bone)==FName(TEXT("foot_r"))))
            ObserveNativeFootTransfer(Anim,*Mesh,*Hierarchy,Schema,FName(Limb.Bone),Bone,MeshBone);
    }
    return bLimbsComplete;
}
// Existing CP39 trace, shared by legacy pre-update diagnostics and the
// actual finalized sample. Defined in the bridge after this include.
void ObserveNativeContactTrace(UAnimInstance* Anim,const FPWGv3AstVisual& Visual);
struct FRigWitnessSlot {
    TWeakObjectPtr<USkeletalMeshComponent> Mesh;
    FDelegateHandle Pending;
    uint64 ArmedFrame=0,LastFrame=0,LastTx=0,LastSequence=0;
    int32 LastInstance=INDEX_NONE;
    bool bSampled=false,bConsumed=false;
};
TMap<TWeakObjectPtr<UAnimInstance>,FRigWitnessSlot> RigWitnessSlots;
void DetachRigWitness(FRigWitnessSlot& Slot){
    if(Slot.Pending.IsValid()){
        if(auto* Mesh=Slot.Mesh.Get())Mesh->UnregisterOnBoneTransformsFinalizedDelegate(Slot.Pending);
        Slot.Pending.Reset();
    }
}
void ResetNativeRigWitness(){
    for(auto& Pair:RigWitnessSlots)DetachRigWitness(Pair.Value);
    RigWitnessSlots.Reset();
}
void CancelPendingRigWitness(UAnimInstance& Anim){
    if(auto* Slot=RigWitnessSlots.Find(TWeakObjectPtr<UAnimInstance>(&Anim));Slot&&Slot->Pending.IsValid()){
        if(!Slot->bConsumed)UE_LOG(LogTemp,Display,TEXT("GP040_AST_RIG_CONTACT_UNAVAILABLE pawn=%s frame=%llu reason=no_finalize_before_next_update armed_frame=%llu"),
            *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)GFrameCounter,(unsigned long long)Slot->ArmedFrame);
        DetachRigWitness(*Slot);
    }
}
bool SameRigWitnessOwner(const FPWGv3AstVisual& A,const FPWGv3AstVisual& B){
    return A.bValid&&B.bValid&&A.bAttached&&B.bAttached&&A.WitnessPlayer&&A.WitnessPawnEpoch&&A.WitnessSequence&&A.WitnessTx&&
        A.WitnessPlayer==B.WitnessPlayer&&A.WitnessPawnEpoch==B.WitnessPawnEpoch&&A.WitnessSequence==B.WitnessSequence&&
        A.WitnessTx==B.WitnessTx&&A.WitnessBody==B.WitnessBody&&A.MontageInstanceId==B.MontageInstanceId;
}
void ArmNativeRigWitness(UAnimInstance& Anim,const FPWGv3AstVisual& Sample){
    if(!IsInGameThread()||!Sample.bValid||!Sample.bAttached||Sample.IKWeight!=1.f)return;
    auto* Mesh=Anim.GetSkelMeshComponent();
    if(!IsValid(Mesh)||Mesh->IsRunningParallelEvaluation())return;
    for(auto It=RigWitnessSlots.CreateIterator();It;++It)
        if(!It.Key().IsValid()){DetachRigWitness(It.Value());It.RemoveCurrent();}
    const TWeakObjectPtr<UAnimInstance> Key(&Anim);
    auto& Slot=RigWitnessSlots.FindOrAdd(Key);
    if(Slot.bSampled&&Slot.LastInstance==Sample.MontageInstanceId&&Slot.LastTx==Sample.WitnessTx&&
       Slot.LastSequence==Sample.WitnessSequence&&GFrameCounter>=Slot.LastFrame&&GFrameCounter-Slot.LastFrame<5)return;
    DetachRigWitness(Slot);
    Slot.Mesh=Mesh;Slot.ArmedFrame=GFrameCounter;Slot.bConsumed=false;
    const uint32 Revision=Mesh->GetBoneTransformRevisionNumber();
    const FStructProperty* Node=nullptr;const void* NodeData=nullptr;
    auto* Rig=OriginalRigInstance(Anim,Node,NodeData);
    double RigTime=-1.;const bool ClockValid=ReadRigClock(Rig,RigTime);
    const TWeakObjectPtr<UObject> RigBefore(Rig);
    const TWeakObjectPtr<USkeletalMeshComponent> MeshBefore(Mesh);
    Slot.Pending=Mesh->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateLambda(
        [Key,MeshBefore,RigBefore,Sample,Revision,RigTime,ClockValid](){
            // The one-shot observer runs on actual mesh finalization. No
            // evaluation is forced, and no animation/physics input is set.
            if(!IsInGameThread())return;
            auto* Entry=RigWitnessSlots.Find(Key);
            if(!Entry||Entry->bConsumed)return;
            const uint64 ArmedFrame=Entry->ArmedFrame;
            // Do not remove the delegate while its captured state is in use.
            // Next update/owner teardown removes this inert one-shot.
            Entry->bConsumed=true;
            Entry->bSampled=true;Entry->LastFrame=GFrameCounter;Entry->LastInstance=Sample.MontageInstanceId;
            Entry->LastTx=Sample.WitnessTx;Entry->LastSequence=Sample.WitnessSequence;
            auto* A=Key.Get();auto* M=MeshBefore.Get();auto* P=A?A->TryGetPawnOwner():nullptr;
            const TCHAR* Reason=TEXT("owner_or_mesh_changed");
            bool Observed=false;
            FPWGv3AstVisual Current;
            using namespace pwg::traversal;
            if(IsValid(A)&&IsValid(M)&&IsValid(P)&&A->GetSkelMeshComponent()==M&&!M->IsRunningParallelEvaluation()&&
               OwnerToken&&Hooks.Visual&&Hooks.Visual(*P,Current)&&SameRigWitnessOwner(Sample,Current)&&
               MatchesNativeVisualMontage(*A,*P,Current)&&MatchesNativeVisualMontage(*A,*P,Sample)){
                const auto* Point=TransformField(A,TEXT("Climb Point Transform"));
                const auto* Weight=WeightField(A);
                const auto State=EnumRead(FindFProperty<FProperty>(A->GetClass(),TEXT("Parkour State")),A);
                bool TypesMatch=true;
                for(const TCHAR* Field:{TEXT("Left Hand IK Type"),TEXT("Right Hand IK Type"),TEXT("Left Foot IK Type"),TEXT("Right Foot IK Type")}){
                    auto* F=FindFProperty<FProperty>(A->GetClass(),Field);
                    const int64 Dynamic=EnumNamed(F,TEXT("NewEnumerator1"));
                    TypesMatch&=Dynamic>=0&&EnumRead(F,A)==Dynamic;
                }
                Reason=TEXT("submitted_inputs_changed");
                if(Point&&Weight&&TypesMatch&&State==Sample.ParkourState&&
                   Point->ContainerPtrToValuePtr<FTransform>(A)->Equals(Sample.ClimbPoint,.001)&&
                   FMath::IsNearlyEqual(Weight->GetFloatingPointPropertyValue(Weight->ContainerPtrToValuePtr<void>(A)),double(Sample.IKWeight))){
                    const FStructProperty* N=nullptr;const void* D=nullptr;
                    auto* R=OriginalRigInstance(*A,N,D);
                    double EndTime=-1.;const bool EndValid=ReadRigClock(R,EndTime);
                    const uint32 EndRevision=M->GetBoneTransformRevisionNumber();
                    const bool Fresh=ClockValid&&EndValid&&IsValid(R)&&R==RigBefore.Get()&&EndTime>RigTime&&EndRevision!=Revision;
                    const bool SameWorld=Sample.WitnessTick==Current.WitnessTick&&Sample.ClimbPoint.Equals(Current.ClimbPoint,.01);
                    UE_LOG(LogTemp,Display,TEXT("GP040_AST_RIG_FINALIZED pawn=%s frame=%llu armed_frame=%llu player_id=%llu pawn_epoch=%llu sequence=%llu tick=%llu current_tick=%llu tx=%llu body=%llu instance=%d pose_frame=%u revision_before=%u revision_after=%u rig_time_before=%.9f rig_time_after=%.9f fresh=%d world_exact=%d anchor_delta_cm=%.6f"),
                        *GetNameSafe(P),(unsigned long long)GFrameCounter,(unsigned long long)ArmedFrame,
                        (unsigned long long)Sample.WitnessPlayer,(unsigned long long)Sample.WitnessPawnEpoch,(unsigned long long)Sample.WitnessSequence,
                        (unsigned long long)Sample.WitnessTick,(unsigned long long)Current.WitnessTick,(unsigned long long)Sample.WitnessTx,
                        (unsigned long long)Sample.WitnessBody,Sample.MontageInstanceId,M->GetCurrentBoneTransformFrame(),Revision,EndRevision,
                        RigTime,EndTime,int32(Fresh),int32(SameWorld),FVector::Dist(Sample.ClimbPoint.GetLocation(),Current.ClimbPoint.GetLocation()));
                    // Even when time/pose freshness is unproven, retain raw
                    // observations with fresh=0, never paired acceptance.
                    Observed=ObserveOriginalRig(*A,Sample,Reason);
                    ObserveNativeContactTrace(A,Sample);
                }
            }
            if(!Observed)UE_LOG(LogTemp,Display,TEXT("GP040_AST_RIG_CONTACT_UNAVAILABLE pawn=%s frame=%llu reason=%s armed_frame=%llu"),
                *GetNameSafe(P),(unsigned long long)GFrameCounter,Reason,(unsigned long long)ArmedFrame);
        }));
    if(!Slot.Pending.IsValid()){
        UE_LOG(LogTemp,Display,TEXT("GP040_AST_RIG_CONTACT_UNAVAILABLE pawn=%s frame=%llu reason=finalize_delegate_not_registered"),
            *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)GFrameCounter);
    }else{
        UE_LOG(LogTemp,Display,TEXT("GP040_AST_RIG_ARMED pawn=%s frame=%llu sequence=%llu tick=%llu tx=%llu body=%llu instance=%d"),
        *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)GFrameCounter,(unsigned long long)Sample.WitnessSequence,
        (unsigned long long)Sample.WitnessTick,(unsigned long long)Sample.WitnessTx,(unsigned long long)Sample.WitnessBody,Sample.MontageInstanceId);
    }
}
