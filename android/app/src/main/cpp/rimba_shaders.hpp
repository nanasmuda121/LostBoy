#pragma once
#include "rimba_math.hpp"
#include <GLES3/gl3.h>
#include <android/log.h>
#include <string>

namespace rimba {

struct GLShader {
    GLuint prog = 0;

    void Destroy() {
        if (prog) { glDeleteProgram(prog); prog = 0; }
    }

    bool Compile(const char* vsSrc, const char* fsSrc, const char* tag) {
        Destroy();
        GLuint vs = CompileOne(GL_VERTEX_SHADER, vsSrc, tag);
        GLuint fs = CompileOne(GL_FRAGMENT_SHADER, fsSrc, tag);
        if (!vs || !fs) {
            if (vs) glDeleteShader(vs);
            if (fs) glDeleteShader(fs);
            return false;
        }
        prog = glCreateProgram();
        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glLinkProgram(prog);
        GLint ok = 0;
        glGetProgramiv(prog, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[512]{};
            glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
            __android_log_print(ANDROID_LOG_ERROR, "LostBoy", "Link fail %s: %s", tag, log);
            Destroy();
        }
        glDeleteShader(vs);
        glDeleteShader(fs);
        return prog != 0;
    }

    GLint Loc(const char* name) const { return glGetUniformLocation(prog, name); }
    void SetM4(const char* n, const Mat4& m) const { GLint l = Loc(n); if (l >= 0) glUniformMatrix4fv(l, 1, GL_FALSE, m.m); }
    void SetF1(const char* n, float v) const { GLint l = Loc(n); if (l >= 0) glUniform1f(l, v); }
    void SetI1(const char* n, int v) const { GLint l = Loc(n); if (l >= 0) glUniform1i(l, v); }
    void SetV2(const char* n, float x, float y) const { GLint l = Loc(n); if (l >= 0) glUniform2f(l, x, y); }
    void SetV3(const char* n, const Vec3& v) const { GLint l = Loc(n); if (l >= 0) glUniform3f(l, v.x, v.y, v.z); }
    void SetV4(const char* n, const Vec4& v) const { GLint l = Loc(n); if (l >= 0) glUniform4f(l, v.x, v.y, v.z, v.w); }

private:
    static GLuint CompileOne(GLenum type, const char* src, const char* tag) {
        GLuint sh = glCreateShader(type);
        glShaderSource(sh, 1, &src, nullptr);
        glCompileShader(sh);
        GLint ok = 0;
        glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[512]{};
            glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
            __android_log_print(ANDROID_LOG_ERROR, "LostBoy", "Shader %s err: %s", tag, log);
            glDeleteShader(sh);
            return 0;
        }
        return sh;
    }
};

class ShaderBank {
public:
    GLShader terrain, object, foliage, water, sky, flame, wake, unlit, shadow, ui;

    bool CompileAll() {
        bool ok = true;
        ok &= shadow.Compile(kShadowVS, kShadowFS, "Shadow");
        ok &= terrain.Compile(kTerrainVS, kTerrainFS, "Terrain");
        ok &= object.Compile(kObjectVS, kObjectFS, "Object");
        ok &= foliage.Compile(kFoliageVS, kFoliageFS, "Foliage");
        ok &= water.Compile(kWaterVS, kWaterFS, "Water");
        ok &= sky.Compile(kSkyVS, kSkyFS, "Sky");
        ok &= flame.Compile(kFlameVS, kFlameFS, "Flame");
        ok &= wake.Compile(kWakeVS, kWakeFS, "Wake");
        ok &= unlit.Compile(kUnlitVS, kUnlitFS, "Unlit");
        ok &= ui.Compile(kUIVS, kUIFS, "UI");
        return ok;
    }

    void DestroyAll() {
        shadow.Destroy(); terrain.Destroy(); object.Destroy(); foliage.Destroy();
        water.Destroy(); sky.Destroy(); flame.Destroy(); wake.Destroy(); unlit.Destroy(); ui.Destroy();
    }

private:
    static constexpr const char* kShadowVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
uniform mat4 u_mvp;
void main() {
    gl_Position = u_mvp * vec4(a_pos, 1.0);
}
)";
    static constexpr const char* kShadowFS = R"(#version 300 es
