#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cinttypes>
#include <cstdio>
#include <mutex>
#include <tuple>
#include <string_view>
#include <shvi/vi_ui.hpp>
#include "owner-tick.hpp"

#include "admin-panel.hpp"
#include "remote-players.hpp"
#include "world-settings.inc"

namespace online {
namespace {
namespace game = shvi::nativedb;
namespace ui = shvi::ui;
namespace drawing = shvi::vi;
#include "npc-presets.inc"
#include "vehicle-presets.inc"
constexpr std::uint32_t scriptedCamera = 0x019286A9; // DEFAULT_SCRIPTED_CAMERA
constexpr int rotationOrder = 2;
std::atomic<bool> inputEnabled{}, panelVisible{}, panelPressed{}, selectPressed{}, enterPressed{}, backPressed{};
std::atomic<bool> panelHeld{}, rightHeld{}, enterHeld{};
std::atomic<int> menuMove{};
std::atomic<int> wheelMove{};
std::atomic<std::uint32_t> pointerClick{};
std::atomic<bool> nameFocused{}, nameSubmitted{}, nameCancelled{};
std::mutex nameLock;
std::wstring nameDraft;
bool replaceNameDraft{};
constexpr int categoryRows = 6;
constexpr int cards = 5;
constexpr float menuX = .052f, menuY = .12f, menuWidth = .211f;
constexpr float rowY = .204f, rowStep = .043f;
constexpr float catalogRowY = .250f;
constexpr ui::Color ink{23, 16, 34, 240}, accent{255, 195, 220, 255};
constexpr ui::Color pale{255, 247, 251, 255}, muted{201, 186, 204, 255};
constexpr ui::Color lineColor{255, 225, 244, 45}, cardFill{49, 35, 64, 250};

struct Box {
    float x, y, w, h;
    bool contains(float px, float py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
    float center() const { return x + w * .5f; }
};

struct SkinStrip {
    static constexpr float step = .13f, gap = .008f, buttonWidth = .034f;
    int slots;
    float width, left;
    Box frame, previous, next, apply;

    explicit SkinStrip(int count) : slots(std::min(count, cards)),
        width(slots * step - gap), left(.5f - width * .5f),
        frame{std::min(left - .055f, .35f), .771f, std::max(width + .110f, .30f), .167f},
        previous{left - buttonWidth - gap, .810f, buttonWidth, .050f},
        next{left + width + gap, .810f, buttonWidth, .050f},
        apply{.432f, .877f, .136f, .042f} {}

    Box card(int slot) const { return {left + slot * step, .810f, step - gap, .050f}; }
};

int categoryStart(int selected) { return std::max(0, selected - categoryRows + 1); }
int stripStart(int selected, int count) { return std::clamp(selected - cards / 2, 0, std::max(0, count - cards)); }
Box backButton(float footerY) { return {menuX + .011f, footerY + .027f, menuWidth - .022f, .033f}; }
constexpr Box searchBox{menuX + .011f, .205f, menuWidth - .022f, .035f};
constexpr Box clearSearchBox{menuX + menuWidth - .036f, .205f, .025f, .035f};
constexpr Box editorFrame{.737f, .12f, .211f, .526f};
constexpr Box outfitsFrame{.592f, .12f, .135f, .158f};
constexpr Box previousOutfit{.602f, .216f, .036f, .039f};
constexpr Box nextOutfit{.681f, .216f, .036f, .039f};
constexpr Box editorCategory{.748f, .221f, .189f, .037f};
constexpr Box editorGroup{.748f, .280f, .189f, .037f};
constexpr Box editorMove{.748f, .575f, .189f, .042f};
constexpr Box editorNewSection{.748f, .334f, .189f, .035f};
constexpr Box editorNewGroup{.748f, .378f, .189f, .035f};
constexpr Box editorHideSection{.748f, .422f, .189f, .035f};
constexpr Box editorHideGroup{.748f, .466f, .189f, .035f};
constexpr Box editorRename{.748f, .510f, .189f, .035f};
constexpr Box editorName{.748f, .375f, .189f, .043f};
constexpr Box editorCancel{.748f, .435f, .189f, .035f};
constexpr int editorRows = 5;
Box editorOption(int row) { return {.748f, .334f + .035f * row, .189f, .032f}; }

std::string enteredName() {
    std::scoped_lock lock(nameLock);
    if (nameDraft.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, nameDraft.data(),
        int(nameDraft.size()), nullptr, 0, nullptr, nullptr);
    if (!size) return {};
    std::string value(size, '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, nameDraft.data(),
        int(nameDraft.size()), value.data(), size, nullptr, nullptr);
    return value;
}

void focusName(const std::string& value = {}) {
    std::scoped_lock lock(nameLock);
    nameDraft.clear();
    if (!value.empty()) {
        const auto size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), int(value.size()), nullptr, 0);
        nameDraft.resize(size);
        if (size) MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), int(value.size()), nameDraft.data(), size);
    }
    replaceNameDraft = !nameDraft.empty();
    nameSubmitted = nameCancelled = false;
    nameFocused = true;
}

std::string labelHex(const std::string& value) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    for (unsigned char ch : value) {
        result += digits[ch >> 4];
        result += digits[ch & 15];
    }
    return result;
}

std::string decodeLabel(const std::string& hex) {
    std::string result;
    for (std::size_t offset = 0; offset + 1 < hex.size(); offset += 2)
        result += char(std::strtoul(hex.substr(offset, 2).c_str(), nullptr, 16));
    return result;
}

std::string modelKey(std::uint64_t model) {
    char text[17]{};
    std::snprintf(text, sizeof(text), "%016" PRIx64, model);
    return text;
}

std::wstring foldSearch(std::string_view text) {
    if (text.empty()) return {};
    const auto length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
    if (!length) return {};
    std::wstring result(length, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), result.data(), length);
    CharLowerBuffW(result.data(), length);
    std::replace(result.begin(), result.end(), L'ё', L'е');
    return result;
}

const NpcOutfits* outfitsFor(std::uint64_t model) {
    const auto entry = std::find_if(std::begin(npcOutfits), std::end(npcOutfits),
        [model](const NpcOutfits& row) { return row.model == model; });
    return entry == std::end(npcOutfits) ? nullptr : entry;
}

bool down(int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; }
float axis(int positive, int negative) { return float(down(positive)) - float(down(negative)); }

void label(drawing::EngineBackend& backend, const char* text, float y, float scale, bool bold,
           float x = .08f, ui::Align align = ui::Align::Left, ui::Color color = pale) {
    ui::DrawCmd item{};
    item.kind = ui::DrawCmd::Text;
    item.text = text;
    item.x = x;
    item.y = y;
    item.scale = scale;
    item.font = bold ? ui::font::Bold : ui::font::Regular;
    item.align = align;
    item.color = color;
    backend.Draw(item);
}
void rectangle(drawing::EngineBackend& backend, float x, float y, float w, float h, ui::Color color) {
    ui::DrawCmd rect{};
    rect.x = x; rect.y = y; rect.w = w; rect.h = h; rect.color = color;
    backend.Draw(rect);
}

void surface(drawing::EngineBackend& backend, const Box& box, float radius,
             ui::Color color, ui::Color border = lineColor) {
    constexpr auto shape = shvi::sdk::EngineHash("UI_DRAW_ROUNDED_RECT");
    if (shvi::api()->native_exists(shape)) {
        shvi::invoke<void>(shape, box.x, box.y, box.w, box.h, radius,
                           drawing::PackRgba(color), drawing::PackRgba(border));
    } else {
        rectangle(backend, box.x, box.y, box.w, box.h, color);
    }
}
}

bool AdminPanel::supported() {
    const auto* api = shvi::api();
    if (false) return false;
    for (const char* name : {"CREATE_CAMERA_WITH_PARAMS", "DESTROY_CAM", "DOES_CAM_EXIST",
         "GET_GAMEPLAY_CAM_COORD", "GET_GAMEPLAY_CAM_ROT", "GET_GAMEPLAY_CAM_FOV",
         "RENDER_SCRIPT_CAMS", "SET_CAM_COORD", "GET_CAM_COORD", "SET_CAM_ROT", "SET_FOCUS_POS_AND_VEL", "CLEAR_FOCUS"}) {
        if (!api->native_exists(shvi_engine_hash(name))) return false;
    }
    return true;
}

