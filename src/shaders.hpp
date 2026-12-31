#pragma once

namespace ra::shaders {

// Shared GLSL ES 3.00 shaders embedded directly inside the C++ Wasm module.

static const char* kShadowStaticVS = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
uniform mat4 uLightVP;
void main() {
    gl_Position = uLightVP * vec4(aPos, 1.0);
}
)GLSL";

static const char* kShadowInstancedVS = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
layout(location=4) in vec4 aM0;
layout(location=5) in vec4 aM1;
layout(location=6) in vec4 aM2;
layout(location=7) in vec4 aM3;
uniform mat4 uLightVP;
void main() {
    mat4 model = mat4(aM0, aM1, aM2, aM3);
    gl_Position = uLightVP * model * vec4(aPos, 1.0);
}
)GLSL";

static const char* kShadowFS = R"GLSL(#version 300 es
precision highp float;
void main() {}
)GLSL";

static const char* kWorldStaticVS = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec3 aCol;
layout(location=3) in vec3 aMeta; // matType, windWeight, ao

uniform mat4 uViewProj;
uniform mat4 uLightVP;
uniform mat4 uLightVPNear;
uniform float uTime;

out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vColor;
out vec3 vMeta;
out vec4 vShadowPos;
out vec4 vShadowPosNear;
out float vWaterInfo;
out float vIsInstanced;

void main() {
    vWorldPos = aPos;
    vNormal = normalize(aNorm);
    vColor = aCol;
    vMeta = aMeta;
    vWaterInfo = aMeta.y;
    vIsInstanced = 0.0;
    vShadowPos = uLightVP * vec4(aPos + vNormal * 0.14, 1.0);
    vShadowPosNear = uLightVPNear * vec4(aPos + vNormal * 0.07, 1.0);
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)GLSL";

static const char* kWorldInstancedVS = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec3 aCol;
layout(location=3) in vec3 aMeta;
layout(location=4) in vec4 aM0;
layout(location=5) in vec4 aM1;
layout(location=6) in vec4 aM2;
layout(location=7) in vec4 aM3;
layout(location=8) in vec4 aTint; // rgb tint multiplier, a = additive shimmer/emissive boost

uniform mat4 uViewProj;
uniform mat4 uLightVP;
uniform mat4 uLightVPNear;
uniform float uTime;

out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vColor;
out vec3 vMeta;
out vec4 vShadowPos;
out vec4 vShadowPosNear;
out float vWaterInfo;
out float vIsInstanced;

void main() {
    mat4 model = mat4(aM0, aM1, aM2, aM3);
    vec4 wp = model * vec4(aPos, 1.0);

    // Subtle organic foliage sway driven by windWeight
    if (aMeta.y > 0.01) {
        float phase = wp.x * 0.35 + wp.z * 0.28;
        float sway = sin(uTime * 1.65 + phase) * 0.16 + sin(uTime * 2.9 + phase * 1.7) * 0.05;
        wp.x += sway * aMeta.y;
        wp.z += cos(uTime * 1.35 + phase * 0.8) * 0.08 * aMeta.y;
    }

    vec3 wn = normalize(mat3(model) * aNorm);
    vWorldPos = wp.xyz;
    vNormal = wn;
    vColor = aCol * aTint.rgb;
    vMeta = vec3(aMeta.x, aTint.a, aMeta.z);
    vWaterInfo = 0.0;
    vIsInstanced = 1.0;
    vShadowPos = uLightVP * vec4(wp.xyz + wn * 0.12, 1.0);
    vShadowPosNear = uLightVPNear * vec4(wp.xyz + wn * 0.06, 1.0);
    gl_Position = uViewProj * wp;
}
)GLSL";

static const char* kWorldFS = R"GLSL(#version 300 es
precision highp float;
precision highp sampler2DArray;

in vec3 vWorldPos;
in vec3 vNormal;
in vec3 vColor;
in vec3 vMeta; // matType, shimmer, ao
in vec4 vShadowPos;
in vec4 vShadowPosNear;
in float vWaterInfo;
in float vIsInstanced;

uniform sampler2D uShadowMap;
uniform sampler2D uShadowMapNear;
uniform sampler2DArray uPbrAlbedo;
uniform sampler2DArray uPbrNormal;
uniform vec3 uCamPos;
uniform vec3 uPlayerPos;
uniform vec3 uSunDir;
uniform float uTime;
uniform float uQuality;
uniform float uRealmBlend;
uniform float uCaveFactor;
uniform float uVolcanoGlow;
uniform float uSnowStorm;
uniform vec4 uPointLights[8];
uniform int uPointLightCount;

out vec4 fragColor;

float hash31(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

float noise2(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = fract(sin(dot(i, vec2(127.1, 311.7))) * 43758.5453);
    float b = fract(sin(dot(i + vec2(1.0, 0.0), vec2(127.1, 311.7))) * 43758.5453);
    float c = fract(sin(dot(i + vec2(0.0, 1.0), vec2(127.1, 311.7))) * 43758.5453);
    float d = fract(sin(dot(i + vec2(1.0, 1.0), vec2(127.1, 311.7))) * 43758.5453);
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void samplePbr(float layer, vec3 p, vec3 n, float scale, out vec3 alb, out float rough, out vec3 nOff, out float pao) {
    float pbrDist = length(uCamPos - vWorldPos);
    if (pbrDist > 140.0) {
        alb = vec3(0.62);
        rough = 0.80;
        nOff = vec3(0.0);
        pao = 1.0;
        return;
    }
    vec3 w = pow(abs(n), vec3(4.0));
    w /= max(w.x + w.y + w.z, 0.0001);
    vec4 a = vec4(0.0);
    vec3 no = vec3(0.0);
    float aoSum = 0.0;
    float wSum = 0.0;
    if (w.x > 0.05) {
        vec2 ux = p.zy * scale;
        a += texture(uPbrAlbedo, vec3(ux, layer)) * w.x;
        vec4 nx = texture(uPbrNormal, vec3(ux, layer));
        vec2 tx = nx.xy * 2.0 - 1.0;
        no += vec3(0.0, tx.y, tx.x) * w.x;
        aoSum += nx.a * w.x;
        wSum += w.x;
    }
    if (w.y > 0.05) {
        vec2 uy = p.xz * scale;
        a += texture(uPbrAlbedo, vec3(uy, layer)) * w.y;
        vec4 ny = texture(uPbrNormal, vec3(uy, layer));
        vec2 ty = ny.xy * 2.0 - 1.0;
        no += vec3(ty.x, 0.0, ty.y) * w.y;
        aoSum += ny.a * w.y;
        wSum += w.y;
    }
    if (w.z > 0.05) {
        vec2 uz = p.xy * scale;
        a += texture(uPbrAlbedo, vec3(uz, layer)) * w.z;
        vec4 nz = texture(uPbrNormal, vec3(uz, layer));
        vec2 tz = nz.xy * 2.0 - 1.0;
        no += vec3(tz.x, tz.y, 0.0) * w.z;
        aoSum += nz.a * w.z;
        wSum += w.z;
    }
    float invW = 1.0 / max(wSum, 0.0001);
    alb = a.rgb * invW;
    rough = a.a * invW;
    nOff = no * invW;
    pao = aoSum * invW;
}

float sampleShadowTex(sampler2D sm, vec3 proj, float bias, float invRes) {
    vec2 texel = vec2(invRes);
    if (uQuality < 0.5) {
        float s4 = 0.0;
        s4 += (proj.z - bias <= texture(sm, proj.xy + texel * vec2(-0.8, -0.8)).r) ? 1.0 : 0.0;
        s4 += (proj.z - bias <= texture(sm, proj.xy + texel * vec2( 0.8, -0.8)).r) ? 1.0 : 0.0;
        s4 += (proj.z - bias <= texture(sm, proj.xy + texel * vec2(-0.8,  0.8)).r) ? 1.0 : 0.0;
        s4 += (proj.z - bias <= texture(sm, proj.xy + texel * vec2( 0.8,  0.8)).r) ? 1.0 : 0.0;
        return s4 * 0.25;
    }
    float sum = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            vec2 o = vec2(float(x), float(y)) * texel * 1.35;
            sum += (proj.z - bias <= texture(sm, proj.xy + o).r) ? 1.0 : 0.0;
        }
    }
    return sum * (1.0 / 9.0);
}

float sampleShadowCascade(vec4 spNear, vec4 spFar, float ndl) {
    vec3 projF = (spFar.xyz / max(spFar.w, 0.0001)) * 0.5 + 0.5;
    float shFar = 1.0;
    if (projF.x >= 0.0 && projF.x <= 1.0 && projF.y >= 0.0 && projF.y <= 1.0 && projF.z <= 1.0) {
        float biasF = mix(0.0028, 0.0012, clamp(ndl, 0.0, 1.0));
        shFar = sampleShadowTex(uShadowMap, projF, biasF, 1.0 / 2048.0);
    }
    if (uQuality >= 0.5) {
        vec3 projN = (spNear.xyz / max(spNear.w, 0.0001)) * 0.5 + 0.5;
        if (projN.x > 0.01 && projN.x < 0.99 && projN.y > 0.01 && projN.y < 0.99 && projN.z <= 1.0) {
            float biasN = mix(0.0014, 0.0005, clamp(ndl, 0.0, 1.0));
            float shNear = sampleShadowTex(uShadowMapNear, projN, biasN, 1.0 / 1536.0);
            float edge = max(abs(projN.x - 0.5), abs(projN.y - 0.5)) * 2.0;
            float blend = smoothstep(0.84, 0.96, edge);
            return mix(shNear, shFar, blend);
        }
    }
    return shFar;
}

float bayer4(vec2 p) {
    ivec2 ip = ivec2(mod(p, 4.0));
    int idx = ip.x + ip.y * 4;
    if (idx == 0) return 0.0 / 16.0;
    if (idx == 1) return 8.0 / 16.0;
    if (idx == 2) return 2.0 / 16.0;
    if (idx == 3) return 10.0 / 16.0;
    if (idx == 4) return 12.0 / 16.0;
    if (idx == 5) return 4.0 / 16.0;
    if (idx == 6) return 14.0 / 16.0;
    if (idx == 7) return 6.0 / 16.0;
    if (idx == 8) return 3.0 / 16.0;
    if (idx == 9) return 11.0 / 16.0;
    if (idx == 10) return 1.0 / 16.0;
    if (idx == 11) return 9.0 / 16.0;
    if (idx == 12) return 15.0 / 16.0;
    if (idx == 13) return 7.0 / 16.0;
    if (idx == 14) return 13.0 / 16.0;
    return 5.0 / 16.0;
}

