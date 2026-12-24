// One person (People): the vertex colour's alpha says what each part is,
// 0 the shirt, 0.5 skin, more a fixed colour (trousers, shoes, hair).
// The seated driver moves (TractorView): the body leans back and sways
// about the hips, and the arms follow the steering wheel, each vertex as
// far as it is along the arm (UV.x, People.arm_reach()): the hands turn
// with the wheel, the elbows move after them. Everyone else keeps the
// defaults, which move nothing. A standing official walks (Flagman): the
// legs swing about the hips and the right arm the other way from the
// shoulder, each vertex as its UV2 says (People.walk_swing()).
shader_type spatial;

uniform vec4 shirt : source_color = vec4(0.2, 0.4, 0.8, 1.0);
// 0 fair to 1 dark.
uniform float skin = 0.3;

// Skin from fair to dark, and the vertex colours, are written as sRGB
// like every colour in GDScript; to_linear brings them to the light maths'
// space, as `source_color` does for a uniform.
const vec3 FAIR = vec3(0.93, 0.76, 0.64);
const vec3 DARK = vec3(0.42, 0.28, 0.2);

vec3 to_linear(vec3 c) {
	return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

// The steering wheel's middle and axis, where the left hand holds its rim
// (the right hand's mirrored), and how far the hands are turned with it
// [m, rad, in the person's own space].
uniform vec3 wheel_centre = vec3(0.0);
uniform vec3 wheel_axis = vec3(0.0, 1.0, 0.0);
uniform vec3 left_grip = vec3(0.0);
uniform float hands_rad = 0.0;
// Along the arm, where the wrist starts to turn with the hand.
const float WRIST_REACH = 0.8;
// The body about the hips: leaning back (positive) and to the person's
// left (positive), above the lap fully by the chest [m, rad].
uniform vec3 hips = vec3(0.0);
uniform float lean_rad = 0.0;
uniform float sway_rad = 0.0;
uniform float lap_y = 0.5;
uniform float chest_y = 0.8;
// The walk: the left leg swung forward by this now (the right back), about
// the hips; the right arm swung forward with it by `arm_share` of it
// [rad, m].
uniform float walk_rad = 0.0;
uniform float walk_hips_y = 0.92;
uniform vec3 walk_shoulder = vec3(-0.24, 1.43, 0.0);
uniform float arm_share = 0.7;

varying vec4 part;

// `v` turned by `angle` about the unit `axis` (Rodrigues).
vec3 turned(vec3 v, vec3 axis, float angle) {
	float c = cos(angle);
	float s = sin(angle);
	return v * c + cross(axis, v) * s + axis * dot(axis, v) * (1.0 - c);
}

void vertex() {
	part = COLOR;
	// Walking: forward is +z; turning about +x by a negative angle swings
	// a foot (below the hips) forward.
	vec3 walk_hips = vec3(0.0, walk_hips_y, 0.0);
	float leg = -walk_rad * UV2.x;
	VERTEX = walk_hips + turned(VERTEX - walk_hips, vec3(1.0, 0.0, 0.0), leg);
	NORMAL = turned(NORMAL, vec3(1.0, 0.0, 0.0), leg);
	// The right arm forward with the left leg.
	float arm = -walk_rad * arm_share * UV2.y;
	VERTEX = walk_shoulder + turned(VERTEX - walk_shoulder, vec3(1.0, 0.0, 0.0), arm);
	NORMAL = turned(NORMAL, vec3(1.0, 0.0, 0.0), arm);
	float reach = UV.x;
	// The body leans; the hands stay on the wheel, the arms between.
	float body = smoothstep(lap_y, chest_y, VERTEX.y) * (1.0 - reach);
	vec3 from_hips = VERTEX - hips;
	from_hips = turned(from_hips, vec3(1.0, 0.0, 0.0), -lean_rad * body);
	from_hips = turned(from_hips, vec3(0.0, 0.0, 1.0), -sway_rad * body);
	NORMAL = turned(turned(NORMAL, vec3(1.0, 0.0, 0.0), -lean_rad * body),
			vec3(0.0, 0.0, 1.0), -sway_rad * body);
	VERTEX = hips + from_hips;
	// The hand goes round with the rim; the arm is carried along by as much
	// as it reaches, not turned about the wheel: its elbow stays low.
	vec3 grip = left_grip * vec3(sign(VERTEX.x), 1.0, 1.0);
	vec3 carried = turned(grip - wheel_centre, wheel_axis, hands_rad)
			- (grip - wheel_centre);
	float hand = hands_rad * smoothstep(WRIST_REACH, 1.0, reach);
	VERTEX = grip + turned(VERTEX - grip, wheel_axis, hand) + carried * reach;
	NORMAL = turned(NORMAL, wheel_axis, hand);
}

void fragment() {
	vec3 colour = to_linear(part.rgb);
	if (part.a < 0.25) {
		// Already linear: `source_color` converted it.
		colour = shirt.rgb;
	} else if (part.a < 0.75) {
		colour = to_linear(mix(FAIR, DARK, skin));
	}
	ALBEDO = colour;
	ROUGHNESS = 0.85;
}
