// Cameras and phones in the crowd flashing at a full pull: a small soft
// spot facing the camera, dark but for a moment at each of two random
// times in the cheer (INSTANCE_CUSTOM.r and .g, shares of flash_for_s).
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled;

// Since the full pull, far past the cheer when there is none [s].
uniform float cheer_s = 1000.0;
// Flashes fall within this long after the full pull, and each lasts about
// this long [s].
uniform float flash_for_s = 3.0;
uniform float flash_s = 0.05;
uniform float glow = 6.0;

varying float brightness;

float flash(float at_s) {
	float since = cheer_s - at_s;
	return since < 0.0 ? 0.0 : exp(-since / flash_s);
}

void vertex() {
	// Facing the camera wherever it is.
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(INV_VIEW_MATRIX[0], INV_VIEW_MATRIX[1],
			INV_VIEW_MATRIX[2], MODEL_MATRIX[3]);
	brightness = flash(INSTANCE_CUSTOM.r * flash_for_s) + flash(INSTANCE_CUSTOM.g * flash_for_s);
}

void fragment() {
	float r = length(UV - vec2(0.5)) * 2.0;
	ALBEDO = vec3(1.0, 0.98, 0.95) * glow;
	ALPHA = clamp(brightness, 0.0, 1.0) * clamp(1.0 - r, 0.0, 1.0);
}
