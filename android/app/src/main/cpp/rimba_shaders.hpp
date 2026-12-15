#pragma once
#include "rimba_math.hpp"
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#ifndef GL_TEXTURE_EXTERNAL_OES
#define GL_TEXTURE_EXTERNAL_OES 0x8D65
#endif
#include <android/log.h>
#include <cstring>
#include <string>
#include <vector>

namespace rimba {

struct GLShader {
    GLuint prog = 0;

    struct UniformSlot {
        const char* literal = nullptr;
        std::string name;
        GLint loc = -1;
    };
    mutable std::vector<UniformSlot> uCache;

    void Destroy() {
        uCache.clear();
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
        uCache.reserve(48);
        return prog != 0;
    }

    GLint Loc(const char* name) const {
        if (!prog || !name) return -1;
        for (const auto& s : uCache) {
            if (s.literal == name) return s.loc;
        }
        for (const auto& s : uCache) {
            if (s.name == name) return s.loc;
        }
        GLint loc = glGetUniformLocation(prog, name);
        uCache.push_back({name, name, loc});
        return loc;
    }
    void SetM4(const char* n, const Mat4& m) const { GLint l = Loc(n); if (l >= 0) glUniformMatrix4fv(l, 1, GL_FALSE, m.m); }
    void SetM4Array(const char* n, const Mat4* m, int count) const { GLint l = Loc(n); if (l >= 0 && count > 0) glUniformMatrix4fv(l, count, GL_FALSE, m[0].m); }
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
    GLShader terrain, object, skinnedObj, foliage, water, sky, overcast, flame, wake, splashDrop, skillVfx, unlit, shadow, skinnedShadow, ui, videoOES;

    bool CompileCoreShaders() {
        bool ok = ui.Compile(kUIVS, kUIFS, "UI");
        if (!videoOES.Compile(kVideoOESVS, kVideoOESFS, "VideoOES3")) {
            videoOES.Compile(kVideoOESVS100, kVideoOESFS100, "VideoOES2");
        }
        return ok;
    }

    bool CompileWorldShaders() {
        bool ok = true;
        ok &= shadow.Compile(kShadowVS, kShadowFS, "Shadow");
        ok &= skinnedShadow.Compile(kSkinnedShadowVS, kShadowFS, "SkinnedShadow");
        ok &= terrain.Compile(kTerrainVS, kTerrainFS, "Terrain");
        ok &= object.Compile(kObjectVS, kObjectFS, "Object");
        ok &= skinnedObj.Compile(kSkinnedObjVS, kSkinnedObjFS, "SkinnedObj");
        ok &= foliage.Compile(kFoliageVS, kFoliageFS, "Foliage");
        ok &= water.Compile(kWaterVS, kWaterFS, "Water");
        ok &= sky.Compile(kSkyVS, kSkyFS, "Sky");
        ok &= overcast.Compile(kOvercastVS, kOvercastFS, "Overcast");
        ok &= flame.Compile(kFlameVS, kFlameFS, "Flame");
        ok &= wake.Compile(kWakeVS, kWakeFS, "Wake");
        ok &= splashDrop.Compile(kSplashDropVS, kSplashDropFS, "SplashDrop");
        ok &= skillVfx.Compile(kSkillVfxVS, kSkillVfxFS, "SkillVfx");
        ok &= unlit.Compile(kUnlitVS, kUnlitFS, "Unlit");
        return ok;
    }

    bool CompileAll() {
        return CompileCoreShaders() && CompileWorldShaders();
    }

