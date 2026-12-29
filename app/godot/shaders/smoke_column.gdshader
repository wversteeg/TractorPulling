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
// How fast the churn rises up the pillar; it goes with the puffs' speed out
// of the stack (TractorView.SMOKE_EXIT_*), so the two flow as one.
uniform float churn = 3.0;
// How much the edges churn, as a share of the pillar's width there.
uniform float ragged = 0.45;
// From this share of its reach up, it thins out into the puffs.
uniform float fade_from = 0.6;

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

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

// Smooth value noise, 0 to 1.
float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), u.x),
			mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}

// Billows: a few octaves of noise, the finer ones rising faster.
float billows(vec2 p, float t) {
	float sum = 0.0;
	float weight = 0.5;
	for (int octave = 0; octave < 4; octave++) {
		sum += weight * noise(p - vec2(0.0, t));
		p *= 2.1;
		t *= 1.6;
		weight *= 0.5;
	}
	return sum / 0.9375;
}

void fragment() {
	// UV.y is 0 at the top: up the pillar from its foot (0) to the top (1).
	float up = 1.0 - UV.y;
	float t = TIME * churn;
	float width = mix(foot, 1.0, pow(up, 0.9));
	float across = abs(UV.x - 0.5) * 2.0 / max(width, 1e-3);
	// The billows' size grows with the pillar's width, so the foot's churn
	// is fine and the top's coarse.
	vec2 at = vec2((UV.x - 0.5) / max(width, 0.25) * 2.5, up * 9.0 / (0.5 + up));
	float churned = billows(at, t);
	// A dense core, its edges soft and torn by the billows: smoke, not a tube.
	float edge = 1.0 - ragged + ragged * 2.0 * churned;
	float solid = 1.0 - smoothstep(0.45 * edge, edge, across);
	// Thinning out over its upper part, where the puffs take over.
	solid *= 1.0 - smoothstep(fade_from * reach, reach, up);
	ALBEDO = colour.rgb * (0.85 + 0.3 * churned);
	ALPHA = clamp(solid * colour.a, 0.0, 1.0);
}
