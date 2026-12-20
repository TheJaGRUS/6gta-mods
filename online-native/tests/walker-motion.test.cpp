#include "../walker-motion.hpp"
#include <cassert>

namespace {
bool close(float a,float b) { return std::abs(a-b) < .001f; }

void delayedReports() {
    online::WalkerTrail path;
    for (const int t : {1000,1060,1165,1210,1330}) {
        path.observe({(t-1000)*.001f,0.f,0.f,355.f},t);
    }
    float previous = .10f;
    for (int now=1230; now<1460; now+=7) {
        const auto frame = path.render(now,130);
        assert(close(frame.pose.x,(now-1130)*.001f));
        assert(close(frame.vx,1.f));
        assert(frame.pose.x >= previous && frame.pose.x-previous < .009f);
        previous = frame.pose.x;
    }
    // Repackaging a stationary position for another second cannot extend motion.
    for (int now=1340; now<2400; now+=40) path.observe({.33f,0.f,0.f,5.f},now);
    const auto stopped = path.render(2400,130);
    assert(close(stopped.pose.x,.33f) && stopped.vx==0.f && stopped.pose.heading==5.f);
    path.observe({21.f,10.f,0.f,2.f},2410);
    const auto warped = path.render(2410,130);
    assert(warped.pose.x==21.f && warped.vx==0.f);
}

void transitionsAndSteering() {
    using namespace online;
    WalkerSteering steering;
    WalkerFrame f{{0.f,0.f,0.f,90.f},1.f,0.f};
    assert(steering.plan(f.pose,f,1200).action==WalkerAction::walk);
    for (int t=1210;t<1800;t+=10) {
        f.pose.x = (t-1200)*.001f;
        assert(steering.plan(f.pose,f,t).action==WalkerAction::none);
    }
    f.vx = 0.f;
    assert(steering.plan(f.pose,f,1800).action==WalkerAction::stand);
    for (int t=1850;t<2150;t+=50) assert(steering.plan(f.pose,f,t).action==WalkerAction::none);
    f.vy = 3.2f;
    const auto run = steering.plan(f.pose,f,2200);
    assert(run.action==WalkerAction::walk && run.blend==2.f && run.goal.y>2.f);
    assert(steering.plan({20.f,0.f,0.f,0.f},f,2250).action==WalkerAction::warp);
    assert(steering.plan(f.pose,f,2260).action==WalkerAction::walk);
}

void simulatedEngine(int frameMs) {
    using namespace online;
    WalkerTrail trail;
    WalkerSteering steering;
    Pose ped{}, goal{};
    bool walking = false;
    int goals = 0, warps = 0, network = 0;
    float maxError = 0.f;
    // At 5 Hz the owner advances 0.24 m. One packet in four arrives late,
    // then another arrives nearly immediately. The source stops after 5 s.
    for (int t = 0; t <= 7000; t += frameMs) {
        while (network <= 25 && network*200 + (network%4==2 ? 110 : 0) <= t) {
            trail.observe({network*.24f,0.f,0.f,270.f},1000+t);
            ++network;
        }
        const auto frame = trail.render(1000+t,230);
        const auto command = steering.plan(ped,frame,1000+t);
        if (command.action == WalkerAction::walk) { ++goals; walking = true; goal = command.goal; }
        if (command.action == WalkerAction::stand) walking = false;
        if (command.action == WalkerAction::warp) { ++warps; ped = command.goal; }
        if (walking) ped.x += std::clamp(goal.x-ped.x,-frameMs*.0013f,frameMs*.0013f);
        maxError = std::max(maxError,std::abs(frame.pose.x-ped.x));
    }
    assert(warps==0 && goals>1 && goals<16);
    assert(maxError<.85f && std::abs(ped.x-6.f)<.46f && !walking);
}

void peerGroundModes() {
    using namespace online;
    GroundTravel travel;
    Pose p{};
    assert(!travel.candidate(true,-1,p,1000)); // stationary F3 placement
    p.x = .18f;
    assert(travel.candidate(true,-1,p,1250));
    assert(!travel.candidate(true,-1,p,2250)); // old bot rows never keep a walk alive
    for (int gait : {-1,0}) assert(travel.candidate(false,gait,p,2300));
    for (int gait : {4,5,6}) assert(!travel.candidate(false,gait,p,2300));
    for (int gait : {1,2,3}) assert(travel.candidate(false,gait,p,2310));
    p.z += 2.f;
    assert(!travel.candidate(false,1,p,2320)); // an old gait cannot mask takeoff
    p.x += 18.f;
    assert(!travel.candidate(false,1,p,2390)); // teleport
    p.x += .2f;
    assert(travel.candidate(false,1,p,2720));

    WalkerSteering steering;
    WalkerFrame f{p,3.f,0.f};
    assert(steering.plan(p,f,3000,3).blend==3.f);
    f.vx = 0.f;
    assert(steering.plan(p,f,3350,3).action==WalkerAction::stand);
    f.vx = 1.4f;
    assert(steering.plan(p,f,3410,1).action==WalkerAction::walk);
}

void stationaryNetworkPlayer() {
    using namespace online;
    const Pose target{18,22,1.027f,35};
    Pose planted=target;
    planted.z-=.16f; // skeletal origin at rest differs from the spawn template
    assert(!belowConfirmedFloor(planted,target,target,.2f));
    auto buried=target;
    buried.z-=.75f;
    assert(belowConfirmedFloor(buried,target,target,.2f));
    auto otherFloor=target;
    otherFloor.x+=.6f;
    assert(!belowConfirmedFloor(buried,target,otherFloor,.2f));
    otherFloor=target;
    otherFloor.z+=3.f;
    assert(!belowConfirmedFloor(buried,target,otherFloor,.2f));
    PeerPoseCorrection correction;
    GroundTravel travel;
    WalkerSteering steering;
    int stands=0;
    for (int t=1000;t<4000;t+=50) {
        assert(!correction.required(planted,target,0));
        if (travel.candidate(false,0,target,t)) {
            const auto response=steering.plan(planted,{target,0.f,0.f},t,0);
            assert(response.action==WalkerAction::stand || response.action==WalkerAction::none);
            if (response.action==WalkerAction::stand) ++stands;
        }
    }
    assert(stands==1);
    auto airborne=target;
    airborne.z+=.38f;
    assert(!travel.candidate(false,0,airborne,4050));
    assert(correction.required(planted,airborne,0));
    auto far=target;
    far.x+=18.f;
    assert(!travel.candidate(false,2,far,4100));
    assert(correction.required(airborne,far,2));
    // A seatless moving vehicle with gait zero is not issued a walk task.
    for (int t=4150;t<5200;t+=50) { far.x+=.45f; assert(!travel.candidate(false,0,far,t)); }
    assert(travel.candidate(false,0,far,5450));
    assert(travel.candidate(false,1,far,5500));
    assert(!travel.candidate(false,6,far,5550));
}
}

int main() { delayedReports(); transitionsAndSteering(); simulatedEngine(7); simulatedEngine(43); peerGroundModes(); stationaryNetworkPlayer(); }
