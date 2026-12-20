#include "../world-names.hpp"
#include <cassert>
#include <limits>

using namespace online;
int main() {
    std::vector<NameCandidate> group{
        {4,{0,0,.4f,.1f},5,false,false},{5,{.1f,0,.5f,.1f},8,true,false},
        {6,{.5f,0,.9f,.1f},7,false,false},{7,{0,.2f,.4f,.3f},6,false,false},
        {8,{0,.2f,.4f,.3f},7.5f,false,true},{9,{0,.5f,0,.6f},2,false,true},
        {10,{0,.5f,1,.6f},std::numeric_limits<float>::quiet_NaN(),true,true}
    };
    assert((visibleWorldNames(group)==std::vector<std::size_t>{5,8,6}));
    group.clear();
    for (std::size_t i=0;i<12;++i) {
        const float x=static_cast<float>(i)*.08f;
        group.push_back({i,{x,0,x+.07f,.05f},i<6 ? 4.f : 34.f,false,false});
    }
    assert((visibleWorldNames(group)==std::vector<std::size_t>{0,1,2,3,4,5,6,7}));
    for (auto& c:group) c.range=40.f;
    group[11].aimed=true;
    assert((visibleWorldNames(group)==std::vector<std::size_t>{11,0}));
    group.resize(4);
    assert(visibleWorldNames(group).size()==4);

    assert(worldNameEdgeFade({.1f,.1f,.9f,.9f})==1.f);
    assert(worldNameEdgeFade({-.01f,.3f,.1f,.35f})==0.f);
    const auto fading=worldNameEdgeFade({.01f,.3f,.1f,.35f});
    assert(fading>0.f && fading<1.f);

    group={{1,{.1f,.3f,.2f,.4f},5,false,true},{2,{.203f,.3f,.3f,.4f},6,false,false}};
    assert((visibleWorldNames(group)==std::vector<std::size_t>{1}));
    group.back().retained=true;
    assert((visibleWorldNames(group)==std::vector<std::size_t>{1,2}));
}
