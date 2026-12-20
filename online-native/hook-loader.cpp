#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <array>
#include <filesystem>

namespace {
DWORD WINAPI startCore(void*) {
    std::array<wchar_t, 32768> game{};
    const auto size = GetEnvironmentVariableW(L"LARP_GAME_DIR", game.data(), static_cast<DWORD>(game.size()));
    if (!size || size >= game.size()) return ERROR_FILE_NOT_FOUND;
    const auto path = std::filesystem::path(game.data()) / L"shvi" / L"shvi_core.dll";
    if (!path.is_absolute()) return ERROR_BAD_PATHNAME;
    const auto module = LoadLibraryExW(path.c_str(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!module) return GetLastError();
    const auto start = reinterpret_cast<int(*)()>(GetProcAddress(module, "shvi_core_start"));
    if (!start) {
        FreeLibrary(module);
        return ERROR_PROC_NOT_FOUND;
    }
    return start();
}
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    wchar_t online[2]{};
    if (GetEnvironmentVariableW(L"SIXGTA_BRIDGE_WORLD_PRESENCE", online, 2) != 1 || online[0] != L'1') return TRUE;
    DisableThreadLibraryCalls(module);
    const auto thread = CreateThread(nullptr, 0, startCore, nullptr, 0, nullptr);
    if (!thread) return FALSE;
    CloseHandle(thread);
    return TRUE;
}
