#include "tp/core/collision/collision.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/soil/soil.hpp"
#include "tp/data/sled/sled_loader.hpp"
#include "tp/data/vehicle/tractor_loader.hpp"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>

namespace {

constexpr double kDt_s = 0.001;
constexpr int kPullingGear = 5;  // the light class's on the 15 t sled
// Millions of timed steps would carry the sled past the push-down and stall
// the engine; out of reach, the pull stays steady and the cost per step is
// the same.
constexpr double kOutOfReach_m = 1.0e9;
// The reference track: moist, rolled clay and sand.
constexpr tp::soil::Composition kSoil{.clay_fraction = 0.5, .moisture = 0.14, .compaction = 0.8};

void pull_step(benchmark::State& state, const tp::collision::Solids& solids) {
    const auto tractor =
        tp::data::load_tractor(std::string{TP_DATA_DIR} + "/tractors/farm_stock_light.toml");
    const auto sled = tp::data::load_sled(std::string{TP_DATA_DIR} + "/sleds/light_class.toml");
    if (!tractor || !sled) {
        state.SkipWithError(!tractor ? tractor.error().message : sled.error().message);
        return;
    }
    tp::sled::Params steady_sled = sled.value();
    steady_sled.pushdown_start_m = kOutOfReach_m;
    steady_sled.box_travel_distance_m = kOutOfReach_m;
    steady_sled.box_gearbox = {};  // no gears: the box may take any travel
    const auto model = tp::pull::Model::create({.tractor = tractor.value(),
                                                .sled = steady_sled,
                                                .track = {.soil = kSoil,
                                                          .moisture_along_m = std::nullopt,
                                                          .compaction_along_m = std::nullopt},
                                                .solids = solids});
    if (!model) {
        state.SkipWithError("inconsistent tractor or sled");
        return;
    }
    // Get to a steady pull before timing.
    tp::pull::State pull = tp::pull::initial_state(*model);
    for (int i = 0; i < 12000; ++i) {
        const double t_s = i * kDt_s;
        const tp::vehicle::Input input{
            .throttle = 1.0,
            .clutch_pedal = std::clamp(1.0 - (t_s - 2.0) / 3.0, 0.0, 1.0),
            .gear = kPullingGear};
        tp::pull::step(pull, *model, input, kDt_s);
    }
    const tp::vehicle::Input pulling{.throttle = 1.0, .clutch_pedal = 0.0, .gear = kPullingGear};
    for (auto _ : state) {
        benchmark::DoNotOptimize(tp::pull::step(pull, *model, pulling, kDt_s));
        benchmark::ClobberMemory();
    }
    if (!pull.tractor.engine.running || pull.sled.velocity_m_s <= 0.0) {
        state.SkipWithError("left steady pulling: the benchmark would time something else");
    }
}

// One full 1 kHz step of a pull: the chain, the whole tractor and the sled.
// The per-step cost of the simulation.
void BM_PullStep(benchmark::State& state) {
    pull_step(state, {});
}
BENCHMARK(BM_PullStep);

// The same step with as many solids round the track as it takes: fences the
// tractor drives along between, and parked tractors behind the start line.
void BM_PullStepAmongSolids(benchmark::State& state) {
    constexpr std::size_t kFences = 4;
    constexpr double kEndless_m = 1.0e6;  // along the whole benchmark
    tp::collision::Solids solids;
    solids.count = solids.at.size();
    for (std::size_t i = 0; i < solids.count; ++i) {
        const auto place = static_cast<double>(i);
        const double side = i % 2 == 0 ? 1.0 : -1.0;
        solids.at[i] = i < kFences ? tp::collision::Solid{.y_m = side * (12.0 + place),
                                                          .length_m = kEndless_m,
                                                          .width_m = 1.0}
                                   : tp::collision::Solid{.x_m = -5.0 * place,
                                                          .y_m = -15.0,
                                                          .heading_rad = 1.5,
                                                          .length_m = 3.7,
                                                          .width_m = 2.3};
    }
    pull_step(state, solids);
}
BENCHMARK(BM_PullStepAmongSolids);

// What a step costs more while the tractor stands on the berm the sled left:
// the ground's height and slope under each tire.
void BM_ReliefOnTheBerm(benchmark::State& state) {
    const auto tractor =
        tp::data::load_tractor(std::string{TP_DATA_DIR} + "/tractors/farm_stock_light.toml");
    const auto sled = tp::data::load_sled(std::string{TP_DATA_DIR} + "/sleds/light_class.toml");
    if (!tractor || !sled) {
        state.SkipWithError("data");
        return;
    }
    const auto model = tp::pull::Model::create(
        {.tractor = tractor.value(),
         .sled = sled.value(),
         .track = {
             .soil = kSoil, .moisture_along_m = std::nullopt, .compaction_along_m = std::nullopt}});
    if (!model) {
        state.SkipWithError("model");
        return;
    }
    tp::pull::State pull = tp::pull::initial_state(*model);
    pull.left_berm = {.mass_kg = 1500.0, .x_m = pull.tractor.chassis.position_m + 0.3};
    for (auto _ : state) {
        benchmark::DoNotOptimize(pull);
        benchmark::DoNotOptimize(tp::pull::relief(*model, pull));
    }
}
BENCHMARK(BM_ReliefOnTheBerm);

}  // namespace
