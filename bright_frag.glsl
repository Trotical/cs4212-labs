#version 330 core

in vec2 vTexCoord;
out vec4 fragmentColor;

uniform sampler2D sceneTex;
uniform float bloomThreshold;

void main()
{
    vec3 col = texture(sceneTex, vTexCoord).rgb;
    float brightness = max(col.r, max(col.g, col.b));

    // Smooth knee above threshold so the blade core bleeds smoothly
    float contrib = smoothstep(bloomThreshold, bloomThreshold + 0.35, brightness);
    fragmentColor = vec4(col * contrib, 1.0);
}