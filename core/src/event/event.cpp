#include "tp/core/event/event.hpp"

#include "tp/core/math/random.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace tp::event {

namespace {

// How quickly the operator's step estimate follows what they see, and the
// range they keep it in, as shares of the rule of thumb.
constexpr double kLearningRate = 0.5;
constexpr double kLowestStepShare = 0.25;
constexpr double kHighestStepShare = 6.0;
// Test pulls in a row the operator puts down to tractor trouble before
// taking the next as the sled's measure.
constexpr int kMaxTroublesInARow = 1;
// After a change, a short test pull changes the sled again only when it
// misses by more than this share of a step.
constexpr double kRetestMarginSteps = 0.5;

// A lighter step's share of the weight box, once the knives and the
// push-down have nothing more to give.
constexpr double kBoxShareALighterStep = 0.1;

// A lighter step: a pull-off step's knives out, and the push-down a step's
// worth later. Knives alone barely lengthen a pull; with the push-down each
// step is worth about what the operator reckons a step is. Once the knives
// are out and the push-down is past `end_m` (where every pull stops), those
// change nothing: the step takes weight out of the box instead, as an
// operator does for a field the sled is far too heavy for. So does a field
// expected to stop at `field_stops_m`, short of where the push-down starts:
// it never reaches the push-down, so moving it later gains nothing, and on
// a heavy, wet track the start is what stops them. The weight stays out
// for the rest of the event: the pull-offs' heavier steps add knives and
// move the push-down (the sled's pull_off_step), as at any event.
sled::Params lighter(const sled::Params& sled, int steps, double step_m, double end_m,
                     double field_stops_m) noexcept {
    const sled::Adjustment& step = sled.pull_off_step;
    sled::Params out = sled;
    for (int i = 0; i < steps; ++i) {
        const bool knives_left = step.knives > 0 && out.knives.count > 0;
        // A push-down at the box's end moves a gear at a time: none past
        // the last gear.
        const bool pushdown_moves =
            sled::with_pushdown_at(out, out.pushdown_start_m + step_m).pushdown_start_m >
            out.pushdown_start_m;
        const bool pushdown_in_play =
            pushdown_moves && out.pushdown_start_m < end_m && field_stops_m >= out.pushdown_start_m;
        if (knives_left || pushdown_in_play) {
            // The push-down moves only where the field gets to it.
            out = sled::adjusted(
                out, {.knives = step.knives, .pushdown_earlier_m = pushdown_in_play ? step_m : 0.0},
                -1);
        } else {
            // Through adjusted(), as every change to the sled: the box
            // kept within its limits.
            out = sled::adjusted(out, {.box_mass_kg = out.box_mass_kg * kBoxShareALighterStep}, -1);
        }
    }
    return out;
}

// Whether two settings of a sled pull alike to `end_m`: the same box,
// knives and push-down, a push-down past `end_m` as none.
bool pulls_alike(const sled::Params& a, const sled::Params& b, double end_m) noexcept {
    const double a_pushdown_m = std::min(a.pushdown_start_m, end_m);
    const double b_pushdown_m = std::min(b.pushdown_start_m, end_m);
    return a.box_mass_kg == b.box_mass_kg && a.knives.count == b.knives.count &&
           a.knives.depth_m == b.knives.depth_m && a_pushdown_m == b_pushdown_m;
}

// Guests (the field's last `guests` pullers) pull after every competitor.
bool guests_last(std::span<const int> order, int guests) noexcept {
    const auto competitors = static_cast<int>(order.size()) - guests;
    return std::ranges::all_of(order.subspan(static_cast<std::size_t>(competitors)),
                               [&](int puller) { return puller >= competitors; });
}

bool running_order_valid(std::span<const int> order) noexcept {
    if (order.empty() || order.size() > static_cast<std::size_t>(kMaxPullers)) {
        return false;
    }
    std::array<bool, kMaxPullers> seen{};
    const auto count = static_cast<int>(order.size());
    for (const int puller : order) {
        if (puller < 0 || puller >= count || seen[static_cast<std::size_t>(puller)]) {
            return false;
        }
        seen[static_cast<std::size_t>(puller)] = true;
    }
    return true;
}

}  // namespace

