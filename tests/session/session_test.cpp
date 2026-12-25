#include "tp/core/session/session.hpp"

#include "tp/core/chassis/chassis.hpp"
#include "tp/core/engine/engine.hpp"
#include "tp/core/hash/fnv1a.hpp"
#include "tp/core/math/random.hpp"
#include "tp/core/session/inspect.hpp"
#include "tp/core/tow/tow.hpp"
#include "tp/core/units/constants.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <optional>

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
// A run never lasts this long: the session's runs below all end first.
constexpr std::int64_t kLongerThanAnyRun_ns = 200 * kNanosecondsPerSecond;

Setup reference_setup(Layout layout) {
    return {.tractor = vehicle::testing::reference_params(),
            .sled = sled::testing::reference_params(),
            .ground = track::testing::reference_params(),
            .rules = kRules,
            .layout = layout,
            .easy = controls::testing::kReferenceEasy,
            .pro = controls::testing::kReferencePro};
}

Session make(const Setup& setup) {
    std::optional<Session> session = Session::create(setup);
    if (!session) {
        std::abort();
    }
    return *session;
}

// The hash of a session at the line whose pull is `run`, with the layout's
// `assist`: its turn is the pull alone, over once the run has ended.
std::uint64_t at_the_line_hash(const Session& session, const run::State& run,
                               const controls::AssistState& assist) {
    turn::State turn = turn::at_the_line(Inspector::model(session));
    turn.run = run;
    turn.stage = run.result ? turn::Stage::kParked : turn::Stage::kPulling;
    hash::Fnv1a hash;
    turn::hash_append(hash, turn);
    controls::hash_append(hash, assist);
    return hash.value();
}

// Advances `session` in frames of `frame_ns` with `controls` until its run
// has ended.
void run_to_the_end(Session& session, const Controls& controls, std::int64_t frame_ns) {
    for (std::int64_t t_ns = 0; !session.result() && t_ns < kLongerThanAnyRun_ns;
         t_ns += frame_ns) {
        session.advance(controls, frame_ns);
    }
}

// The pro driver: rev up in neutral, select 6th, slip the clutch in over
// 3 s, pull at full throttle with a steering correction on the way, left
// then right, past the dead zone.
Controls pro_script(double t_s) {
    Controls controls{.throttle = t_s < 0.5 ? 0.0 : 1.0,
                      .clutch_pedal = 1.0,
                      .gear = t_s < 0.5 ? driveline::kNeutral : 6};
    if (t_s >= 3.0) {
        controls.clutch_pedal = t_s < 6.0 ? 1.0 - (t_s - 3.0) / 3.0 : 0.0;
    }
    constexpr double kCorrection = 0.1;
    if (t_s > 7.0 && t_s < 7.5) {
        controls.steering = kCorrection;
    } else if (t_s >= 7.5 && t_s < 8.0) {
        controls.steering = -kCorrection;
    }
    return controls;
}

TEST(Session, ValidatesItsSetup) {
    EXPECT_FALSE(validate(reference_setup(Layout::kPro)));
    EXPECT_FALSE(validate(reference_setup(Layout::kEasy)));

    session::Setup setup = reference_setup(Layout::kPro);
    setup.tractor.chassis.mass_kg = -1.0;
    EXPECT_EQ(validate(setup), SetupError::kTractor);
    EXPECT_FALSE(Session::create(setup));

    setup = reference_setup(Layout::kPro);
    setup.sled.box_mass_kg = -1.0;
    EXPECT_EQ(validate(setup), SetupError::kSled);

    setup = reference_setup(Layout::kPro);
    setup.rules.lane_width_m = 0.0;
    EXPECT_EQ(validate(setup), SetupError::kRules);

    setup = reference_setup(Layout::kPro);
    setup.max_steps_per_frame = 0;
    EXPECT_EQ(validate(setup), SetupError::kMaxStepsPerFrame);

    // Fenders that would stop the hitch behind the hook: the chain could
    // never go on in a whole turn. The pull alone starts hooked on.
    setup = reference_setup(Layout::kPro);
    setup.sled.body.front_behind_hook_m = 2.0;
    EXPECT_FALSE(validate(setup));
    setup.parking = turn::Parking{.x_m = -15.0, .y_m = -10.0};
    EXPECT_EQ(validate(setup), SetupError::kFenders);
    setup.sled.body = {};
    EXPECT_FALSE(validate(setup)) << "no body";

    setup = reference_setup(Layout::kPro);
    setup.sled.body.width_m = 0.0;
    EXPECT_EQ(validate(setup), SetupError::kSled);

    setup = reference_setup(Layout::kPro);
    setup.solids.count = 1;
    EXPECT_EQ(validate(setup), SetupError::kSolids) << "a solid without sides";

    setup = reference_setup(Layout::kPro);
    setup.pile = {.x_m = 135.0,
                  .height_m = 2.6,
                  .half_length_m = 5.0,
                  .half_width_m = 5.0,
                  .end_length_m = 4.0};
    EXPECT_FALSE(validate(setup));
    setup.pile.half_length_m = 0.5;
    EXPECT_EQ(validate(setup), SetupError::kPile) << "a wall";
}

