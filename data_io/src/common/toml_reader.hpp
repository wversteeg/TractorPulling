#pragma once

// Internal helpers shared by the loaders: typed field access with error
// collection, curve tables, and file/text parsing with uniform messages.

#include "tp/core/math/curve.hpp"
#include "tp/data/files.hpp"
#include "tp/data/result.hpp"

#include <toml++/toml.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tp::data::detail {

[[nodiscard]] LoadError make_error(std::string_view source, std::string_view field,
                                   std::string_view reason);

// Reads typed values by dotted path and remembers the first failure, so a
// loader can read every field and check for errors once.
class Reader {
public:
    Reader(const toml::table& root, std::string_view source) : root_(&root), source_(source) {}

    double number(std::string_view path);
    // Absent is fine (nothing); present but not a number is an error.
    std::optional<double> optional_number(std::string_view path);
    [[nodiscard]] bool has(std::string_view path) const;
    std::int64_t integer(std::string_view path);
    std::string text(std::string_view path);
    /// The string at `path`; "" if there is none, an error if there is
    /// something else there.
    std::string optional_text(std::string_view path);
    // Absent is fine (nothing); present but not true or false is an error.
    std::optional<bool> optional_flag(std::string_view path);
    std::vector<double> numbers(std::string_view path);
    std::vector<std::string> texts(std::string_view path);

    // A curve stored as two parallel arrays, `<table>.<x_key>` and
    // `<table>.<y_key>`. x values are multiplied by `x_to_si` (e.g. rpm to
    // rad/s) before validation.
    std::optional<math::Curve> curve(std::string_view table, std::string_view x_key,
                                     std::string_view y_key, double x_to_si);

    void fail(std::string_view field, std::string_view reason);
    [[nodiscard]] const std::optional<LoadError>& error() const noexcept { return error_; }
    [[nodiscard]] std::string_view source() const noexcept { return source_; }

private:
    const toml::table* root_;
    std::string_view source_;
    std::optional<LoadError> error_;
};

[[nodiscard]] std::string describe(const toml::parse_error& error, std::string_view source);

template <typename T>
using TableLoader = Result<T> (*)(const toml::table& root, std::string_view source);

// Parses `toml_text` and hands the table to `read`, with `args` after the
// source name; a syntax error becomes "source:line:column: description".
// toml++ is built without exceptions (TOML_EXCEPTIONS=0,
// data_io/CMakeLists.txt): Godot's web export cannot catch any, so a syntax
// error must be a value on every platform.
template <typename Read, typename... Args>
[[nodiscard]] auto parse_then(std::string_view toml_text, std::string_view source, Read read,
                              Args&&... args)
    -> decltype(read(std::declval<const toml::table&>(), source, std::forward<Args>(args)...)) {
    const toml::parse_result parsed = toml::parse(toml_text, source);
    if (!parsed) {
        return LoadError{describe(parsed.error(), source)};
    }
    return read(parsed.table(), source, std::forward<Args>(args)...);
}

// Parses `toml_text` and hands the table to `load` (parse_then).
template <typename T>
Result<T> parse_with(std::string_view toml_text, std::string_view source, TableLoader<T> load) {
    return parse_then(toml_text, source, load);
}

template <typename T>
Result<T> load_file_with(std::string_view path, const ReadFile& read, TableLoader<T> load) {
    const std::string name{path};
    const std::optional<std::string> text = read(name);
    if (!text) {
        return LoadError{name + ": cannot open file"};
    }
    return parse_with<T>(*text, name, load);
}

}  // namespace tp::data::detail
