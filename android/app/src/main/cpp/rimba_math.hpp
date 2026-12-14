#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <algorithm>

namespace rimba {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kHalfPi = kPi * 0.5f;
constexpr float kTau = 6.28318530717958647692f;
constexpr float kDeg2Rad = kPi / 180.0f;
constexpr float kRad2Deg = 180.0f / kPi;

inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float Clamp01(float v) { return Clamp(v, 0.0f, 1.0f); }
inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float Smooth(float t) { t = Clamp01(t); return t * t * (3.0f - 2.0f * t); }
inline float SmoothStep(float a, float b, float x) { return Smooth((x - a) / (b - a + 1e-6f)); }
inline float WrapAngle(float a) {
    while (a > kPi) a -= kTau;
    while (a < -kPi) a += kTau;
    return a;
}

struct Vec2 {
    float x = 0, y = 0;
    Vec2() = default;
    Vec2(float x, float y) : x(x), y(y) {}
    Vec2 operator+(const Vec2& b) const { return {x + b.x, y + b.y}; }
    Vec2 operator-(const Vec2& b) const { return {x - b.x, y - b.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    float LenSq() const { return x * x + y * y; }
    float Len() const { return std::sqrt(LenSq()); }
};

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float x, float y, float z) : x(x), y(y), z(z) {}
    Vec3 operator+(const Vec3& b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec3 operator-(const Vec3& b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3& operator+=(const Vec3& b) { x += b.x; y += b.y; z += b.z; return *this; }
    Vec3& operator-=(const Vec3& b) { x -= b.x; y -= b.y; z -= b.z; return *this; }
    float LenSq() const { return x * x + y * y + z * z; }
    float Len() const { return std::sqrt(LenSq()); }
    Vec3 Normalized() const { float l = Len(); return l > 1e-6f ? Vec3{x / l, y / l, z / l} : Vec3{0, 1, 0}; }
};

inline float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 Cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec3 Lerp(const Vec3& a, const Vec3& b, float t) {
    return {Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t)};
}

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 1;
    Vec4() = default;
    Vec4(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}
    Vec4 operator+(const Vec4& b) const { return {x + b.x, y + b.y, z + b.z, w + b.w}; }
    Vec4 operator*(float s) const { return {x * s, y * s, z * s, w * s}; }
};

inline Vec4 HexColor(uint32_t hex, float a = 1.0f) {
    return {((hex >> 16) & 0xFF) / 255.0f, ((hex >> 8) & 0xFF) / 255.0f, (hex & 0xFF) / 255.0f, a};
}
inline Vec4 LerpColor(const Vec4& a, const Vec4& b, float t) {
    return {Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t), Lerp(a.w, b.w, t)};
}

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
    static Quat Identity() { return {0, 0, 0, 1}; }
    static Quat EulerDeg(float px, float py, float pz) {
        // ZXY extrinsic == Unity Euler(x, y, z) = Ry * Rx * Rz
        float hx = px * kDeg2Rad * 0.5f, hy = py * kDeg2Rad * 0.5f, hz = pz * kDeg2Rad * 0.5f;
        float sx = std::sin(hx), cx = std::cos(hx);
        float sy = std::sin(hy), cy = std::cos(hy);
        float sz = std::sin(hz), cz = std::cos(hz);
        return {
            cy * sx * cz + sy * cx * sz,
            sy * cx * cz - cy * sx * sz,
            cy * cx * sz - sy * sx * cz,
            cy * cx * cz + sy * sx * sz
        };
    }
    static Quat AxisAngle(const Vec3& axis, float rad) {
        Vec3 a = axis.Normalized();
        float s = std::sin(rad * 0.5f);
        return {a.x * s, a.y * s, a.z * s, std::cos(rad * 0.5f)};
    }
    static Quat FromTo(const Vec3& fromDir, const Vec3& toDir) {
        Vec3 a = fromDir.Normalized(), b = toDir.Normalized();
        float d = Clamp(Dot(a, b), -1.0f, 1.0f);
        if (d > 0.9998f) return Identity();
        if (d < -0.9998f) {
            Vec3 ortho = Cross(Vec3{1, 0, 0}, a);
            if (ortho.LenSq() < 1e-4f) ortho = Cross(Vec3{0, 0, 1}, a);
            return AxisAngle(ortho.Normalized(), kPi);
        }
        Vec3 c = Cross(a, b);
        return Quat{c.x, c.y, c.z, 1.0f + d}.Normalized();
    }
    static Quat FromAxes(const Vec3& rx, const Vec3& uy, const Vec3& fz) {
        Vec3 r = rx.Normalized();
        Vec3 f = fz.Normalized();
        Vec3 u = Cross(f, r).Normalized();
        (void)uy;
        f = Cross(r, u).Normalized();
        float m00 = r.x, m01 = u.x, m02 = f.x;
        float m10 = r.y, m11 = u.y, m12 = f.y;
        float m20 = r.z, m21 = u.z, m22 = f.z;
        float tr = m00 + m11 + m22;
        Quat q;
        if (tr > 0.0f) {
            float s = std::sqrt(tr + 1.0f) * 2.0f;
            q.w = 0.25f * s; q.x = (m21 - m12) / s; q.y = (m02 - m20) / s; q.z = (m10 - m01) / s;
        } else if (m00 > m11 && m00 > m22) {
            float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
            q.w = (m21 - m12) / s; q.x = 0.25f * s; q.y = (m01 + m10) / s; q.z = (m02 + m20) / s;
        } else if (m11 > m22) {
            float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
            q.w = (m02 - m20) / s; q.x = (m01 + m10) / s; q.y = 0.25f * s; q.z = (m12 + m21) / s;
        } else {
            float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
            q.w = (m10 - m01) / s; q.x = (m02 + m20) / s; q.y = (m12 + m21) / s; q.z = 0.25f * s;
        }
        return q.Normalized();
    }
    Quat Normalized() const {
        float n = std::sqrt(x * x + y * y + z * z + w * w);
        return n > 1e-6f ? Quat{x / n, y / n, z / n, w / n} : Identity();
    }
    Quat operator*(const Quat& b) const {
        return {
            w * b.x + x * b.w + y * b.z - z * b.y,
            w * b.y - x * b.z + y * b.w + z * b.x,
            w * b.z + x * b.y - y * b.x + z * b.w,
            w * b.w - x * b.x - y * b.y - z * b.z
        };
    }
    Vec3 Rotate(const Vec3& v) const {
        Vec3 qv{x, y, z};
        Vec3 t = Cross(qv, v) * 2.0f;
        return v + t * w + Cross(qv, t);
    }
    static Quat Slerp(const Quat& a, Quat b, float t) {
        float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
        if (d < 0.0f) { b.x = -b.x; b.y = -b.y; b.z = -b.z; b.w = -b.w; d = -d; }
        if (d > 0.9995f) {
            return Quat{Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t), Lerp(a.w, b.w, t)}.Normalized();
        }
        float th0 = std::acos(Clamp(d, -1.0f, 1.0f));
        float th = th0 * t;
        float s0 = std::cos(th) - d * std::sin(th) / std::sin(th0);
        float s1 = std::sin(th) / std::sin(th0);
        return {a.x * s0 + b.x * s1, a.y * s0 + b.y * s1, a.z * s0 + b.z * s1, a.w * s0 + b.w * s1};
    }
};