AdminPanel::AdminPanel(bool authorized, bool bots, bool helicopter, bool world, bool skins,
                       bool mapTeleport, bool damageControl, bool wantedControl, bool staminaControl, bool vehicles) {
    if (!authorized) return;
    wchar_t capability[2]{};
    catalogSupported = GetEnvironmentVariableW(L"SIXGTA_BRIDGE_NPC_CATALOG", capability, 2) == 1 && capability[0] == L'1';
    canCreate = GetEnvironmentVariableW(L"SIXGTA_BRIDGE_NPC_CREATE", capability, 2) == 1 && capability[0] == L'1';
    canRename = GetEnvironmentVariableW(L"SIXGTA_BRIDGE_NPC_RENAME", capability, 2) == 1 && capability[0] == L'1';
    canEditVehicles = GetEnvironmentVariableW(L"SIXGTA_BRIDGE_VEHICLE_EDITOR", capability, 2) == 1 && capability[0] == L'1';
    extendedWorld = GetEnvironmentVariableW(L"SIXGTA_BRIDGE_WORLD_EXTENDED", capability, 2) == 1 && capability[0] == L'1';
    if (skins) rebuildCatalog();
    if (mapTeleport) menu.push_back({Entry::mapTeleport, "Заспавниться по точке на карте"});
    if (damageControl) menu.push_back({Entry::damage, "Отключить урон по мне"});
    if (wantedControl) menu.push_back({Entry::wanted, "Отключить розыск"});
    if (staminaControl) menu.push_back({Entry::stamina, "Бесконечная выносливость"});
    menu.push_back({Entry::objectIds, "Показывать ID объектов"});
    wchar_t buffer[1024]{};
    const auto length = GetEnvironmentVariableW(L"SIXGTA_BRIDGE_ADMIN_MENU", buffer, DWORD(std::size(buffer)));
    if (!length || length >= std::size(buffer)) return;
    struct Option { std::wstring_view key; Entry entry; bool available; };
    const std::array options{
        Option{L"flight", Entry::flight, true},
        Option{L"addBot", Entry::addBot, bots},
        Option{L"removeBots", Entry::removeBots, bots},
        Option{L"helicopter", Entry::helicopter, helicopter || vehicles},
        Option{L"world", Entry::weather, world},
        Option{L"skins", Entry::skins, skins},
    };
    std::wstring_view remaining(buffer, length);
    while (!remaining.empty()) {
        const auto newline = remaining.find(L'\n');
        const auto line = remaining.substr(0, newline);
        remaining.remove_prefix(newline == std::wstring_view::npos ? remaining.size() : newline + 1);
        const auto separator = line.find(L'\t');
        if (separator == std::wstring_view::npos || separator + 1 == line.size()) continue;
        const auto key = line.substr(0, separator);
        const auto option = std::find_if(options.begin(), options.end(), [key](const auto& entry) {
            return entry.available && entry.key == key;
        });
        if (option == options.end() || std::any_of(menu.begin(), menu.end(), [&](const auto& row) {
            return row.entry == option->entry || (option->entry == Entry::helicopter && row.entry == Entry::vehicles);
        })) continue;
        const auto label = line.substr(separator + 1);
        const auto bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, label.data(),
                                               int(label.size()), nullptr, 0, nullptr, nullptr);
        if (bytes <= 0 || bytes > 80) continue;
        if (option->entry == Entry::weather) {
            menu.push_back({Entry::weather, "Погода"});
            menu.push_back({Entry::time, "Время"});
            continue;
        }
        std::string text(bytes, '\0');
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, label.data(), int(label.size()),
                            text.data(), bytes, nullptr, nullptr);
        if (option->entry == Entry::helicopter && vehicles) {
            menu.push_back({Entry::vehicles, "Спавн транспорта"});
        }
        if (option->entry != Entry::helicopter || helicopter) menu.push_back({option->entry, std::move(text)});
    }
}

void AdminPanel::enableInput(bool enabled) {
    inputEnabled.store(false);
    panelVisible.store(false);
    panelPressed.store(false);
    selectPressed.store(false);
    enterPressed.store(false);
    backPressed.store(false);
    menuMove.store(0);
    panelHeld.store(false);
    rightHeld.store(false);
    enterHeld.store(false);
    pointerClick.store(0);
    wheelMove.store(0);
    inputEnabled.store(enabled);
}

void AdminPanel::key(std::uint32_t key, bool pressed) {
    if (!inputEnabled.load()) return;
    if (key == VK_F3 && !panelHeld.exchange(pressed) && pressed) panelPressed.store(true);
    if (typingName() && pressed) return;
    if (key == VK_RIGHT && !rightHeld.exchange(pressed) && pressed && panelVisible.load()) selectPressed.store(true);
    if (key == VK_RETURN && !enterHeld.exchange(pressed) && pressed && panelVisible.load()) enterPressed.store(true);
    if (key == VK_LEFT && pressed && panelVisible.load()) backPressed.store(true);
    if (pressed && panelVisible.load() && (key == VK_UP || key == VK_DOWN)) menuMove.store(key == VK_UP ? -1 : 1);
}

bool AdminPanel::typingName() { return nameFocused.load(); }

bool AdminPanel::nameInput(unsigned message, std::uintptr_t key) {
    if (!typingName()) return false;
    if (message == WM_KILLFOCUS) {
        nameCancelled = true;
        return false;
    }
    if (message == WM_CHAR) {
        std::scoped_lock lock(nameLock);
        if (key == 1) {
            replaceNameDraft = true;
            return true;
        }
        const bool character = key >= 32 && key != 127;
        if (replaceNameDraft && (character || key == '\b')) {
            nameDraft.clear();
            replaceNameDraft = false;
        }
        if (key == '\b' && !nameDraft.empty()) {
            const auto code = nameDraft.back();
            nameDraft.pop_back();
            if (code >= 0xDC00 && code <= 0xDFFF && !nameDraft.empty() &&
                nameDraft.back() >= 0xD800 && nameDraft.back() <= 0xDBFF) nameDraft.pop_back();
        } else if (character && nameDraft.size() < 40) nameDraft.push_back(wchar_t(key));
        return true;
    }
    if (message == WM_KEYDOWN && key == VK_RETURN) nameSubmitted = true;
    if (message == WM_KEYDOWN && key == VK_ESCAPE) nameCancelled = true;
    return message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_SYSCHAR;
}

void AdminPanel::click(float x, float y) {
    if (!(x > 0.f && x < 1.f && y > 0.f && y < 1.f)) return;
    pointerClick.store((static_cast<std::uint32_t>(x * 65535.f) << 16) | static_cast<std::uint32_t>(y * 65535.f));
}

void AdminPanel::scroll(int direction) { wheelMove.fetch_add(direction); }

bool AdminPanel::startFlight() {
    const auto* api = shvi::api();
    if (online::owner_tick() != SHVI_OK) return false;
    position = game::CAM::GET_GAMEPLAY_CAM_COORD();
    rotation = game::CAM::GET_GAMEPLAY_CAM_ROT(rotationOrder);
    const float fov = game::CAM::GET_GAMEPLAY_CAM_FOV();
    camera = game::CAM::CREATE_CAMERA_WITH_PARAMS(scriptedCamera, position, rotation, fov, true, rotationOrder);
    if (!game::CAM::DOES_CAM_EXIST(camera)) {
        camera = 0;
        wantsFlight = false;
        api->log("6GTA admin: could not create the flight camera");
        return false;
    }
    game::CAM::RENDER_SCRIPT_CAMS(true, false, 0, true, false, 0);
    lastTick = GetTickCount64();
    moved = false;
    api->log("6GTA admin: free flight started");
    return true;
}

bool AdminPanel::stopFlight() {
    if (!camera) return true;
    const auto* api = shvi::api();
    if (online::owner_tick() != SHVI_OK) return false;
    game::CAM::RENDER_SCRIPT_CAMS(false, false, 0, true, false, 0);
    game::STREAMING::CLEAR_FOCUS();
    game::CAM::DESTROY_CAM(camera, true);
    if (game::CAM::DOES_CAM_EXIST(camera)) return false;
    camera = 0;
    api->log("6GTA admin: free flight stopped");
    return true;
}

