#pragma once

#include "tp/core/event/event.hpp"
#include "tp/core/field/field.hpp"
#include "tp/core/field/play.hpp"
#include "tp/core/math/random.hpp"
#include "tp/core/pull/pull.hpp"
#include "tp/core/run/run.hpp"
#include "tp/core/vehicle/tuning.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace tp::field {

/// The most trial pulls an event remembers (LiveEvent::trials): a full field
/// trying a dozen gears, the weights and every engine setting, and the gears
/// again for a pull-off.
inline constexpr std::size_t kMaxTrials = 2048;

/// One class's event as a game plays it: scripted pullers and one player.
/// The program is play_event's, draw for draw (the same seed gives the
/// rivals the same gears, timing and grip), except that the player's pulls
/// and keep-or-re-pull decisions come from outside.
///
/// The rivals' work (each driver trying the gears to pick one for the day,
/// then their pulls) runs in slices of at most a given number of 1 ms
/// steps, so a game spreads it over its frames: call advance() while
/// turn() is kRivals. When the player is due, turn() says so; the game runs
/// the player's pull on sled() by pull_rules() and hands the result to
/// record_player(), or their decision to decide_player().
///
/// An event left halfway can be picked up again: log() and trials() are all
/// that came out of a simulation, and restore() plays a new LiveEvent of the
/// same seed up to there from them, without simulating anything again.
///
/// Plain data, no allocation. Large (about 120 KB: every puller and a pull
/// in progress): create() returns it on the stack, so keep the long-lived
/// copy on the heap.
class LiveEvent {
public:
    enum class Turn : std::uint8_t {
        /// Scripted work to do: call advance().
        kRivals,
        /// The player pulls next (see pending_pull()).
        kPlayerPull,
        /// The player, a test puller, decides to keep their test pull or
        /// pull again.
        kPlayerDecision,
        kFinished,
        /// A pull could not be set up (an inconsistent tractor or sled).
        kFailed,
    };

    /// The field (its pullers in `field`) pulls in `running_order`; puller
    /// `player` is the player, whose tractor `field` holds, and the last
    /// `guests` are guests (event::Event::create). Each engine starts at its
    /// `wear` (by index; missing: fresh) and wears as in play_event, the
    /// player's too. Nothing if play_event would refuse these, or the player
    /// is a guest.
    [[nodiscard]] static std::optional<LiveEvent> create(
        const event::Rules& rules, const Venue& venue, const Field& field,
        const Variation& variation, const PullToPull& pull_to_pull,
        std::span<const int> running_order, int player, std::uint64_t seed, int guests = 0,
        std::span<const double> wear = {}) noexcept;

    [[nodiscard]] Turn turn() const noexcept;

    /// Runs the rivals' work for at most `max_steps` simulation steps,
    /// stopping early when the player is due or the event is over; returns
    /// the steps run. A pull may be cut across calls.
    std::int64_t advance(std::int64_t max_steps) noexcept;

    /// The player's pull, while turn() is kPlayerPull.
    [[nodiscard]] std::optional<event::Pull> pending_pull() const noexcept;
    /// The sled and run rules for the next pull: the event's sled as it is
    /// now, and a run that ends at the full-pull line, or goes on past it
    /// until the sled stops for a test pull or a pull-off (field::
    /// pull_rules); a practice pull, with none due, as a competition pull.
    [[nodiscard]] const sled::Params& sled() const noexcept { return event_.sled(); }
    /// Where the event is pulled: the track's ground for the player's run,
    /// its spots laid for this event (on_the_day).
    [[nodiscard]] const Venue& venue() const noexcept { return venue_; }
    [[nodiscard]] run::Rules pull_rules() const noexcept;
    /// What the player's crew reports of the track before their next pull
    /// (a practice pull, with none due, as a competition pull): as the
    /// rivals' crews do, sharper with every pull already pulled and in the
    /// pull-off (field::crew_report).
    [[nodiscard]] crew::Report player_crew_report() const noexcept;

