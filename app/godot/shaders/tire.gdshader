// A tire squashed on the ground: every point below the ground comes up onto
// it, a flat contact patch as long as the deflection makes it, and the
// sidewalls bulge out over it. Worked in the world, so the tread spins
// through the patch while the patch stays under the axle. The game sets
// the axle and the deflection each frame (TractorView).
shader_type spatial;
// VERTEX and NORMAL in the world: no matrix per vertex.
render_mode world_vertex_coords;

uniform vec4 colour : source_color = vec4(0.08, 0.08, 0.08, 1.0);
uniform float roughness = 0.9;
// The axle's centre and its direction, in the world.
uniform vec3 axle_centre = vec3(0.0);
uniform vec3 axle_direction = vec3(1.0, 0.0, 0.0);
uniform float ground_y = 0.0;
// How far the tire is squashed, and half its width [m].
uniform float deflection_m = 0.0;
uniform float half_width_m = 0.3;
// The sidewall's bulge per unit of deflection, and where round the tire
// it starts: the cosine of its angle from straight down.
uniform float bulge = 0.5;
uniform float bulge_from_cos = 0.6;

void vertex() {
	vec3 world = VERTEX;
	vec3 from_axle = world - axle_centre;
	float along = dot(from_axle, axle_direction);
	vec3 radial = from_axle - along * axle_direction;
	float r = length(radial);
	float down = r > 0.0 ? -radial.y / r : 0.0;
	float near_patch = clamp((down - bulge_from_cos) / (1.0 - bulge_from_cos), 0.0, 1.0);
	float on_side = clamp(abs(along) / half_width_m, 0.0, 1.0);
	world += axle_direction * sign(along) * bulge * deflection_m * near_patch * near_patch
			* on_side;
	world.y = max(world.y, ground_y);
	VERTEX = world;
}

void fragment() {
	ALBEDO = colour.rgb;
	ROUGHNESS = roughness;
}
