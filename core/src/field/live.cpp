#include "tp/core/field/live.hpp"

#include "tp/core/time/fixed_step_clock.hpp"
#include "tp/core/vehicle/tuning.hpp"

#include <algorithm>
#include <cmath>

namespace tp::field {

namespace {

constexpr double kDt_s =
    static_cast<double>(kSimulationStepNs) / static_cast<double>(kNanosecondsPerSecond);

}  // namespace

std::optional<LiveEvent> LiveEvent::create(const event::Rules& rules, const Venue& track_venue,
                                           const Field& field, const Variation& variation,
                                           const PullToPull& pull_to_pull,
                                           std::span<const int> running_order, int player,
                                           std::uint64_t seed, int guests,
                                           std::span<const double> wear) noexcept {
    // The track's spots where they lie today, as play_event lays them.
    const Venue venue = on_the_day(track_venue, seed);
    if (running_order.size() != static_cast<std::size_t>(field.count) || player < 0 ||
        player >= field.count - guests ||
        run::validate(field::trial_pull_rules(rules, venue, rules.full_pull_m))) {
        return std::nullopt;
    }
    const std::optional<event::Event> event =
        event::Event::create(rules, venue.sled, running_order, guests);
    if (!event) {
        return std::nullopt;
    }
    for (int i = 0; i < field.count; ++i) {
        const Puller& puller = field.pullers[static_cast<std::size_t>(i)];
        if (!pull::Model::create(
                {.tractor = puller.tractor, .sled = venue.sled, .track = venue.track})) {
            return std::nullopt;
        }
    }
    const std::optional<track::Model> track = track::Model::create(venue.track);
    if (!track) {
        return std::nullopt;
    }
    LiveEvent live{rules,        venue,  *track, field, variation,
                   pull_to_pull, *event, player, seed,  wear};
    live.settle();
    return live;
}

LiveEvent::LiveEvent(const event::Rules& rules, const Venue& venue, const track::Model& track,
                     const Field& field, const Variation& variation, const PullToPull& pull_to_pull,
                     const event::Event& event, int player, std::uint64_t seed,
                     std::span<const double> wear) noexcept
    : rules_(rules),
      venue_(venue),
      track_(track),
      field_(field),
      variation_(variation),
      pull_to_pull_(pull_to_pull),
      event_(event),
      player_(player),
      seed_(seed),
      guesses_(seed),
      pulls_(seed ^ kPullStream),
      breakages_(seed ^ kWearStream),
      trial_gear_(variation.lowest_gear) {
    geared_for_.fill(venue_.sled);
    for (int i = 0; i < field.count; ++i) {
        wear_.at(static_cast<std::size_t>(i)) = wear_of(wear, i);
    }
}

LiveEvent::Turn LiveEvent::turn() const noexcept {
    if (failed_) {
        return Turn::kFailed;
    }
    if (choosing_) {
        return Turn::kRivals;
    }
    if (event_.finished()) {
        return Turn::kFinished;
    }
    if (const std::optional<int> deciding = event_.decision_due()) {
        return *deciding == player_ ? Turn::kPlayerDecision : Turn::kRivals;
    }
    const std::optional<event::Pull> next = event_.next();
    return next && next->puller == player_ ? Turn::kPlayerPull : Turn::kRivals;
}

run::Rules LiveEvent::pull_rules() const noexcept {
    // A practice pull, with no pull of the event's due, ends at the line as
    // a competition pull does.
    const std::optional<event::Pull> next = event_.next();
    return field::pull_rules(rules_, venue_, event_.full_pull_m(),
                             next ? next->kind : event::PullKind::kCompetition);
}

int LiveEvent::gear(int puller) const noexcept {
    return puller >= 0 && puller < field_.count ? gears_[static_cast<std::size_t>(puller)] : 0;
}

std::optional<event::Pull> LiveEvent::pending_pull() const noexcept {
    return turn() == Turn::kPlayerPull ? event_.next() : std::nullopt;
}

std::int64_t LiveEvent::advance(std::int64_t max_steps) noexcept {
    std::int64_t done = 0;
    while (done < max_steps && turn() == Turn::kRivals) {
        if (!job_.has_value()) {
            start_next();
            if (failed_) {
                return done;
            }
            continue;
        }
        Job& job = *job_;
        done += step_job(job, max_steps - done);
        if (!job.state.result.has_value()) {
            continue;
        }
        const run::Result result = *job.state.result;
        job_.reset();
        if (choosing_ || regearing_) {
            note_trial(result.distance_m);
            finish_trial(result.distance_m);
        } else {
            finish_pull(result);
        }
    }
    return done;
}

void LiveEvent::start_next() noexcept {
    // The player's tractor is tried too, as play_event tries every
    // puller's: the sled operator reckons with how far it should pull. The
    // player picks their own gear; the guess drawn for them goes unused.
    if (choosing_) {
        Puller trying = field_.pullers[static_cast<std::size_t>(trial_puller_)];
        if (tuning_engine_) {
            const EngineSetting setting = kEngineSettings.at(engine_setting_);
            trying.driver.gear = day_.gear;
            trying.driver.throttle = day_.throttle;
            trying.tractor = vehicle::tuned(
                trying.tractor,
                with_engine_step(trying.tractor, engine_tuning_, setting, engine_step_));
            start_job(trying, sled::heavier(venue_.sled, kWeightsSteps),
                      field::trial_pull_rules(rules_, venue_, rules_.full_pull_m));
            return;
        }
        if (weighing_) {
            trying.driver.gear = day_.gear;
            trying.driver.throttle = day_.throttle;
            start_job(with_weights(trying, trial_weight_),
                      sled::heavier(venue_.sled, kWeightsSteps),
                      field::trial_pull_rules(rules_, venue_, rules_.full_pull_m));
            return;
        }
        trying.driver.gear = trial_gear_;
        trying.driver.throttle = kTrialThrottles.at(trial_throttle_);
        start_job(trying, venue_.sled, field::trial_pull_rules(rules_, venue_, rules_.full_pull_m));
        return;
    }
    if (event_.decision_due().has_value()) {
        settle();
        return;
    }
    const std::optional<event::Pull> next = event_.next();
    if (!next.has_value()) {
        failed_ = true;
        return;
    }
    const auto who = static_cast<std::size_t>(next->puller);
    if (next->puller == player_ && gears_again(next->kind, geared_for_.at(who), event_.sled())) {
        // The player picks their own gear; their guess is drawn and goes
        // unused, so that the rivals' draws stay play_event's.
        (void)guess_gear(field_.pullers[who], field_.pullers[who].driver.gear,
                         variation_.lowest_gear, variation_.highest_gear, guesses_);
        geared_for_.at(who) = event_.sled();
    }
    if (next->puller != player_ && gears_again(next->kind, geared_for_.at(who), event_.sled())) {
        // As play_event: a gear trial on this sled, a pull at a time.
        if (!regearing_) {
            regearing_ = true;
            regear_puller_ = next->puller;
        }
        Puller trying = field_.pullers[who];
        trying.driver.gear = trial_gear_;
        trying.driver.throttle = kTrialThrottles.at(trial_throttle_);
        start_job(trying, event_.sled(),
                  field::trial_pull_rules(rules_, venue_, event_.full_pull_m()));
        return;
    }
    ThisPull pull = on_this_pull(field_.pullers[who], event_.sled(), pull_to_pull_, pulls_);
    const run::Rules rules = pull_rules();
    // The crew walks the lane and puts the sled where it reads it best, as
    // in play_event.
    pull.puller.driver.start_y_m =
        crew_line(crew_report(track_, next->kind, event_.pulls_done(), rules,
                              crew_seed(seed_, next->puller, event_.pulls_done())),
                  pull.puller, rules);
    // The breakage's draw before the pull, as in play_event.
    const std::optional<run::Breakdown> breakdown =
        breakdown_for(pull.puller.tractor.engine, wear_.at(who), breakages_);
    if (start_job(pull.puller, pull.sled, rules, breakdown)) {
        job_pull_ = next;
        job_gear_ = pull.puller.driver.gear;
    }
}

bool LiveEvent::start_job(const Puller& puller, const sled::Params& sled, const run::Rules& rules,
                          std::optional<run::Breakdown> breakdown) noexcept {
    const std::optional<pull::Model> model =
        pull::Model::create({.tractor = puller.tractor,
                             .sled = sled,
                             .track = venue_.track,
                             .start_y_m = puller.driver.start_y_m});
    if (!model) {
        failed_ = true;
        return false;
    }
    job_.emplace(Job{.model = *model,
                     .state = run::start(*model, breakdown),
                     .plan = puller.driver,
                     .driver = {},
                     .rules = rules});
    return true;
}

// As run_pull, a slice at a time: the same steps, so the same result.
std::int64_t LiveEvent::step_job(Job& job, std::int64_t max_steps) noexcept {
    std::int64_t steps = 0;
    while (steps < max_steps && !job.state.result) {
        const double t_s = static_cast<double>(job.state.steps) * kDt_s;
        run::step(job.state, job.model, job.rules,
                  driver::input(job.plan, job.driver, t_s, job.state.pull.tractor,
                                job.model.tractor().params()),
                  kDt_s);
        ++steps;
    }
    return steps;
}

// As best_gear: on a tie the higher gear.
void LiveEvent::finish_trial(double reached_m) noexcept {
    if (tuning_engine_) {
        finish_engine(reached_m);
        return;
    }
    if (weighing_) {
        finish_weights(reached_m);
        return;
    }
    const double throttle = kTrialThrottles.at(trial_throttle_);
    if (trial_gear_ == variation_.lowest_gear && throttle == kTrialThrottles.back()) {
        lowest_m_ = reached_m;
    }
    if (reached_m >= best_m_) {
        best_m_ = reached_m;
        best_gear_ = trial_gear_;
        best_throttle_ = throttle;
    }
    if (++trial_throttle_ < kTrialThrottles.size()) {
        return;
    }
    trial_throttle_ = 0;
    ++trial_gear_;
    if (trial_gear_ > variation_.highest_gear) {
        const GearTrial day = gear_for_the_day(
            {.gear = best_gear_, .distance_m = best_m_, .throttle = best_throttle_},
            {.gear = variation_.lowest_gear, .distance_m = lowest_m_});
        if (regearing_) {
            finish_regear(day);
        } else {
            choose(day);
        }
    }
}

// As guess_gear after best_gear, for the puller being tried; then the next.
void LiveEvent::choose(const GearTrial& day) noexcept {
    const auto at = static_cast<std::size_t>(trial_puller_);
    event_.expect(trial_puller_, day.distance_m);
    if (trial_puller_ == player_) {
        player_best_gear_ = day.gear;
    }
    const int guess = guess_gear(field_.pullers[at], day.gear, variation_.lowest_gear,
                                 variation_.highest_gear, guesses_);
    field_.pullers[at].driver.gear = guess;
    field_.pullers[at].driver.throttle = day.throttle;
    gears_[at] = guess;
    // Then the weights and the engine, tried in the day's best gear
    // (weights_for_the_day, engine_for_the_day). The player sets their
    // own: their guesses are drawn without the trials, so that the rivals'
    // draws stay play_event's.
    day_ = day;
    if (trial_puller_ == player_) {
        if (sets_weights(field_.pullers[at])) {
            (void)guess_weights(field_.pullers[at], 0, guesses_);
        }
        for (const EngineSetting setting : kEngineSettings) {
            if (sets_engine(field_.pullers[at], setting)) {
                (void)guess_step(field_.pullers[at], 0, step_count(setting), guesses_);
            }
        }
        next_trial_puller();
        return;
    }
    if (sets_weights(field_.pullers[at])) {
        weighing_ = true;
        trial_weight_ = 0;
        return;
    }
    engine_tuning_ = vehicle::as_built(field_.pullers[at].tractor);
    if (!next_engine_setting(0)) {
        next_trial_puller();
    }
}

// As weights_for_the_day, a trial pull at a time.
void LiveEvent::finish_weights(double reached_m) noexcept {
    weight_m_.at(trial_weight_) = reached_m;
    if (++trial_weight_ < kWeightPositions.size()) {
        return;
    }
    weighing_ = false;
    const auto at = static_cast<std::size_t>(trial_puller_);
    const double as_built = vehicle::as_built(field_.pullers[at].tractor).ballast_position;
    field_.pullers[at] = with_weights(
        field_.pullers[at],
        guess_weights(field_.pullers[at], best_weights(weight_m_, as_built), guesses_));
    engine_tuning_ = vehicle::as_built(field_.pullers[at].tractor);
    if (!next_engine_setting(0)) {
        next_trial_puller();
    }
}

bool LiveEvent::next_engine_setting(std::size_t from) noexcept {
    const Puller& puller = field_.pullers[static_cast<std::size_t>(trial_puller_)];
    for (std::size_t i = from; i < kEngineSettings.size(); ++i) {
        if (sets_engine(puller, kEngineSettings.at(i))) {
            tuning_engine_ = true;
            engine_setting_ = i;
            engine_step_ = 0;
            return true;
        }
    }
    tuning_engine_ = false;
    return false;
}

// As engine_for_the_day, a trial pull at a time.
void LiveEvent::finish_engine(double reached_m) noexcept {
    const EngineSetting setting = kEngineSettings.at(engine_setting_);
    engine_m_.at(engine_step_) = reached_m;
    if (++engine_step_ < step_count(setting)) {
        return;
    }
    const auto at = static_cast<std::size_t>(trial_puller_);
    const vehicle::Params& tractor = field_.pullers[at].tractor;
    const std::size_t best = best_engine_step(engine_m_, tractor, setting);
    engine_tuning_ =
        with_engine_step(tractor, engine_tuning_, setting,
                         guess_step(field_.pullers[at], best, step_count(setting), guesses_));
    if (next_engine_setting(engine_setting_ + 1)) {
        return;
    }
    field_.pullers[at].tractor = vehicle::tuned(tractor, engine_tuning_);
    next_trial_puller();
}

void LiveEvent::next_trial_puller() noexcept {
    ++trial_puller_;
    trial_gear_ = variation_.lowest_gear;
    best_m_ = -1.0;
    best_gear_ = 0;
    best_throttle_ = 1.0;
    lowest_m_ = 0.0;
    if (trial_puller_ >= field_.count) {
        choosing_ = false;
        settle();
    }
}

// As play_event's gear for a pull-off: the guess on this sled's trial.
void LiveEvent::finish_regear(const GearTrial& day) noexcept {
    const auto at = static_cast<std::size_t>(regear_puller_);
    const int guess = guess_gear(field_.pullers[at], day.gear, variation_.lowest_gear,
                                 variation_.highest_gear, guesses_);
    field_.pullers[at].driver.gear = guess;
    field_.pullers[at].driver.throttle = day.throttle;
    gears_[at] = guess;
    geared_for_.at(at) = event_.sled();
    regearing_ = false;
    trial_gear_ = variation_.lowest_gear;
    trial_throttle_ = 0;
    best_m_ = -1.0;
    best_gear_ = 0;
    best_throttle_ = 1.0;
    lowest_m_ = 0.0;
}

void LiveEvent::finish_pull(const run::Result& result) noexcept {
    LogEntry* entry = next_entry();
    if (entry == nullptr || !job_pull_.has_value()) {
        failed_ = true;
        return;
    }
    entry->pull = *job_pull_;
    entry->reached_m = result.distance_m;
    entry->disqualified = result.ending == run::Ending::kOutOfBounds;
    entry->gear = job_gear_;
    const bool broke = result.breakage != engine::Breakage::kNone;
    entry->outcome = entry->disqualified ? event_.record_disqualified(broke)
                                         : event_.record(result.distance_m, broke);
    entry->full_pull_m = event_.full_pull_m();
    entry->knives = event_.sled().knives.count;
    entry->pushdown_start_m = event_.sled().pushdown_start_m;
    entry->box_mass_kg = event_.sled().box_mass_kg;
    wear_engine(job_pull_->puller, result, *entry);
    job_pull_.reset();
    settle();
}

event::Outcome LiveEvent::record_player(const run::Result& result, int gear) noexcept {
    const std::optional<event::Pull> pull = pending_pull();
    if (!pull.has_value()) {
        return {};
    }
    LogEntry* entry = next_entry();
    if (entry == nullptr) {
        return {};
    }
    // The draw a scripted puller would take, so the rivals' draws stay
    // play_event's whoever the player is.
    static_cast<void>(on_this_pull(field_.pullers[static_cast<std::size_t>(player_)], event_.sled(),
                                   pull_to_pull_, pulls_));
    // The breakage's draw player_breakdown() showed, taken now.
    static_cast<void>(
        breakdown_for(field_.pullers[static_cast<std::size_t>(player_)].tractor.engine,
                      wear_.at(static_cast<std::size_t>(player_)), breakages_));
    entry->pull = *pull;
    entry->reached_m = result.distance_m;
    entry->disqualified = result.ending == run::Ending::kOutOfBounds;
    entry->gear = gear;
    const bool broke = result.breakage != engine::Breakage::kNone;
    entry->outcome = entry->disqualified ? event_.record_disqualified(broke)
                                         : event_.record(result.distance_m, broke);
    entry->full_pull_m = event_.full_pull_m();
    entry->knives = event_.sled().knives.count;
    entry->pushdown_start_m = event_.sled().pushdown_start_m;
    entry->box_mass_kg = event_.sled().box_mass_kg;
    wear_engine(pull->puller, result, *entry);
    settle();
    return entry->outcome;
}

std::optional<run::Breakdown> LiveEvent::player_breakdown() const noexcept {
    // A copy of the stream: record_player() takes the draw.
    math::SplitMix64 draws = breakages_;
    const auto who = static_cast<std::size_t>(player_);
    return breakdown_for(field_.pullers.at(who).tractor.engine, wear_.at(who), draws);
}

void LiveEvent::wear_engine(int puller, const run::Result& result, LogEntry& entry) noexcept {
    const auto who = static_cast<std::size_t>(puller);
    const Worn worn = worn_by(field_.pullers.at(who).tractor.engine, wear_.at(who), result);
    wear_.at(who) = worn.wear_after;
    entry.wear_after = worn.wear_after;
    entry.breakage = worn.breakage;
}

int LiveEvent::defer_player() noexcept {
    const std::optional<event::Pull> pull = pending_pull();
    if (!pull.has_value() || log_size_ >= log_.size()) {
        return 0;
    }
    const int moved = event_.defer(event::kDeferPlaces);
    if (moved == 0) {
        return 0;
    }
    LogEntry* entry = next_entry();
    if (entry == nullptr) {
        return moved;
    }
    entry->pull = *pull;
    entry->moved_back = moved;
    entry->full_pull_m = event_.full_pull_m();
    entry->knives = event_.sled().knives.count;
    entry->pushdown_start_m = event_.sled().pushdown_start_m;
    entry->box_mass_kg = event_.sled().box_mass_kg;
    return moved;
}

bool LiveEvent::withdraw_player(bool hooked_on, const std::optional<run::Result>& so_far) noexcept {
    if (failed_ || choosing_ || log_size_ >= log_.size()) {
        return false;
    }
    const std::optional<event::Pull> pull = pending_pull();
    if (!event_.withdraw(player_, hooked_on)) {
        return false;
    }
    LogEntry* entry = next_entry();
    if (entry != nullptr) {
        entry->pull = pull.value_or(event::Pull{.puller = player_});
        entry->withdrew = true;
        entry->hooked_on = hooked_on;
        if (pull && so_far) {
            // The draws a recorded pull takes (record_player), so the
            // rivals' draws stay play_event's; and the pull's wear.
            const Puller& me = field_.pullers[static_cast<std::size_t>(player_)];
            static_cast<void>(on_this_pull(me, event_.sled(), pull_to_pull_, pulls_));
            static_cast<void>(breakdown_for(
                me.tractor.engine, wear_.at(static_cast<std::size_t>(player_)), breakages_));
            wear_engine(player_, *so_far, *entry);
            entry->left_mid_pull = true;
        }
        entry->full_pull_m = event_.full_pull_m();
        entry->knives = event_.sled().knives.count;
        entry->pushdown_start_m = event_.sled().pushdown_start_m;
        entry->box_mass_kg = event_.sled().box_mass_kg;
    }
    settle();
    return true;
}

LiveEvent::Left LiveEvent::leave_player(const Leaving& leaving) noexcept {
    if (turn() != Turn::kPlayerPull) {
        return Left::kNothing;
    }
    if (leaving.moved_back && defer_player() > 0) {
        // The pull is annulled; its puller had the chain on.
        return withdraw_player(true) ? Left::kWithdrawn : Left::kNothing;
    }
    if (leaving.ended) {
        record_player(*leaving.ended, leaving.gear);
        if (pulls_ahead(player_) == 0 || !withdraw_player(true)) {
            return Left::kRecorded;
        }
        return Left::kWithdrawn;
    }
    return withdraw_player(leaving.hooked_on, leaving.hooked_on ? leaving.so_far : std::nullopt)
               ? Left::kWithdrawn
               : Left::kNothing;
}

void LiveEvent::decide_player(bool keep) noexcept {
    if (turn() != Turn::kPlayerDecision) {
        return;
    }
    LogEntry* entry = next_entry();
    if (entry == nullptr) {
        return;
    }
    entry->deciding = player_;
    entry->keep = keep;
    event_.decide(keep);
    settle();
}

void LiveEvent::note_trial(double reached_m) noexcept {
    if (trial_count_ >= trials_.size()) {
        trials_complete_ = false;
        return;
    }
    trials_.at(trial_count_++) = reached_m;
}

namespace {

// What a pull can come to. An engine worn to 1 always breaks in the pull
// (engine::break_chance) and is rebuilt; the sled never goes back. Written so
// that NaN is refused too.
bool possible_distance(double reached_m) noexcept {
    return reached_m >= 0.0 && std::isfinite(reached_m);
}

bool possible_line(const LogEntry& line) noexcept {
    return possible_distance(line.reached_m) && line.wear_after >= 0.0 && line.wear_after < 1.0;
}

// The same pull or decision, whatever it came to.
bool same_line(const LogEntry& a, const LogEntry& b) noexcept {
    return a.deciding == b.deciding && a.keep == b.keep && a.moved_back == b.moved_back &&
           a.withdrew == b.withdrew && a.pull.puller == b.pull.puller &&
           a.pull.kind == b.pull.kind && a.pull.pull_off_round == b.pull.pull_off_round;
}

}  // namespace

bool LiveEvent::restore(std::span<const double> trials, std::span<const LogEntry> log) noexcept {
    if (!std::ranges::all_of(trials, possible_distance) ||
        !std::ranges::all_of(log, possible_line)) {
        return false;
    }
    if (job_.has_value() || trial_count_ != 0 || log_size_ != 0 || trials.size() > kMaxTrials ||
        log.size() > kMaxLog) {
        return false;
    }
    // As advance(), with each pull's outcome read instead of simulated.
    while (trial_count_ < trials.size() || log_size_ < log.size()) {
        if (turn() == Turn::kRivals && !job_.has_value()) {
            // Takes the draws for the next trial or pull; the scripted
            // decisions are settled after the pull they follow.
            start_next();
            if (failed_) {
                return false;
            }
            continue;
        }
        if (turn() == Turn::kRivals && (choosing_ || regearing_)) {
            if (trial_count_ >= trials.size()) {
                return false;
            }
            const double reached_m = trials[trial_count_];
            job_.reset();
            note_trial(reached_m);
            finish_trial(reached_m);
            continue;
        }
        if (log_size_ >= log.size() || !restore_line(log[log_size_])) {
            return false;
        }
    }
    // The scripted decisions after the last pull are lines of the log too.
    if (log_size_ != log.size()) {
        return false;
    }
    return std::ranges::equal(this->log(), log, same_line);
}

bool LiveEvent::restore_line(const LogEntry& saved) noexcept {
    const std::size_t at = log_size_;
    if (saved.deciding >= 0) {
        decide_player(saved.keep);
        return log_size_ > at;
    }
    if (saved.moved_back != 0) {
        return defer_player() == saved.moved_back;
    }
    // The wear is the saved one, not worked out from the stress again: only
    // whether the engine broke comes from the result.
    const run::Result result{
        .ending = saved.disqualified ? run::Ending::kOutOfBounds : run::Ending::kStopped,
        .distance_m = saved.reached_m,
        .breakage = saved.breakage};
    if (saved.withdrew) {
        if (!withdraw_player(saved.hooked_on,
                             saved.left_mid_pull ? std::optional{result} : std::nullopt)) {
            return false;
        }
        if (!saved.left_mid_pull) {
            return true;
        }
    } else if (turn() == Turn::kPlayerPull) {
        record_player(result, saved.gear);
    } else if (job_.has_value() && job_gear_ == saved.gear) {
        job_.reset();
        finish_pull(result);
    } else {
        return false;
    }
    if (log_size_ <= at) {
        return false;
    }
    LogEntry& entry = log_.at(at);
    entry.wear_after = saved.wear_after;
    wear_.at(static_cast<std::size_t>(entry.pull.puller)) = saved.wear_after;
    return true;
}

void LiveEvent::settle() noexcept {
    while (!failed_ && !choosing_ && !event_.finished()) {
        const std::optional<int> deciding = event_.decision_due();
        if (!deciding || *deciding == player_) {
            return;
        }
        LogEntry* entry = next_entry();
        if (entry == nullptr) {
            return;
        }
        entry->deciding = *deciding;
        entry->keep = event_.suggested_keep();
        event_.decide(entry->keep);
    }
}

LogEntry* LiveEvent::next_entry() noexcept {
    if (log_size_ >= kMaxLog) {
        failed_ = true;
        return nullptr;
    }
    LogEntry& entry = log_[log_size_++];
    entry = LogEntry{};
    return &entry;
}

crew::Report LiveEvent::player_crew_report() const noexcept {
    const std::optional<event::Pull> pull = pending_pull();
    const event::PullKind kind = pull ? pull->kind : event::PullKind::kCompetition;
    return crew_report(track_, kind, event_.pulls_done(), pull_rules(),
                       crew_seed(seed_, player_, event_.pulls_done()));
}

}  // namespace tp::field