void AdminPanel::updatePortrait(shvi_entity_ref player, shvi_entity_ref vehicle) {
    const auto* api = shvi::api();
    const auto subject = vehicleMenu ? vehicle : player;
    const bool wanted = visible && npcMenu && npcCategory >= 0 && (subject.lo || subject.hi);
    if ((!wanted && !portraitCamera) || online::owner_tick() != SHVI_OK) return;
    if (!wanted) {
        game::CAM::RENDER_SCRIPT_CAMS(false, false, 0, true, false, 0);
        game::CAM::DESTROY_CAM(portraitCamera, true);
        portraitCamera = 0;
        return;
    }
    if (!api->native_exists(shvi_engine_hash("POINT_CAM_AT_COORD"))) return;
    const auto at = game::ENTITY::GET_ENTITY_COORDS(subject, true);
    const float range = vehicleMenu ? selectedVehicle().distance : 3.5f;
    const auto heading = game::ENTITY::GET_ENTITY_HEADING(subject) + (vehicleMenu ? .67f : 0.f);
    const game::Vec3 front{at.x - range * std::sin(heading), at.y + range * std::cos(heading),
                           at.z + (vehicleMenu ? range * .28f : .55f), 0.f};
    if (!portraitCamera) {
        portraitCamera = game::CAM::CREATE_CAMERA_WITH_PARAMS(scriptedCamera, front, {}, 40.f, true, rotationOrder);
        if (!game::CAM::DOES_CAM_EXIST(portraitCamera)) {
            portraitCamera = 0;
            return;
        }
        game::CAM::RENDER_SCRIPT_CAMS(true, false, 0, true, false, 0);
    }
    game::CAM::SET_CAM_COORD(portraitCamera, front, false);
    game::CAM::POINT_CAM_AT_COORD(portraitCamera, {at.x, at.y, at.z + (vehicleMenu ? .55f : .24f), 0.f});
}

void AdminPanel::moveCamera() {
    const auto now = GetTickCount64();
    const float elapsed = std::min(.05f, float(now - lastTick) / 1000.f);
    lastTick = now;
    DWORD activeProcess{};
    GetWindowThreadProcessId(GetForegroundWindow(), &activeProcess);
    if (activeProcess != GetCurrentProcessId()) return;

    const float turn = axis(VK_LEFT, VK_RIGHT);
    const float pitch = axis(VK_UP, VK_DOWN);
    if (turn || pitch) {
        rotation.x = std::clamp(rotation.x + pitch * elapsed * 70.f, -85.f, 85.f);
        rotation.z = std::remainder(rotation.z + turn * elapsed * 90.f, 360.f);
        game::CAM::SET_CAM_ROT(camera, rotation, rotationOrder, false);
    }
    const float forward = axis('W', 'S');
    const float right = axis('D', 'A');
    const float up = axis(VK_SPACE, VK_CONTROL);
    const float length = std::hypot(forward, right, up);
    if (length == 0.f) return;
    const float step = elapsed * (down(VK_SHIFT) ? 40.f : 10.f) / length;
    const float yaw = rotation.z * radiansPerDegree;
    const auto previous = position;
    position.x += step * (std::cos(yaw) * right - std::sin(yaw) * forward);
    position.y += step * (std::sin(yaw) * right + std::cos(yaw) * forward);
    position.z += step * up;
    game::CAM::SET_CAM_COORD(camera, position, false);
    game::STREAMING::SET_FOCUS_POS_AND_VEL(position, {});
    if (!moved && step > .05f) {
        const auto actual = game::CAM::GET_CAM_COORD(camera);
        if (std::hypot(actual.x - previous.x, actual.y - previous.y, actual.z - previous.z) > .05f) {
            moved = true;
            shvi::api()->log("6GTA admin: flight camera moved in the game world");
        }
    }
}

int AdminPanel::categoryCount() const {
    const auto& sections = browsedCatalog();
    return npcSection < 0 ? int(sections.size()) : int(sections[npcSection].groups.size());
}

float AdminPanel::browserRowY() const { return npcMenu ? catalogRowY : rowY; }

int AdminPanel::browserRows() const {
    return std::min(categoryRows, searchResults ? int(searchHits.size()) : categoryCount());
}

void AdminPanel::updateSearch() {
    searchHits.clear();
    const auto folded = foldSearch(searchQuery());
    std::vector<std::wstring_view> words;
    for (auto index = folded.find_first_not_of(L' '); index != std::wstring::npos;) {
        const auto end = folded.find(L' ', index);
        words.push_back(std::wstring_view(folded).substr(index, end - index));
        if (end == std::wstring::npos) break;
        index = folded.find_first_not_of(L' ', end);
    }
    if (!words.empty()) {
        const auto& sections = browsedCatalog();
        for (int i = 0; i < int(sections.size()); ++i) {
            const auto& section = sections[i];
            for (int j = 0; j < int(section.groups.size()); ++j) {
                const auto& group = section.groups[j];
                for (int k = 0; k < int(group.skins.size()); ++k) {
                    const auto& entry = group.skins[k];
                    const auto text = foldSearch(entry.label + " " + entry.aliases + " " + modelKey(entry.model) +
                                                 " " + section.label + " " + group.label);
                    if (std::all_of(words.begin(), words.end(), [&](auto word) { return text.find(word) != std::wstring::npos; })) {
                        searchHits.push_back({i, j, k});
                    }
                }
            }
        }
    }
    searchItem = std::clamp(searchItem, 0, std::max(0, int(searchHits.size()) - 1));
}

void AdminPanel::addCustomSections(std::vector<Section>& sections, const CatalogEdits& edits) {
    for (const auto& [key, value] : edits.definitions) {
        if (key.rfind("new-section:", 0) == 0) sections.push_back({key.substr(12), decodeLabel(value), {}});
    }
    for (const auto& [key, value] : edits.definitions) {
        if (key.rfind("new-group:", 0) != 0) continue;
        const auto separator = key.find(':', 10);
        if (separator == std::string::npos) continue;
        const auto parent = key.substr(separator + 1);
        const auto section = std::find_if(sections.begin(), sections.end(), [&](const Section& row) { return row.id == parent; });
        if (section != sections.end()) section->groups.push_back({key.substr(10, separator - 10), decodeLabel(value), {}});
    }
}

