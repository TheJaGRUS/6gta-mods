#include "../player-stream.hpp"
#include <cassert>

int main() {
    using namespace online;
    assert(peerInLoadRange(250.f*250.f,false) && !peerInLoadRange(250.1f*250.1f,false));
    assert(peerInLoadRange(300.f*300.f,true) && !peerInLoadRange(300.1f*300.1f,true));
    std::array<int,playerCapacity> phase{},completion{};
    unsigned loaded=0,peak=0;
    // All models and outfits are distinct. Their tasks complete at different times.
    for (int tick=1;tick<800 && loaded<playerCapacity;++tick) {
        unsigned active{};
        std::vector<PeerLoad> queue;
        for (std::size_t i=0;i<playerCapacity;++i) {
            if (phase[i]==1 || phase[i]==3) {
                if (completion[i]<=tick) {
                    if (++phase[i]==4) ++loaded;
                } else ++active;
            }
            if (phase[i]==0 || phase[i]==2) queue.push_back({float(playerCapacity-i),i});
        }
        const auto granted=grantPeerLoads(queue,active);
        unsigned starts{};
        for (std::size_t i=0;i<playerCapacity;++i) if (granted[i]) {
            if (tick==1) assert(i>=playerCapacity-2);
            ++starts; ++phase[i];
            completion[i]=tick+2+int(i%6);
        }
        peak=(std::max)(peak,active+starts);
        assert(starts<=2 && active+starts<=6);
    }
    assert(loaded==playerCapacity && peak==6);
    std::vector<PeerLoad> waiting{{1.f,0},{.5f,1},{5.f,2}};
    const auto saturated=grantPeerLoads(waiting,6);
    assert(std::none_of(saturated.begin(),saturated.end(),[](bool v){return v;}));
    const auto nearest=grantPeerLoads(waiting,5);
    assert(nearest[1] && !nearest[0] && !nearest[2]);
}
