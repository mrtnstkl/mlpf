#version 430 core


in vertex_data {
    vec3 world_position;
    vec3 world_normal;
} vert;

layout(location = 0) out vec4 fragColor;

void main() {	
	fragColor = vec4(0.5, 0.2, 0.8, 1.0);
}
