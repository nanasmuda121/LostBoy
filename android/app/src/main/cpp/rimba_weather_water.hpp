#pragma once
#include "rimba_math.hpp"
#include "rimba_shaders.hpp"
#include "rimba_textures.hpp"
#include "rimba_meshes.hpp"
#include "rimba_audio.hpp"
#include <vector>
#include <cmath>

namespace rimba {

class WaterSystem {
public:
    static float WaveHeight(float x, float z, float t) {
        float p1 = 0.42f * (0.86f * x + 0.51f * z) - 1.65f * t;
        float p2 = 0.72f * (-0.55f * x + 0.83f * z) - 2.15f * t;
        float p3 = 1.15f * (0.32f * x - 0.94f * z) - 2.90f * t;
        return 0.09f * std::sin(p1) + 0.055f * std::sin(p2) + 0.032f * std::sin(p3);
    }

    float SurfaceY(float x, float z, float waveTime) const {
        return -0.35f + WaveHeight(x, z, waveTime);
    }

    struct RingItem { Vec3 pos; float age, life, r0, r1, peak; bool active = false; };
    struct PartItem { Vec3 pos, vel; float age, life, size; Vec4 col; bool active = false; };

    GPUMesh waterMesh, wakeMesh, ringQuad;
    std::vector<RingItem> rings;
    std::vector<PartItem> droplets;

    struct WakeSample { float t, sy, cy, cx, cz, bx, bz, k; };
    std::vector<WakeSample> wkSamples;
    WakeSample wkHead{};
    bool wkOn = false;
    float wkClk = 0, wkAcc = 0, wkSprayT = 0;

    void Init() {
        rings.resize(36);
        droplets.resize(180);
        // 80x80 water grid centered at origin, stepped in 3m intervals around player
        MeshBuilder mb;
        constexpr int G = 64;
        constexpr float step = 2.6f;
        float half = G * step * 0.5f;
        std::vector<Vertex> v((G + 1) * (G + 1));
        std::vector<uint32_t> idx;
        idx.reserve(G * G * 6);
        for (int z = 0; z <= G; ++z) for (int x = 0; x <= G; ++x) {
            v[z * (G + 1) + x] = {{x * step - half, 0, z * step - half}, {0, 1, 0}, {0, 0}, {1, 1, 1, 1}};
        }
        for (int z = 0; z < G; ++z) for (int x = 0; x < G; ++x) {
            uint32_t i0 = z * (G + 1) + x, i1 = i0 + 1, i2 = i0 + (G + 1) + 1, i3 = i0 + (G + 1);
            idx.push_back(i0); idx.push_back(i1); idx.push_back(i2);
            idx.push_back(i0); idx.push_back(i2); idx.push_back(i3);
        }
        waterMesh.Upload(v, idx, false);

        mb.Clear();
        mb.AddQuad({-0.5f, 0, -0.5f}, {0.5f, 0, -0.5f}, {0.5f, 0, 0.5f}, {-0.5f, 0, 0.5f}, {0, 1, 0}, {1, 1, 1, 1});
        mb.Upload(ringQuad);
    }

    void Destroy() {
        waterMesh.Destroy();
        wakeMesh.Destroy();
        ringQuad.Destroy();
    }

    void Reset() {
        for (auto& r : rings) r.active = false;
        for (auto& d : droplets) d.active = false;
        wkSamples.clear();
        wkOn = false;
    }

    void Ring(float x, float z, float r0, float r1, float life, float peak, float delay = 0) {
        for (auto& r : rings) {
            if (!r.active) {
                r.pos = {x, -0.35f, z};
                r.age = -delay; r.life = life; r.r0 = r0; r.r1 = r1; r.peak = peak; r.active = true;
                return;
            }
        }
    }

    void Drop(const Vec3& pos, const Vec3& vel, float size, float life, const Vec4& col = {1,1,1,0.9f}) {
        for (auto& p : droplets) {
            if (!p.active) {
                p.pos = pos; p.vel = vel; p.age = 0; p.life = life; p.size = size; p.col = col; p.active = true;
                return;
            }
        }
    }

