#pragma once

#include "tp/core/sled/sled.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace tp::event {

inline constexpr int kMaxPullers = 32;
inline constexpr int kMaxPullOffRounds = 5;
/// How many places later a puller who stopped short of the restart line
/// pulls again, if they choose to (Event::defer).
inline constexpr int kDeferPlaces = 6;

/// Most lines past the full-pull line a class's rules may list.
inline constexpr int kMaxExtendedLines = 4;

/// A pulling class's competition rules (after the NTTO's) and the sled
/// operator's rule of thumb. Distances are where the sled stops, measured
/// from the start line [m].
struct Rules {
    /// The full-pull line.
    double full_pull_m = 0.0;
    /// The lines past the full-pull line the operator may move it to,
    /// nearest first (the first `extended_line_count`; 0 to
    /// kMaxExtendedLines). They pick the line, these or the full-pull line,
    /// that the field's average would stop as far short of as the target is
    /// of the full-pull line, so that the best few reach it; the sled then
    /// stays as it is.
    std::array<double, kMaxExtendedLines> extended_lines_m{};
    int extended_line_count = 0;
    /// A pull past the line stops here at the latest.
    double max_distance_m = 0.0;
    /// The full-pull line in a pull-off: a pull-off reaching it is a full
    /// pull, and those who make one pull off again. Never short of the main
    /// round's line: after a main round on a line further out, the pull-off
    /// is on that.
    double pull_off_full_pull_m = 0.0;
    /// Places in the pull-off: every full pull, filled up with the best
    /// runs from `qualifying_below_line_m` short of the line in force on
    /// (80 m on the 100 m line, 90 m once the line is at 110 m).
    int pull_off_places = 0;
    double qualifying_below_line_m = 0.0;
    /// A test puller who may keep the test pull decides once this many
    /// more pulls are done, and re-pulls after this many more (counting the
    /// test pull as the first, the NTTO's 3rd and 6th pull).
    int decide_after_pulls = 0;
    int repull_after_pulls = 0;
    /// What the field's average tractor should reach: the operator sets the
    /// sled for the class as a whole, not for its strongest. They judge a
    /// test pull by what the average would reach on the sled (the test pull
    /// plus how much further the average is expected to get than its
    /// puller, Event::expect): lighter when that is short of this; past it,
    /// the line moves out (extended_lines_m), and the sled goes heavier
    /// only where the average would get too far even for the furthest line
    /// (past where it should stop for it by half the gap from this to the
    /// full-pull line). A full pull with the average on a line's mark is
    /// the best few pulling it the whole way, as meant: the sled stays.
    double sled_target_m = 0.0;
    /// The operator's rule of thumb at the start of the day: what one sled
    /// step is worth [m]. They learn better from each change they make.
    double step_m = 0.0;
    /// Most steps the operator changes the sled by at once, after a test
    /// pull; a further pull-off's sled takes at least as many.
    int max_steps_per_change = 0;
    /// Most steps heavier the first pull-off's sled is made, there being
    /// time for it after the main round: after full pulls with the line as
    /// far out as the pull-off's, fewer on a nearer line.
    int first_pull_off_max_steps = 0;
    /// A test pull short of this share of what its puller was expected to
    /// reach says the tractor had trouble, not that the sled is too heavy:
    /// the sled stays, and the next puller tests it. None: off.
    std::optional<double> trouble_share;
};

enum class ParamError : std::uint8_t {
    kNotFinite,
    kDistancesOutOfOrder,
    kPlacesOutOfRange,
    kTurnsOutOfOrder,
    kStepNotPositive,
    kMaxStepsNotPositive,
    kFirstPullOffMaxStepsNotPositive,
    kOperatorJudgementOutOfRange,
    kSled,
    kRunningOrder,
};

[[nodiscard]] std::optional<ParamError> validate(const Rules& rules) noexcept;

enum class PullKind : std::uint8_t {
    /// The first pull of the event, and the first after every change to the
    /// sled: the sled operator judges the sled by it.
    kTest,
    kCompetition,
    /// A test puller pulling again on the changed sled.
    kRepull,
    kPullOff,
};