void main() {
    // Camera-to-player occlusion see-through (fades obstructing trees/rocks/props cleanly without fading knight!)
    if (vIsInstanced > 0.5) {
        vec3 target = uPlayerPos + vec3(0.0, 1.35, 0.0);
        vec3 seg = target - uCamPos;
        float segLen2 = dot(seg, seg);
        if (segLen2 > 4.0) {
            float t = dot(vWorldPos - uCamPos, seg) / segLen2;
            if (t > 0.06 && t < 0.86) {
                vec3 closest = uCamPos + seg * t;
                float perpD = length(vWorldPos - closest);
                float rad = mix(1.45, 0.85, t);
                if (perpD < rad) {
                    float occl = 1.0 - smoothstep(rad * 0.35, rad, perpD);
                    if (occl * 0.84 > bayer4(gl_FragCoord.xy)) discard;
                }
            }
        }
    }

    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(uSunDir);
    float mat = vMeta.x;
    float shimmer = vMeta.y;
    float ao = clamp(vMeta.z, 0.34, 1.15);

    vec3 baseCol = vColor;
    float micro = noise2(vWorldPos.xz * 0.65);
    float rimScale = (mat > 0.5 && mat < 8.5) ? 1.0 : 0.0;
    float pbrRough = 0.80;
    float pbrAo = 1.0;

    if (mat > 8.5) {
        // Seamless meadow-to-cliff transition blended by noise-perturbed rock weight + baked PBR maps!
        float rockT = clamp(mat - 9.0, 0.0, 1.0);
        float edgeNoise = (noise2(vWorldPos.xz * 0.24) - 0.5) * 0.24;
        float blend = smoothstep(0.10, 0.88, rockT + edgeNoise);

        vec3 mAlb, mNOff, rAlb, rNOff, rAlb2, rNOff2;
        float mRough, mPao, rRough, rPao, rRough2, rPao2;
        samplePbr(2.0, vWorldPos, N, 0.18, mAlb, mRough, mNOff, mPao);
        samplePbr(1.0, vWorldPos, N, 0.11, rAlb, rRough, rNOff, rPao);
        vec3 rotP = vec3(vWorldPos.x * 0.80 - vWorldPos.z * 0.60, vWorldPos.y * 1.12, vWorldPos.x * 0.60 + vWorldPos.z * 0.80) + vec3(13.7, 5.1, -9.3);
        samplePbr(1.0, rotP, N, 0.27, rAlb2, rRough2, rNOff2, rPao2);
        rAlb = mix(rAlb, rAlb2, 0.42);
        rRough = mix(rRough, rRough2, 0.42);
        rNOff = mix(rNOff, rNOff2, 0.45);
        rPao = mix(rPao, rPao2, 0.42);

        // Meadow shading
        float stroke = noise2(vec2(vWorldPos.x * 0.28 + vWorldPos.z * 0.14, vWorldPos.z * 0.85));
        float macro = noise2(vWorldPos.xz * 0.045);
        float brush = noise2(vec2(vWorldPos.x * 1.4, vWorldPos.z * 0.45));
        float blades = noise2(vec2(vWorldPos.x * 3.4 + sin(vWorldPos.z * 0.9) * 0.5, vWorldPos.z * 4.2));
        vec3 mCol = vColor * mix(vec3(1.0), mAlb * 1.65, 0.34) * (0.88 + 0.18 * micro) * (0.94 + 0.12 * brush) * (0.94 + 0.12 * blades);
        float isTrail = smoothstep(0.02, 0.16, vColor.r - vColor.g * mix(0.88, 1.08, uRealmBlend)) * (1.0 - blend);
        vec3 warmPatch = mix(vec3(1.10, 1.04, 0.78), vec3(1.24, 0.90, 0.62), uRealmBlend);
        mCol = mix(mCol, mCol * warmPatch, smoothstep(0.38, 0.76, macro) * 0.30);
        vec2 wDir = vec2(0.75, 0.66);
        float gWave = 0.55 + 0.45 * sin(dot(vWorldPos.xz, wDir) * 0.095 - uTime * 1.45);
        mCol += mix(vec3(0.025, 0.035, 0.008), vec3(0.05, 0.025, 0.01), uRealmBlend) * smoothstep(0.60, 1.0, gWave) * (1.0 - isTrail);
        mCol *= (0.93 + 0.14 * stroke);
        // Darken ground directly beneath nearby 3D grass so blades blend seamlessly!
        float nearGrassBed = (1.0 - smoothstep(10.0, 42.0, length(vWorldPos.xz - uPlayerPos.xz)))
                           * (1.0 - isTrail) * (1.0 - blend) * smoothstep(0.65, 0.88, vNormal.y) * (1.0 - uRealmBlend * 0.65);
        mCol *= mix(1.0, 0.68, nearGrassBed);
        vec3 mN = normalize(N + vec3((micro - 0.5) * 0.14, 0.0, (stroke - 0.5) * 0.14) + mNOff * 0.28);
        if (isTrail > 0.01) {
            float grit = noise2(vWorldPos.xz * 3.8);
            float pebble = noise2(vWorldPos.xz * 9.5 + vec2(3.1, 7.4));
            float rut = noise2(vec2(vWorldPos.x * 0.65, vWorldPos.z * 2.2));
            vec3 trailCol = mCol * vec3(1.08, 0.98, 0.82) * (0.76 + 0.34 * grit + 0.20 * pebble);
            mCol = mix(mCol, trailCol, isTrail);
            mN = normalize(mN + vec3((grit - 0.5) * 0.28 * isTrail, 0.0, (rut - 0.5) * 0.24 * isTrail));
        }

        // Cliff shading
        float strata = noise2(vec2(vWorldPos.y * 1.15, vWorldPos.x * 0.18 + vWorldPos.z * 0.18));
        float strata2 = noise2(vec2(vWorldPos.y * 2.8 + strata * 2.0, vWorldPos.x * 0.42 - vWorldPos.z * 0.35));
        float band = sin(vWorldPos.y * 2.0 + strata * 3.6) * 0.5 + 0.5;
        vec3 warmCliff = mix(vec3(0.76, 0.56, 0.44), vec3(0.88, 0.44, 0.18), uRealmBlend);
        vec3 coolCliff = mix(vec3(0.20, 0.36, 0.54), vec3(0.42, 0.14, 0.14), uRealmBlend);
        float sunFace = smoothstep(-0.25, 0.45, dot(N, L));
        vec3 rockPal = mix(coolCliff, warmCliff, sunFace * 0.68 + band * 0.25);
        vec3 rCol = mix(vColor * (0.72 + 0.42 * strata2), rockPal * (0.82 + 0.30 * band), 0.52);
        rCol *= mix(vec3(1.0), rAlb * 1.55, 0.42);
        vec3 rN = normalize(N + vec3((strata - 0.5) * 0.26, (strata2 - 0.5) * 0.32, (strata2 - 0.5) * 0.24) + rNOff * 0.44);
        float moss = smoothstep(0.56, 0.82, vNormal.y) * smoothstep(2.0, 14.0, vWorldPos.y + 4.0) * (1.0 - smoothstep(46.0, 62.0, vWorldPos.y));
        vec3 mossCol = mix(vec3(0.20, 0.48, 0.15), vec3(0.62, 0.32, 0.10), uRealmBlend);
        rCol = mix(rCol, mossCol, moss * 0.65);

        baseCol = mix(mCol, rCol, blend);
        N = normalize(mix(mN, rN, blend));
        pbrRough = mix(mRough, rRough, blend);
        pbrAo = mix(mPao, rPao, blend);
        rimScale = blend * 0.35;
    } else if (mat < 0.5) {
        vec3 mAlb, mNOff;
        float mRough, mPao;
        samplePbr(2.0, vWorldPos, N, 0.20, mAlb, mRough, mNOff, mPao);
        // Painterly wind-swept meadow strokes synchronized with 3D Gladiator grass waves!
        float stroke = noise2(vec2(vWorldPos.x * 0.28 + vWorldPos.z * 0.14, vWorldPos.z * 0.85));
        float macro = noise2(vWorldPos.xz * 0.045);
        float brush = noise2(vec2(vWorldPos.x * 1.4, vWorldPos.z * 0.45));
        float blades = noise2(vec2(vWorldPos.x * 3.4 + sin(vWorldPos.z * 0.9) * 0.5, vWorldPos.z * 4.2));
        float isTrail = smoothstep(0.02, 0.16, baseCol.r - baseCol.g * mix(0.88, 1.08, uRealmBlend));
        baseCol *= mix(vec3(1.0), mAlb * 1.60, 0.32) * (0.86 + 0.22 * micro) * (0.93 + 0.14 * brush) * (0.94 + 0.14 * blades);
        vec3 warmPatch = mix(vec3(1.24, 1.14, 0.76), vec3(1.28, 0.92, 0.64), uRealmBlend);
        baseCol = mix(baseCol, baseCol * warmPatch, smoothstep(0.38, 0.76, macro) * 0.48);
        vec2 wDir = vec2(0.75, 0.66);
        float gWave = 0.55 + 0.45 * sin(dot(vWorldPos.xz, wDir) * 0.095 - uTime * 1.45);
        baseCol += mix(vec3(0.04, 0.05, 0.01), vec3(0.06, 0.03, 0.01), uRealmBlend) * smoothstep(0.60, 1.0, gWave) * (1.0 - isTrail);
        baseCol *= (0.93 + 0.14 * stroke);
        if (isTrail > 0.01) {
            float grit = noise2(vWorldPos.xz * 3.8);
            float pebble = noise2(vWorldPos.xz * 9.5 + vec2(3.1, 7.4));
            float rut = noise2(vec2(vWorldPos.x * 0.65, vWorldPos.z * 2.2));
            vec3 trailCol = baseCol * vec3(1.08, 0.98, 0.82) * (0.76 + 0.34 * grit + 0.20 * pebble);
            baseCol = mix(baseCol, trailCol, isTrail);
            N = normalize(N + vec3((grit - 0.5) * 0.28 * isTrail, 0.0, (rut - 0.5) * 0.24 * isTrail));
        }
        N = normalize(N + vec3((micro - 0.5) * 0.14, 0.0, (stroke - 0.5) * 0.14) + mNOff * 0.26);
        pbrRough = mRough;
        pbrAo = mPao;
    } else if (mat > 1.5 && mat < 2.5) {
        // Bold painterly cliff planes & granite bridges/boulders backed by dual-scale triplanar PBR Layer 1!
        vec3 rAlb, rNOff, rAlb2, rNOff2;
        float rRough, rPao, rRough2, rPao2;
        samplePbr(1.0, vWorldPos, N, 0.14, rAlb, rRough, rNOff, rPao);
        vec3 rotP = vec3(vWorldPos.x * 0.80 - vWorldPos.z * 0.60, vWorldPos.y * 1.12, vWorldPos.x * 0.60 + vWorldPos.z * 0.80) + vec3(7.3, -4.1, 11.9);
        samplePbr(1.0, rotP, N, 0.30, rAlb2, rRough2, rNOff2, rPao2);
        rAlb = mix(rAlb, rAlb2, 0.42);
        rRough = mix(rRough, rRough2, 0.42);
        rNOff = mix(rNOff, rNOff2, 0.45);
        rPao = mix(rPao, rPao2, 0.42);
        float strata = noise2(vec2(vWorldPos.y * 1.15, vWorldPos.x * 0.18 + vWorldPos.z * 0.18));
        float strata2 = noise2(vec2(vWorldPos.y * 2.8 + strata * 2.0, vWorldPos.x * 0.42 - vWorldPos.z * 0.35));
        float band = sin(vWorldPos.y * 2.0 + strata * 3.6) * 0.5 + 0.5;
        vec3 warmCliff = mix(vec3(0.76, 0.56, 0.44), vec3(0.88, 0.44, 0.18), uRealmBlend);
        vec3 coolCliff = mix(vec3(0.20, 0.36, 0.54), vec3(0.42, 0.14, 0.14), uRealmBlend);
        float sunFace = smoothstep(-0.25, 0.45, dot(N, L));
        vec3 rockPal = mix(coolCliff, warmCliff, sunFace * 0.68 + band * 0.25);
        baseCol = mix(baseCol * (0.72 + 0.42 * strata2), rockPal * (0.82 + 0.30 * band), 0.50);
        baseCol *= mix(vec3(1.0), rAlb * 1.55, 0.44);
        N = normalize(N + vec3((strata - 0.5) * 0.26, (strata2 - 0.5) * 0.32, (strata2 - 0.5) * 0.24) + rNOff * 0.46);
        float moss = smoothstep(0.60, 0.84, vNormal.y) * smoothstep(2.0, 14.0, vWorldPos.y + 4.0) * (1.0 - smoothstep(46.0, 62.0, vWorldPos.y));
        vec3 mossCol = mix(vec3(0.20, 0.48, 0.15), vec3(0.62, 0.32, 0.10), uRealmBlend);
        baseCol = mix(baseCol, mossCol, moss * 0.65);
        pbrRough = rRough;
        pbrAo = rPao;
    } else if (mat > 2.5 && mat < 3.5) {
        // Oak wood planks & fibrous bark backed by triplanar PBR Layer 0!
        vec3 wAlb, wNOff;
        float wRough, wPao;
        samplePbr(0.0, vWorldPos, N, 0.38, wAlb, wRough, wNOff, wPao);
        float b1 = noise2(vec2(vWorldPos.x * 9.0 + vWorldPos.z * 9.0, vWorldPos.y * 1.1));
        float b2 = noise2(vec2(vWorldPos.x * 18.0 - vWorldPos.z * 16.0, vWorldPos.y * 2.8));
        float furrow = smoothstep(0.25, 0.78, b1 * 0.68 + b2 * 0.42);
        baseCol *= mix(vec3(1.0), wAlb * 1.65, 0.45) * (0.72 + 0.40 * furrow);
        N = normalize(N + vec3((b1 - 0.5) * 0.24, (b2 - 0.5) * 0.12, (b2 - 0.5) * 0.24) + wNOff * 0.42);
        pbrRough = wRough;
        pbrAo = wPao;
    } else if (mat > 3.5 && mat < 4.5) {
        float grain = noise2(vec2(vWorldPos.x * 14.0, vWorldPos.y * 14.0 + vWorldPos.z * 14.0));
        baseCol *= (0.94 + 0.12 * grain);
        pbrRough = 0.22;
    } else if (mat > 5.5 && mat < 6.5) {
        // Anisotropic micro-stroke fur/skin sheen so wolves, bears, horses & frogs look soft and 3D!
        float fur1 = noise2(vec2(vWorldPos.x * 24.0 + vWorldPos.z * 18.0, vWorldPos.y * 9.0));
        float fur2 = noise2(vec2(vWorldPos.x * 42.0 - vWorldPos.z * 32.0, vWorldPos.y * 16.0));
        float strand = smoothstep(0.22, 0.85, fur1 * 0.65 + fur2 * 0.45);
        baseCol *= (0.82 + 0.34 * strand);
        N = normalize(N + vec3((fur1 - 0.5) * 0.24, (fur2 - 0.5) * 0.14, (fur1 - 0.5) * 0.22));
        pbrRough = 0.86;
    } else if (mat > 6.5 && mat < 7.5) {
        // Everest crisp snow & glacial cyan ice facets!
        float iceStrata = noise2(vec2(vWorldPos.x * 0.25 + vWorldPos.z * 0.22, vWorldPos.y * 0.85));
        float sparkle = pow(noise2(vWorldPos.xz * 2.2 + vWorldPos.y * 1.7), 6.0);
        baseCol = mix(baseCol, vec3(0.66, 0.88, 1.00), smoothstep(0.45, 0.85, iceStrata) * 0.35);
        baseCol += vec3(0.45, 0.55, 0.68) * sparkle * 0.35;
        N = normalize(N + vec3((iceStrata - 0.5) * 0.22, 0.0, (micro - 0.5) * 0.22));
        pbrRough = 0.34;
    } else if (mat > 7.5 && mat < 8.5) {
        // Rugged charred obsidian/basalt volcano strata with subtle magma underglow near caldera
        float ash = noise2(vec2(vWorldPos.y * 1.35, vWorldPos.x * 0.24 - vWorldPos.z * 0.24));
        float crack = smoothstep(0.72, 0.94, noise2(vWorldPos.xz * 0.35 + vWorldPos.y * 0.18));
        baseCol *= (0.62 + 0.54 * ash);
        baseCol += vec3(0.32, 0.07, 0.01) * crack * smoothstep(26.0, 56.0, vWorldPos.y);
        N = normalize(N + vec3((ash - 0.5) * 0.42, (micro - 0.5) * 0.30, (ash - 0.5) * 0.42));
        pbrRough = 0.68;
    }

    // Wet shoreline pebbles, darkening & damp specular sheen (Layer 3 — ZERO blue streaks!)
    float wetAmt = 0.0;
    if (vIsInstanced < 0.5 && vWaterInfo > 0.02) {
        wetAmt = clamp(vWaterInfo, 0.0, 1.0);
        vec3 pAlb, pNOff;
        float pRough, pPao;
        samplePbr(3.0, vWorldPos, N, 0.42, pAlb, pRough, pNOff, pPao);
        baseCol = mix(baseCol, pAlb * (0.72 + 0.28 * micro), wetAmt * 0.72);
        baseCol *= mix(1.0, 0.58, wetAmt);
        N = normalize(N + pNOff * 0.42 * wetAmt);
        pbrRough = mix(pbrRough, 0.16, wetAmt);
        pbrAo = mix(pbrAo, pPao, wetAmt * 0.75);
    }

    ao *= mix(1.0, pbrAo, 0.55);

    float dist = length(uCamPos - vWorldPos);
    float NdotL = dot(N, L);
    float sh = sampleShadowCascade(vShadowPosNear, vShadowPos, NdotL);
    sh = mix(sh, 1.0, smoothstep(135.0, 220.0, dist));

    // Keep distant trees, cliffs & props visually grounded with soft canopy/directional shadow coherence!
    if (vIsInstanced > 0.5) {
        float farShade = mix(1.0, mix(0.62, 1.0, clamp(N.y * 0.55 + 0.45, 0.0, 1.0)), smoothstep(95.0, 170.0, dist));
        ao *= farShade;
    }

    // Deeper, cozier golden-hour chiaroscuro cel lighting
    float celBand = smoothstep(-0.08, 0.12, NdotL);
    float diff = mix(celBand, max(NdotL, 0.0), 0.32);
    float sunAmt = diff * mix(0.08, 1.0, sh);

    // Sweeping dramatic cloud shadow bands across hills
    float cloud = noise2(vWorldPos.xz * 0.0072 + vec2(uTime * 0.011, -uTime * 0.007));
    float cloudBand = smoothstep(0.32, 0.68, cloud);
    sunAmt *= mix(0.28, 1.18, cloudBand);
    // Ominous volcano gloom & Everest overcast dimming
    sunAmt *= mix(1.0, 0.36, uVolcanoGlow);
    sunAmt *= mix(1.0, 0.52, uSnowStorm);

    float outdoor = 1.0 - uCaveFactor * 0.96;
    vec3 sunCol = mix(vec3(1.44, 1.12, 0.64), vec3(1.52, 0.86, 0.42), uRealmBlend);
    sunCol = mix(sunCol, vec3(0.95, 0.36, 0.22), uVolcanoGlow * 0.62);
    sunCol = mix(sunCol, vec3(0.84, 0.90, 0.98), uSnowStorm * 0.65);

    vec3 skyShadow = mix(vec3(0.06, 0.14, 0.32), vec3(0.22, 0.09, 0.15), uRealmBlend);
    skyShadow = mix(skyShadow, vec3(0.14, 0.06, 0.07), uVolcanoGlow * 0.72);
    vec3 skyTop = mix(vec3(0.36, 0.66, 0.88), vec3(0.86, 0.48, 0.24), uRealmBlend);
    skyTop = mix(skyTop, vec3(0.22, 0.10, 0.10), uVolcanoGlow * 0.68);
    skyTop = mix(skyTop, vec3(0.76, 0.85, 0.95), uSnowStorm * 0.72);
    vec3 bounceCol = mix(vec3(0.14, 0.24, 0.10), vec3(0.30, 0.13, 0.05), uRealmBlend);
    vec3 hemi = mix(bounceCol, mix(skyShadow, skyTop, clamp(N.y * 0.5 + 0.5, 0.0, 1.0)), 0.82);

    vec3 lit = baseCol * (hemi * 0.36 * ao * mix(1.0, 0.14, uCaveFactor) + sunCol * sunAmt * 1.24 * outdoor);

    // Subtle roughness-driven Blinn-Phong PBR micro-specular (damp river pebbles shine vividly!)
    if (mat < 3.5 || mat > 8.5 || wetAmt > 0.02) {
        vec3 H = normalize(L + V);
        float ndh = max(dot(N, H), 0.0);
        float gloss = 1.0 - clamp(pbrRough, 0.12, 0.95);
        float specPow = mix(10.0, 88.0, gloss * gloss);
        float specStr = mix(0.04, 0.46, gloss) * (1.0 + wetAmt * 1.15);
        lit += sunCol * pow(ndh, specPow) * specStr * mix(0.2, 1.0, sh) * outdoor;
    }

    // True submerged riverbed caustics ONLY where terrain vertex is genuinely underwater (vWaterInfo < -0.02)!
    if (vIsInstanced < 0.5 && vWaterInfo < -0.02 && vNormal.y > 0.30) {
        float depth = -vWaterInfo;
        vec2 cp = vWorldPos.xz * 0.68;
        float ca1 = sin(cp.x * 2.1 + uTime * 1.8 + sin(cp.y * 1.7 - uTime * 1.2));
        float ca2 = sin(cp.y * 2.4 - uTime * 1.5 + cos(cp.x * 1.9 + uTime * 1.4));
        float caust = pow(clamp((ca1 * ca2) * 0.5 + 0.5, 0.0, 1.0), 4.0);
        float subMask = smoothstep(0.05, 0.35, depth) * (1.0 - smoothstep(2.8, 4.2, depth));
        lit += mix(vec3(0.30, 0.62, 0.60), vec3(0.60, 0.48, 0.24), uRealmBlend) * caust * subMask * 0.52 * outdoor;
    } else if (vIsInstanced < 0.5 && wetAmt > 0.02) {
        // Subtle warm water-reflected sunlight glitter on damp banks right beside water (NO blue streaks!)
        float g1 = noise2(vWorldPos.xz * 1.35 + vec2(uTime * 0.42, -uTime * 0.31));
        float g2 = noise2(vWorldPos.xz * 2.65 - vec2(uTime * 0.28,  uTime * 0.46));
        float sparkle = pow(clamp(g1 * g2 * 1.45, 0.0, 1.0), 6.0);
        lit += vec3(1.00, 0.94, 0.78) * sparkle * wetAmt * 0.38 * outdoor;
    }

    // Dynamic cozy flickering golden-amber point lights from lanterns, cottages & troll dwellings!
    for (int i = 0; i < 8; ++i) {
        if (i >= uPointLightCount) break;
        vec3 lp = uPointLights[i].xyz;
        float lr = max(uPointLights[i].w, 1.0);
        vec3 toL = lp - vWorldPos;
        float d = length(toL);
        if (d < lr) {
            float att = 1.0 - d / lr;
            att = att * att;
            float flk = 0.88 + 0.12 * sin(uTime * 5.2 + float(i) * 2.7 + lp.x * 0.3);
            float ndlPt = clamp(dot(N, toL / max(d, 0.01)) * 0.65 + 0.35, 0.0, 1.0);
            vec3 ptCol = (lr > 30.0) ? vec3(1.75, 0.44, 0.10) : vec3(1.65, 0.96, 0.38);
            lit += baseCol * ptCol * att * ndlPt * flk * 1.62;
        }
    }

    // Moody dim mystical glow inside winding Tvillinggrottan cavern
    if (uCaveFactor > 0.05) {
        lit += baseCol * vec3(0.16, 0.14, 0.18) * uCaveFactor * (0.55 + 0.30 * sin(vWorldPos.x * 0.52 + uTime * 2.1));
    }

    // Crisp golden rim light separating knight, horses, Yetis, trees & cliffs
    float rim = pow(1.0 - max(dot(N, V), 0.0), 2.5);
    float sunRim = smoothstep(-0.15, 0.65, dot(-V, L)) * 0.60 + 0.40;
    if (rimScale > 0.001) {
        lit += mix(skyTop, sunCol, 0.72) * rim * sunRim * 0.54 * ao * outdoor * rimScale;
    }

    // Soft velvet backlit sheen on animal fur (wolves, bears, horses, frogs)
    if (mat > 5.5 && mat < 6.5) {
        float velvet = pow(1.0 - max(dot(N, V), 0.0), 3.2);
        lit += mix(baseCol, sunCol, 0.45) * velvet * 0.42 * outdoor;
    }

    // Foliage backlit golden translucency
    if (mat > 0.5 && mat < 1.5) {
        float back = pow(clamp(dot(V, -L), 0.0, 1.0), 2.5);
        lit += baseCol * mix(vec3(1.22, 1.02, 0.36), vec3(1.32, 0.66, 0.20), uRealmBlend) * back * 0.54 * outdoor;
    }

    // Shiny polished knight armor & steel dual-lobe Blinn-Phong + procedural sky/sun reflection!
    if (mat > 3.5 && mat < 4.5) {
        vec3 H = normalize(L + V);
        float ndh = max(dot(N, H), 0.0);
        float specTight = pow(ndh, 64.0) * 1.65;
        float specBroad = pow(ndh, 14.0) * 0.52;
        vec3 R = reflect(-V, N);
        vec3 envRef = mix(vec3(0.24, 0.34, 0.26), mix(vec3(0.96, 0.84, 0.64), skyTop, smoothstep(-0.05, 0.75, R.y)), smoothstep(-0.2, 0.1, R.y));
        float fres = 0.24 + 0.76 * pow(1.0 - max(dot(N, V), 0.0), 3.0);
        lit += sunCol * (specTight + specBroad) * mix(0.25, 1.0, sh) * outdoor;
        lit += envRef * fres * 0.58 * outdoor;
    }

    // Everest glacial ice glossy Fresnel sheen
    if (mat > 6.5 && mat < 7.5) {
        vec3 H = normalize(L + V);
        float iceSpec = pow(max(dot(N, H), 0.0), 32.0) * 0.68;
        float fres = pow(1.0 - max(dot(N, V), 0.0), 2.8);
        lit += vec3(0.84, 0.94, 1.00) * (iceSpec + fres * 0.36) * outdoor;
    }

    // Emissive warm windows, lanterns, crystals, volcano lava & cave torches (boosted cozy glow!)
    if (mat > 4.5 && mat < 5.5) {
        lit = baseCol * (2.25 + 0.30 * sin(uTime * 3.1 + vWorldPos.x * 0.4 + vWorldPos.z * 0.3));
    }
    if (shimmer > 0.01) {
        float pulse = 0.5 + 0.5 * sin(uTime * 4.5);
        lit += vec3(0.88, 0.78, 0.34) * shimmer * (0.28 + 0.35 * pulse);
    }

    // Growing crimson atmospheric bounce light when approaching the volcano
    if (uVolcanoGlow > 0.01) {
        float vPulse = 0.78 + 0.22 * sin(uTime * 2.4 + vWorldPos.x * 0.04);
        lit += baseCol * vec3(0.56, 0.12, 0.03) * uVolcanoGlow * vPulse * 0.52;
    }

    // Atmospheric perspective tinted to Gröna dalen (cerulean-gold), Glöddalen (amber-crimson), volcano gloom, or blizzard
    float fogDist = smoothstep(120.0, 620.0, dist);
    fogDist = pow(fogDist, 1.25);
    float heightMist = exp(-max(0.0, vWorldPos.y - 7.0) * 0.075) * smoothstep(75.0, 260.0, dist);
    float fog = clamp(max(fogDist * 0.48, heightMist * 0.24), 0.0, 0.52) * (1.0 - uCaveFactor * 0.65);

    float sunView = max(dot(-V, L), 0.0);
    vec3 mistCool = mix(vec3(0.36, 0.66, 0.86), vec3(0.76, 0.38, 0.24), uRealmBlend);
    vec3 mistWarm = mix(vec3(1.12, 0.86, 0.56), vec3(1.18, 0.64, 0.28), uRealmBlend);
    vec3 fogCol = mix(mistCool, mistWarm, pow(sunView, 2.0) * 0.65);
    fogCol = mix(fogCol, vec3(0.24, 0.06, 0.04), uVolcanoGlow * 0.72);
    fog = clamp(fog + uVolcanoGlow * smoothstep(28.0, 190.0, dist) * 0.46, 0.0, 0.85);
    if (uSnowStorm > 0.01) {
        float bliz = smoothstep(16.0, 145.0, dist) * uSnowStorm * 0.85;
        fogCol = mix(fogCol, vec3(0.84, 0.91, 0.98), clamp(bliz * 1.35 + uSnowStorm * 0.45, 0.0, 1.0));
        fog = max(fog, bliz);
    }
    lit = mix(lit, fogCol, fog);

    fragColor = vec4(lit, 1.0);
}
)GLSL";

