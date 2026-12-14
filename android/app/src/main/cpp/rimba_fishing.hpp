#pragma once
#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include "rimba_meshes.hpp"
#include "rimba_world.hpp"
#include "rimba_player_boat.hpp"
#include <cmath>

namespace rimba {

class FishingSystem {
public:
    enum class State { Idle, Cast, Wait, Bite, Fight, Leap, Show };
    State state = State::Idle;
    bool fightActive = false, grillActive = false;
    std::string infoText, fishName, directionText;
    float tension = 0, fishStamina = 0, distance = 0;
    float grillA = 0, grillB = 0, grillRate = 0.16f, grillFlip = 0;
    std::string grillName, grillFishId;
    bool grillFlipHint = false, grillLiftHint = false;
    float timeScale = 1.0f, shake = 0, camBlend = 0;

    // "99 Nights" oscillating needle-tap fishing state
    float needlePos = 0.5f, needleDir = 1.0f, needleSpeed = 0.92f;
    float zoneStart = 0.34f, zoneEnd = 0.62f;
    float catchProgress = 0.25f, strain = 0.0f, pullAnimT = 0.0f, feedbackT = 0.0f;
    int hitFeedback = 0, outVib = 0;

    // Visual meshes
    GPUMesh rodSegMesh, bobberMesh, fishBodyMesh, fishTailMesh, lineMesh, shadeMesh, spitStickMesh, spitPostMesh;
    bool rodVisible = false, bobVisible = false, fishVisible = false, lineVisible = false, shadeVisible = false;
    Vec3 bobPos{}, fishPos{}, fishRotDeg{}, shadePos{}, shadeScale{};
    float tailYawDeg = 0;
    float rodJointAng[5]{}, rodBasePitch = 0, rodBaseYaw = 0;
    Vec3 rodTipPos{};
    bool hasRodPose = false, twoHand = false, legPose = false, spinePose = false;
    Quat poseSpine = Quat::Identity(), poseArmR = Quat::Identity(), poseForeR = Quat::Identity(), poseArmL = Quat::Identity(), poseForeL = Quat::Identity();
    float poseKneeDeg = 0;

    // Grilling visual state
    int grillFireIdx = -1;
    float grillRot = 0, grillRotTarget = 0, grillBaseYaw = 0;
    Vec3 grillPos{};
    Vec4 grillTint{1,1,1,1};
    Vec3 grillEmissive{0,0,0};

    bool Busy() const { return state == State::Fight || state == State::Show || state == State::Leap || grillActive; }

    void InitMeshes() {
        MeshBuilder mb;
        mb.AddBlob({0, 0.015f, 0}, {0.06f, 0.06f, 0.06f}, 0, 1, HexColor(0xe8302a), 4, 6);
        mb.AddBlob({0, -0.02f, 0}, {0.058f, 0.05f, 0.058f}, 0, 2, HexColor(0xf4f4f4), 4, 6);
        mb.AddCylinder({0, 0.02f, 0}, {0,1,0}, 0.12f, 0.006f, 0.006f, 6, HexColor(0xe8302a));
        mb.Upload(bobberMesh);

        mb.Clear(); mb.AddCylinder({0,0,0}, {0,1,0}, 1.0f, 0.5f, 0.42f, 6, {1,1,1,1}); mb.Upload(rodSegMesh);
        mb.Clear(); mb.AddCylinder({0,0,0}, {0,1,0}, 0.02f, 0.5f, 0.5f, 10, HexColor(0x05101a, 0.35f)); mb.Upload(shadeMesh);
        mb.Clear(); mb.AddCylinder({0,0,-0.4f}, {0,0,1}, 0.9f, 0.014f, 0.014f, 6, HexColor(0x8a5a2c)); mb.Upload(spitStickMesh);
        mb.Clear(); mb.AddCylinder({0,-1.0f,0}, {0,1,0}, 1.05f, 0.022f, 0.018f, 6, HexColor(0x5e3d1e)); mb.Upload(spitPostMesh);
    }

    void DestroyMeshes() {
        rodSegMesh.Destroy(); bobberMesh.Destroy(); fishBodyMesh.Destroy(); fishTailMesh.Destroy();
        lineMesh.Destroy(); shadeMesh.Destroy(); spitStickMesh.Destroy(); spitPostMesh.Destroy();
    }

    void Reset(const std::string& msg) {
        state = State::Idle; fightActive = false; timeScale = 1.0f;
        bobVisible = fishVisible = lineVisible = shadeVisible = false;
        baitUsed = false;
        needlePos = 0.5f; catchProgress = 0.0f; strain = 0.0f; pullAnimT = 0.0f; hitFeedback = 0; feedbackT = 0.0f;
        infoText = msg;
    }

