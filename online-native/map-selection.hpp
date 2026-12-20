#pragma once
#include "local-bridge.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace online {
// Coordinates are in metres relative to the session origin, just like map rows.
template<class Visible>
std::string pickMapLabel(const std::vector<MapPlayer>& rows, float x, float y, Visible visible) {
    constexpr float pickRadius = 8.f;
    float nearest = std::numeric_limits<float>::infinity();
    for (const auto& row : rows) {
        if (visible(row.id)) nearest = (std::min)(nearest, std::hypot(row.pose.x-x,row.pose.y-y));
    }
    if (!(nearest <= pickRadius)) return {};
    std::string label;
    unsigned matches{};
    for (const auto& row : rows) {
        if (!visible(row.id)) continue;
        const auto d = std::hypot(row.pose.x-x,row.pose.y-y);
        if (d>pickRadius || d>nearest+.5f) continue;
        if (++matches<=3) {
            if (!label.empty()) label += ", ";
            label += row.name;
        }
    }
    if (matches>3) label += " +" + std::to_string(matches-3);
    return label;
}
}