std::optional<ParamError> validate(const Rules& rules) noexcept {
    const std::array distances = {rules.full_pull_m,          rules.max_distance_m,
                                  rules.pull_off_full_pull_m, rules.qualifying_below_line_m,
                                  rules.sled_target_m,        rules.step_m};
    if (!std::ranges::all_of(distances, [](double v) { return std::isfinite(v); })) {
        return ParamError::kNotFinite;
    }
    if (rules.qualifying_below_line_m <= 0.0 ||
        rules.qualifying_below_line_m >= rules.full_pull_m || rules.sled_target_m <= 0.0 ||
        rules.sled_target_m > rules.full_pull_m || rules.full_pull_m > rules.pull_off_full_pull_m ||
        rules.pull_off_full_pull_m > rules.max_distance_m) {
        return ParamError::kDistancesOutOfOrder;
    }
    if (rules.extended_line_count < 0 || rules.extended_line_count > kMaxExtendedLines) {
        return ParamError::kDistancesOutOfOrder;
    }
    // Each line further out than the one before, the last no further than
    // a pull may go.
    double before_m = rules.full_pull_m;
    for (int i = 0; i < rules.extended_line_count; ++i) {
        const double line_m = rules.extended_lines_m[static_cast<std::size_t>(i)];
        if (!std::isfinite(line_m)) {
            return ParamError::kNotFinite;
        }
        if (line_m <= before_m || line_m > rules.max_distance_m) {
            return ParamError::kDistancesOutOfOrder;
        }
        before_m = line_m;
    }
    if (rules.pull_off_places < 1 || rules.pull_off_places > kMaxPullers) {
        return ParamError::kPlacesOutOfRange;
    }
    if (rules.decide_after_pulls < 0 || rules.repull_after_pulls <= rules.decide_after_pulls) {
        return ParamError::kTurnsOutOfOrder;
    }
    if (rules.step_m <= 0.0) {
        return ParamError::kStepNotPositive;
    }
    if (rules.max_steps_per_change < 1) {
        return ParamError::kMaxStepsNotPositive;
    }
    const double strong = rules.strong_full_pull_from.value_or(0.0);
    const double trouble = rules.trouble_share.value_or(0.0);
    if (!std::isfinite(strong) || !std::isfinite(trouble) || strong < 0.0 || strong > 1.0 ||
        trouble < 0.0 || trouble >= 1.0) {
        return ParamError::kOperatorJudgementOutOfRange;
    }
    return std::nullopt;
}

std::optional<Event> Event::create(const Rules& rules, const sled::Params& class_sled,
                                   std::span<const int> running_order, int guests) noexcept {
    if (validate(rules) || sled::validate(class_sled) || !running_order_valid(running_order) ||
        guests < 0 || std::cmp_greater_equal(guests, running_order.size()) ||
        !guests_last(running_order, guests)) {
        return std::nullopt;
    }
    return Event{rules, class_sled, running_order, guests};
}

Event::Event(const Rules& rules, const sled::Params& class_sled, std::span<const int> running_order,
             int guests) noexcept
    : rules_(rules),
      sled_(class_sled),
      line_m_(rules.full_pull_m),
      count_(static_cast<int>(running_order.size())),
      guests_(guests) {
    for (std::size_t i = 0; i < running_order.size(); ++i) {
        order_[i] = running_order[i];
        queue_[i] = {.puller = running_order[i],
                     .kind = i == 0 ? PullKind::kTest : PullKind::kCompetition,
                     .pull_off_round = 0};
    }
    queue_size_ = running_order.size();
    step_estimate_m_ = rules.step_m;
}

void Event::expect(int puller, double expected_m) noexcept {
    if (puller >= 0 && puller < count_ && std::isfinite(expected_m) && expected_m > 0.0) {
        expected_m_[static_cast<std::size_t>(puller)] = expected_m;
    }
}

double Event::strength(int puller) const noexcept {
    constexpr double kMiddle = 0.5;
    const double mine = expected_m_[static_cast<std::size_t>(puller)];
    if (mine <= 0.0) {
        return kMiddle;
    }
    int known = 0;
    int below = 0;
    for (int i = 0; i < count_; ++i) {
        const double theirs = expected_m_[static_cast<std::size_t>(i)];
        if (theirs > 0.0) {
            ++known;
            below += theirs < mine ? 1 : 0;
        }
    }
    return known < 2 ? kMiddle : static_cast<double>(below) / static_cast<double>(known - 1);
}

double Event::gap_to_average_m(int puller) const noexcept {
    const double mine = expected_m_[static_cast<std::size_t>(puller)];
    if (mine <= 0.0) {
        return 0.0;
    }
    double sum_m = 0.0;
    int known = 0;
    for (int i = 0; i < count_; ++i) {
        const double theirs = expected_m_[static_cast<std::size_t>(i)];
        if (theirs > 0.0) {
            sum_m += theirs;
            ++known;
        }
    }
    // `mine` is known, so `known` is at least 1.
    return sum_m / static_cast<double>(known) - mine;
}

