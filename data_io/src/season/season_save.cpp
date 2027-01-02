#include "tp/data/season/season_save.hpp"

#include "tp/core/career/career.hpp"
#include "tp/core/engine/wear.hpp"
#include "tp/core/event/event.hpp"
#include "tp/core/field/live.hpp"
#include "tp/core/field/play.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../common/toml_reader.hpp"

namespace tp::data {

namespace {

// The seed is a 64-bit unsigned number, which TOML's signed integers cannot
// all hold: it is kept as decimal text.
std::optional<std::uint64_t> parse_seed(std::string_view text) {
    constexpr std::uint64_t kBase = 10;
    if (text.empty()) {
        return std::nullopt;
    }
    std::uint64_t value = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        const auto digit = static_cast<std::uint64_t>(c - '0');
        if (value > (UINT64_MAX - digit) / kBase) {
            return std::nullopt;
        }
        value = value * kBase + digit;
    }
    return value;
}

// A TOML basic string: quotes, backslashes and control characters escaped.
std::string toml_string(std::string_view text) {
    constexpr int kHexDigits = 4;
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << '"';
    for (const char c : text) {
        if (c == '"' || c == '\\') {
            out << '\\' << c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            out << "\\u" << std::hex << std::setw(kHexDigits) << std::setfill('0')
                << static_cast<unsigned>(c) << std::dec;
        } else {
            out << c;
        }
    }
    out << '"';
    return out.str();
}

// A (finite) number with every digit it needs to read back as itself.
std::string exact(double value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
    std::string text = out.str();
    // TOML tells floats from integers by a point or an exponent.
    if (text.find_first_of(".eE") == std::string::npos) {
        text += ".0";
    }
    return text;
}

std::optional<event::Standing> read_standing(const toml::node& node) {
    const toml::table* line = node.as_table();
    if (line == nullptr) {
        return std::nullopt;
    }
    const std::optional<std::int64_t> puller = line->at_path("puller").value<std::int64_t>();
    const std::optional<std::int64_t> place = line->at_path("place").value<std::int64_t>();
    const std::optional<bool> disqualified = line->at_path("disqualified").value<bool>();
    // Optional: a save from before the guests has none.
    const bool guest = line->at_path("guest").value<bool>().value_or(false);
    // Optional: only a withdrawal from the event writes them.
    const bool withdrawn = line->at_path("withdrawn").value<bool>().value_or(false);
    const bool did_not_start = line->at_path("did_not_start").value<bool>().value_or(false);
    if (!puller || !place || !disqualified || *puller < 0 || *place < 1 ||
        *puller >= event::kMaxPullers || *place > event::kMaxPullers) {
        return std::nullopt;
    }
    return event::Standing{.puller = static_cast<int>(*puller),
                           .place = static_cast<int>(*place),
                           .disqualified = *disqualified,
                           .guest = guest,
                           .withdrawn = withdrawn || did_not_start,
                           .did_not_start = did_not_start};
}

constexpr std::int64_t kBeforeTheGarage = 1;
constexpr std::int64_t kBeforeTheClasses = 2;
constexpr std::int64_t kBeforeTheLevels = 3;
constexpr std::int64_t kBeforeTheChoices = 4;
constexpr std::int64_t kBeforeTheTractors = 5;
constexpr std::int64_t kBeforeTheDealers = 6;
constexpr std::int64_t kBeforeTheEngineSettings = 8;
constexpr std::int64_t kBeforeTheSponsor = 10;

// An engine's wear: 0 to below 1 (a worn-out engine is rebuilt).
bool wear_valid(double wear) {
    return wear >= 0.0 && wear < 1.0;
}

// The engines' wear at `path` of `table` (none if it is not there) into
// `out`; the error if it is broken.
std::optional<LoadError> read_engine_wear(const toml::table& table, std::string_view source,
                                          const std::string& path, std::vector<SavedWear>& out) {
    const toml::node_view<const toml::node> wear = table.at_path("engine_wear");
    if (!wear) {
        return std::nullopt;
    }
    const toml::array* list = wear.as_array();
    if (list == nullptr) {
        return detail::make_error(source, path, "must be an array of tables");
    }
    for (const toml::node& node : *list) {
        const toml::table* line = node.as_table();
        const std::optional<std::string> engine =
            line != nullptr ? line->at_path("engine").value<std::string>() : std::nullopt;
        const std::optional<double> worn =
            line != nullptr ? line->at_path("wear").value<double>() : std::nullopt;
        // Optional: a save from before version 10 has none (the wear all
        // maintenance may take off).
        const toml::node_view<const toml::node> kept =
            line != nullptr ? line->at_path("lasting") : toml::node_view<const toml::node>{};
        const std::optional<double> lasting = kept ? kept.value<double>() : 0.0;
        if (!engine || !worn || !wear_valid(*worn) || !lasting || !(*lasting >= 0.0) ||
            !(*lasting <= *worn)) {
            return detail::make_error(source, path,
                                      "every engine needs its name and its wear, 0 to below 1, "
                                      "and a lasting wear (if any) from 0 to its wear");
        }
        if (std::ranges::any_of(out, [&](const SavedWear& w) { return w.engine == *engine; })) {
            return detail::make_error(source, path, "'" + *engine + "' is listed twice");
        }
        out.push_back({.engine = *engine, .wear = *worn, .lasting = *lasting});
    }
    return std::nullopt;
}

// The choices (version 5 on) at `path` of `root` into `out`; the error if
// they are broken.
std::optional<LoadError> read_choices(const toml::table& root, std::string_view source,
                                      const std::string& path, std::vector<SavedChoice>& out) {
    const toml::array* list = root.at_path(path).as_array();
    if (list == nullptr) {
        return detail::make_error(source, path, "must be an array of tables");
    }
    for (const toml::node& node : *list) {
        const toml::table* line = node.as_table();
        const std::optional<std::string> name =
            line != nullptr ? line->at_path("name").value<std::string>() : std::nullopt;
        const std::optional<std::string> fitted =
            line != nullptr ? line->at_path("fitted").value<std::string>() : std::nullopt;
        const toml::array* owned = line != nullptr ? line->at_path("owned").as_array() : nullptr;
        if (!name || !fitted || owned == nullptr) {
            return detail::make_error(source, path, "every choice needs a name, fitted and owned");
        }
        SavedChoice choice{.name = *name, .fitted = *fitted, .owned = {}};
        for (const toml::node& alternative : *owned) {
            const std::optional<std::string> label = alternative.value<std::string>();
            if (!label) {
                return detail::make_error(source, path + ".owned",
                                          *name + ": the alternatives owned, by name");
            }
            choice.owned.push_back(*label);
        }
        out.push_back(std::move(choice));
    }
    return std::nullopt;
}

// The upgrades at `path` of `root` (none if it is not there) into `out`;
// the error if they are broken.
std::optional<LoadError> read_upgrades(const toml::table& root, std::string_view source,
                                       const std::string& path, std::vector<SavedUpgrade>& out) {
    const toml::node_view<const toml::node> upgrades = root.at_path(path);
    if (!upgrades) {
        return std::nullopt;
    }
    const toml::array* list = upgrades.as_array();
    if (list == nullptr) {
        return detail::make_error(source, path, "must be an array of tables");
    }
    for (const toml::node& node : *list) {
        const toml::table* line = node.as_table();
        const std::optional<std::string> name =
            line != nullptr ? line->at_path("name").value<std::string>() : std::nullopt;
        const std::optional<std::int64_t> level =
            line != nullptr ? line->at_path("level").value<std::int64_t>() : std::nullopt;
        constexpr std::int64_t kMaxLevel = 1000;
        if (!name || !level || *level < 0 || *level > kMaxLevel) {
            return detail::make_error(source, path,
                                      "every upgrade needs a name and a level (0 or more)");
        }
        out.push_back({.name = *name, .level = static_cast<int>(*level)});
    }
    return std::nullopt;
}

// A tractor's model and paint (version 7 on) in `table` into `look`: both,
// or neither for a tractor from before the dealers (as a version 6 save
// has it, kept so); the error if only one is there.
std::optional<LoadError> read_look(const toml::table& table, std::string_view source,
                                   std::string_view path, std::int64_t version,
                                   std::optional<SavedLook>& look) {
    if (version <= kBeforeTheDealers) {
        return std::nullopt;
    }
    std::optional<std::string> model = table.at_path("model").value<std::string>();
    std::optional<std::string> paint = table.at_path("paint").value<std::string>();
    if (!model && !paint) {
        return std::nullopt;
    }
    if (!model || !paint) {
        return detail::make_error(source, path, "a tractor needs both its model and paint");
    }
    look = SavedLook{.model = std::move(*model), .paint = std::move(*paint)};
    return std::nullopt;
}

// The other classes' tractors (version 6 on) into `career`; the error if
// they are broken.
std::optional<LoadError> read_other_tractors(const toml::table& root, std::string_view source,
                                             std::int64_t version, SavedCareer& career) {
    const toml::node_view<const toml::node> tractors = root.at_path("career.tractors");
    if (!tractors) {
        return std::nullopt;
    }
    const toml::array* list = tractors.as_array();
    if (list == nullptr) {
        return detail::make_error(source, "career.tractors", "must be an array of tables");
    }
    for (const toml::node& node : *list) {
        const toml::table* line = node.as_table();
        const std::optional<std::string> name =
            line != nullptr ? line->at_path("class").value<std::string>() : std::nullopt;
        if (!name) {
            return detail::make_error(source, "career.tractors", "every tractor needs its class");
        }
        SavedTractor tractor{
            .class_name = *name, .upgrades = {}, .choices = {}, .look = {}, .engine_wear = {}};
        if (std::optional<LoadError> error =
                read_upgrades(*line, source, "upgrades", tractor.upgrades)) {
            return error;
        }
        if (std::optional<LoadError> error =
                read_choices(*line, source, "choices", tractor.choices)) {
            return error;
        }
        if (std::optional<LoadError> error =
                read_look(*line, source, "career.tractors", version, tractor.look)) {
            return error;
        }
        if (std::optional<LoadError> error = read_engine_wear(
                *line, source, "career.tractors.engine_wear", tractor.engine_wear)) {
            return error;
        }
        career.other_tractors.push_back(std::move(tractor));
    }
    return std::nullopt;
}

// What the career has had once into `career`: its maintenance since the last
// event (optional: a save from before version 10 may maintain again) and its
// sponsor (version 11 on; before, a career under way is past it). The error
// if one is not true or false.
std::optional<LoadError> read_career_flags(const toml::table& table, std::string_view source,
                                           std::int64_t version, SavedCareer& career) {
    const toml::node_view<const toml::node> maintained = table.at_path("maintained");
    if (maintained && !maintained.is_boolean()) {
        return detail::make_error(source, "career.maintained", "must be true or false");
    }
    career.maintained = maintained.value_or(false);
    career.sponsored = true;
    if (version > kBeforeTheSponsor) {
        const std::optional<bool> sponsored = table.at_path("sponsored").value<bool>();
        if (!sponsored) {
            return detail::make_error(source, "career.sponsored", "must be true or false");
        }
        career.sponsored = *sponsored;
    }
    return std::nullopt;
}

// The career (version 2 on) into `career`; the error if it is broken.
std::optional<LoadError> read_career(const toml::table& root, std::string_view source,
                                     std::int64_t version, SavedCareer& career) {
    detail::Reader reader{root, source};
    career.money_eur = reader.integer("career.money_eur");
    if (version > kBeforeTheClasses) {
        career.class_name = reader.text("career.class");
        career.unlocked_class = reader.text("career.unlocked");
    }
    std::int64_t seasons = 0;
    std::optional<bool> title = false;
    if (version > kBeforeTheLevels) {
        career.level_name = reader.text("career.level");
        career.unlocked_level = reader.text("career.unlocked_level");
        seasons = reader.integer("career.seasons_on_level");
        title = root.at_path("career.title_on_level").value<bool>();
    }
    if (reader.error()) {
        return reader.error();
    }
    if (career.money_eur < 0) {
        return detail::make_error(source, "career.money_eur", "must be 0 or more");
    }
    // career::finish_season counts no further than the ladder's minimum.
    if (seasons < 0 || seasons > career::kMaxMinSeasons) {
        return detail::make_error(source, "career.seasons_on_level",
                                  "must be 0 to " + std::to_string(career::kMaxMinSeasons));
    }
    if (!title) {
        return detail::make_error(source, "career.title_on_level", "must be true or false");
    }
    career.seasons_on_level = static_cast<int>(seasons);
    career.title_on_level = *title;
    if (version > kBeforeTheChoices) {
        if (std::optional<LoadError> error =
                read_choices(root, source, "career.choices", career.choices)) {
            return error;
        }
    }
    if (version > kBeforeTheTractors) {
        if (std::optional<LoadError> error = read_other_tractors(root, source, version, career)) {
            return error;
        }
    }
    if (const toml::table* table = root.at_path("career").as_table()) {
        if (std::optional<LoadError> error =
                read_look(*table, source, "career", version, career.look)) {
            return error;
        }
        if (std::optional<LoadError> error =
                read_engine_wear(*table, source, "career.engine_wear", career.engine_wear)) {
            return error;
        }
        if (std::optional<LoadError> error = read_career_flags(*table, source, version, career)) {
            return error;
        }
    }
    return read_upgrades(root, source, "career.upgrades", career.upgrades);
}

// The competitors' engine wear (version 8; none if it is not there) into
// `save.wear`, and their lasting wear (version 10) into `save.lasting`; the
// error if it is broken.
std::optional<LoadError> read_field_wear(const toml::table& root, std::string_view source,
                                         SeasonSave& save) {
    std::vector<double>& out = save.wear;
    const toml::node_view<const toml::node> wear = root.at_path("wear");
    if (!wear) {
        return std::nullopt;
    }
    const toml::array* list = wear.as_array();
    if (list == nullptr || list->size() > event::kMaxPullers) {
        return detail::make_error(source, "wear", "must list at most a field's wear");
    }
    for (const toml::node& node : *list) {
        const std::optional<double> worn = node.value<double>();
        if (!worn || !wear_valid(*worn)) {
            return detail::make_error(source, "wear", "every wear must be 0 to below 1");
        }
        out.push_back(*worn);
    }
    const toml::node_view<const toml::node> lasting = root.at_path("lasting");
    if (!lasting) {
        return std::nullopt;
    }
    const toml::array* kept = lasting.as_array();
    if (kept == nullptr || kept->size() > out.size()) {
        return detail::make_error(source, "lasting", "must list at most the wear's engines");
    }
    for (std::size_t i = 0; i < kept->size(); ++i) {
        const std::optional<double> value = (*kept)[i].value<double>();
        if (!value || !(*value >= 0.0) || !(*value <= out[i])) {
            return detail::make_error(source, "lasting",
                                      "every lasting wear must be 0 to its engine's wear");
        }
        save.lasting.push_back(*value);
    }
    return std::nullopt;
}

// The tuning is the tractor's to hold to its ranges; a save only needs to
// hold numbers that can be tuning at all.
std::optional<LoadError> tuning_error(const vehicle::Tuning& tuning, std::string_view source,
                                      const std::string& table) {
    if (!std::isfinite(tuning.ballast_position) || tuning.ballast_position < 0.0 ||
        tuning.ballast_position > 1.0) {
        return detail::make_error(source, table + ".ballast_position", "must be from 0 to 1");
    }
    if (!std::isfinite(tuning.rear_tire_pressure_bar) || tuning.rear_tire_pressure_bar < 0.0) {
        return detail::make_error(source, table + ".rear_tire_pressure_bar",
                                  "must be a finite number of 0 or more");
    }
    if (!std::isfinite(tuning.hitch_height_m) || tuning.hitch_height_m < 0.0) {
        return detail::make_error(source, table + ".hitch_height_m",
                                  "must be a finite number of 0 or more");
    }
    if (!std::isfinite(tuning.fuel_curve) || tuning.fuel_curve < -1.0 || tuning.fuel_curve > 1.0) {
        return detail::make_error(source, table + ".fuel_curve", "must be from -1 to 1");
    }
    if (!std::isfinite(tuning.wastegate) || tuning.wastegate < 0.0 || tuning.wastegate > 1.0) {
        return detail::make_error(source, table + ".wastegate", "must be from 0 to 1");
    }
    if (!std::isfinite(tuning.water) || tuning.water < 0.0 || tuning.water > 1.0) {
        return detail::make_error(source, table + ".water", "must be from 0 to 1");
    }
    if (!std::isfinite(tuning.map) || tuning.map < 0.0 || tuning.map > 1.0) {
        return detail::make_error(source, table + ".map", "must be from 0 to 1");
    }
    if (!std::isfinite(tuning.mixture) || tuning.mixture < 0.0 || tuning.mixture > 1.0) {
        return detail::make_error(source, table + ".mixture", "must be from 0 to 1");
    }
    return std::nullopt;
}

// The tuning later versions added at `table` into `tuning`: the hitch's
// height (version 5 on; before, the hitch in its top hole) and the engine's
// settings (version 9 on; before, the engine as it comes). The error if
// one is missing.
std::optional<LoadError> read_later_tuning(detail::Reader& reader, std::int64_t version,
                                           const std::string& table, vehicle::Tuning& tuning) {
    if (version > kBeforeTheChoices) {
        tuning.hitch_height_m = reader.number(table + ".hitch_height_m");
    }
    if (version <= kBeforeTheEngineSettings) {
        return reader.error();
    }
    tuning.fuel_curve = reader.number(table + ".fuel_curve");
    tuning.wastegate = reader.number(table + ".wastegate");
    tuning.water = reader.number(table + ".water");
    // The custom map: optional, a save from before it on the soft map.
    tuning.map = reader.optional_number(table + ".map").value_or(0.0);
    // The mixture likewise: a save from before methanol on the engine's own.
    tuning.mixture = reader.optional_number(table + ".mixture").value_or(0.0);
    return reader.error();
}

// The kinds of pull and what breaks, by the names a save has them by, in
// their enums' order.
constexpr std::array<std::string_view, 4> kPullKinds = {"test", "competition", "repull",
                                                        "pull_off"};
static_assert(static_cast<std::size_t>(event::PullKind::kPullOff) + 1 == kPullKinds.size());
constexpr std::array<std::string_view, 5> kBreakages = {"", "bearings", "rod", "head_gasket",
                                                        "piston"};
static_assert(static_cast<std::size_t>(engine::Breakage::kPiston) + 1 == kBreakages.size());

// The enumerator `names` has `name` for; nothing for another name.
template <typename Enum, std::size_t Count>
std::optional<Enum> named(const std::array<std::string_view, Count>& names, std::string_view name) {
    const auto at = std::ranges::find(names, name);
    if (at == names.end()) {
        return std::nullopt;
    }
    return static_cast<Enum>(at - names.begin());
}

// A line of the event under way; nothing if it is broken.
std::optional<field::LogEntry> read_line(const toml::node& node) {
    const toml::table* line = node.as_table();
    if (line == nullptr) {
        return std::nullopt;
    }
    field::LogEntry entry;
    if (const std::optional<std::int64_t> deciding =
            line->at_path("deciding").value<std::int64_t>()) {
        const std::optional<bool> keep = line->at_path("keep").value<bool>();
        if (!keep || *deciding < 0 || *deciding >= event::kMaxPullers) {
            return std::nullopt;
        }
        entry.deciding = static_cast<int>(*deciding);
        entry.keep = *keep;
        return entry;
    }
    const auto integer = [&](std::string_view key, std::int64_t missing) {
        return line->at_path(key).value<std::int64_t>().value_or(missing);
    };
    const auto flag = [&](std::string_view key) {
        return line->at_path(key).value<bool>().value_or(false);
    };
    const std::int64_t puller = integer("puller", -1);
    const auto kind = named<event::PullKind>(
        kPullKinds, line->at_path("kind").value<std::string_view>().value_or("none"));
    const auto breakage = named<engine::Breakage>(
        kBreakages, line->at_path("breakage").value<std::string_view>().value_or(""));
    const std::int64_t round = integer("round", 0);
    const std::int64_t gear = integer("gear", 0);
    const std::int64_t moved_back = integer("moved_back", 0);
    entry.reached_m = line->at_path("reached_m").value<double>().value_or(0.0);
    entry.wear_after = line->at_path("wear").value<double>().value_or(0.0);
    constexpr std::int64_t kMost = 1000;
    if (puller < 0 || puller >= event::kMaxPullers || !kind || !breakage || round < 0 ||
        round > kMost || gear < -kMost || gear > kMost || moved_back < 0 || moved_back > kMost ||
        !std::isfinite(entry.reached_m) || !std::isfinite(entry.wear_after) ||
        entry.wear_after < 0.0) {
        return std::nullopt;
    }
    entry.pull = {.puller = static_cast<int>(puller),
                  .kind = *kind,
                  .pull_off_round = static_cast<int>(round)};
    entry.breakage = *breakage;
    entry.gear = static_cast<int>(gear);
    entry.moved_back = static_cast<int>(moved_back);
    entry.disqualified = flag("disqualified");
    entry.withdrew = flag("withdrew");
    entry.hooked_on = flag("hooked_on");
    entry.left_mid_pull = flag("left_mid_pull");
    return entry;
}

// The event under way (none if it is not there) into `save.started`; the
// error if it is broken.
std::optional<LoadError> read_started(const toml::table& root, std::string_view source,
                                      std::int64_t version, SeasonSave& save) {
    if (!root.at_path("started")) {
        return std::nullopt;
    }
    SavedEvent started;
    detail::Reader reader{root, source};
    started.start_y_m = reader.number("started.start_y_m");
    started.tuning.ballast_position = reader.number("started.tuning.ballast_position");
    started.tuning.rear_tire_pressure_bar = reader.number("started.tuning.rear_tire_pressure_bar");
    if (std::optional<LoadError> error =
            read_later_tuning(reader, version, "started.tuning", started.tuning)) {
        return error;
    }
    if (!std::isfinite(started.start_y_m)) {
        return detail::make_error(source, "started.start_y_m", "must be a finite number");
    }
    if (std::optional<LoadError> error = tuning_error(started.tuning, source, "started.tuning")) {
        return error;
    }
    if (std::optional<LoadError> error =
            read_upgrades(root, source, "started.upgrades", started.upgrades)) {
        return error;
    }
    if (std::optional<LoadError> error =
            read_choices(root, source, "started.choices", started.choices)) {
        return error;
    }
    const toml::array* trials = root.at_path("started.trials").as_array();
    if (trials == nullptr || trials->size() > field::kMaxTrials) {
        return detail::make_error(source, "started.trials", "must list the trial pulls' distances");
    }
    for (const toml::node& node : *trials) {
        const std::optional<double> reached_m = node.value<double>();
        if (!reached_m || !std::isfinite(*reached_m)) {
            return detail::make_error(source, "started.trials", "every distance must be a number");
        }
        started.trials.push_back(*reached_m);
    }
    const toml::array* log = root.at_path("started.log").as_array();
    if (log == nullptr || log->size() > field::kMaxLog) {
        return detail::make_error(source, "started.log", "must list the event's pulls");
    }
    for (const toml::node& node : *log) {
        const std::optional<field::LogEntry> entry = read_line(node);
        if (!entry) {
            return detail::make_error(source, "started.log",
                                      "every line needs a puller and the kind of pull, or who "
                                      "decides and whether they keep");
        }
        started.log.push_back(*entry);
    }
    save.started = std::move(started);
    return std::nullopt;
}

Result<SeasonSave> read_save(const toml::table& root, std::string_view source) {
    detail::Reader reader{root, source};
    const std::int64_t version = reader.integer("version");
    SeasonSave save;
    save.season = reader.text("season");
    const std::string seed = reader.text("seed");
    save.tuning.ballast_position = reader.number("tuning.ballast_position");
    save.tuning.rear_tire_pressure_bar = reader.number("tuning.rear_tire_pressure_bar");
    if (const std::optional<LoadError>& error = reader.error()) {
        return *error;
    }
    if (version < kBeforeTheGarage || version > kSeasonSaveVersion) {
        return detail::make_error(source, "version",
                                  "must be from " + std::to_string(kBeforeTheGarage) + " to " +
                                      std::to_string(kSeasonSaveVersion));
    }
    if (std::optional<LoadError> error =
            read_later_tuning(reader, version, "tuning", save.tuning)) {
        return *error;
    }
    if (version > kBeforeTheGarage) {
        SavedCareer career;
        if (const std::optional<LoadError> error = read_career(root, source, version, career)) {
            return *error;
        }
        save.career = std::move(career);
    }
    if (std::optional<LoadError> error = tuning_error(save.tuning, source, "tuning")) {
        return *error;
    }
    const std::optional<std::uint64_t> parsed = parse_seed(seed);
    if (!parsed) {
        return detail::make_error(source, "seed", "must be a whole number of 0 or more");
    }
    save.seed = *parsed;
    if (std::optional<LoadError> error = read_field_wear(root, source, save)) {
        return *error;
    }
    if (std::optional<LoadError> error = read_started(root, source, version, save)) {
        return *error;
    }

    const toml::node_view<const toml::node> events = root.at_path("events");
    if (!events) {
        return save;
    }
    const toml::array* list = events.as_array();
    if (list == nullptr) {
        return detail::make_error(source, "events", "must be an array of tables");
    }
    for (const toml::node& node : *list) {
        const toml::table* event = node.as_table();
        const toml::array* standings =
            event != nullptr ? event->at_path("standings").as_array() : nullptr;
        if (standings == nullptr || standings->empty()) {
            return detail::make_error(source, "events", "every event needs its standings");
        }
        std::vector<event::Standing>& lines = save.events.emplace_back();
        for (const toml::node& line : *standings) {
            const std::optional<event::Standing> standing = read_standing(line);
            if (!standing) {
                return detail::make_error(
                    source, "events.standings",
                    "every line needs a puller (0 or more), a place (1 or more) and disqualified");
            }
            lines.push_back(*standing);
        }
    }
    return save;
}

// What is bought and fitted on a tractor, by name, as TOML keys.
std::string bought(const std::vector<SavedUpgrade>& upgrades,
                   const std::vector<SavedChoice>& choices) {
    std::string out;
    out += "upgrades = [\n";
    for (const SavedUpgrade& upgrade : upgrades) {
        out += "    { name = " + toml_string(upgrade.name) +
               ", level = " + std::to_string(upgrade.level) + " },\n";
    }
    out += "]\n";
    out += "choices = [\n";
    for (const SavedChoice& choice : choices) {
        out += "    { name = " + toml_string(choice.name) +
               ", fitted = " + toml_string(choice.fitted) + ", owned = [";
        for (std::size_t i = 0; i < choice.owned.size(); ++i) {
            out += (i == 0 ? "" : ", ") + toml_string(choice.owned[i]);
        }
        out += "] },\n";
    }
    out += "]\n";
    return out;
}

// A tractor's model, paint, upgrades and choices, by name, as TOML keys.
std::string parts(const std::optional<SavedLook>& look, const std::vector<SavedUpgrade>& upgrades,
                  const std::vector<SavedChoice>& choices, const std::vector<SavedWear>& wear) {
    // Neither for a tractor from before the dealers: the dealer's first model
    // (data::career_from_names), not one still to buy (a model of "").
    std::string out;
    if (look) {
        out += "model = " + toml_string(look->model) + "\n";
        out += "paint = " + toml_string(look->paint) + "\n";
    }
    out += bought(upgrades, choices);
    out += "engine_wear = [\n";
    for (const SavedWear& engine : wear) {
        out += "    { engine = " + toml_string(engine.engine) + ", wear = " + exact(engine.wear) +
               ", lasting = " + exact(engine.lasting) + " },\n";
    }
    out += "]\n";
    return out;
}

// A tuning as TOML keys.
std::string tuning_keys(const vehicle::Tuning& tuning) {
    std::string out;
    out += "ballast_position = " + exact(tuning.ballast_position) + "\n";
    out += "rear_tire_pressure_bar = " + exact(tuning.rear_tire_pressure_bar) + "\n";
    out += "hitch_height_m = " + exact(tuning.hitch_height_m) + "\n";
    out += "fuel_curve = " + exact(tuning.fuel_curve) + "\n";
    out += "wastegate = " + exact(tuning.wastegate) + "\n";
    out += "water = " + exact(tuning.water) + "\n";
    out += "map = " + exact(tuning.map) + "\n";
    out += "mixture = " + exact(tuning.mixture) + "\n";
    return out;
}

// Each scored event's standings.
std::string scored_events(const std::vector<std::vector<event::Standing>>& events) {
    std::string out;
    for (const std::vector<event::Standing>& standings : events) {
        out += "\n[[events]]\nstandings = [\n";
        for (const event::Standing& s : standings) {
            out += "    { puller = " + std::to_string(s.puller) +
                   ", place = " + std::to_string(s.place) +
                   ", disqualified = " + (s.disqualified ? "true" : "false") +
                   (s.guest ? ", guest = true" : "") + (s.withdrawn ? ", withdrawn = true" : "") +
                   (s.did_not_start ? ", did_not_start = true" : "") + " },\n";
        }
        out += "]\n";
    }
    return out;
}

// The event under way, as read_started() reads it.
std::string started_event(const SavedEvent& started) {
    std::string out = "\n[started]\n";
    out += "start_y_m = " + exact(started.start_y_m) + "\n";
    out += bought(started.upgrades, started.choices);
    out += "trials = [";
    for (std::size_t i = 0; i < started.trials.size(); ++i) {
        out += (i == 0 ? "" : ", ") + exact(started.trials[i]);
    }
    out += "]\nlog = [\n";
    for (const field::LogEntry& e : started.log) {
        if (e.deciding >= 0) {
            out += "    { deciding = " + std::to_string(e.deciding) +
                   ", keep = " + (e.keep ? "true" : "false") + " },\n";
            continue;
        }
        out += "    { puller = " + std::to_string(e.pull.puller) +
               ", kind = " + toml_string(kPullKinds.at(static_cast<std::size_t>(e.pull.kind))) +
               ", round = " + std::to_string(e.pull.pull_off_round) +
               ", reached_m = " + exact(e.reached_m) + ", gear = " + std::to_string(e.gear) +
               ", wear = " + exact(e.wear_after);
        if (e.breakage != engine::Breakage::kNone) {
            out +=
                ", breakage = " + toml_string(kBreakages.at(static_cast<std::size_t>(e.breakage)));
        }
        if (e.moved_back != 0) {
            out += ", moved_back = " + std::to_string(e.moved_back);
        }
        out += std::string{e.disqualified ? ", disqualified = true" : ""} +
               (e.withdrew ? ", withdrew = true" : "") + (e.hooked_on ? ", hooked_on = true" : "") +
               (e.left_mid_pull ? ", left_mid_pull = true" : "") + " },\n";
    }
    out += "]\n\n[started.tuning]\n";
    return out + tuning_keys(started.tuning);
}

}  // namespace

