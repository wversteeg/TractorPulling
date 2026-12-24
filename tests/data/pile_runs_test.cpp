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

INSTANTIATE_TEST_SUITE_P(Tractors, PileRuns, testing::ValuesIn(tractors()),
                         [](const auto& tractor) { return tractor.param; });

}  // namespace
}  // namespace tp::data
