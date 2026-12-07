#include "tp/core/field/wear.hpp"

#include "tp/core/field/play.hpp"

#include <gtest/gtest.h>

#include <array>
#include <span>

#include "../engine/reference_engine.hpp"

namespace tp::field {
namespace {

engine::Params wearing() {
    engine::Params p = engine::testing::reference_params();
    p.durability = engine::Durability{.wear_per_full_load_s = 0.001,
                                      .rev_limit_rad_s = 1.0e3,
                                      .wear_per_rev_share_s = 0.0,
                                      .boost_limit_pa = 5.0e5,
                                      .wear_per_bar_s = 0.0,
                                      .heat_limit_k = 333.15,
                                      .wear_per_k_s = 0.0,
                                      .break_per_wear = 1.0};
    return p;
}

constexpr engine::Stress kTenSeconds{.full_load_s = 10.0};

TEST(FieldWear, AnEngineWithoutDurabilityNeitherWearsNorDraws) {
    math::SplitMix64 draws{1};
    const Worn worn = wear_pull(engine::testing::reference_params(), 0.3, kTenSeconds, draws);
    EXPECT_EQ(worn.wear_after, 0.3);
    EXPECT_EQ(worn.breakage, engine::Breakage::kNone);
    math::SplitMix64 untouched{1};
    EXPECT_EQ(draws.next(), untouched.next()) << "no draw taken";
}

TEST(FieldWear, APullAddsItsWearAndABreakageRebuildsTheEngine) {
    math::SplitMix64 draws{1};
    const Worn worn = wear_pull(wearing(), 0.0, kTenSeconds, draws);
    EXPECT_EQ(worn.breakage, engine::Breakage::kNone) << "a fresh engine, a light pull";
    EXPECT_DOUBLE_EQ(worn.wear_after, 0.01);
    // Worn out by this pull: it always breaks, and is rebuilt.
    const Worn broke = wear_pull(wearing(), 0.995, kTenSeconds, draws);
    EXPECT_EQ(broke.breakage, engine::Breakage::kBearings);
    EXPECT_EQ(broke.wear_after, 0.0);
}

TEST(FieldWear, AMissingWearIsAFreshEngine) {
    const std::array<double, 2> wear{0.2, 0.4};
    EXPECT_EQ(wear_of(wear, 1), 0.4);
    EXPECT_EQ(wear_of(wear, 2), 0.0);
    EXPECT_EQ(wear_of(wear, -1), 0.0);
    EXPECT_EQ(wear_of({}, 0), 0.0);
}

// An event of engines without a durability hashes as it always has; one
// whose engines wear hashes their wear and breakages too.
TEST(FieldWear, TheLogHashCountsWearOnlyWhereThereIsAny) {
    std::array<LogEntry, 1> log{};
    const std::uint64_t plain = log_hash(log);
    log[0].wear_after = 0.01;
    const std::uint64_t worn = log_hash(log);
    EXPECT_NE(worn, plain);
    log[0].breakage = engine::Breakage::kRod;
    EXPECT_NE(log_hash(log), worn);
}

}  // namespace
}  // namespace tp::field
