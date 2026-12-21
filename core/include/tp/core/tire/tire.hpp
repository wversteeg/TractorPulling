#pragma once

#include "tp/core/soil/soil.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace tp::tire {

/// A tire's size, as the mobility number needs it.
struct Size {
    /// Rolling radius; the diameter is twice this [m].
    double radius_m = 0.0;
    double section_width_m = 0.0;
    double section_height_m = 0.0;
    /// Sidewall deflection at its working load, more than 0 (every tire
    /// gives: the rear axle rides on it) and less than the section height [m].
    double deflection_m = 0.0;
};

/// The gross traction curve's coefficients. Brixius (1987) gives 0.88, 0.1
/// and 7.5 for field tires in agricultural soil; pulling tires on a
/// prepared track grip harder and bite at less slip.
struct TractionCurve {
    /// Traction coefficient on very strong ground at full bite.
    double limit = 0.0;
    /// How quickly grip approaches its limit as the mobility number grows.
    double mobility_rate = 0.0;
    /// How quickly grip builds with slip.
    double slip_rate = 0.0;
    /// Above its reference load a tire grips less per unit of load: its
    /// traction coefficient falls by 1 / (1 + load_sensitivity (W / W_ref
    /// - 1)), as a pressed tire's lugs and the soil under them give. On
    /// strong ground, where the mobility number holds grip at its limit,
    /// this is what keeps a tire pressed down hard (a chain pulling down
    /// at the hitch) from gripping without bound. 0 for none; below 1, so
    /// that pressing a tire harder still adds pull, if less and less.
    double load_sensitivity = 0.0;
    /// The load the sensitivity is measured from: up to it a tire grips as
    /// its limit says [N]. A tuning constant, about one tire's share of the
    /// tractor at rest as built; the weights' place and the free weight
    /// move the real share around it.
    double reference_load_n = 0.0;
    /// How the grip depends on how fast the tread sweeps through the soil:
    /// its slip speed v, the wheel's surface speed less the ground speed
    /// (see Params). The grip is scaled by a share that moves from
    /// slow_spin_grip at v = 0 to fast_spin_grip over about spin_speed_m_s
    /// (63 % of the way there),
    ///
    ///   k(v) = slow + (fast - slow) (1 - e^(-|v| / spin_speed_m_s))
    ///
    /// A puller tire's many low, sharp bars cut a thin slice of fresh track
    /// each and throw it out behind: the faster they sweep, the more fresh,
    /// firm soil they bite, so turning slowly it grips little (slow < 1,
    /// fast = 1) and it needs gearing tall enough to spin up. A farm tire's
    /// few tall lugs each push against a block of soil: it grips at little
    /// slip, and spun fast it digs in and smears (slow = 1, fast < 1). Both
    /// 1 (the default): grip does not depend on it.
    double slow_spin_grip = 1.0;
    double fast_spin_grip = 1.0;
    /// The slip speed over which the share moves 63 % of its way [m/s].
    double spin_speed_m_s = 1.0;
    /// A tread that needs to spin to bite and then loses grip spun very
    /// fast, as a puller tire's bars do (they cut the soil, and spun very
    /// fast throw it before it holds): with fall_speed_m_s set, the share
    /// rises from slow_spin_grip over spin_speed_m_s and falls towards
    /// fast_spin_grip over fall_speed_m_s,
    ///
    ///   k(v) = (1 - (1 - slow) e^(-|v| / spin_speed)) (fast + (1 - fast) e^(-|v| / fall_speed))
    ///
    /// The product reaches full grip only with fall_speed far above
    /// spin_speed: with the puller tire's 6 and 20 m/s it peaks at about
    /// 0.87 near 15 m/s of slip. 0 (the default): the one-speed curve above
    /// [m/s].
    double fall_speed_m_s = 0.0;
    /// Lugs need to sink into the ground to grip: on ground stronger than
    /// they press into it, they ride on their tips and grip less. Up to
    /// lug_bearing_pa of cone index the lugs sink in fully; above it they
    /// sink in a share lug_bearing_pa / CI of their height, and the tire
    /// grips unsunk_lug_grip of itself plus the sunk share of the rest:
    ///
    ///   h(CI) = unsunk + (1 - unsunk) min(1, lug_bearing_pa / CI)
    ///
    /// A farm tire's tall, blunt lugs ride on hard, dry clay; a puller
    /// tire's sharp bars cut into it. 0 (the default): the lugs always sink
    /// in [Pa].
    double lug_bearing_pa = 0.0;
    double unsunk_lug_grip = 1.0;
    /// The share of the soil's cohesion (soil::Surface::cohesion_pa) its
    /// bars shear over the footprint (footprint_m2()): the cohesion adds
    /// shear_bite · c · A / W to the grip per unit of load before the
    /// track's grip factor (full_bite). A property of the tread, not of a
    /// tire or a class: a tire's data takes it from its tread
    /// (tread_shear_bite()). 0 (the default): none, the grip is the
    /// friction alone. In [0, 1].
    double shear_bite = 0.0;
    /// The grip a carcass softer than its reference loses to its lugs
    /// folding and squirming, set by at_pressure() (0 at or above the
    /// reference): with squirm_speed_m_s set, a share that grows with the
    /// tread's slip speed v, 2 squirm v / (v + squirm_speed), at most
    /// kMostSquirm; without, the limit is lowered once (at_pressure()).
    double squirm = 0.0;
    double squirm_speed_m_s = 0.0;
};