precision highp float;
out vec4 fragColor;
void main() { fragColor = vec4(1.0); }
)";

    static constexpr const char* kTerrainVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=1) in vec3 a_nrm;
layout(location=2) in vec2 a_uv;
layout(location=3) in vec4 a_col;
layout(location=4) in vec3 a_wt; // wGrass, wSand, wSnow

uniform mat4 u_mvp;
uniform mat4 u_lightVP;
uniform vec3 u_camPos;

out vec3 v_wp;
out vec3 v_nrm;
out vec4 v_col;
out vec3 v_wt;
out vec3 v_shCoord;
out float v_dist;

void main() {
    v_wp = a_pos;
    v_nrm = a_nrm;
    v_col = a_col;
    v_wt = a_wt;
    vec4 sc = u_lightVP * vec4(a_pos, 1.0);
    v_shCoord = sc.xyz / max(0.0001, sc.w) * 0.5 + 0.5;
    v_dist = length(a_pos - u_camPos);
    gl_Position = u_mvp * vec4(a_pos, 1.0);
}
)";

    static constexpr const char* kTerrainFS = R"(#version 300 es
precision highp float;
in vec3 v_wp;
in vec3 v_nrm;
in vec4 v_col;
in vec3 v_wt;
in vec3 v_shCoord;
in float v_dist;

uniform sampler2D u_grass;
uniform sampler2D u_rock;
uniform sampler2D u_sand;
uniform sampler2D u_snow;
uniform sampler2D u_macro;
uniform sampler2D u_water;
uniform sampler2D u_shadowMap;

uniform float u_useTex;
uniform float u_useShadow;
uniform float u_time;
uniform float u_day;
uniform float u_wetDark;
uniform vec3 u_sunDir;
uniform vec3 u_sunCol;
uniform vec3 u_ambCol;
uniform vec3 u_fogCol;
uniform float u_fogNear;
uniform float u_fogFar;
uniform vec4 u_pts[4];   // xyz, intensity
uniform vec3 u_ptCols[4];

out vec4 fragColor;

float SampleShadow(vec3 sc, vec3 nrm) {
    if (u_useShadow < 0.5 || sc.x < 0.0 || sc.x > 1.0 || sc.y < 0.0 || sc.y > 1.0 || sc.z > 1.0) return 1.0;
    float bias = max(0.0018, 0.006 * (1.0 - max(0.0, dot(nrm, u_sunDir))));
    float sum = 0.0;
    float ts = 1.0 / 1024.0;
    for (int ox = -1; ox <= 0; ++ox) {
        for (int oy = -1; oy <= 0; ++oy) {
            float d = texture(u_shadowMap, sc.xy + vec2(float(ox) + 0.5, float(oy) + 0.5) * ts).r;
            sum += (sc.z - bias <= d) ? 1.0 : 0.28;
        }
    }
    return sum * 0.25;
}

