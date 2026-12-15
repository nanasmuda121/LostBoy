#pragma once
#include "rimba_math.hpp"
#include "rimba_meshes.hpp"
#include "rimba_textures.hpp"
#include "rimba_player_boat.hpp"
#include "rimba_audio.hpp"
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>

namespace rimba {

// Multi-room interactive home prologue & epilogue stage
enum class HomeStage {
    None = 0,
    IntroWakeUp,      // 0..5.2s: Sleeping in bed -> kitchen crash -> sit-up, swing legs, stand
    IntroExplore,     // Player freely walks, jumps, punches around the house until entering Kitchen
    IntroPortalOpen,  // 0..2.75s: Kitchen anomaly opens portal, props whirl, Kakek staggers & shields face
    IntroPortalSuck,  // 0..3.45s: Full 16-node Verlet ragdoll hurled airborne & spiraled into portal
    OutroReturn       // 0..13.5s: Ragdoll drop out of closing portal -> stand up -> walk to armchair & rest
};

// 16-node Verlet articulated humanoid ragdoll matching BoyRig bones (0..12) + tips (13=headTop, 14=handL, 15=handR)
struct PlayerRagdoll {
    Vec3 pos[16]{};
    Vec3 prev[16]{};
    struct Link { uint8_t a, b; float len; };
    std::vector<Link> links;
    bool active = false;

    void InitFromBoy(const BoyRig& boy, const Vec3& launchVel, const Vec3& angSpread) {
        links.clear();
        const int gIdx = 0;
        if (!boy.playerModels[gIdx].valid) { active = false; return; }
        const SkinnedPlayerModel& pm = boy.playerModels[gIdx];
        const Vec3* pv = pm.pivs;

        auto boneWorldPos = [&](int b) -> Vec3 {
            return {boy.boneWorld[b].m[12], boy.boneWorld[b].m[13], boy.boneWorld[b].m[14]};
        };

        for (int b = 0; b < 13; ++b) pos[b] = boneWorldPos(b);
        pos[13] = boy.boneWorld[B_HEAD].TransformPoint(Vec3{0.0f, 0.25f, 0.0f});
        pos[14] = boy.handLWorld.TransformPoint(Vec3{0.0f, 0.0f, 0.0f});
        pos[15] = boy.handRWorld.TransformPoint(Vec3{0.0f, 0.0f, 0.0f});

        Vec3 hipsCenter = pos[0];
        for (int k = 0; k < 16; ++k) {
            // Add slight rotational/limb flail spread around torso center so limbs react dynamically
            Vec3 rel = pos[k] - hipsCenter;
            Vec3 iv = launchVel + Cross(angSpread, rel);
            if (k == 14 || k == 15) iv.y += 1.4f;
            if (k == 9  || k == 12) iv.y -= 0.4f;
            prev[k] = pos[k] - iv * 0.016f;
        }

        // Exact rest-pose bone distances keep torso rigid and limbs anatomical
        Vec3 rest[16];
        for (int b = 0; b < 13; ++b) rest[b] = pv[b];
        rest[13] = pv[B_HEAD] + Vec3{0.0f, 0.25f, 0.0f};
        rest[14] = pm.handL;
        rest[15] = pm.handR;

        auto addL = [&](uint8_t a, uint8_t b) {
            float d = (rest[b] - rest[a]).Len();
            links.push_back({a, b, std::max(0.05f, d)});
        };
        uint8_t pairs[][2] = {
            // Rigid pelvis-ribcage tetrahedra (prevents folding or flattening)
            {0,1}, {1,2}, {2,13},
            {0,3}, {0,5}, {1,3}, {1,5}, {3,5},
            {0,7}, {0,10}, {7,10}, {7,5}, {10,3},
            // Soft posture guards on spine & head
            {0,2}, {3,2}, {5,2},
            // Arms & Forearms & Hands
            {3,4}, {4,14}, {5,6}, {6,15},
            // Thighs, Shins & Feet
            {7,8}, {8,9}, {10,11}, {11,12}
        };
        for (auto& pr : pairs) addL(pr[0], pr[1]);
        active = true;
    }

    template <typename ClampBoxFn>
    void Step(float dt, const Vec3& portalCtr, bool vortexOn, float vortexPull, float swirlSpd, ClampBoxFn&& clampBox) {
        if (!active || dt <= 0.0f) return;
        float h = std::min(dt, 0.033f);
        const int sub = 6;
        float sdt = h / float(sub);
        float damp = vortexOn ? 0.992f : 0.985f;
        Vec3 swirlAxis = Vec3{0.12f, 0.96f, 0.25f}.Normalized();

        for (int st = 0; st < sub; ++st) {
            for (int k = 0; k < 16; ++k) {
                Vec3 v = (pos[k] - prev[k]) * damp;
                prev[k] = pos[k];
                Vec3 acc{0.0f, -15.5f, 0.0f};
                if (vortexOn) {
                    Vec3 toC = portalCtr - pos[k];
                    float d = std::max(0.25f, toC.Len());
                    Vec3 dir = toC * (1.0f / d);
                    Vec3 tang = Cross(swirlAxis, dir);
                    if (tang.LenSq() > 1e-4f) tang = tang.Normalized();
                    // Buoyant updraft + accelerating vortex pull + circular swirl
                    acc = Vec3{0.0f, 6.5f - (pos[k].y - portalCtr.y) * 3.5f, 0.0f}
                        + dir * (vortexPull * (1.0f + 1.4f / std::max(0.6f, d)))
                        + tang * swirlSpd;
                    if (k == 14 || k == 15) acc += tang * 3.2f; // hands whip outward slightly
                }
                pos[k] += v + acc * (sdt * sdt);
            }

            // Distance + Floor + Interior Wall/Counter containment
            for (int it = 0; it < 6; ++it) {
                for (const auto& lk : links) {
                    Vec3& a = pos[lk.a];
                    Vec3& b = pos[lk.b];
                    Vec3 d = b - a;
                    float len = d.Len();
                    if (len < 1e-5f) continue;
                    float diff = (len - lk.len) / len;
                    Vec3 corr = d * (0.48f * diff);
                    a += corr;
                    b -= corr;
                }
                for (int k = 0; k < 16; ++k) {
                    float minY = (k == 9 || k == 12 || k == 14 || k == 15) ? 0.04f : 0.08f;
                    if (pos[k].y < minY) {
                        Vec3 v = pos[k] - prev[k];
                        pos[k].y = minY;
                        // Floor friction on ground contact
                        prev[k].x = pos[k].x - v.x * 0.72f;
                        prev[k].z = pos[k].z - v.z * 0.72f;
                        prev[k].y = pos[k].y + std::max(0.0f, v.y * 0.16f);
                    }
                    if (pos[k].y > 3.25f) pos[k].y = 3.25f;
                    clampBox(pos[k]);
                }
            }
        }
    }
};

class HomeScene {
public:
    struct Collider {
        float x0, y0, z0, x1, y1, z1;
        bool walkableTop = false;
        bool occludesCam = true;
        const char* tag = "wood"; // "wood", "metal", "soft"
    };

    struct HomeProp {
        std::string name;
        Vec3 pos, vel, homePos, scl, ang, angVel;
        Vec4 col;
        int shape = 0; // 0=pot(cyl/box+lid), 1=pan(flat+handle), 2=kettle, 3=bowl/plate, 4=book
        const char* hitSfx = "mine";
        bool dynamic = false;
        bool punched = false;
    };

    HomeStage stage = HomeStage::None;
    float stageT = 0.0f;
    float exploreT = 0.0f;
    uint32_t cues = 0;
    bool isOutro = false;
    float walkAccum = 0.0f;
    float punchCd = 0.0f;
    float fireFlicker = 0.0f;
    Vec3 camPos{0, 2, -2}, camTgt{0, 1, 0};
    float camFov = 66.0f;
    Vec3 shakeOff{0, 0, 0};
    Vec3 walkStartPos{1.95f, 0, 2.25f};

    std::vector<Collider> cols;
    std::vector<HomeProp> props;
    PlayerRagdoll ragdoll;

    const Vec3 portalCenter{2.55f, 1.62f, 3.85f};
    const Vec3 bedSleepRoot{-5.25f, 0.56f, -3.70f};
    const Vec3 bedExitFloor{-4.15f, 0.00f, -2.25f};
    const Vec3 livingChairPos{1.35f, 0.00f, -3.75f};

    void Init(bool outroMode) {
        isOutro = outroMode;
        stage = outroMode ? HomeStage::OutroReturn : HomeStage::IntroWakeUp;
        stageT = 0.0f;
        exploreT = 0.0f;
        cues = 0;
        walkAccum = 0.0f;
        punchCd = 0.0f;
        ragdoll.active = false;
        shakeOff = {0, 0, 0};
        BuildColliders();
        BuildProps(outroMode);
    }

    bool IsControllingPlayer() const { return stage == HomeStage::IntroExplore; }
    bool IsRagdollActive() const { return ragdoll.active; }

    void ResetAnimOverrides(BoyRig& boy) const {
        (void)boy;
    }

    // Resolve horizontal & vertical player collision inside the multi-room house
    float FloorYAt(float x, float z, float curY) const {
        float best = 0.0f;
        const float r = 0.28f;
        for (const auto& c : cols) {
            if (!c.walkableTop) continue;
            if (x + r > c.x0 && x - r < c.x1 && z + r > c.z0 && z - r < c.z1) {
                if (curY >= c.y1 - 0.34f && c.y1 > best) best = c.y1;
            }
        }
        return best;
    }

    bool CanStandAt(float x, float z, float y) const {
        const float r = 0.32f;
        if (x < -6.22f + r || x > 5.82f - r || z < -5.62f + r || z > 6.02f - r) return false;
        for (const auto& c : cols) {
            if (x + r > c.x0 && x - r < c.x1 && z + r > c.z0 && z - r < c.z1) {
                if (c.walkableTop) {
                    if (y < c.y1 - 0.34f && y + 1.65f > c.y0) return false;
                } else {
                    if (y < c.y1 - 0.05f && y + 1.65f > c.y0) return false;
                }
            }
        }
        return true;
    }

    void ClampPointOutsideSolid(Vec3& p) const {
        p.x = Clamp(p.x, -6.12f, 5.72f);
        p.z = Clamp(p.z, -5.52f, 5.92f);
        for (const auto& c : cols) {
            if (!c.occludesCam && !c.walkableTop) continue;
            if (p.y >= c.y0 && p.y <= c.y1 + 0.08f &&
                p.x >= c.x0 - 0.14f && p.x <= c.x1 + 0.14f &&
                p.z >= c.z0 - 0.14f && p.z <= c.z1 + 0.14f) {
                float dl = std::abs(p.x - (c.x0 - 0.14f));
                float dr = std::abs((c.x1 + 0.14f) - p.x);
                float df = std::abs(p.z - (c.z0 - 0.14f));
                float db = std::abs((c.z1 + 0.14f) - p.z);
                float dt = std::abs((c.y1 + 0.08f) - p.y);
                float m = std::min({dl, dr, df, db, dt});
                if (m == dt) p.y = c.y1 + 0.08f;
                else if (m == dl) p.x = c.x0 - 0.14f;
                else if (m == dr) p.x = c.x1 + 0.14f;
                else if (m == df) p.z = c.z0 - 0.14f;
                else p.z = c.z1 + 0.14f;
            }
        }
    }

    // Clamp 3P camera ray against partition walls & tall furniture so rooms never clip
    Vec3 ResolveCameraPos(const Vec3& target, float yaw, float pitch, float armDist) const {
        float cp = std::cos(pitch), sp = std::sin(pitch);
        Vec3 armDir{-std::sin(yaw) * cp, sp, -std::cos(yaw) * cp};
        float bestD = armDist;
        const int steps = 22;
        for (int i = 1; i <= steps; ++i) {
            float d = 0.45f + (armDist - 0.45f) * (float(i) / float(steps));
            Vec3 pt = target + armDir * d;
            bool hit = (pt.y < 0.25f || pt.y > 3.22f || pt.x < -6.12f || pt.x > 5.72f || pt.z < -5.52f || pt.z > 5.92f);
            if (!hit) {
                for (const auto& c : cols) {
                    if (!c.occludesCam) continue;
                    if (pt.x >= c.x0 - 0.16f && pt.x <= c.x1 + 0.16f &&
                        pt.y >= c.y0 - 0.12f && pt.y <= c.y1 + 0.12f &&
                        pt.z >= c.z0 - 0.16f && pt.z <= c.z1 + 0.16f) {
                        hit = true;
                        break;
                    }
                }
            }
            if (hit) {
                bestD = std::max(0.55f, 0.45f + (armDist - 0.45f) * (float(std::max(0, i - 1)) / float(steps)));
                break;
            }
        }
        Vec3 out = target + armDir * bestD;
        out.x = Clamp(out.x, -6.10f, 5.70f);
        out.z = Clamp(out.z, -5.50f, 5.90f);
        out.y = Clamp(out.y, 0.26f, 3.20f);
        return out;
    }