    // "99 Nights" needle-tap reel strike during Fight state
    void TapFight(const PlayerState& ps, WaterSystem& water, const Boats& boats, RimbaAudio& audio, std::string& toast) {
        if (state != State::Fight || !fightActive) return;
        bool hit = (needlePos >= zoneStart - 0.028f && needlePos <= zoneEnd + 0.028f);
        if (hit) {
            float mid = (zoneStart + zoneEnd) * 0.5f;
            float halfW = std::max(0.04f, (zoneEnd - zoneStart) * 0.5f);
            bool perfect = std::abs(needlePos - mid) <= halfW * 0.38f;
            float gain = Clamp(0.24f + (curRod.tier - 1) * 0.055f - std::min(0.11f, fWeight * 0.0014f), 0.14f, 0.34f);
            if (perfect) { gain *= 1.32f; infoText = "TEPAT SEMPURNA! Ikan tertarik!"; }
            else { infoText = "BAGUS! Tarik terus!"; }
            catchProgress = std::min(1.0f, catchProgress + gain);
            strain = std::max(0.0f, strain - 0.22f);
            fD = std::max(1.3f, fD - std::max(1.1f, fD * gain * 1.15f));
            pullAnimT = 0.44f; rodKick = 0.85f; shake = 0.26f; outVib = 25;
            hitFeedback = 1; feedbackT = 0.38f;
            audio.Play("reel");
            water.Splash(fishPos.x, fishPos.z, 0.35f, boats.waveTime);
            // Move target zone to a fresh segment along the bar
            float w = zoneEnd - zoneStart;
            float cand = 0.07f + rng.Next() * (0.86f - w);
            if (std::abs(cand - zoneStart) < 0.15f) {
                cand = (zoneStart < 0.45f) ? std::min(0.88f - w, zoneStart + 0.24f) : std::max(0.07f, zoneStart - 0.24f);
            }
            zoneStart = cand; zoneEnd = cand + w;
        } else {
            catchProgress = std::max(0.0f, catchProgress - 0.08f);
            float penalty = (curSpecies.id == "hiu" && curRod.tier < 3) ? 0.34f : 0.24f;
            strain = std::min(1.0f, strain + penalty);
            fD = std::min(curRod.castDist + 8.0f, fD + 1.0f);
            hitFeedback = -1; feedbackT = 0.38f; outVib = 45;
            infoText = "Meleset! Tunggu jarum masuk zona hijau!";
            audio.Play("hit");
        }
        (void)ps; (void)toast;
    }

    void Press(const std::string& heldRodId, const PlayerState& ps, const World& world,
               const WaterSystem& water, const Boats& boats, RimbaAudio& audio, std::string& toast) {
        if (grillActive) return;
        const auto& rods = GameData::Get().rods;
        auto it = rods.find(heldRodId);
        if (it == rods.end()) return;
        const RodDef& rd = it->second;

        if (state == State::Idle) {
            float sx = std::sin(ps.ry), cz = std::cos(ps.ry);
            float tx = ps.x + sx * rd.castDist, tz = ps.z + cz * rd.castDist;
            if (world.H(tx, tz) > -0.6f) {
                tx = ps.x + sx * (rd.castDist * 0.5f); tz = ps.z + cz * (rd.castDist * 0.5f);
                if (world.H(tx, tz) > -0.6f) { toast = "Arahkan pancing ke air yang dalam"; return; }
            }
            curRod = rd; bx = {tx, tz};
            state = State::Cast; t = 0; rodKick = 0.25f;
            audio.Play("cast");
            infoText = "Melempar kail...";
        } else if (state == State::Cast || state == State::Wait) {
            Reset("Kail ditarik kembali"); audio.Play("pick");
        } else if (state == State::Bite) {
            HookFish(ps, world, audio, toast);
        }
    }

    bool Grill(const std::string& id, const PlayerState& ps, World& world, Inventory& inv, RimbaAudio& audio, std::string& toast) {
        const FishSpecies* sp = nullptr;
        for (const auto& f : GameData::Get().fish) if (f.id == id) { sp = &f; break; }
        if (!sp) return false;
        int fireIdx = -1; float bd = 2.8f;
        for (int i = 0; i < int(world.placed.size()); ++i) {
            const auto& p = world.placed[i];
            if ((p.id == "api" || p.id == "kapal_camp") && !p.isOut) {
                Vec3 fp = World::FireWorldPos(p);
                float d = std::sqrt((fp.x - ps.x)*(fp.x - ps.x) + (fp.z - ps.z)*(fp.z - ps.z));
                if (d < bd) { bd = d; fireIdx = i; }
            }
        }
        if (fireIdx < 0) return false;
        if (state != State::Idle || grillActive) return true;

        inv.Remove(id, 1);
        float L = std::min(0.75f, sp->length * std::cbrt((sp->wMin + sp->wMax) * 0.5f));
        BuildFishMeshes(*sp, L);
        grillFireIdx = fireIdx;
        grillActive = true; grillName = sp->name; grillFishId = sp->id;
        grillA = 0; grillB = 0; grillRate = 1.0f / (5.5f + rng.Next() * 2.0f);
        grillFlip = 0; grillRot = 0; grillRotTarget = 0;
        Vec3 fr = World::FireWorldPos(world.placed[fireIdx]);
        grillPos = {fr.x, fr.y + 0.95f, fr.z};
        grillBaseYaw = std::atan2(ps.x - fr.x, ps.z - fr.z) * kRad2Deg + 90.0f;
        grillTint = {1,1,1,1}; grillEmissive = {0,0,0};
        grillFlipHint = grillLiftHint = false;
        audio.Play("place");
        toast = "Memanggang " + sp->name;
        return true;
    }

    void Flip(RimbaAudio& audio) {
        if (!grillActive || grillFlip > 0.0f) return;
        grillFlip = 0.45f; grillRotTarget += 180.0f;
        std::swap(grillA, grillB);
        audio.Play("pick");
    }