int Event::pulls_ahead(int puller) const noexcept {
    if (puller < 0 || puller >= count_) {
        return 0;
    }
    int ahead = 0;
    for (std::size_t i = head_; i < queue_size_; ++i) {
        ahead += queue_[i].puller == puller ? 1 : 0;
    }
    if (pending_decision_ == puller) {
        ++ahead;
    }
    const Entry& entry = entries_[static_cast<std::size_t>(puller)];
    if (entry.broken || entry.withdrawn) {
        return ahead;
    }
    if (pull_off_round_ > 0) {
        const bool to_pull = ahead > 0;
        const bool at_the_line = entry.pull_off_rounds == pull_off_round_ &&
                                 entry.pull_off_reached_m >= pull_off_line_m();
        const bool rounds_left = pull_off_round_ < kMaxPullOffRounds;
        return ahead + ((to_pull || at_the_line) && rounds_left && !finished() ? 1 : 0);
    }
    const bool may_qualify =
        !entry.pulled ||
        (!entry.disqualified && entry.reached_m >= line_m_ - rules_.qualifying_below_line_m);
    if (pull_off_round_ == 0 && !finished() && may_qualify) {
        ++ahead;
    }
    return ahead;
}

std::optional<Pull> Event::next() const noexcept {
    if (pending_decision_ || head_ >= queue_size_) {
        return std::nullopt;
    }
    return queue_[head_];
}

double Event::official(double reached_m) const noexcept {
    return std::min(reached_m, line_m_);
}

double Event::official_pull_off(double reached_m) const noexcept {
    return std::min(reached_m, pull_off_line_m());
}

void Event::insert(std::size_t position, const Pull& pull) noexcept {
    const std::size_t at = std::clamp(position, head_, queue_size_);
    if (queue_size_ >= kMaxQueue) {
        return;
    }
    for (std::size_t i = queue_size_; i > at; --i) {
        queue_[i] = queue_[i - 1];
    }
    queue_[at] = pull;
    ++queue_size_;
}

void Event::schedule_repull(int puller) noexcept {
    // In the main round queue index i is pull number i + 1: the re-pull
    // follows the pull `repull_after_pulls` after the test pull.
    const Entry& entry = entries_[static_cast<std::size_t>(puller)];
    const int pull_number = entry.test_pull_number + rules_.repull_after_pulls;
    insert(static_cast<std::size_t>(pull_number),
           {.puller = puller, .kind = PullKind::kRepull, .pull_off_round = 0});
}

std::optional<double> Event::line_for(double average_m) const noexcept {
    // The line the average would stop as far short of as the target is of
    // the full-pull line: the nearest of the lines to that. A field whose
    // average gets to the furthest line would full-pull every one.
    const double wanted_m = average_m + (rules_.full_pull_m - rules_.sled_target_m);
    double nearest_m = rules_.full_pull_m;
    double furthest_m = rules_.full_pull_m;
    for (std::size_t i = 0; i < static_cast<std::size_t>(rules_.extended_line_count); ++i) {
        const double line_m = rules_.extended_lines_m[i];
        if (std::abs(line_m - wanted_m) < std::abs(nearest_m - wanted_m)) {
            nearest_m = line_m;
        }
        furthest_m = line_m;
    }
    if (average_m >= furthest_m) {
        return std::nullopt;
    }
    return nearest_m;
}

int Event::steps_for(double distance_m) const noexcept {
    const int steps = static_cast<int>(std::ceil(distance_m / step_estimate_m_));
    return std::clamp(steps, 1, rules_.max_steps_per_change);
}

void Event::learn(double reached_m) noexcept {
    if (last_change_steps_ == 0) {
        return;
    }
    // Heavier should shorten the pull, lighter lengthen it; a test puller
    // who goes the other way is simply stronger or weaker, and says little.
    const double gained_m =
        last_change_steps_ > 0 ? last_test_m_ - reached_m : reached_m - last_test_m_;
    const double per_step_m = gained_m / std::abs(last_change_steps_);
    last_change_steps_ = 0;
    if (per_step_m <= 0.0) {
        return;
    }
    const double seen_m =
        std::clamp(per_step_m, kLowestStepShare * rules_.step_m, kHighestStepShare * rules_.step_m);
    // A pull stopped at the maximum distance shows only "at least this".
    const bool capped = std::max(last_test_m_, reached_m) >= rules_.max_distance_m;
    const double blended = step_estimate_m_ + kLearningRate * (seen_m - step_estimate_m_);
    step_estimate_m_ = capped ? std::max(step_estimate_m_, blended) : blended;
}

