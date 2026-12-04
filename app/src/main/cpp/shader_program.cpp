#include "shader_program.h"
#include <android/log.h>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "HZ_Shader", __VA_ARGS__)

namespace hz {

static GLuint compileStage(GLenum type, const char* src, const char* debugName) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
        LOGE("Shader compile error (%s): %s", debugName, log);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

bool ShaderProgram::compile(const char* vsSrc, const char* fsSrc, const char* debugName) {
    destroy();
    GLuint vs = compileStage(GL_VERTEX_SHADER, vsSrc, debugName);
    GLuint fs = compileStage(GL_FRAGMENT_SHADER, fsSrc, debugName);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return false;
    }
    program_ = glCreateProgram();
    glAttachShader(program_, vs);
    glAttachShader(program_, fs);
    glLinkProgram(program_);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(program_, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(program_, sizeof(log), nullptr, log);
        LOGE("Program link error (%s): %s", debugName, log);
        glDeleteProgram(program_);
        program_ = 0;
        return false;
    }
    return true;
}

void ShaderProgram::destroy() {
    if (program_) {
        glDeleteProgram(program_);
        program_ = 0;
    }
}

namespace Shaders {

// ============================================================================
// 1. High-Polish Instanced 3D Entity Shader (GPU Articulation + PBR-Stylized + Rim Light!)
// ============================================================================
const char* INSTANCED_ENTITY_VS = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
layout(location = 3) in vec4 aMat; // x=partId, y=emissive, z=spec, w=ao

// Per-instance attributes (divisor = 1)
layout(location = 4) in vec4 iPosScale;   // xyz=worldPos, w=scale
layout(location = 5) in vec4 iAnimState;  // x=yaw, y=animPhase, z=hitFlash, w=flags (bit0=freeze, bit1=burn)

uniform mat4 uViewProj;
uniform float uTime;
uniform int uArticulate; // 1 = animate limbs, 0 = rigid prop/vehicle

out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vColor;
out vec4 vMat;
out vec3 vFx; // x=hitFlash, y=freeze, z=burn

void main() {
    vec3 p = aPos;
    vec3 n = aNormal;

    float phase = iAnimState.y;
    if (uArticulate == 1) {
        float part = aMat.x;
        float stride = sin(phase);
        float bob = abs(cos(phase)) * 0.08;

        // Articulated leg swing around hip pivot (y ~ 0.82)
        if (part > 0.5 && part < 2.5) {
            float dir = (part < 1.5) ? 1.0 : -1.0;
            float ang = stride * 0.58 * dir;
            float c = cos(ang), s = sin(ang);
            vec3 rel = p - vec3(0.0, 0.82, 0.0);
            p.y = 0.82 + rel.y * c - rel.z * s;
            p.z = rel.y * s + rel.z * c;
            float ny = n.y * c - n.z * s;
            float nz = n.y * s + n.z * c;
            n.y = ny; n.z = nz;
        }
        // Reaching/clawing arms swing around shoulder pivot (y ~ 1.40)
        else if (part > 2.5 && part < 4.5) {
            float dir = (part < 3.5) ? -1.0 : 1.0;
            float ang = stride * 0.34 * dir;
            float c = cos(ang), s = sin(ang);
            vec3 rel = p - vec3(0.0, 1.40, 0.0);
            p.y = 1.40 + rel.y * c - rel.z * s;
            p.z = rel.y * s + rel.z * c;
        }
        // Subtle head sway & zombie body lunge bob
        else if (part > 4.5 && part < 5.5) {
            p.x += sin(phase * 0.5) * 0.04;
        }
        // Emissive sacs / molten core pulse!
        else if (part > 5.5) {
            float pulse = 1.0 + 0.08 * sin(uTime * 7.0 + phase);
            p *= pulse;
        }

        // Whole-body walking bounce & subtle lean
        p.y += bob;
        p.x += sin(phase) * 0.04 * clamp(p.y * 0.6, 0.0, 1.0);
    }

    p *= iPosScale.w;

    float yaw = iAnimState.x;
    float cy = cos(yaw), sy = sin(yaw);
    vec3 wp = vec3(
        p.x * cy + p.z * sy + iPosScale.x,
        p.y + iPosScale.y,
        -p.x * sy + p.z * cy + iPosScale.z
    );
    vec3 wn = normalize(vec3(
        n.x * cy + n.z * sy,
        n.y,
        -n.x * sy + n.z * cy
    ));

    vWorldPos = wp;
    vNormal = wn;
    vColor = aColor;
    vMat = aMat;

    int fl = int(iAnimState.w + 0.5);
    float frozen = ((fl & 1) != 0) ? 1.0 : 0.0;
    float burning = ((fl & 2) != 0) ? 1.0 : 0.0;
    vFx = vec3(iAnimState.z, frozen, burning);

    gl_Position = uViewProj * vec4(wp, 1.0);
}
)";