void AdminPanel::buildVehicleCatalog() {
    const auto* api = shvi::api();
    const bool russian = !api->native_exists(shvi_engine_hash("GET_CURRENT_LANGUAGE")) ||
        game::LOCALIZATION::GET_CURRENT_LANGUAGE() == 7;
    vehicleCatalog.clear();
    for (const auto& source : vehicleGroups) {
        if (vehicleCatalog.empty() || vehicleCatalog.back().id != source.section) {
            vehicleCatalog.push_back({source.section, source.sectionLabel, {}});
        }
        vehicleCatalog.back().groups.push_back({source.id, source.label, {}, source.water, source.distance});
    }
    addCustomSections(vehicleCatalog, vehicleEdits);
    std::unordered_map<std::string, Group*> groups;
    for (auto& section : vehicleCatalog)
        for (auto& group : section.groups) groups.emplace(group.id, &group);
    const auto& overrides = vehicleEdits.overrides;
    for (const auto& preset : vehiclePresets) {
        if (preset.appearance && !api->native_exists(shvi_engine_hash("_0x6641A3E95C5A9BCF")) &&
            !api->native_exists(shvi_engine_hash("_APPLY_VEHICLE_PRESET_BY_HASH"))) continue;
        const auto key = modelKey(preset.model);
        const auto* source = groups.at(preset.group);
        const auto move = overrides.find(key);
        const auto target = move == overrides.end() ? groups.end() : groups.find(move->second);
        const auto name = overrides.find("name:" + key);
        (target == groups.end() ? groups.at(preset.group) : target->second)->skins.push_back({
            name == overrides.end() ? (russian ? preset.russian : preset.english) : decodeLabel(name->second),
            preset.model, std::string(preset.name) + " " + preset.english + " " + preset.russian,
            source->water, source->distance, preset.baseModel, preset.appearance,
        });
    }
    for (auto& section : vehicleCatalog)
        for (auto& group : section.groups)
            std::stable_sort(group.skins.begin(), group.skins.end(), [](const auto& a, const auto& b) {
                return a.label < b.label;
            });
}
void AdminPanel::rebuildCatalog() {
    catalog.clear();
    for (const auto& source : npcSections) {
        Section section{source.id, source.label, {}};
        for (std::size_t group = 0; group < source.count; ++group) {
            const auto& entry = source.categories[group];
            section.groups.push_back({entry.id, entry.label, {}});
        }
        catalog.push_back(std::move(section));
    }
    addCustomSections(catalog, npcEdits);
    const auto& catalogOverrides = npcEdits.overrides;
    std::unordered_map<std::string, std::vector<Skin>*> groups;
    for (auto& section : catalog)
        for (auto& group : section.groups) groups.emplace(group.id, &group.skins);
    for (const auto& section : npcSections) {
        for (std::size_t group = 0; group < section.count; ++group) {
            const auto& source = section.categories[group];
            for (std::size_t i = 0; i < source.count; ++i) {
                const auto& skin = source.presets[i];
                const auto key = modelKey(skin.model);
                const auto override = catalogOverrides.find(key);
                const auto target = override == catalogOverrides.end() ? groups.end() : groups.find(override->second);
                const auto name = catalogOverrides.find("name:" + key);
                (target == groups.end() ? groups.at(source.id) : target->second)->push_back(
                    {name == catalogOverrides.end() ? skin.label : decodeLabel(name->second), skin.model, std::string(skin.name) + " " + skin.label});
            }
        }
    }
    if (!vehicleMenu && npcCategory >= 0) {
        const int count = int(catalog[npcSection].groups[npcCategory].skins.size());
        if (count) npcItem = std::min(npcItem, count - 1);
        else npcCategory = -1;
    }
}

void AdminPanel::updateNpcCatalog(SessionEvents& events) {
    bool refreshNpc = false, refreshVehicles = false;
    std::string created;
    for (const auto& [wireKey, value] : events.npcRows) {
        const bool vehicle = wireKey.rfind("vehicle:", 0) == 0;
        const auto key = vehicle ? wireKey.substr(8) : wireKey;
        auto& edits = vehicle ? vehicleEdits : npcEdits;
        auto& refresh = vehicle ? refreshVehicles : refreshNpc;
        if (key.rfind("new-", 0) == 0) {
            const auto prior = std::find_if(edits.definitions.begin(), edits.definitions.end(),
                [&](const auto& row) { return row.first == key; });
            if (prior == edits.definitions.end()) edits.definitions.emplace_back(key, value);
            if (savingCreation && vehicle == savingVehicles && vehicle == vehicleMenu) created = key;
            refresh = true;
            continue;
        }
        if (value == "all") edits.overrides.erase(key);
        else edits.overrides[key] = value;
        refresh |= (key.size() == 16 && key.find(':') == std::string::npos) || key.rfind("name:", 0) == 0;
    }
    events.npcRows.clear();
    if (!catalogReady && events.npcReady) shvi::api()->log("6GTA admin: server NPC catalog synchronized");
    catalogReady = events.npcReady;
    const auto selected = vehicleMenu ? selectedVehicle().key : selectedSkin();
    if (refreshNpc) rebuildCatalog();
    if (refreshVehicles) buildVehicleCatalog();
    const auto& sections = browsedCatalog();
    if (vehicleMenu ? refreshVehicles : refreshNpc) {
        if (selected) {
            for (int i = 0; i < int(sections.size()); ++i) {
                for (int j = 0; j < int(sections[i].groups.size()); ++j) {
                    const auto& entries = sections[i].groups[j].skins;
                    const auto match = std::find_if(entries.begin(), entries.end(), [selected](const auto& entry) {
                        return entry.model == selected;
                    });
                    if (match == entries.end()) continue;
                    npcSection = sectionItem = i;
                    npcCategory = categoryItem = j;
                    npcItem = int(match - entries.begin());
                    break;
                }
            }
        }
        if (searchResults || openedSearchResult) updateSearch();
    }
    if (!created.empty()) {
        const bool section = created.rfind("new-section:", 0) == 0;
        const auto separator = section ? std::string::npos : created.find(':', 10);
        const auto id = section ? created.substr(12) : created.substr(10, separator - 10);
        if (section) {
            for (int i = 0; i < int(sections.size()); ++i) {
                if (sections[i].id != id) continue;
                targetSection = i;
                targetGroup = -1;
                break;
            }
        } else if (targetSection >= 0) {
            const auto& groups = sections[targetSection].groups;
            for (int i = 0; i < int(groups.size()); ++i)
                if (groups[i].id == id) { targetGroup = i; break; }
        }
    }
    if (events.npcSaved) {
        catalogSaving = false;
        catalogFeedback = events.npcSaved > 0 ? "Сохранено на сервере" :
            savingCreation ? "Название отклонено или уже существует" : "Сервер не подтвердил сохранение";
        savingCreation = false;
        events.npcSaved = 0;
    }
}

bool AdminPanel::editCatalog(LocalBridge& bridge, const std::string& key, const std::string& value) {
    if (!catalogReady || catalogSaving || (vehicleMenu && !canEditVehicles)) return false;
    savingVehicles = vehicleMenu;
    catalogSaving = bridge.editNpc(vehicleMenu ? "vehicle:" + key : key, value);
    catalogFeedback = catalogSaving ? "Сохранение…" : "Нет соединения с сервером";
    return catalogSaving;
}

void AdminPanel::openWorldPage(WorldPage page) {
    worldMenu = true;
    worldPage = page;
    worldItem = 0;
    worldOptions.clear();
    if (page == WorldPage::groups) {
        for (unsigned i = 0; i < std::size(worldConfig::weatherGroups); ++i) {
            worldOptions.push_back({worldConfig::weatherGroups[i], i});
        }
        worldItem = weatherGroup;
    } else if (page == WorldPage::weather) {
        const auto count = extendedWorld ? std::size(worldConfig::weather) : 4;
        for (unsigned i = 0; i < count; ++i) {
            const auto& preset = worldConfig::weather[i];
            if (extendedWorld && preset.group != unsigned(weatherGroup)) continue;
            if (worldState.weather == i + 1) worldItem = int(worldOptions.size());
            worldOptions.push_back({preset.label, i + 1});
        }
    } else {
        const auto count = extendedWorld ? std::size(worldConfig::timeHours) : 2;
        for (unsigned hour = 0; hour < 24; ++hour) {
            for (unsigned i = 0; i < count; ++i) {
                if (worldConfig::timeHours[i] != hour) continue;
                char label[32]{};
                std::snprintf(label, sizeof(label), "%02u:00%s", hour,
                    hour == 0 ? " · Полночь" : hour == 12 ? " · Полдень" : "");
                if (worldState.time == i + 1) worldItem = int(worldOptions.size());
                worldOptions.push_back({label, i + 1});
            }
        }
    }
}

float AdminPanel::footerY() const {
    const int rowCount = camera ? 2 : worldMenu ? std::min(categoryRows, int(worldOptions.size())) :
                         npcMenu ? std::max(1, browserRows()) : int(menu.size());
    const bool showFeedback = (npcMenu && skinFeedback) || (!worldMenu && !npcMenu && !camera && spawnFeedback);
    return (camera ? .325f : browserRowY() + rowCount * rowStep) + (showFeedback ? .029f : .008f);
}

