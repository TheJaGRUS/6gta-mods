#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include "owner-tick.hpp"
#include "build-profile.hpp"

#include "remote-players.hpp"
#include "player-outfit.hpp"
#include "bird-flight.hpp"
#include "voice-hud.hpp"
#include "world-names.hpp"
#include "world-id-overlay.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>
#include <shvi/vi_ui.hpp>
#pragma comment(lib,"gdi32.lib")

namespace online {
namespace {
namespace game = shvi::nativedb;
constexpr std::uint32_t nativeScript = 0x48391B87;
constexpr std::uint32_t createPed = 0x18247;
constexpr std::uint32_t requestPedOutfit = 0x1740F;
constexpr auto equipOutfit = shvi::sdk::EngineHash("_0x33E80177B03DA5B6");
constexpr auto releaseOutfit = shvi::sdk::EngineHash("_0x73D9CF64D8561193");
constexpr std::uint32_t createVehicle = 0xFFFFFF01; // SHVI vehicle wrapper on the supported build.
constexpr std::uint64_t maverick = 0x7261F9EAA39B720E;
constexpr std::uint64_t ambientDriverModel = 0xcca00a502d233f2eULL;
constexpr float worldNameHeightAboveOrigin = 1.2f;

// The overlay sizes Segoe UI Bold in units of its line height. Measure Unicode
// using the same installed face and calibrate to the SDK's reference glyph.
float nameAdvance(const std::string& name) {
    shvi::ui::Style unit;
    unit.aspect=unit.textHeight=1.f;
    constexpr auto bold=shvi::ui::font::Bold;
    const float fallback=shvi::ui::TextWidth(name,1.f,bold,unit);
    if (std::all_of(name.begin(),name.end(),[](unsigned char c){ return c<128; })) return fallback;
    const auto count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.data(),static_cast<int>(name.size()),nullptr,0);
    if (!count) return fallback;
    std::wstring wide(count,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.data(),static_cast<int>(name.size()),wide.data(),count);
    const auto dc=CreateCompatibleDC(nullptr);
    const auto font=CreateFontW(-256,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                                CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    SIZE value{},reference{};
    if (dc && font) {
        const auto old=SelectObject(dc,font);
        GetTextExtentPoint32W(dc,wide.data(),count,&value);
        GetTextExtentPoint32W(dc,L"M",1,&reference);
        SelectObject(dc,old);
    }
    if (font) DeleteObject(font);
    if (dc) DeleteDC(dc);
    return reference.cx>0 && value.cx>0 ? shvi::ui::TextWidth("M",1.f,bold,unit)*value.cx/reference.cx : fallback;
}

// Model order is the on-wire carriage code: four engines followed by four carriage models.
constexpr std::array<std::uint64_t,8> railModels{
    0x9c1ef98e53d915cfULL, 0xb93e52d4dd9036ffULL, 0xfc6d3606fce5c4b4ULL, 0x0d9ca116d9c1b64aULL,
    0x9d6ce81487aafe39ULL, 0x64784d26585b4c19ULL, 0x1d8b67fc5923e749ULL, 0x2b33b0680b745963ULL
};
bool leadRailModel(std::uint64_t model) {
    const auto end = railModels.begin() + 4;
    return std::find(railModels.begin(), end, model) != end;
}
bool railModel(std::uint64_t model) {
    return std::find(railModels.begin(), railModels.end(), model) != railModels.end();
}

bool valid(shvi_entity_ref entity) {
    return (entity.lo || entity.hi) && game::ENTITY::DOES_ENTITY_EXIST(entity);
}

bool claimMissionEntity(shvi_entity_ref entity) {
    if (!valid(entity)) return false;
    if (game::ENTITY::IS_ENTITY_A_MISSION_ENTITY(entity)) return true;
    if (online::owner_tick() != SHVI_OK) return false;
    game::ENTITY::SET_ENTITY_AS_MISSION_ENTITY(entity, true, true);
    return valid(entity);
}

bool same(shvi_entity_ref a, shvi_entity_ref b) {
    return a.lo == b.lo && a.hi == b.hi;
}

std::string readRailConsist(shvi_entity_ref engine) {
    std::array<shvi_entity_ref,16> seen{};
    std::string consist;
    bool foundEngine = false;
    for (int index = 0; index <= static_cast<int>(seen.size()) + 2; ++index) {
        const auto carriage = game::VEHICLE::GET_TRAIN_CARRIAGE(engine, index);
        if (!valid(carriage)) {
            if (index == 0) continue;
            return consist;
        }
        if (same(carriage, engine)) {
            if (foundEngine || !consist.empty()) return {};
            foundEngine = true;
            continue;
        }
        if (consist.size() == seen.size() || std::any_of(seen.begin(), seen.end(),
                [&](auto entity) { return same(entity, carriage); })) return {};
        const auto model = shvi::invoke<std::uint64_t>(shvi_engine_hash("GET_ENTITY_MODEL"), carriage.lo, carriage.hi);
        const auto found = std::find(railModels.begin(), railModels.end(), model);
        if (found == railModels.end()) return {};
        seen[consist.size()] = carriage;
        consist.push_back(static_cast<char>('0' + (found - railModels.begin())));
    }
    return {};
}

bool readHeldItem(shvi_entity_ref ped, std::uint32_t& result) {
    // The out parameter occupies a script cell, even though a weapon hash is 32 bits.
    std::uint64_t cell{};
    const bool found = game::WEAPON::GET_CURRENT_PED_WEAPON(ped, shvi_p2u(&cell), 0, true);
    if (!found && game::WEAPON::IS_PED_ARMED(ped, 7)) return false;
    const auto item = static_cast<std::uint32_t>(cell);
    result = found && item && item != game::WEAPON::_GET_DEFAULT_UNARMED_WEAPON_HASH(ped) &&
        !game::WEAPON::_IS_PED_CURRENT_WEAPON_HOLSTERED(ped) ? item : 0;
    return true;
}

struct WeaponAccess {
    shvi_entity_ref ped, local;
    std::uint64_t& task;
    std::uint64_t& pin;
    std::uint64_t& deadline;
    std::uint64_t now;