    void DestroyAll() {
        shadow.Destroy(); skinnedShadow.Destroy(); terrain.Destroy(); object.Destroy(); skinnedObj.Destroy(); foliage.Destroy();
        water.Destroy(); sky.Destroy(); overcast.Destroy(); flame.Destroy();
        wake.Destroy(); splashDrop.Destroy(); skillVfx.Destroy(); unlit.Destroy(); ui.Destroy(); videoOES.Destroy();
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

    static constexpr const char* kSkinnedShadowVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=4) in vec4 a_joints;
layout(location=5) in vec4 a_weights;
uniform mat4 u_mvp;
uniform mat4 u_bones[46];
void main() {
    ivec4 j = clamp(ivec4(a_joints + 0.5), ivec4(0), ivec4(45));
    mat4 sk = u_bones[j.x] * a_weights.x
            + u_bones[j.y] * a_weights.y
            + u_bones[j.z] * a_weights.z
            + u_bones[j.w] * a_weights.w;
    gl_Position = u_mvp * (sk * vec4(a_pos, 1.0));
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
layout(location=4) in vec3 a_wt;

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
uniform float u_shSize;
uniform float u_aces;
uniform float u_reflClip;
uniform float u_time;
uniform float u_day;
uniform float u_wetDark;
uniform vec3 u_sunDir;
uniform vec3 u_sunCol;
uniform vec3 u_ambCol;
uniform vec3 u_hemiSky;
uniform vec3 u_hemiGnd;
uniform vec3 u_fogCol;
uniform float u_fogNear;
uniform float u_fogFar;
uniform vec4 u_pts[12];
uniform vec3 u_ptCols[12];

out vec4 fragColor;

vec3 ToneACES(vec3 x) {
    x *= 1.08;
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

float SampleShadow(vec3 sc, vec3 nrm) {
    if (u_useShadow < 0.5 || sc.x < 0.0 || sc.x > 1.0 || sc.y < 0.0 || sc.y > 1.0 || sc.z > 1.0) return 1.0;
    float bias = max(0.00045, 0.0016 * (1.0 - max(0.0, dot(nrm, u_sunDir))));
    float ts = 1.0 / max(512.0, u_shSize);
    float sum = 0.0;
    for (int ox = -1; ox <= 0; ++ox) for (int oy = -1; oy <= 0; ++oy) {
        float d = texture(u_shadowMap, sc.xy + vec2(float(ox) + 0.5, float(oy) + 0.5) * ts).r;
        sum += (sc.z - bias <= d) ? 1.0 : 0.24;
    }
    return sum * 0.25;
}

void main() {
    if (u_reflClip > 0.5 && v_wp.y < -0.37) discard;
    vec3 n = normalize(v_nrm);
    vec3 baseCol = v_col.rgb * u_wetDark;

    if (u_useTex > 0.5) {
        vec2 wp = v_wp.xz;
        vec3 tGr = texture(u_grass, wp * 0.28).rgb;
        vec3 tRk = texture(u_rock, wp * 0.16).rgb;
        vec3 tSd = texture(u_sand, wp * 0.34).rgb;
        vec3 tSn = texture(u_snow, wp * 0.22).rgb;
        float kMc = (texture(u_macro, wp * 0.031).r + texture(u_macro, wp * 0.097 + vec2(0.4)).r) * 0.5;

        float slope = clamp((0.80 - n.y) * 3.8, 0.0, 1.0);
        float wSum = max(0.001, v_wt.x + v_wt.y + v_wt.z);
        vec3 splatCol = (tGr * 1.45 * v_wt.x + tSd * 1.10 * v_wt.y + tSn * 1.02 * v_wt.z) / wSum;
        splatCol = mix(splatCol, tRk * 1.35, slope);
        baseCol *= splatCol * (0.64 + 0.72 * kMc);

        if (v_wp.y < -0.28) {
            float inW = 1.0 - smoothstep(-0.42, -0.28, v_wp.y);
            float ud = clamp((-0.35 - v_wp.y) / 2.6, 0.0, 1.0);
            float ca = texture(u_water, wp * 0.16 + vec2(u_time * 0.02, u_time * 0.015)).r
                     * texture(u_water, wp * 0.13 - vec2(u_time * 0.017, u_time * 0.02)).r;
            float wet = (1.0 - smoothstep(0.05, 0.6, v_wp.y)) * (1.0 - inW);
            baseCol *= 1.0 - 0.28 * wet;
            vec3 uw = baseCol * vec3(0.55, 0.80, 0.90) + vec3(0.0, 0.04, 0.08);
            uw += vec3(0.50, 0.75, 0.85) * ca * 2.2 * (1.0 - ud) * u_day;
            uw = mix(uw, vec3(0.02, 0.12, 0.22) * (0.3 + 0.7 * u_day), pow(ud, 0.8) * 0.85);
            baseCol = mix(baseCol, uw, inW);
        } else {
            float wetShore = (1.0 - smoothstep(-0.28, 0.45, v_wp.y));
            baseCol *= 1.0 - 0.24 * wetShore;
        }
        float fb = smoothstep(-0.80, -0.40, v_wp.y) * (1.0 - smoothstep(-0.33, -0.12, v_wp.y));
        if (fb > 0.01) {
            float fn = texture(u_water, wp * 0.5 + vec2(u_time * 0.05, 0.0)).r + 0.25 * sin(u_time * 1.3 + wp.x * 0.8 + wp.y * 0.6);
            baseCol = mix(baseCol, vec3(0.4 + 0.55 * u_day), fb * smoothstep(0.15, 0.5, fn) * 0.75);
        }
    }

    float sh = SampleShadow(v_shCoord, n);
    float ndl = max(0.0, dot(n, u_sunDir));
    vec3 hemi = mix(u_hemiGnd, u_hemiSky, clamp(n.y * 0.5 + 0.5, 0.0, 1.0));
    vec3 lit = baseCol * (u_ambCol * 0.72 + hemi * 0.45 + u_sunCol * ndl * sh * 1.15);

    vec3 ptSum = vec3(0.0);
    for (int i = 0; i < 12; ++i) {
        if (u_pts[i].w > 0.01) {
            vec3 toL = u_pts[i].xyz - v_wp;
            float d2 = dot(toL, toL) + 0.70;
            if (d2 < 324.0) {
                float d = sqrt(d2);
                ptSum += u_ptCols[i] * max(0.18, dot(n, toL / d)) * (u_pts[i].w / (1.0 + 0.09 * d + 0.048 * d2));
            }
        }
    }
    float pPeak = max(ptSum.r, max(ptSum.g, ptSum.b));
    if (pPeak > 0.45) ptSum *= 1.0 / (1.0 + (pPeak - 0.45) * 0.78);
    lit += baseCol * ptSum;

    vec3 softLow = lit / (vec3(1.0) + max(lit - 0.75, vec3(0.0)) * 0.85);
    vec3 outCol = (u_aces > 0.5) ? ToneACES(lit) : softLow;
    float fogF = smoothstep(u_fogNear, max(u_fogNear + 1.0, u_fogFar), v_dist);
    vec3 fogC = (u_aces > 0.5) ? ToneACES(u_fogCol) : u_fogCol;
    fragColor = vec4(mix(outCol, fogC, fogF), 1.0);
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
uniform float u_shSize;
uniform float u_aces;
uniform float u_reflClip;
uniform vec4 u_tint;
uniform vec3 u_emissive;
uniform vec3 u_sunDir;
uniform vec3 u_sunCol;
uniform vec3 u_ambCol;
uniform vec3 u_hemiSky;
uniform vec3 u_hemiGnd;
uniform vec3 u_fogCol;
uniform float u_fogNear;
uniform float u_fogFar;
uniform vec4 u_pts[12];
uniform vec3 u_ptCols[12];

out vec4 fragColor;

vec3 ToneACES(vec3 x) {
    x *= 1.08;
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

float SampleShadow(vec3 sc, vec3 nrm) {
    if (u_useShadow < 0.5 || sc.x < 0.0 || sc.x > 1.0 || sc.y < 0.0 || sc.y > 1.0 || sc.z > 1.0) return 1.0;
    float bias = max(0.00045, 0.0016 * (1.0 - max(0.0, dot(nrm, u_sunDir))));
    float ts = 1.0 / max(512.0, u_shSize);
    float sum = 0.0;
    for (int ox = -1; ox <= 0; ++ox) for (int oy = -1; oy <= 0; ++oy) {
        float d = texture(u_shadowMap, sc.xy + vec2(float(ox) + 0.5, float(oy) + 0.5) * ts).r;
        sum += (sc.z - bias <= d) ? 1.0 : 0.26;
    }
    return sum * 0.25;
}

void main() {
    if (u_reflClip > 0.5 && v_wp.y < -0.37) discard;
    vec3 n = normalize(v_nrm);
    vec4 base = v_col * u_tint;
    if (u_hasTex > 0.5) base *= texture(u_tex, v_uv);

    float sh = SampleShadow(v_shCoord, n);
    float ndl = max(0.0, dot(n, u_sunDir));
    vec3 hemi = mix(u_hemiGnd, u_hemiSky, clamp(n.y * 0.5 + 0.5, 0.0, 1.0));
    vec3 lit = base.rgb * (u_ambCol * 0.72 + hemi * 0.42 + u_sunCol * ndl * sh * 1.15) + u_emissive;

    vec3 ptSum = vec3(0.0);
    for (int i = 0; i < 12; ++i) {
        if (u_pts[i].w > 0.01) {
            vec3 toL = u_pts[i].xyz - v_wp;
            float d2 = dot(toL, toL) + 0.70;
            if (d2 < 324.0) {
                float d = sqrt(d2);
                ptSum += u_ptCols[i] * max(0.18, dot(n, toL / d)) * (u_pts[i].w / (1.0 + 0.09 * d + 0.048 * d2));
            }
        }
    }
    float pPeak = max(ptSum.r, max(ptSum.g, ptSum.b));
    if (pPeak > 0.45) ptSum *= 1.0 / (1.0 + (pPeak - 0.45) * 0.78);
    lit += base.rgb * ptSum;

    vec3 softLow = lit / (vec3(1.0) + max(lit - 0.75, vec3(0.0)) * 0.85);
    vec3 outCol = (u_aces > 0.5) ? ToneACES(lit) : softLow;
    float fogF = smoothstep(u_fogNear, max(u_fogNear + 1.0, u_fogFar), v_dist);
    vec3 fogC = (u_aces > 0.5) ? ToneACES(u_fogCol) : u_fogCol;
    fragColor = vec4(mix(outCol, fogC, fogF), base.a);
}
)";

    static constexpr const char* kSkinnedObjVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=1) in vec3 a_nrm;
layout(location=2) in vec2 a_uv;
layout(location=3) in vec4 a_col;
layout(location=4) in vec4 a_joints;
layout(location=5) in vec4 a_weights;

uniform mat4 u_model;
uniform mat4 u_vp;
uniform mat4 u_lightVP;
uniform vec3 u_camPos;
uniform mat4 u_bones[46];

out vec3 v_wp;
out vec3 v_nrm;
out vec2 v_uv;
out vec4 v_col;
out vec3 v_shCoord;
out float v_dist;

void main() {
    ivec4 j = clamp(ivec4(a_joints + 0.5), ivec4(0), ivec4(45));
    mat4 sk = u_bones[j.x] * a_weights.x
            + u_bones[j.y] * a_weights.y
            + u_bones[j.z] * a_weights.z
            + u_bones[j.w] * a_weights.w;
    vec4 lp = sk * vec4(a_pos, 1.0);
    vec3 ln = mat3(sk) * a_nrm;
    vec4 wp = u_model * lp;
    v_wp = wp.xyz;
    v_nrm = normalize(mat3(u_model) * ln);
    v_uv = a_uv;
    v_col = a_col;
    vec4 sc = u_lightVP * wp;
    v_shCoord = sc.xyz / max(0.0001, sc.w) * 0.5 + 0.5;
    v_dist = length(wp.xyz - u_camPos);
    gl_Position = u_vp * wp;
}
)";

    static constexpr const char* kSkinnedObjFS = R"(#version 300 es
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
uniform float u_alphaCut;
uniform float u_useShadow;
uniform float u_shSize;
uniform float u_aces;
uniform float u_reflClip;
uniform vec4 u_tint;
uniform vec3 u_emissive;
uniform vec3 u_sunDir;
uniform vec3 u_sunCol;
uniform vec3 u_ambCol;
uniform vec3 u_hemiSky;
uniform vec3 u_hemiGnd;
uniform vec3 u_fogCol;
uniform float u_fogNear;
uniform float u_fogFar;
uniform vec4 u_pts[12];
uniform vec3 u_ptCols[12];

out vec4 fragColor;

vec3 ToneACES(vec3 x) {
    x *= 1.08;
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

float SampleShadow(vec3 sc, vec3 nrm) {
    if (u_useShadow < 0.5 || sc.x < 0.0 || sc.x > 1.0 || sc.y < 0.0 || sc.y > 1.0 || sc.z > 1.0) return 1.0;
    float bias = max(0.00045, 0.0016 * (1.0 - max(0.0, dot(nrm, u_sunDir))));
    float ts = 1.0 / max(512.0, u_shSize);
    float sum = 0.0;
    for (int ox = -1; ox <= 0; ++ox) for (int oy = -1; oy <= 0; ++oy) {
        float d = texture(u_shadowMap, sc.xy + vec2(float(ox) + 0.5, float(oy) + 0.5) * ts).r;
        sum += (sc.z - bias <= d) ? 1.0 : 0.26;
    }
    return sum * 0.25;
}

void main() {
    if (u_reflClip > 0.5 && v_wp.y < -0.37) discard;
    vec3 n = normalize(v_nrm);
    if (!gl_FrontFacing) n = -n;
    vec4 base = v_col * u_tint;
    if (u_hasTex > 0.5) base *= texture(u_tex, v_uv);
    if (u_alphaCut > 0.01 && base.a < u_alphaCut) discard;

    float sh = SampleShadow(v_shCoord, n);
    float ndl = max(0.0, dot(n, u_sunDir));
    vec3 hemi = mix(u_hemiGnd, u_hemiSky, clamp(n.y * 0.5 + 0.5, 0.0, 1.0));
    vec3 lit = base.rgb * (u_ambCol * 0.72 + hemi * 0.42 + u_sunCol * ndl * sh * 1.15) + u_emissive;

    vec3 ptSum = vec3(0.0);
    for (int i = 0; i < 12; ++i) {
        if (u_pts[i].w > 0.01) {
            vec3 toL = u_pts[i].xyz - v_wp;
            float d2 = dot(toL, toL) + 0.70;
            if (d2 < 324.0) {
                float d = sqrt(d2);
                ptSum += u_ptCols[i] * max(0.18, dot(n, toL / d)) * (u_pts[i].w / (1.0 + 0.09 * d + 0.048 * d2));
            }
        }
    }
    float pPeak = max(ptSum.r, max(ptSum.g, ptSum.b));
    if (pPeak > 0.45) ptSum *= 1.0 / (1.0 + (pPeak - 0.45) * 0.78);
    lit += base.rgb * ptSum;

    vec3 softLow = lit / (vec3(1.0) + max(lit - 0.75, vec3(0.0)) * 0.85);
    vec3 outCol = (u_aces > 0.5) ? ToneACES(lit) : softLow;
    float fogF = smoothstep(u_fogNear, max(u_fogNear + 1.0, u_fogFar), v_dist);
    vec3 fogC = (u_aces > 0.5) ? ToneACES(u_fogCol) : u_fogCol;
    fragColor = vec4(mix(outCol, fogC, fogF), 1.0);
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
uniform mat4 u_lightVP;
uniform vec3 u_camPos;
uniform float u_windAmp;
uniform float u_windTime;
uniform float u_swayHeight;

out vec3 v_wp;
out vec3 v_nrm;
out vec2 v_uv;
out vec4 v_col;
out vec3 v_shCoord;
out float v_shimmer;
out float v_dist;

void main() {
    vec3 lp = a_pos;
    float sh = 0.0;
    if (u_windAmp > 0.001) {
        vec3 baseW = vec3(u_model[3][0], u_model[3][1], u_model[3][2]);
        float wph = dot(baseW.xz, vec2(0.23, 0.19));
        float fp = dot(lp, vec3(2.7, 3.1, 2.3)) + wph * 3.0;
        float gu = 0.5 + 0.5 * sin(u_windTime * 0.31 + wph * 0.7) * sin(u_windTime * 0.17 + wph * 0.4 + 1.3);
        float hf = clamp(lp.y / max(0.5, u_swayHeight), 0.0, 1.0); hf *= hf;
        float sw = sin(u_windTime * 1.05 + wph) * 0.6 + sin(u_windTime * 1.73 + wph * 1.9 + lp.y * 0.12) * 0.4;
        lp.xz += vec2(0.87, 0.49) * sw * u_windAmp * (0.35 + 0.9 * gu) * (0.06 + 0.22 * hf) * 1.1;
        vec3 fl = vec3(sin(u_windTime * 5.3 + fp), sin(u_windTime * 4.1 + fp * 1.7) * 0.5, cos(u_windTime * 6.1 + fp * 0.9));
        lp += fl * u_windAmp * (0.02 + 0.09 * gu) * (0.4 + 0.6 * hf + 0.18);
        sh = u_windAmp * (fl.x + fl.z) * 0.5 * (0.04 + 0.07 * gu);
    }
    vec4 wp = u_model * vec4(lp, 1.0);
    v_wp = wp.xyz;
    v_nrm = mat3(u_model) * a_nrm;
    v_uv = a_uv;
    v_col = a_col;
    vec4 ls = u_lightVP * wp;
    v_shCoord = ls.xyz / max(ls.w, 0.0001) * 0.5 + 0.5;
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
in vec3 v_shCoord;
in float v_shimmer;
in float v_dist;

uniform sampler2D u_tex;
uniform sampler2D u_shadowMap;
uniform float u_hasTex;
uniform float u_useShadow;
uniform float u_shSize;
uniform float u_aces;
uniform float u_reflClip;
uniform vec3 u_sunDir;
uniform vec3 u_sunCol;
uniform vec3 u_ambCol;
uniform vec3 u_hemiSky;
uniform vec3 u_hemiGnd;
uniform vec3 u_fogCol;
uniform float u_fogNear;
uniform float u_fogFar;
uniform vec4 u_pts[12];
uniform vec3 u_ptCols[12];

out vec4 fragColor;

vec3 ToneACES(vec3 x) {
    x *= 1.08;
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

float SampleFoliageShadow(vec3 sc) {
    if (u_useShadow < 0.5 || sc.x < 0.0 || sc.x > 1.0 || sc.y < 0.0 || sc.y > 1.0 || sc.z > 1.0) return 1.0;
    float d = texture(u_shadowMap, sc.xy).r;
    return (sc.z - 0.0012 <= d) ? 1.0 : 0.42;
}

void main() {
    if (u_reflClip > 0.5 && v_wp.y < -0.37) discard;
    vec4 base = v_col;
    if (u_hasTex > 0.5) base *= texture(u_tex, v_uv);
    if (base.a < 0.34) discard;

    vec3 n = normalize(v_nrm);
    float ndl = max(0.0, dot(n, u_sunDir) * 0.65 + 0.35);
    float fsh = SampleFoliageShadow(v_shCoord);
    vec3 hemi = mix(u_hemiGnd, u_hemiSky, clamp(n.y * 0.5 + 0.5, 0.0, 1.0));
    vec3 lit = base.rgb * (u_ambCol * 0.72 + hemi * 0.45 + u_sunCol * ndl * fsh * 1.15) * (1.0 + v_shimmer);

    vec3 ptSum = vec3(0.0);
    for (int i = 0; i < 12; ++i) {
        if (u_pts[i].w > 0.01) {
            vec3 toL = u_pts[i].xyz - v_wp;
            float d2 = dot(toL, toL) + 0.70;
            if (d2 < 324.0) {
                float d = sqrt(d2);
                float leafLit = max(0.30, dot(n, toL / d) * 0.55 + 0.45);
                ptSum += u_ptCols[i] * leafLit * (u_pts[i].w / (1.0 + 0.09 * d + 0.048 * d2));
            }
        }
    }
    float pPeak = max(ptSum.r, max(ptSum.g, ptSum.b));
    if (pPeak > 0.45) ptSum *= 1.0 / (1.0 + (pPeak - 0.45) * 0.78);
    lit += base.rgb * ptSum;

    vec3 softLow = lit / (vec3(1.0) + max(lit - 0.75, vec3(0.0)) * 0.85);
    vec3 outCol = (u_aces > 0.5) ? ToneACES(lit) : softLow;
    float fogF = smoothstep(u_fogNear, max(u_fogNear + 1.0, u_fogFar), v_dist);
    vec3 fogC = (u_aces > 0.5) ? ToneACES(u_fogCol) : u_fogCol;
    fragColor = vec4(mix(outCol, fogC, fogF), 1.0);
}
)";

    // Water Vertex Shader with coastal depth-attenuated Gerstner waves matching WGL (script.js:310,316)
    static constexpr const char* kWaterVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;

uniform sampler2D u_depTex;
uniform vec3 u_depRect; // cx, cz, size
uniform mat4 u_model;
uniform mat4 u_vp;
uniform mat4 u_lightVP;
uniform float u_time;
uniform float u_storm;
uniform vec3 u_camPos;

out vec3 v_wp;
out vec3 v_grad; // gx, gz, crestH
out vec3 v_shCoord;
out vec2 v_shore; // x = shoreK (1=shore, 0=deep), y = depthN (0..1)
out float v_dist;

void WvS(vec2 p, inout vec3 r, inout vec2 off) {
    float p1 = 0.21 * dot(vec2( 0.86,  0.51), p) - 1.38 * u_time; float c1 = cos(p1);
    r.x += 0.46 * sin(p1); r.yz += 0.46 * 0.21 * c1 * vec2( 0.86,  0.51); off += 0.55 * 0.46 * c1 * vec2( 0.86,  0.51);

    float p2 = 0.35 * dot(vec2(-0.48,  0.88), p) - 1.78 * u_time; float c2 = cos(p2);
    r.x += 0.28 * sin(p2); r.yz += 0.28 * 0.35 * c2 * vec2(-0.48,  0.88); off += 0.55 * 0.28 * c2 * vec2(-0.48,  0.88);

    float p3 = 0.57 * dot(vec2( 0.94, -0.34), p) - 2.26 * u_time; float c3 = cos(p3);
    r.x += 0.16 * sin(p3); r.yz += 0.16 * 0.57 * c3 * vec2( 0.94, -0.34); off += 0.55 * 0.16 * c3 * vec2( 0.94, -0.34);

    float p4 = 0.84 * dot(vec2(-0.66, -0.75), p) - 2.74 * u_time; float c4 = cos(p4);
    r.x += 0.10 * sin(p4); r.yz += 0.10 * 0.84 * c4 * vec2(-0.66, -0.75); off += 0.55 * 0.10 * c4 * vec2(-0.66, -0.75);
}

void main() {
    vec4 wp = u_model * vec4(a_pos, 1.0);
    vec3 dep = texture(u_depTex, (wp.xz - u_depRect.xy) / u_depRect.z + 0.5).rgb;
    float A = dep.r;
    float shoreK = dep.g;
    float depthN = dep.b;
    vec3 r = vec3(0.0);
    vec2 off = vec2(0.0);
    WvS(wp.xz, r, off);

    float swell = A * u_storm;
    float surfMask = smoothstep(0.02, 0.24, depthN) * (1.0 - smoothstep(0.28, 0.45, depthN));
    float swPhase = shoreK * 14.5 - u_time * (1.95 + 0.35 * u_storm) + sin(wp.x * 0.16 + wp.z * 0.13) * 0.7;
    float surfLift = sin(swPhase) * (0.045 + 0.065 * u_storm) * surfMask;

    wp.xz += off * swell * 0.65;
    wp.y  += r.x * swell + surfLift;
    v_wp = wp.xyz;
    v_grad = vec3(r.yz * swell, r.x * swell + surfLift * 1.4);
    v_shore = vec2(shoreK, depthN);
    vec4 sc = u_lightVP * wp;
    v_shCoord = sc.xyz / max(0.0001, sc.w) * 0.5 + 0.5;
    v_dist = length(wp.xyz - u_camPos);
    gl_Position = u_vp * wp;
}
)";

    // Remade Water Fragment Shader: calm->storm swells, breaking coastal surf, real PCF shadows on High/Ultra
    static constexpr const char* kWaterFS = R"(#version 300 es
precision highp float;
in vec3 v_wp;
in vec3 v_grad;
in vec3 v_shCoord;
in vec2 v_shore;
in float v_dist;

uniform sampler2D u_normalTex;
uniform sampler2D u_shadowMap;
uniform sampler2D u_reflTex;
uniform float u_time;
uniform float u_storm;
uniform float u_day;
uniform float u_quality;
uniform float u_aces;
uniform float u_useShadow;
uniform float u_useRefl;
uniform vec2 u_screen;
uniform float u_shSize;
uniform vec3 u_plPos;
uniform vec3 u_camPos;
uniform vec3 u_sunDir;
uniform vec3 u_sunCol;
uniform vec3 u_horCol;
uniform vec3 u_zenCol;
uniform vec3 u_fogCol;
uniform float u_fogNear;
uniform float u_fogFar;
uniform vec4 u_btPos[4];  // x, z, ry, active
uniform vec3 u_btPose[4]; // y, pitch, roll

out vec4 fragColor;

float bBm(float lz) {
    float u = (lz + 3.4) / 8.0;
    if (u < 0.0 || u > 1.0) return 0.0;
    float t = (u - 0.55) / 0.45;
    return u < 0.55 ? 1.3 * (0.82 + 0.18 * min(1.0, u / 0.12)) : 1.3 * pow(max(0.0, 1.0 - t * t), 0.55);
}
float bK(float u) {
    return (u < 0.15 ? 0.28 * (1.0 - u / 0.15) : 0.0) + (u > 0.5 ? 0.85 * pow(max((u - 0.5) / 0.5, 0.0), 2.2) : 0.0);
}
float bH(float u) {
    return 1.12 + (u > 0.55 ? 0.55 * pow(max((u - 0.55) / 0.45, 0.0), 2.0) : 0.0) + (u < 0.1 ? 0.04 : 0.0);
}
bool InHull(vec3 pw) {
    for (int i = 0; i < 4; ++i) {
        vec4 b = u_btPos[i];
        if (b.w < 0.5) continue;
        vec2 d = pw.xz - b.xy;
        float s = sin(b.z), c = cos(b.z);
        float lz = d.x * s + d.y * c, lx = d.x * c - d.y * s;
        float u = (lz + 3.4) / 8.0;
        if (u < 0.0 || u > 1.0) continue;
        vec3 q = u_btPose[i];
        float ly = pw.y - q.x + lz * sin(q.y) - lx * sin(q.z);
        float k = bK(u), h = bH(u);
        if (ly < k) continue;
        float t = clamp((ly - k) / max(0.01, h - k), 0.0, 1.0);
        if (abs(lx) < bBm(lz) * (0.2 + 0.8 * pow(t, 0.7)) * 0.96) return true;
    }
    return false;
}
float SampleWaterShadow(vec3 sc, vec2 rip) {
    if (u_useShadow < 0.5 || u_quality < 2.0) return 1.0;
    vec2 uv = sc.xy + rip * 0.011;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || sc.z > 0.999) return 1.0;
    float bias = 0.0022;
    float tx = 1.0 / max(256.0, u_shSize);
    float s = 0.0;
    s += (sc.z - bias <= texture(u_shadowMap, uv + vec2(-0.8 * tx, -0.8 * tx)).r) ? 1.0 : 0.0;
    s += (sc.z - bias <= texture(u_shadowMap, uv + vec2( 0.8 * tx, -0.8 * tx)).r) ? 1.0 : 0.0;
    s += (sc.z - bias <= texture(u_shadowMap, uv + vec2(-0.8 * tx,  0.8 * tx)).r) ? 1.0 : 0.0;
    s += (sc.z - bias <= texture(u_shadowMap, uv + vec2( 0.8 * tx,  0.8 * tx)).r) ? 1.0 : 0.0;
    float fade = 1.0 - smoothstep(42.0, 56.0, v_dist);
    return mix(1.0, s * 0.25, fade);
}
vec3 ToneACES(vec3 x) {
    x *= 1.08;
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
    if (InHull(v_wp)) discard;

    vec2 p = v_wp.xz;
    vec3 n;
    vec3 b = vec3(0.0), c = vec3(0.0);
    float ripMul = mix(0.28, 0.76, clamp(u_storm * 0.45, 0.0, 1.0));
    if (u_quality >= 1.0) {
        vec3 a = texture(u_normalTex, p * 0.045 + vec2(u_time * 0.015, u_time * 0.009)).xyz * 2.0 - 1.0;
        b = texture(u_normalTex, p * 0.11 - vec2(u_time * 0.018, -u_time * 0.014)).xyz * 2.0 - 1.0;
        c = texture(u_normalTex, p * 0.31 + vec2(u_time * 0.025, -u_time * 0.034)).xyz * 2.0 - 1.0;
        n = normalize(vec3((a.x + b.x * 0.7 + c.x * 0.45) * ripMul - v_grad.x, 1.0, (a.y + b.y * 0.7 + c.y * 0.45) * ripMul - v_grad.y));
    } else {
        n = normalize(vec3(-v_grad.x, 1.0, -v_grad.y));
    }

    vec3 V = normalize(u_camPos - v_wp);
    bool fromBelow = (u_camPos.y < -0.36);
    if (fromBelow) n = -n;
    float ndv = clamp(dot(n, V), 0.0, 1.0);
    float F = 0.02 + 0.98 * pow(1.0 - ndv, 5.0);
    vec3 R = reflect(-V, n);
    vec3 sky = mix(u_horCol, u_zenCol, pow(max(abs(R.y), 0.0), 0.6));
    float sd = max(dot(R, u_sunDir), 0.0);
    float sp = pow(sd, u_quality >= 2.0 ? 240.0 : 90.0) * 2.8 + pow(sd, 24.0) * 0.25;

    // Realistic character & world shadows on water (High & Ultra)
    float sh = fromBelow ? 1.0 : SampleWaterShadow(v_shCoord, n.xz);
    float dPl = length(v_wp.xz - u_plPos.xz);
    float hPl = max(0.0, u_plPos.y - v_wp.y);
    if (!fromBelow && u_quality >= 2.0 && hPl < 3.4) {
        float cSh = smoothstep(0.30, 1.35 + hPl * 0.22, dPl);
        sh *= mix(0.60, 1.0, cSh);
    }

    float depK = smoothstep(0.02, 0.55, v_shore.y);
    vec3 deep = vec3(0.015, 0.16, 0.30) * (0.24 + 0.76 * u_day);
    vec3 shal = vec3(0.11, 0.56, 0.60) * (0.20 + 0.80 * u_day);
    vec3 body = mix(shal, deep, clamp((1.0 - ndv) * 0.65 + depK * 0.55, 0.0, 1.0));
    body *= mix(0.38, 1.0, sh);

    // Mirror-like Planar Water Reflection (sky, clouds, islands, trees, boat & character!) on High & Ultra
    vec2 screenUV = gl_FragCoord.xy / max(vec2(1.0), u_screen);
    float calmMirror = 1.0 - clamp(u_storm * 0.36, 0.0, 0.80);
    float distScale = mix(0.007, 0.068, clamp(u_storm * 0.45, 0.0, 1.0));
    vec2 reflUV = clamp(screenUV + vec2(n.x * distScale, n.z * distScale * 0.65 + abs(n.x) * distScale * 0.22), vec2(0.005), vec2(0.995));
    vec3 mirrorCol = (u_useRefl > 0.5 && !fromBelow) ? texture(u_reflTex, reflUV).rgb : sky;
    vec3 reflEnv = mix(sky, mirrorCol, u_useRefl * 0.97);
    float mirrorF = (u_useRefl > 0.5) ? clamp(max(F * 1.15, calmMirror * 0.62 * (0.72 + 0.28 * (1.0 - ndv))), 0.14, 0.92) : F;
    vec3 skyLit = reflEnv * mix(0.76, 1.0, sh);

    vec3 col = fromBelow ? mix(vec3(0.20, 0.62, 0.80) * (0.3 + 0.7 * u_day), sky, 0.45 + 0.35 * ndv)
                         : (mix(body, skyLit, mirrorF) + u_sunCol * sp * mix(0.08, 1.0, sh));
    float baseAl = mix(0.32, 0.94, max(depK * 0.72, mirrorF));
    float al = fromBelow ? mix(0.32, 0.78, F) : clamp(baseAl + sp * 0.18 * sh, 0.0, 1.0);

    // Coastal breaking shore waves (ombak pesisir) + lace surf foam
    float sZone = smoothstep(0.003, 0.08, v_shore.y) * (1.0 - smoothstep(0.26, 0.54, v_shore.y));
    float curve = sin(p.x * 0.17 + p.y * 0.14) * 0.55 + b.x * 0.45;
    float surfWave = 0.5 + 0.5 * sin(v_shore.x * 16.5 - u_time * (2.0 + 0.35 * u_storm) + curve * 1.4);
    float crestLine = pow(surfWave, 5.0) * sZone * (0.65 + 0.35 * clamp(u_storm * 0.5, 0.0, 1.0));
    float edgeLace = (1.0 - smoothstep(0.004, 0.075, v_shore.y)) * smoothstep(0.001, 0.015, v_shore.y);
    float edgeFoam = edgeLace * (0.52 + 0.48 * surfWave) * smoothstep(-0.35, 0.55, c.x + b.x * 0.6);

    // Storm deep-sea crest whitecaps (calm when clear, rich foam in storms)
    float fm = smoothstep(0.40, 0.96, v_grad.z) * smoothstep(0.04, 0.60, abs(b.x + c.x * 0.5));
    float foamK = clamp(max(fm * 0.62, max(crestLine * 0.85, edgeFoam * 0.78)), 0.0, 0.95);
    vec3 foamCol = vec3(0.92, 0.97, 1.0) * (0.24 + 0.76 * u_day) * mix(0.55, 1.0, sh);
    col = mix(col, foamCol, foamK);
    al = clamp(max(al * smoothstep(0.001, 0.032, v_shore.y), foamK * 0.88), 0.0, 1.0);

    vec3 outCol = (u_aces > 0.5) ? ToneACES(col) : col;
    vec3 fogC = (u_aces > 0.5) ? ToneACES(u_fogCol) : u_fogCol;
    float fogF = smoothstep(u_fogNear, max(u_fogNear + 1.0, u_fogFar), v_dist);
    fragColor = vec4(mix(outCol, fogC, fogF), mix(al, 1.0, fogF));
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
uniform float u_aces;
out vec4 fragColor;

vec3 ToneACES(vec3 x) {
    x *= 1.05;
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
    vec3 d = normalize(v_dir);
    float h = clamp(d.y, 0.0, 1.0);
    vec3 col = mix(u_hor, u_mid, smoothstep(0.0, 0.22, h));
    col = mix(col, u_zen, smoothstep(0.18, 0.82, h));

    float sd = max(dot(d, normalize(u_sunDir)), 0.0);
    vec3 gc = mix(vec3(1.0, 0.88, 0.6), vec3(1.0, 0.42, 0.22), u_sunset);
    col += gc * (pow(sd, 5.0) * u_glowK * 0.55 * (1.0 - h * 0.5) + pow(sd, 48.0) * u_glowK * 0.7);
    float disc = smoothstep(0.9978, 0.9985, sd) * (1.0 - 0.85 * u_cloudCov);
    col = mix(col, mix(vec3(1.0, 0.97, 0.85), vec3(1.0, 0.5, 0.2), u_sunset) * 1.4, disc);

    if (u_night > 0.05 && u_moonDir.y > -0.1) {
        float md = max(dot(d, normalize(u_moonDir)), 0.0);
        col += vec3(0.45, 0.55, 0.9) * pow(md, 40.0) * u_night * 0.35;
        col = mix(col, vec3(0.93, 0.95, 1.0), smoothstep(0.9986, 0.9992, md) * u_night * (1.0 - 0.8 * u_cloudCov));
    }
    float bd = max(dot(normalize(vec3(d.x + 0.0001, 0.0, d.z)), normalize(vec3(-u_sunDir.x, 0.0, -u_sunDir.z))), 0.0);
    col = mix(col, vec3(0.7, 0.35, 0.6), pow(bd, 3.0) * u_sunset * 0.35 * (1.0 - smoothstep(0.0, 0.35, h)));
    fragColor = vec4((u_aces > 0.5) ? ToneACES(col) : col, 1.0);
}
)";

    static constexpr const char* kOvercastVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=2) in vec2 a_uv;
uniform mat4 u_mvp;
out vec3 v_dir;
out vec2 v_uv;
void main() {
    v_dir = a_pos;
    v_uv = a_uv;
    gl_Position = u_mvp * vec4(a_pos, 1.0);
}
)";