void main() {
    vec3 n = normalize(v_nrm);
    vec3 baseCol = v_col.rgb * u_wetDark;

    if (u_useTex > 0.5) {
        vec2 wp = v_wp.xz;
        float kGr = texture(u_grass, wp * 0.24).g;
        float kRk = texture(u_rock, wp * 0.16).r;
        float kSd = texture(u_sand, wp * 0.20).r;
        float kSn = texture(u_snow, wp * 0.18).r;
        float kMc = texture(u_macro, wp * 0.04).r;

        float slope = clamp((0.78 - n.y) * 3.5, 0.0, 1.0);
        float texMul = mix(0.84, 1.18, kGr) * v_wt.x + mix(0.86, 1.16, kSd) * v_wt.y + mix(0.90, 1.12, kSn) * v_wt.z;
        texMul = mix(texMul, mix(0.68, 1.25, kRk), slope);
        texMul *= mix(0.85, 1.15, kMc);
        baseCol *= texMul;

        if (v_wp.y < -0.35) {
            float ca = texture(u_water, wp * 0.16 + vec2(u_time * 0.02, u_time * 0.015)).r
                     * texture(u_water, wp * 0.13 - vec2(u_time * 0.017, u_time * 0.02)).r;
            float depFade = clamp(1.0 + (v_wp.y + 0.35) / 5.5, 0.0, 1.0);
            baseCol += vec3(0.18, 0.28, 0.34) * ca * (0.25 + 0.75 * u_day) * depFade;
        }
        float shoreD = abs(v_wp.y + 0.35);
        if (shoreD < 0.22) {
            float fn = texture(u_water, wp * 0.5 + vec2(u_time * 0.05, 0.0)).r + 0.25 * sin(u_time * 1.3 + wp.x * 0.8 + wp.y * 0.6);
            float foam = (1.0 - smoothstep(0.0, 0.22, shoreD)) * smoothstep(0.42, 0.72, fn);
            baseCol = mix(baseCol, vec3(0.86, 0.92, 0.96), foam * 0.6);
        }
    }

    float sh = SampleShadow(v_shCoord, n);
    float ndl = max(0.0, dot(n, u_sunDir));
    vec3 lit = baseCol * (u_ambCol + u_sunCol * ndl * sh);

    for (int i = 0; i < 4; ++i) {
        if (u_pts[i].w > 0.01) {
            vec3 toL = u_pts[i].xyz - v_wp;
            float d2 = dot(toL, toL) + 0.25;
            if (d2 < 144.0) {
                float d = sqrt(d2);
                float atten = u_pts[i].w / (1.0 + 0.14 * d + 0.11 * d2);
                lit += baseCol * u_ptCols[i] * max(0.2, dot(n, toL / d)) * atten;
            }
        }
    }

    if (v_wp.y < -0.35) {
        float uw = clamp((-0.35 - v_wp.y) / 6.0, 0.0, 0.85);
        lit = mix(lit, vec3(0.06, 0.22, 0.34) * (0.25 + 0.75 * u_day), uw);
    }

    float fogF = clamp((v_dist - u_fogNear) / max(1.0, u_fogFar - u_fogNear), 0.0, 1.0);
    fragColor = vec4(mix(lit, u_fogCol, fogF), 1.0);
}
)";

    static constexpr const char* kObjectVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=1) in vec3 a_nrm;
layout(location=2) in vec2 a_uv;
layout(location=3) in vec4 a_col;

uniform mat4 u_model;
uniform mat4 u_vp;
uniform mat4 u_lightVP;
uniform vec3 u_camPos;

out vec3 v_wp;
out vec3 v_nrm;
out vec2 v_uv;
out vec4 v_col;
out vec3 v_shCoord;
out float v_dist;

void main() {
    vec4 wp = u_model * vec4(a_pos, 1.0);
    v_wp = wp.xyz;
    v_nrm = mat3(u_model) * a_nrm;
    v_uv = a_uv;
    v_col = a_col;
    vec4 sc = u_lightVP * wp;
    v_shCoord = sc.xyz / max(0.0001, sc.w) * 0.5 + 0.5;
    v_dist = length(wp.xyz - u_camPos);
    gl_Position = u_vp * wp;
}
)";

    static constexpr const char* kObjectFS = R"(#version 300 es
precision highp float;
in vec3 v_wp;
in vec3 v_nrm;
in vec2 v_uv;
in vec4 v_col;
in vec3 v_shCoord;
in float v_dist;

uniform sampler2D u_tex;
uniform sampler2D u_shadowMap;
uniform float u_hasTex;
uniform float u_useShadow;
uniform vec4 u_tint;
uniform vec3 u_emissive;
uniform vec3 u_sunDir;
uniform vec3 u_sunCol;
uniform vec3 u_ambCol;
uniform vec3 u_fogCol;
uniform float u_fogNear;
uniform float u_fogFar;
uniform vec4 u_pts[4];
uniform vec3 u_ptCols[4];

out vec4 fragColor;

float SampleShadow(vec3 sc, vec3 nrm) {
    if (u_useShadow < 0.5 || sc.x < 0.0 || sc.x > 1.0 || sc.y < 0.0 || sc.y > 1.0 || sc.z > 1.0) return 1.0;
    float bias = max(0.0018, 0.006 * (1.0 - max(0.0, dot(nrm, u_sunDir))));
    float sum = 0.0, ts = 1.0 / 1024.0;
    for (int ox = -1; ox <= 0; ++ox) for (int oy = -1; oy <= 0; ++oy) {
        float d = texture(u_shadowMap, sc.xy + vec2(float(ox) + 0.5, float(oy) + 0.5) * ts).r;
        sum += (sc.z - bias <= d) ? 1.0 : 0.30;
    }
    return sum * 0.25;
}

