#pragma once

#include "tp/core/garage/garage.hpp"
#include "tp/core/season/season.hpp"
#include "tp/data/season/season_loader.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace tp::data {

/// One season of a simulated career at one level.
struct SimSeason {
    int events = 0;
    /// The player's place at each event, 1 the winner.
    std::array<int, season::kMaxEvents> places{};
    int wins = 0;
    /// The player's place in the championship at the season's end.
    int championship_place = 0;
    /// The money left at the season's end.
    std::int64_t money_eur = 0;
    /// How far the tractor as fitted is built at the season's end
    /// (garage::build_share): of its own route, not of every part the
    /// garage sells.
    double garage_share = 0.0;
    /// The engine's breakages and new engines, and what its upkeep cost:
    /// the maintenance, the new engines and a rebuild for each breakage (at
    /// the garage's price) [EUR].
    int breakages = 0;
    int new_engines = 0;
    std::int64_t upkeep_eur = 0;
};

/// How often the simulated player reads the track right (field::Puller::
/// track_reading): as an ordinary club driver, rather than the field's best,
/// in a class new to them; otherwise their weights or gear are one step off.
/// A perfect player would be measured against a field set for a good one.
inline constexpr double kClubTrackReading = 0.65;
/// The same from a class's second level on: they know the tractor by then,
/// and a top field's front runners read the track better than a club's.
inline constexpr double kExperiencedTrackReading = 0.85;

/// `seasons` seasons at the level of `definition` as a sensible player
/// pulls them, from `career` (which they change: the money and the garage
/// carry on to the next level). The player buys the class's cheapest model
/// if they have no tractor yet. Before each event they fit, of the
/// alternatives they own, those that take the tractor furthest on the day's
/// sled and track, and choose their gear and hand throttle there, as the
/// rivals do, reading the track right `track_reading` of the time, for
/// every pull of the event; after it they
/// buy by field::good_buy for the next event's track, saving where it says
/// so, but now and then go their own way and buy the cheapest next part
/// they can pay for (from a stream of their own, seeded as the season);
/// with `plan_ahead`, planning ahead before every buy. Season `s` draws its field from `seed` +
/// `s`. Nothing if a season, an event or the tractor is refused. Runs whole seasons of pulls: for
/// tools and tests, not a frame.
[[nodiscard]] std::optional<std::vector<SimSeason>> simulate_level(
    const SeasonDefinition& definition, garage::Career& career, int seasons, std::uint64_t seed,
    bool plan_ahead = false, double track_reading = kClubTrackReading);

}  // namespace tp::data
