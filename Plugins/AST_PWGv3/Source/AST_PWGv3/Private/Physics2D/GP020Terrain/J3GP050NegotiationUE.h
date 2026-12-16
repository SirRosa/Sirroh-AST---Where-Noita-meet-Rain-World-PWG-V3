// Product-only admission adapter. Fixed-size words on existing owner RPC;
// the portable offer determines all bytes, not UE serialization padding.
#pragma once
#include "J3GP050Negotiation32.h"
#include "PWGv3SandboxGameMode.h"
namespace PWGv3J3UE {
using FGP050Offer=d32::terrain::j3::gp050profile::Offer;
inline FPWGv3J3ProductOffer EncodeGP050Offer(const FGP050Offer& In){
    FPWGv3J3ProductOffer Out;
    uint64* Words[]={&Out.W0,&Out.W1,&Out.W2,&Out.W3,&Out.W4,&Out.W5,&Out.W6,&Out.W7,&Out.W8,&Out.W9};
    for(size_t I=0;I<80;++I)*Words[I/8]|=uint64(In[I])<<((I%8)*8);
    Out.Tail=uint16(uint16(In[80])|(uint16(In[81])<<8));return Out;
}
inline FGP050Offer DecodeGP050Offer(const FPWGv3J3ProductOffer& In){
    FGP050Offer Out{};
    const uint64 Words[]={In.W0,In.W1,In.W2,In.W3,In.W4,In.W5,In.W6,In.W7,In.W8,In.W9};
    for(size_t I=0;I<80;++I)Out[I]=uint8(Words[I/8]>>((I%8)*8));
    Out[80]=uint8(In.Tail);Out[81]=uint8(In.Tail>>8);return Out;
}
}
