#version 430 core

in flat uint vs_id;

out uint fragColor;

void main() {
	fragColor = vs_id;
}
