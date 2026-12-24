#include "tp/core/pull/pull.hpp"

#include "tp/core/math/trig.hpp"

#include <algorithm>
#include <cmath>

namespace tp::pull {

std::optional<ParamError> validate(const Params& params) noexcept {
    if (vehicle::validate(params.tractor)) {
        return ParamError::kTractor;
    }
    if (sled::validate(params.sled)) {
        return ParamError::kSled;
    }
    if (track::validate(params.track)) {
        return ParamError::kTrack;
    }
    if (!std::isfinite(params.start_y_m)) {
        return ParamError::kStartPosition;
    }
    if (!collision::valid(params.solids)) {
        return ParamError::kSolids;
    }
    if (!terrain::valid(params.pile)) {
        return ParamError::kPile;
    }
    return std::nullopt;
}

Model::Model(const vehicle::Model& tractor, const track::Model& track,
             const Params& params) noexcept
    : tractor_(tractor),
      sled_(params.sled),
      track_(track),
      start_y_m_(params.start_y_m),
      solid_count_(params.solids.count),
      pile_(params.pile) {
    sled_start_m_ = initial_state(*this).sled.position_m;
    pile_.x_m += start_line_m();
    for (std::size_t i = 0; i < solid_count_; ++i) {
        solids_[i] = collision::box_of(params.solids.at[i]);
        solids_[i].x_m += start_line_m();
    }
}

std::optional<Model> Model::create(const Params& params) noexcept {
    if (validate(params)) {
        return std::nullopt;
    }
    const std::optional<vehicle::Model> tractor = vehicle::Model::create(params.tractor);
    const std::optional<track::Model> track = track::Model::create(params.track);
    if (!tractor || !track) {
        return std::nullopt;
    }
    return Model{*tractor, *track, params};
}

ChainForce chain_force(const sled::Chain& chain, const ChainEnd& hitch,
                       const ChainEnd& hook) noexcept {
    const double dx_m = hitch.x_m - hook.x_m;
    const double dy_m = hitch.y_m - hook.y_m;
    const double dz_m = hitch.z_m - hook.z_m;
    // sqrt is correctly rounded everywhere, so this stays deterministic.
    const double span_m = std::sqrt(dx_m * dx_m + dy_m * dy_m + dz_m * dz_m);
    if (span_m <= 0.0) {
        return {};
    }
    const ChainForce slack{.tension_n = 0.0,
                           .direction_x = dx_m / span_m,
                           .direction_y = dy_m / span_m,
                           .direction_z = dz_m / span_m};
    const double stretch_m = span_m - chain.length_m;
    if (stretch_m <= 0.0) {
        return slack;
    }
    const double stretch_rate_m_s =
        slack.direction_x * (hitch.velocity_x_m_s - hook.velocity_x_m_s) +
        slack.direction_y * (hitch.velocity_y_m_s - hook.velocity_y_m_s) +
        slack.direction_z * (hitch.velocity_z_m_s - hook.velocity_z_m_s);
    const double tension_n =
        chain.stiffness_n_per_m * stretch_m + chain.damping_n_s_per_m * stretch_rate_m_s;
    return {.tension_n = std::max(tension_n, 0.0),
            .direction_x = slack.direction_x,
            .direction_y = slack.direction_y,
            .direction_z = slack.direction_z};
}

namespace {

// At the start line the chain lies with a little slack: nothing pulls until
// the tractor moves.
constexpr double kStartSlack_m = 0.001;
constexpr double kSides = 2.0;

ChainEnd hitch_at(const Model& model, const State& state) noexcept {
    const chassis::Hitch hitch =
        chassis::hitch(model.tractor().params().chassis, state.tractor.chassis);
    return {.x_m = hitch.x_m,
            .y_m = hitch.y_m,
            .z_m = hitch.z_m,
            .velocity_x_m_s = hitch.velocity_x_m_s,
            .velocity_y_m_s = hitch.velocity_y_m_s,
            .velocity_z_m_s = hitch.velocity_z_m_s};
}

ChainEnd hook_at(const sled::Params& sled, const sled::State& state) noexcept {
    const sled::Hook hook = sled::hook(sled, state);
    return {.x_m = hook.x_m,
            .y_m = hook.y_m,
            .z_m = hook.z_m,
            .velocity_x_m_s = hook.velocity_x_m_s,
            .velocity_y_m_s = hook.velocity_y_m_s};
}

// An outline `behind_m` to `ahead_m` along `heading` from the point at
// `x_m`, `y_m`, which is on its middle line.
collision::Box outline(double x_m, double y_m, const math::SinCos& heading, double behind_m,
                       double ahead_m, double half_width_m) noexcept {
    const double middle_m = 0.5 * (ahead_m - behind_m);
    return {.x_m = x_m + middle_m * heading.cos,
            .y_m = y_m + middle_m * heading.sin,
            .heading = heading,
            .half_length_m = 0.5 * (ahead_m + behind_m),
            .half_width_m = half_width_m};
}

// Out of what the tractor has run into, and no further into it. Its outline
// `box` moves out with it: the heading only turns with the next step.
double stop_tractor(chassis::State& body, collision::Box& box, const Model& model,
                    const collision::Contact& contact, chassis::Obstacle obstacle) noexcept {
    obstacle.normal_x = contact.normal_x;
    obstacle.normal_y = contact.normal_y;
    obstacle.x_m = contact.x_m;
    obstacle.y_m = contact.y_m;
    const double impulse_n_s =
        chassis::stop_against(body, model.tractor().params().chassis, obstacle);
    body.position_m += contact.depth_m * contact.normal_x;
    body.lateral_position_m += contact.depth_m * contact.normal_y;
    box.x_m += contact.depth_m * contact.normal_x;
    box.y_m += contact.depth_m * contact.normal_y;
    return impulse_n_s;
}

void stop_at_the_solids(State& state, collision::Box& tractor, const Model& model) noexcept {
    for (const collision::Box& solid : model.solids()) {
        const std::optional<collision::Contact> contact = collision::contact(tractor, solid);
        if (contact) {
            stop_tractor(state.tractor.chassis, tractor, model, *contact, {});
        }
    }
}

void stop_at_the_sled(State& state, collision::Box& tractor, const Model& model) noexcept {
    const sled::Params& params = model.sled();
    sled::State& sled = state.sled;
    if (params.body.length_m <= 0.0) {
        return;
    }
    const collision::Box sled_outline = sled_box(params, sled);
    const std::optional<collision::Contact> contact = collision::contact(tractor, sled_outline);
    if (!contact) {
        return;
    }
    // On the chain the sled gives way along its own line, by its mass; held
    // or driving itself back it does not. Its sideways swing is left out.
    const double along =
        contact->normal_x * sled_outline.heading.cos + contact->normal_y * sled_outline.heading.sin;
    const double inverse_mass_per_kg = state.sled_mode == SledMode::kOnTheChain
                                           ? 1.0 / (params.frame_mass_kg + params.box_mass_kg)
                                           : 0.0;
    const double impulse_n_s =
        stop_tractor(state.tractor.chassis, tractor, model, *contact,
                     {.velocity_x_m_s = sled.velocity_m_s * sled_outline.heading.cos,
                      .velocity_y_m_s = sled.velocity_m_s * sled_outline.heading.sin,
                      .inverse_mass_per_kg = along * along * inverse_mass_per_kg});
    if (state.sled_mode == SledMode::kOnTheChain) {
        // Slowed, never pushed back: friction holds it.
        sled.velocity_m_s =
            std::max(sled.velocity_m_s - impulse_n_s * along * inverse_mass_per_kg, 0.0);
    }
}

// The sled drives itself back, but not into the tractor: it waits where
// going on would take it further into it.
void drive_back(State& state, const Model& model, double dt_s) noexcept {
    const sled::Params& params = model.sled();
    const sled::State before = state.sled;
    if (state.sled.berm_kg > 0.0) {
        state.left_berm = sled::heap(params, state.sled);
    }
    sled::drive_back(state.sled, params, model.sled_start_m(), model.start_y_m(), dt_s);
    if (params.body.length_m <= 0.0) {
        return;
    }
    const collision::Box tractor = tractor_box(model, state.tractor.chassis);
    const auto depth_m = [&](const sled::State& sled) {
        const std::optional<collision::Contact> contact =
            collision::contact(sled_box(params, sled), tractor);
        return contact ? contact->depth_m : 0.0;
    };
    const double next_m = depth_m(state.sled);
    if (next_m > 0.0 && next_m > depth_m(before)) {
        state.sled.position_m = before.position_m;
        state.sled.lateral_position_m = before.lateral_position_m;
        state.sled.heading_rad = before.heading_rad;
        state.sled.velocity_m_s = 0.0;
    }
}

// `mound` under a pair of tires `ahead_m` of the rear axle, their middles
// `half_track_m` to either side.
chassis::Rise rise_under(const terrain::Mound& mound, const chassis::State& body,
                         const math::SinCos& heading, double ahead_m,
                         double half_track_m) noexcept {
    const double x_m = body.position_m + ahead_m * heading.cos;
    const double y_m = body.lateral_position_m + ahead_m * heading.sin;
    const terrain::Spot left =
        terrain::spot(mound, x_m - half_track_m * heading.sin, y_m + half_track_m * heading.cos);
    const terrain::Spot right =
        terrain::spot(mound, x_m + half_track_m * heading.sin, y_m - half_track_m * heading.cos);
    const double slope_x = (left.slope_x + right.slope_x) / kSides;
    const double slope_y = (left.slope_y + right.slope_y) / kSides;
    const double forward = slope_x * heading.cos + slope_y * heading.sin;
    const double sideways = slope_y * heading.cos - slope_x * heading.sin;
    return {.height_m = (left.height_m + right.height_m) / kSides,
            .slope = forward,
            .rate_m_s = forward * body.velocity_m_s +
                        sideways * (body.lateral_velocity_m_s + ahead_m * body.yaw_rate_rad_s)};
}

chassis::Rise operator+(const chassis::Rise& a, const chassis::Rise& b) noexcept {
    return {.height_m = a.height_m + b.height_m,
            .slope = a.slope + b.slope,
            .rate_m_s = a.rate_m_s + b.rate_m_s};
}

// No part of a tractor `length_m` long touches the mound.
bool clear_of(const terrain::Mound& mound, const chassis::State& body, double length_m) noexcept {
    const double reach_m = terrain::reach_m(mound) + length_m;
    return mound.height_m <= 0.0 || std::abs(body.position_m - mound.x_m) > reach_m ||
           std::abs(body.lateral_position_m - mound.y_m) > reach_m;
}

}  // namespace

sled::Heap berm(const Model& model, const State& state) noexcept {
    return state.left_berm.mass_kg > 0.0 ? state.left_berm : sled::heap(model.sled(), state.sled);
}

chassis::Relief relief(const Model& model, const State& state) noexcept {
    const chassis::State& body = state.tractor.chassis;
    const chassis::Params& frame = model.tractor().params().chassis;
    const double length_m = frame.wheelbase_m + frame.rear_track_m;
    const bool lies = state.left_berm.mass_kg > 0.0 ||
                      (state.sled_mode != SledMode::kOnTheChain && state.sled.berm_kg > 0.0);
    const terrain::Mound berm_mound =
        lies ? sled::mound(model.sled(), berm(model, state)) : terrain::Mound{};
    const bool off_berm = clear_of(berm_mound, body, length_m);
    const bool off_pile = clear_of(model.pile(), body, length_m);
    if (off_berm && off_pile) {
        return {};
    }
    const math::SinCos heading = math::sin_cos_any(body.heading_rad);
    const double front_m = chassis::front_ahead_m(frame, body);
    chassis::Relief out;
    const auto add = [&](const terrain::Mound& mound) {
        out.rear = out.rear + rise_under(mound, body, heading, 0.0, frame.rear_track_m / kSides);
        out.front =
            out.front + rise_under(mound, body, heading, front_m, frame.front_track_m / kSides);
    };
    if (!off_berm) {
        add(berm_mound);
    }
    if (!off_pile) {
        add(model.pile());
    }
    return out;
}

collision::Box tractor_box(const Model& model, const chassis::State& body) noexcept {
    const vehicle::Footprint footprint = vehicle::footprint(model.tractor().params());
    return outline(body.position_m, body.lateral_position_m, math::sin_cos_any(body.heading_rad),
                   footprint.behind_m, footprint.ahead_m, footprint.half_width_m);
}

collision::Box sled_box(const sled::Params& sled, const sled::State& state) noexcept {
    return outline(state.position_m, state.lateral_position_m, math::sin_cos_any(state.heading_rad),
                   sled.body.length_m - sled.hook_ahead_of_wheels_m,
                   sled.hook_ahead_of_wheels_m - sled.body.front_behind_hook_m,
                   0.5 * sled.body.width_m);
}

collision::Solid parked(const vehicle::Params& tractor, double x_m, double y_m,
                        double heading_rad) noexcept {
    const vehicle::Footprint footprint = vehicle::footprint(tractor);
    const collision::Box box = outline(x_m, y_m, math::sin_cos_any(heading_rad), footprint.behind_m,
                                       footprint.ahead_m, footprint.half_width_m);
    return {.x_m = box.x_m,
            .y_m = box.y_m,
            .heading_rad = heading_rad,
            .length_m = 2.0 * box.half_length_m,
            .width_m = 2.0 * box.half_width_m};
}

ChainEnd hitch_end(const Model& model, const State& state) noexcept {
    return hitch_at(model, state);
}

ChainEnd hook_end(const Model& model, const State& state) noexcept {
    return hook_at(model.sled(), state.sled);
}

State initial_state(const Model& model) noexcept {
    State state{.tractor = vehicle::initial_state(model.tractor()), .sled = {}};
    state.tractor.chassis.lateral_position_m = model.start_y_m();
    state.sled.lateral_position_m = model.start_y_m();
    const sled::Params& sled = model.sled();
    const ChainEnd hitch = hitch_at(model, state);
    const double rise_m = hitch.z_m - sled.hook_height_m;
    const double laid_out_m = sled.chain.length_m - kStartSlack_m;
    const double reach_m = std::sqrt(std::max(laid_out_m * laid_out_m - rise_m * rise_m, 0.0));
    state.sled.position_m = hitch.x_m - reach_m - sled.hook_ahead_of_wheels_m;
    return state;
}

Output step(State& state, const Model& model, const vehicle::Input& input, double dt_s) noexcept {
    const sled::Params& sled = model.sled();
    Output out;
    out.chain = chain_force(sled.chain, hitch_at(model, state), hook_at(sled, state.sled));
    if (!state.hooked) {
        out.chain.tension_n = 0.0;
    }

    // Equal and opposite at the two ends, along the chain; the tractor and
    // the sled each feel it in their own frame.
    const double along_x_n = out.chain.tension_n * out.chain.direction_x;
    const double along_y_n = out.chain.tension_n * out.chain.direction_y;
    const double along_z_n = out.chain.tension_n * out.chain.direction_z;
    const math::SinCos heading = math::sin_cos_any(state.tractor.chassis.heading_rad);
    const chassis::Drawbar drawbar{.pull_n = along_x_n * heading.cos + along_y_n * heading.sin,
                                   .lift_n = -along_z_n,
                                   .side_n = along_x_n * heading.sin - along_y_n * heading.cos};
    const math::SinCos sled_heading = math::sin_cos_any(state.sled.heading_rad);
    const sled::HookForce hook{
        .forward_n = along_x_n * sled_heading.cos + along_y_n * sled_heading.sin,
        .up_n = along_z_n,
        .side_n = along_y_n * sled_heading.cos - along_x_n * sled_heading.sin};

    // The ground under each contact, by where it is along and across the
    // track. Along it the rear tires are taken at their axle and the front
    // tires a wheelbase ahead, the pan its distance ahead of the sled's
    // wheels: heading and pitch move them by centimetres, far less than the
    // soil changes over. Across it each rear side is half the rear track to
    // its side of the axle, the front pair and the pan ahead along their
    // heading: a spot under one side's wheels only is felt there.
    const track::Model& track = model.track();
    const chassis::State& body = state.tractor.chassis;
    const chassis::Params& frame = model.tractor().params().chassis;
    const double rear_axle_m = body.position_m - model.start_line_m();
    const double sled_wheels_m = state.sled.position_m - model.start_line_m();
    const double half_track_y_m = frame.rear_track_m / kSides * heading.cos;
    const vehicle::Ground tractor_ground{
        .rear_left = track.surface_at(rear_axle_m, body.lateral_position_m + half_track_y_m),
        .rear_right = track.surface_at(rear_axle_m, body.lateral_position_m - half_track_y_m),
        .front = track.surface_at(rear_axle_m + frame.wheelbase_m,
                                  body.lateral_position_m + frame.wheelbase_m * heading.sin),
        .relief = relief(model, state)};
    const sled::Ground sled_ground{
        .pan = track.surface_across(
            sled_wheels_m + sled.pan_ahead_of_wheels_m,
            state.sled.lateral_position_m + sled.pan_ahead_of_wheels_m * sled_heading.sin,
            sled::kPanHalfWidth_m),
        .wheels = track.surface_at(sled_wheels_m, state.sled.lateral_position_m)};

    out.tractor =
        vehicle::step(state.tractor, model.tractor(), input, tractor_ground, drawbar, dt_s);

    out.sled = sled::loads(sled, state.sled, hook, sled_ground);
    switch (state.sled_mode) {
        case SledMode::kOnTheChain: {
            const sled::Prediction prediction =
                sled::predict(state.sled, sled, out.sled.resistance_n, dt_s);
            sled::advance_lateral(state.sled, sled, out.sled, hook.side_n, sled_ground.wheels,
                                  dt_s);
            sled::advance(state.sled, prediction, hook.forward_n, dt_s);
            sled::collect(state.sled, sled, out.tractor.thrown_soil_m3_s, dt_s);
            break;
        }
        case SledMode::kHeld:
            // Simplified: however hard the chain pulls, it stays put, its
            // hook too (the chain's damping reads its speed).
            state.sled.velocity_m_s = 0.0;
            state.sled.lateral_velocity_m_s = 0.0;
            state.sled.yaw_rate_rad_s = 0.0;
            break;
        case SledMode::kDrivingBack:
            drive_back(state, model, dt_s);
            break;
    }
    collision::Box tractor = tractor_box(model, state.tractor.chassis);
    stop_at_the_solids(state, tractor, model);
    stop_at_the_sled(state, tractor, model);
    return out;
}

}  // namespace tp::pull
