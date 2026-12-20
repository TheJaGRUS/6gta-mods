#pragma once

#include "remote-players.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <map>
#include <utility>
#include "owner-tick.hpp"

namespace online {
// Survey the streamed terrain using world-only rays. Write only network-space
// coordinates; the coordinator can reuse the resulting grid for any bot outfit.
class BotTerrainSurvey {
    using Vec3 = shvi::nativedb::Vec3;
    using Cell = std::pair<int,int>;
    struct Point { Cell cell; float hint; };
    std::map<Cell,unsigned> attempts;
    std::deque<Point> queue;
    std::uint64_t nextScan{};
    int probe{};
    Pose reference{};
    bool initialized{}, checked048{};
    Pose check048{};
    static constexpr float step=2.5f;
    static bool named(const std::string& name) {
        constexpr char prefix[] = u8"Бот ";
        if (name.compare(0,sizeof(prefix)-1,prefix)!=0) return false;
        const auto suffix=name.substr(sizeof(prefix)-1);
        return suffix==u8"Маяк" || suffix==u8"Берег" || suffix==u8"Депо" ||
            (suffix.size()==3 && std::all_of(suffix.begin(),suffix.end(),[](char c){ return c>='0' && c<='9'; }));
    }
public:
    void update(LocalBridge& bridge, shvi_entity_ref player, Vec3 origin, std::uint64_t now) {
        namespace g=shvi::nativedb;
        const bool discover=now>=nextScan && !probe;
        if (!discover && queue.empty() && !check048.heading) return;
        const auto* api=shvi::api();
        if (online::owner_tick()!=SHVI_OK) return;
        const auto here=g::ENTITY::GET_ENTITY_COORDS(player,true);
        if (discover) {
            nextScan=now+1500;
            if (!initialized || std::hypot(here.x-reference.x,here.y-reference.y)>160.f) {
                attempts.clear(); queue.clear(); checked048=false; check048={};
                reference={here.x,here.y,here.z,0}; initialized=true;
            }
            for (const auto& entry : bridge.mapPlayers()) {
                const auto& p=entry.pose;
                if (std::hypot(origin.x+p.x-here.x,origin.y+p.y-here.y)>85.f || !named(entry.name)) continue;
                if (entry.name==u8"Бот 048" && !checked048 && !check048.heading)
                    check048={p.x,p.y,p.z,1.f};
                const int ix=static_cast<int>(std::lround(p.x/step)), iy=static_cast<int>(std::lround(p.y/step));
                for (int dy=-1; dy<=1; ++dy) for (int dx=-1; dx<=1; ++dx) {
                    Cell cell{ix+dx,iy+dy};
                    if (attempts.size()<1536 && attempts.emplace(cell,0).second)
                        queue.push_back({cell,p.z});
                }
            }
        }
        if (queue.empty() && !check048.heading) return;
        const bool direct=check048.heading!=0.f;
        const Pose net=direct ? check048 : Pose{queue.front().cell.first*step,queue.front().cell.second*step,queue.front().hint,0};
        const Vec3 at{net.x+origin.x,net.y+origin.y,net.z+origin.z,0};
        if (!probe) g::STREAMING::REQUEST_COLLISION_AT_COORD(at);
        float surface{};
        const bool hit=sampleGround(player,at,24.f,28.f,.55f,probe,surface);
        if (probe) return;
        if (hit) {
            char msg[170]{};
            std::snprintf(msg,sizeof(msg),"6GTA terrain %s %.3f %.3f %.3f",direct?"bot048":"grid",net.x,net.y,surface-origin.z);
            api->log(msg);
        }
        if (direct) { checked048=hit; check048={}; return; }
        const auto point=queue.front(); queue.pop_front();
        if (!hit && ++attempts[point.cell]<4) queue.push_back(point);
    }
};
}
