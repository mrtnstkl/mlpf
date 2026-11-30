#version 430 core

layout(points) in;
layout(line_strip, max_vertices = 2) out;

in float vs_leader_length[];

uniform mat4 view_proj_matrix;

void main() {
	gl_Position = view_proj_matrix * (gl_in[0].gl_Position * vec4(1, 0, 1, 1));
	EmitVertex();
	gl_Position = view_proj_matrix * (gl_in[0].gl_Position + vec4(0, vs_leader_length[0], 0, 0));
	EmitVertex();
	EndPrimitive();
}