    bool isRemote() const {
        const auto active = game::PLAYER::PLAYER_PED_ID();
        return valid(active) && valid(ped) && !same(ped, local) && !same(ped, active) && !game::PED::IS_PED_A_PLAYER(ped);
    }
    bool read(std::uint32_t& item) const { return readHeldItem(ped, item); }
    bool has(std::uint32_t item) const { return game::WEAPON::HAS_PED_GOT_WEAPON(ped, item, 0, false); }
    bool giving() const { return task != 0; }
    void equip(std::uint32_t item) const {
        if (!item) item = game::WEAPON::_GET_DEFAULT_UNARMED_WEAPON_HASH(ped);
        if (item) game::WEAPON::SET_CURRENT_PED_WEAPON(ped, item, true, 0, false, false, 4);
    }
    void give(std::uint32_t item) {
        if (!game::WEAPON::IS_WEAPON_VALID(item)) return;
        // Build 1794606036, SDK trainer GiveItem. The closed task type and all nine cells are required.
        constexpr std::uint64_t giveType = 0x8DD851918FCDCCA4ull;
        const std::uint64_t args[]{ped.lo, ped.hi, 0, 0, item, 0xffffffff00000002ull, 0xe4df46d500000000ull, 1, 0};
        const auto* api = shvi::api();
        std::uint64_t handle{}, lease{};
        if (online::native_task(api, shvi::sdk::EngineHash("VI_GIVE_ITEM_TO_PED_ASYNC"), giveType, args, 9, &handle) == SHVI_OK &&
            handle && api->script_object_pin(handle, &lease) == SHVI_OK && lease) {
            task = handle;
            pin = lease;
            deadline = now + 5000;
        }
    }
};

std::string entityId() {
    std::array<unsigned char, 12> nonce{};
    if (BCryptGenRandom(nullptr, nonce.data(), static_cast<ULONG>(nonce.size()),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return {};
    constexpr char hex[] = "0123456789abcdef";
    std::string id;
    for (const auto byte : nonce) {
        id += hex[byte >> 4];
        id += hex[byte & 15];
    }
    return id;
}

float distance(game::Vec3 a, game::Vec3 b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

shvi_entity_ref resultOf(std::uint64_t task) {
    shvi_entity_ref result{};
    // The pinned Task's result layout is specific to the checked title build.
    const auto address = reinterpret_cast<const void*>(task + online::build_profile::entityTaskResult);
    if (!ReadProcessMemory(GetCurrentProcess(), address, &result, sizeof(result), nullptr)) return {};
    return result;
}

bool failedAtOnce(std::uint64_t task) {
    std::array<std::uint64_t,4> cells{};
    if (!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(task),cells.data(),sizeof(cells),nullptr)) return false;
    const auto result = resultOf(task);
    return ((cells[2] >> 16) & 0xFF) == 5 && !(result.lo || result.hi);
}
}

bool RemotePlayers::supported() {
    const auto* api = shvi::api();
    if (api->game_build() != online::build_profile::game ||
         !api->script_object_unpin ||
        !api->script_object_pin || !api->script_function_call) return false;
    for (const char* native : {
        "GET_ENTITY_MODEL", "IS_MODEL_A_PED", "IS_ENTITY_A_PED", "DELETE_PED",
        "IS_ENTITY_A_MISSION_ENTITY", "SET_ENTITY_AS_MISSION_ENTITY", "SET_BLOCKING_OF_NON_TEMPORARY_EVENTS",
        "SET_ENTITY_COLLISION",
    }) {
        if (!api->native_exists(shvi_engine_hash(native))) return false;
    }
    return true;
}

bool RemotePlayers::outfitsSupported() {
    const auto* api = shvi::api();
    return api->game_build() == online::build_profile::game && true && api->native_exists(equipOutfit) && api->native_exists(releaseOutfit);
}

bool RemotePlayers::groundSpawnsSupported() {
    const auto* api = shvi::api();
    for (const char* native : {
        "REQUEST_COLLISION_AT_COORD", "START_SHAPE_TEST_LOS_PROBE", "GET_SHAPE_TEST_RESULT",
        "HAS_COLLISION_LOADED_AROUND_ENTITY",
    }) {
        if (!api->native_exists(shvi_engine_hash(native))) return false;
    }
    return true;
}

bool RemotePlayers::helicopterSupported() {
    const auto* api = shvi::api();
    for (const char* native : {
        "VI_CREATE_VEHICLE_ASYNC", "IS_ENTITY_A_VEHICLE",
        "SET_VEHICLE_ON_GROUND_PROPERLY", "DELETE_VEHICLE",
    }) {
        if (!api->native_exists(shvi_engine_hash(native))) return false;
    }
    return true;
}

bool RemotePlayers::vehicleCatalogSupported() {
    const auto* api = shvi::api();
    if (api->game_build() != online::build_profile::game || !groundSpawnsSupported() || !helicopterSupported()) return false;
    for (const char* native : {"IS_MODEL_A_VEHICLE", "SET_ENTITY_COLLISION", "FREEZE_ENTITY_POSITION",
                               "SET_ENTITY_COORDS_NO_OFFSET", "GET_WATER_HEIGHT_NO_WAVES", "IS_POSITION_OCCUPIED"}) {
        if (!api->native_exists(shvi_engine_hash(native))) return false;
    }
    return true;
}

Appearance readAppearance(shvi_entity_ref player) {
    const auto* api = shvi::api();
    Appearance appearance{};
    if (api->native_exists(shvi_engine_hash("GET_ENTITY_MODEL"))) {
        appearance.model = shvi::invoke<std::uint64_t>(shvi_engine_hash("GET_ENTITY_MODEL"), player.lo, player.hi);
    }
    if (appearance.model && api->native_exists(shvi_engine_hash("_GET_PERSCHAR_INDEX_FROM_PED_INDEX")) &&
        api->native_exists(shvi_engine_hash("_GET_PERSCHAR_PED_INDEX")) &&
        api->native_exists(shvi_engine_hash("VI_GET_PERSCHAR_CHARACTER_HASH")) &&
        api->native_exists(shvi_engine_hash("_GET_PERSCHAR_OUTFIT"))) {
        const auto ref = game::PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX(player);
        if ((ref.lo || ref.hi) && same(game::PERSCHAR::_GET_PERSCHAR_PED_INDEX(ref), player)) {
            const auto character = game::PERSCHAR::VI_GET_PERSCHAR_CHARACTER_HASH(ref);
            if (character) appearance.outfit = game::PERSCHAR::_GET_PERSCHAR_OUTFIT(character);
        }
    }
    if (!appearance.outfit) appearance.outfit = activeStoryOutfit(player, appearance.model);
    return appearance;
}

RemotePlayers::RemotePlayers(shvi_entity_ref player, game::Vec3 anchor)
    : actors(standardActorCapacity + crowdCapacity), local(player), origin(anchor) {
    const auto* api = shvi::api();
    const auto has = [api](const char* name) { return api->native_exists(shvi_engine_hash(name)) != 0; };
    wchar_t headless[2]{};
    const bool presented = GetEnvironmentVariableW(L"LARP_HEADLESS",headless,2) != 1 || headless[0] != L'1';
    canDrawBotNames = presented && has("UI_DRAW_TEXT") && has("GET_FINAL_RENDERED_CAM_COORD") &&
        has("GET_SCREEN_COORD_FROM_WORLD_COORD");
    canCheckOcclusion = has("IS_ENTITY_OCCLUDED");
    canReadAimTarget = has("GET_ENTITY_PLAYER_IS_FREE_AIMING_AT") && has("GET_PLAYER_INDEX");
    canRenderPopulation = groundSpawnsSupported() && has("FREEZE_ENTITY_POSITION");
    canWalkToCoord = has("TASK_GO_TO_COORD_ANY_MEANS") && has("TASK_STAND_STILL");
    canForceWalkerGait = has("TASK_FORCE_MOTION_STATE");
    canWalkPeers = canWalkToCoord && canRenderPopulation && has("CLEAR_PED_TASKS") && has("IS_PED_IN_ANY_VEHICLE");
    canCheckAirborne = has("IS_ENTITY_IN_AIR") && has("IS_PED_FALLING") && has("IS_PED_JUMPING");
    canReplayJump = has("TASK_JUMP");
    canRenderPopulationVehicle = canRenderPopulation && helicopterSupported() &&
        has("GET_PED_IN_VEHICLE_SEAT") && has("SET_PED_INTO_VEHICLE") &&
        has("IS_PED_IN_VEHICLE") && has("TASK_LEAVE_VEHICLE");
    canReadReplicaDeath = has("IS_ENTITY_DEAD");
    canControlReplicaRagdoll = has("SET_PED_CAN_RAGDOLL");
    wchar_t traffic[2]{};
    const bool streamed = GetEnvironmentVariableW(L"SIXGTA_BRIDGE_MOTION_RAIL", traffic, 2) == 1 && traffic[0] == L'1';
    motionSupported = streamed && has("IS_PED_WALKING") && has("IS_PED_RUNNING") && has("IS_PED_SPRINTING") &&
        has("TASK_FORCE_MOTION_STATE") && has("IS_PED_IN_ANY_VEHICLE");
    const bool extended = GetEnvironmentVariableW(L"SIXGTA_BRIDGE_OBSERVED_APPEARANCE", traffic, 2) == 1 && traffic[0] == L'1';
    const bool weapons = GetEnvironmentVariableW(L"SIXGTA_BRIDGE_HELD_ITEM", traffic, 2) == 1 && traffic[0] == L'1';
    heldItemsSupported = weapons && api->game_build() == online::build_profile::game && true && true && api->script_object_pin && api->script_object_unpin &&
        has("GET_CURRENT_PED_WEAPON") && has("SET_CURRENT_PED_WEAPON") && has("IS_PED_ARMED") &&
        has("IS_PED_A_PLAYER") && has("_GET_DEFAULT_UNARMED_WEAPON_HASH") && has("_IS_PED_CURRENT_WEAPON_HOLSTERED") &&
        has("HAS_PED_GOT_WEAPON") && has("IS_WEAPON_VALID") && has("VI_GIVE_ITEM_TO_PED_ASYNC");
    aimSupported = extended && has("IS_PLAYER_FREE_AIMING") && has("GET_PLAYER_INDEX");
    crouchSupported = extended && has("IS_PED_DUCKING");
    swimSupported = extended && has("IS_PED_SWIMMING_UNDER_WATER");
    railSupported = streamed && SHVI_API_HAS(api, world_get_all) && api->world_get_all &&
        has("GET_ENTITY_MODEL") && has("SET_MISSION_TRAIN_COORDS") && has("SET_TRAIN_SPEED") &&
        has("GET_ENTITY_SPEED") && has("GET_ENTITY_FORWARD_VECTOR");
    railConsistSupported = railSupported && has("GET_TRAIN_CARRIAGE");
    canReportTraffic = GetEnvironmentVariableW(L"SIXGTA_BRIDGE_TRAFFIC", traffic, 2) == 1 && traffic[0] == L'1' &&
        has("GET_VEHICLE_PED_IS_USING") && has("GET_PED_IN_VEHICLE_SEAT");
    sharedTraffic = canRenderPopulationVehicle &&
        GetEnvironmentVariableW(L"SIXGTA_BRIDGE_SHARED_TRAFFIC", traffic, 2) == 1 && traffic[0] == L'1';
    canAnimateTraffic = has("SET_VEHICLE_FORWARD_SPEED") && has("SET_VEHICLE_STEER_BIAS") &&
        has("IS_VEHICLE_ON_ALL_WHEELS");
    canCheckBikeRider = canAnimateTraffic && has("IS_PED_ON_ANY_BIKE");
    canFlyPeds = canRenderPopulation && has("_GET_IS_BIRD") && has("TASK_FLY_TO_COORD") &&
        has("SET_ENTITY_HAS_GRAVITY");
    canReadBirdWaterHeight = canFlyPeds && has("GET_WATER_HEIGHT_NO_WAVES");
    canReadFrozen = has("_IS_ENTITY_FROZEN");
    canProjectTraffic = presented && has("GET_FINAL_RENDERED_CAM_COORD") && has("GET_SCREEN_COORD_FROM_WORLD_COORD");
    ambientSupported = sharedTraffic && canReportTraffic && SHVI_API_HAS(api, world_get_all) && api->world_get_all &&
        GetEnvironmentVariableW(L"SIXGTA_BRIDGE_AMBIENT", traffic, 2) == 1 && traffic[0] == L'1' &&
        has("IS_ENTITY_A_MISSION_ENTITY") && has("IS_PED_A_PLAYER") && has("IS_ENTITY_VISIBLE") &&
        has("SET_ENTITY_VISIBLE") && has("GET_ENTITY_COLLISION_DISABLED") && has("GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS");
    pedsSupported = ambientSupported && GetEnvironmentVariableW(L"SIXGTA_BRIDGE_PEDS", traffic, 2) == 1 &&
        traffic[0] == L'1' && has("TASK_WANDER_STANDARD") && has("CLEAR_PED_TASKS") &&
        has("IS_PED_IN_ANY_VEHICLE") && has("IS_ENTITY_DEAD") && has("SET_ENTITY_HEALTH") && has("GET_ENTITY_MODEL");
    canDriveAmbient = ambientSupported && has("TASK_VEHICLE_DRIVE_WANDER") && has("CLEAR_PED_TASKS") &&
        has("SET_VEHICLE_FORWARD_SPEED");
    canMelee = has("IS_PED_IN_MELEE_COMBAT") && has("GET_MELEE_TARGET_FOR_PED") &&
        has("HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY") && has("CLEAR_ENTITY_LAST_DAMAGE_ENTITY") &&
        has("APPLY_DAMAGE_TO_PED") && has("IS_PED_IN_ANY_VEHICLE") && has("IS_ENTITY_DEAD");
    canFall = canMelee && canControlReplicaRagdoll && has("TASK_KNOCKED_OUT") &&
        has("CLEAR_PED_TASKS") && has("FREEZE_ENTITY_POSITION");
    canPvp = canMelee && has("IS_PED_SHOOTING") && has("GET_CURRENT_PED_WEAPON") && has("IS_PED_ARMED") &&
        has("_GET_DEFAULT_UNARMED_WEAPON_HASH") && has("_IS_PED_CURRENT_WEAPON_HOLSTERED") &&
        has("GET_ENTITY_HEALTH") && has("GET_ENTITY_MAX_HEALTH") && has("SET_ENTITY_HEALTH");
    canReadKiller = canPvp && has("GET_PED_SOURCE_OF_DEATH");
    canSetPeerDamageGroup = has("GET_PED_RELATIONSHIP_GROUP_HASH") &&
        has("SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP") &&
        has("SET_ENTITY_ONLY_DAMAGED_BY_RELATIONSHIP_GROUP");
    canSetPeerLod = has("GET_ENTITY_LOD_DIST") && has("SET_ENTITY_LOD_DIST");
    canShowPeer = has("IS_ENTITY_VISIBLE") && has("SET_ENTITY_VISIBLE");

    char names[192]{};
    const auto size = GetEnvironmentVariableA("SIXGTA_BRIDGE_BOT_NAMES", names, sizeof(names));
    std::string_view remaining(names, size < sizeof(names) ? size : 0);
    for (std::size_t i = 0; i < botNames.size(); ++i) {
        const auto separator = remaining.find('|');
        const auto name = remaining.substr(0, separator);
        botNames[i] = name.empty() ? "Бот " + std::to_string(i + 1) : std::string(name);
        remaining = separator == std::string_view::npos ? std::string_view{} : remaining.substr(separator + 1);
    }
}

game::Vec3 RemotePlayers::coordinates(const Pose& pose) const {
    return {origin.x + pose.x, origin.y + pose.y, origin.z + pose.z, 0.f};
}

void RemotePlayers::prepareReconnect(shvi_entity_ref occupiedVehicle) {
    playerMap.clear();
    railUnits.clear();
    sentMotion = -1;
    pendingVehicles.clear();
    ambientSources.clear();
    for (auto& actor : actors) {
        if (!valid(occupiedVehicle) || !actor.vehicle() || !same(actor.entity, occupiedVehicle)) continue;
        if (actor.populationKind == 5) {
            pendingVehicles.emplace(actor.id, PendingVehicle{occupiedVehicle, 0});
        }
        actor.entity = {};
        remove(actor);
        break;
    }
    accept({});
}

void RemotePlayers::finishReconnect() {
    const auto expires = GetTickCount64() + 8000;
    for (auto& [id, pending] : pendingVehicles) pending.expires = expires;
}

void RemotePlayers::accept(const Snapshot& snapshot) {
    std::unordered_map<std::string_view,Actor*> occupied;
    std::array<std::vector<Actor*>,3> empty;
    for (std::size_t i=actors.size();i--;) {
        auto& actor=actors[i];
        actor.present = false;
        if (actor.id.empty()) empty[i<playerCapacity ? 0 : i<standardActorCapacity ? 1 : 2].push_back(&actor);
        else occupied.emplace(actor.id,&actor);
    }
    for (const auto& peer : snapshot.peers) {
        const auto existing=occupied.find(peer.id);
        if (existing!=occupied.end()) {
            auto& actor=*existing->second;
            // A neighbour can leave the fast nearest-player feed while a
            // previously assembled wide-area page still contains its old pose.
            if (!actor.bot && !actor.populationKind && peer.sequence<actor.peerSequence) {
                actor.present=true;
                continue;
            }
            if (actor.bot != peer.bot || !peer.appearance.model) continue;
            if (actor.populationKind != peer.populationKind) {
                if (actor.populationKind != 6 || peer.populationKind != 5 ||
                    actor.appearance.model != peer.appearance.model) continue;
                // The driver registered an existing ambient vehicle under the same ID.
                actor.populationKind = 5;
                actor.grounded = false;
            }
            const bool modelChanged = actor.appearance.model != peer.appearance.model;
            const bool outfitChanged = actor.appearance.outfit != peer.appearance.outfit;
            if (modelChanged || outfitChanged) {
                if (peer.bot || peer.populationKind) continue;
                // Outfit zero means the model's default. Recreate it to remove the previous outfit.
                actor.rebuildSkin |= modelChanged || !peer.appearance.outfit;
                if (actor.rebuildSkin && !actor.task) actor.retryAt = 0;
                actor.appearance = peer.appearance;
                actor.outfitFinished = false;
                actor.nextOutfitRetry = 0;
            }
            actor.present = true;
            actor.peerSequence = peer.sequence;
            actor.target = peer.pose;
            actor.seats = peer.seats;
            actor.dead = peer.dead;
            continue;
        }
        if (!peer.appearance.model || (peer.populationKind && !canRenderPopulation) ||
            (peer.populationKind >= 3 && peer.populationKind <= 6 && !canRenderPopulationVehicle) ||
            (peer.populationKind == 7 && !pedsSupported)) continue;
        const bool crowd = peer.populationKind == crowdKind;
        const bool player=!peer.bot && !peer.populationKind;
        auto& available=empty[player ? 0 : crowd ? 2 : 1];
        if (available.empty()) continue;
        auto* free=available.back();
        available.pop_back();
        free->id = peer.id;
        free->name = peer.name;
        free->target = peer.pose;
        free->peerSequence = peer.sequence;
        free->appearance = peer.appearance;
        free->bot = peer.bot;
        free->populationKind = peer.populationKind;
        free->seats = peer.seats;
        free->dead = peer.dead;
        free->present = true;
        if (crowd) free->nextGroundSample = GetTickCount64() + (free-actors.data()-standardActorCapacity)*12;
        if (peer.populationKind == 5) {
            const auto pending = pendingVehicles.find(peer.id);
            if (pending != pendingVehicles.end()) {
                if (valid(pending->second.entity)) {
                    free->entity = pending->second.entity;
                }
                pendingVehicles.erase(pending);
            }
        }
    }
}

void RemotePlayers::request(Actor& actor, float spawnRadius) {
    const auto now = GetTickCount64();
    if (now < actor.retryAt) return;
    const auto at = coordinates(actor.target);
    const auto here = game::ENTITY::GET_ENTITY_COORDS(local, true);
    if (distance(at, here) > spawnRadius) return;
    if (actor.creationAttempts >= 30) {
        actor.creationAttempts = 0;
        actor.retryAt = now + 3000;
        return;
    }
    const auto* api = shvi::api();
    if (online::owner_tick() != SHVI_OK) return;
    actor.retryAt = now + 500;
    std::uint64_t args[13]{};
    const auto xy = shvi_f2u(at.x) | (shvi_f2u(at.y) << 32);
    const auto heading = shvi_f2u(actor.target.heading * radiansPerDegree);
    if (actor.vehicle()) {
        const auto isVehicle = shvi_engine_hash("IS_MODEL_A_VEHICLE");
        if (actor.populationKind >= 4 && (!api->native_exists(isVehicle) ||
            !(shvi::invoke<std::uint64_t>(isVehicle, actor.appearance.model) & 0xFF))) return;
        args[0] = actor.helicopter ? maverick : actor.appearance.model;
        args[3] = 0xFFFFFFFFull << 32;
        args[4] = xy;
        args[5] = shvi_f2u(at.z);
        args[6] = heading;
        args[7] = 1ull << 16;
        args[8] = 1ull << 40;
        args[10] = shvi_f2u(-1.0f) << 32;
    } else {
        if (!(shvi::invoke<std::uint64_t>(shvi_engine_hash("IS_MODEL_A_PED"), actor.appearance.model) & 0xFF)) return;
        args[0] = actor.appearance.model;
        args[1] = xy;
        args[2] = shvi_f2u(at.z);
        args[3] = heading;
        args[6] = 1;
        args[10] = 1;
    }
    std::uint64_t task{};
    const int rc = api->script_function_call(nativeScript, actor.vehicle() ? createVehicle : createPed,
                                             args, 13, &task, 1);
    if (rc == SHVI_OK && task && failedAtOnce(task)) {
        ++actor.creationAttempts;
        actor.retryAt = now + 100;
        return;
    }
    if (rc == SHVI_OK && task && api->script_object_pin(task, &actor.pin) == SHVI_OK) {
        actor.task = task;
        actor.retryAt = now + 3000;
        return;
    }
    if (rc == SHVI_E_NOT_READY) {
        ++actor.creationAttempts;
        actor.retryAt = now + 100;
    }
}

void RemotePlayers::update(LocalBridge& bridge) {
    const auto* api = shvi::api();
    const auto here = game::ENTITY::GET_ENTITY_COORDS(local, true);
    const auto sampleTime = GetTickCount64();
    if (canReportTraffic && online::owner_tick() == SHVI_OK) {
        if (valid(game::PED::GET_VEHICLE_PED_IS_USING(local, false))) onFootSince = 0;
        else if (!onFootSince) onFootSince = sampleTime;
        if (onFootSince && sampleTime - onFootSince >= 600) {
            for (auto& car : actors) {
                if (car.present && (car.populationKind == 3 || car.populationKind == 5) &&
                    (car.seats[0] == "self" || car.seats[1] == "self") && sampleTime >= car.nextSeatReport &&
                    bridge.populationSeat(car.id,-1)) car.nextSeatReport = sampleTime + 250;
            }
        }
    }
    playerMap.update(bridge,origin,sampleTime,game::CAM::IS_GAMEPLAY_CAM_RENDERING());
    if (sampleTime>=nextPeerStreamReady) {
        bridge.playerStreamReady();
        nextPeerStreamReady=sampleTime+1000;
    }
    std::array<bool,playerCapacity> peerLoads{};
    if (sampleTime>=nextPeerLoad && online::owner_tick()==SHVI_OK) {
        nextPeerLoad=sampleTime+65;
        std::vector<PeerLoad> waiting;
        unsigned active{};
        for (std::size_t i=0;i<playerCapacity;++i) {
            const auto& actor=actors[i];
            if (actor.task || actor.outfitTask) { ++active; continue; }
            if (!actor.present) continue;
            const bool hasEntity=actor.entity.lo || actor.entity.hi;
            if (hasEntity ? actor.outfitFinished || !actor.appearance.outfit || actor.nextOutfitRetry>sampleTime
                          : actor.retryAt>sampleTime) continue;
            const auto at=coordinates(actor.target);
            const float dx=at.x-here.x,dy=at.y-here.y,dz=at.z-here.z;
            const float d2=dx*dx+dy*dy+dz*dz;
            if (peerInLoadRange(d2,hasEntity)) waiting.push_back({d2,i});
        }
        peerLoads=grantPeerLoads(waiting,active);
    }
    if (canRenderPopulation && canWalkToCoord && sampleTime >= nextCrowdReady) {
        bridge.crowdReady();
        nextCrowdReady = sampleTime + 800;
    }
    if (heldItemsSupported && sampleTime >= nextHeldSample && online::owner_tick() == SHVI_OK) {
        nextHeldSample = sampleTime + 100;
        std::uint32_t item{};
        if (valid(local) && same(local, game::PLAYER::PLAYER_PED_ID()) && readHeldItem(local, item) &&
            (item != sentHeldItem || sampleTime >= nextHeldReport) && bridge.sendHeldItem(item)) {
            sentHeldItem = item;
            nextHeldReport = sampleTime + 600;
        }
    }
    if (railSupported && sampleTime >= nextRail && online::owner_tick() == SHVI_OK) {
        nextRail = sampleTime + 250;
        updateRail(bridge, here, sampleTime);
    }
    if (motionSupported && sampleTime >= nextMotionSample && online::owner_tick() == SHVI_OK) {
        nextMotionSample = sampleTime + 50;
        unsigned gait = 0;
        if (!game::PED::IS_PED_IN_ANY_VEHICLE(local, false, false, false)) {
            if (swimSupported && game::PED::IS_PED_SWIMMING_UNDER_WATER(local)) gait = 6;
            else if (canCheckAirborne && game::PED::IS_PED_JUMPING(local)) gait = 7;
            else if (canCheckAirborne && (game::PED::IS_PED_FALLING(local) || game::ENTITY::IS_ENTITY_IN_AIR(local))) gait = 8;
            else if (aimSupported && game::PLAYER::IS_PLAYER_FREE_AIMING(game::PLAYER::GET_PLAYER_INDEX())) gait = 4;
            else if (crouchSupported && game::PED::IS_PED_DUCKING(local) && game::TASK::IS_PED_RUNNING(local)) gait = 5;
            else {
                if (game::TASK::IS_PED_SPRINTING(local)) gait = 3;
                else if (game::TASK::IS_PED_RUNNING(local)) gait = 2;
                else if (game::TASK::IS_PED_WALKING(local)) gait = 1;
            }
        }
        if ((sentMotion != static_cast<int>(gait) || sampleTime >= nextMotion) && bridge.sendMotion(gait)) {
            sentMotion = static_cast<int>(gait);
            nextMotion = sampleTime + 350;
        }
    }
    const bool managedPopulation = std::any_of(actors.begin(), actors.end(), [](const Actor& actor) {
            return (actor.populationKind == 1 || actor.populationKind == 2) && !actor.vehicle() && actor.present && actor.grounded;
        });
    const auto has = [api](const char* name) { return api->native_exists(shvi_engine_hash(name)) != 0; };
    if (managedPopulation || bridge.backgroundPedsDisabled() || bridge.serverWorld()) {
        if (has("SET_PED_DENSITY_MULTIPLIER_THIS_FRAME")) game::PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(0.f);
        if (has("SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME")) game::PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(0.f);
        if (has("_SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME")) game::PED::_SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME(0.f);
    }
    if (managedPopulation || bridge.backgroundTrafficDisabled() || bridge.serverWorld()) {
        if (has("SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME")) game::VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f);
        if (has("SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME")) game::VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f);
        if (has("SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME")) game::VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f);
    }
    int crowdBudget = -1;
    trafficSimulationClaimed = false;
    for (auto& actor : actors) {
        if (actor.id.empty()) continue;
        if (actor.populationKind == crowdKind) {
            if (crowdBudget < 0) {
                // Regular players/NPCs above have already requested their models.
                const int pending = static_cast<int>(std::count_if(actors.begin(),actors.end(),[](const Actor& a) {
                    return a.task || a.outfitTask;
                }));
                crowdBudget = std::clamp(4-pending,0,2);
            }
            updatePopulation(actor,bridge,&crowdBudget);
            continue;
        }
        if (actor.populationKind == 7) {
            updateSharedPed(actor, bridge);
            continue;
        }
        if (actor.populationKind >= 4) {
            updateTraffic(actor, bridge);
            continue;
        }
        if (actor.populationKind) {
            updatePopulation(actor, bridge);
            continue;
        }
        if (actor.rebuildSkin) {
            if (actor.task && !finishCreation(actor)) continue;
            Actor replacement{};
            if (actor.present) {
                replacement.id = actor.id;
                replacement.name = actor.name;
                replacement.appearance = actor.appearance;
                replacement.target = actor.target;
                replacement.peerSequence = actor.peerSequence;
                replacement.retryAt = actor.retryAt;
                replacement.speakingUntil = actor.speakingUntil;
                replacement.shouting = actor.shouting;
                replacement.present = true;
            }
            remove(actor);
            if (actor.id.empty()) actor = std::move(replacement);
            continue;
        }
        if (actor.task) {
            if (!finishCreation(actor)) continue;
            if (valid(actor.entity)) {
                constexpr auto getModel = shvi::sdk::EngineHash("GET_ENTITY_MODEL");
                if (!actor.bot && has("GET_ENTITY_MODEL") &&
                    shvi::invoke<std::uint64_t>(getModel, actor.entity.lo, actor.entity.hi) != actor.appearance.model) {
                    actor.rebuildSkin = true;
                    actor.retryAt = sampleTime + 2000;
                    api->log("6GTA online: remote actor model differs from its network appearance");
                    continue;
                }
                actor.previousTarget = coordinates(actor.target);
                actor.observeAfter = GetTickCount64() + 2000;
                actor.trackingMovement = false;
                actor.observedMovement = false;
                actor.motion = -1;
                actor.held = {};
                actor.healthRevision = actor.nextHealthCheck = actor.deathObserved = 0;
                actor.pvpHitHistory={};
                if (!actor.bot) {
                    if (!claimMissionEntity(actor.entity)) {
                        actor.retryAt = sampleTime + 500;
                        continue;
                    }
                    if (canShowPeer && !game::ENTITY::IS_ENTITY_VISIBLE(actor.entity))
                        game::ENTITY::SET_ENTITY_VISIBLE(actor.entity,true);
                    if (canSetPeerLod) {
                        const auto original=game::ENTITY::GET_ENTITY_LOD_DIST(actor.entity);
                        if (original<int(peerExitRadius)) game::ENTITY::SET_ENTITY_LOD_DIST(actor.entity,int(peerExitRadius));
                        if (!loggedPeerLod) {
                            char message[128];
                            std::snprintf(message,sizeof(message),"6GTA online: player LOD initial=%d current=%d range=%d",
                                original,game::ENTITY::GET_ENTITY_LOD_DIST(actor.entity),int(peerExitRadius));
                            api->log(message);
                            loggedPeerLod=true;
                        }
                    }
                }
                actor.followingOnFoot = actor.grounded = false;
                actor.groundTravel = {};
                actor.peerCorrection = {};
                actor.groundConfirmedUntil = actor.nextGroundSample = 0;
                game::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(actor.entity, true);
                const bool canHit = canMelee && (!actor.bot || canFall);
                game::ENTITY::SET_ENTITY_COLLISION(actor.entity, canHit, canHit, false);
                if (!actor.bot && canControlReplicaRagdoll) game::PED::SET_PED_CAN_RAGDOLL(actor.entity, false);
                if (canHit && api->native_exists(shvi_engine_hash("SET_ENTITY_CAN_BE_DAMAGED"))) {
                    game::ENTITY::SET_ENTITY_CAN_BE_DAMAGED(actor.entity, true);
                }
                if (!actor.bot && canHit && canSetPeerDamageGroup) {
                    const auto group = game::PED::GET_PED_RELATIONSHIP_GROUP_HASH(local);
                    game::ENTITY::SET_ENTITY_ONLY_DAMAGED_BY_RELATIONSHIP_GROUP(actor.entity,false,group);
                    game::ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP(actor.entity,true,group);
                }
                api->log("6GTA online: remote player actor created");
                actor.outfitFinished = false;
                actor.nextOutfitRetry = 0;
            }
        }
        const auto target = coordinates(actor.target);
        const bool remotePlayer = !actor.bot;
        const float range=remotePlayer ? distance(here,target) : 0.f;
        const auto index=static_cast<std::size_t>(&actor-actors.data());
        const bool grant=index<peerLoads.size() && peerLoads[index];
        const bool outOfRange = remotePlayer && range > peerExitRadius;
        if (!actor.present || (outOfRange && valid(actor.entity))) {
            remove(actor);
        } else if (valid(actor.entity)) {
            if (range>35.f && !grant && !actor.outfitTask && sampleTime<actor.nextDistantTick) continue;
            actor.nextDistantTick=sampleTime+(range>150.f ? 150 : range>75.f ? 75 : 40);
            if (!actor.onScreen && game::ENTITY::IS_ENTITY_ON_SCREEN(actor.entity)) {
                actor.onScreen = true;
                api->log("6GTA online: remote player actor visible");
            }
            const auto* hp=remotePlayer && canPvp ? bridge.pvpHealth(actor.id) : nullptr;
            if (hp && updateReplicaHealth(actor,hp,sampleTime)) continue;
            if (!hp && remotePlayer && canReadReplicaDeath && game::ENTITY::IS_ENTITY_DEAD(actor.entity)) {
                remove(actor);
                if (actor.id.empty()) api->log("6GTA online: dead remote actor removed for snapshot recreation");
                continue;
            }
            if (!actor.outfitFinished && sampleTime >= actor.nextOutfitRetry &&
                (actor.bot || !actor.appearance.outfit || actor.outfitTask || grant)) {
                const auto outfit = updateOutfit(actor, true);
                actor.outfitFinished = outfit == OutfitResult::applied;
                if (outfit == OutfitResult::rejected) actor.nextOutfitRetry = sampleTime + 2000;
            }
            updateRider(actor);
            if (heldItemsSupported && remotePlayer && online::owner_tick() == SHVI_OK) {
                if (actor.giveTask) {
                    std::int32_t done{};
                    if ((online::task_completed(api, actor.giveTask, &done) == SHVI_OK && done) ||
                        sampleTime >= actor.giveDeadline) {
                        api->script_object_unpin(actor.givePin);
                        actor.giveTask = actor.givePin = 0;
                    }
                }
                std::uint32_t desired{};
                const bool fresh = bridge.heldItemOf(actor.id, desired);
                WeaponAccess weapon{actor.entity, local, actor.giveTask, actor.givePin, actor.giveDeadline, sampleTime};
                actor.held.observe(weapon, fresh ? &desired : nullptr, sampleTime);
            }
            if (actor.seated) {
                actor.motion = -1;
                (void)bridge.consumeJump(actor.id, sampleTime);
                actor.followingOnFoot = false;
                actor.groundTravel = {};
                actor.groundConfirmedUntil = 0;
                continue;
            }
            if (updateFall(actor,bridge.fallen(actor.id))) continue;
            const int gait = motionSupported && remotePlayer ? bridge.motionOf(actor.id) : -1;
            const bool ownerTick = online::owner_tick() == SHVI_OK;
            const bool candidate = actor.groundTravel.candidate(actor.bot,gait,actor.target,sampleTime);
            if (ownerTick && canWalkPeers) {
                const bool inVehicle = (candidate || actor.followingOnFoot) &&
                    game::PED::IS_PED_IN_ANY_VEHICLE(actor.entity,false,false,false);
                const bool onFoot = candidate && !inVehicle && !(actor.bot && canReadReplicaDeath && game::ENTITY::IS_ENTITY_DEAD(actor.entity)) &&
                    groundBelowPeer(actor,sampleTime);
                if (onFoot != actor.followingOnFoot) {
                    if (onFoot) {
                        actor.walkerTrail = {};
                        actor.walkerSteering = {};
                        actor.lastWalkerFrame = 0;
                    }
                    // A seat task takes care of its own transition above. For an
                    // on-foot mode switch, release the preceding task exactly once.
                    if (!inVehicle) game::TASK::CLEAR_PED_TASKS(actor.entity,true,true);
                    const bool collision = onFoot || (remotePlayer && canMelee) || (actor.bot && canFall);
                    game::ENTITY::SET_ENTITY_COLLISION(actor.entity,collision,collision,false);
                    if (actor.bot) {
                        game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity,false);
                        actor.grounded = false;
                    }
                    actor.motion = -1;
                    actor.nextTransform = 0;
                    actor.followingOnFoot = onFoot;
                }
                if (onFoot) updateWalker(actor,sampleTime,false,gait);
            }
            if (remotePlayer && ownerTick) {
                if (bridge.consumeJump(actor.id, sampleTime) && canReplayJump)
                    game::TASK::TASK_JUMP(actor.entity, false);
                if (gait > 6) actor.motion = -1;
            }
            if (!actor.followingOnFoot && motionSupported && remotePlayer && ownerTick && gait <= 6) {
                // Script hashes for idle, walk, run, sprint, aim, crouch-run and diving swim.
                constexpr std::uint32_t states[]{0x9072A713, 0xD827C3DB, 0xFFF7E7A4, 0xBD8817DB,
                                                  0x3F67C6AF, 0x3593CF09, 0x916E828C};
                if (gait != actor.motion) {
                    if (gait >= 0 || actor.motion > 0) game::TASK::TASK_FORCE_MOTION_STATE(actor.entity, states[std::max(0,gait)], false);
                    actor.motion = gait;
                }
            }
            const auto current = game::ENTITY::GET_ENTITY_COORDS(actor.entity, true);
            if (!actor.observedMovement && actor.trackingMovement && distance(current, actor.movementStart) > .3f &&
                distance(current, actor.movementTarget) + .1f < distance(actor.movementStart, actor.movementTarget)) {
                actor.observedMovement = true;
                api->log("6GTA online: remote actor followed a new network position in the game world");
            }
            const auto now = GetTickCount64();
            if (actor.trackingMovement && now >= actor.movementProbeUntil) {
                actor.trackingMovement = false;
                actor.previousTarget = actor.movementTarget;
            }
            if (now < actor.observeAfter) actor.previousTarget = target;
            if (!actor.observedMovement && !actor.trackingMovement && distance(target, actor.previousTarget) > .5f) {
                actor.trackingMovement = true;
                actor.movementStart = current;
                actor.movementTarget = target;
                actor.movementProbeUntil = now + 1500;
            }
            if (!actor.followingOnFoot && now >= actor.nextTransform && ownerTick) {
                const Pose at{current.x-origin.x,current.y-origin.y,current.z-origin.z,0.f};
                if (remotePlayer ? actor.peerCorrection.required(at,actor.target,gait) : distance(target,current)>.08f) {
                    auto correction = target;
                    if (remotePlayer && distance(current,target)<4.f) {
                        correction = {current.x+(target.x-current.x)*.55f,current.y+(target.y-current.y)*.55f,
                                      current.z+(target.z-current.z)*.55f,0.f};
                    }
                    game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor.entity, correction, true, false, false, 0.f);
                }
                if (actor.bot && !actor.grounded && api->native_exists(shvi_engine_hash("FREEZE_ENTITY_POSITION")) &&
                    distance(target, game::ENTITY::GET_ENTITY_COORDS(actor.entity, true)) <= .08f) {
                    game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity, true);
                    actor.grounded = true;
                }
                const auto desired = actor.target.heading * radiansPerDegree;
                if (std::abs(std::remainder(desired - game::ENTITY::GET_ENTITY_HEADING(actor.entity), 6.2831853f)) > .02f) {
                    game::ENTITY::SET_ENTITY_HEADING(actor.entity, desired);
                }
                actor.nextTransform = now + 50;
            }
        } else {
            actor.entity = {};
            actor.onScreen = false;
            if (actor.bot) request(actor);
            else if (grant) request(actor, peerEnterRadius);
        }
    }
    if (canReportTraffic) reportTraffic(bridge);
    if (ambientSupported) updateAmbient(bridge, here);
    if (pedsSupported) scanPeds(bridge, here);
}

