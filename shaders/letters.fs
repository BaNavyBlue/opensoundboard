#version 330 core
in vec2 cut;
out vec4 pixel;

uniform sampler2D letters;  // only red: how much of each pixel is ink
uniform vec3 ink;

void main()
{
    pixel = vec4(ink, texture(letters, cut).r);
}
