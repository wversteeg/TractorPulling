# Handover: career balance

State at 2026-11-30, after PRs #162, #163, #164 and #166 were merged into `develop`.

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
- **#166: carried levels capped; the sim plans the engine switch before every buy.**
  - Upgrade levels carried by name (a class switch, a save) are capped at the garage's top. Before, Sport 4.5's free weight landed in the Supersport as stage 6 of 4.
  - From a class's second level on, the sim plans the engine switch before every buy, so it stops building the 7.0 l at top.

## Career sim (`tp_pull career data/careers/tractor_path.toml`, about 35 min)

| Class | Level | S1 | S2 | S3 |
|---|---|---|---|---|
| Standard | Club | 10 | 1 | 1 |
| Sport 2.5 | Promo | 10 | 2 | — |
| Sport 2.5 | Top | 9 | 4 | 1 |
| Sport 4.5 | Promo | 11 | 2 | — |
| Sport 4.5 | Top | 11 | 5 | 1 (3 wins, 100 % garage) |
| Supersport | Promo | 12 | 2 | — |
| Supersport | Top | 12 | 12 | 1 (9 wins, 88 % garage) |

The targets:
- season 1 of a level at the back;
- promotion out of promo in season 2;
- at top: season 2 into the top places, season 3 fully built and winning.

## Open

1. **Supersport top season 2 is the engine rebuild** (12th): the money goes into the 6.06 l early. The owner chose this; season 3 wins at 88 %.
2. **Promotion out of promo at 34–44 % of the fitted route.** The owner named about 50 %.
3. **Small follow-ups from the #166 review:**
   - no refund when a save's garage has since lost stages (only for saves; on a class switch the stages stay on the parked tractor);
   - a test that the sim spends nothing on the engine it will set aside;
   - reflow the `plan_ahead` doc comment in `good_buy.hpp`.
4. **`field::good_buy` and the sim:**
   - it falls back to the cheapest buy when a trial pull is refused, which hides errors;
   - the save-for ratio has no test.
5. **Physics:**
   - the scripted driver's nose control (ease the throttle past about 3° of pitch);
   - softer landings on the heavy clay with the weights at 0.65 or further back.

## Where things are

- **Field (mixed field, weights, re-gear):** `core/src/field/field.cpp`, `live.cpp`, `play.cpp`.
- **Career sim:** `data_io/src/career/career_sim.cpp`, and the `career` command in `tools/tp_pull.cpp`.
- **Good buy (the sim's shopping):** `core/src/field/good_buy.cpp`.
- **Data:** `data/careers/tractor_path.toml`, `data/events/*_promo.toml` and `*_top.toml`, `data/seasons/*`, `data/garages/*`.