void RemotePlayers::updateMelee(LocalBridge& bridge, const SessionEvents& events, bool allowAttack, bool damageDisabled) {
    if (!canMelee || !valid(local) || online::owner_tick() != SHVI_OK) return;
    const auto now = GetTickCount64();
    const bool pvp=canPvp && bridge.supportsPvp();
    if (pvp) updatePvp(bridge,events,allowAttack,damageDisabled,now);
    if (now >= nextMeleeReady) {
        bridge.meleeReady();
        if (canFall) bridge.knockdownReady();
        nextMeleeReady = now + 1000;
    }
    if (!pvp && events.meleeDamage > appliedMeleeDamage) {
        const auto amount = events.meleeDamage - appliedMeleeDamage;
        appliedMeleeDamage = events.meleeDamage;
        if (!damageDisabled && !game::ENTITY::IS_ENTITY_DEAD(local) &&
            !game::PED::IS_PED_IN_ANY_VEHICLE(local, false, false, false)) {
            const auto attacker = std::find_if(actors.begin(), actors.end(), [&](const Actor& actor) {
                return actor.id == events.meleeAttacker && valid(actor.entity);
            });
            const auto source = attacker == actors.end() ? shvi_entity_ref{} : attacker->entity;
            game::PED::APPLY_DAMAGE_TO_PED(local, static_cast<int>(std::min<std::uint64_t>(amount, 500)),
                                           0, source, false, 0xA2719263u);
        }
    }
    if (!allowAttack || now < nextMeleeReport || !game::PED::IS_PED_IN_MELEE_COMBAT(local)) return;
    const auto target = game::PED::GET_MELEE_TARGET_FOR_PED(local);
    if (!valid(target) || !game::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(target, local, true, true)) return;
    const auto peer = std::find_if(actors.begin(), actors.end(), [&](const Actor& actor) {
        return actor.present && !actor.vehicle() && !actor.seated && same(actor.entity, target);
    });
    bool sent = false;
    if (peer != actors.end()) {
        sent = !peer->bot && !peer->populationKind ? !pvp && bridge.meleeHit(peer->id) : canFall && bridge.actorHit(peer->id);
    } else if (canFall) {
        const auto bot=std::find_if(bots.begin(),bots.end(),[&](const Actor& actor) {
            return actor.present && same(actor.entity,target);
        });
        if (bot!=bots.end()) sent=bridge.actorHit(static_cast<std::size_t>(bot-bots.begin()));
    }
    if (sent) {
        game::ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(target);
        nextMeleeReport = now + 400;
    }
}

