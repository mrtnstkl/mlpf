#version 430 core

uniform mat4 model_matrix;
uniform mat4 view_proj_matrix;
uniform vec3 camera_position;

layout(location = 0) in vec3 position;
layout(location = 1) in vec2 label_uv;
layout(location = 2) in vec2 label_dimensions;
layout(location = 3) in uint id;
layout(location = 4) in float importance;
layout(location = 5) in float shift;

out vec2 vs_label_uv;
out vec2 vs_label_dimensions;
out float vs_w_component;
out float vs_opacity;

uniform vec2 screen_dimensions;
uniform float leader_scale;

void main() {

	const vec4 world_pos = model_matrix * vec4(position, 1);
	const float distance = length(world_pos.xyz - camera_position);
	const float leader_length = leader_scale * pow(distance, 2);

	vs_label_uv = label_uv + vec2(0, 1);
	vs_label_dimensions = label_dimensions;
	vs_opacity = clamp(200.0 / distance, 0.3, 0.9);

	const vec4 clip_space_position = view_proj_matrix * (world_pos + vec4(0, leader_length, 0, 0));
	vs_w_component = clip_space_position.w;
	gl_Position = clip_space_position / clip_space_position.w + vec4(0, (40 + shift * -2) / screen_dimensions.y, 0, 0);
}
