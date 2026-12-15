#pragma once

#include <cstdint>
#include <optional>

namespace tp::soil {

/// What a pulling track is made of and how it was prepared.
struct Composition {
    /// Share of clay in the mix, 0 (pure sand) to 1 (pure clay).
    double clay_fraction = 0.0;
    /// Gravimetric water content: kg of water per kg of dry soil.
    double moisture = 0.0;
    /// 0 loose (freshly worked) to 1 rolled hard.
    double compaction = 0.0;
};

enum class ParamError : std::uint8_t {
    kNotFinite,
    kClayFractionOutOfRange,
    kMoistureOutOfRange,
    kCompactionOutOfRange,
};

/// Moisture above this is mud, not a pulling track.
inline constexpr double kMaxMoisture = 0.5;

/// Bulk density of soil a tire has loosened or thrown up: between loose
/// sand and loose clay [kg/m³].
inline constexpr double kLooseDensity_kg_m3 = 1500.0;

[[nodiscard]] std::optional<ParamError> validate(const Composition& composition) noexcept;

/// How the ground behaves under a tire or the sled's pan.
/// The least a track holds a tread's grip spun fast (Surface::spin_hold):
/// sand and dry, loosely worked clay, where the tread falls all the way to
/// its fast_spin_grip.
inline constexpr double kLooseSpinHold = 0.3;

struct Surface {
    /// Soil strength as a cone penetrometer reads it [Pa]. Drives the
    /// tires' mobility (Brixius) and how deep the pan ploughs.
    double cone_index_pa = 0.0;
    /// Scale on the tires' grip from the surface itself, 1 on a clean
    /// moist track: a dust layer on dry clay or a slick film on wet clay
    /// lowers it.
    double grip_factor = 1.0;
    /// Share of grip lost at full wheelspin: tires smear wet clay and dig
    /// into sand.
    double spin_fall_off = 0.0;
    /// How well the track holds a tread's grip at high slip speed, in
    /// (0, 1]: a tough clay, moist or rolled hard, holds together under the
    /// bars (1: the
    /// tread's own fall speed, TractionCurve::fall_speed_m_s, and hardly
    /// any of its fall); a loose or crumbling one (kLooseSpinHold) lets the
    /// bars mill through and throw it out, so the grip falls all the way,
    /// over a shorter slip speed (that times this).
    double spin_hold = 1.0;
    /// Scale on what the sled's pan and knives drag through it, 1 where
    /// the soil is as its make-up says: above 1 on a hard spot along the
    /// track (track::HardSpots), a firmer seam or clods the knives bite
    /// into. The soil model alone always gives 1.
    double drag_scale = 1.0;
    /// The soil's cohesion that a tread's bars shear as they push against
    /// it [Pa]: the clay's, strongest rolled hard and dry, weaker the wetter
    /// it is; sand has none. Over the tire's footprint it adds to the grip
    /// a pull that does not grow with load (tire::full_bite), as the
    /// soil's own shear strength (Janosi-Hanamoto: c A + W tan φ). 0: none.
    double cohesion_pa = 0.0;
    /// The density of the loose soil a spinning tread throws [kg/m³]: a
    /// wet, heavy clay is the heaviest, so throwing it costs the engine
    /// the most (tire::throw_force_n).
    double loose_density_kg_m3 = kLooseDensity_kg_m3;
};

/// The surface of a soil, from a semi-empirical model (see soil.cpp). Sand
/// is strongest at a moderate moisture (dry sand runs, saturated sand
/// flows); clay gets weaker the wetter it is. Compaction raises both.
[[nodiscard]] Surface surface(const Composition& composition) noexcept;

}  // namespace tp::soil
