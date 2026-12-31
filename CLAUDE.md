# CLAUDE.md

Guidance for Claude Code when working in this repository.

## Project

A tractor pulling game. Goals, in priority order:

1. **Believable (semi-sim) physics.** Realistic enough that tuning and technique matter, with easy controls and assists at the lowest classes.
2. **Performance.** The simulation must run comfortably on mid-range Android phones.
3. **Code quality.** Clean, idiomatic, well-tested modern C++. The owner is an experienced C++ engineer.
4. **Portability.** Android first; desktop, iOS and others later.

Current focus: **the Godot front end** (milestone 5). The simulation stays in `core/`; the game draws it and feeds it the player's input.

## Architecture

```
core/        Pure C++20 static library. The whole simulation lives here.
data_io/     tp::data: loads and validates data/ files into core parameter structs.
data/        Tractor, engine, tire, sled, track, class, event and season definitions (TOML).
tools/       Headless CLI: runs a scripted pull, writes CSV.
tests/       GoogleTest unit and integration tests.
bench/       Google Benchmark micro-benchmarks.
web/         Pages published beside the web game: signing in on a phone passes by one, how to delete an account.
app/godot/   Godot 4.7 project: GDScript scenes, input and UI.
  extension/ The C++ binding (GDExtension): tp::session and the loaders for GDScript.
```

### Rules for `core/`

- No dependency on any engine, platform API, rendering library or OS-specific header.
- No exceptions or RTTI in hot paths. Use `std::optional`, error enums or result types.
- No heap allocation inside the simulation step. Allocate and size everything at setup.
- Public headers are small and stable. The Godot binding (`app/godot/extension/`) consumes them, so keep them free of exotic language/library features.
- All simulation state is plain data, easy to copy, hash and serialize.
- Input goes in (throttle, clutch, steering, brakes, gear), state comes out. The core never reads devices or the clock.

### Rules for `app/godot/`

- The binding in `extension/` is the only code that includes Godot headers. It wraps `tp::session`, `field::LiveSeason` and the loaders and holds no simulation or game rules: those live in `core/`.
- Scenes, input, UI and the run flow are GDScript, with static types (`:=`, typed parameters and returns). Physics and pulling rules never go in GDScript.
- The game hands `advance()` each frame's real time; the session alone decides how many 1 ms steps that is.
- Every text a player reads is written in English in the scripts or `data/` and translated in `app/godot/translations/*.po` (Dutch so far): a label or button translates its `text` itself, a composed sentence goes through `Texts` as one whole sentence with placeholders. `scripts/check_translations.py` fails on a missing one.
- The game reads `data/` as `res://data`, a copy the build makes; edit `data/` only.
- CI plays scripted runs through the extension in Godot, headless (`scripts/godot_test.sh`); they must end in the same state hashes as `tp_pull run --hash`. The tests check what the scene holds, not its pixels, so they run without a renderer; two snapshots are drawn by a software renderer under Xvfb.

### Determinism

- Fixed timestep: **1 kHz** (dt = 0.001 s). Never use wall-clock time in the simulation.
- Semi-implicit (symplectic) Euler or better. The clutch and tire slip are stiff, so prefer stability over naive explicit integration.
- `double` for state and parameters. Avoid `-ffast-math`. Be careful with fused multiply-add and compiler flags that could change results across platforms.
- Identical inputs must produce an identical state hash on every supported platform. A replay hash is a regression test.

### Units and conventions

- SI units everywhere (m, kg, s, N, N·m, rad, rad/s). Convert only at the edges (data files may document rpm, but are converted on load).
- Document the unit in every name or comment of a physical quantity (`torque_nm`, `omega_rad_s`, constants `kLoadRate_nm_per_s`).
- Sign conventions are documented once, in `docs/conventions.md`: x forward, z up, pitch positive nose-up.
- No magic numbers. Physical constants and tuning values live in named constants or in `data/`.

### Data-driven design

- Tractor, engine, tires, sled, tracks and class rules are TOML files in `data/`. Progression and upgrades only change parameters; the core does not know about "levels".
- Physics is shared, never special-cased: a change to the sled, a track, a tire, the driver or any other model applies to every class, track and tractor that uses it. No per-class or per-track hacks; a class differs only through its own data. After such a change, rebalance every affected class and re-pin the hashes.
- Validate data on load with clear error messages. Reject nonsense (negative mass, non-monotonic curves).
- Physical validation rules live in `core/` (e.g. `engine::validate`) so every front end shares them; `data_io/` parses TOML (toml++), converts units and turns validation errors into messages naming the file and field.

