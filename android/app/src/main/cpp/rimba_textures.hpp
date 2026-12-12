#pragma once
#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include <GLES3/gl3.h>
#include <vector>
#include <string>
#include <unordered_map>
#include <cmath>

namespace rimba {

class TextureBank {
public:
    GLuint white = 0, rounded = 0, circle = 0, grillGrad = 0;
    GLuint grass = 0, rock = 0, sand = 0, snow = 0, macro = 0, water = 0, plank = 0;
    GLuint barkTree = 0, barkBirch = 0, barkAutumn = 0, barkPine = 0;
    GLuint leaf = 0, needle = 0, bushLeaf = 0;
    GLuint waterNormal = 0, circleSoft = 0, splashRing = 0, zSprite = 0;
    std::unordered_map<std::string, GLuint> icons;
    bool ready = false;

    void BuildAll() {
        DestroyAll();
        uint32_t wPx = 0xFFFFFFFFu;
        white = UploadRGBA(&wPx, 1, 1, false, false);
        rounded = BakeRounded(64);
        circle = BakeCircle(64);
        grillGrad = BakeGrillGrad(128);

        grass = BakeGrass(256);
        rock = BakeRock(256);
        sand = BakeSand(256);
        snow = BakeSnow(256);
        macro = BakeMacro(128);
        water = BakeWater(256);
        plank = BakePlank(256);

        barkTree = BakeBark(256, 0x5c3c22, 0x3b2413, 0);
        barkBirch = BakeBark(256, 0xdedbd4, 0x2a2a2d, 1);
        barkAutumn = BakeBark(256, 0x62442c, 0x3f2918, 0);
        barkPine = BakeBark(256, 0x4c301c, 0x2c1a0e, 0);

        leaf = BakeFoliage(128, 0);
        needle = BakeFoliage(128, 1);
        bushLeaf = BakeFoliage(128, 2);

        waterNormal = BakeWaterNormal(256);
        circleSoft = BakeCircleSoft(64);
        splashRing = BakeSplashRing(32);
        zSprite = BakeZSprite(32);

        BuildIcons();
        ready = true;
    }

    void DestroyAll() {
        auto del = [](GLuint& t) { if (t) { glDeleteTextures(1, &t); t = 0; } };
        del(white); del(rounded); del(circle); del(grillGrad);
        del(grass); del(rock); del(sand); del(snow); del(macro); del(water); del(plank);
        del(barkTree); del(barkBirch); del(barkAutumn); del(barkPine);
        del(leaf); del(needle); del(bushLeaf);
        del(waterNormal); del(circleSoft); del(splashRing); del(zSprite);
        for (auto& kv : icons) if (kv.second) glDeleteTextures(1, &kv.second);
        icons.clear();
        ready = false;
    }

    GLuint GetIcon(const std::string& id) const {
        auto it = icons.find(id);
        if (it != icons.end()) return it->second;
        auto h = icons.find("hand");
        return h != icons.end() ? h->second : white;
    }

private:
    static uint32_t RGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
        return uint32_t(r) | (uint32_t(g) << 8) | (uint32_t(b) << 16) | (uint32_t(a) << 24);
    }
    static uint32_t HexRGBA(uint32_t hex, uint8_t a = 255) {
        return RGBA((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, a);
    }

    static GLuint UploadRGBA(const void* data, int w, int h, bool repeat, bool mipmap, bool nearest = false) {
        GLuint tex = 0;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        if (nearest) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        } else {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmap ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        }
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        if (mipmap && !nearest) glGenerateMipmap(GL_TEXTURE_2D);
        return tex;
    }

    static float PeriodicN(float u, float v, float scale, uint32_t sd) {
        float x = u * scale, y = v * scale;
        int s = std::max(1, static_cast<int>(scale));
        int xi = static_cast<int>(std::floor(x)) % s; if (xi < 0) xi += s;
        int yi = static_cast<int>(std::floor(y)) % s; if (yi < 0) yi += s;
        int x1 = (xi + 1) % s, y1 = (yi + 1) % s;
        float fx = x - std::floor(x), fy = y - std::floor(y);
        fx = fx * fx * (3.0f - 2.0f * fx);
        fy = fy * fy * (3.0f - 2.0f * fy);
        float a = Hash2(xi, yi, sd), b = Hash2(x1, yi, sd);
        float c = Hash2(xi, y1, sd), d = Hash2(x1, y1, sd);
        return Lerp(Lerp(a, b, fx), Lerp(c, d, fx), fy);
    }

