#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>

#include "local-bridge.hpp"
#include "world-settings.inc"

#include <array>
#include <charconv>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace online {
namespace {
constexpr std::size_t maxFrame = 32768;
constexpr std::size_t maxMapFrame = 65536;

std::string variable(const char* name) {
    std::array<char, 128> buffer{};
    const auto size = GetEnvironmentVariableA(name, buffer.data(), static_cast<DWORD>(buffer.size()));
    return size && size < buffer.size() ? std::string(buffer.data(), size) : std::string{};
}

bool valid(const Pose& pose) {
    return std::isfinite(pose.x) && std::isfinite(pose.y) && std::isfinite(pose.z) &&
        std::isfinite(pose.heading) && std::abs(pose.x) <= 50000.f && std::abs(pose.y) <= 50000.f &&
        std::abs(pose.z) <= 10000.f && pose.heading >= 0.f && pose.heading < 360.f;
}

bool take(std::string_view& text, std::string_view prefix) {
    if (text.substr(0, prefix.size()) != prefix) return false;
    text.remove_prefix(prefix.size());
    return true;
}

bool number(std::string_view& text, float& value) {
    const auto start = text.data();
    const auto parsed = std::from_chars(start, start + text.size(), value);
    if (parsed.ec != std::errc{}) return false;
    text.remove_prefix(static_cast<std::size_t>(parsed.ptr - start));
    return true;
}

bool integer(std::string_view& text, std::uint64_t& value) {
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (parsed.ec != std::errc{}) return false;
    text.remove_prefix(static_cast<std::size_t>(parsed.ptr - text.data()));
    return true;
}

bool readAmbientCells(std::string_view line, std::vector<AmbientCell>& cells) {
    if (!take(line, "[\"ambientCells\",[")) return false;
    std::vector<AmbientCell> next;
    if (line != "]]") {
        do {
            if (next.size() == 9 || !take(line, "[")) return false;
            AmbientCell cell;
            for (int* coordinate : {&cell.x, &cell.y}) {
                const auto parsed = std::from_chars(line.data(), line.data() + line.size(), *coordinate);
                if (parsed.ec != std::errc{} || *coordinate < -201 || *coordinate > 201) return false;
                line.remove_prefix(static_cast<std::size_t>(parsed.ptr - line.data()));
                if (!take(line, ",")) return false;
            }
            cell.owner = take(line, "1");
            if ((!cell.owner && !take(line, "0")) || !take(line, "]")) return false;
            next.push_back(cell);
        } while (take(line, ","));
    }
    if (line != "]]") return false;
    cells = std::move(next);
    return true;
}

bool quoted(std::string_view& text, std::string& value, std::size_t maximum) {
    if (!take(text, "\"")) return false;
    const auto end = text.find('"');
    if (end > maximum) return false;
    const auto field = text.substr(0, end);
    if (field.find('\\') != std::string_view::npos ||
        field.find_first_of("\r\n\t") != std::string_view::npos) return false;
    value.assign(field);
    text.remove_prefix(end + 1);
    return true;
}

bool poseFields(std::string_view& line, Pose& pose) {
    return number(line, pose.x) && take(line, ",") && number(line, pose.y) && take(line, ",") &&
        number(line, pose.z) && take(line, ",") && number(line, pose.heading) && valid(pose);
}

bool appearanceFields(std::string_view& line, Appearance& result) {
    std::string model;
    std::uint64_t outfit{};
    if (!quoted(line, model, 16) || model.size() != 16 || !take(line, ",") ||
        !integer(line, outfit) || outfit > UINT32_MAX) return false;
    const auto parsed = std::from_chars(model.data(), model.data() + model.size(), result.model, 16);
    if (parsed.ec != std::errc{} || parsed.ptr != model.data() + model.size() || !result.model) return false;
    result.outfit = static_cast<std::uint32_t>(outfit);
    return true;
}

bool parseSnapshot(std::string_view line, Snapshot& frame,bool expanded) {
    if (!take(line, "[\"snapshot\",") || !integer(line, frame.tick) || !take(line, ",[")) return false;
    if (line == "]]") return true;
    std::size_t crowdCount = 0, playerCount = 0;
    do {
        if (frame.count == standardActorCapacity+crowdCapacity) return false;
        auto& peer = frame.peers.emplace_back();
        if (!take(line, "[") || !quoted(line, peer.id, 24) || peer.id.size() != 24 ||
            peer.id.find_first_not_of("0123456789abcdef") != std::string::npos ||
            !take(line, ",") || !quoted(line, peer.name, 40) || peer.name.empty() ||
            !take(line, ",") || !poseFields(line, peer.pose) ||
            !take(line, ",") || !integer(line, peer.sequence)) return false;
        if (take(line, ",")) {
            if (!appearanceFields(line, peer.appearance)) return false;
            peer.bot = take(line, ",true");
            if (!peer.bot && take(line, ",")) {
                std::uint64_t kind{};
                if (!integer(line, kind) || kind < 1 || kind > crowdKind) return false;
                peer.populationKind = static_cast<std::uint8_t>(kind);
                if (kind == crowdKind) {
                    if (++crowdCount > crowdCapacity) return false;
                } else if (kind == 7) {
                    if (!take(line, ",") || !quoted(line, peer.seats[0], 24) || !take(line, ",")) return false;
                    if (take(line, "true")) peer.dead = true;
                    else if (!take(line, "false")) return false;
                } else if (kind >= 3) {
                    for (auto& seat : peer.seats) {
                        if (!take(line, ",") || !quoted(line, seat, 24) ||
                            (!seat.empty() && seat != "self" &&
                             (seat.size() != 24 || seat.find_first_not_of("0123456789abcdef") != std::string::npos))) return false;
                    }
                }
            }
        }
        if (!take(line, "]")) return false;
        for (std::size_t i = 0; i < frame.count; ++i) {
            if (frame.peers[i].id == peer.id) return false;
        }
        ++frame.count;
        if (!peer.bot && !peer.populationKind) ++playerCount;
        if (expanded) {
            if (playerCount>playerCapacity || frame.count-playerCount-crowdCount>worldActorCapacity) return false;
        } else if (frame.count-crowdCount>legacyPlayerCapacity+worldActorCapacity) return false;
    } while (take(line, ","));
    return line == "]]";
}

bool sessionId(std::string_view id) {
    return id.size() == 24 && id.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

bool readMapPlayers(std::string_view line, std::vector<MapPlayer>& rows) {
    if (!take(line,"[\"playerMap\",[")) return false;
    std::vector<MapPlayer> next;
    std::array<bool,257> slots{};
    if (line != "]]") do {
        MapPlayer row;
        std::uint64_t slot{};
        if (next.size() >= 255 || !take(line,"[") || !quoted(line,row.id,24) || !sessionId(row.id) ||
            !take(line,",") || !quoted(line,row.name,40) || row.name.empty() || !take(line,",") || !poseFields(line,row.pose) ||
            !take(line,",") || !integer(line,slot) || !slot || slot>256 || slots[slot] || !take(line,"]")) return false;
        for (const auto& other : next) if (other.id==row.id) return false;
        slots[slot]=true;
        row.slot=static_cast<unsigned>(slot);
        next.push_back(std::move(row));
    } while (take(line,","));
    if (line!="]]") return false;
    rows=std::move(next);
    return true;
}

bool readFall(std::string_view line, std::string& target, std::uint64_t& revision, std::uint64_t& remaining) {
    if (!take(line,"[\"actorFallen\",")) return false;
    if (!line.empty() && line.front()=='"') {
        if (!quoted(line,target,24) || !sessionId(target)) return false;
    } else {
        std::uint64_t slot{};
        if (!integer(line,slot) || slot>=botCapacity) return false;
        target=std::to_string(slot);
    }
    return take(line,",") && integer(line,revision) && revision>0 && take(line,",") &&
        integer(line,remaining) && remaining<=10000 && line=="]";
}

bool readActorStates(std::string_view line, std::string_view prefix, unsigned maximum, std::size_t limit,
                     std::unordered_map<std::string, unsigned>& states) {
    if (!take(line, prefix)) return false;
    std::unordered_map<std::string, unsigned> next;
    if (line != "]]") do {
        std::string id;
        std::uint64_t value{};
        if (next.size() >= limit || !take(line, "[") || !quoted(line, id, 24) || !sessionId(id) ||
            !take(line, ",") || !integer(line, value) || value > maximum || !take(line, "]") ||
            !next.emplace(id, static_cast<unsigned>(value)).second) return false;
    } while (take(line, ","));
    if (line != "]]") return false;
    states = std::move(next);
    return true;
}

bool validConsist(std::string_view value) {
    return !value.empty() && value.size() <= 16 && value.find_first_not_of("01234567") == std::string_view::npos;
}

bool readObjectIdentity(std::string_view& line, std::string& id, std::optional<std::string>& ownerId) {
    if (!take(line, ",")) return true;
    if (!quoted(line, id, 24) || !sessionId(id)) return false;
    if (!take(line, ",")) return true;
    auto& owner = ownerId.emplace();
    return quoted(line, owner, 24) && (owner.empty() || sessionId(owner));
}

bool readRail(std::string_view line, std::string& id, RailSample& sample) {
    if (!take(line, "[\"rail\",") || !quoted(line,id,24) || !sessionId(id) || !take(line, ",")) return false;
    sample.owner = take(line, "true");
    if ((!sample.owner && !take(line, "false")) || !take(line, ",") || !poseFields(line,sample.pose) ||
        !take(line,",") || !number(line,sample.speed) || !std::isfinite(sample.speed) || std::abs(sample.speed) > 100) return false;
    if (take(line,",")) {
        if (!quoted(line,sample.consist,16)) return false;
        if (!readObjectIdentity(line, sample.networkId, sample.ownerId)) return false;
        if (sample.consist.empty() ? sample.networkId.empty() : !validConsist(sample.consist)) return false;
    }
    return line == "]";
}

bool readProp(std::string_view line, std::string& key, PropSample& sample) {
    if (!take(line, "[\"propState\",") || !quoted(line,key,24) || !sessionId(key) || !take(line, ",")) return false;
    sample.owner = take(line, "true");
    if ((!sample.owner && !take(line,"false")) || !take(line,",") || !poseFields(line,sample.pose) || !take(line,",")) return false;
    sample.broken = take(line, "true");
    if (!sample.broken && !take(line, "false")) return false;
    return readObjectIdentity(line, sample.networkId, sample.ownerId) && line == "]";
}
bool readPropReplicas(std::string_view line, std::vector<PropReplica>& result) {
    if (!take(line,"[\"propReplicas\",[")) return false;
    std::vector<PropReplica> rows;
    if (line != "]]") do {
        PropReplica row{};
        std::string model;
        if (rows.size() >= 6 || !take(line,"[") || !quoted(line,row.id,24) || !sessionId(row.id) ||
            !take(line,",") || !quoted(line,model,16) || model.size() != 16 || !take(line,",") ||
            !poseFields(line,row.pose) || !take(line,"]")) return false;
        const auto parsed = std::from_chars(model.data(),model.data()+model.size(),row.model,16);
        if (parsed.ec != std::errc{} || parsed.ptr != model.data()+model.size() || !row.model) return false;
        for (const auto& seen : rows) if (seen.id == row.id) return false;
        rows.push_back(std::move(row));
    } while (take(line,","));
    if (line != "]]") return false;
    result = std::move(rows);
    return true;
}

bool readSessionEvent(std::string_view line, SessionEvents& session) {
    if (take(line, "[\"sessionIdentity\",")) {
        std::string id;
        if (!quoted(line,id,24) || !sessionId(id) || line != "]") return false;
        session.self = std::move(id);
        return true;
    }
    if (line == "[\"connectionLost\"]") {
        session = {};
        session.reconnecting = true;
        return true;
    }
    if (line == "[\"connectionReady\"]") {
        session.reconnecting = false;
        session.canResume = false;
        return true;
    }
    if (take(line, "[\"reconnectSpawn\",")) {
        Pose position;
        if (!poseFields(line, position) || line != "]") return false;
        session.reconnecting = true;
        session.canResume = true;
        return true;
    }
    if (take(line, "[\"meleeDamage\",")) {
        std::uint64_t damage{};
        std::string attacker;
        if (!integer(line, damage) || !take(line, ",") || !quoted(line, attacker, 24) ||
            !sessionId(attacker) || line != "]") return false;
        if (damage > session.meleeDamage) {
            session.meleeDamage = damage;
            session.meleeAttacker = std::move(attacker);
        }
        return true;
    }
    if (take(line, "[\"wallet\",")) {
        std::uint64_t cash{}, bank{};
        if (!integer(line, cash) || !take(line, ",") || !integer(line, bank) || line != "]" ||
            cash > 100'000'000 || bank > 100'000'000) return false;
        session.cash = cash;
        session.bank = bank;
        session.walletReady = true;
        return true;
    }
    if (line == "[\"npcReady\"]") {
        session.npcReady = true;
        return true;
    }
    if (line == "[\"npcSaved\",true]" || line == "[\"npcSaved\",false]") {
        session.npcSaved = line == "[\"npcSaved\",true]" ? 1 : -1;
        return true;
    }
    if (take(line, "[\"npcRow\",")) {
        std::string key, value;
        if (!quoted(line, key, 70) || !take(line, ",") || !quoted(line, value, 160) || line != "]") return false;
        session.npcRows.emplace_back(std::move(key), std::move(value));
        return true;
    }
    if (line == "[\"microphone\",true]" || line == "[\"microphone\",false]") {
        session.microphoneReady = line == "[\"microphone\",true]";
        return true;
    }
    if (take(line, "[\"speaker\",")) {
        std::string id;
        if (!quoted(line, id, 24) || !sessionId(id) || (line != ",true]" && line != ",false]")) return false;
        session.speakers.emplace_back(std::move(id), line == ",true]");
        return true;
    }
    if (line == "[\"chatError\"]") {
        session.chatError = true;
        return true;
    }
    if (take(line, "[\"chat\",")) {
        ChatMessage message;
        std::string hex;
        if (!integer(line, message.number) || !take(line, ",") || !quoted(line, message.name, 40) ||
            !take(line, ",") || !quoted(line, hex, 800) || hex.size() % 2) return false;
        if (take(line, ",")) {
            if (!quoted(line, message.replyTo, 24) || (!message.replyTo.empty() && !sessionId(message.replyTo)) ||
                !take(line, ",") || !quoted(line, message.privateName, 40) || !take(line, ",")) return false;
            message.mine = take(line, "true");
            if (!message.mine && !take(line, "false")) return false;
        }
        if (line != "]") return false;
        for (std::size_t offset = 0; offset < hex.size(); offset += 2) {
            unsigned value{};
            const auto first = hex.data() + offset;
            const auto parsed = std::from_chars(first, first + 2, value, 16);
            if (parsed.ec != std::errc{} || parsed.ptr != first + 2 || value < 32 || value == 127) return false;
            message.text.push_back(char(value));
        }
        session.chat.push_back(std::move(message));
        return true;
    }
    if (take(line, "[\"playerDestination\",")) {
        std::string id;
        Pose pose;
        if (!quoted(line, id, 24) || !sessionId(id)) return false;
        const bool available = take(line, ",");
        if ((available && !poseFields(line, pose)) || line != "]") return false;
        session.destinationId = std::move(id);
        session.hasDestination = available;
        session.destination = pose;
        return true;
    }
    std::uint64_t capacity{};
    std::string self;
    std::vector<PlayerRow> players;
    if (!take(line, "[\"roster\",") || !integer(line, capacity) || !capacity || capacity > 256 ||
        !take(line, ",") || !quoted(line, self, 24) || !sessionId(self) || !take(line, ",[")) return false;
    if (line != "]]") {
        do {
            PlayerRow row;
            if (players.size() >= capacity || !take(line, "[") || !integer(line, row.number) ||
                !row.number || row.number > capacity || !take(line, ",") || !quoted(line, row.id, 24) ||
                !sessionId(row.id) || !take(line, ",") || !quoted(line, row.name, 40) ||
                !take(line, "]")) return false;
            players.push_back(std::move(row));
        } while (take(line, ","));
        if (line != "]]") return false;
    }
    session.capacity = capacity;
    session.self = std::move(self);
    session.players = std::move(players);
    return true;
}
}

LocalBridge::~LocalBridge() {
    if (socket != INVALID_SOCKET) closesocket(socket);
    if (initialized) WSACleanup();
}

bool LocalBridge::openFromEnvironment(bool directWorld) {
    const auto portText = variable("SIXGTA_BRIDGE_PORT");
    const auto token = variable("SIXGTA_BRIDGE_TOKEN");
    worldPresence = variable("SIXGTA_BRIDGE_WORLD_PRESENCE") == "1";
    serverAuthoritative = worldPresence;
    crowdEnabled = worldPresence && variable("SIXGTA_BRIDGE_CROWD") == "1";
    mapEnabled = worldPresence && variable("SIXGTA_BRIDGE_PLAYER_MAP") == "1";
    playerStreamEnabled = worldPresence && variable("SIXGTA_BRIDGE_PLAYER_STREAM") == "1";
    knockdownsEnabled = worldPresence && variable("SIXGTA_BRIDGE_KNOCKDOWN") == "1";
    pvpEnabled = worldPresence && variable("SIXGTA_BRIDGE_PVP") == "1";
    unsigned int port = 0;
    const auto end = portText.data() + portText.size();
    const auto result = std::from_chars(portText.data(), end, port);
    if (result.ec != std::errc{} || result.ptr != end || port == 0 || port > 65535 ||
        token.size() != 64 || token.find_first_not_of("0123456789abcdef") != std::string::npos) return false;

    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return false;
    initialized = true;
    socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket == INVALID_SOCKET) return false;
    u_long nonBlocking = 1;
    if (ioctlsocket(socket, FIONBIO, &nonBlocking) != 0) return false;
    sockaddr_in loopback{};
    loopback.sin_family = AF_INET;
    loopback.sin_port = htons(static_cast<unsigned short>(port));
    loopback.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(socket, reinterpret_cast<sockaddr*>(&loopback), sizeof(loopback)) != 0) {
        if (WSAGetLastError() != WSAEWOULDBLOCK) return false;
        connecting = true;
    }
    const auto scene = directWorld ? "world" : "character-selection";
    return enqueue("[\"ready\",\"" + token + "\",\"" + scene + "\"]\n");
}

