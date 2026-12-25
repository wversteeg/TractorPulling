#pragma once

#include "tp/core/hash/fnv1a.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/run/run.hpp"
#include "tp/core/tow/tow.hpp"
#include "tp/core/vehicle/vehicle.hpp"

#include <cstdint>
#include <optional>

namespace tp::turn {

/// One puller's turn at an event, in the order it goes: from the parking
/// beside the track to the sled, the chain hooked on and the slack taken
/// up while the sled is held, the tractor standing ready in its pulling
/// gear, the green flag and the pull, the chain released, and back to the
/// parking while the sled drives itself back to the start line. Where the
/// class does not let the tractors drive back (Parking::towed_back), and
/// after a breakage in any class, a pickup tractor (tp::tow) takes it there.
enum class Stage : std::uint8_t {
    /// Driving from the parking and backing up to the sled, the chain off.
    kToTheSled,
    /// Hooked on: the tractor creeps forward until the chain is tight (to
    /// within kReadyTautWithin_m), the sled held.
    kTakingUpSlack,
    /// The slack taken up: the driver stops, picks the pulling gear (the
    /// pull has not begun, so any gear goes) and stands ready; the official
    /// raises the flag while the tractor stands with the chain tight and
    /// the drive out, and waves green once it has stood so long. Moving or
    /// letting the clutch in lowers the flag again; backing off slackens the chain, back to
    /// kTakingUpSlack.
    kWaitingForTheFlag,
    /// The pull (run::step), until the sled stops or reaches the end.
    kPulling,
    /// The pull is over (the result is set): back off to slacken the chain,
    /// which comes off once it is slack and the tractor stands. A sled
    /// still rolling (a full pull, a disqualification) rolls on until it
    /// stops, and is held from then on.
    kReleasing,
    /// The chain off, back to the parking; the sled drives itself back.
    kToTheParking,
    /// The tractor stands in the parking: the turn is over.
    kParked,
    /// To be towed back: the chain off, the tractor drives a little further
    /// down the track, clear of the sled (kClearOfSled_m); there it is
    /// stopped, out of the driver's hands from then on.
    kClearingTheSled,
    /// The tractor stands idling while the pickup backs up to its nose and
    /// raises it.
    kPickedUp,
    /// The pickup tows it to its bay and sets it down there: kParked.
    kTowedBack,
};

/// Where the tractor waits for its turn and comes back to: its rear axle's
/// middle on the track, x down the track from the start line and y to the
/// left of the centre line (negative: right of it) [m], and which way it
/// faces there: 0 down the track, positive turned left [rad]. Coming back,
/// the tractor is parked once it stands near the spot, however it faces.
struct Parking {
    double x_m = 0.0;
    double y_m = 0.0;
    double heading_rad = 0.0;
    /// The class's tractors do not drive back: they are towed (see
    /// tow::route_home).
    bool towed_back = false;
};

enum class ParamError : std::uint8_t {
    kNotFinite,
    /// The parking is (partly) in the lane: it must be beside the track.
    kInTheLane,
};

/// A parking must keep the tractor's `footprint` out of the lane, on the
/// parking's side of it.
[[nodiscard]] std::optional<ParamError> validate(const Parking& parking, const run::Rules& rules,
                                                 const vehicle::Footprint& footprint) noexcept;

/// Slower than this the tractor stands [m/s].
inline constexpr double kAtRest_m_s = 0.05;
/// The chain hooks on once the tractor stands with its hitch ahead of the
/// sled's hook, within the chain's length of it, at most this far off the
/// sled's line [m] and turned at most this far from it [rad].
inline constexpr double kHookOffLine_m = 0.4;
inline constexpr double kHookTurned_rad = 0.26;
/// "Some force on the chain": the sled's lamp shows the chain pulling on
/// the hook from this tension [N]. The slack is taken up once the chain
/// holds it, or once the chain is within kReadyTautWithin_m of tight: the
/// band the driver creeps into and stops in, without a jolt.
inline constexpr double kTakeUpTension_n = 1000.0;
/// Ready for the flag: the tractor stands with the chain at most
/// kReadyTautWithin_m short of its length between the hitch and the hook
/// and at most kReadyStretched_m longer (the jolt eased out: with the drive
/// out the chain pulls the tractor back, see kChainEasesBack_m_s) [m], the
/// drive out (the
/// clutch pressed so far it carries nothing, or the gear in neutral): the
/// chain held, not pulled on. The official waves green once the tractor
/// has stood ready this long without a break [s].
inline constexpr double kReadyTautWithin_m = 0.1;
inline constexpr double kReadyStretched_m = 0.001;
inline constexpr double kFlagAfter_s = 2.0;
/// With the drive out a stretched chain pulls the tractor back
/// (vehicle::travel_direction), but not one held on its brakes, as the easy
/// layout holds it: the jolt that ends the creep would stay in the
/// stretched chain and, at the flag, throw the freed sled a few
/// centimetres, a stop that ends the pull. Waiting with the drive out, the
/// chain eases the standing tractor back to its length at this speed
/// instead [m/s].
inline constexpr double kChainEasesBack_m_s = 0.05;
/// The chain comes off once it is this much shorter than its length
/// between the hitch and the hook, with the tractor standing [m].
inline constexpr double kReleaseSlack_m = 0.3;
/// To be towed back, the tractor drives this far from where the chain came
/// off [m], or less where the pickup needs the room before the pile past the
/// track's end (tow::room_m), the tractor's way to a stop kept free.
inline constexpr double kClearOfSled_m = 10.0;
/// A driver who has not driven clear by then stays where they are: the
/// tractor is stopped and the pickup comes for it there [s].
inline constexpr double kClearWithin_s = 30.0;
/// Its way to a stop once it is stopped, left free before the pile [m].
inline constexpr double kStopsWithin_m = 3.0;
/// Too close to the pile the tractor backs off until the pickup has this
/// much room to spare [m]; the officials push one with a broken engine back,
/// this fast [m/s].
inline constexpr double kRoomToSpare_m = 0.5;
inline constexpr double kPushedBack_m_s = 0.8;
/// The pickup is called in the pull already, once the sled is past
/// kRestartBefore_m and slower than this share of its top speed; otherwise
/// once the pull is over and counts.
inline constexpr double kPickupCalledBelow = 0.7;
/// Parked: standing with the rear axle this close to the parking's spot
/// [m].
inline constexpr double kParkedWithin_m = 2.0;
/// Outside the pull a stalled engine starts again once the clutch is
/// pressed this far (or the gear is in neutral): the driver turns the key.
inline constexpr double kRestartPedal = 0.95;

struct State {
    Stage stage = Stage::kPulling;
    /// The pull's run: its state holds the tractor, the sled and the chain
    /// for the whole turn; its clock and result count the pull only.
    run::State run;
    /// Started in the parking (a whole turn), or hooked at the start line
    /// (the pull alone, as the tools and the rivals run it).
    bool from_the_parking = false;
    /// Steps the tractor has stood ready for the flag without a break:
    /// exact, where a running sum of dt would drift.
    std::uint64_t ready_steps = 0;
    /// The sled stands back at the start line after the pull.
    bool sled_back = false;
    /// Times the pull has been restarted (restart()).
    std::uint8_t restarts = 0;
    /// The driver chose not to restart a pull that may be (decline_restart()).
    bool restart_declined = false;
    /// Where the tractor stood when the chain came off, to be towed back [m],
    /// which way it faced [rad] and how far ahead from there it drives
    /// (kClearOfSled_m) [m].
    double unhooked_x_m = 0.0;
    double unhooked_y_m = 0.0;
    double unhooked_heading_rad = 0.0;
    double clear_by_m = 0.0;
    /// Steps since then (kClearWithin_s).
    std::uint64_t clearing_steps = 0;
    /// Too close to the pile for the pickup: to back off, however long it
    /// takes.
    bool backing_off = false;
    /// It has driven that far, taken too long, or made room: it is being
    /// stopped.
    bool cleared = false;
    /// The pickup, once it has been called.
    tow::State tow = {};
};

/// The pull alone: hooked at the start line, the green flag already waved.
/// The turn ends with the pull, as run::start and run::step do.
[[nodiscard]] State at_the_line(const pull::Model& model,
                                std::optional<run::Breakdown> breakdown = std::nullopt) noexcept;

/// The whole turn: the tractor in `parking`, in neutral, its engine
/// idling, the chain off and the sled held at the start line.
[[nodiscard]] State from_the_parking(
    const pull::Model& model, const Parking& parking,
    std::optional<run::Breakdown> breakdown = std::nullopt) noexcept;

/// How the tractor's hitch stands to the sled's hook, in the sled's frame:
/// how far apart they are, along and across the sled's line [m].
struct HitchToHook {
    double distance_m = 0.0;
    double along_m = 0.0;
    double across_m = 0.0;
};

[[nodiscard]] HitchToHook hitch_to_hook(const pull::Model& model,
                                        const pull::State& state) noexcept;

/// How close the hitch comes to the hook along the sled's line with the
/// rear tires against the sled's fenders (sled::Body) [m]: a tire's
/// radius behind the axle, less the hitch's distance behind it and the
/// fenders' behind the hook.
[[nodiscard]] double fender_stop_m(const vehicle::Params& tractor, const sled::Body& sled) noexcept;
[[nodiscard]] double fender_stop_m(const pull::Model& model) noexcept;

/// How far the chain is short of tight: its length less its span from the
/// hitch to the hook, the climb to the hook included [m]. Positive slack,
/// negative stretched; within kReadyTautWithin_m of 0 the slack is taken up.
[[nodiscard]] double chain_slack_m(const pull::Model& model, const pull::State& state) noexcept;

/// Whether the chain hooks on now (see kHookOffLine_m).
[[nodiscard]] bool hooks_on(const pull::Model& model, const pull::State& state) noexcept;

/// Whether the pull's rules hold: in the pull, and after it until the sled
/// stops (a full pull, or a pull out of bounds, rolls on past its end).
/// While they hold the gearbox goes down only by its powershift
/// (vehicle::Input::pull_on) and each brake pedal brakes its own side; once
/// the sled stands they are off, as for driving to the sled.
[[nodiscard]] bool pull_rules_apply(const State& state) noexcept;

/// One step of the turn. The stage decides what `input` drives: the
/// tractor alone, the tractor on the held sled, or the pull (with
/// vehicle::Input::pull_on set by pull_rules_apply()); parked, the tractor idles in
/// neutral while the sled finishes driving back. At the line the turn ends
/// with the pull, and after it nothing moves.
pull::Output step(State& state, const pull::Model& model, const run::Rules& rules,
                  const Parking& parking, vehicle::Input input, double dt_s) noexcept;

/// A pull that stops short of this may be pulled again from the start
/// (restart()), after the NTTO's 100 ft rule [m].
inline constexpr double kRestartBefore_m = 30.0;
/// How often one pull may be restarted.
inline constexpr std::uint8_t kMaxRestarts = 1;

/// Whether the pull just ended may be restarted: it stopped (stalled, spun
/// out or eased off, or the time ran out on a sled barely nudged) or went
/// out of bounds before kRestartBefore_m, the chain still on (just after
/// the stop), it has not been restarted kMaxRestarts times yet, and the
/// driver has not declined (decline_restart()). From the parking the chain
/// stays on while it may: the sled, coasting up to a tractor that stopped
/// first, may slacken the chain at once, and the choice must not go with it.
[[nodiscard]] bool may_restart(const State& state) noexcept;

/// A pickup comes for the tractor in this turn: its class is towed back, or
/// its engine broke.
[[nodiscard]] bool to_be_towed(const State& state, const Parking& parking) noexcept;

/// How far ahead the tractor still has to drive to be clear of the sled
/// (Stage::kClearingTheSled) [m], more once it has backed up; 0 in any
/// other stage.
[[nodiscard]] double clear_to_go_m(const State& state) noexcept;

/// How far the tractor still has to back off from the pile past the track's
/// end before the pickup can get at its nose (Stage::kClearingTheSled) [m]:
/// less the further its nose is turned to the return lane; 0 with room
/// enough and in any other stage.
[[nodiscard]] double make_room_m(const State& state, const pull::Model& model,
                                 const run::Rules& rules, const Parking& parking) noexcept;

/// Where the pickup works, in the pull's coordinates.
[[nodiscard]] tow::Site tow_site(const pull::Model& model, const run::Rules& rules,
                                 const Parking& parking) noexcept;

/// The driver lets the pull count as it is: no restart, and from the
/// parking the chain comes off once slack, as after any pull. Only when
/// may_restart(): otherwise nothing, so an early call cannot take a later
/// restart away.
void decline_restart(State& state) noexcept;

/// The pull again from the start line, the track as the last pull left it:
/// the sled and the tractor pulled back, the tractor in neutral, the chain
/// on. From the parking the turn goes on from taking up the slack; at the
/// line the pull starts again. Only when may_restart().
void restart(State& state, const pull::Model& model) noexcept;

constexpr void hash_append(hash::Fnv1a& hash, const State& state) noexcept {
    hash.add(static_cast<std::uint64_t>(state.stage));
    run::hash_append(hash, state.run);
    hash.add(state.from_the_parking);
    hash.add(state.ready_steps);
    hash.add(state.sled_back);
    hash.add(static_cast<std::uint64_t>(state.restarts));
    hash.add(state.restart_declined);
    // Only a turn that is towed back has these: the others hash as before.
    if (state.clear_by_m > 0.0 || state.tow.phase != tow::Phase::kWaiting) {
        hash.add(state.unhooked_x_m);
        hash.add(state.unhooked_y_m);
        hash.add(state.unhooked_heading_rad);
        hash.add(state.clear_by_m);
        hash.add(state.clearing_steps);
        hash.add(state.backing_off);
        hash.add(state.cleared);
        tow::hash_append(hash, state.tow);
    }
}

}  // namespace tp::turn