    void Splash(float x, float z, float k, float waveTime) {
        float y = SurfaceY(x, z, waveTime) + 0.04f;
        int n = std::min(30, int(std::round(24 * k)));
        for (int i = 0; i < n; ++i) {
            float a = rng.Next() * kTau, r = 0.15f + rng.Next() * 0.22f * k;
            float sp = (1.1f + rng.Next() * 2.1f) * k, up = (2.6f + rng.Next() * 3.4f) * k;
            Drop({x + std::cos(a) * r, y, z + std::sin(a) * r}, {std::cos(a) * sp, up, std::sin(a) * sp},
                 0.08f + rng.Next() * 0.09f, 0.55f + rng.Next() * 0.4f);
        }
        Ring(x, z, 0.45f, 2.8f * k + 0.9f, 1.1f, 0.7f);
        Ring(x, z, 0.35f, 4.0f * k + 0.9f, 1.7f, 0.45f, 0.15f);
    }

    void EmitWake(float dt, float px, float pz, float sy, float cy, float bv, float maxV, float waveTime) {
        float sp = std::abs(bv);
        if (bv > 1.2f) {
            wkHead = {wkClk, sy, cy, px - sy * 3.5f, pz - cy * 3.5f, px + sy * 4.4f, pz + cy * 4.4f, Clamp(sp / 8.0f, 0.25f, 1.0f)};
            wkOn = true;
            wkAcc -= dt;
            if (wkAcc <= 0.0f) {
                wkAcc = 0.08f;
                wkSamples.insert(wkSamples.begin(), wkHead);
                if (wkSamples.size() > 26) wkSamples.pop_back();
            }
        } else wkOn = false;

        wkSprayT -= dt;
        if (wkSprayT <= 0.0f && sp > 2.2f && bv > 0.0f) {
            wkSprayT = 0.07f;
            float f = Clamp01(sp / maxV);
            float wy = SurfaceY(px, pz, waveTime) + 0.06f;
            int n = std::min(6, 2 + int(f * 4));
            for (int j = 0; j < n; ++j) {
                float sd = rng.Next() < 0.5f ? -1.0f : 1.0f;
                float lat = sd * (1.0f + rng.Next() * 2.0f) * (0.5f + f);
                float up = (1.8f + rng.Next() * 2.5f) * (0.5f + f * 0.8f);
                float fw = sp * 0.7f + rng.Next() * 1.1f;
                Drop({px + sy * 3.4f + cy * sd * 0.7f, wy, pz + cy * 3.4f - sy * sd * 0.7f},
                     {sy * fw + cy * lat, up, cy * fw - sy * lat}, 0.08f + rng.Next() * 0.08f, 0.45f + rng.Next() * 0.35f);
            }
        }
    }

    void Step(float dt, float waveTime) {
        wkClk += dt;
        while (!wkSamples.empty() && wkClk - wkSamples.back().t > 3.2f) wkSamples.pop_back();
        for (auto& r : rings) {
            if (!r.active) continue;
            r.age += dt;
            if (r.age >= r.life) r.active = false;
        }
        for (auto& d : droplets) {
            if (!d.active) continue;
            d.age += dt;
            d.vel.y -= 13.0f * dt;
            d.pos += d.vel * dt;
            if (d.age >= d.life || d.pos.y < SurfaceY(d.pos.x, d.pos.z, waveTime) - 0.3f) d.active = false;
        }
        RebuildWakeMesh(waveTime);
    }

    void Render(const ShaderBank& sh, const TextureBank& tx, const Mat4& vp, const Vec3& camPos,
                const Vec3& playerPos, const Vec3& sunDir, const Vec3& sunCol, const Vec3& hor, const Vec3& zen,
                const Vec3& fogCol, float fogN, float fogF, float dayL, int gfx, float waveTime) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);

        // Snap water grid around player in 2.6m steps so waves stay fixed in world coordinates!
        float gx = std::floor(playerPos.x / 2.6f) * 2.6f;
        float gz = std::floor(playerPos.z / 2.6f) * 2.6f;
        Mat4 model = Mat4::Translate({gx, -0.35f, gz});

