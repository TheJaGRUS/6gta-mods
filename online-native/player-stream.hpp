#pragma once
#include "local-bridge.hpp"
#include <algorithm>

namespace online {
constexpr float peerEnterRadius=250.f, peerExitRadius=300.f;
inline bool peerInLoadRange(float distance2,bool existing) {
    const float radius=existing ? peerExitRadius : peerEnterRadius;
    return distance2<=radius*radius;
}
struct PeerLoad {
    float distance2;
    std::size_t slot;
};
inline std::array<bool,playerCapacity> grantPeerLoads(std::vector<PeerLoad>& waiting, unsigned active) {
    std::array<bool,playerCapacity> grants{};
    constexpr unsigned maxPending=6, maxStarts=2;
    if (active>=maxPending) return grants;
    const auto count=(std::min<std::size_t>)(waiting.size(),(std::min)(maxStarts,maxPending-active));
    std::partial_sort(waiting.begin(),waiting.begin()+count,waiting.end(),[](const auto& a,const auto& b) {
        return a.distance2==b.distance2 ? a.slot<b.slot : a.distance2<b.distance2;
    });
    for (std::size_t i=0;i<count;++i) grants[waiting[i].slot]=true;
    return grants;
}
}
