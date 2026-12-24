# Sounds

Made by scripts in `tools/sounds/`: each engine as seamless loops (throttle shut, open, and open at
full power, each at several engine speeds).

- `super_stock/`: cut by `tools/sounds/super_stock.py` from a recording of an engine, 38 s, that the
  game's owner supplied on 2026-12-24 and said may be used in the game. The recording itself is not in
  the repository, and its maker and licence are not recorded here: add them if known.
- `pro_stock/`: ours, no recordings: by `tools/sounds/pro_stock.py` from a model of the engine
  (`engine_model.py`), with its turbo's whistle.

- `crowd/`: ours, no recordings: by `tools/sounds/crowd.py`, the crowd's murmur and roar (loops), its
  applause and an air horn, every voice and clap made by the script. `scripts/crowd_sound.gd` plays them.

`scripts/engine_loops.gd` plays the engines'. The import settings (`*.import`) set them to loop: keep them.
