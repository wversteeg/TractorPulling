// The venue's sky (VenueView.environment(), light()): a gradient from the
// zenith to the horizon and the ground below it, the sun's disk and glow,
// and a layer of clouds as much of the sky as the weather covers. The
// clouds lie on a flat layer overhead, so they bunch and flatten toward the
// horizon; lit from the sun's side, darker underneath, and greyer and
// heavier the more of the sky they cover. With no cloud octaves (the low
// graphics level) the sky is the gradient alone, paled toward the clouds'
// grey as much as they cover.
shader_type sky;
render_mode use_debanding;

uniform vec3 sky_top : source_color = vec3(0.13, 0.33, 0.72);
uniform vec3 horizon : source_color = vec3(0.66, 0.77, 0.9);
uniform vec3 ground_horizon : source_color = vec3(0.45, 0.4, 0.32);
uniform vec3 ground : source_color = vec3(0.22, 0.19, 0.14);
// How the gradient bends from the horizon's colour to the zenith's (a
// smaller power keeps the horizon's band thin).
uniform float sky_curve = 0.35;
// The sun: its disk's size in degrees and its glow round it, both hidden
// as much as the clouds cover them.
uniform float sun_disk_deg = 1.2;
uniform float sun_glow = 0.35;
// The share of the sky the clouds cover, 0 a clear sky to 1 overcast.
uniform float cover : hint_range(0.0, 1.0) = 0.15;
// The clouds' lit side and their underside.
uniform vec3 cloud_lit : source_color = vec3(1.0, 0.98, 0.95);
uniform vec3 cloud_shade : source_color = vec3(0.55, 0.58, 0.64);
// Detail of the clouds' edges: 0 draws no clouds.
uniform int octaves = 5;
// Where on the layer the clouds lie (a venue's own sky).
uniform vec2 offset = vec2(0.0);
// How big a cloud is on the layer: a larger scale, smaller clouds.
uniform float scale = 0.9;

float hash(vec2 p) {
	p = fract(p * vec2(123.34, 456.21));
	p += dot(p, p + 45.32);
	return fract(p.x * p.y);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), u.x),
			mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}

// Fractal noise, 0..1, with `count` octaves.
float fbm(vec2 p, int count) {
	float sum = 0.0;
	float amplitude = 0.5;
	float total = 0.0;
	for (int i = 0; i < count; i++) {
		sum += amplitude * noise(p);
		total += amplitude;
		p = p * 2.03 + vec2(17.1, 9.7);
		amplitude *= 0.5;
	}
	return sum / max(total, 0.0001);
}

void sky() {
	vec3 dir = normalize(EYEDIR);
	float up = dir.y;
	vec3 colour;
	if (up >= 0.0) {
		colour = mix(horizon, sky_top, pow(up, sky_curve));
	} else {
		colour = mix(ground_horizon, ground, clamp(pow(-up, 0.5), 0.0, 1.0));
	}
	// A heavier sky greys and dims the blue between the clouds too.
	vec3 grey = vec3(dot(colour, vec3(0.3, 0.59, 0.11)));
	colour = mix(colour, mix(grey, cloud_shade, 0.5), cover * cover * 0.8);

	float sun_seen = 0.0;
	vec3 sun_colour = vec3(0.0);
	if (LIGHT0_ENABLED) {
		float facing = dot(dir, LIGHT0_DIRECTION);
		float disk = cos(radians(sun_disk_deg));
		sun_seen = smoothstep(disk - 0.00015, disk, facing);
		sun_colour = LIGHT0_COLOR * LIGHT0_ENERGY;
		colour += sun_colour * pow(max(facing, 0.0), 64.0) * sun_glow;
	}

	float covered = 0.0;
	if (octaves > 0 && up > 0.0) {
		// The layer seen at this direction: far away near the horizon.
		vec2 layer = dir.xz / (up + 0.08) * scale + offset;
		float shape = fbm(layer, octaves);
		// The threshold falls as the cover rises: few small clouds on a
		// clear day, the whole sky one grey deck overcast.
		float from = mix(0.72, 0.05, cover);
		covered = smoothstep(from, from + 0.18, shape);
		// Thin out toward the horizon, where the layer's detail aliases.
		covered *= smoothstep(0.0, 0.12, up);
		// Lit from the sun: a second look a step toward it finds the
		// cloud's thick (darker) or thin (lit) side.
		vec2 toward_sun = LIGHT0_ENABLED ? normalize(LIGHT0_DIRECTION.xz + vec2(0.0001)) : vec2(0.0);
		float behind = fbm(layer + toward_sun * 0.12, max(octaves - 2, 1));
		float thick = clamp((behind - shape) * 4.0 + 0.5, 0.0, 1.0);
		vec3 lit = cloud_lit * (LIGHT0_ENABLED ? LIGHT0_COLOR : vec3(1.0));
		vec3 cloud = mix(lit, cloud_shade, thick * 0.7 + cover * 0.3);
		// A deck overcast: the middle of the sky darker than its edges.
		cloud *= mix(1.0, 0.85 + 0.15 * (1.0 - shape), cover);
		colour = mix(colour, cloud, covered);
	} else if (up > 0.0) {
		covered = cover * 0.8;
		colour = mix(colour, cloud_shade, covered);
	}
	colour += sun_colour * sun_seen * (1.0 - covered) * 8.0;
	COLOR = colour;
}
