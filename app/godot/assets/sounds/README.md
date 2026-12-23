# Sounds

Our own, made by scripts in `tools/sounds/`; no recordings, and none from anyone else.

- `super_stock/`, `pro_stock/`: the Super Stock's and the Pro Stock's engine as seamless loops
  (throttle shut, open, and open under full boost, each at several engine speeds) and a turbo's
  whistle, by `tools/sounds/super_stock.py` and `pro_stock.py` (the model in `engine_model.py`).
  `scripts/engine_loops.gd` plays them. The import settings (`*.import`) set them to loop: keep them.