void AdminPanel::goBack() {
    if (camera || wantsFlight) {
        wantsFlight = false;
        stopFlight();
    } else if (worldMenu) {
        if (extendedWorld && worldPage == WorldPage::weather) openWorldPage(WorldPage::groups);
        else worldMenu = false;
    } else if (npcMenu && openedSearchResult) {
        openedSearchResult = false;
        searchResults = true;
        npcSection = npcCategory = -1;
        editorState = EditorState::idle;
        nameFocused = false;
        skinFeedback = nullptr;
    } else if (npcMenu && searchResults) {
        searchResults = searchFocused = false;
        nameFocused = false;
        npcSection = npcCategory = -1;
        categoryItem = 0;
        skinFeedback = nullptr;
    } else if (npcMenu && npcCategory >= 0) {
        npcCategory = -1;
        editorState = EditorState::idle;
        nameFocused = false;
        skinFeedback = nullptr;
    } else if (npcMenu && npcSection >= 0) {
        npcSection = -1;
        categoryItem = sectionItem;
        skinFeedback = nullptr;
    } else if (npcMenu) {
        npcMenu = vehicleMenu = false;
        skinFeedback = nullptr;
    } else {
        close();
    }
}

void AdminPanel::draw() const {
    drawing::EngineBackend backend;
    ui::Style sizing;
    const auto window = GetForegroundWindow();
    RECT bounds{};
    POINT cursor{};
    float px = -1.f, py = -1.f;
    if (GetClientRect(window, &bounds) && bounds.right && bounds.bottom) {
        sizing.aspect = float(bounds.right) / bounds.bottom;
        if (GetCursorPos(&cursor) && ScreenToClient(window, &cursor)) {
            px = float(cursor.x) / bounds.right;
            py = float(cursor.y) / bounds.bottom;
        }
    }
    const auto footer = footerY();
    const auto back = backButton(footer);
    const auto* statusText = npcMenu ? skinFeedback :
        !worldMenu && !camera ? spawnFeedback : nullptr;
    const auto panelHeight = back.y + back.h + .012f - menuY;
    surface(backend, {menuX, menuY, menuWidth, panelHeight}, .012f, ink);
    rectangle(backend, menuX + .019f, .188f, menuWidth - .038f, .001f, lineColor);
    const auto& sections = browsedCatalog();
    const auto& catalogOverrides = browsedEdits().overrides;
    const char* heading = npcMenu ? (npcSection < 0 || searchResults ? (vehicleMenu ? "Спавн транспорта" : "Выбор персонажа") :
                                                    sections[npcSection].label.c_str()) :
                          worldMenu ? (worldPage == WorldPage::time ? "Время" :
                              worldPage == WorldPage::weather && extendedWorld ?
                                  worldConfig::weatherGroups[weatherGroup] : "Погода") : "Админ-панель";
    label(backend, heading, .146f, .50f, true,
          menuX + .019f, ui::Align::Left, pale);
    if (playerPosition) {
        char coordinates[96]{};
        const auto& at = *playerPosition;
        std::snprintf(coordinates, sizeof(coordinates), "X %.2f   Y %.2f   Z %.2f", at.x, at.y, at.z);
        label(backend, coordinates, .172f, .24f, false, menuX + .019f, ui::Align::Left, muted);
    }
    const auto menuRow = [&](const char* name, int row, float step, bool selected) {
        const Box box{menuX + .011f, browserRowY() + step * row, menuWidth - .022f, step - .005f};
        const bool hover = box.contains(px, py);
        if (selected || hover) {
            surface(backend, box, .008f, selected ? ui::Color{68, 43, 80, 255} : cardFill,
                    selected ? ui::Color{255, 195, 220, 100} : lineColor);
        }
        const auto text = ui::FitText(name, box.w - .021f, .33f, selected ? ui::font::Bold : ui::font::Regular, sizing);
        label(backend, text.c_str(), box.y + .008f, .33f, selected, box.x + .010f, ui::Align::Left,
              selected ? accent : pale);
    };
    if (camera) {
        label(backend, "Свободный полёт · Вкл", .224f, .35f, true);
        label(backend, "WASD · Space/Ctrl · Shift · Стрелки", .286f, .29f, false);
    } else if (npcMenu) {
        surface(backend, searchBox, .008f, cardFill,
                searchFocused || searchBox.contains(px, py) ? accent : lineColor);
        const char* placeholder = vehicleMenu ? "Поиск по транспорту" : "Поиск по скинам";
        const auto queryText = searchQuery().empty() && !searchFocused ? std::string(placeholder) :
            searchQuery() + (searchFocused ? " │" : "");
        const auto query = ui::FitText(queryText.c_str(), searchBox.w - .044f, .29f, ui::font::Regular, sizing);
        label(backend, query.c_str(), searchBox.y + .008f, .29f, false, searchBox.x + .010f,
              ui::Align::Left, searchQuery().empty() && !searchFocused ? muted : pale);
        if (searchResults || !searchQuery().empty()) {
            label(backend, "×", searchBox.y + .004f, .40f, true, clearSearchBox.center(),
                  ui::Align::Center, clearSearchBox.contains(px, py) ? pale : accent);
        }
        if (searchResults) {
            const int first = categoryStart(searchItem);
            for (int i = first; i < std::min(first + categoryRows, int(searchHits.size())); ++i) {
                const auto hit = searchHits[i];
                const auto& group = sections[hit.section].groups[hit.group];
                const auto name = group.skins[hit.model].label + " · " + group.label;
                menuRow(name.c_str(), i - first, rowStep, i == searchItem);
            }
            if (searchHits.empty()) {
                label(backend, searchQuery().empty() ? "Введите название или код модели" : "Ничего не найдено",
                      catalogRowY + .008f, .29f, false, searchBox.x + .010f, ui::Align::Left, muted);
            }
        } else {
            const int first = categoryStart(categoryItem);
            for (int i = first; i < std::min(first + categoryRows, categoryCount()); ++i) {
                const auto& root = sections[npcSection < 0 ? i : npcSection];
                const bool hidden = (catalogOverrides.count("section:" + root.id) ||
                    (npcSection >= 0 && catalogOverrides.count("group:" + root.groups[i].id)));
                const auto name = (npcSection < 0 ? root.label : root.groups[i].label) +
                    (hidden ? " · Только админ" : "");
                menuRow(name.c_str(), i - first, rowStep, i == categoryItem);
            }
            if (npcCategory >= 0) {
                const auto& group = sections[npcSection].groups[npcCategory];
                const auto& presets = group.skins;
                const int count = int(presets.size());
                const int firstCard = stripStart(npcItem, count);
                const SkinStrip layout(count);
                surface(backend, layout.frame, .012f, ink);
                const auto status = std::to_string(npcItem + 1) + " / " + std::to_string(count);
                const auto title = vehicleMenu ? group.label + " · " + presets[npcItem].label : group.label;
                label(backend, title.c_str(), .782f, .32f, true, layout.left, ui::Align::Left, accent);
                label(backend, status.c_str(), .783f, .30f, false, layout.left + layout.width, ui::Align::Right, muted);
                const auto arrow = [&](const Box& box, const char* symbol, bool enabled) {
                    const bool hover = enabled && box.contains(px, py);
                    surface(backend, box, .009f, hover ? ui::Color{69, 43, 81, 255} : cardFill,
                            hover ? accent : lineColor);
                    label(backend, symbol, box.y + .011f, .50f, true, box.center(), ui::Align::Center,
                          enabled ? accent : ui::Color{127, 111, 134, 255});
                };
                arrow(layout.previous, "‹", npcItem > 0);
                arrow(layout.next, "›", npcItem + 1 < count);
                for (int i = firstCard; i < firstCard + layout.slots; ++i) {
                    const auto box = layout.card(i - firstCard);
                    const bool selected = i == npcItem;
                    const bool hover = box.contains(px, py);
                    surface(backend, box, .009f,
                            selected ? ui::Color{80, 47, 86, 255} : hover ? ui::Color{62, 42, 75, 255} : cardFill,
                            selected ? accent : lineColor);
                    const auto name = ui::FitText(presets[i].label.c_str(), box.w - .014f, .32f,
                                                  selected ? ui::font::Bold : ui::font::Regular, sizing);
                    label(backend, name.c_str(), box.y + .016f, .32f, selected, box.center(),
                          ui::Align::Center, selected ? accent : pale);
                }
                const bool hover = layout.apply.contains(px, py);
                surface(backend, layout.apply, .011f,
                        hover ? ui::Color{255, 212, 177, 255} : ui::Color{255, 174, 202, 255}, {0, 0, 0, 0});
                label(backend, vehicleMenu ? "Заспавнить" : "Применить", layout.apply.y + .011f, .33f, true, layout.apply.center(),
                      ui::Align::Center, {36, 20, 42, 255});
                if (!vehicleMenu) drawOutfits(px, py);
                drawCatalogEditor(px, py, sizing.aspect);
            }
        }
    } else if (worldMenu) {
        const int first = categoryStart(worldItem);
        for (int i = first; i < std::min(first + categoryRows, int(worldOptions.size())); ++i) {
            const auto& option = worldOptions[i];
            const bool active = worldPage == WorldPage::weather ? worldState.weather == option.value :
                                worldPage == WorldPage::time && worldState.time == option.value;
            const auto row = option.label + (active ? "  ✓" : "");
            menuRow(row.c_str(), i - first, rowStep, i == worldItem);
        }
    } else {
        for (int i = 0; i < int(menu.size()); ++i) {
            const auto& row = menu[i];
            menuRow(row.label.c_str(), i, rowStep, i == item);
            if (row.entry == Entry::damage || row.entry == Entry::wanted || row.entry == Entry::stamina ||
                row.entry == Entry::objectIds) {
                const bool on = row.entry == Entry::damage ? noDamage : row.entry == Entry::wanted ? noWanted :
                    row.entry == Entry::stamina ? stamina : objectIds;
                const Box track{menuX + menuWidth - .051f, rowY + i * rowStep + .010f, .030f, .017f};
                const float knob = .012f / sizing.aspect;
                surface(backend, track, .008f, on ? ui::Color{117, 65, 103, 255} : cardFill, lineColor);
                surface(backend, {track.x + (on ? track.w - knob - .002f : .002f),
                        track.y + .0025f, knob, .012f}, .006f, on ? accent : muted);
            }
        }
    }
    if (statusText) label(backend, statusText,
                            footer - .025f, .25f, false, menuX + .020f, ui::Align::Left, accent);
    const char* controls = searchResults ? "↑ / ↓   Выбрать   ·   Enter   Открыть" : npcMenu && npcCategory >= 0 ?
        (vehicleMenu ? "← / →   Выбрать   ·   ↑   Назад   ·   Enter   Заспавнить"
                     : "← / →   Примерить   ·   ↑   Назад   ·   Enter   Применить")
        : "↑ / ↓   Выбрать   ·   →   Открыть   ·   F3   Закрыть";
    label(backend, camera ? "Enter   Выключить   ·   F3   Закрыть" : controls,
          footer, .24f, false, menuX + .020f, ui::Align::Left, muted);
    surface(backend, back, .008f, back.contains(px, py) ? ui::Color{68, 43, 80, 255} : cardFill);
    label(backend, "‹   Назад", back.y + .007f, .29f, true, back.x + .010f, ui::Align::Left, accent);
}