    /// Whether and when the player's engine may break in their pending
    /// pull: the draw record_player() takes (field::breakdown_for), for the
    /// game's run of it (session::Setup::breakdown); nothing for an engine
    /// that does not wear.
    [[nodiscard]] std::optional<run::Breakdown> player_breakdown() const noexcept;
    /// Records the player's pull (`gear` the gear they pulled in): out of
    /// bounds counts 0 m, as for every puller; an engine that broke in it
    /// (run::Result::breakage) puts them out of the event. Only while
    /// turn() is kPlayerPull.
    event::Outcome record_player(const run::Result& result, int gear) noexcept;
    /// The player stopped short of the restart line and pulls again
    /// event::kDeferPlaces later instead of recording the pull (Event::
    /// defer); logged with the places moved. Only while turn() is
    /// kPlayerPull; returns the places moved (0 if none).
    int defer_player() noexcept;
    /// The player leaves the event (Event::withdraw): in their pull
    /// (turn() kPlayerPull), `hooked_on` if the chain was on in it, and
    /// `so_far` that pull as far as it ran (session::Session::so_far), which
    /// wears their engine (a breakage in it counts, as in record_player()) and
    /// takes the draws record_player() would; or, with no pull of theirs due
    /// (after their pull was recorded), whenever the rivals' gears are chosen.
    /// Logged; the rivals then pull the event to its end. False, changing
    /// nothing, before the gears are chosen, once the event is finished or
    /// once withdrawn.
    bool withdraw_player(bool hooked_on,
                         const std::optional<run::Result>& so_far = std::nullopt) noexcept;
    /// How the player's pull stood when they chose to leave the event.
    struct Leaving {
        /// The pull's result, once it has ended (session::Session::result).
        std::optional<run::Result> ended;
        /// The gear it was pulled in, for an ended pull's record.
        int gear = 0;
        /// It stopped short of the restart line and the player chose to
        /// pull again later: the pull is annulled (defer_player()).
        bool moved_back = false;
        /// The chain has been on in it.
        bool hooked_on = false;
        /// The pull as far as it ran, if it has not ended
        /// (session::Session::so_far): the engine's wear.
        std::optional<run::Result> so_far;
    };
    enum class Left : std::uint8_t {
        /// Nothing changed (no pull of the player's due, or already left).
        kNothing,
        /// The ended pull was recorded, and nothing was left to give up:
        /// the player keeps the place it earns.
        kRecorded,
        /// The player withdrew (Event::withdraw).
        kWithdrawn,
    };
    /// The player's Exit in their pull (turn() kPlayerPull), as the game
    /// plays it. A pull annulled by a move back moves back first
    /// (defer_player()); one that has ended counts as it ended
    /// (record_player()), and the player withdraws only if pulls are left
    /// to give up (pulls_ahead(): a re-pull, a decision, the pull-off); one
    /// left mid-way withdraws, wearing the engine as far as it ran.
    Left leave_player(const Leaving& leaving) noexcept;
    /// Whether the player has pulled at the event (Event::started): leaving
    /// it now, not hooked on, is no longer a DNS.
    [[nodiscard]] bool player_started() const noexcept { return event_.started(player_); }
    /// Whether defer_player() would move the player (Event::may_defer).
    [[nodiscard]] bool may_defer_player() const noexcept {
        return pending_pull().has_value() && event_.may_defer();
    }
    /// The player's keep-or-re-pull, while turn() is kPlayerDecision;
    /// suggested_keep() is what a sensible puller would choose.
    [[nodiscard]] bool suggested_keep() const noexcept { return event_.suggested_keep(); }
    void decide_player(bool keep) noexcept;