Outcome Event::judge_test(int puller, double reached_m) noexcept {
    Entry& entry = entries_[static_cast<std::size_t>(puller)];
    entry.may_keep = true;
    Outcome outcome;
    // Far short of what this tractor was expected to pull (on the sled as
    // it is now: each step heavier is worth a step less): trouble with the
    // tractor, not a sled too heavy. The next puller tests the sled. Not
    // twice in a row: two tractors far short in turn say the sled is too
    // heavy for the day (the track wetter than the gear trials told), and
    // the operator judges it by this test pull.
    const double expected_m = expected_m_[static_cast<std::size_t>(puller)];
    if (rules_.trouble_share && expected_m > 0.0 && troubles_in_a_row_ < kMaxTroublesInARow &&
        reached_m < *rules_.trouble_share *
                        (expected_m - static_cast<double>(net_steps_) * step_estimate_m_)) {
        ++troubles_in_a_row_;
        outcome.change = SledChange::kTroubleSuspected;
        retest_next();
        return outcome;
    }
    troubles_in_a_row_ = 0;
    learn(reached_m);
    // After a change a short test pull changes the sled again only if it
    // misses by more than half a step, where another step would come closer:
    // the first change is usually enough. A full pull is a full pull.
    const double margin_m = changes_ > 0 ? kRetestMarginSteps * step_estimate_m_ : 0.0;
    // What the field's average tractor would reach on this sled: a weak
    // tractor's short test pull may still leave the sled right for the
    // field. The average, not the strongest: one tractor far stronger than
    // the rest (a player who built theirs up) would otherwise have the sled
    // set for it alone, too heavy for everyone else.
    const double average_m = reached_m + gap_to_average_m(puller);
    // The line goes where the field's average would stop as far short of
    // it as the target is of the full-pull line, so that the best few, the
    // field's pulls varying from pull to pull, reach it: a test pull just
    // short of 100 m by a tractor below the average moves it, and one past
    // it by a tractor well above the average leaves it where it is, however
    // far the test pull itself went. Only where even the furthest line is
    // too near does the sled go heavier.
    const bool standard_line = line_m_ == rules_.full_pull_m;
    std::optional<double> moved_to_m;
    if (standard_line) {
        moved_to_m = line_for(average_m);
        if (moved_to_m && *moved_to_m > line_m_) {
            line_m_ = *moved_to_m;
            outcome.change = SledChange::kLineExtended;
            return outcome;
        }
        if (moved_to_m && reached_m >= line_m_) {
            return outcome;
        }
    }
    if (reached_m >= line_m_ || (standard_line && !moved_to_m)) {
        if (rules_.strong_full_pull_from && strength(puller) >= *rules_.strong_full_pull_from &&
            average_m < line_m_) {
            // One of the strongest pulled it the whole way, the field's
            // average would not: as meant. If even the average would get
            // there, the sled is too light for the class.
            return outcome;
        }
        // Too easy: heavier, so that the average stops at the target, or
        // where too far for every line, as far short of the furthest as
        // the target is of the full-pull line.
        const double furthest_m =
            rules_.extended_line_count > 0
                ? rules_.extended_lines_m[static_cast<std::size_t>(rules_.extended_line_count - 1)]
                : rules_.full_pull_m;
        const double target_m = standard_line && !moved_to_m
                                    ? rules_.sled_target_m + (furthest_m - rules_.full_pull_m)
                                    : rules_.sled_target_m;
        outcome = {.change = SledChange::kHeavier, .steps = steps_for(average_m - target_m)};
        sled_ = sled::heavier(sled_, outcome.steps);
        entry.may_keep = false;
        schedule_repull(puller);
    } else if (average_m < rules_.sled_target_m - margin_m) {
        outcome = {.change = SledChange::kLighter,
                   .steps = steps_for(rules_.sled_target_m - average_m)};
        sled_ = lighter(sled_, outcome.steps, rules_.step_m, rules_.max_distance_m, average_m);
    } else {
        return outcome;
    }
    last_test_m_ = reached_m;
    last_change_steps_ = outcome.change == SledChange::kHeavier ? outcome.steps : -outcome.steps;
    net_steps_ += last_change_steps_;
    ++changes_;
    retest_next();
    return outcome;
}

bool Event::may_defer() const noexcept {
    const std::optional<Pull> pull = next();
    // Not the last to pull: there is nowhere later to go.
    return pull && pull->kind != PullKind::kPullOff && head_ + 1 < queue_size_ &&
           !entries_[static_cast<std::size_t>(pull->puller)].deferred;
}

