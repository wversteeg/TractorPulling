#pragma once

#include "tp/core/engine/engine.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/run/run.hpp"
#include "tp/core/vehicle/vehicle.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace tp::session {

/// One moment of a pull, as a data logger on the tractor records it: what
/// the driver and the crew read afterwards to see where the pull was won
/// or lost. SI units; stored as float, since the log is only read back
/// (never fed into the simulation, never hashed), and a long pull's log
/// stays small.
struct LogSample {
    /// The pull's clock: since the green flag [s].
    float time_s = 0.0F;
    /// How far the sled has pulled [m].
    float pulled_m = 0.0F;
    /// Over the ground, and the rear wheels' surface (the axle's speed
    /// times the rear tire's radius): their difference is the wheelspin
    /// [m/s].
    float ground_speed_m_s = 0.0F;
    float wheel_speed_m_s = 0.0F;
    /// The rear tires' slip, 0 (rolling) to 1 (spinning on the spot).
    float slip_ratio = 0.0F;
    float engine_omega_rad_s = 0.0F;
    /// What the engine gives its flywheel: combustion less friction, at its
    /// speed [W].
    float engine_power_w = 0.0F;
    /// The turbo's boost above the atmosphere [Pa]: 0 for an engine whose
    /// full boost pressure is not known.
    float boost_pa = 0.0F;
    /// The pressure behind each turbo stage above the atmosphere [Pa]
    /// (engine::stage_pressures_pa): 0 for an engine with one turbo.
    std::array<float, engine::kMaxTurboStages> stage_pa{};
    /// The charge air behind the intercooler [K]: 0 for an engine without
    /// a charge air model (engine::ChargeAir).
    float charge_air_k = 0.0F;
    /// The share of the engine's torque the water left it
    /// (engine::Output::drowned_share): 1 for a dry burn, less where more
    /// water reaches the cylinders than evaporates (white smoke at the
    /// exhaust), or on methanol where the mixture is off its best; 1
    /// without a charge air model.
    float drowned_share = 1.0F;
    /// The wear the pull has added to the engine so far, of its life (0 to
    /// 1; engine::wear_of the stress so far): its slope shows where the
    /// pull wore it. 0 for an engine that does not wear.
    float pull_wear = 0.0F;
    /// The pull on the chain [N], and that times the sled's speed: the
    /// power that moves the sled [W].
    float chain_tension_n = 0.0F;
    float drawbar_power_w = 0.0F;
    /// What the ground carries under the front and the rear tires, and
    /// under the wheelie bar [N].
    float front_axle_load_n = 0.0F;
    float rear_axle_load_n = 0.0F;
    float wheelie_bar_load_n = 0.0F;
    /// Positive nose up [rad].
    float pitch_rad = 0.0F;
    /// The controls as the tractor had them: 0 to 1; the clutch 0 engaged.
    float throttle = 0.0F;
    float clutch_pedal = 0.0F;
    std::int8_t gear = 0;
};

/// The pull's data log: a sample every kLogInterval_s of the pull's clock
/// from the green flag, and one where the pull ended, up to kLogCapacity
/// samples: a minute, longer than any pull that moves the sled (a run's
/// safety cut-off, run::Rules::max_duration_s, may be longer: such a pull's
/// log holds its first minute less a sample, and where it ended: a gap
/// in time a chart may draw as a straight line). The
/// first sample is 50 ms after the flag: the tractor stands at the flag. Sampled in time,
/// not by distance, so the launch's wheelspin and the end's bog, while the
/// sled hardly moves, keep their samples; a front end plots them against
/// the distance or the time. Fixed size, filled without allocating.
inline constexpr double kLogInterval_s = 0.05;
inline constexpr std::size_t kLogCapacity = 1200;

class PullLog {
public:
    void clear() noexcept { count_ = 0; }
    /// Adds `sample` if there is room; false once full.
    bool record(const LogSample& sample) noexcept;
    /// Adds the pull's last sample, where it ended: in the last slot if
    /// the log is full, so the log always ends at the result.
    void record_end(const LogSample& sample) noexcept;
    [[nodiscard]] std::span<const LogSample> samples() const noexcept {
        return {samples_.data(), count_};
    }

private:
    std::array<LogSample, kLogCapacity> samples_{};
    std::size_t count_ = 0;
};

/// What the logger records of the run `run` on `model` after a step that
/// gave `output` for the driver's `input`, `time_s` into the pull's clock.
[[nodiscard]] LogSample sample_of(const run::State& run, const pull::Model& model,
                                  const pull::Output& output, const vehicle::Input& input,
                                  double time_s) noexcept;

}  // namespace tp::session
