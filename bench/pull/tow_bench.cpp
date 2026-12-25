#include "tp/core/tow/tow.hpp"

#include <benchmark/benchmark.h>

namespace {

// The pickup's room before the pile: worked out every step from when the
// pull slows down until the tractor stands for it.
void BM_TowRoom(benchmark::State& state) {
    const tp::tow::Site site{.wait_x_m = 135.0,
                             .wait_out_m = 11.5,
                             .half_lane_m = 6.0,
                             .pile_from_x_m = 130.0,
                             .bay = {.x_m = -12.0, .y_m = -14.0, .heading_rad = 1.57}};
    tp::tow::Pose puller{.x_m = 110.0, .heading_rad = -0.3};
    for (auto _ : state) {
        benchmark::DoNotOptimize(puller);
        benchmark::DoNotOptimize(tp::tow::room_m(site, puller, 4.4));
    }
}
BENCHMARK(BM_TowRoom);

}  // namespace
