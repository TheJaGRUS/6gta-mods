#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include <shvi/natives_full.hpp>
#include "local-bridge.hpp"

namespace online {
class AdminPanel {
public:
    enum class Action { none, addBot, removeBots, addHelicopter, jason, lucia, original,
                        applySkin, mapTeleport, spawnVehicle };
    struct VehicleSelection {
        std::uint64_t model{};
        bool water{};
        float distance{};
        std::uint64_t key{};
        std::uint32_t appearance{};
    };
    AdminPanel(bool authorized, bool bots, bool helicopter, bool world, bool skins,
               bool mapTeleport, bool damageControl, bool wantedControl, bool staminaControl, bool vehicles);
    bool damageDisabled() const { return noDamage; }
    bool wantedDisabled() const { return noWanted; }
    bool infiniteStamina() const { return stamina; }
    bool showsObjectIds() const { return objectIds; }
    void resetTransientProtections() { noDamage = stamina = false; }
    bool hasItems() const { return !menu.empty(); }
    static bool supported();
    static void enableInput(bool enabled);
    static void key(std::uint32_t key, bool down);
    static void click(float x, float y);
    static void scroll(int direction);
    static bool typingName();
    static bool nameInput(unsigned message, std::uintptr_t key);
    Action update(LocalBridge& bridge);
    void updateNpcCatalog(SessionEvents& events);
    void avatarStatus(const char* status) { feedback = status; }
    void spawnStatus(const char* status) { spawnFeedback = status; }
    void skinStatus(const char* status) { skinFeedback = status; }
    void setWorldState(WorldState state) { worldState = state; }
    void setPlayerPosition(std::optional<shvi::nativedb::Vec3> at) { playerPosition = at; }
    std::uint64_t selectedSkin() const;
    std::uint32_t selectedOutfit() const;
    VehicleSelection selectedVehicle() const;
    bool wantsPointer() const { return visible; }
    bool isOpen() const { return visible; }
    void updatePortrait(shvi_entity_ref player, shvi_entity_ref vehicle = {});
    bool close();

private:
    bool startFlight();
    bool stopFlight();
    void moveCamera();
    void goBack();
    enum class WorldPage { groups, weather, time };
    void openWorldPage(WorldPage page);
    int categoryCount() const;
    void rebuildCatalog();
    void buildVehicleCatalog();
    void updateSearch();
    int browserRows() const;
    float browserRowY() const;
    bool editCatalog(LocalBridge& bridge, const std::string& key, const std::string& value);
    float footerY() const;
    void draw() const;
    void drawCatalogEditor(float mouseX, float mouseY, float aspect) const;
    void drawOutfits(float mouseX, float mouseY) const;
    bool updateOutfits(float x, float y, bool click, int wheel);
    bool updateCatalogEditor(LocalBridge& bridge, float x, float y, bool click, int wheel);

    enum class Entry { flight, addBot, removeBots, helicopter, weather, time, skins, vehicles, mapTeleport, damage, wanted, stamina, objectIds };
    struct MenuItem { Entry entry; std::string label; };
    std::vector<MenuItem> menu;
    bool noDamage{};
    bool noWanted{};
    bool stamina{};
    bool objectIds{};
    bool visible{};
    bool worldMenu{};
    bool extendedWorld{};
    WorldPage worldPage{WorldPage::groups};
    int weatherGroup{};
    struct WorldOption { std::string label; unsigned value; };
    std::vector<WorldOption> worldOptions;
    bool npcMenu{};
    bool vehicleMenu{};
    bool wantsFlight{};
    bool moved{};
    int camera{};
    int item{};
    int worldItem{};
    int npcSection{-1};
    int npcCategory{-1};
    int sectionItem{};
    int categoryItem{};
    int npcItem{};
    int outfitItem{};
    std::uint64_t outfitModel{};
    int targetSection{-1};
    int targetGroup{-1};
    enum class EditorState { idle, sections, groups, newSection, newGroup, renameSkin };
    EditorState editorState{EditorState::idle};
    int editorOffset{};
    bool canCreate{};
    bool canRename{};
    bool canEditVehicles{};
    bool catalogSupported{};
    bool savingCreation{};
    bool savingVehicles{};
    bool catalogReady{};
    bool catalogSaving{};
    const char* catalogFeedback{};
    struct Skin {
        std::string label;
        std::uint64_t model;
        std::string aliases;
        bool water{};
        float distance{};
        std::uint64_t baseModel{};
        std::uint32_t appearance{};
    };
    struct Group {
        std::string id, label;
        std::vector<Skin> skins;
        bool water{};
        float distance{};
    };
    struct Section { std::string id, label; std::vector<Group> groups; };
    struct CatalogEdits {
        std::vector<std::pair<std::string, std::string>> definitions;
        std::unordered_map<std::string, std::string> overrides;
    };
    struct SearchHit { int section, group, model; };
    void addCustomSections(std::vector<Section>& sections, const CatalogEdits& edits);
    const CatalogEdits& browsedEdits() const { return vehicleMenu ? vehicleEdits : npcEdits; }
    CatalogEdits npcEdits, vehicleEdits;
    std::vector<Section> catalog;
    std::vector<Section> vehicleCatalog;
    const std::vector<Section>& browsedCatalog() const { return vehicleMenu ? vehicleCatalog : catalog; }
    std::string skinQuery, vehicleQuery;
    std::string& searchQuery() { return vehicleMenu ? vehicleQuery : skinQuery; }
    const std::string& searchQuery() const { return vehicleMenu ? vehicleQuery : skinQuery; }
    std::vector<SearchHit> searchHits;
    int searchItem{};
    bool searchFocused{}, searchResults{}, openedSearchResult{};
    int portraitCamera{};
    WorldState worldState;
    std::optional<shvi::nativedb::Vec3> playerPosition;
    const char* feedback{};
    const char* spawnFeedback{};
    const char* skinFeedback{};
    std::uint64_t lastTick{};
    shvi::nativedb::Vec3 position{}, rotation{};
};
}
