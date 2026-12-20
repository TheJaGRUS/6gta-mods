#pragma once

#include "local-bridge.hpp"
#include "map-selection.hpp"
#include <shvi/natives_full.hpp>
#include <shvi/vi_ui.hpp>
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include "owner-tick.hpp"

namespace online {
// Script-owned coordinate blips outlive the nearby ped that represents the player.
class PlayerMap {
    using Vec3 = shvi::nativedb::Vec3;
    struct Marker {
        std::int32_t handle{};
        Vec3 position{};
        std::uint64_t retry{}, checkHandle{};
        unsigned slot{};
        bool seen{};
    };
    std::unordered_map<std::string,Marker> markers;
    std::uint64_t nextUpdate{}, nextReady{}, labelUntil{};
    std::string label;
    bool available{}, canLabel{}, canColor{}, canSetPlayerSprite{};
    Vec3 lastWaypoint{};
    bool hadWaypoint{};
    bool loggedUnavailable{}, loggedMarker{}, loggedCreateFailure{};

    static void release(Marker& marker) {
        if (marker.handle && shvi::nativedb::HUD::DOES_BLIP_EXIST(marker.handle)) {
            std::uint64_t cell = static_cast<std::uint32_t>(marker.handle);
            shvi::nativedb::HUD::REMOVE_BLIP(shvi_p2u(&cell));
        }
        marker.handle = 0;
    }

    void chooseLabel(const std::vector<MapPlayer>& rows, Vec3 origin, std::uint64_t now) {
        namespace game = shvi::nativedb;
        if (rows.empty() || !canLabel || !game::HUD::IS_WAYPOINT_ACTIVE()) {
            hadWaypoint = false;
            label.clear();
            return;
        }
        const auto point = game::MAP::_GET_WAYPOINT_COORDS();
        if (hadWaypoint && point.x==lastWaypoint.x && point.y==lastWaypoint.y) return;
        lastWaypoint=point;
        hadWaypoint=true;
        label=pickMapLabel(rows,point.x-origin.x,point.y-origin.y,[this](const std::string& id) {
            const auto marker=markers.find(id);
            return marker!=markers.end() && marker->second.handle!=0;
        });
        labelUntil=now+4000;
    }
public:
    PlayerMap() {
        auto* api=shvi::api();
        const auto has=[&](const char* name){return api->native_exists(shvi_engine_hash(name))!=0;};
        available=has("BLIP_ADD_FOR_COORDS") && has("SET_BLIP_COORDS") && has("REMOVE_BLIP") && has("DOES_BLIP_EXIST");
        canColor=has("BLIP_ADD_MODIFIER");
        canSetPlayerSprite=has("SET_BLIP_SPRITE");
        canLabel=has("IS_WAYPOINT_ACTIVE") && has("_GET_WAYPOINT_COORDS") && has("UI_DRAW_TEXT");
    }
    bool clear() {
        if (!markers.empty() && online::owner_tick()!=SHVI_OK) return false;
        for (auto& pair : markers) release(pair.second);
        markers.clear();
        label.clear();
        hadWaypoint=false;
        nextUpdate=nextReady=0;
        return true;
    }
    void update(LocalBridge& bridge, Vec3 origin, std::uint64_t now, bool hudReady) {
        namespace game=shvi::nativedb;
        if (!available) {
            if (!loggedUnavailable) {
                shvi::api()->log("6GTA online: player map natives unavailable");
                loggedUnavailable=true;
            }
            return;
        }
        if (now>=nextReady) { bridge.playerMapReady(); nextReady=now+1000; }
        if (!hudReady) { nextUpdate=now+500; return; }
        if (now>=nextUpdate && online::owner_tick()==SHVI_OK) {
            nextUpdate=now+200;
            const auto& rows=bridge.mapPlayers();
            int budget=1;
            for (auto& pair : markers) pair.second.seen=false;
            for (const auto& row : rows) {
                auto& marker=markers[row.id];
                marker.seen=true;
                const Vec3 at{origin.x+row.pose.x,origin.y+row.pose.y,origin.z+row.pose.z,0};
                if (marker.handle && marker.slot!=row.slot) release(marker);
                if (marker.handle && now>=marker.checkHandle) {
                    if (!game::HUD::DOES_BLIP_EXIST(marker.handle)) marker.handle=0;
                    marker.checkHandle=now+2000;
                }
                if (!marker.handle && budget>0 && now>=marker.retry) {
                    // The title's blip_data.zmt defines these as color-only modifiers.
                    constexpr std::uint32_t colors[]{0xCE87D36D,0x2262B668,0xA2329CFC,0x3B249995,
                        0xB844AAAF,0x24A64C8A,0x00025405,0x4BDC0561,0x8BD76DCA};
                    --budget;
                    // This style is used by the game with the coordinate blip native.
                    marker.handle=game::MAP::BLIP_ADD_FOR_COORDS(0x1857A152,at);
                    if (marker.handle && !game::HUD::DOES_BLIP_EXIST(marker.handle)) marker.handle=0;
                    if (marker.handle && canSetPlayerSprite) game::HUD::SET_BLIP_SPRITE(marker.handle,0xE0C59962,false); // BLIP_PLAYER
                    if (marker.handle && canColor) game::MAP::BLIP_ADD_MODIFIER(marker.handle,colors[(row.slot-1)%std::size(colors)]);
                    if (marker.handle && !loggedMarker) {
                        shvi::api()->log("6GTA online: native player map marker created");
                        loggedMarker=true;
                    } else if (!marker.handle && !loggedCreateFailure) {
                        shvi::api()->log("6GTA online: engine rejected the coordinate blip");
                        loggedCreateFailure=true;
                    }
                    marker.slot=row.slot;
                    marker.position=at;
                    marker.retry=now+4000;
                    marker.checkHandle=now+1500+row.slot*4;
                } else if (marker.handle && (at.x!=marker.position.x || at.y!=marker.position.y || at.z!=marker.position.z)) {
                    if (game::HUD::SET_BLIP_COORDS(marker.handle,at)) marker.position=at;
                }
            }
            for (auto it=markers.begin();it!=markers.end();) {
                if (it->second.seen) { ++it; continue; }
                release(it->second);
                it=markers.erase(it);
            }
            if (!rows.empty() || !label.empty()) chooseLabel(rows,origin,now);
        }
        if (!label.empty() && now<labelUntil) {
            shvi::vi::EngineBackend hud;
            shvi::ui::DrawCmd text{};
            text.kind=shvi::ui::DrawCmd::Text;
            text.align=shvi::ui::Align::Center;
            text.font=shvi::ui::font::Bold;
            text.x=.501f; text.y=.158f; text.scale=.43f;
            text.text=label;
            text.color={18,12,23,255};
            hud.Draw(text);
            text.x=.5f; text.y=.156f;
            text.color={255,190,224,255};
            hud.Draw(text);
        }
    }
};
}
