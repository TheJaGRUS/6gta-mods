#pragma once

#include "local-bridge.hpp"
#include <algorithm>
#include <cmath>

namespace online {
struct WalkerFrame {
    Pose pose;
    float vx{}, vy{};
};

inline float walkerDistance(Pose from, Pose to) {
    return std::hypot(to.x-from.x, to.y-from.y);
}

inline bool belowConfirmedFloor(Pose current, Pose target, Pose groundSample, float rootHeight) {
    // Only use the sample directly under this replica. A nearby hill or bridge can have a different floor.
    return walkerDistance(current, groundSample) <= .4f && walkerDistance(target, groundSample) <= .4f &&
        std::abs(target.z - groundSample.z) < .25f && current.z < groundSample.z - rootHeight - .45f;
}

// F3 bot rows contain positions only. Require actual horizontal movement, and
// reject discontinuities even when an older player gait packet still says walk.
class GroundTravel {
    Pose previous{};
    std::uint64_t changed{}, stepped{}, discontinuityUntil{}, lastWalkingGait{};
    bool initialized{};
public:
    bool candidate(bool bot, int gait, Pose target, std::uint64_t now) {
        if (!initialized) { previous = target; changed = now; initialized = true; }
        const float side = walkerDistance(previous,target), height = std::abs(previous.z-target.z);
        if (side > .012f || height > .025f) {
            const float dt = std::clamp(static_cast<float>(now-changed)*.001f,.04f,.6f);
            if (side > std::max(1.6f,dt*11.f) || height > std::min(1.4f,.3f+side) ||
                (!bot && gait<=0 && height>.09f+side*.35f)) {
                stepped = 0;
                discontinuityUntil = now+300;
            } else if (side > .012f) stepped = now;
            changed = now;
            previous = target;
        }
        if (now < discontinuityUntil) return false;
        if (bot) return stepped && now-stepped < 900;
        if (gait>=1 && gait<=3) { lastWalkingGait=now; return true; }
        // A stopped player remains controlled by a standing task, with floor contact
        // from the engine. A moving, unbound vehicle also reports gait zero; only
        // admit it after the stream stops changing and its floor has been verified.
        return gait<=0 && (now-changed>=180 || (lastWalkingGait && now-lastWalkingGait<=220));
    }
};

class PeerPoseCorrection {
    Pose previous{};
    bool observed{};
public:
    bool required(Pose current, Pose target, int gait) {
        const bool duplicate=!observed || (walkerDistance(previous,target)<.015f && std::abs(previous.z-target.z)<.025f);
        if (!observed || !duplicate) previous=target;
        observed=true;
        const float side=walkerDistance(current,target), height=std::abs(current.z-target.z);
        // While waiting for the ground probe, repeated idle snapshots must not
        // lift a planted ped by the difference between two skeletal root poses.
        if (duplicate && gait<=0 && side<.35f && height<1.3f) return false;
        return std::hypot(side,height)>.08f;
    }
};

// The bridge can repeat the last population row in multiple player snapshots.
// Those repeats must not prolong walking after a reporter has stopped.
class WalkerTrail {
    struct Sample { Pose pose; std::uint64_t time; };
    std::array<Sample, 12> samples{};
    std::size_t count{};
public:
    void observe(Pose pose, std::uint64_t now) {
        if (count) {
            auto& last = samples[count-1];
            const float distance = walkerDistance(last.pose, pose);
            if (distance < .005f && std::abs(last.pose.z-pose.z) < .02f) {
                last.pose.heading = pose.heading;
                return;
            }
            if (now == last.time) { last.pose = pose; return; }
            // Never interpolate across a teleport, a pause, or a new reporting epoch.
            if (now < last.time || now-last.time > 800 || distance > 6.f || std::abs(last.pose.z-pose.z) > 4.f) count = 0;
        }
        if (count == samples.size()) {
            std::move(samples.begin()+1, samples.end(), samples.begin());
            --count;
        }
        samples[count++] = {pose, now};
    }