// The sled may start off the centre line, as far as keeps the tractor's
// tires kStartClearance_m inside the chalk lines, and no further.
TEST(SessionSetup, TheStartStaysWellInsideTheLane) {
    session::Setup setup = reference_setup(Layout::kPro);
    const double max_m = run::max_start_offset_m(setup.tractor, setup.rules);
    const double rear_edge_m =
        0.5 * (setup.tractor.chassis.rear_track_m + setup.tractor.rear_tire.size.section_width_m);
    const double front_edge_m =
        0.5 * (setup.tractor.chassis.front_track_m + setup.tractor.front_tire.section_width_m);
    EXPECT_DOUBLE_EQ(max_m, 0.5 * setup.rules.lane_width_m - std::max(rear_edge_m, front_edge_m) -
                                run::kStartClearance_m);
    ASSERT_GT(max_m, 2.0);
    for (const double y_m : {-max_m, 0.0, max_m}) {
        setup.start_y_m = y_m;
        EXPECT_FALSE(validate(setup)) << y_m;
    }
    for (const double y_m :
         {-max_m - 0.01, max_m + 0.01, std::numeric_limits<double>::infinity()}) {
        setup.start_y_m = y_m;
        EXPECT_EQ(validate(setup), SetupError::kStartPosition) << y_m;
    }
    setup.rules.lane_width_m = 4.0;
    EXPECT_EQ(run::max_start_offset_m(setup.tractor, setup.rules), 0.0);
    setup.start_y_m = 0.0;
    EXPECT_FALSE(validate(setup));
    // A session starts the sled where the setup puts it.
    setup = reference_setup(Layout::kPro);
    setup.start_y_m = -max_m;
    const std::optional<Session> session = Session::create(setup);
    if (!session) {
        FAIL() << "the session was refused";
    }
    EXPECT_DOUBLE_EQ(session->current().sled_y_m, -max_m);
    EXPECT_DOUBLE_EQ(session->current().tractor_y_m, -max_m);
}

// The easy layout's parameters only matter when the easy layout is played.
TEST(Session, ChecksTheEasyLayoutOnlyWhenItIsPlayed) {
    session::Setup setup = reference_setup(Layout::kEasy);
    setup.easy.steer_share = 0.0;
    EXPECT_EQ(validate(setup), SetupError::kEasyControls);
    setup.layout = Layout::kPro;
    EXPECT_FALSE(validate(setup));
}

// And the pro layout's only when it is played.
TEST(Session, ChecksTheProLayoutOnlyWhenItIsPlayed) {
    session::Setup setup = reference_setup(Layout::kPro);
    setup.pro.steer_rate_per_s = 0.0;
    EXPECT_EQ(validate(setup), SetupError::kProControls);
    setup.layout = Layout::kEasy;
    EXPECT_FALSE(validate(setup));
}

