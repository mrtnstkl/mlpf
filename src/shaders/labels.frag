#version 430 core

uniform vec4 bg_color;
uniform vec4 text_color;
uniform sampler2D color_texture;

in vec2 gs_uv;
in float gs_opacity;

out vec4 fragColor;

void main() {
	fragColor = vec4(
		(texture(color_texture, gs_uv).x * text_color
		+ (1.f - texture(color_texture, gs_uv).x) * bg_color).xyz,
		gs_opacity);
}
