#version 430 core

uniform mat4 model_matrix;
uniform mat4 view_proj_matrix;

layout(location = 0) in vec3 position;
layout(location = 1) in uint id;
layout(location = 2) in float prominence;

out float vs_value;

void main() {
	vs_value = sqrt(clamp(prominence / 2000.0, 0.0, 1.0));
	gl_PointSize = 16;
	gl_Position = view_proj_matrix * model_matrix * vec4(position, 1);
}