    void TriggerPunch(const PlayerState& ps, BoyRig& boy, RimbaAudio& audio, std::string& outToast) {
        if (stage != HomeStage::IntroExplore || punchCd > 0.0f) return;
        punchCd = 0.34f;
        boy.TriggerAction(false, false);
        audio.Play("swing", 0.55f, 0.95f);

        Vec3 fwd{std::sin(ps.ry), 0.0f, std::cos(ps.ry)};
        Vec3 pHit{ps.x + fwd.x * 1.10f, ps.y + 0.92f, ps.z + fwd.z * 1.10f};
        // Check loose dynamic props first
        for (auto& pr : props) {
            if ((pr.pos - pHit).LenSq() < 0.85f * 0.85f) {
                pr.dynamic = true;
                pr.punched = true;
                pr.vel = fwd * 4.2f + Vec3{0.0f, 2.8f, 0.0f};
                pr.angVel = {260.0f, 190.0f, 140.0f};
                audio.Play(pr.hitSfx, 0.85f, 1.05f);
                outToast = "Kelontang! Suara berasal dari dapur!";
                return;
            }
        }
        // Check furniture collision feedback
        for (const auto& c : cols) {
            if (pHit.x >= c.x0 - 0.35f && pHit.x <= c.x1 + 0.35f &&
                pHit.z >= c.z0 - 0.35f && pHit.z <= c.z1 + 0.35f &&
                pHit.y >= c.y0 - 0.2f && pHit.y <= c.y1 + 0.2f) {
                audio.Play(std::strcmp(c.tag, "metal") == 0 ? "mine" : (std::strcmp(c.tag, "soft") == 0 ? "hit" : "chop"), 0.70f, 0.92f);
                return;
            }
        }
    }

    // Returns true while still inside House film/explore; false when film finishes & transitions out
    bool Step(float dt, float simNow, PlayerState& ps, BoyRig& boy, const World& world,
              RimbaAudio& audio, float joyX, float joyY, bool jumpPressed,
              float yaw, float pitch, std::string& outTitle, std::string& outSub,
              std::string& outToast, Vec3& outCurtainRgb, float& outCurtainAlpha) {
        stageT += dt;
        punchCd = std::max(0.0f, punchCd - dt);
        fireFlicker = 0.85f + 0.15f * std::sin(simNow * 14.0f) + 0.08f * std::cos(simNow * 27.0f);
        shakeOff = {0, 0, 0};

        // Step loose physics props (clattering, portal swirl, floor bounces)
        bool vortexActive = (stage == HomeStage::IntroPortalOpen || stage == HomeStage::IntroPortalSuck);
        float vortexT = (stage == HomeStage::IntroPortalOpen) ? stageT : (stage == HomeStage::IntroPortalSuck ? 2.75f + stageT : 0.0f);
        StepProps(dt, simNow, vortexActive, vortexT);

        if (stage == HomeStage::IntroWakeUp) {
            outCurtainRgb = {0, 0, 0};
            outCurtainAlpha = (stageT < 0.7f) ? (1.0f - Clamp01(stageT / 0.7f)) : 0.0f;

            // 1. Kitchen loud clatter bang at t = 1.45s
            if (stageT >= 1.45f && (cues & 1u) == 0u) {
                cues |= 1u;
                KickKitchenClatterProps();
                audio.Play("mine", 1.0f, 0.88f);
                audio.Play("hit", 0.95f, 0.74f);
                audio.Play("chop", 0.85f, 0.78f);
            }
            if (stageT >= 1.75f && (cues & 2u) == 0u) {
                cues |= 2u;
                audio.Play("mine", 0.80f, 1.16f);
            }

            // Smooth wake-up pose blending UAL2 clips & eased bed-exit trajectories (ps.y kept 0 so hipsPos.y is exact world Y!)
            ps = PlayerState{};
            ps.hp = 100.0f;
            float wakeBob = std::sin(simNow * 2.0f);

            if (stageT < 1.50f) {
                ps.x = bedSleepRoot.x; ps.y = 0.0f; ps.z = bedSleepRoot.z;
                ps.ry = kPi * 0.5f;
                outTitle = "PROLOG · MALAM DI RUMAH KAKEK";
                outSub = "Kakek sedang tertidur lelap di kamarnya...";
            } else if (stageT < 2.25f) {
                ps.x = bedSleepRoot.x; ps.y = 0.0f; ps.z = bedSleepRoot.z;
                ps.ry = kPi * 0.5f;
                outTitle = "BRAK!! KLANG!!";
                outSub = "Tiba-tiba suara ribut panci berjatuhan terdengar dari arah dapur!";
            } else if (stageT < 3.65f) {
                float u = Smooth(Clamp01((stageT - 2.25f) / 1.40f));
                ps.x = Lerp(bedSleepRoot.x, -4.35f, u);
                ps.y = 0.0f;
                ps.z = Lerp(bedSleepRoot.z, -2.85f, u);
                ps.ry = Lerp(kPi * 0.5f, 0.28f, u);
                ps.sit = true;
                outTitle = "ADA APA DI DAPUR?!";
                outSub = "Kakek terbangun dan beranjak turun dari tempat tidur...";
            } else {
                float u = Smooth(Clamp01((stageT - 3.65f) / 1.45f));
                ps.x = Lerp(-4.35f, bedExitFloor.x, u);
                ps.y = 0.0f;
                ps.z = Lerp(-2.85f, bedExitFloor.z, u);
                ps.ry = Lerp(0.28f, 0.52f, u);
                ps.sit = false;
                ps.mv = (u > 0.25f && u < 0.85f) ? 0.35f : 0.0f;
                outTitle = "SUARA ANEH DARI DAPUR";
                outSub = "Cek dapur untuk melihat apa yang terjadi!";
            }

            boy.UpdateAnimation(ps, world, dt, simNow, false, 0.0f, false, false, false, false,
                                Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), 0.0f);
            ApplyWakeUpKeyframes(stageT, wakeBob, ps, boy);

            // Smooth cinematic camera: bedside -> hallway peek on crash -> smooth behind-player follow!
            if (stageT < 1.50f) {
                float u = stageT / 1.50f;
                camTgt = {-4.75f, 0.85f, -3.55f};
                camPos = {Lerp(-2.55f, -2.75f, u), Lerp(1.85f, 1.72f, u), Lerp(-1.95f, -2.15f, u)};
                camFov = 58.0f;
            } else if (stageT < 2.35f) {
                float sh = std::max(0.0f, 1.0f - (stageT - 1.45f) / 0.65f) * 0.055f;
                shakeOff = {std::sin(simNow * 64.0f) * sh, std::cos(simNow * 78.0f) * sh, 0.0f};
                float u = Smooth(Clamp01((stageT - 1.50f) / 0.85f));
                camTgt = Lerp(Vec3{-4.75f, 0.95f, -3.55f}, Vec3{-2.45f, 1.15f, -2.35f}, u) + shakeOff;
                camPos = Lerp(Vec3{-2.75f, 1.72f, -2.15f}, Vec3{-2.55f, 1.80f, -4.45f}, u) + shakeOff;
                camFov = Lerp(58.0f, 64.0f, u);
            } else {
                float u = Smooth(Clamp01((stageT - 2.35f) / 2.85f));
                Vec3 tgtAim{bedExitFloor.x, 1.46f, bedExitFloor.z};
                Vec3 camAim = ResolveCameraPos(tgtAim, yaw, pitch, 3.8f);
                camTgt = Lerp(Vec3{-3.65f, 1.05f, -2.85f}, tgtAim, u);
                camPos = Lerp(Vec3{-2.55f, 1.80f, -4.45f}, camAim, u);
                camFov = Lerp(64.0f, 65.0f, u);
            }

            if (stageT >= 5.20f) {
                stage = HomeStage::IntroExplore;
                stageT = 0.0f;
                cues = 0;
                ps.x = bedExitFloor.x; ps.y = 0.0f; ps.z = bedExitFloor.z; ps.ry = yaw;
                ps.sit = false; ps.air = false; ps.vy = 0.0f; ps.vx = ps.vz = 0.0f;
                outToast = "Bebas keliling rumah! Pergi ke dapur untuk memeriksa keributan.";
            }
            return true;
        }

        if (stage == HomeStage::IntroExplore) {
            exploreT += dt;
            outCurtainAlpha = 0.0f;
            outTitle = "JELAJAHI RUMAH KAKEK";
            outSub = "Jalan bebas keliling rumah & pergi ke DAPUR untuk cek suara ribut!";

            // Faint mysterious kitchen shimmer audio when approaching dining/kitchen doorway
            float distK = std::hypot(ps.x - 1.6f, ps.z - 2.6f);
            if (distK < 5.2f && (cues & 1u) == 0u) {
                cues |= 1u;
                audio.Play("flare", 0.38f, 0.72f);
                KickSecondaryPot();
            }

            // Player movement (only Walk, Jump, Punch + Camera Orbit!)
            float mg = std::min(1.0f, std::hypot(joyX, joyY));
            float tvx = 0.0f, tvz = 0.0f;
            ps.mv = 0.0f; ps.runNow = false; ps.moving = false; ps.sit = false; ps.sneak = false;
            if (mg > 0.14f) {
                ps.mv = mg; ps.moving = true;
                float sy = std::sin(yaw), cy = std::cos(yaw);
                float vx = sy * -joyY + cy * joyX, vz = cy * -joyY - sy * joyX;
                float n = std::max(1e-4f, std::hypot(vx, vz));
                float sp = 4.35f * mg;
                tvx = (vx / n) * sp; tvz = (vz / n) * sp;
                ps.ry += WrapAngle(std::atan2(vx, vz) - ps.ry) * std::min(1.0f, dt * 12.0f);
                ps.wk += dt * 9.5f * mg;
            }
            float grip = ps.air ? 4.5f : 15.0f;
            ps.vx += (tvx - ps.vx) * std::min(1.0f, dt * grip);
            ps.vz += (tvz - ps.vz) * std::min(1.0f, dt * grip);
            float spd = std::hypot(ps.vx, ps.vz);
            if (spd > 0.03f) {
                float dx = ps.vx * dt, dz = ps.vz * dt;
                if (CanStandAt(ps.x + dx, ps.z + dz, ps.y)) { ps.x += dx; ps.z += dz; }
                else if (CanStandAt(ps.x + dx, ps.z, ps.y)) { ps.x += dx; ps.vz = 0.0f; }
                else if (CanStandAt(ps.x, ps.z + dz, ps.y)) { ps.z += dz; ps.vx = 0.0f; }
                else { ps.vx = ps.vz = 0.0f; }
                if (!ps.air) {
                    walkAccum += spd * dt;
                    if (walkAccum > 1.70f) { walkAccum = 0.0f; audio.StepSound(Biome::Forest, false, false, false, true); }
                }
            } else {
                ps.vx = ps.vz = 0.0f;
            }

            if (jumpPressed && !ps.air) {
                ps.vy = 6.2f; ps.air = true;
                boy.TriggerJump();
                audio.Play("step_deck", 0.55f, 1.15f);
            }
            float flY = FloorYAt(ps.x, ps.z, ps.y);
            if (ps.air || ps.y > flY + 0.02f) {
                ps.vy -= 18.0f * dt;
                ps.y += ps.vy * dt;
                flY = FloorYAt(ps.x, ps.z, ps.y);
                if (ps.y <= flY) {
                    ps.y = flY;
                    if (ps.vy < -2.4f) { boy.ld = 0.24f; audio.Play("step_deck", 0.65f, 0.85f); }
                    ps.vy = 0.0f; ps.air = false;
                }
            } else {
                ps.y = flY; ps.vy = 0.0f; ps.air = false;
            }

            boy.UpdateAnimation(ps, world, dt, simNow, false, 0.0f, false, false, false, false,
                                Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), 0.0f);