static const char* kGrassVS = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec3 aCol;
layout(location=3) in vec3 aMeta; // mat (1=blade, 2=blossom), windWeight, ao
layout(location=4) in vec4 aInst0; // x, y, z, yaw
layout(location=5) in vec4 aInst1; // scale, flowerType, cutFactor, seed

uniform mat4 uViewProj;
uniform mat4 uLightVP;
uniform mat4 uLightVPNear;
uniform vec3 uPlayerPos;
uniform float uTime;
uniform float uRealmBlend;

out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vColor;
out float vWind;
out float vWave;
out float vAo;
out float vIsFlower;
out vec4 vShadowPos;
out vec4 vShadowPosNear;
out float vPlayerDist;

void main() {
    vec3 center = aInst0.xyz;
    float yaw = aInst0.w;
    float sc = aInst1.x;
    float flower = aInst1.y;
    float cut = aInst1.z;
    float isBlossom = step(1.5, aMeta.x);

    float vis = (isBlossom > 0.5 && (flower < 0.5 || cut > 0.5)) ? 0.0 : 1.0;

    float hScale = mix(1.0, 0.20, cut);
    vec3 local = vec3(aPos.x * sc, aPos.y * sc * hScale, aPos.z * sc) * vis;

    float s = sin(yaw);
    float c = cos(yaw);
    vec3 rotPos = vec3(local.x * c - local.z * s, local.y, local.x * s + local.z * c);
    vec3 rotNorm = vec3(aNorm.x * c - aNorm.z * s, aNorm.y, aNorm.x * s + aNorm.z * c);

    float w = aMeta.y * (1.0 - cut * 0.85);
    float bendW = w * w;

    vec2 windDir = vec2(0.75, 0.66);
    float waveArg = dot(center.xz, windDir) * 0.095 - uTime * 1.45;
    float gust = 0.55 + 0.45 * sin(waveArg) + 0.22 * sin(dot(center.xz, vec2(-0.4, 0.9)) * 0.16 - uTime * 0.95);
    float flutter = sin(uTime * 3.1 + center.x * 0.9 + center.z * 0.7 + aInst1.w * 6.28) * 0.08;

    rotPos.xz += windDir * (gust * 0.34 + flutter) * bendW * sc;
    rotPos.y -= gust * 0.13 * bendW * sc;

    vec2 diff = center.xz - uPlayerPos.xz;
    float pd = length(diff);
    if (pd < 2.6 && pd > 0.01 && abs(center.y - uPlayerPos.y) < 2.8) {
        float push = smoothstep(2.6, 0.2, pd) * 0.78 * bendW;
        rotPos.xz += (diff / pd) * push;
        rotPos.y -= push * 0.42;
    }

    vec3 wp = center + rotPos;
    vWorldPos = wp;
    vPlayerDist = length(wp.xz - uPlayerPos.xz);
    vNormal = normalize(mix(rotNorm, vec3(0.0, 1.0, 0.0), 0.72));
    vWind = aMeta.y;
    vWave = clamp(gust, 0.0, 1.2);
    vAo = aMeta.z;
    vIsFlower = isBlossom;

    vec3 col = aCol * mix(0.84, 1.12, aInst1.w);
    // Yellow -> Red -> Wine-Red gradient grass harmony inside Glöddalen!
    float r1Zone = clamp((240.0 - wp.x) / 620.0 + sin(wp.z * 0.008) * 0.08, 0.0, 1.0);
    float r1TY = clamp(r1Zone * 2.0, 0.0, 1.0);
    float r1TW = clamp((r1Zone - 0.5) * 2.0, 0.0, 1.0);
    vec3 gY = mix(vec3(0.76, 0.60, 0.14), vec3(0.96, 0.80, 0.22), aMeta.y);
    vec3 gR = mix(vec3(0.62, 0.16, 0.10), vec3(0.88, 0.28, 0.14), aMeta.y);
    vec3 gW = mix(vec3(0.30, 0.06, 0.11), vec3(0.54, 0.10, 0.19), aMeta.y);
    vec3 r1Col = mix(mix(gY, gR, r1TY), gW, r1TW);
    col = mix(col, r1Col, uRealmBlend);

    float goldenPatch = sin(center.x * 0.04 + center.z * 0.03) * 0.5 + 0.5;
    col = mix(col, col * vec3(1.10, 1.02, 0.76), goldenPatch * aMeta.y * 0.28);

    if (isBlossom > 0.5 && flower > 0.5) {
        if (flower < 1.5) col = mix(vec3(0.98, 0.98, 0.94), vec3(1.00, 0.88, 0.32), uRealmBlend);
        else if (flower < 2.5) col = mix(vec3(0.38, 0.74, 1.00), vec3(1.00, 0.54, 0.18), uRealmBlend);
        else if (flower < 3.5) col = vec3(0.96, 0.30, 0.24);
        else col = mix(vec3(0.70, 0.56, 0.98), vec3(0.98, 0.72, 0.28), uRealmBlend);
    }

    vColor = col;
    vShadowPos = uLightVP * vec4(wp, 1.0);
    vShadowPosNear = uLightVPNear * vec4(wp, 1.0);
    gl_Position = uViewProj * vec4(wp, 1.0);
}
)GLSL";

