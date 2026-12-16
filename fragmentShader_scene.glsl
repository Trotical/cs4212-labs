#version 330 core

layout(location = 0) out vec4 fragmentColor;

in vec3 fragWorldPos;
in vec3 fragNormal;
in vec2 vTexCoord;

uniform sampler2D texUnit;
uniform int useTexture;
uniform int useBlinnPhong;
uniform int useGradient;

uniform vec3 camPosWorld;
uniform vec3 diffuseColor;
uniform vec3 specularColor;
uniform float phongExp;
uniform float emissiveStrength;

uniform vec3 light1Pos;
uniform vec3 light1Intensity;
uniform vec3 light2Pos;
uniform vec3 light2Intensity;

uniform vec3 fogColor;
uniform float fogStart;
uniform float fogEnd;

void main(void)
{
    vec3 n = normalize(fragNormal);

    // Sky dome / gradient path: unlit so it doesn't get double-fogged
    if (useGradient != 0) {
        vec3 viewDir = normalize(fragWorldPos - camPosWorld);
        float h = clamp(viewDir.y, 0.0, 1.0);
        vec3 zenithColor = vec3(0.02, 0.05, 0.09);
        vec3 skyCol = mix(fogColor, zenithColor, pow(h, 0.65));

        if (useTexture != 0) {
            skyCol = mix(skyCol, texture(texUnit, vTexCoord).rgb, 0.60);
        }

        // Stronger sunlit clearing glow + soft shaft halo toward light1Pos
        vec3 sunDir = normalize(light1Pos - camPosWorld);
        float sunCos = max(dot(viewDir, sunDir), 0.0);

        // Keep the sun visible as a soft disc + gentle halo without overpowering the sword
        float sunDisc = smoothstep(0.996, 0.999, sunCos);
        float sunCore = pow(sunCos, 64.0);
        float sunHalo = pow(sunCos, 10.0);

        skyCol += vec3(0.42, 0.48, 0.46) * sunDisc
                + vec3(0.22, 0.28, 0.26) * sunCore
                + vec3(0.08, 0.13, 0.12) * sunHalo;

        fragmentColor = vec4(skyCol, 1.0);
        return;
    }

    // Blend a subtle tint from diffuseColor so per-mesh tones still differentiate parts
    vec3 texSample = texture(texUnit, vTexCoord).rgb;
    vec3 tintedTex = texSample * mix(vec3(1.0), diffuseColor * 3.2, 0.35);
    vec3 albedo = (useTexture != 0) ? tintedTex : diffuseColor;

    vec3 V = normalize(camPosWorld - fragWorldPos);

    vec3 color = albedo;
    float spec1 = 0.0;

    if (useBlinnPhong != 0) {
        // Low moody ambient so shadowed sides stay deep
        vec3 ambient = albedo * vec3(0.055, 0.075, 0.070);

        vec3 L1 = normalize(light1Pos - fragWorldPos);
        float rawDiff1 = max(dot(n, L1), 0.0);
        float diff1 = pow(rawDiff1, 1.35);
        vec3 H1 = normalize(L1 + V);
        spec1 = pow(max(dot(n, H1), 0.0), max(phongExp, 1.0));

        vec3 L2 = normalize(light2Pos - fragWorldPos);
        float rawDiff2 = max(dot(n, L2), 0.0);
        float diff2 = pow(rawDiff2, 1.45);
        vec3 H2 = normalize(L2 + V);
        float spec2 = pow(max(dot(n, H2), 0.0), max(phongExp, 1.0));

        // Subtle dappled shaft accent along the key light ray
        vec3 lightRayDir = normalize(light1Pos - vec3(-0.5, -1.5, -1.2));
        float shaftAlign = pow(max(dot(normalize(fragWorldPos - light1Pos), -lightRayDir), 0.0), 6.0);
        float shaftBoost = 1.0 + 0.28 * shaftAlign * rawDiff1;

        vec3 direct =
            albedo * (diff1 * light1Intensity * 1.25 * shaftBoost + diff2 * light2Intensity * 0.75) +
            specularColor * (spec1 * light1Intensity * 1.15 + spec2 * light2Intensity * 0.85);

        // Subtle cool/misty grazing rim to separate dark silhouettes
        float rim = pow(1.0 - max(dot(n, V), 0.0), 3.2) * max(n.y * 0.5 + 0.5, 0.0);
        vec3 rimLight = fogColor * rim * 0.20;

        // Metallic glint + grazing sheen so metal parts shimmer as the camera moves
        // Metallic glint + subtle grey sheen so metal reads clearly without washing out the scene
        float NdotV = max(dot(n, V), 0.0);
        float fresnelMetal = pow(1.0 - NdotV, 4.0);
        float glint = pow(max(spec1, spec2), 1.35);
        vec3 greySheen = specularColor * (0.06 + 0.10 * fresnelMetal);
        vec3 metalShimmer = specularColor * (glint * 0.90) + greySheen;
        color = ambient + direct + rimLight + metalShimmer;
    }

    // Subtle glow & metallic catch on emissive parts (such as the blue blade)
    vec3 bladeGlow = albedo * emissiveStrength * (0.55 + 0.45 * spec1)
                   + vec3(0.18, 0.34, 0.65) * emissiveStrength * 0.25 * spec1;
    color += bladeGlow;

    // Distance fog across terrain, rock, moss, and background trees
    float dist = length(camPosWorld - fragWorldPos);
    float fogFactor = smoothstep(fogStart, fogEnd, dist);
    color = mix(color, fogColor, fogFactor);

    fragmentColor = vec4(color, 1.0);
}