bool LocalBridge::enqueue(const std::string& line) {
    if (outgoing.size() + line.size() > maxFrame) return false;
    outgoing += line;
    return true;
}

bool LocalBridge::poll() {
    if (socket == INVALID_SOCKET) return false;
    if (connecting) {
        fd_set writable, failed;
        FD_ZERO(&writable);
        FD_ZERO(&failed);
        FD_SET(socket, &writable);
        FD_SET(socket, &failed);
        timeval now{};
        const auto result = select(0, nullptr, &writable, &failed, &now);
        if (result == SOCKET_ERROR || FD_ISSET(socket, &failed)) return false;
        if (!FD_ISSET(socket, &writable)) return true;
        connecting = false;
    }
    if (!pendingPose.empty() && outgoing.size() + pendingPose.size() <= maxFrame) {
        outgoing += pendingPose;
        pendingPose.clear();
    }
    if (!outgoing.empty()) {
        const auto sent = send(socket, outgoing.data(), static_cast<int>(outgoing.size()), 0);
        if (sent > 0) outgoing.erase(0, static_cast<std::size_t>(sent));
        else if (sent == 0 || WSAGetLastError() != WSAEWOULDBLOCK) return false;
    }
    std::array<char, maxFrame> buffer{};
    const auto count = recv(socket, buffer.data(), static_cast<int>(buffer.size()), 0);
    if (count < 0) return WSAGetLastError() == WSAEWOULDBLOCK;
    if (count == 0) return false;
    incoming.append(buffer.data(), static_cast<std::size_t>(count));
    return incoming.size() <= maxMapFrame + maxFrame;
}

