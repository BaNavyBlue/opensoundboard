#version 330 core
// Plain colored shapes: the menus and the boxes (triangles.h)
layout (location = 0) in vec3 corner;
layout (location = 1) in vec4 paint;

uniform mat4 place;     // puts them on the screen

out vec4 color;

void main()
{
    color = paint;
    gl_Position = place * vec4(corner, 1.0);
}
