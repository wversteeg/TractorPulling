#pragma once

#include "tp/core/chassis/chassis.hpp"
#include "tp/core/collision/collision.hpp"
#include "tp/core/hash/fnv1a.hpp"
#include "tp/core/sled/sled.hpp"
#include "tp/core/terrain/terrain.hpp"
#include "tp/core/track/track.hpp"
#include "tp/core/vehicle/vehicle.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace tp::pull {

/// A pull: the tractor, the sled and the chain between them, on a track.
struct Params {
    vehicle::Params tractor;
    sled::Params sled;
    track::Params track;
    /// Where the team puts the sled across the lane, the tractor hooked on
    /// in line with it: to the left of the track's centre line (negative
    /// to the right) [m]. Where it may go is the run's rules' to say
    /// (run::max_start_offset_m).
    double start_y_m = 0.0;
    /// What the tractor stops against round the track, besides the sled.
    collision::Solids solids = {};
    /// The pile of dirt past the track's end, x from the start line: firm
    /// ground the tractor can drive over. None by default.
    terrain::Mound pile = {};
};

enum class ParamError : std::uint8_t {
    kTractor,
    kSled,
    kTrack,
    /// The start offset is not finite.
    kStartPosition,
    /// See collision::valid().
    kSolids,
    /// See terrain::valid().
    kPile,
};

[[nodiscard]] std::optional<ParamError> validate(const Params& params) noexcept;

class Model {
public:
    [[nodiscard]] static std::optional<Model> create(const Params& params) noexcept;

    [[nodiscard]] const vehicle::Model& tractor() const noexcept { return tractor_; }
    [[nodiscard]] const sled::Params& sled() const noexcept { return sled_; }
    [[nodiscard]] const track::Model& track() const noexcept { return track_; }
    /// Where the sled's rear wheels stand at the start, in the pull's
    /// coordinates (the tractor's rear axle starts at 0) [m]. After the
    /// pull the sled is driven back here.
    [[nodiscard]] double sled_start_m() const noexcept { return sled_start_m_; }
    /// Where the sled and the tractor start across the lane, to the left of
    /// the centre line [m] (Params::start_y_m). After the pull the sled is
    /// driven back here.
    [[nodiscard]] double start_y_m() const noexcept { return start_y_m_; }
    /// Where the start line is in the pull's coordinates: at the sled's
    /// front (its hook) as it stands at the start. Distances down the track
    /// are measured from it, and a pull is how far the sled's front gets
    /// past it [m].
    [[nodiscard]] double start_line_m() const noexcept {
        return sled_start_m_ + sled_.hook_ahead_of_wheels_m;
    }

    /// The solids round the track, in the pull's coordinates.
    [[nodiscard]] std::span<const collision::Box> solids() const noexcept {
        return {solids_.data(), solid_count_};
    }

    /// The pile past the track's end, in the pull's coordinates.
    [[nodiscard]] const terrain::Mound& pile() const noexcept { return pile_; }

private:
    Model(const vehicle::Model& tractor, const track::Model& track, const Params& params) noexcept;

    vehicle::Model tractor_;
    sled::Params sled_;
    track::Model track_;
    double start_y_m_ = 0.0;
    double sled_start_m_ = 0.0;
    std::array<collision::Box, collision::kMaxSolids> solids_{};
    std::size_t solid_count_ = 0;
    terrain::Mound pile_{};
};

/// What the sled does: pulled on the chain, held where it stands (before
/// the flag, while the tractor takes up the slack), or driving itself back
/// to the start line after the pull (sled::drive_back).
enum class SledMode : std::uint8_t {
    kOnTheChain,
    kHeld,
    kDrivingBack,
};

struct State {
    vehicle::State tractor;
    sled::State sled;
    /// The chain between the hitch and the sled's hook: off, it pulls
    /// neither.
    bool hooked = true;
    SledMode sled_mode = SledMode::kOnTheChain;
    /// The berm the sled left on the track when it drove back: it lies there
    /// until the next pull starts. No mass: none.
    sled::Heap left_berm = {};
};