/// The most of its grip a squirming carcass loses (TractionCurve::squirm).
/// Only a squirm over half of it reaches it, and there the loss stops
/// growing with the slip speed (a kink the solve's slope follows); the
/// shipped tires' lug_squirm keeps it out of their pressure range.
inline constexpr double kMostSquirm = 0.9;

/// A tire spinning on the spot digs itself a hole, and then has to climb
/// out of it: while it hardly moves over the ground, its tread scoops out
/// `rate` metres of depth per metre of slip, less the faster the tractor
/// moves (a share e^(-v / escape_speed_m_s) at ground speed v), and rolling
/// forward it climbs out of the hole over about its radius:
///
///   depth' = rate |v_slip| e^(-|v| / escape_speed) - depth |v| / r
///
/// A tire in a hole of depth h has to lift itself over its edge: the hole
/// holds the tractor back with the slope it climbs times the tire's load,
/// h over the half length of its contact patch, sqrt(2 r δ) (no steeper
/// than a rigid wheel's sqrt(2 h / r), and at most kMaxDigSlope). 0 (the
/// default): the tire does not dig.
struct Digging {
    double rate = 0.0;
    double escape_speed_m_s = 1.0;
};

/// The share of a tire's traction coefficient it keeps under `load_n`
/// (TractionCurve::load_sensitivity): 1 up to its reference load.
[[nodiscard]] double load_factor(const TractionCurve& curve, double load_n) noexcept;

/// A tire's side grip on soil. Like traction, it follows the mobility
/// number: soft ground gives a tire less side grip, and lets it build more
/// slowly with slip angle. With m = 1 - e^(-mobility_rate Bn) and g the
/// surface's grip factor, a tire under load W has the cornering stiffness
/// and side-force limit
///
///   C = stiffness_per_rad · g m W    [N/rad]
///   F_max = limit · g m W            [N]
///
/// The side force builds as the contact patch deflects sideways and relaxes
/// as the tire rolls (a first-order relaxation-length model): a lateral
/// deflection d gives F = -(C / σ) d, and d' = v_lat - |v_roll| d / σ with
/// σ the relaxation length. Rolling steadily, F = C α for small slip angles
/// α = -v_lat / v_roll; at a standstill the patch holds like a spring
/// instead of the slip angle becoming undefined. Past F_max the patch slides.
struct Cornering {
    /// Side force per unit of load per radian of slip angle on strong
    /// ground [1/rad].
    double stiffness_per_rad = 0.0;
    /// Side force per unit of load at most, on strong ground.
    double limit = 0.0;
    /// How quickly side grip approaches its strong-ground values as the
    /// mobility number grows.
    double mobility_rate = 0.0;
    /// Distance the tire rolls while its side force builds [m].
    double relaxation_length_m = 0.0;
};