    void Lift(Inventory& inv, PlayerState& ps, RimbaAudio& audio, std::string& toast) {
        if (!grillActive) return;
        float lo = std::min(grillA, grillB), hi = std::max(grillA, grillB);
        std::string item = "b_" + grillFishId;
        if (hi > 1.08f) { audio.Play("hit"); item = "gosong"; toast = "Gosong! Dapat Ikan Gosong"; }
        else if (lo < 0.46f) { item = grillFishId; toast = "Masih mentah, ikan dikembalikan"; }
        else if (lo >= 0.65f && hi <= 0.92f) {
            audio.Play("catch"); ps.hp = std::min(100.0f, ps.hp + 8.0f);
            toast = "Matang sempurna! " + grillName + " Bakar (+8 nyawa)";
        } else {
            toast = std::string("Agak ") + (lo < 0.65f ? "kurang matang: " : "kering: ") + grillName + " Bakar";
        }
        if (inv.FreeRoom(item) > 0) inv.Add(item, 1);
        grillActive = false; grillVisibleClean();
    }

    void Step(float dt, float now, PlayerState& ps, World& world, WaterSystem& water, Boats& boats,
              Inventory& inv, RimbaAudio& audio, bool inLeft, bool inRight, bool inReel, bool busy,
              std::string& toast, float& outFov) {
        hasRodPose = false; twoHand = false; legPose = false; spinePose = false;
        poseSpine = Quat::Identity();
        outFov = 65.0f;
        (void)inLeft; (void)inRight; (void)inReel; (void)busy;

        if (grillActive) {
            if (grillFireIdx < 0 || grillFireIdx >= int(world.placed.size()) || world.placed[grillFireIdx].isOut) {
                if (inv.FreeRoom(grillFishId) > 0) inv.Add(grillFishId, 1);
                grillActive = false; toast = "Api unggun padam!"; return;
            }
            Vec3 fr = World::FireWorldPos(world.placed[grillFireIdx]);
            grillPos = {fr.x, fr.y + 0.95f, fr.z};
            grillA += grillRate * dt * (0.85f + 0.3f * std::sin(now * 3.0f));
            grillB += grillRate * dt * 0.12f;
            if (rng.Next() < dt * 3.0f) audio.Play("reel");
            if (std::max(grillA, grillB) > 1.25f) {
                audio.Play("hit");
                if (inv.FreeRoom("gosong") > 0) inv.Add("gosong", 1);
                toast = "Terbakar habis jadi arang!"; grillActive = false; return;
            }
            grillFlip = std::max(0.0f, grillFlip - dt);
            float k = grillFlip > 0.0f ? Smooth(1.0f - grillFlip / 0.45f) : 1.0f;
            grillRot = grillRotTarget - 180.0f + 180.0f * k;
            float d = (grillA + grillB) * 0.5f;
            float ka = Clamp01(d / 0.85f), kb = Clamp01((d - 0.9f) / 0.35f);
            grillTint = LerpColor(LerpColor({1,1,1,1}, {0.62f,0.36f,0.16f,1}, ka), {0.15f,0.10f,0.08f,1}, kb);
            grillEmissive = {0.25f * std::max(0.0f, std::sin(now * 9.0f)) * Clamp01(grillA), 0.08f * Clamp01(grillA), 0};
            grillFlipHint = grillA > 0.65f && grillB < 0.46f;
            grillLiftHint = grillA >= 0.65f && grillB >= 0.65f && std::max(grillA, grillB) <= 0.92f;
            return;
        }

        std::string held = inv.HeldId();
        const auto& rods = GameData::Get().rods;
        auto rit = rods.find(held);
        if (rit == rods.end() || ps.sl > 0.0f || ps.hp <= 0.0f || ps.sw) {
            rodVisible = false;
            if (state != State::Idle) Reset("");
            return;
        }
        curRod = rit->second;
        rodVisible = true;
        t += dt;

        float e = 0.85f, bend = 0.06f, side = 0.0f, yo = 0.0f;
        if (feedbackT > 0.0f) feedbackT = std::max(0.0f, feedbackT - dt);
        if (pullAnimT > 0.0f) pullAnimT = std::max(0.0f, pullAnimT - dt);
        if (state == State::Cast) {
            float k = Clamp01(t / 0.92f);
            float upK = Smooth(Clamp01(k / 0.38f));
            float whp = Smooth(Clamp01((k - 0.38f) / 0.30f));
            e = k < 0.38f ? Lerp(0.75f, 1.52f, upK) : Lerp(1.52f, 0.56f, whp);
            bend = k < 0.38f ? -0.32f * upK : 0.42f * std::sin(whp * kPi) + 0.08f;
            yo = k < 0.38f ? -0.22f * upK : Lerp(-0.22f, 0.0f, whp);
        } else if (state == State::Wait || state == State::Bite) {
            e = state == State::Bite ? 0.62f + std::sin(now * 24.0f) * 0.06f : 0.58f + std::sin(now * 2.1f) * 0.025f;
            bend = state == State::Bite ? 0.48f + std::max(0.0f, std::sin(now * 22.0f)) * 0.25f : 0.10f;
        } else if (state == State::Fight) {
            FightStep(dt, now, ps, world, water, boats, audio, e, bend, side, yo, toast);
        } else if (state == State::Leap) {
            float D = 0.72f + std::min(0.5f, std::max(0.0f, leapDist - 2.5f) * 0.07f);
            float k = std::min(1.0f, t / D), a = Smooth(Clamp01(k / 0.25f)), b = Smooth(Clamp01((k - 0.62f) / 0.38f)), ey = Smooth(k);
            bool big = fWeight > 60.0f, mid = fWeight > 12.0f;
            timeScale = k < 0.14f ? 0.65f : k < 0.8f ? 0.24f : 0.6f;
            e = Lerp(0.95f, 1.55f, a) * (1.0f - b) + 0.45f * b;
            bend = 1.1f * (1.0f - b) + 0.15f;

            Vec3 off = big ? Vec3{0.2f, 0, 1.9f} : Vec3{0, mid ? 0.82f : 1.05f, mid ? 0.5f : 0.42f};
            Vec3 c0 = Vec3{ps.x, ps.y, ps.z} + Quat::EulerDeg(0, ps.ry * kRad2Deg, 0).Rotate(off);
            if (big) c0.y = std::max(world.Ground(c0.x, c0.z, c0.y), -0.35f) + 0.18f * fishScale;
            float hgt = big ? 1.3f : 2.3f;
            fishPos = {Lerp(leapStart.x, c0.x, ey), Lerp(leapStart.y, c0.y, k) + 4.0f * hgt * k * (1.0f - k), Lerp(leapStart.z, c0.z, ey)};
            fishRotDeg = {Lerp(-1.15f, 0.55f, k) * (1.0f - b) * kRad2Deg,
                          Lerp(leapStartRy, ps.ry + kPi * 0.5f, Smooth(Clamp01((k - 0.5f) / 0.5f))) * kRad2Deg,
                          std::sin(k * kPi * 1.5f) * 1.1f * (1.0f - b) * kRad2Deg};
            tailYawDeg = std::sin(now * 38.0f) * (0.9f - 0.4f * b) * kRad2Deg;
            outFov = Lerp(65.0f, 52.0f, std::sin(std::min(1.0f, k * 1.8f) * kPi * 0.5f) * (1.0f - b));

            hasRodPose = true; twoHand = true; legPose = true; spinePose = true;
            poseSpine = Quat::EulerDeg(Lerp(-18.0f, 8.0f, b), 0, 0);
            poseArmR = Quat::EulerDeg(Lerp(Lerp(-46, -123, a), -72, b), 0, -8);
            poseForeR = Quat::EulerDeg(Lerp(-20, -40, b), 0, 0);
            poseArmL = Quat::EulerDeg(Lerp(Lerp(-34, -112, a), -72, b), 0, 8);
            poseForeL = Quat::EulerDeg(Lerp(-32, -40, b), 0, 0);
            poseKneeDeg = (0.28f * a * (1.0f - b) + 0.6f * b) * kRad2Deg;

            if (k >= 1.0f) {
                state = State::Show; t = 0; timeScale = 1.0f; lineVisible = false;
                water.Splash(c0.x, c0.z, 0.35f, boats.waveTime);
                shake = std::max(shake, big ? 0.9f : mid ? 0.6f : 0.35f);
                audio.Play("hit");
            }
        } else if (state == State::Show) {
            float k = std::max(0.0f, 1.0f - t / 3.0f), fl = std::sin(t * 14.0f) * k;
            bool big = fWeight > 60.0f, mid = fWeight > 12.0f;
            float lift = Smooth(Clamp01(t / 0.45f)), bo = std::sin(t * 7.0f) * std::exp(-t * 2.5f);
            e = 0.3f; bend = 0.0f;
            hasRodPose = true; twoHand = true; legPose = true; spinePose = true;
            poseSpine = Quat::EulerDeg(-6.0f + bo * 4.0f, 0, 0);
            if (big) {
                Vec3 c0 = Vec3{ps.x, ps.y, ps.z} + Quat::EulerDeg(0, ps.ry * kRad2Deg, 0).Rotate({0.2f, 0, 1.9f});
                c0.y = std::max(world.Ground(c0.x, c0.z, c0.y), -0.35f) + 0.18f * fishScale;
                fishPos = c0;
                fishRotDeg = {0, (ps.ry + kPi * 0.5f) * kRad2Deg, (kPi * 0.5f + fl * 0.18f) * kRad2Deg};
                poseArmR = Quat::EulerDeg(-43, 0, -8); poseArmL = Quat::EulerDeg(-43, 0, 8);
                poseForeR = Quat::EulerDeg(-20, 0, 0); poseForeL = Quat::EulerDeg(-20, 0, 0);
                poseKneeDeg = (0.75f - 0.25f * lift) * kRad2Deg;
            } else {
                float up = lift * (mid ? 0.12f : 0.2f) + bo * 0.05f;
                fishPos = Vec3{ps.x, ps.y, ps.z} + Quat::EulerDeg(0, ps.ry * kRad2Deg, 0).Rotate({0, (mid ? 0.82f : 1.05f) + up, mid ? 0.5f : 0.45f});
                fishRotDeg = {fl * 12.0f, (ps.ry + kPi * 0.5f) * kRad2Deg, ((mid ? -0.25f : 0) + fl * 0.25f) * kRad2Deg};
                float ax = ((mid ? -1.15f : -1.3f) - up * 1.6f) * kRad2Deg;
                poseArmR = Quat::EulerDeg(ax, 0, -8); poseArmL = Quat::EulerDeg(ax, 0, 8);
                poseForeR = Quat::EulerDeg(mid ? -29 : -46, 0, 0); poseForeL = poseForeR;
                poseKneeDeg = (0.45f * std::exp(-t * 3.0f) + std::max(0.0f, bo) * 0.1f) * kRad2Deg;
            }
            tailYawDeg = fl * 40.0f;
            if (t > 3.2f) Reset("");
        }

        if (state != State::Leap && state != State::Show) {
            hasRodPose = true;
            if (state == State::Cast) {
                float k = Clamp01(t / 0.92f);
                float upK = Smooth(Clamp01(k / 0.38f));
                float whp = Smooth(Clamp01((k - 0.38f) / 0.30f));
                float setK = Smooth(Clamp01((k - 0.68f) / 0.24f));
                spinePose = true;
                if (k < 0.38f) {
                    poseSpine = Quat::EulerDeg(Lerp(0.0f, -12.0f, upK), Lerp(0.0f, 22.0f, upK), 0);
                    poseArmR  = Quat::EulerDeg(Lerp(-40.0f, -146.0f, upK), Lerp(0.0f, 10.0f, upK), -6.0f);
                    poseForeR = Quat::EulerDeg(Lerp(-52.0f, -26.0f, upK), 0, 0);
                    poseArmL  = Quat::EulerDeg(Lerp(-8.0f, -42.0f, upK), 0, 12.0f);
                    poseForeL = Quat::EulerDeg(Lerp(-14.0f, -55.0f, upK), 0, 0);
                    twoHand = true;
                } else if (k < 0.68f) {
                    poseSpine = Quat::EulerDeg(Lerp(-12.0f, 18.0f, whp), Lerp(22.0f, -16.0f, whp), 0);
                    poseArmR  = Quat::EulerDeg(Lerp(-146.0f, -58.0f, whp), Lerp(10.0f, -4.0f, whp), -4.0f);
                    poseForeR = Quat::EulerDeg(Lerp(-26.0f, -66.0f, whp), 0, 0);
                    poseArmL  = Quat::EulerDeg(Lerp(-42.0f, -24.0f, whp), 0, 14.0f);
                    poseForeL = Quat::EulerDeg(Lerp(-55.0f, -72.0f, whp), 0, 0);
                    twoHand = true;
                } else {
                    poseSpine = Quat::EulerDeg(Lerp(18.0f, 3.0f, setK), Lerp(-16.0f, 0.0f, setK), 0);
                    poseArmR  = Quat::EulerDeg(Lerp(-58.0f, -44.0f, setK), 0, -4.0f);
                    poseForeR = Quat::EulerDeg(Lerp(-66.0f, -56.0f, setK), 0, 0);
                    poseArmL  = Quat::EulerDeg(Lerp(-24.0f, -36.0f, setK), 0, 14.0f);
                    poseForeL = Quat::EulerDeg(Lerp(-72.0f, -68.0f, setK), 0, 0);
                    twoHand = true;
                }
            } else if (state == State::Fight) {
                twoHand = true; legPose = true; spinePose = true;
                float yank = std::sin(Clamp01(pullAnimT / 0.44f) * kPi);
                float crank = t * 14.0f;
                poseSpine = Quat::EulerDeg(-13.0f - yank * 13.0f, fFd * (fRun ? -10.0f : -4.0f), fFd * -5.0f);
                poseArmR  = Quat::EulerDeg(-58.0f - yank * 34.0f - std::max(0.0f, e - 0.85f) * 28.0f, fFd * 6.0f, -6.0f);
                poseForeR = Quat::EulerDeg(-64.0f + yank * 18.0f, 0, 0);
                poseArmL  = Quat::EulerDeg(-46.0f - yank * 18.0f + std::sin(crank) * (5.0f + yank * 7.0f), 10.0f, 15.0f);
                poseForeL = Quat::EulerDeg(-76.0f + std::cos(crank) * (8.0f + yank * 10.0f), 0, 0);
                poseKneeDeg = 28.0f + yank * 12.0f;
            } else if (state == State::Wait || state == State::Bite) {
                twoHand = true; spinePose = true;
                float tw = (state == State::Bite) ? std::sin(now * 26.0f) * 7.0f : std::sin(now * 2.0f) * 2.0f;
                poseSpine = Quat::EulerDeg(state == State::Bite ? 10.0f : 3.0f, 0, 0);
                poseArmR  = Quat::EulerDeg(-45.0f + tw, 2.0f, -4.0f);
                poseForeR = Quat::EulerDeg(-56.0f - tw * 0.6f, 0, 0);
                poseArmL  = Quat::EulerDeg(-36.0f + tw * 0.4f, 8.0f, 14.0f);
                poseForeL = Quat::EulerDeg(-70.0f, 0, 0);
            } else {
                // Idle carrying fishing rod
                float sw = std::sin(now * 1.7f) * 2.5f + std::sin(ps.wk * 0.5f) * 9.0f * std::min(1.0f, ps.mv);
                poseArmR = Quat::EulerDeg(-38.0f + sw, 4.0f, -5.0f);
                poseForeR = Quat::EulerDeg(-54.0f + sw * 0.5f, 0, 0);
            }
        }

        rodKick = std::max(0.0f, rodKick - dt * 2.5f);
        float bk = bend - rodKick * std::sin(now * 40.0f) * 0.3f;
        rodBasePitch = (kPi * 0.5f - e) * kRad2Deg;
        rodBaseYaw = (ps.ry + yo) * kRad2Deg;
        constexpr float ws = 15.0f;
        for (int i = 0; i < 5; ++i) {
            rodJointAng[i] = bk * ((i + 1) / ws * 1.6f * kRad2Deg);
        }
        rodJointAng[0] = bk * (1.0f / ws * 1.6f * kRad2Deg); // bend curve along joints
        (void)side;

        if (state == State::Cast) {
            float k = std::min(1.0f, t / 0.9f), u = Clamp01((k - 0.4f) / 0.6f);
            bobVisible = lineVisible = k > 0.35f;
            float wy = water.SurfaceY(bx.x, bx.y, boats.waveTime);
            bobPos = {Lerp(rodTipPos.x, bx.x, u), Lerp(rodTipPos.y, wy, u) + std::sin(u * kPi) * 2.2f, Lerp(rodTipPos.z, bx.y, u)};
            if (k >= 1.0f) {
                state = State::Wait; t = 0;
                baitUsed = (activeInvPtr && activeInvPtr->Count("busuk") > 0);
                biteT = baitUsed ? (1.6f + rng.Next() * 4.2f) : (3.0f + rng.Next() * 9.0f);
                water.Splash(bx.x, bx.y, 0.2f, boats.waveTime);
                infoText = baitUsed ? "Umpan Daging Busuk aktif! Tunggu sambaran..." : "Tunggu umpan dimakan...";
            }
        } else if (state == State::Wait || state == State::Bite) {
            float wy = water.SurfaceY(bx.x, bx.y, boats.waveTime);
            float dy = std::sin(now * 2.2f) * 0.02f;
            if (state == State::Wait) {
                if (t > biteT - 1.5f && std::sin(t * 9.0f) > 0.85f) dy -= 0.05f;
                if (t > biteT) { state = State::Bite; t = 0; audio.Play("bite"); water.Splash(bx.x, bx.y, 0.3f, boats.waveTime); infoText = "SAMBAR! Tekan Aksi!"; }
            } else {
                dy -= 0.18f;
                if (t > 1.2f) Reset("Ikan kabur, umpan dimakan");
            }
            bobVisible = lineVisible = true;
            bobPos = {bx.x, wy + dy, bx.y};
        } else if (state == State::Fight || state == State::Leap) {
            bobVisible = false; lineVisible = true;
        } else {
            bobVisible = lineVisible = shadeVisible = false;
        }
    }

