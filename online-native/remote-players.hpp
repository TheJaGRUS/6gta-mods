#pragma once

#include "local-bridge.hpp"
#include "held-item.hpp"
#include "walker-motion.hpp"
#include "player-map.hpp"
#include "pvp-hits.hpp"
#include "player-stream.hpp"

#include <shvi/natives_full.hpp>
#include <unordered_map>
#include <memory>

namespace online {
struct WorldIdLabel;
constexpr float radiansPerDegree = 0.017453292519943295f;
Appearance readAppearance(shvi_entity_ref player);
bool sampleGround(shvi_entity_ref ignored, shvi::nativedb::Vec3 at, float rise, float drop,
                  float minimumNormal, int& probe, float& groundZ);

class RemotePlayers {
public:
    static bool supported();
    static bool outfitsSupported();
    static bool groundSpawnsSupported();
    static bool helicopterSupported();
    static bool vehicleCatalogSupported();
    RemotePlayers(shvi_entity_ref local, shvi::nativedb::Vec3 origin);
    void setLocal(shvi_entity_ref player) { local = player; }
    void accept(const Snapshot& snapshot);
    void prepareReconnect(shvi_entity_ref occupiedVehicle);
    void finishReconnect();
    void update(LocalBridge& bridge);
    void updateMelee(LocalBridge& bridge, const SessionEvents& events, bool allowAttack, bool damageDisabled);
    void resetMelee() {
        appliedMeleeDamage = nextMeleeReady = nextPvpReady = 0;
        pvpHits = {};
        life.reconnect();
    }
    bool awaitingPvpRespawn(LocalBridge& bridge, const std::string& self) const;
    void resumePvpPlayer(shvi_entity_ref player) { local=player; life.replacementWhileDead(); }
    const char* addBot();
    const char* addHelicopter();
    shvi_entity_ref updateVehiclePreview(std::uint64_t model, std::uint32_t appearance, float range, bool water, bool confirm,
                                         const char*& status, bool& spawned);
    bool prepareSkin(Appearance appearance, const Pose& pose);
    shvi_entity_ref pollSkin(bool& outfitFailed);
    void discardSkin();
    void claimSkin() { skinCandidate = {}; }
    void deleteSkin(shvi_entity_ref entity);
    void removeBots(LocalBridge& bridge);
    const char* updateGroundSpawns(LocalBridge& bridge);
    void drawNames(bool voiceEnabled);
    void collectObjectIds(const LocalBridge& bridge, const SessionEvents& session, std::vector<WorldIdLabel>& labels) const;
    void markSpeaker(const std::string& id, bool shout);
    bool clear();

private:
    struct Actor {
        std::string id;
        std::string name;
        Pose target;
        std::uint64_t peerSequence{};
        Appearance appearance;
        shvi_entity_ref entity{};
        shvi::nativedb::Vec3 previousTarget{}, movementStart{}, movementTarget{};
        std::uint64_t task{}, pin{}, retryAt{}, observeAfter{}, movementProbeUntil{}, nextTransform{};
        unsigned creationAttempts{};
        std::uint64_t outfitTask{}, outfitPin{}, outfitDeadline{}, nextOutfitRetry{};
        std::uint32_t loadingOutfit{};
        std::uint64_t spawnDeadline{};
        std::uint64_t speakingUntil{};
        int groundProbe{};
        std::uint8_t populationKind{};
        float populationGround{};
        std::array<std::string, 2> seats;
        std::uint64_t nextSeatReport{}, nextDriveReport{};
        std::uint64_t trafficMissingSince{}, nextFlightTask{}, nextFlightCheck{}, nextPedLod{};
        std::uint64_t trafficSampleAt{};
        Pose trafficSample{};
        float trafficSpeed{}, trafficSteer{};
        bool trafficAnimated{};
        bool localDriving{}, seated{};
        bool present{}, onScreen{}, trackingMovement{}, observedMovement{}, bot{}, helicopter{};
        bool foundGround{}, grounded{}, shouting{}, outfitFinished{}, rebuildSkin{};
        bool dead{}, ownsPed{}, flightCapable{}, flyingPed{};
        bool falling{};
        PvpHitHistory pvpHitHistory;
        std::uint64_t fallRevision{};
        std::uint64_t healthRevision{}, nextHealthCheck{}, deathObserved{};
        std::uint64_t nextDistantTick{};
        shvi_entity_ref ambientOriginal{};
        std::unique_ptr<Actor> trafficDriver;
        WalkerTrail walkerTrail;
        WalkerSteering walkerSteering;
        GroundTravel groundTravel;
        PeerPoseCorrection peerCorrection;
        float groundRootHeight{}, nameAdvance{};
        std::uint64_t nameShownUntil{};
        Pose probingAt{}, confirmedGroundAt{};
        bool followingOnFoot{};
        std::uint64_t groundConfirmedUntil{};
        std::uint64_t nextGroundSample{}, lastWalkerFrame{};
        int motion{-1};
        ReplicaHeldItem held;
        std::uint64_t giveTask{}, givePin{}, giveDeadline{};
        bool vehicle() const { return helicopter || (populationKind >= 3 && populationKind <= 6); }
    };