static const char* kGrassFS = R"GLSL(#version 300 es
precision highp float;

in vec3 vWorldPos;
in vec3 vNormal;
in vec3 vColor;
in float vWind;
in float vWave;
in float vAo;
in float vIsFlower;
in vec4 vShadowPos;
in vec4 vShadowPosNear;
in float vPlayerDist;

uniform sampler2D uShadowMap;
uniform sampler2D uShadowMapNear;
uniform vec3 uCamPos;
uniform vec3 uSunDir;
uniform float uTime;
uniform float uRealmBlend;
uniform float uCaveFactor;
uniform float uVolcanoGlow;
uniform float uSnowStorm;
uniform vec4 uPointLights[8];
uniform int uPointLightCount;

out vec4 fragColor;

float noise2(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = fract(sin(dot(i, vec2(127.1, 311.7))) * 43758.5453);
    float b = fract(sin(dot(i + vec2(1.0, 0.0), vec2(127.1, 311.7))) * 43758.5453);
    float c = fract(sin(dot(i + vec2(0.0, 1.0), vec2(127.1, 311.7))) * 43758.5453);
    float d = fract(sin(dot(i + vec2(1.0, 1.0), vec2(127.1, 311.7))) * 43758.5453);
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void main() {
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(uSunDir);
    vec3 spN = (vShadowPosNear.xyz / max(vShadowPosNear.w, 0.0001)) * 0.5 + 0.5;
    vec3 spF = (vShadowPos.xyz / max(vShadowPos.w, 0.0001)) * 0.5 + 0.5;
    float sh = 1.0;
    if (spN.x > 0.01 && spN.x < 0.99 && spN.y > 0.01 && spN.y < 0.99 && spN.z <= 1.0) {
        sh = (spN.z - 0.0011 <= texture(uShadowMapNear, spN.xy).r) ? 1.0 : 0.24;
    } else if (spF.x >= 0.0 && spF.x <= 1.0 && spF.y >= 0.0 && spF.y <= 1.0 && spF.z <= 1.0) {
        sh = (spF.z - 0.0024 <= texture(uShadowMap, spF.xy).r) ? 1.0 : 0.24;
    }

    float cloud = noise2(vWorldPos.xz * 0.0072 + vec2(uTime * 0.011, -uTime * 0.007));
    float cloudLight = mix(0.28, 1.15, smoothstep(0.32, 0.68, cloud));
    cloudLight *= mix(1.0, 0.38, uVolcanoGlow) * mix(1.0, 0.55, uSnowStorm);
    float dist = length(uCamPos - vWorldPos);

    // Match darker meadow terrain color exactly so grass roots AND far horizon dissolve invisibly!
    float macro = noise2(vWorldPos.xz * 0.045);
    vec3 groundR0 = mix(vec3(0.085, 0.235, 0.065), vec3(0.155, 0.33, 0.085), smoothstep(0.25, 0.78, macro));
    float r1Zone = clamp((240.0 - vWorldPos.x) / 620.0 + sin(vWorldPos.z * 0.008) * 0.08, 0.0, 1.0);
    float r1TY = clamp(r1Zone * 2.0, 0.0, 1.0);
    float r1TW = clamp((r1Zone - 0.5) * 2.0, 0.0, 1.0);
    vec3 mY = mix(vec3(0.88, 0.72, 0.18), vec3(0.95, 0.80, 0.24), smoothstep(0.25, 0.78, macro));
    vec3 mR = mix(vec3(0.76, 0.22, 0.12), vec3(0.84, 0.30, 0.14), smoothstep(0.25, 0.78, macro));
    vec3 mW = mix(vec3(0.38, 0.07, 0.14), vec3(0.50, 0.10, 0.19), smoothstep(0.25, 0.78, macro));
    vec3 groundR1 = mix(mix(mY, mR, r1TY), mW, r1TW);
    vec3 groundCol = mix(groundR0, groundR1, uRealmBlend);

    vec3 blendedAlbedo = vColor;
    if (vIsFlower < 0.5) {
        float rootBlend = (1.0 - smoothstep(0.0, 0.30, vWind)) * 0.52;
        float distBlend = smoothstep(22.0, 66.0, dist) * 0.82;
        blendedAlbedo = mix(blendedAlbedo, groundCol, clamp(max(rootBlend, distBlend), 0.0, 0.86));
        // Darken nearby grass blades so they melt seamlessly into the darker ground around the player!
        float nearP = 1.0 - smoothstep(10.0, 42.0, vPlayerDist);
        blendedAlbedo *= mix(1.0, 0.74, nearP * (1.0 - vWind * 0.40) * (1.0 - uRealmBlend * 0.6));
    }

    float rootAo = mix(0.60, 1.08, smoothstep(0.0, 0.80, vWind)) * clamp(vAo, 0.54, 1.14);
    float outdoor = 1.0 - uCaveFactor * 0.84;
    vec3 sunCol = mix(vec3(1.38, 1.08, 0.62), vec3(1.48, 0.84, 0.40), uRealmBlend);
    sunCol = mix(sunCol, vec3(0.95, 0.36, 0.22), uVolcanoGlow * 0.62);
    vec3 shadeCol = mix(vec3(0.12, 0.28, 0.38), vec3(0.30, 0.14, 0.18), uRealmBlend);
    shadeCol = mix(shadeCol, vec3(0.14, 0.06, 0.07), uVolcanoGlow * 0.70);
    vec3 lit = blendedAlbedo * rootAo * (shadeCol * 0.54 + sunCol * sh * cloudLight * 0.86 * outdoor);

    // Warm golden point lights illuminate tall grass around lanterns & cozy cottages!
    for (int i = 0; i < 8; ++i) {
        if (i >= uPointLightCount) break;
        vec3 lp = uPointLights[i].xyz;
        float lr = max(uPointLights[i].w, 1.0);
        float d = length(lp - vWorldPos);
        if (d < lr) {
            float att = 1.0 - d / lr;
            att = att * att;
            float flk = 0.88 + 0.12 * sin(uTime * 5.2 + float(i) * 2.7 + lp.x * 0.3);
            vec3 ptCol = (lr > 30.0) ? vec3(1.50, 0.38, 0.10) : vec3(1.45, 0.88, 0.36);
            lit += blendedAlbedo * ptCol * att * flk * 1.10;
        }
    }

    if (vIsFlower < 0.5) {
        float crest = smoothstep(0.62, 1.15, vWave) * vWind * sh * cloudLight * outdoor;
        lit += mix(vec3(0.28, 0.25, 0.07), vec3(0.42, 0.22, 0.08), uRealmBlend) * crest * 0.42;
    }

    float back = pow(clamp(dot(V, -L), 0.0, 1.0), 2.4);
    lit += blendedAlbedo * mix(vec3(1.12, 0.94, 0.34), vec3(1.28, 0.64, 0.20), uRealmBlend) * back * 0.38 * vWind * sh * cloudLight * outdoor;

    float fog = clamp(smoothstep(86.0, 440.0, dist) * 0.62, 0.0, 0.66);
    float sunView = max(dot(-V, L), 0.0);
    vec3 mistCool = mix(vec3(0.36, 0.66, 0.86), vec3(0.76, 0.38, 0.24), uRealmBlend);
    vec3 mistWarm = mix(vec3(1.12, 0.86, 0.56), vec3(1.18, 0.64, 0.28), uRealmBlend);
    vec3 fogCol = mix(mistCool, mistWarm, pow(sunView, 2.0) * 0.65);
    fogCol = mix(fogCol, vec3(0.24, 0.06, 0.04), uVolcanoGlow * 0.72);
    fog = clamp(fog + uVolcanoGlow * smoothstep(28.0, 180.0, dist) * 0.44, 0.0, 0.84);
    if (uSnowStorm > 0.01) {
        float bliz = smoothstep(16.0, 140.0, dist) * uSnowStorm * 0.85;
        fogCol = mix(fogCol, vec3(0.84, 0.91, 0.98), clamp(bliz * 1.35 + uSnowStorm * 0.45, 0.0, 1.0));
        fog = max(fog, bliz);
    }
    lit = mix(lit, fogCol, fog);

    fragColor = vec4(lit, 1.0);
}
)GLSL";

static const char* kWaterVS = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec3 aCol;
layout(location=3) in vec3 aMeta; // kind: 0=calm, 1=rapids, 2=waterfall, 3=updraft

uniform mat4 uViewProj;
uniform float uTime;
uniform vec3 uPlayerPos;
uniform vec4 uBobberPos; // xyz pos, w active/ripple strength

out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vColor;
out vec3 vMeta;
out float vWaveH;

vec3 gerstnerWave(vec2 xz, vec2 dir, float amp, float freq, float speed, float steep, inout vec3 tang, inout vec3 bitang) {
    vec2 d = normalize(dir);
    float f = dot(xz, d) * freq + uTime * speed;
    float s = sin(f);
    float c = cos(f);
    float qa = steep * amp;
    tang   += vec3(-d.x * d.x * qa * freq * s,  d.x * amp * freq * c, -d.x * d.y * qa * freq * s);
    bitang += vec3(-d.x * d.y * qa * freq * s,  d.y * amp * freq * c, -d.y * d.y * qa * freq * s);
    return vec3(d.x * qa * c, amp * s, d.y * qa * c);
}

void main() {
    vec3 p = aPos;
    vec3 n = aNorm;
    float wh = 0.0;
    if (aMeta.x < 1.5) {
        float rapidT = clamp(aMeta.x, 0.0, 1.0);
        float rapidMul = mix(1.0, 1.50, rapidT);
        vec3 tang = vec3(1.0, 0.0, 0.0);
        vec3 bitang = vec3(0.0, 0.0, 1.0);
        vec3 disp = vec3(0.0);
        disp += gerstnerWave(p.xz, vec2( 0.82,  0.57), 0.055 * rapidMul, 0.36, 1.55 * rapidMul, 0.38, tang, bitang);
        disp += gerstnerWave(p.xz, vec2(-0.34,  0.94), 0.038 * rapidMul, 0.62, 2.05 * rapidMul, 0.35, tang, bitang);
        disp += gerstnerWave(p.xz, vec2( 0.45, -0.89), 0.024 * rapidMul, 1.05, 2.65 * rapidMul, 0.30, tang, bitang);
        disp += gerstnerWave(p.xz, vec2(-0.92, -0.39), 0.014 * rapidMul, 1.65, 3.25 * rapidMul, 0.25, tang, bitang);
        p += disp;
        wh = disp.y;

        // Concentric interactive wading ripples around knight
        float dp = length(p.xz - uPlayerPos.xz);
        if (abs(uPlayerPos.y - aPos.y) < 2.2 && dp < 5.5) {
            float mask = smoothstep(5.5, 0.5, dp);
            p.y += sin(dp * 6.2 - uTime * 7.2) * 0.038 * mask;
        }
        // Interactive bobber/jig rings when fishing!
        if (uBobberPos.w > 0.01) {
            float db = length(p.xz - uBobberPos.xz);
            if (db < 6.0) {
                float bmask = smoothstep(6.0, 0.2, db) * uBobberPos.w;
                p.y += sin(db * 8.5 - uTime * 8.5) * 0.042 * bmask;
            }
        }
        n = normalize(cross(bitang, tang));
    } else if (aMeta.x > 2.5) {
        float sway = sin(uTime * 0.55 + aMeta.z * 5.0) * 0.65 * aMeta.z;
        float swayZ = cos(uTime * 0.42 + aMeta.z * 4.2) * 0.52 * aMeta.z;
        p.x += sway;
        p.z += swayZ;
    }
    vWorldPos = p;
    vNormal = n;
    vColor = aCol;
    vMeta = aMeta;
    vWaveH = wh;
    gl_Position = uViewProj * vec4(p, 1.0);
}
)GLSL";

