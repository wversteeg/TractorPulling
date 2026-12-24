#include "tp/data/season/season_loader.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../common/toml_reader.hpp"

namespace tp::data {

namespace {

constexpr std::array<EventSize, 3> kSizes = {EventSize::kSmall, EventSize::kClub, EventSize::kBig};
constexpr std::array<TimeOfDay, 3> kTimes = {TimeOfDay::kDay, TimeOfDay::kSunset,
                                             TimeOfDay::kEvening};
constexpr std::array<Weather, 3> kWeathers = {Weather::kSunny, Weather::kCloudy,
                                              Weather::kOvercast};

std::optional<EventSize> size_named(std::string_view text) {
    for (const EventSize size : kSizes) {
        if (name_of(size) == text) {
            return size;
        }
    }
    return std::nullopt;
}

std::optional<TimeOfDay> time_named(std::string_view text) {
    for (const TimeOfDay time : kTimes) {
        if (name_of(time) == text) {
            return time;
        }
    }
    return std::nullopt;
}

std::optional<Weather> weather_named(std::string_view text) {
    for (const Weather weather : kWeathers) {
        if (name_of(weather) == text) {
            return weather;
        }
    }
    return std::nullopt;
}

// The prize money by place: whole euros, 0 or more, never more for a lower
// place; nothing if not.
std::optional<std::vector<std::int64_t>> whole_euros(const std::vector<double>& prizes) {
    // Below 2^53 every whole double is exact; more than this is nonsense.
    constexpr double kMaxPrize_eur = 1e15;
    std::vector<std::int64_t> out;
    for (std::size_t i = 0; i < prizes.size(); ++i) {
        const bool whole = prizes[i] == std::floor(prizes[i]);
        const bool falling = i == 0 || prizes[i] <= prizes[i - 1];
        if (!whole || prizes[i] < 0.0 || prizes[i] > kMaxPrize_eur || !falling) {
            return std::nullopt;
        }
        out.push_back(static_cast<std::int64_t>(prizes[i]));
    }
    return out;
}

// A text field's value, `fallback` when it is missing, "" (no name) when it
// is there but not text.
std::string text_or(const toml::table& table, std::string_view key, std::string_view fallback) {
    const toml::node_view<const toml::node> node = table[key];
    if (!node) {
        return std::string{fallback};
    }
    return node.value<std::string>().value_or(std::string{});
}

// One [[season.events]] entry: its name and track, and how the game dresses
// it (a sunny club event in the day when the file says nothing).
Result<SeasonRound> read_round(const toml::table* round, std::string_view source,
                               std::string_view base, const ReadFile& read) {
    const std::optional<std::string> name =
        round != nullptr ? round->at_path("name").value<std::string>() : std::nullopt;
    const std::optional<std::string> track_path =
        round != nullptr ? round->at_path("track").value<std::string>() : std::nullopt;
    if (!name || !track_path) {
        return detail::make_error(source, "season.events", "every event needs a name and a track");
    }
    const std::optional<EventSize> size = size_named(text_or(*round, "size", "club"));
    if (!size) {
        return detail::make_error(source, "season.events.size",
                                  R"(must be "small", "club" or "big")");
    }
    const std::optional<TimeOfDay> time_of_day = time_named(text_or(*round, "time", "day"));
    if (!time_of_day) {
        return detail::make_error(source, "season.events.time",
                                  R"(must be "day", "sunset" or "evening")");
    }
    const std::optional<Weather> weather = weather_named(text_or(*round, "weather", "sunny"));
    if (!weather) {
        return detail::make_error(source, "season.events.weather",
                                  R"(must be "sunny", "cloudy" or "overcast")");
    }
    auto track = load_track(resolve(base, *track_path), read);
    if (!track) {
        return track.error();
    }
    return SeasonRound{.name = *name,
                       .track = track.value(),
                       .size = *size,
                       .time_of_day = *time_of_day,
                       .weather = *weather};
}

Result<SeasonDefinition> read_season(const toml::table& root, std::string_view source,
                                     std::string_view base, const ReadFile& read) {
    detail::Reader reader{root, source};
    const std::string event_path = reader.text("season.event");
    const std::int64_t seed = reader.integer("season.seed");
    const std::vector<double> table = reader.numbers("season.points");
    const std::vector<double> prizes = reader.numbers("season.prize_money_eur");
    const std::vector<double> season_prizes = reader.has("season.season_prize_eur")
                                                  ? reader.numbers("season.season_prize_eur")
                                                  : std::vector<double>{};
    const std::string garage_path = reader.text("season.garage");
    if (const std::optional<LoadError>& error = reader.error()) {
        return *error;
    }
    if (seed < 0) {
        return detail::make_error(source, "season.seed", "must not be negative");
    }
    // Without it the crew chief says what to try.
    const toml::node_view<const toml::node> advice = root.at_path("season.crew_advice");
    if (advice && !advice.is_boolean()) {
        return detail::make_error(source, "season.crew_advice", "must be true or false");
    }

    season::Points points;
    if (table.empty() || table.size() > points.by_place.size()) {
        return detail::make_error(source, "season.points", "must list 1 to 32 places");
    }
    for (std::size_t i = 0; i < table.size(); ++i) {
        if (table[i] != std::floor(table[i])) {
            return detail::make_error(source, "season.points", "must be whole numbers");
        }
        points.by_place[i] = static_cast<int>(table[i]);
    }
    points.places = static_cast<int>(table.size());
    if (season::validate(points)) {
        return detail::make_error(source, "season.points",
                                  "must be >= 0, never more for a lower place");
    }

    const std::optional<std::vector<std::int64_t>> prize_money_eur = whole_euros(prizes);
    if (!prize_money_eur) {
        return detail::make_error(source, "season.prize_money_eur",
                                  "must be whole euros, >= 0, never more for a lower place");
    }
    const std::optional<std::vector<std::int64_t>> season_prize_eur = whole_euros(season_prizes);
    if (!season_prize_eur) {
        return detail::make_error(source, "season.season_prize_eur",
                                  "must be whole euros, >= 0, never more for a lower place");
    }

    const toml::array* events = root.at_path("season.events").as_array();
    if (events == nullptr || events->empty() ||
        events->size() > static_cast<std::size_t>(season::kMaxEvents)) {
        return detail::make_error(source, "season.events", "must list 1 to 24 events");
    }
    auto event = load_event(resolve(base, event_path), read);
    if (!event) {
        return event.error();
    }
    auto garage = load_garage(resolve(base, garage_path), read);
    if (!garage) {
        return garage.error();
    }
    const std::optional<garage::ParamError> refused = garage::validate(
        garage.value().catalogue, event.value().reference.tractor, event.value().class_rules);
    if (refused == garage::ParamError::kMaintenance) {
        return detail::make_error(source, "season.garage",
                                  garage_path +
                                      ": its engines wear, so it needs its maintenance "
                                      "([garage.maintenance])");
    }
    if (refused) {
        return detail::make_error(source, "season.garage",
                                  garage_path +
                                      ": some level gives a tractor that is not valid or that "
                                      "the class does not allow");
    }
    SeasonDefinition definition{.event = event.value(),
                                .points = points,
                                .prize_money_eur = *prize_money_eur,
                                .season_prize_eur = *season_prize_eur,
                                .garage = std::move(garage).value(),
                                .rounds = {},
                                .seed = static_cast<std::uint64_t>(seed),
                                .crew_advice = advice.value_or(true)};
    for (const toml::node& node : *events) {
        auto round = read_round(node.as_table(), source, base, read);
        if (!round) {
            return round.error();
        }
        definition.rounds.push_back(std::move(round).value());
    }
    return definition;
}

}  // namespace

std::string_view name_of(EventSize size) noexcept {
    switch (size) {
        case EventSize::kSmall:
            return "small";
        case EventSize::kClub:
            return "club";
        case EventSize::kBig:
            return "big";
    }
    return "club";
}

std::string_view name_of(TimeOfDay time) noexcept {
    switch (time) {
        case TimeOfDay::kDay:
            return "day";
        case TimeOfDay::kSunset:
            return "sunset";
        case TimeOfDay::kEvening:
            return "evening";
    }
    return "day";
}

std::string_view name_of(Weather weather) noexcept {
    switch (weather) {
        case Weather::kSunny:
            return "sunny";
        case Weather::kCloudy:
            return "cloudy";
        case Weather::kOvercast:
            return "overcast";
    }
    return "sunny";
}

Result<SeasonDefinition> parse_season(std::string_view toml_text, std::string_view source_name,
                                      std::string_view base_directory, const ReadFile& read) {
    return detail::parse_then(toml_text, source_name, read_season, base_directory, read);
}

Result<SeasonDefinition> parse_season(std::string_view toml_text, std::string_view source_name,
                                      const std::filesystem::path& base_directory) {
    return parse_season(toml_text, source_name, base_directory.generic_string(), read_from_disk);
}

Result<SeasonDefinition> load_season(std::string_view path, const ReadFile& read) {
    const std::string name{path};
    const std::optional<std::string> text = read(name);
    if (!text) {
        return LoadError{name + ": cannot open file"};
    }
    return parse_season(*text, name, directory_of(name), read);
}

Result<SeasonDefinition> load_season(const std::filesystem::path& path) {
    return load_season(path.generic_string(), read_from_disk);
}

}  // namespace tp::data
