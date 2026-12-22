#include "tp/data/engine/engine_loader.hpp"

#include "tp/core/engine/engine.hpp"
#include "tp/core/units/conversions.hpp"

#include <gtest/gtest.h>

#include <array>
#include <string>
#include <string_view>

namespace tp::data {
namespace {

using units::rpm_to_rad_s;

constexpr std::string_view kValidEngine = R"(
[engine]
inertia_kg_m2 = 1.5
idle_rpm = 800
rated_rpm = 2200
high_idle_rpm = 2400
stall_rpm = 450

[engine.friction]
constant_nm = 15.0
viscous_nm_per_1000_rpm = 10.0

[engine.turbo]
na_torque_fraction = 0.7
time_constant_s = 0.5
boost_onset_rpm = 1000
full_boost_rpm = 1600

[engine.torque_curve]
rpm = [700, 1400, 2500]
torque_nm = [300, 430, 290]
)";

// kValidEngine with the first occurrence of `from` replaced by `to`.
std::string with(std::string_view from, std::string_view to) {
    std::string text{kValidEngine};
    const auto pos = text.find(from);
    EXPECT_NE(pos, std::string::npos) << "test bug: '" << from << "' not found";
    if (pos != std::string::npos) {
        text.replace(pos, from.size(), to);
    }
    return text;
}

// The loader's error message, or a test failure if loading succeeded.
std::string error_of(std::string_view toml_text) {
    const auto result = parse_engine(toml_text, "test.toml");
    EXPECT_FALSE(result.ok());
    return result.ok() ? std::string{} : result.error().message;
}

TEST(EngineLoader, LoadsShippedReferenceEngine) {
    const auto result = load_engine(std::string{TP_DATA_DIR} + "/engines/farm_stock_light.toml");
    ASSERT_TRUE(result.ok()) << result.error().message;
    EXPECT_EQ(engine::validate(result.value()), std::nullopt);
    EXPECT_DOUBLE_EQ(result.value().full_load_torque_nm.max_y(), 400.0);
    // The boost gauge's full scale, in bar in the file.
    EXPECT_DOUBLE_EQ(result.value().full_boost_pressure_pa, units::bar_to_pa(1.0));
    EXPECT_EQ(result.value().cylinders, 4) << "a four, for its sound";
}

// The full boost pressure is only for a gauge: an engine may leave it out.
TEST(EngineLoader, TheFullBoostPressureIsOptional) {
    const auto result = parse_engine(kValidEngine, "test.toml");
    ASSERT_TRUE(result.ok()) << result.error().message;
    EXPECT_EQ(result.value().full_boost_pressure_pa, 0.0);
}

// The turbo stages after the first are optional, in rpm in the file.
TEST(EngineLoader, ReadsTheTurboStages) {
    const auto plain = parse_engine(kValidEngine, "test.toml");
    ASSERT_TRUE(plain.ok()) << plain.error().message;
    EXPECT_EQ(plain.value().later_stage_count, 0U);
    const std::string stages = R"(full_boost_rpm = 1600
full_boost_bar = 5.0

[[engine.turbo.stages]]
pressure_ratio = 2.0
boost_onset_rpm = 1200
full_boost_rpm = 1900
time_constant_s = 0.9)";
    const auto read = parse_engine(with("full_boost_rpm = 1600", stages), "test.toml");
    ASSERT_TRUE(read.ok()) << read.error().message;
    ASSERT_EQ(read.value().later_stage_count, 1U);
    const engine::TurboStage stage = read.value().later_stages.front();
    EXPECT_DOUBLE_EQ(stage.pressure_ratio, 2.0);
    EXPECT_DOUBLE_EQ(stage.boost_onset_omega_rad_s, units::rpm_to_rad_s(1200.0));
    EXPECT_DOUBLE_EQ(stage.full_boost_omega_rad_s, units::rpm_to_rad_s(1900.0));
    EXPECT_DOUBLE_EQ(stage.time_constant_s, 0.9);

    const auto spoilt = [&](std::string_view from, std::string_view to) {
        std::string text = stages;
        text.replace(text.find(from), from.size(), to);
        return error_of(with("full_boost_rpm = 1600", text));
    };
    const std::string field = "test.toml: engine.turbo.stages";
    EXPECT_NE(spoilt("time_constant_s = 0.9", "").find(field), std::string::npos);
    EXPECT_NE(spoilt("pressure_ratio = 2.0", "pressure_ratio = 0.9").find(field),
              std::string::npos);
    EXPECT_NE(spoilt("full_boost_bar = 5.0", "").find(field), std::string::npos);
    const std::string stage_text = stages.substr(stages.find("\n[["));
    EXPECT_NE(
        error_of(with("full_boost_rpm = 1600", stages + "\n" + stage_text + "\n" + stage_text))
            .find(field),
        std::string::npos)
        << "four stages";
}

