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
    return c;
}

// A deeper stage takes off more and costs more, never all of the wear; as
// often as paid for.
TEST(GarageMaintenance, EachStageTakesOffMoreForMore) {
    const Catalogue catalogue = wearing_catalogue();
    Career career = new_career(catalogue);
    EXPECT_EQ(maintain(career, catalogue, 0), BuyError::kNotWorn) << "a fresh engine";
    career.engine_wear[0] = 0.4;
    EXPECT_EQ(maintain(career, catalogue, 3), BuyError::kNoSuchUpgrade);
    ASSERT_EQ(maintain(career, catalogue, 1), std::nullopt);
    EXPECT_DOUBLE_EQ(engine_wear(catalogue, career), 0.2);
    EXPECT_EQ(career.money_eur, 8500);
    ASSERT_EQ(maintain(career, catalogue, 2), std::nullopt);
    EXPECT_DOUBLE_EQ(engine_wear(catalogue, career), 0.04);
    EXPECT_GT(engine_wear(catalogue, career), 0.0) << "never all of it";
    EXPECT_EQ(career.money_eur, 4500);
    career.money_eur = 3999;
    EXPECT_EQ(maintain(career, catalogue, 2), BuyError::kNotEnoughMoney);
    EXPECT_DOUBLE_EQ(engine_wear(catalogue, career), 0.04) << "unchanged";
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

// A rival team maintains its engine between events once it is worn enough,
// at the rivals' stage; a garage without maintenance leaves it as it is.
TEST(GarageMaintenance, RivalsMaintainOnceWorn) {
    const Maintenance m = wearing_catalogue().maintenance;
    EXPECT_EQ(rival_upkeep(m, 0.0), 0.0);
    EXPECT_EQ(rival_upkeep(m, 0.29), 0.29) << "not worn enough yet";
    EXPECT_DOUBLE_EQ(rival_upkeep(m, 0.3), 0.15) << "the second stage: half off";
    EXPECT_DOUBLE_EQ(rival_upkeep(m, 0.8), 0.4);
    EXPECT_EQ(rival_upkeep(Maintenance{}, 0.8), 0.8);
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
