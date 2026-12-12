#pragma once
#include "J3PeerIdentity32.h"
#include <chrono>
namespace d32::terrain::j3 {
// Passive pin issued by the existing Membership owner. No owner here.
struct ProductJoinPin {
    PeerConnection connection;
    uint64_t serial=0,generation=0;
    std::chrono::steady_clock::time_point deadline{};
    bool operator==(const ProductJoinPin&)const=default;
};
}