// The session is the run, stepped as a front end would by hand: the same
// state after every step, bit for bit, the pro layout's steering included.
// A counting pull's breakdown goes to the run (the turn's), so its engine
// may break as the event's draw says; without one it never does.
TEST(Session, PassesTheBreakdownToTheRun) {
    session::Setup setup = reference_setup(Layout::kPro);
    EXPECT_FALSE(Inspector::run_state(make(setup)).breakdown.has_value());
    setup.breakdown = run::Breakdown{.wear_before = 0.4, .draw = 0.125};
    const Session session = make(setup);
    const std::optional<run::Breakdown>& breakdown = Inspector::run_state(session).breakdown;
    ASSERT_TRUE(breakdown.has_value());
    EXPECT_EQ(breakdown.value_or(run::Breakdown{}).wear_before, 0.4);
    EXPECT_EQ(breakdown.value_or(run::Breakdown{}).draw, 0.125);
}

// The pull so far: before it ends, the stress it has put on the engine
// (growing at full fuel); once it has ended, its result.
TEST(Session, SoFarIsThePullUntilItEnds) {
    session::Setup setup = reference_setup(Layout::kPro);
    // Stress counts only past an engine's limits: a low full-load limit.
    setup.tractor.engine.durability = engine::Durability{.wear_per_full_load_s = 0.001,
                                                         .rev_limit_rad_s = 1.0e3,
                                                         .wear_per_rev_share_s = 0.0,
                                                         .boost_limit_pa = 5.0e5,
                                                         .wear_per_bar_s = 0.0,
                                                         .heat_limit_k = 333.15,
                                                         .wear_per_k_s = 0.0,
                                                         .break_per_wear = 0.0};
    Session session = make(setup);
    constexpr int kMidPullSteps = 10'000;
    for (int i = 0; i < kMidPullSteps && !session.result(); ++i) {
        session.advance(pro_script(i * kDt_s), kStep_ns);
    }
    ASSERT_FALSE(session.result().has_value()) << "still pulling";
    const run::Result mid = session.so_far();
    EXPECT_EQ(mid.stress.full_load_s, Inspector::run_state(session).stress.full_load_s);
    EXPECT_GT(mid.stress.full_load_s, 0.0);
    EXPECT_EQ(mid.breakage, engine::Breakage::kNone);
    for (int i = kMidPullSteps; !session.result() && i < 200'000; ++i) {
        session.advance(pro_script(i * kDt_s), kStep_ns);
    }
    const std::optional<run::Result>& end = session.result();
    ASSERT_TRUE(end.has_value());
    EXPECT_EQ(session.so_far().distance_m, end.value_or(run::Result{}).distance_m);
    EXPECT_GE(session.so_far().stress.full_load_s, mid.stress.full_load_s);
}

TEST(Session, IsTheRunSteppedByHand) {
    const session::Setup setup = reference_setup(Layout::kPro);
    Session session = make(setup);
    run::State by_hand = run::start(Inspector::model(session));
    controls::AssistState steering;
    double most_steering = 0.0;
    const vehicle::Params& tractor = Inspector::model(session).tractor().params();
    for (int i = 0; !by_hand.result; ++i) {
        const Controls controls = pro_script(i * kDt_s);
        const controls::ProInput pro{.throttle = controls.throttle,
                                     .clutch_pedal = controls.clutch_pedal,
                                     .gear = controls.gear,
                                     .steering = controls.steering};
        run::step(by_hand, Inspector::model(session), kRules,
                  controls::pro(pro, setup.pro, steering, tractor, by_hand.pull.tractor, kDt_s),
                  kDt_s);
        session.advance(controls, kStep_ns);
        most_steering = std::max(most_steering, steering.steering);

        ASSERT_EQ(session.hash(), at_the_line_hash(session, by_hand, steering)) << "step " << i;
    }
    EXPECT_GT(most_steering, 0.0);
    const std::optional<run::Result>& result = session.result();
    if (!result || !by_hand.result) {
        FAIL() << "the run did not end";
    }
    EXPECT_EQ(result->distance_m, by_hand.result->distance_m);
    EXPECT_EQ(result->ending, by_hand.result->ending);
}