    static constexpr const char* kOvercastFS = R"(#version 300 es
precision highp float;
in vec3 v_dir;
in vec2 v_uv;
uniform sampler2D u_tex;
uniform float u_opacity;
uniform vec3 u_color;
uniform vec2 u_offset;
out vec4 fragColor;
void main() {
    float h = normalize(v_dir).y;
    float v = texture(u_tex, v_uv * vec2(6.0, 2.0) + u_offset).r;
    float a = u_opacity * smoothstep(0.0, 0.32, h) * (0.7 + 0.3 * v);
    if (a < 0.01) discard;
    fragColor = vec4(u_color * (0.78 + 0.3 * v), a);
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
uniform vec3 u_up;
out vec2 v_uv;
void main() {
    float s = clamp(a_uv.y, 0.0, 1.0);
    float taper = mix(1.0, 0.45, s);
    float sw = sin(u_time * 2.7 + u_seed + s * 3.1) * 0.16 + sin(u_time * 5.1 + u_seed * 1.7 + s * 5.3) * 0.09;
    vec3 upAx = (dot(u_up, u_up) > 0.01) ? normalize(u_up) : vec3(0.0, 1.0, 0.0);
    vec3 wp = u_origin + u_camRight * ((a_pos.x * taper + sw * s * s) * u_width)
                       + upAx * (s * u_height * (1.0 + 0.06 * sin(u_time * 9.0 + u_seed)));
    v_uv = a_uv;
    gl_Position = u_vp * vec4(wp, 1.0);
}
)";

