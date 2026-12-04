#version 330 core

layout(location = 0) in vec3 in_Position;
layout(location = 1) in vec3 in_Normal;
layout (location = 2) in vec2 aTexCoord;

uniform mat4 projMatrix;
uniform mat4 viewMatrix;
uniform mat4 modelMatrix;
uniform mat4 normalMatrix;

out vec3 fragWorldPos;
out vec3 fragNormal;
out vec2 vTexCoord;

void main()
{
    vec4 worldPos = modelMatrix * vec4(in_Position, 1.0);
    fragWorldPos = worldPos.xyz;
    fragNormal = normalize((normalMatrix * vec4(in_Normal, 0.0)).xyz);
    gl_Position = projMatrix * viewMatrix * worldPos;
    vTexCoord = aTexCoord;
}