bool LocalBridge::enter() { return enqueue("[\"enter\"]\n"); }
bool LocalBridge::spawned(const Appearance& appearance, const Pose* initialPosition) {
    if (!worldPresence) return enqueue("[\"spawned\"]\n");
    if (!appearance.model) return false;
    std::array<char, 160> line{};
    if (initialPosition) {
        if (!valid(*initialPosition)) return false;
        const auto& p = *initialPosition;
        const auto size = std::snprintf(line.data(), line.size(),
            "[\"spawned\",\"%016" PRIx64 "\",%" PRIu32 ",%.4f,%.4f,%.4f,%.4f]\n",
            appearance.model, appearance.outfit, p.x, p.y, p.z, p.heading);
        return size > 0 && static_cast<std::size_t>(size) < line.size() && enqueue(std::string(line.data(), size));
    }
    const auto size = std::snprintf(line.data(), line.size(), "[\"spawned\",\"%016" PRIx64 "\",%" PRIu32 "]\n",
                                    appearance.model, appearance.outfit);
    return size > 0 && static_cast<std::size_t>(size) < line.size() && enqueue(std::string(line.data(), size));
}

bool LocalBridge::readSpawn(Pose& pose) {
    std::size_t end;
    while ((end = incoming.find('\n')) != std::string::npos) {
        std::string_view line(incoming.data(), end);
        const bool start = take(line, "[\"spawn\",\"");
        const auto quote = start ? line.find('"') : std::string_view::npos;
        if (quote == 24 && line.substr(0, quote).find_first_not_of("0123456789abcdef") == std::string_view::npos) {
            line.remove_prefix(quote);
            if (take(line, "\",[") && poseFields(line, pose) && line == "]]") {
                incoming.erase(0, end + 1);
                return true;
            }
        }
        incoming.erase(0, end + 1);
    }
    return false;
}

