// A floodlight's beam made visible by the evening's haze: a cone from the
// lamp (UV.y 0) to the ground (UV.y 1), added to what is behind it,
// brightest at the lamp, fading down the beam, and soft at its sides (where
// the eye looks through little of the cone).
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled;

uniform vec4 colour : source_color = vec4(1.0, 0.93, 0.8, 1.0);
// How much light the haze scatters at the lamp, and how fast it fades down
// the beam and towards its edges.
uniform float strength = 0.08;
uniform float fade_down = 3.0;
uniform float edge_sharpness = 2.0;
// Nearer the eye than this the haze thins out to nothing: a beam passing
// by the camera is not a wall of light [m].
uniform float near_fade_m = 8.0;

void fragment() {
	float down = pow(1.0 - clamp(UV.y, 0.0, 1.0), fade_down);
	float through = pow(abs(dot(normalize(NORMAL), normalize(VIEW))), edge_sharpness);
	ALBEDO = colour.rgb;
	float near = smoothstep(0.0, near_fade_m, length(VERTEX));
	ALPHA = strength * down * through * near;
}
