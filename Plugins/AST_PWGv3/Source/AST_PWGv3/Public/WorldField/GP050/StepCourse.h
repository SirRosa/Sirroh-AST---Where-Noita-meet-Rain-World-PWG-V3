#pragma once
#include "WorldField/JointFixtureA.h"
// Isolated 128/10 SP acceptance terrain. Dimensions are physical cm.
// The authored floor stays unchanged; only the additional solid cells are described.
namespace pwg::gp050::stepcourse {
inline constexpr int FloorTop=30;
inline constexpr int Cell=10;
inline constexpr int Height(int X) noexcept {
    if(X>=-1040&&X<-880)return 10;
    if(X>=-760&&X<-600)return 20;
    if(X>=-300&&X<-140)return 30;
    if(X>=20&&X<180)return 40;
    // Dense contour: consecutive 10 cm steps, short crests and a narrow notch.
    if(X>=600&&X<1040){
        constexpr int H[]={10,20,30,40,30,20,10,20,30,20,10};
        return H[(X-600)/40];
    }
    return 0;
}
inline constexpr bool AddedSolid(int X,int Z) noexcept {
    return Z>=FloorTop&&Z<FloorTop+Height(X);
}
// Publish neither of the new chunks if the exact canonical floor is absent
// or if any cell to be added is already occupied.
inline bool Prepare(const field::Config& C,const field::Registry& Registry,field::Chunks& Chunks){
    namespace F=pwg::field;
    if(C.cellCmDenominator!=1||!((C.side==128&&C.cellCmNumerator==10)||(C.side==256&&C.cellCmNumerator==5)))return false;
    const int cell=C.cellCmNumerator,scale=Cell/cell;
    auto Candidate=Chunks;
    int Added=0;
    for(int X=-1;X<=0;++X){
        const F::Key K{X,0};auto It=Candidate.find(K);
        if(It==Candidate.end()||!It->second||It->second->side()!=C.side)return false;
        const auto& Old=*It->second;
        std::vector<F::MaterialId> Cells(size_t(C.side)*C.side);
        for(uint16_t Z=0;Z<C.side;++Z)for(uint16_t I=0;I<C.side;++I){
            auto M=Old.at(I,Z);
            const int Wx=X*1280+int(I)*cell,Wz=int(Z)*cell;
            if(AddedSolid(Wx,Wz)){
                if(M!=0||Old.at(I,FloorTop/cell-1)!=(X<0?7:42))return false;
                M=X<0?7:42;++Added;
            }
            Cells[size_t(Z)*C.side+I]=M;
        }
        auto Next=F::Chunk::create(Old.stamp(),C.side,std::move(Cells),Registry);
        if(!Next)return false;It->second=std::move(Next);
    }
    if(Added!=256*scale*scale)return false;
    Chunks=std::move(Candidate);
    return true;
}
// Only the isolated mutation route requests this canonical catch shelf.
// Keep the original removable slab at z=20..30 and its pixel witnesses intact.
inline bool PrepareMutationLanding(const field::Config& C,const field::Registry& Registry,field::Chunks& Chunks){
    namespace F=pwg::field;
    if(C.cellCmDenominator!=1||!((C.side==128&&C.cellCmNumerator==10)||(C.side==256&&C.cellCmNumerator==5)))return false;
    const int cell=C.cellCmNumerator,scale=10/cell;
    auto Candidate=Chunks;
    int Added=0;
    for(int X=-1;X<=0;++X){
        auto It=Candidate.find(F::Key{X,0});
        if(It==Candidate.end()||!It->second||It->second->side()!=C.side)return false;
        const auto& Old=*It->second;
        std::vector<F::MaterialId> Cells(size_t(C.side)*C.side);
        for(uint16_t Z=0;Z<C.side;++Z)for(uint16_t I=0;I<C.side;++I){
            auto M=Old.at(I,Z);
            const int Wx=X*1280+int(I)*cell,Wz=int(Z)*cell;
            if(Wx>=-240&&Wx<240&&Wz<10){
                if(M!=0||Old.at(I,FloorTop/cell-1)!=(X<0?7:42))return false;
                M=X<0?7:42;++Added;
            }
            Cells[size_t(Z)*C.side+I]=M;
        }
        auto Next=F::Chunk::create(Old.stamp(),C.side,std::move(Cells),Registry);
        if(!Next)return false;It->second=std::move(Next);
    }
    if(Added!=48*scale*scale)return false;
    Chunks=std::move(Candidate);
    return true;
}
}
