#version 330 core
// A line of text (font.h)
layout (location = 0) in vec3 corner;
layout (location = 1) in vec2 from;     // where that is in the picture of all the letters

uniform mat4 place;     // puts the line on the screen

out vec2 cut;

void main()
{
    cut = from;
    gl_Position = place * vec4(corner, 1.0);
}
