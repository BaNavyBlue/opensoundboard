#version 330 core
// The buttons, lit by a small light that floats over the mouse (mouse_light.h)
out vec4 pixel;
in vec4 color;
in vec3 world;

uniform vec3 light;     // where the light is
uniform float glow;     // how bright it is: 0 is off
uniform float reach;    // how far it carries
uniform float solid;    // 1 for the usual buttons, down to 0 for clear ones
uniform int inside;     // 1 for the back of the button, seen through its clear front

const vec3 LIGHT_COLOR = vec3(1.0, 0.96, 0.88); // a little warm

void main()
{
    pixel = color;
    // Every surface is flat, so its slope gives the direction it faces
    vec3 normal = normalize(cross(dFdx(world), dFdy(world)));
    if(normal.z < 0.0){
        normal = -normal;
    }
    bool bevel = normal.z > 0.3 && normal.z < 0.97;
    if(!bevel){
        pixel.a *= solid;   // the bevel stays, to show where the button is
    }
    if(glow <= 0.0){
        return;
    }
    vec3 to_light = light - world;
    float away = dot(to_light.xy, to_light.xy) / (reach * reach);
    float lit = glow / ((1.0 + away) * (1.0 + away));

    if(inside == 1){
        // Light inside the button brings out its own color
        pixel.rgb += color.rgb * lit * 0.9;
        return;
    }
    if(normal.z < 0.3){
        return;         // the sides, mostly hidden
    }
    // The highlight: strongest where the surface would mirror the light at
    // someone looking straight at the board
    vec3 halfway = normalize(normalize(to_light) + vec3(0.0, 0.0, 1.0));
    float shine = max(dot(normal, halfway), 0.0);
    float k = min(lit * (bevel ? 0.85 * pow(shine, 24.0) : 0.38 * pow(shine, 30.0)), 1.0);

    // Lay it over the clear surface, as a layer k opaque
    float alpha = max(k + pixel.a * (1.0 - k), 0.001);
    vec3 shine_color = mix(LIGHT_COLOR, clamp(color.rgb * 2.0, 0.0, 1.0), 0.2);
    pixel = vec4((shine_color * k + color.rgb * pixel.a * (1.0 - k)) / alpha, alpha);
}