/// What the inflation pressure does to a tire, which the puller sets before
/// a pull. A tire carries its load on its air: at a lower pressure it
/// deflects more, δ = δ_ref p_ref / p, so its footprint grows and the
/// mobility number with it, which grips better on soft ground. But a soft
/// carcass lets the lugs fold and squirm instead of biting, which costs
/// grip on firm ground where the footprint barely helps:
///
///   limit = limit_ref (1 - lug_squirm max(δ - δ_ref, 0) / h)
///
/// or, with squirm_speed_m_s set, a loss that grows with the slip speed
/// (TractionCurve::squirm): a soft tire spun fast squirms most. Its carcass
/// also flexes more and rolls harder (carcass_loss), a harder one easier:
/// on firm, fast tracks a hard tire wins, on soft, slow ones the soft
/// tire's footprint. At the reference nothing changes. Left out: the rolling radius
/// shrinking with the deflection (it would move the axle and the gearing).
struct Pressure {
    /// The pressure the tire's deflection and traction limit are given at;
    /// 0 for a tire whose pressure is not set [bar].
    double reference_bar = 0.0;
    /// The range a puller may set it to [bar].
    double min_bar = 0.0;
    double max_bar = 0.0;
    /// Traction limit lost per unit of extra deflection over the section
    /// height.
    double lug_squirm = 0.0;
    /// The slip speed at which a soft carcass's squirm costs lug_squirm's
    /// share: below it the lugs fold less, above it more, so a soft tire
    /// loses most spun fast (TractionCurve::squirm). 0: the squirm costs its
    /// share at any speed, the limit lowered once [m/s].
    double squirm_speed_m_s = 0.0;
    /// The carcass's own rolling losses per unit of relative deflection
    /// δ / h, against the reference's: a softer tire flexes more and rolls
    /// harder, a harder one rolls easier (Params::carcass_resistance). It
    /// counts most on firm ground, where the soil's own resistance is
    /// small. 0: none.
    double carcass_loss = 0.0;
};

/// The tread's pattern, for drawing the tire and for the share of the
/// track's cohesion its bars shear (tread_shear_bite(), which a tire's data
/// copies into TractionCurve::shear_bite); the rest of the physics reads
/// the traction curve. A farm tire's few tall lugs; one cut for pulling,
/// lower and sharper; a puller tire's many low bars; a radial cut down
/// until it is nearly smooth.
enum class Tread : std::uint8_t {
    kFarm,
    kCut,
    kPuller,
    kRadial,
};

/// The most grades a tire has (Grades).
inline constexpr std::size_t kMaxGrades = 12;

/// The tire as it is sold and worked on, from worn to hand cut: each grade
/// its own traction limit (TractionCurve::limit), the worst first. A tire
/// with its grade grips the same on a track whatever tractor it is on: the
/// garage's grip upgrades and the rivals' tires choose a grade
/// (with_grade()), never a limit of their own.
struct Grades {
    std::array<double, kMaxGrades> limit{};
    std::size_t count = 0;
};