static const char* kWaterFS = R"GLSL(#version 300 es
precision highp float;

in vec3 vWorldPos;
in vec3 vNormal;
in vec3 vColor;
in vec3 vMeta;
in float vWaveH;

uniform sampler2D uSceneColor;
uniform sampler2D uSceneDepth;
uniform mat4 uViewProj;
uniform vec2 uResolution;
uniform vec3 uCamPos;
uniform vec3 uSunDir;
uniform float uTime;
uniform float uQuality;
uniform float uRealmBlend;
uniform float uCaveFactor;
uniform float uVolcanoGlow;
uniform float uSnowStorm;
uniform vec4 uBobberPos;

out vec4 fragColor;

float hash21(vec2 p) {
    p = fract(p * vec2(127.1, 311.7));
    p += dot(p, p + 41.3);
    return fract(p.x * p.y);
}

float noise2(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    return noise2(p) * 0.55 + noise2(p * 2.13 + vec2(3.7, -1.9)) * 0.30 + noise2(p * 4.31 - vec2(2.4, 5.1)) * 0.15;
}

float linearDepth(float d) {
    float n = 0.25;
    float f = 1050.0;
    return (n * f) / max(0.0001, f - d * (f - n));
}

void main() {
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(uSunDir);
    vec3 col;
    float alpha = 1.0;

    if (vMeta.x > 2.5) {
        // Glittering wind updraft ribbons
        float across = sin(vMeta.y * 3.14159265);
        float vFade = smoothstep(0.0, 0.08, vMeta.z) * (1.0 - smoothstep(0.65, 1.0, vMeta.z));
        float wisp1 = noise2(vec2(vMeta.y * 3.5, vMeta.z * 10.0 - uTime * 0.36));
        float wisp2 = noise2(vec2(vMeta.y * 6.0 + 1.9, vMeta.z * 16.0 - uTime * 0.24));
        float wisp = smoothstep(0.28, 0.84, wisp1 * 0.65 + wisp2 * 0.50);
        float glitterRaw = noise2(vec2(vMeta.y * 12.0 + 5.0, vMeta.z * 28.0 - uTime * 0.58));
        float glitter = pow(clamp(glitterRaw, 0.0, 1.0), 6.0) * 1.45;
        vec3 baseUp = mix(vec3(0.86, 0.96, 1.0), vec3(1.0, 0.84, 0.52), uRealmBlend);
        col = mix(baseUp, vec3(1.0, 0.93, 0.64), clamp(glitter, 0.0, 1.0));
        col += vec3(1.0, 0.92, 0.55) * glitter * 0.85;
        alpha = across * vFade * (0.09 + 0.24 * wisp + 0.26 * clamp(glitter, 0.0, 1.0));
        if (alpha < 0.01) discard;
    } else if (vMeta.x > 1.5) {
        // Volumetric never-invisible cascading waterfall column + soft radial foaming plunge disc
        vec3 Nfall = normalize(vNormal);
        float isPlungeDisc = step(0.75, Nfall.y);
        if (isPlungeDisc > 0.5) {
            float rad = clamp(vMeta.y, 0.0, 1.0);
            float boil1 = noise2(vWorldPos.xz * 1.4 + vec2(uTime * 0.9, -uTime * 1.1));
            float boil2 = noise2(vWorldPos.xz * 2.8 - vec2(uTime * 1.3,  uTime * 0.8));
            float froth = smoothstep(0.18, 0.82, boil1 * 0.6 + boil2 * 0.5 + (1.0 - rad) * 0.55);
            vec3 baseLag = mix(vec3(0.24, 0.72, 0.86), vec3(0.88, 0.68, 0.36), uRealmBlend);
            col = mix(baseLag, vec3(0.95, 0.99, 1.0), froth);
            float edgeFade = 1.0 - smoothstep(0.45, 1.0, rad);
            alpha = edgeFade * mix(0.65, 0.94, froth);
            if (alpha < 0.01) discard;
        } else {
            float scroll1 = noise2(vec2(vMeta.y * 8.0 + vWorldPos.x * 0.14, vMeta.z * 16.0 - uTime * 4.4));
            float scroll2 = noise2(vec2(vMeta.y * 18.0 + 3.0, vMeta.z * 28.0 - uTime * 7.1));
            float streak = smoothstep(0.22, 0.80, scroll1 * 0.62 + scroll2 * 0.54);
            float lipFoam = 1.0 - smoothstep(0.0, 0.18, vMeta.z);
            float baseFoam = smoothstep(0.70, 1.0, vMeta.z);
            float sideEdge = smoothstep(0.0, 0.14, vMeta.y) * smoothstep(1.0, 0.86, vMeta.y);
            float froth = clamp(max(streak, max(lipFoam * 0.90, baseFoam * 0.95)), 0.0, 1.0);
            vec3 deepAqua = mix(vec3(0.12, 0.50, 0.68), vec3(0.74, 0.48, 0.22), uRealmBlend);
            vec3 lightFoam = mix(vec3(0.92, 0.98, 1.0), vec3(1.0, 0.94, 0.80), uRealmBlend);
            float ndlW = clamp(dot(Nfall, L) * 0.55 + 0.45, 0.35, 1.0);
            vec3 Hfall = normalize(L + V);
            float wetSpec = pow(max(dot(Nfall, Hfall), 0.0), 42.0) * 0.72;
            float backSun = pow(clamp(dot(V, -L), 0.0, 1.0), 3.0) * 0.40;
            col = mix(deepAqua, lightFoam, froth) * (0.76 + 0.38 * ndlW) + vec3(0.95, 0.98, 1.0) * (backSun + wetSpec);
            alpha = clamp(mix(0.78, 0.97, froth) * mix(0.22, 1.0, sideEdge), 0.0, 0.98);
            if (alpha < 0.02) discard;
        }
    } else {
        // Custom Realistic Water Engine:
        // Screen-space depth + refraction + dual-phase directional flow-maps + caustics + SSR + Beer-Lambert + Schlick Fresnel!
        vec2 screenUv = clamp(gl_FragCoord.xy / max(uResolution, vec2(1.0)), vec2(0.001), vec2(0.999));
        float waterZ = linearDepth(gl_FragCoord.z);
        float bgZ = linearDepth(texture(uSceneDepth, screenUv).r);
        float waterDepth = max(0.0, bgZ - waterZ);

        // Dual-phase flow-map advection encoded in vColor.rg (tangent dir) & vColor.b (speed)
        vec2 flowDir = vColor.rg * 2.0 - 1.0;
        float flowLen = length(flowDir);
        vec2 fDir = (flowLen > 0.04) ? (flowDir / flowLen) : vec2(0.0, 1.0);
        float rapidT = clamp(vMeta.x, 0.0, 1.0);
        float flowSpd = max(vColor.b, 0.14) * mix(1.0, 1.85, rapidT);
        float fAmp = (flowLen > 0.04) ? (1.15 * flowSpd) : 0.25;
        float ph0 = fract(uTime * 0.32 * flowSpd);
        float ph1 = fract(ph0 + 0.5);
        float wPh = abs(ph0 * 2.0 - 1.0);
        vec2 fUv0 = vWorldPos.xz * 0.62 - fDir * ph0 * fAmp * 3.8;
        vec2 fUv1 = vWorldPos.xz * 0.62 - fDir * ph1 * fAmp * 3.8 + vec2(4.7, -2.9);
        float h1 = mix(fbm(fUv0), fbm(fUv1), wPh);
        vec2 fUv2 = vWorldPos.xz * 1.28 - fDir * ph0 * fAmp * 5.2 + vec2(-1.3, 3.4);
        vec2 fUv3 = vWorldPos.xz * 1.28 - fDir * ph1 * fAmp * 5.2 + vec2(2.6, -5.1);
        float h2 = mix(fbm(fUv2), fbm(fUv3), wPh);
        float h3 = noise2(vWorldPos.xz * 2.45 + vec2(uTime * 0.25, uTime * 0.19));
        float nx = (h1 - 0.5) * 0.20 + (h2 - 0.5) * 0.16 + (h3 - 0.5) * 0.08;
        float nz = (h2 - 0.5) * 0.20 + (h1 - 0.5) * 0.16 + (h3 - 0.5) * 0.08;

        // Concentric bobber ripple normal perturbation
        float bobFoam = 0.0;
        if (uBobberPos.w > 0.01) {
            vec2 bd = vWorldPos.xz - uBobberPos.xz;
            float db = length(bd);
            if (db < 5.5 && db > 0.02) {
                float rMask = smoothstep(5.5, 0.2, db) * uBobberPos.w;
                float ring = cos(db * 8.5 - uTime * 8.5);
                nx += (bd.x / db) * ring * 0.22 * rMask;
                nz += (bd.y / db) * ring * 0.22 * rMask;
                bobFoam = smoothstep(0.68, 0.98, ring) * rMask * smoothstep(3.0, 0.1, db) * 0.72;
            }
        }
        vec3 N = normalize(vNormal + vec3(nx, 0.0, nz));

        // Refracted seabed lookup (shows real seabed, swaying seaweed & cruising fish beneath!)
        vec2 refrOff = N.xz * min(0.028, 0.004 + waterDepth * 0.010);
        vec2 refrUv = clamp(screenUv + refrOff, vec2(0.002), vec2(0.998));
        float refrZ = linearDepth(texture(uSceneDepth, refrUv).r);
        if (refrZ < waterZ - 0.04) {
            refrUv = screenUv;
            refrZ = bgZ;
        }
        float optDepth = max(0.0, refrZ - waterZ);
        vec3 bedCol = texture(uSceneColor, refrUv).rgb;

        // Animated underwater caustics shimmering across visible seabed
        vec2 cp = vWorldPos.xz * 0.95 + N.xz * 1.4;
        float cA = sin(cp.x * 2.3 + uTime * 2.0 + sin(cp.y * 1.8 - uTime * 1.3));
        float cB = sin(cp.y * 2.6 - uTime * 1.7 + cos(cp.x * 2.1 + uTime * 1.5));
        float caust = pow(clamp((cA * cB) * 0.5 + 0.5, 0.0, 1.0), 4.5);
        float cMask = smoothstep(0.05, 0.35, optDepth) * (1.0 - smoothstep(3.8, 7.5, optDepth));
        bedCol += mix(vec3(0.45, 0.85, 0.80), vec3(0.90, 0.70, 0.38), uRealmBlend) * caust * cMask * 0.48 * (1.0 - uCaveFactor);

        // Beer-Lambert optical color absorption (crystal clear in shallows & 1-3m fishing depth!)
        vec3 absorb = mix(vec3(0.46, 0.14, 0.12), vec3(0.24, 0.28, 0.42), uRealmBlend);
        vec3 transmittance = exp(-optDepth * absorb * 0.78);
        vec3 deepScatter = mix(vec3(0.02, 0.18, 0.26), vec3(0.14, 0.20, 0.18), uRealmBlend);
        vec3 refracted = mix(deepScatter, bedCol, transmittance);
        // Subtle aquamarine depth tint for crystal-clear river/lagoon look
        vec3 tintCol = mix(vec3(0.06, 0.46, 0.56), vec3(0.32, 0.44, 0.38), uRealmBlend);
        refracted = mix(refracted, tintCol, clamp(optDepth * 0.09, 0.0, 0.36));

        // Sky & horizon Fresnel reflection + 6-step Screen-Space Reflections (SSR) when uQuality >= 0.5!
        vec3 R = reflect(-V, N);
        float skyElev = clamp(R.y, 0.0, 1.0);
        vec3 skyZen = mix(vec3(0.12, 0.46, 0.84), vec3(0.50, 0.18, 0.18), uRealmBlend);
        vec3 skyHor = mix(vec3(0.84, 0.90, 0.88), vec3(1.00, 0.68, 0.36), uRealmBlend);
        vec3 reflCol = mix(skyHor, skyZen, smoothstep(0.0, 0.58, skyElev));
        reflCol = mix(reflCol, vec3(0.22, 0.08, 0.06), uVolcanoGlow * 0.68);
        reflCol = mix(reflCol, vec3(0.80, 0.88, 0.96), uSnowStorm * 0.72);

        if (uQuality >= 0.5 && R.y > -0.05) {
            vec3 ssrCol = vec3(0.0);
            float ssrHit = 0.0;
            vec3 stepPos = vWorldPos;
            float stepSize = 1.6;
            for (int k = 0; k < 6; ++k) {
                stepPos += R * stepSize;
                stepSize *= 1.52;
                vec4 clip = uViewProj * vec4(stepPos, 1.0);
                if (clip.w <= 0.1) break;
                vec2 sUv = (clip.xy / clip.w) * 0.5 + 0.5;
                if (sUv.x < 0.02 || sUv.x > 0.98 || sUv.y < 0.02 || sUv.y > 0.98) break;
                float rayZ = linearDepth(clamp((clip.z / clip.w) * 0.5 + 0.5, 0.0, 1.0));
                float scnZ = linearDepth(texture(uSceneDepth, sUv).r);
                float diff = rayZ - scnZ;
                if (diff > 0.05 && diff < 2.2 + float(k) * 1.15) {
                    float eX = min(sUv.x, 1.0 - sUv.x);
                    float eY = min(sUv.y, 1.0 - sUv.y);
                    ssrHit = smoothstep(0.02, 0.14, min(eX, eY)) * (1.0 - float(k) * 0.08);
                    ssrCol = texture(uSceneColor, sUv).rgb;
                    break;
                }
            }
            reflCol = mix(reflCol, ssrCol, clamp(ssrHit * 0.78, 0.0, 0.78));
        }

        // Schlick Fresnel (F0 = 0.02 for clear water)
        float ndv = max(dot(N, V), 0.0);
        float fresnel = 0.02 + 0.98 * pow(1.0 - ndv, 4.6);
        fresnel = clamp(fresnel * 0.82, 0.04, 0.78);

        col = mix(refracted, reflCol, fresnel);

        // Dual-lobe sparkling sun specular
        vec3 H = normalize(L + V);
        float ndh = max(dot(N, H), 0.0);
        vec3 sunSpecCol = mix(vec3(1.45, 1.24, 0.88), vec3(1.48, 0.94, 0.48), uRealmBlend) * mix(1.0, 0.35, uVolcanoGlow);
        col += sunSpecCol * (pow(ndh, 190.0) * 1.9 + pow(ndh, 28.0) * 0.24) * (1.0 - uSnowStorm * 0.65);

        // Shoreline & obstacle contact foam + rapids churning whitewater (faded strictly clear of dry banks!)
        float foamNoise = noise2(vWorldPos.xz * 2.8 - fDir * uTime * 0.65 * flowSpd);
        float shoreEdge = smoothstep(0.02, 0.08, optDepth) * (1.0 - smoothstep(0.04, 0.44, optDepth));
        float shoreFoam = shoreEdge * smoothstep(0.28, 0.78, foamNoise + (1.0 - smoothstep(0.02, 0.14, optDepth)) * 0.50);
        float wFoam1 = smoothstep(0.60, 0.86, h1 * 0.72 + h2 * 0.45);
        float wFoam2 = smoothstep(0.66, 0.90, foamNoise * 0.70 + h3 * 0.48);
        float rapidFoam = rapidT * (wFoam1 * 0.58 + wFoam2 * 0.42) * 0.44;
        float crestFoam = smoothstep(0.09, 0.18, vWaveH) * 0.18;
        float foam = clamp(max(shoreFoam * 0.78, max(rapidFoam, max(bobFoam, crestFoam))), 0.0, 0.92);
        col = mix(col, vec3(0.92, 0.98, 1.0), foam);

        // Soft shoreline feathering so water kisses sand seamlessly with zero blue slivers on grass
        alpha = smoothstep(0.02, 0.22, waterDepth);
    }

    float dist = length(uCamPos - vWorldPos);
    float fog = clamp(1.0 - exp(-dist * 0.0014), 0.0, 0.64);
    vec3 fogCol = mix(vec3(0.42, 0.72, 0.86), vec3(0.84, 0.48, 0.28), uRealmBlend);
    fogCol = mix(fogCol, vec3(0.24, 0.06, 0.04), uVolcanoGlow * 0.72);
    if (uSnowStorm > 0.01) {
        float bliz = smoothstep(16.0, 145.0, dist) * uSnowStorm * 0.85;
        fogCol = mix(fogCol, vec3(0.84, 0.91, 0.98), clamp(bliz * 1.35 + uSnowStorm * 0.45, 0.0, 1.0));
        fog = max(fog, bliz);
    }
    col = mix(col, fogCol, fog);
    col *= mix(1.0, 0.25, uCaveFactor);
    fragColor = vec4(col, alpha);
}
)GLSL";