// Methanol takes the water's place: with it the charge air needs none of
// the water's values, and refuses a water pump.
TEST(EngineLoader, ReadsMethanol) {
    const std::string section = R"(full_boost_rpm = 1600
full_boost_bar = 9.0

[engine.charge_air]
ambient_c = 20.0
atmosphere_pa = 101325.0
compressor_efficiency = 0.72
cooler_effectiveness = 0.0
core_soak_share = 0.0
core_time_constant_s = 15.0
displacement_l = 10.6
volumetric_efficiency = 0.9

[engine.charge_air.methanol]
fuel_per_air = 0.30
best_fuel_per_air = 0.20
burn_loss = 0.75
evaporating_share = 0.8

[engine.settings]
leanest_fuel_per_air = 0.18)";
    const auto read = parse_engine(with("full_boost_rpm = 1600", section), "test.toml");
    ASSERT_TRUE(read.ok()) << read.error().message;
    const auto methanol =
        read.value().charge_air.value_or(engine::ChargeAir{}).methanol.value_or(engine::Methanol{});
    EXPECT_DOUBLE_EQ(methanol.fuel_per_air, 0.30);
    EXPECT_DOUBLE_EQ(methanol.curve_fuel_per_air, 0.30);
    EXPECT_DOUBLE_EQ(methanol.best_fuel_per_air, 0.20);
    EXPECT_DOUBLE_EQ(methanol.burn_loss, 0.75);
    EXPECT_DOUBLE_EQ(methanol.evaporating_share, 0.8);
    EXPECT_DOUBLE_EQ(read.value().settings.leanest_fuel_per_air, 0.18);

    const auto spoilt = [&](std::string_view from, std::string_view to) {
        std::string text = section;
        text.replace(text.find(from), from.size(), to);
        return error_of(with("full_boost_rpm = 1600", text));
    };
    EXPECT_NE(spoilt("burn_loss = 0.75", "").find("engine.charge_air.methanol.burn_loss"),
              std::string::npos);
    EXPECT_NE(spoilt("displacement_l", "water_kg_s = 0.02\ndisplacement_l")
                  .find("test.toml: engine.charge_air"),
              std::string::npos);
    EXPECT_NE(spoilt("leanest_fuel_per_air = 0.18", "water_max_kg_s = 0.02")
                  .find("test.toml: engine.settings"),
              std::string::npos);
    EXPECT_NE(spoilt("leanest_fuel_per_air = 0.18", "leanest_fuel_per_air = 0.4")
                  .find("test.toml: engine.settings"),
              std::string::npos);
}