// The easy layout: the session runs the clutch assist and the steering
// exactly as controls::easy does before each step. A steering correction
// past the dead zone on the way carries the steering's state too, and the
// tractor stays in its lane.
TEST(Session, RunsTheClutchAssistOfTheEasyLayout) {
    const session::Setup setup = reference_setup(Layout::kEasy);
    Session session = make(setup);
    run::State by_hand = run::start(Inspector::model(session));
    controls::AssistState assist;
    const vehicle::Params& tractor = Inspector::model(session).tractor().params();
    // A correction to the left, then back to the right, past the dead zone.
    const auto steering_at = [](std::uint64_t step) {
        constexpr std::uint64_t kLeftFrom = 5000;
        constexpr std::uint64_t kRightFrom = 5500;
        constexpr std::uint64_t kStraightFrom = 6000;
        constexpr double kCorrection = 0.1;
        if (step >= kLeftFrom && step < kRightFrom) {
            return kCorrection;
        }
        return step >= kRightFrom && step < kStraightFrom ? -kCorrection : 0.0;
    };
    double most_steering = 0.0;
    for (std::uint64_t step = 0; !by_hand.result; ++step) {
        const double steering = steering_at(step);
        const vehicle::Input input =
            controls::easy({.throttle = 1.0, .gear = 6, .steering = steering}, setup.easy, assist,
                           tractor, by_hand.pull.tractor, kDt_s);
        run::step(by_hand, Inspector::model(session), kRules, input, kDt_s);
        session.advance({.throttle = 1.0, .gear = 6, .steering = steering}, kStep_ns);
        most_steering = std::max(most_steering, assist.steering);
    }
    EXPECT_GT(most_steering, 0.0);
    EXPECT_EQ(session.hash(), at_the_line_hash(session, by_hand, assist));
    const std::optional<run::Result>& result = session.result();
    if (!result) {
        FAIL() << "the run did not end";
    }
    EXPECT_GT(result->distance_m, 0.0);
}

