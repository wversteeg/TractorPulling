add_library(tp_core STATIC
    src/career/career.cpp
    src/chassis/chassis.cpp
    src/clutch/clutch.cpp
    src/collision/collision.cpp
    src/terrain/terrain.cpp
    src/controls/controls.cpp
    src/crew/crew.cpp
    src/crew/log_reading.cpp
    src/driveline/driveline.cpp
    src/driver/driver.cpp
    src/engine/engine.cpp
    src/engine/wear.cpp
    src/event/event.cpp
    src/field/field.cpp
    src/field/play.cpp
    src/field/live.cpp
    src/field/live_season.cpp
    src/field/good_buy.cpp
    src/field/wear.cpp
    src/garage/garage.cpp
    src/math/curve.cpp
    src/math/exp.cpp
    src/pull/pull.cpp
    src/rules/class_rules.cpp
    src/run/run.cpp
    src/season/season.cpp
    src/session/pull_log.cpp
    src/session/session.cpp
    src/sled/sled.cpp
    src/soil/soil.cpp
    src/tire/tire.cpp
    src/time/fixed_step_clock.cpp
    src/tow/tow.cpp
    src/track/track.cpp
    src/turn/turn.cpp
    src/vehicle/chain_solver.cpp
    src/vehicle/tuning.cpp
    src/vehicle/vehicle.cpp)
add_library(tp::core ALIAS tp_core)

target_include_directories(tp_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(tp_core PUBLIC cxx_std_20)

tp_configure_target(tp_core)
target_compile_options(tp_core
    PUBLIC ${TP_DETERMINISM_FLAGS}
    PRIVATE ${TP_CORE_FLAGS})
