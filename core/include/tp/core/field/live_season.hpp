#pragma once

#include "tp/core/event/event.hpp"
#include "tp/core/field/field.hpp"
#include "tp/core/field/live.hpp"
#include "tp/core/field/play.hpp"
#include "tp/core/garage/garage.hpp"
#include "tp/core/rules/class_rules.hpp"
#include "tp/core/season/season.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace tp::field {

/// The seed of a season's event `number` (0 the first): it draws the
/// event's running order, and one more than it the event's gears and
/// pulls. The tools' season and the game's draw the same.
[[nodiscard]] std::uint64_t event_seed(std::uint64_t season_seed, int number) noexcept;

/// Most guests at one event.
inline constexpr int kMaxGuests = 8;

/// Guest pullers (bijschrijvers): tractors that pull at some of a season's
/// events but are not in its competition (event::Event::create). A pool of
/// `pool` of them is drawn for the season, each the class's reference
/// varied within `variation` as the field is; each event `per_event` of
/// them pull, drawn afresh. None by default.
struct Guests {
    Variation variation;
    int pool = 0;
    int per_event = 0;
};

/// Whether `guests` fit a field of `competitors`: a pool of 0 to
/// event::kMaxPullers, 0 to kMaxGuests of them (and no more than the pool)
/// at each event, and room for them beside the competitors.
[[nodiscard]] bool guests_valid(const Guests& guests, int competitors) noexcept;

/// The season's pool of guests, drawn for `season_seed` (a stream of its
/// own, apart from the field's); an empty field for a pool of 0. Nothing
/// if generate() refuses it.
[[nodiscard]] std::optional<Field> guest_pool(const Puller& reference, const Guests& guests,
                                              const rules::ClassRules& class_rules,
                                              std::uint64_t season_seed) noexcept;

/// Which of the pool pull at the season's event `number`: per_event
/// different pool indices, the same for the same seed on every platform.
[[nodiscard]] std::array<int, kMaxGuests> guests_at(std::uint64_t season_seed, int number,
                                                    const Guests& guests) noexcept;

/// The field at an event: the competitors, then the pool's guests `chosen`.
[[nodiscard]] Field with_guests(const Field& competitors, const Field& pool,
                                std::span<const int> chosen) noexcept;

/// A season as the game plays it: a field drawn for the season, in which
/// the player is puller kPlayer with the class's reference tractor and
/// driver, the events in turn as LiveEvents (each with its own draws, as
/// the tools' season has them), and the championship.
///
/// Each event the season's guests (Guests) pull too, after the field's
/// pullers (their indices follow the field's): they take places in the
/// event's standings, and the championship passes them over.
///
/// A season can be saved between events and picked up again: each scored
/// event's standings stay (event_standings()), and add_pulled_event() scores
/// them in a new LiveSeason drawn for the same seed, which then goes on as
/// the first would have: the field and every event's draws come from the
/// seed alone.
///
/// Plain data, no allocation. Large (about 145 KB, a LiveEvent inside):
/// create() returns it on the stack, so keep the long-lived copy on the
/// heap.
class LiveSeason {
public:
    static constexpr int kPlayer = 0;

    /// `pullers` pullers (the player and at least one rival) for `events`
    /// events, and `guests` at each; nothing if the field, the guests, the
    /// points or the rules are refused.
    [[nodiscard]] static std::optional<LiveSeason> create(
        const event::Rules& rules, const Puller& reference, const Variation& variation,
        const rules::ClassRules& class_rules, const PullToPull& pull_to_pull,
        const season::Points& points, int pullers, int events, std::uint64_t seed,
        const Guests& guests = {}) noexcept;