        glUseProgram(sh.water.prog);
        sh.water.SetM4("u_model", model);
        sh.water.SetM4("u_vp", vp);
        sh.water.SetF1("u_time", waveTime);
        sh.water.SetF1("u_day", dayL);
        sh.water.SetF1("u_quality", float(gfx));
        sh.water.SetV3("u_camPos", camPos);
        sh.water.SetV3("u_sunDir", sunDir);
        sh.water.SetV3("u_sunCol", sunCol);
        sh.water.SetV3("u_horCol", hor);
        sh.water.SetV3("u_zenCol", zen);
        sh.water.SetV3("u_fogCol", fogCol);
        sh.water.SetF1("u_fogNear", fogN);
        sh.water.SetF1("u_fogFar", fogF);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tx.waterNormal);
        sh.water.SetI1("u_normalTex", 0);
        waterMesh.Draw();

        if (wakeMesh.indexCount > 0) {
            glUseProgram(sh.wake.prog);
            sh.wake.SetM4("u_vp", vp);
            sh.wake.SetF1("u_time", waveTime);
            sh.wake.SetF1("u_day", dayL);
            wakeMesh.Draw();
        }

        // Rings
        glUseProgram(sh.unlit.prog);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tx.splashRing);
        sh.unlit.SetI1("u_tex", 0);
        for (const auto& r : rings) {
            if (!r.active || r.age < 0.0f) continue;
            float u = r.age / r.life;
            float rad = Lerp(r.r0, r.r1, 1.0f - (1.0f - u) * (1.0f - u));
            float al = r.peak * (1.0f - u) * (1.0f - u);
            float y = SurfaceY(r.pos.x, r.pos.z, waveTime) + 0.04f;
            Mat4 mvp = vp * Mat4::TRS({r.pos.x, y, r.pos.z}, Quat::Identity(), {rad * 2.0f, 1.0f, rad * 2.0f});
            sh.unlit.SetM4("u_mvp", mvp);
            sh.unlit.SetV4("u_tint", {0.88f, 0.94f, 0.98f, al});
            ringQuad.Draw();
        }

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

private:
    Mulberry rng{4242u};

    void RebuildWakeMesh(float waveTime) {
        if (wkSamples.size() < 2) { wakeMesh.indexCount = 0; return; }
        std::vector<Vertex> v;
        std::vector<uint32_t> idx;
        for (size_t i = 0; i < wkSamples.size(); ++i) {
            const auto& s = wkSamples[i];
            float age = wkClk - s.t;
            float k = Clamp01(1.0f - age / 3.2f) * s.k;
            float hw = 0.85f + (age / 3.2f) * 3.8f;
            Vec3 pL{s.cx - s.cy * hw, SurfaceY(s.cx, s.cz, waveTime) + 0.05f, s.cz + s.sy * hw};
            Vec3 pR{s.cx + s.cy * hw, SurfaceY(s.cx, s.cz, waveTime) + 0.05f, s.cz - s.sy * hw};
            v.push_back({pL, {0,1,0}, {0, float(i)}, {1, 1, 1, k}});
            v.push_back({pR, {0,1,0}, {1, float(i)}, {1, 1, 1, k}});
            if (i > 0) {
                uint32_t b = uint32_t((i - 1) * 2);
                idx.push_back(b); idx.push_back(b + 1); idx.push_back(b + 3);
                idx.push_back(b); idx.push_back(b + 3); idx.push_back(b + 2);
            }
        }
        wakeMesh.UpdateDynamic(v, idx);
    }
};

class WeatherSystem {
public:
    enum class WType { Clear, Cloud, Rain, Storm, Snow };
    WType cur = WType::Clear;
    float t = 90.0f, cl = 0, k = 0, K = 0, wind = 0.12f, wg = 0, flash = 0;
    bool dry = false, dc = true, wc = true, isSnow = false;
    float shel = 0;
    Vec3 sunDir{0.5f, 0.7f, 0.4f}, moonDir{-0.5f, -0.7f, -0.4f};
    Vec3 sunCol{1, 0.95f, 0.85f}, ambCol{0.4f, 0.45f, 0.55f};
    Vec3 horCol{0.7f, 0.82f, 0.95f}, midCol{0.45f, 0.68f, 0.95f}, zenCol{0.22f, 0.48f, 0.90f};
    float sunsetF = 0, nightF = 0, glowK = 0, dayLight = 1.0f;

    struct PrecipDrop { Vec3 pos; float speed, seed; };
    std::vector<PrecipDrop> precip;
    struct CloudItem { Vec3 pos; Vec3 scale; };
    std::vector<CloudItem> clouds;
    Vec3 boltPts[7]{};
    float boltLife = 0;
    float splashAccum = 0, thunderTimer = 9.0f;
    Mulberry rng{777u};

    void Init() {
        precip.resize(260);
        for (auto& d : precip) ResetDrop(d, {0, 2, 0}, true);
        clouds.resize(24);
        for (auto& c : clouds) {
            c.pos = {(rng.Next() - 0.5f) * 220.0f, 32.0f + rng.Next() * 14.0f, (rng.Next() - 0.5f) * 220.0f};
            c.scale = {8.0f + rng.Next() * 12.0f, 1.8f + rng.Next() * 1.4f, 6.0f + rng.Next() * 9.0f};
        }
    }

    float RainX() const { return K * (isSnow ? 0.5f : 1.0f); }