    WalkerFrame render(std::uint64_t now, std::uint64_t delay) const {
        if (!count) return {};
        const auto cursor = now > delay ? now-delay : 0;
        const auto& last = samples[count-1];
        if (count == 1 || cursor < samples[0].time) return {samples[0].pose};
        if (cursor >= last.time + 80) return {last.pose};
        std::size_t i = 1;
        while (i+1 < count && samples[i].time <= cursor) ++i;
        const auto& a = samples[i-1];
        const auto& b = samples[i];
        const float span = static_cast<float>(b.time-a.time);
        const float t = std::min(1.f, static_cast<float>(cursor-a.time)/span);
        WalkerFrame frame;
        frame.pose = {a.pose.x+(b.pose.x-a.pose.x)*t, a.pose.y+(b.pose.y-a.pose.y)*t,
                      a.pose.z+(b.pose.z-a.pose.z)*t, a.pose.heading+std::remainder(b.pose.heading-a.pose.heading,360.f)*t};
        // Two delayed packets can be delivered on adjacent render frames. Use a
        // longer velocity baseline on a straight segment, stopping at a turn.
        auto start = i-1;
        const float dx = b.pose.x-a.pose.x, dy = b.pose.y-a.pose.y;
        while (start && b.time-samples[start].time < 150) {
            const auto& older = samples[start-1].pose;
            if ((samples[start].pose.x-older.x)*dx + (samples[start].pose.y-older.y)*dy <= 0.f) break;
            --start;
        }
        const float seconds = std::max(.04f,static_cast<float>(b.time-samples[start].time)*.001f);
        frame.vx = (b.pose.x-samples[start].pose.x)/seconds;
        frame.vy = (b.pose.y-samples[start].pose.y)/seconds;
        const float speed = std::hypot(frame.vx,frame.vy);
        if (speed > 8.f) { frame.vx *= 8.f/speed; frame.vy *= 8.f/speed; }
        return frame;
    }
};

enum class WalkerAction { none, walk, stand, warp };
struct WalkerCommand {
    WalkerAction action{WalkerAction::none};
    Pose goal{};
    float blend{};
};

class WalkerSteering {
    int gait{-1};
    Pose goal{};
    std::uint64_t issued{}, offCourseSince{};
public:
    WalkerCommand plan(Pose current, WalkerFrame frame, std::uint64_t now, int reportedGait = -1) {
        const float error = walkerDistance(current,frame.pose);
        if (error < 2.5f) offCourseSince = 0;
        else if (!offCourseSince) offCourseSince = now;
        if (error > 6.f || std::abs(current.z-frame.pose.z) > 4.f ||
            (offCourseSince && now-offCourseSince > 1800)) {
            *this = {};
            return {WalkerAction::warp,frame.pose};
        }
        const float speed = std::hypot(frame.vx,frame.vy);
        // A stopped source can leave a small residual distance after the last stride.
        // Approach its final position once, then let the idle animation settle.
        if (speed < .18f && error < (gait == 0 ? .8f : .45f)) {
            if (gait == 0) return {};
            gait = 0;
            return {WalkerAction::stand,frame.pose};
        }
        const int nextGait = speed >= .18f && reportedGait >= 1 && reportedGait <= 3
            ? reportedGait : (speed > (gait == 2 ? 2.15f : 2.6f) ? 2 : 1);
        auto ahead = frame.pose;
        ahead.x += frame.vx * .9f;
        ahead.y += frame.vy * .9f;
        const auto elapsed = now-issued;
        if (gait == nextGait && (elapsed < 300 ||
            (walkerDistance(goal,ahead) < .65f && std::abs(goal.z-ahead.z) < .8f && elapsed < 1800))) return {};
        gait = nextGait;
        goal = ahead;
        issued = now;
        return {WalkerAction::walk,ahead,static_cast<float>(gait)};
    }
};
}
