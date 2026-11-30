
#version 430 core

in vertex_data{
    vec3 world_position;
    vec3 world_normal;
    vec2 uv_coord;
} vert;

uniform vec3 material_color;

uniform vec4 material_coefficients;
#define ambient_constant material_coefficients.x
#define diffuse_constant material_coefficients.y
#define specular_constant material_coefficients.z
#define specular_alpha material_coefficients.a

uniform vec3 directional_light_color;
uniform vec3 directional_light_direction;

uniform vec3 camera_position;

uniform sampler2D color_texture;


layout(location = 0) out vec4 fragColor;

void main() {
    // Normalize the normal since it might not be of unit length
    vec3 norm = normalize(vert.world_normal);

    // Calculate the direction to the light source
    vec3 lightDir = normalize(-directional_light_direction);

    // Ambient lighting
    vec3 ambient = ambient_constant * directional_light_color;

    // Diffuse lighting
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diffuse_constant * diff * directional_light_color;

    // Specular lighting
    vec3 viewDir = normalize(camera_position - vert.world_position);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), specular_alpha);
    vec3 specular = specular_constant * spec * directional_light_color;

    // Combine the components
    vec4 tex_sample = texture(color_texture, vert.uv_coord);
    vec3 result = (ambient + diffuse + specular) * tex_sample.xyz * material_color;

    // Output the final color
    fragColor = vec4(result, tex_sample.w);
}