void AdminPanel::drawOutfits(float px, float py) const {
    const auto* outfits = outfitsFor(selectedSkin());
    if (!outfits) return;
    drawing::EngineBackend backend;
    surface(backend, outfitsFrame, .012f, ink);
    label(backend, "Внешность", .145f, .39f, true, .605f);
    const int selected = outfitModel == selectedSkin() ? outfitItem : 0;
    const auto text = selected ? "Вариант " + std::to_string(selected) + " / " + std::to_string(outfits->count)
        : "По умолчанию";
    label(backend, text.c_str(), .187f, .29f, false, .6595f, ui::Align::Center, accent);
    for (const auto& [box, symbol, enabled] : {std::tuple{previousOutfit, "‹", selected > 0},
            std::tuple{nextOutfit, "›", selected < int(outfits->count)}}) {
        surface(backend, box, .008f, enabled && box.contains(px, py) ? ui::Color{68, 43, 80, 255} : cardFill);
        label(backend, symbol, box.y + .006f, .42f, true, box.center(), ui::Align::Center, enabled ? accent : muted);
    }
}

bool AdminPanel::updateOutfits(float x, float y, bool click, int wheel) {
    const auto model = selectedSkin();
    if (model != outfitModel) {
        outfitItem = 0;
        outfitModel = model;
    }
    const auto* outfits = outfitsFor(model);
    if (!outfits || !outfitsFrame.contains(x, y) || (!click && !wheel)) return false;
    const int step = wheel + (click && nextOutfit.contains(x, y) ? 1 : 0)
        - (click && previousOutfit.contains(x, y) ? 1 : 0);
    outfitItem = std::clamp(outfitItem + step, 0, int(outfits->count));
    return true;
}

void AdminPanel::drawCatalogEditor(float px, float py, float aspect) const {
    drawing::EngineBackend backend;
    ui::Style sizing;
    sizing.aspect = aspect;
    const auto& catalog = browsedCatalog();
    const auto& catalogOverrides = browsedEdits().overrides;
    const bool ready = catalogReady && !catalogSaving && (!vehicleMenu || canEditVehicles);
    const bool creationAllowed = vehicleMenu ? canEditVehicles : canCreate;
    const bool renameAllowed = vehicleMenu ? canEditVehicles : canRename;
    const auto button = [&](const Box& box, const std::string& value, bool enabled = true, bool primary = false) {
        const auto color = enabled && primary ? accent : enabled && box.contains(px, py)
            ? ui::Color{68, 43, 80, 255} : cardFill;
        surface(backend, box, .008f, color);
        const auto clipped = ui::FitText(value.c_str(), box.w - .020f, .29f, ui::font::Bold, sizing);
        label(backend, clipped.c_str(), box.y + .008f, .29f, true, box.x + .010f, ui::Align::Left,
              enabled && primary ? ink : enabled ? pale : muted);
    };
    surface(backend, editorFrame, .012f, ink);
    label(backend, vehicleMenu ? "Разметка транспорта" : "Перенос скина", .146f, .46f, true, .755f);
    const auto& skin = catalog[npcSection].groups[npcCategory].skins[npcItem];
    const auto skinLabel = ui::FitText(skin.label.c_str(), .179f, .28f, ui::font::Regular, sizing);
    label(backend, skinLabel.c_str(), .180f, .28f, false, .755f, ui::Align::Left, accent);
    const auto* section = targetSection >= 0 ? &catalog[targetSection] : nullptr;
    const auto* group = section && targetGroup >= 0 ? &section->groups[targetGroup] : nullptr;
    label(backend, "Категория", .201f, .24f, false, .755f, ui::Align::Left, muted);
    label(backend, "Подкатегория", .260f, .24f, false, .755f, ui::Align::Left, muted);
    button(editorCategory, section ? section->label + "  ›" : "Выбрать категорию  ›", ready);
    button(editorGroup, group ? group->label + "  ›" : "Выбрать подкатегорию  ›", ready && section);
    if (editorState == EditorState::sections || editorState == EditorState::groups) {
        const bool roots = editorState == EditorState::sections;
        const int count = roots ? int(catalog.size()) : int(section->groups.size());
        for (int i = editorOffset; i < std::min(count, editorOffset + editorRows); ++i) {
            button(editorOption(i - editorOffset), roots ? catalog[i].label : section->groups[i].label);
        }
        if (count > editorRows) {
            button({.748f, .515f, .091f, .032f}, "↑  Выше", editorOffset > 0);
            button({.846f, .515f, .091f, .032f}, "↓  Ниже", editorOffset + editorRows < count);
        }
        if (!count) label(backend, "В этой категории пока пусто", .35f, .29f, false, .755f);
        button({.748f, .557f, .189f, .032f}, "‹  Назад");
        return;
    }
    const bool rename = editorState == EditorState::renameSkin;
    if (rename || editorState == EditorState::newSection || editorState == EditorState::newGroup) {
        label(backend, rename ? (vehicleMenu ? "Название транспорта" : "Имя скина") :
              editorState == EditorState::newSection ? "Название категории" : "Название подкатегории",
              .346f, .29f, true, .755f);
        button(editorName, enteredName() + "  │");
        button(editorCancel, "‹  Назад");
        button(editorMove, rename ? "Сохранить имя" : "Создать", ready, true);
        if (catalogFeedback) label(backend, catalogFeedback, .624f, .23f, false, .755f, ui::Align::Left, accent);
        return;
    }
    button(editorNewSection, "+  Категория", ready && creationAllowed);
    button(editorNewGroup, "+  Подкатегория", ready && creationAllowed && section);
    const bool hiddenSection = section && catalogOverrides.count("section:" + section->id);
    const bool hiddenGroup = group && catalogOverrides.count("group:" + group->id);
    button(editorHideSection, hiddenSection ? "Открыть категорию" : "Скрыть категорию", ready && section);
    button(editorHideGroup, hiddenGroup ? "Открыть подкатегорию" : "Скрыть подкатегорию", ready && group);
    button(editorRename, "Переименовать", ready && renameAllowed);
    button(editorMove, "Перенести", ready && group, true);
    const char* status = vehicleMenu && !canEditVehicles ? "Обнови лаунчер для разметки" :
        catalogFeedback ? catalogFeedback : !catalogSupported && !vehicleMenu
        ? "Перезапусти лаунчер для загрузки каталога" : !catalogReady ? "Загрузка каталога с сервера…" : nullptr;
    if (status) {
        const auto message = ui::FitText(status, .179f, .24f, ui::font::Regular, sizing);
        label(backend, message.c_str(), .624f, .24f, false, .755f, ui::Align::Left, accent);
    }
}

