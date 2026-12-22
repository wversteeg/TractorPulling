#include "tp/core/session/pull_log.hpp"

#include "tp/core/engine/engine.hpp"
#include "tp/core/engine/wear.hpp"

#include <algorithm>
#include <array>

namespace tp::session {

bool PullLog::record(const LogSample& sample) noexcept {
    if (count_ >= samples_.size()) {
        return false;
    }
    samples_[count_] = sample;
    ++count_;
    return true;
}

void PullLog::record_end(const LogSample& sample) noexcept {
    if (!record(sample)) {
        samples_.back() = sample;
    }
}

LogSample sample_of(const run::State& run, const pull::Model& model, const pull::Output& output,
                    const vehicle::Input& input, double time_s) noexcept {
    const pull::State& pull = run.pull;
    const vehicle::State& tractor = pull.tractor;
    const vehicle::Params& params = model.tractor().params();
    const engine::Output& engine = output.tractor.engine;
    const chassis::AxleLoads& loads = output.tractor.axle_loads;
    const double omega_rad_s = tractor.engine.omega_rad_s;
    // Float is plenty for a log that is only read back.
    const auto f = [](double value) { return static_cast<float>(value); };
    std::array<float, engine::kMaxTurboStages> stage_pa{};
    std::ranges::transform(engine::stage_pressures_pa(params.engine, tractor.engine),
                           stage_pa.begin(), f);
    return {
        .time_s = f(time_s),
        .pulled_m = f(pull.sled.position_m - model.sled_start_m()),
        .ground_speed_m_s = f(tractor.chassis.velocity_m_s),
        .wheel_speed_m_s = f(tractor.driveline.output_omega_rad_s * params.rear_tire.size.radius_m),
        .slip_ratio = f(output.tractor.slip_ratio),
        .engine_omega_rad_s = f(omega_rad_s),
        .engine_power_w =
            f((engine.combustion_torque_nm - engine.friction_torque_nm) * omega_rad_s),
        .boost_pa = f(tractor.engine.boost * params.engine.full_boost_pressure_pa),
        .stage_pa = stage_pa,
        .charge_air_k = f(engine.charge_air_k),
        .drowned_share = f(engine.drowned_share),
        .pull_wear =
            f(params.engine.durability ? engine::wear_of(*params.engine.durability, run.stress)
                                       : 0.0),
        .chain_tension_n = f(output.chain.tension_n),
        .drawbar_power_w = f(output.chain.tension_n * pull.sled.velocity_m_s),
        .front_axle_load_n = f(loads.front_n),
        .rear_axle_load_n = f(loads.rear_n),
        .wheelie_bar_load_n = f(loads.wheelie_bar_n),
        .pitch_rad = f(tractor.chassis.pitch_rad),
        .throttle = f(input.throttle),
        .clutch_pedal = f(input.clutch_pedal),
        .gear = static_cast<std::int8_t>(tractor.driveline.gear)};
}

}  // namespace tp::session