const char* INSTANCED_ENTITY_FS = R"(#version 300 es
precision highp float;

in vec3 vWorldPos;
in vec3 vNormal;
in vec3 vColor;
in vec4 vMat; // x=partId, y=emissive, z=spec, w=ao
in vec3 vFx;  // x=hitFlash, y=freeze, z=burn

uniform vec3 uCameraPos;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uAmbientSky;
uniform vec3 uAmbientGround;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform vec3 uRimColor;
uniform vec3 uTintOverride; // (1,1,1) normally, or tint for projectiles/gates

out vec4 fragColor;

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCameraPos - vWorldPos);
    vec3 L = normalize(uSunDir);

    vec3 baseCol = vColor * uTintOverride;

    // Status visual feedback (Cryo ice crystal & Napalm burn!)
    if (vFx.y > 0.5) {
        baseCol = mix(baseCol, vec3(0.32, 0.88, 1.0), 0.62);
    }
    if (vFx.z > 0.5) {
        baseCol = mix(baseCol, vec3(1.0, 0.42, 0.08), 0.45);
    }

    // Half-Lambert stylized diffuse (keeps front-line details crisp and readable in shadow!)
    float ndl = max(dot(N, L), 0.0);
    float wrap = clamp((dot(N, L) + 0.35) / 1.35, 0.0, 1.0);
    // Subtle stylized shading ramp for clean Top War / Last Z polish
    float diff = mix(wrap, smoothstep(0.05, 0.85, ndl), 0.45);

    // Hemispheric ambient + baked vertex AO
    vec3 hemi = mix(uAmbientGround, uAmbientSky, N.y * 0.5 + 0.5);
    vec3 lit = baseCol * (hemi * vMat.w + uSunColor * diff * 1.05);

    // Crisp Blinn-Phong metallic/wet specular highlight
    vec3 H = normalize(L + V);
    float specPow = mix(12.0, 64.0, vMat.z);
    float spec = pow(max(dot(N, H), 0.0), specPow) * vMat.z * 0.72;
    lit += uSunColor * spec;

    // Fresnel Rim Lighting — separates every front-line monster cleanly from the crowd behind it!
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    vec3 rimCol = mix(uRimColor, vec3(0.35, 0.92, 1.0), vFx.y);
    lit += rimCol * fresnel * 0.36 * (0.4 + 0.6 * vMat.w);

    // Emissive eyes, toxic sacs, molten cores, visors
    lit += baseCol * vMat.y;

    // Crisp white damage hit-flash
    lit = mix(lit, vec3(1.0, 0.96, 0.88), clamp(vFx.x * 0.75, 0.0, 0.8));

    // Distance atmospheric fog
    float dist = length(uCameraPos - vWorldPos);
    float fogFactor = clamp(1.0 - exp(-dist * uFogDensity), 0.0, 0.88);
    vec3 finalCol = mix(lit, uFogColor, fogFactor);

    fragColor = vec4(finalCol, 1.0);
}
)";

// ============================================================================
// 2. High-Detail Procedural Highway & Terrain Shader (Asphalt grain, tire wear, lane markings!)
// ============================================================================
const char* ROAD_ENV_VS = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;