/// The next pull: who pulls, and what kind of pull it is.
struct Pull {
    /// Index into the field.
    int puller = 0;
    PullKind kind = PullKind::kCompetition;
    /// 1 for the first pull-off, 0 in the main round.
    int pull_off_round = 0;
};

/// What the sled operator made of a test pull.
enum class SledChange : std::uint8_t {
    kNone,
    /// The field's average, as the test pull says, would get far enough
    /// past the target for a line further out (Rules::extended_lines_m):
    /// the line moves there, the sled stays.
    kLineExtended,
    kLighter,
    kHeavier,
    /// The test pull fell far short of what its puller was expected to
    /// reach (Rules::trouble_share): the sled stays, the next puller tests.
    kTroubleSuspected,
};

struct Outcome {
    SledChange change = SledChange::kNone;
    /// Sled steps for kLighter and kHeavier.
    int steps = 0;
};

/// A puller's place in the standings. The official distance is capped at
/// the full-pull line.
struct Standing {
    int puller = 0;
    /// 1 is the winner; equal results share a place.
    int place = 0;
    double distance_m = 0.0;
    bool full_pull = false;
    /// A tractor tire touched a chalk line in the counting pull: 0 m,
    /// behind every pull that counts.
    bool disqualified = false;
    /// A guest puller (Event::create): pulls in the event and takes a place
    /// in its standings, but is not in the competition (season::
    /// event_points gives a guest no points, and the competitors' points
    /// skip the places guests take).
    bool guest = false;
    /// The engine broke in a counting pull: the puller pulls no more at
    /// the event.
    bool engine_broke = false;
    /// The puller withdrew from the event (Event::withdraw): before the
    /// pull-off, last in the event (did not finish, DNF); in a pull-off
    /// they made, last among those who made it.
    bool withdrawn = false;
    /// Withdrew before ever hooking on at the event (did not start, DNS):
    /// last, and no points or prize.
    bool did_not_start = false;
    /// Made the pull-off (whether they pulled in it or not).
    bool made_pull_off = false;
    /// Pull-off rounds pulled.
    int pull_off_rounds = 0;
    /// The official distance in each pull-off round pulled, the first first.
    std::array<double, kMaxPullOffRounds> pull_off_distances_m{};

    /// The official distance in the last pull-off round pulled; 0 for none.
    [[nodiscard]] double pull_off_distance_m() const noexcept {
        return pull_off_rounds > 0
                   ? pull_off_distances_m[static_cast<std::size_t>(pull_off_rounds - 1)]
                   : 0.0;
    }
};

/// One class at an event, pull by pull: the running order, test pulls and
/// the sled operator, test pullers keeping or re-pulling, the full-pull
/// line, qualifying for the pull-off and the pull-offs.
///
/// A front end (or the tools' scripted pullers) asks next() who pulls, runs
/// that pull on sled() until the sled stops or reaches max_distance_m, and
/// hands record() where it stopped, or record_disqualified() when a tractor
/// tire touched a chalk line. When a test puller's decision is due,
/// next() waits for decide(). Plain data; no allocation.
///
/// The last `guests` pullers of the field are guests: tractors pulling at
/// this event only, not in the competition. They pull as everyone does and
/// take their places in the standings. The pull-off is the competitors'
/// (every full pull, filled up to Rules::pull_off_places with the best runs
/// from qualifying_below_line_m short of the line on, counting competitors
/// only), and a guest pulls off too where they would have made it among the
/// competitors alone: a full pull, or a qualifying run further than the
/// last competitor in.
class Event {
public:
    /// `running_order` lists the field's pullers (0 to count - 1), each
    /// once, in the order they pull; the last `guests` of them (0 to fewer
    /// than all) are guests, and pull after every competitor.
    [[nodiscard]] static std::optional<Event> create(const Rules& rules,
                                                     const sled::Params& class_sled,
                                                     std::span<const int> running_order,
                                                     int guests = 0) noexcept;

