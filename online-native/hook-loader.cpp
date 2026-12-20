#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <array>
#include <cstdio>
#include <filesystem>

namespace {
void trace(const char* stage, DWORD code = 0) {
    wchar_t enabled[2]{};
    if (GetEnvironmentVariableW(L"SIXGTA_SHVI_LOADER_TRACE", enabled, 2) != 1 || enabled[0] != L'1') return;
    std::array<wchar_t, 32768> game{};
    const auto size = GetEnvironmentVariableW(L"LARP_GAME_DIR", game.data(), static_cast<DWORD>(game.size()));
    if (!size || size >= game.size()) return;
    const auto path = std::filesystem::path(game.data()) / L"shvi" / L"hook-loader.log";
    const auto file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    char line[256]{};
    const int length = std::snprintf(line, sizeof(line), "%s error=%lu\n", stage, code);
    if (length > 0) WriteFile(file, line, static_cast<DWORD>(length), nullptr, nullptr);
    CloseHandle(file);
}
DWORD WINAPI startCore(void*) {
    std::array<wchar_t, 32768> game{};
    const auto size = GetEnvironmentVariableW(L"LARP_GAME_DIR", game.data(), static_cast<DWORD>(game.size()));
    if (!size || size >= game.size()) {
        trace("game directory", ERROR_FILE_NOT_FOUND);
        return ERROR_FILE_NOT_FOUND;
    }
    trace("game directory ok");
    const auto path = std::filesystem::path(game.data()) / L"shvi" / L"shvi_core.dll";
    if (!path.is_absolute()) {
        trace("core path", ERROR_BAD_PATHNAME);
        return ERROR_BAD_PATHNAME;
    }
    trace("core path ok");
    const auto module = LoadLibraryExW(path.c_str(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!module) {
        const auto error = GetLastError();
        trace("core load", error);
        return error;
    }
    trace("core load ok");
    const auto start = reinterpret_cast<int(*)()>(GetProcAddress(module, "shvi_core_start"));
    if (!start) {
        trace("core start export", ERROR_PROC_NOT_FOUND);
        FreeLibrary(module);
        return ERROR_PROC_NOT_FOUND;
    }
    trace("core start export ok");
    const auto result = start();
    trace("core start returned", static_cast<DWORD>(result));
    return result;
}
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    wchar_t online[2]{};
    if (GetEnvironmentVariableW(L"SIXGTA_BRIDGE_WORLD_PRESENCE", online, 2) != 1 || online[0] != L'1') {
        trace("world presence off");
        return TRUE;
    }
    trace("world presence on");
    DisableThreadLibraryCalls(module);
    const auto thread = CreateThread(nullptr, 0, startCore, nullptr, 0, nullptr);
    if (!thread) return FALSE;
    CloseHandle(thread);
    return TRUE;
}
