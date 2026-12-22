#include "tp/core/engine/engine.hpp"
#include "tp/data/engine/engine_loader.hpp"

#include <benchmark/benchmark.h>

#include <string>

namespace {

constexpr double kDt_s = 0.001;
constexpr double kCruise_rad_s = 220.0;

// One 1 kHz engine step of the reference engine running under steady load at
// full throttle: the per-step cost the simulation pays for the engine. It
// starts at cruise speed, because a load applied at idle stalls the engine
// and a stalled engine is much cheaper to step.
void BM_EngineStep(benchmark::State& state) {
    const auto params =
        tp::data::load_engine(std::string{TP_DATA_DIR} + "/engines/farm_stock_light.toml");
    if (!params) {
        state.SkipWithError(params.error().message);
        return;
    }
    tp::engine::State engine{.omega_rad_s = kCruise_rad_s, .boost = 0.5, .running = true};
    const tp::engine::Input input{.throttle = 1.0, .load_torque_nm = 250.0};
    for (auto _ : state) {
        benchmark::DoNotOptimize(tp::engine::step(engine, params.value(), input, kDt_s));
        benchmark::ClobberMemory();
    }
    if (!engine.running) {
        state.SkipWithError("engine stalled: the benchmark would time a stopped engine");
    }
}
BENCHMARK(BM_EngineStep);

constexpr double kBuilt_rad_s = 280.0;
constexpr double kBuiltLoad_nm = 3000.0;

// The same with the charge air model (the Supersport 4.5 t's 9.0 l): its
// compressor heat (a fixed Newton iteration for the isentropic ratio, twice:
// now and at the curve's own conditions) and the intercooler core's lag.
void BM_EngineStepWithChargeAir(benchmark::State& state) {
    const auto params =
        tp::data::load_engine(std::string{TP_DATA_DIR} + "/engines/supersport_4500_9l.toml");
    if (!params) {
        state.SkipWithError(params.error().message);
        return;
    }
    tp::engine::State engine = tp::engine::initial_state(params.value());
    engine.omega_rad_s = kBuilt_rad_s;
    engine.boost = 1.0;
    const tp::engine::Input input{.throttle = 1.0, .load_torque_nm = kBuiltLoad_nm};
    for (auto _ : state) {
        benchmark::DoNotOptimize(tp::engine::step(engine, params.value(), input, kDt_s));
        benchmark::ClobberMemory();
    }
    if (!engine.running) {
        state.SkipWithError("engine stalled: the benchmark would time a stopped engine");
    }
}
BENCHMARK(BM_EngineStepWithChargeAir);

// The same with two more turbo stages behind the first: a lag and a few
// divisions each.
void BM_EngineStepWithTurboStages(benchmark::State& state) {
    const auto loaded =
        tp::data::load_engine(std::string{TP_DATA_DIR} + "/engines/supersport_4500_9l.toml");
    if (!loaded) {
        state.SkipWithError(loaded.error().message);
        return;
    }
    tp::engine::Params params = loaded.value();
    const tp::engine::TurboStage stage{
        .pressure_ratio = 1.3,
        .boost_onset_omega_rad_s = params.boost_onset_omega_rad_s,
        .full_boost_omega_rad_s = params.full_boost_omega_rad_s,
        .time_constant_s = params.turbo_time_constant_s,
    };
    params.later_stages = {stage, stage};
    params.later_stage_count = params.later_stages.size();
    if (tp::engine::validate(params)) {
        state.SkipWithError("invalid stages");
        return;
    }
    tp::engine::State engine = tp::engine::initial_state(params);
    engine.omega_rad_s = kBuilt_rad_s;
    engine.boost = 1.0;
    engine.stage_boost = {1.0, 1.0, 1.0};
    const tp::engine::Input input{.throttle = 1.0, .load_torque_nm = kBuiltLoad_nm};
    for (auto _ : state) {
        benchmark::DoNotOptimize(tp::engine::step(engine, params, input, kDt_s));
        benchmark::ClobberMemory();
    }
    if (!engine.running) {
        state.SkipWithError("engine stalled: the benchmark would time a stopped engine");
    }
}
BENCHMARK(BM_EngineStepWithTurboStages);

}  // namespace