uniform mat4 uViewProj;

out vec3 vWorldPos;

void main() {
    vWorldPos = aPos;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

const char* ROAD_ENV_FS = R"(#version 300 es
precision highp float;

in vec3 vWorldPos;

uniform vec3 uCameraPos;
uniform vec3 uRoadColor;
uniform vec3 uShoulderColor;
uniform vec3 uStripeColor;
uniform vec3 uFogColor;
uniform vec3 uSunColor;
uniform float uFogDensity;
uniform float uRoadScroll;
uniform float uRoadHalfWidth;
uniform float uCryoFlash;

out vec4 fragColor;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void main() {
    float x = vWorldPos.x;
    float z = vWorldPos.z + uRoadScroll;
    float ax = abs(x);

    float fineGrain = valueNoise(vec2(x * 3.8, z * 3.8));
    float macroWear = valueNoise(vec2(x * 0.45, z * 0.25));
    vec3 col;

    if (ax < uRoadHalfWidth) {
        // Detailed asphalt with weathered wheel ruts and micro aggregate grain
        col = uRoadColor * (0.86 + 0.24 * fineGrain) * (0.90 + 0.18 * macroWear);

        // Tire tracks along lanes
        float track1 = exp(-pow(abs(ax - 4.7) * 1.1, 2.0));
        float track2 = exp(-pow(abs(ax - 2.2) * 1.4, 2.0));
        col *= 1.0 - 0.16 * (track1 + track2 * 0.5);

        // Subtle asphalt cracks
        float crack = smoothstep(0.92, 0.98, valueNoise(vec2(x * 1.2 + macroWear * 2.0, z * 0.6)));
        col *= (1.0 - crack * 0.35);

        // Crisp double yellow/accent center line
        if (ax > 0.10 && ax < 0.28) {
            col = mix(col, uStripeColor, 0.85 * (0.75 + 0.25 * fineGrain));
        }
        // Dashed lane dividers at +-4.75m
        float dash = step(0.45, fract(z * 0.12));
        if (abs(ax - 4.75) < 0.14 && dash > 0.5) {
            col = mix(col, vec3(0.92, 0.94, 0.96), 0.78);
        }
        // Solid highway edge safety lines
        if (ax > uRoadHalfWidth - 0.55 && ax < uRoadHalfWidth - 0.25) {
            col = mix(col, vec3(0.92, 0.90, 0.85), 0.85);
        }
        // Concrete curb lip
        if (ax > uRoadHalfWidth - 0.22) {
            col = vec3(0.46, 0.46, 0.48) * (0.85 + 0.2 * fineGrain);
        }
    } else {
        // Post-apocalyptic wasteland shoulder / cracked rubble terrain
        float grit = valueNoise(vec2(x * 1.4, z * 1.4));
        col = uShoulderColor * (0.76 + 0.38 * grit) * (0.85 + 0.25 * macroWear);
        // Subtle hazard sidewalk band right next to road
        if (ax < uRoadHalfWidth + 1.1) {
            float seg = step(0.5, fract(z * 0.25));
            col = mix(col, vec3(0.34, 0.34, 0.36) * (0.85 + 0.2 * seg), 0.65);
        }
    }

    // Subtle specular sheen & sun bounce
    col *= (0.72 + 0.34 * uSunColor);

    // Cryo Ultimate icy road sheen
    if (uCryoFlash > 0.01) {
        col = mix(col, vec3(0.45, 0.88, 1.0), uCryoFlash * 0.38);
    }

    float dist = length(uCameraPos - vWorldPos);
    float fogFactor = clamp(1.0 - exp(-dist * uFogDensity), 0.0, 0.94);
    col = mix(col, uFogColor, fogFactor);

    fragColor = vec4(col, 1.0);
}
)";

// ============================================================================
// 3. Holographic Energy Gate Field Shader (Animated scanlines + Fresnel glow!)
// ============================================================================
const char* GATE_FIELD_VS = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUv;

uniform mat4 uModel;
uniform mat4 uViewProj;