bool RemotePlayers::awaitingPvpRespawn(LocalBridge& bridge,const std::string& self) const {
    const auto* state=canPvp ? bridge.pvpHealth(self) : nullptr;
    return state && state->hp==0;
}

void RemotePlayers::updatePvp(LocalBridge& bridge,const SessionEvents& events,bool allowAttack,bool immune,std::uint64_t now) {
    const bool dead=game::ENTITY::IS_ENTITY_DEAD(local);
    std::uint32_t current{};
    if (!dead) readHeldItem(local,current);
    if (now>=nextPvpReady || current!=activeItem || immune!=immuneReported) {
        if (bridge.pvpReady(immune,current)) {
            nextPvpReady=now+800;
            activeItem=current;
            immuneReported=immune;
        }
    }
    if (const auto* hp=bridge.pvpHealth(events.self)) {
        life.observe(*hp,game::ENTITY::GET_ENTITY_HEALTH(local),game::ENTITY::GET_ENTITY_MAX_HEALTH(local,false),dead,now,
            [&](int value){game::ENTITY::SET_ENTITY_HEALTH(local,value,{},false,false);},
            [&](std::uint64_t revision){if (allowAttack) bridge.pvpRespawn(revision);});
    }
    pvpHits.sample(local,allowAttack && !dead,current,now);
    if (!pvpHits.active(now) && now<nextIdleHitScan) return;
    nextIdleHitScan=now+120;
    const auto here=game::ENTITY::GET_ENTITY_COORDS(local,true);
    for (std::size_t i=0;i<playerCapacity;++i) {
        auto& actor=actors[i];
        if (!actor.present || distance(here,coordinates(actor.target))>160.f || !valid(actor.entity)) continue;
        pvpHits.inspect(actor.entity,canReadKiller,actor.pvpHitHistory,now,
            [&](bool shot,std::uint32_t weapon){ return bridge.pvpHit(actor.id,shot,weapon); });
    }
}

bool RemotePlayers::updateReplicaHealth(Actor& actor,const PvpHealth* state,std::uint64_t now) {
    if (online::owner_tick()!=SHVI_OK) return !state->hp;
    const bool dead=game::ENTITY::IS_ENTITY_DEAD(actor.entity);
    if (state->hp && dead) {
        // The attacking client can predict a lethal hit before the server replies.
        // Preserve the corpse and the hit evidence during that round trip.
        if (!actor.deathObserved) actor.deathObserved=now;
        if (now>=actor.deathObserved+800) remove(actor);
        return true;
    }
    actor.deathObserved=0;
    if (state->revision!=actor.healthRevision || now>=actor.nextHealthCheck) {
        const auto maximum=game::ENTITY::GET_ENTITY_MAX_HEALTH(actor.entity,false);
        if (maximum>0) {
            const int desired=scaledHealth(maximum,state->hp);
            if (!dead && game::ENTITY::GET_ENTITY_HEALTH(actor.entity)!=desired) {
                if (!desired && canControlReplicaRagdoll) game::PED::SET_PED_CAN_RAGDOLL(actor.entity,true);
                game::ENTITY::SET_ENTITY_HEALTH(actor.entity,desired,{},false,false);
            }
            actor.healthRevision=state->revision;
            actor.nextHealthCheck=now+500;
        }
    }
    return !state->hp;
}

bool RemotePlayers::updateFall(Actor& actor, const FallState* state, bool localBot) {
    if (!canFall || (!state && !actor.falling) || actor.dead || !valid(actor.entity) ||
        online::owner_tick()!=SHVI_OK || same(actor.entity,local) ||
        same(actor.entity,game::PLAYER::PLAYER_PED_ID()) || game::ENTITY::IS_ENTITY_DEAD(actor.entity) ||
        game::PED::IS_PED_IN_ANY_VEHICLE(actor.entity,false,false,false)) return false;
    if (state) {
        if (!actor.falling || actor.fallRevision!=state->revision) {
            game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity,false);
            game::PED::SET_PED_CAN_RAGDOLL(actor.entity,true);
            game::TASK::TASK_KNOCKED_OUT(actor.entity,0,false);
            actor.fallRevision=state->revision;
            actor.falling=true;
        }
        return true;
    }
    game::TASK::CLEAR_PED_TASKS(actor.entity,true,true);
    if (!actor.bot && !actor.populationKind) game::PED::SET_PED_CAN_RAGDOLL(actor.entity,false);
    if (actor.populationKind==7 && actor.ownsPed) game::TASK::TASK_WANDER_STANDARD(actor.entity,0.f,0);
    if (localBot) game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity,true);
    else if (actor.bot) actor.grounded=false;
    actor.walkerTrail={};
    actor.walkerSteering={};
    actor.followingOnFoot=false;
    actor.lastWalkerFrame=actor.nextTransform=0;
    actor.motion=-1;
    actor.falling=false;
    return false;
}

void RemotePlayers::updatePopulation(Actor& actor, LocalBridge& bridge, int* crowdBudget) {
    const auto* api = shvi::api();
    if (actor.task && !finishCreation(actor)) return;
    if (!actor.present) {
        remove(actor);
        return;
    }
    if (online::owner_tick() != SHVI_OK) return;
    auto target = coordinates(actor.target);
    const auto now = GetTickCount64();
    if (!valid(actor.entity)) {
        if (actor.vehicle()) {
            if (now < actor.retryAt) return;
            if (!canRequestTraffic(actor)) {
                actor.retryAt = now + 180;
                return;
            }
        }
        if (crowdBudget && (*crowdBudget == 0 || now < actor.retryAt || now < actor.nextGroundSample)) return;
        if (actor.grounded) {
            actor.grounded = false;
            actor.foundGround = false;
            actor.walkerTrail = {};
            actor.walkerSteering = {};
            actor.lastWalkerFrame = 0;
            actor.outfitFinished = false;
        }
        game::STREAMING::REQUEST_COLLISION_AT_COORD(target);
        if (!actor.foundGround) {
            if (!sampleGround(local, target, 4.f, 12.f, .65f, actor.groundProbe, actor.populationGround)) {
                if (crowdBudget && !actor.groundProbe) actor.nextGroundSample = now + 240;
                return;
            }
            actor.foundGround = true;
        }
        const auto requested = actor.target;
        actor.target.z = actor.populationGround - origin.z + (actor.vehicle() ? .85f : .25f);
        request(actor, actor.vehicle() ? 250.f : 150.f);
        if (crowdBudget && actor.retryAt > now) --*crowdBudget;
        actor.target = requested;
        return;
    }
    if (!actor.grounded) {
        if (!game::ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(actor.entity)) return;
        if (actor.vehicle()) {
            if (!game::VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(actor.entity, true, 0, false)) return;
        } else {
            game::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(actor.entity, true);
            game::ENTITY::SET_ENTITY_COLLISION(actor.entity, true, true, false);
        }
        game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity, actor.vehicle());
        actor.grounded = true;
        actor.populationGround = game::ENTITY::GET_ENTITY_COORDS(actor.entity, true).z;
        actor.previousTarget = target;
        api->log("6GTA online: shared population entity created");
    }
    if (actor.vehicle()) {
        if (updateVehicleSeats(actor, bridge, now)) return;
        // The initial replicated pose carries the zone's reference height.
        if (distance(actor.previousTarget, target) < .02f) target.z = actor.populationGround;
    } else {
        if (canReadReplicaDeath && game::ENTITY::IS_ENTITY_DEAD(actor.entity)) { remove(actor); return; }
        if (crowdBudget && !actor.outfitFinished && (actor.outfitTask || *crowdBudget > 0)) {
            const bool starting = !actor.outfitTask;
            actor.outfitFinished = updateOutfit(actor,true) != OutfitResult::pending;
            if (starting && actor.outfitTask) --*crowdBudget;
        }
        if (!updateFall(actor,bridge.fallen(actor.id))) updateWalker(actor,now,true,crowdBudget ? 2 : -1);
        return;
    }
    if (now < actor.nextTransform) return;
    const auto current = game::ENTITY::GET_ENTITY_COORDS(actor.entity, true);
    if (distance(current, target) > .02f) {
        target.x = current.x + (target.x - current.x) * .5f;
        target.y = current.y + (target.y - current.y) * .5f;
        target.z = current.z + (target.z - current.z) * .5f;
        game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor.entity, target, true, false, false, 0.f);
    }
    game::ENTITY::SET_ENTITY_HEADING(actor.entity, actor.target.heading * radiansPerDegree);
    actor.nextTransform = now + 35;
}

bool RemotePlayers::groundBelowPeer(Actor& actor, std::uint64_t now) {
    // The ground at an unchanged position is already known. Do not lose it
    // while distant collision data streams out, then restart a standing task.
    const bool sameFloor=actor.groundConfirmedUntil && walkerDistance(actor.confirmedGroundAt,actor.target)<.07f &&
        std::abs(actor.confirmedGroundAt.z-actor.target.z)<.05f;
    if (sameFloor && !actor.groundProbe) return true;
    if (actor.groundProbe || now >= actor.nextGroundSample) {
        if (!actor.groundProbe) actor.probingAt = actor.target;
        const auto at = coordinates(actor.probingAt);
        float surface{};
        if (sampleGround(local,at,1.25f,3.f,.45f,actor.groundProbe,surface) &&
            at.z-surface >= -.65f && at.z-surface <= 1.65f) {
            actor.confirmedGroundAt = actor.probingAt;
            actor.groundRootHeight=std::clamp(at.z-surface,0.f,1.65f);
            actor.groundConfirmedUntil = now+900;
        }
        if (!actor.groundProbe) actor.nextGroundSample = now+180;
    }
    return now < actor.groundConfirmedUntil && walkerDistance(actor.confirmedGroundAt,actor.target) <= 3.f &&
        std::abs(actor.confirmedGroundAt.z-actor.target.z) <= .9f;
}

void RemotePlayers::updateWalker(Actor& actor, std::uint64_t now, bool sampleTerrain, int gait) {
    actor.walkerTrail.observe(actor.target,now);
    auto frame = actor.walkerTrail.render(now,sampleTerrain ? 130 : 230);
    if (sampleTerrain) {
        if (actor.groundProbe || now >= actor.nextGroundSample) {
            float ground{};
            if (sampleGround(local,coordinates(frame.pose),4.f,12.f,.65f,actor.groundProbe,ground)) {
                actor.populationGround = ground + .25f;
            }
            if (!actor.groundProbe) actor.nextGroundSample = now + 250;
        }
        frame.pose.z = actor.populationGround-origin.z;
    }
    const auto at = game::ENTITY::GET_ENTITY_COORDS(actor.entity,true);
    const Pose current{at.x-origin.x, at.y-origin.y, at.z-origin.z, 0.f};
    if (!sampleTerrain && actor.groundConfirmedUntil &&
            belowConfirmedFloor(current, actor.target, actor.confirmedGroundAt, actor.groundRootHeight)) {
        game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor.entity, coordinates(actor.target), true, false, false, 0.f);
        actor.walkerSteering = {};
        return;
    }
    const auto command = actor.walkerSteering.plan(current,frame,now,gait);
    const float dt = actor.lastWalkerFrame ? std::min(.1f,static_cast<float>(now-actor.lastWalkerFrame)*.001f) : 0.f;
    actor.lastWalkerFrame = now;
    if (command.action == WalkerAction::warp) {
        game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor.entity,coordinates(command.goal),true,false,false,0.f);
        game::ENTITY::SET_ENTITY_HEADING(actor.entity,command.goal.heading*radiansPerDegree);
        return;
    }
    if (canWalkToCoord) {
        if (command.action == WalkerAction::walk) {
            // A short on-foot destination, refreshed after a meaningful change. Let
            // the engine advance the skeleton, root motion and ground contacts.
            auto destination=coordinates(command.goal);
            if (actor.followingOnFoot) destination.z+=.1f-actor.groundRootHeight;
            game::TASK::TASK_GO_TO_COORD_ANY_MEANS(actor.entity,destination,command.blend,{},false,0,0.f);
        } else if (command.action == WalkerAction::stand) {
            game::TASK::TASK_STAND_STILL(actor.entity,-1);
        }
    } else {
        // Older native tables can lack locomotion tasks. Keep the network pose
        // continuous and use the registered walk/run states where available.
        if (canForceWalkerGait && command.action != WalkerAction::none) {
            const auto gait = command.action == WalkerAction::stand ? 0x9072A713u :
                              (command.blend > 1.f ? 0xFFF7E7A4u : 0xD827C3DBu);
            game::TASK::TASK_FORCE_MOTION_STATE(actor.entity,gait,false);
        }
        const auto target = coordinates(frame.pose);
        const auto error = distance(at,target);
        if (error > .035f) {
            const float blend = 1.f-std::exp(-14.f*dt);
            const game::Vec3 next{at.x+(target.x-at.x)*blend,at.y+(target.y-at.y)*blend,at.z+(target.z-at.z)*blend,0.f};
            game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor.entity,next,true,true,false,0.f);
        }
    }
    if ((!canWalkToCoord || std::hypot(frame.vx,frame.vy) < .18f) && dt > 0.f) {
        const float h = game::ENTITY::GET_ENTITY_HEADING(actor.entity)/radiansPerDegree;
        const float turn = std::remainder(frame.pose.heading-h,360.f);
        if (std::abs(turn) > 1.f) {
            game::ENTITY::SET_ENTITY_HEADING(actor.entity,(h+std::clamp(turn,-300.f*dt,300.f*dt))*radiansPerDegree);
        }
    }
}

bool RemotePlayers::updateVehicleSeats(Actor& actor, LocalBridge& bridge, std::uint64_t now) {
    int localSeat = -1;
    for (int i = 0; i < 2; ++i) {
        if (same(game::VEHICLE::GET_PED_IN_VEHICLE_SEAT(actor.entity, i - 1), local)) localSeat = i;
    }
    const auto granted = std::find(actor.seats.begin(), actor.seats.end(), "self");
    const int serverSeat = granted == actor.seats.end() ? -1 : static_cast<int>(granted - actor.seats.begin());
    if (now >= actor.nextSeatReport && serverSeat != localSeat) {
        if (localSeat == -1 || actor.seats[localSeat].empty()) bridge.populationSeat(actor.id, localSeat);
        else game::TASK::TASK_LEAVE_VEHICLE(local, actor.entity, 0, {}, 0, 0);
        actor.nextSeatReport = now + 250;
    }
    const bool drives = localSeat == 0 && serverSeat == 0;
    if (drives != actor.localDriving) {
        // Let updateTraffic choose the physics mode on the same tick when control returns.
        if (drives) game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity, false);
        actor.localDriving = drives;
    }
    if (drives && now >= actor.nextDriveReport) {
        const auto at = game::ENTITY::GET_ENTITY_COORDS(actor.entity, true);
        const auto heading = game::ENTITY::GET_ENTITY_HEADING(actor.entity) / radiansPerDegree;
        bridge.populationDrive(actor.id, {at.x - origin.x, at.y - origin.y, at.z - origin.z,
                                          std::fmod(std::fmod(heading, 360.f) + 360.f, 360.f)});
        actor.nextDriveReport = now + 50;
    }
    return drives;
}

