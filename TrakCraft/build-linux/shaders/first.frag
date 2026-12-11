#version 330 core
in vec2 vUV;
in float vLight;
out vec4 FragColor;

uniform sampler2D atlas;

void main() {
    vec4 tex = texture(atlas, vUV);
    FragColor = vec4(tex.rgb * vLight, 1.0);
}