    void Reset(bool dayC, bool wxC) {
        dc = dayC; wc = wxC; cur = WType::Clear; t = 90.0f;
        cl = 0; k = 0; K = 0; wind = 0.12f; wg = 0; flash = 0; boltLife = 0;
    }

    void Step(float dt, float& gameT, int& day, float& feedDayMsg, RimbaAudio& audio, WaterSystem& water,
              const Vec3& playerPos, Biome bm, bool snowBiome, bool playerSheltered, float shelterK, float darkSetting) {
        shel = shelterK;
        dry = (bm == Biome::Desert);
        isSnow = snowBiome;

        if (dc) {
            gameT += dt / 300.0f * (0.5f + 0.5f * std::min(1.0f, std::abs(std::cos((gameT - 0.25f) * kTau)) / 0.4f));
            if (gameT >= 1.0f) { gameT -= 1.0f; day++; feedDayMsg = 1.0f; }
        } else {
            gameT += dt / 300.0f * 0.9f;
            if (gameT > 0.42f) { gameT = 0.08f; day++; feedDayMsg = 1.0f; }
            else if (gameT < 0.08f) gameT = 0.12f;
        }

        if (wc) {
            t -= dt;
            if (t <= 0.0f) PickNextWeather();
        } else cur = WType::Clear;

        float tc = 0, tk = 0, tw = 0.12f;
        switch (cur) {
            case WType::Cloud: tc = 0.55f; tk = 0.0f; tw = 0.35f; break;
            case WType::Rain:  tc = 0.85f; tk = 0.6f; tw = 0.50f; break;
            case WType::Storm: tc = 1.0f;  tk = 1.0f; tw = 1.0f;  break;
            default: break;
        }
        cl += (tc - cl) * std::min(1.0f, dt * 0.2f);
        k  += (tk - k)  * std::min(1.0f, dt * 0.25f);
        wind += (tw - wind) * std::min(1.0f, dt * 0.25f);
        K = dry ? 0.0f : k;
        wg = Clamp01(wg + (K > 0.1f && !isSnow ? dt * 0.08f * K : -dt * 0.04f));

        // Lightning & Thunder during Storm
        flash = std::max(0.0f, flash - dt * 4.5f);
        boltLife = std::max(0.0f, boltLife - dt);
        if (cur == WType::Storm && K > 0.65f && !dry) {
            thunderTimer -= dt;
            if (thunderTimer <= 0.0f) {
                thunderTimer = 7.0f + rng.Next() * 14.0f;
                flash = 1.0f;
                boltLife = 0.22f;
                float bx = playerPos.x + (rng.Next() - 0.5f) * 70.0f;
                float bz = playerPos.z + (rng.Next() - 0.5f) * 70.0f;
                for (int i = 0; i < 7; ++i) {
                    float u = i / 6.0f;
                    boltPts[i] = {bx + (i == 0 || i == 6 ? 0 : (rng.Next() - 0.5f) * 4.0f), Lerp(38.0f, 0.0f, u),
                                  bz + (i == 0 || i == 6 ? 0 : (rng.Next() - 0.5f) * 4.0f)};
                }
                audio.Play("thunder", 0.85f);
            }
        }

        // Sky & Sun calculation
        float ang = gameT * kTau;
        float e = std::sin(ang);
        dayLight = SmoothStep(-0.18f, 0.25f, e);
        sunsetF = std::exp(-((e - 0.02f) * (e - 0.02f)) / 0.032f);
        nightF = 1.0f - SmoothStep(-0.22f, 0.05f, e);
        glowK = (sunsetF * 1.1f + 0.25f * Clamp01(e * 2.0f)) * (1.0f - 0.8f * cl);

        sunDir = Vec3{std::cos(ang) * 0.85f, std::max(0.15f, e), std::sin(ang) * 0.45f}.Normalized();
        moonDir = Vec3{-std::cos(ang) * 0.85f, std::max(0.15f, -e), -std::sin(ang) * 0.45f}.Normalized();
        if (e < 0.0f) sunDir = moonDir;

        float l = dayLight * (1.0f - 0.38f * cl);
        Vec3 dayH{0.72f, 0.85f, 0.96f}, nightH{0.05f, 0.08f, 0.16f}, sunH{0.96f, 0.58f, 0.34f};
        Vec3 dayM{0.44f, 0.70f, 0.95f}, nightM{0.04f, 0.07f, 0.14f};
        Vec3 dayZ{0.20f, 0.46f, 0.88f}, nightZ{0.02f, 0.04f, 0.10f};
        horCol = Lerp(Lerp(nightH, dayH, l), sunH, sunsetF * 0.75f * (1.0f - 0.6f * cl));
        midCol = Lerp(Lerp(nightM, dayM, l), sunH * 0.8f, sunsetF * 0.45f);
        zenCol = Lerp(nightZ, dayZ, l);
        horCol = Lerp(horCol, {0.36f, 0.40f, 0.46f}, cl * 0.55f);
        midCol = Lerp(midCol, {0.30f, 0.34f, 0.42f}, cl * 0.60f);

        float sunI = (e >= 0.0f ? 0.92f * Clamp01(e * 3.0f) : 0.28f * Clamp01(-e * 3.0f)) * std::max(0.05f, 1.0f - 0.88f * Smooth(cl));
        sunCol = (e >= 0.0f ? Vec3{1.0f, Lerp(0.93f, 0.52f, sunsetF), Lerp(0.82f, 0.30f, sunsetF)} : Vec3{0.62f, 0.70f, 1.0f}) * sunI;
        sunCol = sunCol + Vec3{1.1f, 1.1f, 1.2f} * flash;
        float ambI = (0.50f - 0.30f * darkSetting) * (1.0f - l) + 0.68f * l;
        ambCol = Vec3{Lerp(1.0f, 0.82f, sunsetF), Lerp(1.0f, 0.66f, sunsetF), Lerp(1.0f, 0.92f, sunsetF)} * ambI + Vec3{0.6f, 0.6f, 0.65f} * flash;

        // Drift clouds & precip around player
        for (auto& c : clouds) {
            c.pos.x += dt * 1.5f;
            if (c.pos.x - playerPos.x > 110.0f) c.pos.x -= 220.0f;
            if (c.pos.z - playerPos.z > 110.0f) c.pos.z -= 220.0f;
            if (c.pos.z - playerPos.z < -110.0f) c.pos.z += 220.0f;
        }
        if (K > 0.03f) {
            for (auto& d : precip) {
                d.pos.y -= (isSnow ? d.speed * 0.22f : d.speed) * dt;
                d.pos.x += wind * (isSnow ? 1.5f : 4.2f) * dt;
                if (d.pos.y < playerPos.y - 2.0f || std::abs(d.pos.x - playerPos.x) > 16.0f || std::abs(d.pos.z - playerPos.z) > 16.0f) {
                    ResetDrop(d, playerPos, false);
                }
            }
            if (!isSnow && !playerSheltered && K > 0.25f) {
                splashAccum += K * 20.0f * dt;
                while (splashAccum >= 1.0f) {
                    splashAccum -= 1.0f;
                    float a = rng.Next() * kTau, r = 1.5f + rng.Next() * 10.0f;
                    float rx = playerPos.x + std::cos(a) * r, rz = playerPos.z + std::sin(a) * r;
                    water.Ring(rx, rz, 0.1f, 0.65f, 0.42f, 0.4f);
                }
            }
        }
    }