    // Volumetric 2-octave FBM billowing flame + Emerald Weapon Blade Aura mode
    static constexpr const char* kFlameFS = R"(#version 300 es
precision highp float;
in vec2 v_uv;
uniform float u_seed;
uniform float u_time;
uniform float u_intensity;
uniform float u_style; // 0 = fire/flame, 1 = emerald green blade aura
out vec4 fragColor;
float hsh(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float n2(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hsh(i), hsh(i + vec2(1.0, 0.0)), f.x), mix(hsh(i + vec2(0.0, 1.0)), hsh(i + vec2(1.0, 1.0)), f.x), f.y);
}
float fb(vec2 p) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) { v += a * n2(p); p = p * 2.03 + vec2(1.7, 9.2); a *= 0.5; }
    return v;
}
void main() {
    float x = (v_uv.x - 0.5) * 2.0, y = v_uv.y, t = u_time * 1.6 + u_seed;
    float n1 = fb(vec2(x * 1.4 + u_seed, y * 2.2 - t * 1.4));
    float n2v = fb(vec2(x * 2.8 - u_seed, y * 3.4 - t * 2.3));
    float warp = (n1 - 0.5) * 0.9 * y;
    float w = (1.0 - pow(y, 1.15)) * (0.62 + 0.5 * n2v);
    float d = abs(x - warp) / max(w, 0.02);
    float body = smoothstep(1.0, 0.15, d);
    float tip = 1.0 - smoothstep(0.35 + 0.25 * n1, 1.0, y + (n2v - 0.5) * 0.45);
    float base = smoothstep(0.0, 0.1, y);
    float I = body * tip * base * (0.55 + 0.9 * n1);
    if (I < 0.02) discard;
    vec3 c;
    if (u_style > 0.5) {
        c = mix(vec3(0.03, 0.42, 0.12), vec3(0.14, 0.92, 0.36), smoothstep(0.0, 0.35, I));
        c = mix(c, vec3(0.45, 1.0, 0.68), smoothstep(0.3, 0.75, I));
        c = mix(c, vec3(0.84, 1.0, 0.92), smoothstep(0.75, 1.15, I) * (1.0 - y));
    } else {
        c = mix(vec3(0.75, 0.08, 0.0), vec3(1.0, 0.42, 0.05), smoothstep(0.0, 0.35, I));
        c = mix(c, vec3(1.0, 0.78, 0.25), smoothstep(0.3, 0.75, I));
        c = mix(c, vec3(1.0, 0.97, 0.75), smoothstep(0.75, 1.15, I) * (1.0 - y));
    }
    fragColor = vec4(c * u_intensity, clamp(I * 1.35, 0.0, 1.0));
}
)";

    static constexpr const char* kWakeVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=2) in vec2 a_uv;