bool AdminPanel::updateCatalogEditor(LocalBridge& bridge, float x, float y, bool click, int wheel) {
    const auto& catalog = browsedCatalog();
    const auto& catalogOverrides = browsedEdits().overrides;
    const auto selected = vehicleMenu ? selectedVehicle().key : selectedSkin();
    const bool creationAllowed = vehicleMenu ? canEditVehicles : canCreate;
    const bool renameAllowed = vehicleMenu ? canEditVehicles : canRename;
    const bool inside = editorFrame.contains(x, y);
    const bool rename = editorState == EditorState::renameSkin;
    const bool form = rename || editorState == EditorState::newSection || editorState == EditorState::newGroup;
    if (form) {
        const bool cancel = nameCancelled.exchange(false) || (click && editorCancel.contains(x, y));
        const bool submit = nameSubmitted.exchange(false) || (click && editorMove.contains(x, y));
        if (cancel) {
            nameFocused = false;
            editorState = EditorState::idle;
        } else if (submit && catalogReady && !catalogSaving) {
            const auto draft = enteredName();
            const auto first = draft.find_first_not_of(' ');
            if (first != std::string::npos) {
                const auto name = draft.substr(first, draft.find_last_not_of(' ') - first + 1);
                if (name.size() > 80) {
                    catalogFeedback = "Слишком длинное имя";
                    return true;
                }
                const bool child = editorState == EditorState::newGroup;
                savingVehicles = vehicleMenu;
                catalogSaving = rename
                    ? bridge.editNpc(std::string(vehicleMenu ? "vehicle:name:" : "name:") + modelKey(selected), labelHex(name))
                    : bridge.createNpc(child ? catalog[targetSection].id : "", labelHex(name), vehicleMenu);
                savingCreation = catalogSaving && !rename;
                if (catalogSaving) {
                    editorState = EditorState::idle;
                    nameFocused = false;
                    catalogFeedback = "Сохранение…";
                }
            } else catalogFeedback = "Введите имя";
        }
        return true;
    }
    if (!inside || (!click && !wheel)) return false;
    if (!catalogReady || catalogSaving || (vehicleMenu && !canEditVehicles)) return true;
    const auto openList = [&](EditorState state) {
        editorState = editorState == state ? EditorState::idle : state;
        editorOffset = 0;
    };
    if (click && editorCategory.contains(x, y)) openList(EditorState::sections);
    else if (click && editorGroup.contains(x, y) && targetSection >= 0) openList(EditorState::groups);
    else if (editorState == EditorState::sections || editorState == EditorState::groups) {
        const bool sections = editorState == EditorState::sections;
        const int count = sections ? int(catalog.size()) : int(catalog[targetSection].groups.size());
        const Box up{.748f, .515f, .091f, .032f}, downButton{.846f, .515f, .091f, .032f};
        const int move = wheel + (click && downButton.contains(x, y) ? 1 : 0) - (click && up.contains(x, y) ? 1 : 0);
        editorOffset = std::clamp(editorOffset + move, 0, std::max(0, count - editorRows));
        if (click && Box{.748f, .557f, .189f, .032f}.contains(x, y)) editorState = EditorState::idle;
        if (click) for (int i = editorOffset; i < std::min(count, editorOffset + editorRows); ++i) {
            if (!editorOption(i - editorOffset).contains(x, y)) continue;
            if (sections) { if (i != targetSection) targetGroup = -1; targetSection = i; }
            else targetGroup = i;
            editorState = EditorState::idle;
            break;
        }
    } else if (click) {
        const bool child = editorNewGroup.contains(x, y);
        if (renameAllowed && editorRename.contains(x, y)) {
            catalogFeedback = nullptr;
            editorState = EditorState::renameSkin;
            focusName(catalog[npcSection].groups[npcCategory].skins[npcItem].label);
        } else if (creationAllowed && (editorNewSection.contains(x, y) || (child && targetSection >= 0))) {
            catalogFeedback = nullptr;
            editorState = child ? EditorState::newGroup : EditorState::newSection;
            focusName();
        } else if (targetSection >= 0) {
            const auto& section = catalog[targetSection];
            const auto* group = targetGroup >= 0 ? &section.groups[targetGroup] : nullptr;
            if (editorMove.contains(x, y) && group) editCatalog(bridge, modelKey(selected), group->id);
            else if (editorHideSection.contains(x, y) || (group && editorHideGroup.contains(x, y))) {
                const auto key = editorHideSection.contains(x, y) ? "section:" + section.id : "group:" + group->id;
                editCatalog(bridge, key, catalogOverrides.count(key) ? "all" : "admin");
            }
        }
    }
    return true;
}

