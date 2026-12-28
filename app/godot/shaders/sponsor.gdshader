// A sponsor's board: the logo in the middle of a plain background, drawn in
// one face, so the logo cannot flicker against the board from far down the
// track.
shader_type spatial;

uniform vec4 background : source_color = vec4(1.0);
uniform sampler2D logo : source_color, repeat_disable, filter_linear_mipmap_anisotropic;
// The share of the board the logo covers, across and up.
uniform vec2 logo_share = vec2(1.0);
// A little light of its own: the boards along one side of the track always
// have the sun behind them, and must still be read.
uniform float glow = 0.3;

void fragment() {
	vec2 at = (UV - 0.5) / logo_share + 0.5;
	vec4 colour = texture(logo, at);
	vec2 inside = step(vec2(0.0), at) * step(at, vec2(1.0));
	ALBEDO = mix(background.rgb, colour.rgb, colour.a * inside.x * inside.y);
	ROUGHNESS = 0.7;
	EMISSION = ALBEDO * glow;
}
