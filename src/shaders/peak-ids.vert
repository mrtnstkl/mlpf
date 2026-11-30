#version 430 core

layout(location = 0) in vec3 position;
layout(location = 1) in vec2 label_uv;
layout(location = 2) in vec2 label_dimensions;
layout(location = 3) in uint id;

uniform mat4 model_matrix;
uniform mat4 view_proj_matrix;
uniform vec3 camera_position;
uniform float leader_scale;
uniform uint id_offset;

out flat uint vs_id;

void main() {
	vs_id = id | id_offset;
	gl_PointSize = 1;

	const vec4 world_pos = model_matrix * vec4(position, 1);
	const float leader_length = leader_scale * pow(length(world_pos.xyz - camera_position), 2);
	gl_Position = view_proj_matrix * (world_pos + vec4(0, leader_length, 0, 0));
}
