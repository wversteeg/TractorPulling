#include "tp/core/engine/engine.hpp"
#include "tp/core/units/conversions.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

#include "reference_engine.hpp"

namespace tp::engine {
namespace {

using testing::reference_params;
using units::rpm_to_rad_s;

constexpr double kDt_s = 0.001;
constexpr double kTilt = 0.15;

Params with_settings() {
    Params p = reference_params();
    p.full_boost_pressure_pa = units::bar_to_pa(3.0);
    p.settings = {.fuel_curve_tilt = kTilt, .wastegate_range = 0.4, .water_max_kg_s = 0.0};
    return p;
}

// The torque peak of the reference curve to its rated speed: the band the
// fuel curve tilts across.
double peak_rad_s(const Params& p) {
    const auto points = p.full_load_torque_nm.points();
    return std::ranges::max_element(points, [](const math::CurvePoint& a,
                                               const math::CurvePoint& b) { return a.y < b.y; })
        ->x;
}

// The curve's mean over `band`'s band (its torque peak to its rated speed).
double band_mean_nm(const Params& p, const Params& band) {
    constexpr int kSamples = 2000;
    const double low = peak_rad_s(band);
    const double high = band.rated_omega_rad_s;
    double sum = 0.0;
    for (int i = 0; i <= kSamples; ++i) {
        sum += p.full_load_torque_nm.evaluate(low + ((high - low) * i / kSamples));
    }
    return sum / (kSamples + 1);
}

TEST(EngineSettings, AreValidatedInTheirRanges) {
    EXPECT_EQ(validate(with_settings()), std::nullopt);
    const auto spoilt = [](int which) {
        Params p = with_settings();
        switch (which) {
            case 0:
                p.settings.fuel_curve_tilt = 1.0;
                break;
            case 1:
                p.settings.wastegate_range = -0.1;
                break;
            case 2:
                p.settings.wastegate_range = 1.0;
                break;
            case 3:
                p.settings.water_max_kg_s = 0.02;  // no charge air to cool
                break;
            case 4:
                p.boost_cap_pa = -1.0;
                break;
            case 5:
                p.settings.map_torque_gain = 1.0;
                break;
            case 6:
                p.map = 1.5;
                break;
            default:
                p.settings.fuel_curve_tilt = std::numeric_limits<double>::quiet_NaN();
                break;
        }
        return p;
    };
    constexpr int kSpoilt = 8;
    for (int which = 0; which < kSpoilt; ++which) {
        EXPECT_EQ(validate(spoilt(which)), ParamError::kSettingsInvalid) << which;
    }
    Params no_turbo = with_settings();
    no_turbo.full_boost_pressure_pa = 0.0;
    EXPECT_EQ(validate(no_turbo), ParamError::kSettingsInvalid) << "a wastegate on no turbo";
}

// The fuel curve moves torque between the ends of the band the engine
// works in, the torque peak to the rated speed, and adds none: the band's
// mean stays. To the top end, more at the rated speed and less at the
// peak; to the low end the other way round.
TEST(EngineSettings, TheFuelCurveMovesTorqueWithoutAddingAny) {
    const Params p = with_settings();
    const double mean_nm = band_mean_nm(p, p);
    const double peak = peak_rad_s(p);
    for (const double tilt : {-1.0, -0.5, 0.5, 1.0}) {
        const std::optional<Params> curved = with_fuel_curve(p, tilt);
        ASSERT_TRUE(curved.has_value()) << tilt;
        if (!curved) {
            continue;
        }
        EXPECT_NEAR(band_mean_nm(*curved, p), mean_nm, 0.002 * mean_nm) << tilt;
        const double top = curved->full_load_torque_nm.evaluate(p.rated_omega_rad_s) /
                           p.full_load_torque_nm.evaluate(p.rated_omega_rad_s);
        const double low =
            curved->full_load_torque_nm.evaluate(peak) / p.full_load_torque_nm.evaluate(peak);
        if (tilt > 0.0) {
            EXPECT_GT(top, 1.0) << tilt;
            EXPECT_LT(low, 1.0) << tilt;
        } else {
            EXPECT_LT(top, 1.0) << tilt;
            EXPECT_GT(low, 1.0) << tilt;
        }
        EXPECT_EQ(validate(*curved), std::nullopt);
    }
}

// Held to its range: a tilt past 1 is a tilt of 1; none, or an engine
// without the setting, gives the engine as it is, bit for bit.
TEST(EngineSettings, TheFuelCurveIsHeldToItsRange) {
    const Params p = with_settings();
    const auto at_rated = [&](double tilt) {
        const std::optional<Params> curved = with_fuel_curve(p, tilt);
        return curved ? curved->full_load_torque_nm.evaluate(p.rated_omega_rad_s) : 0.0;
    };
    EXPECT_EQ(at_rated(3.0), at_rated(1.0));
    EXPECT_EQ(at_rated(-3.0), at_rated(-1.0));
    const auto same = [](const std::optional<Params>& a, const Params& b) {
        if (!a) {
            return false;
        }
        const auto pa = a->full_load_torque_nm.points();
        const auto pb = b.full_load_torque_nm.points();
        return std::ranges::equal(pa, pb, [](const math::CurvePoint& x, const math::CurvePoint& y) {
            return x.x == y.x && x.y == y.y;
        });
    };
    EXPECT_TRUE(same(with_fuel_curve(p, 0.0), p));
    EXPECT_TRUE(same(with_fuel_curve(p, std::numeric_limits<double>::quiet_NaN()), p));
    const Params fixed = reference_params();
    EXPECT_TRUE(same(with_fuel_curve(fixed, 1.0), fixed));
}

// The wastegate caps the boost: it rises with the revs as the turbo's own
// and stops at the cap, so the torque at the top falls and the onset stays.
TEST(EngineSettings, TheWastegateCapsTheBoost) {
    Params capped = with_settings();
    capped.boost_cap_pa = units::bar_to_pa(1.5);
    EXPECT_DOUBLE_EQ(boost_cap_share(capped), 0.5);
    EXPECT_DOUBLE_EQ(boost_cap_share(with_settings()), 1.0) << "no cap";
    Params above = with_settings();
    above.boost_cap_pa = units::bar_to_pa(4.0);
    EXPECT_DOUBLE_EQ(boost_cap_share(above), 1.0) << "no more than the turbo makes";
    EXPECT_DOUBLE_EQ(capped_full_boost_pa(capped), units::bar_to_pa(1.5));
    EXPECT_DOUBLE_EQ(capped_full_boost_pa(above), above.full_boost_pressure_pa);

    const auto settled = [](const Params& p, double rpm) {
        State state = initial_state(p);
        Output out;
        for (int i = 0; i < 10000; ++i) {
            state.omega_rad_s = rpm_to_rad_s(rpm);
            out = step(state, p, {.throttle = 1.0}, kDt_s);
        }
        return std::pair{state.boost, out.combustion_torque_nm};
    };
    const auto [full_boost, full_nm] = settled(with_settings(), 1800.0);
    const auto [cap_boost, cap_nm] = settled(capped, 1800.0);
    EXPECT_NEAR(full_boost, 1.0, 1e-4);
    EXPECT_NEAR(cap_boost, 0.5, 1e-4);
    EXPECT_LT(cap_nm, full_nm);
    // Below the cap's share of exhaust energy (the boost's onset at 1000 rpm,
    // full at 1600), the cap changes nothing.
    EXPECT_EQ(settled(capped, 1200.0), settled(with_settings(), 1200.0));
    EXPECT_LT(settled_net_torque_nm(capped, rpm_to_rad_s(1800.0)),
              settled_net_torque_nm(with_settings(), rpm_to_rad_s(1800.0)));
}

// A custom map raises the whole full-load curve by its share of the most
// it adds, held to soft (0) and the sharpest (1), and says what it is set
// to for the wear; an engine without the setting, or the soft map, runs
// as it comes.
TEST(EngineSettings, ACustomMapRaisesTheTorqueByItsShare) {
    constexpr double kGain = 0.10;
    Params p = with_settings();
    p.settings.map_torque_gain = kGain;
    ASSERT_EQ(validate(p), std::nullopt);
    const auto at = [](const Params& e, double rpm) {
        return e.full_load_torque_nm.evaluate(rpm_to_rad_s(rpm));
    };
    for (const double map : {0.5, 1.0}) {
        const std::optional<Params> mapped = with_map(p, map);
        ASSERT_TRUE(mapped.has_value()) << map;
        const Params m = mapped.value_or(p);
        EXPECT_DOUBLE_EQ(m.map, map);
        for (const double rpm : {1200.0, 1800.0, 2100.0}) {
            EXPECT_NEAR(at(m, rpm), at(p, rpm) * (1.0 + (map * kGain)), 1e-9) << rpm;
        }
    }
    const std::optional<Params> sharpest = with_map(p, 3.0);
    ASSERT_TRUE(sharpest.has_value());
    EXPECT_DOUBLE_EQ(sharpest.value_or(p).map, 1.0) << "held to the sharpest";
    const std::optional<Params> soft = with_map(p, 0.0);
    ASSERT_TRUE(soft.has_value());
    EXPECT_EQ(soft.value_or(p).map, 0.0);
    EXPECT_EQ(at(soft.value_or(p), 1800.0), at(p, 1800.0));
    const Params plain = with_settings();
    const std::optional<Params> without = with_map(plain, 1.0);
    ASSERT_TRUE(without.has_value());
    EXPECT_EQ(without.value_or(p).map, 0.0) << "no custom map to set";
    EXPECT_EQ(at(without.value_or(p), 1800.0), at(plain, 1800.0));
}

}  // namespace
}  // namespace tp::engine
