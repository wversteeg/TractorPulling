# Our own models

Made for this game by the Blender scripts in `tools/models/` (Blender as a
Python module, `bpy`, at the version pinned in
`tools/models/requirements.txt`, on the Python version noted there); our own work, under the repository's
licence. Each script writes here the `.blend` (to open in Blender and carry
on from) and a preview render, and the `.glb` the game loads to
`app/godot/assets/models/`.

| model | script | in the game |
|---|---|---|
| `rear_fender` | `rear_fender.py` | the Pro Stock tractors' rear fenders (`TractorView`, "molded"), with a flat inner deck out to the cage and a round tail lamp (slots `grille` and `tail_lamp`) |
| `bonnet_classic`, `bonnet_modern`, `bonnet_curved` | `bonnets.py` | the Pro Stock models' bonnets: the square, the low and the curved one (`TractorView`, `bonnet_model`) |
| `tire_farm`, `tire_cut`, `tire_puller`, `tire_radial`, `tire_front` | `tires.py` | every tractor's tires: the rear tire with the tread as fitted (`rear_tire_tread`), the ribbed front tire (`TractorView`, scaled to each tire; the rims are drawn by the game). The puller and radial tires are slicks with V grooves cut in (a sawtooth: square driving face, rising floor). Each rear tire's lugs per half (a cut tire's grooves) are in its `lugs` custom property (glTF extras) |
| `rear_plate` | `rear_plate.py` | the plate behind a Pro Stock's seat, under the molded fenders (`TractorView`, model's `shield`: its `shield` slot black or the paint), with a small badge |
| `wheelie_bar`, `hitch` | `rear_end.py` | a Pro Stock's wheelie bar (uprights in the paint, black legs, slot `frame`, to small wheels) and hitch tower (side and back plates with holes, a drawbar and a hook) (`TractorView`, fitted to the data's hitch and wheelie bar) |
| `weight_block` | `weight_block.py` | the Pro Stock's front weight block (`TractorView`, nose `block`); the weights on its sides are drawn by the game |

Each `.glb` has its material slots by name (`paint_main`, `grille`,
`chrome`, `lamp`), which the game replaces with its own, and empty nodes
named `socket_*` where it joins the tractor (`socket_axle`: the rear axle).
Sizes in metres; x forward, y left, z up in Blender (glTF turns that into
y up).

Change a model by changing its script's numbers and running it again. Once
an artist takes a model over in Blender, export the `.glb` from the
`.blend` here and stop running its script (say so in the table).