    /// How far each trial pull so far went (the gears', the weights', the
    /// engines' and those before a pull-off), in order [m]; for restore().
    [[nodiscard]] std::span<const double> trials() const noexcept {
        return {trials_.data(), trial_count_};
    }
    /// Whether trials() has them all: false once there were more than
    /// kMaxTrials, and the event cannot be restored.
    [[nodiscard]] bool restorable() const noexcept { return trials_complete_; }
    /// Plays this event, just created and with nothing advanced yet, up to
    /// where another of the same seed and field stood: its trials() and its
    /// log(), of which only what a pull or the player decided is read (the
    /// pull, its distance, disqualification, gear, breakage and wear; the
    /// decision; the move back; the withdrawal), the rest worked out again.
    /// A pull that was in progress starts over. The draws, the sled and the
    /// standings are then as they were, bit for bit. False if they do not
    /// fit the event (another seed, field or rules); it is then of no use.
    bool restore(std::span<const double> trials, std::span<const LogEntry> log) noexcept;

    [[nodiscard]] int player() const noexcept { return player_; }
    /// The pulls pulled so far at the event, the player's too.
    [[nodiscard]] int pulls_done() const noexcept { return event_.pulls_done(); }
    /// event::Event::pulls_ahead for `puller`.
    [[nodiscard]] int pulls_ahead(int puller) const noexcept { return event_.pulls_ahead(puller); }
    [[nodiscard]] int puller_count() const noexcept { return field_.count; }
    /// Whether `puller` is a guest at this event, not in the competition.
    [[nodiscard]] bool guest(int puller) const noexcept { return event_.guest(puller); }
    /// The gear each puller chose for the day, before any pull-off on a
    /// heavier sled (log() has each pull's; the player's is the field's
    /// guess for them, unused).
    [[nodiscard]] int gear(int puller) const noexcept;
    /// The gear the player's tractor (as it was when the event was created)
    /// went furthest in at the gear trials (gear_for_the_day), unlike
    /// gear(), which is the field's guess for them; 0 before the trials.
    [[nodiscard]] int player_best_gear() const noexcept { return player_best_gear_; }
    /// Every pull and decision so far, in order.
    [[nodiscard]] std::span<const LogEntry> log() const noexcept {
        return {log_.data(), log_size_};
    }
    /// The standings so far, best first.
    [[nodiscard]] std::span<const event::Standing> standings() noexcept {
        return event_.standings();
    }
    [[nodiscard]] double full_pull_m() const noexcept { return event_.full_pull_m(); }
    /// How far the sled operator expects `puller` to pull (their gear
    /// trials, the player's too) [m]; 0 before their trials.
    [[nodiscard]] double expected_m(int puller) const noexcept { return event_.expected_m(puller); }
    /// Each puller's engine wear so far (0 to 1), by index.
    [[nodiscard]] const Wear& wear() const noexcept { return wear_; }
    /// The player's engine wear as their maintenance leaves it before
    /// their first pull. Unchecked: callers go through
    /// LiveSeason::set_player_wear, which checks when and the range.
    void set_player_wear(double wear) noexcept {
        wear_.at(static_cast<std::size_t>(player_)) = wear;
    }

private:
    /// A scripted pull in progress: a gear trial or a pull at the event.
    struct Job {
        pull::Model model;
        run::State state;
        driver::Plan plan;
        driver::State driver;
        run::Rules rules;
    };

    LiveEvent(const event::Rules& rules, const Venue& venue, const track::Model& track,
              const Field& field, const Variation& variation, const PullToPull& pull_to_pull,
              const event::Event& event, int player, std::uint64_t seed,
              std::span<const double> wear) noexcept;