    void UpdateLineAndCamera(const Vec3& tip, Vec3& camPos, Vec3& camTarget, const PlayerState& ps, const World& world, float dt) {
        rodTipPos = tip;
        if (lineVisible) {
            Vec3 dst = (state == State::Fight || state == State::Leap) ? fishPos : bobPos;
            float sag = (state == State::Bite || state == State::Leap) ? 0.03f : (state == State::Fight ? std::max(0.0f, 0.6f - fTn) * 0.8f : 0.3f);
            std::vector<Vertex> lv(24);
            std::vector<uint32_t> li;
            for (int i = 0; i < 24; ++i) {
                float u = i / 23.0f;
                Vec3 p = Lerp(tip, dst, u);
                p.y -= sag * 4.0f * u * (1.0f - u);
                lv[i] = {p, {0,1,0}, {u, 0}, {0.95f,0.95f,0.95f,0.85f}};
                if (i > 0) { li.push_back(i - 1); li.push_back(i); }
            }
            lineMesh.UpdateDynamic(lv, li);
        }

        float rdt = dt / std::max(0.1f, timeScale);
        bool on = (state == State::Leap || state == State::Show);
        camBlend = Clamp01(camBlend + (on ? rdt / 0.5f : -rdt / 0.6f));
        if (camBlend > 0.0f && fishVisible) {
            float q = Smooth(camBlend), fx = std::sin(ps.ry), fz = std::cos(ps.ry);
            bool big = fWeight > 60.0f;
            Vec3 tgt = Lerp({ps.x, ps.y + 1.1f, ps.z}, fishPos, state == State::Leap ? 0.55f : 0.45f);
            Vec3 dst{ps.x + fz * 3.1f + fx * (big ? 2.4f : 1.6f), 0, ps.z - fx * 3.1f + fz * (big ? 2.4f : 1.6f)};
            dst.y = std::max({ps.y + 1.75f, world.Ground(dst.x, dst.z, dst.y) + 1.0f, 0.25f});
            camPos = Lerp(camPos, dst, q);
            camTarget = Lerp(camTarget, tgt, q);
        }
        if (shake > 0.0f) {
            shake = std::max(0.0f, shake - rdt * 1.8f);
            float a = shake * shake, now = fTimeAccum;
            camPos += {std::sin(now * 61.0f) * a * 0.06f, std::sin(now * 53.7f) * a * 0.07f, std::sin(now * 47.9f) * a * 0.06f};
        }
        fTimeAccum += dt;
    }

private:
    RodDef curRod{};
    FishSpecies curSpecies{};
    Vec2 bx{};
    float t = 0, biteT = 5.0f, rodKick = 0, splT = 0, fTimeAccum = 0;
    float fWeight = 1, fD = 5, fA0 = 0, fA = 0, fFd = 1, fTn = 0.25f;
    float fModeT = 2, fJt = 0;
    float fPx = 0, fPz = 0;
    bool fRun = true, baitUsed = false;
    float leapDist = 3, fishScale = 1, leapStartRy = 0;
    Vec3 leapStart{};
    Mulberry rng{8888u};

