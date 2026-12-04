#version 330 core

layout(location = 0) out vec4 fragmentColor;

in vec3 fragWorldPos;
in vec3 fragNormal;
in vec2 vTexCoord;

uniform vec3 light1Pos;
uniform vec3 light1Intensity;
uniform vec3 light2Pos;
uniform vec3 light2Intensity;
uniform sampler2D texUnit;
uniform int useTexture;

uniform vec3 camPosWorld;
uniform vec3 diffuseColor;
uniform vec3 specularColor;
uniform float phongExp;
uniform int useBlinnPhong; // 0 = Lambertian, 1 = Blinn-Phong
uniform int useGradient;   // 0 = solid diffuseColor, 1 = smooth multi-color gradient
uniform float reflectStrength; // 0.0 = none, > 0.0 = environment reflection mix

vec3 computeGradientDiffuse(vec3 N)
{
    vec3 g = N * 0.5 + 0.5;
    vec3 colXY = mix(vec3(0.20, 0.82, 0.92), vec3(0.72, 0.45, 0.96), clamp(g.y, 0.0, 1.0));
    return mix(colXY, vec3(0.96, 0.88, 0.35), clamp(g.x * 0.65 + (1.0 - g.z) * 0.35, 0.0, 1.0));
}

vec3 evalReflection(vec3 R)
{
    // Banded horizon + room tones for reflective spheres
    float band = 1.0 - smoothstep(0.06, 0.14, abs(R.y - 0.10));
    vec3 pinkBand = vec3(0.95, 0.22, 0.45);
    vec3 baseEnv = mix(
        vec3(0.12, 0.14, 0.18),
        vec3(0.45, 0.48, 0.54),
        clamp(R.y * 0.5 + 0.5, 0.0, 1.0)
    );
    vec3 env = mix(baseEnv, pinkBand, band * 0.8);

    float tile = step(0.0, sin(R.x * 12.0) * sin(R.z * 12.0));
    env = mix(env * 0.72, env * 1.15, tile * 0.35);
    return env;
}

vec3 shadePointLight(vec3 N, vec3 V, vec3 baseDiffuse, vec3 lightPos, vec3 lightIntensity)
{
    // Direction from fragment to point light in world space
    vec3 L = normalize(lightPos - fragWorldPos);

    // Lambertian diffuse term
    float diff = max(dot(N, L), 0.0);
    vec3 color = baseDiffuse * lightIntensity * diff;

    // Blinn-Phong specular term (only when enabled and light is above surface)
    if (useBlinnPhong == 1 && diff > 0.0) {
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), phongExp);
        color += specularColor * lightIntensity * spec;
    }

    return color;
}

void main()
{
    // Re-normalize interpolated vectors across the triangle
    vec3 N = normalize(fragNormal);
    vec3 V = normalize(camPosWorld - fragWorldPos);

    vec3 baseDiffuse;
    if (useTexture != 0) {
        baseDiffuse = texture(texUnit, vTexCoord).rgb;
    } else if (useGradient != 0) {
        baseDiffuse = computeGradientDiffuse(N);
    } else {
        baseDiffuse = diffuseColor;
    }

    // Ambient + Blinn-Phong / Lambertian lighting using textured baseDiffuse
    vec3 ambient = 0.1 * baseDiffuse;

    vec3 lighting = ambient
                  + shadePointLight(N, V, baseDiffuse, light1Pos, light1Intensity)
                  + shadePointLight(N, V, baseDiffuse, light2Pos, light2Intensity);

    if (reflectStrength > 0.0) {
        vec3 R = reflect(-V, N);
        lighting = mix(lighting, evalReflection(R), clamp(reflectStrength, 0.0, 1.0));
    }

    fragmentColor = vec4(lighting, 1.0);
}