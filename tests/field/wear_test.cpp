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
    EXPECT_FALSE(breakdown_for(engine::testing::reference_params(), 0.3, draws).has_value());
    math::SplitMix64 untouched{1};
    EXPECT_EQ(draws.next(), untouched.next()) << "no draw taken";
    const Worn worn =
        worn_by(engine::testing::reference_params(), 0.3, run::Result{.stress = kTenSeconds});
    EXPECT_EQ(worn.wear_after, 0.3);
    EXPECT_EQ(worn.breakage, engine::Breakage::kNone);
}

// A counting pull's draw is taken before it, one per pull; the pull adds
// its wear, or what broke in it leaves the engine to be rebuilt.
TEST(FieldWear, APullAddsItsWearAndABreakageRebuildsTheEngine) {
    math::SplitMix64 draws{1};
    const std::optional<run::Breakdown> breakdown = breakdown_for(wearing(), 0.2, draws);
    ASSERT_TRUE(breakdown.has_value());
    const run::Breakdown drawn = breakdown.value_or(run::Breakdown{.wear_before = -1.0});
    EXPECT_EQ(drawn.wear_before, 0.2);
    math::SplitMix64 same{1};
    EXPECT_EQ(drawn.draw, same.uniform());
    const Worn worn = worn_by(wearing(), 0.0, run::Result{.stress = kTenSeconds});
    EXPECT_EQ(worn.breakage, engine::Breakage::kNone);
    EXPECT_DOUBLE_EQ(worn.wear_after, 0.01);
    const Worn broke = worn_by(
        wearing(), 0.5, run::Result{.stress = kTenSeconds, .breakage = engine::Breakage::kRod});
    EXPECT_EQ(broke.breakage, engine::Breakage::kRod);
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