    /// How far `puller` is expected to pull the class's sled as the event
    /// starts (their gear trials) [m]: the operator weighs their test pulls
    /// by it. Unknown pullers count as the field's middle.
    void expect(int puller, double expected_m) noexcept;
    /// What expect() was told for `puller` [m]; 0 when unknown.
    [[nodiscard]] double expected_m(int puller) const noexcept {
        return puller >= 0 && puller < count_ ? expected_m_[static_cast<std::size_t>(puller)] : 0.0;
    }

    /// The next pull, or nothing when the event is over or a decision is
    /// due.
    [[nodiscard]] std::optional<Pull> next() const noexcept;

    /// The sled and full-pull line for the next pull: in a pull-off, the
    /// pull-off line.
    [[nodiscard]] const sled::Params& sled() const noexcept { return sled_; }
    [[nodiscard]] double full_pull_m() const noexcept {
        return pull_off_round_ > 0 ? pull_off_line_m() : line_m_;
    }
    /// The main round's full-pull line, as the test pulls left it.
    [[nodiscard]] double main_line_m() const noexcept { return line_m_; }
    /// What the operator now reckons one sled step is worth [m].
    [[nodiscard]] double step_estimate_m() const noexcept { return step_estimate_m_; }

    /// Records where the sled stopped in the pull next() named, and what the
    /// operator does about it if it was a test pull.
    ///
    /// `engine_broke`: the engine broke in the pull, and its puller pulls
    /// no more at this event. The pull counts where the tractor rolled out
    /// (a test pull too: kept, with no re-pull, and saying nothing about the
    /// sled, so the next puller tests it). A broken puller who made the
    /// pull-off keeps their place in it, which no one else takes: they
    /// share the place after those who pull it off (standings()).
    Outcome record(double reached_m, bool engine_broke = false) noexcept;
    /// Records the pull next() named as disqualified: it counts 0 m. A
    /// disqualified test pull says nothing about the sled and does not
    /// count: the operator leaves the sled, the next puller tests it, and the
    /// test puller pulls again where a re-pull goes (no keep-or-re-pull),
    /// unless the engine broke in it (`engine_broke`): then it counts.
    Outcome record_disqualified(bool engine_broke = false) noexcept;

    /// Moves the pull next() names `places` later in the running order (at
    /// most to its end), for a puller who stopped short of the restart line
    /// and takes a later turn instead (turn::kRestartBefore_m). A test
    /// pull's puller hands the test to the pull that is now next. Once per
    /// puller, not in a pull-off; returns the places moved.
    int defer(int places) noexcept;
    /// `puller` withdraws from the event (a player who leaves it), at any
    /// time before it is finished: their pulls still queued are dropped and
    /// they pull no more. `hooked_on`: the chain was on in the pull they
    /// leave, so they started even if it was their first. Before the
    /// pull-off they rank last in the event (Standing::withdrawn), a
    /// counting pull already recorded keeping its distance and its
    /// disqualification (which scores nothing); with no pull and no hook-up
    /// at the event (started()) it is a DNS (Standing::did_not_start); once they made the pull-off
    /// they keep a place in it, after those who pull it off, as a broken
    /// engine does. A test pull left goes to the next puller. False,
    /// changing nothing, outside the field, once withdrawn or once the
    /// event is finished.
    bool withdraw(int puller, bool hooked_on) noexcept;
    /// Whether `puller` has had the chain on at the event: any pull recorded
    /// for them, a disqualified test pull too, and a pull stopped short that
    /// they moved back from (defer()) was pulled hooked on.
    [[nodiscard]] bool started(int puller) const noexcept;
    /// Whether defer() would move the next pull at all.
    [[nodiscard]] bool may_defer() const noexcept;
    /// The test puller whose keep-or-re-pull decision is due.
    [[nodiscard]] std::optional<int> decision_due() const noexcept;
    /// What a sensible puller would choose: keep a full pull, or a test pull
    /// no one has beaten, in a test pull or a counting one.
    [[nodiscard]] bool suggested_keep() const noexcept;
    void decide(bool keep) noexcept;