int Event::defer(int places) noexcept {
    const std::optional<Pull> pull = next();
    if (!may_defer() || !pull || places <= 0) {
        return 0;
    }
    entries_[static_cast<std::size_t>(pull->puller)].deferred = true;
    // queue_size_ - 1 is safe: next() named a pull, so the queue has one.
    const std::size_t to = std::min(head_ + static_cast<std::size_t>(places), queue_size_ - 1);
    for (std::size_t i = head_; i < to; ++i) {
        queue_[i] = queue_[i + 1];
    }
    queue_[to] = *pull;
    if (pull->kind == PullKind::kTest && to > head_) {
        queue_[to].kind = PullKind::kCompetition;
        retest_next();
    }
    return static_cast<int>(to - head_);
}

bool Event::withdraw(int puller, bool hooked_on) noexcept {
    if (puller < 0 || puller >= count_ || finished()) {
        return false;
    }
    Entry& entry = entries_[static_cast<std::size_t>(puller)];
    if (entry.withdrawn) {
        return false;
    }
    const bool started_here = hooked_on || started(puller);
    const bool test_left = head_ < queue_size_ && queue_[head_].puller == puller &&
                           queue_[head_].kind == PullKind::kTest;
    // Only pulls still to come go: the main round's queue index stays its
    // pull number less one (schedule_repull), as the pulls done stay put.
    std::size_t kept = head_;
    for (std::size_t i = head_; i < queue_size_; ++i) {
        if (queue_[i].puller != puller) {
            queue_[kept++] = queue_[i];
        }
    }
    queue_size_ = kept;
    entry.withdrawn = true;
    entry.did_not_start = !started_here;
    entry.may_keep = false;
    if (pending_decision_ == puller) {
        pending_decision_.reset();
    }
    if (pull_off_round_ == 0 && !entry.pulled) {
        // In the standings at 0 m, behind every pull (ranks_ahead), and
        // never in the pull-off (pull_off_field). A counting pull already
        // recorded keeps its distance and its disqualification.
        entry.pulled = true;
        entry.reached_m = 0.0;
        entry.disqualified = false;
    }
    if (test_left) {
        retest_next();
    }
    advance();
    return true;
}

bool Event::started(int puller) const noexcept {
    if (puller < 0 || puller >= count_) {
        return false;
    }
    const Entry& entry = entries_[static_cast<std::size_t>(puller)];
    return entry.pulled || entry.tested || entry.test_pull_number > 0 || entry.deferred ||
           entry.pull_off_rounds > 0;
}

void Event::retest_next() noexcept {
    if (head_ < queue_size_ && queue_[head_].kind == PullKind::kCompetition) {
        queue_[head_].kind = PullKind::kTest;
    }
}

Outcome Event::record(double reached_m, bool engine_broke) noexcept {
    return record_pull(reached_m, false, engine_broke);
}

Outcome Event::record_disqualified(bool engine_broke) noexcept {
    return record_pull(0.0, true, engine_broke);
}

Outcome Event::record_pull(double reached_m, bool disqualified, bool engine_broke) noexcept {
    const std::optional<Pull> pull = next();
    if (!pull) {
        return {};
    }
    const double reached = std::clamp(reached_m, 0.0, rules_.max_distance_m);
    Entry& entry = entries_[static_cast<std::size_t>(pull->puller)];
    ++head_;
    ++completed_;
    Outcome outcome;
    entry.broken = entry.broken || engine_broke;
    switch (pull->kind) {
        case PullKind::kTest:
            if (engine_broke) {
                // Broken, the test pull counts as it is: no re-pull, and
                // it says nothing about the sled; the next puller tests.
                entry.test_pull_number = completed_;
                entry.pulled = true;
                entry.reached_m = reached;
                entry.disqualified = disqualified;
                retest_next();
                break;
            }
            if (disqualified) {
                // Out of bounds, the test pull says nothing about the sled
                // and does not count: the next puller tests, and this one
                // pulls again where a re-pull goes.
                entry.test_pull_number = completed_;
                schedule_repull(pull->puller);
                retest_next();
                break;
            }
            entry.tested = true;
            entry.test_reached_m = reached;
            entry.test_pull_number = completed_;
            outcome = judge_test(pull->puller, reached);
            break;
        case PullKind::kCompetition:
        case PullKind::kRepull:
            entry.pulled = true;
            entry.reached_m = reached;
            entry.disqualified = disqualified;
            break;
        case PullKind::kPullOff:
            entry.pull_off_rounds = pull->pull_off_round;
            entry.pull_off_reached_m = reached;
            entry.pull_off_history_m[static_cast<std::size_t>(pull->pull_off_round - 1)] = reached;
            break;
    }
    advance();
    return outcome;
}