void main() {
    vec3 n = normalize(v_nrm);
    vec4 base = v_col * u_tint;
    if (u_hasTex > 0.5) base *= texture(u_tex, v_uv);

    float sh = SampleShadow(v_shCoord, n);
    float ndl = max(0.0, dot(n, u_sunDir));
    vec3 lit = base.rgb * (u_ambCol + u_sunCol * ndl * sh) + u_emissive;

    for (int i = 0; i < 4; ++i) {
        if (u_pts[i].w > 0.01) {
            vec3 toL = u_pts[i].xyz - v_wp;
            float d2 = dot(toL, toL) + 0.25;
            if (d2 < 144.0) {
                float d = sqrt(d2);
                lit += base.rgb * u_ptCols[i] * max(0.2, dot(n, toL / d)) * (u_pts[i].w / (1.0 + 0.14 * d + 0.11 * d2));
            }
        }
    }

    float fogF = clamp((v_dist - u_fogNear) / max(1.0, u_fogFar - u_fogNear), 0.0, 1.0);
    fragColor = vec4(mix(lit, u_fogCol, fogF), base.a);
}
)";

    static constexpr const char* kFoliageVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=1) in vec3 a_nrm;
layout(location=2) in vec2 a_uv;
layout(location=3) in vec4 a_col;

uniform mat4 u_model;
uniform mat4 u_vp;
uniform vec3 u_camPos;
uniform float u_windAmp;
uniform float u_windTime;
uniform float u_swayHeight;

out vec3 v_wp;
out vec3 v_nrm;
out vec2 v_uv;
out vec4 v_col;
out float v_shimmer;
out float v_dist;

void main() {
    vec3 lp = a_pos;
    float sh = 0.0;
    if (u_windAmp > 0.001) {
        vec3 baseW = vec3(u_model[3][0], u_model[3][1], u_model[3][2]);
        float wph = dot(baseW.xz, vec2(0.37, 0.71));
        float fp = dot(lp, vec3(7.3, 11.7, 5.9)) + wph;
        float gu = 0.5 + 0.5 * sin(u_windTime * 0.31 + wph * 0.7) * sin(u_windTime * 0.17 + wph * 0.4 + 1.3);
        float hf = clamp(lp.y / max(0.5, u_swayHeight), 0.0, 1.0);
        float sw = sin(u_windTime * 1.05 + wph) * 0.6 + sin(u_windTime * 1.73 + wph * 1.9 + lp.y * 0.12) * 0.4;
        lp.xz += vec2(0.87, 0.49) * sw * u_windAmp * (0.35 + 0.9 * gu) * (0.06 + 0.22 * hf) * 0.9;
        vec3 fl = vec3(sin(u_windTime * 5.3 + fp), sin(u_windTime * 4.1 + fp * 1.7) * 0.5, cos(u_windTime * 6.1 + fp * 0.9));
        lp += fl * u_windAmp * (0.02 + 0.08 * gu) * (0.4 + 0.6 * hf);
        sh = u_windAmp * (fl.x + fl.z) * 0.5 * (0.04 + 0.06 * gu);
    }
    vec4 wp = u_model * vec4(lp, 1.0);
    v_wp = wp.xyz;
    v_nrm = mat3(u_model) * a_nrm;
    v_uv = a_uv;
    v_col = a_col;
    v_shimmer = sh;
    v_dist = length(wp.xyz - u_camPos);
    gl_Position = u_vp * wp;
}
)";

    static constexpr const char* kFoliageFS = R"(#version 300 es
precision highp float;
in vec3 v_wp;
in vec3 v_nrm;
in vec2 v_uv;
in vec4 v_col;
in float v_shimmer;
in float v_dist;

uniform sampler2D u_tex;
uniform float u_hasTex;
uniform vec3 u_sunDir;
uniform vec3 u_sunCol;
uniform vec3 u_ambCol;
uniform vec3 u_fogCol;
uniform float u_fogNear;
uniform float u_fogFar;

out vec4 fragColor;

