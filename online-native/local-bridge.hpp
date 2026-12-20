#pragma once
#include "pvp-health.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace online {
constexpr std::size_t botCapacity = 8;
constexpr std::size_t ambientCapacity = 6;
constexpr std::size_t populationCapacity = 8 + 7 + ambientCapacity + 6;
constexpr std::size_t legacyPlayerCapacity = 7;
constexpr std::size_t playerCapacity = 64;
constexpr std::size_t worldActorCapacity = botCapacity + populationCapacity;
constexpr std::size_t standardActorCapacity = playerCapacity + worldActorCapacity;
constexpr std::size_t crowdCapacity = 30;
constexpr std::uint8_t crowdKind = 8;
struct AmbientCell { int x{}, y{}; bool owner{}; };
struct Pose {
    float x{}, y{}, z{}, heading{};
};

struct Appearance {
    std::uint64_t model{};
    std::uint32_t outfit{};
};

struct RailSample {
    Pose pose;
    float speed{};
    bool owner{};
    std::uint64_t received{};
    std::string consist;
    std::string networkId;
    std::optional<std::string> ownerId;
};

struct PropSample {
    Pose pose;
    std::uint64_t received{};
    bool owner{}, broken{};
    std::string networkId;
    std::optional<std::string> ownerId;
};
struct PropReplica {
    std::string id;
    std::uint64_t model{};
    Pose pose;
};

struct Peer {
    std::string id;
    std::string name;
    Pose pose;
    Appearance appearance;
    bool bot{}, dead{};
    std::uint8_t populationKind{};
    std::array<std::string, 2> seats;
    std::uint64_t sequence{};
};

struct Snapshot {
    std::uint64_t tick{};
    std::vector<Peer> peers;
    std::size_t count{};
};

struct WorldState {
    std::uint64_t weather{}, time{};
};

struct PlayerRow {
    std::uint64_t number{};
    std::string id, name;
};
struct MapPlayer {
    std::string id, name;
    Pose pose;
    unsigned slot{};
};
struct FallState {
    std::uint64_t revision{}, until{};
};

struct ChatMessage {
    std::uint64_t number{};
    std::string name, text, replyTo, privateName;
    bool mine{};
};

struct SessionEvents {
    std::uint64_t capacity{};
    std::string self;
    std::uint64_t cash{}, bank{};
    bool walletReady{};
    bool reconnecting{}, canResume{};
    std::uint64_t meleeDamage{};
    std::string meleeAttacker;
    std::vector<PlayerRow> players;
    std::vector<ChatMessage> chat;
    bool chatError{};
    std::string destinationId;
    Pose destination;
    bool hasDestination{};
    bool microphoneReady{};
    std::vector<std::pair<std::string, bool>> speakers;
    std::vector<std::pair<std::string, std::string>> npcRows;
    bool npcReady{};
    int npcSaved{};
};

class LocalBridge {
public:
    LocalBridge() = default;
    ~LocalBridge();
    LocalBridge(const LocalBridge&) = delete;
    LocalBridge& operator=(const LocalBridge&) = delete;

