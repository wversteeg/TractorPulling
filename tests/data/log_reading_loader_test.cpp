#include "tp/data/crew/log_reading_loader.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

namespace tp::data {
namespace {

constexpr std::string_view kValid = R"(
[log_reading]
launch_m = 5.0
bog_speed_share = 0.8
bog_min_m = 12.0
drowned_share = 0.97
drowned_min_m = 10.0
rich_share = 0.9
rich_min_m = 11.0
lean_min_m = 9.0
governor_speed_share = 0.97
governor_pull_share = 0.8
governor_min_m = 20.0
)";

std::string with(std::string_view from, std::string_view to) {
    std::string text{kValid};
    const auto pos = text.find(from);
    EXPECT_NE(pos, std::string::npos) << "test bug: '" << from << "' not found";
    if (pos != std::string::npos) {
        text.replace(pos, from.size(), to);
    }
    return text;
}

std::string error_of(std::string_view toml_text) {
    const auto result = parse_log_reading(toml_text, "test.toml");
    EXPECT_FALSE(result.ok());
    return result.ok() ? std::string{} : result.error().message;
}

TEST(LogReadingLoader, LoadsTheShippedFile) {
    const auto result =
        load_log_reading(std::string{TP_DATA_DIR} + "/crew/log_reading.toml", read_from_disk);
    ASSERT_TRUE(result.ok()) << result.error().message;
    EXPECT_GT(result.value().bog_min_m, 0.0);
    EXPECT_LT(result.value().bog_speed_share, result.value().governor_speed_share);
}

TEST(LogReadingLoader, ReadsEveryValue) {
    const auto result = parse_log_reading(kValid, "test.toml");
    ASSERT_TRUE(result.ok()) << result.error().message;
    const crew::ReadingParams& p = result.value();
    EXPECT_EQ(p.launch_m, 5.0);
    EXPECT_EQ(p.bog_speed_share, 0.8);
    EXPECT_EQ(p.bog_min_m, 12.0);
    EXPECT_EQ(p.drowned_share, 0.97);
    EXPECT_EQ(p.drowned_min_m, 10.0);
    EXPECT_EQ(p.rich_share, 0.9);
    EXPECT_EQ(p.rich_min_m, 11.0);
    EXPECT_EQ(p.lean_min_m, 9.0);
    EXPECT_EQ(p.governor_speed_share, 0.97);
    EXPECT_EQ(p.governor_pull_share, 0.8);
    EXPECT_EQ(p.governor_min_m, 20.0);
}

TEST(LogReadingLoader, NamesTheFileAndFieldOfAnError) {
    const std::string missing = error_of(with("bog_min_m = 12.0\n", ""));
    EXPECT_NE(missing.find("test.toml"), std::string::npos) << missing;
    EXPECT_NE(missing.find("log_reading.bog_min_m"), std::string::npos) << missing;
    const std::string bog = error_of(with("bog_speed_share = 0.8", "bog_speed_share = 0.99"));
    EXPECT_NE(bog.find("log_reading.bog_speed_share"), std::string::npos) << bog;
    EXPECT_NE(error_of(with("launch_m = 5.0", "launch_m = -5.0")).find("launch_m"),
              std::string::npos);
    EXPECT_NE(error_of(with("drowned_share = 0.97", "drowned_share = 2.0")).find("share"),
              std::string::npos);
    EXPECT_NE(error_of(with("rich_share = 0.9\n", "")).find("log_reading.rich_share"),
              std::string::npos);
}

TEST(LogReadingLoader, AMissingFileIsAnError) {
    const auto result = load_log_reading("nowhere.toml", read_from_disk);
    ASSERT_FALSE(result.ok());
    EXPECT_NE(result.error().message.find("nowhere.toml"), std::string::npos);
}

}  // namespace
}  // namespace tp::data
