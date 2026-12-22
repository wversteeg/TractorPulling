#include "tp/core/soil/soil.hpp"
#include "tp/core/tire/tire.hpp"
#include "tp/core/track/track.hpp"
#include "tp/data/tire/tire_loader.hpp"
#include "tp/data/track/track_loader.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <numbers>
#include <stdexcept>
#include <string>

namespace tp::tire {
namespace {

Params shipped(const std::string& file) {
    const auto result = data::load_tire(std::string{TP_DATA_DIR} + "/tires/" + file);
    if (!result.ok()) {
        throw std::runtime_error(result.error().message);
    }
    return result.value();
}

// The Super Stock's puller tire (tires/super_stock_rear.toml) against the
// Pro Stock's cut radial (tires/pro_stock_radial_rear.toml), which pulls at
// the same weight. Loaded on first use, so a bad file fails these tests
// alone.
const Params& super_stock() {
    static const Params tire = shipped("super_stock_rear.toml");
    return tire;
}

const Params& radial() {
    static const Params tire = shipped("pro_stock_radial_rear.toml");
    return tire;
}

// A shipped track's ground at its start line, without its spots.
soil::Surface start_of(const std::string& file) {
    const auto track = data::load_track(std::string{TP_DATA_DIR} + "/tracks/" + file);
    if (!track.ok()) {
        throw std::runtime_error(track.error().message);
    }
    const auto ground = track::Model::create(track.value().ground);
    if (!ground) {
        throw std::runtime_error(file + ": no ground");
    }
    return ground->surface_without_spots(0.0);
}

constexpr std::array<const char*, 5> kTracks = {"dry_hard_clay.toml", "firm_loam.toml",
                                                "ideal_clay_sand.toml", "covered_heavy_clay.toml",
                                                "sandy_clay.toml"};

// One rear tire's load in a pull, and the class's speeds halfway down the
// track: the tractor at 43 km/h, the wheels at 104.
constexpr double kLoad_n = 20000.0;
constexpr double kGround_m_s = 12.0;
constexpr double kSpin_m_s = 17.0;

double pull_n(const Params& tire, double slip_speed_m_s, const soil::Surface& ground) {
    return traction(tire, kGround_m_s + slip_speed_m_s, kGround_m_s, kLoad_n, ground).force_n;
}

Params at_grade(const Params& tire, std::size_t grade) {
    const auto graded = with_grade(tire, grade);
    if (!graded) {
        throw std::runtime_error("no such grade");
    }
    return *graded;
}

// The class's limits (ETPC 2026 ch. 3): at most 788 mm of tread and 5400 mm
// round, measured unloaded at 0.7 bar: the 32" rim and the full section.
// The Supersport's puller tire is over that round. Wider than the Pro
// Stock's radial.
TEST(SuperStockTire, IsWithinTheClassLimits) {
    constexpr double kMostRound_m = 5.4;
    constexpr double kRimRadius_m = 0.4064;
    const auto round_m = [](const Params& tire) {
        return 2.0 * std::numbers::pi * (kRimRadius_m + tire.size.section_height_m);
    };
    EXPECT_LE(super_stock().size.section_width_m, 0.788);
    EXPECT_LE(round_m(super_stock()), kMostRound_m);
    EXPECT_GT(round_m(shipped("supersport_puller_rear.toml")), kMostRound_m);
    EXPECT_GT(super_stock().size.section_width_m, radial().size.section_width_m);
}

// At the class's wheel speed it holds more than the radial on every track,
// worn against worn and best against best. The edge is its grades', set for
// the class: see AtTheSameLimitItGainsOnlySpunFast.
TEST(SuperStockTire, HoldsMoreThanTheRadialAtTheClassesSpeed) {
    ASSERT_GT(super_stock().grades.count, 0U);
    const Params worst = at_grade(super_stock(), 0);
    const Params best = at_grade(super_stock(), super_stock().grades.count - 1);
    const Params radial_worst = at_grade(radial(), 0);
    const Params radial_best = at_grade(radial(), radial().grades.count - 1);
    for (const char* track : kTracks) {
        const soil::Surface ground = start_of(track);
        EXPECT_GT(pull_n(worst, kSpin_m_s, ground), pull_n(radial_worst, kSpin_m_s, ground))
            << track;
        EXPECT_GT(pull_n(best, kSpin_m_s, ground), pull_n(radial_best, kSpin_m_s, ground)) << track;
    }
}

// What the tire itself gives, both at the same traction limit: turning
// slowly the radial holds more, at 104 km/h at the wheel they are about
// even, and at 120 km/h, the class's fastest, it holds more on every track.
TEST(SuperStockTire, AtTheSameLimitItGainsOnlySpunFast) {
    constexpr double kLimit = 1.7;
    constexpr double kSlow_m_s = 3.0;
    constexpr double kFast_m_s = (120.0 / 3.6) - kGround_m_s;
    constexpr double kAboutEven = 0.02;
    Params ours = super_stock();
    Params theirs = radial();
    ours.traction.limit = kLimit;
    theirs.traction.limit = kLimit;
    for (const char* track : kTracks) {
        const soil::Surface ground = start_of(track);
        const auto against = [&](double slip_m_s) {
            return pull_n(ours, slip_m_s, ground) / pull_n(theirs, slip_m_s, ground);
        };
        EXPECT_LT(against(kSlow_m_s), 0.9) << track;
        EXPECT_NEAR(against(kSpin_m_s), 1.0, kAboutEven) << track;
        EXPECT_GT(against(kFast_m_s), 1.0) << track;
    }
}

// Wider, it floats better (Brixius' mobility number): it keeps more of its
// grip on a soft track than the radial does.
TEST(SuperStockTire, KeepsMoreOnASoftTrack) {
    const soil::Surface firm{.cone_index_pa = 1.5e6};
    const soil::Surface soft{.cone_index_pa = 0.4e6};
    const auto kept = [&](const Params& tire) {
        return pull_n(tire, kSpin_m_s, soft) / pull_n(tire, kSpin_m_s, firm);
    };
    EXPECT_GT(kept(super_stock()), kept(radial()));
}

// Its bars need to spin: turning slowly it has a good part less than at the
// class's wheel speed, where it is close to the most it can do.
TEST(SuperStockTire, PullsBestAtTheClassesWheelSpeed) {
    constexpr double kSlow_m_s = 3.0;
    constexpr int kFastest_m_s = 40;
    for (const char* track : kTracks) {
        const soil::Surface ground = start_of(track);
        double most_n = 0.0;
        for (int slip_m_s = 1; slip_m_s <= kFastest_m_s; ++slip_m_s) {
            most_n = std::max(most_n, pull_n(super_stock(), slip_m_s, ground));
        }
        const double class_speed_n = pull_n(super_stock(), kSpin_m_s, ground);
        EXPECT_GT(class_speed_n, 0.97 * most_n) << track;
        EXPECT_LT(pull_n(super_stock(), kSlow_m_s, ground), 0.85 * class_speed_n) << track;
    }
}

}  // namespace
}  // namespace tp::tire