void main() {
    vec4 base = v_col;
    if (u_hasTex > 0.5) base *= texture(u_tex, v_uv);
    if (base.a < 0.42) discard;

    vec3 n = normalize(gl_FrontFacing ? v_nrm : -v_nrm);
    float ndl = max(0.0, dot(n, u_sunDir));
    vec3 lit = base.rgb * (u_ambCol + u_sunCol * ndl + v_shimmer);
    float fogF = clamp((v_dist - u_fogNear) / max(1.0, u_fogFar - u_fogNear), 0.0, 1.0);
    fragColor = vec4(mix(lit, u_fogCol, fogF), 1.0);
}
)";

    static constexpr const char* kWaterVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
uniform mat4 u_model;
uniform mat4 u_vp;
uniform float u_time;
uniform vec3 u_camPos;

out vec3 v_wp;
out vec3 v_nrm;
out float v_dist;

float Wv(vec2 p, out vec2 grad) {
    float a1 = 0.09, k1 = 0.42, w1 = 1.65; vec2 d1 = vec2(0.86, 0.51);
    float a2 = 0.055, k2 = 0.72, w2 = 2.15; vec2 d2 = vec2(-0.55, 0.83);
    float a3 = 0.032, k3 = 1.15, w3 = 2.9;  vec2 d3 = vec2(0.32, -0.94);
    float p1 = k1 * dot(d1, p) - w1 * u_time;
    float p2 = k2 * dot(d2, p) - w2 * u_time;
    float p3 = k3 * dot(d3, p) - w3 * u_time;
    grad = d1 * (a1 * k1 * cos(p1)) + d2 * (a2 * k2 * cos(p2)) + d3 * (a3 * k3 * cos(p3));
    return a1 * sin(p1) + a2 * sin(p2) + a3 * sin(p3);
}

void main() {
    vec4 wp = u_model * vec4(a_pos, 1.0);
    vec2 g;
    wp.y += Wv(wp.xz, g);
    v_wp = wp.xyz;
    v_nrm = normalize(vec3(-g.x, 1.0, -g.y));
    v_dist = length(wp.xyz - u_camPos);
    gl_Position = u_vp * wp;
}
)";

    static constexpr const char* kWaterFS = R"(#version 300 es
precision highp float;
in vec3 v_wp;
in vec3 v_nrm;
in float v_dist;

uniform sampler2D u_normalTex;
uniform float u_time;
uniform float u_day;
uniform float u_quality;
uniform vec3 u_camPos;
uniform vec3 u_sunDir;
uniform vec3 u_sunCol;
uniform vec3 u_horCol;
uniform vec3 u_zenCol;
uniform vec3 u_fogCol;
uniform float u_fogNear;
uniform float u_fogFar;

out vec4 fragColor;

void main() {
    vec2 p = v_wp.xz;
    vec3 V = normalize(u_camPos - v_wp);
    vec3 n = normalize(v_nrm);

    if (u_quality >= 1.0) {
        vec3 a = texture(u_normalTex, p * 0.045 + vec2(u_time * 0.018, u_time * 0.011)).xyz * 2.0 - 1.0;
        vec3 b = texture(u_normalTex, p * 0.11 - vec2(u_time * 0.021, -u_time * 0.016)).xyz * 2.0 - 1.0;
        vec3 c = texture(u_normalTex, p * 0.31 + vec2(u_time * 0.03, -u_time * 0.04)).xyz * 2.0 - 1.0;
        vec2 ns = (a.xy + b.xy * 0.65 + c.xy * 0.35) * 0.36;
        n = normalize(vec3(n.x + ns.x, n.y, n.z + ns.y));
    }

    float fres = pow(1.0 - max(0.0, dot(V, n)), 4.0);
    vec3 skyCol = mix(u_horCol, u_zenCol, clamp(0.15 + fres * 0.75, 0.0, 1.0));
    vec3 deepCol = vec3(0.05, 0.24, 0.38) * (0.28 + 0.72 * u_day);
    vec3 col = mix(deepCol, skyCol, clamp(0.18 + fres * 0.78, 0.0, 1.0));

    vec3 H = normalize(V + u_sunDir);
    float spec = pow(max(0.0, dot(n, H)), u_quality >= 2.0 ? 120.0 : 50.0);
    col += u_sunCol * spec * (0.65 + 0.55 * u_day);

    float fogF = clamp((v_dist - u_fogNear) / max(1.0, u_fogFar - u_fogNear), 0.0, 1.0);
    fragColor = vec4(mix(col, u_fogCol, fogF), 0.84);
}
)";

    static constexpr const char* kSkyVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
