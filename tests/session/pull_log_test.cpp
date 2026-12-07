#include "tp/core/session/pull_log.hpp"

#include "tp/core/engine/wear.hpp"
#include "tp/core/session/inspect.hpp"
#include "tp/core/session/session.hpp"
#include "tp/core/units/constants.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <vector>

#include "../controls/reference_controls.hpp"
#include "../sled/reference_sled.hpp"
#include "../track/reference_track.hpp"
#include "../vehicle/reference_vehicle.hpp"

namespace tp::session {
namespace {

constexpr double kDt_s = 0.001;
constexpr std::int64_t kStep_ns = kSimulationStepNs;
constexpr run::Rules kRules{.track_length_m = 100.0,
                            .max_duration_s = 120.0,
                            .lane_width_m = 12.0,
                            .full_pull_line_m = 100.0};
constexpr int kMostSteps = 200000;

Session make(const sled::Params& sled = sled::testing::reference_params(),
             const vehicle::Params& tractor = vehicle::testing::reference_params()) {
    std::optional<Session> session = Session::create({.tractor = tractor,
                                                      .sled = sled,
                                                      .ground = track::testing::reference_params(),
                                                      .rules = kRules,
                                                      .layout = Layout::kPro,
                                                      .easy = controls::testing::kReferenceEasy,
                                                      .pro = controls::testing::kReferencePro});
    if (!session) {
        std::abort();
    }
    return *session;
}

// Rev up in neutral, 6th, the clutch slipped in over 3 s, full throttle.
Controls driving(double t_s) {
    constexpr double kRevUp_s = 0.5;
    constexpr double kClutchIn_s = 3.0;
    return {.throttle = t_s < kRevUp_s ? 0.0 : 1.0,
            .clutch_pedal = std::clamp(1.0 - ((t_s - 1.0) / kClutchIn_s), 0.0, 1.0),
            .gear = 6};
}

// The pull to its end, a step at a time; afterwards, a step more, which
// logs nothing.
void pull(Session& session) {
    for (int i = 0; !session.result() && i < kMostSteps; ++i) {
        session.advance(driving(i * kDt_s), kStep_ns);
    }
    session.advance(driving(0.0), kStep_ns);
}

TEST(PullLog, HoldsItsCapacityAndNoMore) {
    PullLog log;
    for (std::size_t i = 0; i < kLogCapacity; ++i) {
        ASSERT_TRUE(log.record({.time_s = static_cast<float>(i)}));
    }
    EXPECT_FALSE(log.record({}));
    EXPECT_EQ(log.samples().size(), kLogCapacity);
    EXPECT_EQ(log.samples().back().time_s, static_cast<float>(kLogCapacity - 1));
    log.clear();
    EXPECT_TRUE(log.samples().empty());
}

// Full, the log still ends where the pull ended: the last slot takes it.
TEST(PullLog, AFullLogStillEndsAtTheEnd) {
    PullLog log;
    for (std::size_t i = 0; i < kLogCapacity; ++i) {
        ASSERT_TRUE(log.record({.time_s = static_cast<float>(i)}));
    }
    constexpr float kEnd_s = 1e4F;
    log.record_end({.time_s = kEnd_s});
    EXPECT_EQ(log.samples().size(), kLogCapacity);
    EXPECT_EQ(log.samples().back().time_s, kEnd_s);
    PullLog room;
    room.record_end({.time_s = kEnd_s});
    EXPECT_EQ(room.samples().size(), 1U);
}

// A sample every 50 ms of the pull's clock from the green flag, none
// before it, and the last where the pull ended: its time and distance.
TEST(PullLog, SamplesThePullEveryFiftyMillisecondsAndWhereItEnded) {
    Session session = make();
    EXPECT_TRUE(session.pull_log().samples().empty()) << "nothing before the flag";
    pull(session);
    const auto samples = session.pull_log().samples();
    const run::Result result = session.result().value_or(run::Result{});
    ASSERT_GT(samples.size(), 2U);
    for (std::size_t i = 0; i + 1 < samples.size(); ++i) {
        EXPECT_NEAR(samples[i].time_s, static_cast<double>(i + 1) * kLogInterval_s, 1e-5) << i;
        if (i > 0) {
            EXPECT_GE(samples[i].pulled_m, samples[i - 1].pulled_m) << i;
        }
    }
    EXPECT_FLOAT_EQ(samples.back().time_s, static_cast<float>(result.time_s));
    EXPECT_NEAR(samples.back().pulled_m, result.distance_m, 0.01);
}

// Each sample is the pull as it stood at that step: as the snapshot shows
// it, and the wheels' surface faster than the ground while they slip.
TEST(PullLog, RecordsThePullAsItStood) {
    Session session = make();
    std::size_t checked = 0;
    for (int i = 0; !session.result() && i < kMostSteps; ++i) {
        const std::size_t before = session.pull_log().samples().size();
        session.advance(driving(i * kDt_s), kStep_ns);
        const auto samples = session.pull_log().samples();
        if (samples.size() == before) {
            continue;
        }
        const LogSample& s = samples.back();
        const Snapshot& now = session.current();
        EXPECT_EQ(s.time_s, static_cast<float>(now.time_s));
        EXPECT_EQ(s.pulled_m, static_cast<float>(now.pulled_m));
        EXPECT_EQ(s.slip_ratio, static_cast<float>(now.slip_ratio));
        EXPECT_EQ(s.engine_omega_rad_s, static_cast<float>(now.engine_omega_rad_s));
        EXPECT_EQ(s.chain_tension_n, static_cast<float>(now.chain_tension_n));
        EXPECT_EQ(s.front_axle_load_n, static_cast<float>(now.front_axle_load_n));
        EXPECT_EQ(s.pitch_rad, static_cast<float>(now.tractor_pitch_rad));
        EXPECT_EQ(s.gear, now.gear);
        if (s.slip_ratio > 0.1F) {
            EXPECT_GT(s.wheel_speed_m_s, s.ground_speed_m_s) << s.time_s;
        }
        EXPECT_GE(s.rear_axle_load_n, 0.0F);
        ++checked;
    }
    EXPECT_GT(checked, 100U);
}

// The pull's wear so far climbs from 0 to the wear the whole pull adds;
// an engine that does not wear logs none.
TEST(PullLog, LogsTheWearThePullAddsAsItGoes) {
    vehicle::Params tractor = vehicle::testing::reference_params();
    const engine::Durability durability{.wear_per_full_load_s = 0.001,
                                        .rev_limit_rad_s = 100.0,
                                        .wear_per_rev_share_s = 0.01,
                                        .boost_limit_pa = 1.0e5,
                                        .heat_limit_k = 330.0};
    tractor.engine.durability = durability;
    Session worn = make(sled::testing::reference_params(), tractor);
    pull(worn);
    const auto samples = worn.pull_log().samples();
    ASSERT_FALSE(samples.empty());
    const std::optional<run::Result>& result = worn.result();
    if (!result) {
        FAIL() << "the pull ended";
    }
    float before = 0.0F;
    for (const LogSample& s : samples) {
        EXPECT_GE(s.pull_wear, before) << s.time_s;
        before = s.pull_wear;
    }
    EXPECT_GT(samples.back().pull_wear, 0.0F);
    EXPECT_EQ(samples.back().pull_wear,
              static_cast<float>(engine::wear_of(durability, result->stress)));

    Session fresh = make();
    pull(fresh);
    for (const LogSample& s : fresh.pull_log().samples()) {
        EXPECT_EQ(s.pull_wear, 0.0F);
    }
}

// The log follows the pull's steps, not the frames: the same controls in
// frames of a step or of 50 log the same samples.
TEST(PullLog, IsTheSameHoweverTheTimeIsSplitIntoFrames) {
    constexpr int kFrameSteps = 50;
    // The controls held for each 50-step frame, the same either way.
    const auto held = [](int step) {
        return driving(static_cast<double>(step - (step % kFrameSteps)) * kDt_s);
    };
    Session by_steps = make();
    for (int i = 0; !by_steps.result() && i < kMostSteps; ++i) {
        by_steps.advance(held(i), kStep_ns);
    }
    Session by_frames = make();
    for (int i = 0; !by_frames.result() && i < kMostSteps; i += kFrameSteps) {
        by_frames.advance(held(i), kFrameSteps * kStep_ns);
    }
    const auto a = by_steps.pull_log().samples();
    const auto b = by_frames.pull_log().samples();
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
        EXPECT_EQ(a[i].pulled_m, b[i].pulled_m) << i;
        EXPECT_EQ(a[i].engine_power_w, b[i].engine_power_w) << i;
    }
}

// A restarted pull logs afresh: as a new session pulling it.
TEST(PullLog, ARestartedPullLogsAfresh) {
    const auto stop_short = [](double t_s) {
        constexpr double kBrakeFrom_s = 5.0;
        return t_s < kBrakeFrom_s ? driving(t_s)
                                  : Controls{.throttle = 0.0,
                                             .clutch_pedal = 1.0,
                                             .gear = 6,
                                             .brake_left = 1.0,
                                             .brake_right = 1.0};
    };
    const auto pull_short = [&](Session& session) {
        for (int i = 0; !session.result() && i < kMostSteps; ++i) {
            session.advance(stop_short(i * kDt_s), kStep_ns);
        }
    };
    Session restarted = make();
    pull_short(restarted);
    ASSERT_TRUE(restarted.may_restart());
    restarted.restart();
    EXPECT_TRUE(restarted.pull_log().samples().empty());
    pull_short(restarted);
    Session fresh = make();
    pull_short(fresh);
    const auto again = restarted.pull_log().samples();
    const auto first = fresh.pull_log().samples();
    ASSERT_EQ(again.size(), first.size());
    EXPECT_EQ(again.back().pulled_m, first.back().pulled_m);
    EXPECT_EQ(again.back().time_s, first.back().time_s);
}

// In a whole turn a full pull's sled rolls on past the line until it
// stops: the log goes on with it, on the same clock, and ends where the
// sled stopped, not at the line.
TEST(PullLog, AWholeTurnsFullPullLogsOnUntilTheSledStops) {
    sled::Params light = sled::testing::reference_params();
    light.box_mass_kg = 0.0;
    light.knives.count = 0;
    light.pushdown_start_m = kRules.track_length_m;
    Session session = make(light);
    // As if the turn had come from the parking: past the line the sled
    // rolls on (turn::Stage::kReleasing) rather than the run standing.
    turn::State from_the_parking = Inspector::turn_state(session);
    from_the_parking.from_the_parking = true;
    Inspector::set_turn_state(session, from_the_parking);
    int i = 0;
    for (; !session.result() && i < kMostSteps; ++i) {
        session.advance(driving(i * kDt_s), kStep_ns);
    }
    const run::Result result = session.result().value_or(run::Result{});
    ASSERT_EQ(result.ending, run::Ending::kFullPull);
    const std::size_t at_the_line = session.pull_log().samples().size();
    // Off the throttle, the clutch pressed: the sled stops by itself.
    for (int more = 0; more < kMostSteps && session.current().sled_speed_m_s > 0.0; ++more) {
        session.advance({.throttle = 0.0, .clutch_pedal = 1.0, .gear = 6}, kStep_ns);
    }
    const auto samples = session.pull_log().samples();
    ASSERT_GT(samples.size(), at_the_line);
    for (std::size_t k = 0; k + 1 < samples.size(); ++k) {
        EXPECT_NEAR(samples[k].time_s, static_cast<double>(k + 1) * kLogInterval_s, 1e-5) << k;
    }
    EXPECT_GT(samples.back().time_s, static_cast<float>(result.time_s));
    EXPECT_GT(samples.back().pulled_m, static_cast<float>(result.distance_m));
    // The last sample is where the sled stopped.
    EXPECT_EQ(session.current().sled_speed_m_s, 0.0);
    EXPECT_EQ(samples.back().pulled_m, static_cast<float>(session.current().pulled_m));
    // Ended: steps after the sled stopped log nothing more.
    const std::size_t ended = samples.size();
    session.advance({.throttle = 0.0, .clutch_pedal = 1.0, .gear = 6}, 100 * kStep_ns);
    EXPECT_EQ(session.pull_log().samples().size(), ended);
}

// A disqualified pull's log runs on past its result as well, while its
// sled rolls on in a whole turn, and ends where the sled stopped: the
// whole run, whatever its ending.
TEST(PullLog, ADisqualifiedPullsLogRunsOnUntilTheSledStops) {
    sled::Params light = sled::testing::reference_params();
    light.box_mass_kg = 0.0;
    light.knives.count = 0;
    light.pushdown_start_m = kRules.track_length_m;
    Session session = make(light);
    turn::State from_the_parking = Inspector::turn_state(session);
    from_the_parking.from_the_parking = true;
    Inspector::set_turn_state(session, from_the_parking);
    // Steered hard left once under way: onto the chalk line.
    const auto off_line = [](double t_s) {
        constexpr double kSteerFrom_s = 6.0;
        Controls controls = driving(t_s);
        controls.steering = t_s < kSteerFrom_s ? 0.0 : 1.0;
        return controls;
    };
    for (int i = 0; !session.result() && i < kMostSteps; ++i) {
        session.advance(off_line(i * kDt_s), kStep_ns);
    }
    const run::Result result = session.result().value_or(run::Result{});
    ASSERT_EQ(result.ending, run::Ending::kOutOfBounds);
    for (int more = 0; more < kMostSteps && session.current().sled_speed_m_s > 0.0; ++more) {
        session.advance({.throttle = 0.0, .clutch_pedal = 1.0, .gear = 6}, kStep_ns);
    }
    const auto samples = session.pull_log().samples();
    EXPECT_GT(samples.back().time_s, static_cast<float>(result.time_s));
    EXPECT_EQ(samples.back().pulled_m, static_cast<float>(session.current().pulled_m));
}

}  // namespace
}  // namespace tp::session