static const char* kSkyVS = R"GLSL(#version 300 es
precision highp float;
out vec2 vUv;
void main() {
    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    vUv = p * 0.5 + 0.5;
    gl_Position = vec4(p, 0.9999, 1.0);
}
)GLSL";

static const char* kSkyFS = R"GLSL(#version 300 es
precision highp float;
in vec2 vUv;
uniform mat4 uInvViewProj;
uniform vec3 uCamPos;
uniform vec3 uSunDir;
uniform float uTime;
uniform float uRealmBlend;
uniform float uCaveFactor;
uniform float uVolcanoGlow;
uniform float uSnowStorm;

out vec4 fragColor;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise2(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) {
        s += a * noise2(p);
        p = mat2(0.8, -0.6, 0.6, 0.8) * p * 2.02 + vec2(13.1, 7.7);
        a *= 0.5;
    }
    return s;
}

void main() {
    vec2 ndc = vUv * 2.0 - 1.0;
    vec4 wp = uInvViewProj * vec4(ndc, 1.0, 1.0);
    vec3 dir = normalize(wp.xyz / max(wp.w, 0.0001) - uCamPos);
    vec3 L = normalize(uSunDir);

    // Dynamic BotW-style warmth shift as the sun drifts gently between crisp daylight & golden hour
    float goldenShift = clamp(1.0 - smoothstep(0.32, 0.56, L.y), 0.0, 1.0);
    float elev = clamp(dir.y, 0.0, 1.0);
    vec3 zenith  = mix(vec3(0.08, 0.38, 0.78), vec3(0.46, 0.14, 0.16), uRealmBlend);
    vec3 midSky  = mix(vec3(0.34, 0.74, 0.92), vec3(0.88, 0.42, 0.18), uRealmBlend);
    vec3 horizon = mix(vec3(1.06, 0.90, 0.68), vec3(1.22, 0.76, 0.34), uRealmBlend);
    horizon = mix(horizon, vec3(1.28, 0.80, 0.44), goldenShift * 0.52);
    midSky  = mix(midSky, vec3(0.56, 0.72, 0.88), goldenShift * 0.25);

    vec3 col = mix(horizon, midSky, smoothstep(0.0, 0.26, elev));
    col = mix(col, zenith, smoothstep(0.20, 0.82, elev));

    float sd = max(dot(dir, L), 0.0);
    col += mix(vec3(1.28, 0.94, 0.56), vec3(1.36, 0.70, 0.28), uRealmBlend) * pow(sd, 4.2) * 0.86 * (1.0 - uSnowStorm * 0.80);
    col += vec3(1.68, 1.32, 0.84) * pow(sd, 42.0) * 1.12 * (1.0 - uVolcanoGlow * 0.65) * (1.0 - uSnowStorm * 0.85);
    col += vec3(2.8, 2.4, 1.85) * smoothstep(0.9960, 0.9992, sd) * (1.0 - uVolcanoGlow * 0.80) * (1.0 - uSnowStorm * 0.92);

    float beam = sin(dir.y * 12.0 + dir.z * 9.0 + dir.x * 4.0) * 0.5 + 0.5;
    col += mix(vec3(1.08, 0.92, 0.58), vec3(1.26, 0.70, 0.30), uRealmBlend) * pow(sd, 2.0) * pow(beam, 2.6) * smoothstep(0.0, 0.38, elev) * 0.28 * (1.0 - uVolcanoGlow * 0.75) * (1.0 - uSnowStorm * 0.85);

    if (dir.y > 0.01) {
        vec2 cp = dir.xz / (dir.y + 0.16) * 0.95 + vec2(uTime * 0.010, -uTime * 0.006);
        float cl = fbm(cp);
        float clTop = fbm(cp + vec2(-0.08, -0.06));
        float mask = smoothstep(0.42, 0.74, cl) * smoothstep(0.01, 0.16, dir.y);
        float shade = smoothstep(0.32, 0.78, clTop);
        vec3 cloudBelly = mix(vec3(0.34, 0.44, 0.62), vec3(0.46, 0.20, 0.18), uRealmBlend);
        vec3 cloudWarm = mix(vec3(1.08, 0.90, 0.80), vec3(1.24, 0.78, 0.42), uRealmBlend);
        vec3 cloudCol = mix(cloudBelly, cloudWarm, shade * 0.82 + pow(sd, 1.6) * 0.25);
        cloudCol = mix(cloudCol, vec3(0.18, 0.07, 0.07), uVolcanoGlow * 0.78);
        col = mix(col, cloudCol, mask * 0.86);
    }

    if (uVolcanoGlow > 0.01) {
        // Dark brooding volcanic ash storm sky with ominous glowing crimson horizon!
        col = mix(col, vec3(0.14, 0.04, 0.04), uVolcanoGlow * 0.72);
        col += vec3(0.85, 0.18, 0.06) * uVolcanoGlow * (1.0 - smoothstep(0.0, 0.42, elev)) * 0.48;
    }
    if (uSnowStorm > 0.01) {
        col = mix(col, vec3(0.80, 0.88, 0.96), uSnowStorm * 0.82);
    }

    col *= mix(1.0, 0.05, uCaveFactor);
    fragColor = vec4(col, 1.0);
}
)GLSL";

static const char* kParticleVS = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
// Per-instance: pos.xyz, size, color.rgba
layout(location=4) in vec4 aPPosSize;
layout(location=5) in vec4 aPCol;

uniform mat4 uViewProj;
uniform vec3 uCamRight;
uniform vec3 uCamUp;

out vec2 vUv;
out vec4 vColor;

void main() {
    vUv = aPos.xy + 0.5;
    vColor = aPCol;
    vec3 wp = aPPosSize.xyz + (uCamRight * aPos.x + uCamUp * aPos.y) * aPPosSize.w;
    gl_Position = uViewProj * vec4(wp, 1.0);
}
)GLSL";

static const char* kParticleFS = R"GLSL(#version 300 es
precision highp float;
in vec2 vUv;
in vec4 vColor;
out vec4 fragColor;

void main() {
    float d = length(vUv - 0.5) * 2.0;
    float soft = pow(clamp(1.0 - d, 0.0, 1.0), 1.8);
    if (soft < 0.01) discard;
    fragColor = vec4(vColor.rgb, vColor.a * soft);
}
)GLSL";

static const char* kPostVS = R"GLSL(#version 300 es
precision highp float;
out vec2 vUv;
void main() {
    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    vUv = p * 0.5 + 0.5;
    gl_Position = vec4(p, 0.0, 1.0);
}
)GLSL";

static const char* kPostFS = R"GLSL(#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uScene;
uniform sampler2D uDepth;
uniform vec2 uTexelSize;
uniform float uWakeFade;
uniform float uQuality;
uniform vec4 uSunScreen;
uniform float uRealmBlend;
uniform float uCaveFactor;
uniform float uVolcanoGlow;
uniform float uSnowStorm;
uniform float uTime;

out vec4 fragColor;

float linearDepth(float d) {
    float n = 0.25;
    float f = 1050.0;
    return (n * f) / max(0.0001, f - d * (f - n));
}

float computeSSAO(vec2 uv) {
    float d0 = texture(uDepth, uv).r;
    if (d0 >= 0.9994) return 1.0;
    float z = linearDepth(d0);
    if (z > 165.0) return 1.0;

    float zR = linearDepth(texture(uDepth, uv + vec2(uTexelSize.x, 0.0)).r);
    float zU = linearDepth(texture(uDepth, uv + vec2(0.0, uTexelSize.y)).r);
    float dzdx = clamp(zR - z, -0.5, 0.5);
    float dzdy = clamp(zU - z, -0.5, 0.5);

    float rot = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) * 6.2831853;
    float radPx = clamp(16.0 / max(1.0, z * 0.20), 2.5, 24.0);
    float range = clamp(z * 0.08 + 0.55, 0.65, 5.5);

    int taps = (uQuality < 0.5) ? 4 : ((uQuality < 1.5) ? 6 : 10);
    float occ = 0.0;
    float golden = 2.39996323;
    for (int i = 0; i < 10; ++i) {
        if (i >= taps) break;
        float fi = (float(i) + 0.5) / float(taps);
        float r = sqrt(fi) * radPx;
        float ang = float(i) * golden + rot;
        vec2 offPx = vec2(cos(ang), sin(ang)) * r;
        vec2 suv = clamp(uv + offPx * uTexelSize, vec2(0.001), vec2(0.999));
        float sz = linearDepth(texture(uDepth, suv).r);
        float expectedZ = z + dzdx * offPx.x + dzdy * offPx.y;
        float diff = expectedZ - sz;
        if (diff > 0.05) {
            float rangeCheck = smoothstep(range, 0.0, abs(z - sz));
            occ += clamp(diff / (0.35 + z * 0.03), 0.0, 1.0) * rangeCheck;
        }
    }
    occ /= float(taps);
    float fadeDist = 1.0 - smoothstep(90.0, 165.0, z);
    return clamp(1.0 - occ * 1.55 * fadeDist, 0.30, 1.0);
}

