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
| `bonnet_classic`, `bonnet_modern`, `bonnet_curved` | `bonnets.py` | the Pro Stock models' bonnets (`TractorView`, `bonnet_model`): the eighties one's flat sheet over the open V8 and its grille of chrome bands, the square one, and the curved modern one with its lamps set into the nose |
| `bonnet_round`, `bonnet_angular`, `bonnet_nineties` | `super_stock_bonnets.py` | the Super Stock models' bonnets (`TractorView`, `bonnet_model`): wider, closed all round; dark parts in the slot `gloss` |
| `bonnet_ss_square`, `bonnet_ss_upright`, `bonnet_ss_modern`, `bonnet_ss_angular`, `bonnet_ss_low`, `bonnet_ss_eighties`, `bonnet_ss_seventies`, `bonnet_ss_glazed` | `supersport_bonnets.py` | the Supersport models' bonnets (`TractorView`, `bonnet_model`), closed all round, the second colour in the slot `trim`; the seventies one's air cleaner a mesh of its own |
| `ss_weight_box` | `supersport_bonnets.py` | a Supersport's weight box (`TractorView`, `Bumper`, `nose` "supersport_box"), slot `box`: black or the paint; the plates on its sides are drawn by the game |
| `ss_fender`, `ss_fender_lamps` | `supersport_parts.py` | a Supersport's squared right rear fender (`TractorView`, `fenders` "squared"; the left one mirrored) and the round lamps on a fender's front (`fender_lamps`) |
| `ss_cage` | `supersport_parts.py` | a Supersport's cage with flat-topped hoops and rails out behind (`TractorView`, `Cell`, `cage` "open"), in the size of `roll_cage`; its head rest a mesh of its own, `HeadRest`, not drawn looking back |
| `ss_weight_suitcase`, `ss_weight_round`, `ss_weight_arm` | `supersport_parts.py` | a Supersport's weights on its box and ahead of its rear wheels (`TractorView`, `weight`; slot `weight`: dark or the paint) and the arm the latter hang on |
| `stack_slant`, `stack_flat` | `super_stock_parts.py` | a Super Stock's stacks (`TractorView`, `stack_cut`), a pair of open pipes, slot `stack` |
| `weight_box`, `weight_box_end` | `super_stock_parts.py` | a Super Stock's weight box and its rounded left end (`TractorView`, `nose` "wide_box"; the right one mirrored, the ballast's plates between), slot `box`: black, stainless or the paint |
| `tire_farm`, `tire_cut`, `tire_puller`, `tire_radial`, `tire_front` | `tires.py` | every tractor's tires: the rear tire with the tread as fitted (`rear_tire_tread`), the ribbed front tire (`TractorView`, scaled to each tire; the rims are drawn by the game). The puller and radial tires are slicks with V grooves cut in (a sawtooth: square driving face, rising floor). Each rear tire's lugs per half (a cut tire's grooves) are in its `lugs` custom property (glTF extras) |
| `rear_plate` | `rear_plate.py` | the plate behind a Pro Stock's seat, under the molded fenders (`TractorView`, model's `shield`: its `shield` slot black or the paint), with a small badge |
| `wheelie_bar`, `hitch` | `rear_end.py` | a Pro Stock's wheelie bar (uprights in the paint, black legs, slot `frame`, to small wheels) and hitch tower (side and back plates with holes, a drawbar and a hook) (`TractorView`, fitted to the data's hitch and wheelie bar) |
| `weight_block` | `weight_block.py` | the Pro Stock's weight box at the nose (`TractorView`, `Bumper`): brushed stainless between dark end plates; the ballast's plates on its front are drawn by the game |
| `pickup_pole`, `pickup_hook` | `pickup_hitch.py` | the pole on the pickup tractor's three-point linkage with the pin at its end (`PickupView`), and the hook with a hole on every tractor's nose that the pin goes up into (`TractorView`, `PickupHook`) |
| `frame` | `frame.py` | the Pro Stock's low frame under the bonnet, back between the rear tires (`TractorView`, `ProFrame`): side skirts in the paint, a dark belly pan and apron |
| `roll_cage` | `roll_cage.py` | the Pro Stock's cage of thick tube: a pod of four keyhole-shaped arched hoops round the seat, ladder rails round its sides, an X behind the back (`TractorView`, `Cell`; slot `cage`: black, chrome or the paint) |
| `rim_deep`, `rim_mag` | `rims.py` | the Pro Stock's polished rims (`TractorView`, `rims` "polished"): a deep rear rim, a five-spoke front one |
| `farm_hood_square`, `farm_hood_round`, `farm_hood_low`, `farm_hood_tall`, `farm_hood_sloped` | `farm_hoods.py` | the farm tractors' hoods (`TractorView`, `ModelBonnet`; the style's `hood`), grille, lamps and stripes on them |
| `farm_engine`, `farm_exhaust` | `farm_parts.py` | the farm tractors' gearbox and engine under the hood, and the exhaust with its silencer (`TractorView`) |
| `farm_cab_flat`, `farm_cab_round` | `farm_parts.py` | every closed cab (`TractorView`, `FarmCab`; the style's `roof`): the frame, glass, back wall, mirrors and roof meshes of their own |
| `farm_fender_round`, `farm_fender_flat` | `farm_parts.py` | the farm tractors' right rear fender (`TractorView`; the left one mirrored) |
| `farm_frame` | `farm_parts.py` | the safety frame of the farm tractor without a cab (`TractorView`, `SafetyFrame`; `cab` "open") |
| `front_axle` | `farm_parts.py` | every tractor's front axle (`TractorView`, `FrontAxle`): the steering arms and the tie rod meshes of their own, moved with the wheels |
| `seat_farm`, `seat_racing`, `wheel_farm`, `wheel_racing` | `cockpit.py` | the seat and the steering wheel (`TractorView`, `SEAT`, `STEERING_WHEEL`): the farm tractors' and closed cabs', and the pulling tractors' |
| `dashboard`, `dash_column` | `cockpit.py` | the dashboard round the game's dials, and the column under a farm or Sport tractor's (`Dashboard`, `DashColumn`) |
| `weight_suitcase`, `weight_bracket`, `weight_slab` | `weights.py` | the ballast (`TractorView._show_weights`): a farm tractor's front suitcases and their bracket, side weights, and the slabs behind the axle, under the belly and on a Sport tractor's bumper; the slot `weight` in the weights' colour |
| `farm_rim_rear`, `farm_rim_front` | `farm_parts.py` | the farm tractors' steel rims, slot `rim` (`TractorView`) |
| `sport_hood_sixties`, `sport_hood_seventies`, `sport_hood_wedge`, `sport_hood_boxy`, `sport_hood_nineties`, `sport_hood_modern` | `sport_hoods.py` | the Sport classes' hoods (`TractorView`, `ModelBonnet`; the style's `hood`), the first two open at the sides |
| `sport_engine`, `sport_frame`, `sport_bumper`, `sport_stack` | `sport_parts.py` | the Sport classes' engine with its headers and turbo, the frame (slot `rail`: the style's `rail`), the bumper and the straight stack (`TractorView`) |
| `sport_roll_bar`, `sport_cage` | `sport_parts.py` | the Sport classes' roll bar and narrow cage (`TractorView`, `RollBar`, `SportCage`; slot `cage`), each with its `HeadRest` as `ss_cage` |
| `sport_fender`, `sport_rim_rear`, `sport_rim_front` | `sport_parts.py` | the Sport classes' right rear fender (the left one mirrored) and their smooth deep rims, slot `rim` (`TractorView`) |
| `sled_pan`, `sled_knives`, `sled_front`, `sled_wing`, `sled_mast` | `sled_front.py` | the sled's pan and the knives under it, the push plate with the hook, the left folding fender (the right one mirrored) and the mast (`SledView`) |
| `sled_body`, `sled_cover`, `sled_rear`, `sled_engine`, `sled_ram`, `sled_box` | `sled_body.py` | the sled's beam and belly, the left tandem's cover, the rear section, the engine's top, a push-down cylinder and the weight box (`SledView`; the slabs are drawn by the game) |
| `sled_cab`, `sled_wheel`, `sled_small_wheel` | `sled_cab.py` | the sled operator's cab, the tandem's wheel and the transport wheel, tire and rim (`SledView`) |
| `person_standing`, `person_seated`, each also `_cap` | `people.py` | the crowd (`People.crowd`), a MultiMesh for each: at most 760 triangles |
| `official`, `official_arm`, `official_hand` | `people.py` | the flag official, the arm they wave and the hand round the flag's pole, which turns with it (`Flagman`) |
| `operator` | `people.py` | the sled's operator (`People.operator`) |
| `driver`, `driver_pro`, `driver_head`, `driver_helmet` | `people.py` | the driver, their hands on the farm and Sport tractors' steering wheel or the lower one of the Supersport, Pro Stock and Super Stock, and their head in a cap or their helmet (`People.driver`) |

Each `.glb` has its material slots by name (`paint_main`, `grille`,
`chrome`, `lamp`, `aluminium`, `stainless`, `engine`, `frame`, `cage`, `gloss`, `stack`, `box`, `trim`, `iron`, `rim`, `glass`, `amber`; the sled's
also `paint_dark`, `band`, `steel`, `rim`, `rubber`, `glass`, `amber`, `tail_lamp`, `reflector`), which the game replaces with its own, and empty nodes
named `socket_*` where it joins the tractor (`socket_axle`: the rear axle). A sled
model's `socket_from` and `socket_to` mark the box the game fits to its size
(`Art.fitted_model`): what stands proud of it stays proud.
Sizes in metres; x forward, y left, z up in Blender (glTF turns that into
y up).

The scripts share their helpers (materials by slot, boxes, lofts, tubes,
the preview and the export) in `tools/models/parts.py`.

Change a model by changing its script's numbers and running it again. Once
an artist takes a model over in Blender, export the `.glb` from the
`.blend` here and stop running its script (say so in the table).