void RemotePlayers::reportTraffic(LocalBridge& bridge) {
    const auto now = GetTickCount64();
    if (now < nextTrafficReport || online::owner_tick() != SHVI_OK) return;
    nextTrafficReport = now + 100;
    for (auto item = pendingVehicles.begin(); item != pendingVehicles.end();) {
        if (item->second.expires <= now) item = pendingVehicles.erase(item);
        else ++item;
    }
    const auto vehicle = game::PED::GET_VEHICLE_PED_IS_USING(local, false);
    const auto networkVehicle = std::find_if(actors.begin(),actors.end(),[&](const Actor& actor) {
        return actor.vehicle() && same(actor.entity,vehicle);
    });
    const bool ownsVehicle = valid(vehicle) && same(game::VEHICLE::GET_PED_IN_VEHICLE_SEAT(vehicle, -1), local) &&
        (networkVehicle == actors.end() || (networkVehicle->populationKind == 6 && bridge.serverWorld()));
    if (!ownsVehicle) {
        if (reportedTraffic && bridge.drivenVehicle(0)) reportedTraffic = false;
        return;
    }
    const auto model = shvi::invoke<std::uint64_t>(shvi_engine_hash("GET_ENTITY_MODEL"), vehicle.lo, vehicle.hi);
    if (!model || (railSupported && railModel(model))) return;
    const auto at = game::ENTITY::GET_ENTITY_COORDS(vehicle, true);
    const auto heading = game::ENTITY::GET_ENTITY_HEADING(vehicle) / radiansPerDegree;
    const Pose pose{at.x - origin.x, at.y - origin.y, at.z - origin.z,
                    std::fmod(std::fmod(heading, 360.f) + 360.f, 360.f)};
    if (!sharedTraffic) {
        if (bridge.drivenVehicle(model, pose)) reportedTraffic = true;
        return;
    }
    auto pending = std::find_if(pendingVehicles.begin(), pendingVehicles.end(), [&](const auto& entry) {
        return same(entry.second.entity, vehicle);
    });
    if (pending == pendingVehicles.end()) {
        const auto ambient = std::find_if(ambientSources.begin(), ambientSources.end(), [&](const AmbientSource& source) {
            return same(source.entity, vehicle);
        });
        auto id = networkVehicle != actors.end() && networkVehicle->populationKind == 6 && bridge.serverWorld()
            ? networkVehicle->id : ambient == ambientSources.end() ? entityId() : ambient->id;
        if (id.empty()) return;
        pending = pendingVehicles.emplace(std::move(id), PendingVehicle{vehicle, now + 3000}).first;
    }
    // Keep retrying registration under the same ID while the player is still driving.
    pending->second.expires = now + 3000;
    bridge.sharedVehicle(pending->first, model, pose);
}

void RemotePlayers::updateRail(LocalBridge& bridge, game::Vec3 here, std::uint64_t now) {
    std::array<shvi_entity_ref, 256> pool{};
    const int count = shvi::api()->world_get_all(SHVI_ENTITY_VEHICLE, pool.data(), static_cast<int>(pool.size()));
    railUnits.erase(std::remove_if(railUnits.begin(), railUnits.end(), [&](const RailUnit& unit) {
        return now - unit.sampled > 1500 || !valid(unit.entity);
    }), railUnits.end());
    for (int i = 0; i < std::min(count, static_cast<int>(pool.size())); ++i) {
        const auto vehicle = pool[i];
        if (!valid(vehicle)) continue;
        const auto model = shvi::invoke<std::uint64_t>(shvi_engine_hash("GET_ENTITY_MODEL"), vehicle.lo, vehicle.hi);
        if (!leadRailModel(model) || same(vehicle, vehiclePreview.entity)) continue;
        const auto at = game::ENTITY::GET_ENTITY_COORDS(vehicle, true);
        if (distance(at, here) > 390.f) continue;
        auto it = std::find_if(railUnits.begin(), railUnits.end(), [&](const RailUnit& unit) {
            return same(unit.entity, vehicle) && unit.model == model;
        });
        if (it == railUnits.end()) {
            if (railUnits.size() >= 4) continue;
            auto id = entityId();
            if (id.empty()) continue;
            railUnits.push_back({std::move(id), vehicle, model, now, at});
            continue;
        }
        const auto forward = game::ENTITY::GET_ENTITY_FORWARD_VECTOR(vehicle);
        const float delta = (at.x-it->previous.x)*forward.x + (at.y-it->previous.y)*forward.y;
        const float speed = std::copysign(game::ENTITY::GET_ENTITY_SPEED(vehicle), delta);
        const float heading = game::ENTITY::GET_ENTITY_HEADING(vehicle) / radiansPerDegree;
        Pose pose{at.x-origin.x, at.y-origin.y, at.z-origin.z, std::fmod(std::fmod(heading,360.f)+360.f,360.f)};
        it->previous = at;
        it->sampled = now;
        const auto consist = railConsistSupported ? readRailConsist(vehicle) : std::string{};
        bridge.trainPose(it->id, model, pose, speed, consist);
        const auto* sample = bridge.railSample(it->id);
        if (!sample || sample->owner || (!sample->consist.empty() && sample->consist != consist)) continue;
        const auto target = coordinates(sample->pose);
        // Only adjust a matched unit on the same stretch of track.
        const float side = std::abs((target.x-at.x)*forward.y - (target.y-at.y)*forward.x);
        if (side > 1.5f || std::abs(target.z-at.z) > 2.f || distance(at,target) >= 80.f ||
            std::abs(std::remainder(sample->pose.heading-pose.heading,360.f)) >= 12.f) continue;
        if (distance(at,target) > 4.f) {
            game::VEHICLE::SET_MISSION_TRAIN_COORDS(vehicle, target, 0.f);
            it->previous = target;
        }
        if (std::abs(sample->speed-speed) > .5f) game::VEHICLE::SET_TRAIN_SPEED(vehicle, sample->speed);
    }
}

void RemotePlayers::updateAmbient(LocalBridge& bridge, game::Vec3 here) {
    const auto now = GetTickCount64();
    const auto* api = shvi::api();
    if (now < nextAmbientScan || online::owner_tick() != SHVI_OK) return;
    nextAmbientScan = now + 200;
    std::array<shvi_entity_ref, 96> pool{};
    const auto count = api->world_get_all(SHVI_ENTITY_VEHICLE, pool.data(), static_cast<int>(pool.size()));
    if (count < 0) {
        restoreAmbient();
        return;
    }
    if (now >= nextAmbientReady && bridge.ambientReady()) nextAmbientReady = now + 800;
    const bool disabled = bridge.backgroundTrafficDisabled();
    const auto& cells = bridge.activeAmbientCells();
    if (cells.empty() && !disabled) {
        restoreAmbient();
        ambientSources.clear();
        return;
    }
    ambientSources.erase(std::remove_if(ambientSources.begin(), ambientSources.end(), [&](const AmbientSource& source) {
        return now - source.lastReport > 1400 || !valid(source.entity);
    }), ambientSources.end());
    struct Candidate { shvi_entity_ref entity; Pose pose; float distance; std::vector<shvi_entity_ref> occupants; };
    std::vector<Candidate> owned;
    std::vector<shvi_entity_ref> suppress;
    const auto localVehicle = game::PED::GET_VEHICLE_PED_IS_USING(local, false);
    for (int i = 0; i < std::min(count, static_cast<int>(pool.size())); ++i) {
        const auto vehicle = pool[i];
        if (!valid(vehicle) || game::ENTITY::IS_ENTITY_A_MISSION_ENTITY(vehicle) ||
            same(vehicle, localVehicle) ||
            same(vehicle, helicopter.entity) || same(vehicle, nextHelicopter.entity) || same(vehicle, vehiclePreview.entity) ||
            std::any_of(actors.begin(), actors.end(), [&](const Actor& actor) { return actor.vehicle() && same(actor.entity, vehicle); })) continue;
        const auto at = game::ENTITY::GET_ENTITY_COORDS(vehicle, true);
        const float meters = distance(at, here);
        if (meters > 145.f) continue;
        if (railSupported && railModel(shvi::invoke<std::uint64_t>(shvi_engine_hash("GET_ENTITY_MODEL"), vehicle.lo, vehicle.hi))) continue;
        const float x = at.x - origin.x, y = at.y - origin.y;
        const auto zone = std::find_if(cells.begin(), cells.end(), [&](const AmbientCell& cell) {
            return cell.x == std::floor(x / 250.f) && cell.y == std::floor(y / 250.f);
        });
        if (!disabled && !bridge.serverWorld() && zone == cells.end()) continue;
        const auto driver = game::VEHICLE::GET_PED_IN_VEHICLE_SEAT(vehicle, -1);
        if (valid(driver) && (same(driver, local) || game::PED::IS_PED_A_PLAYER(driver) ||
            game::ENTITY::IS_ENTITY_A_MISSION_ENTITY(driver))) continue;
        const int seats = game::VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(vehicle);
        if (seats < 0 || seats > 32) continue;
        std::vector<shvi_entity_ref> passengers;
        bool preserve = false;
        for (int seat = 0; seat < seats; ++seat) {
            const auto ped = game::VEHICLE::GET_PED_IN_VEHICLE_SEAT(vehicle, seat);
            if (!valid(ped)) continue;
            if (same(ped, local) || game::PED::IS_PED_A_PLAYER(ped) ||
                game::ENTITY::IS_ENTITY_A_MISSION_ENTITY(ped)) { preserve = true; break; }
            passengers.push_back(ped);
        }
        if (preserve) continue;
        if (disabled || bridge.serverWorld() || !zone->owner) {
            suppress.push_back(vehicle);
            if (valid(driver)) suppress.push_back(driver);
            suppress.insert(suppress.end(), passengers.begin(), passengers.end());
            continue;
        }
        const auto heading = game::ENTITY::GET_ENTITY_HEADING(vehicle) / radiansPerDegree;
        if (!game::ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(vehicle)) continue;
        if (valid(driver)) passengers.push_back(driver);
        owned.push_back({vehicle, {x, y, at.z - origin.z, std::fmod(std::fmod(heading, 360.f) + 360.f, 360.f)},
                         meters, std::move(passengers)});
    }
    const auto listed = [](const auto& items, shvi_entity_ref entity) {
        return std::any_of(items.begin(), items.end(), [&](const auto& item) { return same(item.entity, entity); });
    };
    if (disabled) {
        updateHidden(hiddenAmbient, suppress);
        ambientSources.clear();
        return;
    }
    std::sort(owned.begin(), owned.end(), [&](const Candidate& a, const Candidate& b) {
        const bool knownA = listed(ambientSources, a.entity), knownB = listed(ambientSources, b.entity);
        return knownA != knownB ? knownA : a.distance < b.distance;
    });
    for (const auto& candidate : owned) {
        auto source = std::find_if(ambientSources.begin(), ambientSources.end(), [&](const AmbientSource& item) {
            return same(item.entity, candidate.entity);
        });
        if (source == ambientSources.end()) {
            if (ambientSources.size() == ambientCapacity) {
                suppress.push_back(candidate.entity);
                suppress.insert(suppress.end(), candidate.occupants.begin(), candidate.occupants.end());
                continue;
            }
            auto id = entityId();
            if (id.empty()) continue;
            ambientSources.push_back({std::move(id), candidate.entity, now});
            source = ambientSources.end() - 1;
        }
        const auto model = shvi::invoke<std::uint64_t>(shvi_engine_hash("GET_ENTITY_MODEL"), candidate.entity.lo, candidate.entity.hi);
        if (bridge.ambientPose(source->id, model, candidate.pose)) source->lastReport = now;
    }
    updateHidden(hiddenAmbient, suppress);
}

void RemotePlayers::updateHidden(std::vector<HiddenAmbient>& hidden, const std::vector<shvi_entity_ref>& suppress,
                                 bool freezePeds) {
    for (auto item = hidden.begin(); item != hidden.end();) {
        if (std::any_of(suppress.begin(), suppress.end(), [&](auto ref) { return same(ref, item->entity); })) {
            ++item;
            continue;
        }
        if (valid(item->entity)) {
            game::ENTITY::SET_ENTITY_VISIBLE(item->entity, true);
            game::ENTITY::SET_ENTITY_COLLISION(item->entity, item->collision, item->collision, false);
            if (item->unfreeze) game::ENTITY::FREEZE_ENTITY_POSITION(item->entity, false);
        }
        item = hidden.erase(item);
    }
    for (const auto entity : suppress) {
        if (std::any_of(hidden.begin(), hidden.end(), [&](const auto& h) { return same(h.entity, entity); }) || !game::ENTITY::IS_ENTITY_VISIBLE(entity)) continue;
        const bool collision = !game::ENTITY::GET_ENTITY_COLLISION_DISABLED(entity);
        const bool unfreeze = canReadFrozen &&
            (game::ENTITY::IS_ENTITY_A_VEHICLE(entity) || (freezePeds && game::ENTITY::IS_ENTITY_A_PED(entity))) &&
            !game::ENTITY::_IS_ENTITY_FROZEN(entity);
        if (unfreeze) game::ENTITY::FREEZE_ENTITY_POSITION(entity, true);
        game::ENTITY::SET_ENTITY_VISIBLE(entity, false);
        game::ENTITY::SET_ENTITY_COLLISION(entity, false, false, false);
        hidden.push_back({entity, collision, unfreeze});
    }
}

void RemotePlayers::scanPeds(LocalBridge& bridge, game::Vec3 here) {
    const auto sharedRadius = bridge.sharedPedRadius(), seedRadius = bridge.streamedPedRadius() - 15.f;
    const auto now = GetTickCount64();
    const auto* api = shvi::api();
    if (now < nextPedScan || online::owner_tick() != SHVI_OK) return;
    nextPedScan = now + 250;
    if (now >= nextPedReady && bridge.pedReady()) nextPedReady = now + 800;
    const bool disabled = bridge.backgroundPedsDisabled();
    if (!bridge.pedStreamActive() && !disabled) {
        updateHidden(hiddenPeds, {});
        return;
    }
    std::array<shvi_entity_ref, 256> pool{};
    const int count = api->world_get_all(SHVI_ENTITY_PED, pool.data(), static_cast<int>(pool.size()));
    if (count < 0) return;
    std::vector<shvi_entity_ref> unmanaged;
    for (int i = 0; i < std::min(count, static_cast<int>(pool.size())); ++i) {
        const auto ped = pool[i];
        if (!valid(ped) || same(ped, local) || same(ped, skinCandidate.entity) ||
            game::PED::IS_PED_A_PLAYER(ped) || game::ENTITY::IS_ENTITY_A_MISSION_ENTITY(ped) ||
            game::PED::IS_PED_IN_ANY_VEHICLE(ped, false, false, false) ||
            std::any_of(actors.begin(), actors.end(), [&](const auto& a) { return same(a.entity,ped); }) ||
            std::any_of(bots.begin(), bots.end(), [&](const auto& a) { return same(a.entity,ped); })) continue;
        if (distance(here, game::ENTITY::GET_ENTITY_COORDS(ped, true)) <= seedRadius) unmanaged.push_back(ped);
    }
    if (disabled) {
        updateHidden(hiddenPeds, unmanaged, true);
        return;
    }
    if (bridge.serverWorld()) {
        updateHidden(hiddenPeds, unmanaged, true);
        return;
    }
    const auto visibleOrSuppressed = [&](shvi_entity_ref ped) {
        return game::ENTITY::IS_ENTITY_VISIBLE(ped) ||
            std::any_of(hiddenPeds.begin(), hiddenPeds.end(), [&](const auto& hidden) { return same(hidden.entity, ped); });
    };
    std::vector<game::Vec3> peerPositions;
    for (auto peer = actors.begin(); peer != actors.begin() + playerCapacity; ++peer) {
        if (peer->present && !peer->bot && !peer->id.empty()) peerPositions.push_back(coordinates(peer->target));
    }
    for (std::size_t i = 0; i < std::min<std::size_t>(2, unmanaged.size()); ++i) {
        const auto ped = unmanaged[nextSeed++ % unmanaged.size()];
        if (!visibleOrSuppressed(ped) || game::ENTITY::IS_ENTITY_DEAD(ped)) continue;
        const auto at = game::ENTITY::GET_ENTITY_COORDS(ped, true);
        const auto heading = game::ENTITY::GET_ENTITY_HEADING(ped) / radiansPerDegree;
        const auto appearance = readAppearance(ped);
        bridge.pedSeed(appearance, {at.x-origin.x, at.y-origin.y, at.z-origin.z, std::fmod(std::fmod(heading,360.f)+360.f,360.f)});
    }
    std::vector<shvi_entity_ref> duplicates;
    for (auto& actor : actors) {
        if (actor.populationKind != 7 || !actor.present || !actor.grounded ||
            !actor.outfitFinished || !valid(actor.entity) || !game::ENTITY::IS_ENTITY_VISIBLE(actor.entity)) continue;
        auto original = std::find_if(unmanaged.begin(), unmanaged.end(), [&](auto ped) { return same(ped,actor.ambientOriginal); });
        if (original == unmanaged.end()) {
            const auto target = game::ENTITY::GET_ENTITY_COORDS(actor.entity,true);
            float nearest = 3.f;
            for (auto it = unmanaged.begin(); it != unmanaged.end(); ++it) {
                if (!visibleOrSuppressed(*it) || game::ENTITY::IS_ENTITY_DEAD(*it)) continue;
                const float d = distance(target,game::ENTITY::GET_ENTITY_COORDS(*it,true));
                if (d >= nearest) continue;
                const auto appearance = readAppearance(*it);
                if (appearance.model != actor.appearance.model ||
                    (actor.appearance.outfit && appearance.outfit != actor.appearance.outfit)) continue;
                nearest = d;
                original = it;
            }
        }
        actor.ambientOriginal = {};
        if (original != unmanaged.end()) {
            actor.ambientOriginal = *original;
            duplicates.push_back(*original);
            unmanaged.erase(original);
        }
    }
    // Both clients use server actors in the common part of their streaming areas.
    // Hidden local models can still seed the server pool until the server admits them.
    for (const auto ped : unmanaged) {
        const auto at = game::ENTITY::GET_ENTITY_COORDS(ped, true);
        if (distance(here, at) <= sharedRadius && std::any_of(peerPositions.begin(), peerPositions.end(),
                [&](game::Vec3 peer) { return distance(peer, at) <= sharedRadius; })) {
            duplicates.push_back(ped);
        }
    }
    if (!duplicates.empty() && api->native_exists(shvi_engine_hash("GET_ENTITY_ATTACHED_TO"))) {
        std::array<shvi_entity_ref,512> props{};
        const int propsFound = api->world_get_all(SHVI_ENTITY_OBJECT, props.data(), static_cast<int>(props.size()));
        const auto bodies = duplicates.size();
        for (int i = 0; i < std::min(propsFound,static_cast<int>(props.size())); ++i) {
            if (!valid(props[i])) continue;
            const auto parent = game::ENTITY::GET_ENTITY_ATTACHED_TO(props[i]);
            if (std::any_of(duplicates.begin(),duplicates.begin()+bodies,[&](auto body){ return same(body,parent); }))
                duplicates.push_back(props[i]);
        }
    }
    updateHidden(hiddenPeds, duplicates, true);
}

