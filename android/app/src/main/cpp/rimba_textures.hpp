#pragma once
#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include <GLES3/gl3.h>
#include <vector>
#include <string>
#include <unordered_map>
#include <cmath>
#include <cstring>

namespace rimba {

class TextureBank {
public:
    GLuint white = 0, rounded = 0, circle = 0, genshinCircle = 0, genshinPill = 0, lostboyBtn = 0, grillGrad = 0;
    GLuint grass = 0, rock = 0, sand = 0, snow = 0, macro = 0, water = 0, plank = 0;
    GLuint barkTree = 0, barkBirch = 0, barkAutumn = 0, barkPine = 0;
    GLuint leaf = 0, needle = 0, bushLeaf = 0;
    GLuint waterNormal = 0, circleSoft = 0, splashRing = 0, rainSplash = 0;
    GLuint rainTex = 0, snowTex = 0, overcast = 0, fireGlow = 0, zSprite = 0, craftTableTop = 0;
    std::unordered_map<std::string, GLuint> icons;
    std::unordered_map<std::string, GLuint> uiIcons;
    bool ready = false;
    bool hiTreeTex = false;

    void BuildCore() {
        uint32_t wPx = 0xFFFFFFFFu;
        if (!white) white = UploadRGBA(&wPx, 1, 1, false, false);
        if (!rounded) rounded = BakeRounded(64);
        if (!circle) circle = BakeCircle(64);
        if (!circleSoft) circleSoft = BakeCircleSoft(64);
        if (!lostboyBtn) lostboyBtn = BakeLostBoyBtn(256, 64);
    }

    void BuildWorldTextures(bool ultra = true) {
        BuildCore();
        hiTreeTex = ultra;
        auto del = [](GLuint& t) { if (t) { glDeleteTextures(1, &t); t = 0; } };
        del(genshinCircle); del(genshinPill); del(grillGrad);
        del(grass); del(rock); del(sand); del(snow); del(macro); del(water); del(plank);
        del(barkTree); del(barkBirch); del(barkAutumn); del(barkPine);
        del(leaf); del(needle); del(bushLeaf);
        del(waterNormal); del(splashRing); del(rainSplash);
        del(rainTex); del(snowTex); del(overcast); del(fireGlow); del(zSprite); del(craftTableTop);

        genshinCircle = BakeGenshinCircle(128);
        genshinPill = BakeGenshinPill(256, 64);
        grillGrad = BakeGrillGrad(128);

        grass = BakeGrass(256);
        rock = BakeRock(256);
        sand = BakeSand(256);
        snow = BakeSnow(256);
        macro = BakeMacro(128);
        water = BakeWater(256);
        plank = BakePlank(256);

        int tSz = ultra ? 512 : 256;
        barkTree = BakeBark(tSz, 0x6b4a2c, 0x301d0e, 0);
        barkBirch = BakeBark(tSz, 0xeae5d9, 0x24221e, 1);
        barkAutumn = BakeBark(tSz, 0x746d64, 0x3d3731, 0);
        barkPine = BakeBark(tSz, 0x7f4830, 0x31180d, 2);

        leaf = BakeLeafCanopyTex(tSz);
        needle = BakePineNeedleTex(tSz);
        bushLeaf = BakeBushLeafTex(128);

        waterNormal = BakeWaterNormal(256);
        splashRing = BakeSplashRing(64);
        rainSplash = BakeRainSplash(32);
        rainTex = BakeRainTex(16, 64);
        snowTex = BakeSnowTex(32);
        overcast = BakeOvercastTex(128);
        fireGlow = BakeFireGlow(64);
        zSprite = BakeZSprite(32);
        craftTableTop = BakeCraftTableTop();

        BuildIcons();
        BuildGenshinSkillIcons();
        ready = true;
    }

    void BuildAll(bool ultra = true) {
        DestroyAll();
        BuildWorldTextures(ultra);
    }

    void SetTreeDetail(bool ultra) {
        if (!ready || hiTreeTex == ultra) return;
        hiTreeTex = ultra;
        auto del = [](GLuint& t) { if (t) { glDeleteTextures(1, &t); t = 0; } };
        del(barkTree); del(barkBirch); del(barkAutumn); del(barkPine);
        del(leaf); del(needle);
        int tSz = ultra ? 512 : 128;
        barkTree = BakeBark(tSz, 0x6b4a2c, 0x301d0e, 0);
        barkBirch = BakeBark(tSz, 0xeae5d9, 0x24221e, 1);
        barkAutumn = BakeBark(tSz, 0x746d64, 0x3d3731, 0);
        barkPine = BakeBark(tSz, 0x7f4830, 0x31180d, 2);
        leaf = BakeLeafCanopyTex(tSz);
        needle = BakePineNeedleTex(tSz);
    }

    void DestroyAll() {
        auto del = [](GLuint& t) { if (t) { glDeleteTextures(1, &t); t = 0; } };
        del(white); del(rounded); del(circle); del(genshinCircle); del(genshinPill); del(lostboyBtn); del(grillGrad);
        del(grass); del(rock); del(sand); del(snow); del(macro); del(water); del(plank);
        del(barkTree); del(barkBirch); del(barkAutumn); del(barkPine);
        del(leaf); del(needle); del(bushLeaf);
        del(waterNormal); del(circleSoft); del(splashRing); del(rainSplash);
        del(rainTex); del(snowTex); del(overcast); del(fireGlow); del(zSprite); del(craftTableTop);
        for (auto& kv : icons) if (kv.second) glDeleteTextures(1, &kv.second);
        icons.clear();
        for (auto& kv : uiIcons) if (kv.second) glDeleteTextures(1, &kv.second);
        uiIcons.clear();
        ready = false;
    }

    // Load anti-aliased web SVG UI icon atlas ("UICO" binary pack) without altering 16x16 pixel item icons.
    bool LoadUIIcons(const uint8_t* data, size_t size) {
        if (!data || size < 8 || std::memcmp(data, "UICO", 4) != 0) return false;
        size_t pos = 4;
        uint32_t count = 0;
        std::memcpy(&count, data + pos, 4); pos += 4;
        for (uint32_t i = 0; i < count; ++i) {
            if (pos + 6 > size) break;
            uint16_t klen = 0, w = 0, h = 0;
            std::memcpy(&klen, data + pos, 2); pos += 2;
            std::memcpy(&w, data + pos, 2); pos += 2;
            std::memcpy(&h, data + pos, 2); pos += 2;
            size_t pxBytes = size_t(w) * size_t(h) * 4u;
            if (pos + klen + pxBytes > size) break;
            std::string key(reinterpret_cast<const char*>(data + pos), klen);
            pos += klen;
            GLuint tid = UploadRGBA(data + pos, w, h, false, false, false);
            pos += pxBytes;
            if (tid) {
                auto old = uiIcons.find(key);
                if (old != uiIcons.end() && old->second) glDeleteTextures(1, &old->second);
                uiIcons[key] = tid;
            }
        }
        return !uiIcons.empty();
    }

    GLuint GetIcon(const std::string& id) const {
        auto it = icons.find(id);
        if (it != icons.end()) return it->second;
        auto h = icons.find("hand");
        return h != icons.end() ? h->second : white;
    }