    [[nodiscard]] bool finished() const noexcept;

    [[nodiscard]] int puller_count() const noexcept { return count_; }
    /// Whether `puller` is a guest, not in the competition.
    [[nodiscard]] bool guest(int puller) const noexcept {
        return puller >= count_ - guests_ && puller < count_;
    }
    /// The pulls pulled so far, test pulls and re-pulls included.
    [[nodiscard]] int pulls_done() const noexcept { return completed_; }
    /// The pulls `puller` may yet pull, looking one pull-off round ahead:
    /// those queued for them (a pull, a re-pull), a re-pull their decision
    /// due may ask for, in the main round one in the pull-off while they
    /// may still make it (not pulled yet, or a pull from
    /// qualifying_below_line_m short of the line on and not disqualified;
    /// a guest by the same reckoning, though guests_in_the_pull_off is
    /// stricter), and in a pull-off one more round while this one may
    /// repeat for them (pulled to the pull-off line, or still to pull in
    /// it, and rounds left); 0 outside the field.
    [[nodiscard]] int pulls_ahead(int puller) const noexcept;
    /// The standings so far, best first.
    [[nodiscard]] std::span<const Standing> standings() noexcept;

private:
    struct Entry {
        bool pulled = false;
        double reached_m = 0.0;
        bool disqualified = false;
        int pull_off_rounds = 0;
        double pull_off_reached_m = 0.0;
        std::array<double, kMaxPullOffRounds> pull_off_history_m{};
        bool tested = false;
        double test_reached_m = 0.0;
        bool may_keep = false;
        int test_pull_number = 0;
        bool decision_pending = false;
        /// Moved later in the order once already (defer()).
        bool deferred = false;
        /// The engine broke in a counting pull: no more pulls.
        bool broken = false;
        /// Made the pull-off after the main round.
        bool made_pull_off = false;
        /// Left the event (withdraw()): no more pulls.
        bool withdrawn = false;
        bool did_not_start = false;
    };

    static constexpr std::size_t kMaxQueue = std::size_t{3} * kMaxPullers;

    Event(const Rules& rules, const sled::Params& class_sled, std::span<const int> running_order,
          int guests) noexcept;

    void insert(std::size_t position, const Pull& pull) noexcept;
    void schedule_repull(int puller) noexcept;
    Outcome record_pull(double reached_m, bool disqualified, bool engine_broke) noexcept;
    Outcome judge_test(int puller, double reached_m) noexcept;
    /// After a change to the sled, or a test pull that showed nothing: the
    /// next pull tests the sled.
    void retest_next() noexcept;
    /// What the last change did, seen in this test pull.
    void learn(double reached_m) noexcept;
    [[nodiscard]] int steps_for(double distance_m) const noexcept;
    /// The line the operator moves the full-pull line to for a field whose
    /// average would reach `average_m`: the full-pull line or one of the
    /// extended lines; nothing if even the furthest is too near.
    [[nodiscard]] std::optional<double> line_for(double average_m) const noexcept;
    /// The furthest line the full-pull line may move to.
    [[nodiscard]] double furthest_line_m() const noexcept;
    /// The pull-off's full-pull line: never short of the main round's.
    [[nodiscard]] double pull_off_line_m() const noexcept {
        return line_m_ > rules_.pull_off_full_pull_m ? line_m_ : rules_.pull_off_full_pull_m;
    }
    /// After a pull or a decision: a decision now due, or the next round.
    void advance() noexcept;
    void start_pull_off() noexcept;
    /// The best competitor's main-round pull not `in` the pull-off yet, from
    /// `qualifying_below_line_m` short of the line on; nothing if none.
    [[nodiscard]] std::optional<int> best_short_of_the_line(
        const std::array<bool, kMaxPullers>& in) const noexcept;
    /// After the main round: the guests who would have made the pull-off
    /// among the competitors alone join it `in`; returns how many.
    int guests_in_the_pull_off(std::array<bool, kMaxPullers>& in) const noexcept;
    /// Who pulls in the next pull-off round, marked `in`, and how
    /// many of them made a full pull; returns how many.
    int pull_off_field(std::array<bool, kMaxPullers>& in, int& full_pulls) const noexcept;
    /// How many steps heavier the first pull-off's sled is after
    /// `full_pulls` in the main round: one without any; else the more the
    /// nearer the main round's line was to the pull-off line, and one for
    /// each full pull more than there are places.
    [[nodiscard]] int first_pull_off_steps(int full_pulls) const noexcept;
    [[nodiscard]] double official(double reached_m) const noexcept;
    /// A pull-off's distance, capped at the pull-off line.
    [[nodiscard]] double official_pull_off(double reached_m) const noexcept;
    /// How much further the field's average (of the pullers expected) is
    /// expected to pull than `puller` [m], negative for a puller above it;
    /// 0 when unknown.
    [[nodiscard]] double gap_to_average_m(int puller) const noexcept;

