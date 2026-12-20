#include "../player-map.hpp"
#include <cassert>
#include <unordered_set>

namespace {
using Vec3 = shvi::nativedb::Vec3;
std::vector<online::MapPlayer> rows;
std::vector<std::uint64_t> args;
std::unordered_map<unsigned,Vec3> worldMarkers;
std::unordered_set<std::uint32_t> colors;
std::string shown;
std::uint64_t hash{}, result[4]{};
unsigned sequence{}, updates{}, requests{}, playerSprites{};
bool waypoint{}, owner=true;
Vec3 selection{};

std::uint64_t* call() {
    using shvi::sdk::EngineHash;
    result[0]=0;
    if (hash==EngineHash("BLIP_ADD_FOR_COORDS") || hash==EngineHash("SET_BLIP_COORDS")) {
        assert(args.size()==3);
        const auto create=hash==EngineHash("BLIP_ADD_FOR_COORDS");
        const auto key=create ? ++sequence : static_cast<unsigned>(args[0]);
        if (create) assert(args[0]==0x1857A152);
        else { assert(worldMarkers.count(key)); ++updates; }
        std::memcpy(&worldMarkers[key].x,&args[1],8);
        std::memcpy(&worldMarkers[key].z,&args[2],4);
        result[0]=create ? key : 1;
    } else if (hash==EngineHash("SET_BLIP_SPRITE")) {
        assert(args.size()==3 && worldMarkers.count(static_cast<unsigned>(args[0])) && args[1]==0xE0C59962);
        ++playerSprites;
    } else if (hash==EngineHash("BLIP_ADD_MODIFIER")) {
        assert(args.size()==2 && worldMarkers.count(static_cast<unsigned>(args[0])));
        colors.insert(static_cast<std::uint32_t>(args[1]));
        result[0]=1;
    } else if (hash==EngineHash("DOES_BLIP_EXIST")) {
        result[0]=worldMarkers.count(static_cast<unsigned>(args.at(0)));
    } else if (hash==EngineHash("REMOVE_BLIP")) {
        auto* handle=reinterpret_cast<std::uint64_t*>(args.at(0));
        assert(worldMarkers.erase(static_cast<unsigned>(*handle))==1);
        *handle=0;
    } else if (hash==EngineHash("IS_WAYPOINT_ACTIVE")) result[0]=waypoint;
    else if (hash==EngineHash("_GET_WAYPOINT_COORDS")) std::memcpy(result,&selection,sizeof(selection));
    else if (hash==EngineHash("UI_DRAW_TEXT")) shown=reinterpret_cast<const char*>(args.at(0));
    else assert(false);
    return result;
}
}

namespace online {
LocalBridge::~LocalBridge() {}
bool LocalBridge::playerMapReady() { ++requests; return true; }
const std::vector<MapPlayer>& LocalBridge::mapPlayers() const { return rows; }
}

int main() {
    shvi_api api{};
    api.native_exists=[](std::uint64_t){return 1;};
    api.native_init=[](std::uint64_t key){hash=key; args.clear();};
    api.native_push64=[](std::uint64_t arg){args.push_back(arg);};
    api.native_call=call;
    api.log=[](const char*){};
    api.script_owner_tick=[](){return owner ? int(SHVI_OK) : -1;};
    shvi::api()=&api;
    online::LocalBridge bridge;
    online::PlayerMap map;
    const Vec3 origin{-300,9400,2,0};
    for (unsigned i=1;i<=255;++i) {
        const auto id=std::to_string(i);
        rows.push_back({id,"Player "+id,{10.f*i,3.f*i,4,0},i});
    }
    {
        online::OwnerTickScope tick;
        for (unsigned i=0;i<255;++i) {
            map.update(bridge,origin,200*i,true);
            assert(worldMarkers.size()==i+1);
        }
        assert(colors.size()==9 && requests==51 && !updates && playerSprites==255);
        assert(worldMarkers.at(1).x==-290 && worldMarkers.at(1).y==9403 && worldMarkers.at(1).z==6);
        rows.front().pose.x=-100;
        waypoint=true;
        selection={-400,9403,6,0};
        map.update(bridge,origin,51000,true);
        assert(updates==1 && worldMarkers.at(1).x==-400 && shown=="Player 1");
        selection.x-=20; shown.clear();
        map.update(bridge,origin,51200,true);
        assert(shown.empty());
        rows.erase(rows.begin());
        map.update(bridge,origin,51400,true);
        assert(!worldMarkers.count(1) && worldMarkers.size()==254);
    }
    assert(!map.clear() && worldMarkers.size()==254);
    {
        online::OwnerTickScope tick;
        assert(map.clear() && worldMarkers.empty());
    }
}
