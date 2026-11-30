# Handover: career balance

State at 2026-11-30, after PRs #162, #163 and #164 were merged into `develop`.

## Merged

- **#162, career: two levels, teams set up their tractor, a mixed field**
  - **Two levels per class.** Every class above the standard is pulled at promo (two seasons) and top (three seasons). Belofte is removed (K-15).
  - **A mixed field.** A share of a field can be drawn from a second tractor with its own grip range and spin handling (event keys `alternate_tractor`, `alternate_share`, `alternate_traction_limit`, `alternate_spin_fuel`).
    - The Supersport promo field has four in ten rivals on farm tires and the short drive. They back right off the fuel when spun, and win a promo event now and then.
    - At top every rival is on puller tires.
  - **Teams set their weights for the day.** After the gear trial each rival tries 0.25, 0.5, 0.75 and 1.0 on a sled 4 steps heavier, and picks one as it reads the track (K-14).
  - **Teams pick their gear again in a pull-off** when the sled has been made heavier.
  - **The career sim's player:**
    - ties between setups are broken on sleds heavier still;
    - it sets its weights and guesses its gear as a good team does (80 % right);
    - it plans the engine switch at a season's start.
  - **Standard garage:** three stages per part, no governor upgrade.
  - **Money:**
    - Sport 4.5 promo prizes ×1.6;
    - Supersport top prizes ×1.3;
    - Supersport turbo at 6 bar €14,000 and at 7 bar €18,000.
- **#163: the good buy is removed from the game.** `field::good_buy` stays as the career sim's way of buying.
- **#164: Sport 4.5 top prizes ×2.0.** A top win pays €3,120.

## Career sim (`tp_pull career data/careers/tractor_path.toml`, about 35 min)

| Class | Level | S1 | S2 | S3 |
|---|---|---|---|---|
| Standard | Club | 10 | 1 | 1 |
| Sport 2.5 | Promo | 10 | 2 | — |
| Sport 2.5 | Top | 9 | 4 | 1 |
| Sport 4.5 | Promo | 11 | 2 | — |
| Sport 4.5 | Top | 11 | 7 | 3 (2 wins, 94 % garage) |
| Supersport | Promo | 12 | 2 | — |
| Supersport | Top | 12 | 6 | 1 (6 wins, 74 % garage) |

The targets:
- season 1 of a level at the back;
- promotion out of promo in season 2;
- at top: season 2 into the top places, season 3 fully built and winning.

## Open

1. **Bug: levels carried between classes are not clamped.** Upgrade levels carry over by name. Sport 4.5's "Free weight" has 6 stages, so the Supersport career shows it at stage 6 of 4. Clamp to the new class's top when switching class (`data::switch_class` or `garage`), add a test, and check what `garage::equipped` makes of a level past the top.
2. **Supersport top ends at 74 %, not fully built.**
   - It promotes on farm tires and the 7.0 l, so at top it first buys the puller tires and their grip, the tall drive, and the 6.06 l with its build.
   - It also finishes the 7.0 l build at top before switching, because the switch is only planned at a season's start.
   - Missing at the end: the turbo's 6 and 7 bar stages and the last 6.06 l build stage.
   - Proposed: let the sim plan ahead before every purchase at top.
3. **Sport 4.5 top season 3 is 3rd, not promoting.** The owner accepted this: a player can pull a 4th top season.
4. **Promotion out of promo at 34–44 % of the fitted route.** The owner named about 50 %.
5. **`field::good_buy` and the sim:**
   - it falls back to the cheapest buy when a trial pull is refused, which hides errors;
   - plan-ahead and the save-for ratio have no tests.
6. **Physics:**
   - the scripted driver's nose control (ease the throttle past about 3° of pitch);
   - softer landings on the heavy clay with the weights at 0.65 or further back.

## Where things are

- **Field (mixed field, weights, re-gear):** `core/src/field/field.cpp`, `live.cpp`, `play.cpp`.
- **Career sim:** `data_io/src/career/career_sim.cpp`, and the `career` command in `tools/tp_pull.cpp`.
- **Good buy (the sim's shopping):** `core/src/field/good_buy.cpp`.
- **Data:** `data/careers/tractor_path.toml`, `data/events/*_promo.toml` and `*_top.toml`, `data/seasons/*`, `data/garages/*`.