bool LocalBridge::readSnapshot(Snapshot& snapshot, WorldState* world, SessionEvents* session) {
    bool updated = false;
    std::size_t end;
    while ((end = incoming.find('\n')) != std::string::npos) {
        Snapshot frame;
        std::string_view line(incoming.data(), end);
        const auto peerLimit=playerStreamAnnounced ? playerCapacity : legacyPlayerCapacity;
        if (end <= maxFrame && parseSnapshot(line, frame,playerStreamAnnounced) && frame.tick > lastTick) {
            lastTick = frame.tick;
            snapshot = std::move(frame);
            updated = true;
        } else if (pvpEnabled && take(line,"[\"pvpHealth\",")) {
            std::string id;
            std::uint64_t revision{},hp{};
            if (quoted(line,id,24) && sessionId(id) && take(line,",") && integer(line,revision) && revision &&
                take(line,",") && integer(line,hp) && hp<=100 && line=="]") {
                if (!lives.count(id) && lives.size()>=256) {
                    const auto oldest=std::min_element(lives.begin(),lives.end(),[](const auto& a,const auto& b) {
                        return a.second.received<b.second.received;
                    });
                    lives.erase(oldest);
                }
                auto& life=lives[id];
                if (revision>=life.revision) {
                    if (revision>life.revision) { life.revision=revision; life.hp=static_cast<unsigned>(hp); }
                    life.received=GetTickCount64();
                }
            }
        } else if (mapEnabled && end<=maxMapFrame && readMapPlayers(line,mapRows)) {
            mapUntil = GetTickCount64()+5000;
        } else if (knockdownsEnabled && line.substr(0,15)=="[\"actorFallen\",") {
            std::string target;
            std::uint64_t revision{}, remaining{};
            if (readFall(line,target,revision,remaining)) {
                const auto now=GetTickCount64();
                for (auto it=falls.begin(); it!=falls.end();) {
                    if (it->second.until+10000<now) it=falls.erase(it); else ++it;
                }
                auto it=falls.find(target);
                if (it!=falls.end()) {
                    if (revision>it->second.revision) it->second={revision,now+remaining};
                    else if (revision==it->second.revision && now+remaining<it->second.until) it->second.until=now+remaining;
                } else if (falls.size()<512) falls.emplace(target,FallState{revision,now+remaining});
            }
        } else if (readPropReplicas(line,replicaProps)) {
            replicaPropsUntil = GetTickCount64() + 1500;
        } else if (line.substr(0, 13) == "[\"propState\",") {
            std::string key;
            PropSample sample{};
            if (readProp(line, key, sample)) {
                sample.received = GetTickCount64();
                for (auto it = props.begin(); it != props.end();) {
                    if (sample.received - it->second.received >= 1800) it = props.erase(it);
                    else ++it;
                }
                if (props.size() < 12 || props.count(key)) props[key] = sample;
            }
        } else if (line == "[\"pedStream\"]") {
            pedStreamUntil = GetTickCount64() + 1500;
        } else if (readActorStates(line, "[\"motions\",[", 8, peerLimit, motions)) {
            motionsUntil = GetTickCount64() + 1200;
        } else if (line.substr(0, 9) == "[\"jumps\",") {
            std::unordered_map<std::string, unsigned> jumps;
            if (readActorStates(line, "[\"jumps\",[", UINT32_MAX, 8, jumps)) {
                const auto now = GetTickCount64();
                for (auto it = pendingJumps.begin(); it != pendingJumps.end();) {
                    if (it->second <= now) it = pendingJumps.erase(it);
                    else ++it;
                }
                for (const auto& entry : jumps) pendingJumps[entry.first] = now + 500;
            }
        } else if (readActorStates(line, "[\"heldItems\",[", UINT32_MAX, peerLimit, heldItems)) {
            heldItemsUntil = GetTickCount64() + 1200;
        } else if (line.substr(0, 8) == "[\"rail\",") {
            RailSample sample{};
            std::string id;
            if (readRail(line, id, sample)) {
                sample.received = GetTickCount64();
                for (auto it = rails.begin(); it != rails.end();) {
                    if (sample.received - it->second.received > 1200) it = rails.erase(it);
                    else ++it;
                }
                if (rails.size() < 4 || rails.count(id)) rails[id] = sample;
            }
        } else if (take(line, "[\"pedSettings\",")) {
            std::uint64_t shared{}, stream{}, limit{};
            if (integer(line, shared) && take(line, ",") && integer(line, stream) && take(line, ",") &&
                integer(line, limit) && line == "]" && shared >= 50 && shared <= 285 &&
                stream >= shared + 15 && stream <= 300 && limit >= 1 && limit <= 6) {
                sharedPeds = static_cast<float>(shared);
                streamedPeds = static_cast<float>(stream);
            }
        } else if (take(line, "[\"backgroundMode\",")) {
            std::uint64_t mode{};
            if (integer(line, mode) && line == "]" && mode <= 3) backgroundMode = mode;
        } else if (take(line, "[\"skin\",")) {
            Appearance request{};
            if (appearanceFields(line,request) && line == "]") {
                skinRequest = request;
                skinRequestPending = true;
            }
        } else if (line == "[\"serverWorld\",true]" || line == "[\"serverWorld\",false]") {
            serverAuthoritative = line == "[\"serverWorld\",true]";
        } else if (end <= maxFrame && readAmbientCells(line, ambientCells)) {
            ambientCellsUntil = GetTickCount64() + 2500;
        } else if (session && readSessionEvent(line, *session)) {
            if (session->reconnecting) { pendingPose.clear(); heldItems.clear(); motions.clear(); pendingJumps.clear(); rails.clear(); props.clear(); replicaProps.clear(); mapRows.clear(); falls.clear(); lives.clear(); }
            // Session UI events share the local connection with world updates.
        } else if (world) {
            WorldState state;
            if (take(line, "[\"worldState\",") && integer(line, state.weather) &&
                take(line, ",") && integer(line, state.time) && line == "]" &&
                state.weather <= std::size(worldConfig::weather) && state.time <= std::size(worldConfig::timeHours)) *world = state;
        }
        incoming.erase(0, end + 1);
    }
    return updated;
}

