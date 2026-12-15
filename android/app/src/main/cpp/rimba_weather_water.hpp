#pragma once
#include "rimba_math.hpp"
#include "rimba_shaders.hpp"
#include "rimba_textures.hpp"
#include "rimba_meshes.hpp"
#include "rimba_audio.hpp"
#include <vector>
#include <cmath>
#include <algorithm>

namespace rimba {

class WaterSystem {
public:
    static float& SeaScale() { static float s = 0.22f; return s; }

    static float WaveAmp(float x, float z, uint32_t seed) {
        float d = -0.35f - WorldGen::Height(x, z, seed);
        if (d <= 0.35f) return 0.0f;
        return SmoothStep(0.35f, 4.6f, d) * 0.85f;
    }

    static float WaveHeight(float x, float z, float t, float amp = 1.0f) {
        if (amp <= 0.001f) return 0.0f;
        float p1 = 0.21f * ( 0.86f * x + 0.51f * z) - 1.38f * t;
        float p2 = 0.35f * (-0.48f * x + 0.88f * z) - 1.78f * t;
        float p3 = 0.57f * ( 0.94f * x - 0.34f * z) - 2.26f * t;
        float p4 = 0.84f * (-0.66f * x - 0.75f * z) - 2.74f * t;
        return (0.46f * std::sin(p1) + 0.28f * std::sin(p2) + 0.16f * std::sin(p3) + 0.10f * std::sin(p4)) * amp;
    }

    static float WaveHeightWorld(float x, float z, float t, uint32_t seed) {
        float h = WorldGen::Height(x, z, seed);
        float d = -0.35f - h;
        float swell = WaveHeight(x, z, t, WaveAmp(x, z, seed) * SeaScale());
        // Coastal shallow shore swash matching kWaterVS
        if (d > 0.02f && d < 3.6f) {
            float shoreK = Clamp01(1.0f - d / 4.2f);
            float surfMask = SmoothStep(0.02f, 0.24f, d / 8.0f) * (1.0f - SmoothStep(0.28f, 0.45f, d / 8.0f));
            float phase = shoreK * 14.5f - t * (1.95f + 0.35f * SeaScale());
            swell += std::sin(phase) * (0.045f + 0.065f * SeaScale()) * surfMask;
        }
        return swell;
    }

    float SurfaceY(float x, float z, float waveTime) const {
        return -0.35f + WaveHeightWorld(x, z, waveTime, worldSeed);
    }

    struct RingItem { Vec3 pos; float age, life, r0, r1, peak; bool active = false; };
    struct PartItem { Vec3 pos, vel; float age, life, size; Vec4 col; bool active = false; bool bubble = false; };
    struct BoatShaderInfo { Vec4 pos; Vec3 pose; };

    GPUMesh waterMesh, wakeMesh, ringQuad;
    GLuint depTex = 0;
    Vec2 depCenter{99999.0f, 99999.0f};
    uint32_t worldSeed = 1;
    float seaScale = 0.22f; // Calm (0.22) when clear, up to 2.20 heavy swell during storms
    std::vector<RingItem> rings;
    std::vector<PartItem> droplets;

    struct WakeSample { float t, d, sy, cy, cx, cz, bx, bz, k; };
    std::vector<WakeSample> wkSamples;
    WakeSample wkHead{};
    bool wkOn = false;
    float wkClk = 0, wkAcc = 0, wkSprayT = 0, wkOdo = 0;

    // Player ripple / splash state (ripUpd in web script.js:739-761)
    bool fxAir = false, fxSw = false;
    float fxMinVy = 0, fxPrevX = 0, fxPrevZ = 0, rgTimer = 0, stTimer = 0;

    static constexpr int kDepN = 96;
    static constexpr float kDepSpan = 260.0f;