void RemotePlayers::updateSharedPed(Actor& actor, LocalBridge& bridge) {
    if (actor.task && !finishCreation(actor)) return;
    if (!actor.present) { remove(actor); return; }
    if (online::owner_tick() != SHVI_OK) return;
    if (!valid(actor.entity)) {
        actor.ownsPed = actor.grounded = false;
        actor.flightCapable = actor.flyingPed = false;
        request(actor, bridge.streamedPedRadius());
        return;
    }
    if (!actor.outfitFinished && (actor.outfitTask || GetTickCount64() >= actor.retryAt)) {
        const auto result = updateOutfit(actor,true);
        if (result == OutfitResult::pending) return;
        actor.outfitFinished = result == OutfitResult::applied;
        if (!actor.outfitFinished) actor.retryAt = GetTickCount64() + 5000;
    }
    const bool owner = actor.seats[0] == "self";
    const bool engineDead = game::ENTITY::IS_ENTITY_DEAD(actor.entity);
    if (!owner && !actor.dead && engineDead) { remove(actor); return; }
    const bool ownershipChanged = !actor.grounded || actor.ownsPed != owner;
    if (ownershipChanged) {
        actor.walkerTrail = {};
        actor.walkerSteering = {};
        actor.lastWalkerFrame = actor.nextTransform = 0;
        if (!claimMissionEntity(actor.entity)) return;
        game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity, false);
        game::ENTITY::SET_ENTITY_COLLISION(actor.entity, true, true, false);
        game::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(actor.entity, !owner);
        actor.flightCapable = canFlyPeds && supportsAmbientFlight(actor.appearance.model) &&
            game::ENTITY::_GET_IS_BIRD(actor.entity);
        actor.nextFlightTask = 0;
        actor.nextFlightCheck = 0;
        actor.ownsPed = owner;
        actor.grounded = true;
    }
    const auto now = GetTickCount64();
    const auto lod = static_cast<int>(bridge.streamedPedRadius());
    if (canSetPeerLod && now >= actor.nextPedLod) {
        if (game::ENTITY::GET_ENTITY_LOD_DIST(actor.entity) < lod) game::ENTITY::SET_ENTITY_LOD_DIST(actor.entity, lod);
        actor.nextPedLod = now + 1000;
    }
    const bool alive = !actor.dead && !engineDead;
    bool flying = alive && actor.flightCapable && actor.flyingPed;
    if (alive && actor.flightCapable && (actor.groundProbe || now >= actor.nextFlightCheck)) {
        actor.nextFlightCheck = now + 250;
        auto point = owner && !ownershipChanged ? game::ENTITY::GET_ENTITY_COORDS(actor.entity,true) : coordinates(actor.target);
        const float altitude = point.z;
        float surface{};
        bool surfaceKnown = sampleGround(actor.entity,point,1.f,100.f,.45f,actor.groundProbe,surface);
        point.z += 1.f;
        alignas(16) float water{};
        if (canReadBirdWaterHeight && game::WATER::GET_WATER_HEIGHT_NO_WAVES(point,shvi_p2u(&water)) &&
            std::isfinite(water)) {
            surface = surfaceKnown ? std::max(surface,water) : water;
            surfaceKnown = true;
        }
        if (surfaceKnown) flying = isBirdFlightHeight(altitude-surface,actor.flyingPed);
    }
    if (ownershipChanged || flying != actor.flyingPed) {
        if (actor.flightCapable || actor.flyingPed) game::ENTITY::SET_ENTITY_HAS_GRAVITY(actor.entity,owner || !flying);
        actor.flyingPed = flying;
        actor.nextFlightTask = actor.nextTransform = 0;
        if (alive) {
            game::TASK::CLEAR_PED_TASKS(actor.entity,true,true);
            if (owner && !flying) game::TASK::TASK_WANDER_STANDARD(actor.entity,0.f,0);
        }
    }
    if (actor.flyingPed && !actor.dead && !engineDead) {
        if (now < actor.nextTransform) return;
        actor.nextTransform = now + (owner ? 160 : 60);
        const auto at = game::ENTITY::GET_ENTITY_COORDS(actor.entity, true);
        const auto heading = game::ENTITY::GET_ENTITY_HEADING(actor.entity);
        const auto target = coordinates(actor.target);
        if (owner) {
            bridge.pedPose(actor.id, false, {at.x-origin.x, at.y-origin.y, at.z-origin.z,
                std::fmod(std::fmod(heading/radiansPerDegree,360.f)+360.f,360.f)});
        } else if (distance(at,target) > .6f) {
            const float blend = distance(at,target) > 15.f ? 1.f : .35f;
            const game::Vec3 corrected{at.x+(target.x-at.x)*blend, at.y+(target.y-at.y)*blend,
                at.z+(target.z-at.z)*blend, 0.f};
            game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor.entity,corrected,true,false,false,0.f);
        }
        if (now >= actor.nextFlightTask) {
            actor.nextFlightTask = now + (owner ? 1500 : 650);
            auto destination = owner ? at : target;
            const float direction = owner ? heading : actor.target.heading*radiansPerDegree;
            const float lead = owner ? 14.f : 4.f;
            destination.x -= std::sin(direction)*lead;
            destination.y += std::cos(direction)*lead;
            game::TASK::TASK_FLY_TO_COORD(actor.entity,2.f,destination,false,false);
        }
        return;
    }
    const bool fallen = !actor.dead && !engineDead && updateFall(actor,bridge.fallen(actor.id));
    if (fallen && !owner) return;
    if (!owner && !actor.dead) { updateWalker(actor,now,false); return; }
    if (now < actor.nextTransform) return;
    actor.nextTransform = now + 200;
    const auto at = game::ENTITY::GET_ENTITY_COORDS(actor.entity, true);
    if (actor.dead && !engineDead) {
        game::ENTITY::SET_ENTITY_HEALTH(actor.entity, 0, {}, false, false);
    }
    if (owner) {
        const auto h = game::ENTITY::GET_ENTITY_HEADING(actor.entity) / radiansPerDegree;
        bridge.pedPose(actor.id, game::ENTITY::IS_ENTITY_DEAD(actor.entity),
            {at.x-origin.x, at.y-origin.y, at.z-origin.z, std::fmod(std::fmod(h,360.f)+360.f,360.f)});
    } else {
        const auto target = coordinates(actor.target);
        if (distance(at,target) > 1.f) game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor.entity,target,true,false,false,0.f);
    }
}

void RemotePlayers::restoreAmbient() {
    updateHidden(hiddenAmbient, {});
}

bool RemotePlayers::canRequestTraffic(const Actor& actor) const {
    if (!canProjectTraffic || !actor.seats[0].empty() || !actor.seats[1].empty()) return true;
    auto target = coordinates(actor.target);
    const auto camera = game::CAM::GET_FINAL_RENDERED_CAM_COORD();
    if (distance(camera, target) > 120.f) return true;
    target.z += .85f;
    float x{}, y{};
    if (!game::GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(target, shvi_p2u(&x), shvi_p2u(&y))) return true;
    return x < -.08f || x > 1.08f || y < -.10f || y > 1.10f;
}

bool RemotePlayers::updateAmbientDriver(Actor& actor) {
    if (!canDriveAmbient) return false;
    if (!actor.trafficDriver) {
        actor.trafficDriver = std::make_unique<Actor>();
        actor.trafficDriver->appearance = {ambientDriverModel,0};
        actor.trafficDriver->populationKind = 7;
        actor.trafficDriver->present = true;
    }
    auto& driver = *actor.trafficDriver;
    driver.target = actor.target;
    if (driver.task && !finishCreation(driver)) return false;
    if (!valid(driver.entity)) {
        request(driver,150.f);
        return false;
    }
    if (!claimMissionEntity(driver.entity)) return false;
    game::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(driver.entity,true);
    if (!same(game::VEHICLE::GET_PED_IN_VEHICLE_SEAT(actor.entity,-1),driver.entity)) {
        game::PED::SET_PED_INTO_VEHICLE(driver.entity,actor.entity,-1);
    }
    return same(game::VEHICLE::GET_PED_IN_VEHICLE_SEAT(actor.entity,-1),driver.entity);
}

void RemotePlayers::updateServerTraffic(Actor& actor, LocalBridge& bridge) {
    const auto now = GetTickCount64();
    if (same(game::VEHICLE::GET_PED_IN_VEHICLE_SEAT(actor.entity,-1),local)) {
        if (actor.trafficDriver) {
            remove(*actor.trafficDriver);
            if (actor.trafficDriver->pin || valid(actor.trafficDriver->entity)) return;
            actor.trafficDriver.reset();
        }
        actor.localDriving = false;
        game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity,false);
        return;
    }
    const bool elected = actor.seats[0] == "self" && !trafficSimulationClaimed;
    if (elected) trafficSimulationClaimed = true;
    const bool driverReady = elected && updateAmbientDriver(actor);
    const bool owner = actor.seats[0] == "self" && driverReady;
    if (owner) {
        if (!actor.localDriving) {
            game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity,false);
            game::ENTITY::SET_ENTITY_COLLISION(actor.entity,true,true,false);
            char diagnostic[160];
            std::snprintf(diagnostic,sizeof(diagnostic),"6GTA online: ambient vehicle %s simulation started with driver %llx:%llx",
                actor.id.c_str(),static_cast<unsigned long long>(actor.trafficDriver->entity.lo),
                static_cast<unsigned long long>(actor.trafficDriver->entity.hi));
            shvi::api()->log(diagnostic);
            game::TASK::TASK_VEHICLE_DRIVE_WANDER(actor.trafficDriver->entity,actor.entity,12.f,786603,false);
            actor.localDriving = true;
        }
        if (now >= actor.nextDriveReport) {
            game::VEHICLE::SET_VEHICLE_FORWARD_SPEED(actor.entity,8.f,false);
            const auto at = game::ENTITY::GET_ENTITY_COORDS(actor.entity,true);
            const auto heading = game::ENTITY::GET_ENTITY_HEADING(actor.entity)/radiansPerDegree;
            bridge.ambientPose(actor.id,actor.appearance.model,{at.x-origin.x,at.y-origin.y,at.z-origin.z,
                std::fmod(std::fmod(heading,360.f)+360.f,360.f)});
            actor.nextDriveReport = now+100;
        }
        return;
    }
    if (actor.localDriving) {
        if (valid(actor.trafficDriver->entity)) {
            game::TASK::CLEAR_PED_TASKS(actor.trafficDriver->entity,true,true);
            game::PED::SET_PED_INTO_VEHICLE(actor.trafficDriver->entity,actor.entity,-1);
        }
        actor.localDriving = false;
    }
    game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity,true);
    if (now < actor.nextTransform) return;
    auto target = coordinates(actor.target);
    const auto current = game::ENTITY::GET_ENTITY_COORDS(actor.entity,true);
    const float delta = distance(current,target);
    if (delta > .02f) {
        if (delta < 10.f) {
            target.x = current.x+(target.x-current.x)*.5f;
            target.y = current.y+(target.y-current.y)*.5f;
            target.z = current.z+(target.z-current.z)*.5f;
        }
        game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor.entity,target,true,false,false,0.f);
    }
    game::ENTITY::SET_ENTITY_HEADING(actor.entity,actor.target.heading*radiansPerDegree);
    game::VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(actor.entity,true,0,false);
    actor.nextTransform = now+35;
}

