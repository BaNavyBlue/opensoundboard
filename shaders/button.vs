#version 330 core
// The buttons (button.cpp)
layout (location = 0) in vec3 corner;
layout (location = 1) in vec4 paint;

uniform mat4 model;     // puts the button in the scene
uniform mat4 camera;    // puts the scene on the screen

out vec4 color;
out vec3 world;         // where this is in the scene, for the lighting

void main()
{
    vec4 spot = model * vec4(corner, 1.0);
    gl_Position = camera * spot;
    color = paint;
    world = spot.xyz;
}