struct Mat4 {
    float m[16]{};

    static Mat4 Identity() {
        Mat4 r; r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f; return r;
    }
    Mat4 operator*(const Mat4& b) const {
        Mat4 o;
        for (int c = 0; c < 4; ++c) {
            for (int r = 0; r < 4; ++r) {
                o.m[c * 4 + r] =
                    m[0 * 4 + r] * b.m[c * 4 + 0] +
                    m[1 * 4 + r] * b.m[c * 4 + 1] +
                    m[2 * 4 + r] * b.m[c * 4 + 2] +
                    m[3 * 4 + r] * b.m[c * 4 + 3];
            }
        }
        return o;
    }
    Vec3 TransformPoint(const Vec3& p) const {
        return {
            m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
            m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
            m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]
        };
    }
    Vec3 TransformDir(const Vec3& d) const {
        return {
            m[0] * d.x + m[4] * d.y + m[8] * d.z,
            m[1] * d.x + m[5] * d.y + m[9] * d.z,
            m[2] * d.x + m[6] * d.y + m[10] * d.z
        };
    }
    static Mat4 Translate(const Vec3& t) {
        Mat4 r = Identity(); r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r;
    }
    static Mat4 Scale(const Vec3& s) {
        Mat4 r; r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z; r.m[15] = 1.0f; return r;
    }
    static Mat4 FromQuat(const Quat& q) {
        float x = q.x, y = q.y, z = q.z, w = q.w;
        Mat4 r = Identity();
        r.m[0] = 1 - 2 * (y * y + z * z); r.m[4] = 2 * (x * y - w * z); r.m[8]  = 2 * (x * z + w * y);
        r.m[1] = 2 * (x * y + w * z);     r.m[5] = 1 - 2 * (x * x + z * z); r.m[9]  = 2 * (y * z - w * x);
        r.m[2] = 2 * (x * z - w * y);     r.m[6] = 2 * (y * z + w * x);     r.m[10] = 1 - 2 * (x * x + y * y);
        return r;
    }
    static Mat4 TRS(const Vec3& p, const Quat& q, const Vec3& s) {
        Mat4 r = FromQuat(q);
        r.m[0] *= s.x; r.m[1] *= s.x; r.m[2] *= s.x;
        r.m[4] *= s.y; r.m[5] *= s.y; r.m[6] *= s.y;
        r.m[8] *= s.z; r.m[9] *= s.z; r.m[10] *= s.z;
        r.m[12] = p.x; r.m[13] = p.y; r.m[14] = p.z;
        return r;
    }
    // Left-handed View & Perspective matching Unity/LostBoy world coords (+X right, +Y up, +Z forward)
    // OpenGL NDC z in [-1, 1], front faces CCW in screen space!
    static Mat4 LookAtLH(const Vec3& eye, const Vec3& target, const Vec3& up) {
        Vec3 zaxis = (target - eye).Normalized();
        Vec3 xaxis = Cross(up, zaxis);
        if (xaxis.LenSq() < 1e-6f) xaxis = Vec3{1, 0, 0};
        else xaxis = xaxis.Normalized();
        Vec3 yaxis = Cross(zaxis, xaxis);
        Mat4 r = Identity();
        r.m[0] = xaxis.x; r.m[4] = xaxis.y; r.m[8]  = xaxis.z; r.m[12] = -Dot(xaxis, eye);
        r.m[1] = yaxis.x; r.m[5] = yaxis.y; r.m[9]  = yaxis.z; r.m[13] = -Dot(yaxis, eye);
        r.m[2] = zaxis.x; r.m[6] = zaxis.y; r.m[10] = zaxis.z; r.m[14] = -Dot(zaxis, eye);
        return r;
    }
    static Mat4 PerspectiveLH(float fovDeg, float aspect, float zn, float zf) {
        float f = 1.0f / std::tan(fovDeg * kDeg2Rad * 0.5f);
        Mat4 r;
        r.m[0] = f / std::max(0.01f, aspect);
        r.m[5] = f;
        r.m[10] = (zf + zn) / (zf - zn);
        r.m[11] = 1.0f;
        r.m[14] = -(2.0f * zf * zn) / (zf - zn);
        return r;
    }
    static Mat4 OrthoLH(float halfW, float halfH, float zn, float zf) {
        Mat4 r = Identity();
        r.m[0] = 1.0f / halfW;
        r.m[5] = 1.0f / halfH;
        r.m[10] = 2.0f / (zf - zn);
        r.m[14] = -(zf + zn) / (zf - zn);
        return r;
    }
    static Mat4 ReflectY(float y0) {
        Mat4 r = Identity();
        r.m[5] = -1.0f;
        r.m[13] = 2.0f * y0;
        return r;
    }
};