void Event::advance() noexcept {
    if (pull_off_round_ == 0) {
        // The earliest test puller whose decision is due: after their turns,
        // or at the end of the round at the latest.
        const bool round_over = head_ >= queue_size_;
        int due = -1;
        for (int i = 0; i < count_; ++i) {
            const Entry& e = entries_[static_cast<std::size_t>(i)];
            const bool turn = e.test_pull_number + rules_.decide_after_pulls <= completed_;
            if (e.may_keep && (turn || round_over) &&
                (due < 0 ||
                 e.test_pull_number < entries_[static_cast<std::size_t>(due)].test_pull_number)) {
                due = i;
            }
        }
        if (due >= 0) {
            pending_decision_ = due;
            return;
        }
    }
    if (head_ < queue_size_) {
        return;
    }
    start_pull_off();
}

std::optional<int> Event::decision_due() const noexcept {
    return pending_decision_;
}

bool Event::suggested_keep() const noexcept {
    if (!pending_decision_) {
        return false;
    }
    const Entry& entry = entries_[static_cast<std::size_t>(*pending_decision_)];
    if (entry.test_reached_m >= line_m_) {
        return true;
    }
    // Everyone else's pulls since count, test pulls too: they show what the
    // sled allows.
    double best_m = 0.0;
    for (int i = 0; i < count_; ++i) {
        const Entry& other = entries_[static_cast<std::size_t>(i)];
        if (i == *pending_decision_) {
            continue;
        }
        if (other.pulled) {
            best_m = std::max(best_m, other.reached_m);
        }
        if (other.tested) {
            best_m = std::max(best_m, other.test_reached_m);
        }
    }
    return entry.test_reached_m >= best_m;
}

void Event::decide(bool keep) noexcept {
    if (!pending_decision_) {
        return;
    }
    const int puller = *pending_decision_;
    Entry& entry = entries_[static_cast<std::size_t>(puller)];
    entry.may_keep = false;
    pending_decision_.reset();
    if (keep) {
        entry.pulled = true;
        entry.reached_m = entry.test_reached_m;
        entry.disqualified = false;
    } else {
        schedule_repull(puller);
    }
    advance();
}

std::optional<int> Event::best_short_of_the_line(
    const std::array<bool, kMaxPullers>& in) const noexcept {
    std::optional<int> best;
    for (int i = 0; i < count_ - guests_; ++i) {
        const Entry& e = entries_[static_cast<std::size_t>(i)];
        const bool qualifies = !in[static_cast<std::size_t>(i)] && e.pulled && !e.disqualified &&
                               !e.withdrawn &&
                               e.reached_m >= line_m_ - rules_.qualifying_below_line_m;
        if (qualifies &&
            (!best || e.reached_m > entries_[static_cast<std::size_t>(*best)].reached_m)) {
            best = i;
        }
    }
    return best;
}

int Event::guests_in_the_pull_off(std::array<bool, kMaxPullers>& in) const noexcept {
    // The competitors in, and the weakest run among them that is not a full
    // pull (a full pull is in whatever the places).
    int competitors = 0;
    std::optional<double> last_in_m;
    for (int i = 0; i < count_ - guests_; ++i) {
        const Entry& e = entries_[static_cast<std::size_t>(i)];
        if (!in[static_cast<std::size_t>(i)]) {
            continue;
        }
        ++competitors;
        if (e.reached_m < line_m_) {
            last_in_m = last_in_m ? std::min(*last_in_m, e.reached_m) : e.reached_m;
        }
    }
    int joined = 0;
    for (int i = count_ - guests_; i < count_; ++i) {
        const Entry& e = entries_[static_cast<std::size_t>(i)];
        if (!e.pulled || e.disqualified) {
            continue;
        }
        // Among the competitors alone: a full pull is in; so is a
        // qualifying run while places were left, or one further than the
        // last run that filled them.
        const bool qualifying = e.reached_m >= line_m_ - rules_.qualifying_below_line_m;
        const bool places_left = competitors < rules_.pull_off_places;
        if (e.reached_m >= line_m_ ||
            (qualifying && (places_left || (last_in_m && e.reached_m > *last_in_m)))) {
            in[static_cast<std::size_t>(i)] = true;
            ++joined;
        }
    }
    return joined;
}