    void grillVisibleClean() { infoText.clear(); }

    void BuildFishMeshes(const FishSpecies& s, float L) {
        MeshBuilder mb;
        Vec4 cTop = HexColor(s.colorA), cMid = HexColor(s.colorB), cBot = HexColor(s.colorC);
        float h = s.height * L, w = (s.pattern == "shark" ? 0.78f : 0.46f) * h;
        mb.AddBlob({0,0,0}, {w * 0.5f, h * 0.5f, L * 0.5f}, 0.04f, 5, cMid, 6, 10);
        mb.AddBox(Mat4::TRS({0, h * 0.45f, 0}, Quat::EulerDeg(15,0,0), {0.03f*L, 0.35f*h, 0.3f*L}), cTop);
        mb.AddBox(Mat4::TRS({0, -h * 0.1f, L * 0.1f}, Quat::Identity(), {w * 1.4f, 0.03f*h, 0.22f*L}), cBot);
        mb.AddBlob({ w * 0.36f, h * 0.12f, L * 0.32f}, {0.05f*L,0.05f*L,0.05f*L}, 0, 1, HexColor(0xffffff), 3, 5);
        mb.AddBlob({-w * 0.36f, h * 0.12f, L * 0.32f}, {0.05f*L,0.05f*L,0.05f*L}, 0, 1, HexColor(0xffffff), 3, 5);
        mb.Upload(fishBodyMesh);

        mb.Clear();
        mb.AddBox(Mat4::TRS({0, 0, -L * 0.18f}, Quat::Identity(), {0.04f*L, 0.72f*h, 0.36f*L}), cTop);
        mb.Upload(fishTailMesh);
    }