layout(location=3) in vec4 a_col; // r=across, g=ageF, b=intensityK, a=stripType (0=stern,1=bow)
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
    return mix(mix(hsh(i), hsh(i + vec2(1.0, 0.0)), f.x), mix(hsh(i + vec2(0.0, 1.0)), hsh(i + vec2(1.0, 1.0)), f.x), f.y);
}
float fbm(vec2 p) { return n2(p) * 0.5 + n2(p * 2.1 + 7.3) * 0.3 + n2(p * 4.3 + 1.7) * 0.2; }
void main() {
    float across = abs(v_col.r * 2.0 - 1.0);
    float f = v_col.g, k = v_col.b, ty = v_col.a;
    if (k < 0.01) discard;
    float life = pow(1.0 - f, 1.35) * k;
    float edge = smoothstep(1.0, 0.45, across);
    float nz = fbm(v_wp.xz * 1.7 + vec2(u_time * 0.15, -u_time * 0.1));
    float nz2 = fbm(v_wp.xz * 5.0 - vec2(u_time * 0.3, 0.0));
    float thr = mix(0.28, 0.72, f);
    float foam = smoothstep(thr, thr + 0.16, nz * 0.8 + nz2 * 0.25 + (1.0 - across) * (ty > 0.5 ? 0.18 : 0.3));
    float core = ty > 0.5 ? (0.25 + 0.75 * smoothstep(1.0, 0.0, across)) : 1.0;
    float under = ty < 0.5 ? edge * life * 0.22 * (1.0 - f) : 0.0;
    float a = foam * edge * life * core * 0.95 + under;
    vec3 col = mix(vec3(0.45, 0.72, 0.82), vec3(1.0), foam) * (0.4 + 0.6 * u_day);
    fragColor = vec4(col, clamp(a, 0.0, 1.0));
}
)";

    // Glowing aqua-white water splash droplets matching spMat (script.js:737)
    static constexpr const char* kSplashDropVS = R"(#version 300 es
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

    static constexpr const char* kSplashDropFS = R"(#version 300 es