## Milestone 1: straight-line pull (done)

Complete: every criterion below is covered by a test (see the README). Kept
here as the record of how the simulation was built.

Build in this order, one PR each, each piece tested in isolation first:

1. **Engine:** torque curve, rotational inertia, turbo lag, governor and RPM limit.
2. **Clutch:** friction model with slip and stall. An easy-mode assist wraps it later; the model underneath stays the same.
3. **Driveline:** gearbox, final drive, driveline inertia.
4. **Tire:** load-dependent slip curve. Weight transfer feeds rear-axle load.
5. **Chassis:** longitudinal motion plus pitch (wheelies must emerge from the physics).
6. **Sled:** weight box moves forward as the sled advances, so resistance grows with distance.
7. **Run logic:** 100 m track; result is the distance at stall or full pull.

**Done when:**
- A scripted pull gives plausible curves for RPM, slip and sled load.
- Dumping the clutch causes wheelspin or a wheelie.
- Too much load stalls the engine.
- Identical inputs give an identical state hash on x86-64 and ARM.

Reference vehicle: lowest class, light 2WD farm-stock tractor. Exact numbers live in `data/`.

## Milestone 2: track conditions and competition (done)

Soil and track conditions (Brixius tires, a ploughing sled with knives and a
berm, track profiles), a class at an event by the NTTO rules (test pulls,
the sled operator, keep-or-re-pull, the 100/110 m line, pull-offs) and a
season with points per place.

## Milestone 3: steering and the lane (done)

Steering and side grip, an open differential with two independent brakes,
the sled sideways on its chain (the dog-tail), the lane (12 m between the
chalk lines by default, set per track; a tractor tire on a chalk line
before the full-pull line disqualifies the pull, 0 m; the sled may cross),
disqualification through the event and season, and the "easy" and "pro"
control layouts with the easy-mode clutch assist (`tp::controls`).

## Milestone 4: phone readiness (done)