// The frame time decides how many steps run, never their length: frames
// at 60 fps, 30 fps, faster than the step and exactly one step all give
// the same run.
TEST(Session, GivesTheSameRunHoweverTheTimeIsSplitIntoFrames) {
    // Steering past the dead zone, so the steering's state is carried too.
    const Controls pulling{.throttle = 1.0, .gear = 6, .steering = 0.1};
    constexpr std::array<std::int64_t, 4> kFrames_ns = {16'666'667, 33'333'333, 400'000, kStep_ns};
    std::optional<std::uint64_t> first_hash;
    std::optional<double> first_distance_m;
    for (const std::int64_t frame_ns : kFrames_ns) {
        Session session = make(reference_setup(Layout::kEasy));
        run_to_the_end(session, pulling, frame_ns);
        const std::optional<run::Result>& result = session.result();
        if (!result) {
            FAIL() << "the run did not end with " << frame_ns << " ns frames";
        }
        if (!first_hash || !first_distance_m) {
            first_hash = session.hash();
            first_distance_m = result->distance_m;
            continue;
        }
        EXPECT_EQ(session.hash(), *first_hash) << frame_ns << " ns frames";
        EXPECT_EQ(result->distance_m, *first_distance_m) << frame_ns << " ns frames";
    }
}

// A frame that took too long runs at most max_steps_per_frame steps and
// drops the rest of its time, so a slow frame never snowballs.
TEST(Session, CapsTheStepsOfOneFrame) {
    session::Setup setup = reference_setup(Layout::kPro);
    setup.max_steps_per_frame = 50;
    Session session = make(setup);
    const Frame frame = session.advance({}, kNanosecondsPerSecond);
    EXPECT_EQ(frame.steps, 50U);
    EXPECT_EQ(frame.dropped_ns, kNanosecondsPerSecond - 50 * kStep_ns);
    EXPECT_DOUBLE_EQ(session.current().time_s, 0.05);
}

TEST(Session, StartsAtTheStartLine) {
    const session::Setup setup = reference_setup(Layout::kPro);
    const Session session = make(setup);
    const Snapshot& start = session.current();
    EXPECT_EQ(start.time_s, 0.0);
    // The start line is at the sled's front: its rear wheels stand the
    // hook's distance behind it.
    EXPECT_EQ(start.pulled_m, 0.0);
    EXPECT_EQ(start.sled_x_m, -setup.sled.hook_ahead_of_wheels_m);
    EXPECT_GT(start.tractor_x_m, setup.sled.chain.length_m);
    EXPECT_EQ(start.tractor_y_m, 0.0);
    EXPECT_EQ(start.gear, driveline::kNeutral);
    EXPECT_TRUE(start.engine_running);
    EXPECT_EQ(start.box_ahead_of_wheels_m, setup.sled.box_start_ahead_of_wheels_m);
    EXPECT_EQ(start.pushdown, 0.0);
    EXPECT_EQ(start.berm_m3, 0.0);
    // The front tires carry their share of the weight at rest.
    const double weight_n = setup.tractor.chassis.mass_kg * units::kStandardGravity_m_s2;
    EXPECT_NEAR(start.front_axle_load_n,
                weight_n * (1.0 - chassis::rear_axle_share(setup.tractor.chassis)),
                1e-6 * weight_n);
    EXPECT_EQ(session.previous().time_s, start.time_s);
    EXPECT_FALSE(session.result());
}

// previous() and current() are one step apart, and a frame shorter than a
// step moves neither but alpha().
TEST(Session, KeepsTheLastTwoStepsToDrawBetween) {
    Session session = make(reference_setup(Layout::kEasy));
    const Controls pulling{.throttle = 1.0, .gear = 6};
    session.advance(pulling, 5 * kNanosecondsPerSecond);  // capped at 100 steps
    session.advance(pulling, 16 * kStep_ns);
    EXPECT_DOUBLE_EQ(session.current().time_s - session.previous().time_s, kDt_s);
    EXPECT_EQ(session.alpha(), 0.0);

    const Snapshot before = session.current();
    const Frame frame = session.advance(pulling, kStep_ns / 2);
    EXPECT_EQ(frame.steps, 0U);
    EXPECT_EQ(session.current().time_s, before.time_s);
    EXPECT_DOUBLE_EQ(session.alpha(), 0.5);
}

TEST(Session, ShowsTheTractorPullingTheSled) {
    Session session = make(reference_setup(Layout::kEasy));
    const double start_front_n = session.current().front_axle_load_n;
    const Controls pulling{.throttle = 1.0, .gear = 6};
    for (int frame = 0; frame < 600; ++frame) {
        session.advance(pulling, 16 * kStep_ns);
    }
    ASSERT_FALSE(session.result());
    const Snapshot& now = session.current();
    // Pulling at full throttle, the engine gives most of what it can.
    const double most_w = engine::max_net_power_w(reference_setup(Layout::kEasy).tractor.engine);
    EXPECT_GT(now.engine_power_w, 0.5 * most_w);
    EXPECT_LT(now.engine_power_w, 1.1 * most_w);
    EXPECT_GT(now.sled_x_m, 1.0);
    EXPECT_GT(now.tractor_x_m, now.sled_x_m);
    EXPECT_GT(now.chain_tension_n, 0.0);
    EXPECT_GT(now.sled_speed_m_s, 0.0);
    EXPECT_EQ(now.gear, 6);
    EXPECT_EQ(now.throttle, 1.0);
    // The assist has the clutch fully in.
    EXPECT_EQ(now.clutch_pedal, 0.0);
    // Going straight, both sides' wheels turn alike, and faster than the
    // ground passes under them: the tires slip.
    EXPECT_EQ(now.rear_left_omega_rad_s, now.rear_right_omega_rad_s);
    const double radius_m = vehicle::testing::reference_params().rear_tire.size.radius_m;
    EXPECT_GT(now.rear_left_omega_rad_s * radius_m, now.tractor_speed_m_s);
    EXPECT_GT(now.slip_ratio, 0.0);
    // The tires throw soil back, and it heaps up in front of the pan.
    EXPECT_GT(now.berm_m3, 0.0);
    EXPECT_GT(now.berm_x_m, now.pulled_m) << "before the sled's front";
    EXPECT_LT(now.berm_x_m, now.pulled_m + 1.0);
    EXPECT_EQ(now.rear_ground_m, 0.0) << "the tires clear of it in the pull";
    // The pull takes weight off the front, never all of it.
    EXPECT_GT(now.front_axle_load_n, 0.0);
    EXPECT_LT(now.front_axle_load_n, start_front_n);
    // The weight the pull moves to the rear squashes its tires more, the
    // front's less.
    const Snapshot start = make(reference_setup(Layout::kEasy)).current();
    EXPECT_GT(start.rear_tire_deflection_m, 0.0);
    EXPECT_GT(now.rear_tire_deflection_m, start.rear_tire_deflection_m);
    EXPECT_LT(now.front_tire_deflection_m, start.front_tire_deflection_m);
    // The rear axle sinks onto them by as much as they give beyond their rest.
    EXPECT_NEAR(start.rear_sink_m, 0.0, 1e-12);
    EXPECT_NEAR(now.rear_sink_m, now.rear_tire_deflection_m - start.rear_tire_deflection_m, 1e-12);
    // Under load at speed the turbo has built its boost.
    EXPECT_GT(now.boost, 0.5);
    EXPECT_LE(now.boost, 1.0);
    // Full throttle under load: the governor gives fuel.
    EXPECT_GT(now.fuel, 0.5);
    EXPECT_LE(now.fuel, 1.0);
}

// The lowest gear the run takes now: any before moving off; under way one
// below the gear it moved off in (the reference powershift's step), then,
// once that step is used, the gear it went to.
TEST(Session, ShowsTheLowestGearTheRunTakes) {
    Session session = make(reference_setup(Layout::kEasy));
    EXPECT_EQ(session.current().lowest_gear, 1);
    const Controls pulling{.throttle = 1.0, .gear = 6};
    for (int frame = 0; frame < 600; ++frame) {
        session.advance(pulling, 16 * kStep_ns);
    }
    ASSERT_FALSE(session.result());
    EXPECT_EQ(session.current().gear, 6);
    EXPECT_EQ(session.current().lowest_gear, 5);

    Controls lower = pulling;
    lower.gear = 5;
    session.advance(lower, 16 * kStep_ns);
    ASSERT_FALSE(session.result());
    EXPECT_EQ(session.current().gear, 5);
    EXPECT_EQ(session.current().lowest_gear, 5);

    lower.gear = 4;
    for (int frame = 0; frame < 60; ++frame) {
        session.advance(lower, 16 * kStep_ns);
    }
    EXPECT_EQ(session.current().gear, 5);
    EXPECT_EQ(session.current().lowest_gear, 5);
}

TEST(Session, StandsStillOnceTheRunHasEnded) {
    Session session = make(reference_setup(Layout::kEasy));
    const Controls pulling{.throttle = 1.0, .gear = 6};
    run_to_the_end(session, pulling, 16 * kStep_ns);
    ASSERT_TRUE(session.result());
    const std::uint64_t hash = session.hash();
    const Snapshot last = session.current();
    // The pull ends past the push-down: set, the sled at its heaviest.
    EXPECT_EQ(last.pushdown, 1.0) << last.sled_x_m << " m";

    const Frame frame = session.advance(pulling, 16 * kStep_ns);
    EXPECT_EQ(frame.steps, 16U);
    EXPECT_EQ(session.hash(), hash);
    EXPECT_EQ(session.current().sled_x_m, last.sled_x_m);
    EXPECT_EQ(session.current().chain_tension_n, last.chain_tension_n);
    EXPECT_EQ(session.previous().sled_x_m, session.current().sled_x_m);
}

// Outside the pull the pro layout's brakes are latched: one pedal brakes
// both sides. In the pull each brakes its own.
TEST(Session, TheBrakesWorkTogetherOutsideThePull) {
    session::Setup setup = reference_setup(Layout::kPro);
    setup.parking = turn::Parking{.x_m = -15.0, .y_m = -10.0};
    Session session = make(setup);
    session.advance({.brake_left = 0.7}, kStep_ns);
    const vehicle::Input turn = Inspector::last_input(session);
    EXPECT_EQ(turn.brake_left, 0.7);
    EXPECT_EQ(turn.brake_right, 0.7);

    Session at_the_line = make(reference_setup(Layout::kPro));
    at_the_line.advance({.brake_left = 0.7}, kStep_ns);
    const vehicle::Input pull = Inspector::last_input(at_the_line);
    EXPECT_EQ(pull.brake_left, 0.7);
    EXPECT_EQ(pull.brake_right, 0.0);
    EXPECT_TRUE(at_the_line.current().pull_rules);
    EXPECT_FALSE(session.current().pull_rules);
}

// A pull that stopped short of the restart line, restarted: the same
// controls from then on give the same pull as a new session's, and it may
// not be restarted again.
TEST(Session, ARestartedPullIsPulledAfresh) {
    const session::Setup setup = reference_setup(Layout::kPro);
    const auto script = [](double t_s) {
        Controls controls = pro_script(t_s);
        if (t_s >= 5.0) {
            controls = {.throttle = 0.0,
                        .clutch_pedal = 1.0,
                        .gear = 6,
                        .brake_left = 1.0,
                        .brake_right = 1.0};
        }
        return controls;
    };
    const auto pull = [&](Session& session) {
        for (int i = 0; !session.result() && i < 200000; ++i) {
            session.advance(script(i * kDt_s), kStep_ns);
        }
    };
    Session restarted = make(setup);
    pull(restarted);
    ASSERT_TRUE(restarted.result());
    ASSERT_LT(restarted.result().value_or(run::Result{}).distance_m, turn::kRestartBefore_m);
    ASSERT_TRUE(restarted.may_restart());
    restarted.restart();
    EXPECT_FALSE(restarted.result());
    EXPECT_FALSE(restarted.may_restart());
    pull(restarted);

    Session fresh = make(setup);
    pull(fresh);
    const run::Result again = restarted.result().value_or(run::Result{});
    const run::Result first = fresh.result().value_or(run::Result{});
    EXPECT_EQ(again.distance_m, first.distance_m);
    EXPECT_EQ(again.time_s, first.time_s);
    EXPECT_EQ(restarted.current().tractor_x_m, fresh.current().tractor_x_m);
    EXPECT_FALSE(restarted.may_restart()) << "once only";
}

// Controls that are not a number (a NaN from GDScript maths) never reach
// the simulation: the run goes on exactly as with the controls at rest.
TEST(Session, ReadsNotANumberAsAtRest) {
    const double nan = std::nan("");
    const Controls bad{.throttle = nan,
                       .clutch_pedal = nan,
                       .gear = driveline::kNeutral,
                       .steering = nan,
                       .brake_left = nan,
                       .brake_right = nan};
    const Controls at_rest{.throttle = 0.0,
                           .clutch_pedal = 1.0,
                           .gear = driveline::kNeutral,
                           .steering = 0.0,
                           .brake_left = 0.0,
                           .brake_right = 0.0};
    for (const Layout layout : {Layout::kPro, Layout::kEasy}) {
        Session with_bad = make(reference_setup(layout));
        Session with_rest = make(reference_setup(layout));
        with_bad.advance(bad, kNanosecondsPerSecond / 10);
        with_rest.advance(at_rest, kNanosecondsPerSecond / 10);
        EXPECT_EQ(with_bad.hash(), with_rest.hash());
        EXPECT_TRUE(std::isfinite(with_bad.current().engine_omega_rad_s));
        EXPECT_EQ(with_bad.current().throttle, 0.0);
    }
}

TEST(Blend, GoesFromOneSnapshotToTheNext) {
    const Snapshot from{.time_s = 1.0,
                        .tractor_x_m = 10.0,
                        .boost = 0.4,
                        .fuel = 1.0,
                        .engine_power_w = 1000.0,
                        .gear = 5,
                        .sled_x_m = 2.0};
    const Snapshot to{.time_s = 1.001,
                      .tractor_x_m = 10.01,
                      .boost = 0.5,
                      .fuel = 0.6,
                      .engine_power_w = 2000.0,
                      .gear = 6,
                      .sled_x_m = 2.004};
    EXPECT_EQ(blend(from, to, 0.0).tractor_x_m, from.tractor_x_m);
    EXPECT_EQ(blend(from, to, 1.0).tractor_x_m, to.tractor_x_m);
    const Snapshot half = blend(from, to, 0.5);
    EXPECT_DOUBLE_EQ(half.tractor_x_m, 10.005);
    EXPECT_DOUBLE_EQ(half.sled_x_m, 2.002);
    EXPECT_DOUBLE_EQ(half.time_s, 1.0005);
    EXPECT_DOUBLE_EQ(half.boost, 0.45);
    EXPECT_DOUBLE_EQ(half.fuel, 0.8);
    EXPECT_DOUBLE_EQ(half.engine_power_w, 1500.0);
    // A gear is in or it is not.
    EXPECT_EQ(half.gear, 6);
}

// At its ends the blend is the snapshot itself, exactly, for any values,
// and in between it never leaves the span between them.
// Towed back up the track the tractor turns past ±π: drawn between two
// steps it turns the short way.
TEST(Blend, TurnsTheShortWayPastHalfATurn) {
    Snapshot from;
    Snapshot to;
    from.tractor_heading_rad = 3.13;
    to.tractor_heading_rad = -3.13;
    from.pickup = {.present = true, .x_m = 1.0, .heading_rad = -3.14};
    to.pickup = {.present = true, .x_m = 2.0, .heading_rad = 3.12};
    const Snapshot half = blend(from, to, 0.5);
    EXPECT_NEAR(std::abs(half.tractor_heading_rad), std::numbers::pi, 1e-9);
    EXPECT_GT(std::abs(half.pickup.heading_rad), 3.12);
    EXPECT_DOUBLE_EQ(half.pickup.x_m, 1.5);
}

// Where the class is towed back the pickup waits past the line from the
// start of the turn; nowhere else is there one.
TEST(Session, ShowsThePickupWaitingWhereTheClassIsTowedBack) {
    session::Setup setup = reference_setup(Layout::kPro);
    const auto pickup_at_the_start = [&setup] {
        const std::optional<Session> session = Session::create(setup);
        EXPECT_TRUE(session.has_value());
        return session ? session->current().pickup : Pickup{};
    };
    EXPECT_FALSE(pickup_at_the_start().present);
    setup.parking = turn::Parking{.x_m = -15.0, .y_m = -10.0};
    EXPECT_FALSE(pickup_at_the_start().present);
    setup.parking = turn::Parking{.x_m = -15.0, .y_m = -10.0, .towed_back = true};
    const Pickup pickup = pickup_at_the_start();
    EXPECT_TRUE(pickup.present);
    EXPECT_DOUBLE_EQ(pickup.x_m, setup.rules.full_pull_line_m + tow::kWaitsPastLine_m);
    EXPECT_LT(pickup.y_m, -0.5 * setup.rules.lane_width_m);
    EXPECT_EQ(pickup.raised, 0.0);
}

TEST(Blend, LandsExactlyOnBothEnds) {
    constexpr int kPairs = 1000;
    constexpr double kFar_m = 50.0;
    constexpr std::uint64_t kSeed = 19;
    math::SplitMix64 random{kSeed};
    for (int i = 0; i < kPairs; ++i) {
        const Snapshot from{.tractor_x_m = random.uniform(-kFar_m, kFar_m)};
        const Snapshot to{.tractor_x_m = random.uniform(-kFar_m, kFar_m)};
        ASSERT_EQ(blend(from, to, 0.0).tractor_x_m, from.tractor_x_m) << i;
        ASSERT_EQ(blend(from, to, 1.0).tractor_x_m, to.tractor_x_m) << i;
        const double middle_m = blend(from, to, 0.5).tractor_x_m;
        ASSERT_GE(middle_m, std::min(from.tractor_x_m, to.tractor_x_m)) << i;
        ASSERT_LE(middle_m, std::max(from.tractor_x_m, to.tractor_x_m)) << i;
    }
}

}  // namespace
}  // namespace tp::session
