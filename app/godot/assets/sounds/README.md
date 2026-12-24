# Sounds

Made by scripts in `tools/sounds/`: each engine as seamless loops (throttle shut, open, and open at
full power, each at several engine speeds).

- `super_stock/`, `supersport_3600/` and `supersport_4500/`: cut by `tools/sounds/super_stock.py` and `supersport.py`
  from recordings the game's owner had made with Claude and supplied on 2026-12-24 for use in the
  game; they are not in the repository. For each an engine held at five to seven speeds (of the Super Stock's
  the lowest four are used) and its turbos blowing off (`held_*`, `blow_off`); for the Super Stock a
  pull as well (38 s: `boost_*`). The held sets came with the licence of engine-sim, copyright 2022
  AngeTheGreat (Ange Yaghi), MIT: `LICENSE-engine-sim.txt`, which the exported games carry.
- `pro_stock/`: ours, no recordings: by `tools/sounds/pro_stock.py` from a model of the engine
  (`engine_model.py`), with its turbo's whistle.

- `crowd/`: ours, no recordings: by `tools/sounds/crowd.py`, the crowd's murmur and roar (loops), its
  applause and an air horn, every voice and clap made by the script. `scripts/crowd_sound.gd` plays them.

`scripts/engine_loops.gd` plays the engines'. The import settings (`*.import`) set them to loop: keep them.