precision highp float;
in vec2 v_uv;
in vec4 v_col;
uniform float u_day;
uniform vec4 u_tint;
out vec4 fragColor;
void main() {
    float d = length(v_uv - 0.5);
    float k = smoothstep(0.5, 0.06, d);
    if (k < 0.01) discard;
    vec3 c = mix(vec3(0.96, 1.0, 1.0), vec3(0.38, 0.76, 1.0), smoothstep(0.0, 0.45, d));
    fragColor = vec4(c * (0.35 + 0.65 * u_day) * v_col.rgb, k * u_tint.a * v_col.a);
}
)";

    static constexpr const char* kSkillVfxVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=2) in vec2 a_uv;
layout(location=3) in vec4 a_col;
uniform mat4 u_mvp;
out vec2 v_uv;
out vec3 v_lp;
out vec4 v_col;
void main() {
    v_uv = a_uv;
    v_lp = a_pos;
    v_col = a_col;
    gl_Position = u_mvp * vec4(a_pos, 1.0);
}
)";

    // Genshin-style additive Elemental VFX shader (0=ring/magic circle, 1=crescent slash arc, 2=vortex cyclone, 3=orb/meteor, 4=pillar/shard glow)
    static constexpr const char* kSkillVfxFS = R"(#version 300 es