int Event::pull_off_field(std::array<bool, kMaxPullers>& in, double& best_full_m) const noexcept {
    // After the main round every competitor's full pull, filled up to the
    // places with the best competitors' runs from `qualifying_below_line_m`
    // short of the line on, and the guests who would have made it among
    // them; after a pull-off, those who reached the pull-off line.
    int qualifiers = 0;
    best_full_m = -1.0;
    const double line_m = pull_off_round_ == 0 ? line_m_ : pull_off_line_m();
    // A guest's main-round full pull is weighed with the guests below.
    const int candidates = pull_off_round_ == 0 ? count_ - guests_ : count_;
    for (int i = 0; i < candidates; ++i) {
        const Entry& e = entries_[static_cast<std::size_t>(i)];
        // After the main round a broken puller keeps the place they made
        // (start_pull_off leaves them out); after a pull-off round they are
        // out.
        const bool candidate =
            !e.withdrawn &&
            (pull_off_round_ == 0 ? e.pulled : e.pull_off_rounds == pull_off_round_ && !e.broken);
        const double reached = pull_off_round_ == 0 ? e.reached_m : e.pull_off_reached_m;
        if (candidate && reached >= line_m) {
            in[static_cast<std::size_t>(i)] = true;
            ++qualifiers;
            best_full_m = std::max(best_full_m, reached);
        }
    }
    while (pull_off_round_ == 0 && qualifiers < rules_.pull_off_places) {
        const std::optional<int> best = best_short_of_the_line(in);
        if (!best) {
            break;
        }
        in[static_cast<std::size_t>(*best)] = true;
        ++qualifiers;
    }
    if (pull_off_round_ == 0) {
        qualifiers += guests_in_the_pull_off(in);
        for (int i = count_ - guests_; i < count_; ++i) {
            const Entry& e = entries_[static_cast<std::size_t>(i)];
            if (in[static_cast<std::size_t>(i)] && e.reached_m >= line_m_) {
                best_full_m = std::max(best_full_m, e.reached_m);
            }
        }
    }
    return qualifiers;
}

void Event::start_pull_off() noexcept {
    // Who pulls in the next pull-off round, in running order.
    std::array<bool, kMaxPullers> in{};
    double best_full_m = -1.0;
    int qualifiers = pull_off_field(in, best_full_m);
    // A broken puller's place in the pull-off stays theirs, empty: no one
    // else is filled in for them.
    for (int i = 0; i < count_; ++i) {
        Entry& e = entries_[static_cast<std::size_t>(i)];
        if (!in[static_cast<std::size_t>(i)]) {
            continue;
        }
        if (pull_off_round_ == 0) {
            e.made_pull_off = true;
        }
        if (e.broken || e.withdrawn) {
            in[static_cast<std::size_t>(i)] = false;
            --qualifiers;
        }
    }
    if (qualifiers < 2 || pull_off_round_ >= kMaxPullOffRounds) {
        queue_size_ = 0;
        head_ = 0;
        return;
    }
    // The first pull-off: heavy enough that the strongest full pull stops
    // at the main round's line, short of the pull-off line; one step with
    // no full pull. A full pull stopped at the line (as the run stops it),
    // or within a step of it, shows no margin: the operator then changes
    // the sled the most they do at once. A further pull-off: those left all
    // reached the pull-off line, where their distance is cut off too: twice
    // the last round's steps and the most at once at least, so that a third
    // round is rare.
    int steps = 1;
    if (pull_off_round_ > 0) {
        steps = std::max(2 * pull_off_steps_, rules_.max_steps_per_change);
    } else if (best_full_m >= line_m_ + step_estimate_m_) {
        steps = steps_for(best_full_m - line_m_);
    } else if (best_full_m >= line_m_) {
        // At the line or within a step of it: no margin worth reading.
        steps = rules_.max_steps_per_change;
    }
    pull_off_steps_ = steps;
    sled_ = sled::heavier(sled_, steps);
    ++pull_off_round_;
    queue_size_ = 0;
    head_ = 0;
    for (int i = 0; i < count_; ++i) {
        const int puller = order_[static_cast<std::size_t>(i)];
        if (in[static_cast<std::size_t>(puller)]) {
            queue_[queue_size_++] = {
                .puller = puller, .kind = PullKind::kPullOff, .pull_off_round = pull_off_round_};
        }
    }
}

bool Event::finished() const noexcept {
    return !pending_decision_ && head_ >= queue_size_;
}

namespace {

// Whether `a` ranks ahead of `b` (R-8).
bool ranks_ahead(const Standing& a, const Standing& b) noexcept {
    if (a.pull_off_rounds != b.pull_off_rounds) {
        return a.pull_off_rounds > b.pull_off_rounds;
    }
    if (a.pull_off_distance_m() != b.pull_off_distance_m()) {
        return a.pull_off_distance_m() > b.pull_off_distance_m();
    }
    // Who made the pull-off but broke (or withdrew) before pulling it off
    // shares the place after the rest who made it, ahead of those who did
    // not; else the distances decide, as without a breakage.
    const bool a_lost =
        a.made_pull_off && (a.engine_broke || a.withdrawn) && a.pull_off_rounds == 0;
    const bool b_lost =
        b.made_pull_off && (b.engine_broke || b.withdrawn) && b.pull_off_rounds == 0;
    if (a_lost && b_lost) {
        return false;
    }
    if (a_lost != b_lost) {
        return a_lost ? !b.made_pull_off : a.made_pull_off;
    }
    // Who withdrew before the pull-off is last, behind a disqualified pull.
    const bool a_out = a.withdrawn && !a.made_pull_off;
    const bool b_out = b.withdrawn && !b.made_pull_off;
    if (a_out != b_out) {
        return b_out;
    }
    if (a.disqualified != b.disqualified) {
        return b.disqualified;
    }
    return a.distance_m > b.distance_m;
}

}  // namespace

