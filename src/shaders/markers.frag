#version 430 core

layout(location = 30) uniform sampler2D color_texture;
//layout(location = 31) uniform vec3 color;

in vec3 vs_color;

out vec4 fragColor;

void main() {
	const float value = texture(color_texture, vec2(gl_PointCoord.x, -gl_PointCoord.y)).r;
	if (value < 0.5) discard; 
	fragColor = vec4(vs_color, value);
}