    GLuint GetUIIcon(const std::string& id) const {
        auto it = uiIcons.find(id);
        if (it != uiIcons.end() && it->second) return it->second;
        return GetIcon(id);
    }

private:
    static uint32_t RGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
        return uint32_t(r) | (uint32_t(g) << 8) | (uint32_t(b) << 16) | (uint32_t(a) << 24);
    }
    static uint32_t HexRGBA(uint32_t hex, uint8_t a = 255) {
        return RGBA((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, a);
    }
    static void BlendPixel(uint32_t& dst, uint8_t r, uint8_t g, uint8_t b, float a) {
        if (a <= 0.0f) return;
        float k = Clamp01(a);
        uint8_t dr = dst & 0xFF, dg = (dst >> 8) & 0xFF, db = (dst >> 16) & 0xFF, da = (dst >> 24) & 0xFF;
        uint8_t nr = uint8_t(Lerp(float(dr), float(r), k));
        uint8_t ng = uint8_t(Lerp(float(dg), float(g), k));
        uint8_t nb = uint8_t(Lerp(float(db), float(b), k));
        uint8_t na = uint8_t(std::min(255.0f, da + k * (255.0f - da)));
        dst = RGBA(nr, ng, nb, na);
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

    static float PeriodicFBM(float u, float v, int basePeriod, int oct, uint32_t sd) {
        float r = 0, a = 0.5f, t = 0, f = 1.0f;
        for (int i = 0; i < oct; ++i) {
            r += a * PeriodicN(u, v, basePeriod * f, sd + uint32_t(i) * 7u);
            t += a; a *= 0.5f; f *= 2.0f;
        }
        return r / t;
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

    static GLuint BakeGenshinCircle(int s) {
        std::vector<uint32_t> p(s * s, 0);
        float c = s * 0.5f - 0.5f, R = s * 0.5f - 3.0f;
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float dx = x - c, dy = y - c;
            float d = std::sqrt(dx * dx + dy * dy);
            uint32_t col = 0;
            // Subtle dark outer ambient shadow halo
            if (d < R + 2.6f && d >= R) {
                float sa = Clamp01((R + 2.6f - d) / 2.6f) * 0.48f;
                BlendPixel(col, 6, 10, 16, sa);
            }
            if (d < R + 0.8f) {
                float cov = Clamp01(R + 0.8f - d);
                float rimT = Clamp01((R - 0.6f - std::abs(d - (R - 1.6f))) * 1.3f);
                float vGrad = Lerp(1.12f, 0.86f, float(y) / float(s));
                float bgA = 0.62f + 0.14f * Clamp01(d / R);
                BlendPixel(col, uint8_t(16 * vGrad), uint8_t(21 * vGrad), uint8_t(31 * vGrad), bgA * cov);
                // Soft inner secondary hairline accent at 83% radius
                float inRing = Clamp01(1.0f - std::abs(d - R * 0.83f) * 1.4f);
                if (inRing > 0.0f) BlendPixel(col, 238, 222, 178, inRing * 0.28f * cov);
                // Crisp outer champagne gold rim gradient
                float goldTop = 1.0f - 0.22f * (float(y) / float(s));
                BlendPixel(col, uint8_t(245 * goldTop), uint8_t(224 * goldTop), uint8_t(166 * goldTop), rimT * 0.94f * cov);
            }
            // Four delicate Genshin 4-point cardinal diamond accents on ring
            for (int k = 0; k < 4; ++k) {
                float a = k * kPi * 0.5f;
                float sx = c + std::cos(a) * (R - 1.5f), sy = c + std::sin(a) * (R - 1.5f);
                float dm = std::abs(x - sx) + std::abs(y - sy);
                if (dm < 3.6f) {
                    BlendPixel(col, 255, 244, 208, Clamp01((3.6f - dm) / 1.4f));
                }
            }
            p[y * s + x] = col;
        }
        return UploadRGBA(p.data(), s, s, false, false);
    }

    static GLuint BakeGenshinPill(int w, int h) {
        std::vector<uint32_t> p(w * h, 0);
        float rad = h * 0.5f - 2.0f;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            float dx = std::max({0.0f, (rad + 1.5f) - x, float(x) - (w - rad - 2.5f)});
            float dy = std::abs(y - (h * 0.5f - 0.5f));
            float d = std::sqrt(dx * dx + dy * dy);
            uint32_t col = 0;
            if (d < rad + 1.8f) {
                float cov = Clamp01(rad + 1.2f - d);
                float vGrad = Lerp(1.10f, 0.85f, float(y) / float(h));
                BlendPixel(col, uint8_t(15 * vGrad), uint8_t(20 * vGrad), uint8_t(30 * vGrad), 0.74f * cov);
                float sheen = Clamp01((h * 0.35f - y) / (h * 0.35f));
                if (sheen > 0.0f && d < rad - 2.0f) BlendPixel(col, 255, 248, 225, sheen * 0.06f * cov);
                float rim = Clamp01((1.6f - std::abs(d - (rad - 1.2f))) * 1.4f);
                if (rim > 0.0f) BlendPixel(col, 238, 217, 162, rim * 0.90f * cov);
            }
            p[y * w + x] = col;
        }
        return UploadRGBA(p.data(), w, h, false, false);
    }

    // Yellow-bluish LostBoy metallic crest button matching winged-sword logo
    static GLuint BakeLostBoyBtn(int w, int h) {
        std::vector<uint32_t> p(w * h, 0);
        float rad = 11.0f;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            float dx = std::max({0.0f, (rad + 2.5f) - x, float(x) - (w - rad - 3.5f)});
            float dy = std::max({0.0f, (rad + 2.5f) - y, float(y) - (h - rad - 3.5f)});
            float d = std::sqrt(dx * dx + dy * dy);
            uint32_t col = 0;
            if (d < rad + 2.6f && d >= rad) {
                float sa = Clamp01((rad + 2.6f - d) / 2.6f) * 0.48f;
                BlendPixel(col, 4, 10, 20, sa);
            }
            if (d < rad + 1.0f) {
                float cov = Clamp01(rad + 1.0f - d);
                float u = float(x) / float(w - 1);
                float v = float(y) / float(h - 1);
                // Smooth royal-cerulean blue core blending into warm sunlit gold gleam on diagonal edges
                float diag = Clamp01(u * 0.65f + (1.0f - v) * 0.55f);
                uint8_t br = uint8_t(Lerp(18.0f, 52.0f, diag));
                uint8_t bg = uint8_t(Lerp(64.0f, 128.0f, diag));
                uint8_t bb = uint8_t(Lerp(112.0f, 172.0f, diag));
                // Warm golden-yellow lower-mid sweep for unmistakably yellow-bluish logo harmony
                float goldSweep = Clamp01(1.0f - std::abs(v - 0.82f) * 2.4f) * (0.28f + 0.14f * u);
                br = uint8_t(Lerp(float(br), 226.0f, goldSweep));
                bg = uint8_t(Lerp(float(bg), 178.0f, goldSweep));
                bb = uint8_t(Lerp(float(bb), 68.0f,  goldSweep * 0.75f));
                BlendPixel(col, br, bg, bb, 0.90f * cov);

                // Upper luminous cyan-gold bevel sheen
                float sheen = Clamp01((0.40f - v) / 0.40f);
                if (sheen > 0.0f && d < rad - 1.5f) {
                    BlendPixel(col, 245, 232, 168, sheen * 0.16f * cov);
                }
                // Crisp outer metallic champagne-gold / yellow-cyan rim
                float rim = Clamp01((1.8f - std::abs(d - (rad - 1.1f))) * 1.4f);
                if (rim > 0.0f) {
                    float warm = 0.55f + 0.45f * std::sin(u * kPi);
                    BlendPixel(col, uint8_t(Lerp(232.0f, 250.0f, warm)), uint8_t(Lerp(192.0f, 218.0f, warm)), uint8_t(Lerp(88.0f, 118.0f, warm)), rim * 0.96f * cov);
                }
                // Subtle inner cyan hairline accent
                float inRim = Clamp01((1.1f - std::abs(d - (rad - 3.6f))) * 1.6f);
                if (inRim > 0.0f) BlendPixel(col, 88, 218, 255, inRim * 0.34f * cov);
            }
            p[y * w + x] = col;
        }
        return UploadRGBA(p.data(), w, h, false, false);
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

    // Remade organic forest turf: rich humus soil + mossy clumps + layered curved meadow blades + wildflowers
    static GLuint BakeGrass(int n) {
        std::vector<float> H(n * n), R(n * n), G(n * n), B(n * n);
        for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
            float u = i / float(n), v = j / float(n);
            int idx = j * n + i;
            float nCoarse = PeriodicFBM(u, v, 4, 4, 511);
            float nMoss = PeriodicFBM(u + 0.17f, v - 0.11f, 8, 3, 517);
            float nGrain = PeriodicFBM(u, v, 32, 2, 521);
            float grit = Hash2(i, j, 523);
            float hh = nCoarse * 0.45f + nMoss * 0.30f + nGrain * 0.20f + grit * 0.05f;
            float moss = Clamp01((nMoss - 0.38f) * 2.4f);
            float loam = Clamp01((nCoarse - 0.30f) * 2.1f);
            float r = Lerp(64.0f, 88.0f, loam) * (1.0f - moss * 0.25f) + (grit - 0.5f) * 14.0f;
            float g = Lerp(52.0f, 114.0f, loam) + moss * 24.0f + (grit - 0.5f) * 12.0f;
            float b = Lerp(30.0f, 44.0f, loam) * (1.0f - moss * 0.20f) + (grit - 0.5f) * 8.0f;
            H[idx] = hh; R[idx] = r; G[idx] = g; B[idx] = b;
        }
        std::vector<uint32_t> p(n * n);
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            int i = y * n + x;
            int xm = (x + n - 1) % n, xp = (x + 1) % n;
            int ym = (y + n - 1) % n, yp = (y + 1) % n;
            float g = ((H[ym * n + xm] + H[y * n + xm] * 0.5f + H[ym * n + x] * 0.5f) -
                       (H[yp * n + xp] + H[y * n + xp] * 0.5f + H[yp * n + x] * 0.5f)) * 2.4f;
            float sh = 1.0f + Clamp(g, -0.35f, 0.35f);
            p[i] = RGBA(uint8_t(Clamp(R[i] * sh, 0, 255)), uint8_t(Clamp(G[i] * sh, 0, 255)), uint8_t(Clamp(B[i] * sh, 0, 255)), 255);
        }
        Mulberry rng(1777u);
        const uint8_t pal[3][3][3] = {
            {{46, 102, 34}, {62, 122, 40}, {78, 138, 46}},
            {{84, 152, 48}, {108, 174, 54}, {126, 188, 60}},
            {{138, 198, 66}, {168, 214, 78}, {190, 224, 92}}
        };
        const int cnt[3] = {1500, 1650, 1200};
        for (int L = 0; L < 3; ++L) {
            for (int q = 0; q < cnt[L]; ++q) {
                float px = rng.Next() * n, py = rng.Next() * n;
                float r = 1.8f + rng.Next() * 2.4f + L * 0.25f;
                float ang = rng.Next() * kTau;
                float ca = std::cos(ang), sa = std::sin(ang);
                const uint8_t* c = pal[L][rng.RangeInt(0, 3)];
                int radI = int(std::ceil(r)) + 2;
                for (int dy = -radI; dy <= radI; ++dy) for (int dx = -radI; dx <= radI; ++dx) {
                    int x = ((int(std::floor(px)) + dx) % n + n) % n;
                    int y = ((int(std::floor(py)) + dy) % n + n) % n;
                    float lx = dx * ca + dy * sa, ly = (-dx * sa + dy * ca) / 0.72f;
                    float d2 = (lx * lx + ly * ly) / (r * r);
                    if (d2 <= 1.0f) {
                        float hl = Clamp01((-lx - ly * 0.7f) / (r * 1.4f));
                        uint8_t cr = uint8_t(Lerp(c[0], 238.0f, hl * 0.28f));
                        uint8_t cg = uint8_t(Lerp(c[1], 248.0f, hl * 0.28f));
                        uint8_t cb = uint8_t(Lerp(c[2], 150.0f, hl * 0.22f));
                        BlendPixel(p[y * n + x], cr, cg, cb, Clamp01((1.0f - d2) * 2.3f) * 0.90f);
                    }
                }
            }
        }
        // Subtle clover & pebble flecks
        for (int f = 0; f < 95; ++f) {
            int fx = rng.RangeInt(0, n), fy = rng.RangeInt(0, n);
            bool gold = rng.Next() < 0.35f;
            BlendPixel(p[fy * n + fx], gold ? 228 : 225, gold ? 210 : 235, gold ? 105 : 210, 0.85f);
            BlendPixel(p[fy * n + ((fx + 1) % n)], gold ? 210 : 205, gold ? 190 : 220, gold ? 88 : 195, 0.55f);
        }
        return UploadRGBA(p.data(), n, n, true, true);
    }

    // Emboss height into sharp natural relief shading
    static GLuint BakeEmbossed(int n, float k, const std::vector<float>& H, const std::vector<float>& R,
                               const std::vector<float>& G, const std::vector<float>& B) {
        std::vector<uint32_t> p(n * n);
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            int i = y * n + x;
            int xm = (x + n - 1) % n, xp = (x + 1) % n;
            int ym = (y + n - 1) % n, yp = (y + 1) % n;
            float g = ((H[ym * n + xm] + H[y * n + xm] * 0.5f + H[ym * n + x] * 0.5f) -
                       (H[yp * n + xp] + H[y * n + xp] * 0.5f + H[yp * n + x] * 0.5f)) * k;
            float sh = 1.0f + Clamp(g, -0.48f, 0.48f);
            p[i] = RGBA(uint8_t(Clamp(R[i] * sh, 0, 255)),
                        uint8_t(Clamp(G[i] * sh, 0, 255)),
                        uint8_t(Clamp(B[i] * sh, 0, 255)), 255);
        }
        return UploadRGBA(p.data(), n, n, true, true);
    }

    // Remade granite + slate cliff fractures + mineral quartz veins + mossy crevices
    static GLuint BakeRock(int n) {
        std::vector<float> H(n * n), R(n * n), G(n * n), B(n * n);
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            float u = x / float(n), v = y / float(n);
            int i = y * n + x;
            float warpX = PeriodicFBM(u, v, 3, 3, 211);
            float warpY = PeriodicFBM(u + 0.4f, v + 0.2f, 4, 3, 212);
            float strata = PeriodicFBM(u + warpX * 0.14f, v * 1.4f + warpY * 0.28f, 4, 4, 213);
            float fissureA = std::max(0.0f, (1.0f - std::abs(2.0f * PeriodicFBM(u + warpX * 0.12f, v, 6, 4, 214) - 1.0f) - 0.87f) * 9.5f);
            float fissureB = std::max(0.0f, (1.0f - std::abs(2.0f * PeriodicFBM(u, v + warpY * 0.12f, 9, 3, 215) - 1.0f) - 0.90f) * 11.0f);
            float crack = std::min(1.0f, fissureA + fissureB * 0.7f);
            float fine = PeriodicFBM(u, v, 24, 3, 216);
            float spark = Hash2(x, y, 217) > 0.994f ? 1.0f : 0.0f;
            float hh = strata * 0.65f + fine * 0.35f - crack * 0.72f;
            float t = Clamp01(hh * 1.25f + 0.08f);
            float r = Lerp(72.0f, 178.0f, t), g = Lerp(68.0f, 172.0f, t), b = Lerp(64.0f, 162.0f, t);
            float warm = PeriodicFBM(u, v, 3, 2, 218);
            r += warm * 24.0f; g += warm * 12.0f; b -= warm * 6.0f;
            float moss = PeriodicFBM(u + 0.3f, v - 0.2f, 7, 3, 219);
            if (moss > 0.65f && strata < 0.56f) {
                float mk = Clamp01((moss - 0.65f) * 4.5f);
                r = Lerp(r, 98.0f, mk); g = Lerp(g, 134.0f, mk); b = Lerp(b, 72.0f, mk);
            }
            if (spark > 0.5f) { r = 240; g = 238; b = 232; }
            if (crack > 0.0f) {
                float dk = Clamp01(crack) * 0.78f;
                r *= 1.0f - dk; g *= 1.0f - dk; b *= 1.0f - dk;
            }
            H[i] = hh; R[i] = r; G[i] = g; B[i] = b;
        }
        return BakeEmbossed(n, 3.2f, H, R, G, B);
    }

    // Remade coastal wind-rippled beach sand + shell/quartz flecks + grain micro-relief
    static GLuint BakeSand(int n) {
        std::vector<float> H(n * n), R(n * n), G(n * n), B(n * n);
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            float u = x / float(n), v = y / float(n);
            int i = y * n + x;
            float wv = PeriodicFBM(u, v, 3, 3, 321);
            float ph = v * 9.0f + u * 2.0f + wv * 1.5f;
            float rr = std::pow(std::sin(ph * kTau) * 0.5f + 0.5f, 1.85f);
            float fine = PeriodicFBM(u, v, 40, 2, 323);
            float gr = Hash2(x, y, 324);
            float hh = rr * 0.52f + fine * 0.34f + gr * 0.14f;
            float t = Clamp01(hh * 1.15f);
            float r = Lerp(174.0f, 244.0f, t) + (gr - 0.5f) * 16.0f;
            float g = Lerp(142.0f, 218.0f, t) + (gr - 0.5f) * 14.0f;
            float b = Lerp(98.0f, 172.0f, t) + (gr - 0.5f) * 11.0f;
            float speck = Hash2(x, y, 325);
            if (speck > 0.997f) { r = 250; g = 246; b = 236; } // pale shell shard
            else if (speck < 0.004f) { r = 82; g = 66; b = 50; } // tiny pebble
            H[i] = hh; R[i] = r; G[i] = g; B[i] = b;
        }
        return BakeEmbossed(n, 2.5f, H, R, G, B);
    }

    // Remade windswept sastrugi snow ridges + icy blue shadow troughs
    static GLuint BakeSnow(int n) {
        std::vector<float> H(n * n), R(n * n), G(n * n), B(n * n);
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            float u = x / float(n), v = y / float(n);
            int i = y * n + x;
            float ridge = PeriodicFBM(u * 0.6f, v * 2.2f, 4, 4, 431);
            float fine = PeriodicFBM(u, v, 28, 2, 432);
            float hh = ridge * 0.72f + fine * 0.28f;
            float t = Clamp01(hh * 1.25f);
            bool sp = Hash2(x, y, 433) > 0.994f;
            H[i] = hh;
            R[i] = sp ? 255.0f : Lerp(204.0f, 248.0f, t);
            G[i] = sp ? 255.0f : Lerp(220.0f, 251.0f, t);
            B[i] = sp ? 255.0f : Lerp(244.0f, 255.0f, t);
        }
        return BakeEmbossed(n, 2.0f, H, R, G, B);
    }

    static GLuint BakeMacro(int s) {
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            uint8_t c = uint8_t(Clamp01(PeriodicFBM(u, v, 4, 4, 61) * 1.3f - 0.08f) * 255.0f);
            p[y * s + x] = RGBA(c, c, c);
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakeCraftTableTop() {
        uint32_t px[16 * 16];
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                bool rim = (x == 0 || x == 15 || y == 0 || y == 15);
                bool seam = (x == 1 || x == 14 || y == 1 || y == 14);
                bool grid = (!rim && ((x - 2) % 4 == 0 || (y - 2) % 4 == 0));
                uint32_t col = 0xba8248;
                if (rim) col = 0x6b4322;
                else if (seam) col = 0x8b582e;
                else if (grid) col = 0x523117;
                else col = ((x + y) & 1) ? 0xc28a4f : 0xb37c42;
                px[y * 16 + x] = HexRGBA(col, 255);
            }
        }
        return UploadRGBA(px, 16, 16, false, false, true);
    }

    // Sharp caustic light filaments matching waterFn (script.js:44-46)
    static GLuint BakeWater(int n) {
        std::vector<uint32_t> p(n * n);
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            float u = x / float(n), v = y / float(n);
            float a = PeriodicFBM(u, v, 4, 3, 41);
            float b = PeriodicFBM(u + a * 0.15f, v + a * 0.1f, 6, 3, 42);
            float c = std::pow(1.0f - std::abs(2.0f * b - 1.0f), 9.0f);
            float c2 = std::pow(1.0f - std::abs(2.0f * PeriodicFBM(u + 0.3f, v - b * 0.12f, 9, 2, 43) - 1.0f), 12.0f);
            float d = PeriodicFBM(u, v, 3, 3, 44);
            float l = Clamp01(c * 1.3f + c2 * 0.5f);
            uint8_t r = uint8_t(Lerp(Lerp(24.0f, 64.0f, d), 235.0f, l));
            uint8_t g = uint8_t(Lerp(Lerp(112.0f, 170.0f, d), 245.0f, l));
            uint8_t bl = uint8_t(Lerp(Lerp(172.0f, 204.0f, d), 250.0f, l));
            p[y * n + x] = RGBA(r, g, bl, 255);
        }
        return UploadRGBA(p.data(), n, n, true, true);
    }

    // Wood planks with seams + nails + wood grain matching PLK (script.js:767-769)
    static GLuint BakePlank(int s) {
        std::vector<uint32_t> p(s * s);
        int bw = s / 4;
        for (int y = 0; y < s; ++y) {
            int plankIdx = y / bw;
            float baseL = 175.0f + Hash2(plankIdx, 11, 601) * 55.0f;
            bool seamH = (y % bw) <= 2;
            for (int x = 0; x < s; ++x) {
                float u = x / float(s), v = y / float(s);
                float grain = PeriodicFBM(u * 0.5f, v * 4.0f, 16, 2, 605 + uint32_t(plankIdx));
                float k = seamH ? 0.35f : (0.85f + (grain - 0.5f) * 0.32f);
                if ((x + plankIdx * 83) % (s / 2) <= 1) k = 0.35f;
                p[y * s + x] = RGBA(uint8_t(Clamp(baseL * k, 0, 255)),
                                    uint8_t(Clamp(baseL * 0.94f * k, 0, 255)),
                                    uint8_t(Clamp(baseL * 0.85f * k, 0, 255)));
            }
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakeBark(int s, uint32_t hexA, uint32_t hexB, int style) {
        Vec4 ca = HexColor(hexA), cb = HexColor(hexB);
        std::vector<float> H(s * s), R(s * s), G(s * s), B(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            int i = y * s + x;
            float h = 0.5f; Vec4 c = ca;
            if (style == 1) {
                // Peeling silvery white Birch bark with horizontal curling charcoal scars & papery flecks
                float band = PeriodicFBM(u * 0.35f, v * 5.0f, 12, 3, 701);
                float spot = PeriodicFBM(u * 1.2f, v * 3.5f, 18, 2, 703);
                float curl = PeriodicN(u, v * 10.0f, 24, 706);
                float k = (band < 0.28f && spot > 0.34f) ? 0.88f : ((curl < 0.16f) ? 0.25f : Hash2(x, y, 704) * 0.08f);
                c = LerpColor(ca, cb, k);
                h = 1.0f - k * 0.65f;
            } else if (style == 2) {
                // Plated puzzle-piece Pine bark scales
                float wx = PeriodicFBM(u, v, 6, 2, 715);
                float scale = PeriodicFBM(u + wx * 0.06f, v * 0.6f, 10, 3, 717);
                float crack = std::max(0.0f, 1.0f - std::abs(2.0f * scale - 1.0f) * 3.2f);
                h = 0.3f + crack * 0.7f + PeriodicN(u, v, 32, 719) * 0.15f;
                c = LerpColor(cb, ca, Clamp01(h));
            } else {
                // Deeply furrowed vertical diamond Oak/Autumn bark ridges with mossy crevice touch
                float warp = PeriodicFBM(u * 2.0f, v * 0.45f, 12, 3, 709);
                float furrow = std::abs(std::sin((u * 9.0f + warp * 1.6f) * kPi));
                float sub = PeriodicFBM(u * 3.0f, v * 0.9f, 24, 2, 711);
                h = Clamp01(std::pow(furrow, 0.75f) * 0.74f + sub * 0.26f);
                c = LerpColor(cb, ca, h);
                if (h < 0.28f) { c = LerpColor(c, HexColor(0x3a4d22), 0.28f * (1.0f - h / 0.28f)); }
            }
            H[i] = h; R[i] = c.x * 255.0f; G[i] = c.y * 255.0f; B[i] = c.z * 255.0f;
        }
        return BakeEmbossed(s, style == 1 ? 1.8f : 3.0f, H, R, G, B);
    }

    // Lush cluster of overlapping veined oval leaf blades matching leafT() (script.js:158-165)
    // Clustered serrated woodland leaves with translucent mid-vein highlight
    static GLuint BakeLeafCanopyTex(int s) {
        std::vector<uint32_t> p(s * s, 0);
        Mulberry rng(193u + uint32_t(s));
        float L0 = s * 0.165f;
        int N = std::min(620, std::max(160, int(std::round(s * s / (L0 * L0) * 4.4f))));
        for (int q = 0; q < N; ++q) {
            float t = q / float(N);
            float a = rng.Next() * kTau;
            float rr = std::sqrt(rng.Next()) * (s * 0.48f - L0 * 0.45f);
            float px = s * 0.5f + std::cos(a) * rr, py = s * 0.5f + std::sin(a) * rr;
            float ang = a + kHalfPi * 0.72f + (rng.Next() - 0.5f) * 2.1f;
            float ca = std::cos(ang), sa = std::sin(ang);
            float Lh = L0 * (0.72f + rng.Next() * 0.48f), W = Lh * 0.46f;
            float l = std::min(255.0f, 118.0f + rng.Next() * 52.0f + t * 88.0f);
            int radI = int(std::ceil(Lh * 0.65f)) + 1;
            for (int dy = -radI; dy <= radI; ++dy) for (int dx = -radI; dx <= radI; ++dx) {
                int ix = int(std::round(px)) + dx, iy = int(std::round(py)) + dy;
                if (ix < 0 || ix >= s || iy < 0 || iy >= s) continue;
                float lx = dx * ca + dy * sa, ly = -dx * sa + dy * ca;
                float ny = ly / (Lh * 0.5f);
                float serr = 1.0f + 0.08f * std::sin(ny * 18.0f);
                float profile = std::max(0.05f, (1.0f - ny * ny) * (1.0f - 0.16f * ny)) * serr;
                float nx = lx / (W * std::sqrt(profile));
                float d = nx * nx + ny * ny;
                if (d <= 1.0f) {
                    float vein = std::sin(std::abs(nx) * 9.0f - ny * 5.0f) * 0.06f;
                    float grad = Clamp01(0.72f + 0.34f * (-ny * 0.5f + 0.5f) + vein);
                    uint8_t cr = uint8_t(Clamp(l * grad * 0.96f, 0, 255));
                    uint8_t cg = uint8_t(Clamp(l * grad * 1.04f, 0, 255));
                    uint8_t cb = uint8_t(Clamp(l * grad * 0.82f, 0, 255));
                    if (d > 0.80f) { cr = uint8_t(cr * 0.42f); cg = uint8_t(cg * 0.44f); cb = uint8_t(cb * 0.40f); }
                    else if (std::abs(lx) < std::max(0.7f, s * 0.0045f) && ny > -0.82f && ny < 0.85f) {
                        cr = uint8_t(std::min(255.0f, cr * 1.18f)); cg = uint8_t(std::min(255.0f, cg * 1.20f));
                    }
                    p[iy * s + ix] = RGBA(cr, cg, cb, 255);
                }
            }
        }
        return UploadRGBA(p.data(), s, s, false, true);
    }

    // Layered alpine pine bough with tufted needles & sunlit spruce tips
    static GLuint BakePineNeedleTex(int s) {
        std::vector<uint32_t> p(s * s, 0);
        Mulberry rng(137u + uint32_t(s));
        auto drawLine = [&](float x0, float y0, float x1, float y1, float lw, uint8_t r, uint8_t g, uint8_t b) {
            float dx = x1 - x0, dy = y1 - y0, L = std::hypot(dx, dy);
            int steps = std::max(2, int(std::ceil(L)));
            int rw = int(std::ceil(lw));
            for (int k = 0; k <= steps; ++k) {
                float u = k / float(steps);
                int cx = int(std::round(x0 + dx * u)), cy = int(std::round(y0 + dy * u));
                for (int oy = -rw; oy <= rw; ++oy) for (int ox = -rw; ox <= rw; ++ox) {
                    if (ox * ox + oy * oy > lw * lw) continue;
                    int ix = cx + ox, iy = cy + oy;
                    if (ix >= 0 && ix < s && iy >= 0 && iy < s) p[iy * s + ix] = RGBA(r, g, b, 255);
                }
            }
        };
        float lw = std::max(1.5f, s * 0.011f);
        drawLine(s * 0.5f, s * 0.99f, s * 0.5f, s * 0.05f, lw * 1.2f, 108, 82, 54);
        int n = std::max(44, int(std::round(s / (lw * 0.72f))));
        for (int i = 0; i < n; ++i) {
            float t = i / float(n);
            float y = s * (0.97f - 0.91f * t);
            float w = s * 0.46f * std::pow(1.0f - t, 0.52f) * std::min(1.0f, 0.30f + t * 3.2f);
            for (int sd = -1; sd <= 1; sd += 2) {
                for (int k = 0; k < 3; ++k) {
                    float len = w * (0.45f + rng.Next() * 0.55f);
                    float tipGlow = 0.88f + 0.12f * t;
                    float v = (128.0f + rng.Next() * 114.0f) * tipGlow;
                    drawLine(s * 0.5f, y + (rng.Next() - 0.5f) * lw,
                             s * 0.5f + sd * len, y - len * (0.28f + rng.Next() * 0.38f),
                             lw * 0.62f, uint8_t(Clamp(v * 0.90f, 0, 255)), uint8_t(Clamp(v * 1.02f, 0, 255)), uint8_t(Clamp(v * 0.86f, 0, 255)));
                }
            }
        }
        return UploadRGBA(p.data(), s, s, false, true);
    }

    // Crisp single pointed leaf with midrib & veins matching bushLeafT (script.js:171-177)
    static GLuint BakeBushLeafTex(int s) {
        std::vector<uint32_t> p(s * s, 0);
        for (int iy = 0; iy < s; ++iy) for (int ix = 0; ix < s; ++ix) {
            float ny = (iy / float(s) - 0.5f) * 2.0f; // -1..1
            float profile = std::max(0.0f, std::cos(ny * 1.48f)) * (1.0f - ny * 0.18f);
            float nx = (ix / float(s) - 0.5f) * 2.0f / std::max(0.02f, profile);
            if (std::abs(nx) < 0.92f && std::abs(ny) < 0.96f) {
                float rib = std::abs(ix - s * 0.5f) < 1.5f ? 0.7f : 1.0f;
                float vein = std::fmod(std::abs(iy - std::abs(ix - s * 0.5f) * 0.85f), s * 0.14f) < 1.2f ? 0.82f : 1.0f;
                float n = 0.85f + 0.15f * Hash2(ix, iy, 821);
                uint8_t c = uint8_t(Clamp01((0.92f - 0.12f * std::abs(ny)) * rib * vein * n) * 255.0f);
                p[iy * s + ix] = RGBA(c, c, c, 255);
            }
        }
        return UploadRGBA(p.data(), s, s, false, true);
    }

    static GLuint BakeWaterNormal(int s) {
        std::vector<float> h(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            h[y * s + x] = PeriodicFBM(u, v, 6, 5, 71) * 0.8f + PeriodicFBM(u + 0.2f, v - 0.1f, 16, 3, 72) * 0.5f;
        }
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float hx0 = h[y * s + ((x - 1 + s) % s)], hx1 = h[y * s + ((x + 1) % s)];
            float hy0 = h[((y - 1 + s) % s) * s + x], hy1 = h[((y + 1) % s) * s + x];
            Vec3 n = Vec3{(hx0 - hx1) * 9.0f, (hy0 - hy1) * 9.0f, 1.0f}.Normalized();
            p[y * s + x] = RGBA(uint8_t((n.x * 0.5f + 0.5f) * 255),
                                uint8_t((n.y * 0.5f + 0.5f) * 255),
                                uint8_t((n.z * 0.5f + 0.5f) * 255));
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

    // Crisp horizontal expanding ring matching Three RingGeometry(.4, .5)
    static GLuint BakeSplashRing(int s) {
        std::vector<uint32_t> p(s * s);
        float c = s * 0.5f - 0.5f;
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float d = std::sqrt((x - c) * (x - c) + (y - c) * (y - c)) / (s * 0.5f);
            float a = SmoothStep(0.68f, 0.79f, d) * (1.0f - SmoothStep(0.86f, 0.96f, d));
            p[y * s + x] = RGBA(230, 247, 255, uint8_t(Clamp01(a) * 255));
        }
        return UploadRGBA(p.data(), s, s, false, false);
    }

    // Elliptical ground/water rain splash crown matching spTx (script.js:1394)
    static GLuint BakeRainSplash(int s) {
        std::vector<uint32_t> p(s * s, 0);
        float c = s * 0.5f;
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float dx = (x - c) / (s * 0.34f), dy = (y - c) / (s * 0.22f);
            float r = std::sqrt(dx * dx + dy * dy);
            float ring = std::exp(-((r - 1.0f) * (r - 1.0f)) / 0.08f) * 0.9f;
            float dot = std::sqrt((x - c) * (x - c) + (y - (c - 1.0f)) * (y - (c - 1.0f))) < 2.1f ? 0.7f : 0.0f;
            uint8_t a = uint8_t(Clamp01(std::max(ring, dot)) * 255);
            p[y * s + x] = RGBA(220, 238, 255, a);
        }
        return UploadRGBA(p.data(), s, s, false, false);
    }

    // Tapered raindrop streak matching bead/taper tex (script.js:1361-1365)
    static GLuint BakeRainTex(int w, int h) {
        std::vector<uint32_t> p(w * h, 0);
        for (int y = 0; y < h; ++y) {
            float v = y / float(h - 1);
            float hw = Lerp(1.5f, 4.5f, v) * (1.0f - SmoothStep(0.86f, 1.0f, v) * 0.6f);
            for (int x = 0; x < w; ++x) {
                float d = std::abs(x - w * 0.5f) / std::max(0.5f, hw);
                if (d < 1.0f) {
                    float a = SmoothStep(0.0f, 0.72f, v) * (1.0f - d * d) * Lerp(0.55f, 0.96f, v);
                    p[y * w + x] = RGBA(224, 238, 255, uint8_t(Clamp01(a) * 255));
                }
            }
        }
        return UploadRGBA(p.data(), w, h, false, false);
    }

    static GLuint BakeSnowTex(int s) {
        std::vector<uint32_t> p(s * s);
        float c = s * 0.5f - 0.5f;
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float dx = x - c, dy = y - c;
            float d = std::sqrt(dx * dx + dy * dy) / (s * 0.48f);
            float core = 1.0f - SmoothStep(0.0f, 1.0f, d);
            float ang = std::atan2(dy, dx);
            float spoke = std::pow(std::abs(std::cos(ang * 3.0f)), 14.0f) * (1.0f - SmoothStep(0.5f, 0.95f, d));
            p[y * s + x] = RGBA(255, 255, 255, uint8_t(Clamp01(std::max(core, spoke * 0.75f)) * 255));
        }
        return UploadRGBA(p.data(), s, s, false, false);
    }

    static GLuint BakeOvercastTex(int s) {
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            float n = PeriodicFBM(u, v, 4, 4, 941);
            uint8_t c = uint8_t(Clamp(175.0f + n * 75.0f, 0, 255));
            p[y * s + x] = RGBA(c, c, c, 255);
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    static GLuint BakeFireGlow(int s) {
        std::vector<uint32_t> p(s * s);
        float c = s * 0.5f - 0.5f;
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float d = std::sqrt((x - c) * (x - c) + (y - c) * (y - c)) / (s * 0.5f);
            float a = Clamp01(1.0f - d); a = a * a * 0.75f;
            p[y * s + x] = RGBA(255, 130, 35, uint8_t(a * 255));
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

    // ---- 32x32 HD Shaded Model-Matched Pixel-Art Icons -----------------
    struct PixelCanvas {
        static constexpr int S = 32;
        uint32_t buf[S * S]{};
        void Rect(uint32_t hex, int x, int y, int w = 1, int h = 1) {
            uint32_t col = HexRGBA(hex, 255);
            for (int py = y; py < y + h; ++py) {
                if (py < 0 || py >= S) continue;
                for (int px = x; px < x + w; ++px) {
                    if (px < 0 || px >= S) continue;
                    buf[py * S + px] = col;
                }
            }
        }
        void Disc(float cx, float cy, float rx, float ry, uint32_t hex) {
            uint32_t col = HexRGBA(hex, 255);
            for (int py = 0; py < S; ++py) for (int px = 0; px < S; ++px) {
                float dx = (px - cx) / std::max(0.5f, rx);
                float dy = (py - cy) / std::max(0.5f, ry);
                if (dx * dx + dy * dy <= 1.0f) buf[py * S + px] = col;
            }
        }
        void Line(int x0, int y0, int x1, int y1, uint32_t hex, int thick = 1) {
            int dx = std::abs(x1 - x0), dy = std::abs(y1 - y0);
            int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx - dy;
            int r0 = -(thick / 2), r1 = thick - 1 + r0;
            for (int g = 0; g < 128; ++g) {
                for (int oy = r0; oy <= r1; ++oy) for (int ox = r0; ox <= r1; ++ox) Rect(hex, x0 + ox, y0 + oy, 1, 1);
                if (x0 == x1 && y0 == y1) break;
                int e2 = 2 * e;
                if (e2 > -dy) { e -= dy; x0 += sx; }
                if (e2 < dx) { e += dx; y0 += sy; }
            }
        }
        void Blob(int cx, int cy, int rad, const uint32_t pal[4], uint32_t sd) {
            Mulberry rng(sd);
            for (int j = -rad; j <= rad; ++j) for (int i = -rad; i <= rad; ++i) {
                if (i * i + j * j > rad * rad + rad * 0.7f) continue;
                float l = (-i - j) / (rad * 1.45f) + (rng.Next() - 0.5f) * 0.42f;
                uint32_t c = l > 0.58f ? pal[3] : l > 0.14f ? pal[2] : l > -0.35f ? pal[1] : pal[0];
                Rect(c, cx + i, cy + j);
            }
        }
        GLuint Commit() const {
            uint32_t out[S * S];
            std::memcpy(out, buf, sizeof(out));
            uint32_t ol = HexRGBA(0x1c1418, 255);
            for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) {
                int idx = y * S + x;
                if ((buf[idx] >> 24) > 0) continue;
                bool edge = (x > 0 && (buf[idx - 1] >> 24) > 0) || (x < S - 1 && (buf[idx + 1] >> 24) > 0) ||
                            (y > 0 && (buf[idx - S] >> 24) > 0) || (y < S - 1 && (buf[idx + S] >> 24) > 0);
                if (edge) out[idx] = ol;
            }
            return UploadRGBA(out, S, S, false, false, true);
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
            int ox = (PixelCanvas::S - int(rows[0].size()) * 2) / 2;
            int oy = (PixelCanvas::S - int(rows.size()) * 2) / 2;
            for (int j = 0; j < int(rows.size()); ++j) {
                for (int i = 0; i < int(rows[j].size()); ++i) {
                    char ch = rows[j][i];
                    if (ch == 'x') r.Rect(col, ox + i * 2, oy + j * 2, 2, 2);
                    else if (ch == 's' || ch == 'a' || ch == 'h') r.Rect(col2, ox + i * 2, oy + j * 2, 2, 2);
                    else if (ch == 'b' || ch == 'w') r.Rect(col3, ox + i * 2, oy + j * 2, 2, 2);
                }
            }
        });
    }

    void BuildIcons() {
        // Logs with bark & inner growth rings
        MakeIcon("kayu", [](PixelCanvas& r) {
            r.Rect(0x6b4322, 4, 17, 22, 8); r.Rect(0x9a6234, 4, 18, 22, 3); r.Rect(0xc98b4b, 4, 18, 22, 1);
            r.Rect(0xdcb072, 23, 17, 5, 8); r.Rect(0xa87640, 25, 19, 2, 4);
            r.Rect(0x6b4322, 6, 7, 21, 8); r.Rect(0x9a6234, 6, 8, 21, 3); r.Rect(0xc98b4b, 6, 8, 21, 1);
            r.Rect(0xdcb072, 24, 7, 5, 8); r.Rect(0xa87640, 26, 9, 2, 4);
        });
        const uint32_t rockP[4] = {0x52525e, 0x767584, 0x9ea0b0, 0xcacbd6};
        MakeIcon("batu", [&](PixelCanvas& r) {
            r.Blob(15, 17, 9, rockP, 22);
            r.Blob(20, 19, 6, rockP, 29);
            r.Line(11, 16, 17, 21, 0x3b3a44, 1);
        });
        MakeIcon("serat", [](PixelCanvas& r) {
            for (int k = 0; k < 7; ++k) r.Line(7 + k * 3, 27, 11 + k * 2, 5, (k & 1) ? 0xc2d964 : 0x7da834, 2);
            r.Rect(0x9e6a26, 6, 15, 20, 4); r.Rect(0xc88e42, 6, 15, 20, 1);
        });
        MakeIcon("besi", [&](PixelCanvas& r) {
            r.Blob(16, 17, 10, rockP, 33);
            int sp[5][2] = {{9,13},{18,16},{13,21},{21,11},{16,9}};
            for (auto& s : sp) { r.Rect(0xb55e28, s[0], s[1], 4, 4); r.Rect(0xf09c5a, s[0], s[1], 2, 2); }
        });
        MakeIcon("beri", [](PixelCanvas& r) {
            r.Line(16, 4, 12, 12, 0x4b321b, 2);
            r.Rect(0x3a9a44, 14, 4, 9, 4); r.Rect(0x5ec956, 16, 5, 5, 2);
            r.Disc(10.5f, 19.0f, 5.0f, 5.0f, 0x2f4d8e); r.Disc(9.5f, 17.5f, 3.0f, 3.0f, 0x5276c8); r.Rect(0xdcf0ff, 8, 16, 2, 2);
            r.Disc(20.5f, 16.5f, 4.8f, 4.8f, 0x2f4d8e); r.Disc(19.5f, 15.0f, 2.8f, 2.8f, 0x5276c8); r.Rect(0xdcf0ff, 18, 14, 2, 2);
            r.Disc(15.5f, 23.0f, 5.0f, 5.0f, 0x29447e); r.Disc(14.5f, 21.5f, 3.0f, 3.0f, 0x4a6bb8); r.Rect(0xdcf0ff, 13, 20, 2, 2);
        });
        MakeIcon("matang", [](PixelCanvas& r) {
            const uint32_t mp[4] = {0x5a2a14, 0x8a4a24, 0xb8743a, 0xe0a060};
            r.Blob(12, 14, 8, mp, 5);
            r.Rect(0xf2efe9, 17, 19, 6, 4); r.Rect(0xffffff, 22, 22, 5, 5);
        });
        MakeIcon("kaktus", [](PixelCanvas& r) {
            r.Disc(16, 18, 6.5f, 9.5f, 0x3b9648);
            r.Disc(15, 17, 4.5f, 7.5f, 0x55bb5e);
            r.Rect(0x286e34, 12, 10, 2, 16); r.Rect(0x286e34, 18, 10, 2, 16);
            r.Disc(16, 7, 3.5f, 2.5f, 0xe8509a); r.Disc(16, 6, 1.8f, 1.5f, 0xf4d03f);
            r.Rect(0xb8f0b8, 9, 14, 2, 1); r.Rect(0xb8f0b8, 22, 18, 2, 1);
        });

        // 1:1 Model-Matched Weapons & Tools!
        // stillson_axe.glb -> charcoal steel head + bright cutting edge + wrapped mahogany shaft
        MakeIcon("kapak", [](PixelCanvas& r) {
            r.Line(6, 26, 23, 9, 0x5a3622, 3);
            r.Line(7, 25, 22, 10, 0x8c5c36, 1);
            r.Rect(0x3a2a24, 5, 24, 4, 4);
            // Wide dark-gunmetal axe poll & flaring silver cutting blade forward!
            for (int y = 4; y <= 16; ++y) {
                int x0 = 17 - (y / 4);
                int x1 = 26 + ((y > 6 && y < 14) ? 2 : 0);
                r.Rect(0x463d3d, x0, y, x1 - x0 - 2, 1);
                r.Rect(0x8e929c, x1 - 3, y, 2, 1);
                r.Rect(0xd8dde8, x1 - 1, y, 2, 1);
            }
            r.Rect(0x6c6668, 17, 8, 6, 4);
        });
        // pickaxe.glb -> curved iron/granite prongs + wood handle
        MakeIcon("beliung", [](PixelCanvas& r) {
            r.Line(6, 26, 23, 9, 0x6b4524, 3);
            r.Line(7, 25, 22, 10, 0x9b6b3a, 1);
            r.Line(10, 7, 24, 21, 0x86847e, 4);
            r.Line(11, 6, 25, 20, 0xc2c0b8, 2);
            r.Line(7, 9, 10, 7, 0xd8d8d0, 2);
            r.Line(24, 21, 22, 24, 0xd8d8d0, 2);
            r.Rect(0xd6d6d0, 20, 8, 5, 5);
        });
        // autumn_sword.glb -> warm bronze/amber leaf blade + gold crossguard!
        MakeIcon("pedang", [](PixelCanvas& r) {
            r.Line(5, 27, 10, 22, 0x4c2a19, 3);
            r.Rect(0xd99b44, 4, 25, 4, 4);
            r.Line(7, 19, 13, 25, 0xc97b38, 3);
            r.Line(10, 22, 26, 6, 0x964e2c, 4);
            r.Line(11, 21, 27, 5, 0xd4844e, 2);
            r.Line(12, 20, 27, 5, 0xf6c27a, 1);
        });
        // Knight Blue-Steel Broadsword
        MakeIcon("pedangB", [](PixelCanvas& r) {
            r.Line(5, 27, 10, 22, 0x263244, 3);
            r.Rect(0xe8c448, 4, 25, 4, 4);
            r.Line(7, 19, 13, 25, 0xd8a836, 3);
            r.Line(10, 22, 26, 6, 0x6c88ac, 4);
            r.Line(11, 21, 27, 5, 0xb8d4f2, 2);
            r.Line(12, 20, 27, 5, 0xffffff, 1);
        });
        // Dragon Fire Boss-Slayer Greatsword
        MakeIcon("pedang_api", [](PixelCanvas& r) {
            r.Line(4, 28, 10, 22, 0x3a1410, 3);
            r.Rect(0xffcc44, 3, 25, 4, 4);
            r.Line(6, 18, 14, 26, 0xd89624, 3);
            r.Line(10, 22, 26, 6, 0x7c1c14, 5);
            r.Line(11, 21, 27, 5, 0xf24a1e, 3);
            r.Line(12, 20, 28, 4, 0xffe062, 1);
            r.Disc(22, 8, 2.5f, 2.5f, 0xff9224); r.Disc(16, 14, 2.2f, 2.2f, 0xffaa30);
        });
        // Titan Double-Blade Geo Battleaxe
        MakeIcon("kapak_perang", [](PixelCanvas& r) {
            r.Line(5, 27, 25, 7, 0x52321e, 3);
            r.Rect(0xf2c648, 20, 9, 4, 4);
            for (int y = 4; y <= 14; ++y) {
                r.Rect(0x6e7888, 16, y, 7, 1);
                r.Rect(0xd4dce8, 22, y, 2, 1);
            }
            for (int y = 9; y <= 19; ++y) {
                r.Rect(0x5a6270, 9, y, 7, 1);
                r.Rect(0xc4ccd8, 8, y, 2, 1);
            }
            r.Disc(19, 12, 2.4f, 2.4f, 0x48e08a);
        });

        MakeIcon("obor", [](PixelCanvas& r) {
            r.Rect(0x6e4420, 14, 14, 5, 15); r.Rect(0xa06a35, 14, 14, 2, 15);
            r.Rect(0x3a261c, 13, 12, 7, 3);
            r.Disc(16.0f, 8.5f, 5.0f, 5.5f, 0xff6b22);
            r.Disc(16.0f, 9.0f, 3.4f, 4.0f, 0xffc236);
            r.Disc(16.0f, 9.5f, 1.8f, 2.2f, 0xfff6a8);
        });
        MakeIcon("api", [](PixelCanvas& r) {
            r.Line(5, 26, 26, 22, 0x6b4220, 3);
            r.Line(6, 22, 26, 27, 0x8b582c, 3);
            r.Disc(6, 26, 2.5f, 2.0f, 0x7f7d8c); r.Disc(26, 26, 2.5f, 2.0f, 0x7f7d8c);
            r.Disc(16.0f, 15.0f, 6.0f, 8.5f, 0xe8481c);
            r.Disc(16.0f, 17.0f, 4.0f, 6.0f, 0xff9a2a);
            r.Disc(16.0f, 19.0f, 2.0f, 3.5f, 0xffeb7a);
        });
        // tenda_camping_25m -> Khaki-Olive & Tan Dome Expedition Tent with arched black doorway!
        MakeIcon("tenda", [](PixelCanvas& r) {
            for (int j = 0; j < 18; ++j) {
                float u = j / 17.0f;
                int hw = int(std::round(13.0f * std::sqrt(std::max(0.12f, 1.0f - (1.0f - u) * (1.0f - u)))));
                r.Rect(0x9a7536, 16 - hw, 8 + j, hw, 1);
                r.Rect(0x6e5424, 16, 8 + j, hw, 1);
            }
            r.Rect(0xc9964e, 10, 9, 12, 3);
            // Cross dome fiberglass poles
            r.Line(4, 25, 26, 8, 0x26262a, 1);
            r.Line(27, 25, 6, 8, 0x26262a, 1);
            // Open dark arch entrance
            for (int j = 0; j < 10; ++j) {
                int hw = 2 + (j * 4) / 10;
                r.Rect(0x21181c, 16 - hw, 16 + j, hw * 2, 1);
            }
        });
        // Remodeled Boat -> Sleek Marine White/Navy/Teak Cabin Cruiser + windshield & mast!
        MakeIcon("perahu", [](PixelCanvas& r) {
            // Mast & Nav lantern
            r.Rect(0xa9723c, 21, 5, 2, 12);
            r.Rect(0xffe990, 20, 4, 4, 2);
            // Cabin: white walls, blue windshield, red roof & stack
            r.Rect(0x2e2e36, 7, 9, 3, 5);
            r.Rect(0xa8402c, 6, 13, 12, 2);
            r.Rect(0xe8e2cc, 7, 15, 10, 5);
            r.Rect(0x7ac4ea, 13, 15, 4, 3);
            // Hull: cream upper gunwale, navy-teal stripe, red keel bottom
            for (int row = 0; row < 7; ++row) {
                int x0 = 3 + row, x1 = 29 - row;
                uint32_t c = (row == 0) ? 0xc89a64 : (row < 3) ? 0x3b7290 : (row == 3 ? 0xe8e2cc : 0x7a2c24);
                r.Rect(c, x0, 20 + row, x1 - x0, 1);
            }
        });
        MakeIcon("tali", [](PixelCanvas& r) {
            r.Disc(16, 16, 11.0f, 9.0f, 0x8f6632);
            r.Disc(16, 16, 8.8f, 7.0f, 0xc99c58);
            r.Disc(16, 16, 5.2f, 4.0f, 0x201812);
            r.Line(7, 11, 24, 21, 0xe8c47e, 2);
            r.Line(8, 22, 25, 11, 0x6b4a22, 2);
            r.Rect(0xd8b26a, 14, 22, 5, 5);
        });
        MakeIcon("kargo_kapal", [](PixelCanvas& r) {
            r.Rect(0x6b4423, 5, 19, 22, 7);
            r.Rect(0xc89652, 6, 17, 20, 3);
            r.Rect(0x8e5c2c, 6, 10, 2, 8);
            r.Rect(0x8e5c2c, 15, 10, 2, 8);
            r.Rect(0x8e5c2c, 24, 10, 2, 8);
            r.Rect(0xd4a45e, 6, 11, 20, 2);
            r.Rect(0xd4a45e, 6, 14, 20, 2);
            r.Line(1, 18, 6, 18, 0xe6c87e, 2);
        });
        MakeIcon("kapal_camp", [](PixelCanvas& r) {
            // Hull bottom + white stripe + teak deck
            for (int row = 0; row < 6; ++row) {
                int x0 = 2 + row, x1 = 30 - row;
                uint32_t c = (row == 0) ? 0xc89a64 : (row < 3) ? 0x264b6e : (row == 3 ? 0xe8eff4 : 0x82241f);
                r.Rect(c, x0, 21 + row, x1 - x0, 1);
            }
            // Forward windshield cabin (right)
            r.Rect(0x284b6e, 22, 15, 5, 6);
            r.Rect(0x7ac4ea, 24, 15, 3, 3);
            // Mini olive tent (left)
            for (int row = 0; row < 7; ++row) {
                int hw = 1 + (row * 4) / 6;
                r.Rect(0x647044, 9 - hw, 14 + row, hw * 2, 1);
            }
            // Workbench (mid)
            r.Rect(0xc88d4e, 14, 16, 4, 5);
            // Outdoor fire glow (stern-mid)
            r.Disc(19.5f, 17.5f, 2.2f, 3.0f, 0xff7020);
            r.Disc(19.5f, 18.0f, 1.2f, 1.8f, 0xffe050);
        });
        MakeIcon("meja_kerja", [](PixelCanvas& r) {
            r.Rect(0x523117, 4, 4, 24, 24);
            r.Rect(0xc88d4e, 6, 6, 20, 8);
            for (int i = 0; i < 3; ++i) r.Rect(0x4b2c14, 8 + i * 6, 8, 4, 2);
            r.Rect(0x9a6432, 6, 14, 20, 12);
            r.Rect(0x523117, 15, 14, 2, 12);
            r.Rect(0xc8cbd6, 9, 17, 4, 6); r.Rect(0xc8cbd6, 20, 16, 4, 4);
        });
        MakeIcon("teropong", [](PixelCanvas& r) {
            r.Line(6, 26, 23, 9, 0x9c5a2c, 5);
            r.Line(12, 20, 26, 6, 0xc88836, 4);
            r.Rect(0xf2c648, 8, 22, 4, 4); r.Rect(0xf2c648, 16, 14, 4, 4);
            r.Disc(25, 7, 3.6f, 3.6f, 0x62d6e8);
            r.Rect(0xd8f8ff, 24, 5, 2, 2);
        });
        MakeIcon("busur", [](PixelCanvas& r) {
            for (int i = -10; i <= 10; ++i) {
                float u = float(i) / 10.0f;
                int x = int(8 + (1.0f - u * u) * 14.0f);
                int y = 16 + i;
                r.Rect(0x6e3a1c, x, y, 3, 2);
            }
            r.Line(9, 6, 9, 26, 0xe8e0d0, 1);
            r.Rect(0xc89a56, 20, 14, 4, 4);
        });
        MakeIcon("anak_panah", [](PixelCanvas& r) {
            r.Line(6, 26, 23, 9, 0x8b5a2b, 2);
            r.Disc(24, 8, 3.2f, 3.2f, 0xa8b2be);
            r.Rect(0xd0d8e2, 24, 6, 4, 3);
            r.Rect(0xeae4d6, 4, 23, 5, 5); r.Rect(0xd05848, 5, 24, 3, 3);
        });
        MakeIcon("tombak", [](PixelCanvas& r) {
            r.Line(5, 27, 22, 10, 0x7c4b22, 2);
            r.Line(21, 11, 27, 5, 0xa2aab8, 4);
            r.Rect(0xdce2ec, 25, 4, 3, 3);
            r.Rect(0xd99b38, 19, 11, 3, 3);
        });
        MakeIcon("tombak_petir", [](PixelCanvas& r) {
            r.Line(4, 28, 22, 10, 0x3b2c4e, 2);
            r.Rect(0xf2c648, 19, 10, 4, 4);
            r.Line(21, 11, 28, 4, 0x70d8ff, 3);
            r.Line(18, 9, 25, 4, 0xb0ecff, 2);
            r.Line(23, 14, 28, 7, 0xb0ecff, 2);
            r.Rect(0xffffff, 26, 3, 3, 3);
        });
        MakeIcon("crossbow", [](PixelCanvas& r) {
            r.Line(5, 27, 24, 8, 0x5c3a20, 3);
            r.Line(9, 11, 21, 23, 0x3a6484, 3);
            r.Line(9, 11, 10, 22, 0xd0efff, 1);
            r.Line(21, 23, 10, 22, 0xd0efff, 1);
            r.Rect(0x6be8ff, 19, 9, 5, 5);
            r.Line(14, 18, 27, 5, 0xa6f4ff, 2);
        });
        MakeIcon("lentera", [](PixelCanvas& r) {
            r.Rect(0x2d2d34, 10, 4, 12, 3);
            r.Rect(0x7c5c2e, 8, 7, 16, 4);
            r.Rect(0xffb838, 10, 11, 12, 12);
            r.Rect(0xfff09a, 12, 13, 8, 7);
            r.Rect(0x2d2d34, 8, 11, 2, 12); r.Rect(0x2d2d34, 22, 11, 2, 12);
            r.Rect(0x2d2d34, 8, 23, 16, 5);
        });
        MakeIcon("peta", [](PixelCanvas& r) {
            r.Rect(0xdcc696, 5, 5, 22, 22);
            r.Rect(0x5292b8, 7, 7, 18, 18);
            r.Disc(16, 15, 6.2f, 5.5f, 0x5ca642);
            r.Disc(15, 16, 4.0f, 3.5f, 0x2f7536);
            r.Rect(0xe24238, 14, 14, 3, 3);
            r.Rect(0x8c5a2b, 5, 4, 22, 2); r.Rect(0x8c5a2b, 5, 26, 22, 2);
        });
        MakeIcon("kompas", [](PixelCanvas& r) {
            r.Disc(16, 16, 10.5f, 10.5f, 0x8b6a2c);
            r.Disc(16, 16, 8.2f, 8.2f, 0xf2ead6);
            r.Line(16, 16, 21, 10, 0xd8322a, 2);
            r.Line(16, 16, 11, 22, 0x3a4858, 2);
            r.Rect(0xf6cf63, 15, 15, 2, 2);
        });
        // knight_armor -> blackened forged iron plate & steel highlights!
        MakeIcon("helm_besi", [](PixelCanvas& r) {
            r.Disc(16, 15, 9, 10, 0x3a383a);
            r.Disc(15, 13, 7, 6, 0x6c6e76);
            r.Rect(0x9ea2ad, 14, 5, 4, 14);
            r.Rect(0x161418, 9, 14, 14, 3);
            r.Rect(0x54545c, 7, 17, 4, 9); r.Rect(0x54545c, 21, 17, 4, 9);
            r.Rect(0xc6983c, 15, 6, 2, 9);
        });
        MakeIcon("baju_besi", [](PixelCanvas& r) {
            r.Rect(0x3a383a, 6, 6, 20, 20);
            r.Rect(0x5a5b62, 8, 8, 16, 8);
            r.Rect(0x8c8f98, 9, 8, 14, 3);
            r.Rect(0x201d20, 13, 6, 6, 4);
            r.Rect(0x6c6e76, 4, 7, 4, 10); r.Rect(0x6c6e76, 24, 7, 4, 10);
            r.Rect(0xc6983c, 8, 20, 16, 3);
        });
        MakeIcon("celana_besi", [](PixelCanvas& r) {
            r.Rect(0xc6983c, 7, 5, 18, 4);
            r.Rect(0x3a383a, 7, 9, 8, 19); r.Rect(0x3a383a, 17, 9, 8, 19);
            r.Rect(0x6c6e76, 9, 11, 5, 14); r.Rect(0x6c6e76, 19, 11, 5, 14);
            r.Rect(0x9ea2ad, 10, 17, 4, 4); r.Rect(0x9ea2ad, 20, 17, 4, 4);
        });
        MakeIcon("sepatu_besi", [](PixelCanvas& r) {
            r.Rect(0x3a383a, 4, 13, 9, 14); r.Rect(0x3a383a, 19, 13, 9, 14);
            r.Rect(0x6c6e76, 4, 22, 11, 5); r.Rect(0x6c6e76, 17, 22, 11, 5);
            r.Rect(0x9ea2ad, 6, 14, 4, 5); r.Rect(0x9ea2ad, 21, 14, 4, 5);
            r.Rect(0xc6983c, 5, 13, 7, 2); r.Rect(0xc6983c, 20, 13, 7, 2);
        });
        MakeArt("slot_helm", {"..xxxx..",".xxxxxx.","xxxxxxxx","xx....xx","xx....xx"}, 0x7a7670);
        MakeArt("slot_baju", {"xx....xx","xxxxxxxx","xxxxxxxx",".xxxxxx.",".xxxxxx.",".xxxxxx."}, 0x7a7670);
        MakeArt("slot_celana", {"xxxxxxxx","xxxxxxxx","xxx..xxx","xxx..xxx","xx....xx","xx....xx"}, 0x7a7670);
        MakeArt("slot_sepatu", {"xx....xx","xx....xx","xx....xx","xxx..xxx","xxx..xxx"}, 0x7a7670);

        MakeArt("heart", {".xx..xx.","xxxxxxxx","xxxxxxxx","xxxxxxxx",".xxxxxx.","..xxxx..","...xx..."}, 0xe8434f);
        MakeArt("drop", {"...x...","..xxx..","..xxx..",".xxxxx.","xxxxxxx","xxxxxxx",".xxxxx.","..xxx.."}, 0x4aa3f0);
        MakeArt("bag", {"..xxxx..","...xx...","..xxxx..",".xxxxxx.","xxxxxxxx","xxxxxxxx","xxxxxxxx",".xxxxxx."}, 0xa8703a);
        MakeArt("gear", {"..x..x..",".xxxxxx.",".xx..xx.","xx....xx","xx....xx",".xx..xx.",".xxxxxx.","..x..x.."}, 0x9a8aaa);
        MakeArt("hand", {"..x.x.x...","..x.x.x.x.","..x.x.x.x.","x.xxxxxxx.","xxxxxxxxx.",".xxxxxxxx.","..xxxxxx..","..ssssss.."}, 0xf0c09a, 0xd9a07a);
        MakeArt("fs", {"xxx...xxx","x.......x","x.......x",".........",".........",".........","x.......x","x.......x","xxx...xxx"}, 0xffffff);
        MakeArt("x", {"x.....x",".x...x.","..x.x..","...x...","..x.x..",".x...x.","x.....x"}, 0xffffff);
        MakeArt("up", {"...x...","..xxx..",".xxxxx.","xxxxxxx","..xxx..","..xxx..","..xxx.."}, 0xffffff);
        MakeArt("sit", {"..xx.....","..xx.....",".xxx.....",".xxx.....",".xxxxxxx.",".xxxxxxx.",".......xx",".......xx"}, 0xffffff);
        MakeArt("sneak", {"...xx...","...xx...","..xxxx..","x.xx..x.",".xxxx...","..xx.xx.",".xx...x.","xx......"}, 0xffffff);
        MakeArt("stand", {"..xx..","..xx..",".xxxx.","x.xx.x","x.xx.x","..xx..",".x..x.",".x..x.",".x..x."}, 0xffffff);
        MakeArt("run", {"....xx..","....xx..","..xxxx..",".x.xx.x.","x.xxx..x","..xxxx..",".xx..xx.","xx....x.","x.....xx"}, 0xffffff);
        MakeArt("dagingM", {"..xxxx..",".xaaaaax","xaaabbaa","xaaabbaa",".xxxxxx.","..xxxx.."}, 0xc94242, 0xe86c6c, 0xf6dcd6);
        MakeArt("daging", {"..xxxx..",".xaaaaax","xaaabbaa","xaaabbaa",".xxxxxx.","..xxxx.."}, 0x6e3616, 0x9c5226, 0xd9a07a);
        MakeArt("wol", {"..xxxx..",".xxxxxx.","xxxxxxxx","xxxxxxxx",".xxxxxx.","..xxxx.."}, 0xf0eee8);
        MakeArt("kulit", {".xx..xx.","xxxxxxxx","xxxxxxxx",".xxxxxx.","xxxxxxxx","xx....xx"}, 0x8a522c);
        MakeArt("busuk", {"..xxxx..",".xaaaax.","xaaabbax",".xxxxxx.","..xxxx.."}, 0x4b6a38, 0x6e8854, 0x2e3b24);
        MakeArt("bolt", {"....xx","...xx.","..xxx.",".xxxxx","...xx.","..xx..",".xx..."}, 0xfff3a0);
        MakeArt("gelas", {".xxxxxx..",".xaaaaxxx",".xaabbxax",".xaabbxax",".xaaaaxxx",".xaaaax..","..xxxx..."}, 0xdcdcd6, 0xffffff, 0xe9e9e4);
        MakeArt("gelasA", {"xxxxxxx","xhwwwwx","xhwwwwx",".xwwwx.",".xwwwx.",".xxxxx."}, 0xcfe6f2, 0xffffff, 0x4aa3f0);

        // fishing_rod.glb -> charcoal-graphite shaft, crimson handle, silver reel & dangling bobber!
        auto mkRod = [&](const std::string& id, uint32_t shaft, uint32_t trim) {
            MakeIcon(id, [=](PixelCanvas& r) {
                r.Line(5, 27, 26, 6, shaft, 2);
                r.Line(5, 27, 11, 21, 0x8f2222, 3);
                r.Disc(10, 19, 3.0f, 3.0f, 0xd6dce2);
                r.Rect(trim, 10, 19, 2, 2);
                r.Line(26, 6, 26, 21, 0xe8eef4, 1);
                r.Disc(26, 23, 2.5f, 2.5f, 0xe23a3a);
                r.Rect(0xf8f8f8, 25, 23, 2, 2);
            });
        };
        mkRod("pancing1", 0xb88b42, 0x3a8a3a);
        mkRod("pancing2", 0x485870, 0x4aa3f0);
        mkRod("pancing3", 0x2b2e34, 0xf2c23a);

        auto mkFish = [&](const std::string& id, uint32_t a, uint32_t b, uint32_t c, bool sh, bool gr, bool stripe) {
            MakeIcon(id, [=](PixelCanvas& r) {
                for (int j = -6; j <= 6; ++j) {
                    int w = int(std::round(std::sqrt(std::max(0.0f, 1.0f - (j / 6.8f) * (j / 6.8f))) * (sh ? 11.5f : 9.5f)));
                    r.Rect(j < -2 ? a : j < 2 ? b : c, 17 - w, 16 + j, w * 2, 1);
                }
                r.Rect(a, 2, 9, 4, 6); r.Rect(a, 2, 17, 4, 6); r.Rect(a, 6, 13, 3, 6);
                r.Rect(a, sh ? 14 : 12, sh ? 5 : 8, 5, 4);
                if (gr) for (int i = 10; i < 25; i += 5) r.Rect(0x2a140a, i, 10, 2, 13);
                r.Rect(gr ? 0xe8d0a0 : 0xffffff, 23, 13, 3, 3); r.Rect(0x111111, 24, 13, 2, 2);
                if (stripe) for (int i = 8; i < 26; ++i) r.Rect(0x3a3420, i, 14, 1, 2);
                if (gr) r.Rect(0x6b4423, 1, 15, 30, 2);
            });
        };
        for (const auto& f : GameData::Get().fish) {
            bool sh = f.pattern == "shark";
            mkFish(f.id, f.colorA, f.colorB, f.colorC, sh, false, f.pattern == "stripe");
            mkFish("b_" + f.id, 0x5a3014, 0xa0602a, 0xd8a060, sh, true, false);
        }
        mkFish("gosong", 0x140c08, 0x2a1a10, 0x3a2a1e, false, true, false);
    }

    // Crisp anti-aliased 96x96 Genshin Impact Elemental Skill (E) & Burst (Q) Emblem Icons
    void BuildGenshinSkillIcons() {
        constexpr int S = 96;
        auto segDist = [](float px, float py, float ax, float ay, float bx, float by) {
            float vx = bx - ax, vy = by - ay;
            float d2 = vx * vx + vy * vy;
            float t = d2 > 1e-6f ? Clamp01(((px - ax) * vx + (py - ay) * vy) / d2) : 0.0f;
            float dx = px - (ax + vx * t), dy = py - (ay + vy * t);
            return std::sqrt(dx * dx + dy * dy);
        };
        auto bake = [&](const std::string& key, auto sdfAlphaFn) {
            std::vector<uint32_t> px(S * S, 0);
            for (int y = 0; y < S; ++y) {
                for (int x = 0; x < S; ++x) {
                    float u = (float(x) + 0.5f) / float(S) * 2.0f - 1.0f;
                    float v = (float(y) + 0.5f) / float(S) * 2.0f - 1.0f;
                    float a = 0.0f, cr = 255.0f, cg = 255.0f, cb = 255.0f;
                    sdfAlphaFn(u, v, a, cr, cg, cb);
                    a = Clamp01(a);
                    if (a > 0.004f) {
                        px[y * S + x] = RGBA(uint8_t(Clamp(cr, 0, 255)), uint8_t(Clamp(cg, 0, 255)), uint8_t(Clamp(cb, 0, 255)), uint8_t(a * 255.0f));
                    }
                }
            }
            auto itOld = uiIcons.find(key);
            if (itOld != uiIcons.end() && itOld->second) glDeleteTextures(1, &itOld->second);
            uiIcons[key] = UploadRGBA(px.data(), S, S, false, false, false);
        };
        auto aa = [](float d, float w) { return Clamp01((w - d) * 32.0f); };

        // Pyro Skill E: Rising Flame Crest + Diagonal Cross Blade
        bake("skill_pyro", [&](float u, float v, float& a, float& r, float& g, float& b) {
            float dBlade = segDist(u, v, -0.52f, 0.48f, 0.50f, -0.52f);
            float dArc = std::abs(std::hypot(u - 0.05f, v + 0.05f) - 0.52f);
            float arcMask = (u + v < 0.35f) ? 1.0f : 0.0f;
            float dDrop = std::hypot(u * 1.15f, v - 0.08f) - 0.28f;
            if (v < 0.05f) dDrop = std::max(dDrop, std::abs(u) - (0.32f + v * 0.52f));
            a = std::max({aa(dBlade, 0.065f), aa(dArc, 0.05f) * arcMask, aa(dDrop, 0.06f)});
            r = 255; g = 210; b = 150;
            if (aa(dBlade, 0.035f) > 0.4f) { g = 248; b = 225; }
        });
        // Pyro Burst Q: Soaring Dawn Phoenix Wings + Sun Core
        bake("burst_pyro", [&](float u, float v, float& a, float& r, float& g, float& b) {
            float sun = std::hypot(u, v + 0.05f);
            float rays = std::max(std::abs(u) + std::abs(v + 0.05f) * 0.45f, 0.0f);
            float wL = segDist(u, v, -0.08f, 0.08f, -0.72f, -0.42f);
            float wL2 = segDist(u, v, -0.10f, 0.24f, -0.62f, -0.08f);
            float wR = segDist(u, v,  0.08f, 0.08f,  0.72f, -0.42f);
            float wR2 = segDist(u, v,  0.10f, 0.24f,  0.62f, -0.08f);
            float tail = segDist(u, v, 0.0f, 0.14f, 0.0f, 0.68f);
            a = std::max({aa(sun, 0.24f), aa(rays, 0.34f) * Clamp01(0.65f - std::abs(u)),
                          aa(wL, 0.075f), aa(wL2, 0.06f), aa(wR, 0.075f), aa(wR2, 0.06f), aa(tail, 0.065f)});
            r = 255; g = 225; b = 165;
            if (sun < 0.16f) { g = 252; b = 235; }
        });
        // Electro Skill E: Piercing Spear + Zigzag Lightning
        bake("skill_electro", [&](float u, float v, float& a, float& r, float& g, float& b) {
            float sp = segDist(u, v, -0.58f, 0.56f, 0.58f, -0.56f);
            float tip1 = segDist(u, v, 0.58f, -0.56f, 0.34f, -0.52f);
            float tip2 = segDist(u, v, 0.58f, -0.56f, 0.54f, -0.32f);
            float z1 = segDist(u, v, -0.42f, -0.42f, -0.06f, -0.08f);
            float z2 = segDist(u, v, -0.06f, -0.08f, -0.22f, 0.16f);
            float z3 = segDist(u, v, -0.22f, 0.16f, 0.24f, 0.52f);
            a = std::max({aa(sp, 0.055f), aa(tip1, 0.055f), aa(tip2, 0.055f), aa(z1, 0.045f), aa(z2, 0.045f), aa(z3, 0.045f)});
            r = 225; g = 185; b = 255;
            if (aa(sp, 0.03f) > 0.4f) { r = 246; g = 236; b = 255; }
        });
        // Electro Burst Q: Triple Forked Thunderbolt + Magatama Ring
        bake("burst_electro", [&](float u, float v, float& a, float& r, float& g, float& b) {
            float ring = std::abs(std::hypot(u, v) - 0.62f);
            float b1 = segDist(u, v, 0.16f, -0.58f, -0.14f, -0.02f);
            float b2 = segDist(u, v, -0.14f, -0.02f, 0.14f, -0.02f);
            float b3 = segDist(u, v, 0.14f, -0.02f, -0.18f, 0.58f);
            float f1 = segDist(u, v, -0.44f, -0.32f, -0.32f, 0.24f);
            float f2 = segDist(u, v, 0.44f, -0.28f, 0.34f, 0.28f);
            a = std::max({aa(ring, 0.048f), aa(b1, 0.075f), aa(b2, 0.07f), aa(b3, 0.075f), aa(f1, 0.045f), aa(f2, 0.045f)});
            r = 228; g = 192; b = 255;
        });
        // Cryo Skill E: 3-Arrow Frost Spread Fan
        bake("skill_cryo", [&](float u, float v, float& a, float& r, float& g, float& b) {
            float c0 = segDist(u, v, 0.0f, 0.56f, 0.0f, -0.58f);
            float cL = segDist(u, v, 0.0f, 0.52f, -0.52f, -0.36f);
            float cR = segDist(u, v, 0.0f, 0.52f,  0.52f, -0.36f);
            float hdL = segDist(u, v, 0.0f, -0.58f, -0.16f, -0.38f);
            float hdR = segDist(u, v, 0.0f, -0.58f,  0.16f, -0.38f);
            float bow = std::abs(std::hypot(u, v - 0.46f) - 0.62f);
            a = std::max({aa(c0, 0.052f), aa(cL, 0.050f), aa(cR, 0.050f), aa(hdL, 0.05f), aa(hdR, 0.05f), aa(bow, 0.045f) * (v < 0.58f ? 1.0f : 0.0f)});
            r = 188; g = 244; b = 255;
        });
        // Cryo Burst Q: 6-Arm Crystalline Snowflake + Core Diamond
        bake("burst_cryo", [&](float u, float v, float& a, float& r, float& g, float& b) {
            float best = 9.0f;
            for (int k = 0; k < 3; ++k) {
                float th = float(k) * kPi / 3.0f;
                float cx = std::cos(th), sy = std::sin(th);
                best = std::min(best, segDist(u, v, -cx * 0.68f, -sy * 0.68f, cx * 0.68f, sy * 0.68f));
            }
            float hex = std::max(std::abs(u) * 0.866f + std::abs(v) * 0.5f, std::abs(v));
            float hRing = std::abs(hex - 0.34f);
            a = std::max({aa(best, 0.055f), aa(hRing, 0.048f), aa(std::hypot(u, v), 0.14f)});
            r = 196; g = 248; b = 255;
        });
        // Geo Skill E: Jade Shield Crest + Hammer Impact
        bake("skill_geo", [&](float u, float v, float& a, float& r, float& g, float& b) {
            float sh = std::max(std::abs(u) * 1.05f, std::abs(v + 0.06f) * 0.82f + (v > 0.0f ? std::abs(u) * 0.42f : 0.0f));
            float rim = std::abs(sh - 0.56f);
            float crk = segDist(u, v, -0.34f, -0.38f, 0.34f, 0.28f);
            float core = std::abs(u) + std::abs(v);
            a = std::max({aa(rim, 0.065f), aa(crk, 0.052f), aa(core, 0.24f)});
            r = 255; g = 222; b = 128;
        });
        // Geo Burst Q: Planet Befall Faceted Meteor + Shockwave
        bake("burst_geo", [&](float u, float v, float& a, float& r, float& g, float& b) {
            float dia = std::abs(u) * 1.1f + std::abs(v + 0.12f) * 0.95f;
            float ring = std::abs(std::hypot(u * 0.85f, (v - 0.40f) * 2.1f) - 0.56f);
            float trail1 = segDist(u, v, -0.35f, -0.68f, -0.15f, -0.25f);
            float trail2 = segDist(u, v,  0.35f, -0.68f,  0.15f, -0.25f);
            a = std::max({aa(dia, 0.42f), aa(ring, 0.065f), aa(trail1, 0.045f), aa(trail2, 0.045f)});
            r = 255; g = 224; b = 132;
        });
        // Anemo Skill E: 3-Swirl Gale Vortex Core
        bake("skill_anemo", [&](float u, float v, float& a, float& r, float& g, float& b) {
            float r0 = std::hypot(u, v);
            float ang = std::atan2(v, u);
            float sw = std::abs(r0 - (0.34f + 0.16f * std::sin(ang * 3.0f - r0 * 4.5f)));
            a = std::max(aa(r0, 0.17f), aa(sw, 0.06f) * Clamp01(0.75f - r0));
            r = 166; g = 255; b = 226;
        });
        // Anemo Burst Q: Ascending Tempest Cyclone + Breeze Diamonds
        bake("burst_anemo", [&](float u, float v, float& a, float& r, float& g, float& b) {
            float w1 = segDist(u, v, -0.58f, -0.38f, 0.58f, -0.38f);
            float w2 = segDist(u, v, -0.44f, -0.02f, 0.44f, -0.02f);
            float w3 = segDist(u, v, -0.28f,  0.34f, 0.28f,  0.34f);
            float tail = segDist(u, v, 0.0f, 0.62f, 0.16f, -0.58f);
            a = std::max({aa(w1, 0.06f), aa(w2, 0.06f), aa(w3, 0.06f), aa(tail, 0.048f)});
            r = 172; g = 255; b = 230;
        });
        // Hydro Skill E (Water Dash): Tidal Wave Crest
        bake("skill_hydro", [&](float u, float v, float& a, float& r, float& g, float& b) {
            float ring = std::abs(std::hypot(u - 0.08f, v - 0.06f) - 0.46f);
            float curl = ring * ((u < 0.35f && v > -0.48f) ? 1.0f : 3.0f);
            float crest = segDist(u, v, -0.56f, 0.44f, 0.52f, 0.38f);
            float drop = std::hypot(u + 0.35f, v + 0.35f);
            a = std::max({aa(curl, 0.065f), aa(crest, 0.062f), aa(drop, 0.14f)});
            r = 166; g = 232; b = 255;
        });
    }
};

} // namespace rimba