    void HookFish(const PlayerState& ps, const World& world, RimbaAudio& audio, std::string& toast) {
        float depth = -0.35f - world.H(bx.x, bx.y);
        std::vector<FishSpecies> pool;
        float wsum = 0;
        for (const auto& f : GameData::Get().fish) {
            if (depth >= f.minDepth) {
                float w = f.weight;
                if (baitUsed && (f.id == "hiu" || f.id == "salmon" || f.id == "bass")) w *= 3.2f;
                FishSpecies fs = f;
                fs.weight = w;
                pool.push_back(fs); wsum += w;
            }
        }
        if (pool.empty()) { Reset("Air terlalu dangkal"); return; }
        float pick = rng.Next() * wsum;
        curSpecies = pool.back();
        for (const auto& f : pool) { pick -= f.weight; if (pick <= 0) { curSpecies = f; break; } }

        fWeight = std::round((curSpecies.wMin + std::pow(rng.Next(), 1.8f) * (curSpecies.wMax - curSpecies.wMin)) * 10.0f) * 0.1f;
        float L = std::min(1.65f, curSpecies.length * std::cbrt(fWeight));
        fishScale = L / std::max(0.1f, curSpecies.length);
        BuildFishMeshes(curSpecies, L);
        fishVisible = true;

        float dx = bx.x - ps.x, dz = bx.y - ps.z;
        fD = std::max(3.5f, std::sqrt(dx * dx + dz * dz));
        fA0 = std::atan2(dx, dz); fA = 0; fFd = rng.Next() < 0.5f ? -1.0f : 1.0f;
        fTn = 0.28f; fRun = true; fModeT = 1.6f + rng.Next() * 1.4f;
        fJt = 0;
        fPx = ps.x; fPz = ps.z;

        // "99 Nights" oscillating needle-tap setup
        float w = Clamp(0.32f + (curRod.tier - 1) * 0.055f - std::min(0.16f, fWeight * 0.0022f), 0.15f, 0.38f);
        zoneStart = 0.10f + rng.Next() * (0.80f - w);
        zoneEnd = zoneStart + w;
        needlePos = 0.08f; needleDir = 1.0f;
        needleSpeed = Clamp(0.76f + fWeight * 0.0085f - (curRod.tier - 1) * 0.10f, 0.70f, 1.55f);
        catchProgress = 0.26f; strain = 0.0f; pullAnimT = 0.0f; hitFeedback = 0; feedbackT = 0.0f;

        state = State::Fight; fightActive = true; t = 0;
        char fb[64];
        std::snprintf(fb, sizeof(fb), "%s ~%.1f kg", curSpecies.name.c_str(), fWeight);
        fishName = fb;
        infoText = "TAP TARIK saat jarum di zona HIJAU!";
        directionText = "Tunggu jarum di zona hijau -> TARIK!";
        audio.Play("splash");
    }