// The charge air is optional; read with its temperatures in °C, it needs
// the turbo's pressure; the shipped Supersport 4.5 t engines have it.
TEST(EngineLoader, ReadsTheChargeAir) {
    const auto plain = parse_engine(kValidEngine, "test.toml");
    ASSERT_TRUE(plain.ok()) << plain.error().message;
    EXPECT_FALSE(plain.value().charge_air.has_value());
    const std::string section = R"(full_boost_rpm = 1600
full_boost_bar = 3.0

[engine.charge_air]
ambient_c = 20.0
atmosphere_pa = 101325.0
compressor_efficiency = 0.72
cooler_effectiveness = 0.75
core_soak_share = 0.15
core_time_constant_s = 15.0
water_kg_s = 0.010
displacement_l = 8.36
volumetric_efficiency = 0.9
water_cooling_max_k = 30.0
drowned_torque_per_water = 4.0)";
    const auto read = parse_engine(with("full_boost_rpm = 1600", section), "test.toml");
    ASSERT_TRUE(read.ok()) << read.error().message;
    ASSERT_TRUE(read.value().charge_air.has_value());
    EXPECT_DOUBLE_EQ(read.value().charge_air.value_or(engine::ChargeAir{}).ambient_k, 293.15);
    EXPECT_DOUBLE_EQ(read.value().charge_air.value_or(engine::ChargeAir{}).displacement_m3,
                     8.36e-3);
    std::string no_pressure = section;
    no_pressure.replace(no_pressure.find("full_boost_bar = 3.0"), 20, "");
    EXPECT_NE(
        error_of(with("full_boost_rpm = 1600", no_pressure)).find("test.toml: engine.charge_air"),
        std::string::npos);
    std::string spoilt = section;
    spoilt.replace(spoilt.find("compressor_efficiency = 0.72"), 28, "compressor_efficiency = 1.5");
    EXPECT_NE(error_of(with("full_boost_rpm = 1600", spoilt)).find("engine.charge_air"),
              std::string::npos);
    const auto map_limit = parse_engine(
        with("full_boost_rpm = 1600", section + "\nmap_limit_c = 60.0\nmap_derate_per_k = 0.006"),
        "test.toml");
    ASSERT_TRUE(map_limit.ok()) << map_limit.error().message;
    EXPECT_DOUBLE_EQ(map_limit.value().charge_air.value_or(engine::ChargeAir{}).map_limit_k,
                     333.15);
    EXPECT_NE(error_of(with("full_boost_rpm = 1600", section + "\nmap_limit_c = 60.0"))
                  .find("engine.charge_air.map_limit_c"),
              std::string::npos)
        << "a limit without what it gives back";
    EXPECT_NE(error_of(with("full_boost_rpm = 1600", section + "\nmap_derate_per_k = 0.006"))
                  .find("engine.charge_air.map_limit_c"),
              std::string::npos)
        << "what it gives back without a limit";
    for (const char* name :
         {"supersport_4500_9l", "supersport_4500_8l", "pro_stock_8l", "super_stock_10l"}) {
        const auto shipped = load_engine(std::string{TP_DATA_DIR} + "/engines/" + name + ".toml");
        ASSERT_TRUE(shipped.ok()) << shipped.error().message;
        EXPECT_TRUE(shipped.value().charge_air.has_value()) << name;
    }
}

// How an engine wears is optional, read in its units: the boost limit in
// bar into pascal, the charge air's in degrees Celsius into kelvin; a
// negative rate, a rev limit of 0 or heat wear without a
// charge air model is rejected.
TEST(EngineLoader, ReadsTheDurability) {
    const auto plain = parse_engine(kValidEngine, "test.toml");
    ASSERT_TRUE(plain.ok()) << plain.error().message;
    EXPECT_FALSE(plain.value().durability.has_value());
    const std::string section = std::string{kValidEngine} + R"(
[engine.durability]
wear_per_full_load_s = 0.0005
rev_limit_rpm = 2400
wear_per_rev_share_s = 0.1
boost_limit_bar = 5.0
wear_per_bar_s = 0.0007
heat_limit_c = 40.0
wear_per_k_s = 0.0
break_per_wear = 1.7
)";
    const auto read = parse_engine(section, "test.toml");
    ASSERT_TRUE(read.ok()) << read.error().message;
    const engine::Durability d = read.value().durability.value_or(engine::Durability{});
    EXPECT_DOUBLE_EQ(d.boost_limit_pa, 5.0e5);
    EXPECT_DOUBLE_EQ(d.heat_limit_k, 313.15);
    EXPECT_DOUBLE_EQ(d.break_per_wear, 1.7);
    EXPECT_EQ(d.map_wear_gain, 0.0) << "an engine without a custom map";
    EXPECT_EQ(d.map_break_per_wear, 0.0);
    EXPECT_EQ(d.typical_pull_wear, 0.0);
    const auto mapped = parse_engine(section +
                                         "map_wear_gain = 1.0\nmap_break_per_wear = "
                                         "2.5\ntypical_pull_wear = 0.1\ntypical_boost_s = 5.5\n",
                                     "test.toml");
    ASSERT_TRUE(mapped.ok()) << mapped.error().message;
    const engine::Durability m = mapped.value().durability.value_or(engine::Durability{});
    EXPECT_EQ(m.map_wear_gain, 1.0);
    EXPECT_EQ(m.map_break_per_wear, 2.5);
    EXPECT_EQ(m.typical_pull_wear, 0.1);
    EXPECT_EQ(m.typical_boost_s, 5.5);
    std::string negative = section;
    negative.replace(negative.find("wear_per_bar_s = 0.0007"), 23, "wear_per_bar_s = -0.0007");
    EXPECT_NE(error_of(negative).find("test.toml: engine.durability"), std::string::npos);
    std::string no_rev_limit = section;
    no_rev_limit.replace(no_rev_limit.find("rev_limit_rpm = 2400"), 20, "rev_limit_rpm = 0");
    EXPECT_NE(error_of(no_rev_limit).find("engine.durability"), std::string::npos);
    std::string heat_without_charge_air = section;
    heat_without_charge_air.replace(heat_without_charge_air.find("wear_per_k_s = 0.0"), 18,
                                    "wear_per_k_s = 0.0001");
    EXPECT_NE(error_of(heat_without_charge_air).find("[engine.charge_air]"), std::string::npos);
    for (const char* name :
         {"supersport_4500_9l", "supersport_4500_9l_iced", "supersport_4500_8l",
          "supersport_4500_8l_iced", "pro_stock_8l", "pro_stock_8l_iced", "super_stock_10l"}) {
        const auto shipped = load_engine(std::string{TP_DATA_DIR} + "/engines/" + name + ".toml");
        ASSERT_TRUE(shipped.ok()) << shipped.error().message;
        EXPECT_TRUE(shipped.value().durability.has_value()) << name;
    }
}

