// A heavy smoker's pillar of smoke straight out of its stack: as narrow as
// the pipe at its foot (foot, a share of the quad's width), widening as it
// rises, its edges churning upward, solid until near the top it reaches
// (reach, a share of the quad's height), where it frays into the puffs
// that spread it into a cloud. A quad turned to face the camera about its
// upright axis, which leans back as the tractor drives on.
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 colour : source_color = vec4(0.0, 0.0, 0.0, 1.0);
uniform float foot = 0.2;
uniform float reach = 1.0;
// How fast the churn rises up the pillar.
uniform float churn = 1.5;
// How much the edges churn, as a share of the pillar's width there.
uniform float ragged = 0.2;

void vertex() {
	vec3 up = normalize(MODEL_MATRIX[1].xyz);
	vec3 side = cross(up, INV_VIEW_MATRIX[2].xyz);
	// Seen from straight above or below, any side will do: the camera's.
	side = dot(side, side) > 1e-6 ? normalize(side) : INV_VIEW_MATRIX[0].xyz;
	vec3 facing = cross(side, up);
	float height = length(MODEL_MATRIX[1].xyz);
	float width = length(MODEL_MATRIX[0].xyz);
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(vec4(side * width, 0.0), vec4(up * height, 0.0),
			vec4(facing, 0.0), MODEL_MATRIX[3]);
}

void fragment() {
	// UV.y is 0 at the top: up the pillar from its foot (0) to the top (1).
	float up = 1.0 - UV.y;
	float t = TIME * churn;
	float wave = 0.5 * sin(up * 23.0 - t * 7.0 + UV.x * 5.0)
			+ 0.3 * sin(up * 41.0 - t * 11.0)
			+ 0.2 * sin(up * 9.0 - t * 3.0 + UV.x * 13.0);
	float width = mix(foot, 1.0, pow(up, 0.9)) * (1.0 - ragged + ragged * wave);
	float across = abs(UV.x - 0.5) * 2.0;
	float solid = 1.0 - smoothstep(0.65 * width, width, across);
	solid *= 1.0 - smoothstep(0.75 * reach, reach, up);
	ALBEDO = colour.rgb * (0.9 + 0.1 * wave);
	ALPHA = solid * colour.a;
}