            camTgt = {ps.x, ps.y + 1.46f, ps.z};
            camPos = ResolveCameraPos(camTgt, yaw, pitch, 3.8f);
            camFov = 65.0f;

            // Player entered the Kitchen! Trigger Portal Open cinematic smoothly
            if (ps.x > -0.20f && ps.z > 1.45f) {
                stage = HomeStage::IntroPortalOpen;
                stageT = 0.0f;
                cues = 0;
                ps.vx = ps.vz = 0.0f; ps.mv = 0.0f;
                ps.y = FloorYAt(ps.x, ps.z, ps.y);
                ps.air = false;
            }
            return true;
        }

        if (stage == HomeStage::IntroPortalOpen) {
            outCurtainAlpha = 0.0f;
            if ((cues & 1u) == 0u) {
                cues |= 1u;
                boy.TriggerHit();
                audio.Play("seal_break", 1.0f, 0.82f);
                audio.Play("thunder", 0.85f, 0.80f);
                audio.Play("flare", 0.90f);
                // Launch nearby kitchen props upward into swirl!
                for (auto& pr : props) {
                    if (pr.pos.z > 0.2f || (pr.pos - portalCenter).Len() < 5.5f) pr.dynamic = true;
                }
            }
            if (stageT > 1.15f && (cues & 2u) == 0u) {
                cues |= 2u;
                audio.Play("queen_roar", 0.78f, 0.68f);
                audio.Play("swing", 0.85f, 0.62f);
            }

            float u = Clamp01(stageT / 2.75f);
            // Turn Grandpa toward the exploding Kitchen Portal & brace/stagger backward realistically
            Vec2 toP{portalCenter.x - ps.x, portalCenter.z - ps.z};
            float tgtYaw = std::atan2(toP.x, toP.y);
            ps.ry += WrapAngle(tgtYaw - ps.ry) * std::min(1.0f, dt * 10.0f);
            if (stageT < 0.95f) {
                float backU = Smooth(stageT / 0.95f);
                Vec3 backDir = Vec3{-toP.x, 0, -toP.y}.Normalized();
                float nx = ps.x + backDir.x * dt * 1.15f * (1.0f - backU);
                float nz = ps.z + backDir.z * dt * 1.15f * (1.0f - backU);
                if (CanStandAt(nx, nz, ps.y)) { ps.x = nx; ps.z = nz; }
            }
            ps.sit = false; ps.mv = 0.0f;

            boy.UpdateAnimation(ps, world, dt, simNow, false, 0.0f, false, false, false, false,
                                Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), 0.0f);
            ApplyPortalBraceOverlay(u, ps, simNow, boy);

            float sh = Lerp(0.03f, 0.09f, u);
            shakeOff = {std::sin(simNow * 62.0f) * sh, std::cos(simNow * 79.0f) * sh * 0.7f, std::sin(simNow * 51.0f) * sh};
            // Frame both Grandpa & glowing swirling Kitchen Portal cleanly from Dining/Archway angle!
            Vec3 idealCam = ResolveCameraPos({(ps.x + portalCenter.x) * 0.5f, 1.35f, (ps.z + portalCenter.z) * 0.5f},
                                             tgtYaw - 0.62f, 0.24f, 4.6f);
            camTgt = Lerp(Vec3{ps.x, ps.y + 1.35f, ps.z}, Vec3{(ps.x + portalCenter.x) * 0.5f, 1.48f, (ps.z + portalCenter.z) * 0.5f}, Smooth(Clamp01(stageT / 0.9f))) + shakeOff * 0.4f;
            camPos = Lerp(camPos, idealCam, std::min(1.0f, dt * 4.5f)) + shakeOff;
            camFov = Lerp(65.0f, 76.0f, Smooth(u));

            outTitle = "AWAS!! PORTAL DIMENSI TERBUKA!";
            outSub = "Daya hisap kuat muncul di tengah dapur — semua perabotan beterbangan!";