struct Frustum {
    Vec4 planes[6]{}; // Left, Right, Bottom, Top, Near, Far (normalized)

    static Frustum FromVP(const Mat4& m) {
        Frustum f;
        auto row = [&](int r) -> Vec4 {
            return {m.m[0 * 4 + r], m.m[1 * 4 + r], m.m[2 * 4 + r], m.m[3 * 4 + r]};
        };
        Vec4 r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
        auto add = [&](int idx, const Vec4& p) {
            float l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
            float inv = l > 1e-6f ? 1.0f / l : 1.0f;
            f.planes[idx] = {p.x * inv, p.y * inv, p.z * inv, p.w * inv};
        };
        add(0, {r3.x + r0.x, r3.y + r0.y, r3.z + r0.z, r3.w + r0.w});
        add(1, {r3.x - r0.x, r3.y - r0.y, r3.z - r0.z, r3.w - r0.w});
        add(2, {r3.x + r1.x, r3.y + r1.y, r3.z + r1.z, r3.w + r1.w});
        add(3, {r3.x - r1.x, r3.y - r1.y, r3.z - r1.z, r3.w - r1.w});
        add(4, {r3.x + r2.x, r3.y + r2.y, r3.z + r2.z, r3.w + r2.w});
        add(5, {r3.x - r2.x, r3.y - r2.y, r3.z - r2.z, r3.w - r2.w});
        return f;
    }

    bool SphereVisible(const Vec3& c, float r) const {
        for (int i = 0; i < 6; ++i) {
            const Vec4& p = planes[i];
            if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r) return false;
        }
        return true;
    }
};

struct Mulberry {
    uint32_t s;
    explicit Mulberry(uint32_t seed) : s(seed) {}
    float Next() {
        s += 0x6D2B79F5u;
        uint32_t t = s;
        t = (t ^ (t >> 15)) * (1u | t);
        uint32_t u = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
        return u / 4294967296.0f;
    }
    int RangeInt(int lo, int hi) {
        return lo + static_cast<int>(Next() * (hi - lo));
    }
};

