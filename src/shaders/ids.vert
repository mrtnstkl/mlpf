#version 430 core

layout(location = 0) in vec3 position;
layout(location = 1) in uint id;

uniform mat4 model_matrix;
uniform mat4 view_proj_matrix;
uniform uint id_offset;

out flat uint vs_id;

void main() {
	vs_id = id | id_offset;
	gl_PointSize = 1;

	gl_Position = view_proj_matrix * model_matrix * vec4(position, 1);
}
