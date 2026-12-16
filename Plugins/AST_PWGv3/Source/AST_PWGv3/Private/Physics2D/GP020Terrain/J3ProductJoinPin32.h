#pragma once
#include "J3PeerIdentity32.h"
#include <chrono>
namespace d32::terrain::j3 {
// Passive pin issued by the existing Membership owner. No owner here.
// Publication is irreversible native roster/ledger membership, NOT input.
 // Once either Published result is returned, cleanup is normal retirement.
enum class ProductPublishResult:uint8_t {Rejected,Published,PublishedRetire};
struct ProductJoinPin {
    PeerConnection connection;
    uint64_t serial=0,generation=0;
    std::chrono::steady_clock::time_point deadline{};
    bool operator==(const ProductJoinPin&)const=default;
};
}