/// A driven tire on soil, after Brixius (1987, ASAE D497): soil strength
/// (cone index) and the tire's size and load combine into a mobility number
///
///   Bn = CI b d / W · (1 + 5 δ/h) / (1 + 3 b/d)
///
/// that sets both grip and motion resistance. Slip ratio
/// s = (wheel surface speed - ground speed) / reference speed, where the
/// reference is the larger of the two and a small minimum, clamped to
/// [-1, 1]. The traction coefficient is
///
///   μ(s) = g · limit h(CI) (1 - e^(-mobility_rate Bn)) (1 - e^(-slip_rate |s|)) (1 - f s²) k(v)
///
/// with g the surface's grip factor and f its spin fall-off, which Brixius
/// leaves out: past the peak, a spinning tire smears or digs and loses
/// grip, which makes wheelspin run away once it starts. h(CI) is the share
/// its lugs give on ground that strong (lug_grip()), also left out by
/// Brixius. k(v) is the tread's
/// own response to how fast it spins (TractionCurve), which Brixius leaves
/// out too. Load sensitivity follows from Bn, and above the tire's
/// reference load from its load_sensitivity (TractionCurve). Braking
/// (s < 0) mirrors traction.
struct Params {
    Size size;
    /// Its `limit` is the fitted grade's (with_grade()).
    TractionCurve traction;
    /// Side grip; see Cornering.
    Cornering cornering;
    /// Wheel and tire about the axle [kg·m²].
    double wheel_inertia_kg_m2 = 0.0;
    /// Smallest reference speed for the slip ratio [m/s].
    double min_reference_speed_m_s = 0.0;
    Pressure pressure;
    /// The carcass's rolling losses at the pressure set, per unit of load,
    /// against the reference's (at_pressure(): carcass_loss (δ - δ_ref) /
    /// h): added to the driven tire's motion resistance, negative for a
    /// tire harder than the reference.
    double carcass_resistance = 0.0;
    /// The pressure it is set to (at_pressure()); 0: its reference [bar].
    double inflation_bar = 0.0;
    Digging digging;
    /// How the tire is drawn, and how much of the track's cohesion its
    /// bars shear (tread_shear_bite()).
    Tread tread = Tread::kFarm;
    /// Its grades; none: the tire has its one limit.
    Grades grades{};
};

enum class ParamError : std::uint8_t {
    kNotFinite,
    kRadiusNotPositive,
    kSectionNotPositive,
    kDeflectionOutOfRange,
    kTractionLimitOutOfRange,
    kTractionRateNotPositive,
    /// The load sensitivity negative, or set without a positive reference
    /// load.
    kLoadSensitivityInvalid,
    /// slow_spin_grip or fast_spin_grip outside (0, 1], spin_speed_m_s
    /// not above 0, or fall_speed_m_s negative.
    kSpinGripOutOfRange,
    /// The lug bearing negative or the unsunk grip outside (0, 1].
    kLugGripOutOfRange,
    /// The shear bite outside [0, 1], or set on a tire without a reference
    /// pressure (the footprint needs one, footprint_m2()).
    kShearBiteOutOfRange,
    /// The digging rate negative or its escape speed not above 0.
    kDiggingOutOfRange,
    kInertiaNotPositive,
    kMinReferenceSpeedNotPositive,
    kCorneringNotPositive,
    kCorneringLimitOutOfRange,
    /// The range not 0 < min <= reference <= max, the squirm outside
    /// [0, 1), or the deflection at the lowest pressure not less than the
    /// section height.
    kPressureOutOfRange,
    /// More grades than kMaxGrades, or a grade's limit outside (0, 2] or
    /// not above the one before.
    kGradesOutOfRange,
};

[[nodiscard]] std::optional<ParamError> validate(const Size& size) noexcept;
[[nodiscard]] std::optional<ParamError> validate(const Cornering& cornering) noexcept;
[[nodiscard]] std::optional<ParamError> validate(const Params& params) noexcept;

/// The tire at grade `grade` (0 the worst; Grades): its traction limit the
/// grade's, all else as it is. Nothing for a grade it does not have. Apply
/// before at_pressure(), which scales the limit.
[[nodiscard]] std::optional<Params> with_grade(const Params& params, std::size_t grade) noexcept;