AdminPanel::Action AdminPanel::update(LocalBridge& bridge) {
    auto action = Action::none;
    if (!hasItems()) return action;
    if (panelPressed.exchange(false)) {
        if (visible) close();
        else {
            visible = true;
            panelVisible.store(true);
            shvi::api()->log("6GTA admin: in-game panel opened");
        }
    }
    const auto direction = menuMove.exchange(0);
    const auto wheel = wheelMove.exchange(0);
    auto click = pointerClick.exchange(0);
    const int count = int(menu.size());
    bool enter = enterPressed.exchange(false);
    const bool left = backPressed.exchange(false);
    bool select = selectPressed.exchange(false);
    const float clickX = float(click >> 16) / 65535.f;
    const float clickY = float(click & 65535) / 65535.f;
    if (visible && npcMenu && searchFocused) {
        const auto text = enteredName();
        if (text != searchQuery()) {
            searchQuery() = text;
            searchItem = 0;
            updateSearch();
        }
        enter = nameSubmitted.exchange(false) || enter;
        if (enter || click || nameCancelled.exchange(false)) {
            searchFocused = false;
            nameFocused = false;
        }
    }
    if (visible && npcMenu && click && searchBox.contains(clickX, clickY)) {
        if (clearSearchBox.contains(clickX, clickY) && (searchResults || !searchQuery().empty())) {
            searchQuery().clear();
            searchHits.clear();
            searchResults = openedSearchResult = searchFocused = false;
            nameFocused = false;
            npcSection = npcCategory = -1;
            categoryItem = 0;
        } else {
            searchResults = searchFocused = true;
            openedSearchResult = false;
            npcSection = npcCategory = -1;
            editorState = EditorState::idle;
            skinFeedback = nullptr;
            focusName(searchQuery());
            {
                std::scoped_lock lock(nameLock);
                replaceNameDraft = false;
            }
            updateSearch();
        }
        drawing::DisableMenuControls();
        draw();
        return action;
    }
    if (visible && npcMenu && searchResults) {
        const int count = int(searchHits.size());
        if (!searchFocused) searchItem = std::clamp(searchItem + direction + wheel, 0, std::max(0, count - 1));
        if ((click && backButton(footerY()).contains(clickX, clickY)) || left) {
            goBack();
        } else {
            if (click && clickX >= searchBox.x && clickX < searchBox.x + searchBox.w && clickY >= catalogRowY) {
                const int row = int((clickY - catalogRowY) / rowStep);
                if (row < categoryRows && categoryStart(searchItem) + row < count) {
                    searchItem = categoryStart(searchItem) + row;
                    select = true;
                }
            }
            if ((select || enter) && count) {
                const auto hit = searchHits[searchItem];
                npcSection = sectionItem = targetSection = hit.section;
                npcCategory = categoryItem = targetGroup = hit.group;
                npcItem = hit.model;
                editorState = EditorState::idle;
                skinFeedback = nullptr;
                searchResults = searchFocused = false;
                openedSearchResult = true;
                nameFocused = false;
            }
        }
        drawing::DisableMenuControls();
        draw();
        return action;
    }
    if (visible && npcMenu && npcCategory >= 0) {
        POINT cursor{};
        RECT area{};
        const auto window = GetForegroundWindow();
        const bool cursorValid = GetCursorPos(&cursor) && ScreenToClient(window, &cursor) &&
            GetClientRect(window, &area) && area.right > 0 && area.bottom > 0;
        const float x = click ? clickX : cursorValid ? float(cursor.x) / area.right : -1.f;
        const float y = click ? clickY : cursorValid ? float(cursor.y) / area.bottom : -1.f;
        if (updateCatalogEditor(bridge, x, y, click != 0, wheel) ||
            (!vehicleMenu && updateOutfits(x, y, click != 0, wheel))) {
            drawing::DisableMenuControls();
            draw();
            return action;
        }
    }
    const bool back = visible && ((click && backButton(footerY()).contains(clickX, clickY)) ||
                                 (left && npcCategory < 0));
    if (back) {
        goBack();
        enter = select = false;
        click = 0;
    }
    if (visible && !camera && !wantsFlight && !back) {
        if (worldMenu) {
            worldItem = std::clamp(worldItem + direction + wheel, 0, std::max(0, int(worldOptions.size()) - 1));
            select = select || enter;
        }
        else if (npcMenu && npcCategory >= 0) {
            const int npcCount = int(browsedCatalog()[npcSection].groups[npcCategory].skins.size());
            if (direction < 0) {
                goBack();
                select = false;
            } else {
                npcItem = std::clamp(npcItem + (select ? 1 : 0) - (left ? 1 : 0) + wheel, 0, npcCount - 1);
                select = enter;
            }
        } else if (npcMenu) {
            categoryItem = std::clamp(categoryItem + direction + wheel, 0, std::max(0, categoryCount() - 1));
            select = select || enter;
        }
        else item = (item + direction + count) % count;
        if (click) {
            const float x = clickX;
            const float y = clickY;
            if (npcMenu && npcCategory >= 0 && y >= .771f) {
                const int n = int(browsedCatalog()[npcSection].groups[npcCategory].skins.size());
                const SkinStrip layout(n);
                if (layout.apply.contains(x, y)) select = true;
                else if (layout.previous.contains(x, y)) npcItem = std::max(0, npcItem - 1);
                else if (layout.next.contains(x, y)) npcItem = std::min(n - 1, npcItem + 1);
                else {
                    for (int i = 0; i < layout.slots; ++i) {
                        if (!layout.card(i).contains(x, y)) continue;
                        npcItem = stripStart(npcItem, n) + i;
                        break;
                    }
                }
            } else if (x >= menuX + .011f && x < menuX + menuWidth - .011f && y >= browserRowY()) {
                const int row = int((y - browserRowY()) / rowStep);
                if (worldMenu && row < categoryRows && categoryStart(worldItem) + row < int(worldOptions.size())) {
                    worldItem = categoryStart(worldItem) + row;
                    select = true;
                }
                else if (npcMenu && row < categoryRows && categoryStart(categoryItem) + row < categoryCount()) {
                    categoryItem = categoryStart(categoryItem) + row;
                    npcCategory = -1;
                    select = true;
                } else if (!worldMenu && !npcMenu && row < count) { item = row; select = true; }
            }
        }
    }
    if (visible && (camera || wantsFlight)) {
        if (enter) wantsFlight = false;
    } else if (select && visible) {
        if (npcMenu) {
            if (npcSection < 0) {
                sectionItem = categoryItem;
                npcSection = sectionItem;
                categoryItem = 0;
                skinFeedback = nullptr;
            } else if (npcCategory < 0 && categoryCount()) {
                if (!browsedCatalog()[npcSection].groups[categoryItem].skins.empty()) {
                    npcCategory = categoryItem;
                    npcItem = 0;
                    skinFeedback = nullptr;
                    targetSection = npcSection;
                    targetGroup = npcCategory;
                    editorState = EditorState::idle;
                } else {
                    skinFeedback = "Подтверждённых моделей пока нет";
                }
            } else if (npcCategory >= 0) {
                action = vehicleMenu ? Action::spawnVehicle : Action::applySkin;
            }
        } else if (worldMenu) {
            if (!worldOptions.empty()) {
                const auto value = worldOptions[worldItem].value;
                if (worldPage == WorldPage::groups) {
                    weatherGroup = int(value);
                    openWorldPage(WorldPage::weather);
                } else {
                    bridge.setWorld(worldPage == WorldPage::time ? 1 : 0, value);
                }
            }
        } else {
            switch (menu[item].entry) {
            case Entry::flight: wantsFlight = true; break;
            case Entry::addBot: action = Action::addBot; break;
            case Entry::removeBots: action = Action::removeBots; break;
            case Entry::helicopter: action = Action::addHelicopter; break;
            case Entry::mapTeleport: action = Action::mapTeleport; break;
            case Entry::damage: noDamage = !noDamage; break;
            case Entry::wanted: noWanted = !noWanted; break;
            case Entry::stamina: stamina = !stamina; break;
            case Entry::objectIds: objectIds = !objectIds; break;
            case Entry::weather: openWorldPage(extendedWorld ? WorldPage::groups : WorldPage::weather); break;
            case Entry::time: openWorldPage(WorldPage::time); break;
            case Entry::skins:
            case Entry::vehicles:
                npcMenu = true;
                vehicleMenu = menu[item].entry == Entry::vehicles;
                searchResults = searchFocused = openedSearchResult = false;
                searchItem = 0;
                if (vehicleMenu && vehicleCatalog.empty()) buildVehicleCatalog();
                npcSection = npcCategory = -1;
                categoryItem = 0;
                npcItem = 0;
                skinFeedback = nullptr;
                catalogFeedback = nullptr;
                break;
            }
        }
    }
    if (wantsFlight && !camera) startFlight();
    if (!wantsFlight && camera) stopFlight();
    if (visible || camera) drawing::DisableMenuControls();
    if (camera && wantsFlight) moveCamera();
    if (visible) draw();
    return action;
}

std::uint64_t AdminPanel::selectedSkin() const {
    if (!visible || !npcMenu || vehicleMenu || npcSection < 0 || npcCategory < 0) return 0;
    const auto& group = catalog[npcSection].groups[npcCategory].skins;
    return npcItem < int(group.size()) ? group[npcItem].model : 0;
}

AdminPanel::VehicleSelection AdminPanel::selectedVehicle() const {
    if (!visible || !npcMenu || !vehicleMenu || npcSection < 0 || npcCategory < 0) return {};
    const auto& group = vehicleCatalog[npcSection].groups[npcCategory];
    const auto& model = group.skins[npcItem];
    return {model.baseModel ? model.baseModel : model.model, model.water, model.distance, model.model, model.appearance};
}

std::uint32_t AdminPanel::selectedOutfit() const {
    const auto model = selectedSkin();
    if (!outfitItem || model != outfitModel) return 0;
    const auto* outfits = outfitsFor(model);
    return outfits && outfitItem <= int(outfits->count) ? outfits->ids[outfitItem - 1] : 0;
}

bool AdminPanel::close() {
    visible = false;
    panelVisible.store(false);
    worldMenu = npcMenu = vehicleMenu = false;
    searchResults = searchFocused = openedSearchResult = false;
    npcSection = npcCategory = -1;
    editorState = EditorState::idle;
    nameFocused = false;
    wantsFlight = false;
    updatePortrait({});
    return !portraitCamera && stopFlight();
}
}