std::span<const Standing> Event::standings() noexcept {
    std::size_t size = 0;
    std::array<int, kMaxPullers> position{};
    for (int i = 0; i < count_; ++i) {
        position[static_cast<std::size_t>(order_[static_cast<std::size_t>(i)])] = i;
    }
    for (int i = 0; i < count_; ++i) {
        const Entry& e = entries_[static_cast<std::size_t>(i)];
        if (!e.pulled) {
            continue;
        }
        Standing& standing = standings_[size++];
        standing = {.puller = i,
                    .place = 0,
                    .distance_m = official(e.reached_m),
                    .full_pull = e.reached_m >= line_m_,
                    .disqualified = e.disqualified,
                    .guest = guest(i),
                    .engine_broke = e.broken,
                    .withdrawn = e.withdrawn,
                    .did_not_start = e.did_not_start,
                    .made_pull_off = e.made_pull_off,
                    .pull_off_rounds = e.pull_off_rounds,
                    .pull_off_distances_m = {}};
        for (int r = 0; r < e.pull_off_rounds; ++r) {
            const auto round = static_cast<std::size_t>(r);
            standing.pull_off_distances_m[round] = official_pull_off(e.pull_off_history_m[round]);
        }
    }
    const std::span<Standing> list{standings_.data(), size};
    // Equal results keep the running order, so the list is the same on
    // every platform.
    std::ranges::sort(list, [&position](const Standing& a, const Standing& b) {
        if (ranks_ahead(a, b) || ranks_ahead(b, a)) {
            return ranks_ahead(a, b);
        }
        return position[static_cast<std::size_t>(a.puller)] <
               position[static_cast<std::size_t>(b.puller)];
    });
    for (std::size_t i = 0; i < size; ++i) {
        const bool tied = i > 0 && !ranks_ahead(list[i - 1], list[i]);
        list[i].place = tied ? list[i - 1].place : static_cast<int>(i) + 1;
    }
    return list;
}

std::array<int, kMaxPullers> running_order(int count, std::uint64_t seed, int guests) noexcept {
    std::array<int, kMaxPullers> order{};
    const int n = std::clamp(count, 0, kMaxPullers);
    const int competitors = n - std::clamp(guests, 0, n);
    for (int i = 0; i < n; ++i) {
        order[static_cast<std::size_t>(i)] = i;
    }
    // Fisher-Yates, the competitors among themselves, then the guests
    // after them.
    math::SplitMix64 random{seed};
    const auto shuffle = [&](int first, int last) {
        for (int i = last - 1; i > first; --i) {
            const auto j =
                first + static_cast<int>(random.below(static_cast<std::uint64_t>(i - first) + 1U));
            std::swap(order[static_cast<std::size_t>(i)], order[static_cast<std::size_t>(j)]);
        }
    };
    shuffle(0, competitors);
    shuffle(competitors, n);
    return order;
}

sled::Params practice_sled(const sled::Params& sled, const Rules& rules, int steps) noexcept {
    if (steps >= 0) {
        return sled::heavier(sled, steps);
    }
    // A field that reaches the push-down wherever it is: it moves later,
    // as the operator moves it for a field that stops short.
    return lighter(sled, -steps, rules.step_m, rules.max_distance_m, rules.max_distance_m);
}

PracticeSteps practice_steps(const sled::Params& sled, const Rules& rules) noexcept {
    // Every step is looked at, not only up to the first that changes
    // nothing: lighter, a step that only moves a push-down already past
    // the furthest distance changes nothing, yet the steps after it take
    // weight out of the box.
    PracticeSteps out;
    for (int step = 1; step <= kMostPracticeSteps; ++step) {
        if (!pulls_alike(practice_sled(sled, rules, step - 1), practice_sled(sled, rules, step),
                         rules.max_distance_m)) {
            out.heaviest = step;
        }
        if (!pulls_alike(practice_sled(sled, rules, 1 - step), practice_sled(sled, rules, -step),
                         rules.max_distance_m)) {
            out.lightest = -step;
        }
    }
    return out;
}

}  // namespace tp::event
