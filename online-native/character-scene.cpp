#include <algorithm>
#include <atomic>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include "owner-tick.hpp"
#include "build-profile.hpp"
#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <shvi/natives_full.hpp>
#include <shvi/vi_ui.hpp>

#include "local-bridge.hpp"
#include "remote-players.hpp"
#include "world-objects.hpp"
#include "world-id-overlay.hpp"
#include "wanted-protection.hpp"
#include "bot-terrain.hpp"
#include "admin-panel.hpp"
#include "session-panel.hpp"
#include "voice-hud.hpp"
#include "world-settings.inc"

namespace {
namespace game = shvi::nativedb;
namespace ui = shvi::ui;
namespace drawing = shvi::vi;

std::atomic<bool> preview{};
std::atomic<bool> exitScene{};
std::atomic<bool> sceneVisible{};
std::atomic<bool> enterWorld{};
std::atomic<bool> showWorld{};

void coverStartup(const shvi_present_info* frame, void*) {
    if (!frame || showWorld.load()) return;
    auto* device = static_cast<ID3D12Device*>(frame->device);
    auto* swap = static_cast<IDXGISwapChain3*>(frame->swap_chain);
    auto* commands = static_cast<ID3D12GraphicsCommandList*>(frame->command_list);
    if (!device || !swap || !commands) return;
    using Microsoft::WRL::ComPtr;
    static ComPtr<ID3D12Device> currentDevice;
    static ComPtr<ID3D12DescriptorHeap> descriptors;
    if (device != currentDevice.Get()) {
        descriptors.Reset();
        const D3D12_DESCRIPTOR_HEAP_DESC description{D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0};
        if (FAILED(device->CreateDescriptorHeap(&description, IID_PPV_ARGS(&descriptors)))) return;
        currentDevice = device;
    }
    ComPtr<ID3D12Resource> target;
    if (FAILED(swap->GetBuffer(frame->back_buffer_index, IID_PPV_ARGS(&target)))) return;
    const auto view = descriptors->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(target.Get(), nullptr, view);
    const float color[] = {.025f, .027f, .036f, 1.f};
    commands->ClearRenderTargetView(view, color, 0, nullptr);
}

bool enabled(const wchar_t* name) {
    wchar_t value[2]{};
    return GetEnvironmentVariableW(name, value, 2) == 1 && value[0] == L'1';
}

std::uint32_t previewOutfit() {
    wchar_t value[9]{};
    const auto length = GetEnvironmentVariableW(L"SIXGTA_ONLINE_PREVIEW_OUTFIT", value, 9);
    if (length != 8 || std::wcsspn(value, L"0123456789ABCDEFabcdef") != 8) return 0;
    return static_cast<std::uint32_t>(std::wcstoul(value, nullptr, 16));
}

void onKey(std::uint32_t key, bool down) {
    online::AdminPanel::key(key, down);
    if (!down || !sceneVisible.load()) return;
    if (key == VK_LEFT || key == VK_RIGHT) preview.store(true);
    if (key == VK_ESCAPE) exitScene.store(true);
    if (key == VK_RETURN) enterWorld.store(true);
}

class MenuKeys {
public:
    void update(bool blocked = false) {
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        const bool active = process == GetCurrentProcessId();
        for (std::size_t i = 0; i < keys.size(); ++i) {
            const bool pressed = active && (GetAsyncKeyState(keys[i]) & 0x8000) != 0;
            if (pressed == held[i]) continue;
            held[i] = pressed;
            if (!blocked || !pressed) onKey(keys[i], pressed);
        }
    }

private:
    static constexpr std::array keys{VK_F3, VK_RETURN, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_ESCAPE};
    std::array<bool, keys.size()> held{};
};

class OnlineMouse {
public:
    void update() {
        const auto foreground = GetForegroundWindow();
        DWORD pid{};
        GetWindowThreadProcessId(foreground, &pid);
        if (pid != GetCurrentProcessId() || foreground == window) return;
        const auto now = GetTickCount64();
        if (now < nextAttempt) return;
        nextAttempt = now + 250;

        // The renderer's fallback window has its own procedure. Use LARP's
        // input procedure there too, with the renderer as its original handler.
        if (!GetPropW(foreground, originalProperty)) {
            wchar_t name[32]{};
            if (!GetClassNameW(foreground, name, 32) || std::wcscmp(name, L"larp") != 0) return;
            WNDPROC input{};
            EnumWindows(findInputWindow, reinterpret_cast<LPARAM>(&input));
            if (!input) return;
            const auto original = GetWindowLongPtrW(foreground, GWLP_WNDPROC);
            if (!original || !SetPropW(foreground, originalProperty, reinterpret_cast<HANDLE>(original))) return;
            if (!SetWindowLongPtrW(foreground, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(input))) {
                RemovePropW(foreground, originalProperty);
                return;
            }
        }

        const RAWINPUTDEVICE mouse{0x01, 0x02, 0, foreground};
        if (!RegisterRawInputDevices(&mouse, 1, sizeof(mouse))) {
            shvi::api()->log("6GTA online mouse: Raw Input could not be redirected");
            return;
        }
        const RAWINPUTDEVICE keyboard{0x01, 0x06, 0, foreground};
        if (!RegisterRawInputDevices(&keyboard, 1, sizeof(keyboard))) {
            shvi::api()->log("6GTA online input: Raw Input keyboard could not be redirected");
        }
        window = foreground;
        const auto input = GetWindowLongPtrW(window, GWLP_WNDPROC);
        if (!GetPropW(window, pointerProperty) && input &&
            SetPropW(window, pointerProperty, reinterpret_cast<HANDLE>(input)) &&
            !SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&pointerProc))) {
            RemovePropW(window, pointerProperty);
        }
        shvi::api()->log("6GTA online mouse: LARP input bound to the visible gameplay window");
        RECT clip{};
        if (GetClipCursor(&clip) && clip.right - clip.left == 1 && clip.bottom - clip.top == 1) return;
        // The F6 path also enables relative camera input inside LARP.
        if (!pointerWanted) PostMessageW(foreground, WM_KEYDOWN, VK_F6, f6KeyData());
    }

    void setPointer(bool wanted) {
        if (!window || !GetPropW(window, pointerProperty)) return;
        if (wanted == pointerWanted && window == pointerWindow) {
            // Self-heal: the panel is open but the cursor is captured again.
            if (wanted) {
                RECT clip{};
                if (GetClipCursor(&clip) && clip.right - clip.left == 1 && clip.bottom - clip.top == 1) {
                    PostMessageW(window, pointerMessage, 1, 0);
                }
            }
            return;
        }
        if (PostMessageW(window, pointerMessage, wanted, 0)) {
            pointerWanted = wanted;
            pointerWindow = window;
        }
    }

private:
    static constexpr wchar_t originalProperty[] = L"larp.wndproc";
    static constexpr wchar_t pointerProperty[] = L"6gta.admin.input";
    static constexpr wchar_t pointerShown[] = L"6gta.admin.input.shown";
    static constexpr wchar_t restoreCapture[] = L"6gta.admin.input.restore";
    static constexpr UINT pointerMessage = WM_APP + 0x651;

    static LPARAM f6KeyData() { return 1 | (MapVirtualKeyW(VK_F6, MAPVK_VK_TO_VSC) << 16); }

    static LRESULT CALLBACK pointerProc(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
        const auto prior = reinterpret_cast<WNDPROC>(GetPropW(hwnd, pointerProperty));
        if (!prior) return DefWindowProcW(hwnd, message, w, l);
        if (message == WM_INPUT) {
            RAWINPUTHEADER header{};
            UINT bytes = sizeof(header);
            const auto input = reinterpret_cast<HRAWINPUT>(l);
            if (GetRawInputData(input, RID_HEADER, &header, &bytes, sizeof(header)) == sizeof(header)) {
                if (header.dwType == RIM_TYPEKEYBOARD) {
                    RAWINPUT raw{};
                    bytes = sizeof(raw);
                    if (GetRawInputData(input, RID_INPUT, &raw, &bytes, sizeof(header)) != UINT(-1) &&
                        (online::SessionPanel::blocksRawKey(raw.data.keyboard.VKey,
                            (raw.data.keyboard.Flags & RI_KEY_BREAK) != 0) ||
                         (online::AdminPanel::typingName() && !(raw.data.keyboard.Flags & RI_KEY_BREAK)))) {
                        return DefWindowProcW(hwnd, message, w, l);
                    }
                } else if (online::SessionPanel::typing() && header.dwType == RIM_TYPEMOUSE) {
                    return DefWindowProcW(hwnd, message, w, l);
                }
            }
        }
        if (online::AdminPanel::nameInput(message, w) || online::SessionPanel::keyboard(message, w, l)) return 0;
        if (message == pointerMessage) {
            RECT clip{};
            const bool captured = [&] {
                RECT current{};
                return GetClipCursor(&current) && current.right - current.left == 1 && current.bottom - current.top == 1;
            }();
            if (w) {
                if (!GetPropW(hwnd, pointerShown)) {
                    SetPropW(hwnd, pointerShown, reinterpret_cast<HANDLE>(1));
                    if (captured) {
                        SetPropW(hwnd, restoreCapture, reinterpret_cast<HANDLE>(1));
                        CallWindowProcW(prior, hwnd, WM_KEYDOWN, VK_F6, f6KeyData());
                    }
                } else if (captured && GetPropW(hwnd, restoreCapture)) {
                    // The game captured the cursor again while the panel was
                    // open (a toggle race or a recapture at a scene change):
                    // re-assert the unlock instead of leaving the pointer stuck.
                    CallWindowProcW(prior, hwnd, WM_KEYDOWN, VK_F6, f6KeyData());
                }
            } else if (RemovePropW(hwnd, pointerShown)) {
                const bool restored = RemovePropW(hwnd, restoreCapture);
                if (restored && !captured && GetForegroundWindow() == hwnd) {
                    CallWindowProcW(prior, hwnd, WM_KEYDOWN, VK_F6, f6KeyData());
                }
            }
            return 0;
        }
        if (GetPropW(hwnd, pointerShown)) {
            if (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN) {
                RECT client{};
                if (GetClientRect(hwnd, &client) && client.right && client.bottom) {
                    const float x = float(static_cast<short>(LOWORD(l))) / client.right;
                    const float y = float(static_cast<short>(HIWORD(l))) / client.bottom;
                    const bool right = message == WM_RBUTTONDOWN;
                    if (!online::SessionPanel::click(x, y, right) && !right) online::AdminPanel::click(x, y);
                }
                return 0;
            }
            if (message == WM_MOUSEWHEEL) {
                const int amount = -GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA;
                if (!online::SessionPanel::scroll(amount)) online::AdminPanel::scroll(amount);
                return 0;
            }
            if (message == WM_LBUTTONUP || message == WM_LBUTTONDBLCLK || message == WM_RBUTTONDOWN ||
                message == WM_RBUTTONUP || (message == WM_KEYDOWN && w == VK_F6)) return 0;
            if (message == WM_SETCURSOR && LOWORD(l) == HTCLIENT) {
                SetCursor(LoadCursor(nullptr, IDC_ARROW));
                return TRUE;
            }
        }
        if (message == WM_NCDESTROY) {
            RemovePropW(hwnd, pointerProperty);
            RemovePropW(hwnd, pointerShown);
            RemovePropW(hwnd, restoreCapture);
        }
        return CallWindowProcW(prior, hwnd, message, w, l);
    }

    static BOOL CALLBACK findInputWindow(HWND hwnd, LPARAM output) {
        DWORD pid{};
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid != GetCurrentProcessId() || !GetPropW(hwnd, originalProperty)) return TRUE;
        const auto wrapped = GetPropW(hwnd, pointerProperty);
        const auto proc = wrapped ? reinterpret_cast<WNDPROC>(wrapped)
                                  : reinterpret_cast<WNDPROC>(GetWindowLongPtrW(hwnd, GWLP_WNDPROC));
        if (!proc) return TRUE;
        *reinterpret_cast<WNDPROC*>(output) = proc;
        return FALSE;
    }

    HWND window{};
    HWND pointerWindow{};
    std::uint64_t nextAttempt{};
    bool pointerWanted{};
};

