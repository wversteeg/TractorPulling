#include "tp/data/crew/log_reading_loader.hpp"

#include <optional>
#include <string_view>

#include "../common/toml_reader.hpp"

namespace tp::data {

namespace {

struct FieldError {
    std::string_view field;
    std::string_view reason;
};

FieldError describe(crew::ReadingError error) {
    using crew::ReadingError;
    switch (error) {
        case ReadingError::kNotFinite:
            return {"log_reading", "all values must be finite"};
        case ReadingError::kShareInvalid:
            return {"log_reading", "every share must be in (0, 1]"};
        case ReadingError::kDistanceInvalid:
            return {"log_reading", "launch_m must be >= 0 and the other distances > 0"};
        case ReadingError::kBogNotBelowGovernor:
            return {"log_reading.bog_speed_share", "must be below governor_speed_share"};
    }
    return {"log_reading", "invalid"};
}

Result<crew::ReadingParams> read_log_reading(const toml::table& root, std::string_view source) {
    detail::Reader reader{root, source};
    const crew::ReadingParams params{
        .launch_m = reader.number("log_reading.launch_m"),
        .bog_speed_share = reader.number("log_reading.bog_speed_share"),
        .bog_min_m = reader.number("log_reading.bog_min_m"),
        .drowned_share = reader.number("log_reading.drowned_share"),
        .drowned_min_m = reader.number("log_reading.drowned_min_m"),
        .rich_share = reader.number("log_reading.rich_share"),
        .rich_min_m = reader.number("log_reading.rich_min_m"),
        .lean_min_m = reader.number("log_reading.lean_min_m"),
        .governor_speed_share = reader.number("log_reading.governor_speed_share"),
        .governor_pull_share = reader.number("log_reading.governor_pull_share"),
        .governor_min_m = reader.number("log_reading.governor_min_m"),
    };
    if (const std::optional<LoadError>& error = reader.error()) {
        return *error;
    }
    if (const auto error = crew::validate(params)) {
        const FieldError field_error = describe(*error);
        return detail::make_error(source, field_error.field, field_error.reason);
    }
    return params;
}

}  // namespace

Result<crew::ReadingParams> parse_log_reading(std::string_view toml_text,
                                              std::string_view source_name) {
    return detail::parse_with<crew::ReadingParams>(toml_text, source_name, &read_log_reading);
}

Result<crew::ReadingParams> load_log_reading(std::string_view path, const ReadFile& read) {
    return detail::load_file_with<crew::ReadingParams>(path, read, &read_log_reading);
}

}  // namespace tp::data