    /// Starts the next event, at `venue`: false once the season is over, while
    /// an event is unscored, or if the event is refused.
    bool start_event(const Venue& venue) noexcept;
    /// As start_event(venue), with the player in `player_tractor`, the
    /// tractor they pull today (their garage's, tuned): the sled operator's
    /// gear trials, which say how far each puller should get, see it rather
    /// than the field's reference. Their own pulls are run by the front end.
    /// Their engine starts at `player_wear` (the career's: garage::
    /// engine_wear), in [0, 1); false, starting nothing, outside it.
    bool start_event(const Venue& venue, const vehicle::Params& player_tractor,
                     double player_wear = 0.0) noexcept;
    /// The event being pulled, from start_event() until the next one.
    [[nodiscard]] LiveEvent* event() noexcept { return event_ ? &*event_ : nullptr; }
    /// Scores the event once it is finished, in the championship; false if
    /// there is none to score.
    bool score_event() noexcept;
    /// As score_event(), and settles the event with the player's `career`
    /// once, as the event is scored once: pays their place
    /// (garage::prize_eur by `prize_by_place`), and leaves their engine at
    /// the wear the event left it, paying a rebuild for each breakage
    /// (garage::after_event, by `catalogue`); the rivals' teams maintain
    /// their engines, or fit new ones, for the next event (garage::
    /// rival_upkeep). The season's last event also pays the player's place
    /// in the championship (garage::season_prize_eur by
    /// `season_prize_by_place`), once. After a career's first event the
    /// sponsor comes on top (garage::sponsor): sponsor_paid_eur().
    bool score_event(std::span<const std::int64_t> prize_by_place,
                     const garage::Catalogue& catalogue, garage::Career& career,
                     std::span<const std::int64_t> season_prize_by_place = {}) noexcept;
    /// What the sponsor gave as the last event was scored [EUR], to show the
    /// player: until the next event is scored, and not in a save (0 after
    /// one is read).
    [[nodiscard]] std::int64_t sponsor_paid_eur() const noexcept { return sponsor_paid_eur_; }
    /// The player's place in the championship so far (1 the champion); 0
    /// before the first event is scored.
    [[nodiscard]] int player_championship_place() noexcept;
    /// The player's engine breakages in the event being pulled.
    [[nodiscard]] int player_breakages() const noexcept;
    /// The player's line in the event's standings so far; nothing before an
    /// event.
    [[nodiscard]] std::optional<event::Standing> player_standing() noexcept;
    /// Whether the player may change their tractor (the garage): between
    /// events, and in an event until their first pull, not after it.
    [[nodiscard]] bool player_may_change_tractor() const noexcept;
    /// Whether the player may maintain their engine: between events, and in
    /// an event until their first pull, not once it is pulled (even before
    /// it is scored: the event settles the engine).
    [[nodiscard]] bool player_may_maintain() const noexcept;
    /// Sets the player's engine wear to `wear` (in [0, 1)), as their
    /// maintenance leaves it (garage::maintain): between events, for the
    /// next event to start from, and in an event until their first pull,
    /// for the event's pulls to start from (the start screen starts the
    /// event before the player sees their garage). False, changing
    /// nothing, unless player_may_maintain(), or outside [0, 1).
    bool set_player_wear(double wear) noexcept;
    /// Whether no event is being pulled or waits to be scored: the
    /// player's engine may then be maintained (garage::maintain), as the
    /// next event starts from the career's wear.
    [[nodiscard]] bool between_events() const noexcept { return scored_; }
    /// Scores the next event as pulled earlier, from its standings (a saved
    /// season's: each of the field's pullers once and each of the event's
    /// guests once, marked as guests, places 1 to their number), without
    /// pulling it. Only the places,
    /// disqualifications and did-not-starts count, as in score_event(). False while an event is
    /// unscored, once the season is over, or for standings that are not the
    /// field's.
    bool add_pulled_event(std::span<const event::Standing> standings) noexcept;
    /// The final standings of scored event `number` (0 the first), best
    /// first; empty for an event not scored. For an event added with
    /// add_pulled_event() only the puller, place, disqualification and withdrawal are
    /// set: its distances read 0.
    [[nodiscard]] std::span<const event::Standing> event_standings(int number) const noexcept;

    /// The events scored so far, and in the season.
    [[nodiscard]] int events_scored() const noexcept { return championship_.events(); }
    [[nodiscard]] int event_count() const noexcept { return events_; }
    /// The events started: the one being pulled is the last of them.
    [[nodiscard]] int events_started() const noexcept { return started_; }
    [[nodiscard]] bool over() const noexcept { return events_scored() >= events_; }

    /// The competitors: the player and the rivals, without the guests.
    [[nodiscard]] int puller_count() const noexcept { return field_.count; }
    [[nodiscard]] const Guests& guests() const noexcept { return guests_; }
    /// The pool's guests pulling at event `number` (guests_at()): the
    /// event's puller puller_count() + i is the pool's guest [i].
    [[nodiscard]] std::array<int, kMaxGuests> guests_at_event(int number) const noexcept {
        return guests_at(seed_, number, guests_);
    }
    /// Each competitor's engine wear (0 to 1, by index, the player's
    /// kPlayer), carried from event to event: an event's pulls wear it, a
    /// breakage rebuilds the engine (wear 0). Read as the last scored event
    /// left it.
    [[nodiscard]] const Wear& wear() const noexcept { return wear_; }
    /// Each competitor's lasting wear (garage::EngineWear::lasting), by
    /// index as wear(): the rivals' teams' maintenance sets it, a new engine
    /// or a rebuild clears it. The player's is their career's (0 here).
    [[nodiscard]] const Wear& lasting() const noexcept { return lasting_; }
    /// Sets the competitors' wear and lasting wear between events (a saved
    /// season picked up again): `wear` and `lasting` by index, each 0 to
    /// below 1, at most puller_count(), a lasting wear never above its
    /// wear (none: 0); false, changing nothing, while an event is unscored
    /// or for a value out of range.
    bool set_wear(std::span<const double> wear, std::span<const double> lasting = {}) noexcept;
    [[nodiscard]] const Puller& player() const noexcept {
        return field_.pullers[static_cast<std::size_t>(kPlayer)];
    }
    /// The points per place each event scores.
    [[nodiscard]] const season::Points& points() const noexcept { return championship_.points(); }
    /// The championship so far, best first.
    [[nodiscard]] std::span<const season::Standing> standings() noexcept {
        return championship_.standings();
    }

private:
    // Starts the next event with `competitors`: the season's field, or with
    // the player's tractor of the day; the event's guests join them.
    bool start_with(const Venue& venue, const Field& competitors) noexcept;

    LiveSeason(const event::Rules& rules, const Variation& variation,
               const PullToPull& pull_to_pull, const Field& field, const Guests& guests,
               const Field& guest_pool, const season::Championship& championship, int events,
               std::uint64_t seed) noexcept;

    event::Rules rules_;
    Variation variation_;
    PullToPull pull_to_pull_;
    Field field_;
    Guests guests_;
    Field guest_pool_;
    season::Championship championship_;
    int events_ = 0;
    std::uint64_t seed_ = 0;
    /// Events started; the one being pulled is started_ - 1.
    int started_ = 0;
    bool scored_ = true;
    /// Each scored event's standings, for event_standings().
    std::array<std::array<event::Standing, event::kMaxPullers>, season::kMaxEvents> results_{};
    /// The lines in each scored event's standings: the field and its guests.
    std::array<int, season::kMaxEvents> result_sizes_{};
    std::optional<LiveEvent> event_;
    Wear wear_{};
    Wear lasting_{};
    std::int64_t sponsor_paid_eur_ = 0;
};

}  // namespace tp::field
