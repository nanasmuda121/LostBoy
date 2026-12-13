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
    GLuint white = 0, rounded = 0, circle = 0, grillGrad = 0;
    GLuint grass = 0, rock = 0, sand = 0, snow = 0, macro = 0, water = 0, plank = 0;
    GLuint barkTree = 0, barkBirch = 0, barkAutumn = 0, barkPine = 0;
    GLuint leaf = 0, needle = 0, bushLeaf = 0;
    GLuint waterNormal = 0, circleSoft = 0, splashRing = 0, rainSplash = 0;
    GLuint rainTex = 0, snowTex = 0, overcast = 0, fireGlow = 0, zSprite = 0, craftTableTop = 0;
    std::unordered_map<std::string, GLuint> icons;
    std::unordered_map<std::string, GLuint> uiIcons;
    bool ready = false;
    bool hiTreeTex = false;

    void BuildAll(bool ultra = true) {
        DestroyAll();
        hiTreeTex = ultra;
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

        int tSz = ultra ? 512 : 256;
        barkTree = BakeBark(tSz, 0x6b4a2a, 0x3b2412, 0);
        barkBirch = BakeBark(tSz, 0xece8dc, 0x262420, 1);
        barkAutumn = BakeBark(tSz, 0x7a766e, 0x45413b, 0);
        barkPine = BakeBark(tSz, 0x6e4a38, 0x3e2618, 0);

        leaf = BakeLeafCanopyTex(tSz);
        needle = BakePineNeedleTex(tSz);
        bushLeaf = BakeBushLeafTex(128);

        waterNormal = BakeWaterNormal(256);
        circleSoft = BakeCircleSoft(64);
        splashRing = BakeSplashRing(64);
        rainSplash = BakeRainSplash(32);
        rainTex = BakeRainTex(16, 64);
        snowTex = BakeSnowTex(32);
        overcast = BakeOvercastTex(128);
        fireGlow = BakeFireGlow(64);
        zSprite = BakeZSprite(32);
        craftTableTop = BakeCraftTableTop();

        BuildIcons();
        ready = true;
    }

    void SetTreeDetail(bool ultra) {
        if (!ready || hiTreeTex == ultra) return;
        hiTreeTex = ultra;
        auto del = [](GLuint& t) { if (t) { glDeleteTextures(1, &t); t = 0; } };
        del(barkTree); del(barkBirch); del(barkAutumn); del(barkPine);
        del(leaf); del(needle);
        int tSz = ultra ? 512 : 128;
        barkTree = BakeBark(tSz, 0x6b4a2a, 0x3b2412, 0);
        barkBirch = BakeBark(tSz, 0xece8dc, 0x262420, 1);
        barkAutumn = BakeBark(tSz, 0x7a766e, 0x45413b, 0);
        barkPine = BakeBark(tSz, 0x6e4a38, 0x3e2618, 0);
        leaf = BakeLeafCanopyTex(tSz);
        needle = BakePineNeedleTex(tSz);
    }

    void DestroyAll() {
        auto del = [](GLuint& t) { if (t) { glDeleteTextures(1, &t); t = 0; } };
        del(white); del(rounded); del(circle); del(grillGrad);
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

    static GLuint BakeGrillGrad(int w) {
        std::vector<uint32_t> p(w);
        for (int i = 0; i < w; ++i) {
            float u = i / float(w - 1);
            uint32_t hex = u < 0.46f ? 0x4a6a8a : u < 0.65f ? 0xb9902e : u < 0.81f ? 0x3faa4a : u < 0.92f ? 0x7a2a12 : 0x1a0a06;
            p[i] = HexRGBA(hex, 255);
        }
        return UploadRGBA(p.data(), w, 1, false, false);
    }

    // Matches grassCv() in web script.js:47-58: earth base + thousands of layered foliage blades/leaves + dry twigs
    static GLuint BakeGrass(int n) {
        std::vector<uint32_t> p(n * n);
        for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
            float u = i / float(n), v = j / float(n);
            float t = Clamp01((PeriodicFBM(u, v, 5, 4, 51) - 0.35f) * 3.0f);
            float s = Hash2(i, j, 53) * 18.0f;
            uint8_t r = uint8_t(Clamp(Lerp(82.0f, 70.0f, t) + s, 0, 255));
            uint8_t g = uint8_t(Clamp(Lerp(62.0f, 94.0f, t) + s, 0, 255));
            uint8_t b = uint8_t(Clamp(Lerp(40.0f, 36.0f, t) + s * 0.5f, 0, 255));
            p[j * n + i] = RGBA(r, g, b, 255);
        }
        Mulberry rng(777u);
        const uint8_t pal[3][3][3] = {
            {{62, 118, 42}, {78, 134, 48}, {96, 152, 52}},
            {{92, 162, 54}, {112, 178, 58}, {132, 190, 64}},
            {{138, 204, 72}, {162, 218, 78}, {188, 224, 88}}
        };
        const int cnt[3] = {1200, 1400, 1050};
        for (int L = 0; L < 3; ++L) {
            for (int q = 0; q < cnt[L]; ++q) {
                float px = rng.Next() * n, py = rng.Next() * n;
                float r = 2.0f + rng.Next() * 2.5f + L * 0.3f;
                float ang = rng.Next() * kTau;
                float ca = std::cos(ang), sa = std::sin(ang);
                const uint8_t* c = pal[L][rng.RangeInt(0, 3)];
                int radI = int(std::ceil(r)) + 2;
                for (int dy = -radI; dy <= radI; ++dy) {
                    for (int dx = -radI; dx <= radI; ++dx) {
                        int x = ((int(std::floor(px)) + dx) % n + n) % n;
                        int y = ((int(std::floor(py)) + dy) % n + n) % n;
                        float lx = dx * ca + dy * sa, ly = (-dx * sa + dy * ca) / 0.86f;
                        float d2 = (lx * lx + ly * ly) / (r * r);
                        if (d2 <= 1.0f) {
                            float hl = Clamp01((-lx - ly * 0.6f) / (r * 1.4f));
                            uint8_t cr = uint8_t(Lerp(c[0], 235.0f, hl * 0.25f));
                            uint8_t cg = uint8_t(Lerp(c[1], 245.0f, hl * 0.25f));
                            uint8_t cb = uint8_t(Lerp(c[2], 150.0f, hl * 0.20f));
                            BlendPixel(p[y * n + x], cr, cg, cb, Clamp01((1.0f - d2) * 2.2f) * 0.92f);
                        } else {
                            float sd2 = ((dx - 1.0f) * ca + (dy - 1.2f) * sa);
                            float sy2 = (-(dx - 1.0f) * sa + (dy - 1.2f) * ca) / 0.86f;
                            if ((sd2 * sd2 + sy2 * sy2) <= r * r) {
                                BlendPixel(p[y * n + x], 16, 22, 8, 0.40f);
                            }
                        }
                    }
                }
            }
        }
        return UploadRGBA(p.data(), n, n, true, true);
    }

    // Emboss height into subtle relief shading matching bake(fn, k) in script.js:24-30
    static GLuint BakeEmbossed(int n, float k, const std::vector<float>& H, const std::vector<float>& R,
                               const std::vector<float>& G, const std::vector<float>& B) {
        std::vector<uint32_t> p(n * n);
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            int i = y * n + x;
            int xm = (x + n - 1) % n, xp = (x + 1) % n;
            int ym = (y + n - 1) % n, yp = (y + 1) % n;
            float g = ((H[ym * n + xm] + H[y * n + xm] * 0.5f + H[ym * n + x] * 0.5f) -
                       (H[yp * n + xp] + H[y * n + xp] * 0.5f + H[yp * n + x] * 0.5f)) * k;
            float sh = 1.0f + Clamp(g, -0.45f, 0.45f);
            p[i] = RGBA(uint8_t(Clamp(R[i] * sh, 0, 255)),
                        uint8_t(Clamp(G[i] * sh, 0, 255)),
                        uint8_t(Clamp(B[i] * sh, 0, 255)), 255);
        }
        return UploadRGBA(p.data(), n, n, true, true);
    }

    // Stratified sedimentary rock + cracks + lichen + ochre matching rockFn (script.js:32-37)
    static GLuint BakeRock(int n) {
        std::vector<float> H(n * n), R(n * n), G(n * n), B(n * n);
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            float u = x / float(n), v = y / float(n);
            int i = y * n + x;
            float w1 = PeriodicFBM(u, v, 4, 4, 11);
            float vv = v + w1 * 0.32f;
            float st = PeriodicN(u, vv, 3, 12) * 0.6f + PeriodicN(u * 2.0f, vv * 2.0f, 6, 13) * 0.4f;
            float wx = PeriodicFBM(u, v, 3, 3, 14);
            float r1 = PeriodicFBM(u + wx * 0.08f, v, 8, 4, 15);
            float crack = std::max(0.0f, (1.0f - std::abs(2.0f * r1 - 1.0f) - 0.88f) * 9.0f);
            float r2 = PeriodicFBM(u, v, 16, 3, 16);
            float hh = st * 0.6f + r2 * 0.3f - crack * 0.55f;
            float t = Clamp01(hh * 1.2f + 0.1f);
            float r = Lerp(84.0f, 186.0f, t), g = Lerp(76.0f, 174.0f, t), b = Lerp(68.0f, 158.0f, t);
            float wm = PeriodicFBM(u, v, 2, 3, 17);
            r += wm * 22.0f; g += wm * 10.0f; b -= wm * 8.0f;
            float li = PeriodicFBM(u, v, 9, 4, 18);
            if (li > 0.6f) {
                float k = Clamp01((li - 0.6f) * 7.0f) * (r2 > 0.4f ? 1.0f : 0.5f);
                r = Lerp(r, 210.0f, k); g = Lerp(g, 208.0f, k); b = Lerp(b, 192.0f, k);
            }
            float yl = PeriodicFBM(u, v, 7, 3, 19);
            if (yl > 0.7f) {
                float k = Clamp01((yl - 0.7f) * 9.0f);
                r = Lerp(r, 210.0f, k); g = Lerp(g, 175.0f, k); b = Lerp(b, 65.0f, k);
            }
            if (crack > 0.0f) {
                float k = Clamp01(crack) * 0.72f;
                r *= 1.0f - k; g *= 1.0f - k; b *= 1.0f - k;
            }
            H[i] = hh; R[i] = r; G[i] = g; B[i] = b;
        }
        return BakeEmbossed(n, 2.5f, H, R, G, B);
    }

    // Wind-rippled sand + grains + pebbles matching sandFn (script.js:38-41)
    static GLuint BakeSand(int n) {
        std::vector<float> H(n * n), R(n * n), G(n * n), B(n * n);
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            float u = x / float(n), v = y / float(n);
            int i = y * n + x;
            float wv = PeriodicFBM(u, v, 3, 3, 21);
            float ph = v * 8.0f + wv * 1.4f + PeriodicFBM(u, v, 6, 3, 22) * 0.35f;
            float rr = std::pow(std::sin(ph * kTau) * 0.5f + 0.5f, 1.6f);
            float fine = PeriodicFBM(u, v, 48, 2, 23);
            float gr = Hash2(x, y, 24);
            float hh = rr * 0.55f + fine * 0.3f + gr * 0.08f;
            float t = Clamp01(hh * 1.15f);
            float r = Lerp(168.0f, 242.0f, t) + (gr - 0.5f) * 14.0f;
            float g = Lerp(134.0f, 216.0f, t) + (gr - 0.5f) * 12.0f;
            float b = Lerp(92.0f, 174.0f, t) + (gr - 0.5f) * 10.0f;
            if (Hash2(x, y, 25) > 0.9985f) { r = 70; g = 54; b = 38; }
            H[i] = hh; R[i] = r; G[i] = g; B[i] = b;
        }
        return BakeEmbossed(n, 2.2f, H, R, G, B);
    }

    // Crisp wind-swept snow with sparkle matching snowFn (script.js:42-43)
    static GLuint BakeSnow(int n) {
        std::vector<float> H(n * n), R(n * n), G(n * n), B(n * n);
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            float u = x / float(n), v = y / float(n);
            int i = y * n + x;
            float n1 = PeriodicFBM(u, v, 5, 4, 31), n2 = PeriodicFBM(u, v, 24, 2, 32);
            float hh = n1 * 0.6f + n2 * 0.3f, t = Clamp01(hh * 1.2f);
            bool sp = Hash2(x, y, 33) > 0.996f;
            H[i] = hh;
            R[i] = sp ? 255.0f : Lerp(218.0f, 248.0f, t);
            G[i] = sp ? 255.0f : Lerp(228.0f, 250.0f, t);
            B[i] = sp ? 255.0f : Lerp(245.0f, 253.0f, t);
        }
        return BakeEmbossed(n, 1.5f, H, R, G, B);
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

    static GLuint BakeBark(int s, uint32_t hexA, uint32_t hexB, int birch) {
        Vec4 ca = HexColor(hexA), cb = HexColor(hexB);
        std::vector<uint32_t> p(s * s);
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
            float u = x / float(s), v = y / float(s);
            if (birch) {
                float band = PeriodicN(u * 0.3f, v * 6.0f, 16, 701);
                float spot = PeriodicN(u, v * 4.0f, 24, 703);
                float k = (band < 0.24f && spot > 0.35f) ? 0.88f : Hash2(x, y, 704) * 0.10f;
                Vec4 c = LerpColor(ca, cb, k);
                p[y * s + x] = RGBA(uint8_t(c.x * 255), uint8_t(c.y * 255), uint8_t(c.z * 255));
            } else {
                float n1 = PeriodicN(u * 2.5f, v * 0.4f, 16, 709);
                float rid = std::abs(std::sin((u * 10.0f + n1 * 1.4f) * kPi));
                float t = Clamp01(rid * 0.7f + PeriodicN(u * 3.0f, v * 0.8f, 32, 711) * 0.3f);
                Vec4 c = LerpColor(cb, ca, t);
                p[y * s + x] = RGBA(uint8_t(c.x * 255), uint8_t(c.y * 255), uint8_t(c.z * 255));
            }
        }
        return UploadRGBA(p.data(), s, s, true, true);
    }

    // Lush cluster of overlapping veined oval leaf blades matching leafT() (script.js:158-165)
    static GLuint BakeLeafCanopyTex(int s) {
        std::vector<uint32_t> p(s * s, 0);
        Mulberry rng(91u + uint32_t(s));
        float L0 = s * 0.14f;
        int N = std::min(550, std::max(140, int(std::round(s * s / (L0 * L0) * 3.8f))));
        for (int q = 0; q < N; ++q) {
            float t = q / float(N);
            float a = rng.Next() * kTau;
            float rr = std::sqrt(rng.Next()) * (s * 0.5f - L0 * 0.55f);
            float px = s * 0.5f + std::cos(a) * rr, py = s * 0.5f + std::sin(a) * rr;
            float ang = a + kHalfPi + (rng.Next() - 0.5f) * 1.6f;
            float ca = std::cos(ang), sa = std::sin(ang);
            float Lh = L0 * (0.8f + rng.Next() * 0.42f), W = Lh * 0.44f;
            float l = std::min(255.0f, 130.0f + rng.Next() * 45.0f + t * 85.0f);
            int radI = int(std::ceil(Lh * 0.6f)) + 1;
            for (int dy = -radI; dy <= radI; ++dy) for (int dx = -radI; dx <= radI; ++dx) {
                int ix = int(std::round(px)) + dx, iy = int(std::round(py)) + dy;
                if (ix < 0 || ix >= s || iy < 0 || iy >= s) continue;
                float lx = dx * ca + dy * sa, ly = -dx * sa + dy * ca;
                float ny = ly / (Lh * 0.5f);
                float profile = std::max(0.05f, 1.0f - ny * ny);
                float nx = lx / (W * std::sqrt(profile));
                float d = nx * nx + ny * ny;
                if (d <= 1.0f) {
                    float grad = Clamp01(0.75f + 0.3f * (-ny * 0.5f + 0.5f));
                    uint8_t cr = uint8_t(Clamp(l * grad, 0, 255));
                    uint8_t cg = uint8_t(Clamp(l * grad * 1.02f, 0, 255));
                    uint8_t cb = uint8_t(Clamp(l * grad * 0.85f, 0, 255));
                    if (d > 0.82f) { cr = uint8_t(cr * 0.45f); cg = uint8_t(cg * 0.45f); cb = uint8_t(cb * 0.45f); }
                    else if (std::abs(lx) < std::max(0.7f, s * 0.004f) && ny > -0.85f && ny < 0.85f) {
                        cr = uint8_t(std::min(255.0f, cr * 1.15f)); cg = uint8_t(std::min(255.0f, cg * 1.15f));
                    }
                    p[iy * s + ix] = RGBA(cr, cg, cb, 255);
                }
            }
        }
        return UploadRGBA(p.data(), s, s, false, true);
    }

    // Evergreen pine branchlet needles matching needleT() (script.js:166-170)
    static GLuint BakePineNeedleTex(int s) {
        std::vector<uint32_t> p(s * s, 0);
        Mulberry rng(37u + uint32_t(s));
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
        drawLine(s * 0.5f, s * 0.99f, s * 0.5f, s * 0.04f, lw * 1.1f, 95, 75, 55);
        int n = std::max(36, int(std::round(s / (lw * 0.8f))));
        for (int i = 0; i < n; ++i) {
            float t = i / float(n);
            float y = s * (0.98f - 0.92f * t);
            float w = s * 0.44f * std::pow(1.0f - t, 0.55f) * std::min(1.0f, 0.35f + t * 3.0f);
            for (int sd = -1; sd <= 1; sd += 2) {
                for (int k = 0; k < 2; ++k) {
                    float len = w * (0.52f + rng.Next() * 0.48f);
                    float v = 135.0f + rng.Next() * 105.0f;
                    drawLine(s * 0.5f, y + rng.Next() * lw,
                             s * 0.5f + sd * len, y - len * (0.35f + rng.Next() * 0.3f),
                             lw * 0.7f, uint8_t(v * 0.95f), uint8_t(v), uint8_t(v * 0.82f));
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
        MakeIcon("meja_kerja", [](PixelCanvas& r) {
            r.Rect(0x6e4420, 2, 2, 12, 12);
            r.Rect(0xc88d4e, 3, 3, 10, 4);
            r.Rect(0x4b2c14, 4, 4, 2, 1); r.Rect(0x4b2c14, 7, 4, 2, 1); r.Rect(0x4b2c14, 10, 4, 2, 1);
            r.Rect(0x9a6432, 3, 7, 10, 6);
            r.Rect(0x6e4420, 7, 7, 2, 6);
            r.Rect(0xc8cbd6, 4, 9, 2, 3); r.Rect(0xc8cbd6, 10, 8, 2, 2);
        });
        MakeIcon("helm_besi", [](PixelCanvas& r) {
            r.Rect(0xc8ccd6, 4, 3, 8, 9); r.Rect(0xeef2fa, 5, 4, 6, 3);
            r.Rect(0xd4a43a, 7, 2, 2, 7); r.Rect(0x1f222a, 5, 7, 6, 2);
            r.Rect(0x8c92a0, 4, 9, 2, 4); r.Rect(0x8c92a0, 10, 9, 2, 4);
        });
        MakeIcon("baju_besi", [](PixelCanvas& r) {
            r.Rect(0xc8ccd6, 3, 3, 10, 10); r.Rect(0x7c8290, 6, 3, 4, 2);
            r.Rect(0xeef2fa, 4, 4, 8, 3); r.Rect(0xd4a43a, 5, 9, 6, 2);
            r.Rect(0x9a9fad, 2, 4, 2, 5); r.Rect(0x9a9fad, 12, 4, 2, 5);
        });
        MakeIcon("celana_besi", [](PixelCanvas& r) {
            r.Rect(0xd4a43a, 3, 2, 10, 2);
            r.Rect(0xc8ccd6, 3, 4, 4, 10); r.Rect(0xc8ccd6, 9, 4, 4, 10);
            r.Rect(0x9298a8, 7, 4, 2, 3); r.Rect(0xeef2fa, 4, 8, 2, 2); r.Rect(0xeef2fa, 10, 8, 2, 2);
        });
        MakeIcon("sepatu_besi", [](PixelCanvas& r) {
            r.Rect(0xb8becb, 2, 7, 4, 6); r.Rect(0xb8becb, 10, 7, 4, 6);
            r.Rect(0xe4e8f2, 2, 11, 5, 2); r.Rect(0xe4e8f2, 9, 11, 5, 2);
            r.Rect(0xd4a43a, 3, 7, 2, 2); r.Rect(0xd4a43a, 11, 7, 2, 2);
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