bool LocalBridge::sendPose(const Pose& pose) {
    if (!valid(pose)) return false;
    std::array<char, 128> data{};
    const auto heading = pose.heading >= 359.99995 ? 0.f : pose.heading;
    const auto size = std::snprintf(data.data(), data.size(), "[\"pose\",%.4f,%.4f,%.4f,%.4f]\n",
        pose.x, pose.y, pose.z, heading);
    if (size <= 0 || static_cast<std::size_t>(size) >= data.size()) return false;
    // Under backpressure replace the unsent sample with the newest engine pose.
    pendingPose.assign(data.data(), static_cast<std::size_t>(size));
    return true;
}

bool LocalBridge::sendMotion(unsigned value) {
    return value <= 8 && enqueue("[\"motion\"," + std::to_string(value) + "]\n");
}

bool LocalBridge::sendHeldItem(std::uint32_t value) {
    return worldPresence && enqueue("[\"heldItem\"," + std::to_string(value) + "]\n");
}

bool LocalBridge::heldItemOf(const std::string& id, std::uint32_t& item) const {
    const auto it = heldItems.find(id);
    if (it == heldItems.end() || GetTickCount64() >= heldItemsUntil) return false;
    item = it->second;
    return true;
}

bool LocalBridge::propReady(bool replicas) {
    return worldPresence && enqueue(replicas ? "[\"propReady\",true]\n" : "[\"propReady\"]\n");
}