    void Init() {
        rings.resize(40);
        droplets.resize(360);
        // 96x96 grid over 211m centered on player for smooth waves & fast mobile GPU throughput
        constexpr int G = 96;
        constexpr float step = 2.2f;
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

        MeshBuilder mb;
        mb.AddQuad({-0.5f, 0, -0.5f}, {0.5f, 0, -0.5f}, {0.5f, 0, 0.5f}, {-0.5f, 0, 0.5f}, {0, 1, 0}, {1, 1, 1, 1});
        mb.Upload(ringQuad);

        if (depTex) glDeleteTextures(1, &depTex);
        glGenTextures(1, &depTex);
        glBindTexture(GL_TEXTURE_2D, depTex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        std::vector<uint32_t> zeros(kDepN * kDepN, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kDepN, kDepN, 0, GL_RGBA, GL_UNSIGNED_BYTE, zeros.data());
        depCenter = {99999.0f, 99999.0f};
    }

    void Destroy() {
        waterMesh.Destroy();
        wakeMesh.Destroy();
        ringQuad.Destroy();
        if (depTex) { glDeleteTextures(1, &depTex); depTex = 0; }
    }

    void Reset() {
        for (auto& r : rings) r.active = false;
        for (auto& d : droplets) d.active = false;
        wkSamples.clear();
        wkOn = false; wkOdo = 0;
        fxAir = false; fxSw = false; fxMinVy = 0; rgTimer = 0; stTimer = 0;
        seaScale = 0.22f; SeaScale() = 0.22f;
        depCenter = {99999.0f, 99999.0f};
    }

    void UpdateDepthMap(float camX, float camZ, uint32_t seed) {
        if (worldSeed == seed && std::abs(camX - depCenter.x) < 35.0f && std::abs(camZ - depCenter.y) < 35.0f) return;
        worldSeed = seed;
        float cx = std::round(camX / 5.0f) * 5.0f;
        float cz = std::round(camZ / 5.0f) * 5.0f;
        depCenter = {cx, cz};
        std::vector<uint32_t> data(kDepN * kDepN);
        for (int j = 0; j < kDepN; ++j) {
            for (int i = 0; i < kDepN; ++i) {
                float wx = cx + ((i + 0.5f) / kDepN - 0.5f) * kDepSpan;
                float wz = cz + ((j + 0.5f) / kDepN - 0.5f) * kDepSpan;
                float h = WorldGen::Height(wx, wz, seed);
                float d = std::max(0.0f, -0.35f - h);
                uint8_t ampB   = uint8_t(Clamp(WaveAmp(wx, wz, seed) * 255.0f, 0.0f, 255.0f));
                uint8_t shoreB = uint8_t(Clamp((1.0f - d / 4.2f) * 255.0f, 0.0f, 255.0f));
                uint8_t depB   = uint8_t(Clamp((d / 5.0f) * 255.0f, 0.0f, 255.0f));
                data[j * kDepN + i] = uint32_t(ampB) | (uint32_t(shoreB) << 8) | (uint32_t(depB) << 16) | 0xFF000000u;
            }
        }
        glBindTexture(GL_TEXTURE_2D, depTex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kDepN, kDepN, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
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

    void Drop(const Vec3& pos, const Vec3& vel, float size, float life, const Vec4& col = {1,1,1,0.95f}, bool bubble = false) {
        for (auto& p : droplets) {
            if (!p.active) {
                p.pos = pos; p.vel = vel; p.age = 0; p.life = life; p.size = size; p.col = col; p.active = true; p.bubble = bubble;
                return;
            }
        }
    }

    // Full multi-ring & multi-layer water spray matching splash(x, z, k) in script.js:743-746
    void Splash(float x, float z, float k, float waveTime) {
        float y = SurfaceY(x, z, waveTime) + 0.03f;
        int n1 = std::min(68, int(std::round(56 * k)));
        for (int i = 0; i < n1; ++i) {
            float a = rng.Next() * kTau, r = 0.16f + rng.Next() * 0.25f * k;
            float sp = (1.1f + rng.Next() * 2.1f) * k, up = (2.6f + rng.Next() * 3.6f) * k;
            Drop({x + std::cos(a) * r, y, z + std::sin(a) * r},
                 {std::cos(a) * sp, up, std::sin(a) * sp},
                 0.09f + rng.Next() * 0.12f, 0.85f + rng.Next() * 0.65f);
        }
        int n2 = std::min(18, int(std::round(16 * k)));
        for (int i = 0; i < n2; ++i) {
            float a = rng.Next() * kTau, sp = rng.Next() * 0.6f;
            Drop({x + std::cos(a) * 0.1f, y, z + std::sin(a) * 0.1f},
                 {std::cos(a) * sp, (4.0f + rng.Next() * 3.0f) * k, std::sin(a) * sp},
                 0.10f + rng.Next() * 0.13f, 1.1f + rng.Next() * 0.45f);
        }
        Ring(x, z, 0.48f, 3.0f * k + 1.0f, 1.2f, 0.78f);
        Ring(x, z, 0.40f, 4.4f * k + 1.0f, 1.9f, 0.48f, 0.16f);
        Ring(x, z, 0.30f, 6.0f * k + 1.2f, 2.6f, 0.30f, 0.40f);
    }

    // 1:1 port of ripUpd(now, dt) in script.js:747-755: dive splash, swim enter/exit, continuous swim/wade rings & spray droplets!
    void UpdatePlayerRipples(float dt, float px, float pz, float vy, float groundH,
                             bool started, bool air, bool sw, bool onBoat, bool onDeck, float mv, float waveTime) {
        float dep = -0.35f - groundH;
        bool inW = started && dep > 0.05f && !onBoat && !onDeck;
        bool moving = mv > 0.15f;
        float wy = SurfaceY(px, pz, waveTime);

        float dx = px - fxPrevX, dz = pz - fxPrevZ;
        float dl = std::hypot(dx, dz);
        fxPrevX = px; fxPrevZ = pz;
        if (dl > 1e-4f && dl < 2.0f) { dx /= dl; dz /= dl; } else { dx = dz = 0; }

        if (air) fxMinVy = std::min(fxMinVy, vy);
        if (fxAir && !air && inW) {
            Splash(px, pz, Clamp(0.55f - fxMinVy / 12.0f, 0.55f, 1.3f), waveTime);
        }
        if (fxSw != sw && inW) {
            Splash(px, pz, 0.68f, waveTime);
        }
        if (!air) fxMinVy = 0.0f;
        fxAir = air;
        fxSw = sw;

        if (inW && moving && !air) {
            float dk = Clamp01(dep);
            rgTimer -= dt;
            stTimer -= dt;
            if (rgTimer <= 0.0f) {
                rgTimer = sw ? 0.30f : 0.22f;
                Ring(px + dx * 0.3f, pz + dz * 0.3f, sw ? 0.8f : 0.55f, sw ? 3.8f : 2.8f,
                     sw ? 1.8f : 1.4f, (sw ? 0.56f : 0.46f) * (0.45f + 0.55f * dk));
            }
            if (stTimer <= 0.0f) {
                stTimer = sw ? 0.32f : 0.25f;
                int n = sw ? 8 : 5;
                for (int j = 0; j < n; ++j) {
                    float a = rng.Next() * kTau, sp = 0.35f + rng.Next() * 0.65f;
                    Drop({px + dx * 0.3f + std::cos(a) * 0.2f, wy + 0.04f, pz + dz * 0.3f + std::sin(a) * 0.2f},
                         {std::cos(a) * sp + dx * 1.1f, 1.4f + rng.Next() * 1.8f * (0.5f + dk), std::sin(a) * sp + dz * 1.1f},
                         0.08f + rng.Next() * 0.08f, 0.60f + rng.Next() * 0.35f);
                }
            }
        } else {
            rgTimer = 0.0f; stTimer = 0.0f;
        }
    }

    void EmitWake(float dt, float px, float pz, float sy, float cy, float bv, float maxV, float waveTime) {
        float sp = std::abs(bv);
        if (bv > 1.2f) {
            wkOdo += sp * dt;
            wkHead = {wkClk, wkOdo, sy, cy, px - sy * 3.5f, pz - cy * 3.5f, px + sy * 4.4f, pz + cy * 4.4f, Clamp(sp / 8.0f, 0.25f, 1.0f)};
            wkOn = true;
            wkAcc -= dt;
            if (wkAcc <= 0.0f) {
                wkAcc = 0.07f;
                wkSamples.insert(wkSamples.begin(), wkHead);
                if (wkSamples.size() > 75) wkSamples.pop_back();
            }
        } else wkOn = false;

        wkSprayT -= dt;
        if (wkSprayT <= 0.0f && sp > 2.2f) {
            wkSprayT = 0.06f;
            float f = Clamp01(sp / maxV);
            float wy = SurfaceY(px, pz, waveTime) + 0.06f;
            if (bv > 0.0f) {
                int n = std::min(8, 2 + int(f * 5));
                for (int j = 0; j < n; ++j) {
                    float sd = rng.Next() < 0.5f ? -1.0f : 1.0f;
                    float lat = sd * (1.1f + rng.Next() * 2.2f) * (0.5f + f);
                    float up = (1.8f + rng.Next() * 2.8f) * (0.5f + f * 0.8f);
                    float fw = sp * 0.8f + rng.Next() * 1.2f;
                    Drop({px + sy * 3.4f + cy * sd * 0.7f, wy, pz + cy * 3.4f - sy * sd * 0.7f},
                         {sy * fw + cy * lat, up, cy * fw - sy * lat}, 0.08f + rng.Next() * 0.09f, 0.5f + rng.Next() * 0.45f);
                }
            }
            int m = std::min(5, 1 + int(f * 3));
            for (int j = 0; j < m; ++j) {
                float a = (rng.Next() - 0.5f) * 1.1f, bk = 1.0f + rng.Next() * 2.5f;
                Drop({px - sy * 3.5f + cy * a, wy, pz - cy * 3.5f - sy * a},
                     {-sy * bk + cy * a * 1.4f, 1.2f + rng.Next() * 2.4f * (0.4f + f), -cy * bk - sy * a * 1.4f},
                     0.08f + rng.Next() * 0.09f, 0.5f + rng.Next() * 0.45f);
            }
        }
    }

    void Step(float dt, float waveTime, float rainK = 0.0f) {
        float targetSea = Lerp(0.22f, 2.20f, SmoothStep(0.05f, 0.90f, rainK));
        seaScale += (targetSea - seaScale) * std::min(1.0f, dt * 0.65f);
        SeaScale() = seaScale;
        wkClk += dt;
        if (wkOn && wkClk - wkHead.t > 0.1f) wkOn = false;
        while (!wkSamples.empty() && wkClk - wkSamples.back().t > 4.6f) wkSamples.pop_back();
        for (auto& r : rings) {
            if (!r.active) continue;
            r.age += dt;
            if (r.age >= r.life) r.active = false;
        }
        float drag = std::exp(-1.3f * dt);
        for (auto& d : droplets) {
            if (!d.active) continue;
            d.age += dt;
            if (d.bubble) {
                d.vel.y = Lerp(d.vel.y, 1.45f, std::min(1.0f, dt * 3.5f));
                d.vel.x += std::sin(waveTime * 6.0f + d.pos.y * 5.0f) * 0.25f * dt;
                d.vel.x *= drag; d.vel.z *= drag;
                d.pos += d.vel * dt;
                float wy = SurfaceY(d.pos.x, d.pos.z, waveTime);
                if (d.age >= d.life || d.pos.y >= wy - 0.02f) {
                    if (d.pos.y >= wy - 0.05f && rng.Next() < 0.35f) Ring(d.pos.x, d.pos.z, 0.06f, 0.45f, 0.55f, 0.32f);
                    d.active = false;
                }
            } else {
                d.vel.y -= 13.0f * dt;
                d.vel.x *= drag; d.vel.z *= drag;
                d.pos += d.vel * dt;
                float wy = SurfaceY(d.pos.x, d.pos.z, waveTime);
                if (d.age >= d.life || (d.pos.y <= wy && d.vel.y < 0.0f)) {
                    if (d.age < d.life && d.size > 0.14f && rng.Next() < 0.25f) Ring(d.pos.x, d.pos.z, 0.1f, 0.8f, 0.7f, 0.35f);
                    d.active = false;
                }
            }
        }
        RebuildWakeMesh(waveTime);
    }

    void Render(const ShaderBank& sh, const TextureBank& tx, const Mat4& vp, const Vec3& camPos,
                const Vec3& playerPos, const Vec3& sunDir, const Vec3& sunCol, const Vec3& hor, const Vec3& zen,
                const Vec3& fogCol, float fogN, float fogF, float dayL, int gfx, float waveTime,
                const BoatShaderInfo* boats4, int boatCount,
                const Mat4& lightVP = Mat4::Identity(), GLuint shadowTex = 0, int shadowRes = 1024, bool useShadows = false,
                GLuint reflTex = 0, int viewW = 1280, int viewH = 720, bool useRefl = false) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);

        float gx = std::floor(playerPos.x / 2.0f) * 2.0f;
        float gz = std::floor(playerPos.z / 2.0f) * 2.0f;
        Mat4 model = Mat4::Translate({gx, -0.35f, gz});

        glUseProgram(sh.water.prog);
        sh.water.SetM4("u_model", model);
        sh.water.SetM4("u_vp", vp);
        sh.water.SetM4("u_lightVP", lightVP);
        sh.water.SetV3("u_depRect", {depCenter.x, depCenter.y, kDepSpan});
        sh.water.SetF1("u_time", waveTime);
        sh.water.SetF1("u_storm", seaScale);
        sh.water.SetF1("u_day", dayL);
        sh.water.SetF1("u_quality", float(gfx));
        sh.water.SetF1("u_aces", gfx >= 3 ? 1.0f : 0.0f);
        sh.water.SetF1("u_useShadow", (useShadows && gfx >= 2 && shadowTex != 0) ? 1.0f : 0.0f);
        sh.water.SetF1("u_useRefl", (useRefl && gfx >= 2 && reflTex != 0) ? 1.0f : 0.0f);
        sh.water.SetV2("u_screen", float(std::max(1, viewW)), float(std::max(1, viewH)));
        sh.water.SetF1("u_shSize", float(shadowRes));
        sh.water.SetV3("u_plPos", playerPos);
        sh.water.SetV3("u_camPos", camPos);
        sh.water.SetV3("u_sunDir", sunDir);
        sh.water.SetV3("u_sunCol", sunCol);
        sh.water.SetV3("u_horCol", hor);
        sh.water.SetV3("u_zenCol", zen);
        sh.water.SetV3("u_fogCol", fogCol);
        sh.water.SetF1("u_fogNear", fogN);
        sh.water.SetF1("u_fogFar", fogF);
        for (int i = 0; i < 4; ++i) {
            char bn[16], pn[16];
            std::snprintf(bn, 16, "u_btPos[%d]", i);
            std::snprintf(pn, 16, "u_btPose[%d]", i);
            if (i < boatCount) {
                sh.water.SetV4(bn, boats4[i].pos);
                sh.water.SetV3(pn, boats4[i].pose);
            } else {
                sh.water.SetV4(bn, {0, 0, 0, 0});
                sh.water.SetV3(pn, {0, 0, 0});
            }
        }
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tx.waterNormal);
        sh.water.SetI1("u_normalTex", 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, depTex);
        sh.water.SetI1("u_depTex", 1);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, (useShadows && gfx >= 2 && shadowTex != 0) ? shadowTex : tx.white);
        sh.water.SetI1("u_shadowMap", 2);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, (useRefl && gfx >= 2 && reflTex != 0) ? reflTex : tx.white);
        sh.water.SetI1("u_reflTex", 3);
        glDisable(GL_CULL_FACE);
        waterMesh.Draw();
        glEnable(GL_CULL_FACE);

