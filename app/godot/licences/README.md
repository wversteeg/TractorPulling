# Licences

The licence texts the game's licences screen (`scripts/licences_screen.gd`)
shows and every exported copy carries, as they ask:

- `LICENSE-tractor-pulling.txt`: the game's own, the same as `LICENSE` at the
  top of the repository (`touch_test.gd` compares them);
- `LICENSE-godot-cpp.txt` and `LICENSE-tomlplusplus.txt`: the libraries in the
  extension, from their repositories at the versions in
  `cmake/Dependencies.cmake`. Copy them again when those move.
- `LICENSE-godot-google-play-billing.txt`: the shop's plugin, in the build for
  Google Play, from its release (`scripts/godot_export.sh`).
- `LICENSE-godot-admob.txt`: the ads' library, in a build for Google Play
  that has them, from its release too.
- `PRIVACY-en.txt` and `PRIVACY-nl.txt`: not licences but the privacy policy,
  shown on the same screen and, made into a page by
  `scripts/privacy_page.py`, published beside the web game. Change both
  together, with their date.

The engine sounds' is beside them (`assets/sounds/LICENSE-engine-sim.txt`);
Godot's and its parts' come from the engine itself.