bool LocalBridge::showObjectIds(bool enabled) {
    return enqueue(enabled ? "[\"objectIds\",true,2]\n" : "[\"objectIds\",false,2]\n");
}

const std::vector<PropReplica>& LocalBridge::propReplicas() const {
    static const std::vector<PropReplica> empty;
    return GetTickCount64() < replicaPropsUntil ? replicaProps : empty;
}

bool LocalBridge::propPose(const std::string& key, std::uint64_t model, const Pose& pose, bool broken) {
    if (!worldPresence || !sessionId(key) || !model || !valid(pose)) return false;
    char data[196]{};
    std::snprintf(data,sizeof(data),"[\"propPose\",\"%s\",\"%016llx\",%.3f,%.3f,%.3f,%.3f,%s]\n",
        key.c_str(), static_cast<unsigned long long>(model), pose.x, pose.y, pose.z, pose.heading, broken ? "true" : "false");
    return enqueue(data);
}

const PropSample* LocalBridge::propSample(const std::string& key) const {
    const auto it = props.find(key);
    return it != props.end() && GetTickCount64() - it->second.received < 1800 ? &it->second : nullptr;
}

int LocalBridge::motionOf(const std::string& id) const {
    const auto it = motions.find(id);
    return it != motions.end() && GetTickCount64() < motionsUntil ? static_cast<int>(it->second) : -1;
}

bool LocalBridge::consumeJump(const std::string& id, std::uint64_t now) {
    const auto it = pendingJumps.find(id);
    if (it == pendingJumps.end()) return false;
    const bool fresh = now < it->second;
    pendingJumps.erase(it);
    return fresh;
}

bool LocalBridge::trainPose(const std::string& id, std::uint64_t model, const Pose& pose, float speed, const std::string& consist) {
    if (!sessionId(id) || !valid(pose) || !std::isfinite(speed) || std::abs(speed) > 100 ||
        (!consist.empty() && !validConsist(consist))) return false;
    char data[196]{};
    const auto size = std::snprintf(data, sizeof(data), "[\"trainPose\",\"%s\",\"%016llx\",%.3f,%.3f,%.3f,%.3f,%.2f",
        id.c_str(), static_cast<unsigned long long>(model), pose.x, pose.y, pose.z, pose.heading, speed);
    if (size <= 0 || static_cast<std::size_t>(size) >= sizeof(data)) return false;
    std::string line(data, size);
    if (!consist.empty()) line += ",\"" + consist + "\"";
    return enqueue(line + "]\n");
}