// A bigger turbo's effect is optional (the engine takes no other turbo),
// read in its units: rpm per bar into rad/s per bar.
TEST(EngineLoader, ReadsWhatABiggerTurboDoes) {
    const auto none = parse_engine(kValidEngine, "test.toml");
    ASSERT_TRUE(none.ok()) << none.error().message;
    EXPECT_EQ(none.value().turbo_torque_gain_per_bar, 0.0);
    const auto bigger = parse_engine(
        with("full_boost_rpm = 1600",
             "full_boost_rpm = 1600\nfull_boost_bar = 3.0\n\n[engine.turbo.bigger]\n"
             "torque_gain_per_bar = 0.1\nspool_rpm_per_bar = 100\nlag_s_per_bar = 0.12"),
        "test.toml");
    ASSERT_TRUE(bigger.ok()) << bigger.error().message;
    EXPECT_DOUBLE_EQ(bigger.value().turbo_torque_gain_per_bar, 0.1);
    EXPECT_DOUBLE_EQ(bigger.value().turbo_spool_omega_per_bar_rad_s, units::rpm_to_rad_s(100.0));
    EXPECT_DOUBLE_EQ(bigger.value().turbo_lag_s_per_bar, 0.12);
}

// The cylinders are only for the engine's sound: an engine may leave them
// out (0, not known).
TEST(EngineLoader, TheCylindersAreOptional) {
    const auto none = parse_engine(kValidEngine, "test.toml");
    ASSERT_TRUE(none.ok()) << none.error().message;
    EXPECT_EQ(none.value().cylinders, 0);
    const auto six =
        parse_engine(with("stall_rpm = 450", "stall_rpm = 450\ncylinders = 6"), "test.toml");
    ASSERT_TRUE(six.ok()) << six.error().message;
    EXPECT_EQ(six.value().cylinders, 6);
}

TEST(EngineLoader, ConvertsToSiUnits) {
    const auto result = parse_engine(kValidEngine, "test.toml");
    ASSERT_TRUE(result.ok()) << result.error().message;
    const engine::Params& params = result.value();
    EXPECT_DOUBLE_EQ(params.inertia_kg_m2, 1.5);
    EXPECT_DOUBLE_EQ(params.idle_omega_rad_s, rpm_to_rad_s(800.0));
    EXPECT_DOUBLE_EQ(params.rated_omega_rad_s, rpm_to_rad_s(2200.0));
    EXPECT_DOUBLE_EQ(params.high_idle_omega_rad_s, rpm_to_rad_s(2400.0));
    EXPECT_EQ(params.max_high_idle_omega_rad_s, 0.0) << "left out: no stop";
    EXPECT_DOUBLE_EQ(params.stall_omega_rad_s, rpm_to_rad_s(450.0));
    EXPECT_DOUBLE_EQ(params.viscous_friction_nm_s_rad, 10.0 / rpm_to_rad_s(1000.0));
    EXPECT_DOUBLE_EQ(params.boost_onset_omega_rad_s, rpm_to_rad_s(1000.0));
    EXPECT_DOUBLE_EQ(params.full_load_torque_nm.min_x(), rpm_to_rad_s(700.0));
    EXPECT_DOUBLE_EQ(params.full_load_torque_nm.evaluate(rpm_to_rad_s(1400.0)), 430.0);
}

TEST(EngineLoader, ReadsTheCutOffsStop) {
    const auto result = parse_engine(
        with("stall_rpm = 450", "stall_rpm = 450\nmax_high_idle_rpm = 2500"), "test.toml");
    ASSERT_TRUE(result.ok()) << result.error().message;
    EXPECT_DOUBLE_EQ(result.value().max_high_idle_omega_rad_s, rpm_to_rad_s(2500.0));
}

