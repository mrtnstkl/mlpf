#version 430 core

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;

uniform mat4 model_matrix;
uniform mat4 view_proj_matrix;

out vertex_data {
    vec3 world_position;
    vec3 world_normal;
} vert;

void main() {

    vert.world_position = vec3(model_matrix * vec4(position, 1));
    vert.world_normal = normalize(transpose(inverse(mat3(model_matrix))) * normal);

    gl_Position = view_proj_matrix * model_matrix * vec4(position, 1);
}