const RailSample* LocalBridge::railSample(const std::string& id) const {
    const auto it = rails.find(id);
    return it != rails.end() && GetTickCount64() - it->second.received < 750 ? &it->second : nullptr;
}

bool LocalBridge::resumeFailed() {
    return worldPresence && enqueue("[\"resumeFailed\"]\n");
}

bool LocalBridge::sendChat(const std::string& text, const std::string& recipient) {
    if (!worldPresence || text.empty() || text.size() > 400) return false;
    if (!recipient.empty() && !sessionId(recipient)) return false;
    constexpr char digits[] = "0123456789abcdef";
    std::string frame = "[\"chat\",\"";
    for (unsigned char byte : text) {
        frame += digits[byte >> 4];
        frame += digits[byte & 15];
    }
    frame += '"';
    if (!recipient.empty()) frame += ",\"" + recipient + '"';
    return enqueue(frame + "]\n");
}

bool LocalBridge::pushToTalk(bool pressed, bool shout) {
    return enqueue(std::string("[\"pushToTalk\",") + (pressed ? "true," : "false,") +
                   (shout ? "true]\n" : "false]\n"));
}

bool LocalBridge::teleportToPlayer(const std::string& id) {
    return worldPresence && sessionId(id) && enqueue("[\"teleportToPlayer\",\"" + id + "\"]\n");
}

bool LocalBridge::populationSeat(const std::string& id, int seat) {
    return worldPresence && sessionId(id) && seat >= -1 && seat <= 1 &&
        enqueue("[\"populationSeat\",\"" + id + "\"," + std::to_string(seat) + "]\n");
}

bool LocalBridge::meleeReady() {
    return worldPresence && enqueue("[\"meleeReady\"]\n");
}

bool LocalBridge::meleeHit(const std::string& id) {
    return worldPresence && sessionId(id) && enqueue("[\"meleeHit\",\"" + id + "\"]\n");
}
bool LocalBridge::pvpReady(bool immune, std::uint32_t item) {
    return pvpEnabled && enqueue(std::string("[\"pvpReady\",")+(immune?"true,":"false,")+std::to_string(item)+"]\n");
}
bool LocalBridge::pvpHit(const std::string& id, bool shot, std::uint32_t item) {
    return pvpEnabled && sessionId(id) && (!shot || item) &&
        enqueue("[\"pvpHit\",\""+id+"\",\""+(shot?"shot":"melee")+"\","+std::to_string(item)+"]\n");
}
bool LocalBridge::pvpRespawn(std::uint64_t revision) {
    return pvpEnabled && revision && enqueue("[\"pvpRespawn\","+std::to_string(revision)+"]\n");
}
const PvpHealth* LocalBridge::pvpHealth(const std::string& id) const {
    const auto it=lives.find(id);
    return it==lives.end() ? nullptr : &it->second;
}

bool LocalBridge::populationDrive(const std::string& id, const Pose& pose) {
    if (!worldPresence || !sessionId(id) || !valid(pose)) return false;
    std::array<char, 196> data{};
    const auto size = std::snprintf(data.data(), data.size(), "[\"populationDrive\",\"%s\",%.3f,%.3f,%.3f,%.3f]\n",
                                    id.c_str(), pose.x, pose.y, pose.z, pose.heading);
    return size > 0 && static_cast<std::size_t>(size) < data.size() && enqueue(std::string(data.data(), size));
}

bool LocalBridge::drivenVehicle(std::uint64_t model, const Pose& pose) {
    if (!worldPresence) return false;
    if (!model) return enqueue("[\"drivenVehicle\"]\n");
    if (!valid(pose)) return false;
    std::array<char, 196> data{};
    const auto size = std::snprintf(data.data(), data.size(), "[\"drivenVehicle\",\"%016llx\",%.3f,%.3f,%.3f,%.3f]\n",
        static_cast<unsigned long long>(model), pose.x, pose.y, pose.z, pose.heading);
    return size > 0 && static_cast<std::size_t>(size) < data.size() && enqueue(std::string(data.data(), size));
}

bool LocalBridge::sharedVehicle(const std::string& id, std::uint64_t model, const Pose& pose) {
    if (!worldPresence || !sessionId(id) || !model || !valid(pose)) return false;
    std::array<char, 196> data{};
    const auto size = std::snprintf(data.data(), data.size(),
        "[\"sharedVehicle\",\"%s\",\"%016llx\",%.3f,%.3f,%.3f,%.3f]\n",
        id.c_str(), static_cast<unsigned long long>(model), pose.x, pose.y, pose.z, pose.heading);
    return size > 0 && static_cast<std::size_t>(size) < data.size() && enqueue(std::string(data.data(), size));
}

