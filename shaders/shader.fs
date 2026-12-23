#version 330 core
// The buttons, lit by a small light that floats over the mouse (mouse_light.h)
out vec4 FragColor;
in vec4 ourColor;
in vec3 world;

uniform vec3 light;     // where the light is
uniform float glow;     // how bright it is: 0 is off
uniform int inside;     // 1 for the back of the button, seen through its clear front

const float REACH = 0.22;                       // how far the light carries
const vec3 LIGHT_COLOR = vec3(1.0, 0.96, 0.88); // a little warm

void main()
{
    FragColor = ourColor;
    if(glow <= 0.0){
        return;
    }
    // Every surface is flat, so its slope gives the direction it faces
    vec3 normal = normalize(cross(dFdx(world), dFdy(world)));
    if(normal.z < 0.0){
        normal = -normal;
    }
    vec3 to_light = light - world;
    float away = dot(to_light.xy, to_light.xy) / (REACH * REACH);
    float lit = glow / ((1.0 + away) * (1.0 + away));

    if(inside == 1){
        // Light inside the button brings out its own color
        FragColor.rgb += ourColor.rgb * lit * 0.9;
        return;
    }
    if(normal.z < 0.3){
        return;         // the sides, mostly hidden
    }
    // The highlight: strongest where the surface would mirror the light at
    // someone looking straight at the board
    vec3 halfway = normalize(normalize(to_light) + vec3(0.0, 0.0, 1.0));
    float shine = max(dot(normal, halfway), 0.0);
    bool bevel = normal.z < 0.97;
    float k = lit * (bevel ? 0.85 * pow(shine, 24.0) : 0.38 * pow(shine, 30.0));

    // Lay it over the clear surface, as a layer k opaque
    float alpha = k + ourColor.a * (1.0 - k);
    vec3 color = mix(LIGHT_COLOR, clamp(ourColor.rgb * 2.0, 0.0, 1.0), 0.2);
    FragColor = vec4((color * k + ourColor.rgb * ourColor.a * (1.0 - k)) / alpha, alpha);
}