vec3 aces(vec3 x) {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
    vec3 col = texture(uScene, vUv).rgb;

    // Deeper cozy Screen-Space Ambient Occlusion tinted in rich cool indigo
    float ao = computeSSAO(vUv);
    vec3 aoTint = mix(vec3(0.24, 0.32, 0.46), vec3(0.32, 0.18, 0.22), uRealmBlend);
    col *= mix(aoTint, vec3(1.0), ao);

    // Volumetric Screen-Space Sun Shafts ("God Rays") streaming epicly past oak canopy, pines & mountains!
    float rayStrength = uSunScreen.z * uSunScreen.w;
    if (rayStrength > 0.01) {
        vec2 sunUv = clamp(uSunScreen.xy, vec2(-0.35), vec2(1.35));
        int rayTaps = (uQuality < 0.5) ? 10 : 16;
        float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
        vec2 stepVec = (sunUv - vUv) * (0.88 / float(rayTaps));
        vec2 ruv = vUv + stepVec * jitter;
        float illum = 0.0;
        float weight = 1.0;
        for (int i = 0; i < 16; ++i) {
            if (i >= rayTaps) break;
            ruv += stepVec;
            if (ruv.x >= 0.0 && ruv.x <= 1.0 && ruv.y >= 0.0 && ruv.y <= 1.0) {
                float d = texture(uDepth, ruv).r;
                if (d >= 0.9990) {
                    illum += weight;
                }
            }
            weight *= 0.93;
        }
        illum /= float(rayTaps);
        float radial = 1.0 - smoothstep(0.0, 1.32, length(vUv - uSunScreen.xy));
        vec3 rayCol = mix(vec3(1.32, 0.92, 0.44), vec3(1.42, 0.66, 0.28), uRealmBlend);
        col += rayCol * illum * (0.42 + 0.68 * radial) * rayStrength * 0.78;
    }

    // Fast 5-tap highlight bloom for radiant sun glow & golden updraft sheen
    vec3 b0 = texture(uScene, vUv + uTexelSize * vec2( 2.5,  2.5)).rgb;
    vec3 b1 = texture(uScene, vUv + uTexelSize * vec2(-2.5,  2.5)).rgb;
    vec3 b2 = texture(uScene, vUv + uTexelSize * vec2( 2.5, -2.5)).rgb;
    vec3 b3 = texture(uScene, vUv + uTexelSize * vec2(-2.5, -2.5)).rgb;
    vec3 bAvg = (b0 + b1 + b2 + b3) * 0.25;
    vec3 bloom = max(bAvg - vec3(0.72), vec3(0.0));
    col += bloom * 0.54;

    // Epic cozy filmic contrast curve, subtle cool-shadow / warm-highlight split tone & painterly saturation
    col = aces(col * 0.98);
    col = pow(col, vec3(1.0 / 2.2));
    col = mix(col, col * col * (3.0 - 2.0 * col), 0.26);
    float luma = dot(col, vec3(0.299, 0.587, 0.114));
    vec3 splitCool = mix(vec3(0.95, 0.98, 1.05), vec3(1.02, 0.94, 0.98), uRealmBlend);
    vec3 splitWarm = vec3(1.05, 1.01, 0.94);
    col *= mix(splitCool, splitWarm, smoothstep(0.22, 0.78, luma));
    col = mix(vec3(luma), col, 1.28);

    // Growing eerie darkness & crimson ember vignette near the volcano
    vec2 q = vUv - 0.5;
    if (uVolcanoGlow > 0.01) {
        float shimmerWave = 0.5 + 0.5 * sin(vUv.y * 22.0 - uTime * 3.2);
        float edgeGlow = clamp(dot(q, q) * 2.4, 0.0, 1.0);
        col *= mix(1.0, 0.62, uVolcanoGlow);
        col += vec3(0.36, 0.07, 0.02) * uVolcanoGlow * (0.20 + 0.28 * shimmerWave + 0.65 * edgeGlow);
    }

    // Frosty icy haze & drifting wind screen tint during progressive Everest snowstorm
    if (uSnowStorm > 0.01) {
        float swirl = 0.5 + 0.5 * sin(vUv.x * 10.0 + vUv.y * 6.0 - uTime * 6.5);
        col = mix(col, vec3(0.84, 0.91, 0.98), uSnowStorm * (0.14 + 0.08 * swirl));
    }

    // Cozy framing vignette emphasizing sunlit centers & deep shadows, darker inside cave or near volcano
    float darkVig = clamp(max(uCaveFactor, uVolcanoGlow * 0.72), 0.0, 1.0);
    float vig = 1.0 - dot(q, q) * mix(0.44, 0.86, darkVig);
    col *= clamp(vig, mix(0.58, 0.24, darkVig), 1.0);

    // Morning wake-up / realm transition fade
    col *= clamp(uWakeFade, 0.0, 1.0);

    fragColor = vec4(col, 1.0);
}
)GLSL";

// Dedicated fairytale cottage renderer (ID 16 VS, ID 17 FS) — procedural stone, plaster, oak,
// layered thatch, moss-carpet roof, softly glowing leaded-glass windows & Bayer occlusion fade!
static const char* kCottageVS = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec3 aCol;
layout(location=3) in vec3 aMeta; // matType, windWeight, ao
layout(location=4) in vec4 aM0;
layout(location=5) in vec4 aM1;
layout(location=6) in vec4 aM2;
layout(location=7) in vec4 aM3;
layout(location=8) in vec4 aTint; // rgb variation tint, a = deterministic cottage seed

uniform mat4 uViewProj;
uniform mat4 uLightVP;
uniform mat4 uLightVPNear;
uniform float uTime;

out vec3 vWorldPos;
out vec3 vLocalPos;
out vec3 vNormal;
out vec3 vLocalNorm;
out vec3 vColor;
out vec3 vMeta; // matType, seed, ao
out vec4 vShadowPos;
out vec4 vShadowPosNear;

void main() {
    mat4 model = mat4(aM0, aM1, aM2, aM3);
    vec4 wp = model * vec4(aPos, 1.0);
    vec3 wn = normalize(mat3(model) * aNorm);
    vWorldPos = wp.xyz;
    vLocalPos = aPos;
    vNormal = wn;
    vLocalNorm = normalize(aNorm);
    vColor = aCol * aTint.rgb;
    vMeta = vec3(aMeta.x, aTint.a, aMeta.z);
    vShadowPos = uLightVP * vec4(wp.xyz + wn * 0.12, 1.0);
    vShadowPosNear = uLightVPNear * vec4(wp.xyz + wn * 0.06, 1.0);
    gl_Position = uViewProj * wp;
}
)GLSL";

static const char* kCottageFS = R"GLSL(#version 300 es
precision highp float;
precision highp sampler2DArray;

in vec3 vWorldPos;
in vec3 vLocalPos;
in vec3 vNormal;
in vec3 vLocalNorm;
in vec3 vColor;
in vec3 vMeta; // matType, seed, ao
in vec4 vShadowPos;
in vec4 vShadowPosNear;

uniform sampler2D uShadowMap;
uniform sampler2D uShadowMapNear;
uniform sampler2DArray uPbrAlbedo;
uniform sampler2DArray uPbrNormal;
uniform vec3 uCamPos;
uniform vec3 uPlayerPos;
uniform vec3 uSunDir;
uniform float uTime;
uniform float uQuality;
uniform float uRealmBlend;
uniform float uCaveFactor;
uniform float uVolcanoGlow;
uniform float uSnowStorm;
uniform vec4 uPointLights[8];
uniform int uPointLightCount;

out vec4 fragColor;

float hash21(vec2 p) {
    p = fract(p * vec2(127.1, 311.7));
    p += dot(p, p + 41.3);
    return fract(p.x * p.y);
}

float noise2(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void samplePbr(float layer, vec3 p, vec3 n, float scale, out vec3 alb, out float rough, out vec3 nOff, out float pao) {
    float pbrDist = length(uCamPos - vWorldPos);
    if (pbrDist > 140.0) {
        alb = vec3(0.62);
        rough = 0.80;
        nOff = vec3(0.0);
        pao = 1.0;
        return;
    }
    vec3 w = pow(abs(n), vec3(4.0));
    w /= max(w.x + w.y + w.z, 0.0001);
    vec4 a = vec4(0.0);
    vec3 no = vec3(0.0);
    float aoSum = 0.0;
    float wSum = 0.0;
    if (w.x > 0.05) {
        vec2 ux = p.zy * scale;
        a += texture(uPbrAlbedo, vec3(ux, layer)) * w.x;
        vec4 nx = texture(uPbrNormal, vec3(ux, layer));
        vec2 tx = nx.xy * 2.0 - 1.0;
        no += vec3(0.0, tx.y, tx.x) * w.x;
        aoSum += nx.a * w.x;
        wSum += w.x;
    }
    if (w.y > 0.05) {
        vec2 uy = p.xz * scale;
        a += texture(uPbrAlbedo, vec3(uy, layer)) * w.y;
        vec4 ny = texture(uPbrNormal, vec3(uy, layer));
        vec2 ty = ny.xy * 2.0 - 1.0;
        no += vec3(ty.x, 0.0, ty.y) * w.y;
        aoSum += ny.a * w.y;
        wSum += w.y;
    }
    if (w.z > 0.05) {
        vec2 uz = p.xy * scale;
        a += texture(uPbrAlbedo, vec3(uz, layer)) * w.z;
        vec4 nz = texture(uPbrNormal, vec3(uz, layer));
        vec2 tz = nz.xy * 2.0 - 1.0;
        no += vec3(tz.x, tz.y, 0.0) * w.z;
        aoSum += nz.a * w.z;
        wSum += w.z;
    }
    float invW = 1.0 / max(wSum, 0.0001);
    alb = a.rgb * invW;
    rough = a.a * invW;
    nOff = no * invW;
    pao = aoSum * invW;
}

float bayer4(vec2 p) {
    ivec2 ip = ivec2(mod(p, 4.0));
    int idx = ip.x + ip.y * 4;
    if (idx == 0) return 0.0 / 16.0;
    if (idx == 1) return 8.0 / 16.0;
    if (idx == 2) return 2.0 / 16.0;
    if (idx == 3) return 10.0 / 16.0;
    if (idx == 4) return 12.0 / 16.0;
    if (idx == 5) return 4.0 / 16.0;
    if (idx == 6) return 14.0 / 16.0;
    if (idx == 7) return 6.0 / 16.0;
    if (idx == 8) return 3.0 / 16.0;
    if (idx == 9) return 11.0 / 16.0;
    if (idx == 10) return 1.0 / 16.0;
    if (idx == 11) return 9.0 / 16.0;
    if (idx == 12) return 15.0 / 16.0;
    if (idx == 13) return 7.0 / 16.0;
    if (idx == 14) return 13.0 / 16.0;
    return 5.0 / 16.0;
}

float sampleShadowTex(sampler2D sm, vec3 proj, float bias, float invRes) {
    vec2 texel = vec2(invRes);
    if (uQuality < 0.5) {
        float s4 = 0.0;
        s4 += (proj.z - bias <= texture(sm, proj.xy + texel * vec2(-0.8, -0.8)).r) ? 1.0 : 0.0;
        s4 += (proj.z - bias <= texture(sm, proj.xy + texel * vec2( 0.8, -0.8)).r) ? 1.0 : 0.0;
        s4 += (proj.z - bias <= texture(sm, proj.xy + texel * vec2(-0.8,  0.8)).r) ? 1.0 : 0.0;
        s4 += (proj.z - bias <= texture(sm, proj.xy + texel * vec2( 0.8,  0.8)).r) ? 1.0 : 0.0;
        return s4 * 0.25;
    }
    float sum = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            vec2 o = vec2(float(x), float(y)) * texel * 1.35;
            sum += (proj.z - bias <= texture(sm, proj.xy + o).r) ? 1.0 : 0.0;
        }
    }
    return sum * (1.0 / 9.0);
}

float sampleShadowCascade(vec4 spNear, vec4 spFar, float ndl) {
    vec3 projF = (spFar.xyz / max(spFar.w, 0.0001)) * 0.5 + 0.5;
    float shFar = 1.0;
    if (projF.x >= 0.0 && projF.x <= 1.0 && projF.y >= 0.0 && projF.y <= 1.0 && projF.z <= 1.0) {
        float biasF = mix(0.0028, 0.0012, clamp(ndl, 0.0, 1.0));
        shFar = sampleShadowTex(uShadowMap, projF, biasF, 1.0 / 2048.0);
    }
    if (uQuality >= 0.5) {
        vec3 projN = (spNear.xyz / max(spNear.w, 0.0001)) * 0.5 + 0.5;
        if (projN.x > 0.01 && projN.x < 0.99 && projN.y > 0.01 && projN.y < 0.99 && projN.z <= 1.0) {
            float biasN = mix(0.0014, 0.0005, clamp(ndl, 0.0, 1.0));
            float shNear = sampleShadowTex(uShadowMapNear, projN, biasN, 1.0 / 1536.0);
            float edge = max(abs(projN.x - 0.5), abs(projN.y - 0.5)) * 2.0;
            float blend = smoothstep(0.84, 0.96, edge);
            return mix(shNear, shFar, blend);
        }
    }
    return shFar;
}