/// The tire at `pressure_bar` (held to its range; a pressure that is not
/// finite, NaN or ±inf, leaves it at the reference): its deflection and
/// traction limit (see Pressure). A tire whose pressure is not set, or the
/// reference pressure, gives `params` unchanged, bit for bit.
[[nodiscard]] Params at_pressure(const Params& params, double pressure_bar) noexcept;

/// The most a tire is drawn squashed, as a share of its section height:
/// past it the rim would stand on the ground.
inline constexpr double kMaxDeflectionShare = 0.5;

/// How far the tire's carcass gives under `load_n`: `size.deflection_m` at
/// `working_load_n`, in proportion to the load (a pneumatic tire's
/// deflection grows about linearly with its load), never past
/// kMaxDeflectionShare of the section height; 0 unloaded. With no working
/// load, the working deflection. For drawing the tire: the physics keeps
/// the rolling radius (Pressure) [m].
[[nodiscard]] double deflection_m(const Size& size, double load_n, double working_load_n) noexcept;

/// Brixius' mobility number for one tire under `load_n` [-]; very large
/// when the tire carries (almost) nothing.
[[nodiscard]] double mobility_number(const Size& size, double load_n,
                                     const soil::Surface& surface) noexcept;

/// Slip ratio for a wheel surface speed ω·r and a ground speed [m/s].
[[nodiscard]] double slip_ratio(const Params& params, double wheel_surface_speed_m_s,
                                double ground_speed_m_s) noexcept;

/// Traction at the current speeds, with its sensitivity to slip speed for a
/// linearly implicit solve: over a step, the force is taken as
/// force_n + force_per_slip_speed · (change in wheel surface speed minus
/// ground speed). It is the tangent with the reference speed held (exact for
/// a change in ground speed), never negative: beyond the peak the force is
/// held explicit, as the curve's falling side is unstable anyway.
struct Traction {
    double force_n = 0.0;
    double force_per_slip_speed = 0.0;  // [N per m/s]
    double slip_ratio = 0.0;
    /// full_bite() for this load and ground, which traction works from,
    /// scaled by the tread's response to how fast it spins (k(v),
    /// TractionCurve, grip_share).
    double full_bite = 0.0;
    /// k(v): the share of its grip the tread has at this slip speed, for
    /// traction and side force alike (with_traction): a smearing tire spun
    /// fast, or a puller tire turning slowly, has less of both. 1 for a
    /// tire without the response.
    double grip_share = 1.0;
};

[[nodiscard]] Traction traction(const Params& params, double wheel_surface_speed_m_s,
                                double ground_speed_m_s, double load_n,
                                const soil::Surface& surface) noexcept;

/// What the ground gives a tire under its load, which traction, motion
/// resistance and side grip all start from. Working it out once per step
/// and sharing it between tires on the same ground and load saves the
/// repeated mobility number and exponentials.
struct Footing {
    /// Brixius' mobility number, and its square root.
    double mobility_number = 0.0;
    double root_mobility = 0.0;
    /// full_bite(); 0 without load.
    double full_bite = 0.0;
};

[[nodiscard]] Footing footing(const Params& params, double load_n,
                              const soil::Surface& surface) noexcept;

/// traction(), driven_rolling_resistance(), thrown_soil_m3_s() and
/// side_grip() on a footing worked out beforehand; the same results.
[[nodiscard]] Traction traction(const Params& params, const Footing& footing,
                                double wheel_surface_speed_m_s, double ground_speed_m_s,
                                double load_n, const soil::Surface& surface) noexcept;
[[nodiscard]] double driven_rolling_resistance(const Footing& footing, double slip_ratio) noexcept;
[[nodiscard]] double thrown_soil_m3_s(const Size& size, const Footing& footing, double load_n,
                                      double slip_ratio, double wheel_surface_speed_m_s) noexcept;

/// Motion resistance of a driven tire per unit of load: sinkage, 1/Bn, plus
/// the extra rut a slipping tire digs, 0.5 |s| / √Bn. Brixius adds 0.04 for
/// the tire's own losses to both gross traction and motion resistance; for
/// a driven tire it cancels in the net pull, so both leave it out.
[[nodiscard]] double driven_rolling_resistance(const Size& size, double load_n, double slip_ratio,
                                               const soil::Surface& surface) noexcept;

