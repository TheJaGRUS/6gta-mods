#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include "../local-bridge.hpp"
#include "../map-selection.hpp"
#include <cassert>
#include <cstdio>

namespace {
std::string snapshot(int number, int normal, int crowd, int players=0) {
    std::string wire = "[\"snapshot\","+std::to_string(number)+",[";
    for (int i=0; i<normal+crowd+players; ++i) {
        char row[256];
        const char* type=i<normal ? ",1" : i<normal+crowd ? ",8" : "";
        std::snprintf(row,sizeof(row),"[\"%024x\",\"Test\",-946.000,10497.223,-2.04,270,99,\"%016x\",4292834166%s]",
                      i+1,i+101,type);
        if (i) wire += ',';
        wire += row;
    }
    return wire+"]]\n";
}

std::string mapFrame() {
    std::string wire = "[\"playerMap\",[";
    for (unsigned i=1;i<=255;++i) {
        std::string name(40,'a');
        char row[256];
        std::snprintf(row,sizeof(row),"[\"%024x\",\"%s\",-34589.189453125,10040.251953125,-1234.456789012345,255.99999999999,%u]",i,name.c_str(),i);
        if (i>1) wire += ',';
        wire += row;
    }
    return wire+"]]\n";
}

void checkMapSelection() {
    using online::MapPlayer;
    std::vector<MapPlayer> rows{{"a","FAZ",{10490.f,117.f,30.f},1},{"b","Сосед",{10495.f,116.f,-100.f},2}};
    const auto visible=[](const std::string&) { return true; };
    assert(online::pickMapLabel(rows,10495.1f,116.f,visible)=="Сосед");
    assert(online::pickMapLabel(rows,10000.f,117.f,visible).empty());
    assert(online::pickMapLabel(rows,10490.f,125.01f,visible).empty());
    assert(online::pickMapLabel(rows,10490.f,125.f,visible)=="FAZ");
    rows[1].pose=rows[0].pose;
    assert(online::pickMapLabel(rows,10490.f,117.f,visible)=="FAZ, Сосед");
    assert(online::pickMapLabel(rows,10490.f,117.f,[](const std::string& id){return id=="b";})=="Сосед");
}

void check(bool enabled) {
    SOCKET listener = socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    assert(listener != INVALID_SOCKET);
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    endpoint.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    assert(bind(listener,reinterpret_cast<sockaddr*>(&endpoint),sizeof(endpoint))==0);
    assert(listen(listener,1)==0);
    int size = sizeof(endpoint);
    assert(getsockname(listener,reinterpret_cast<sockaddr*>(&endpoint),&size)==0);
    SetEnvironmentVariableA("SIXGTA_BRIDGE_PORT",std::to_string(ntohs(endpoint.sin_port)).c_str());
    SetEnvironmentVariableA("SIXGTA_BRIDGE_TOKEN",std::string(64,'a').c_str());
    SetEnvironmentVariableA("SIXGTA_BRIDGE_WORLD_PRESENCE","1");
    SetEnvironmentVariableA("SIXGTA_BRIDGE_CROWD",enabled ? "1" : nullptr);
    SetEnvironmentVariableA("SIXGTA_BRIDGE_PLAYER_MAP",enabled ? "1" : nullptr);
    SetEnvironmentVariableA("SIXGTA_BRIDGE_KNOCKDOWN",enabled ? "1" : nullptr);
    SetEnvironmentVariableA("SIXGTA_BRIDGE_PVP",enabled ? "1" : nullptr);
    SetEnvironmentVariableA("SIXGTA_BRIDGE_PLAYER_STREAM",enabled ? "1" : nullptr);
    online::LocalBridge bridge;
    assert(bridge.openFromEnvironment(true));
    SOCKET relay = accept(listener,nullptr,nullptr);
    assert(relay!=INVALID_SOCKET);
    assert(bridge.crowdReady()==enabled);
    assert(bridge.knockdownReady()==enabled);
    assert(bridge.playerMapReady()==enabled);
    if (!enabled) assert(!bridge.playerStreamReady());
    assert(bridge.pvpReady(true,0xF2FB85F4)==enabled);
    const std::string target="000000000000000000000001";
    assert(!bridge.pvpHit(target,true,0));
    assert(bridge.pvpHit(target,true,0xF2FB85F4)==enabled);
    assert(bridge.pvpHit(target,false,0)==enabled);
    assert(bridge.pvpRespawn(8)==enabled);
    assert(bridge.poll());
    char start[512]{};
    auto n = recv(relay,start,sizeof(start),0);
    assert(n>0 && (std::string(start,n).find("[\"crowdReady\"]\n")!=std::string::npos)==enabled);
    assert((std::string(start,n).find("[\"playerMapReady\"]\n")!=std::string::npos)==enabled);
    assert((std::string(start,n).find("[\"knockdownReady\"]\n")!=std::string::npos)==enabled);
    assert((std::string(start,n).find("[\"pvpReady\",true,"+std::to_string(0xF2FB85F4u)+"]")!=std::string::npos)==enabled);
    assert((std::string(start,n).find("[\"pvpHit\",\""+target+"\",\"shot\","+std::to_string(0xF2FB85F4u)+"]")!=std::string::npos)==enabled);
    if (enabled) {
        const auto wire = snapshot(1,42,30)+snapshot(2,1,31)+snapshot(3,43,0);
        assert(send(relay,wire.data(),static_cast<int>(wire.size()),0)==static_cast<int>(wire.size()));
        online::Snapshot out;
        bool seen = false;
        for (int i=0;i<100;++i) {
            assert(bridge.poll());
            seen = bridge.readSnapshot(out) || seen;
            if (seen) break;
            Sleep(1);
        }
        assert(seen && out.tick==1 && out.count==42+online::crowdCapacity);
        assert(out.peers[0].sequence==99);
        for (size_t i=42; i<out.count; ++i) assert(out.peers[i].populationKind==8 && out.peers[i].seats[0].empty());
        const auto transmit=[&](const std::string& message) {
            assert(send(relay,message.data(),static_cast<int>(message.size()),0)==static_cast<int>(message.size()));
            for (int i=0;i<20;++i) { assert(bridge.poll()); bridge.readSnapshot(out); Sleep(2); }
        };
        const auto map=mapFrame();
        transmit(snapshot(4,0,0,64));
        assert(out.tick==1); // No expanded frame before the handshake.
        assert(bridge.playerStreamReady());
        transmit(snapshot(5,35,30,64));
        assert(out.tick==5 && out.count==online::standardActorCapacity+online::crowdCapacity);
        assert(out.peers[65].populationKind==0 && out.peers.back().appearance.model==229);
        transmit(snapshot(6,0,0,65));
        assert(out.tick==5);
        std::string states;
        for (int i=1;i<=64;++i) {
            char entry[64];
            std::snprintf(entry,sizeof(entry),"[\"%024x\",2]",i);
            if (!states.empty()) states+=',';
            states+=entry;
        }
        transmit("[\"motions\",["+states+"]]\n[\"heldItems\",["+states+"]]\n");
        std::uint32_t item{};
        assert(bridge.motionOf("000000000000000000000040")==2);
        assert(bridge.heldItemOf("000000000000000000000040",item) && item==2);
        transmit(snapshot(7,0,0,1));
        assert(out.tick==7 && out.count==1 && out.peers.size()==1);
        assert(map.size()>32768);
        transmit(map.substr(0,32000));
        assert(bridge.mapPlayers().empty());
        transmit(map.substr(32000));
        assert(bridge.mapPlayers().size()==255 && bridge.mapPlayers().back().slot==255);
        transmit("[\"playerMap\",[[\"000000000000000000000001\",\"Bad\",1,2,3,4,0]]]\n");
        assert(bridge.mapPlayers().size()==255);
        transmit("[\"playerMap\",[]]\n");
        assert(bridge.mapPlayers().empty());
        transmit("[\"actorFallen\",2,3,2400]\n");
        assert(bridge.fallen("2") && bridge.fallen("2")->revision==3);
        const auto deadline=bridge.fallen("2")->until;
        transmit("[\"actorFallen\",2,3,2500]\n");
        assert(bridge.fallen("2")->until==deadline);
        transmit("[\"actorFallen\",2,2,0]\n");
        assert(bridge.fallen("2"));
        transmit("[\"actorFallen\",2,3,0]\n");
        assert(!bridge.fallen("2"));
        transmit("[\"actorFallen\",\"000000000000000000000001\",4,2200]\n");
        assert(bridge.fallen("000000000000000000000001"));
        transmit("[\"pvpHealth\",\""+target+"\",1,100]\n[\"pvpHealth\",\""+target+"\",2,43]\n");
        assert(bridge.pvpHealth(target) && bridge.pvpHealth(target)->hp==43);
        transmit("[\"pvpHealth\",\""+target+"\",2,90]\n[\"pvpHealth\",\""+target+"\",1,100]\n");
        assert(bridge.pvpHealth(target)->hp==43 && bridge.pvpHealth(target)->revision==2);
        transmit("[\"pvpHealth\",\""+target+"\",3,0]\n");
        assert(bridge.pvpHealth(target)->hp==0);
        transmit("[\"pvpHealth\",\""+target+"\",4,100]\n");
        assert(bridge.pvpHealth(target)->hp==100);
    }
    closesocket(relay);
    closesocket(listener);
}
}

int main() {
    checkMapSelection();
    WSADATA data{};
    assert(WSAStartup(MAKEWORD(2,2),&data)==0);
    check(false);
    check(true);
    WSACleanup();
}