    static GLuint BakeRounded(int s) {
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float dx = std::max({0.0f, 12.0f - x, float(x) - (s - 13.0f)});
            float dy = std::max({0.0f, 12.0f - y, float(y) - (s - 13.0f)});
            float d = std::sqrt(dx * dx + dy * dy);
            uint8_t a = static_cast<uint8_t>(Clamp01((13.0f - d) * 1.1f) * 255.0f);
            p[y * s + x] = RGBA(255, 255, 255, a);
        }
        return UploadRGBA(p.data(), s, s, false, false);
    }

    static GLuint BakeCircle(int s) {
        std::vector<uint32_t> p(s * s);
        float c = s * 0.5f - 0.5f, r = s * 0.5f - 1.5f;
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float d = std::sqrt((x - c) * (x - c) + (y - c) * (y - c));
            uint8_t a = static_cast<uint8_t>(Clamp01(r + 1.0f - d) * 255.0f);
            p[y * s + x] = RGBA(255, 255, 255, a);
        }
        return UploadRGBA(p.data(), s, s, false, false);
    }

    static GLuint BakeGrillGrad(int w) {
        std::vector<uint32_t> p(w);
        for (int i = 0; i < w; ++i) {
            float u = i / float(w - 1);
            uint32_t hex = u < 0.46f ? 0x4a6a8a : u < 0.65f ? 0xb9902e : u < 0.81f ? 0x3faa4a : u < 0.92f ? 0x7a2a12 : 0x1a0a06;
            p[i] = HexRGBA(hex, 255);
        }
        return UploadRGBA(p.data(), w, 1, false, false);
    }

    static GLuint BakeGrass(int s) {
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            float n = PeriodicN(u, v, 8, 11) * 0.5f + PeriodicN(u, v, 24, 29) * 0.35f + PeriodicN(u, v, 64, 47) * 0.15f;
            float b = PeriodicN(u * 2.0f, v * 0.5f, 32, 71);
            uint8_t r = uint8_t(Clamp(185 + (n - 0.5f) * 55 + (b - 0.5f) * 25, 110, 245));
            uint8_t g = uint8_t(Clamp(205 + (n - 0.5f) * 50 + (b - 0.5f) * 22, 130, 255));
            uint8_t bl = uint8_t(Clamp(175 + (n - 0.5f) * 45, 100, 235));
            p[y * s + x] = RGBA(r, g, bl);
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakeRock(int s) {
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            float n = PeriodicN(u, v, 6, 101) * 0.5f + PeriodicN(u, v, 18, 131) * 0.3f + PeriodicN(u, v, 48, 163) * 0.2f;
            float crack = std::abs(PeriodicN(u, v, 12, 199) - 0.5f) * 2.0f;
            float k = Clamp01(0.45f + n * 0.45f - (crack < 0.12f ? 0.25f : 0.0f));
            uint8_t c = uint8_t(k * 210);
            p[y * s + x] = RGBA(c, c, uint8_t(c * 1.03f));
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakeSand(int s) {
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            float rip = std::sin((u * 12.0f + PeriodicN(u, v, 4, 211) * 1.8f) * kTau) * 0.5f + 0.5f;
            float gr = PeriodicN(u, v, 64, 233);
            float k = Clamp01(0.74f + (rip - 0.5f) * 0.14f + (gr - 0.5f) * 0.12f);
            p[y * s + x] = RGBA(uint8_t(k * 245), uint8_t(k * 228), uint8_t(k * 185));
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakeSnow(int s) {
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            float n = PeriodicN(u, v, 12, 311) * 0.6f + PeriodicN(u, v, 40, 331) * 0.4f;
            uint8_t r = uint8_t(Clamp(230 + (n - 0.5f) * 24, 200, 255));
            uint8_t g = uint8_t(Clamp(238 + (n - 0.5f) * 20, 210, 255));
            p[y * s + x] = RGBA(r, g, 255);
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakeMacro(int s) {
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            float n = PeriodicN(u, v, 4, 401) * 0.6f + PeriodicN(u, v, 10, 421) * 0.4f;
            uint8_t c = uint8_t(Clamp(190 + (n - 0.5f) * 90, 110, 255));
            p[y * s + x] = RGBA(c, c, c);
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakeWater(int s) {
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            float n1 = PeriodicN(u, v, 8, 503);
            float n2 = PeriodicN(u, v, 24, 521);
            float c = Clamp01(0.35f + 0.65f * std::pow(1.0f - std::abs(n1 - 0.5f) * 2.0f, 3.0f) * 0.7f + (n2 - 0.5f) * 0.25f);
            uint8_t vByte = uint8_t(c * 255);
            p[y * s + x] = RGBA(vByte, vByte, vByte);
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakePlank(int s) {
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            int plankIdx = y / 32;
            bool seam = (y % 32 == 0) || ((x + plankIdx * 79) % 128 == 0);
            float gr = PeriodicN(u * 0.5f, v * 4.0f, 16, 601 + uint32_t(plankIdx));
            float k = seam ? 0.42f : (0.78f + (gr - 0.5f) * 0.28f);
            p[y * s + x] = RGBA(uint8_t(k * 235), uint8_t(k * 210), uint8_t(k * 185));
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakeBark(int s, uint32_t hexA, uint32_t hexB, int birch) {
        Vec4 ca = HexColor(hexA), cb = HexColor(hexB);
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            float n = birch ? (PeriodicN(u * 0.4f, v * 5.0f, 16, 701) < 0.22f ? 0.9f : 0.1f)
                            : SmoothStep(0.3f, 0.7f, PeriodicN(u * 3.0f, v * 0.4f, 16, 709));
            Vec4 c = LerpColor(ca, cb, n);
            p[y * s + x] = RGBA(uint8_t(c.x * 255), uint8_t(c.y * 255), uint8_t(c.z * 255));
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakeFoliage(int s, int kind) {
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s) - 0.5f, v = y / float(s) - 0.5f;
            float r = std::sqrt(u * u + v * v);
            float ang = std::atan2(v, u);
            float n = PeriodicN(x / float(s), y / float(s), 8, 809 + uint32_t(kind));
            bool inside = kind == 1
                ? (std::abs(u) < (0.46f - (v + 0.5f) * 0.36f) && (n > 0.22f || std::abs(u) < 0.08f))
                : (r < 0.42f + 0.08f * std::sin(ang * (kind == 2 ? 7.0f : 5.0f)) && n > 0.16f);
            float br = 0.78f + 0.28f * n - r * 0.22f;
            uint8_t c = uint8_t(Clamp01(br) * 255);
            p[y * s + x] = RGBA(c, c, c, inside ? 255 : 0);
        }
        return UploadRGBA(p.data(), s, s, false, true);
    }

    static GLuint BakeWaterNormal(int s) {
        std::vector<float> h(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            h[y * s + x] = PeriodicN(u, v, 8, 907) * 0.55f + PeriodicN(u, v, 20, 919) * 0.3f + PeriodicN(u, v, 48, 937) * 0.15f;
        }
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float hx0 = h[y * s + ((x - 1 + s) % s)], hx1 = h[y * s + ((x + 1) % s)];
            float hy0 = h[((y - 1 + s) % s) * s + x], hy1 = h[((y + 1) % s) * s + x];
            Vec3 n = Vec3{(hx0 - hx1) * 3.0f, (hy0 - hy1) * 3.0f, 1.0f}.Normalized();
            p[y * s + x] = RGBA(uint8_t((n.x * 0.5f + 0.5f) * 255), uint8_t((n.y * 0.5f + 0.5f) * 255), uint8_t((n.z * 0.5f + 0.5f) * 255));
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakeCircleSoft(int s) {
        std::vector<uint32_t> p(s * s);
        float c = s * 0.5f - 0.5f;
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float d = std::sqrt((x - c) * (x - c) + (y - c) * (y - c)) / (s * 0.5f);
            float a = Clamp01(1.0f - d);
            p[y * s + x] = RGBA(255, 255, 255, uint8_t(a * a * 255));
        }
        return UploadRGBA(p.data(), s, s, false, false);
    }

    static GLuint BakeSplashRing(int s) {
        std::vector<uint32_t> p(s * s);
        float c = s * 0.5f - 0.5f;
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float d = std::sqrt((x - c) * (x - c) + (y - c) * (y - c)) / (s * 0.5f);
            float a = std::exp(-((d - 0.72f) * (d - 0.72f)) / 0.018f);
            p[y * s + x] = RGBA(255, 255, 255, uint8_t(Clamp01(a) * 255));
        }
        return UploadRGBA(p.data(), s, s, false, false);
    }

    static GLuint BakeZSprite(int s) {
        std::vector<uint32_t> p(s * s, 0);
        for (int y = 6; y <= 25; ++y) for (int x = 7; x <= 24; ++x) {
            float diagX = 7.0f + (y - 6.0f) / 19.0f * 17.0f;
            if (y <= 9 || y >= 22 || std::abs(x - diagX) <= 2.2f)
                p[y * s + x] = RGBA(235, 244, 255, 255);
        }
        return UploadRGBA(p.data(), s, s, false, false);
    }

    // ---- 16x16 Procedural Pixel-Art Icons -----------------------------
    struct PixelCanvas {
        uint32_t buf[256]{};
        void Rect(uint32_t hex, int x, int y, int w = 1, int h = 1) {
            uint32_t col = HexRGBA(hex, 255);
            for (int py = y; py < y + h; ++py) {
                if (py < 0 || py >= 16) continue;
                for (int px = x; px < x + w; ++px) {
                    if (px < 0 || px >= 16) continue;
                    buf[py * 16 + px] = col;
                }
            }
        }
        void Line(int x0, int y0, int x1, int y1, uint32_t hex) {
            int dx = std::abs(x1 - x0), dy = std::abs(y1 - y0);
            int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx - dy;
            for (int g = 0; g < 64; ++g) {
                Rect(hex, x0, y0, 1, 1);
                if (x0 == x1 && y0 == y1) break;
                int e2 = 2 * e;
                if (e2 > -dy) { e -= dy; x0 += sx; }
                if (e2 < dx) { e += dx; y0 += sy; }
            }
        }
        void Blob(int cx, int cy, int rad, const uint32_t pal[4], uint32_t sd) {
            Mulberry rng(sd);
            for (int j = -rad; j <= rad; ++j) for (int i = -rad; i <= rad; ++i) {
                if (i * i + j * j > rad * rad + rad * 0.6f) continue;
                float l = (-i - j) / (rad * 1.5f) + (rng.Next() - 0.5f) * 0.55f;
                uint32_t c = l > 0.6f ? pal[3] : l > 0.15f ? pal[2] : l > -0.35f ? pal[1] : pal[0];
                Rect(c, cx + i, cy + j);
            }
        }
        GLuint Commit() const {
            uint32_t out[256];
            std::memcpy(out, buf, sizeof(out));
            uint32_t ol = HexRGBA(0x2a1a1e, 255);
            for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) {
                int idx = y * 16 + x;
                if ((buf[idx] >> 24) > 0) continue;
                bool edge = (x > 0 && (buf[idx - 1] >> 24) > 0) || (x < 15 && (buf[idx + 1] >> 24) > 0) ||
                            (y > 0 && (buf[idx - 16] >> 24) > 0) || (y < 15 && (buf[idx + 16] >> 24) > 0);
                if (edge) out[idx] = ol;
            }
            // Note: OpenGL UI & billboard quads have v=0 at top for UI screen-space, or flip consistently in shader
            return UploadRGBA(out, 16, 16, false, false, true);
        }
    };

    template<typename Fn>
    void MakeIcon(const std::string& id, Fn fn) {
        PixelCanvas c;
        fn(c);
        icons[id] = c.Commit();
    }

    void MakeArt(const std::string& id, const std::vector<std::string>& rows, uint32_t col, uint32_t col2 = 0, uint32_t col3 = 0) {
        MakeIcon(id, [&](PixelCanvas& r) {
            int ox = (16 - int(rows[0].size())) / 2;
            int oy = (16 - int(rows.size())) / 2;
            for (int j = 0; j < int(rows.size()); ++j) {
                for (int i = 0; i < int(rows[j].size()); ++i) {
                    char ch = rows[j][i];
                    if (ch == 'x') r.Rect(col, ox + i, oy + j);
                    else if (ch == 's' || ch == 'a' || ch == 'h') r.Rect(col2, ox + i, oy + j);
                    else if (ch == 'b' || ch == 'w') r.Rect(col3, ox + i, oy + j);
                }
            }
        });
    }

    void BuildIcons() {
        MakeIcon("kayu", [](PixelCanvas& r) {
            r.Rect(0xa9713a,2,9,11,4); r.Rect(0xc98b4b,2,9,11,1); r.Rect(0x6e4420,2,12,11,1); r.Rect(0xe0b070,12,9,2,4);
            r.Rect(0xa9713a,3,3,11,4); r.Rect(0xc98b4b,3,3,11,1); r.Rect(0x6e4420,3,6,11,1); r.Rect(0xe0b070,13,3,2,4);
        });
        const uint32_t rockP[4] = {0x5d5b6b, 0x7f7d8e, 0xa2a0b2, 0xc9c7d6};
        MakeIcon("batu", [&](PixelCanvas& r) { r.Blob(8, 9, 5, rockP, 2); });
        MakeIcon("serat", [](PixelCanvas& r) {
            for (int k = 0; k < 5; ++k) r.Line(3 + k * 2, 13, 5 + k, 3, (k & 1) ? 0xc9d96a : 0x8fb43a);
            r.Rect(0xa8742e, 3, 8, 10, 2);
        });
        MakeIcon("besi", [&](PixelCanvas& r) {
            r.Blob(8, 9, 5, rockP, 3);
            int sp[4][2] = {{5,6},{9,8},{7,11},{10,5}};
            for (auto& s : sp) { r.Rect(0xb5602a, s[0], s[1], 2, 2); r.Rect(0xe8a06a, s[0], s[1], 1, 1); }
        });
        MakeIcon("beri", [](PixelCanvas& r) {
            r.Rect(0x3a9a44,7,2,4,2); r.Rect(0x58bf52,8,2,2,1);
            int bs[3][2] = {{3,7},{8,6},{6,10}};
            for (auto& b : bs) { r.Rect(0x34508f,b[0],b[1],4,4); r.Rect(0x4d6fb8,b[0],b[1],3,3); r.Rect(0xcfe0ff,b[0],b[1],1,1); }
        });
        MakeIcon("matang", [](PixelCanvas& r) {
            const uint32_t mp[4] = {0x5a2a14, 0x8a4a24, 0xb8743a, 0xe0a060};
            r.Blob(6, 7, 4, mp, 5);
            r.Rect(0xf2efe9,9,10,3,2); r.Rect(0xf2efe9,12,11,2,3); r.Rect(0xffffff,13,13,2,2);
        });
        MakeIcon("kaktus", [](PixelCanvas& r) {
            int rs[6][3] = {{8,2,1},{7,4,3},{6,6,5},{5,8,7},{5,10,7},{6,12,5}};
            for (auto& row : rs) r.Rect(0x4aaa5a, row[0], row[1], row[2], 2);
            r.Rect(0x2a7a3a,10,8,2,5); r.Rect(0xa8e8b0,6,6,1,5);
        });
        auto mkTool = [&](const std::string& id, int kind, uint32_t c1, uint32_t c2) {
            MakeIcon(id, [=](PixelCanvas& r) {
                if (kind == 2) {
                    for (int k = 0; k < 9; ++k) { r.Rect(c1,5+k,10-k,2,2); r.Rect(c2,6+k,10-k,1,1); }
                    r.Rect(0x7b4a22,3,12,2,2); r.Line(6,9,8,11,0xe8c27a); r.Line(5,10,9,10,0xe8c27a); r.Rect(0x7b4a22,2,13,2,2);
                } else {
                    r.Line(3,13,11,5,0x7b4a22); r.Line(4,13,12,5,0xa06a35);
                    if (kind == 0) { r.Rect(c1,8,2,6,5); r.Rect(c2,8,2,6,1); r.Rect(c2,8,2,1,5); }
                    else { r.Line(5,4,13,4,c1); r.Line(5,5,13,5,c1); r.Line(4,5,5,7,c1); r.Line(14,5,14,7,c1); r.Rect(c2,5,4,8,1); }
                }
            });
        };
        mkTool("kapak", 0, 0x9a9aa8, 0xd4d4e0);
        mkTool("beliung", 1, 0x9a9aa8, 0xd4d4e0);
        mkTool("pedang", 2, 0x9a9aa8, 0xd4d4e0);
        mkTool("pedangB", 2, 0xc8d8f0, 0xffffff);

        MakeIcon("obor", [](PixelCanvas& r) { r.Rect(0x8a5a2c,7,7,3,8); r.Rect(0xb07a40,7,7,1,8); r.Rect(0xff7a2a,6,2,5,5); r.Rect(0xffd24a,7,3,3,3); r.Rect(0xfff2a0,8,4,1,2); });
        MakeIcon("api", [](PixelCanvas& r) { r.Rect(0x8a5a2c,2,11,12,3); r.Rect(0xb07a40,2,11,12,1); r.Rect(0x8a8898,1,13,3,2); r.Rect(0x8a8898,12,13,3,2); r.Rect(0xe8481c,6,4,5,7); r.Rect(0xff9a2a,7,6,3,5); r.Rect(0xffe27a,8,8,1,3); });
        MakeIcon("tenda", [](PixelCanvas& r) {
            for (int j = 0; j < 10; ++j) { int h = int(std::round(7.0f * (j + 1) / 10)); r.Rect(0xd65a4a, 8 - h, 3 + j, h, 1); r.Rect(0xa83e36, 8, 3 + j, h, 1); }
            for (int j = 0; j < 5; ++j) { int h = int(std::round(3.0f * (j + 1) / 5)); r.Rect(0x2a1a22, 8 - h, 8 + j, h * 2, 1); }
        });
        MakeIcon("perahu", [](PixelCanvas& r) {
            r.Rect(0x7b4a22,8,2,1,8);
            for (int j = 0; j < 5; ++j) r.Rect(0xf2efe9,9,3+j,1+j,1);
            r.Rect(0xa9713a,2,10,12,2); r.Rect(0xc98b4b,2,10,12,1); r.Rect(0x6e4420,3,12,10,1); r.Rect(0xa9713a,1,9,2,1); r.Rect(0xa9713a,13,9,2,1);
        });

        MakeArt("heart", {".xx..xx.","xxxxxxxx","xxxxxxxx","xxxxxxxx",".xxxxxx.","..xxxx..","...xx..."}, 0xe8434f);
        MakeArt("drop", {"...x...","..xxx..","..xxx..",".xxxxx.","xxxxxxx","xxxxxxx",".xxxxx.","..xxx.."}, 0x4aa3f0);
        MakeArt("bag", {"..xxxx..","...xx...","..xxxx..",".xxxxxx.","xxxxxxxx","xxxxxxxx","xxxxxxxx",".xxxxxx."}, 0xa8703a);
        MakeArt("gear", {"..x..x..",".xxxxxx.",".xx..xx.","xx....xx","xx....xx",".xx..xx.",".xxxxxx.","..x..x.."}, 0x9a8aaa);
        MakeArt("hand", {"..x.x.x...","..x.x.x.x.","..x.x.x.x.","x.xxxxxxx.","xxxxxxxxx.",".xxxxxxxx.","..xxxxxx..","..ssssss.."}, 0xf0c09a, 0xd9a07a);
        MakeArt("fs", {"xxx...xxx","x.......x","x.......x",".........",".........",".........","x.......x","x.......x","xxx...xxx"}, 0xffffff);
        MakeArt("x", {"x.....x",".x...x.","..x.x..","...x...","..x.x..",".x...x.","x.....x"}, 0xffffff);
        MakeArt("up", {"...x...","..xxx..",".xxxxx.","xxxxxxx","..xxx..","..xxx..","..xxx.."}, 0xffffff);
        MakeArt("sit", {"..xx.....","..xx.....",".xxx.....",".xxx.....",".xxxxxxx.",".xxxxxxx.",".......xx",".......xx"}, 0xffffff);
        MakeArt("stand", {"..xx..","..xx..",".xxxx.","x.xx.x","x.xx.x","..xx..",".x..x.",".x..x.",".x..x."}, 0xffffff);
        MakeArt("run", {"....xx..","....xx..","..xxxx..",".x.xx.x.","x.xxx..x","..xxxx..",".xx..xx.","xx....x.","x.....xx"}, 0xffffff);
        MakeArt("bolt", {"....xx","...xx.","..xxx.",".xxxxx","...xx.","..xx..",".xx..."}, 0xfff3a0);
        MakeArt("gelas", {".xxxxxx..",".xaaaaxxx",".xaabbxax",".xaabbxax",".xaaaaxxx",".xaaaax..","..xxxx..."}, 0xdcdcd6, 0xffffff, 0xe9e9e4);
        MakeArt("gelasA", {"xxxxxxx","xhwwwwx","xhwwwwx",".xwwwx.",".xwwwx.",".xxxxx."}, 0xcfe6f2, 0xffffff, 0x4aa3f0);

        auto mkRod = [&](const std::string& id, uint32_t c, uint32_t gCol) {
            MakeIcon(id, [=](PixelCanvas& r) {
                for (int i = 0; i < 11; ++i) r.Rect(i < 4 ? 0xc98b4b : c, 3 + i, 13 - i);
                r.Rect(0x2a2a30,2,13,2,2); r.Rect(gCol,4,9,3,3); r.Rect(0xdddddd,5,10);
                for (int j = 2; j < 11; ++j) r.Rect(0xe8e8e8, 14, j);
                r.Rect(0xe23a3a,13,10,3,2);
            });
        };
        mkRod("pancing1", 0xc9a24a, 0x3a8a3a);
        mkRod("pancing2", 0x4a6a9a, 0x1f8a3a);
        mkRod("pancing3", 0x44444c, 0xd4a017);

        auto mkFish = [&](const std::string& id, uint32_t a, uint32_t b, uint32_t c, bool sh, bool gr, bool stripe) {
            MakeIcon(id, [=](PixelCanvas& r) {
                for (int j = -3; j <= 3; ++j) {
                    int w = int(std::round(std::sqrt(std::max(0.0f, 1.0f - (j / 3.6f) * (j / 3.6f))) * (sh ? 6.0f : 5.0f)));
                    r.Rect(j < -1 ? a : j < 1 ? b : c, 8 - w + 1, 8 + j, w * 2, 1);
                }
                r.Rect(a,1,4,2,3); r.Rect(a,1,9,2,3); r.Rect(a,3,7,2,2);
                r.Rect(a, sh ? 7 : 6, sh ? 2 : 4, 3, 2);
                if (gr) for (int i = 5; i < 13; i += 3) r.Rect(0x2a140a, i, 5, 1, 7);
                r.Rect(gr ? 0xe8d0a0 : 0xffffff, 12, 6, 2, 2); r.Rect(0x111111, 13, 6);
                if (stripe) for (int i = 4; i < 13; ++i) r.Rect(0x3a3420, i, 7);
                if (gr) r.Rect(0x6b4423, 0, 8, 16, 1);
            });
        };
        for (const auto& f : GameData::Get().fish) {
            bool sh = f.pattern == "shark";
            mkFish(f.id, f.colorA, f.colorB, f.colorC, sh, false, f.pattern == "stripe");
            mkFish("b_" + f.id, 0x5a3014, 0xa0602a, 0xd8a060, sh, true, false);
        }
        mkFish("gosong", 0x140c08, 0x2a1a10, 0x3a2a1e, false, true, false);
    }
};

} // namespace rimba
