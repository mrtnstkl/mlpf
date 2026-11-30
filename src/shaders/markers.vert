#version 430 core

uniform mat4 model_matrix;
uniform mat4 view_proj_matrix;
uniform vec3 camera_position;
uniform float leader_scale;

layout(location = 0) in vec3 position;
layout(location = 1) in vec2 label_uv;
layout(location = 2) in vec2 label_dimensions;
layout(location = 3) in uint id;
layout(location = 4) in float importance;

out vec3 vs_color;

void main() {
	const vec4 world_pos = model_matrix * vec4(position, 1);
	const float leader_length = leader_scale * pow(length(world_pos.xyz - camera_position), 2);

	if (importance < 100)
		vs_color = vec3(0);
	else if (importance < 500)
		vs_color = vec3(0.0, 0.3176, 1.0);
	else if (importance < 1000)
		vs_color = vec3(0.0, 0.8275, 0.1804);
	else if (importance < 2000)
		vs_color = vec3(1.0, 0.651, 0.0);
	else
		vs_color = vec3(1.0, 0.0, 0.0);

	gl_PointSize = 16;
	gl_Position = view_proj_matrix * (world_pos + vec4(0, leader_length, 0, 0));
}
