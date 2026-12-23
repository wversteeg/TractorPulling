// The prepared clay of the track (VenueView): fine crumbs over larger
// patches, so its texture does not repeat in sight; faint bands across the
// lane where the roller ran its passes, fine streaks along it from the
// levelling bar; the loose dirt graded out past the chalk lines lighter and
// rougher; a damp track darker (its colours) and smoother, with a sheen.
// Worked in the track's axes (x down the track, y left of the lane's
// middle) from the mesh's own and where it lies on the track, so every
// piece of the strip carries on the pattern of the last.
shader_type spatial;

uniform vec4 dark : source_color = vec4(0.45, 0.32, 0.2, 1.0);
uniform vec4 light : source_color = vec4(0.6, 0.45, 0.3, 1.0);
uniform sampler2D crumbs : repeat_enable, filter_linear_mipmap;
uniform sampler2D patches : repeat_enable, filter_linear_mipmap;
uniform sampler2D clods : hint_normal, repeat_enable, filter_linear_mipmap;
// How often the crumbs and the patches repeat [m].
uniform float crumb_tile_m = 1.6;
uniform float patch_tile_m = 23.0;
// The patches' share in the shade.
uniform float patch_share = 0.4;
// Half the lane, the roller's pass and how much its bands show [m].
uniform float lane_half_m = 6.0;
uniform float roller_pass_m = 2.0;
uniform float roller_strength = 0.07;
uniform float streak_strength = 0.03;
// The levelling bar's streaks: two waves across the lane, beating [rad/m].
uniform float streak_wave_a = 37.0;
uniform float streak_wave_b = 13.0;
uniform float streak_phase = 1.3;
// The loose dirt past the chalk lines: lighter by this share.
uniform float loose_lighter = 0.12;
// The clay turns to loose dirt over this far past the chalk line [m].
uniform float loose_ramp_m = 0.5;
// The track's moisture (its soil's, 0 dry to about 0.3 wet).
uniform float moisture = 0.15;
// Moisture at which the clay looks fully damp.
uniform float damp_moisture = 0.33;
uniform float clod_depth = 0.8;

// Where the mesh's origin lies on the track [m].
uniform vec2 origin_m = vec2(0.0);

varying vec2 track_xy;

void vertex() {
	// TrackSpace: Godot's -z down the track, -x to its left. The pieces
	// are only moved, never turned or scaled: a turned or scaled mesh
	// would break the pattern's continuity from piece to piece.
	track_xy = origin_m + vec2(-VERTEX.z, -VERTEX.x);
}

void fragment() {
	float crumb = texture(crumbs, track_xy / crumb_tile_m).r;
	float patch = texture(patches, track_xy / patch_tile_m).r;
	// Noise gathers near its middle: spread back out to the two shades.
	float shade = smoothstep(0.25, 0.75, mix(crumb, patch, patch_share));
	float across = track_xy.y;
	float roller = smoothstep(-0.3, 0.3, sin(across / roller_pass_m * PI)) * 2.0 - 1.0;
	float streak = sin(across * streak_wave_a) * sin(across * streak_wave_b + streak_phase);
	float loose = smoothstep(lane_half_m, lane_half_m + loose_ramp_m, abs(across));
	vec3 colour = mix(dark.rgb, light.rgb, shade);
	colour *= 1.0 + (roller * roller_strength + streak * streak_strength) * (1.0 - loose);
	colour *= 1.0 + loose * loose_lighter;
	ALBEDO = colour;
	float wet = clamp(moisture / damp_moisture, 0.0, 1.0);
	ROUGHNESS = clamp(mix(0.95, 0.6, wet) + loose * 0.05, 0.0, 1.0);
	// Dry clay barely reflects the sky; damp, a little.
	SPECULAR = mix(0.12, 0.35, wet);
	NORMAL_MAP = texture(clods, track_xy / crumb_tile_m).rgb;
	NORMAL_MAP_DEPTH = clod_depth * (1.0 - 0.4 * wet) * (1.0 + loose * 0.5);
}
