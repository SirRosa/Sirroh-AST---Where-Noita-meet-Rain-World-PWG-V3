// DEC001: authored local four-corner section; pose-independent source binding.
// Project in the current COM/world-XZ zero-angle frame, like the other cores.
// The native policy still checks exact identity of the selected four points.
inline bool SelectHandLQuad49(bool bOptIn,const FXZBody& B,const FXZShape& S,
                            d32::p3::DisabledRigBodyProbe& X){
    if(!bOptIn||B.Bone!=FName(TEXT("hand_l"))||B.AssetIndex!=9||B.Shapes.Num()!=1||
       X.body!=9||X.shape!=0||S.NativeIndex!=0||!S.Wrappers.IsEmpty()||
       S.LeafType!=int32(Chaos::ImplicitObjectType::Box)||S.HandLLocalCore49.Num()!=4||
       X.radius!=float(0.27500000596046448*.01)||!Rigid(B.BodyWorld)||!Rigid(B.MassWorld))return false;
    std::array<b2Vec2,8> Core{};
    for(int32 K=0;K<4;++K){
        const auto& Local=S.HandLLocalCore49[K];
        if(!Finite(Local))return false;
        const FVector P=B.BodyWorld.TransformPositionNoScale(Local)-B.MassWorld.GetTranslation();
        if(!Finite(P))return false;
        Core[K]={float(P.X*.01),float(P.Z*.01)};
        if(!FMath::IsFinite(Core[K].x)||!FMath::IsFinite(Core[K].y))return false;
    }
    X.core=Core;X.count=4;
    return true;
}
