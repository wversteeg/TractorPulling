#include "tp/core/soil/soil.hpp"
#include "tp/core/tire/tire.hpp"
#include "tp/data/tire/tire_loader.hpp"

#include <gtest/gtest.h>

#include <cmath>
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

// The Pro Stock's cut radial (tires/pro_stock_radial_rear.toml) against
// the Supersport's puller tire (tires/supersport_puller_rear.toml), each
// under one rear tire's share of a 3500 kg tractor pulling, on a firm
// prepared track. Loaded on first use, so a bad file fails these tests
// alone.
const Params& radial() {
    static const Params tire = shipped("pro_stock_radial_rear.toml");
    return tire;
}

const Params& puller() {
    static const Params tire = shipped("supersport_puller_rear.toml");
    return tire;
}

constexpr double kLoad_n = 15000.0;
constexpr double kGround_m_s = 3.0;
const soil::Surface kFirm{.cone_index_pa = 1.5e6};

double pull_n(const Params& tire, double slip_speed_m_s, const soil::Surface& ground = kFirm) {
    return traction(tire, kGround_m_s + slip_speed_m_s, kGround_m_s, kLoad_n, ground).force_n;
}

// The class's limits (ETPC 2026 ch. 12): at most 650 mm wide and 5334 mm
// round, measured unloaded at 0.7 bar (the loaded rolling radius and the
// deflection; the tire's reference pressure is lower, so this is the most
// it can be); narrower than the Supersport's 775 mm puller tire.
TEST(RadialTire, IsWithinTheProStockLimits) {
    EXPECT_LE(radial().size.section_width_m, 0.65);
    const double unloaded_m = radial().size.radius_m + radial().size.deflection_m;
    EXPECT_LE(2.0 * std::numbers::pi * unloaded_m, 5.334);
    EXPECT_LT(radial().size.section_width_m, puller().size.section_width_m);
    EXPECT_EQ(radial().tread, Tread::kRadial);
}

// The radial's flat footprint and low bars bite at little slip: turning
// slowly it pulls harder than the puller tire, which needs to spin up.
TEST(RadialTire, BitesSoonerThanThePullerTire) {
    for (const double slip_m_s : {0.5, 1.0, 2.0}) {
        EXPECT_GT(pull_n(radial(), slip_m_s), pull_n(puller(), slip_m_s)) << slip_m_s << " m/s";
    }
}

// Spun fast, its lower bars throw less of the track: the puller tire pulls
// harder there, the more so on a loose track that lets the bars mill
// through.
TEST(RadialTire, GripsLessSpunFastThanThePullerTire) {
    soil::Surface loose = kFirm;
    loose.spin_hold = soil::kLooseSpinHold;
    for (const double slip_m_s : {15.0, 25.0}) {
        EXPECT_LT(pull_n(radial(), slip_m_s), pull_n(puller(), slip_m_s)) << slip_m_s << " m/s";
        EXPECT_LT(pull_n(radial(), slip_m_s, loose), pull_n(puller(), slip_m_s, loose))
            << slip_m_s << " m/s, loose";
    }
}

// Narrower and cut lower, it floats less on a soft track (Brixius'
// mobility number): under the same load it loses a larger share of its
// grip there than the puller tire does, spun alike.
TEST(RadialTire, ANarrowerTireLosesMoreOnASoftTrack) {
    const soil::Surface soft{.cone_index_pa = 0.4e6};
    constexpr double kSlip_m_s = 10.0;
    const double radial_kept = pull_n(radial(), kSlip_m_s, soft) / pull_n(radial(), kSlip_m_s);
    const double puller_kept = pull_n(puller(), kSlip_m_s, soft) / pull_n(puller(), kSlip_m_s);
    EXPECT_LT(radial_kept, puller_kept);
}

}  // namespace
}  // namespace tp::tire