/// The chain's tension and the direction it runs in, from the hook to the
/// hitch (a unit vector in the world; y positive when the hitch is further
/// left, z when it is higher).
struct ChainForce {
    double tension_n = 0.0;
    double direction_x = 1.0;
    double direction_y = 0.0;
    double direction_z = 0.0;
};

/// A point in the world and its velocity, for the chain's ends.
struct ChainEnd {
    double x_m = 0.0;
    double y_m = 0.0;
    double z_m = 0.0;
    double velocity_x_m_s = 0.0;
    double velocity_y_m_s = 0.0;
    double velocity_z_m_s = 0.0;
};

/// The chain pulls only when stretched beyond its length: spring plus damper
/// along its line, never pushing.
[[nodiscard]] ChainForce chain_force(const sled::Chain& chain, const ChainEnd& hitch,
                                     const ChainEnd& hook) noexcept;

struct Output {
    vehicle::Output tractor;
    sled::Loads sled;
    ChainForce chain;
};

/// Tractor idling in neutral at the start line, the sled behind it with the
/// chain laid out with a millimetre of slack, hooked on, the sled on it;
/// both at the start offset across the lane, straight down the track.
[[nodiscard]] State initial_state(const Model& model) noexcept;

/// One step: the chain force from where the hitch and hook are, the ground
/// under each of the tractor's axles (raised where it drives over the berm
/// or the pile, relief()) and under the sled's pan and wheels,
/// then the tractor and the sled each advance under the chain. The chain is explicit within
/// a step; at 1 kHz its oscillation (tens of rad/s) is well resolved.
///
/// The chain runs between the hitch and the hook wherever they are: off
/// the tractor's line it pulls the tractor's hitch and the sled's hook
/// sideways, and the sled swings behind the tractor as a trailer does (see
/// sled::Params). Unhooked it pulls neither; a held sled stands still
/// whatever the chain does; one driving back goes its own way, and waits
/// where the tractor stands in it.
///
/// Last the tractor stops against the solids round the track and the sled:
/// put back out of what it ran into, its speed into it gone
/// (chassis::stop_against). A sled rolling on the chain that runs up on the
/// tractor pushes it on and is slowed by it.
Output step(State& state, const Model& model, const vehicle::Input& input, double dt_s) noexcept;

/// The berm: before the sled's pan, or where it left it.
[[nodiscard]] sled::Heap berm(const Model& model, const State& state) noexcept;

/// The raised ground under the tractor: the berm and the pile. Under a pair
/// of tires it is the mean of its two sides. A berm raises it once the sled
/// stands held or has left it: in the pull the pan pushes it along behind
/// the tires, on a chain so short that they would ride on its foot.
[[nodiscard]] chassis::Relief relief(const Model& model, const State& state) noexcept;

/// The tractor and the sled from above, in the pull's coordinates.
[[nodiscard]] collision::Box tractor_box(const Model& model, const chassis::State& body) noexcept;
[[nodiscard]] collision::Box sled_box(const sled::Params& sled, const sled::State& state) noexcept;

/// A tractor like `tractor` parked round the track, its rear axle's middle
/// at `x_m`, `y_m` and turned `heading_rad`, as collision::Solid has them.
[[nodiscard]] collision::Solid parked(const vehicle::Params& tractor, double x_m, double y_m,
                                      double heading_rad) noexcept;

/// Where the chain's hitch end and the sled's hook are now.
[[nodiscard]] ChainEnd hitch_end(const Model& model, const State& state) noexcept;
[[nodiscard]] ChainEnd hook_end(const Model& model, const State& state) noexcept;
constexpr void hash_append(hash::Fnv1a& hash, const State& state) noexcept {
    vehicle::hash_append(hash, state.tractor);
    sled::hash_append(hash, state.sled);
    hash.add(state.hooked);
    hash.add(static_cast<std::uint64_t>(state.sled_mode));
    if (state.left_berm.mass_kg > 0.0) {
        sled::hash_append(hash, state.left_berm);
    }
}

}  // namespace tp::pull
