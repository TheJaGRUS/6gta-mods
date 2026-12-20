#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace online {
struct NameBox { float left, top, right, bottom; };
struct NameCandidate { std::size_t index; NameBox bounds; float range; bool aimed, retained; };

inline float worldNameEdgeFade(const NameBox& b) {
    const float margin=std::min({b.left,b.top,1.f-b.right,1.f-b.bottom});
    return std::clamp(margin/.035f,0.f,1.f);
}

inline std::vector<std::size_t> visibleWorldNames(std::vector<NameCandidate>& candidates) {
    candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[](const NameCandidate& c) {
        const auto& b=c.bounds;
        return !std::isfinite(c.range) || c.range<0 || !std::isfinite(b.left) || !std::isfinite(b.right) ||
            !std::isfinite(b.top) || !std::isfinite(b.bottom) || b.left>=b.right || b.top>=b.bottom;
    }),candidates.end());
    std::sort(candidates.begin(),candidates.end(),[](const NameCandidate& a,const NameCandidate& b) {
        if (a.aimed!=b.aimed) return a.aimed;
        const float ar=a.range-(a.retained?2.f:0.f), br=b.range-(b.retained?2.f:0.f);
        if (ar!=br) return ar<br;
        return a.index<b.index;
    });
    std::array<NameCandidate,8> occupied{};
    std::vector<std::size_t> indices;
    indices.reserve(std::min(occupied.size(),candidates.size()));
    const bool crowded=candidates.size()>occupied.size();
    int distant{};
    for (const auto& c : candidates) {
        const bool isDistant=c.range>24.f;
        if (crowded && isDistant && distant>=2) continue;
        const auto end=occupied.begin()+indices.size();
        if (std::any_of(occupied.begin(),end,[&](const NameCandidate& selected) {
            const auto& b=selected.bounds;
            // Give a hidden label room before admitting it near a retained one.
            const float gap=selected.retained && !c.retained && !c.aimed ? .006f : 0.f;
            return c.bounds.left<b.right+gap && c.bounds.right>b.left-gap &&
                c.bounds.top<b.bottom+gap && c.bounds.bottom>b.top-gap;
        })) continue;
        *end=c;
        indices.push_back(c.index);
        if (isDistant) ++distant;
        if (indices.size()==occupied.size()) break;
    }
    return indices;
}
}
