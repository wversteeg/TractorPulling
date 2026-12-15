#include "tp/core/field/field.hpp"
#include "tp/core/tire/tire.hpp"
#include "tp/core/track/track.hpp"
#include "tp/data/event/event_loader.hpp"
#include "tp/data/tire/tire_loader.hpp"
#include "tp/data/track/track_loader.hpp"
#include "tp/data/vehicle/tractor_loader.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <regex>
#include <span>
#include <sstream>
#include <string>
#include <vector>

namespace tp::data {
namespace {

const std::filesystem::path kDataDir{TP_DATA_DIR};

std::vector<std::filesystem::path> files_in(const char* directory) {
    std::vector<std::filesystem::path> out;
    for (const auto& entry : std::filesystem::directory_iterator{kDataDir / directory}) {
        if (entry.path().extension() == ".toml") {
            out.push_back(entry.path());
        }
    }
    std::ranges::sort(out);
    return out;
}

bool is_a_grade(const tire::Params& tire, double limit) {
    const std::span grades{tire.grades.limit.data(), tire.grades.count};
    return std::ranges::find(grades, limit) != grades.end();
}

// Every rival's grip, at every shipped event, the field's and the guests',
// is a grade of its tire, never a number of its own (P-44). A garage's
// level can only be a grade: Garage.TheTireUpgradeChoosesAGrade.
TEST(ShippedData, EveryRivalGripsAGradeOfItsTire) {
    for (const auto& path : files_in("events")) {
        const auto event = load_event(path);
        ASSERT_TRUE(event.ok()) << event.error().message;
        const EventDefinition& e = event.value();
        for (const field::Variation& variation : {e.variation, e.game.guest_variation}) {
            EXPECT_GE(variation.tire_grades.lowest, 0) << path << ": the rivals draw a grade";
            const std::optional<field::Field> drawn =
                field::generate(e.reference, variation, e.class_rules, event::kMaxPullers, e.seed);
            if (!drawn) {
                ADD_FAILURE() << path << ": no field";
                continue;
            }
            const field::Field& pullers = *drawn;
            for (int i = 0; i < pullers.count; ++i) {
                const tire::Params& tire =
                    pullers.pullers.at(static_cast<std::size_t>(i)).tractor.rear_tire;
                EXPECT_TRUE(is_a_grade(tire, tire.traction.limit))
                    << path << ": puller " << i << " grips " << tire.traction.limit;
            }
        }
    }
}

std::optional<std::string> rear_tire_file(const std::filesystem::path& tractor) {
    const std::ifstream in{tractor};
    std::stringstream text;
    text << in.rdbuf();
    const std::string s = text.str();
    std::smatch match;
    static const std::regex kRearTire{R"re(\nrear_tire = "([^"]+)")re"};
    if (!std::regex_search(s, match, kRearTire)) {
        return std::nullopt;
    }
    return std::filesystem::path{match[1].str()}.filename().string();
}

soil::Surface start_of(const std::filesystem::path& track_file) {
    const auto track = load_track(track_file);
    EXPECT_TRUE(track.ok());
    const auto ground = track.ok() ? track::Model::create(track.value().ground) : std::nullopt;
    EXPECT_TRUE(ground.has_value());
    return ground ? ground->surface_without_spots(0.0) : soil::Surface{};
}

// Tractors on the same tire, at the same grade, grip the same on every
// shipped track: the grip is the tire's and the track's, never the
// tractor's (P-44).
TEST(ShippedData, TheSameTireAndGradeGripTheSameOnEveryTractor) {
    constexpr double kLoad_n = 15000.0;
    constexpr double kGround_m_s = 2.0;
    constexpr double kWheel_m_s = 2.5;
    std::map<std::string, std::vector<std::filesystem::path>> by_tire;
    for (const auto& path : files_in("tractors")) {
        const std::optional<std::string> tire = rear_tire_file(path);
        ASSERT_TRUE(tire.has_value()) << path;
        by_tire[*tire].push_back(path);
    }
    int shared = 0;
    for (const auto& [tire_file, tractors] : by_tire) {
        const auto tire = load_tire(kDataDir / "tires" / tire_file);
        ASSERT_TRUE(tire.ok()) << tire.error().message;
        ASSERT_GT(tire.value().grades.count, 0U) << tire_file << " is made in grades";
        if (tractors.size() > 1) {
            ++shared;
        }
        for (const auto& tractor_file : tractors) {
            const auto tractor = load_tractor(tractor_file);
            ASSERT_TRUE(tractor.ok()) << tractor.error().message;
            for (std::size_t grade = 0; grade < tire.value().grades.count; ++grade) {
                const auto on_tractor = tire::with_grade(tractor.value().rear_tire, grade);
                const auto as_made = tire::with_grade(tire.value(), grade);
                ASSERT_TRUE(on_tractor.has_value() && as_made.has_value());
                for (const auto& track_file : files_in("tracks")) {
                    const soil::Surface surface = start_of(track_file);
                    EXPECT_EQ(
                        tire::traction(*on_tractor, kWheel_m_s, kGround_m_s, kLoad_n, surface)
                            .force_n,
                        tire::traction(*as_made, kWheel_m_s, kGround_m_s, kLoad_n, surface).force_n)
                        << tractor_file << " on " << track_file << ", grade " << grade + 1;
                }
            }
        }
    }
    EXPECT_GE(shared, 2) << "tires that several tractors share";
}

}  // namespace
}  // namespace tp::data
