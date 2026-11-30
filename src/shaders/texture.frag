#version 430 core

out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D color_texture;
uniform float opacity;

void main() {
	FragColor = vec4(texture(color_texture, TexCoords).xyz, opacity);
}