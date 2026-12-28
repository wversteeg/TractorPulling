// The crowd: every person a copy of a People mesh in one MultiMesh, with
// their own shirt (INSTANCE_CUSTOM.rgb) and skin (its alpha, 0 fair to 1
// dark), and moving on their own: a slow sway, and little hops that grow
// with `excitement` (0 calm, 1 a full pull coming). Each copy takes its
// phase and pace from a number of its own, so neighbours never move as one.
// At a full pull most of them throw their arms up (cheer_s).
// The vertex colour's alpha says what each part is, as in person.gdshader.
shader_type spatial;

uniform float excitement : hint_range(0.0, 1.0) = 0.2;

// Skin from fair to dark, and the vertex colours, are written as sRGB
// like every colour in GDScript; to_linear brings them to the light maths'
// space, as `source_color` does for a uniform.
const vec3 FAIR = vec3(0.93, 0.76, 0.64);
const vec3 DARK = vec3(0.42, 0.28, 0.2);

vec3 to_linear(vec3 c) {
	return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

// How long since a full pull: most of the crowd throws its arms up, each
// a moment after the others, pumps them, and lets them down again by
// cheer_for_s; far past it (the default) nobody does [s].
uniform float cheer_s = 1000.0;
uniform float cheer_for_s = 4.0;
// The cheer: this share of the crowd raises its arms, each up to
// cheer_delay_s after the full pull, taking cheer_rise_s; the arms turn up
// this far, opened out into a V this far, and pump this much [s, rad].
uniform float cheer_share = 0.75;
uniform float cheer_delay_s = 0.6;
uniform float cheer_rise_s = 0.35;
uniform float arms_up_rad = 2.6;
uniform float arms_out_rad = 0.35;
uniform float pump_rad = 0.25;
// How far out from the middle the shoulders are (People.SHOULDER_M) [m].
uniform float shoulder_out_m = 0.24;

varying vec4 part;
varying vec4 person;
// How light this one's trousers are, times the model's.
varying float trousers;

float random(float seed) {
	return fract(sin(seed * 12.9898) * 43758.5453);
}

// `v` turned by `angle` about the unit `axis` (Rodrigues).
vec3 turned(vec3 v, vec3 axis, float angle) {
	float c = cos(angle);
	float s = sin(angle);
	return v * c + cross(axis, v) * s + axis * dot(axis, v) * (1.0 - c);
}

void vertex() {
	// The skin's random number too: the crowd is drawn in pieces, each
	// counting its copies from 0.
	float id = float(INSTANCE_ID) + 100.0 * INSTANCE_CUSTOM.a;
	float phase = random(id) * 6.2831;
	float pace = 5.0 + 4.0 * random(id + 7.0);
	// Only a share of the crowd jumps, more as it gets louder.
	float jumps = step(random(id + 3.0), 0.25 + 0.6 * excitement);
	// Arms up at a full pull: each arm (UV2.x, its side) turned forward and
	// up about its shoulder (UV: its height and how far forward), opened a
	// little into a V, pumping.
	float delay = cheer_delay_s * random(id + 5.0);
	float cheers = step(random(id + 9.0), cheer_share);
	float up = cheers * smoothstep(delay, delay + cheer_rise_s, cheer_s)
			* (1.0 - smoothstep(cheer_for_s - 0.6, cheer_for_s, cheer_s));
	float side = sign(UV2.x);
	float arm = abs(UV2.x) * up;
	if (arm > 0.0) {
		vec3 shoulder = vec3(side * shoulder_out_m, UV.x, UV.y);
		float lift = -(arms_up_rad + pump_rad * sin(cheer_s * pace * 1.5 + phase)) * arm;
		vec3 v = turned(VERTEX - shoulder, vec3(1.0, 0.0, 0.0), lift);
		v = turned(v, vec3(0.0, 0.0, 1.0), -side * arms_out_rad * arm);
		VERTEX = shoulder + v;
		NORMAL = turned(turned(NORMAL, vec3(1.0, 0.0, 0.0), lift), vec3(0.0, 0.0, 1.0),
				-side * arms_out_rad * arm);
	}
	float hop = max(0.0, sin(TIME * pace + phase));
	VERTEX.y += hop * hop * (0.02 + 0.14 * excitement * jumps);
	// The sway is about the feet: more at the head.
	VERTEX.x += sin(TIME * 1.3 + phase) * 0.03 * VERTEX.y;
	part = COLOR;
	person = INSTANCE_CUSTOM;
	trousers = mix(0.4, 2.0, random(id + 11.0));
}

void fragment() {
	vec3 colour = part.rgb;
	if (part.a < 0.25) {
		colour = person.rgb;
	} else if (part.a < 0.75) {
		colour = mix(FAIR, DARK, person.a);
	} else if (part.a < 0.9) {
		colour *= trousers;
	}
	ALBEDO = to_linear(colour);
	ROUGHNESS = 0.85;
}