        if (wakeMesh.indexCount > 0) {
            glUseProgram(sh.wake.prog);
            sh.wake.SetM4("u_vp", vp);
            sh.wake.SetF1("u_time", waveTime);
            sh.wake.SetF1("u_day", dayL);
            wakeMesh.Draw();
        }

        // Expanding water rings (follows wave elevation at ring center)
        glUseProgram(sh.unlit.prog);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tx.splashRing);
        sh.unlit.SetI1("u_tex", 0);
        for (const auto& r : rings) {
            if (!r.active || r.age < 0.0f) continue;
            float k = r.age / r.life;
            float e = 1.0f - std::pow(1.0f - k, 2.2f);
            float rad = Lerp(r.r0, r.r1, e);
            float al = r.peak * std::pow(1.0f - k, 1.4f) * std::min(1.0f, k * 8.0f);
            float y = SurfaceY(r.pos.x, r.pos.z, waveTime) + 0.045f;
            Mat4 mvp = vp * Mat4::TRS({r.pos.x, y, r.pos.z}, Quat::Identity(), {rad * 2.0f, 1.0f, rad * 2.0f});
            sh.unlit.SetM4("u_mvp", mvp);
            sh.unlit.SetV4("u_tint", {0.90f, 0.97f, 1.0f, al});
            ringQuad.Draw();
        }

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