    bool openFromEnvironment(bool directWorld = false);
    bool poll();
    bool enter();
    bool readSpawn(Pose& spawn);
    bool readSnapshot(Snapshot& snapshot, WorldState* world = nullptr, SessionEvents* session = nullptr);
    bool sendChat(const std::string& text, const std::string& recipient);
    bool pushToTalk(bool pressed, bool shout);
    bool teleportToPlayer(const std::string& id);
    bool spawned(const Appearance& appearance, const Pose* initialPosition = nullptr);
    bool sendPose(const Pose& pose);
    bool sendMotion(unsigned motion);
    int motionOf(const std::string& id) const;
    bool consumeJump(const std::string& id, std::uint64_t now);
    bool sendHeldItem(std::uint32_t item);
    bool heldItemOf(const std::string& id, std::uint32_t& item) const;
    bool trainPose(const std::string& id, std::uint64_t model, const Pose& pose, float speed, const std::string& consist);
    const RailSample* railSample(const std::string& id) const;
    bool propReady(bool replicas);
    bool showObjectIds(bool enabled);
    const std::vector<PropReplica>& propReplicas() const;
    bool propPose(const std::string& key, std::uint64_t model, const Pose& pose, bool broken);
    const PropSample* propSample(const std::string& key) const;
    bool resumeFailed();
    bool populationSeat(const std::string& id, int seat);
    bool populationDrive(const std::string& id, const Pose& pose);
    bool drivenVehicle(std::uint64_t model, const Pose& pose = {});
    bool sharedVehicle(const std::string& id, std::uint64_t model, const Pose& pose);
    bool ambientReady();
    bool crowdReady();
    bool playerMapReady();
    bool playerStreamReady();
    const std::vector<MapPlayer>& mapPlayers() const;
    bool knockdownReady();
    bool actorHit(const std::string& id);
    bool actorHit(std::size_t slot);
    const FallState* fallen(const std::string& target) const;
    bool pedReady();
    bool pedSeed(Appearance look, const Pose& pose);
    bool pedPose(const std::string& id, bool dead, const Pose& pose);
    bool pedStreamActive() const;
    bool serverWorld() const { return serverAuthoritative; }
    bool backgroundPedsDisabled() const { return (backgroundMode & 1u) != 0; }
    float sharedPedRadius() const { return sharedPeds; }
    float streamedPedRadius() const { return streamedPeds; }
    bool backgroundTrafficDisabled() const { return (backgroundMode & 2u) != 0; }

    bool ambientPose(const std::string& id, std::uint64_t model, const Pose& pose);
    const std::vector<AmbientCell>& activeAmbientCells() const;
    bool meleeReady();
    bool meleeHit(const std::string& id);
    bool supportsPvp() const { return pvpEnabled; }
    bool pvpReady(bool immune, std::uint32_t item);
    bool pvpHit(const std::string& id, bool shot, std::uint32_t item);
    bool pvpRespawn(std::uint64_t revision);
    const PvpHealth* pvpHealth(const std::string& id) const;
    bool teleport(const Pose& pose);
    bool sendAvatar(const Appearance& appearance, bool observed = false);
    bool editNpc(const std::string& key, const std::string& value);
    bool createNpc(const std::string& parent, const std::string& labelHex, bool vehicle);
    bool sendBot(std::size_t slot, const Appearance& appearance, const Pose& pose);
    bool removeBots();
    bool setWorld(unsigned setting, unsigned value);
    bool consumeSkinRequest(Appearance& appearance) {
        if (!skinRequestPending) return false;
        appearance = skinRequest;
        skinRequestPending = false;
        return true;
    }

private:
    bool enqueue(const std::string& line);
    bool connecting = false;
    bool initialized = false;
    bool worldPresence = false;
    bool crowdEnabled = false;
    bool mapEnabled = false, knockdownsEnabled = false;
    bool playerStreamEnabled{}, playerStreamAnnounced{};
    bool pvpEnabled{};
    std::unordered_map<std::string,PvpHealth> lives;
    std::vector<MapPlayer> mapRows;
    std::uint64_t mapUntil{};
    std::unordered_map<std::string,FallState> falls;
    std::uintptr_t socket = static_cast<std::uintptr_t>(-1);
    std::string outgoing;
    std::string pendingPose;
    std::string incoming;
    std::uint64_t lastTick{};
    std::unordered_map<std::string, unsigned> motions;
    std::uint64_t motionsUntil{};
    std::unordered_map<std::string, std::uint64_t> pendingJumps;
    std::unordered_map<std::string, unsigned> heldItems;
    std::uint64_t heldItemsUntil{};
    std::unordered_map<std::string, RailSample> rails;
    std::unordered_map<std::string, PropSample> props;
    std::vector<PropReplica> replicaProps;
    std::uint64_t replicaPropsUntil{};
    std::vector<AmbientCell> ambientCells;
    std::uint64_t ambientCellsUntil{}, pedStreamUntil{};
    bool serverAuthoritative{};
    Appearance skinRequest{};
    bool skinRequestPending{};
    std::uint64_t backgroundMode{};
    float sharedPeds{250.f}, streamedPeds{275.f};
};
}