inline uint32_t StrSeed(const std::string& str) {
    uint32_t h = 2166136261u;
    for (unsigned char c : str) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}

inline float Hash2(int x, int y, uint32_t sd) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + sd * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xFFFFFFu) / 16777216.0f;
}

inline float N2(float x, float y, uint32_t sd) {
    int xi = static_cast<int>(std::floor(x));
    int yi = static_cast<int>(std::floor(y));
    float fx = x - xi, fy = y - yi;
    float ux = fx * fx * (3.0f - 2.0f * fx);
    float uy = fy * fy * (3.0f - 2.0f * fy);
    float a = Hash2(xi, yi, sd), b = Hash2(xi + 1, yi, sd);
    float c = Hash2(xi, yi + 1, sd), d = Hash2(xi + 1, yi + 1, sd);
    return Lerp(Lerp(a, b, ux), Lerp(c, d, ux), uy);
}

inline float FBM(float x, float y, uint32_t sd, int oct = 4) {
    float v = 0.0f, a = 0.5f, f = 1.0f, norm = 0.0f;
    for (int i = 0; i < oct; ++i) {
        v += a * N2(x * f, y * f, sd + static_cast<uint32_t>(i * 97));
        norm += a;
        a *= 0.5f;
        f *= 2.02f;
    }
    return v / norm;
}

enum class Biome { Air = 0, Beach = 1, Grassland = 2, Forest = 3, Autumn = 4, Desert = 5, Snow = 6, Mountain = 7 };

struct TerrainInfo {
    float h = 0.0f;
    Biome biome = Biome::Grassland;
    float wGrass = 1.0f, wSand = 0.0f, wSnow = 0.0f;
};

namespace WorldGen {
    inline TerrainInfo Info(float x, float z, uint32_t sd) {
        float cont = FBM(x * 0.0038f, z * 0.0038f, sd + 11u, 4);
        float det = FBM(x * 0.018f, z * 0.018f, sd + 53u, 3);
        float ridge = 1.0f - std::abs(FBM(x * 0.007f, z * 0.007f, sd + 109u, 3) * 2.0f - 1.0f);
        float elev = (cont - 0.43f) * 32.0f + (det - 0.5f) * 6.5f;
        if (elev > 3.5f) elev += std::pow(ridge, 2.2f) * 14.0f * SmoothStep(3.5f, 12.0f, elev);

        float temp = FBM(x * 0.0024f, z * 0.0024f, sd + 211u, 3);
        float mois = FBM(x * 0.0026f, z * 0.0026f, sd + 317u, 3);

        TerrainInfo info;
        info.h = elev;
        if (elev < -0.35f) {
            info.biome = Biome::Air;
            info.wSand = 1.0f; info.wGrass = 0.0f;
        } else if (elev < 0.7f) {
            info.biome = Biome::Beach;
            info.wSand = SmoothStep(0.75f, -0.1f, elev);
            info.wGrass = 1.0f - info.wSand;
        } else if (elev > 14.0f) {
            info.biome = Biome::Mountain;
            info.wSnow = SmoothStep(16.0f, 24.0f, elev);
            info.wGrass = 1.0f - info.wSnow;
        } else if (temp < 0.34f) {
            info.biome = Biome::Snow;
            info.wSnow = SmoothStep(0.38f, 0.25f, temp);
            info.wGrass = 1.0f - info.wSnow;
        } else if (temp > 0.66f && mois < 0.46f) {
            info.biome = Biome::Desert;
            info.wSand = SmoothStep(0.60f, 0.72f, temp);
            info.wGrass = 1.0f - info.wSand;
        } else if (mois > 0.58f) {
            info.biome = Biome::Forest;
            info.wGrass = 1.0f;
        } else if (temp < 0.48f && mois > 0.42f) {
            info.biome = Biome::Autumn;
            info.wGrass = 1.0f;
        } else {
            info.biome = Biome::Grassland;
            info.wGrass = 1.0f;
        }
        return info;
    }

    inline float Height(float x, float z, uint32_t sd) { return Info(x, z, sd).h; }

    inline Vec2 FindSpawn(uint32_t sd) {
        for (int r = 0; r < 60; ++r) {
            float rad = r * 4.5f;
            int steps = std::max(1, r * 4);
            for (int k = 0; k < steps; ++k) {
                float a = k * kTau / steps;
                float x = std::cos(a) * rad, z = std::sin(a) * rad;
                TerrainInfo inf = Info(x, z, sd);
                if (inf.h >= 1.2f && inf.h <= 6.5f &&
                    inf.biome != Biome::Snow && inf.biome != Biome::Desert && inf.biome != Biome::Mountain) {
                    return {x, z};
                }
            }
        }
        return {0.0f, 0.0f};
    }
}

} // namespace rimba
