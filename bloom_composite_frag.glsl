#version 330 core

in vec2 vTexCoord;
out vec4 fragmentColor;

uniform sampler2D sceneTex;
uniform sampler2D bloomTex;
uniform float bloomStrength;

void main()
{
    vec3 sceneCol = texture(sceneTex, vTexCoord).rgb;
    vec3 bloomCol = texture(bloomTex, vTexCoord).rgb;
    vec3 finalCol = sceneCol + bloomCol * bloomStrength;
    fragmentColor = vec4(finalCol, 1.0);
}