    std::string WeatherWord() const {
        if (K > 0.25f && cur != WType::Clear) {
            if (cur == WType::Storm) return isSnow ? "Badai Salju" : "Badai";
            return isSnow ? "Salju" : "Hujan";
        }
        return cl > 0.35f ? "Berawan" : "Cerah";
    }

private:
    void ResetDrop(PrecipDrop& d, const Vec3& center, bool randY) {
        d.pos = {center.x + (rng.Next() - 0.5f) * 28.0f,
                 center.y + (randY ? rng.Next() * 16.0f : 12.0f + rng.Next() * 5.0f),
                 center.z + (rng.Next() - 0.5f) * 28.0f};
        d.speed = 13.0f + rng.Next() * 5.0f;
        d.seed = rng.Next() * kTau;
    }

    void PickNextWeather() {
        float r = rng.Next();
        if (cur == WType::Clear) { cur = r < 0.35f ? WType::Clear : WType::Cloud; }
        else if (cur == WType::Cloud) { cur = r < 0.3f ? WType::Clear : r < 0.75f ? WType::Rain : r < 0.85f ? WType::Cloud : WType::Storm; }
        else if (cur == WType::Rain) { cur = r < 0.45f ? WType::Cloud : r < 0.65f ? WType::Storm : r < 0.75f ? WType::Rain : WType::Clear; }
        else { cur = r < 0.55f ? WType::Rain : WType::Cloud; }
        t = cur == WType::Storm ? (50 + rng.Next() * 60) : (60 + rng.Next() * 140);
    }
};

} // namespace rimba
