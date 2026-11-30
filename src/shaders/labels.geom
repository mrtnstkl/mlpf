#version 430 core

layout (points) in;
layout (triangle_strip, max_vertices = 6) out;

in vec2 vs_label_uv[];
in float vs_w_component[];
in vec2 vs_label_dimensions[];

uniform vec2 label_padding;
uniform vec2 screen_dimensions;
uniform vec2 label_atlas_dimensions;

out vec2 gs_uv;

in float vs_opacity[];
out float gs_opacity;

void main() {
	gs_opacity = vs_opacity[0];

	const vec2 dimensions = ((vs_label_dimensions[0] + label_padding * 2) / screen_dimensions) * 2;
	const vec2 uv_min = vs_label_uv[0] / label_atlas_dimensions * vec2(1, -1);
	const vec2 uv_max = (vs_label_uv[0] + vs_label_dimensions[0]) / label_atlas_dimensions * vec2(1, -1);

	const vec4 origin = gl_in[0].gl_Position - vec4(dimensions.x * 0.5, dimensions.y * 0.5, 0, 0);

	gl_Position = (origin) * vs_w_component[0];
	gs_uv = vec2(uv_min.x, uv_max.y);
	EmitVertex();
	gl_Position = (origin + vec4(0, dimensions.y, 0, 0)) * vs_w_component[0];
	gs_uv = vec2(uv_min.x, uv_min.y);
	EmitVertex();
	gl_Position = (origin + vec4(dimensions.x, 0, 0, 0)) * vs_w_component[0];
	gs_uv = vec2(uv_max.x, uv_max.y);
	EmitVertex();
	EndPrimitive();
	
	gl_Position = (origin + vec4(dimensions.x, dimensions.y, 0, 0)) * vs_w_component[0];
	gs_uv = vec2(uv_max.x, uv_min.y);
	EmitVertex();
	gl_Position = (origin + vec4(dimensions.x, 0, 0, 0)) * vs_w_component[0];
	gs_uv = vec2(uv_max.x, uv_max.y);
	EmitVertex();
	gl_Position = (origin + vec4(0, dimensions.y, 0, 0)) * vs_w_component[0];
	gs_uv = vec2(uv_min.x, uv_min.y);
	EmitVertex();
	EndPrimitive();
}