    /// Starts `job_` for `puller` on `sled`; false if the model is invalid.
    bool start_job(const Puller& puller, const sled::Params& sled, const run::Rules& rules,
                   std::optional<run::Breakdown> breakdown = std::nullopt) noexcept;
    /// Starts the next piece of the rivals' work: a gear trial or a pull
    /// in `job_`, or what needs no steps (a rival's decision).
    void start_next() noexcept;
    /// Steps `job` for at most `max_steps`; the steps run.
    static std::int64_t step_job(Job& job, std::int64_t max_steps) noexcept;
    /// After a gear trial: the next gear, or the puller's guess.
    void finish_trial(double reached_m) noexcept;
    /// The trial puller's gear for the day (gear_for_the_day()) and how far
    /// it went, then the next puller, or the event once all have one.
    void choose(const GearTrial& day) noexcept;
    void finish_weights(double reached_m) noexcept;
    /// Starts setting the engine of the puller being tried at the first
    /// setting from `from` its engine has; false if none is left.
    bool next_engine_setting(std::size_t from) noexcept;
    void finish_engine(double reached_m) noexcept;
    void next_trial_puller() noexcept;
    void finish_regear(const GearTrial& day) noexcept;
    /// After a rival's pull at the event.
    void finish_pull(const run::Result& result) noexcept;
    /// Settles what needs no steps: the rivals' decisions.
    void settle() noexcept;
    LogEntry* next_entry() noexcept;
    /// Notes how far a trial pull went, for trials().
    void note_trial(double reached_m) noexcept;
    /// restore(): the next line of the log as `saved` has it, by whoever's
    /// turn it is; false if it does not fit.
    bool restore_line(const LogEntry& saved) noexcept;
    /// Takes the draws a scripted puller would for the player's pull of
    /// `kind` on `sled` (the gear guessed again for a pull-off's sled, the
    /// day's differences, the breakage), so that the rivals' draws stay
    /// play_event()'s whoever the player is.
    void take_player_draws(event::PullKind kind, const sled::Params& sled) noexcept;
    /// Wears `puller`'s engine by a pull's `stress` into `entry`.
    void wear_engine(int puller, const run::Result& result, LogEntry& entry) noexcept;

    event::Rules rules_;
    Venue venue_;
    /// venue_'s track, built once: what the crews walk.
    track::Model track_;
    Field field_;
    Variation variation_;
    PullToPull pull_to_pull_;
    event::Event event_;
    int player_ = 0;
    std::uint64_t seed_ = 0;
    math::SplitMix64 guesses_;
    math::SplitMix64 pulls_;
    math::SplitMix64 breakages_;
    Wear wear_{};
    /// Choosing gears: the puller and gear being tried, and the best so far.
    bool choosing_ = true;
    int trial_puller_ = 0;
    int trial_gear_ = 0;
    /// The trial's hand throttle (kTrialThrottles), and the best one's.
    std::size_t trial_throttle_ = 0;
    double best_throttle_ = 1.0;
    int best_gear_ = 0;
    int player_best_gear_ = 0;
    double best_m_ = -1.0;
    /// How far the trial puller's lowest gear went [m].
    double lowest_m_ = 0.0;
    /// Then trying the weights (weights_for_the_day): the position being
    /// tried, how far each went, and the day's gear trial they are tried in.
    bool weighing_ = false;
    /// Picking a gear again for a pull-off's sled (gears_again): the
    /// puller, with the gear trial's counters above; the sled each driver
    /// last picked their gear for.
    bool regearing_ = false;
    int regear_puller_ = 0;
    std::array<sled::Params, event::kMaxPullers> geared_for_{};
    std::size_t trial_weight_ = 0;
    std::array<double, kWeightPositions.size()> weight_m_{};
    /// Then setting the engine (engine_for_the_day): the setting (an index
    /// into kEngineSettings) and its step being tried, how far each step
    /// went, and the settings so far.
    bool tuning_engine_ = false;
    std::size_t engine_setting_ = 0;
    std::size_t engine_step_ = 0;
    std::array<double, kMaxEngineSteps> engine_m_{};
    vehicle::Tuning engine_tuning_{};
    GearTrial day_{};
    std::array<int, event::kMaxPullers> gears_{};
    /// The rival's pull in progress at the event, and the puller as they are
    /// on it.
    std::optional<Job> job_;
    std::optional<event::Pull> job_pull_;
    int job_gear_ = 0;
    bool failed_ = false;
    std::array<LogEntry, kMaxLog> log_{};
    std::size_t log_size_ = 0;
    std::array<double, kMaxTrials> trials_{};
    std::size_t trial_count_ = 0;
    bool trials_complete_ = true;
};

}  // namespace tp::field
