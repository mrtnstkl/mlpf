#version 430 core

layout(location = 30) uniform sampler2D color_texture;
//layout(location = 31) uniform vec3 color;

in float vs_value;

out vec4 fragColor;

void main() {
	const float value = texture(color_texture, vec2(gl_PointCoord.x, -gl_PointCoord.y)).r;
	if (value < 0.5) discard; 
	fragColor = vec4(mix(vec3(0.1451, 0.0, 0.1412), vec3(1, 0, 0.97), vs_value), value);
}