uniform mat4 u_mvp;
out vec3 v_dir;
void main() {
    v_dir = normalize(a_pos);
    vec4 cp = u_mvp * vec4(a_pos, 1.0);
    gl_Position = vec4(cp.xy, cp.w * 0.9999, cp.w);
}
)";

    static constexpr const char* kSkyFS = R"(#version 300 es
precision highp float;
in vec3 v_dir;
uniform vec3 u_hor;
uniform vec3 u_mid;
uniform vec3 u_zen;
uniform vec3 u_sunDir;
uniform vec3 u_moonDir;
uniform float u_sunset;
uniform float u_night;
uniform float u_glowK;
uniform float u_cloudCov;
out vec4 fragColor;

void main() {
    vec3 d = normalize(v_dir);
    float y = clamp(d.y, 0.0, 1.0);
    vec3 col = mix(u_hor, u_mid, smoothstep(0.0, 0.32, y));
    col = mix(col, u_zen, smoothstep(0.25, 0.85, y));

    float sunDot = max(0.0, dot(d, normalize(u_sunDir)));
    float halo = pow(sunDot, 5.0) * (0.25 + 0.65 * u_sunset) * (1.0 - 0.7 * u_cloudCov);
    col += vec3(1.0, 0.55, 0.25) * halo * u_glowK;

    if (u_sunDir.y > -0.15) {
        float sunVis = (1.0 - 0.85 * u_cloudCov) * smoothstep(-0.12, 0.12, d.y);
        float disc = smoothstep(0.9965, 0.9988, sunDot);
        col = mix(col, vec3(1.0, 0.96, 0.82), disc * sunVis);
        col += vec3(1.0, 0.78, 0.45) * pow(sunDot, 36.0) * 0.45 * sunVis;
    }

    if (u_night > 0.05 && u_moonDir.y > -0.1) {
        float mDot = max(0.0, dot(d, normalize(u_moonDir)));
        float mVis = (1.0 - 0.8 * u_cloudCov) * u_night;
        float mDisc = smoothstep(0.9978, 0.9992, mDot);
        col = mix(col, vec3(0.84, 0.90, 1.0), mDisc * mVis);
        col += vec3(0.45, 0.58, 0.85) * pow(mDot, 28.0) * 0.25 * mVis;
    }
    fragColor = vec4(col, 1.0);
}
)";

    static constexpr const char* kFlameVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=2) in vec2 a_uv;
uniform mat4 u_vp;
uniform vec3 u_origin;
uniform vec3 u_camRight;
uniform float u_width;
uniform float u_height;
uniform float u_seed;
uniform float u_time;
out vec2 v_uv;
void main() {
    float s = clamp(a_uv.y, 0.0, 1.0);
    float taper = mix(1.0, 0.22, s);
    float sw = sin(u_time * 2.7 + u_seed + s * 3.1) * 0.16 + sin(u_time * 5.1 + u_seed * 1.7 + s * 5.3) * 0.09;
    vec3 wp = u_origin + u_camRight * ((a_pos.x * taper + sw * s * s) * u_width)
                       + vec3(0.0, s * u_height * (1.0 + 0.06 * sin(u_time * 9.0 + u_seed)), 0.0);
    v_uv = a_uv;
    gl_Position = u_vp * vec4(wp, 1.0);
}
)";

    static constexpr const char* kFlameFS = R"(#version 300 es
