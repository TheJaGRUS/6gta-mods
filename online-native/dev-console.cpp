#include "dev-console.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <array>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

namespace {
const shvi_api* api = nullptr;
std::mutex mutex;
std::condition_variable completed;
dev_console::Request request;
bool pending = false, finished = false;
std::uint64_t result[4]{};

void execute() {
    std::lock_guard lock(mutex);
    if (!pending || finished) return;
    if (request.player) {
        api->native_init(shvi_engine_hash("PLAYER_PED_ID"));
        const auto* player = api->native_call();
        const auto lo = player[0], hi = player[1];
        api->native_init(request.hash);
        api->native_push64(lo);
        api->native_push64(hi);
    } else {
        api->native_init(request.hash);
    }
    for (const auto value : request.args) api->native_push64(value);
    std::memcpy(result, api->native_call(), sizeof(result));
    pending = false;
    finished = true;
    completed.notify_all();
}

void fiber(void*) {
    while (!api->is_blocked()) {
        execute();
        api->script_wait(0);
    }
}

std::string response(bool ok, const std::string& detail = {}) {
    char body[2048]{};
    if (!ok) {
        std::snprintf(body, sizeof(body), "{\"ok\":false,\"error\":\"%s\"}", detail.c_str());
        return body;
    }
    std::array<char[17], 4> raw{};
    for (int i = 0; i < 4; ++i)
        std::snprintf(raw[i], sizeof(raw[i]), "%llX", static_cast<unsigned long long>(result[i]));
    float floats[4]{};
    std::memcpy(floats, result, sizeof(floats));
    std::snprintf(body, sizeof(body),
        "{\"ok\":true,\"native\":\"%s\",\"result\":[\"0x%s\",\"0x%s\",\"0x%s\",\"0x%s\"],\"floats\":[%.9g,%.9g,%.9g,%.9g]}",
        request.name.c_str(), raw[0], raw[1], raw[2], raw[3],
        floats[0], floats[1], floats[2], floats[3]);
    return body;
}

void send(SOCKET socket, int status, const std::string& body) {
    char header[256]{};
    const auto text = status == 200 ? "200 OK" : status == 503 ? "503 Unavailable" : "400 Bad Request";
    const int length = std::snprintf(header, sizeof(header),
        "HTTP/1.1 %s\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
        text, body.size());
    ::send(socket, header, length, 0);
    ::send(socket, body.data(), static_cast<int>(body.size()), 0);
}

DWORD WINAPI server(void*) {
    const SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) return 1;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(17995);
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
    if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR || listen(listener, 4) == SOCKET_ERROR) {
        closesocket(listener);
        return 1;
    }
    api->log("6GTA dev console: listening on 127.0.0.1:17995");
    for (;;) {
        const SOCKET client = accept(listener, nullptr, nullptr);
        if (client == INVALID_SOCKET) continue;
        char buffer[8192]{};
        const int size = recv(client, buffer, sizeof(buffer) - 1, 0);
        if (size <= 0) { closesocket(client); continue; }
        const std::string wire(buffer, size);
        const auto start = wire.find(' '), end = wire.find(' ', start + 1);
        dev_console::Request parsed;
        if (start == std::string::npos || end == std::string::npos ||
            !dev_console::parse(wire.substr(start + 1, end - start - 1), parsed)) {
            send(client, 400, response(false, "invalid request"));
            closesocket(client);
            continue;
        }
        std::unique_lock lock(mutex);
        if (pending) {
            lock.unlock();
            send(client, 503, response(false, "previous request is still pending"));
            closesocket(client);
            continue;
        }
        request = std::move(parsed);
        if (!api->native_exists(request.hash)) {
            lock.unlock();
            send(client, 400, response(false, "native is not registered"));
            closesocket(client);
            continue;
        }
        pending = true;
        finished = false;
        const bool done = completed.wait_for(lock, std::chrono::seconds(5), [] { return finished; });
        const std::string body = done ? response(true) : response(false, "native call timed out");
        lock.unlock();
        send(client, done ? 200 : 503, body);
        closesocket(client);
    }
}
}

extern "C" __declspec(dllexport) int shvi_plugin_load(const shvi_api* input) {
    wchar_t enabled[2]{};
    if (GetEnvironmentVariableW(L"SIXGTA_DEV_CONSOLE", enabled, 2) != 1 || enabled[0] != L'1') return SHVI_E_UNSUPPORTED;
    api = input;
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return SHVI_E_FAILED;
    const auto thread = CreateThread(nullptr, 0, server, nullptr, 0, nullptr);
    if (!thread) return SHVI_E_FAILED;
    CloseHandle(thread);
    return api->script_register(SHVI_THIS_MODULE, fiber, nullptr);
}
