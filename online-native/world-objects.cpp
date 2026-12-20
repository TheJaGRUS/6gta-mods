#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include "world-objects.hpp"
#include "world-id-overlay.hpp"
#include <algorithm>
#include <cmath>
#include "owner-tick.hpp"
#include "build-profile.hpp"

namespace online {
namespace {
namespace game = shvi::nativedb;
constexpr float degree = .017453292519943295f;
// Loose sports balls, two breakable bottles and two cones from the supported title catalog.
constexpr std::uint64_t models[] = {
    0x0dec53acca6f7770ULL, 0xe5f2391d468c4722ULL, 0x5439feecd888a04bULL, 0xfb0a92efeee70262ULL,
    0xd3e70fdd6ed1b640ULL, 0xfdc1f0fea0040bd2ULL, 0x6ffc4651761169adULL, 0x408c424d226cf62dULL,
    0x036b1e8365af9b3cULL, 0x084267254367d7aeULL
};
bool same(shvi_entity_ref a, shvi_entity_ref b) { return a.lo == b.lo && a.hi == b.hi; }
bool exists(shvi_entity_ref ref) {
    return (ref.lo || ref.hi) && game::ENTITY::DOES_ENTITY_EXIST(ref);
}
bool claimMissionObject(shvi_entity_ref ref) {
    if (!exists(ref)) return false;
    if (game::ENTITY::IS_ENTITY_A_MISSION_ENTITY(ref)) return true;
    game::ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ref, true, true);
    return exists(ref);
}
std::uint64_t objectModel(shvi_entity_ref ref) {
    return shvi::invoke<std::uint64_t>(shvi_engine_hash("GET_ENTITY_MODEL"), ref.lo, ref.hi);
}
float meters(game::Vec3 a, game::Vec3 b) { return std::hypot(a.x-b.x, a.y-b.y, a.z-b.z); }
bool loose(shvi_entity_ref ref) {
    return !game::ENTITY::IS_ENTITY_A_MISSION_ENTITY(ref) && !game::ENTITY::IS_ENTITY_ATTACHED(ref) &&
        !game::ENTITY::IS_ENTITY_STATIC(ref) && !game::ENTITY::_IS_ENTITY_FROZEN(ref);
}
bool controlledElsewhere(shvi_entity_ref ref) {
    return game::ENTITY::IS_ENTITY_A_MISSION_ENTITY(ref) || game::ENTITY::IS_ENTITY_ATTACHED(ref);
}
std::string localKey() {
    std::array<unsigned char,12> nonce{};
    if (BCryptGenRandom(nullptr, nonce.data(), static_cast<ULONG>(nonce.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return {};
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    for (auto v : nonce) { result.push_back(digits[v >> 4]); result.push_back(digits[v & 15]); }
    return result;
}
}

WorldObjects::WorldObjects(bool enabled) {
    const auto* api = shvi::api();
    if (!enabled || !SHVI_API_HAS(api, entity_ptr) || !api->entity_ptr || !api->world_get_all) return;
    for (const char* name : {"DOES_ENTITY_EXIST", "GET_ENTITY_MODEL", "IS_ENTITY_A_MISSION_ENTITY", "IS_ENTITY_ATTACHED",
            "IS_ENTITY_STATIC", "_IS_ENTITY_FROZEN", "GET_ENTITY_COORDS", "GET_ENTITY_HEADING", "SET_ENTITY_COORDS_NO_OFFSET",
            "SET_ENTITY_HEADING", "HAS_OBJECT_BEEN_BROKEN", "IS_ENTITY_VISIBLE", "SET_ENTITY_VISIBLE",
            "GET_ENTITY_COLLISION_DISABLED", "SET_ENTITY_COLLISION"}) {
        if (!api->native_exists(shvi_engine_hash(name))) return;
    }
    supported = true;
    wchar_t setting[2]{};
    canCreate = GetEnvironmentVariableW(L"SIXGTA_BRIDGE_PROP_REPLICAS",setting,2) == 1 && setting[0] == L'1' &&
        api->game_build() == online::build_profile::game && true &&
        api->script_function_call && api->script_object_pin && api->script_object_unpin &&
        api->native_exists(shvi_engine_hash("IS_ENTITY_AN_OBJECT")) && api->native_exists(shvi_engine_hash("DELETE_OBJECT")) &&
        api->native_exists(shvi_engine_hash("SET_ENTITY_AS_MISSION_ENTITY")) && api->native_exists(shvi_engine_hash("FREEZE_ENTITY_POSITION"));
}

bool WorldObjects::sameObject(const Item& item) const {
    return exists(item.entity) && item.address == shvi::api()->entity_ptr(&item.entity) &&
        objectModel(item.entity) == item.model;
}

void WorldObjects::retire(Item& item, std::uint64_t now) {
    // Keep a valid local identity beyond the server's 1500 ms observation lease.
    item.keepUntil = now + 2500;
    inactive.push_back(std::move(item));
}

void WorldObjects::confirmBroken(Item& item) {
    item.destroyed = true;
    if (controlledElsewhere(item.entity) || game::OBJECT::HAS_OBJECT_BEEN_BROKEN(item.entity,false)) return;
    item.visible = game::ENTITY::IS_ENTITY_VISIBLE(item.entity);
    item.collision = !game::ENTITY::GET_ENTITY_COLLISION_DISABLED(item.entity);
    if (item.visible) game::ENTITY::SET_ENTITY_VISIBLE(item.entity,false);
    if (item.collision) game::ENTITY::SET_ENTITY_COLLISION(item.entity,false,false,false);
}

bool WorldObjects::reset(bool leaving) {
    if (!supported) return true;
    if ((!replicas.empty() || (leaving && !inactive.empty())) && online::owner_tick() != SHVI_OK) return false;
    updateReplicas({}, {}, {}, GetTickCount64());
    if (leaving) {
        for (auto& item : inactive) if (item.destroyed && sameObject(item)) {
            if (item.visible) game::ENTITY::SET_ENTITY_VISIBLE(item.entity,true);
            if (item.collision) game::ENTITY::SET_ENTITY_COLLISION(item.entity,true,true,false);
        }
        inactive.clear();
    } else {
        for (auto& item : items) retire(item, GetTickCount64());
    }
    items.clear();
    cursor = count = 0;
    poolScanned = false;
    nearby.clear();
    scanning.clear();
    nextReady = nextPool = nextReport = 0;
    return replicas.empty();
}

void WorldObjects::discover(game::Vec3 here, std::uint64_t now) {
    if (cursor >= count && now >= nextPool) {
        const auto read = shvi::api()->world_get_all(SHVI_ENTITY_OBJECT,pool.data(),static_cast<int>(pool.size()));
        count = std::clamp(read,0,static_cast<int>(pool.size()));
        scanning.clear();
        if (read == 0) { poolScanned = true; nearby.clear(); }
        cursor = 0;
        nextPool = now + 1000;
    }
    // Spread pool inspection over render frames instead of issuing hundreds of natives at once.
    const int end = std::min(count, cursor + 20);
    for (; cursor < end; ++cursor) {
        const auto ref = pool[cursor];
        if (!exists(ref)) continue;
        const auto model = objectModel(ref);
        if (std::any_of(replicas.begin(),replicas.end(),[&](const Replica& r){
            // The engine can publish the object in its pool one tick before its task delivers the handle.
            return (r.task && model == r.model) || (r.address && same(r.entity,ref) &&
                model == r.model && shvi::api()->entity_ptr(&ref) == r.address);
        })) continue;
        if (std::find(std::begin(models),std::end(models),model) == std::end(models) ||
            std::find(untrackedModels.begin(),untrackedModels.end(),model) != untrackedModels.end() || controlledElsewhere(ref)) continue;
        const auto range = meters(here, game::ENTITY::GET_ENTITY_COORDS(ref,true));
        if (range > 85.f) continue;
        const void* address = shvi::api()->entity_ptr(&ref);
        if (!address) continue;
        scanning.push_back({ref,model,address});
        if (!loose(ref) || std::any_of(items.begin(),items.end(),[&](const Item& i){ return same(i.entity,ref); })) continue;
        const auto known = [&](const Item& item) {
            return same(ref,item.entity) && item.model == model && item.address == address;
        };
        auto prior = std::find_if(inactive.begin(), inactive.end(), known);
        if (prior != inactive.end() && prior->destroyed) continue;
        auto key = prior != inactive.end() ? prior->key : std::string{};
        if (items.size() >= 6) {
            auto farthest = items.end();
            float cutoff = range + 2.f;
            for (auto it = items.begin(); it != items.end(); ++it) {
                if (!exists(it->entity)) { farthest = it; break; }
                const auto oldRange = meters(here,game::ENTITY::GET_ENTITY_COORDS(it->entity,true));
                if (oldRange > cutoff) { cutoff = oldRange; farthest = it; }
            }
            if (farthest == items.end()) continue;
            retire(*farthest,now);
            items.erase(farthest);
        }
        if (key.empty()) key = localKey();
        else inactive.erase(std::find_if(inactive.begin(),inactive.end(),known));
        if (!key.empty()) items.push_back({std::move(key),ref,model,address});
    }
    if (cursor >= count && count > 0) {
        nearby.swap(scanning);
        scanning.clear();
        count = cursor = 0;
        poolScanned = true;
    }
}

bool WorldObjects::resolve(Replica& r) {
    if (!r.task) return true;
    const auto* api = shvi::api();
    std::int32_t done{};
    const bool finished = online::task_completed(api, r.task, &done) == SHVI_OK && done;
    // The pinned Task<Object> carries its 16-byte object reference at +0x28 in build 1794606036.
    shvi_entity_ref result{};
    SIZE_T size{};
    if (ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(r.task+online::build_profile::entityTaskResult),&result,sizeof(result),&size) &&
        size == sizeof(result) && exists(result) && game::ENTITY::IS_ENTITY_AN_OBJECT(result) && objectModel(result) == r.model) {
        r.address = api->entity_ptr(&result);
        if (!r.address) return false;
        r.entity = result;
    } else if (!finished) return false;
    api->script_object_unpin(r.pin);
    r.task = r.pin = 0;
    return true;
}

bool WorldObjects::remove(Replica& r) {
    if (!resolve(r)) return false;
    if (!exists(r.entity) || !r.address || shvi::api()->entity_ptr(&r.entity) != r.address || objectModel(r.entity) != r.model) return true;
    // Only the exact result of our own creation task can enter this branch.
    if (!claimMissionObject(r.entity)) return false;
    auto entity = r.entity;
    game::OBJECT::DELETE_OBJECT(shvi_p2u(&entity));
    return !exists(r.entity);
}

void WorldObjects::updateReplicas(const std::vector<PropReplica>& rows, game::Vec3 here, game::Vec3 origin, std::uint64_t now) {
    if (!canCreate && replicas.empty()) return;
    auto target = [&](const PropReplica& row) {
        return game::Vec3{origin.x+row.pose.x, origin.y+row.pose.y, origin.z+row.pose.z, 0.f};
    };
    auto natural = [&](const PropReplica& row) {
        const auto position = target(row);
        auto matches = [&](const Item& i) {
            return i.model == row.model && sameObject(i) && meters(game::ENTITY::GET_ENTITY_COORDS(i.entity,true),position) < .7f;
        };
        auto inPool = [&](const Nearby& i) {
            return i.model == row.model && exists(i.entity) && shvi::api()->entity_ptr(&i.entity) == i.address &&
                objectModel(i.entity) == i.model && !controlledElsewhere(i.entity) &&
                meters(game::ENTITY::GET_ENTITY_COORDS(i.entity,true),position) < .7f;
        };
        return std::any_of(items.begin(),items.end(),matches) || std::any_of(inactive.begin(),inactive.end(),matches) ||
            std::any_of(nearby.begin(),nearby.end(),inPool) || std::any_of(scanning.begin(),scanning.end(),inPool);
    };
    for (auto it = replicas.begin(); it != replicas.end();) {
        const auto row = std::find_if(rows.begin(),rows.end(),[&](const PropReplica& r){ return it->id == r.id && it->model == r.model; });
        if (row == rows.end() || meters(here,target(*row)) > 90.f || natural(*row)) {
            if (remove(*it)) it = replicas.erase(it); else ++it;
            continue;
        }
        if (resolve(*it) && exists(it->entity) && it->address && shvi::api()->entity_ptr(&it->entity) == it->address &&
            objectModel(it->entity) == it->model) {
            if (!it->configured) {
                if (!claimMissionObject(it->entity)) { ++it; continue; }
                game::ENTITY::FREEZE_ENTITY_POSITION(it->entity,true);
                game::ENTITY::SET_ENTITY_COLLISION(it->entity,false,false,false);
                it->configured = true;
            }
            const auto dest = target(*row);
            if (meters(dest,game::ENTITY::GET_ENTITY_COORDS(it->entity,true)) > .07f)
                game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(it->entity,dest,true,false,false,0.f);
            game::ENTITY::SET_ENTITY_HEADING(it->entity,row->pose.heading*degree);
        } else if (!it->task && now >= it->retryAt) { it = replicas.erase(it); continue; }
        ++it;
    }
    if (!canCreate || !poolScanned || now < nextCreate || replicas.size() >= 6) return;
    for (const auto& row : rows) {
        if (std::find(std::begin(models),std::end(models),row.model) == std::end(models) ||
            std::find(untrackedModels.begin(),untrackedModels.end(),row.model) != untrackedModels.end() || natural(row) ||
            std::any_of(replicas.begin(),replicas.end(),[&](const Replica& r){return r.id == row.id;})) continue;
        const auto dest = target(row);
        if (meters(here,dest) > 85.f) continue;
        std::uint64_t args[10]{row.model, shvi_f2u(dest.x) | (shvi_f2u(dest.y)<<32), shvi_f2u(dest.z)};
        Replica replica{row.id,row.model};
        const auto* api = shvi::api();
        const auto rc = api->script_function_call(0x48391B87u,0x1BE38u,args,10,&replica.task,1);
        if (rc != SHVI_OK) replica.task = 0;
        if (replica.task && api->script_object_pin(replica.task,&replica.pin) != SHVI_OK) {
            // A submitted wrapper cannot be cancelled. Without a pin, its eventual handle is unknowable.
            untrackedModels.push_back(row.model);
            replica.task = 0;
            api->log("6GTA: object creation pin failed; suspended this model for the session");
        }
        replica.retryAt = now + 3000;
        replicas.push_back(std::move(replica));
        nextCreate = now + 500;
        break;
    }
}

void WorldObjects::collectObjectIds(const LocalBridge& bridge, const SessionEvents& session,
                                    std::vector<WorldIdLabel>& labels) const {
    for (const auto& item : items) {
        const auto* sample = bridge.propSample(item.key);
        if (sample && !sample->broken && !sample->networkId.empty() && sameObject(item)) {
            const auto owner = sample->owner ? "Я (в сети)" :
                sample->ownerId ? objectOwnerName(*sample->ownerId, session) : "";
            labels.push_back({item.entity, sample->networkId, .35f, owner});
        }
    }
    const auto& rows = bridge.propReplicas();
    for (const auto& replica : replicas) {
        if (replica.configured && std::any_of(rows.begin(), rows.end(), [&](const PropReplica& row) {
            return replica.id == row.id && replica.model == row.model;
        }) && exists(replica.entity) && shvi::api()->entity_ptr(&replica.entity) == replica.address) {
            labels.push_back({replica.entity, replica.id, .35f});
        }
    }
}

void WorldObjects::update(LocalBridge& bridge, shvi_entity_ref player, game::Vec3 origin) {
    if (!supported || online::owner_tick() != SHVI_OK) return;
    const auto now = GetTickCount64();
    const auto here = game::ENTITY::GET_ENTITY_COORDS(player,true);
    // Consume a confirmed break before discovery can evict its local handle from an active slot.
    for (auto it = items.begin(); it != items.end();) {
        const auto* sample = bridge.propSample(it->key);
        if (!sample || !sample->broken) { ++it; continue; }
        if (sameObject(*it)) { confirmBroken(*it); retire(*it,now); }
        it = items.erase(it);
    }
    for (auto it = inactive.begin(); it != inactive.end();) {
        if (!it->destroyed) {
            const auto* sample = bridge.propSample(it->key);
            if (sample && sample->broken && sameObject(*it)) confirmBroken(*it);
        }
        if (now >= nextReport && ((!it->destroyed && now >= it->keepUntil) || !sameObject(*it))) {
            it = inactive.erase(it);
        } else ++it;
    }
    discover(here,now);
    if (now >= nextReady && bridge.propReady(canCreate)) nextReady = now + 1000;
    if (now < nextReport) return;
    nextReport = now + 250;
    updateReplicas(bridge.propReplicas(), here, origin, now);
    for (auto it = items.begin(); it != items.end();) {
        const auto ref = it->entity;
        if (!sameObject(*it)) { it = items.erase(it); continue; }
        const auto at = game::ENTITY::GET_ENTITY_COORDS(ref,true);
        if (meters(here,at) > 85.f || controlledElsewhere(ref)) { retire(*it,now); it = items.erase(it); continue; }
        const bool broken = game::OBJECT::HAS_OBJECT_BEEN_BROKEN(ref,false);
        if (!broken && (game::ENTITY::IS_ENTITY_STATIC(ref) || game::ENTITY::_IS_ENTITY_FROZEN(ref))) {
            retire(*it,now);
            it = items.erase(it);
            continue;
        }
        const float h = game::ENTITY::GET_ENTITY_HEADING(ref) / degree;
        const Pose pose{at.x-origin.x, at.y-origin.y, at.z-origin.z, std::fmod(std::fmod(h,360.f)+360.f,360.f)};
        bridge.propPose(it->key,it->model,pose,broken);
        const auto* sample = bridge.propSample(it->key);
        if (sample && !sample->owner && !sample->broken && !broken) {
            const auto& p = sample->pose;
            const game::Vec3 target{origin.x+p.x, origin.y+p.y, origin.z+p.z, 0.f};
            if (meters(here,target) <= 90.f) {
                if (meters(at,target) > .10f) game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(ref,target,true,false,false,0.f);
                if (std::abs(std::remainder(p.heading-pose.heading,360.f)) > 2.f) game::ENTITY::SET_ENTITY_HEADING(ref,p.heading*degree);
            }
        }
        ++it;
    }
}
}