std::string write_season_save(const SeasonSave& save) {
    std::string out = "# A saved season (tp::data::SeasonSave): the events pulled so far.\n";
    out += "version = " + std::to_string(kSeasonSaveVersion) + "\n";
    out += "season = " + toml_string(save.season) + "\n";
    out += "seed = \"" + std::to_string(save.seed) + "\"\n";
    out += "wear = [";
    for (std::size_t i = 0; i < save.wear.size(); ++i) {
        out += (i == 0 ? "" : ", ") + exact(save.wear[i]);
    }
    out += "]\n";
    out += "lasting = [";
    for (std::size_t i = 0; i < save.lasting.size(); ++i) {
        out += (i == 0 ? "" : ", ") + exact(save.lasting[i]);
    }
    out += "]\n";
    out += "\n[tuning]\n";
    out += tuning_keys(save.tuning);
    const SavedCareer career = save.career.value_or(SavedCareer{});
    out += "\n[career]\n";
    out += "money_eur = " + std::to_string(career.money_eur) + "\n";
    out += "class = " + toml_string(career.class_name) + "\n";
    out += "level = " + toml_string(career.level_name) + "\n";
    out += "unlocked = " + toml_string(career.unlocked_class) + "\n";
    out += "unlocked_level = " + toml_string(career.unlocked_level) + "\n";
    out += "seasons_on_level = " + std::to_string(career.seasons_on_level) + "\n";
    out += std::string{"title_on_level = "} + (career.title_on_level ? "true" : "false") + "\n";
    out += std::string{"maintained = "} + (career.maintained ? "true" : "false") + "\n";
    out += std::string{"sponsored = "} + (career.sponsored ? "true" : "false") + "\n";
    out += parts(career.look, career.upgrades, career.choices, career.engine_wear);
    for (const SavedTractor& tractor : career.other_tractors) {
        out += "\n[[career.tractors]]\n";
        out += "class = " + toml_string(tractor.class_name) + "\n";
        out += parts(tractor.look, tractor.upgrades, tractor.choices, tractor.engine_wear);
    }
    out += scored_events(save.events);
    if (save.started) {
        out += started_event(*save.started);
    }
    return out;
}

Result<SeasonSave> parse_season_save(std::string_view toml_text, std::string_view source_name) {
    return detail::parse_with<SeasonSave>(toml_text, source_name, read_save);
}

bool is_newer_season_save(std::string_view toml_text) {
    const toml::parse_result parsed = toml::parse(toml_text);
    if (!parsed) {
        return false;
    }
    const std::optional<std::int64_t> version = parsed.table()["version"].value<std::int64_t>();
    return version && *version > kSeasonSaveVersion;
}

}  // namespace tp::data
