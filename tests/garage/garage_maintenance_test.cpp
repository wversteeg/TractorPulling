#include "tp/core/garage/garage.hpp"

#include <gtest/gtest.h>

#include <optional>

#include "../engine/reference_engine.hpp"
#include "../rules/reference_class.hpp"
#include "../vehicle/reference_vehicle.hpp"

namespace tp::garage {
namespace {

// Two engines to choose from, and maintenance in three stages.
Catalogue wearing_catalogue() {
    Catalogue c;
    c.start_money_eur = 10'000;
    Choice& engines = c.choices[0];
    engines.slot = Slot::kEngine;
    engines.alternatives[0].engine = engine::testing::reference_params();
    engines.alternatives[1].engine = engine::testing::reference_params();
    engines.alternatives[1].cost_eur = 1000;
    engines.alternative_count = 2;
    c.choice_count = 1;
    c.maintenance.stages[0] = {.takes_off = 0.2, .cost_eur = 500};
    c.maintenance.stages[1] = {.takes_off = 0.5, .cost_eur = 1500};
    c.maintenance.stages[2] = {.takes_off = 0.8, .cost_eur = 4000};
    c.maintenance.stage_count = 3;
    c.maintenance.rebuild_cost_eur = 6000;
    c.maintenance.new_engine_cost_eur = 9000;
    c.maintenance.maintain_from = 0.3;
    c.maintenance.rivals_stage = 1;
    c.maintenance.new_engine_from = 0.5;
    return c;
}

// A deeper stage takes off more of the wear and costs more, never all of
// it.
TEST(GarageMaintenance, EachStageTakesOffMoreForMore) {
    const Catalogue catalogue = wearing_catalogue();
    Career career = new_career(catalogue);
    EXPECT_EQ(maintain(career, catalogue, 0), BuyError::kNotWorn) << "a fresh engine";
    career.engine_wear[0] = 0.4;
    EXPECT_EQ(maintain(career, catalogue, 3), BuyError::kNoSuchUpgrade);
    Career shallow = career;
    ASSERT_EQ(maintain(shallow, catalogue, 0), std::nullopt);
    EXPECT_DOUBLE_EQ(engine_wear(catalogue, shallow), 0.32);
    EXPECT_EQ(shallow.money_eur, 9500);
    ASSERT_EQ(maintain(career, catalogue, 2), std::nullopt);
    EXPECT_DOUBLE_EQ(engine_wear(catalogue, career), 0.08);
    EXPECT_GT(engine_wear(catalogue, career), 0.0) << "never all of it";
    EXPECT_EQ(career.money_eur, 6000);
    Career poor = new_career(catalogue);
    poor.engine_wear[0] = 0.4;
    poor.money_eur = 3999;
    EXPECT_EQ(maintain(poor, catalogue, 2), BuyError::kNotEnoughMoney);
    EXPECT_EQ(engine_wear(catalogue, poor), 0.4) << "unchanged";
    EXPECT_FALSE(poor.maintained) << "not maintained: free to try another stage";
}

// Once between events: a second maintenance waits for the next event.
TEST(GarageMaintenance, OnceBetweenEvents) {
    const Catalogue catalogue = wearing_catalogue();
    Career career = new_career(catalogue);
    career.engine_wear[0] = 0.4;
    ASSERT_EQ(maintain(career, catalogue, 0), std::nullopt);
    EXPECT_TRUE(career.maintained);
    EXPECT_EQ(maintain(career, catalogue, 2), BuyError::kMaintained);
    EXPECT_DOUBLE_EQ(engine_wear(catalogue, career), 0.32) << "unchanged";
    EXPECT_EQ(career.money_eur, 9500) << "nothing paid";
    after_event(career, catalogue, 0.42, 0);
    EXPECT_FALSE(career.maintained);
    EXPECT_EQ(maintain(career, catalogue, 0), std::nullopt) << "after the next event";
}

// Maintenance takes off a share of the wear since it was last maintained
// only: what it leaves lasts, so an engine maintained event after event
// still ages, and only a new engine is fresh.
TEST(GarageMaintenance, WhatMaintenanceLeavesLasts) {
    const Catalogue catalogue = wearing_catalogue();
    Career career = new_career(catalogue);
    career.money_eur = 1'000'000;
    double lasting = 0.0;
    for (int event = 0; event < 5; ++event) {
        const EngineWear before = engine_condition(catalogue, career);
        after_event(career, catalogue, before.wear + 0.1, 0);
        ASSERT_EQ(maintain(career, catalogue, 2), std::nullopt) << event;
        const EngineWear after = engine_condition(catalogue, career);
        EXPECT_DOUBLE_EQ(after.wear, before.wear + 0.1 * (1.0 - 0.8)) << event;
        EXPECT_EQ(after.lasting, after.wear)
            << "the deepest stage: what it leaves lasts, " << event;
        EXPECT_GT(after.lasting, lasting) << "ages event by event, " << event;
        lasting = after.lasting;
    }
    EXPECT_DOUBLE_EQ(lasting, 0.1);
    after_event(career, catalogue, lasting, 0);
    EXPECT_EQ(maintain(career, catalogue, 2), BuyError::kNotWorn) << "nothing it can take off";
    ASSERT_EQ(new_engine(career, catalogue), std::nullopt);
    EXPECT_EQ(engine_condition(catalogue, career).wear, 0.0);
    EXPECT_EQ(engine_condition(catalogue, career).lasting, 0.0);
    // A rebuild after a breakage is fresh too.
    career.engine_wear[0] = 0.3;
    career.engine_lasting[0] = 0.2;
    after_event(career, catalogue, 0.0, 1);
    EXPECT_EQ(engine_condition(catalogue, career).lasting, 0.0);
    // A new engine needs no maintenance first, and does not count as it.
    career.engine_wear[0] = 0.3;
    ASSERT_EQ(maintain(career, catalogue, 0), std::nullopt);
    EXPECT_EQ(new_engine(career, catalogue), std::nullopt);
    EXPECT_TRUE(career.maintained);
}

// Whichever stage is done, what lasts is what even the deepest stage leaves:
// a shallow stage ages the engine no more than a deep one, and leaves the
// rest of its wear for a deeper stage later.
TEST(GarageMaintenance, AShallowStageLeavesTheRestForADeeperOne) {
    const Catalogue catalogue = wearing_catalogue();
    Career shallow = new_career(catalogue);
    shallow.engine_wear[0] = 0.4;
    Career deep = shallow;
    ASSERT_EQ(maintain(shallow, catalogue, 0), std::nullopt);
    ASSERT_EQ(maintain(deep, catalogue, 2), std::nullopt);
    EXPECT_DOUBLE_EQ(engine_condition(catalogue, shallow).wear, 0.32);
    EXPECT_DOUBLE_EQ(engine_condition(catalogue, deep).wear, 0.08);
    EXPECT_DOUBLE_EQ(engine_condition(catalogue, shallow).lasting, 0.08);
    EXPECT_DOUBLE_EQ(engine_condition(catalogue, deep).lasting, 0.08) << "the same lasts";
    // After the next event the deep stage takes off what the shallow one
    // left, down to the same lasting wear and the rest of that.
    after_event(shallow, catalogue, 0.32, 0);
    ASSERT_EQ(maintain(shallow, catalogue, 2), std::nullopt);
    EXPECT_DOUBLE_EQ(engine_condition(catalogue, shallow).wear, 0.08 + 0.24 * 0.2);
    EXPECT_DOUBLE_EQ(engine_condition(catalogue, shallow).lasting, 0.08 + 0.24 * 0.2);
}

// Each engine keeps its own wear; a new one is fresh, at its price.
TEST(GarageMaintenance, EachEngineHasItsWearAndANewOneIsFresh) {
    const Catalogue catalogue = wearing_catalogue();
    Career career = new_career(catalogue);
    career.engine_wear = {0.3, 0.6};
    EXPECT_EQ(engine_wear(catalogue, career), 0.3);
    ASSERT_EQ(buy_alternative(career, catalogue, 0, 1), std::nullopt);
    EXPECT_EQ(engine_wear(catalogue, career), 0.6) << "the other engine";
    EXPECT_EQ(new_engine(career, catalogue), std::nullopt);
    EXPECT_EQ(engine_wear(catalogue, career), 0.0);
    EXPECT_EQ(career.engine_wear[0], 0.3) << "the engine not fitted keeps its wear";
    EXPECT_EQ(career.money_eur, 0);
    career.money_eur = 100'000;
    EXPECT_EQ(new_engine(career, catalogue), BuyError::kNotWorn) << "a fresh engine";
    EXPECT_EQ(career.money_eur, 100'000) << "nothing paid";
    career.engine_wear[1] = 0.2;
    career.money_eur = 0;
    EXPECT_EQ(new_engine(career, catalogue), BuyError::kNotEnoughMoney);
    EXPECT_EQ(new_engine(career, Catalogue{}), BuyError::kNoSuchUpgrade) << "no maintenance";
}

// After an event the engine stands as the event left it; each breakage
// costs a rebuild, paid whatever the money (what there is, when short).
TEST(GarageMaintenance, AfterAnEventTheBreakagesArePaid) {
    const Catalogue catalogue = wearing_catalogue();
    Career career = new_career(catalogue);
    EXPECT_EQ(after_event(career, catalogue, 0.12, 0), 0);
    EXPECT_EQ(engine_wear(catalogue, career), 0.12);
    EXPECT_EQ(after_event(career, catalogue, 0.0, 2), 10'000);
    EXPECT_EQ(career.money_eur, 0) << "the second rebuild took what was left";
    career.money_eur = -100;
    EXPECT_EQ(after_event(career, catalogue, 0.0, 1), 0) << "nothing to take, nothing given";
    EXPECT_EQ(career.money_eur, -100);
}

// A rival team maintains its engine between events once enough wear has
// built up since it was last maintained, at the rivals' stage, as the
// player's maintenance does, and fits a new one once its lasting wear is
// new_engine_from; a garage without maintenance leaves it as it is.
TEST(GarageMaintenance, RivalsMaintainOnceWorn) {
    const Maintenance m = wearing_catalogue().maintenance;
    EXPECT_EQ(rival_upkeep(m, {}).wear, 0.0);
    EXPECT_EQ(rival_upkeep(m, {.wear = 0.29, .lasting = 0.0}).wear, 0.29) << "not worn enough";
    EXPECT_EQ(rival_upkeep(m, {.wear = 0.6, .lasting = 0.4}).wear, 0.6)
        << "not enough worn since it was last maintained";
    const EngineWear half = rival_upkeep(m, {.wear = 0.3, .lasting = 0.0});
    EXPECT_DOUBLE_EQ(half.wear, 0.15) << "the second stage: half off";
    EXPECT_DOUBLE_EQ(half.lasting, 0.06) << "what the deepest stage would leave";
    const EngineWear aged = rival_upkeep(m, {.wear = 0.8, .lasting = 0.4});
    EXPECT_DOUBLE_EQ(aged.wear, 0.6) << "half of the wear above the lasting wear";
    EXPECT_DOUBLE_EQ(aged.lasting, 0.48);
    const EngineWear renewed = rival_upkeep(m, {.wear = 0.6, .lasting = 0.5});
    EXPECT_EQ(renewed.wear, 0.0) << "a new engine";
    EXPECT_EQ(renewed.lasting, 0.0);
    EXPECT_EQ(rival_upkeep(Maintenance{}, {.wear = 0.8, .lasting = 0.7}).wear, 0.8);
}

TEST(GarageMaintenance, RefusesNonsense) {
    const vehicle::Params tractor = vehicle::testing::reference_params();
    const rules::ClassRules class_rules = rules::testing::ntto_standard_3500();
    const auto error_with = [&](auto change) {
        Catalogue c;
        c.maintenance = wearing_catalogue().maintenance;
        change(c.maintenance);
        return validate(c, tractor, class_rules);
    };
    EXPECT_EQ(error_with([](Maintenance&) {}), std::nullopt);
    EXPECT_EQ(error_with([](Maintenance& m) { m.stages[1].takes_off = 0.1; }),
              ParamError::kMaintenance)
        << "takes off less than the stage before";
    EXPECT_EQ(error_with([](Maintenance& m) { m.stages[2].takes_off = 1.0; }),
              ParamError::kMaintenance)
        << "all of the wear";
    EXPECT_EQ(error_with([](Maintenance& m) { m.stages[2].cost_eur = 1500; }),
              ParamError::kMaintenance)
        << "costs no more than the stage before";
    EXPECT_EQ(error_with([](Maintenance& m) { m.rebuild_cost_eur = -1; }),
              ParamError::kMaintenance);
    EXPECT_EQ(error_with([](Maintenance& m) { m.stage_count = kMaxMaintenanceStages + 1; }),
              ParamError::kMaintenance);
    EXPECT_EQ(error_with([](Maintenance& m) { m.maintain_from = 0.0; }), ParamError::kMaintenance)
        << "maintained when fresh";
    EXPECT_EQ(error_with([](Maintenance& m) { m.maintain_from = 1.0; }), ParamError::kMaintenance)
        << "never maintained";
    EXPECT_EQ(error_with([](Maintenance& m) { m.rivals_stage = 3; }), ParamError::kMaintenance)
        << "no such stage";
    EXPECT_EQ(error_with([](Maintenance& m) { m.new_engine_from = 0.0; }), ParamError::kMaintenance)
        << "a new engine every time";
    EXPECT_EQ(error_with([](Maintenance& m) { m.new_engine_from = 1.0; }), ParamError::kMaintenance)
        << "never a new engine";
    // An engine that wears needs its maintenance: the tractor's own or one
    // the garage sells.
    vehicle::Params wearing = tractor;
    wearing.engine.durability = engine::Durability{
        .rev_limit_rad_s = 1.0e3, .boost_limit_pa = 5.0e5, .heat_limit_k = 333.15};
    EXPECT_EQ(validate(Catalogue{}, wearing, class_rules), ParamError::kMaintenance);
    Catalogue sells = wearing_catalogue();
    sells.maintenance = {};
    sells.choices[0].alternatives[1].engine = wearing.engine;
    EXPECT_EQ(validate(sells, tractor, class_rules), ParamError::kMaintenance);
}

}  // namespace
}  // namespace tp::garage