void RemotePlayers::updateTraffic(Actor& actor, LocalBridge& bridge) {
    const auto now = GetTickCount64();
    const bool created = actor.task != 0;
    if (created && !finishCreation(actor)) return;
    if (!actor.present) {
        if (actor.grounded && valid(actor.entity) &&
            !(actor.populationKind == 6 && bridge.backgroundTrafficDisabled())) {
            if (!actor.trafficMissingSince) actor.trafficMissingSince = now;
            if (now - actor.trafficMissingSince < 1000) return;
        }
        remove(actor);
        return;
    }
    actor.trafficMissingSince = 0;
    const auto* api = shvi::api();
    const auto targetPosition = coordinates(actor.target);
    if (!valid(actor.entity)) {
        actor.grounded = false;
        const auto radius = actor.populationKind == 6 ? 150.f : 250.f;
        if (distance(game::ENTITY::GET_ENTITY_COORDS(local, true), targetPosition) > radius) return;
        if (now < actor.retryAt || online::owner_tick() != SHVI_OK) return;
        game::STREAMING::REQUEST_COLLISION_AT_COORD(targetPosition);
        request(actor, radius);
        return;
    }
    if (created) {
        // The asynchronous creator may finish at an older pose before the area is loaded.
        if (canShowPeer) game::ENTITY::SET_ENTITY_VISIBLE(actor.entity, false);
        if (!claimMissionEntity(actor.entity)) return;
        game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity, true);
        game::ENTITY::SET_ENTITY_COLLISION(actor.entity, false, false, false);
        if (canSetPeerLod) {
            const auto range = actor.populationKind == 6 ? 180 : 300;
            if (game::ENTITY::GET_ENTITY_LOD_DIST(actor.entity) < range)
                game::ENTITY::SET_ENTITY_LOD_DIST(actor.entity, range);
        }
    }
    if (now < actor.nextTransform || online::owner_tick() != SHVI_OK) return;
    const bool managed = actor.populationKind == 5;
    const bool serverAmbient = actor.populationKind == 6 && bridge.serverWorld();
    if (!actor.grounded) {
        const bool localOccupant = managed && game::PED::IS_PED_IN_VEHICLE(local, actor.entity, false, false, false);
        if (!localOccupant) {
            const auto at = game::ENTITY::GET_ENTITY_COORDS(actor.entity, true);
            if (distance(at, targetPosition) > .20f)
                game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor.entity, targetPosition, true, false, false, 0.f);
            game::STREAMING::REQUEST_COLLISION_AT_COORD(targetPosition);
            if (!game::ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(actor.entity)) return;
            if (serverAmbient && !game::VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(actor.entity,true,0,false)) return;
            game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity, true);
        }
        actor.trafficAnimated = false;
        actor.trafficSampleAt = 0;
        actor.trafficSpeed = actor.trafficSteer = 0.f;
        game::ENTITY::SET_ENTITY_COLLISION(actor.entity, managed || serverAmbient, managed || serverAmbient, false);
        if (canShowPeer) game::ENTITY::SET_ENTITY_VISIBLE(actor.entity, true);
        actor.grounded = true;
    }
    if (serverAmbient) {
        updateServerTraffic(actor,bridge);
        return;
    }
    const bool previouslyDriving = actor.localDriving;
    if (managed && updateVehicleSeats(actor, bridge, now)) {
        actor.trafficSampleAt=0;
        actor.trafficAnimated=false;
        return;
    }
    const bool occupiedReplica = canAnimateTraffic && (managed || actor.populationKind==4) &&
        !actor.helicopter && !actor.seats[0].empty() && actor.seats[0]!="self";
    bool animate = false;
    if (occupiedReplica) {
        animate = actor.trafficAnimated || game::VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(actor.entity);
        if (!animate && canCheckBikeRider) {
            // A frozen bike can fail the all-wheels check even with a rider seated.
            const auto rider = game::VEHICLE::GET_PED_IN_VEHICLE_SEAT(actor.entity, -1);
            animate = valid(rider) && !same(local, rider) && game::PED::IS_PED_ON_ANY_BIKE(rider);
        }
    }
    if (animate != actor.trafficAnimated || previouslyDriving) {
        game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity,!animate);
        actor.trafficAnimated=animate;
        actor.trafficSampleAt=0;
        actor.trafficSpeed=actor.trafficSteer=0.f;
        if (canAnimateTraffic) game::VEHICLE::SET_VEHICLE_STEER_BIAS(actor.entity,0.f);
    }
    if (animate) {
        if (!actor.trafficSampleAt) {
            actor.trafficSample=actor.target;
            actor.trafficSampleAt=now;
        } else {
            const auto travel=walkerDistance(actor.trafficSample,actor.target);
            const auto turn=std::remainder(actor.target.heading-actor.trafficSample.heading,360.f);
            const auto elapsed=now-actor.trafficSampleAt;
            if (travel>.03f || std::abs(turn)>.5f) {
                const float dt=std::max(.05f,static_cast<float>(elapsed)*.001f);
                const float angle=actor.target.heading*radiansPerDegree;
                const float forward=(actor.target.y-actor.trafficSample.y)*std::cos(angle) -
                    (actor.target.x-actor.trafficSample.x)*std::sin(angle);
                actor.trafficSpeed=travel < 15.f ? std::clamp(forward/dt,-18.f,80.f) : 0.f;
                actor.trafficSteer=travel > .10f && travel < 15.f
                    ? std::clamp(turn/(std::copysign(travel, forward)*35.f),-1.f,1.f) : 0.f;
                actor.trafficSample=actor.target;
                actor.trafficSampleAt=now;
            } else if (elapsed>350) {
                actor.trafficSpeed=actor.trafficSteer=0.f;
            }
        }
    }
    auto target = targetPosition;
    const auto current = game::ENTITY::GET_ENTITY_COORDS(actor.entity, true);
    const auto delta = distance(current, target);
    if (delta > (animate ? .65f : .02f)) {
        if (delta < 10.f) {
            target.x = current.x + (target.x - current.x) * .5f;
            target.y = current.y + (target.y - current.y) * .5f;
            target.z = current.z + (target.z - current.z) * .5f;
        }
        game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor.entity, target, true, false, false, 0.f);
    }
    if (animate) {
        const auto heading=game::ENTITY::GET_ENTITY_HEADING(actor.entity);
        const auto turn=std::remainder(actor.target.heading*radiansPerDegree-heading,6.2831853f);
        game::ENTITY::SET_ENTITY_HEADING(actor.entity,heading+(delta>10.f ? turn : turn*.45f));
        game::VEHICLE::SET_VEHICLE_FORWARD_SPEED(actor.entity,actor.trafficSpeed,false);
        game::VEHICLE::SET_VEHICLE_STEER_BIAS(actor.entity,actor.trafficSteer);
    } else game::ENTITY::SET_ENTITY_HEADING(actor.entity, actor.target.heading * radiansPerDegree);
    actor.nextTransform = now + 35;
}

void RemotePlayers::updateRider(Actor& actor) {
    if (!canRenderPopulationVehicle || actor.bot) return;
    const auto available = [](const Actor& candidate) {
        return candidate.populationKind >= 3 && candidate.populationKind <= 5 && candidate.present &&
            candidate.grounded && valid(candidate.entity);
    };
    const auto begin=actors.begin()+playerCapacity, end=actors.begin()+standardActorCapacity;
    auto car = std::find_if(begin,end, [&](const Actor& candidate) {
        return candidate.present && candidate.populationKind >= 3 && candidate.populationKind <= 5 &&
            std::find(candidate.seats.begin(), candidate.seats.end(), actor.id) != candidate.seats.end();
    });
    if (car != end && !available(*car)) {
        actor.seated = true;
        if (online::owner_tick() == SHVI_OK &&
            !game::PED::IS_PED_IN_ANY_VEHICLE(actor.entity,false,false,false)) {
            const auto target = coordinates(car->target);
            if (distance(game::ENTITY::GET_ENTITY_COORDS(actor.entity,true),target) > 2.f) {
                game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(actor.entity,target,true,false,false,0.f);
            }
        }
        return;
    }
    if (car == end && actor.seated) {
        car = std::find_if(begin,end, [&](const Actor& candidate) {
            return available(candidate) && game::PED::IS_PED_IN_VEHICLE(actor.entity, candidate.entity, false, false, false);
        });
    }
    if (car == end) {
        actor.seated = false;
        return;
    }
    const auto seat = std::find(car->seats.begin(), car->seats.end(), actor.id);
    const bool registered = seat != car->seats.end();
    const bool inCar = game::PED::IS_PED_IN_VEHICLE(actor.entity, car->entity, false, false, false);
    actor.seated = registered || inCar;
    const auto now = GetTickCount64();
    if (!actor.seated || now < actor.nextSeatReport || online::owner_tick() != SHVI_OK) return;
    if (registered) {
        const auto nativeSeat = static_cast<int>(seat - car->seats.begin()) - 1;
        if (!same(game::VEHICLE::GET_PED_IN_VEHICLE_SEAT(car->entity, nativeSeat), actor.entity)) {
            game::PED::SET_PED_INTO_VEHICLE(actor.entity, car->entity, nativeSeat);
        }
    } else {
        game::TASK::TASK_LEAVE_VEHICLE(actor.entity, car->entity, 0, {}, 0, 0);
    }
    actor.nextSeatReport = now + 250;
}

bool RemotePlayers::finishCreation(Actor& actor) {
    const auto* api = shvi::api();
    const auto now = GetTickCount64();
    const auto result = resultOf(actor.task);
    if (valid(result) && !same(local, result) &&
        (actor.vehicle() ? game::ENTITY::IS_ENTITY_A_VEHICLE(result) : game::ENTITY::IS_ENTITY_A_PED(result))) {
        if (online::owner_tick() != SHVI_OK) return false;
        actor.entity = result;
        actor.creationAttempts = 0;
    } else if (failedAtOnce(actor.task)) {
        ++actor.creationAttempts;
        actor.retryAt = now + 100;
    } else if (now < actor.retryAt) {
        return false;
    } else {
        ++actor.creationAttempts;
        actor.retryAt = now + 100;
    }
    api->script_object_unpin(actor.pin);
    actor.pin = actor.task = 0;
    return true;
}

RemotePlayers::OutfitResult RemotePlayers::updateOutfit(Actor& actor, bool apply) {
    if (!actor.outfitTask && !actor.appearance.outfit) return OutfitResult::applied;
    if (!outfitsSupported()) return OutfitResult::rejected;
    const auto* api = shvi::api();
    if (online::owner_tick() != SHVI_OK) return OutfitResult::pending;
    const auto now = GetTickCount64();
    if (!actor.outfitTask) {
        if (!apply || !valid(actor.entity)) return OutfitResult::rejected;
        const std::uint64_t args[]{actor.entity.lo, actor.entity.hi, actor.appearance.outfit};
        std::uint64_t task{}, pin{};
        if (api->script_function_call(nativeScript, requestPedOutfit, args, 3, &task, 1) != SHVI_OK || !task ||
            api->script_object_pin(task, &pin) != SHVI_OK) return OutfitResult::rejected;
        actor.outfitTask = task;
        actor.loadingOutfit = actor.appearance.outfit;
        actor.outfitPin = pin;
        actor.outfitDeadline = now + 8000;
        return OutfitResult::pending;
    }

    std::int32_t complete{};
    const auto result = online::task_completed(api, actor.outfitTask, &complete);
    if (result == SHVI_OK && !complete && now < actor.outfitDeadline) return OutfitResult::pending;
    std::array<std::uint32_t, 3> handle{};
    SIZE_T read{};
    // The title awaits Task<Outfit> and reads its 12-byte result at offset 0x10.
    const auto address = reinterpret_cast<const void*>(actor.outfitTask + online::build_profile::outfitTaskResult);
    const bool loaded = complete && ReadProcessMemory(GetCurrentProcess(), address, handle.data(),
        sizeof(handle), &read) && read == sizeof(handle) && handle[0];
    bool equipped = false;
    if (loaded) {
        const auto first = std::uint64_t(handle[0]) | (std::uint64_t(handle[1]) << 32);
        if (apply && actor.loadingOutfit == actor.appearance.outfit && valid(actor.entity)) {
            equipped = (shvi::invoke<std::uint64_t>(equipOutfit, actor.entity.lo, actor.entity.hi,
                first, handle[2], false) & 0xFF) != 0;
        }
        shvi::invoke<void>(releaseOutfit, first, handle[2]);
    }
    api->script_object_unpin(actor.outfitPin);
    actor.outfitTask = actor.outfitPin = 0;
    if (apply && actor.loadingOutfit != actor.appearance.outfit) return OutfitResult::pending;
    if (equipped) api->log("6GTA online: loaded outfit applied to the selected model");
    return equipped ? OutfitResult::applied : OutfitResult::rejected;
}

const char* RemotePlayers::addBot() {
    const auto slot = std::find_if(bots.begin(), bots.end(), [](const Actor& bot) {
        return !bot.present && !bot.task && !valid(bot.entity);
    });
    if (slot == bots.end()) return "Достигнут лимит ботов";
    const auto appearance = readAppearance(local);
    if (!appearance.model) return "Не удалось получить модель персонажа";
    const auto at = game::ENTITY::GET_ENTITY_COORDS(local, true);
    const auto heading = game::ENTITY::GET_ENTITY_HEADING(local);
    const auto index = static_cast<std::size_t>(slot - bots.begin());
    const float angle = heading + (float(index % 4) - 1.5f) * .5f;
    const float range = index < 4 ? 3.5f : 5.5f;
    *slot = {};
    slot->name = botNames[index];
    slot->appearance.model = appearance.model;
    slot->target = {at.x - origin.x - range * std::sin(angle),
        at.y - origin.y + range * std::cos(angle), at.z - origin.z, 0.f};
    slot->present = true;
    slot->spawnDeadline = GetTickCount64() + 10000;
    return "Ищу поверхность для бота…";
}

const char* RemotePlayers::addHelicopter() {
    const auto at = game::ENTITY::GET_ENTITY_COORDS(local, true);
    const auto heading = game::ENTITY::GET_ENTITY_HEADING(local);
    constexpr float range = 12.f;
    helicopter.present = false;
    nextHelicopter = {};
    nextHelicopter.target = {at.x - origin.x - range * std::sin(heading),
        at.y - origin.y + range * std::cos(heading), at.z - origin.z, heading / radiansPerDegree};
    nextHelicopter.helicopter = nextHelicopter.present = true;
    return "Ищу площадку для вертолёта…";
}

shvi_entity_ref RemotePlayers::updateVehiclePreview(std::uint64_t model, std::uint32_t appearance, float range, bool water,
                                                   bool confirm, const char*& status, bool& spawned) {
    const auto* api = shvi::api();
    auto& preview = vehiclePreview;
    if (!model && !preview.appearance.model) return {};
    if (online::owner_tick() != SHVI_OK) return {};
    if (preview.task && !finishCreation(preview)) return {};

    const auto now = GetTickCount64();
    if (preview.appearance.model != model || preview.appearance.outfit != appearance) {
        vehicleConfirmUntil = 0;
        remove(preview);
        if (!model || valid(preview.entity)) return {};
        const auto at = game::ENTITY::GET_ENTITY_COORDS(local, true);
        const auto heading = game::ENTITY::GET_ENTITY_HEADING(local);
        preview.target = {at.x - origin.x - range * std::sin(heading),
                          at.y - origin.y + range * std::cos(heading), at.z - origin.z,
                          heading / radiansPerDegree};
        preview.appearance = {model, appearance};
        preview.populationKind = 5;
        preview.spawnDeadline = now + 8000;
        status = "Загружаю модель транспорта…";
    }
    const auto at = coordinates(preview.target);
    if (!valid(preview.entity)) {
        if (now >= preview.spawnDeadline) {
            status = "Модель недоступна в этой сборке";
            return {};
        }
        float ground{};
        game::STREAMING::REQUEST_COLLISION_AT_COORD(at);
        if (!preview.foundGround) {
            float surface{};
            if (water && game::WATER::GET_WATER_HEIGHT_NO_WAVES(at, shvi_p2u(&surface)) &&
                std::isfinite(surface) && surface >= at.z - 10.f && surface <= at.z + 3.f) {
                preview.target.z = surface - origin.z + .5f;
            } else {
                if (!sampleGround(local, at, 4.f, 18.f, .55f, preview.groundProbe, ground)) return {};
                preview.target.z = ground - origin.z + .85f;
            }
            preview.foundGround = true;
        }
        request(preview);
        return {};
    }
    const auto entity = preview.entity;
    if (!preview.grounded) {
        if (appearance) {
            const auto named = shvi_engine_hash("_APPLY_VEHICLE_PRESET_BY_HASH");
            const auto native = api->native_exists(named) ? named : shvi_engine_hash("_0x6641A3E95C5A9BCF");
            if (api->native_exists(native)) shvi::invoke<void>(native, entity.lo, entity.hi, appearance);
        }
        game::ENTITY::FREEZE_ENTITY_POSITION(entity, true);
        game::ENTITY::SET_ENTITY_COLLISION(entity, false, false, false);
        preview.grounded = true;
        status = "Предпросмотр готов";
    }
    if (confirm) {
        vehicleConfirmUntil = now + 3500;
        status = "Проверяю место спавна…";
    }
    if (!vehicleConfirmUntil) return entity;
    if (now >= vehicleConfirmUntil) {
        vehicleConfirmUntil = 0;
        status = "Не удалось разместить транспорт. Нужна свободная площадка";
        return entity;
    }
    float waterHeight{};
    const bool aboveWater = game::WATER::GET_WATER_HEIGHT_NO_WAVES(at, shvi_p2u(&waterHeight)) &&
        std::isfinite(waterHeight) && waterHeight > at.z - (water ? .7f : .4f);
    if (water != aboveWater) {
        vehicleConfirmUntil = 0;
        status = water ? "Для спавна лодки встань у воды" : "Для спавна нужна сухая площадка";
        return entity;
    }
    auto spawn = at;
    if (water) spawn.z = waterHeight + .3f;
    if (game::MISC::IS_POSITION_OCCUPIED(spawn, std::clamp(range * .23f, 1.4f, 4.5f),
                                       false, true, true, false, false, entity, false)) {
        vehicleConfirmUntil = 0;
        status = "Площадка занята. Выбери свободное место";
        return entity;
    }
    if (!game::ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(entity)) return entity;
    if (water) game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(entity, spawn, true, false, false, 0.f);
    else if (!game::VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(entity, true, 0, false)) return entity;
    game::ENTITY::SET_ENTITY_COLLISION(entity, true, true, false);
    game::ENTITY::FREEZE_ENTITY_POSITION(entity, false);
    preview = {};
    vehicleConfirmUntil = 0;
    status = "Транспорт создан";
    spawned = true;
    api->log("6GTA admin: selected vehicle placed in the world");
    return {};
}

