#include "tp/core/field/play.hpp"

#include "tp/core/hash/fnv1a.hpp"
#include "tp/core/math/random.hpp"

namespace tp::field {

run::Rules trial_pull_rules(const event::Rules& rules, const Venue& venue,
                            double full_pull_m) noexcept {
    return {.track_length_m = rules.max_distance_m,
            .max_duration_s = venue.max_duration_s,
            .lane_width_m = venue.lane_width_m,
            .full_pull_line_m = full_pull_m};
}

run::Rules pull_rules(const event::Rules& rules, const Venue& venue, double full_pull_m,
                      event::PullKind kind) noexcept {
    run::Rules out = trial_pull_rules(rules, venue, full_pull_m);
    if (kind == event::PullKind::kCompetition || kind == event::PullKind::kRepull) {
        out.track_length_m = full_pull_m;
    }
    return out;
}

std::uint64_t log_hash(std::span<const LogEntry> log) noexcept {
    // Integers as their 64-bit two's complement, so -1 hashes the same
    // everywhere.
    const auto add_int = [](hash::Fnv1a& hash, std::int64_t value) {
        hash.add(static_cast<std::uint64_t>(value));
    };
    hash::Fnv1a hash;
    for (const LogEntry& entry : log) {
        add_int(hash, entry.pull.puller);
        add_int(hash, static_cast<std::int64_t>(entry.pull.kind));
        add_int(hash, entry.pull.pull_off_round);
        hash.add(entry.reached_m);
        hash.add(entry.disqualified);
        add_int(hash, static_cast<std::int64_t>(entry.outcome.change));
        add_int(hash, entry.outcome.steps);
        add_int(hash, entry.gear);
        hash.add(entry.full_pull_m);
        add_int(hash, entry.knives);
        hash.add(entry.pushdown_start_m);
        add_int(hash, entry.deciding);
        hash.add(entry.keep);
        // Only the player moves back, never a scripted puller: an event
        // without it hashes as it always has.
        if (entry.moved_back != 0) {
            add_int(hash, entry.moved_back);
        }
        // Only the player withdraws, as only they move back.
        if (entry.withdrew) {
            hash.add(entry.withdrew);
        }
        // Only an engine with a durability wears or breaks: an event of
        // engines without one hashes as it always has.
        if (entry.wear_after != 0.0 || entry.breakage != engine::Breakage::kNone) {
            hash.add(entry.wear_after);
            add_int(hash, static_cast<std::int64_t>(entry.breakage));
        }
    }
    return hash.value();
}

Venue on_the_day(const Venue& venue, std::uint64_t seed) noexcept {
    Venue out = venue;
    out.track = track::reseeded(venue.track, seed);
    return out;
}

namespace {

// `trying`'s tractor with the weights and then the engine set for the day
// (weights_for_the_day, engine_for_the_day); nothing if a trial is refused.
std::optional<vehicle::Params> set_for_the_day(const Puller& trying, const Venue& venue,
                                               const run::Rules& rules,
                                               math::SplitMix64& guesses) noexcept {
    const std::optional<Puller> weighed =
        weights_for_the_day(trying, venue.sled, venue.track, rules, guesses);
    if (!weighed) {
        return std::nullopt;
    }
    const std::optional<Puller> tuned =
        engine_for_the_day(*weighed, venue.sled, venue.track, rules, guesses);
    if (!tuned) {
        return std::nullopt;
    }
    return tuned->tractor;
}

}  // namespace

std::optional<PlayedEvent> play_event(const event::Rules& rules, const Venue& track_venue,
                                      const Field& field, const Variation& variation,
                                      const PullToPull& pull_to_pull,
                                      std::span<const int> running_order, std::uint64_t seed,
                                      int guests, std::span<const double> wear) noexcept {
    // The track's hard and weak spots, where they lie today.
    const Venue venue = on_the_day(track_venue, seed);
    if (running_order.size() != static_cast<std::size_t>(field.count)) {
        return std::nullopt;
    }
    std::optional<event::Event> event =
        event::Event::create(rules, venue.sled, running_order, guests);
    if (!event) {
        return std::nullopt;
    }
    PlayedEvent played{.event = *event, .log = {}, .log_size = 0, .gears = {}, .wear = {}};
    for (int i = 0; i < field.count; ++i) {
        played.wear.at(static_cast<std::size_t>(i)) = wear_of(wear, i);
    }

    // Every driver reads the track and picks a gear for the day.
    math::SplitMix64 guesses{seed};
    Field today = field;
    for (int i = 0; i < field.count; ++i) {
        Puller& puller = today.pullers[static_cast<std::size_t>(i)];
        const std::optional<GearTrial> best = best_gear_trial(
            puller, venue.sled, venue.track, variation.lowest_gear, variation.highest_gear,
            trial_pull_rules(rules, venue, rules.full_pull_m));
        if (!best) {
            return std::nullopt;
        }
        // The sled operator reckons with how far each tractor should pull.
        played.event.expect(i, best->distance_m);
        puller.driver.gear =
            guess_gear(puller, best->gear, variation.lowest_gear, variation.highest_gear, guesses);
        puller.driver.throttle = best->throttle;
        played.gears[static_cast<std::size_t>(i)] = puller.driver.gear;
        // Then the weights and the engine, tried in the best gear.
        Puller trying = puller;
        trying.driver.gear = best->gear;
        const std::optional<vehicle::Params> set = set_for_the_day(
            trying, venue, trial_pull_rules(rules, venue, rules.full_pull_m), guesses);
        if (!set) {
            return std::nullopt;
        }
        puller.tractor = *set;
    }

    // The sled each driver last picked their gear for.
    std::array<sled::Params, event::kMaxPullers> geared_for{};
    geared_for.fill(venue.sled);
    math::SplitMix64 pulls{seed ^ kPullStream};
    math::SplitMix64 breakages{seed ^ kWearStream};
    // The track the crews walk.
    const std::optional<track::Model> walked = track::Model::create(venue.track);
    if (!walked) {
        return std::nullopt;
    }
    const track::Model& track = *walked;
    event::Event& ev = played.event;
    while (!ev.finished() && played.log_size < kMaxLog) {
        LogEntry& entry = played.log[played.log_size++];
        if (const std::optional<int> deciding = ev.decision_due()) {
            entry.deciding = *deciding;
            entry.keep = ev.suggested_keep();
            ev.decide(entry.keep);
            continue;
        }
        const std::optional<event::Pull> pull = ev.next();
        if (!pull) {
            return std::nullopt;
        }
        const auto who = static_cast<std::size_t>(pull->puller);
        if (gears_again(pull->kind, geared_for.at(who), ev.sled())) {
            const std::optional<GearTrial> best = best_gear_trial(
                today.pullers[who], ev.sled(), venue.track, variation.lowest_gear,
                variation.highest_gear, trial_pull_rules(rules, venue, ev.full_pull_m()));
            if (!best) {
                return std::nullopt;
            }
            today.pullers[who].driver.gear =
                guess_gear(today.pullers[who], best->gear, variation.lowest_gear,
                           variation.highest_gear, guesses);
            today.pullers[who].driver.throttle = best->throttle;
            geared_for.at(who) = ev.sled();
        }
        ThisPull this_pull = on_this_pull(today.pullers[who], ev.sled(), pull_to_pull, pulls);
        const run::Rules this_rules = pull_rules(rules, venue, ev.full_pull_m(), pull->kind);
        // The crew walks the lane and puts the sled where it reads it best.
        this_pull.puller.driver.start_y_m =
            crew_line(crew_report(track, pull->kind, ev.pulls_done(), this_rules,
                                  crew_seed(seed, pull->puller, ev.pulls_done())),
                      this_pull.puller, this_rules);
        const Puller& puller = this_pull.puller;
        // The breakage's draw before the pull, in the order pulled.
        const std::optional<run::Breakdown> breakdown =
            breakdown_for(puller.tractor.engine, played.wear.at(who), breakages);
        const std::optional<run::Result> result =
            run_pull(puller, this_pull.sled, venue.track, this_rules, breakdown);
        if (!result) {
            return std::nullopt;
        }
        entry.pull = *pull;
        entry.reached_m = result->distance_m;
        entry.disqualified = result->ending == run::Ending::kOutOfBounds;
        entry.gear = puller.driver.gear;
        const bool broke = result->breakage != engine::Breakage::kNone;
        entry.outcome = entry.disqualified ? ev.record_disqualified(broke)
                                           : ev.record(result->distance_m, broke);
        entry.full_pull_m = ev.full_pull_m();
        entry.knives = ev.sled().knives.count;
        entry.pushdown_start_m = ev.sled().pushdown_start_m;
        entry.box_mass_kg = ev.sled().box_mass_kg;
        const Worn worn = worn_by(puller.tractor.engine, played.wear.at(who), *result);
        played.wear.at(who) = worn.wear_after;
        entry.wear_after = worn.wear_after;
        entry.breakage = worn.breakage;
    }
    if (!ev.finished()) {
        return std::nullopt;
    }
    return played;
}

}  // namespace tp::field