    struct HiddenAmbient;
    void request(Actor& actor, float spawnRadius = 90.f);
    bool finishCreation(Actor& actor);
    enum class OutfitResult { pending, applied, rejected };
    OutfitResult updateOutfit(Actor& actor, bool apply);
    bool findGround(Actor& actor);
    const char* updateGroundSpawn(Actor& actor, std::uint64_t now);
    void remove(Actor& actor);
    void updatePopulation(Actor& actor, LocalBridge& bridge, int* crowdBudget = nullptr);
    void updateTraffic(Actor& actor, LocalBridge& bridge);
    void updateServerTraffic(Actor& actor, LocalBridge& bridge);
    bool updateAmbientDriver(Actor& actor);
    bool canRequestTraffic(const Actor& actor) const;
    bool updateVehicleSeats(Actor& actor, LocalBridge& bridge, std::uint64_t now);
    void reportTraffic(LocalBridge& bridge);
    void updateSharedPed(Actor& actor, LocalBridge& bridge);
    bool updateFall(Actor& actor, const FallState* state, bool localBot = false);
    bool updateReplicaHealth(Actor& actor, const PvpHealth* state, std::uint64_t now);
    void updatePvp(LocalBridge& bridge,const SessionEvents& events,bool allowAttack,bool immune,std::uint64_t now);
    bool groundBelowPeer(Actor& actor, std::uint64_t now);
    void updateWalker(Actor& actor, std::uint64_t now, bool sampleTerrain, int gait = -1);
    void scanPeds(LocalBridge& bridge, shvi::nativedb::Vec3 here);
    void updateHidden(std::vector<HiddenAmbient>& hidden, const std::vector<shvi_entity_ref>& suppress,
                      bool freezePeds = false);
    void updateAmbient(LocalBridge& bridge, shvi::nativedb::Vec3 here);
    void updateRail(LocalBridge& bridge, shvi::nativedb::Vec3 here, std::uint64_t now);
    void restoreAmbient();
    void updateRider(Actor& actor);
    shvi::nativedb::Vec3 coordinates(const Pose& pose) const;
    // The crowd has its own slots at the end; large actor histories live off the game script stack.
    std::vector<Actor> actors;
    std::array<Actor, botCapacity> bots;
    Actor helicopter;
    Actor nextHelicopter;
    Actor skinCandidate;
    Actor vehiclePreview;
    std::uint64_t vehicleConfirmUntil{};
    std::array<std::string, botCapacity> botNames;
    std::uint64_t nextBotPose{};
    std::uint64_t nextCrowdReady{};
    std::uint64_t nextPeerLoad{}, nextPeerStreamReady{}, nextIdleHitScan{};
    std::uint64_t onFootSince{};
    bool canSetPeerLod{}, canShowPeer{}, loggedPeerLod{}, canSetPeerDamageGroup{};
    bool canCheckBikeRider{}, canFlyPeds{}, canReadBirdWaterHeight{};
    PlayerMap playerMap;
    bool canDrawBotNames{}, canCheckOcclusion{}, canReadAimTarget{}, loggedBotName{};
    bool canRenderPopulation{}, canRenderPopulationVehicle{};
    bool canReadReplicaDeath{}, canControlReplicaRagdoll{};
    bool canWalkToCoord{}, canForceWalkerGait{}, canWalkPeers{}, canCheckAirborne{}, canReplayJump{};
    struct PendingVehicle {
        shvi_entity_ref entity;
        std::uint64_t expires;
    };
    std::unordered_map<std::string, PendingVehicle> pendingVehicles;
    struct AmbientSource {
        std::string id;
        shvi_entity_ref entity;
        std::uint64_t lastReport;
    };
    struct HiddenAmbient {
        shvi_entity_ref entity;
        bool collision;
        bool unfreeze;
    };
    std::vector<AmbientSource> ambientSources;
    std::vector<HiddenAmbient> hiddenAmbient, hiddenPeds;
    bool pedsSupported{};
    bool motionSupported{}, railSupported{}, railConsistSupported{};
    bool heldItemsSupported{};
    std::uint64_t nextHeldSample{}, nextHeldReport{};
    std::uint32_t sentHeldItem{};
    bool aimSupported{}, crouchSupported{}, swimSupported{};
    std::uint64_t nextMotionSample{}, nextMotion{}, nextRail{};
    int sentMotion{-1};
    struct RailUnit {
        std::string id;
        shvi_entity_ref entity;
        std::uint64_t model, sampled;
        shvi::nativedb::Vec3 previous;
    };
    std::vector<RailUnit> railUnits;
    std::uint64_t nextPedScan{}, nextPedReady{};
    std::size_t nextSeed{};
    bool ambientSupported{};
    std::uint64_t nextAmbientScan{}, nextAmbientReady{};
    bool canReportTraffic{}, reportedTraffic{}, sharedTraffic{}, canAnimateTraffic{};
    bool canReadFrozen{}, canProjectTraffic{};
    bool canDriveAmbient{};
    bool trafficSimulationClaimed{};
    std::uint64_t nextTrafficReport{};
    bool canMelee{}, canFall{}, canPvp{}, canReadKiller{}, immuneReported{};
    PlayerLife life;
    PvpHits pvpHits;
    std::uint64_t nextPvpReady{};
    std::uint32_t activeItem{};
    std::uint64_t nextMeleeReady{}, nextMeleeReport{}, appliedMeleeDamage{};
    shvi_entity_ref local;
    shvi::nativedb::Vec3 origin;
};
}
