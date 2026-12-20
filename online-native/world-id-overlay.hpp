#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>
#include <shvi/natives_full.hpp>
#include <shvi/vi_ui.hpp>
#include "local-bridge.hpp"
#include "owner-tick.hpp"

namespace online {
enum class WorldIdKind { player, pedestrian, transport, train, object };

struct WorldIdLabel {
    shvi_entity_ref entity;
    std::string id;
    float height;
    std::string owner;
    WorldIdKind kind{WorldIdKind::object};
};

inline std::string objectOwnerName(std::string_view owner, const SessionEvents& session) {
    if (owner.empty()) return "Сервер";
    if (owner == "self" || owner == session.self) return "Я (в сети)";
    const auto player = std::find_if(session.players.begin(), session.players.end(), [&](const auto& entry) {
        return entry.id == owner;
    });
    return player != session.players.end() ? player->name : "Игрок (ник недоступен)";
}

class WorldIdOverlay {
public:
    WorldIdOverlay() {
        wchar_t headless[2]{};
        if (GetEnvironmentVariableW(L"LARP_HEADLESS",headless,2) == 1 && headless[0] == L'1') return;
        const auto* api = shvi::api();
        if (!SHVI_API_HAS(api, world_get_all) || !api->world_get_all) return;
        for (const char* name : {"DOES_ENTITY_EXIST", "GET_ENTITY_COORDS", "IS_ENTITY_VISIBLE",
                                "GET_FINAL_RENDERED_CAM_COORD", "GET_SCREEN_COORD_FROM_WORLD_COORD"}) {
            if (!api->native_exists(shvi_engine_hash(name))) return;
        }
        canIdentifyEntity = SHVI_API_HAS(api, entity_ptr) && api->entity_ptr;
        supported = true;
    }

    void draw(std::vector<WorldIdLabel>& confirmed, std::uint64_t now) {
        namespace game = shvi::nativedb;
        if (!supported || online::owner_tick() != SHVI_OK) return;
        const auto camera = game::CAM::GET_FINAL_RENDERED_CAM_COORD();
        if (now >= nextScan) {
            nextScan = now + 650;
            nearby.clear();
            std::array<shvi_entity_ref, 512> pool{};
            for (const auto& [type, height, radius] : pools) {
                const int count = shvi::api()->world_get_all(type, pool.data(), static_cast<int>(pool.size()));
                for (int i = 0; i < std::min(count, static_cast<int>(pool.size())); ++i) {
                    if (!visible(pool[i])) continue;
                    const auto at = game::ENTITY::GET_ENTITY_COORDS(pool[i], true);
                    if (range(camera, at) < radius) nearby.push_back({pool[i], {}, height, {}, kindForPool(type)});
                }
            }
        }

        struct Projected { const WorldIdLabel* label; float x, y, distance; };
        std::vector<Projected> projected;
        const auto project = [&](const WorldIdLabel& label) {
            if (!visible(label.entity)) return;
            auto at = game::ENTITY::GET_ENTITY_COORDS(label.entity, true);
            const auto distance = range(camera, at);
            if (!(distance < (label.id.empty() ? (label.height < 1.f ? 15.f : 50.f) : 115.f))) return;
            at.z += label.height;
            float x{}, y{};
            if (game::GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(at, shvi_p2u(&x), shvi_p2u(&y)) &&
                x > .07f && x < .93f && y > .045f && y < .94f) projected.push_back({&label, x, y, distance});
        };
        for (const auto& label : confirmed) project(label);
        std::vector<const void*> networkEntities;
        if (canIdentifyEntity) {
            for (const auto& known : confirmed) {
                if (const auto* address = shvi::api()->entity_ptr(&known.entity)) networkEntities.push_back(address);
            }
        }
        for (const auto& label : nearby) {
            const auto* address = canIdentifyEntity ? shvi::api()->entity_ptr(&label.entity) : nullptr;
            if (address && std::find(networkEntities.begin(), networkEntities.end(), address) != networkEntities.end()) continue;
            if (std::none_of(confirmed.begin(), confirmed.end(), [&](const auto& known) {
                return known.entity.lo == label.entity.lo && known.entity.hi == label.entity.hi;
            })) project(label);
        }
        std::stable_sort(projected.begin(), projected.end(), [](const auto& a, const auto& b) {
            if (a.label->id.empty() != b.label->id.empty()) return !a.label->id.empty();
            return a.distance < b.distance;
        });
        shvi::vi::EngineBackend hud;
        std::vector<Projected> drawn;
        for (const auto& entry : projected) {
            if (drawn.size() == 48) break;
            if (std::any_of(drawn.begin(), drawn.end(), [&](const auto& previous) {
                return std::abs(previous.x - entry.x) < .083f && std::abs(previous.y - entry.y) < .021f;
            })) continue;
            drawn.push_back(entry);
            const bool networked = !entry.label->id.empty();
            const auto& owner = entry.label->owner;
            const std::string prefix = std::string(kindName(entry.label->kind)) + " · ";
            const std::string value = networked
                ? prefix + (owner.empty() ? "Владелец неизвестен" : owner) + " · ID " + entry.label->id
                : prefix + "Только я";
            shvi::ui::DrawCmd text{};
            text.kind = shvi::ui::DrawCmd::Text;
            text.align = shvi::ui::Align::Center;
            text.font = shvi::ui::font::Bold;
            text.text = value;
            text.scale = .25f;
            text.x = entry.x + .001f;
            text.y = entry.y + .002f;
            text.color = {14, 11, 19, 255};
            hud.Draw(text);
            text.x = entry.x;
            text.y = entry.y;
            text.color = {248, 247, 252, 255};
            hud.Draw(text);
        }
    }

private:
    static WorldIdKind kindForPool(int type) {
        return type == SHVI_ENTITY_PED ? WorldIdKind::pedestrian :
            type == SHVI_ENTITY_VEHICLE ? WorldIdKind::transport : WorldIdKind::object;
    }

    static const char* kindName(WorldIdKind kind) {
        switch (kind) {
            case WorldIdKind::player: return "Игрок";
            case WorldIdKind::pedestrian: return "NPC";
            case WorldIdKind::transport: return "Транспорт";
            case WorldIdKind::train: return "Поезд";
            default: return "Предмет";
        }
    }

    static bool visible(shvi_entity_ref entity) {
        namespace game = shvi::nativedb;
        return (entity.lo || entity.hi) && game::ENTITY::DOES_ENTITY_EXIST(entity) && game::ENTITY::IS_ENTITY_VISIBLE(entity);
    }

    static float range(shvi::nativedb::Vec3 a, shvi::nativedb::Vec3 b) {
        return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
    }

    struct Pool { int type; float height, radius; };
    static constexpr Pool pools[] = {
        {SHVI_ENTITY_PED, 1.65f, 50.f}, {SHVI_ENTITY_VEHICLE, 1.9f, 50.f}, {SHVI_ENTITY_OBJECT, .32f, 15.f}
    };
    bool supported{}, canIdentifyEntity{};
    std::uint64_t nextScan{};
    std::vector<WorldIdLabel> nearby;
};
}
