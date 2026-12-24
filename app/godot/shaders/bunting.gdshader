// Bunting: small pennants on a string, each its own colour (the instance's),
// swinging in the wind about the string (UV.y 0 at the string, 1 at the
// tip), each a little out of step with its neighbours.
shader_type spatial;
render_mode cull_disabled;

// The wind's swing at the tip [m], and how fast [rad/s].
uniform float swing_m = 0.05;
uniform float rate_rad_s = 4.0;

void vertex() {
	vec3 at = (MODEL_MATRIX * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	float wave = sin(TIME * rate_rad_s + at.z * 1.7 + at.x * 0.9)
			+ 0.35 * sin(TIME * rate_rad_s * 1.9 + at.z * 3.1);
	VERTEX.x += wave * swing_m * UV.y;
}

void fragment() {
	ALBEDO = COLOR.rgb;
	ROUGHNESS = 0.85;
}