precision highp float;
in vec2 v_uv;
in vec3 v_lp;
in vec4 v_col;
uniform vec4 u_color;
uniform vec4 u_coreCol;
uniform float u_time;
uniform float u_progress;
uniform float u_mode;
out vec4 fragColor;
void main() {
    float I = 0.0;
    float coreMix = 0.0;
    if (u_mode < 0.5) {
        vec2 p = v_uv * 2.0 - 1.0;
        float r = length(p);
        if (r > 0.995) discard;
        float ang = atan(p.y, p.x);
        float dr1 = (r - 0.86) * 14.0;
        float dr2 = (r - 0.58) * 18.0;
        float ring = exp(-(dr1 * dr1)) * 1.15;
        float inRing = exp(-(dr2 * dr2)) * 0.55;
        float runes = (0.55 + 0.45 * cos(ang * 8.0 + u_time * 3.8)) * smoothstep(0.45, 0.72, r) * (1.0 - smoothstep(0.76, 0.94, r)) * 0.42;
        float sr = max(0.0, cos(ang * 4.0 - u_time * 2.4));
        float starRays = (sr * sr * sr * sr * sr * sr) * smoothstep(0.15, 0.85, r) * (1.0 - smoothstep(0.84, 0.98, r)) * 0.48;
        I = ring + inRing + runes + starRays;
        coreMix = smoothstep(0.65, 1.25, ring);
    } else if (u_mode < 1.5) {
        float arcEnv = sin(clamp(v_uv.x, 0.0, 1.0) * 3.14159265);
        float blade = smoothstep(0.04, 0.78, v_uv.y) * smoothstep(1.0, 0.90, v_uv.y);
        float rzD = (v_uv.y - 0.84) * 11.0;
        float razor = exp(-(rzD * rzD));
        float streak = 0.72 + 0.28 * sin(v_uv.x * 22.0 - u_time * 16.0 + v_uv.y * 8.0);
        I = (blade * 0.82 + razor * 1.25) * arcEnv * streak;
        coreMix = smoothstep(0.45, 1.25, razor * arcEnv);
    } else if (u_mode < 2.5) {
        float hFade = smoothstep(0.0, 0.14, v_uv.y) * (1.0 - smoothstep(0.68, 1.0, v_uv.y));
        float ribbonA = pow(max(0.001, sin((v_uv.x * 3.0 + v_uv.y * 2.4 - u_time * 3.2) * 6.2831853) * 0.5 + 0.5), 2.2);
        float rb = max(0.0, sin((v_uv.x * 5.0 - v_uv.y * 3.6 - u_time * 4.8) * 6.2831853) * 0.5 + 0.5);
        float ribbonB = rb * rb * rb;
        float body = 0.24 + 0.76 * ribbonA + 0.55 * ribbonB;
        I = body * hFade;
        coreMix = smoothstep(0.85, 1.55, (ribbonA + ribbonB * 0.8) * hFade);
    } else if (u_mode < 3.5) {
        float vein = max(0.001, abs(sin(v_lp.x * 8.5 + sin(v_lp.y * 7.0 + u_time * 4.0) * 1.4 + v_lp.z * 8.5)));
        float pulse = 0.72 + 0.28 * sin(u_time * 12.0 + v_lp.y * 6.0);
        I = (0.58 + 0.65 * pow(vein, 2.5)) * pulse;
        coreMix = clamp((vein * vein * vein) * 0.85, 0.0, 1.0);
    } else {
        float hFade = smoothstep(0.0, 0.10, (v_lp.y + 0.5)) * (1.0 - smoothstep(0.35, 1.0, (v_lp.y + 0.5)));
        float vein = 0.55 + 0.45 * abs(sin(v_lp.y * 12.0 - u_time * 8.0 + v_lp.x * 6.0));
        I = vein * (0.45 + 0.55 * hFade);
        coreMix = clamp(vein * 0.72, 0.0, 1.0);
    }
    I *= (1.0 - smoothstep(0.68, 1.0, u_progress) * 0.65) * u_color.a;
    if (I < 0.015) discard;
    vec3 col = mix(u_color.rgb, u_coreCol.rgb, clamp(coreMix, 0.0, 1.0)) * v_col.rgb;
    fragColor = vec4(col * (0.95 + coreMix * 0.65), clamp(I, 0.0, 1.0));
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
uniform vec4 u_rect;
uniform vec2 u_screen;
uniform vec4 u_uvRect;
out vec2 v_uv;
void main() {
    vec2 px = u_rect.xy + a_pos * u_rect.zw;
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
uniform float u_sweep;
out vec4 fragColor;
void main() {
    if (u_sweep > 0.001) {
        vec2 p = v_uv - 0.5;
        float r = length(p);
        float a = fract(atan(p.x, -p.y) / 6.2831853);
        if (r > 0.495 || a > u_sweep) discard;
    } else if (u_sweep < -0.001) {
        vec2 p = v_uv - 0.5;
        float r = length(p);
        float a = fract(atan(p.x, -p.y) / 6.2831853);
        if (r < 0.35 || r > 0.495 || a > -u_sweep) discard;
    }
    vec4 c = texture(u_tex, v_uv) * u_color;
    if (c.a < 0.005) discard;
    fragColor = c;
}
)";

    static constexpr const char* kVideoOESVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec2 a_pos;
layout(location=1) in vec2 a_uv;
uniform vec2 u_uvScale;
uniform mat4 u_stMat;
out vec2 v_uv;
void main() {
    vec2 ndc = vec2(a_pos.x * 2.0 - 1.0, 1.0 - a_pos.y * 2.0);
    vec2 baseUv = vec2(a_uv.x, 1.0 - a_uv.y);
    vec2 cov = (baseUv - 0.5) * u_uvScale + 0.5;
    v_uv = (u_stMat * vec4(cov, 0.0, 1.0)).xy;
    gl_Position = vec4(ndc, 0.0, 1.0);
}
)";

    static constexpr const char* kVideoOESFS = R"(#version 300 es