            if (stageT >= 2.75f) {
                stage = HomeStage::IntroPortalSuck;
                stageT = 0.0f;
                cues = 0;
                Vec3 toCenter = (portalCenter - Vec3{ps.x, ps.y + 0.95f, ps.z}).Normalized();
                Vec3 side = Cross({0, 1, 0}, toCenter).Normalized();
                // Violent aerodynamic yank: lifts Grandpa off feet & starts spinning torso/limbs!
                ragdoll.InitFromBoy(boy, toCenter * 3.2f + side * 2.4f + Vec3{0.0f, 4.6f, 0.0f}, {2.4f, 4.8f, -1.9f});
                audio.Play("hurt", 0.95f, 0.92f);
                audio.Play("seal_break", 1.0f, 1.15f);
            }
            return true;
        }

        if (stage == HomeStage::IntroPortalSuck) {
            float u = Clamp01(stageT / 3.45f);
            if (stageT > 1.25f && (cues & 1u) == 0u) {
                cues |= 1u;
                audio.Play("flare", 1.0f, 1.2f);
                audio.Play("thunder", 0.95f, 0.92f);
            }
            float pull = Lerp(7.5f, 34.0f, u * u);
            float swirl = Lerp(12.5f, 19.0f, u);
            ragdoll.Step(dt, portalCenter, true, pull, swirl, [&](Vec3& pt) { ClampPointOutsideSolid(pt); });

            // Apply live 16-node Ragdoll world positions cleanly onto BoyRig's 35 bones + silver hair/beard
            Vec3 rdCenter{0, 0, 0};
            for (int k = 0; k < 13; ++k) rdCenter += ragdoll.pos[k];
            rdCenter = rdCenter * (1.0f / 13.0f);
            // Smoothly draw scale cleanly only during final 0.55s inside the portal core!
            float absorbScale = (stageT > 2.80f) ? Lerp(1.0f, 0.08f, Smooth(Clamp01((stageT - 2.80f) / 0.65f))) : 1.0f;
            boy.ApplyRagdollPose(ragdoll.pos, absorbScale, portalCenter, simNow);

            float sh = Lerp(0.08f, 0.14f, u);
            shakeOff = {std::sin(simNow * 70.0f) * sh, std::cos(simNow * 88.0f) * sh, 0.0f};
            Vec3 mid = Lerp(rdCenter, portalCenter, 0.38f + 0.45f * u);
            camTgt = Lerp(camTgt, mid, std::min(1.0f, dt * 8.0f)) + shakeOff * 0.4f;
            Vec3 wishCam = ResolveCameraPos(portalCenter, -0.58f + u * 0.85f, 0.16f, Lerp(4.4f, 2.75f, u));
            camPos = Lerp(camPos, wishCam, std::min(1.0f, dt * 5.0f)) + shakeOff;
            camFov = Lerp(76.0f, 88.0f, Smooth(u));

            outTitle = "KAKEK TERLEMPAR KE DALAM PORTAL!";
            outSub = "Tubuh Kakek terhempas masuk ke pusaran dunia monster LostBoy!";
            outCurtainRgb = {0.82f, 0.94f, 1.0f};
            outCurtainAlpha = (stageT > 2.65f) ? Smooth(Clamp01((stageT - 2.65f) / 0.78f)) : 0.0f;

            return (stageT < 3.45f);
        }

        if (stage == HomeStage::OutroReturn) {
            // 0..13.5s Epilogue: drop via ragdoll out of shrinking portal -> land -> stand up -> walk to armchair!
            outCurtainRgb = (stageT < 1.2f) ? Vec3{0.88f, 0.96f, 1.0f} : Vec3{0.0f, 0.0f, 0.0f};
            if (stageT < 0.85f) outCurtainAlpha = 1.0f - Clamp01(stageT / 0.85f);
            else if (stageT >= 12.1f) outCurtainAlpha = Clamp01((stageT - 12.1f) / 1.35f);
            else outCurtainAlpha = 0.0f;

            if (stageT < 2.25f) {
                if ((cues & 1u) == 0u) {
                    cues |= 1u;
                    ps = PlayerState{}; ps.hp = 100.0f;
                    ps.x = portalCenter.x - 0.15f; ps.y = 1.45f; ps.z = portalCenter.z - 0.35f; ps.ry = kPi;
                    boy.UpdateAnimation(ps, world, 0.016f, simNow, false, 0.0f, false, false, false, false,
                                        Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), 0.0f);
                    ragdoll.InitFromBoy(boy, {0.35f, 1.8f, -4.4f}, {-2.6f, 1.8f, 1.4f});
                    audio.Play("seal_break", 0.90f, 1.15f);
                }
                if (stageT > 0.65f && (cues & 2u) == 0u) {
                    cues |= 2u;
                    audio.Play("hit", 0.85f, 0.80f); // soft landing thud on kitchen floor!
                }
                ragdoll.Step(dt, portalCenter, false, 0.0f, 0.0f, [&](Vec3& pt) { ClampPointOutsideSolid(pt); });
                boy.ApplyRagdollPose(ragdoll.pos, 1.0f, portalCenter, simNow);
                camTgt = ragdoll.pos[0] + Vec3{0, 0.25f, 0};
                camPos = ResolveCameraPos(camTgt, -0.55f, 0.22f, 4.1f);
                camFov = 66.0f;
                outTitle = "KEMBALI DARI DUNIA MONSTER";
                outSub = "Kakek terlempar keluar dari portal dapur — akhirnya sampai di rumah!";
            } else if (stageT < 4.35f) {
                if ((cues & 4u) == 0u) {
                    cues |= 4u;
                    ragdoll.active = false;
                    // Seamless handoff from landed ragdoll hips onto smooth Roll/get-up recovery!
                    Vec3 hipW = ragdoll.pos[0];
                    ps.x = Clamp(hipW.x, -0.1f, 4.2f);
                    ps.z = Clamp(hipW.z, 0.6f, 4.2f);
                    ps.y = 0.0f;
                    ps.ry = -kPi * 0.72f;
                    ps.sit = true; ps.mv = 0.0f;
                    boy.ResetAnim();
                    audio.Play("step_deck", 0.7f, 0.9f);
                }
                float u = Smooth(Clamp01((stageT - 2.25f) / 2.10f));
                ps.sit = (u < 0.42f);
                ps.mv = 0.0f;
                boy.UpdateAnimation(ps, world, dt, simNow, false, 0.0f, false, false, false, false,
                                    Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), 0.0f);
                // Smooth rise/dust-off after falling
                if (u < 0.42f) {
                    boy.curPose.hipsPos.y = Lerp(0.28f, 0.65f, Smooth(u / 0.42f));
                    boy.curPose.rot[B_SPINE] = Quat::EulerDeg(Lerp(42.0f, 14.0f, Smooth(u / 0.42f)), 0, 0);
                }
                boy.RebuildBoneMatrices(ps, nullptr, simNow);
                walkStartPos = {ps.x, 0.0f, ps.z};
                camTgt = {ps.x, 1.15f, ps.z};
                camPos = ResolveCameraPos(camTgt, -0.58f, 0.20f, 3.9f);
                camFov = 64.0f;
                outTitle = "PORTAL MENUTUP SELAMANYA";
                outSub = "Portal lenyap diterangi mentari pagi — Kakek bangkit berdiri!";
            } else if (stageT < 9.50f) {
                if ((cues & 8u) == 0u) {
                    cues |= 8u;
                    ps.sit = false;
                    walkStartPos = {ps.x, 0.0f, ps.z};
                    audio.Play("catch", 0.85f);
                }
                float u = Smooth(Clamp01((stageT - 4.35f) / 5.05f));
                Vec3 wp;
                float moveYaw;
                Vec3 midP{0.95f, 0.0f, -0.55f};
                if (u < 0.42f) {
                    float a = Smooth(u / 0.42f);
                    wp = Lerp(walkStartPos, midP, a);
                    moveYaw = std::atan2(midP.x - walkStartPos.x, midP.z - walkStartPos.z);
                } else {
                    float a = Smooth((u - 0.42f) / 0.58f);
                    Vec3 endP{livingChairPos.x, 0.0f, livingChairPos.z + 0.12f};
                    wp = Lerp(midP, endP, a);
                    moveYaw = std::atan2(endP.x - midP.x, endP.z - midP.z);
                }
                ps.x = wp.x; ps.y = 0.0f; ps.z = wp.z;
                ps.mv = (u < 0.94f) ? 0.48f : 0.0f;
                ps.ry += WrapAngle(moveYaw - ps.ry) * std::min(1.0f, dt * 7.0f);
                boy.UpdateAnimation(ps, world, dt, simNow, false, 0.0f, false, false, false, false,
                                    Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), 0.0f);
                camTgt = {ps.x * 0.85f, 1.25f, ps.z * 0.85f};
                camPos = ResolveCameraPos(camTgt, -0.35f - u * 0.35f, 0.22f, 4.3f);
                camFov = 65.0f;
                outTitle = "77 HARI TELAH BERLALU";
                outSub = "Rumah kembali tenang disinari cahaya pagi yang hangat...";
            } else {
                float u = Clamp01((stageT - 9.50f) / 1.4f);
                ps.x = livingChairPos.x; ps.y = 0.0f; ps.z = livingChairPos.z;
                ps.ry += WrapAngle(1.45f - ps.ry) * std::min(1.0f, dt * 6.0f);
                ps.mv = 0.0f; ps.sit = true;
                boy.UpdateAnimation(ps, world, dt, simNow, false, 0.0f, false, false, false, false,
                                    Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), 0.0f);
                camTgt = {livingChairPos.x + 0.85f, 1.05f, livingChairPos.z + 0.35f};
                camPos = ResolveCameraPos(camTgt, -2.55f + u * 0.15f, 0.20f, 3.8f);
                camFov = Lerp(65.0f, 60.0f, Smooth(u));
                outTitle = "SELAMAT PULANG, KAKEK!";
                outSub = "Petualangan berakhir — Kakek menikmati damainya rumah bersama perapian.";
            }
            return (stageT < 13.50f);
        }

        return false;
    }

    void Render(int winW, int winH, float simNow, const ShaderBank& shaders, const TextureBank& textures,
                const ObjectMeshBank& objMeshes, BoyRig& boy, const PlayerState& ps) const {
        float asp = float(winW) / std::max(1, winH);
        Mat4 vp = Mat4::PerspectiveLH(camFov, asp, 0.10f, 90.0f) * Mat4::LookAtLH(camPos, camTgt, {0, 1, 0});

        glViewport(0, 0, winW, winH);
        glClearColor(isOutro ? 0.35f : 0.015f, isOutro ? 0.56f : 0.025f, isOutro ? 0.82f : 0.065f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);

        // Multi-room lighting: Bedroom lamp, Living Fireplace hearth, Pendant chandeliers, Kitchen Portal surge!
        float portalPow = 0.0f;
        if (stage == HomeStage::IntroPortalOpen) portalPow = Clamp01(stageT / 1.1f) * (3.8f + 0.8f * std::sin(simNow * 16.0f));
        else if (stage == HomeStage::IntroPortalSuck) portalPow = 5.2f + 0.9f * std::sin(simNow * 22.0f);
        else if (stage == HomeStage::OutroReturn && stageT < 3.6f) portalPow = (1.0f - Smooth(Clamp01((stageT - 1.5f) / 2.1f))) * 3.8f;
        else if (stage == HomeStage::IntroExplore) portalPow = 0.75f + 0.25f * std::sin(simNow * 7.0f); // eerie kitchen flicker lure!

        float lampFlick = (stage == HomeStage::IntroWakeUp && stageT > 1.45f && stageT < 2.6f)
            ? (1.2f + 1.0f * std::sin(simNow * 32.0f)) : (isOutro ? 1.4f : 2.9f);

        Vec4 pts[12]{}; Vec3 pCols[12]{};
        pts[0] = {-5.60f, 1.18f, -2.28f, lampFlick};                  pCols[0] = {1.0f, 0.76f, 0.40f}; // Bedroom bedside lamp
        pts[1] = {5.15f, 0.75f, -3.00f, 3.2f * fireFlicker};          pCols[1] = {1.0f, 0.52f, 0.16f}; // Living room fireplace hearth
        pts[2] = {2.55f, 1.62f, 3.85f, portalPow};                    pCols[2] = isOutro ? Vec3{0.35f, 0.95f, 1.0f} : Vec3{0.56f, 0.28f, 1.0f}; // Kitchen portal
        pts[3] = {1.85f, 2.88f, -2.75f, isOutro ? 2.4f : 1.85f};      pCols[3] = isOutro ? Vec3{1.0f, 0.94f, 0.78f} : Vec3{1.0f, 0.86f, 0.62f}; // Living pendant
        pts[4] = {-3.85f, 2.88f, 3.00f, isOutro ? 2.4f : 1.75f};      pCols[4] = isOutro ? Vec3{1.0f, 0.95f, 0.82f} : Vec3{0.96f, 0.88f, 0.70f}; // Dining pendant
        pts[5] = {2.45f, 2.92f, 3.45f, isOutro ? 2.3f : 1.50f};       pCols[5] = isOutro ? Vec3{1.0f, 0.96f, 0.86f} : Vec3{0.82f, 0.86f, 1.0f};  // Kitchen ceiling light
        pts[6] = {-3.80f, 2.88f, -2.80f, isOutro ? 2.0f : 0.95f};     pCols[6] = isOutro ? Vec3{1.0f, 0.92f, 0.78f} : Vec3{0.82f, 0.76f, 0.70f}; // Bedroom overhead

        static const char* kPtsNames[12] = {"u_pts[0]","u_pts[1]","u_pts[2]","u_pts[3]","u_pts[4]","u_pts[5]","u_pts[6]","u_pts[7]","u_pts[8]","u_pts[9]","u_pts[10]","u_pts[11]"};
        static const char* kPtColNames[12] = {"u_ptCols[0]","u_ptCols[1]","u_ptCols[2]","u_ptCols[3]","u_ptCols[4]","u_ptCols[5]","u_ptCols[6]","u_ptCols[7]","u_ptCols[8]","u_ptCols[9]","u_ptCols[10]","u_ptCols[11]"};

        auto setupLitProg = [&](const GLShader& sh) {
            glUseProgram(sh.prog);
            sh.SetM4("u_vp", vp);
            sh.SetM4("u_lightVP", Mat4::Identity());
            sh.SetV3("u_camPos", camPos);
            sh.SetF1("u_useShadow", 0.0f);
            sh.SetF1("u_shSize", 512.0f);
            sh.SetF1("u_aces", 1.0f);
            sh.SetF1("u_reflClip", 0.0f);
            sh.SetV3("u_sunDir", Vec3{0.45f, 0.78f, 0.42f}.Normalized());
            sh.SetV3("u_sunCol", isOutro ? Vec3{1.05f, 0.96f, 0.80f} : Vec3{0.34f, 0.40f, 0.56f});
            sh.SetV3("u_ambCol", isOutro ? Vec3{0.62f, 0.58f, 0.54f} : Vec3{0.42f, 0.40f, 0.46f});
            sh.SetV3("u_hemiSky", isOutro ? Vec3{0.64f, 0.66f, 0.70f} : Vec3{0.36f, 0.38f, 0.50f});
            sh.SetV3("u_hemiGnd", Vec3{0.26f, 0.20f, 0.16f});
            sh.SetV3("u_fogCol", isOutro ? Vec3{0.58f, 0.72f, 0.88f} : Vec3{0.05f, 0.06f, 0.12f});
            sh.SetF1("u_fogNear", 26.0f);
            sh.SetF1("u_fogFar", 85.0f);
            for (int i = 0; i < 12; ++i) { sh.SetV4(kPtsNames[i], pts[i]); sh.SetV3(kPtColNames[i], pCols[i]); }
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, textures.white); sh.SetI1("u_shadowMap", 1);
            sh.SetI1("u_tex", 0);
        };

        auto drawBox = [&](const Vec3& pos, const Quat& rot, const Vec3& scl, GLuint tex, const Vec4& tint, const Vec3& em = {0,0,0}) {
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex ? tex : textures.white);
            shaders.object.SetF1("u_hasTex", tex ? 1.0f : 0.0f);
            shaders.object.SetV4("u_tint", tint);
            shaders.object.SetV3("u_emissive", em);
            shaders.object.SetM4("u_model", Mat4::TRS(pos, rot, scl));
            objMeshes.unitCube.Draw();
        };
        auto drawMesh = [&](const GPUMesh& m, const Mat4& M, GLuint tex, const Vec4& tint, const Vec3& em = {0,0,0}) {
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex ? tex : textures.white);
            shaders.object.SetF1("u_hasTex", tex ? 1.0f : 0.0f);
            shaders.object.SetV4("u_tint", tint);
            shaders.object.SetV3("u_emissive", em);
            shaders.object.SetM4("u_model", M);
            m.Draw();
        };

        Quat idQ = Quat::Identity();
        setupLitProg(shaders.object);

        // ---- 0. OUTDOOR PEEK OUTSIDE WINDOWS (trees, moonlit/sunny yard) ----
        drawBox({0.0f, -0.22f, 0.0f}, idQ, {34.0f, 0.16f, 34.0f}, textures.grass,
                isOutro ? Vec4{0.68f, 0.90f, 0.56f, 1.0f} : Vec4{0.26f, 0.36f, 0.42f, 1.0f});
        static const float treePos[6][3] = {{-9.2f, 0.0f, -3.2f}, {-9.5f, 0.0f, 3.6f}, {1.6f, 0.0f, 9.2f}, {4.2f, 0.0f, 8.8f}, {3.2f, 0.0f, -8.8f}, {-3.8f, 0.0f, 8.8f}};
        for (const auto& tp : treePos) {
            Mat4 tm = Mat4::TRS({tp[0], -0.15f, tp[2]}, idQ, {1.1f, 1.1f, 1.1f});
            drawMesh(objMeshes.trunkPine, tm, textures.barkPine, {0.82f, 0.72f, 0.65f, 1.0f});
            drawMesh(objMeshes.crownPine, tm, textures.needle, isOutro ? Vec4{0.78f, 0.96f, 0.78f, 1.0f} : Vec4{0.34f, 0.45f, 0.54f, 1.0f});
        }

        // ---- 1. FLOORING, TILED KITCHEN ZONE, CEILING & TIMBER BEAMS ----
        // Main Oak Floor & Kitchen Checkerboard-Accent Tile Slab
        drawBox({-0.2f, -0.06f, 0.2f}, idQ, {12.4f, 0.12f, 12.0f}, textures.plank, {0.72f, 0.54f, 0.36f, 1.0f});
        // Kitchen warm cream & slate tile floor (x in [-0.4..5.9], z in [0.2..6.1])
        for (int gx = 0; gx < 6; ++gx) {
            for (int gz = 0; gz < 6; ++gz) {
                bool alt = ((gx + gz) & 1) != 0;
                drawBox({0.12f + gx * 1.04f, 0.008f, 0.72f + gz * 0.98f}, idQ, {1.02f, 0.014f, 0.96f},
                        textures.rock, alt ? Vec4{0.84f, 0.81f, 0.76f, 1.0f} : Vec4{0.58f, 0.59f, 0.62f, 1.0f});
            }
        }
        // Timber Ceiling + Exposed Overhead Rafters + Baseboard Trim
        drawBox({-0.2f, 3.55f, 0.2f}, idQ, {12.6f, 0.14f, 12.2f}, textures.plank, {0.50f, 0.36f, 0.24f, 1.0f});
        for (float bz = -4.0f; bz <= 4.5f; bz += 2.8f) {
            drawBox({-0.2f, 3.38f, bz}, idQ, {12.3f, 0.20f, 0.22f}, textures.plank, {0.38f, 0.26f, 0.16f, 1.0f});
        }

        // ---- 2. EXTERIOR WALLS WITH REAL GLAZED WINDOWS & FRONT DOOR ----
        Vec4 wallOut{0.82f, 0.76f, 0.66f, 1.0f}, trimW{0.44f, 0.30f, 0.19f, 1.0f};
        // West wall (x=-6.40) with Bedroom window z in [-4.0..-2.0] and Dining window z in [2.2..4.2]
        drawBox({-6.40f, 1.75f, -4.90f}, idQ, {0.24f, 3.50f, 1.80f}, textures.plank, wallOut);
        drawBox({-6.40f, 1.75f, -0.05f}, idQ, {0.24f, 3.50f, 4.30f}, textures.plank, wallOut);
        drawBox({-6.40f, 1.75f,  5.20f}, idQ, {0.24f, 3.50f, 2.00f}, textures.plank, wallOut);
        for (float wz : {-3.0f, 3.2f}) {
            drawBox({-6.40f, 0.50f, wz}, idQ, {0.24f, 1.00f, 2.00f}, textures.plank, wallOut);
            drawBox({-6.40f, 2.95f, wz}, idQ, {0.24f, 1.10f, 2.00f}, textures.plank, wallOut);
            drawBox({-6.36f, 1.70f, wz}, idQ, {0.06f, 1.40f, 0.06f}, textures.plank, trimW);
            drawBox({-6.36f, 1.70f, wz}, idQ, {0.06f, 0.06f, 2.00f}, textures.plank, trimW);
        }
        // North wall (z=+6.20) with large Paned Kitchen Window x in [1.4..3.8], y in [1.15..2.45]
        drawBox({-2.50f, 1.75f, 6.20f}, idQ, {7.80f, 3.50f, 0.24f}, textures.rock, {0.80f, 0.77f, 0.72f, 1.0f});
        drawBox({ 4.90f, 1.75f, 6.20f}, idQ, {2.20f, 3.50f, 0.24f}, textures.rock, {0.80f, 0.77f, 0.72f, 1.0f});
        drawBox({ 2.60f, 0.58f, 6.20f}, idQ, {2.40f, 1.15f, 0.24f}, textures.rock, {0.80f, 0.77f, 0.72f, 1.0f});
        drawBox({ 2.60f, 2.98f, 6.20f}, idQ, {2.40f, 1.05f, 0.24f}, textures.rock, {0.80f, 0.77f, 0.72f, 1.0f});
        drawBox({ 2.60f, 1.80f, 6.16f}, idQ, {0.06f, 1.30f, 0.08f}, textures.plank, trimW);
        drawBox({ 2.60f, 1.80f, 6.16f}, idQ, {2.40f, 0.06f, 0.08f}, textures.plank, trimW);
        // East wall (x=+6.00) solid stone/plank with chimney hearth backdrop
        drawBox({ 6.00f, 1.75f, 0.20f}, idQ, {0.24f, 3.50f, 12.2f}, textures.plank, wallOut);
        // South wall (z=-5.80) with Recessed Front Door (x=0.80) & Living Bay Window (x=3.50)
        drawBox({-3.10f, 1.75f, -5.80f}, idQ, {6.60f, 3.50f, 0.24f}, textures.plank, wallOut);
        drawBox({ 1.90f, 1.75f, -5.80f}, idQ, {1.00f, 3.50f, 0.24f}, textures.plank, wallOut);
        drawBox({ 5.30f, 1.75f, -5.80f}, idQ, {1.40f, 3.50f, 0.24f}, textures.plank, wallOut);
        drawBox({ 0.80f, 2.95f, -5.80f}, idQ, {1.20f, 1.10f, 0.24f}, textures.plank, wallOut);
        drawBox({ 0.80f, 1.20f, -5.74f}, idQ, {1.16f, 2.40f, 0.12f}, textures.plank, {0.42f, 0.25f, 0.14f, 1.0f}); // Front Door
        drawBox({ 1.22f, 1.08f, -5.66f}, idQ, {0.07f, 0.07f, 0.08f}, 0, {0.92f, 0.78f, 0.36f, 1.0f});          // Brass knob
        drawBox({ 0.80f, 0.015f, -5.32f}, idQ, {0.95f, 0.03f, 0.55f}, textures.plank, {0.58f, 0.44f, 0.26f, 1.0f}); // Welcome mat
        drawBox({ 3.50f, 0.48f, -5.80f}, idQ, {2.20f, 0.96f, 0.24f}, textures.plank, wallOut);
        drawBox({ 3.50f, 2.95f, -5.80f}, idQ, {2.20f, 1.10f, 0.24f}, textures.plank, wallOut);
        drawBox({ 3.50f, 1.70f, -5.76f}, idQ, {0.06f, 1.40f, 0.06f}, textures.plank, trimW);

        // ---- 3. INTERIOR PARTITION WALLS & ARCHWAYS ----
        Vec4 wallIn{0.78f, 0.71f, 0.60f, 1.0f};
        // Bedroom <-> Living East wall (x=-1.25) with wide 2.0m open doorway z=[-3.15..-1.15]
        drawBox({-1.25f, 1.75f, -4.48f}, idQ, {0.20f, 3.50f, 2.66f}, textures.plank, wallIn);
        drawBox({-1.25f, 1.75f, -0.52f}, idQ, {0.20f, 3.50f, 1.26f}, textures.plank, wallIn);
        drawBox({-1.25f, 3.00f, -2.15f}, idQ, {0.20f, 1.00f, 2.00f}, textures.plank, wallIn);
        drawBox({-1.25f, 1.25f, -3.14f}, idQ, {0.24f, 2.50f, 0.10f}, textures.plank, trimW);
        drawBox({-1.25f, 1.25f, -1.16f}, idQ, {0.24f, 2.50f, 0.10f}, textures.plank, trimW);
        // Swung wooden bedroom door open flat along inside bedroom wall
        drawBox({-1.72f, 1.24f, -1.06f}, Quat::EulerDeg(0, 12, 0), {0.96f, 2.48f, 0.08f}, textures.plank, {0.48f, 0.32f, 0.18f, 1.0f});

        // Bedroom/Living <-> Dining/Kitchen North-South Partition (z=+0.10) with TWO 2.2m/2.5m archways
        drawBox({-5.60f, 1.75f, 0.10f}, idQ, {1.60f, 3.50f, 0.20f}, textures.plank, wallIn);
        drawBox({-3.70f, 3.02f, 0.10f}, idQ, {2.20f, 0.96f, 0.20f}, textures.plank, wallIn); // Dining arch lintel
        drawBox({-1.45f, 1.75f, 0.10f}, idQ, {2.30f, 3.50f, 0.20f}, textures.plank, wallIn); // Center divider
        drawBox({ 0.90f, 3.02f, 0.10f}, idQ, {2.40f, 0.96f, 0.20f}, textures.plank, wallIn); // Kitchen arch lintel
        drawBox({ 4.02f, 1.75f, 0.10f}, idQ, {3.86f, 3.50f, 0.20f}, textures.plank, wallIn);

        // Hanging Ceiling Pendants (Bedroom, Living, Dining, Kitchen)
        for (auto lp : {Vec3{-3.8f, 3.02f, -2.8f}, Vec3{1.85f, 3.02f, -2.75f}, Vec3{-3.85f, 3.02f, 3.25f}, Vec3{2.45f, 3.02f, 3.45f}}) {
            drawBox({lp.x, 3.28f, lp.z}, idQ, {0.04f, 0.45f, 0.04f}, 0, {0.18f, 0.16f, 0.16f, 1.0f});
            drawBox({lp.x, lp.y, lp.z}, idQ, {0.34f, 0.14f, 0.34f}, 0, {0.96f, 0.88f, 0.62f, 1.0f}, {0.95f, 0.78f, 0.40f});
        }

        // ---- 4. ROOM 1: MASTER BEDROOM FURNITURE ----
        // Woven bedside rug
        drawBox({-4.65f, 0.015f, -3.55f}, idQ, {2.80f, 0.02f, 2.30f}, 0, {0.56f, 0.28f, 0.24f, 1.0f});
        // Bed Frame + Carved Headboard + Mattress + Quilt + Pillow
        drawBox({-5.22f, 0.22f, -3.70f}, idQ, {2.05f, 0.26f, 1.46f}, textures.plank, {0.42f, 0.24f, 0.13f, 1.0f}); // Base frame
        drawBox({-6.18f, 0.64f, -3.70f}, idQ, {0.14f, 1.24f, 1.52f}, textures.plank, {0.36f, 0.20f, 0.11f, 1.0f}); // Headboard
        drawBox({-5.16f, 0.44f, -3.70f}, idQ, {1.90f, 0.22f, 1.34f}, 0, {0.92f, 0.90f, 0.84f, 1.0f});              // Mattress
        drawBox({-4.88f, 0.49f, -3.70f}, idQ, {1.28f, 0.18f, 1.38f}, 0, {0.22f, 0.42f, 0.56f, 1.0f});              // Cozy blanket
        drawBox({-5.86f, 0.60f, -3.70f}, Quat::EulerDeg(0, 0, -10), {0.36f, 0.14f, 0.88f}, 0, {0.96f, 0.95f, 0.92f, 1.0f}); // Pillow
        // Nightstand + glowing Bedside Lamp (left of bed)
        drawBox({-5.75f, 0.32f, -2.35f}, idQ, {0.58f, 0.64f, 0.58f}, textures.plank, {0.48f, 0.30f, 0.16f, 1.0f});
        drawBox({-5.72f, 0.78f, -2.32f}, idQ, {0.09f, 0.28f, 0.09f}, 0, {0.28f, 0.20f, 0.14f, 1.0f});
        drawBox({-5.72f, 1.04f, -2.32f}, idQ, {0.34f, 0.28f, 0.34f}, 0, {1.0f, 0.88f, 0.58f, 1.0f}, {0.95f, 0.72f, 0.32f});
        // Tall Wooden Wardrobe + Mirrors/Trim (against South Bedroom wall)
        drawBox({-4.95f, 1.05f, -5.25f}, idQ, {1.50f, 2.10f, 0.68f}, textures.plank, {0.45f, 0.28f, 0.15f, 1.0f});
        drawBox({-4.95f, 1.05f, -4.90f}, idQ, {0.04f, 1.85f, 0.03f}, 0, {0.28f, 0.16f, 0.09f, 1.0f});
        drawBox({-4.82f, 1.12f, -4.89f}, idQ, {0.05f, 0.14f, 0.04f}, 0, {0.88f, 0.75f, 0.38f, 1.0f});
        drawBox({-5.08f, 1.12f, -4.89f}, idQ, {0.05f, 0.14f, 0.04f}, 0, {0.88f, 0.75f, 0.38f, 1.0f});
        // Bedroom Desk & Mirror / Framed Picture
        drawBox({-2.55f, 0.42f, -5.30f}, idQ, {1.25f, 0.84f, 0.65f}, textures.plank, {0.54f, 0.36f, 0.20f, 1.0f});
        drawBox({-2.55f, 1.55f, -5.64f}, idQ, {0.95f, 0.68f, 0.06f}, 0, {0.48f, 0.30f, 0.16f, 1.0f});
        drawBox({-2.55f, 1.55f, -5.60f}, idQ, {0.78f, 0.52f, 0.04f}, 0, {0.32f, 0.54f, 0.62f, 1.0f});

        // ---- 5. ROOM 2: LIVING ROOM, STONE FIREPLACE, SOFA, TV & GRANDFATHER CLOCK ----
        // Woven Living Rug
        drawBox({2.55f, 0.015f, -2.85f}, idQ, {3.50f, 0.02f, 2.80f}, 0, {0.52f, 0.18f, 0.16f, 1.0f});
        drawBox({2.55f, 0.022f, -2.85f}, idQ, {2.95f, 0.015f, 2.25f}, 0, {0.74f, 0.54f, 0.26f, 1.0f});
        // Stone Fireplace & Burning Hearth on East wall (x=5.45, z=-3.0)
        drawBox({5.48f, 0.82f, -3.00f}, idQ, {0.88f, 1.64f, 1.95f}, textures.rock, {0.54f, 0.50f, 0.48f, 1.0f});
        drawBox({5.56f, 2.55f, -3.00f}, idQ, {0.72f, 1.90f, 1.25f}, textures.rock, {0.50f, 0.46f, 0.44f, 1.0f});
        drawBox({5.42f, 1.68f, -3.00f}, idQ, {1.02f, 0.12f, 2.15f}, textures.plank, {0.40f, 0.24f, 0.13f, 1.0f}); // Mantel shelf
        drawBox({5.12f, 0.45f, -3.00f}, idQ, {0.32f, 0.76f, 1.05f}, 0, {0.10f, 0.07f, 0.06f, 1.0f});              // Firebox opening
        drawBox({5.14f, 0.24f, -3.00f}, Quat::EulerDeg(15, 18, 0), {0.16f, 0.16f, 0.62f}, 0, {0.95f, 0.42f, 0.10f, 1.0f}, {1.0f * fireFlicker, 0.46f * fireFlicker, 0.10f});
        drawBox({5.38f, 2.38f, -3.00f}, idQ, {0.06f, 0.92f, 1.10f}, textures.plank, {0.72f, 0.54f, 0.28f, 1.0f}); // Portrait over hearth
        // Grandfather Clock (SE corner)
        drawBox({5.40f, 1.08f, -4.95f}, idQ, {0.58f, 2.16f, 0.58f}, textures.plank, {0.38f, 0.22f, 0.12f, 1.0f});
        drawBox({5.09f, 1.68f, -4.95f}, idQ, {0.04f, 0.36f, 0.36f}, 0, {0.96f, 0.90f, 0.72f, 1.0f});
        // Armchair (facing +X/+Z fireplace & living center)
        Quat chairQ = Quat::AxisAngle({0, 1, 0}, 1.25f);
        auto drawChair = [&](Vec3 base, Quat q, Vec4 cMain, Vec4 cDark) {
            auto cBox = [&](Vec3 l, Vec3 s, Vec4 c) { drawBox(base + q.Rotate(l), q, s, textures.plank, c); };
            cBox({0, 0.24f, 0}, {0.90f, 0.46f, 0.86f}, cMain);
            cBox({0, 0.72f, -0.36f}, {0.90f, 0.84f, 0.16f}, cDark);
            cBox({-0.40f, 0.46f, 0}, {0.14f, 0.44f, 0.84f}, cDark);
            cBox({ 0.40f, 0.46f, 0}, {0.14f, 0.44f, 0.84f}, cDark);
        };
        drawChair(livingChairPos, chairQ, {0.56f, 0.24f, 0.16f, 1.0f}, {0.42f, 0.18f, 0.12f, 1.0f});
        // 2-Seat Living Room Sofa (x=2.60, z=-1.35 facing South -Z)
        drawBox({2.65f, 0.24f, -1.35f}, idQ, {1.95f, 0.44f, 0.86f}, 0, {0.34f, 0.42f, 0.50f, 1.0f});
        drawBox({2.65f, 0.70f, -0.98f}, idQ, {1.95f, 0.76f, 0.16f}, 0, {0.28f, 0.34f, 0.42f, 1.0f});
        drawBox({1.73f, 0.46f, -1.35f}, idQ, {0.16f, 0.46f, 0.84f}, 0, {0.26f, 0.32f, 0.40f, 1.0f});
        drawBox({3.57f, 0.46f, -1.35f}, idQ, {0.16f, 0.46f, 0.84f}, 0, {0.26f, 0.32f, 0.40f, 1.0f});
        // Coffee Table + TV/Radio Credenza + Coat Rack + Potted Plant
        drawBox({2.65f, 0.24f, -2.85f}, idQ, {1.28f, 0.46f, 0.78f}, textures.plank, {0.56f, 0.36f, 0.18f, 1.0f});
        drawBox({4.05f, 0.34f, -0.38f}, idQ, {1.50f, 0.68f, 0.56f}, textures.plank, {0.40f, 0.24f, 0.14f, 1.0f}); // Credenza
        drawBox({4.05f, 1.02f, -0.38f}, idQ, {1.12f, 0.64f, 0.12f}, 0, {0.14f, 0.15f, 0.18f, 1.0f});              // TV
        drawBox({-0.30f, 0.90f, -5.35f}, idQ, {0.12f, 1.80f, 0.12f}, textures.plank, {0.44f, 0.28f, 0.16f, 1.0f}); // Coat rack
        drawBox({4.95f, 0.24f, -0.55f}, idQ, {0.38f, 0.48f, 0.38f}, textures.rock, {0.65f, 0.36f, 0.24f, 1.0f});   // Plant pot
        drawMesh(objMeshes.bushLeaves, Mat4::TRS({4.95f, 0.45f, -0.55f}, idQ, {0.58f, 0.72f, 0.58f}), textures.bushLeaf, {0.38f, 0.72f, 0.36f, 1.0f});

        // ---- 6. ROOM 3: DINING AREA & COMPLEX KITCHEN ----
        // Oak Dining Table + Runner + 4 Chairs + Pantry Hutch
        drawBox({-3.75f, 0.76f, 3.25f}, idQ, {1.88f, 0.09f, 1.18f}, textures.plank, {0.62f, 0.42f, 0.24f, 1.0f});
        drawBox({-3.75f, 0.81f, 3.25f}, idQ, {1.76f, 0.015f, 0.42f}, 0, {0.72f, 0.22f, 0.18f, 1.0f});
        for (float lx : {-4.55f, -2.95f}) for (float lz : {2.78f, 3.72f})
            drawBox({lx, 0.36f, lz}, idQ, {0.10f, 0.72f, 0.10f}, textures.plank, {0.45f, 0.28f, 0.15f, 1.0f});
        for (float cx : {-4.20f, -3.30f}) {
            for (int sd : {-1, 1}) {
                float cz = 3.25f + sd * 0.82f;
                drawBox({cx, 0.24f, cz}, idQ, {0.44f, 0.46f, 0.44f}, textures.plank, {0.50f, 0.32f, 0.18f, 1.0f});
                drawBox({cx, 0.68f, cz + sd * 0.19f}, idQ, {0.44f, 0.50f, 0.08f}, textures.plank, {0.44f, 0.26f, 0.14f, 1.0f});
            }
        }
        // Tall Pantry / Crockery Hutch (West wall of Dining)
        drawBox({-5.90f, 1.08f, 1.55f}, idQ, {0.70f, 2.16f, 1.65f}, textures.plank, {0.50f, 0.34f, 0.20f, 1.0f});
        drawBox({-5.54f, 1.52f, 1.55f}, idQ, {0.06f, 0.92f, 1.45f}, 0, {0.22f, 0.16f, 0.12f, 1.0f});
        // Kitchen L-Counters, Stove/Oven, Range Hood, Marble Sink & Faucet, Tall Refrigerator!
        drawBox({ 2.25f, 0.46f, 5.56f}, idQ, {4.90f, 0.92f, 0.92f}, textures.plank, {0.62f, 0.48f, 0.34f, 1.0f}); // North base cabinets
        drawBox({ 2.25f, 0.95f, 5.56f}, idQ, {5.02f, 0.08f, 0.98f}, textures.rock, {0.88f, 0.86f, 0.82f, 1.0f});  // Marble counter N
        drawBox({ 5.38f, 0.46f, 3.00f}, idQ, {0.92f, 0.92f, 3.20f}, textures.plank, {0.62f, 0.48f, 0.34f, 1.0f}); // East base cabinets
        drawBox({ 5.38f, 0.95f, 3.00f}, idQ, {0.98f, 0.08f, 3.28f}, textures.rock, {0.88f, 0.86f, 0.82f, 1.0f});  // Marble counter E
        // Kitchen Stove + 4 Burners + Overhead Exhaust Hood (x=0.85, z=5.52)
        drawBox({ 0.85f, 0.49f, 5.52f}, idQ, {0.96f, 0.98f, 0.96f}, 0, {0.20f, 0.22f, 0.25f, 1.0f});
        drawBox({ 0.85f, 0.42f, 5.02f}, idQ, {0.72f, 0.48f, 0.04f}, 0, {0.10f, 0.12f, 0.15f, 1.0f}); // Oven glass
        drawBox({ 0.85f, 2.38f, 5.56f}, idQ, {1.08f, 0.32f, 0.72f}, 0, {0.58f, 0.62f, 0.68f, 1.0f}); // Exhaust hood
        drawBox({ 0.85f, 2.95f, 5.68f}, idQ, {0.36f, 1.05f, 0.36f}, 0, {0.52f, 0.56f, 0.62f, 1.0f}); // Duct
        // Kitchen Sink + Chrome Faucet under North Window
        drawBox({ 2.65f, 0.97f, 5.56f}, idQ, {0.88f, 0.08f, 0.64f}, 0, {0.42f, 0.46f, 0.50f, 1.0f});
        drawBox({ 2.65f, 1.18f, 5.82f}, idQ, {0.06f, 0.34f, 0.06f}, 0, {0.82f, 0.86f, 0.90f, 1.0f});
        drawBox({ 2.65f, 1.32f, 5.68f}, idQ, {0.06f, 0.06f, 0.28f}, 0, {0.82f, 0.86f, 0.90f, 1.0f});
        // Upper Wall Cabinets + Hanging Copper Pot Rack
        drawBox({ 0.85f, 2.65f, 5.86f}, idQ, {2.10f, 0.82f, 0.42f}, textures.plank, {0.54f, 0.38f, 0.24f, 1.0f});
        drawBox({ 4.45f, 2.65f, 5.86f}, idQ, {1.50f, 0.82f, 0.42f}, textures.plank, {0.54f, 0.38f, 0.24f, 1.0f});
        drawBox({ 2.55f, 2.58f, 3.85f}, idQ, {1.45f, 0.06f, 0.65f}, 0, {0.26f, 0.22f, 0.20f, 1.0f}); // Pot rack ceiling bar
        // Classic Tall Refrigerator in NE corner (x=5.32, z=5.32)
        drawBox({ 5.32f, 1.05f, 5.32f}, idQ, {0.96f, 2.10f, 0.96f}, 0, {0.86f, 0.90f, 0.92f, 1.0f});
        drawBox({ 4.82f, 1.48f, 5.32f}, idQ, {0.03f, 0.04f, 0.94f}, 0, {0.42f, 0.46f, 0.50f, 1.0f}); // Freezer seam
        drawBox({ 4.80f, 1.15f, 5.00f}, idQ, {0.05f, 0.42f, 0.05f}, 0, {0.68f, 0.72f, 0.78f, 1.0f}); // Fridge handle

        // ---- 7. INTERACTIVE / DYNAMIC POTS, PANS, BOWLS, BOOKS ----
        for (const auto& pr : props) {
            Quat q = Quat::EulerDeg(pr.ang.x, pr.ang.y, pr.ang.z);
            drawBox(pr.pos, q, pr.scl, 0, pr.col);
            if (pr.shape == 1) {
                // Frying pan handle
                drawBox(pr.pos + q.Rotate({pr.scl.x * 0.78f, 0.02f, 0.0f}), q, {pr.scl.x * 0.95f, 0.04f, 0.06f}, 0, {0.18f, 0.16f, 0.16f, 1.0f});
            }
        }

        // ---- 8. KAKEK TUA (35-BONE RIG + SILVER HAIR, SIDEBURNS, MUSTACHE, BEARD) ----
        setupLitProg(shaders.skinnedObj);
        {
            const SkinnedPlayerModel& pm = boy.playerModels[0];
            if (pm.valid) {
                if (pm.hasParts) {
                    float ac = pm.alphaCut ? 0.45f : 0.0f;
                    for (int p = 0; p < SkinnedPlayerModel::PART_COUNT; ++p) {
                        if (p == SkinnedPlayerModel::PART_TORSO_LOW) continue;
                        if (!pm.parts[p].vao || pm.parts[p].indexCount <= 0) continue;
                        if (pm.doubleSided) glDisable(GL_CULL_FACE); else glEnable(GL_CULL_FACE);
                        glActiveTexture(GL_TEXTURE0);
                        glBindTexture(GL_TEXTURE_2D, pm.tex ? pm.tex : textures.white);
                        shaders.skinnedObj.SetF1("u_hasTex", pm.tex ? 1.0f : 0.0f);
                        shaders.skinnedObj.SetF1("u_alphaCut", ac);
                        shaders.skinnedObj.SetV4("u_tint", {0.95f, 0.92f, 0.90f, 1.0f});
                        shaders.skinnedObj.SetV3("u_emissive", {0, 0, 0});
                        shaders.skinnedObj.SetM4("u_model", boy.rootWorld);
                        shaders.skinnedObj.SetM4Array("u_bones[0]", boy.skinMats, PB_COUNT);
                        pm.parts[p].Draw();
                    }
                } else {
                    if (pm.doubleSided) glDisable(GL_CULL_FACE); else glEnable(GL_CULL_FACE);
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, pm.tex ? pm.tex : textures.white);
                    shaders.skinnedObj.SetF1("u_hasTex", pm.tex ? 1.0f : 0.0f);
                    shaders.skinnedObj.SetF1("u_alphaCut", pm.alphaCut ? 0.45f : 0.0f);
                    shaders.skinnedObj.SetV4("u_tint", {0.95f, 0.92f, 0.90f, 1.0f});
                    shaders.skinnedObj.SetV3("u_emissive", {0, 0, 0});
                    shaders.skinnedObj.SetM4("u_model", boy.rootWorld);
                    shaders.skinnedObj.SetM4Array("u_bones[0]", boy.skinMats, PB_COUNT);
                    pm.mesh.Draw();
                }
                glEnable(GL_CULL_FACE);
            }
        }
        setupLitProg(shaders.object);
        {
            Mat4 hm = boy.boneWorld[B_HEAD];
            auto drawHeadProp = [&](const Vec3& loc, const Vec3& scl, const Vec4& col) {
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.white);
                shaders.object.SetF1("u_hasTex", 0.0f);
                shaders.object.SetV4("u_tint", col);
                shaders.object.SetV3("u_emissive", {0, 0, 0});
                shaders.object.SetM4("u_model", hm * Mat4::TRS(loc, Quat::Identity(), scl));
                objMeshes.unitCube.Draw();
            };
            Vec4 whiteHair{0.92f, 0.92f, 0.94f, 1.0f};
            drawHeadProp({0.0f,  0.22f, -0.02f}, {0.26f, 0.09f, 0.26f}, whiteHair);
            drawHeadProp({-0.13f, 0.14f, -0.02f}, {0.06f, 0.14f, 0.22f}, whiteHair);
            drawHeadProp({ 0.13f, 0.14f, -0.02f}, {0.06f, 0.14f, 0.22f}, whiteHair);
            drawHeadProp({0.0f,  0.08f,  0.135f}, {0.15f, 0.045f, 0.045f}, whiteHair);
            drawHeadProp({0.0f,  0.01f,  0.120f}, {0.13f, 0.13f, 0.07f}, whiteHair);
        }

        // ---- 9. SWIRLING GLOWING KITCHEN DIMENSIONAL PORTAL ----
        float pScale = 0.0f;
        if (stage == HomeStage::IntroExplore) {
            float dK = std::hypot(ps.x - 1.6f, ps.z - 2.6f);
            pScale = (dK < 5.5f) ? Clamp01((5.5f - dK) / 3.5f) * 0.22f : 0.08f; // Eerie spark lure!
        } else if (stage == HomeStage::IntroPortalOpen) {
            pScale = Lerp(0.22f, 1.05f, Smooth(Clamp01(stageT / 1.15f)));
        } else if (stage == HomeStage::IntroPortalSuck) {
            pScale = 1.05f + 0.22f * Smooth(Clamp01(stageT / 2.6f));
        } else if (stage == HomeStage::OutroReturn && stageT < 3.6f) {
            pScale = (stageT < 1.5f) ? 1.0f : (1.0f - Smooth(Clamp01((stageT - 1.5f) / 2.1f)));
        }

        if (pScale > 0.01f) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glUseProgram(shaders.unlit.prog);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.white); shaders.unlit.SetI1("u_tex", 0);
            float rad = 1.18f * pScale;
            for (int k = 0; k < 16; ++k) {
                float a = (float(k) / 16.0f) * kTau + simNow * 3.8f;
                Vec3 off{std::cos(a) * rad * 0.92f, std::sin(a) * rad * 1.25f, std::sin(a * 2.0f + simNow * 4.5f) * 0.14f};
                shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(portalCenter + off, Quat::AxisAngle({0, 0, 1}, a), {0.22f * pScale, 0.46f * pScale, 0.22f}));
                shaders.unlit.SetV4("u_tint", (k % 2 == 0) ? Vec4{0.25f, 0.88f, 1.0f, 0.92f} : Vec4{0.68f, 0.22f, 1.0f, 0.92f});
                objMeshes.unitCube.Draw();
            }
            for (int k = 0; k < 10; ++k) {
                float a = -(float(k) / 10.0f) * kTau - simNow * 5.8f;
                Vec3 off{std::cos(a) * rad * 0.48f, std::sin(a) * rad * 0.68f, -0.07f};
                shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(portalCenter + off, Quat::AxisAngle({0, 0, 1}, a), {0.16f * pScale, 0.30f * pScale, 0.16f}));
                shaders.unlit.SetV4("u_tint", {0.95f, 0.98f, 1.0f, 0.96f});
                objMeshes.unitCube.Draw();
            }
            shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(portalCenter, Quat::AxisAngle({0, 0, 1}, simNow * 6.5f), {rad * 0.82f, rad * 1.14f, 0.14f}));
            shaders.unlit.SetV4("u_tint", {0.42f, 0.88f, 1.0f, 0.78f});
            objMeshes.unitCube.Draw();
            glDisable(GL_BLEND);
        }
    }