// This build reads a float override before blending the snow depth of the active weather types.
std::uintptr_t findSnowOverride() {
    if (shvi::api()->game_build() != online::build_profile::game) return 0;
    const auto process = GetCurrentProcess();
    const auto validate = [&](std::uintptr_t base) {
        IMAGE_DOS_HEADER dos{};
        IMAGE_NT_HEADERS64 pe{};
        std::array<unsigned char, 12> code{};
        MEMORY_BASIC_INFORMATION memory{};
        if (!ReadProcessMemory(process, reinterpret_cast<void*>(base), &dos, sizeof dos, nullptr) ||
            dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < sizeof dos || dos.e_lfanew > 0x1000 ||
            !ReadProcessMemory(process, reinterpret_cast<void*>(base + dos.e_lfanew), &pe, sizeof pe, nullptr) ||
            pe.Signature != IMAGE_NT_SIGNATURE || pe.FileHeader.TimeDateStamp != online::build_profile::game ||
            pe.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            pe.OptionalHeader.SizeOfImage < online::build_profile::snowValue + sizeof(float) ||
            !ReadProcessMemory(process, reinterpret_cast<void*>(base + online::build_profile::snowReader), code.data(), code.size(), nullptr) ||
            code != online::build_profile::snowSignature) return false;
        if (!VirtualQuery(reinterpret_cast<void*>(base + online::build_profile::snowValue), &memory, sizeof memory) ||
            memory.State != MEM_COMMIT || memory.AllocationBase != reinterpret_cast<void*>(base) ||
            (memory.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
        const auto protection = memory.Protect & 0xFF;
        return protection == PAGE_READWRITE || protection == PAGE_WRITECOPY ||
               protection == PAGE_EXECUTE_READWRITE || protection == PAGE_EXECUTE_WRITECOPY;
    };
    MEMORY_BASIC_INFORMATION region{};
    std::uintptr_t previous{};
    for (std::uintptr_t cursor = 0x10000; VirtualQuery(reinterpret_cast<void*>(cursor), &region, sizeof region);) {
        const auto base = reinterpret_cast<std::uintptr_t>(region.AllocationBase);
        if (base && base != previous && validate(base)) return base + online::build_profile::snowValue;
        previous = base;
        const auto next = reinterpret_cast<std::uintptr_t>(region.BaseAddress) + region.RegionSize;
        if (next <= cursor) break;
        cursor = next;
    }
    return 0;
}

class WorldEnvironment {
public:
    WorldEnvironment() {
        const auto* api = shvi::api();
        weatherSupported = api->native_exists(shvi_engine_hash("SET_WEATHER_TYPE")) != 0;
        weatherHold = api->native_exists(shvi_engine_hash("_SET_WEATHER_TYPE_FROZEN")) != 0;
        snowParticles = api->native_exists(shvi_engine_hash("SET_TRANSITION_TIMECYCLE_MODIFIER")) &&
            api->native_exists(shvi_engine_hash("SET_TIMECYCLE_MODIFIER_STRENGTH")) &&
            api->native_exists(shvi_engine_hash("GET_TIMECYCLE_MODIFIER_INDEX")) &&
            api->native_exists(shvi_engine_hash("CLEAR_TIMECYCLE_MODIFIER"));
        clockSupported = api->native_exists(shvi_engine_hash("SET_CLOCK_TIME"));
    }

    void update(online::WorldState state) {
        const auto now = GetTickCount64();
        const bool changeWeather = weatherSupported && state.weather && state.weather != applied.weather;
        const bool changeTime = clockSupported && state.time && state.time != applied.time;
        const bool refresh = now >= nextRefresh;
        const bool applyWeather = changeWeather || (refresh && weatherSupported && state.weather);
        const bool applyTime = changeTime || (refresh && clockSupported && state.time);
        if ((applyWeather || applyTime) && online::owner_tick() == SHVI_OK) {
            if (applyWeather) {
                const auto& preset = online::worldConfig::weather[state.weather - 1];
                shvi::invoke<void>(shvi_engine_hash("SET_WEATHER_TYPE"),
                    static_cast<std::uint32_t>(shvi_engine_hash(preset.type)), 1, 1, 0, 0.f, changeWeather ? 2 : 0, 0);
                if (weatherHold && changeWeather) game::MISC::_SET_WEATHER_TYPE_FROZEN(true);
                syncSnow(preset.effect);
                applied.weather = state.weather;
                if (changeWeather) shvi::api()->log("6GTA online: server weather applied");
            }
            if (applyTime) {
                game::CLOCK::SET_CLOCK_TIME(online::worldConfig::timeHours[state.time - 1], 0, 0, false);
                applied.time = state.time;
                if (changeTime) shvi::api()->log("6GTA online: server time applied");
            }
            nextRefresh = now + 2000;
        }
        if (applied.weather && game::CAM::IS_GAMEPLAY_CAM_RENDERING()) {
            const auto effect = online::worldConfig::weather[applied.weather - 1].effect;
            if (effect == online::worldConfig::Effect::snow && !snowParticles) drawSnow();
            if (effect == online::worldConfig::Effect::zombie) drawZombieTint();
        }
    }

    void release() {
        if ((!applied.time && !applied.weather) || online::owner_tick() != SHVI_OK) return;
        syncSnow(online::worldConfig::Effect::normal);
        if (applied.weather && weatherHold) game::MISC::_SET_WEATHER_TYPE_FROZEN(false);
        const auto* api = shvi::api();
        if (applied.weather && api->native_exists(shvi_engine_hash("CLEAR_WEATHER_TYPE_PERSIST"))) {
            game::MISC::CLEAR_WEATHER_TYPE_PERSIST();
        }
        applied = {};
        nextRefresh = 0;
    }

private:
    void syncSnow(online::worldConfig::Effect effect) {
        using Effect = online::worldConfig::Effect;
        const bool covered = effect == Effect::snow || effect == Effect::snowCover;
        if (covered && !snowProbed) {
            snowProbed = true;
            snowAddress = findSnowOverride();
            if (!snowAddress) shvi::api()->log("6GTA online: snow cover unavailable on this game build");
        }
        if (covered && snowAddress && !snowApplied) {
            const auto process = GetCurrentProcess();
            const auto location = reinterpret_cast<void*>(snowAddress);
            const float depth = 1.f;
            if (ReadProcessMemory(process, location, &oldSnow, sizeof oldSnow, nullptr) &&
                std::isfinite(oldSnow) && oldSnow >= -1.f && oldSnow <= 1.f &&
                WriteProcessMemory(process, location, &depth, sizeof depth, nullptr)) {
                snowApplied = true;
                shvi::api()->log("6GTA online: engine snow cover enabled");
            }
        } else if (!covered && snowApplied) {
            if (WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(snowAddress),
                                   &oldSnow, sizeof oldSnow, nullptr)) snowApplied = false;
        }
        if (!snowParticles) return;
        const auto index = game::GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX();
        if (effect == Effect::snow && (snowModifier < 0 || index != snowModifier)) {
            game::GRAPHICS::SET_TRANSITION_TIMECYCLE_MODIFIER(
                static_cast<std::int32_t>(shvi_engine_hash("w_mod_misc_hail")), 0.f);
            game::GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH(1.f);
            snowModifier = game::GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX();
        } else if (effect != Effect::snow && snowModifier >= 0) {
            if (index == snowModifier) game::GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
            snowModifier = -1;
        }
    }

    static void drawZombieTint() {
        ui::DrawCmd tint{};
        tint.kind = ui::DrawCmd::Rect;
        tint.w = tint.h = 1.f;
        tint.color = {38, 66, 42, 48};
        drawing::EngineBackend().Draw(tint);
    }

    static void drawSnow() {
        drawing::EngineBackend backend;
        const auto t = float(GetTickCount64() % 600'000) / 1000.f;
        for (unsigned i = 0; i < 54; ++i) {
            const float depth = float(i % 7) / 6.f;
            const float start = float((i * 43) % 97) / 97.f;
            const float drift = .035f * std::sin(t * (.9f + depth) + float(i));
            ui::DrawCmd flake{};
            flake.kind = ui::DrawCmd::Rect;
            flake.x = std::fmod(start + drift + .013f * t + 1.f, 1.f);
            flake.y = std::fmod(float(i) / 54.f + t * (.055f + .085f * depth), 1.f);
            flake.w = .0008f + .0013f * depth;
            flake.h = flake.w * 1.65f;
            flake.color = {240, 248, 255, static_cast<std::uint8_t>(85.f + 130.f * depth)};
            backend.Draw(flake);
        }
    }

    online::WorldState applied;
    ULONGLONG nextRefresh{};
    std::uintptr_t snowAddress{};
    float oldSnow{};
    int snowModifier{-1};
    bool weatherSupported{}, weatherHold{}, clockSupported{}, snowParticles{}, snowProbed{}, snowApplied{};
};

bool readWorldOrigin(game::Vec3& origin) {
    char value[96]{};
    const auto length = GetEnvironmentVariableA("SIXGTA_ONLINE_ORIGIN", value, sizeof(value));
    if (!length || length >= sizeof(value)) return false;
    const char* const end = value + length;
    const auto x = std::from_chars(value, end, origin.x);
    if (x.ec != std::errc{} || x.ptr == end || *x.ptr != ',') return false;
    const auto y = std::from_chars(x.ptr + 1, end, origin.y);
    if (y.ec != std::errc{} || y.ptr == end || *y.ptr != ',') return false;
    const auto z = std::from_chars(y.ptr + 1, end, origin.z);
    return z.ec == std::errc{} && z.ptr == end && std::isfinite(origin.x) &&
        std::isfinite(origin.y) && std::isfinite(origin.z);
}

void text(drawing::EngineBackend& backend, const char* label, float y, float scale, int font, ui::Color color) {
    ui::DrawCmd item{};
    item.kind = ui::DrawCmd::Text;
    item.text = label;
    item.x = 0.083f;
    item.y = y;
    item.scale = scale;
    item.font = font;
    item.color = color;
    backend.Draw(item);
}

void drawReconnect(bool loading) {
    drawing::DisableMenuControls();
    static const bool disableInput = shvi::api()->native_exists(shvi_engine_hash("DISABLE_CONTROL_ACTION"));
    if (disableInput) online::SessionPanel::suppressGameplayInput(true);
    drawing::EngineBackend backend;
    ui::DrawCmd panel{};
    panel.kind = ui::DrawCmd::Rect;
    panel.x = .33f;
    panel.y = .445f;
    panel.w = .34f;
    panel.h = .104f;
    panel.color = {18, 19, 26, 236};
    backend.Draw(panel);
    ui::DrawCmd label{};
    label.kind = ui::DrawCmd::Text;
    label.text = loading ? "Возвращаем в онлайн…" : "Ждём подключения к серверу…";
    label.x = .5f;
    label.y = .478f;
    label.scale = .42f;
    label.font = ui::font::Bold;
    label.align = ui::Align::Center;
    label.color = {248, 247, 252, 255};
    backend.Draw(label);
}

void drawScene(bool available, bool alternate, bool canEnter, const char* feedback) {
    drawing::EngineBackend backend;
    ui::DrawCmd panel{};
    panel.kind = ui::DrawCmd::Rect;
    panel.x = .055f;
    panel.y = .17f;
    panel.w = .36f;
    panel.h = .55f;
    panel.color = {18, 19, 26, 236};
    backend.Draw(panel);
    text(backend, "6GTA.PRO", .217f, .29f, ui::font::Bold, {160, 238, 195, 255});
    text(backend, "Персонаж", .27f, .72f, ui::font::Bold, {251, 247, 244, 255});
    text(backend, alternate ? "Комплект для примерки" : "Текущий образ", .424f, .39f,
         ui::font::Regular, {251, 247, 244, 255});
    if (available) text(backend, "← / →   Сменить комплект", .515f, .28f,
                        ui::font::Regular, {209, 211, 220, 255});
    if (feedback) text(backend, feedback, .568f, .27f, ui::font::Regular, {238, 186, 152, 255});
    text(backend, canEnter ? "Enter   Войти   /   Esc   Назад" : "Esc   Закрыть примерку",
         .641f, .27f, ui::font::Regular, {209, 211, 220, 255});
}

bool samePlayer(shvi_entity_ref first, shvi_entity_ref second) {
    return first.lo == second.lo && first.hi == second.hi;
}

online::Pose worldPose(shvi_entity_ref player, const game::Vec3& origin) {
    const auto at = game::ENTITY::GET_ENTITY_COORDS(player, true);
    const auto degrees = game::ENTITY::GET_ENTITY_HEADING(player) / online::radiansPerDegree;
    const auto heading = std::fmod(std::fmod(degrees, 360.f) + 360.f, 360.f);
    return {at.x - origin.x, at.y - origin.y, at.z - origin.z, heading};
}

bool spawnPlayer(shvi_entity_ref player, const game::Vec3& origin, const online::Pose& spawn,
                 online::LocalBridge& bridge, bool groundSpawn, float groundRise = 2.5f,
                 online::WorldState* world = nullptr, std::uint64_t loadTimeout = 32'000,
                 shvi_entity_ref vehicle = {}, bool boat = false, bool verifyAfterUnfreeze = false) {
    const auto* api = shvi::api();
    const bool driving = vehicle.lo || vehicle.hi;
    const auto entity = driving ? vehicle : player;
    const auto canMove = [&]() {
        return samePlayer(player, game::PLAYER::PLAYER_PED_ID()) && game::ENTITY::DOES_ENTITY_EXIST(player) &&
            (!driving || (game::ENTITY::DOES_ENTITY_EXIST(vehicle) &&
                          samePlayer(game::VEHICLE::GET_PED_IN_VEHICLE_SEAT(vehicle, -1), player)));
    };
    if (!canMove()) return false;
    const game::Vec3 desired{origin.x + spawn.x, origin.y + spawn.y, origin.z + spawn.z, 0};
    auto target = desired;
    if (!std::isfinite(target.x) || !std::isfinite(target.y) || !std::isfinite(target.z)) return false;
    const auto nearTarget = [&](game::Vec3 point) {
        return std::hypot(point.x - target.x, point.y - target.y) <= .65f && std::abs(point.z - target.z) <= 2.f;
    };
    const auto current = game::ENTITY::GET_ENTITY_COORDS(entity, true);
    if (!groundSpawn && nearTarget(current) && game::ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(entity)) return true;

    const auto has = [api](const char* name) { return api->native_exists(shvi_engine_hash(name)) != 0; };
    const bool remote = std::hypot(current.x - target.x, current.y - target.y) > 80.f;
    const bool focus = remote && has("SET_FOCUS_POS_AND_VEL") && has("CLEAR_FOCUS");
    const bool canLoad = focus && has("NEW_LOAD_SCENE_START_SPHERE") && has("IS_LOAD_SCENE_LOADED") &&
        has("NEW_LOAD_SCENE_STOP");
    const bool freeze = has("FREEZE_ENTITY_POSITION");
    const bool ownerTick = true;
    if (groundSpawn && (!ownerTick || !freeze || !online::RemotePlayers::groundSpawnsSupported() ||
        !has(driving ? "SET_VEHICLE_ON_GROUND_PROPERLY" : "PLACE_ENTITY_ON_GROUND_PROPERLY"))) return false;
    const auto originalHeading = game::ENTITY::GET_ENTITY_HEADING(entity);
    bool frozen = false;
    bool loaded = false;
    bool groundFound = !groundSpawn;
    bool positioned = false;
    game::Vec3 grounded{};
    int groundProbe{};
    float groundZ{};
    if (focus) game::STREAMING::SET_FOCUS_POS_AND_VEL(target, {});
    const bool scene = canLoad && game::STREAMING::NEW_LOAD_SCENE_START_SPHERE(target, 80.f, 0);
    if (remote) api->log("6GTA online world: streaming the server spawn before moving the avatar");
    const auto started = GetTickCount64();
    char ownerDiagnostic[96]{};
    std::snprintf(ownerDiagnostic, sizeof(ownerDiagnostic),
                  "6GTA online world: spawn owner_tick=%d before the initial move", online::owner_tick());
    api->log(ownerDiagnostic);
    auto nextRequest = started;
    auto nextMove = started;
    for (;;) {
        online::OwnerTickScope ownerTickScope;
        if (!(GetTickCount64() < started + loadTimeout && !api->is_blocked() && bridge.poll() && canMove())) break;
        online::Snapshot snapshot;
        bridge.readSnapshot(snapshot, world);
        if (driving && has("DISABLE_CONTROL_ACTION")) online::SessionPanel::suppressGameplayInput(true);
        const auto now = GetTickCount64();
        if (now >= nextRequest) {
            game::STREAMING::REQUEST_COLLISION_AT_COORD(target);
            nextRequest = now + 250;
        }
        const auto at = game::ENTITY::GET_ENTITY_COORDS(entity, true);
        if (groundFound && (!groundSpawn || positioned) && nearTarget(at) &&
            game::ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(entity)) {
            if (!groundSpawn || boat) { loaded = true; break; }
            if (online::owner_tick() == SHVI_OK) {
                const bool onSurface = driving ? game::VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(vehicle, true, 0, false)
                                               : game::ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(player, true);
                const auto resting = game::ENTITY::GET_ENTITY_COORDS(entity, true);
                if (onSurface && nearTarget(resting) && resting.z >= groundZ - .2f && resting.z <= groundZ + 2.2f) {
                    char diagnostic[140]{};
                    std::snprintf(diagnostic, sizeof(diagnostic), "6GTA online world: grounded spawn %.3f,%.3f,%.3f (surface %.3f)",
                                  resting.x, resting.y, resting.z, groundZ);
                    api->log(diagnostic);
                    grounded = resting;
                    loaded = true;
                    break;
                }
            }
        }
        const bool ready = scene ? game::STREAMING::IS_LOAD_SCENE_LOADED() || now >= started + 16'000 :
            !focus || now >= started + 3500;
        if (ready && !groundFound && online::owner_tick() == SHVI_OK &&
            online::sampleGround(entity, desired, groundRise, 190.f, .55f, groundProbe, groundZ)) {
            if (world && has("GET_WATER_HEIGHT_NO_WAVES")) {
                float waterZ{};
                auto above = desired;
                above.z = groundZ + 3.f;
                const bool water = game::WATER::GET_WATER_HEIGHT_NO_WAVES(above, shvi_p2u(&waterZ)) &&
                    std::isfinite(waterZ) && waterZ > groundZ + .3f;
                if (boat != water) break;
                if (boat) groundZ = waterZ;
            }
            target.z = groundZ + (boat ? .3f : 1.f);
            groundFound = true;
        }
        if (ready && groundFound && (!nearTarget(at) || (groundSpawn && !positioned)) &&
            now >= nextMove && (!ownerTick || online::owner_tick() == SHVI_OK)) {
            if (freeze && !frozen) {
                game::ENTITY::FREEZE_ENTITY_POSITION(entity, true);
                frozen = true;
            }
            game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(entity, target, true, false, false, 0.f);
            game::ENTITY::SET_ENTITY_HEADING(entity, spawn.heading * online::radiansPerDegree);
            positioned = true;
            nextMove = now + 850;
        }
        api->script_wait(0);
    }
    online::OwnerTickScope cleanupOwnerTickScope;
    if (!api->is_blocked()) {
        if (frozen && game::ENTITY::DOES_ENTITY_EXIST(entity)) {
            if (groundSpawn && !loaded && canMove()) {
                game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(entity, current, true, false, false, 0.f);
                game::ENTITY::SET_ENTITY_HEADING(entity, originalHeading);
            }
            if (driving && canMove()) game::ENTITY::SET_ENTITY_VELOCITY(vehicle, {});
            game::ENTITY::FREEZE_ENTITY_POSITION(entity, false);
            if (ownerTick && has("_IS_ENTITY_FROZEN")) {
                const auto deadline = GetTickCount64() + 2000;
                while (!api->is_blocked() && GetTickCount64() < deadline) {
                    api->script_wait(0);
                    if (online::owner_tick() != SHVI_OK) continue;
                    if (!game::ENTITY::DOES_ENTITY_EXIST(entity) || !game::ENTITY::_IS_ENTITY_FROZEN(entity)) break;
                    game::ENTITY::FREEZE_ENTITY_POSITION(entity, false);
                }
            }
        }
    }
    if (loaded && groundSpawn && verifyAfterUnfreeze) {
        // The intro can restore the old position when the engine releases the frozen player.
        // Confirm the unfrozen player's position before sending the server its spawn confirmation.
        loaded = false;
        const auto settleUntil = GetTickCount64() + 2500;
        int stable = 0;
        for (;;) {
            online::OwnerTickScope ownerTickScope;
            if (!(GetTickCount64() < settleUntil && !api->is_blocked() && bridge.poll() && canMove())) break;
            if (online::owner_tick() == SHVI_OK) {
                const auto at = game::ENTITY::GET_ENTITY_COORDS(entity, true);
                if (nearTarget(at) && std::abs(at.z - grounded.z) <= .8f &&
                    game::ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(entity)) {
                    if (++stable >= 4) { loaded = true; break; }
                } else {
                    stable = 0;
                }
            }
            api->script_wait(0);
        }
        if (!loaded && !api->is_blocked() && canMove()) {
            const auto at = game::ENTITY::GET_ENTITY_COORDS(entity, true);
            char diagnostic[160]{};
            std::snprintf(diagnostic, sizeof(diagnostic),
                "6GTA online world: spawn handoff failed at %.3f,%.3f,%.3f", at.x, at.y, at.z);
            api->log(diagnostic);
        }
    }
    online::OwnerTickScope streamCleanupOwnerTickScope;
    if (!api->is_blocked()) {
        if (scene) game::STREAMING::NEW_LOAD_SCENE_STOP();
        if (focus) game::STREAMING::CLEAR_FOCUS();
    }
    if (!loaded) {
        char diagnostic[160]{};
        std::snprintf(diagnostic, sizeof(diagnostic),
                      "6GTA online world: spawn incomplete at %.3f,%.3f,%.3f (ground=%d, moved=%d, elapsed=%llu ms)",
                      target.x, target.y, target.z, int(groundFound), int(positioned),
                      static_cast<unsigned long long>(GetTickCount64() - started));
        api->log(diagnostic);
    }
    return loaded;
}

bool spawnThroughPlayerTeleport(shvi_entity_ref player, const game::Vec3& origin, const online::Pose& spawn,
                                online::LocalBridge& bridge) {
    const auto* api = shvi::api();
    for (const char* name : {"GET_PLAYER_INDEX", "START_PLAYER_TELEPORT", "IS_PLAYER_TELEPORT_ACTIVE",
                             "STOP_PLAYER_TELEPORT"}) {
        if (!api->native_exists(shvi_engine_hash(name))) return false;
    }
    if (game::PLAYER::IS_PLAYER_TELEPORT_ACTIVE()) return false;
    const game::Vec3 target{origin.x + spawn.x, origin.y + spawn.y, origin.z + spawn.z, 0};
    const auto deadline = GetTickCount64() + 28'000;
    ULONGLONG stableSince = 0;
    api->log("6GTA online world: engine player teleport started");
    game::PLAYER::START_PLAYER_TELEPORT(game::PLAYER::GET_PLAYER_INDEX(), target,
        spawn.heading * online::radiansPerDegree, true, true, true, false, false, true);
    for (;;) {
        online::OwnerTickScope ownerTickScope;
        if (!(GetTickCount64() < deadline && !api->is_blocked() && bridge.poll() &&
              samePlayer(player, game::PLAYER::PLAYER_PED_ID()) && game::ENTITY::DOES_ENTITY_EXIST(player))) break;
        online::Snapshot snapshot;
        bridge.readSnapshot(snapshot);
        const auto actual = worldPose(player, origin);
        const auto now = GetTickCount64();
        if (!game::PLAYER::IS_PLAYER_TELEPORT_ACTIVE() &&
            std::hypot(actual.x - spawn.x, actual.y - spawn.y) <= .60f &&
            actual.z >= spawn.z - 200.f && actual.z <= spawn.z + 4.f &&
            game::ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(player)) {
            if (!stableSince) stableSince = now;
            if (now - stableSince >= 350) {
                api->log("6GTA online world: engine player teleport confirmed at the server spawn");
                return true;
            }
        } else stableSince = 0;
        api->script_wait(0);
    }
    online::OwnerTickScope cleanupOwnerTickScope;
    if (!api->is_blocked() && game::PLAYER::IS_PLAYER_TELEPORT_ACTIVE()) game::PLAYER::STOP_PLAYER_TELEPORT();
    api->log("6GTA online world: engine player teleport did not reach the server spawn");
    return false;
}

bool enterOnlineWorld(shvi_entity_ref player, const game::Vec3& origin, const online::Pose& spawn,
                      online::LocalBridge& bridge) {
    online::OwnerTickScope ownerTickScope;
    if (enabled(L"SIXGTA_BRIDGE_RESUME_SPAWN")) {
        const auto initial = worldPose(player, origin);
        const auto distance = std::hypot(initial.x - spawn.x, initial.y - spawn.y);
        if (distance > 80.f && game::ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(player)) {
            if (!bridge.spawned(online::readAppearance(player), &initial)) return false;
            shvi::api()->log("6GTA online world: resumed at the loaded player position");
            return true;
        }
    }
    const bool groundSpawn = enabled(L"SIXGTA_BRIDGE_GROUND_SPAWN");
    if (groundSpawn && spawnThroughPlayerTeleport(player, origin, spawn, bridge)) {
        online::OwnerTickScope confirmationOwnerTickScope;
        const auto resting = worldPose(player, origin);
        return bridge.spawned(online::readAppearance(player), &resting);
    }
    constexpr std::uint64_t initialWorldLoadTimeout = 56'000;
    if (!spawnPlayer(player, origin, spawn, bridge, groundSpawn, 2.5f, nullptr, initialWorldLoadTimeout, {}, false, true)) return false;
    online::OwnerTickScope confirmationOwnerTickScope;
    const auto resting = worldPose(player, origin);
    return bridge.spawned(online::readAppearance(player), groundSpawn ? &resting : nullptr);
}

class AvatarSwitch {
public:
    AvatarSwitch() {
        const auto* api = shvi::api();
        if (api->native_exists(shvi_engine_hash("GET_PLAYER_INDEX")) &&
            api->native_exists(shvi_engine_hash("VI_GET_PLAYER_CHARACTER_HASH"))) original = activeCharacter();
    }

    static bool skinsSupported() {
        const auto* api = shvi::api();
        if (api->game_build() != online::build_profile::game || false) return false;
        if (!controlTransferNative()) return false;
        for (const char* native : {"GET_ENTITY_MODEL", "IS_MODEL_A_PED",
             "IS_PED_IN_ANY_VEHICLE", "SET_ENTITY_VISIBLE", "SET_ENTITY_COLLISION",
             "FREEZE_ENTITY_POSITION", "SET_ENTITY_INVINCIBLE", "IS_ENTITY_DEAD"}) {
            if (!api->native_exists(shvi_engine_hash(native))) return false;
        }
        return true;
    }

    void chooseSkin(std::uint64_t model, std::uint32_t outfit, bool confirm, shvi_entity_ref player, const game::Vec3& origin,
                    online::AdminPanel& admin, online::LocalBridge& bridge, online::RemotePlayers& remote) {
        if (model != previewSelection || outfit != previewOutfitSelection) {
            previewSelection = model;
            previewOutfitSelection = outfit;
            previewAttempt = 0;
            previewConfirm = false;
            admin.skinStatus(nullptr);
            if (requestedModel && !hasPed(skinTarget)) {
                remote.discardSkin();
                release();
            }
        }
        if (confirm && model) previewConfirm = true;
        if (waiting() || !hasPed(player) || !samePlayer(player, game::PLAYER::PLAYER_PED_ID())) return;
        if (!model) {
            if (!previewOrigin.lo && !previewOrigin.hi) return;
            if (samePlayer(previewOrigin, player)) {
                previewOrigin = {};
            } else if (hasPed(previewOrigin)) {
                if (GetTickCount64() < nextRollback) return;
                previewRollback = true;
                restoreSkin = true;
                deadline = GetTickCount64() + 5000;
            } else {
                previewOrigin = {};
                admin.skinStatus("Предыдущий скин больше недоступен");
            }
            return;
        }
        if (game::ENTITY::IS_ENTITY_DEAD(player)) return;
        if (!hasPed(previewOrigin)) {
            previewOrigin = player;
            previewOriginOutfit = activeOutfit;
        }
        if (playerModel(player) != model || activeOutfit != outfit) {
            if (previewAttempt != model && startSkin({model, outfit}, player, origin, remote, admin)) previewAttempt = model;
        } else if (previewConfirm && online::owner_tick() == SHVI_OK) {
            previewConfirm = false;
            const auto prior = previewOrigin;
            previewOrigin = player;
            confirmedPed = player;
            confirmedLook = {model, outfit};
            confirmedObservedOutfit = online::readAppearance(player).outfit;
            if (!samePlayer(prior, player)) {
                if (!samePlayer(prior, originalPed)) parkPreview(prior, previewOriginOutfit, remote);
            }
            bridge.sendAvatar(confirmedLook);
            previewOriginOutfit = activeOutfit;
            admin.close();
            admin.skinStatus("Скин подтверждён");
            shvi::api()->log("6GTA admin: selected NPC model confirmed on the controlled player");
        }
    }

    bool startSkin(online::Appearance appearance, shvi_entity_ref player, const game::Vec3& origin,
                   online::RemotePlayers& remote, online::AdminPanel& admin) {
        if (appearance.outfit && !online::RemotePlayers::outfitsSupported()) {
            admin.skinStatus("Эта сборка движка не поддерживает комплекты");
            return true;
        }
        if (game::PED::IS_PED_IN_ANY_VEHICLE(player, false, false, false)) {
            admin.skinStatus("Для смены выйди из транспорта");
            return true;
        }
        if (!(shvi::invoke<std::uint64_t>(shvi_engine_hash("IS_MODEL_A_PED"), appearance.model) & 0xFF)) {
            admin.skinStatus("Модель скина отсутствует в игре");
            return true;
        }
        if (!hasPed(cachedPreview(appearance)) && !remote.prepareSkin(appearance, worldPose(player, origin))) return false;
        requestedModel = appearance.model;
        requestedOutfit = appearance.outfit;
        deadline = GetTickCount64() + 12000;
        admin.skinStatus("Загружаю скин для примерки…");
        return true;
    }

    bool supported() const {
        const auto* api = shvi::api();
        if ((original != jason && original != lucia) || api->game_build() != online::build_profile::game ||
            false || !api->script_function_call ||
            !api->script_object_pin || !api->script_object_unpin) return false;
        if (!api->native_exists(shvi_engine_hash("VI_SWITCH_PLAYER_CHARACTER_ASYNC")) &&
            !api->native_exists(shvi_engine_hash("_0xA0A1CFBB9A79C349"))) return false;
        for (const char* native : {"IS_PED_IN_ANY_VEHICLE", "IS_PLAYER_SWITCH_IN_PROGRESS"}) {
            if (!api->native_exists(shvi_engine_hash(native))) return false;
        }
        return true;
    }

    void start(online::AdminPanel::Action action, shvi_entity_ref player, online::AdminPanel& admin) {
        using Action = online::AdminPanel::Action;
        if (waiting() || hasPed(previewOrigin)) return;
        std::uint32_t character{};
        switch (action) {
        case Action::jason: character = jason; break;
        case Action::lucia: character = lucia; break;
        case Action::original: character = original; break;
        default: return;
        }
        if (game::PED::IS_PED_IN_ANY_VEHICLE(player, false, false, false)) {
            admin.avatarStatus("Для смены выйди из транспорта");
            return;
        }
        if (hasPed(originalPed)) {
            capturePosition(player);
            restoreSkin = true;
            afterRestore = supported() ? character : 0;
            deadline = GetTickCount64() + 5000;
            admin.avatarStatus("Возвращаю исходного персонажа…");
            return;
        }
        if (!supported()) {
            admin.avatarStatus("Смена исходного персонажа недоступна");
            return;
        }
        if (activeCharacter() == character) {
            admin.avatarStatus("Этот персонаж уже выбран");
            return;
        }
        capturePosition(player);
        requested = character;
        deadline = GetTickCount64() + 20000;
        admin.avatarStatus("Переключаю персонажа…");
    }

    bool waiting() const { return requested != 0 || requestedModel != 0 || restoreSkin; }

    online::Appearance committedAppearance(shvi_entity_ref player) const {
        const auto subject = hasPed(previewOrigin) ? previewOrigin : player;
        auto appearance = online::readAppearance(subject);
        if (samePlayer(subject, confirmedPed) && appearance.model == confirmedLook.model) {
            // The PersChar's baseline can describe its default rather than the
            // catalog outfit already applied to this ped.
            if (!appearance.outfit || appearance.outfit == confirmedObservedOutfit) appearance.outfit = confirmedLook.outfit;
        }
        return appearance;
    }
    bool update(shvi_entity_ref& player, online::AdminPanel& admin, online::LocalBridge& bridge,
                online::RemotePlayers& remote) {
        bool outfitFailed{};
        const auto candidate = remote.pollSkin(outfitFailed);
        if (outfitFailed && requestedModel) {
            release();
            admin.skinStatus("Игра не смогла надеть выбранный комплект");
            return false;
        }
        if (requestedModel || restoreSkin) return updateSkin(player, admin, bridge, remote, candidate);
        if (hasPed(originalPed) && hasPed(player) && game::ENTITY::IS_ENTITY_DEAD(player)) {
            if (hasPed(previewOrigin) && !samePlayer(previewOrigin, player) &&
                !samePlayer(previewOrigin, originalPed)) remote.deleteSkin(previewOrigin);
            previewOrigin = {};
            previewConfirm = false;
            restoreSkin = true;
            deadline = GetTickCount64() + 5000;
            return false;
        }
        if (!waiting()) {
            keepOriginalNearby(player);
            return false;
        }
        const auto* api = shvi::api();
        const auto now = GetTickCount64();
        const auto next = game::PLAYER::PLAYER_PED_ID();
        const bool validNext = (next.lo || next.hi) && game::ENTITY::DOES_ENTITY_EXIST(next);
        const bool switched = validNext && task && activeCharacter() == requested;
        if (now >= deadline) {
            release();
            if (switched || (validNext && !samePlayer(next, player))) {
                player = next;
                bridge.sendAvatar(online::readAppearance(next));
                admin.close();
                admin.avatarStatus("Персонаж сменился. Точку не удалось восстановить");
                api->log("6GTA admin: character switched but did not return to the previous position");
                return true;
            }
            admin.avatarStatus("Игра не завершила смену персонажа");
            api->log("6GTA admin: the game did not complete its character switch");
            return false;
        }
        if (!task) {
            if (online::owner_tick() != SHVI_OK) return false;
            // The title's native script supplies the character-switch task type.
            constexpr std::uint32_t nativeScript = 0x48391B87;
            constexpr std::uint32_t switchCharacter = 0x29143;
            const std::uint64_t args[]{requested, 0, 0, 1, 0};
            if (api->script_function_call(nativeScript, switchCharacter, args, 5, &task, 1) != SHVI_OK || !task) {
                release();
                admin.avatarStatus("Игра отклонила смену персонажа");
                api->log("6GTA admin: native character switch request failed");
                return false;
            }
            if (api->script_object_pin(task, &pin) != SHVI_OK) {
                api->log("6GTA admin: could not pin the character switch task");
            }
            api->log("6GTA admin: native character switch requested");
            return false;
        }
        if (!switched || game::STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() ||
            online::owner_tick() != SHVI_OK) return false;
        const auto at = game::ENTITY::GET_ENTITY_COORDS(next, true);
        if (std::hypot(at.x - position.x, at.y - position.y, at.z - position.z) > 1.f ||
            !game::ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(next)) {
            if (now < nextPlacement) return false;
            game::STREAMING::REQUEST_COLLISION_AT_COORD(position);
            game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(next, position, true, false, false, 0.f);
            nextPlacement = now + 250;
            return false;
        }
        const auto appearance = online::readAppearance(next);
        if (!appearance.model) return false;
        game::ENTITY::SET_ENTITY_HEADING(next, heading);
        player = next;
        bridge.sendAvatar(appearance);
        admin.close();
        admin.avatarStatus("Персонаж изменён");
        api->log("6GTA admin: active character changed at the previous online position");
        release();
        return true;
    }

    void release() {
        if (pin) shvi::api()->script_object_unpin(pin);
        requested = 0;
        requestedModel = 0;
        requestedOutfit = 0;
        skinTarget = {};
        restoreSkin = false;
        previewRollback = false;
        task = pin = nextPlacement = 0;
    }

    void clearPreviews(online::RemotePlayers& remote) {
        for (const auto& entry : retainedPreviews)
            if (hasPed(entry.ped)) remote.deleteSkin(entry.ped);
        retainedPreviews.clear();
    }

private:
    static std::uint64_t controlTransferNative() {
        const auto* api = shvi::api();
        for (const char* name : {"_CHANGE_PLAYER_TO_PED", "_0x0AB768C90340657C"}) {
            const auto hash = shvi_engine_hash(name);
            if (api->native_exists(hash)) return hash;
        }
        return 0;
    }

    void keepOriginalNearby(shvi_entity_ref player) {
        const auto now = GetTickCount64();
        if (now < nextPark || !hasPed(originalPed) || !hasPed(player) || samePlayer(originalPed, player)) return;
        nextPark = now + 800;
        auto parked = game::ENTITY::GET_ENTITY_COORDS(player, true);
        parked.z -= 25.f;
        const auto before = game::ENTITY::GET_ENTITY_COORDS(originalPed, true);
        if (std::hypot(parked.x - before.x, parked.y - before.y, parked.z - before.z) > 5.f &&
            online::owner_tick() == SHVI_OK) {
            game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(originalPed, parked, true, false, false, 0.f);
        }
    }

    static bool hasPed(shvi_entity_ref ped) {
        return (ped.lo || ped.hi) && game::ENTITY::DOES_ENTITY_EXIST(ped);
    }

    static void setParked(shvi_entity_ref ped, bool parked) {
        game::ENTITY::SET_ENTITY_VISIBLE(ped, !parked);
        game::ENTITY::SET_ENTITY_COLLISION(ped, !parked, !parked, false);
        game::ENTITY::FREEZE_ENTITY_POSITION(ped, parked);
        game::ENTITY::SET_ENTITY_INVINCIBLE(ped, parked);
    }

    struct RetainedPreview { online::Appearance appearance; shvi_entity_ref ped; };
    std::vector<RetainedPreview> retainedPreviews;

    shvi_entity_ref cachedPreview(online::Appearance appearance) const {
        for (const auto& entry : retainedPreviews) {
            if (entry.appearance.model == appearance.model && entry.appearance.outfit == appearance.outfit &&
                hasPed(entry.ped) && !game::ENTITY::IS_ENTITY_DEAD(entry.ped)) return entry.ped;
        }
        return {};
    }

    void parkPreview(shvi_entity_ref ped, std::uint32_t outfit, online::RemotePlayers& remote) {
        if (!hasPed(ped) || game::ENTITY::IS_ENTITY_DEAD(ped)) return;
        const auto model = playerModel(ped);
        if (!model) return;
        setParked(ped, true);
        auto parked = game::ENTITY::GET_ENTITY_COORDS(ped, true);
        parked.z -= 25.f;
        game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(ped, parked, true, false, false, 0.f);
        for (auto it = retainedPreviews.begin(); it != retainedPreviews.end();) {
            if ((it->appearance.model == model && it->appearance.outfit == outfit) || !hasPed(it->ped)) {
                if (hasPed(it->ped) && !samePlayer(it->ped, ped)) remote.deleteSkin(it->ped);
                it = retainedPreviews.erase(it);
            } else ++it;
        }
        constexpr std::size_t cacheSize = 12;
        if (retainedPreviews.size() >= cacheSize) {
            if (hasPed(retainedPreviews.front().ped)) remote.deleteSkin(retainedPreviews.front().ped);
            retainedPreviews.erase(retainedPreviews.begin());
        }
        retainedPreviews.push_back({{model, outfit}, ped});
    }

    bool updateSkin(shvi_entity_ref& player, online::AdminPanel& admin, online::LocalBridge& bridge,
                    online::RemotePlayers& remote, shvi_entity_ref candidate) {
        const auto* api = shvi::api();
        const auto active = game::PLAYER::PLAYER_PED_ID();
        if (online::owner_tick() != SHVI_OK) return false;
        if (hasPed(skinTarget) && samePlayer(active, skinTarget)) {
            const auto prior = player;
            const auto priorOutfit = activeOutfit;
            const auto model = playerModel(skinTarget);
            player = skinTarget;
            remote.setLocal(player);
            setParked(player, false);
            game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(player, position, true, false, false, 0.f);
            game::ENTITY::SET_ENTITY_HEADING(player, heading);
            if (previewRollback) {
                activeOutfit = previewOriginOutfit;
                if (samePlayer(player, originalPed)) originalPed = {};
                if (hasPed(prior) && !samePlayer(prior, player) && !samePlayer(prior, originalPed)) {
                    parkPreview(prior, priorOutfit, remote);
                }
                previewOrigin = {};
                nextRollback = 0;
                release();
                api->log("6GTA admin: unconfirmed NPC skin reverted");
            } else if (restoreSkin) {
                activeOutfit = 0;
                if (hasPed(prior) && !samePlayer(prior, player)) remote.deleteSkin(prior);
                originalPed = {};
                bridge.sendAvatar(online::readAppearance(player));
                const auto character = afterRestore;
                afterRestore = 0;
                release();
                admin.avatarStatus("Исходный персонаж восстановлен");
                if (character && activeCharacter() != character) {
                    start(character == jason ? online::AdminPanel::Action::jason : online::AdminPanel::Action::lucia,
                          player, admin);
                } else admin.close();
            } else {
                activeOutfit = requestedOutfit;
                if (samePlayer(candidate, skinTarget)) remote.claimSkin();
                retainedPreviews.erase(std::remove_if(retainedPreviews.begin(), retainedPreviews.end(),
                    [&](const RetainedPreview& entry) { return samePlayer(entry.ped, player); }), retainedPreviews.end());
                if (!hasPed(originalPed)) {
                    originalPed = prior;
                    if (hasPed(prior)) setParked(prior, true);
                } else if (hasPed(prior) && samePlayer(prior, previewOrigin)) {
                    setParked(prior, true);
                } else if (hasPed(prior) && !samePlayer(prior, originalPed)) {
                    parkPreview(prior, priorOutfit, remote);
                }
                if (model == requestedModel) {
                    if (model == previewSelection && activeOutfit == previewOutfitSelection) admin.skinStatus("Скин примерен");
                    api->log("6GTA admin: previewed NPC model is the controlled player");
                } else {
                    admin.skinStatus("Движок вернул другую модель");
                }
                release();
            }
            return true;
        }
        if (GetTickCount64() >= deadline) {
            if (previewRollback) {
                nextRollback = GetTickCount64() + 1000;
                admin.skinStatus("Повторяю возврат предыдущего скина…");
            } else if (restoreSkin) admin.avatarStatus("Игра не вернула исходного персонажа");
            else {
                remote.discardSkin();
                admin.skinStatus(hasPed(skinTarget) ? "Движок не передал управление скину" :
                    requestedOutfit ? "Игра не успела загрузить комплект" : "Игра не успела создать модель");
            }
            api->log("6GTA admin: ped control transfer timed out");
            release();
            afterRestore = 0;
            return false;
        }
        if (hasPed(skinTarget)) return false;
        const auto cached = requestedModel ? cachedPreview({requestedModel, requestedOutfit}) : shvi_entity_ref{};
        auto target = previewRollback ? previewOrigin : restoreSkin ? originalPed : hasPed(cached) ? cached : candidate;
        if (!hasPed(target) || !hasPed(player)) return false;
        if (!restoreSkin && playerModel(target) != requestedModel) {
            remote.discardSkin();
            admin.skinStatus("Игра загрузила другую модель");
            release();
            return false;
        }
        if (!restoreSkin && (requestedModel != previewSelection || requestedOutfit != previewOutfitSelection)) {
            remote.discardSkin();
            release();
            return false;
        }
        capturePosition(player);
        game::ENTITY::SET_ENTITY_VISIBLE(target, false);
        game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(target, position, true, false, false, 0.f);
        game::ENTITY::SET_ENTITY_HEADING(target, heading);
        skinTarget = target;
        shvi::invoke<std::uint64_t>(controlTransferNative(), game::PLAYER::GET_PLAYER_INDEX(),
                                    target.lo, target.hi, true, false, false);
        api->log("6GTA admin: requesting player control and camera transfer");
        return false;
    }

    static constexpr std::uint32_t jason = 0x072B3FF4u, lucia = 0xD058819Fu;
    static std::uint32_t activeCharacter() {
        return game::PLAYER::VI_GET_PLAYER_CHARACTER_HASH(game::PLAYER::GET_PLAYER_INDEX());
    }
    static std::uint64_t playerModel(shvi_entity_ref player) {
        return shvi::invoke<std::uint64_t>(shvi_engine_hash("GET_ENTITY_MODEL"), player.lo, player.hi);
    }
    void capturePosition(shvi_entity_ref player) {
        position = game::ENTITY::GET_ENTITY_COORDS(player, true);
        heading = game::ENTITY::GET_ENTITY_HEADING(player);
    }
    std::uint32_t original{}, requested{};
    std::uint32_t afterRestore{};
    std::uint64_t task{}, pin{}, deadline{}, nextPlacement{}, requestedModel{}, nextPark{};
    std::uint64_t previewSelection{}, previewAttempt{}, nextRollback{};
    std::uint32_t activeOutfit{}, requestedOutfit{}, previewOutfitSelection{}, previewOriginOutfit{};
    shvi_entity_ref originalPed{}, skinTarget{}, previewOrigin{};
    shvi_entity_ref confirmedPed{};
    online::Appearance confirmedLook{};
    std::uint32_t confirmedObservedOutfit{};
    game::Vec3 position{};
    float heading{};
    bool restoreSkin{}, previewRollback{}, previewConfirm{};
};

const char* teleportTo(shvi_entity_ref player, const game::Vec3& origin, online::LocalBridge& bridge,
                       online::WorldState& world, online::Pose destination, float rise, bool waypoint) {
    shvi_entity_ref vehicle{};
    bool boat = false;
    if (game::PED::IS_PED_IN_ANY_VEHICLE(player, false, false, false)) {
        const auto* api = shvi::api();
        for (const char* name : {"GET_VEHICLE_PED_IS_USING", "GET_PED_IN_VEHICLE_SEAT", "GET_ENTITY_MODEL",
                                 "SET_ENTITY_VELOCITY", "SET_VEHICLE_ON_GROUND_PROPERLY",
                                 "IS_THIS_MODEL_A_TRAIN", "IS_THIS_MODEL_A_BOAT", "GET_WATER_HEIGHT_NO_WAVES"}) {
            if (!api->native_exists(shvi_engine_hash(name))) return "Телепорт транспорта недоступен в этой сборке";
        }
        vehicle = game::PED::GET_VEHICLE_PED_IS_USING(player, false);
        if ((!vehicle.lo && !vehicle.hi) || !game::ENTITY::DOES_ENTITY_EXIST(vehicle) ||
            !samePlayer(game::VEHICLE::GET_PED_IN_VEHICLE_SEAT(vehicle, -1), player)) {
            return "Для телепорта транспорта займи место водителя";
        }
        const auto model = game::ENTITY::GET_ENTITY_MODEL(vehicle);
        if (game::VEHICLE::IS_THIS_MODEL_A_TRAIN(model)) return "Телепорт поезда недоступен";
        boat = game::VEHICLE::IS_THIS_MODEL_A_BOAT(model);
        if (waypoint) destination.heading = worldPose(vehicle, origin).heading;
    }
    if (!waypoint) destination.x += (vehicle.lo || vehicle.hi) ? 5.f : 1.6f;
    if (!spawnPlayer(player, origin, destination, bridge, true, rise, &world, 32'000, vehicle, boat)) {
        return "Не удалось найти безопасное место для телепорта";
    }
    if (!bridge.teleport(worldPose((vehicle.lo || vehicle.hi) ? vehicle : player, origin))) {
        return "Телепорт не удалось передать серверу";
    }
    return waypoint ? "Телепорт к метке выполнен" : "Телепорт к игроку выполнен";
}

const char* teleportToMapMarker(shvi_entity_ref player, const game::Vec3& origin,
                                online::LocalBridge& bridge, online::WorldState& world) {
    if (!game::HUD::IS_WAYPOINT_ACTIVE()) return "Поставь метку на карте M";
    const auto waypoint = game::MAP::_GET_WAYPOINT_COORDS();
    const auto start = worldPose(player, origin);
    const auto hasAltitude = std::isfinite(waypoint.z) && waypoint.z != 0.f;
    const online::Pose destination{waypoint.x - origin.x, waypoint.y - origin.y,
                                   hasAltitude ? waypoint.z - origin.z : start.z, start.heading};
    if (!std::isfinite(destination.x) || !std::isfinite(destination.y) ||
        std::abs(destination.x) > 50000.f || std::abs(destination.y) > 50000.f) return "Метка за пределами карты";
    return teleportTo(player, origin, bridge, world, destination, hasAltitude ? 4.f : 90.f, true);
}

class VoiceControl {
public:
    void suspend() { talking = false; }
    void update(bool available, bool ready, online::LocalBridge& bridge) {
        DWORD foreground{};
        GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
        const bool focused = foreground == GetCurrentProcessId();
        const bool caps = focused && (GetAsyncKeyState(VK_CAPITAL) & 0x8000);
        const bool shift = focused && (GetAsyncKeyState(VK_SHIFT) & 0x8000);
        const bool toggle = available && caps && shift && !chord;
        if (toggle) {
            shout = !shout;
            chord = true;
        }
        if (!caps) chord = false;
        const bool pressed = available && caps && !chord;
        if ((pressed != talking || toggle) && bridge.pushToTalk(pressed, shout)) talking = pressed;

        drawing::EngineBackend hud;
        constexpr float left = .141f, top = .775f, size = .022f;
        const auto aspect = online::voiceAspect();
        const ui::Color color = !ready ? ui::Color{255,255,255,255} : shout ? ui::Color{255,140,188,255} :
                                talking ? ui::Color{173,255,223,255} : ui::Color{250,247,252,238};
        online::drawVoiceIcon(hud, !ready ? online::VoiceIcon::muted : shout ? online::VoiceIcon::shout :
                             online::VoiceIcon::normal, left, top, size, aspect, color);
        if (ready && shout) {
            ui::DrawCmd label;
            label.kind = ui::DrawCmd::Text;
            label.text = "КРИК";
            label.scale = .43f;
            label.font = ui::font::Bold;
            label.x = left + size / aspect + .004f;
            label.y = top - .003f;
            label.color = color;
            hud.Draw(label);
        }
    }

private:
    bool chord{}, shout{}, talking{};
};

void reportMovement(shvi_entity_ref player, const game::Vec3& origin, online::LocalBridge& bridge) {
    const auto* api = shvi::api();
    const bool renderPeers = online::RemotePlayers::supported();
    const bool allowAdmin = enabled(L"SIXGTA_BRIDGE_ADMIN") && online::AdminPanel::supported();
    const bool groundSpawns = allowAdmin && renderPeers && online::RemotePlayers::groundSpawnsSupported();
    const bool allowBots = groundSpawns && enabled(L"SIXGTA_BRIDGE_BOTS") &&
        api->native_exists(shvi_engine_hash("PLACE_ENTITY_ON_GROUND_PROPERLY")) &&
        api->native_exists(shvi_engine_hash("FREEZE_ENTITY_POSITION"));
    const bool allowHelicopter = groundSpawns && online::RemotePlayers::helicopterSupported();
    const bool allowVehicles = groundSpawns && online::RemotePlayers::vehicleCatalogSupported() &&
        api->native_exists(shvi_engine_hash("POINT_CAM_AT_COORD"));
    const bool allowPlayerTeleport = enabled(L"SIXGTA_BRIDGE_ADMIN") && enabled(L"SIXGTA_BRIDGE_TELEPORT") &&
        online::RemotePlayers::groundSpawnsSupported() &&
        api->native_exists(shvi_engine_hash("PLACE_ENTITY_ON_GROUND_PROPERLY")) &&
        api->native_exists(shvi_engine_hash("FREEZE_ENTITY_POSITION")) &&
        api->native_exists(shvi_engine_hash("IS_PED_IN_ANY_VEHICLE"));
    const bool allowMapTeleport = allowPlayerTeleport &&
        api->native_exists(shvi_engine_hash("IS_WAYPOINT_ACTIVE")) &&
        api->native_exists(shvi_engine_hash("_GET_WAYPOINT_COORDS"));
    const bool damageControl = allowAdmin &&
        api->native_exists(shvi_engine_hash("GET_ENTITY_CAN_BE_DAMAGED")) &&
        api->native_exists(shvi_engine_hash("SET_ENTITY_CAN_BE_DAMAGED"));
    online::WantedProtection wanted(allowAdmin);
    const bool staminaControl = allowAdmin && api->native_exists(shvi_engine_hash("_RESTORE_PED_STAMINA")) &&
        api->native_exists(shvi_engine_hash("_GET_PED_MAX_STAMINA"));
    AvatarSwitch avatar;
    online::Appearance requestedSkin{};
    bool requestedSkinPending{};
    const bool avatarAuthorized = allowAdmin && enabled(L"SIXGTA_BRIDGE_AVATAR");
    const bool allowSkins = avatarAuthorized && renderPeers && AvatarSwitch::skinsSupported();
    const bool allowAvatar = avatarAuthorized && (allowSkins || avatar.supported());
    if (allowSkins) api->log("6GTA admin: NPC skin catalog enabled");
    const bool worldSettings = enabled(L"SIXGTA_BRIDGE_WORLD_SETTINGS");
    const bool observeAppearance = enabled(L"SIXGTA_BRIDGE_OBSERVED_APPEARANCE");
    const bool chatEnabled = enabled(L"SIXGTA_BRIDGE_CHAT");
    const bool voiceEnabled = enabled(L"SIXGTA_BRIDGE_VOICE");
    const bool suppressChatInput = chatEnabled && api->native_exists(shvi_engine_hash("DISABLE_CONTROL_ACTION"));
    const bool canDisableFocus = enabled(L"SIXGTA_ONLINE_WORLD_TEST") &&
        api->native_exists(shvi_engine_hash("IS_SPECIAL_ABILITY_ENABLED")) &&
        api->native_exists(shvi_engine_hash("_SPECIAL_ABILITY_SET_DISABLED"));
    online::AdminPanel admin(allowAdmin, allowBots, allowHelicopter, worldSettings, allowSkins,
                             allowMapTeleport, damageControl, wanted.supported(), staminaControl, allowVehicles);
    online::AdminPanel::enableInput(admin.hasItems());
    online::RemotePlayers remote(player, origin);
    online::BotTerrainSurvey botTerrain;
    const bool terrainSurvey=renderPeers && online::RemotePlayers::groundSpawnsSupported();
    online::WorldObjects worldObjects(renderPeers && enabled(L"SIXGTA_BRIDGE_PROPS"));
    online::WorldIdOverlay ids;
    std::vector<online::WorldIdLabel> idLabels;
    bool idsRequested{};
    online::Snapshot snapshot;
    online::SessionEvents sessionEvents;
    online::SessionPanel sessionPanel;
    MenuKeys keys;
    OnlineMouse mouse;
    VoiceControl voice;
    WorldEnvironment environment;
    online::WorldState world;
    std::uint64_t nextPose{};
    std::uint64_t nextAppearanceCheck{};
    online::Appearance lastAppearance{}, previousAppearance{};
    std::uint64_t nextAppearanceReport{};
    std::uint64_t teleportMessageUntil{};
    const char* teleportMessage{};
    bool buffered{};
    shvi_entity_ref damageProtected{};
    bool previouslyDamageable{};
    std::uint64_t nextStaminaRefill{};
    shvi_entity_ref frozenEntity{};
    bool releaseRequested{};
    const bool canReadVehicle = api->native_exists(shvi_engine_hash("GET_VEHICLE_PED_IS_USING")) &&
        api->native_exists(shvi_engine_hash("IS_PED_IN_ANY_VEHICLE"));
    const bool canFreeze = api->native_exists(shvi_engine_hash("FREEZE_ENTITY_POSITION"));
    const auto occupiedVehicle = [&]() -> shvi_entity_ref {
        if (!canReadVehicle || !game::PED::IS_PED_IN_ANY_VEHICLE(player, false, false, false)) return {};
        const auto vehicle = game::PED::GET_VEHICLE_PED_IS_USING(player, false);
        return (vehicle.lo || vehicle.hi) && game::ENTITY::DOES_ENTITY_EXIST(vehicle) ? vehicle : shvi_entity_ref{};
    };
    const bool canCheckFreeze = api->native_exists(shvi_engine_hash("_IS_ENTITY_FROZEN"));
    const auto unfreezeEntity = [&]() {
        if (!frozenEntity.lo && !frozenEntity.hi) return true;
        if (online::owner_tick() != SHVI_OK) return false;
        if (game::ENTITY::DOES_ENTITY_EXIST(frozenEntity)) {
            if (!releaseRequested || !canCheckFreeze || game::ENTITY::_IS_ENTITY_FROZEN(frozenEntity)) {
                game::ENTITY::FREEZE_ENTITY_POSITION(frozenEntity, false);
                releaseRequested = true;
                if (canCheckFreeze) return false;
            }
        }
        frozenEntity = {};
        releaseRequested = false;
        return true;
    };
    const auto updateProtections = [&](bool current) {
        const bool blockDamage = current && admin.damageDisabled();
        const bool refillStamina = current && admin.infiniteStamina();
        if (!refillStamina) nextStaminaRefill = 0;
        if (!blockDamage && !refillStamina && !damageProtected.lo && !damageProtected.hi) return;
        if (online::owner_tick() != SHVI_OK) return;
        if ((damageProtected.lo || damageProtected.hi) && (!blockDamage || !samePlayer(damageProtected, player))) {
            if (game::ENTITY::DOES_ENTITY_EXIST(damageProtected)) {
                game::ENTITY::SET_ENTITY_CAN_BE_DAMAGED(damageProtected, previouslyDamageable);
            }
            damageProtected = {};
        }
        if (blockDamage) {
            const bool damageable = game::ENTITY::GET_ENTITY_CAN_BE_DAMAGED(player);
            if (!samePlayer(damageProtected, player)) {
                previouslyDamageable = damageable;
                damageProtected = player;
            }
            if (damageable) game::ENTITY::SET_ENTITY_CAN_BE_DAMAGED(player, false);
        }
        const auto now = GetTickCount64();
        if (refillStamina && now >= nextStaminaRefill) {
            const auto maximum = game::PED::_GET_PED_MAX_STAMINA(player);
            if (std::isfinite(maximum) && maximum > 0) game::PED::_RESTORE_PED_STAMINA(player, maximum);
            nextStaminaRefill = now + 100;
        }
    };
    while (!api->is_blocked() && bridge.poll()) {
        online::OwnerTickScope ownerTickScope;
        if (bridge.readSnapshot(snapshot, worldSettings ? &world : nullptr, &sessionEvents) && renderPeers) remote.accept(snapshot);
        if (allowAvatar && avatar.update(player, admin, bridge, remote)) {
            if (remote.awaitingPvpRespawn(bridge,sessionEvents.self)) remote.resumePvpPlayer(player);
            else remote.setLocal(player);
        }
        const auto activePlayer=game::PLAYER::PLAYER_PED_ID();
        bool current = samePlayer(player,activePlayer) && game::ENTITY::DOES_ENTITY_EXIST(player);
        if (current && allowSkins) {
            online::Appearance request{};
            if (bridge.consumeSkinRequest(request)) {
                requestedSkin = request;
                requestedSkinPending = true;
            }
            if (requestedSkinPending) {
                if (requestedSkin.model == 0x6B13B6B43F959856ull) avatar.start(online::AdminPanel::Action::lucia,player,admin);
                else if (requestedSkin.model == 0xFBF1DAE41545B75Dull) avatar.start(online::AdminPanel::Action::jason,player,admin);
                else avatar.chooseSkin(requestedSkin.model,requestedSkin.outfit,true,player,origin,admin,bridge,remote);
                const auto applied = avatar.committedAppearance(player);
                if (!avatar.waiting() && applied.model == requestedSkin.model && applied.outfit == requestedSkin.outfit) {
                    requestedSkinPending = false;
                }
            }
        }
        if (!current && !avatar.waiting() && remote.awaitingPvpRespawn(bridge,sessionEvents.self)) {
            if (!(activePlayer.lo || activePlayer.hi) || !game::ENTITY::DOES_ENTITY_EXIST(activePlayer)) {
                api->script_wait(0);
                continue;
            }
            player=activePlayer;
            remote.resumePvpPlayer(player);
            current=true;
        }
        if (!current && !avatar.waiting()) break;
        if (current) {
            if (canDisableFocus && game::PLAYER::IS_SPECIAL_ABILITY_ENABLED(player, 0)) {
                game::PLAYER::_SPECIAL_ABILITY_SET_DISABLED(player, 0, true);
            }
            if (suppressChatInput) online::SessionPanel::suppressGameplayInput();
            mouse.update();
        }
        if (sessionEvents.reconnecting) {
            worldObjects.reset();
            if (!buffered) {
                buffered = true;
                sessionPanel.suspend();
                if (allowAdmin) {
                    admin.close();
                    admin.resetTransientProtections();
                }
                online::AdminPanel::enableInput(false);
                mouse.setPointer(false);
                remote.resetMelee();
                voice.suspend();
                environment.release();
                world = {};
                teleportMessage = nullptr;
                remote.prepareReconnect(current ? occupiedVehicle() : shvi_entity_ref{});
            }
            if (allowVehicles) {
                const char* ignoredStatus{};
                bool ignoredSpawn{};
                remote.updateVehiclePreview(0, 0, 0.f, false, false, ignoredStatus, ignoredSpawn);
            }
            const bool resuming = sessionEvents.canResume;
            if (current && !avatar.waiting() && online::owner_tick() == SHVI_OK) {
                const auto vehicle = occupiedVehicle();
                const auto entity = (vehicle.lo || vehicle.hi) ? vehicle : player;
                if (canFreeze && !samePlayer(frozenEntity, entity) && unfreezeEntity()) {
                    game::ENTITY::FREEZE_ENTITY_POSITION(entity, true);
                    frozenEntity = entity;
                }
                if (resuming) {
                    sessionEvents.canResume = false;
                    if (!bridge.spawned(avatar.committedAppearance(player))) bridge.resumeFailed();
                }
            }
            updateProtections(false);
            wanted.update(admin.wantedDisabled(), current ? player : shvi_entity_ref{});
            drawReconnect(resuming);
            api->script_wait(0);
            continue;
        }
        if (buffered && !unfreezeEntity()) {
            api->script_wait(0);
            continue;
        }
        if (buffered) {
            buffered = false;
            api->log("6GTA online: reconnect buffer released; resuming position updates");
            lastAppearance = previousAppearance = {};
            nextAppearanceReport = 0;
            nextAppearanceCheck = 0;
            if (current) {
                const auto vehicle = occupiedVehicle();
                bridge.sendPose(worldPose((vehicle.lo || vehicle.hi) ? vehicle : player, origin));
                nextPose = GetTickCount64() + 50;
            }
            remote.finishReconnect();
            online::AdminPanel::enableInput(admin.hasItems());
        }
        const bool canTeleport = allowPlayerTeleport && current && !avatar.waiting();
        if (teleportMessage && GetTickCount64() < teleportMessageUntil) {
            drawing::EngineBackend hud;
            text(hud, teleportMessage, .84f, .32f, ui::font::Bold, {248, 247, 252, 255});
        }
        if (worldSettings && current) {
            environment.update(world);
            admin.setWorldState(world);
        }
        // Consume confirmed hits before an accidentally killed visual replica can be removed.
        if (renderPeers && current && !avatar.waiting()) {
            const bool canAttack=!admin.isOpen() && !online::SessionPanel::active() && game::CAM::IS_GAMEPLAY_CAM_RENDERING();
            remote.updateMelee(bridge,sessionEvents,canAttack,admin.damageDisabled());
        }
        if (renderPeers && current) remote.update(bridge);
        if (renderPeers && current) worldObjects.update(bridge, player, origin);
        if (terrainSurvey && current) botTerrain.update(bridge,player,origin,GetTickCount64());
        if (allowAdmin) {
            keys.update(online::SessionPanel::active());
            admin.setPlayerPosition(current ? std::optional{game::ENTITY::GET_ENTITY_COORDS(player, true)} : std::nullopt);
            admin.updateNpcCatalog(sessionEvents);
            const auto action = admin.update(bridge);
            using Action = online::AdminPanel::Action;
            shvi_entity_ref preview{};
            if (allowVehicles) {
                const auto selection = current && !avatar.waiting() ? admin.selectedVehicle() :
                    online::AdminPanel::VehicleSelection{};
                const char* status{};
                bool spawned{};
                preview = remote.updateVehiclePreview(selection.model, selection.appearance, selection.distance, selection.water,
                    action == Action::spawnVehicle, status, spawned);
                if (spawned) {
                    admin.close();
                    admin.spawnStatus(status);
                    teleportMessage = status;
                    teleportMessageUntil = GetTickCount64() + 4500;
                } else if (status) {
                    admin.skinStatus(status);
                }
            }
            admin.updatePortrait(current ? player : shvi_entity_ref{}, preview);
            switch (action) {
                case Action::mapTeleport:
                    if (current && !avatar.waiting()) {
                        admin.close();
                        teleportMessage = teleportToMapMarker(player, origin, bridge, world);
                        teleportMessageUntil = GetTickCount64() + 4500;
                    }
                    break;
                default: break;
            }
            if (action == online::AdminPanel::Action::addBot && current) admin.spawnStatus(remote.addBot());
            if (action == online::AdminPanel::Action::addHelicopter && current) admin.spawnStatus(remote.addHelicopter());
            if (allowSkins) {
                avatar.chooseSkin(admin.selectedSkin(), admin.selectedOutfit(), action == Action::applySkin,
                    player, origin, admin, bridge, remote);
            }
            if (action == online::AdminPanel::Action::removeBots) {
                remote.removeBots(bridge);
                admin.spawnStatus(nullptr);
            }
            if (allowAvatar && current) avatar.start(action, player, admin);
        }
        updateProtections(current);
        wanted.update(admin.wantedDisabled(), current ? player : shvi_entity_ref{});
        const bool gameplay = current && !admin.isOpen() && game::CAM::IS_GAMEPLAY_CAM_RENDERING();
        sessionPanel.setAvailable(gameplay && chatEnabled, gameplay && sessionEvents.capacity);
        if (auto destination = sessionPanel.drawAndUpdate(sessionEvents, bridge, allowPlayerTeleport, canTeleport)) {
            teleportMessage = teleportTo(player, origin, bridge, world, *destination, 6.f, false);
            teleportMessageUntil = GetTickCount64() + 4500;
        }
        mouse.setPointer(admin.wantsPointer() || sessionPanel.wantsPointer(allowPlayerTeleport));
        if (current && (allowBots || allowHelicopter)) {
            if (const auto* status = remote.updateGroundSpawns(bridge)) admin.spawnStatus(status);
        }
        if (voiceEnabled) {
            for (const auto& [id, shout] : sessionEvents.speakers) remote.markSpeaker(id, shout);
            sessionEvents.speakers.clear();
            voice.update(gameplay && !online::SessionPanel::active(), sessionEvents.microphoneReady, bridge);
        }
        const auto now = GetTickCount64();
        const bool showIds = allowAdmin && admin.showsObjectIds();
        if (renderPeers && !showIds) remote.drawNames(voiceEnabled);
        if (showIds != idsRequested && bridge.showObjectIds(showIds)) idsRequested = showIds;
        if (showIds && gameplay && !online::SessionPanel::active() && online::owner_tick() == SHVI_OK) {
            idLabels.clear();
            if (!sessionEvents.self.empty()) {
                idLabels.push_back({player, sessionEvents.self, 1.2f, "Я (в сети)", online::WorldIdKind::player});
            }
            remote.collectObjectIds(bridge, sessionEvents, idLabels);
            worldObjects.collectObjectIds(bridge, sessionEvents, idLabels);
            ids.draw(idLabels, now);
        }
        if (observeAppearance && current && !avatar.waiting() && now >= nextAppearanceCheck &&
            online::owner_tick() == SHVI_OK) {
            nextAppearanceCheck = now + 500;
            const auto appearance = avatar.committedAppearance(player);
            if (appearance.model && appearance.outfit &&
                appearance.model == previousAppearance.model && appearance.outfit == previousAppearance.outfit &&
                (appearance.model != lastAppearance.model || appearance.outfit != lastAppearance.outfit || now >= nextAppearanceReport) &&
                bridge.sendAvatar(appearance, true)) {
                if (appearance.model != lastAppearance.model || appearance.outfit != lastAppearance.outfit) {
                    char message[128];
                    std::snprintf(message, sizeof(message), "6GTA online: local appearance model=%016llx outfit=%08x",
                        static_cast<unsigned long long>(appearance.model), appearance.outfit);
                    api->log(message);
                }
                lastAppearance = appearance;
                nextAppearanceReport = now + 5000;
            }
            previousAppearance = appearance;
        }
        if (current && !avatar.waiting() && now >= nextPose) {
            const auto vehicle = occupiedVehicle();
            bridge.sendPose(worldPose((vehicle.lo || vehicle.hi) ? vehicle : player, origin));
            nextPose = now + 50;
        }
        api->script_wait(0);
    }
    online::AdminPanel::enableInput(false);
    sessionPanel.setAvailable(false, false);
    mouse.setPointer(false);
    if (!api->is_blocked()) {
        updateProtections(false);
        wanted.update(false, {});
        unfreezeEntity();
        avatar.clearPreviews(remote);
        avatar.release();
        environment.release();
    }
    if (renderPeers || allowAdmin || frozenEntity.lo || frozenEntity.hi) {
        const auto deadline = GetTickCount64() + 4000;
        while (!api->is_blocked() && GetTickCount64() < deadline) {
            const bool cameraClosed = !allowAdmin || admin.close();
            const bool peersCleared = !renderPeers || remote.clear();
            const bool propsCleared = worldObjects.reset(true);
            const bool wantedReleased = wanted.update(false, {});
            if (unfreezeEntity() && cameraClosed && peersCleared && propsCleared && wantedReleased) break;
            api->script_wait(0);
        }
    }
}

void stageCharacter(void*) {
    const auto* api = shvi::api();
    const bool directWorld = enabled(L"SIXGTA_ONLINE_WORLD_TEST");
    const bool visiblePreview = directWorld && enabled(L"SIXGTA_ONLINE_VISIBLE_PREVIEW");
    const auto has = [api](const char* name) { return api->native_exists(shvi_engine_hash(name)) != 0; };
    for (const char* name : {
        "PLAYER_PED_ID", "DOES_ENTITY_EXIST", "GET_ENTITY_COORDS", "IS_ENTITY_ON_SCREEN",
        "IS_GAMEPLAY_CAM_RENDERING", "GET_GAMEPLAY_CAM_COORD",
        "UI_DRAW_TEXT", "UI_DRAW_RECT", "UI_DISABLE_MENU_CONTROLS",
    }) {
        if (!has(name)) {
            api->log(name);
            api->log("6GTA character scene: required native unavailable");
            return;
        }
    }

    shvi_entity_ref player{};
    shvi_entity_ref stablePlayer{};
    int stableFrames = 0;
    game::Vec3 position{}, cameraPosition{};
    const auto canReadCinematic = has("IS_CINEMATIC_CAM_RENDERING");
    const auto started = GetTickCount64();
    auto nextDiagnostic = started + 30'000;
    for (int attempt = 0; !api->is_blocked(); ++attempt) {
        if (attempt == 400) {
            if (!directWorld) break;
            api->log("6GTA online world: still waiting for the playable avatar and gameplay camera");
        }
        player = game::PLAYER::PLAYER_PED_ID();
        const bool present = (player.lo || player.hi) && game::ENTITY::DOES_ENTITY_EXIST(player);
        const bool gameplayCamera = present && game::CAM::IS_GAMEPLAY_CAM_RENDERING();
        const bool screenVisible = gameplayCamera && game::ENTITY::IS_ENTITY_ON_SCREEN(player);
        const auto now = GetTickCount64();
        if (directWorld && now >= nextDiagnostic) {
            const int cinematicCamera = canReadCinematic ? game::CAM::IS_CINEMATIC_CAM_RENDERING() : -1;
            char diagnostic[192]{};
            std::snprintf(diagnostic, sizeof(diagnostic),
                "6GTA online world: entry pending %llums, player=%d gameplayCamera=%d cinematicCamera=%d onScreen=%d stableFrames=%d",
                static_cast<unsigned long long>(now - started), present, gameplayCamera, cinematicCamera,
                screenVisible, stableFrames);
            api->log(diagnostic);
            nextDiagnostic = now + 30'000;
        }
        if (screenVisible) {
            position = game::ENTITY::GET_ENTITY_COORDS(player, true);
            cameraPosition = game::CAM::GET_GAMEPLAY_CAM_COORD();
            const auto viewDistance = std::hypot(cameraPosition.x - position.x, cameraPosition.y - position.y,
                cameraPosition.z - position.z);
            if (std::isfinite(viewDistance) && viewDistance >= 1.f && viewDistance <= 12.f) {
                if (!samePlayer(player, stablePlayer)) stableFrames = 0;
                stablePlayer = player;
                if (++stableFrames == 12) break;
                api->script_wait(250);
                continue;
            }
        }
        stableFrames = 0;
        player = {};
        api->script_wait(250);
    }
    if (api->is_blocked()) return;
    if (stableFrames != 12) {
        api->log("6GTA character scene: playable avatar did not enter the gameplay camera");
        return;
    }

    game::Vec3 origin{};
    const bool requirePeers = enabled(L"SIXGTA_BRIDGE_WORLD_PRESENCE");
    const auto bridgeSupported = has("SET_ENTITY_COORDS_NO_OFFSET") && has("GET_ENTITY_HEADING") &&
        has("SET_ENTITY_HEADING") && has("REQUEST_COLLISION_AT_COORD") &&
        has("HAS_COLLISION_LOADED_AROUND_ENTITY") &&
        ((!requirePeers && visiblePreview) || online::RemotePlayers::supported());
    if (directWorld) {
        char diagnostic[160]{};
        std::snprintf(diagnostic, sizeof(diagnostic), "6GTA online world: active avatar at %.3f,%.3f,%.3f",
                      position.x, position.y, position.z);
        api->log(diagnostic);
        const bool originConfigured = readWorldOrigin(origin);
        const bool calibrating = enabled(L"SIXGTA_ONLINE_CALIBRATE_ORIGIN");
        if (!originConfigured && !calibrating) return;
        online::LocalBridge bridge;
        if (!bridgeSupported || !bridge.openFromEnvironment(true)) {
            api->log("6GTA online world: local bridge unavailable");
            return;
        }
        online::Pose spawn;
        for (int attempt = 0; (requirePeers || attempt < 160) && !api->is_blocked() && bridge.poll(); ++attempt) {
            if (bridge.readSpawn(spawn)) {
                if (!originConfigured) {
                    origin = {position.x - spawn.x, position.y - spawn.y, position.z - spawn.z, 0.f};
                    std::snprintf(diagnostic, sizeof(diagnostic), "6GTA online world: calibrated origin %.3f,%.3f,%.3f",
                                  origin.x, origin.y, origin.z);
                    api->log(diagnostic);
                }
                while (!enterOnlineWorld(player, origin, spawn, bridge)) {
                    if (!requirePeers || api->is_blocked() || !bridge.poll()) {
                        api->log("6GTA online world: failed to spawn at server position");
                        return;
                    }
                    api->log("6GTA online world: retrying initial spawn after streaming delay");
                    do {
                        api->script_wait(250);
                        if (api->is_blocked() || !bridge.poll()) return;
                        online::Snapshot snapshot;
                        bridge.readSnapshot(snapshot);
                        player = game::PLAYER::PLAYER_PED_ID();
                    } while (!(player.lo || player.hi) || !game::ENTITY::DOES_ENTITY_EXIST(player) ||
                             !game::CAM::IS_GAMEPLAY_CAM_RENDERING());
                }
                api->log("6GTA online world: local player ready for the online session");
                // A server spawn does not prove that the title left its story scenario.
                // Keep this diagnostic run covered until the title can start a freeroam scene.
                reportMovement(player, origin, bridge);
                return;
            }
            api->script_wait(50);
        }
        api->log("6GTA online world: server spawn unavailable");
        return;
    }

    const auto candidate = previewOutfit();
    std::uint32_t original{};
    if (candidate && has("GET_PLAYER_INDEX") && has("VI_GET_PLAYER_CHARACTER_HASH") &&
        has("_GET_PERSCHAR_OUTFIT") && has("VI_PED_APPLY_OUTFIT")) {
        const auto character = game::PLAYER::VI_GET_PLAYER_CHARACTER_HASH(game::PLAYER::GET_PLAYER_INDEX());
        if (character) original = game::PERSCHAR::_GET_PERSCHAR_OUTFIT(static_cast<std::uint32_t>(character));
    }
    const bool mayPreview = original && original != candidate;
    bool alternate = false;
    ULONGLONG nextChange = 0;
    const char* feedback = nullptr;
    const auto apply = [player](std::uint32_t outfit) {
        return shvi::invoke<std::int32_t>(shvi_engine_hash("VI_PED_APPLY_OUTFIT"), player.lo, player.hi, outfit, true);
    };
    online::LocalBridge bridge;
    bool bridgeOpen = readWorldOrigin(origin) && bridgeSupported && bridge.openFromEnvironment();
    bool joining = false;
    bool joined = false;
    online::Pose spawn;
    MenuKeys keys;

    sceneVisible.store(true);
    drawScene(mayPreview, alternate, bridgeOpen, feedback);
    showWorld.store(true);
    api->log("6GTA character scene: gameplay camera active, panel submitted");
    while (!exitScene.load() && !api->is_blocked() && samePlayer(player, game::PLAYER::PLAYER_PED_ID()) &&
           game::ENTITY::DOES_ENTITY_EXIST(player) && game::CAM::IS_GAMEPLAY_CAM_RENDERING()) {
        keys.update();
        if (exitScene.load()) break;
        drawing::DisableMenuControls();
        if (bridgeOpen && !bridge.poll()) {
            bridgeOpen = false;
            feedback = "Связь с лаунчером потеряна";
        }
        if (enterWorld.exchange(false) && bridgeOpen && !joining) {
            joining = bridge.enter();
            feedback = joining ? "Подключение…" : "Не удалось начать подключение";
        }
        if (joining && bridgeOpen && bridge.readSpawn(spawn)) {
            joined = enterOnlineWorld(player, origin, spawn, bridge);
            if (joined) break;
            if (!api->is_blocked() && samePlayer(player, game::PLAYER::PLAYER_PED_ID()) &&
                game::ENTITY::DOES_ENTITY_EXIST(player)) {
                game::STREAMING::REQUEST_COLLISION_AT_COORD(position);
                game::ENTITY::SET_ENTITY_COORDS_NO_OFFSET(player, position, true, false, false, 0.f);
            }
            bridgeOpen = false;
            feedback = "Точка появления недоступна";
        }
        const auto now = GetTickCount64();
        if (preview.exchange(false) && mayPreview && now >= nextChange) {
            nextChange = now + 1000;
            if (apply(alternate ? original : candidate) == 1) {
                alternate = !alternate;
                feedback = nullptr;
                api->log(alternate ? "6GTA character scene: preview accepted" : "6GTA character scene: outfit restored");
            } else {
                feedback = "Этот комплект недоступен персонажу";
            }
        }
        drawScene(mayPreview, alternate, bridgeOpen && !joining, feedback);
        api->script_wait(0);
    }
    sceneVisible.store(false);
    if (!joined || api->is_blocked()) showWorld.store(false);
    if (api->is_blocked()) return;
    while (!joined && alternate && GetTickCount64() < nextChange && !api->is_blocked()) api->script_wait(50);
    if (api->is_blocked()) return;
    if (!joined && alternate && samePlayer(player, game::PLAYER::PLAYER_PED_ID()) && game::ENTITY::DOES_ENTITY_EXIST(player)) {
        if (apply(original) == 1) api->log("6GTA character scene: outfit restored on exit");
    }
    if (joined) {
        reportMovement(player, origin, bridge);
        showWorld.store(false);
    }
}
}

extern "C" SHVI_PLUGIN_EXPORT int shvi_plugin_load(const shvi_api* api) {
    const bool directWorld = enabled(L"SIXGTA_ONLINE_WORLD_TEST");
    if (!enabled(L"SIXGTA_ONLINE_SCENE_TEST") && !directWorld) return SHVI_E_BLOCKED;
    if (!shvi_api_compatible(api) || !SHVI_API_HAS(api, native_exists) || !api->native_exists) return SHVI_E_ABI_MISMATCH;
    if (!online::build_profile::supports(api->game_build())) {
        char diagnostic[128]{};
        std::snprintf(diagnostic, sizeof(diagnostic),
            "6GTA online: unsupported game build %u; required %u", api->game_build(), online::build_profile::game);
        api->log(diagnostic);
        return SHVI_E_UNSUPPORTED;
    }
    shvi::api() = api;
    if (directWorld && enabled(L"SIXGTA_ONLINE_VISIBLE_PREVIEW")) {
        return api->script_register(SHVI_THIS_MODULE, stageCharacter, nullptr);
    }
    if (!SHVI_API_HAS(api, present_register) || !api->present_register) return SHVI_E_ABI_MISMATCH;
    const int cover = api->present_register(coverStartup, nullptr);
    if (cover != SHVI_OK) return cover;
    return api->script_register(SHVI_THIS_MODULE, stageCharacter, nullptr);
}
