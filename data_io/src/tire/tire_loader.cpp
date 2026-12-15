#include "tp/data/tire/tire_loader.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "../common/toml_reader.hpp"
#include "tire_fields.hpp"

namespace tp::data {

namespace {

constexpr std::string_view kTable = "tire";
// Data files give the lug bearing in MPa, as cone index readings are.
constexpr double kPaPerMpa = 1.0e6;

// The optional [tire.pressure] table: without it the pressure is not set.
tire::Pressure read_pressure(detail::Reader& reader) {
    if (!reader.has("tire.pressure")) {
        return {};
    }
    return {
        .reference_bar = reader.number("tire.pressure.reference_bar"),
        .min_bar = reader.number("tire.pressure.min_bar"),
        .max_bar = reader.number("tire.pressure.max_bar"),
        .lug_squirm = reader.number("tire.pressure.lug_squirm"),
        // Optional: without them the squirm costs its share at any
        // speed, and the carcass rolls alike at any pressure.
        .squirm_speed_m_s = reader.optional_number("tire.pressure.squirm_speed_m_s").value_or(0.0),
        .carcass_loss = reader.optional_number("tire.pressure.carcass_loss").value_or(0.0)};
}

// The optional tread, by name: a farm tire's unless the file says
// otherwise. Only for drawing the tire.
tire::Tread read_tread(detail::Reader& reader) {
    if (!reader.has("tire.tread")) {
        return tire::Tread::kFarm;
    }
    const std::string tread = reader.text("tire.tread");
    if (tread == "cut") {
        return tire::Tread::kCut;
    }
    if (tread == "puller") {
        return tire::Tread::kPuller;
    }
    if (tread == "radial") {
        return tire::Tread::kRadial;
    }
    if (tread != "farm") {
        reader.fail("tire.tread", R"(must be "farm", "cut", "puller" or "radial")");
    }
    return tire::Tread::kFarm;
}

// The tire's grades (optional, [[tire.grades]], the worst first, each a
// name and its traction limit) and the one fitted (`tire.grade`, from 1),
// whose limit the tire has; without grades, the tire's one limit
// (`tire.traction.limit`). Never both: a grade's grip is set in one place.
void read_grades(const toml::table& root, detail::Reader& reader, tire::Params& params) {
    const toml::node_view<const toml::node> node = root.at_path("tire.grades");
    if (!node) {
        params.traction.limit = reader.number("tire.traction.limit");
        if (reader.has("tire.grade")) {
            reader.fail("tire.grade", "needs the tire's grades ([[tire.grades]])");
        }
        return;
    }
    const toml::array* grades = node.as_array();
    if (grades == nullptr || grades->empty() || grades->size() > tire::kMaxGrades) {
        reader.fail("tire.grades", "must list 1 to 12 grades, the worst first");
        return;
    }
    if (reader.has("tire.traction.limit")) {
        reader.fail("tire.traction.limit", "is its grade's (tire.grade) when it has grades");
        return;
    }
    for (std::size_t i = 0; i < grades->size(); ++i) {
        const toml::table* grade = (*grades)[i].as_table();
        const std::optional<double> limit =
            grade != nullptr ? grade->at_path("limit").value<double>() : std::nullopt;
        const std::optional<std::string> name =
            grade != nullptr ? grade->at_path("name").value<std::string>() : std::nullopt;
        if (!limit || !name || name->empty()) {
            reader.fail("tire.grades", "every grade needs its name and limit");
            return;
        }
        params.grades.limit.at(i) = *limit;
    }
    params.grades.count = grades->size();
    const std::int64_t fitted = reader.integer("tire.grade");
    if (fitted < 1 || std::cmp_greater(fitted, grades->size())) {
        reader.fail("tire.grade", "must be one of its grades, from 1");
        return;
    }
    params.traction.limit = params.grades.limit.at(static_cast<std::size_t>(fitted - 1));
}

Result<tire::Params> read_tire(const toml::table& root, std::string_view source) {
    detail::Reader reader{root, source};
    tire::Params params{
        .size = detail::read_tire_size(reader, kTable),
        .traction =
            {
                .limit = 0.0,
                .mobility_rate = reader.number("tire.traction.mobility_rate"),
                .slip_rate = reader.number("tire.traction.slip_rate"),
                // Optional: a tire that grips as much per unit of load
                // however hard it is pressed.
                .load_sensitivity =
                    reader.optional_number("tire.traction.load_sensitivity").value_or(0.0),
                .reference_load_n =
                    reader.optional_number("tire.traction.reference_load_n").value_or(0.0),
                // Optional: without them grip does not depend on how fast
                // the tread spins.
                .slow_spin_grip =
                    reader.optional_number("tire.traction.slow_spin_grip").value_or(1.0),
                .fast_spin_grip =
                    reader.optional_number("tire.traction.fast_spin_grip").value_or(1.0),
                .spin_speed_m_s =
                    reader.optional_number("tire.traction.spin_speed_m_s").value_or(1.0),
                .fall_speed_m_s =
                    reader.optional_number("tire.traction.fall_speed_m_s").value_or(0.0),
                // Optional: without them the tire's lugs always sink in.
                .lug_bearing_pa =
                    reader.optional_number("tire.traction.lug_bearing_mpa").value_or(0.0) *
                    kPaPerMpa,
                .unsunk_lug_grip =
                    reader.optional_number("tire.traction.unsunk_lug_grip").value_or(1.0),
            },
        .cornering = detail::read_cornering(reader, "tire.cornering"),
        .wheel_inertia_kg_m2 = reader.number("tire.wheel_inertia_kg_m2"),
        .min_reference_speed_m_s = reader.number("tire.min_reference_speed_m_s"),
        .pressure = read_pressure(reader),
        // Optional: without it the tire does not dig itself in.
        .digging =
            {
                .rate = reader.optional_number("tire.digging.rate").value_or(0.0),
                .escape_speed_m_s =
                    reader.optional_number("tire.digging.escape_speed_m_s").value_or(1.0),
            },
        .tread = read_tread(reader),
    };
    read_grades(root, reader, params);
    if (const std::optional<LoadError>& error = reader.error()) {
        return *error;
    }
    // The bars' shear of the track's cohesion comes with the tread, never
    // from the file; it needs the reference pressure's footprint.
    if (params.pressure.reference_bar > 0.0) {
        params.traction.shear_bite = tire::tread_shear_bite(params.tread);
    }
    if (const auto error = tire::validate(params)) {
        const detail::TireFieldError field_error = detail::describe(*error);
        return detail::make_error(source, detail::field_path(kTable, field_error.field),
                                  field_error.reason);
    }
    return params;
}

}  // namespace

Result<tire::Params> parse_tire(std::string_view toml_text, std::string_view source_name) {
    return detail::parse_with<tire::Params>(toml_text, source_name, &read_tire);
}

Result<tire::Params> load_tire(std::string_view path, const ReadFile& read) {
    return detail::load_file_with<tire::Params>(path, read, &read_tire);
}

Result<tire::Params> load_tire(const std::filesystem::path& path) {
    return load_tire(path.generic_string(), read_from_disk);
}

}  // namespace tp::data
