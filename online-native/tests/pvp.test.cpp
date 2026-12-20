#include "../pvp-hits.hpp"
#include "../pvp-health.hpp"
#include <cassert>
#include <vector>

namespace {
std::vector<std::uint64_t> args;
std::uint64_t hash{},result[4]{};
const shvi_entity_ref self{31,2},peer{555,3};
bool shooting{},swing{},hit{},engineDead{},selfKilled{};
std::uint64_t* call() {
    using shvi::sdk::EngineHash;
    result[0]=result[1]=0;
    if (hash==EngineHash("IS_PED_SHOOTING")) result[0]=shooting;
    else if (hash==EngineHash("IS_PED_IN_MELEE_COMBAT")) result[0]=swing;
    else if (hash==EngineHash("GET_MELEE_TARGET_FOR_PED")) { result[0]=peer.lo; result[1]=peer.hi; }
    else if (hash==EngineHash("HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY")) {
        assert(args.at(0)==peer.lo && args.at(1)==peer.hi && args.at(2)==self.lo && args.at(3)==self.hi);
        result[0]=hit;
    } else if (hash==EngineHash("CLEAR_ENTITY_LAST_DAMAGE_ENTITY")) hit=false;
    else if (hash==EngineHash("IS_ENTITY_DEAD")) result[0]=engineDead;
    else if (hash==EngineHash("GET_PED_SOURCE_OF_DEATH") && selfKilled) { result[0]=self.lo; result[1]=self.hi; }
    else if (hash!=EngineHash("GET_PED_SOURCE_OF_DEATH")) assert(false);
    return result;
}
void checkHits() {
    shvi_api api{};
    api.native_init=[](std::uint64_t id){hash=id;args.clear();};
    api.native_push64=[](std::uint64_t value){args.push_back(value);};
    api.native_call=call;
    shvi::api()=&api;
    online::PvpHits attacks;
    unsigned punches{},shots{};
    online::PvpHitHistory lethal;
    const auto report=[&](bool shot,std::uint32_t item) {
        if (shot) { assert(item==0xF2FB85F4); ++shots; }
        else { assert(!item); ++punches; }
        return true;
    };
    swing=true;
    attacks.sample(self,true,0,100);
    attacks.inspect(peer,true,lethal,100,report);
    assert(!punches);
    hit=true;
    attacks.inspect(peer,true,lethal,101,report);
    attacks.inspect(peer,true,lethal,102,report);
    assert(punches==1);
    swing=false; shooting=true;
    attacks.sample(self,true,0xF2FB85F4,900);
    attacks.inspect(peer,true,lethal,900,report);  // A missed shot.
    assert(shots==0);
    hit=true; shooting=false;
    attacks.sample(self,true,0xF2FB85F4,966);
    attacks.inspect(peer,true,lethal,966,report);
    attacks.inspect(peer,true,lethal,967,report);
    assert(shots==1);
    engineDead=true; selfKilled=true;
    attacks.inspect(peer,true,lethal,980,report);
    attacks.inspect(peer,true,lethal,990,report);
    assert(lethal.lethal && shots==1);
    // A one-shot death may supply only a killer, with no preceding damage flag.
    lethal={};
    attacks.inspect(peer,true,lethal,995,report);
    attacks.inspect(peer,true,lethal,997,report);
    assert(lethal.lethal && shots==2);
    engineDead=false; selfKilled=false; hit=true; lethal={};
    attacks.sample(self,false,0,1000);
    attacks.inspect(peer,true,lethal,1001,report);
    attacks.sample(self,true,0xF2FB85F4,1002);
    attacks.inspect(peer,true,lethal,1002,report);
    assert(!hit && shots==2);
}
void checkLife() {
    online::PlayerLife life;
    int health=170, writes{}, respawns{};
    bool dead{};
    const auto update=[&](std::uint64_t rev,unsigned hp,std::uint64_t now) {
        life.observe({rev,hp},health,200,dead,now,[&](int value){health=value; ++writes;},
            [&](std::uint64_t revision){assert(revision==4); ++respawns;});
    };
    update(1,100,100);
    assert(health==170 && writes==0);
    update(2,92,200);
    assert(health==154 && writes==1);
    update(2,92,210); update(1,100,220);
    assert(health==154 && writes==1);
    update(3,62,400);
    assert(health==94 && writes==2);
    life.reconnect(); update(3,62,410);
    assert(health==94 && writes==2);
    update(4,0,500); update(4,0,505);
    assert(health==0 && writes==3);
    dead=true;
    update(4,0,800);
    assert(!respawns);
    dead=false; health=200;
    life.replacementWhileDead();
    update(4,0,6000); update(4,0,6010);
    assert(respawns==1 && health==200);
    update(5,100,6200); update(4,0,6500);
    assert(respawns==1 && writes==3 && health==200);
    life.reconnect(); update(1,100,6900); update(2,92,7100);
    assert(health==184 && writes==4);
}
}
int main() { checkHits(); checkLife(); }
