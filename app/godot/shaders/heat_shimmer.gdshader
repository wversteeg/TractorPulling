// The heat over a stack: the scene behind a column of hot air, bent a
// little by waves that rise with it. A quad turned to face the camera
// about its upright axis; strongest in its middle, gone at its edges.
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, shadows_disabled;

uniform sampler2D screen : hint_screen_texture, filter_linear;
// How hard the air shimmers, 0 (not at all) to 1 (on full fuel).
uniform float strength = 0.0;
// The most the scene is bent, as a share of the screen.
uniform float bend = 0.006;
// How fast the waves rise, and how many fit in the column.
uniform float rise = 3.0;
uniform float waves = 5.0;

void vertex() {
	vec3 up = normalize(MODEL_MATRIX[1].xyz);
	vec3 side = cross(up, INV_VIEW_MATRIX[2].xyz);
	// Seen from straight above or below, any side will do: the camera's.
	side = dot(side, side) > 1e-6 ? normalize(side) : INV_VIEW_MATRIX[0].xyz;
	vec3 facing = cross(side, up);
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(vec4(side, 0.0), vec4(up, 0.0), vec4(facing, 0.0),
			MODEL_MATRIX[3]);
}

void fragment() {
	// UV.y is 0 at the top: the column thins out as it rises.
	float across = sin(UV.x * TAU * 0.5);
	float along = smoothstep(0.0, 0.15, 1.0 - UV.y) * (1.0 - UV.y);
	float fade = across * along;
	float t = TIME * rise;
	vec2 wave = vec2(sin(UV.y * waves * TAU + t + 3.0 * UV.x),
			cos(UV.y * waves * 0.7 * TAU + 0.8 * t - 5.0 * UV.x));
	ALBEDO = texture(screen, SCREEN_UV + wave * bend * strength * fade).rgb;
	ALPHA = clamp(fade * 4.0, 0.0, 1.0);
}
