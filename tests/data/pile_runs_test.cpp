#include "tp/core/driveline/driveline.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/data/sled/sled_loader.hpp"
#include "tp/data/track/track_loader.hpp"
#include "tp/data/vehicle/tractor_loader.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace tp::data {
namespace {

constexpr double kDt_s = 0.001;
// The pile the game draws (track_end.gd), past a 100 m track with a 12 m
// lane.
constexpr terrain::Mound kPile{
    .x_m = 135.0, .height_m = 2.6, .half_length_m = 5.0, .half_width_m = 5.5, .end_length_m = 4.0};

std::filesystem::path data(const std::string& file) {
    return std::filesystem::path{TP_DATA_DIR} / file;
}

template <typename T>
T loaded(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(result).value();
}

std::vector<std::string> tractors() {
    std::vector<std::string> out;
    for (const auto& entry : std::filesystem::directory_iterator(data("tractors"))) {
        out.push_back(entry.path().stem().string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

class PileRuns : public testing::TestWithParam<std::string> {};

// Nothing walls the track off past its end: from the last metres of the
// run-off every shipped tractor drives over the pile in its lowest gear.
TEST_P(PileRuns, EveryTractorDrivesOverThePile) {
    const std::optional<pull::Model> created = pull::Model::create(
        {.tractor = loaded(load_tractor(data("tractors/" + GetParam() + ".toml"))),
         .sled = loaded(load_sled(data("sleds/light_class.toml"))),
         .track = loaded(load_track(data("tracks/ideal_clay_sand.toml"))).ground,
         .pile = kPile});
    if (!created) {
        FAIL() << "inconsistent tractor, sled or pile";
    }
    const pull::Model& model = *created;
    pull::State state = pull::initial_state(model);
    state.hooked = false;
    state.sled_mode = pull::SledMode::kHeld;
    chassis::State& body = state.tractor.chassis;
    body.position_m = model.start_line_m() + 120.0;
    const double past_m = model.start_line_m() + kPile.x_m + 8.0;
    double highest_m = 0.0;
    for (int i = 0; i < 40000 && body.position_m < past_m; ++i) {
        const double pedal = std::clamp(1.0 - (i * kDt_s - 1.0) / 3.0, 0.0, 1.0);
        pull::step(state, model,
                   {.throttle = 1.0, .clutch_pedal = pedal, .gear = 1, .pull_on = false}, kDt_s);
        highest_m = std::max(highest_m, -body.rear_sink_m);
    }
    EXPECT_GE(body.position_m, past_m)
        << "stuck at " << body.position_m - model.start_line_m() << " m";
    EXPECT_GT(highest_m, 2.2);
}

struct Stop {
    std::string tractor;
    std::string sled;
    int gear = 0;
};

class BermRuns : public testing::TestWithParam<Stop> {};

// Where a real pull stops, the berm lies clear of the tires that ran there:
// the sled held, nothing jolts the tractor. Backing up it climbs it.
TEST_P(BermRuns, TheBermLiesClearOfTheTiresWhereThePullStops) {
    const std::optional<pull::Model> created = pull::Model::create(
        {.tractor = loaded(load_tractor(data("tractors/" + GetParam().tractor + ".toml"))),
         .sled = loaded(load_sled(data("sleds/" + GetParam().sled + ".toml"))),
         .track = loaded(load_track(data("tracks/sandy_clay.toml"))).ground});
    if (!created) {
        FAIL() << "inconsistent tractor or sled";
    }
    const pull::Model& model = *created;
    pull::State state = pull::initial_state(model);
    double t_s = 0.0;
    for (int i = 0; i < 90000 && (t_s < 6.0 || state.sled.velocity_m_s > 0.0); ++i) {
        t_s = i * kDt_s;
        pull::step(state, model,
                   {.throttle = 1.0,
                    .clutch_pedal = std::clamp(1.0 - (t_s - 3.0) / 2.0, 0.0, 1.0),
                    .gear = t_s < 0.5 ? 0 : GetParam().gear},
                   kDt_s);
    }
    ASSERT_EQ(state.sled.velocity_m_s, 0.0);
    ASSERT_GT(state.sled.berm_kg, 100.0);
    state.sled_mode = pull::SledMode::kHeld;
    EXPECT_EQ(pull::relief(model, state).rear.height_m, 0.0);
    EXPECT_EQ(pull::relief(model, state).rear.slope, 0.0);
    // Highest where the berm is drawn.
    const double drawn_x_m = pull::berm(model, state).x_m;
    state.tractor.chassis.position_m = drawn_x_m;
    const double top_m = pull::relief(model, state).rear.height_m;
    EXPECT_GT(top_m, 0.03);
    for (const double off_m : {-0.1, 0.1}) {
        state.tractor.chassis.position_m = drawn_x_m + off_m;
        EXPECT_LT(pull::relief(model, state).rear.height_m, top_m);
    }
}

INSTANTIATE_TEST_SUITE_P(Classes, BermRuns,
                         testing::Values(Stop{"farm_stock_light", "light_class", 5},
                                         Stop{"sport_2500", "sport_2500", 3},
                                         Stop{"sport_4500", "sport_4500", 3},
                                         Stop{"supersport_3600", "supersport_3600", 3},
                                         Stop{"supersport_4500", "supersport_4500", 3},
                                         Stop{"pro_stock", "pro_stock", 3},
                                         Stop{"super_stock", "super_stock", 3}),
                         [](const auto& stop) { return stop.param.tractor; });

INSTANTIATE_TEST_SUITE_P(Tractors, PileRuns, testing::ValuesIn(tractors()),
                         [](const auto& tractor) { return tractor.param; });

}  // namespace
}  // namespace tp::data