private:
    Mulberry rng{4242u};

    static float BoatBeam(float lz) {
        float u = (lz + 3.4f) / 8.0f;
        if (u < 0.0f || u > 1.0f) return 0.0f;
        if (u < 0.55f) return 1.3f * (0.82f + 0.18f * std::min(1.0f, u / 0.12f));
        float t = (u - 0.55f) / 0.45f;
        return 1.3f * std::pow(std::max(0.0f, 1.0f - t * t), 0.55f);
    }

    // 3-strip Kelvin wake (stern churn + port/starboard bow V-waves) matching wakeUpd (script.js:1032-1048)
    void RebuildWakeMesh(float waveTime) {
        std::vector<const WakeSample*> chain;
        if (wkOn) chain.push_back(&wkHead);
        for (const auto& s : wkSamples) chain.push_back(&s);
        if (chain.size() < 2) { wakeMesh.indexCount = 0; return; }

        std::vector<Vertex> v;
        std::vector<uint32_t> idx;
        v.reserve(chain.size() * 6);
        idx.reserve(chain.size() * 18);

        for (int strip = 0; strip < 3; ++strip) {
            float ty = (strip == 0) ? 0.0f : 1.0f;
            float sg = (strip == 1) ? -1.0f : 1.0f;
            for (size_t i = 0; i + 1 < chain.size(); ++i) {
                const WakeSample& A = *chain[i];
                const WakeSample& B = *chain[i + 1];
                if (A.t - B.t > 0.35f) continue;
                uint32_t base = static_cast<uint32_t>(v.size());
                const WakeSample* ends[2] = {&A, &B};
                for (int e = 0; e < 2; ++e) {
                    const WakeSample& p = *ends[e];
                    float age = wkClk - p.t;
                    float f = Clamp01(age / 4.6f);
                    float dist = wkOdo - p.d;
                    float ox, oz, off, hw, k;
                    if (strip == 0) {
                        ox = p.cx; oz = p.cz; off = 0.0f;
                        hw = 0.5f + 1.5f * std::pow(f, 0.6f); k = p.k;
                    } else {
                        ox = p.bx; oz = p.bz;
                        off = sg * (BoatBeam(Clamp(4.4f - dist, -3.3f, 4.6f)) * 0.97f + 0.24f * dist + 0.2f * age);
                        hw = 0.35f + 0.9f * std::pow(f, 0.7f); k = p.k * 0.9f;
                    }
                    for (int q = 0; q < 2; ++q) {
                        float sd = q ? 1.0f : -1.0f;
                        float lat = off + sd * hw;
                        float wx = ox + p.cy * lat, wz = oz - p.sy * lat;
                        float wy = -0.35f + 0.07f + WaveHeightWorld(wx, wz, waveTime, worldSeed);
                        v.push_back({{wx, wy, wz}, {0, 1, 0}, {float(q), f}, {float(q), f, k, ty}});
                    }
                }
                idx.push_back(base); idx.push_back(base + 1); idx.push_back(base + 3);
                idx.push_back(base); idx.push_back(base + 3); idx.push_back(base + 2);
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
    Vec3 hemiSky{0.75f, 0.87f, 1.0f}, hemiGnd{0.42f, 0.35f, 0.22f};
    Vec3 horCol{0.7f, 0.82f, 0.95f}, midCol{0.45f, 0.68f, 0.95f}, zenCol{0.22f, 0.48f, 0.90f};
    Vec3 cloudCol{1.0f, 1.0f, 1.0f};
    float sunsetF = 0, nightF = 0, glowK = 0, dayLight = 1.0f, ovOffsetX = 0;

    struct PrecipDrop { Vec3 pos; float speed, seed; };
    struct RainSplash { Vec3 pos; float t; bool active = false; };
    struct ScreenDrop { float x, y, w, h, age; bool active = false; };
    struct CloudItem { Vec3 pos; Vec3 scale; };

    std::vector<PrecipDrop> precip;
    std::vector<RainSplash> rainSplashes;
    std::vector<ScreenDrop> screenDrops;
    std::vector<CloudItem> clouds;
    GPUMesh boltMesh;
    float boltLife = 0, splashAccum = 0, scrDropTimer = 0, thunderTimer = 9.0f;
    Mulberry rng{777u};

    void Init() {
        precip.resize(420);
        for (auto& d : precip) ResetDrop(d, {0, 2, 0}, true);
        rainSplashes.resize(120);
        screenDrops.resize(14);
        clouds.resize(28);
        for (auto& c : clouds) {
            c.pos = {(rng.Next() - 0.5f) * 240.0f, 46.0f + rng.Next() * 14.0f, (rng.Next() - 0.5f) * 240.0f};
            c.scale = {5.5f + rng.Next() * 4.5f, 2.2f + rng.Next() * 1.2f, 4.0f + rng.Next() * 3.0f};
        }
    }

    void Destroy() { boltMesh.Destroy(); }

    float RainX() const { return K * (isSnow ? 0.5f : 1.0f); }

    void Reset(bool dayC, bool wxC) {
        dc = dayC; wc = wxC; cur = WType::Clear; t = 90.0f;
        cl = 0; k = 0; K = 0; wind = 0.12f; wg = 0; flash = 0; boltLife = 0;
        for (auto& s : rainSplashes) s.active = false;
        for (auto& d : screenDrops) d.active = false;
    }

    void Step(float dt, float& gameT, int& day, float& feedDayMsg, RimbaAudio& audio, WaterSystem& water,
              const Vec3& playerPos, Biome bm, bool snowBiome, bool playerSheltered, float shelterK, float brightSetting,
              int gfx, uint32_t seed) {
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
        ovOffsetX = std::fmod(ovOffsetX + dt * 0.002f * (1.0f + wind * 3.0f), 1.0f);

        // 3D Branching Lightning & Thunder during Storm
        flash *= std::exp(-dt * 6.0f);
        boltLife = std::max(0.0f, boltLife - dt);
        if (cur == WType::Storm && K > 0.6f && !dry) {
            thunderTimer -= dt;
            if (thunderTimer <= 0.0f) {
                thunderTimer = 4.0f + rng.Next() * 10.0f;
                flash = 1.0f;
                boltLife = 0.18f;
                float a = rng.Next() * kTau, d = 45.0f + rng.Next() * 65.0f;
                float bx = playerPos.x + std::sin(a) * d, bz = playerPos.z + std::cos(a) * d;
                float by = std::max(WorldGen::Height(bx, bz, seed), -0.35f);
                RebuildBoltMesh(bx, by, bz);
                audio.Play("thunder", Clamp(1.2f - d / 160.0f, 0.35f, 1.0f));
            }
        }

        // Sky & Sun lighting matching skyPal / skyUpd / wxSky (script.js:325-347, 1333-1335)
        float ang = (gameT - 0.25f) * kTau;
        float e = std::cos(ang);
        dayLight = Clamp01(e * 1.3f + 0.25f);
        sunsetF = std::exp(-((e - 0.03f) * (e - 0.03f)) / (0.17f * 0.17f));
        nightF = Clamp01((-e - 0.08f) * 5.0f);
        glowK = (sunsetF * 1.1f + 0.25f * Clamp01(e * 2.0f)) * (1.0f - 0.8f * cl);

        Vec3 rawSun{std::sin(ang) * 90.0f, e * 90.0f, 25.0f};
        sunDir = (e >= 0.0f ? rawSun : Vec3{-rawSun.x, std::max(14.0f, -rawSun.y), -25.0f}).Normalized();
        moonDir = (-rawSun).Normalized();

        struct SkyStop { float e; Vec3 hor, mid, zen; };
        const SkyStop stops[6] = {
            {-0.40f, {0.03f,0.05f,0.12f}, {0.02f,0.03f,0.09f}, {0.01f,0.015f,0.05f}},
            {-0.18f, {0.12f,0.08f,0.26f}, {0.06f,0.05f,0.18f}, {0.02f,0.025f,0.09f}},
            {-0.06f, {0.60f,0.22f,0.45f}, {0.32f,0.15f,0.42f}, {0.09f,0.08f,0.26f}},
            { 0.02f, {1.00f,0.42f,0.20f}, {0.82f,0.28f,0.48f}, {0.24f,0.18f,0.52f}},
            { 0.14f, {1.00f,0.68f,0.40f}, {0.82f,0.55f,0.66f}, {0.32f,0.40f,0.74f}},
            { 0.38f, {0.70f,0.82f,0.95f}, {0.45f,0.68f,0.95f}, {0.22f,0.48f,0.90f}}
        };
        int idx = 0;
        while (idx < 4 && e > stops[idx + 1].e) ++idx;
        float span = std::max(0.01f, stops[idx + 1].e - stops[idx].e);
        float sq = Smooth(Clamp01((e - stops[idx].e) / span));
        horCol = Lerp(stops[idx].hor, stops[idx + 1].hor, sq);
        midCol = Lerp(stops[idx].mid, stops[idx + 1].mid, sq);
        zenCol = Lerp(stops[idx].zen, stops[idx + 1].zen, sq);

        if (cl > 0.01f || flash > 0.01f) {
            auto wxTint = [&](Vec3& col) {
                float lum = (col.x * 0.3f + col.y * 0.59f + col.z * 0.11f) * (1.0f - 0.32f * cl);
                float m = cl * 0.8f;
                col.x += (lum * 0.93f - col.x) * m;
                col.y += (lum * 0.98f - col.y) * m;
                col.z += (lum * 1.06f - col.z) * m;
                if (flash > 0.01f) {
                    col.x += (1.0f - col.x) * flash * 0.75f;
                    col.y += (1.0f - col.y) * flash * 0.75f;
                    col.z += (1.0f - col.z) * flash * 0.80f;
                }
            };
            wxTint(horCol); wxTint(midCol); wxTint(zenCol);
        }

        float br = Clamp(brightSetting, 0.40f, 1.60f);
        float nightCurve = br * br * 0.55f + br * 0.45f;
        float skyBr = Lerp(1.0f, br, 0.45f);
        auto clampCol = [](Vec3 c) -> Vec3 {
            return {Clamp(c.x, 0.0f, 1.0f), Clamp(c.y, 0.0f, 1.0f), Clamp(c.z, 0.0f, 1.0f)};
        };
        horCol = clampCol(horCol * skyBr);
        midCol = clampCol(midCol * skyBr);
        zenCol = clampCol(zenCol * skyBr);

        float ovs = Smooth(Clamp01(cl));
        float sunI = (e >= 0.0f ? 0.92f * Clamp01(e * 3.0f) : 0.28f * Clamp01(-e * 3.0f)) *
                     (gfx >= 3 ? 1.45f : 1.0f) * std::max(0.04f, 1.0f - 0.9f * ovs - 0.06f * Clamp01(K)) * br;
        Vec3 sunBase = (e >= 0.0f) ? Vec3{1.0f, Lerp(0.93f, 0.50f, sunsetF), Lerp(0.82f, 0.28f, sunsetF)}
                                   : Vec3{0.62f, 0.70f, 1.0f};
        sunCol = sunBase * sunI + Vec3{0.8f, 0.87f, 1.0f} * flash * 1.3f;

        float l = dayLight;
        float nightAmb = std::max(0.09f, 0.245f * nightCurve);
        float dayAmb = 0.65f * br;
        float ambBase = Lerp(nightAmb, dayAmb, l) + ovs * l * 0.28f * br + flash * 1.1f;
        ambCol = Vec3{Lerp(1.0f, 0.82f, sunsetF), Lerp(1.0f, 0.64f, sunsetF), Lerp(1.0f, 0.92f, sunsetF)} * ambBase;

        float hemiBr = Lerp(nightCurve, br, l);
        float hemiI = (gfx >= 3 ? (0.14f + 0.36f * l + ovs * l * 0.34f) : (0.06f + 0.14f * l)) * hemiBr + flash * 0.6f;
        hemiSky = Vec3{0.75f, 0.87f, 1.0f} * hemiI;
        hemiGnd = Vec3{0.42f, 0.35f, 0.22f} * hemiI;

        cloudCol = clampCol(Vec3{Lerp(0.22f + 0.78f * l, 1.0f, sunsetF * 0.8f),
                                 Lerp(0.26f + 0.74f * l, 0.58f, sunsetF * 0.8f),
                                 Lerp(0.40f + 0.60f * l, 0.66f, sunsetF * 0.8f)} * (1.0f - 0.55f * cl) * skyBr);

        // Clouds drift around player
        for (auto& c : clouds) {
            c.pos.x += dt * 1.5f;
            if (c.pos.x - playerPos.x > 120.0f) c.pos.x -= 240.0f;
            if (c.pos.x - playerPos.x < -120.0f) c.pos.x += 240.0f;
            if (c.pos.z - playerPos.z > 120.0f) c.pos.z -= 240.0f;
            if (c.pos.z - playerPos.z < -120.0f) c.pos.z += 240.0f;
        }

        // Precipitation + ground/water rain splashes + camera lens wet droplets
        if (K > 0.03f) {
            for (auto& d : precip) {
                d.pos.y -= (isSnow ? d.speed * 0.14f : d.speed * 1.3f) * dt;
                d.pos.x += wind * (isSnow ? 1.5f : 4.8f) * dt;
                if (d.pos.y < playerPos.y - 2.0f || std::abs(d.pos.x - playerPos.x) > 16.0f || std::abs(d.pos.z - playerPos.z) > 16.0f) {
                    ResetDrop(d, playerPos, false);
                }
            }
            if (gfx >= 2 && !isSnow) {
                splashAccum += K * (gfx >= 3 ? 95.0f : 42.0f) * dt;
                while (splashAccum >= 1.0f) {
                    splashAccum -= 1.0f;
                    float a = rng.Next() * kTau, r = 1.5f + rng.Next() * 11.5f;
                    float rx = playerPos.x + std::cos(a) * r, rz = playerPos.z + std::sin(a) * r;
                    float ry = std::max(WorldGen::Height(rx, rz, seed), -0.35f) + 0.04f;
                    for (auto& s : rainSplashes) {
                        if (!s.active) { s.pos = {rx, ry, rz}; s.t = 0; s.active = true; break; }
                    }
                    if (rng.Next() < 0.25f) water.Ring(rx, rz, 0.1f, 0.65f, 0.42f, 0.4f);
                }
            }
        }
        for (auto& s : rainSplashes) {
            if (!s.active) continue;
            s.t += dt;
            if (s.t >= 0.38f) s.active = false;
        }

        // Camera screen raindrops in Ultra heavy rain (script.js:1403-1404)
        scrDropTimer -= dt;
        if (gfx >= 3 && K > 0.4f && !isSnow && !playerSheltered && scrDropTimer <= 0.0f) {
            scrDropTimer = 0.24f + rng.Next() * 0.45f;
            for (auto& sd : screenDrops) {
                if (!sd.active) {
                    float sz = 10.0f + rng.Next() * 20.0f;
                    sd = {rng.Next(), rng.Next() * 0.78f, sz, sz * 1.32f, 0.0f, true};
                    break;
                }
            }
        }
        for (auto& sd : screenDrops) {
            if (!sd.active) continue;
            sd.age += dt;
            if (sd.age >= 3.2f) sd.active = false;
        }
    }

    std::string WeatherWord() const {
        if (K > 0.25f && cur != WType::Clear) {
            if (cur == WType::Storm) return isSnow ? "Badai salju" : "Badai";
            return isSnow ? "Salju" : "Hujan";
        }
        return cl > 0.35f ? "Berawan" : "Cerah";
    }

private:
    void ResetDrop(PrecipDrop& d, const Vec3& center, bool randY) {
        d.pos = {center.x + (rng.Next() - 0.5f) * 28.0f,
                 center.y + (randY ? rng.Next() * 16.0f : 12.0f + rng.Next() * 5.0f),
                 center.z + (rng.Next() - 0.5f) * 28.0f};
        d.speed = 14.0f + rng.Next() * 6.0f;
        d.seed = rng.Next() * kTau;
    }

    void RebuildBoltMesh(float bx, float by, float bz) {
        std::vector<Vertex> v;
        std::vector<uint32_t> idx;
        Vec3 curP{bx, by + 95.0f, bz}, forkP{curP};
        auto addSeg = [&](const Vec3& a, const Vec3& b) {
            Vec3 offs[3] = {{0,0,0}, {0.22f,0,0}, {0,0,0.22f}};
            for (const auto& o : offs) {
                uint32_t i0 = static_cast<uint32_t>(v.size());
                v.push_back({a + o, {0,1,0}, {0,0}, {0.88f, 0.93f, 1.0f, 1.0f}});
                v.push_back({b + o, {0,1,0}, {1,1}, {0.88f, 0.93f, 1.0f, 1.0f}});
                idx.push_back(i0); idx.push_back(i0 + 1);
            }
        };
        float px = bx, pz = bz;
        for (int i = 1; i <= 14; ++i) {
            px += (rng.Next() - 0.5f) * 9.0f;
            pz += (rng.Next() - 0.5f) * 9.0f;
            Vec3 nxt{px, Lerp(by + 95.0f, by, i / 14.0f), pz};
            addSeg(curP, nxt);
            curP = nxt;
            if (i == 5) forkP = nxt;
        }
        Vec3 f = forkP;
        for (int i = 0; i < 5; ++i) {
            Vec3 nxt{f.x + (rng.Next() - 0.3f) * 8.0f, f.y - 8.0f - rng.Next() * 6.0f, f.z + (rng.Next() - 0.5f) * 8.0f};
            addSeg(f, nxt);
            f = nxt;
        }
        boltMesh.UpdateDynamic(v, idx);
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