/// Soil a driven tire loosens and throws back [m³/s]: the rut it works,
/// section width times sinkage (diameter times its motion resistance, which
/// grows with slip), along the distance its surface travels. A tire that
/// spins in place still throws soil.
[[nodiscard]] double thrown_soil_m3_s(const Size& size, double load_n, double slip_ratio,
                                      double wheel_surface_speed_m_s,
                                      const soil::Surface& surface) noexcept;

/// The share of the soil a spinning tire loosens (thrown_soil_m3_s) that
/// its tread speeds up to its slip speed and throws: the rest crumbles in
/// the rut. A calibration of the soil's reaction (throw_force_n).
inline constexpr double kThrownShare = 0.1;

/// The soil's reaction on a driven tire's tread as it throws it [N], signed
/// as the slip speed `slip_speed_m_s` (wheel surface less ground speed):
/// the soil it throws, `thrown_soil_m3_s` of loose soil, gains the tread's
/// slip speed relative to the ground, so the tread pushes it with mass flow
/// times that speed, and the soil pushes back. Like traction, that reaction
/// holds the wheel back and pushes the tractor on: the engine pays mass
/// flow · slip speed · wheel speed, the tractor gets mass flow · slip speed
/// · ground speed, and mass flow · slip speed² is lost in the thrown soil.
/// It grows with the soil a tire loosens (more on soft ground, where it
/// sinks in) and with how fast it spins: on a soft track spinning costs the
/// engine much more than on a firm one.
/// `loose_density_kg_m3` is the thrown soil's (soil::Surface).
[[nodiscard]] double throw_force_n(double thrown_soil_m3_s, double slip_speed_m_s,
                                   double loose_density_kg_m3) noexcept;

/// The area of a tire's footprint whose bars shear the track [m²]: its
/// section width times the length of the patch its deflection lays down at
/// its reference pressure, 2 sqrt(2 r δ) (let down softer, the longer
/// patch's lugs fold rather than cut; pumped harder, they cut as deep); but
/// no more than its load spread at that pressure covers, W / p, so a tire
/// lifting off the track has none.
[[nodiscard]] double footprint_m2(const Params& params, double load_n) noexcept;

/// The share of the track's cohesion a tread's bars shear: blunt farm lugs
/// the least, lugs cut sharper for pulling more, a puller tire's many sharp
/// bars and a cut radial's bars on its long, soft footprint the most. The
/// same for every tire with that tread, whatever its class.
[[nodiscard]] double tread_shear_bite(Tread tread) noexcept;

/// The force the tire's bars shear out of the track's cohesion, before the
/// track's grip factor: shear_bite c A [N]. It does not grow with the load,
/// so a light tire gets the most from it for each unit of its load.
[[nodiscard]] double shear_n(const Params& params, double load_n,
                             const soil::Surface& surface) noexcept;

/// How much a track grips, for showing it, whatever the tractor: a
/// reference cut tread's grip per unit of load on it, friction 1 plus the
/// cohesion's part over a reference footprint for each newton of load
/// (kReferenceFootprint_m2_per_n), times the track's grip factor [-]. It
/// orders the tracks as a sharp tread's full_bite does (puller, radial; a
/// cut tire's about level on the dry hard clay and the firm loam). Not a
/// farm tire's: its blunt lugs ride on a hard, dry clay and grip less there
/// (lug_grip, P-30), which the track's setup tip tells the player.
[[nodiscard]] double track_grip(const soil::Surface& surface) noexcept;

/// Motion resistance of a towed (unpowered) tire per unit of load: 1/Bn
/// plus the tire's own losses, 0.04.
[[nodiscard]] double towed_rolling_resistance(const Size& size, double load_n,
                                              const soil::Surface& surface) noexcept;