out vec2 vUv;

void main() {
    vUv = aUv;
    gl_Position = uViewProj * uModel * vec4(aPos, 1.0);
}
)";

const char* GATE_FIELD_FS = R"(#version 300 es
precision highp float;

in vec2 vUv;

uniform vec4 uColor;
uniform float uTime;
uniform float uFlash;

out vec4 fragColor;

void main() {
    float scan = 0.78 + 0.22 * sin(vUv.y * 42.0 - uTime * 9.0);
    float borderX = smoothstep(0.0, 0.08, vUv.x) * smoothstep(1.0, 0.92, vUv.x);
    float borderY = smoothstep(0.0, 0.10, vUv.y) * smoothstep(1.0, 0.90, vUv.y);
    float edgeGlow = 1.0 - borderX * borderY;

    vec3 col = uColor.rgb * scan + vec3(0.32) * edgeGlow + vec3(0.30) * uFlash;
    float alpha = clamp(uColor.a * (0.48 + 0.42 * edgeGlow + 0.18 * uFlash), 0.0, 0.88);
    fragColor = vec4(col, alpha);
}
)";

// ============================================================================
// 4. GPU Point/Billboard Particle & Lightning Shader
// ============================================================================
const char* PARTICLE_VS = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aColor;
layout(location = 2) in float aSize;

uniform mat4 uViewProj;
uniform float uPointScale;

out vec4 vColor;

void main() {
    vec4 clip = uViewProj * vec4(aPos, 1.0);
    gl_Position = clip;
    float dist = max(1.0, clip.w);
    gl_PointSize = clamp((aSize * uPointScale) / dist, 2.0, 96.0);
    vColor = aColor;
}
)";

const char* PARTICLE_FS = R"(#version 300 es
precision highp float;

in vec4 vColor;
out vec4 fragColor;

void main() {
    vec2 c = gl_PointCoord * 2.0 - 1.0;
    float r2 = dot(c, c);
    if (r2 > 1.0) discard;
    float soft = pow(1.0 - r2, 1.6);
    fragColor = vec4(vColor.rgb * (0.9 + 0.4 * soft), vColor.a * soft);
}
)";

// ============================================================================
// 5. Atmospheric Biome Sky Gradient Shader
// ============================================================================
const char* SKY_VS = R"(#version 300 es
precision highp float;
const vec2 POS[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
out vec2 vUv;
void main() {
    vec2 p = POS[gl_VertexID];
    vUv = p * 0.5 + 0.5;
    gl_Position = vec4(p, 0.9999, 1.0);
}
)";

const char* SKY_FS = R"(#version 300 es
precision highp float;
in vec2 vUv;
uniform vec3 uSkyTop;
uniform vec3 uSkyHorizon;
out vec4 fragColor;
void main() {
    float t = smoothstep(0.35, 0.98, vUv.y);
    vec3 col = mix(uSkyHorizon, uSkyTop, t);
    fragColor = vec4(col, 1.0);
}
)";

// ============================================================================
// 6. Ground Contact Shadow Blob Shader (gives every soldier/zombie real grounding!)
// ============================================================================
const char* SHADOW_VS = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;
layout(location = 4) in vec4 iPosScale; // xyz, radius

uniform mat4 uViewProj;
out vec2 vLocal;

void main() {
    vLocal = aPos.xz * 2.0;
    vec3 wp = vec3(
        aPos.x * iPosScale.w + iPosScale.x,
        0.03,
        aPos.z * iPosScale.w + iPosScale.z
    );
    gl_Position = uViewProj * vec4(wp, 1.0);
}
)";

const char* SHADOW_FS = R"(#version 300 es
precision highp float;
in vec2 vLocal;
out vec4 fragColor;
void main() {
    float r2 = dot(vLocal, vLocal);
    if (r2 > 1.0) discard;
    float a = (1.0 - r2) * 0.44;
    fragColor = vec4(0.02, 0.03, 0.05, a);
}
)";

} // namespace Shaders
} // namespace hz
