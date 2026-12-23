#version 330 core
// The picture behind the board, lit by the light over the mouse (mouse_light.h)
out vec4 FragColor;
in vec2 TexCoord;
in vec2 world;

uniform sampler2D picture;
uniform float brightness;   // 0 black to 1 as the picture is
uniform vec3 light;
uniform float glow;
uniform float reach;

void main()
{
    vec2 off = light.xy - world;
    float away = dot(off, off) / (reach * reach);
    float lit = glow / ((1.0 + away) * (1.0 + away));
    // In proportion to brightness, so a dim picture stays behind the buttons
    vec3 color = texture(picture, TexCoord).rgb * brightness * (1.0 + 1.2 * lit * vec3(1.0, 0.96, 0.88));
    FragColor = vec4(color, 1.0);
}