/// As above, with the tire's own losses given: a sled's tires, pumped hard
/// for its weight, lose less in their carcass than a tractor's soft ones.
[[nodiscard]] double towed_rolling_resistance(const Size& size, double load_n,
                                              const soil::Surface& surface,
                                              double own_losses) noexcept;

/// Traction coefficient at full bite on this ground: what the tire could
/// pull per unit of load at the best slip, before spin fall-off [-].
[[nodiscard]] double full_bite(const Params& params, double load_n,
                               const soil::Surface& surface) noexcept;

/// The share of its grip a tire's lugs give on ground of `cone_index_pa`
/// (TractionCurve::lug_bearing_pa): 1 where they sink in fully.
[[nodiscard]] double lug_grip(const TractionCurve& curve, double cone_index_pa) noexcept;

/// The steepest edge of a hole a tire climbs out of: about 45° [-].
inline constexpr double kMaxDigSlope = 1.0;

/// The depth of a tire's hole after a step (Digging), with the climb out
/// taken implicitly so it is stable at any speed, and at most the tire's
/// section height [m].
[[nodiscard]] double dig_depth_m(const Params& params, double depth_m, double slip_speed_m_s,
                                 double ground_speed_m_s, double dt_s) noexcept;

/// What a hole `depth_m` deep holds the tractor back with per unit of the
/// tire's load (Digging) [-].
[[nodiscard]] double dig_resistance(const Size& size, double depth_m) noexcept;

/// A tire's side grip under its load on this ground, for the step.
struct SideGrip {
    /// Lateral stiffness of the contact patch, C / σ [N/m].
    double stiffness_n_per_m = 0.0;
    /// Side force at most [N].
    double limit_n = 0.0;
};

/// `shear_n`: the force the tire's bars shear out of the track's cohesion
/// (tire::shear_n): the patch holds it sideways as it does along the track.
/// 0 for a tire whose bars shear none (a smooth or ribbed one).
[[nodiscard]] SideGrip side_grip(const Size& size, const Cornering& cornering, double load_n,
                                 const soil::Surface& surface, double shear_n = 0.0) noexcept;
[[nodiscard]] SideGrip side_grip(const Cornering& cornering, const Footing& footing, double load_n,
                                 const soil::Surface& surface, double shear_n = 0.0) noexcept;

/// A driven tire's side grip is what its traction leaves: the force it
/// pulls with uses up part of its grip (a friction ellipse against full
/// bite), and a spinning tire's patch slides mostly along the tire, so its
/// side grip falls with slip and is gone at full spin.
[[nodiscard]] SideGrip with_traction(SideGrip grip, double traction_n, double full_bite_n,
                                     double slip_ratio) noexcept;

/// As above for `traction` under `load_n`, its grip share (k(v),
/// Traction::grip_share) scaling the side grip too: the tread that grips
/// less along the tire spinning fast (or slowly) grips less across it.
[[nodiscard]] SideGrip with_traction(SideGrip grip, const Traction& traction,
                                     double load_n) noexcept;

/// The side force from a lateral patch deflection, positive to the tire's
/// left [N].
[[nodiscard]] double side_force_n(const SideGrip& grip, double deflection_m) noexcept;

/// The patch deflection after a step: it follows the contact's sideways
/// speed `lateral_m_s` (to the tire's left) and relaxes as the tire rolls at
/// `rolling_m_s`, taken implicitly so it is stable at any speed. Below
/// `min_rolling_m_s` the patch relaxes as if rolling that fast, so a tire at
/// rest creeps under a side load rather than holding it for ever. Where the
/// force would pass the limit, the patch slides and stays at the limit.
[[nodiscard]] double relax_deflection_m(const SideGrip& grip, const Cornering& cornering,
                                        double deflection_m, double lateral_m_s, double rolling_m_s,
                                        double min_rolling_m_s, double dt_s) noexcept;

}  // namespace tp::tire