bool LocalBridge::pedStreamActive() const { return GetTickCount64() < pedStreamUntil; }
bool LocalBridge::pedReady() { return worldPresence && enqueue("[\"pedReady\"]\n"); }
bool LocalBridge::crowdReady() { return crowdEnabled && enqueue("[\"crowdReady\"]\n"); }
bool LocalBridge::playerMapReady() { return mapEnabled && enqueue("[\"playerMapReady\"]\n"); }
bool LocalBridge::playerStreamReady() {
    if (!playerStreamEnabled || !enqueue("[\"playerStreamReady\"]\n")) return false;
    playerStreamAnnounced=true;
    return true;
}
const std::vector<MapPlayer>& LocalBridge::mapPlayers() const {
    static const std::vector<MapPlayer> empty;
    return GetTickCount64()<mapUntil ? mapRows : empty;
}
bool LocalBridge::knockdownReady() { return knockdownsEnabled && enqueue("[\"knockdownReady\"]\n"); }
bool LocalBridge::actorHit(const std::string& id) {
    return knockdownsEnabled && sessionId(id) && enqueue("[\"actorHit\",\""+id+"\"]\n");
}
bool LocalBridge::actorHit(std::size_t slot) {
    return knockdownsEnabled && slot<botCapacity && enqueue("[\"actorHit\","+std::to_string(slot)+"]\n");
}
const FallState* LocalBridge::fallen(const std::string& target) const {
    const auto it=falls.find(target);
    return it!=falls.end() && GetTickCount64()<it->second.until ? &it->second : nullptr;
}
bool LocalBridge::pedSeed(Appearance look, const Pose& pose) {
    if (!look.model || !valid(pose)) return false;
    char data[196]{};
    std::snprintf(data, sizeof(data), "[\"pedSeed\",\"%016llx\",%u,%.3f,%.3f,%.3f,%.3f]\n",
        static_cast<unsigned long long>(look.model), look.outfit, pose.x, pose.y, pose.z, pose.heading);
    return enqueue(data);
}
bool LocalBridge::pedPose(const std::string& id, bool dead, const Pose& pose) {
    if (!sessionId(id) || !valid(pose)) return false;
    char data[196]{};
    std::snprintf(data, sizeof(data), "[\"pedPose\",\"%s\",%s,%.3f,%.3f,%.3f,%.3f]\n",
        id.c_str(), dead ? "true" : "false", pose.x, pose.y, pose.z, pose.heading);
    return enqueue(data);
}
bool LocalBridge::ambientReady() {
    return worldPresence && enqueue("[\"ambientReady\"]\n");
}

bool LocalBridge::ambientPose(const std::string& id, std::uint64_t model, const Pose& pose) {
    if (!worldPresence || !sessionId(id) || !model || !valid(pose)) return false;
    std::array<char, 196> data{};
    const auto size = std::snprintf(data.data(), data.size(),
        "[\"ambientPose\",\"%s\",\"%016llx\",%.3f,%.3f,%.3f,%.3f]\n",
        id.c_str(), static_cast<unsigned long long>(model), pose.x, pose.y, pose.z, pose.heading);
    return size > 0 && static_cast<std::size_t>(size) < data.size() && enqueue(std::string(data.data(), size));
}

const std::vector<AmbientCell>& LocalBridge::activeAmbientCells() const {
    static const std::vector<AmbientCell> empty;
    return GetTickCount64() < ambientCellsUntil ? ambientCells : empty;
}

bool LocalBridge::teleport(const Pose& pose) {
    if (!worldPresence || !valid(pose)) return false;
    pendingPose.clear();
    std::array<char, 128> data{};
    const auto size = std::snprintf(data.data(), data.size(), "[\"teleport\",%.4f,%.4f,%.4f,%.4f]\n",
        pose.x, pose.y, pose.z, pose.heading);
    return size > 0 && static_cast<std::size_t>(size) < data.size() && enqueue(std::string(data.data(), size));
}

bool LocalBridge::sendAvatar(const Appearance& appearance, bool observed) {
    if (!worldPresence || !appearance.model) return false;
    std::array<char, 80> line{};
    const auto size = std::snprintf(line.data(), line.size(), "[\"%s\",\"%016" PRIx64 "\",%" PRIu32 "]\n",
                                    observed ? "observedAppearance" : "avatar", appearance.model, appearance.outfit);
    return size > 0 && static_cast<std::size_t>(size) < line.size() && enqueue(std::string(line.data(), size));
}

bool LocalBridge::editNpc(const std::string& key, const std::string& value) {
    return worldPresence && enqueue("[\"npcEdit\",\"" + key + "\",\"" + value + "\"]\n");
}

bool LocalBridge::createNpc(const std::string& parent, const std::string& labelHex, bool vehicle) {
    return worldPresence && enqueue("[\"npcCreate\",\"" + parent + "\",\"" + labelHex +
                                     (vehicle ? "\",true]\n" : "\"]\n"));
}

bool LocalBridge::sendBot(std::size_t slot, const Appearance& appearance, const Pose& pose) {
    if (!worldPresence || !appearance.model || !valid(pose)) return false;
    std::array<char, 160> line{};
    const auto size = std::snprintf(line.data(), line.size(),
        "[\"bot\",%zu,\"%016" PRIx64 "\",%" PRIu32 ",%.4f,%.4f,%.4f,%.4f]\n",
        slot, appearance.model, appearance.outfit, pose.x, pose.y, pose.z, pose.heading);
    return size > 0 && static_cast<std::size_t>(size) < line.size() && enqueue(std::string(line.data(), size));
}

bool LocalBridge::removeBots() { return worldPresence && enqueue("[\"bot\"]\n"); }

bool LocalBridge::setWorld(unsigned setting, unsigned value) {
    return worldPresence && enqueue("[\"setWorld\"," + std::to_string(setting) + "," + std::to_string(value) + "]\n");
}
}