void RemotePlayers::removeBots(LocalBridge& bridge) {
    for (auto& bot : bots) bot.present = false;
    bridge.removeBots();
}

bool RemotePlayers::prepareSkin(Appearance appearance, const Pose& pose) {
    if (skinCandidate.present || skinCandidate.task || skinCandidate.outfitTask || valid(skinCandidate.entity)) return false;
    skinCandidate = {};
    skinCandidate.appearance = appearance;
    skinCandidate.target = pose;
    skinCandidate.target.z += .5f;
    skinCandidate.present = true;
    return true;
}

shvi_entity_ref RemotePlayers::pollSkin(bool& outfitFailed) {
    if (skinCandidate.task && !finishCreation(skinCandidate)) return {};
    if (!skinCandidate.present) {
        if (skinCandidate.entity.lo || skinCandidate.entity.hi || skinCandidate.outfitTask) remove(skinCandidate);
    } else if (valid(skinCandidate.entity)) {
        if (!skinCandidate.outfitFinished) {
            game::ENTITY::SET_ENTITY_VISIBLE(skinCandidate.entity, false);
            const auto outcome = updateOutfit(skinCandidate, true);
            if (outcome == OutfitResult::pending) return {};
            if (outcome == OutfitResult::rejected) {
                outfitFailed = true;
                discardSkin();
                return {};
            }
            skinCandidate.outfitFinished = true;
        }
        return skinCandidate.entity;
    } else {
        request(skinCandidate);
    }
    return {};
}

void RemotePlayers::discardSkin() {
    skinCandidate.present = false;
}

void RemotePlayers::deleteSkin(shvi_entity_ref entity) {
    Actor actor;
    actor.entity = entity;
    remove(actor);
}

bool sampleGround(shvi_entity_ref ignored, game::Vec3 at, float rise, float drop,
                  float minimumNormal, int& probe, float& groundZ) {
    if (!probe) {
        auto above = at;
        auto below = at;
        above.z += rise;
        below.z -= drop;
        constexpr int world = 1;
        constexpr int ignoreNonSolid = 7;
        probe = game::SHAPETEST::START_SHAPE_TEST_LOS_PROBE(above, below, world, ignored, ignoreNonSolid);
        return false;
    }
    std::uint32_t hit{};
    alignas(16) game::Vec3 point{}, normal{};
    shvi_entity_ref hitEntity{};
    const auto result = game::SHAPETEST::GET_SHAPE_TEST_RESULT(
        probe, shvi_p2u(&hit), shvi_p2u(&point), shvi_p2u(&normal), shvi_p2u(&hitEntity), false);
    if (result == 1) return false;
    probe = 0;
    if (result != 2 || !hit || !std::isfinite(point.z) || !std::isfinite(normal.z) ||
        normal.z < minimumNormal || point.z < at.z - drop || point.z > at.z + rise) return false;
    groundZ = point.z;
    return true;
}

bool RemotePlayers::findGround(Actor& actor) {
    if (online::owner_tick() != SHVI_OK) return false;
    const auto at = coordinates(actor.target);
    game::STREAMING::REQUEST_COLLISION_AT_COORD(at);
    float groundZ{};
    if (!sampleGround(local, at, 1.5f, 20.f, actor.helicopter ? .9f : .65f,
                      actor.groundProbe, groundZ)) return false;
    actor.target.z = groundZ - origin.z + (actor.helicopter ? 1.f : .35f);
    actor.foundGround = true;
    return true;
}

const char* RemotePlayers::updateGroundSpawn(Actor& actor, std::uint64_t now) {
    if (actor.task && !finishCreation(actor)) return nullptr;
    if (!actor.present) {
        if (actor.entity.lo || actor.entity.hi) remove(actor);
        return nullptr;
    }
    if (actor.grounded) return nullptr;
    if (now >= actor.spawnDeadline) {
        const auto status = actor.helicopter ? "Вертолёт не появился. Встань на ровной открытой площадке"
                                            : "Бот не появился. Встань рядом с твёрдой поверхностью";
        actor.present = false;
        remove(actor);
        shvi::api()->log("6GTA admin: ground spawn expired");
        return status;
    }
    if (!actor.foundGround && !findGround(actor)) return nullptr;
    if (!valid(actor.entity)) {
        request(actor);
        return nullptr;
    }
    if (online::owner_tick() != SHVI_OK ||
        !game::ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(actor.entity)) return nullptr;
    if (actor.helicopter) {
        if (!game::VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(actor.entity, true, 0, false)) return nullptr;
    } else {
        game::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(actor.entity, true);
        if (!game::ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(actor.entity, true)) return nullptr;
        game::ENTITY::FREEZE_ENTITY_POSITION(actor.entity, true);
    }
    actor.grounded = true;
    shvi::api()->log(actor.helicopter ? "6GTA admin: helicopter placed on ground" : "6GTA online: standing bot placed on ground");
    return actor.helicopter ? "Вертолёт на земле впереди" : "Бот стоит на земле";
}

const char* RemotePlayers::updateGroundSpawns(LocalBridge& bridge) {
    const auto now = GetTickCount64();
    const char* status = updateGroundSpawn(helicopter, now);
    if (nextHelicopter.present && !helicopter.task && !helicopter.entity.lo && !helicopter.entity.hi) {
        helicopter = std::move(nextHelicopter);
        helicopter.spawnDeadline = now + 10000;
        nextHelicopter = {};
    }
    for (std::size_t slot = 0; slot < bots.size(); ++slot) {
        auto& bot = bots[slot];
        if (const auto* result = updateGroundSpawn(bot, now)) status = result;
        if (bot.present && bot.grounded) updateFall(bot,bridge.fallen(std::to_string(slot)),true);
        if (!bot.present || !bot.grounded || now < nextBotPose || !valid(bot.entity)) continue;
        const auto at = game::ENTITY::GET_ENTITY_COORDS(bot.entity, true);
        const auto heading = game::ENTITY::GET_ENTITY_HEADING(bot.entity) / radiansPerDegree;
        const auto degrees = std::fmod(std::fmod(heading, 360.f) + 360.f, 360.f);
        bridge.sendBot(slot, bot.appearance, {at.x - origin.x, at.y - origin.y, at.z - origin.z, degrees});
    }
    if (now >= nextBotPose) nextBotPose = now + 250;
    return status;
}

void RemotePlayers::markSpeaker(const std::string& id, bool shout) {
    for (auto& actor : actors) {
        if (!actor.present || actor.bot || actor.id != id) continue;
        actor.speakingUntil = GetTickCount64() + 430;
        actor.shouting = shout;
        break;
    }
}

void RemotePlayers::collectObjectIds(const LocalBridge& bridge, const SessionEvents& session,
                                     std::vector<WorldIdLabel>& labels) const {
    const auto ownerName = [&](std::string_view id) {
        if (!id.empty() && id != "self" && id != session.self) {
            const auto player = std::find_if(actors.begin(), actors.begin() + playerCapacity, [&](const auto& peer) {
                return peer.present && peer.id == id && !peer.name.empty();
            });
            if (player != actors.begin() + playerCapacity) return player->name;
        }
        return objectOwnerName(id, session);
    };
    for (const auto& actor : actors) {
        if (!actor.present || actor.id.empty() || !(actor.entity.lo || actor.entity.hi)) continue;
        std::string owner;
        if (actor.populationKind >= 3 && actor.populationKind <= 7) owner = ownerName(actor.seats[0]);
        else if (!actor.bot && actor.populationKind == 0) owner = actor.name;
        else if (actor.populationKind != 0 && !actor.bot) owner = "Сервер";
        const auto kind = actor.vehicle() ? WorldIdKind::transport :
            !actor.bot && actor.populationKind == 0 ? WorldIdKind::player : WorldIdKind::pedestrian;
        labels.push_back({actor.entity, actor.id, actor.vehicle() ? 2.2f : worldNameHeightAboveOrigin, std::move(owner), kind});
    }
    for (const auto& unit : railUnits) {
        const auto* sample = bridge.railSample(unit.id);
        if (!sample || sample->networkId.empty() || !valid(unit.entity)) continue;
        const auto owner = sample->owner ? "Я (в сети)" : sample->ownerId ? ownerName(*sample->ownerId) : "";
        labels.push_back({unit.entity, sample->networkId, 3.2f, owner, WorldIdKind::train});
        if (!railConsistSupported || sample->consist.empty()) continue;
        std::size_t carriages = 0;
        for (int i = 0; i <= static_cast<int>(sample->consist.size()) && carriages < sample->consist.size(); ++i) {
            const auto carriage = game::VEHICLE::GET_TRAIN_CARRIAGE(unit.entity, i);
            if (same(carriage, unit.entity) || !valid(carriage)) continue;
            labels.push_back({carriage, sample->networkId + " / " + std::to_string(++carriages), 3.2f, owner, WorldIdKind::train});
        }
    }
}

void RemotePlayers::drawNames(bool voiceEnabled) {
    if (!canDrawBotNames) return;
    const auto hasBot = [](const Actor& actor) { return actor.present && (actor.entity.lo || actor.entity.hi); };
    if (!std::any_of(bots.begin(), bots.end(), hasBot) &&
        !std::any_of(actors.begin(), actors.end(), hasBot)) return;

    const auto camera = game::CAM::GET_FINAL_RENDERED_CAM_COORD();
    shvi::vi::EngineBackend hud;
    const auto now = GetTickCount64();
    const auto aspect = voiceAspect();
    alignas(16) shvi_entity_ref aim{};
    const bool targeted=canReadAimTarget && game::PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(
        game::PLAYER::GET_PLAYER_INDEX(),shvi_p2u(&aim));
    struct Label { Actor* actor; float x,y,scale,width,fade; bool speaker; };
    std::vector<Label> labels;
    std::vector<NameCandidate> candidates;
    labels.reserve(playerCapacity+botCapacity);
    candidates.reserve(playerCapacity+botCapacity);
    const auto project = [&](Actor& bot) {
        if (!bot.present || (bot.bot && !bot.grounded) || bot.name.empty() || !valid(bot.entity)) return;
        const auto body = game::ENTITY::GET_ENTITY_COORDS(bot.entity, true);
        const auto range = distance(camera, body);
        if (!std::isfinite(range) || range >= 48.f || (canCheckOcclusion && game::ENTITY::IS_ENTITY_OCCLUDED(bot.entity))) return;
        auto anchor = body;
        anchor.z += worldNameHeightAboveOrigin;
        float x{}, y{};
        if (!game::GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(anchor, shvi_p2u(&x), shvi_p2u(&y)) ||
            !std::isfinite(x) || !std::isfinite(y)) return;
        const float scale=std::clamp(.34f-range*.0025f,.22f,.33f);
        const float height=scale*.06f;
        if (bot.nameAdvance<=0.f) bot.nameAdvance=nameAdvance(bot.name);
        const float width=bot.nameAdvance*height/aspect;
        const bool speaker=voiceEnabled && !bot.bot && bot.speakingUntil>now;
        const float icon=speaker ? scale*.048f/aspect+.0025f : 0.f;
        const float pad=.0035f, top=y-.023f;
        const NameBox bounds{x-width*.5f-icon-pad/aspect, top-pad,
                             x+width*.5f+.001f+pad/aspect, top+height+.002f+pad};
        const auto edgeFade=worldNameEdgeFade(bounds);
        if (edgeFade<=0.f) return;
        const auto index=labels.size();
        candidates.push_back({index,bounds,range,targeted && same(aim,bot.entity),bot.nameShownUntil>now});
        labels.push_back({&bot,x,top,scale,width,edgeFade*std::clamp((48.f-range)/18.f,0.f,1.f),speaker});
    };
    for (auto& bot : bots) project(bot);
    for (auto& actor : actors) if (!actor.populationKind) project(actor);
    for (const auto i : visibleWorldNames(candidates)) {
        const auto& label=labels[i];
        auto& bot=*label.actor;
        const auto fade=label.fade;
        bot.nameShownUntil=now+160;
        shvi::ui::DrawCmd text{};
        text.kind = shvi::ui::DrawCmd::Text;
        text.align = shvi::ui::Align::Center;
        text.font = shvi::ui::font::Bold;
        text.text = bot.name;
        text.scale = label.scale;
        text.x = label.x + .001f;
        text.y = label.y + .002f;
        text.color = {10, 8, 15, static_cast<std::uint8_t>(220.f * fade)};
        hud.Draw(text);
        text.x = label.x;
        text.y = label.y;
        text.color = {250, 247, 241, static_cast<std::uint8_t>(255.f * fade)};
        hud.Draw(text);
        if (label.speaker) {
            const float size = text.scale * .048f;
            drawVoiceIcon(hud, bot.shouting ? VoiceIcon::shout : VoiceIcon::normal,
                          label.x - label.width * .5f - size / aspect - .0025f, text.y + .001f, size, aspect, text.color);
        }
        if (bot.bot && !loggedBotName) {
            loggedBotName = true;
            shvi::api()->log("6GTA online: bot name projected above an in-game actor");
        }
    }
}

void RemotePlayers::remove(Actor& actor) {
    const auto* api = shvi::api();
    if (actor.trafficDriver) {
        remove(*actor.trafficDriver);
        if (actor.trafficDriver->pin || valid(actor.trafficDriver->entity)) return;
        actor.trafficDriver.reset();
    }
    if (actor.givePin) {
        if (online::owner_tick() != SHVI_OK) return;
        api->script_object_unpin(actor.givePin);
        actor.givePin = actor.giveTask = 0;
    }
    if (actor.outfitTask && updateOutfit(actor, false) == OutfitResult::pending) return;
    auto entity = actor.entity;
    if (valid(entity) && !same(entity, local) && !same(entity, game::PLAYER::PLAYER_PED_ID())) {
        if (online::owner_tick() != SHVI_OK) return;
        if (actor.vehicle() && canRenderPopulationVehicle && valid(local) &&
            game::PED::IS_PED_IN_VEHICLE(local, entity, false, false, false)) {
            game::ENTITY::FREEZE_ENTITY_POSITION(entity, false);
            actor = {};
            return;
        }
        (void)claimMissionEntity(entity);
        if (actor.vehicle()) game::VEHICLE::DELETE_VEHICLE(shvi_p2u(&entity));
        else game::PED::DELETE_PED(shvi_p2u(&entity));
        if (valid(actor.entity)) return;
        api->log("6GTA online: remote actor removed from the game world");
    }
    if (actor.pin) api->script_object_unpin(actor.pin);
    actor = {};
}

bool RemotePlayers::clear() {
    if (!playerMap.clear()) return false;
    if (!hiddenAmbient.empty() || !hiddenPeds.empty()) {
        if (online::owner_tick() != SHVI_OK) return false;
        restoreAmbient();
        updateHidden(hiddenPeds, {});
    }
    ambientSources.clear();
    pendingVehicles.clear();
    bool complete = true;
    const auto clear = [&](Actor& actor) {
        if (actor.task && !finishCreation(actor)) {
            complete = false;
            return;
        }
        remove(actor);
        complete = complete && !actor.outfitTask && !valid(actor.entity);
    };
    for (auto& actor : actors) clear(actor);
    for (auto& bot : bots) clear(bot);
    clear(helicopter);
    clear(skinCandidate);
    clear(vehiclePreview);
    return complete;
}
}
