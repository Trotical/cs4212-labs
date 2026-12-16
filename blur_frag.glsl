#version 330 core

in vec2 vTexCoord;
out vec4 fragmentColor;

uniform sampler2D imageTex;
uniform vec2 texelOffset; // (1/w, 0) for horizontal, (0, 1/h) for vertical

void main()
{
    const float weights[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);

    vec3 result = texture(imageTex, vTexCoord).rgb * weights[0];
    for (int i = 1; i < 5; ++i) {
        vec2 offset = texelOffset * float(i);
        result += texture(imageTex, vTexCoord + offset).rgb * weights[i];
        result += texture(imageTex, vTexCoord - offset).rgb * weights[i];
    }

    fragmentColor = vec4(result, 1.0);
}