    void FightStep(float dt, float now, PlayerState& ps, const World& world, WaterSystem& water, Boats& boats,
                   RimbaAudio& audio, float& e, float& bend, float& side, float& yo, std::string& toast) {
        fModeT -= dt;
        if (fModeT <= 0.0f) {
            fRun = !fRun;
            if (fRun) { fFd = rng.Next() < 0.5f ? -1.0f : 1.0f; fModeT = 1.1f + rng.Next() * 1.5f; if (rng.Next() < 0.45f) fJt = 0.9f; }
            else fModeT = 0.8f + rng.Next() * 1.0f;
        }
        bool run = fRun;
        // Oscillating needle glides cleanly across [0..1]
        needlePos += needleDir * needleSpeed * dt;
        if (needlePos >= 1.0f) { needlePos = 1.0f; needleDir = -1.0f; }
        else if (needlePos <= 0.0f) { needlePos = 0.0f; needleDir = 1.0f; }

        catchProgress = std::max(0.0f, catchProgress - 0.024f * dt);
        float passiveStrain = (curSpecies.id == "hiu" && curRod.tier < 3) ? 0.095f : 0.042f;
        strain = std::min(1.0f, strain + passiveStrain * dt);

        fTn = Clamp(0.28f + strain * 0.72f + (pullAnimT > 0.0f ? 0.18f : 0.0f), 0.0f, 1.15f);
        tension = Clamp01(strain);
        fishStamina = 1.0f - catchProgress;
        distance = fD;

        if (strain >= 1.0f) {
            rodKick = 1.0f; audio.Play("snap"); outVib = 65;
            Reset(curSpecies.id == "hiu" && curRod.tier < 3 ? "Tali putus! Hiu butuh pancing T3" : "Ikan lepas! Terlalu tegang!");
            return;
        }

        if (run) {
            fA += fFd * (0.55f + fWeight * 0.002f) * dt / std::max(2.5f, fD * 0.25f);
        }
        if (ps.boatIdx < 0) { ps.x = fPx; ps.z = fPz; }
        float ang = fA0 + fA;
        float fx = ps.x + std::sin(ang) * fD, fz = ps.z + std::cos(ang) * fD;
        float wy = water.SurfaceY(fx, fz, boats.waveTime);
        float y = std::max(wy - 0.14f, world.H(fx, fz) + 0.18f);
        if (fJt > 0.0f) {
            fJt -= dt;
            float q = 1.0f - fJt / 0.9f;
            y = wy + std::sin(q * kPi) * (0.6f + fishScale * 0.7f);
        }
        ps.ry += WrapAngle(ang - ps.ry) * std::min(1.0f, dt * 5.0f);
        float hd = run ? ang + fFd * 0.7f : ang + kPi;
        fishPos = {fx, y, fz};
        fishRotDeg = {(fJt > 0 ? -0.6f * std::cos((1.0f - fJt / 0.9f) * kPi) : 0) * kRad2Deg, hd * kRad2Deg,
                      (fJt > 0 ? 0.4f : std::sin(now * 3.0f) * 0.1f) * kRad2Deg};
        tailYawDeg = std::sin(now * (run ? 18.0f : 8.0f)) * (run ? 32.0f : 18.0f);

        shadeVisible = true;
        shadePos = {fx, world.H(fx, fz) + 0.05f, fz};
        shadeScale = {curSpecies.length * fishScale * 0.4f, 1.0f, curSpecies.length * fishScale * 0.95f};

        splT -= dt;
        if (splT <= 0.0f && (run || pullAnimT > 0.0f) && fD < 14.0f) {
            splT = 0.35f;
            water.Ring(fx, fz, 0.3f, 1.5f + fishScale, 0.9f, 0.4f);
            if (rng.Next() < 0.35f) water.Splash(fx, fz, 0.3f, boats.waveTime);
        }

        float yank = std::sin(Clamp01(pullAnimT / 0.44f) * kPi);
        bend = 0.25f + (strain * 0.65f + catchProgress * 0.35f + yank * 0.45f) * (curRod.tier == 1 ? 1.15f : curRod.tier == 2 ? 1.0f : 0.8f);
        side = fFd * (run ? 0.18f : 0.05f);
        e = 0.92f + strain * 0.18f + yank * 0.32f;
        yo = -fFd * 0.12f * (run ? 1.0f : 0.0f);

        bool inZone = (needlePos >= zoneStart - 0.028f && needlePos <= zoneEnd + 0.028f);
        directionText = inZone ? "TARIK SEKARANG!" : "Tunggu jarum masuk zona hijau...";

        if (catchProgress >= 1.0f || fD < 1.35f) {
            leapDist = fD; leapStart = fishPos; leapStartRy = hd;
            state = State::Leap; t = 0; fightActive = false; shadeVisible = false; shake = 0.35f;
            bool ok = false;
            Inventory& inv = *activeInvPtr;
            ok = inv.FreeRoom(curSpecies.id) > 0;
            if (ok) inv.Add(curSpecies.id, 1);
            if (baitUsed && inv.Count("busuk") > 0) inv.Remove("busuk", 1);
            baitUsed = false;
            char msg[128];
            std::snprintf(msg, sizeof(msg), "%s%s %.1f kg%s", ok ? "Dapat " : "Tas penuh: ", curSpecies.name.c_str(), fWeight, curSpecies.id == "hiu" ? " (LANGKA!)" : "");
            infoText = msg; toast = msg;
            water.Splash(leapStart.x, leapStart.z, 0.9f + std::min(1.2f, fWeight / 40.0f), boats.waveTime);
            audio.Play("catch");
        }
    }
public:
    Inventory* activeInvPtr = nullptr;
};

} // namespace rimba