void main() {
    // Camera-to-player occlusion see-through so cottage roofs/walls never block the knight!
    {
        vec3 target = uPlayerPos + vec3(0.0, 1.35, 0.0);
        vec3 seg = target - uCamPos;
        float segLen2 = dot(seg, seg);
        if (segLen2 > 4.0) {
            float t = dot(vWorldPos - uCamPos, seg) / segLen2;
            if (t > 0.06 && t < 0.86) {
                vec3 closest = uCamPos + seg * t;
                float perpD = length(vWorldPos - closest);
                float rad = mix(1.45, 0.85, t);
                if (perpD < rad) {
                    float occl = 1.0 - smoothstep(rad * 0.35, rad, perpD);
                    if (occl * 0.84 > bayer4(gl_FragCoord.xy)) discard;
                }
            }
        }
    }

    vec3 N = normalize(vNormal);
    vec3 LN = normalize(vLocalNorm);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(uSunDir);
    float mat = vMeta.x;
    float seed = vMeta.y;
    float ao = clamp(vMeta.z, 0.36, 1.15);
    vec3 baseCol = vColor;
    float pbrRough = 0.82;
    float pbrAo = 1.0;

    // Triplanar-style wall UV derived cleanly from object-space coordinates
    vec2 wUv = (abs(LN.x) > abs(LN.z)) ? vLocalPos.zy : vLocalPos.xy;
    vec2 rUv = (abs(LN.y) > 0.45) ? vLocalPos.xz : wUv;
    vec2 seedOff = vec2(seed * 17.3, seed * 29.7);

    float isSoftWin = 0.0;
    float isPond = 0.0;
    float foliageBack = 0.0;

    if (mat > 1.5 && mat < 2.5) {
        // Organic irregular fairytale fieldstone masonry backed by PBR Layer 6 (no rectangular grid!)
        vec3 cAlb, cNOff;
        float cRough, cPao;
        samplePbr(6.0, vWorldPos, N, 0.46, cAlb, cRough, cNOff, cPao);
        float micro = noise2(vLocalPos.xz * 6.5 + vLocalPos.y * 4.8 + seedOff);
        float macro = noise2(vLocalPos.xz * 1.45 + vLocalPos.y * 1.15 - seedOff * 0.5);
        float crevice = clamp(1.0 - smoothstep(0.32, 0.88, cPao), 0.0, 1.0);
        vec3 stoneTint = mix(baseCol * 0.80, baseCol * vec3(1.16, 1.11, 1.00), macro);
        baseCol = stoneTint * mix(vec3(1.0), cAlb * 1.62, 0.68) * (0.86 + 0.24 * micro);
        float damp = 1.0 - smoothstep(0.0, 1.05, vLocalPos.y);
        baseCol *= (1.0 - damp * 0.22);
        float mossMask = smoothstep(0.30, 0.78, noise2(vLocalPos.xz * 2.1 + vLocalPos.y * 1.5 + seedOff));
        float moss = mossMask * max(smoothstep(0.30, 0.74, N.y), crevice * 0.85);
        vec3 mossCol = mix(vec3(0.13, 0.34, 0.10), vec3(0.42, 0.24, 0.08), uRealmBlend);
        baseCol = mix(baseCol, mossCol, clamp(moss * 0.68, 0.0, 0.75));
        N = normalize(N + vec3((micro - 0.5) * 0.14, (macro - 0.5) * 0.12, (micro - 0.5) * 0.14) + cNOff * 0.62);
        pbrRough = mix(cRough, 0.38, damp * 0.55);
        pbrAo = cPao;
    } else if (mat > 10.5 && mat < 11.5) {
        // Aged hand-troweled lime wattle-and-daub plaster backed by PBR Layer 5!
        vec3 pAlb, pNOff;
        float rRough, rPao;
        samplePbr(5.0, vWorldPos, N, 0.42, pAlb, rRough, pNOff, rPao);
        float trowel = noise2(wUv * 3.2 + seedOff);
        float stucco = noise2(wUv * 12.5 - seedOff * 0.4);
        vec3 tintVar = mix(vec3(0.95, 0.90, 0.80), vec3(1.06, 0.98, 0.86), fract(seed * 3.7));
        baseCol = baseCol * tintVar * mix(vec3(1.0), pAlb * 1.25, 0.48) * (0.88 + 0.18 * trowel + 0.08 * stucco);
        float eaveAo = mix(0.76, 1.0, 1.0 - smoothstep(2.4, 3.25, vLocalPos.y));
        ao *= eaveAo;
        N = normalize(N + vec3((stucco - 0.5) * 0.12, (trowel - 0.5) * 0.10, (stucco - 0.5) * 0.12) + pNOff * 0.36);
        pbrRough = rRough;
        pbrAo = rPao;
    } else if (mat > 11.5 && mat < 12.5) {
        // Deep weathered carved oak timber framing & arched plank doors backed by PBR Layer 0!
        vec3 wAlb, wNOff;
        float wRough, wPao;
        samplePbr(0.0, vWorldPos, N, 0.48, wAlb, wRough, wNOff, wPao);
        float grain = noise2(vec2(wUv.x * 16.0, wUv.y * 2.2) + seedOff);
        float plank = smoothstep(0.0, 0.08, fract(wUv.x * 3.4)) * (1.0 - smoothstep(0.92, 1.0, fract(wUv.x * 3.4)));
        baseCol *= mix(vec3(1.0), wAlb * 1.65, 0.52) * (0.76 + 0.34 * grain) * (0.80 + 0.20 * plank);
        N = normalize(N + vec3((grain - 0.5) * 0.18, (plank - 0.5) * 0.12, (grain - 0.5) * 0.16) + wNOff * 0.48);
        pbrRough = wRough;
        pbrAo = wPao;
    } else if (mat > 12.5 && mat < 13.5) {
        // Thick layered fibrous golden-brown thatched roof backed by PBR Layer 4!
        vec3 tAlb, tNOff;
        float tRough, tPao;
        samplePbr(4.0, vWorldPos, N, 0.42, tAlb, tRough, tNOff, tPao);
        float slopeCoord = vLocalPos.y * 3.8 + abs(vLocalPos.z) * 1.4;
        float strand = noise2(vec2(vLocalPos.x * 11.5, slopeCoord * 1.8) + seedOff);
        float fine = noise2(vec2(vLocalPos.x * 28.0, slopeCoord * 3.5) - seedOff);
        float course = smoothstep(0.0, 0.35, fract(vLocalPos.y * 2.4));
        vec3 thatchDark = baseCol * vec3(0.70, 0.62, 0.48);
        vec3 thatchLit  = baseCol * vec3(1.18, 1.08, 0.84);
        baseCol = mix(thatchDark, thatchLit, strand * 0.65 + fine * 0.35) * mix(vec3(1.0), tAlb * 1.55, 0.48) * (0.78 + 0.26 * course);
        float rMoss = smoothstep(0.56, 0.82, noise2(vLocalPos.xz * 0.95 + seedOff * 1.7));
        vec3 mCol = mix(vec3(0.15, 0.35, 0.11), vec3(0.45, 0.28, 0.10), uRealmBlend);
        baseCol = mix(baseCol, mCol, rMoss * 0.55);
        N = normalize(N + vec3((strand - 0.5) * 0.22, (course - 0.5) * 0.18, (fine - 0.5) * 0.18) + tNOff * 0.46);
        pbrRough = tRough;
        pbrAo = tPao;
    } else if (mat > 13.5 && mat < 14.5) {
        // Lush fairytale velvet moss-carpet roof backed by PBR Layer 2!
        vec3 mAlb, mNOff;
        float mRough, mPao;
        samplePbr(2.0, vWorldPos, N, 0.35, mAlb, mRough, mNOff, mPao);
        float clump = noise2(vLocalPos.xz * 2.4 + vLocalPos.y * 1.2 + seedOff);
        float tuft = noise2(vLocalPos.xz * 9.5 + vLocalPos.y * 4.5 - seedOff);
        vec3 deepMoss = mix(vec3(0.09, 0.22, 0.08), vec3(0.32, 0.16, 0.08), uRealmBlend);
        vec3 brightMoss = mix(vec3(0.24, 0.46, 0.14), vec3(0.58, 0.34, 0.11), uRealmBlend);
        baseCol = mix(deepMoss, brightMoss, smoothstep(0.22, 0.80, clump * 0.65 + tuft * 0.42)) * mix(vec3(1.0), mAlb * 1.65, 0.42);
        N = normalize(N + vec3((clump - 0.5) * 0.22, (tuft - 0.5) * 0.16, (clump - 0.5) * 0.20) + mNOff * 0.38);
        pbrRough = mRough;
        pbrAo = mPao;
    } else if (mat > 14.5 && mat < 15.5) {
        // Softly glowing leaded-glass mullioned cottage windows (warm hearth glow, NOT neon!)
        isSoftWin = 1.0;
    } else if (mat > 0.5 && mat < 1.5) {
        foliageBack = 1.0;
        float leaf = noise2(vLocalPos.xz * 6.5 + vLocalPos.y * 4.0 + seedOff);
        baseCol *= (0.78 + 0.36 * leaf);
    } else if (mat > 3.5 && mat < 4.5) {
        isPond = 1.0;
    }

    // Subtle ground-contact forest loam & moss blend so cottages root organically into terrain
    float baseLoam = (1.0 - smoothstep(-0.05, 0.95, vLocalPos.y)) * (1.0 - isSoftWin) * (1.0 - isPond);
    float loamNoise = noise2(vWorldPos.xz * 1.65 + seedOff * 0.4);
    vec3 loamCol = mix(vec3(0.14, 0.24, 0.11), vec3(0.32, 0.20, 0.10), uRealmBlend);
    baseCol = mix(baseCol, loamCol, clamp(baseLoam * (0.28 + 0.36 * loamNoise), 0.0, 0.56));
    ao *= mix(1.0, 0.72, baseLoam * 0.65);

    ao *= mix(1.0, pbrAo, 0.55);

    float dist = length(uCamPos - vWorldPos);
    float NdotL = dot(N, L);
    float sh = sampleShadowCascade(vShadowPosNear, vShadowPos, NdotL);
    sh = mix(sh, 1.0, smoothstep(135.0, 220.0, dist));

    float celBand = smoothstep(-0.08, 0.14, NdotL);
    float diff = mix(celBand, max(NdotL, 0.0), 0.38);
    float sunAmt = diff * mix(0.10, 1.0, sh);
    sunAmt *= mix(1.0, 0.36, uVolcanoGlow) * mix(1.0, 0.52, uSnowStorm);

    float outdoor = 1.0 - uCaveFactor * 0.96;
    vec3 sunCol = mix(vec3(1.44, 1.12, 0.64), vec3(1.52, 0.86, 0.42), uRealmBlend);
    sunCol = mix(sunCol, vec3(0.95, 0.36, 0.22), uVolcanoGlow * 0.62);
    vec3 skyShadow = mix(vec3(0.08, 0.16, 0.34), vec3(0.24, 0.10, 0.15), uRealmBlend);
    vec3 skyTop = mix(vec3(0.36, 0.66, 0.88), vec3(0.86, 0.48, 0.24), uRealmBlend);
    vec3 hemi = mix(mix(vec3(0.14, 0.24, 0.10), vec3(0.30, 0.13, 0.05), uRealmBlend), mix(skyShadow, skyTop, clamp(N.y * 0.5 + 0.5, 0.0, 1.0)), 0.82);

    vec3 lit = baseCol * (hemi * 0.38 * ao * mix(1.0, 0.18, uCaveFactor) + sunCol * sunAmt * 1.18 * outdoor);

    if (isSoftWin < 0.5 && isPond < 0.5) {
        vec3 H = normalize(L + V);
        float ndh = max(dot(N, H), 0.0);
        float gloss = 1.0 - clamp(pbrRough, 0.15, 0.95);
        lit += sunCol * pow(ndh, mix(10.0, 72.0, gloss * gloss)) * mix(0.04, 0.36, gloss) * mix(0.2, 1.0, sh) * outdoor;
    }

    if (isSoftWin > 0.5) {
        // Procedural leaded-glass crosspane/diamond muntin grid + gentle flickering candlelight warmth
        vec2 gUv = wUv * 3.8;
        vec2 f = fract(gUv);
        float muntin = step(f.x, 0.09) + step(0.91, f.x) + step(f.y, 0.09) + step(0.91, f.y);
        float lead = clamp(muntin, 0.0, 1.0);
        float flicker = 0.92 + 0.08 * sin(uTime * 3.4 + seed * 19.0 + sin(uTime * 7.1 + seed * 5.0) * 0.6);
        float paneGlow = 1.18 + 0.34 * noise2(wUv * 1.8 + seedOff);
        vec3 warmGlass = mix(vec3(1.0, 0.68, 0.28), vec3(1.0, 0.88, 0.52), smoothstep(0.0, 0.8, f.y)) * paneGlow * flicker;
        vec3 darkLead = vec3(0.09, 0.07, 0.06);
        lit = mix(warmGlass, darkLead, lead * 0.85);
    } else if (isPond > 0.5) {
        float rip = noise2(vLocalPos.xz * 4.5 + vec2(uTime * 0.6, -uTime * 0.45));
        float fres = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        vec3 pondCol = mix(vec3(0.06, 0.28, 0.32), vec3(0.32, 0.42, 0.34), uRealmBlend);
        lit = mix(pondCol, skyTop * 0.88, clamp(fres * 0.72 + rip * 0.16, 0.0, 0.82)) * (0.65 + 0.35 * outdoor);
    } else {
        // Warm point lights illuminate eaves, stone steps & nearby shrubs
        for (int i = 0; i < 8; ++i) {
            if (i >= uPointLightCount) break;
            vec3 lp = uPointLights[i].xyz;
            float lr = max(uPointLights[i].w, 1.0);
            vec3 toL = lp - vWorldPos;
            float d = length(toL);
            if (d < lr) {
                float att = 1.0 - d / lr;
                att = att * att;
                float flk = 0.88 + 0.12 * sin(uTime * 5.2 + float(i) * 2.7 + lp.x * 0.3);
                float ndlPt = clamp(dot(N, toL / max(d, 0.01)) * 0.65 + 0.35, 0.0, 1.0);
                lit += baseCol * vec3(1.62, 0.94, 0.38) * att * ndlPt * flk * 1.45;
            }
        }
        if (foliageBack > 0.5) {
            float back = pow(clamp(dot(V, -L), 0.0, 1.0), 2.5);
            lit += baseCol * mix(vec3(1.18, 0.98, 0.34), vec3(1.28, 0.64, 0.20), uRealmBlend) * back * 0.48 * outdoor;
        }
        if (mat > 4.5 && mat < 5.5) {
            lit = baseCol * 1.85;
        }
    }

    // Distance atmospheric fog matching kWorldFS
    float fogDist = pow(smoothstep(120.0, 620.0, dist), 1.25);
    float fog = clamp(fogDist * 0.48, 0.0, 0.52) * (1.0 - uCaveFactor * 0.65);
    float sunView = max(dot(-V, L), 0.0);
    vec3 mistCool = mix(vec3(0.36, 0.66, 0.86), vec3(0.76, 0.38, 0.24), uRealmBlend);
    vec3 mistWarm = mix(vec3(1.12, 0.86, 0.56), vec3(1.18, 0.64, 0.28), uRealmBlend);
    vec3 fogCol = mix(mistCool, mistWarm, pow(sunView, 2.0) * 0.65);
    fogCol = mix(fogCol, vec3(0.24, 0.06, 0.04), uVolcanoGlow * 0.72);
    if (uSnowStorm > 0.01) {
        float bliz = smoothstep(16.0, 145.0, dist) * uSnowStorm * 0.85;
        fogCol = mix(fogCol, vec3(0.84, 0.91, 0.98), clamp(bliz * 1.35 + uSnowStorm * 0.45, 0.0, 1.0));
        fog = max(fog, bliz);
    }
    lit = mix(lit, fogCol, fog);
    fragColor = vec4(lit, 1.0);
}
)GLSL";

} // namespace ra::shaders
