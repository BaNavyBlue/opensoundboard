#version 330 core
// A rectangle over the whole board, made without any vertex data
out vec2 TexCoord;
out vec2 world;         // where this is in the scene, as in shader.vs

uniform vec2 part;      // how much of the picture shows, across and down

void main()
{
    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0;
    gl_Position = vec4(corner, 0.0, 1.0);
    TexCoord = 0.5 + vec2(corner.x, -corner.y) * 0.5 * part;
    world = corner * vec2(16.0 / 9.0, 1.0) * 0.70020753820969;  // tan(35 degrees)
}