precision highp float;
in vec2 v_uv;
uniform float u_seed;
uniform float u_time;
uniform float u_intensity;
out vec4 fragColor;
float hsh(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float n2(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hsh(i), hsh(i + vec2(1, 0)), f.x), mix(hsh(i + vec2(0, 1)), hsh(i + vec2(1, 1)), f.x), f.y);
}
void main() {
    float y = clamp(v_uv.y, 0.0, 1.0);
    float t = u_time * 1.6 + u_seed;
    float fn = n2(vec2(v_uv.x * 3.5 + u_seed, y * 4.5 - t * 2.2));
    float d = abs(v_uv.x - 0.5) * 2.0 / mix(0.95, 0.18, pow(y, 0.72));
    float body = smoothstep(1.0, 0.15, d + (fn - 0.5) * 0.42) * smoothstep(0.0, 0.12, y) * smoothstep(1.0, 0.45, y);
    float al = clamp(body * u_intensity * (0.85 + 0.25 * sin(u_time * 13.0 + u_seed)), 0.0, 1.0);
    if (al < 0.02) discard;
    vec3 col = mix(vec3(0.95, 0.28, 0.05), vec3(1.0, 0.72, 0.15), smoothstep(0.15, 0.65, y));
    col = mix(col, vec3(1.0, 0.97, 0.78), smoothstep(0.05, 0.45, 1.0 - d) * (1.0 - y * 0.6));
    fragColor = vec4(col, al * 0.9);
}
)";

    static constexpr const char* kWakeVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=2) in vec2 a_uv;
layout(location=3) in vec4 a_col;
uniform mat4 u_vp;
out vec2 v_uv;
out vec4 v_col;
out vec3 v_wp;
void main() {
    v_uv = a_uv; v_col = a_col; v_wp = a_pos;
    gl_Position = u_vp * vec4(a_pos, 1.0);
}
)";

    static constexpr const char* kWakeFS = R"(#version 300 es
precision highp float;
in vec2 v_uv;
in vec4 v_col;
in vec3 v_wp;
uniform float u_time;
uniform float u_day;
out vec4 fragColor;
float hsh(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float n2(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hsh(i), hsh(i + vec2(1, 0)), f.x), mix(hsh(i + vec2(0, 1)), hsh(i + vec2(1, 1)), f.x), f.y);
}
void main() {
    float al = v_col.a;
    if (al < 0.01) discard;
    float edge = 1.0 - abs(v_uv.x * 2.0 - 1.0);
    float nz = n2(v_wp.xz * 1.7 + vec2(u_time * 0.15, -u_time * 0.1)) * 0.7
             + n2(v_wp.xz * 4.5 - vec2(u_time * 0.3, 0.0)) * 0.3;
    float k = smoothstep(0.28, 0.78, nz + edge * 0.35);
    vec3 col = vec3(0.84, 0.92, 0.97) * (0.35 + 0.65 * u_day);
    fragColor = vec4(col, clamp(al * k * edge, 0.0, 0.72));
}
)";

    static constexpr const char* kUnlitVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=2) in vec2 a_uv;
layout(location=3) in vec4 a_col;
uniform mat4 u_mvp;
out vec2 v_uv;
out vec4 v_col;
void main() {
    v_uv = a_uv; v_col = a_col;
    gl_Position = u_mvp * vec4(a_pos, 1.0);
}
)";

    static constexpr const char* kUnlitFS = R"(#version 300 es
precision highp float;
in vec2 v_uv;
in vec4 v_col;
uniform sampler2D u_tex;
uniform vec4 u_tint;
out vec4 fragColor;
void main() {
    vec4 c = texture(u_tex, v_uv) * v_col * u_tint;
    if (c.a < 0.02) discard;
    fragColor = c;
}
)";

    static constexpr const char* kUIVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec2 a_pos;
layout(location=1) in vec2 a_uv;
uniform vec4 u_rect;  // x, y, w, h in NDC [-1..1] or screen pixels converted via u_screen
uniform vec2 u_screen;
uniform vec4 u_uvRect;
out vec2 v_uv;
void main() {
    vec2 px = u_rect.xy + a_pos * u_rect.zw;
    // Screen pixel top-left (0,0) -> bottom-right (W,H) to NDC (-1,1) -> (1,-1)
    vec2 ndc = vec2((px.x / u_screen.x) * 2.0 - 1.0, 1.0 - (px.y / u_screen.y) * 2.0);
    v_uv = mix(u_uvRect.xy, u_uvRect.zw, a_uv);
    gl_Position = vec4(ndc, 0.0, 1.0);
}
)";

    static constexpr const char* kUIFS = R"(#version 300 es
precision highp float;
in vec2 v_uv;
uniform sampler2D u_tex;
uniform vec4 u_color;
out vec4 fragColor;
void main() {
    vec4 c = texture(u_tex, v_uv) * u_color;
    if (c.a < 0.005) discard;
    fragColor = c;
}
)";
};

} // namespace rimba