#extension GL_OES_EGL_image_external_essl3 : require
precision mediump float;
in vec2 v_uv;
uniform samplerExternalOES u_tex;
uniform float u_alpha;
out vec4 fragColor;
void main() {
    vec4 c = texture(u_tex, v_uv);
    fragColor = vec4(c.rgb, u_alpha);
}
)";

    static constexpr const char* kVideoOESVS100 = R"(#version 100
precision highp float;
attribute vec2 a_pos;
attribute vec2 a_uv;
uniform vec2 u_uvScale;
uniform mat4 u_stMat;
varying vec2 v_uv;
void main() {
    vec2 ndc = vec2(a_pos.x * 2.0 - 1.0, 1.0 - a_pos.y * 2.0);
    vec2 baseUv = vec2(a_uv.x, 1.0 - a_uv.y);
    vec2 cov = (baseUv - 0.5) * u_uvScale + 0.5;
    v_uv = (u_stMat * vec4(cov, 0.0, 1.0)).xy;
    gl_Position = vec4(ndc, 0.0, 1.0);
}
)";

    static constexpr const char* kVideoOESFS100 = R"(#version 100
#extension GL_OES_EGL_image_external : require
precision mediump float;
varying vec2 v_uv;
uniform samplerExternalOES u_tex;
uniform float u_alpha;
void main() {
    vec4 c = texture2D(u_tex, v_uv);
    gl_FragColor = vec4(c.rgb, u_alpha);
}
)";
};

} // namespace rimba
