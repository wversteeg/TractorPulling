# Sounds

Made by scripts in `tools/sounds/`: each engine as seamless loops (throttle shut, open, and open at
full power, each at several engine speeds).

- `super_stock/`: cut by `tools/sounds/super_stock.py` from recordings the game's owner supplied on
  2026-12-24 and said may be used in the game; they are not in the repository. The owner's second set
  (an engine held at five speeds, the lowest four used, and its turbos blowing off: `held_*`, `blow_off`) came with the
  licence of engine-sim, copyright 2022 AngeTheGreat (Ange Yaghi), MIT: `super_stock/LICENSE-engine-sim.txt`,
  which the exported games carry.
  The first (a pull, 38 s: `boost_*`) came without its maker or licence; it sounds as the same engine.
- `pro_stock/`: ours, no recordings: by `tools/sounds/pro_stock.py` from a model of the engine
  (`engine_model.py`), with its turbo's whistle.

`scripts/engine_loops.gd` plays them. The import settings (`*.import`) set them to loop: keep them.