TEST(EngineLoader, ReportsMissingFile) {
    const auto result = load_engine("/nonexistent/engine.toml");
    ASSERT_FALSE(result.ok());
    EXPECT_NE(result.error().message.find("/nonexistent/engine.toml"), std::string::npos);
}

TEST(EngineLoader, ReportsSyntaxErrorWithLocation) {
    const std::string message = error_of(with("inertia_kg_m2 = 1.5", "inertia_kg_m2 = = 1.5"));
    EXPECT_NE(message.find("test.toml:3:"), std::string::npos) << message;
}

TEST(EngineLoader, ReportsMissingField) {
    const std::string message = error_of(with("stall_rpm = 450", ""));
    EXPECT_NE(message.find("engine.stall_rpm: missing"), std::string::npos) << message;
}

TEST(EngineLoader, ReportsWrongType) {
    const std::string message = error_of(with("inertia_kg_m2 = 1.5", R"(inertia_kg_m2 = "1.5")"));
    EXPECT_NE(message.find("engine.inertia_kg_m2: missing or not a number"), std::string::npos)
        << message;
}

TEST(EngineLoader, RejectsNonsenseValues) {
    struct Case {
        std::string_view from;
        std::string_view to;
        std::string_view expected;
    };
    const std::array<Case, 18> cases = {{
        {"rated_rpm = 2200", "rated_rpm = 2390",
         "engine.rated_rpm: must be at least 25 rpm below high_idle_rpm"},
        {"stall_rpm = 450", "stall_rpm = 450\nmax_high_idle_rpm = 2300",
         "engine.max_high_idle_rpm: must not be below high_idle_rpm"},
        {"stall_rpm = 450", "stall_rpm = 450\nmax_high_idle_rpm = 2600",
         "engine.torque_curve.rpm: must span idle_rpm to high_idle_rpm and max_high_idle_rpm"},
        {"stall_rpm = 450", "stall_rpm = 450\ncylinders = -2",
         "engine.cylinders: must be a whole number from 0 to 16"},
        {"stall_rpm = 450", "stall_rpm = 450\ncylinders = 4.5", "engine.cylinders"},
        {"stall_rpm = 450", "stall_rpm = 450\ncylinders = 40", "engine.cylinders"},
        {"inertia_kg_m2 = 1.5", "inertia_kg_m2 = -1.5", "engine.inertia_kg_m2: must be > 0"},
        {"full_boost_rpm = 1600", "full_boost_rpm = 1600\nfull_boost_bar = -1.0",
         "engine.turbo.full_boost_bar: must not be negative"},
        {"full_boost_rpm = 1600",
         "full_boost_rpm = 1600\n\n[engine.turbo.bigger]\ntorque_gain_per_bar = -0.1",
         "engine.turbo.bigger: torque_gain_per_bar, spool_rpm_per_bar and lag_s_per_bar must not "
         "be negative"},
        {"idle_rpm = 800", "idle_rpm = 2300", "engine.idle_rpm: must be below rated_rpm"},
        {"stall_rpm = 450", "stall_rpm = 900", "engine.stall_rpm: must be below idle_rpm"},
        {"constant_nm = 15.0", "constant_nm = -1.0", "engine.friction: must not be negative"},
        {"na_torque_fraction = 0.7", "na_torque_fraction = 1.5", "engine.turbo.na_torque_fraction"},
        {"rpm = [700, 1400, 2500]", "rpm = [700, 700, 2500]",
         "engine.torque_curve: rpm must be strictly increasing"},
        {"rpm = [700, 1400, 2500]", "rpm = [900, 1400, 2500]",
         "engine.torque_curve.rpm: must span idle_rpm to high_idle_rpm"},
        {"torque_nm = [300, 430, 290]", "torque_nm = [300, -430, 290]",
         "engine.torque_curve.torque_nm: must not be negative"},
        {"torque_nm = [300, 430, 290]", "torque_nm = [300, 430]",
         "engine.torque_curve: rpm and torque_nm must have the same length"},
        {"torque_nm = [300, 430, 290]", R"(torque_nm = [300, "x", 290])",
         "engine.torque_curve.torque_nm: must contain only numbers"},
    }};
    for (const Case& c : cases) {
        const std::string message = error_of(with(c.from, c.to));
        EXPECT_NE(message.find(c.expected), std::string::npos)
            << "replacing '" << c.from << "': " << message;
        EXPECT_EQ(message.rfind("test.toml: ", 0), 0U) << message;
    }
}

}  // namespace
}  // namespace tp::data
