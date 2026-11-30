#version 430 core

uniform mat4 model_matrix;
uniform vec3 camera_position;

layout(location = 0) in vec3 position;
layout(location = 1) in vec2 label_uv;
layout(location = 2) in vec2 label_dimensions;
layout(location = 3) in uint id;

out float vs_leader_length;

uniform float leader_scale;

void main() {
	const vec4 world_pos = model_matrix * vec4(position, 1);
	const float leader_length = leader_scale * pow(length(world_pos.xyz - camera_position), 2);

	vs_leader_length = leader_length;
	gl_Position = world_pos;
}
