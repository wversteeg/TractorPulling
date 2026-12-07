#pragma once

#include "tp/core/crew/log_reading.hpp"
#include "tp/data/files.hpp"
#include "tp/data/result.hpp"

#include <string_view>

namespace tp::data {

/// Loads and validates how the crew chief reads a data log (see
/// data/crew/log_reading.toml), reading through `read` (see files.hpp).
[[nodiscard]] Result<crew::ReadingParams> load_log_reading(std::string_view path,
                                                           const ReadFile& read);

/// As load_log_reading, from TOML text. `source_name` prefixes error
/// messages.
[[nodiscard]] Result<crew::ReadingParams> parse_log_reading(std::string_view toml_text,
                                                            std::string_view source_name);

}  // namespace tp::data