    Rules rules_;
    sled::Params sled_;
    double line_m_ = 0.0;
    int count_ = 0;
    /// The last guests_ pullers are guests.
    int guests_ = 0;
    std::array<int, kMaxPullers> order_{};
    std::array<Entry, kMaxPullers> entries_{};
    std::array<Pull, kMaxQueue> queue_{};
    std::size_t queue_size_ = 0;
    std::size_t head_ = 0;
    /// Pulls done so far.
    int completed_ = 0;
    int pull_off_round_ = 0;
    /// Steps the last pull-off round's sled was made heavier by.
    int pull_off_steps_ = 0;
    std::optional<int> pending_decision_;
    double step_estimate_m_ = 0.0;
    /// Steps of the last change, heavier positive, and the test pull before
    /// it; 0 once a test pull has shown its effect.
    int last_change_steps_ = 0;
    double last_test_m_ = 0.0;
    /// Changes made to the sled so far (a test after one is judged more
    /// loosely), and the steps made heavier less those made lighter.
    int changes_ = 0;
    int net_steps_ = 0;
    /// Test pulls in a row put down to tractor trouble (Rules::trouble_share).
    int troubles_in_a_row_ = 0;
    /// Each puller's expected distance (expect()), 0 for unknown [m].
    std::array<double, kMaxPullers> expected_m_{};
    std::array<Standing, kMaxPullers> standings_{};
};

/// A practice sled is set at most this many of the operator's steps
/// lighter or heavier than as set (practice_sled()).
inline constexpr int kMostPracticeSteps = 15;

/// A practice pull's sled, `steps` of the sled operator's steps heavier
/// than `sled` (negative: lighter), as the operator changes it at an
/// event: heavier as for a pull-off (sled::heavier(): the pull-off step's
/// weight in the box and knives, then deeper knives), lighter as after a short test pull (the
/// knives out and the push-down a step's worth, Rules::step_m, later;
/// once those are used up, weight out of the box, as much a share each
/// step as the operator takes, with no floor). Always taken from the
/// operator's setting: a step heavier and one lighter are not inverses.
[[nodiscard]] sled::Params practice_sled(const sled::Params& sled, const Rules& rules,
                                         int steps) noexcept;

/// How far a practice sled can be set from `sled`: the lightest and the
/// heaviest steps (practice_sled()) that change it from the step before
/// for a pull to `rules`' furthest distance, at most kMostPracticeSteps
/// each way.
struct PracticeSteps {
    int lightest = 0;
    int heaviest = 0;
};
[[nodiscard]] PracticeSteps practice_steps(const sled::Params& sled, const Rules& rules) noexcept;

/// The field's pullers in a random order for `seed`, its last `guests`
/// (Event::create) after all the competitors, as guests pull last in
/// their class.
[[nodiscard]] std::array<int, kMaxPullers> running_order(int count, std::uint64_t seed,
                                                         int guests = 0) noexcept;

}  // namespace tp::event