The Android NDK build in CI with the tests on an emulator (API 24, the
minimum SDK of Godot 4's Android export: `min_sdk` in its export docs), the
speed budget (50 µs per step on a phone, set but not yet measured on one;
regression limits on CI's ARM runner; `docs/performance.md`) with a test
that the step never allocates, and `tp::session`: one run as the game plays
it, the small interface for the binding layer, with the data loaded through
a function the front end supplies (`tp::data::ReadFile`).

## Next milestones

First get something working, then give it more possibilities. In order:

5. **Godot front end:** 3D scene, cameras, interpolated rendering, touch
   input (sliders and tilt; gamepad and keyboard only for development).
6. **Career:** heavier classes (where wheelspin matters more), tuning and
   upgrades as parameter changes, a season mode in the game.

## Later (do not build yet)

- Track changes: left and right halves of a lane that grip differently (equal by default), a lane that wears with the pulls on it, and more along-track variation; scripted pullers that steer and brake to stay in the lane once the track can push them off line.

## Build and test

```bash
# The debug, asan-ubsan and web test presets and scripts/android_test.sh leave
# out the balance tests (label `balance`: whole events and seasons); release
# runs them
cmake --preset debug && cmake --build --preset debug
ctest --preset debug --output-on-failure

cmake --preset asan-ubsan && cmake --build --preset asan-ubsan
ctest --preset asan-ubsan --output-on-failure

cmake --preset release && cmake --build --preset release
./build/release/bench/core_bench

# Engine alone on a virtual dynamometer, CSV to plot
./build/release/tools/tp_pull engine-dyno data/engines/farm_stock_light.toml -o dyno.csv

# The whole tractor pulling a constant drawbar force: clutch slipped in, or dumped
./build/release/tools/tp_pull pull data/tractors/farm_stock_light.toml \
    [--gear 4] [--resistance-kn 8] [--dump] [--steer-deg 5] [--brake-right 0.3] -o pull.csv

# A run: the tractor pulls the sled on its chain until the sled's first stop
# or a full pull (then pull-offs on a heavier sled); prints each result.
# --downshift S shifts a gear down under load (the powershift step) once the
# engine falls 0.02 below S of its rated speed, as the scripted pullers do;
# --launch-hold S holds the clutch back while the engine is below S of its
# rated speed, as they launch (a tall gear needs it on the 15 t sled), and
# --feather F works that held clutch smoothly within F of the rated speed;
# --start-y M puts the sled M metres left of the lane's middle (negative
# right), as the team may before a pull; --log writes each pull's data log
# (a row every 50 ms: speeds, slip, engine, its wear, the burn,
# the boost behind each turbo stage, power, loads, pitch, controls);
# --fuel-curve C (-1 low end to 1 top end), --boost BAR (the
# wastegate's cap), --water G (g/s), --map M (a custom map, 0 soft to 1 the
# sharpest) and --mixture X (methanol, 0 rich to 1 its leanest) set an
# engine that has the settings (vehicle::Tuning); --wear W
# (the engine's wear before the pull, 0..1) and --break-draw D (0..1) pull it
# as an event does, breaking once the pull's chance passes the draw
./build/release/tools/tp_pull run data/tractors/farm_stock_light.toml \
    data/sleds/light_class.toml data/tracks/ideal_clay_sand.toml [--gear 5] [--dump] \
    [--steer-deg 1] [--downshift 0.9] [--launch-hold 0.8] [--feather 0.05] [--start-y -2] \
    [--fuel-curve 1] [--boost 5] [--water 15] [--map 0.5] [--mixture 0.5] \
    [--wear 0.6 --break-draw 0.1] [--hash] [--log log.csv] -o run.csv

# A pull saved from the game's data log ("Save"): where and how it was
# pulled, the setup, and per section the speeds, slip, power and weights
scripts/run_summary.py pull_2026-12-01_20-15-03.json

# The same run with the easy control layout: the clutch assist works the
# clutch; --stick holds the steering control (-1 right to 1 left). Or with
# --pro data/controls/pro.toml: the pro layout's steering dead zone and rate
# (--stick then holds the pro steering control)
./build/release/tools/tp_pull run data/tractors/farm_stock_light.toml \
    data/sleds/light_class.toml data/tracks/ideal_clay_sand.toml [--gear 5] \
    --easy data/controls/easy.toml [--stick 0.05] -o run.csv

# The same tractor, sled and driving on several tracks: one line per track.
# --ballast B (0 rearmost, 1 foremost) and --pressure BAR (rear tires) tune
# the tractor first, in pull and run too (vehicle::Tuning)
./build/release/tools/tp_pull compare-tracks data/tractors/farm_stock_light.toml \
    data/sleds/light_class.toml data/tracks/*.toml [--gear 5] [--dump] \
    [--ballast 0.3] [--pressure 0.7]

# A class at an event: a seeded field, test pulls and the sled operator,
# keep-or-re-pull, qualifying and pull-offs; prints every pull and the standings
# (with --hash, a hash over the exact bits of every pull)
./build/release/tools/tp_pull event data/events/club_pull.toml [--seed N] [--hash]

# A season: the same field at every event, each on its own track; prints each
# event's top four and the championship
./build/release/tools/tp_pull season data/seasons/club_season.toml [--seed N]

# May this tractor compete in this class? Exits non-zero if not
./build/release/tools/tp_pull check data/tractors/farm_stock_light.toml \
    data/classes/ntto_standard_3500.toml

# clang-tidy on the files a branch changes and those that include them, as
# CI does on pull requests (clang-scan-deps, from clang-tools-18, finds the
# includes); without the list, every file
git diff --name-only develop... > changed.txt
run-clang-tidy-18 -p build/debug \
    $(scripts/tidy_files.py build/debug '^(core|data_io|tests|tools|bench)/' changed.txt)

# Android (needs ANDROID_NDK_HOME; CI pins NDK 29.0.14206865, Godot's): build
# for phones or the emulator, then run the tests on a device over adb
cmake --preset android-arm64 && cmake --build --preset android-arm64
cmake --preset android-x86_64 && cmake --build --preset android-x86_64
scripts/android_test.sh build/android-x86_64

# The speed budget (docs/performance.md, bench/speed_budget.toml). The
# ci_arm64 limits are set on CI's ARM runner (ubuntu-24.04-arm): on any other
# machine the check only shows the numbers, and may fail without a regression
./build/release/bench/core_bench --benchmark_filter="$(scripts/check_speed_budget.py --filter)" \
    --benchmark_repetitions=5 --benchmark_report_aggregates_only=true \
    --benchmark_out=bench.json --benchmark_out_format=json
scripts/check_speed_budget.py bench.json ci_arm64
# The phone budget, on a phone over adb
scripts/android_bench.sh build/android-arm64

# The Godot extension (fetches godot-cpp) into app/godot/bin, data/ copied to
# app/godot/data, and tp_pull; then open app/godot in Godot 4.7, or play the
# pull scene with a scripted driver and simulated fingers, an event's flow,
# and the scripted runs (headless; two snapshots drawn, under Xvfb if there is
# no display), and compare the runs' state hashes with tp_pull's
cmake --preset godot && cmake --build --preset godot
scripts/godot_test.sh /path/to/Godot_v4.7.2-stable_linux.x86_64
# The texts without a translation, or with one nobody asks for any more
# (--missing lists the texts to add; godot_test.sh runs the check too)
scripts/check_translations.py
# The career kept online (CloudCareer) and its rules (firebase/) against
# Firebase's own emulator; by hand, not in CI (needs Node and Java 11)
scripts/firebase_test.sh /path/to/godot
# Snapshots of the pull scene from a shot list (app/godot/tests/shots/*.cfg:
# per shot the tractor, sled, track, class look, dealer model, time of day,
# layout, distance and camera, or a free camera; see tests/snapshots.gd),
# without a display; name shots after the directory to take only those
xvfb-run -a -s "-screen 0 1280x720x24" /path/to/godot --fixed-fps 60 \
    --rendering-method gl_compatibility --resolution 1280x720 --path app/godot \
    --script res://tests/snapshots.gd -- res://tests/shots/pro_stock.cfg /tmp/shots [cab ...]
# Google Play's store page (store/README.md): its pictures taken from the
# game, and its texts and pictures checked against Play's limits
scripts/store_pictures.sh /path/to/godot
scripts/check_store.py
# The extension for Android (needs ANDROID_NDK_HOME), and the extension and
# tp_pull.exe for Windows (MinGW-w64 from Linux: g++-mingw-w64-x86-64-posix)
cmake --preset godot-android-arm64 && cmake --build --preset godot-android-arm64
cmake --preset godot-windows && cmake --build --preset godot-windows
# What a tp_pull build makes of the scripted runs and an event, for comparing
# platforms (CI compares Windows and the web build with Linux)
scripts/platform_runs.sh build/godot/tools/tp_pull
# WebAssembly (needs Emscripten 4.0.20, Godot 4.7.2's: source emsdk_env.sh):
# the tests and tp_pull under Node, and the extension for the web export
cmake --preset web && cmake --build --preset web && ctest --preset web
scripts/platform_runs.sh node build/web/tools/tp_pull.js
cmake --preset godot-web && cmake --build --preset godot-web
# Our own models (tools/models): Blender as a Python module, pinned (bpy
# 5.3.x needs Python 3.13, its only wheels); each script writes
# art/models/<part>.blend and .png, and the game's .glb
python3.13 -m venv .venv-models && .venv-models/bin/pip install -r tools/models/requirements.txt
.venv-models/bin/python tools/models/rear_fender.py
.venv-models/bin/python tools/models/bonnets.py
.venv-models/bin/python tools/models/super_stock_bonnets.py
.venv-models/bin/python tools/models/super_stock_parts.py
.venv-models/bin/python tools/models/supersport_bonnets.py
.venv-models/bin/python tools/models/supersport_parts.py
.venv-models/bin/python tools/models/weight_block.py
.venv-models/bin/python tools/models/rear_plate.py
.venv-models/bin/python tools/models/tires.py
.venv-models/bin/python tools/models/people.py
.venv-models/bin/python tools/models/rear_end.py
.venv-models/bin/python tools/models/frame.py
.venv-models/bin/python tools/models/roll_cage.py
.venv-models/bin/python tools/models/rims.py
.venv-models/bin/python tools/models/farm_hoods.py
.venv-models/bin/python tools/models/farm_parts.py
.venv-models/bin/python tools/models/cockpit.py
.venv-models/bin/python tools/models/weights.py
.venv-models/bin/python tools/models/sport_hoods.py
.venv-models/bin/python tools/models/sport_parts.py
.venv-models/bin/python tools/models/sled_front.py
.venv-models/bin/python tools/models/sled_body.py
.venv-models/bin/python tools/models/sled_cab.py
.venv-models/bin/python tools/models/pickup_hitch.py
# The Super Stock's, the Supersports', the Pro Stock's and the crowd's sound (tools/sounds): loops cut from
# recordings (supplied by the owner, not in the repository; see the sounds'
# README; a pull as a 48 kHz .wav, and one folder of held speeds per class),
# the crowd's made by its script, with numpy and scipy
# (pinned; never needed by the game or its build), written to
# app/godot/assets/sounds
python3 -m venv .venv-sounds && .venv-sounds/bin/pip install -r tools/sounds/requirements.txt
.venv-sounds/bin/python tools/sounds/super_stock.py pull.wav held/
.venv-sounds/bin/python tools/sounds/held_sets.py supersport_3600 held/
.venv-sounds/bin/python tools/sounds/held_sets.py supersport_4500 held/
.venv-sounds/bin/python tools/sounds/held_sets.py pro_stock held/
.venv-sounds/bin/python tools/sounds/crowd.py
# The game exported (after the godot, godot-android-*, godot-windows and
# godot-web builds; needs Godot's export templates with
# android_source.zip, ANDROID_HOME with platform 36 and build-tools 36.1.0, and JAVA_HOME): a debug APK, a release APK for phones, the Windows game and
# the web game in build/export. CI's export job does the same and keeps
# them as artifacts; then the web game started in headless Chrome (Node 22, Python 3)
scripts/godot_export.sh /path/to/godot
scripts/web_game_test.sh build/export/web
# The release build for Google Play (after the godot and
# godot-android-release-arm64 builds; the same templates and SDK): a signed app bundle in
# build/export/play, checked by scripts/check_play_bundle.py. The upload key
# comes from GODOT_ANDROID_KEYSTORE_RELEASE_PATH, _USER and _PASSWORD; without
# it the debug key signs, which Play refuses (see the README)
scripts/godot_export.sh --play /path/to/godot
```

Presets: `debug`, `release`, `asan-ubsan`, `android-arm64`, `android-x86_64`, `godot`, `godot-android-arm64`, `godot-android-x86_64`, `godot-android-release-arm64`, `godot-windows`, `web`, `godot-web`. Keep the commands above working; update this section when presets change.

## Code standards

- **C++20.** Raise the standard only when asked. Avoid library features missing from the Android NDK's libc++ (e.g. `std::from_chars` for floating point; use `std::strtod`). CI's Android build catches them.
- Warnings are errors, locally and in CI (`TP_WARNINGS_AS_ERRORS`, on by default): `-Wall -Wextra -Wpedantic -Wconversion -Wshadow` and similar for clang and gcc.
- `core/` builds with `-fno-exceptions -fno-rtti -ffp-contract=off`. Tests, tools and benchmarks may use exceptions.
- Namespace `tp`. Code is grouped by topic: headers in `core/include/tp/core/<topic>/`, sources in `core/src/<topic>/`, tests in `tests/<topic>/`, benchmarks in `bench/<topic>/`.
- `clang-format` and `clang-tidy` must pass. Run them before committing.
- Naming (enforced by clang-tidy): `CamelCase` types, `snake_case` functions and variables, `member_` for private members, `kCamelCase` constants and enumerators, with an optional `_unit` suffix on physical constants.
- Prefer value semantics, `constexpr`, `std::span`, and strong types for physical quantities where it adds safety without cost.
- Small, focused functions and classes. No premature abstraction, no inheritance hierarchies in hot paths.
- Every behavior has a test. Physics tests assert physical properties (energy, monotonicity, limits), not just snapshots.
- Performance-sensitive changes include or update a benchmark. The speed budget (`docs/performance.md`, `bench/speed_budget.toml`) is checked in CI on ARM; a deliberate slowdown raises its limit in the same PR, saying why. `tp_alloc_tests` fails on any heap allocation in the step.
- Comments explain *why* and the physical model, not *what* the code does.

## Requirements

`docs/requirements.md` lists what the game must do, each requirement with the tests that check it. Validate every change against it: find the requirements a change touches before making it; a new behaviour adds its requirement (and test) in the same PR; a change that breaks one updates the requirement only with the owner's agreement.

## Documentation and diagrams

- `docs/architecture.md` shows the class and sequence diagrams. Sources are PlantUML in `docs/diagrams/*.puml`; rendered SVGs live next to them in `docs/diagrams/svg/` and are committed for easy review.
- **Update the diagrams in the same PR as every change** that adds, removes or changes a type, a public function, a dependency between libraries, or the order of calls in a documented flow. Each component gets its own class diagram (`<topic>_classes.puml`; shared types and the engine are in `core_classes.puml`), and each new flow its own sequence diagram (e.g. clutch coupling, a full pull).
- Render with `scripts/render_diagrams.sh` (needs Java and Graphviz; downloads a pinned PlantUML). `scripts/render_diagrams.sh --check` verifies every SVG matches its source; CI runs it.
- `docs/future_improvements.md` collects ideas, known simplifications and anything put out of scope. When a step consciously leaves something out, add it there; when it gets built, remove it.
- On pull requests, CI posts the changed diagrams as one PR comment (`scripts/post_diagram_preview.sh`) and updates it on each push, so they can be reviewed as images.

## Workflow

- **Be brief.** The owner pays per token: keep replies and progress notes short (a few lines), no recaps of what was already said, no narration of routine steps.
- **After a change, give a short summary** of what was implemented (a few bullets).
- **Ask when something is unclear** rather than guessing.
- **Default flow for every change** (the owner's standing instruction): commit to the branch, open a PR, wait for the review, process its comments, and merge once CI is green, unless the owner says otherwise. No need to ask before opening or merging.
- Plan first for large or non-trivial work and wait for the owner's approval of the plan; the default flow above then applies.
- Small, logical commits with clear messages. One feature per branch and PR.
- CI (GitHub Actions) must be green: clang and gcc on Linux (x86-64 and arm64), sanitizers, the Android NDK build with its tests on an emulator, clang-tidy, format check. Keep CI config minimal and portable.
- Ask questions when requirements are ambiguous. State what you chose and why.
- Do not add dependencies without explaining the trade-off. Approved so far: GoogleTest, Google Benchmark, toml++, godot-cpp (the Godot extension only). In CI: the Godot editor binary for the extension's test, and Godot's export templates for the exports, downloaded from Godot's releases at a pinned version and checked against their SHA-512; for the Android builds, the Gradle build Godot ships (Gradle, Android's Gradle plugin and AndroidX, at the versions Godot pins), as only Gradle makes app bundles and puts the game's own link in the manifest (`tools/godot/app_link`), its downloads cached and Maven Central's taken from Google's mirror (`scripts/maven_central_mirror.init.gradle`); the Godot Google Play Billing plugin with Google's billing library, in the Play bundle only, for the shop (fetched by `scripts/godot_export.sh --play` at a pinned version and checked against its SHA-512; Google's library by the plugin's own pin); Poing Studios' AdMob library with Google's Mobile Ads and consent libraries, in a Play bundle that sells the game without ads only, for the ads (fetched and checked the same way, put in by `tools/godot/ads_export`); Firebase (Authentication and Firestore, Google's service) for the career kept online, asked over plain HTTPS with no SDK, its emulator (`firebase-tools`, pinned in `scripts/firebase_test.sh`) by hand only; MinGW-w64 from Ubuntu for the Windows extension; ccache from Ubuntu, with its cache kept by GitHub's `actions/cache` between runs (`.github/actions/ccache`), so unchanged code such as godot-cpp is not compiled again; Emscripten's SDK (emsdk), cloned at Godot's version's release tag, for the web build; and `reactivecircus/android-emulator-runner`, which runs the Android tests on an emulator; it is third-party and runs with KVM access, so it is pinned to a commit and updated by hand.
- Art assets are vendored, not fetched: so far Kenney's CC0 starter-kit models in `app/godot/assets/kenney`, credited with their source commits in its README. Only CC0 or similarly free licences; say where each comes from. The one exception: the sponsors' logos in `app/godot/assets/sponsors`, shown with each company's written permission (see its README).
- Our own models are built by Blender scripts in `tools/models/` (Blender as a Python module, `bpy`, pinned in `tools/models/requirements.txt` with the Python version its wheels need; never needed by the game or its build). Each writes the `.blend` and a preview to `art/models/` (for an artist to carry on from) and the `.glb` the game loads to `app/godot/assets/models/` (see `art/models/README.md`).

## Dependencies

Fetched with CMake `FetchContent` at pinned release tags (`cmake/Dependencies.cmake`). `FIND_PACKAGE_ARGS` lets an installed package be used instead. Chosen over vcpkg because there are only four dependencies, there is no bootstrap step, and the same setup works unchanged with the Android NDK toolchain. Revisit vcpkg if the dependency count grows.