private:
    void BuildColliders() {
        cols.clear();
        // Interior Partition Walls (keep doorway gaps clear!)
        cols.push_back({-1.35f, 0.0f, -5.80f, -1.15f, 3.50f, -3.15f, false, true, "wood"});
        cols.push_back({-1.35f, 0.0f, -1.15f, -1.15f, 3.50f,  0.20f, false, true, "wood"});
        cols.push_back({-6.40f, 0.0f,  0.00f, -4.80f, 3.50f,  0.20f, false, true, "wood"});
        cols.push_back({-2.60f, 0.0f,  0.00f, -0.30f, 3.50f,  0.20f, false, true, "wood"});
        cols.push_back({ 2.10f, 0.0f,  0.00f,  6.00f, 3.50f,  0.20f, false, true, "wood"});

        // Bedroom Furniture (Bed is walkable/jumpable on top!)
        cols.push_back({-6.25f, 0.0f, -4.43f, -4.20f, 0.56f, -2.97f, true, false, "soft"});   // Bed mattress
        cols.push_back({-6.25f, 0.56f,-4.46f, -6.08f, 1.26f, -2.94f, false, false, "wood"}); // Headboard
        cols.push_back({-6.04f, 0.0f, -2.64f, -5.46f, 0.64f, -2.06f, true, false, "wood"});  // Nightstand
        cols.push_back({-5.70f, 0.0f, -5.60f, -4.20f, 2.10f, -4.90f, false, true, "wood"});  // Wardrobe
        cols.push_back({-3.18f, 0.0f, -5.62f, -1.92f, 0.84f, -4.98f, true, false, "wood"});  // Bedroom desk

        // Living Room Furniture
        cols.push_back({ 5.04f, 0.0f, -3.98f,  5.92f, 3.50f, -2.02f, false, true, "metal"}); // Fireplace
        cols.push_back({ 5.10f, 0.0f, -5.25f,  5.70f, 2.16f, -4.65f, false, true, "wood"});  // Grandfather clock
        cols.push_back({ 0.90f, 0.0f, -4.20f,  1.80f, 0.48f, -3.30f, true, false, "soft"});   // Armchair
        cols.push_back({ 1.66f, 0.0f, -1.78f,  3.64f, 0.46f, -0.92f, true, false, "soft"});   // Sofa
        cols.push_back({ 2.00f, 0.0f, -3.24f,  3.30f, 0.47f, -2.46f, true, false, "wood"});  // Coffee table
        cols.push_back({ 3.30f, 0.0f, -0.66f,  4.80f, 0.68f, -0.10f, true, false, "wood"});  // TV credenza

        // Dining & Kitchen Furniture (North/East counters + Refrigerator + Dining Table/Hutch)
        cols.push_back({-4.69f, 0.0f,  2.66f, -2.81f, 0.80f,  3.84f, true, false, "wood"});  // Dining table
        cols.push_back({-6.25f, 0.0f,  0.72f, -5.55f, 2.16f,  2.38f, false, true, "wood"});  // Pantry hutch
        cols.push_back({-0.22f, 0.0f,  5.08f,  4.75f, 0.99f,  6.04f, true, false, "wood"});  // North kitchen counter & stove
        cols.push_back({ 4.90f, 0.0f,  1.40f,  5.88f, 0.99f,  4.62f, true, false, "wood"});  // East kitchen counter
        cols.push_back({ 4.82f, 0.0f,  4.82f,  5.82f, 2.10f,  5.82f, false, true, "metal"}); // Tall refrigerator
    }

    void BuildProps(bool outroMode) {
        props.clear();
        // Kitchenware & household props on counters/tables
        props.push_back({"Panci Besar",  {0.62f, 1.13f, 5.45f}, {0,0,0}, {0.62f, 1.13f, 5.45f}, {0.34f, 0.28f, 0.34f}, {0,0,0}, {0,0,0}, {0.72f, 0.76f, 0.82f, 1}, 0, "mine", false, false});
        props.push_back({"Wajan",        {1.10f, 1.05f, 5.38f}, {0,0,0}, {1.10f, 1.05f, 5.38f}, {0.36f, 0.10f, 0.36f}, {0,25,0},{0,0,0}, {0.26f, 0.28f, 0.32f, 1}, 1, "mine", false, false});
        props.push_back({"Ketel Tembaga",{1.75f, 1.12f, 5.48f}, {0,0,0}, {1.75f, 1.12f, 5.48f}, {0.26f, 0.26f, 0.26f}, {0,0,0}, {0,0,0}, {0.82f, 0.52f, 0.28f, 1}, 2, "mine", false, false});
        props.push_back({"Piring Makan", {3.85f, 1.03f, 5.45f}, {0,0,0}, {3.85f, 1.03f, 5.45f}, {0.32f, 0.06f, 0.32f}, {0,0,0}, {0,0,0}, {0.95f, 0.94f, 0.90f, 1}, 3, "hit",  false, false});
        props.push_back({"Mangkuk Sup",  {5.28f, 1.06f, 2.80f}, {0,0,0}, {5.28f, 1.06f, 2.80f}, {0.26f, 0.14f, 0.26f}, {0,0,0}, {0,0,0}, {0.90f, 0.62f, 0.36f, 1}, 3, "hit",  false, false});
        props.push_back({"Panci Tembaga",{5.26f, 1.12f, 3.65f}, {0,0,0}, {5.26f, 1.12f, 3.65f}, {0.30f, 0.24f, 0.30f}, {0,0,0}, {0,0,0}, {0.78f, 0.44f, 0.24f, 1}, 0, "mine", false, false});
        props.push_back({"Lilin Meja",   {-3.75f, 0.90f, 3.25f},{0,0,0}, {-3.75f, 0.90f, 3.25f},{0.18f, 0.18f, 0.18f}, {0,0,0}, {0,0,0}, {0.96f, 0.85f, 0.52f, 1}, 2, "chop", false, false});
        props.push_back({"Mangkuk Roti", {-4.20f, 0.88f, 3.30f},{0,0,0}, {-4.20f, 0.88f, 3.30f},{0.28f, 0.14f, 0.28f}, {0,0,0}, {0,0,0}, {0.76f, 0.50f, 0.26f, 1}, 3, "chop", false, false});
        props.push_back({"Buku",         {2.55f, 0.52f, -2.85f},{0,0,0}, {2.55f, 0.52f, -2.85f},{0.28f, 0.08f, 0.36f}, {0,18,0},{0,0,0}, {0.28f, 0.44f, 0.68f, 1}, 4, "chop", false, false});
        props.push_back({"Teko Keramik", {2.95f, 0.57f, -2.90f},{0,0,0}, {2.95f, 0.57f, -2.90f},{0.20f, 0.18f, 0.20f}, {0,0,0}, {0,0,0}, {0.88f, 0.86f, 0.82f, 1}, 2, "hit",  false, false});
        if (outroMode) {
            // In Epilogue, props lie slightly scattered from portal eruption cleanly
            props[0].pos = {1.15f, 0.14f, 4.45f}; props[0].ang = {75, 22, 18};
            props[1].pos = {2.10f, 0.05f, 4.75f}; props[1].ang = {12, 55, 8};
        }
    }

    void KickKitchenClatterProps() {
        auto launch = [&](int idx, Vec3 v, Vec3 av) {
            if (idx >= int(props.size())) return;
            props[idx].dynamic = true;
            props[idx].vel = v;
            props[idx].angVel = av;
        };
        launch(0, { 0.8f, 1.8f, -2.6f}, {220, 140, -180});
        launch(1, { 0.3f, 2.2f, -3.0f}, {-260, 180, 120});
        launch(3, {-0.9f, 1.4f, -2.2f}, {160, -140, 210});
    }

    void KickSecondaryPot() {
        if (props.size() > 5 && !props[5].dynamic) {
            props[5].dynamic = true;
            props[5].vel = {-2.2f, 1.6f, -0.4f};
            props[5].angVel = {180, 120, -210};
        }
    }

    void StepProps(float dt, float simNow, bool vortexOn, float vortexT) {
        Vec3 swirlAx{0.1f, 1.0f, 0.15f};
        swirlAx = swirlAx.Normalized();
        for (size_t i = 0; i < props.size(); ++i) {
            HomeProp& pr = props[i];
            if (!pr.dynamic) continue;
            if (vortexOn && (pr.pos.z > -0.2f || (pr.pos - portalCenter).Len() < 6.0f)) {
                Vec3 toP = portalCenter - pr.pos;
                float d = std::max(0.20f, toP.Len());
                Vec3 dir = toP * (1.0f / d);
                Vec3 tang = Cross(swirlAx, dir);
                if (tang.LenSq() > 1e-4f) tang = tang.Normalized();
                float ramp = Smooth(Clamp01(vortexT / 2.2f));
                Vec3 acc = dir * Lerp(3.5f, 22.0f, ramp) + tang * Lerp(4.5f, 14.0f, ramp) + Vec3{0, 5.2f * ramp, 0};
                pr.vel += acc * dt;
                pr.vel = pr.vel * std::pow(0.86f, dt * 60.0f * 0.08f);
                pr.pos += pr.vel * dt;
                pr.ang += Vec3{240, 180, 150} * dt;
                if (d < 0.38f && vortexT > 1.8f) {
                    pr.pos = portalCenter + Vec3{std::cos(simNow * 6.0f + float(i)) * 0.3f, std::sin(simNow * 7.0f) * 0.25f, 0.0f};
                    pr.scl = pr.scl * std::max(0.05f, 1.0f - dt * 1.4f);
                }
            } else {
                pr.vel.y -= 17.0f * dt;
                pr.pos += pr.vel * dt;
                pr.ang += pr.angVel * dt;
                float minY = pr.scl.y * 0.5f;
                if (pr.pos.y <= minY) {
                    pr.pos.y = minY;
                    if (pr.vel.y < -1.2f) pr.vel.y = -pr.vel.y * 0.34f;
                    else pr.vel.y = 0.0f;
                    pr.vel.x *= 0.76f; pr.vel.z *= 0.76f;
                    pr.angVel = pr.angVel * 0.72f;
                }
                pr.pos.x = Clamp(pr.pos.x, -6.0f, 5.6f);
                pr.pos.z = Clamp(pr.pos.z, -5.4f, 5.0f);
            }
        }
    }

    // Layered smooth keyframe refinement for wake-up sleep/startle/sit-up (eliminates robotic stiffness)
    void ApplyWakeUpKeyframes(float t, float breath, const PlayerState& ps, BoyRig& boy) {
        if (t < 2.25f) {
            // Lying supine in bed (head on pillow at -X, feet toward +X, chest breathing)
            float startle = (t > 1.48f) ? Smooth(Clamp01((t - 1.48f) / 0.22f)) * (1.0f - 0.35f * Clamp01((t - 1.85f) / 0.40f)) : 0.0f;
            boy.curPose.hipsPos = {0.0f, Lerp(0.71f, 0.78f, startle), 0.0f};
            boy.curPose.rot[B_HIPS]   = Quat::EulerDeg(-86.0f + startle * 22.0f, 0.0f, 0.0f);
            boy.curPose.rot[B_SPINE]  = Quat::EulerDeg(-2.0f + breath * 1.4f + startle * 16.0f, startle * -14.0f, 0.0f);
            boy.curPose.rot[B_HEAD]   = Quat::EulerDeg(18.0f - startle * 28.0f, startle * -38.0f, 0.0f);
            boy.curPose.rot[B_LEG_L]  = Quat::EulerDeg(-4.0f - startle * 18.0f, 0.0f, 3.0f);
            boy.curPose.rot[B_LEG_R]  = Quat::EulerDeg(-6.0f - startle * 12.0f, 0.0f, -3.0f);
            boy.curPose.rot[B_KNEE_L] = Quat::EulerDeg(8.0f + startle * 28.0f, 0.0f, 0.0f);
            boy.curPose.rot[B_KNEE_R] = Quat::EulerDeg(10.0f + startle * 22.0f, 0.0f, 0.0f);
            boy.curPose.rot[B_ARM_L]  = Quat::EulerDeg(-6.0f - startle * 38.0f, 0.0f, 12.0f + startle * 14.0f);
            boy.curPose.rot[B_FORE_L] = Quat::EulerDeg(-22.0f - startle * 46.0f, 0.0f, 0.0f);
            boy.curPose.rot[B_ARM_R]  = Quat::EulerDeg(-8.0f - startle * 48.0f, -startle * 12.0f, -12.0f - startle * 10.0f);
            boy.curPose.rot[B_FORE_R] = Quat::EulerDeg(-26.0f - startle * 52.0f, 0.0f, 0.0f);
        } else if (t < 3.65f) {
            // Smooth sit-up & swing legs over mattress edge
            float u = Smooth(Clamp01((t - 2.25f) / 1.40f));
            boy.curPose.hipsPos = {0.0f, Lerp(0.78f, 0.70f, u), 0.0f};
            boy.curPose.rot[B_HIPS]   = Quat::Slerp(Quat::EulerDeg(-58.0f, 0.0f, 0.0f), Quat::Identity(), Smooth(Clamp01(u * 1.4f)));
            boy.curPose.rot[B_SPINE]  = Quat::Slerp(Quat::EulerDeg(14.0f, -12.0f, 0.0f), Quat::EulerDeg(6.0f, 0.0f, 0.0f), u);
            boy.curPose.rot[B_HEAD]   = Quat::Slerp(Quat::EulerDeg(-10.0f, -26.0f, 0.0f), Quat::EulerDeg(-4.0f, -22.0f, 0.0f), u);
            boy.curPose.rot[B_LEG_L]  = Quat::EulerDeg(Lerp(-24.0f, -84.0f, u), 0.0f, 3.0f);
            boy.curPose.rot[B_LEG_R]  = Quat::EulerDeg(Lerp(-18.0f, -86.0f, u), 0.0f, -3.0f);
            boy.curPose.rot[B_KNEE_L] = Quat::EulerDeg(Lerp(36.0f, 88.0f, u), 0.0f, 0.0f);
            boy.curPose.rot[B_KNEE_R] = Quat::EulerDeg(Lerp(32.0f, 88.0f, u), 0.0f, 0.0f);
            boy.curPose.rot[B_ARM_L]  = Quat::EulerDeg(Lerp(-42.0f, 10.0f, u), 0.0f, 16.0f);
            boy.curPose.rot[B_FORE_L] = Quat::EulerDeg(Lerp(-68.0f, -24.0f, u), 0.0f, 0.0f);
            boy.curPose.rot[B_ARM_R]  = Quat::EulerDeg(Lerp(-48.0f, 14.0f, u), 0.0f, -16.0f);
            boy.curPose.rot[B_FORE_R] = Quat::EulerDeg(Lerp(-74.0f, -20.0f, u), 0.0f, 0.0f);
        } else {
            // Smooth push off bed onto floorboards & stand alert
            float u = Smooth(Clamp01((t - 3.65f) / 1.45f));
            float inv = 1.0f - u;
            if (inv > 0.01f) {
                boy.curPose.hipsPos.y = Lerp(0.70f, 0.96f, u);
                boy.curPose.rot[B_SPINE]  = Quat::Slerp(boy.curPose.rot[B_SPINE], Quat::EulerDeg(16.0f, -10.0f, 0.0f), inv * 0.7f);
                boy.curPose.rot[B_HEAD]   = Quat::Slerp(boy.curPose.rot[B_HEAD],  Quat::EulerDeg(-8.0f, -18.0f, 0.0f), inv * 0.85f);
                boy.curPose.rot[B_LEG_L]  = Quat::Slerp(boy.curPose.rot[B_LEG_L], Quat::EulerDeg(-45.0f, 0.0f, 0.0f), inv);
                boy.curPose.rot[B_KNEE_L] = Quat::Slerp(boy.curPose.rot[B_KNEE_L],Quat::EulerDeg(64.0f, 0.0f, 0.0f), inv);
                boy.curPose.rot[B_LEG_R]  = Quat::Slerp(boy.curPose.rot[B_LEG_R], Quat::EulerDeg(-38.0f, 0.0f, 0.0f), inv);
                boy.curPose.rot[B_KNEE_R] = Quat::Slerp(boy.curPose.rot[B_KNEE_R],Quat::EulerDeg(56.0f, 0.0f, 0.0f), inv);
            } else {
                boy.curPose.rot[B_HEAD] = boy.curPose.rot[B_HEAD] * Quat::EulerDeg(-2.0f, -14.0f * (1.0f - Clamp01((t - 4.7f) / 0.5f)), 0.0f);
            }
        }
        boy.RebuildBoneMatrices(ps, nullptr, t);
    }

    void ApplyPortalBraceOverlay(float u, const PlayerState& ps, float simNow, BoyRig& boy) {
        float w = Smooth(Clamp01(u / 0.35f));
        float gale = std::sin(simNow * 24.0f) * 3.5f;
        boy.curPose.hipsPos.y -= 0.14f * w;
        boy.curPose.rot[B_SPINE]  = Quat::Slerp(boy.curPose.rot[B_SPINE], Quat::EulerDeg(-22.0f + gale * 0.4f, -14.0f, gale * 0.3f), w * 0.9f);
        boy.curPose.rot[B_HEAD]   = Quat::Slerp(boy.curPose.rot[B_HEAD],  Quat::EulerDeg(10.0f, 18.0f, gale * 0.4f), w * 0.9f);
        boy.curPose.rot[B_ARM_R]  = Quat::Slerp(boy.curPose.rot[B_ARM_R], Quat::EulerDeg(-106.0f + gale, 44.0f, 16.0f), w);
        boy.curPose.rot[B_FORE_R] = Quat::Slerp(boy.curPose.rot[B_FORE_R],Quat::EulerDeg(-92.0f, 0.0f, 0.0f), w);
        boy.curPose.rot[B_ARM_L]  = Quat::Slerp(boy.curPose.rot[B_ARM_L], Quat::EulerDeg(-94.0f - gale, -36.0f, -14.0f), w);
        boy.curPose.rot[B_FORE_L] = Quat::Slerp(boy.curPose.rot[B_FORE_L],Quat::EulerDeg(-84.0f, 0.0f, 0.0f), w);
        boy.curPose.rot[B_LEG_L]  = Quat::Slerp(boy.curPose.rot[B_LEG_L], Quat::EulerDeg(-32.0f, 0.0f, 8.0f), w * 0.85f);
        boy.curPose.rot[B_KNEE_L] = Quat::Slerp(boy.curPose.rot[B_KNEE_L],Quat::EulerDeg(42.0f, 0.0f, 0.0f), w * 0.85f);
        boy.curPose.rot[B_LEG_R]  = Quat::Slerp(boy.curPose.rot[B_LEG_R], Quat::EulerDeg(18.0f, 0.0f, -8.0f), w * 0.85f);
        boy.curPose.rot[B_KNEE_R] = Quat::Slerp(boy.curPose.rot[B_KNEE_R],Quat::EulerDeg(22.0f, 0.0f, 0.0f), w * 0.85f);
        boy.RebuildBoneMatrices(ps, nullptr, simNow);
    }
};

} // namespace rimba
