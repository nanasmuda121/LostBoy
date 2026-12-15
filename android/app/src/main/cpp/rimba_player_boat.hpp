#pragma once
#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include "rimba_meshes.hpp"
#include "rimba_anim.hpp"
#include "rimba_world.hpp"
#include "rimba_audio.hpp"

namespace rimba {

struct PlayerState {
    float x = 0, z = 0, y = 0, ry = 0;
    float hp = 100, hu = 100, th = 100, st = 100, tp = 36.6f, wet = 0;
    float vx = 0, vz = 0, vy = 0, wk = 0, bw = 0, slope = 0;
    bool run = false, sneak = false, diving = false, exh = false, runNow = false, moving = false, sit = false, air = false, sw = false, dk = false;
    bool dwF = false, wcF = false, whF = false;
    float sitA = 0, sneakA = 0, lieA = 0, str = 0, sa = 0, wd = 0, mv = 0, slsp = 0, slg = 1, at = 0, sl = 0, slt = 0;
    float o2 = 100.0f;
    int gender = 0; // Man only
    bool creative = false;
    int pn = 0;
    int boatIdx = -1;
    int mountIdx = -1;
    int sleepTentIdx = -1;
    float cold = 0, hot = 0;
};

enum PlayerBoneId {
    PB_HAND_L = B_COUNT,
    PB_THUMB1_L, PB_THUMB2_L,
    PB_INDEX1_L, PB_INDEX2_L,
    PB_MID1_L,   PB_MID2_L,
    PB_RING1_L,  PB_RING2_L,
    PB_PINKY1_L, PB_PINKY2_L,
    PB_HAND_R,
    PB_THUMB1_R, PB_THUMB2_R,
    PB_INDEX1_R, PB_INDEX2_R,
    PB_MID1_R,   PB_MID2_R,
    PB_RING1_R,  PB_RING2_R,
    PB_PINKY1_R, PB_PINKY2_R,
    PB_COUNT
};
static constexpr int kFingerRotCount = PB_COUNT - B_COUNT;

struct SkinnedPlayerModel {
    enum BodyPart { PART_HEAD = 0, PART_TORSO, PART_ARMS, PART_HANDS, PART_HIPS, PART_LEGS, PART_FEET, PART_TORSO_LOW, PART_COUNT };
    SkinnedGPUMesh mesh;
    SkinnedGPUMesh parts[PART_COUNT];
    bool hasParts = false;
    GLuint tex = 0;
    Vec3 pivs[PB_COUNT]{};
    Vec3 handL{0, 0.9f, 0}, handR{0, 0.9f, 0};
    bool doubleSided = true;
    bool alphaCut = true;
    bool valid = false;

    void Destroy() {
        mesh.Destroy();
        for (int p = 0; p < PART_COUNT; ++p) parts[p].Destroy();
        hasParts = false;
        if (tex) { glDeleteTextures(1, &tex); tex = 0; }
        valid = false;
    }
};

class BoyRig {
public:
    GPUMesh hipsM, torsoM, headM, upArmM, foreArmM, handM, thighM, shinM, footM, zQuad;
    GPUMesh heldMesh;
    std::string heldId;
    bool heldHasFlame = false;

    SkinnedPlayerModel playerModels[2]{};
    AnimBank bank;
    AnimPlayer anim, upperAnim;
    AnimPose curPose;
    Mat4 rootWorld = Mat4::Identity();
    Mat4 skinMats[PB_COUNT]{};
    Mat4 fpsSkinMats[PB_COUNT]{};
    Mat4 boneWorld[PB_COUNT]{};
    Quat fingerRot[kFingerRotCount]{};
    bool fingerInit = false;
    Mat4 handLWorld = Mat4::Identity();
    Mat4 handRWorld = Mat4::Identity();
    bool hasAnim = false;

    BoyRig() {
        for (int b = 0; b < PB_COUNT; ++b) {
            skinMats[b] = Mat4::Identity();
            fpsSkinMats[b] = Mat4::Identity();
            boneWorld[b] = Mat4::Identity();
        }
        for (int b = 0; b < kFingerRotCount; ++b) fingerRot[b] = Quat::Identity();
    }

    float swingT = 0, hitT = 0, jumpT = 0, sitEnterT = 0, sitExitT = 0, ld = 0;
    void BuildHandChains(Mat4* lb, const Vec3* pv) const {
        auto boneMat = [](const Vec3& locPos, const Quat& locRot) { return Mat4::TRS(locPos, locRot, {1,1,1}); };
        auto buildHandChain = [&](int foreB, int baseB) {
            const int H = baseB, T1 = baseB+1, T2 = baseB+2, I1 = baseB+3, I2 = baseB+4;
            const int M1 = baseB+5, M2 = baseB+6, R1 = baseB+7, R2 = baseB+8, P1 = baseB+9, P2 = baseB+10;
            lb[H]  = lb[foreB] * boneMat(pv[H]  - pv[foreB], fingerRot[H  - B_COUNT]);
            lb[T1] = lb[H]     * boneMat(pv[T1] - pv[H],     fingerRot[T1 - B_COUNT]);
            lb[T2] = lb[T1]    * boneMat(pv[T2] - pv[T1],    fingerRot[T2 - B_COUNT]);
            lb[I1] = lb[H]     * boneMat(pv[I1] - pv[H],     fingerRot[I1 - B_COUNT]);
            lb[I2] = lb[I1]    * boneMat(pv[I2] - pv[I1],    fingerRot[I2 - B_COUNT]);
            lb[M1] = lb[H]     * boneMat(pv[M1] - pv[H],     fingerRot[M1 - B_COUNT]);
            lb[M2] = lb[M1]    * boneMat(pv[M2] - pv[M1],    fingerRot[M2 - B_COUNT]);
            lb[R1] = lb[H]     * boneMat(pv[R1] - pv[H],     fingerRot[R1 - B_COUNT]);
            lb[R2] = lb[R1]    * boneMat(pv[R2] - pv[R1],    fingerRot[R2 - B_COUNT]);
            lb[P1] = lb[H]     * boneMat(pv[P1] - pv[H],     fingerRot[P1 - B_COUNT]);
            lb[P2] = lb[P1]    * boneMat(pv[P2] - pv[P1],    fingerRot[P2 - B_COUNT]);
        };
        buildHandChain(B_FORE_L, PB_HAND_L);
        buildHandChain(B_FORE_R, PB_HAND_R);
    }

    void ApplyRagdollPose(const Vec3* p, float absorbScale, const Vec3& portalCtr, float now) {
        const int gIdx = 0;
        if (!playerModels[gIdx].valid) return;
        const SkinnedPlayerModel& pm = playerModels[gIdx];
        const Vec3* pv = pm.pivs;

        rootWorld = (absorbScale < 0.999f)
            ? (Mat4::TRS(portalCtr, Quat::Identity(), {absorbScale, absorbScale, absorbScale}) * Mat4::Translate(-portalCtr))
            : Mat4::Identity();

        Quat qHips  = Quat::FromAxes(p[10] - p[7], {0, 1, 0}, Cross(p[10] - p[7], p[1] - p[0]));
        Quat qSpine = Quat::FromAxes(p[5]  - p[3], {0, 1, 0}, Cross(p[5]  - p[3], p[2] - p[1]));

        Mat4 lb[PB_COUNT];
        for (int b = 0; b < PB_COUNT; ++b) lb[b] = Mat4::Identity();

        lb[B_HIPS]  = Mat4::TRS(p[0], qHips,  {1, 1, 1});
        lb[B_SPINE] = Mat4::TRS(p[1], qSpine, {1, 1, 1});
        lb[B_HEAD]  = Mat4::TRS(p[2], Quat::FromTo(qSpine.Rotate({0, 1, 0}), p[13] - p[2]) * qSpine, {1, 1, 1});

        Quat qArmL  = Quat::FromTo(qSpine.Rotate(pv[B_FORE_L] - pv[B_ARM_L]), p[4] - p[3]) * qSpine;
        lb[B_ARM_L] = Mat4::TRS(p[3], qArmL, {1, 1, 1});
        Quat qForeL = Quat::FromTo(qArmL.Rotate(pm.handL - pv[B_FORE_L]), p[14] - p[4]) * qArmL;
        lb[B_FORE_L]= Mat4::TRS(p[4], qForeL, {1, 1, 1});

        Quat qArmR  = Quat::FromTo(qSpine.Rotate(pv[B_FORE_R] - pv[B_ARM_R]), p[6] - p[5]) * qSpine;
        lb[B_ARM_R] = Mat4::TRS(p[5], qArmR, {1, 1, 1});
        Quat qForeR = Quat::FromTo(qArmR.Rotate(pm.handR - pv[B_FORE_R]), p[15] - p[6]) * qArmR;
        lb[B_FORE_R]= Mat4::TRS(p[6], qForeR, {1, 1, 1});

        Quat qLegL  = Quat::FromTo(qHips.Rotate(pv[B_KNEE_L] - pv[B_LEG_L]), p[8] - p[7]) * qHips;
        lb[B_LEG_L] = Mat4::TRS(p[7], qLegL, {1, 1, 1});
        Quat qKneeL = Quat::FromTo(qLegL.Rotate(pv[B_FOOT_L] - pv[B_KNEE_L]), p[9] - p[8]) * qLegL;
        lb[B_KNEE_L]= Mat4::TRS(p[8], qKneeL, {1, 1, 1});
        lb[B_FOOT_L]= Mat4::TRS(p[9], qKneeL, {1, 1, 1});

        Quat qLegR  = Quat::FromTo(qHips.Rotate(pv[B_KNEE_R] - pv[B_LEG_R]), p[11] - p[10]) * qHips;
        lb[B_LEG_R] = Mat4::TRS(p[10], qLegR, {1, 1, 1});
        Quat qKneeR = Quat::FromTo(qLegR.Rotate(pv[B_FOOT_R] - pv[B_KNEE_R]), p[12] - p[11]) * qLegR;
        lb[B_KNEE_R]= Mat4::TRS(p[11], qKneeR, {1, 1, 1});
        lb[B_FOOT_R]= Mat4::TRS(p[12], qKneeR, {1, 1, 1});

        // Dynamic splayed ragdoll fingers in air!
        float wiggle = std::sin(now * 9.0f) * 8.0f;
        for (int sdi = 0; sdi < 2; ++sdi) {
            float sd = (sdi == 0) ? -1.0f : 1.0f;
            int bb = (sdi == 0) ? PB_HAND_L : PB_HAND_R;
            fingerRot[bb - B_COUNT + 0] = Quat::EulerDeg(4.0f, 0.0f, -sd * 6.0f);
            fingerRot[bb - B_COUNT + 1] = Quat::AxisAngle(Vec3{0.35f, -0.85f * sd, 0.0f}, (28.0f + wiggle) * kDeg2Rad);
            fingerRot[bb - B_COUNT + 2] = Quat::AxisAngle(Vec3{0.15f, -0.95f * sd, 0.0f}, (26.0f + wiggle) * kDeg2Rad);
            for (int f = 0; f < 4; ++f) {
                fingerRot[bb - B_COUNT + 3 + f * 2] = Quat::AxisAngle({0, 0, 1}, -sd * (34.0f + f * 6.0f + wiggle) * kDeg2Rad);
                fingerRot[bb - B_COUNT + 4 + f * 2] = Quat::AxisAngle({0, 0, 1}, -sd * (40.0f + f * 6.0f) * kDeg2Rad);
            }
        }
        BuildHandChains(lb, pv);

        for (int b = 0; b < PB_COUNT; ++b) {
            boneWorld[b] = rootWorld * lb[b];
            skinMats[b]  = lb[b] * Mat4::Translate(-pv[b]);
            fpsSkinMats[b] = skinMats[b];
        }
        handLWorld = boneWorld[PB_HAND_L] * Mat4::Translate(pm.handL - pv[PB_HAND_L]);
        handRWorld = boneWorld[PB_HAND_R] * Mat4::Translate(pm.handR - pv[PB_HAND_R]);
    }

    void RebuildBoneMatrices(const PlayerState& s, const World* world, float now) {
        float bPitch = 0, bRoll = 0, bY = s.y;
        if (world && s.boatIdx >= 0 && s.boatIdx < int(world->placed.size())) {
            const auto& bp = world->placed[s.boatIdx];
            bPitch = bp.bs.pitch * kRad2Deg;
            bRoll = bp.bs.roll * kRad2Deg;
            bY = bp.y;
        }
        if (s.boatIdx >= 0) {
            float seatZ = -1.03f;
            if (world && s.boatIdx < int(world->placed.size()) && world->placed[s.boatIdx].id == "kapal_camp") seatZ = 1.50f;
            rootWorld = Mat4::TRS({s.x, bY, s.z}, Quat::EulerDeg(bPitch, s.ry * kRad2Deg, bRoll), {1,1,1})
                      * Mat4::Translate({0.0f, 0.74f, seatZ});
        } else {
            float py = s.y + (s.sw ? std::sin(now * 2.38f) * 0.05f * (1.0f - 0.5f * s.sa) : 0.0f);
            rootWorld = Mat4::TRS({s.x, py, s.z}, Quat::EulerDeg(0, s.ry * kRad2Deg, 0), {1,1,1});
        }

        auto boneMat = [](const Vec3& locPos, const Quat& locRot) { return Mat4::TRS(locPos, locRot, {1,1,1}); };
        int gIdx = 0;
        if (playerModels[gIdx].valid) {
            const SkinnedPlayerModel& pm = playerModels[gIdx];
            const Vec3* pv = pm.pivs;
            Vec3 hipDelta = (curPose.hipsPos - Vec3{0, 0.95f, 0}) * (pv[B_HIPS].y / 0.95f);
            Mat4 lb[PB_COUNT];
            lb[B_HIPS]   = boneMat(pv[B_HIPS] + hipDelta, curPose.rot[B_HIPS]);
            lb[B_SPINE]  = lb[B_HIPS]   * boneMat(pv[B_SPINE]  - pv[B_HIPS],  curPose.rot[B_SPINE]);
            lb[B_HEAD]   = lb[B_SPINE]  * boneMat(pv[B_HEAD]   - pv[B_SPINE], curPose.rot[B_HEAD]);
            lb[B_ARM_L]  = lb[B_SPINE]  * boneMat(pv[B_ARM_L]  - pv[B_SPINE], curPose.rot[B_ARM_L]);
            lb[B_FORE_L] = lb[B_ARM_L]  * boneMat(pv[B_FORE_L] - pv[B_ARM_L], curPose.rot[B_FORE_L]);
            lb[B_ARM_R]  = lb[B_SPINE]  * boneMat(pv[B_ARM_R]  - pv[B_SPINE], curPose.rot[B_ARM_R]);
            lb[B_FORE_R] = lb[B_ARM_R]  * boneMat(pv[B_FORE_R] - pv[B_ARM_R], curPose.rot[B_FORE_R]);
            lb[B_LEG_L]  = lb[B_HIPS]   * boneMat(pv[B_LEG_L]  - pv[B_HIPS],  curPose.rot[B_LEG_L]);
            lb[B_KNEE_L] = lb[B_LEG_L]  * boneMat(pv[B_KNEE_L] - pv[B_LEG_L], curPose.rot[B_KNEE_L]);
            lb[B_FOOT_L] = lb[B_KNEE_L] * boneMat(pv[B_FOOT_L] - pv[B_KNEE_L],curPose.rot[B_FOOT_L]);
            lb[B_LEG_R]  = lb[B_HIPS]   * boneMat(pv[B_LEG_R]  - pv[B_HIPS],  curPose.rot[B_LEG_R]);
            lb[B_KNEE_R] = lb[B_LEG_R]  * boneMat(pv[B_KNEE_R] - pv[B_LEG_R], curPose.rot[B_KNEE_R]);
            lb[B_FOOT_R] = lb[B_KNEE_R] * boneMat(pv[B_FOOT_R] - pv[B_KNEE_R],curPose.rot[B_FOOT_R]);
            BuildHandChains(lb, pv);

            for (int b = 0; b < PB_COUNT; ++b) {
                boneWorld[b] = rootWorld * lb[b];
                skinMats[b]  = lb[b] * Mat4::Translate(-pv[b]);
                fpsSkinMats[b] = skinMats[b];
            }
            fpsSkinMats[B_HEAD] = lb[B_SPINE] * Mat4::Translate({0.0f, -0.22f, -0.14f}) * Mat4::Scale({0.001f, 0.001f, 0.001f}) * Mat4::Translate(-pv[B_HEAD]);
            handLWorld = boneWorld[PB_HAND_L] * Mat4::Translate(pm.handL - pv[PB_HAND_L]);
            handRWorld = boneWorld[PB_HAND_R] * Mat4::Translate(pm.handR - pv[PB_HAND_R]);
        } else {
            boneWorld[B_HIPS]   = rootWorld * boneMat(curPose.hipsPos, curPose.rot[B_HIPS]);
            boneWorld[B_SPINE]  = boneWorld[B_HIPS] * boneMat({0, 0.06f, 0}, curPose.rot[B_SPINE]);
            boneWorld[B_HEAD]   = boneWorld[B_SPINE] * boneMat({0, 0.64f, 0}, curPose.rot[B_HEAD]);
            boneWorld[B_ARM_L]  = boneWorld[B_SPINE] * boneMat({-0.26f, 0.56f, 0}, curPose.rot[B_ARM_L]);
            boneWorld[B_FORE_L] = boneWorld[B_ARM_L] * boneMat({0, -0.30f, 0}, curPose.rot[B_FORE_L]);
            handLWorld          = boneWorld[B_FORE_L] * Mat4::Translate({0, -0.28f, 0});
            boneWorld[B_ARM_R]  = boneWorld[B_SPINE] * boneMat({ 0.26f, 0.56f, 0}, curPose.rot[B_ARM_R]);
            boneWorld[B_FORE_R] = boneWorld[B_ARM_R] * boneMat({0, -0.30f, 0}, curPose.rot[B_FORE_R]);
            handRWorld          = boneWorld[B_FORE_R] * Mat4::Translate({0, -0.28f, 0});
            boneWorld[B_LEG_L]  = boneWorld[B_HIPS] * boneMat({-0.11f, 0, 0}, curPose.rot[B_LEG_L]);
            boneWorld[B_KNEE_L] = boneWorld[B_LEG_L] * boneMat({0, -0.46f, 0}, curPose.rot[B_KNEE_L]);
            boneWorld[B_FOOT_L] = boneWorld[B_KNEE_L] * boneMat({0, -0.43f, 0}, curPose.rot[B_FOOT_L]);
            boneWorld[B_LEG_R]  = boneWorld[B_HIPS] * boneMat({ 0.11f, 0, 0}, curPose.rot[B_LEG_R]);
            boneWorld[B_KNEE_R] = boneWorld[B_LEG_R] * boneMat({0, -0.46f, 0}, curPose.rot[B_KNEE_R]);
            boneWorld[B_FOOT_R] = boneWorld[B_KNEE_R] * boneMat({0, -0.43f, 0}, curPose.rot[B_FOOT_R]);
        }
    }

    float bowAimBlend = 0.0f, bowPullSmooth = 0.0f, bowReleaseT = 0.0f;
    float upperBlend = 0.0f, smoothVel = 0.0f, walkPhase = 0.0f, heldCarryBlend = 0.0f, prevRy = 0.0f, leanRoll = 0.0f;
    int prevGait = 0;
    bool actionSwing = false, actionPickup = false, restartClip = false, restartAction = false, wasAir = false;

    enum class SkillAnim : uint8_t { None = 0, PyroE, PyroQ, ElectroE, ElectroQ, CryoE, CryoQ, GeoE, GeoQ, AnemoE, AnemoQ, HydroE };
    SkillAnim skillAnim = SkillAnim::None;
    float skillAnimT = 0.0f, skillAnimDur = 0.6f;

    void BuildMeshes() {
        Vec4 skin = HexColor(0xcf9d80), shirt = HexColor(0x3a3d33), vest = HexColor(0x272923);
        Vec4 collar = HexColor(0x4a392a), pants = HexColor(0x3a362b), pack = HexColor(0x54442f);
        Vec4 belt = HexColor(0x161414), shoe = HexColor(0x221c18), hair = HexColor(0x17110d), eye = HexColor(0x14100d);

        MeshBuilder mb;
        mb.AddBox(Mat4::TRS({0,0,0}, Quat::Identity(), {0.40f,0.22f,0.25f}), pants);
        mb.AddBox(Mat4::TRS({0,0.05f,0}, Quat::Identity(), {0.415f,0.06f,0.265f}), belt);
        mb.AddBox(Mat4::TRS({0,0.05f,0.138f}, Quat::Identity(), {0.08f,0.055f,0.02f}), HexColor(0x9a8a5a));
        mb.Upload(hipsM);

        mb.Clear();
        mb.AddCylinder({0,0,0}, {0,1,0}, 0.62f, 0.21f, 0.25f, 10, shirt);
        mb.AddBox(Mat4::TRS({0,0.34f,0.02f}, Quat::Identity(), {0.42f,0.44f,0.27f}), vest);
        mb.AddBox(Mat4::TRS({0,0.61f,0}, Quat::Identity(), {0.24f,0.08f,0.22f}), collar);
        mb.AddBox(Mat4::TRS({0,0.32f,-0.22f}, Quat::Identity(), {0.32f,0.44f,0.19f}), pack);
        mb.AddBox(Mat4::TRS({0,0.56f,-0.22f}, Quat::Identity(), {0.26f,0.11f,0.12f}), HexColor(0x3a2f23));
        mb.AddBox(Mat4::TRS({0,0.65f,0}, Quat::Identity(), {0.12f,0.09f,0.12f}), skin);
        mb.Upload(torsoM);

        mb.Clear();
        mb.AddBlob({0,0.15f,0}, {0.11f,0.145f,0.115f}, 0, 1, skin, 5, 8);
        mb.AddBlob({0,0.22f,-0.015f}, {0.118f,0.105f,0.122f}, 0.05f, 2, hair, 5, 8);
        mb.AddBox(Mat4::TRS({0,0.14f,0.112f}, Quat::Identity(), {0.03f,0.04f,0.035f}), HexColor(0xb88568));
        mb.AddBox(Mat4::TRS({-0.042f,0.175f,0.104f}, Quat::Identity(), {0.028f,0.018f,0.016f}), eye);
        mb.AddBox(Mat4::TRS({ 0.042f,0.175f,0.104f}, Quat::Identity(), {0.028f,0.018f,0.016f}), eye);
        mb.AddBox(Mat4::TRS({-0.042f,0.205f,0.105f}, Quat::Identity(), {0.042f,0.012f,0.014f}), hair);
        mb.AddBox(Mat4::TRS({ 0.042f,0.205f,0.105f}, Quat::Identity(), {0.042f,0.012f,0.014f}), hair);
        mb.Upload(headM);

        mb.Clear();
        mb.AddBlob({0,0,0}, {0.068f,0.068f,0.068f}, 0, 3, shirt, 4, 6);
        mb.AddCylinder({0,0,0}, {0,-1,0}, 0.27f, 0.068f, 0.056f, 8, shirt);
        mb.AddCylinder({0,-0.25f,0}, {0,-1,0}, 0.05f, 0.048f, 0.045f, 8, skin);
        mb.Upload(upArmM);

        mb.Clear();
        mb.AddCylinder({0,0,0}, {0,-1,0}, 0.21f, 0.047f, 0.036f, 8, skin);
        mb.AddCylinder({0,-0.20f,0}, {0,-1,0}, 0.08f, 0.048f, 0.042f, 8, belt);
        mb.Upload(foreArmM);

        mb.Clear();
        mb.AddBlob({0,-0.04f,0}, {0.04f,0.05f,0.03f}, 0, 4, belt, 3, 5);
        mb.Upload(handM);

        mb.Clear(); mb.AddCylinder({0,0,0}, {0,-1,0}, 0.46f, 0.112f, 0.09f, 8, pants); mb.Upload(thighM);
        mb.Clear();
        mb.AddCylinder({0,0,0}, {0,-1,0}, 0.25f, 0.088f, 0.092f, 8, pants);
        mb.AddCylinder({0,-0.24f,0}, {0,-1,0}, 0.19f, 0.084f, 0.086f, 8, shoe);
        mb.Upload(shinM);

        mb.Clear();
        mb.AddBox(Mat4::TRS({0,-0.035f,0.06f}, Quat::Identity(), {0.11f,0.09f,0.24f}), shoe);
        mb.AddBox(Mat4::TRS({0,-0.075f,0.06f}, Quat::Identity(), {0.116f,0.025f,0.25f}), HexColor(0x0f0e0d));
        mb.Upload(footM);

        mb.Clear(); mb.AddBillboardQuad(0.7f, 0.7f, {1,1,1,1}); mb.Upload(zQuad);
    }

    void DestroyMeshes() {
        hipsM.Destroy(); torsoM.Destroy(); headM.Destroy(); upArmM.Destroy(); foreArmM.Destroy();
        handM.Destroy(); thighM.Destroy(); shinM.Destroy(); footM.Destroy(); zQuad.Destroy(); heldMesh.Destroy();
        for (int i = 0; i < 2; ++i) playerModels[i].Destroy();
    }

    bool LoadPlayerModels(const uint8_t* data, size_t size) {
        if (!data || size < 8 || std::memcmp(data, "PSKN", 4) != 0) return false;
        size_t off = 4;
        auto readBytes = [&](void* dst, size_t len) -> bool {
            if (off + len > size) return false;
            std::memcpy(dst, data + off, len);
            off += len;
            return true;
        };
        uint32_t count = 0;
        if (!readBytes(&count, 4)) return false;
        for (int i = 0; i < 2; ++i) playerModels[i].Destroy();

        for (uint32_t mi = 0; mi < count; ++mi) {
            uint8_t gid = 0, ds = 1, npiv = 13, acut = 1;
            uint16_t tw = 0, th = 0;
            uint32_t nv = 0, ni = 0;
            if (!readBytes(&gid, 1) || !readBytes(&tw, 2) || !readBytes(&th, 2) ||
                !readBytes(&ds, 1) || !readBytes(&npiv, 1) || !readBytes(&acut, 1) ||
                !readBytes(&nv, 4) || !readBytes(&ni, 4)) return false;
            size_t pxBytes = size_t(tw) * size_t(th) * 4;
            if (off + pxBytes > size) return false;

            GLuint tex = 0;
            if (pxBytes > 0) {
                glGenTextures(1, &tex);
                glBindTexture(GL_TEXTURE_2D, tex);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, data + off);
                glGenerateMipmap(GL_TEXTURE_2D);
                off += pxBytes;
            }
            Vec3 pv[PB_COUNT]{}, hL{}, hR{};
            uint8_t nReadPiv = std::min<uint8_t>(npiv, PB_COUNT);
            if (nReadPiv > 0 && !readBytes(pv, size_t(nReadPiv) * sizeof(Vec3))) return false;
            if (npiv > PB_COUNT) off += size_t(npiv - PB_COUNT) * sizeof(Vec3);
            if (!readBytes(&hL, sizeof(Vec3)) || !readBytes(&hR, sizeof(Vec3))) return false;
            if (nReadPiv <= B_COUNT) {
                // Fallback anatomical pivots if an older 13-bone pack is loaded
                for (int sd_i = 0; sd_i < 2; ++sd_i) {
                    float sd = sd_i == 0 ? -1.0f : 1.0f;
                    int bb = sd_i == 0 ? PB_HAND_L : PB_HAND_R;
                    pv[bb + 0]  = {sd * 0.282f, 0.876f, 0.008f};
                    pv[bb + 1]  = {sd * 0.278f, 0.858f, 0.056f};
                    pv[bb + 2]  = {sd * 0.273f, 0.836f, 0.075f};
                    pv[bb + 3]  = {sd * 0.290f, 0.816f, 0.053f};
                    pv[bb + 4]  = {sd * 0.293f, 0.778f, 0.054f};
                    pv[bb + 5]  = {sd * 0.290f, 0.814f, 0.028f};
                    pv[bb + 6]  = {sd * 0.293f, 0.772f, 0.029f};
                    pv[bb + 7]  = {sd * 0.288f, 0.815f, 0.002f};
                    pv[bb + 8]  = {sd * 0.291f, 0.775f, 0.002f};
                    pv[bb + 9]  = {sd * 0.286f, 0.816f,-0.025f};
                    pv[bb + 10] = {sd * 0.287f, 0.788f,-0.025f};
                }
            }

            std::vector<SkinnedVertex> verts(nv);
            std::vector<uint32_t> idx(ni);
            if (nv && !readBytes(verts.data(), size_t(nv) * sizeof(SkinnedVertex))) return false;
            if (ni && !readBytes(idx.data(), size_t(ni) * sizeof(uint32_t))) return false;

            if (gid < 2 && ni > 0) {
                SkinnedPlayerModel& pm = playerModels[gid];
                pm.tex = tex;
                for (int b = 0; b < PB_COUNT; ++b) pm.pivs[b] = pv[b];
                pm.handL = hL;
                pm.handR = hR;
                pm.doubleSided = (ds != 0);
                pm.alphaCut = (acut != 0);
                pm.mesh.Upload(verts.data(), verts.size(), idx.data(), idx.size());

                // Partition base character into 8 modular body slots so armor replaces covered parts seamlessly & 1P hides upper torso/collar cleanly
                std::vector<uint32_t> partIdx[SkinnedPlayerModel::PART_COUNT];
                auto domBone = [&](uint32_t vi) {
                    const SkinnedVertex& v = verts[vi];
                    int bi = 0;
                    for (int k = 1; k < 4; ++k) if (v.w[k] > v.w[bi]) bi = k;
                    return int(v.j[bi]);
                };
                float wristY = (pm.handL.y + pm.pivs[B_FORE_L].y) * 0.5f;
                for (size_t t = 0; t + 2 < idx.size(); t += 3) {
                    uint32_t i0 = idx[t], i1 = idx[t + 1], i2 = idx[t + 2];
                    int b0 = domBone(i0), b1 = domBone(i1), b2 = domBone(i2);
                    int b = (b1 == b2) ? b1 : b0;
                    float cy = (verts[i0].pos.y + verts[i1].pos.y + verts[i2].pos.y) / 3.0f;
                    float cz = (verts[i0].pos.z + verts[i1].pos.z + verts[i2].pos.z) / 3.0f;
                    int slot = SkinnedPlayerModel::PART_TORSO;
                    if (b == B_HEAD) slot = SkinnedPlayerModel::PART_HEAD;
                    else if (b == B_SPINE) slot = SkinnedPlayerModel::PART_TORSO;
                    else if (b == B_ARM_L || b == B_ARM_R) slot = SkinnedPlayerModel::PART_ARMS;
                    else if (b == B_FORE_L || b == B_FORE_R) slot = (cy < wristY) ? SkinnedPlayerModel::PART_HANDS : SkinnedPlayerModel::PART_ARMS;
                    else if (b >= PB_HAND_L) slot = SkinnedPlayerModel::PART_HANDS;
                    else if (b == B_HIPS) slot = SkinnedPlayerModel::PART_HIPS;
                    else if (b == B_LEG_L || b == B_KNEE_L || b == B_LEG_R || b == B_KNEE_R) slot = SkinnedPlayerModel::PART_LEGS;
                    else if (b == B_FOOT_L || b == B_FOOT_R) slot = SkinnedPlayerModel::PART_FEET;
                    partIdx[slot].push_back(i0);
                    partIdx[slot].push_back(i1);
                    partIdx[slot].push_back(i2);
                    if (slot == SkinnedPlayerModel::PART_TORSO && cy < 1.18f && cz > -0.15f) {
                        partIdx[SkinnedPlayerModel::PART_TORSO_LOW].push_back(i0);
                        partIdx[SkinnedPlayerModel::PART_TORSO_LOW].push_back(i1);
                        partIdx[SkinnedPlayerModel::PART_TORSO_LOW].push_back(i2);
                    }
                }
                pm.hasParts = true;
                for (int p = 0; p < SkinnedPlayerModel::PART_COUNT; ++p) {
                    if (!partIdx[p].empty()) pm.parts[p].Upload(verts.data(), verts.size(), partIdx[p].data(), partIdx[p].size());
                }
                pm.valid = true;
            } else if (tex) {
                glDeleteTextures(1, &tex);
            }
        }
        return playerModels[0].valid;
    }

    void RebuildHeld(const std::string& id) {
        if (id == heldId && (id.empty() || heldMesh.vao != 0)) return;
        heldId = id;
        heldHasFlame = false;
        heldMesh.Destroy();
        if (id.empty() || id.rfind("pancing", 0) == 0) return;

        MeshBuilder mb;
        Vec4 wood = HexColor(0x8a5a2c), leather = HexColor(0x6e3a20), gold = HexColor(0xe0b34a);
        if (id == "obor") {
            heldHasFlame = true;
            mb.AddBox(Mat4::TRS({0,-0.01f,0.18f}, Quat::EulerDeg(78,0,0), {0.055f,0.52f,0.055f}), wood);
            mb.AddBox(Mat4::TRS({0,0.04f,0.42f}, Quat::EulerDeg(78,0,0), {0.075f,0.10f,0.075f}), HexColor(0x281c16));
        } else if (id == "kapak") {
            mb.AddCylinder({0,-0.02f,0.08f}, {0,0.1f,1}, 0.68f, 0.026f, 0.022f, 7, wood);
            mb.AddBox(Mat4::TRS({0,-0.09f,0.58f}, Quat::Identity(), {0.032f,0.22f,0.18f}), HexColor(0x9a9aa8));
        } else if (id == "beliung") {
            mb.AddCylinder({0,-0.02f,0.08f}, {0,0.1f,1}, 0.74f, 0.026f, 0.022f, 7, wood);
            mb.AddBox(Mat4::TRS({0,0.04f,0.68f}, Quat::Identity(), {0.36f,0.06f,0.07f}), HexColor(0x9a9aa8));
        } else if (id == "pedang" || id == "pedangB") {
            Vec4 steel = HexColor(id == "pedangB" ? 0xc8d8f0 : 0x9a9aa8);
            mb.AddCylinder({0,-0.02f,-0.05f}, {0,0,1}, 0.18f, 0.024f, 0.024f, 7, leather);
            mb.AddBox(Mat4::TRS({0,0,0.12f}, Quat::Identity(), {0.22f,0.04f,0.04f}), gold);
            mb.AddBox(Mat4::TRS({0,0,0.42f}, Quat::Identity(), {0.025f,0.07f,0.54f}), steel);
        } else if (id == "pedang_api") {
            heldHasFlame = true;
            Vec4 crimson = HexColor(0x98241c), edgeGold = HexColor(0xffb83c);
            mb.AddCylinder({0,-0.02f,-0.08f}, {0,0,1}, 0.24f, 0.028f, 0.026f, 8, HexColor(0x281414));
            mb.AddBox(Mat4::TRS({0,0,-0.10f}, Quat::Identity(), {0.06f,0.06f,0.06f}), gold);
            mb.AddBox(Mat4::TRS({0,0,0.16f}, Quat::Identity(), {0.30f,0.065f,0.055f}), gold);
            mb.AddBox(Mat4::TRS({0,0,0.54f}, Quat::Identity(), {0.032f,0.11f,0.74f}), crimson);
            mb.AddBox(Mat4::TRS({0,0,0.54f}, Quat::Identity(), {0.040f,0.045f,0.68f}), edgeGold);
            mb.AddCylinder({0,0,0.91f}, {0,0,1}, 0.14f, 0.055f, 0.004f, 4, edgeGold);
        } else if (id == "kapak_perang") {
            Vec4 hWood = HexColor(0x5a341a), bladeS = HexColor(0xb8c4d4), glowG = HexColor(0x4be090);
            mb.AddCylinder({0,-0.02f,-0.14f}, {0,0,1}, 1.04f, 0.030f, 0.026f, 8, hWood);
            mb.AddBox(Mat4::TRS({0,-0.02f,0.74f}, Quat::Identity(), {0.07f,0.08f,0.16f}), gold);
            mb.AddBox(Mat4::TRS({0,-0.15f,0.75f}, Quat::EulerDeg(10,0,0), {0.036f,0.28f,0.24f}), bladeS);
            mb.AddBox(Mat4::TRS({0, 0.11f,0.75f}, Quat::EulerDeg(-10,0,0), {0.036f,0.24f,0.20f}), HexColor(0x909aa8));
            mb.AddBlob({0,-0.02f,0.75f}, {0.048f,0.048f,0.048f}, 0, 1, glowG, 4, 6);
        } else if (id == "tombak") {
            mb.AddCylinder({0,-0.02f,-0.25f}, {0,0,1}, 1.18f, 0.022f, 0.020f, 7, wood);
            mb.AddCylinder({0,-0.02f,0.92f}, {0,0,1}, 0.24f, 0.045f, 0.004f, 4, HexColor(0xb8c0cc));
            mb.AddBox(Mat4::TRS({0,-0.02f,0.88f}, Quat::Identity(), {0.055f,0.055f,0.04f}), gold);
        } else if (id == "tombak_petir") {
            Vec4 darkShaft = HexColor(0x3a2a4c), boltBlue = HexColor(0x78dcff);
            mb.AddCylinder({0,-0.02f,-0.32f}, {0,0,1}, 1.38f, 0.024f, 0.022f, 8, darkShaft);
            mb.AddBox(Mat4::TRS({0,-0.02f,1.02f}, Quat::Identity(), {0.20f,0.055f,0.055f}), gold);
            mb.AddCylinder({0,-0.02f,1.04f}, {0,0,1}, 0.34f, 0.045f, 0.004f, 4, boltBlue);
            mb.AddCylinder({-0.10f,-0.02f,1.02f}, {0,0,1}, 0.22f, 0.024f, 0.003f, 4, HexColor(0xbceeff));
            mb.AddCylinder({ 0.10f,-0.02f,1.02f}, {0,0,1}, 0.22f, 0.024f, 0.003f, 4, HexColor(0xbceeff));
        } else if (id == "crossbow") {
            Vec4 darkW = HexColor(0x5c381c), steel = HexColor(0x4a6884), crystal = HexColor(0x68eaff);
            mb.AddBox(Mat4::TRS({0,-0.01f,0.12f}, Quat::Identity(), {0.065f,0.075f,0.44f}), darkW);
            mb.AddBox(Mat4::TRS({0,0.028f,0.16f}, Quat::Identity(), {0.048f,0.028f,0.34f}), gold);
            mb.AddBox(Mat4::TRS({ 0.15f,0.02f,0.28f}, Quat::EulerDeg(0,-22,0), {0.26f,0.028f,0.045f}), steel);
            mb.AddBox(Mat4::TRS({-0.15f,0.02f,0.28f}, Quat::EulerDeg(0, 22,0), {0.26f,0.028f,0.045f}), steel);
            mb.AddBox(Mat4::TRS({0,0.045f,0.24f}, Quat::Identity(), {0.024f,0.024f,0.28f}), crystal);
        } else if (id == "busur") {
            mb.AddBox(Mat4::TRS({0, 0.0f, 0.015f}, Quat::Identity(), {0.040f, 0.14f, 0.044f}), leather);
            for (int k = -4; k <= 4; ++k) {
                float u = float(k) / 4.0f;
                float zOff = 0.03f - (u * u) * 0.15f;
                mb.AddBox(Mat4::TRS({0, u * 0.42f, zOff}, Quat::EulerDeg(u * 24.0f, 0, 0), {0.030f, 0.12f, 0.038f}), wood);
            }
            mb.AddBox(Mat4::TRS({0,  0.43f, -0.12f}, Quat::Identity(), {0.036f, 0.04f, 0.046f}), gold);
            mb.AddBox(Mat4::TRS({0, -0.43f, -0.12f}, Quat::Identity(), {0.036f, 0.04f, 0.046f}), gold);
        } else if (id == "anak_panah") {
            mb.AddCylinder({0,0,-0.10f}, {0,0,1}, 0.56f, 0.014f, 0.014f, 6, wood);
            mb.AddCylinder({0,0,0.45f}, {0,0,1}, 0.12f, 0.032f, 0.004f, 4, HexColor(0xb8c2d0));
            mb.AddBox(Mat4::TRS({0,0,-0.08f}, Quat::Identity(), {0.07f,0.012f,0.12f}), HexColor(0xeee8d8));
        } else if (id == "teropong") {
            mb.AddCylinder({0,0,0.02f}, {0,0,1}, 0.24f, 0.036f, 0.042f, 10, HexColor(0x9c5a2c));
            mb.AddCylinder({0,0,0.24f}, {0,0,1}, 0.18f, 0.045f, 0.052f, 10, HexColor(0xc88836));
            mb.AddCylinder({0,0,0.41f}, {0,0,1}, 0.04f, 0.056f, 0.056f, 10, gold);
            mb.AddCylinder({0,0,0.44f}, {0,0,1}, 0.015f, 0.044f, 0.044f, 10, HexColor(0x52d8f0));
        } else if (id == "peta") {
            mb.AddBox(Mat4::TRS({0,0.01f,0.12f}, Quat::EulerDeg(25,0,0), {0.26f,0.02f,0.22f}), HexColor(0xdcc696));
            mb.AddCylinder({-0.14f,0.02f,0.12f}, {0,0,1}, 0.22f, 0.020f, 0.020f, 7, wood);
            mb.AddCylinder({ 0.14f,0.02f,0.12f}, {0,0,1}, 0.22f, 0.020f, 0.020f, 7, wood);
        } else if (id == "kompas") {
            mb.AddCylinder({0,0,0.08f}, {0,1,0}, 0.035f, 0.095f, 0.095f, 12, gold);
            mb.AddCylinder({0,0.02f,0.08f}, {0,1,0}, 0.025f, 0.078f, 0.078f, 12, HexColor(0xf4eee0));
            mb.AddBox(Mat4::TRS({0,0.04f,0.10f}, Quat::Identity(), {0.016f,0.01f,0.07f}), HexColor(0xd8322a));
        } else if (id == "lentera") {
            heldHasFlame = true;
            mb.AddBox(Mat4::TRS({0,-0.04f,0.10f}, Quat::Identity(), {0.14f,0.04f,0.14f}), HexColor(0x2d2d34));
            mb.AddBox(Mat4::TRS({0,0.06f,0.10f}, Quat::Identity(), {0.10f,0.16f,0.10f}), HexColor(0xffbe46));
            mb.AddBox(Mat4::TRS({0,0.16f,0.10f}, Quat::Identity(), {0.15f,0.035f,0.15f}), gold);
        } else if (id == "tali") {
            mb.AddTorusRing(Mat4::TRS({0, -0.02f, 0.08f}, Quat::EulerDeg(82, 0, 0), {1,1,1}), 0.075f, 0.020f, 12, 6, HexColor(0xc89e5a));
            mb.AddTorusRing(Mat4::TRS({0.01f, -0.03f, 0.09f}, Quat::EulerDeg(68, 18, 0), {1,1,1}), 0.068f, 0.018f, 12, 6, HexColor(0xdcb472));
        } else if (id == "kargo_kapal") {
            mb.AddBox(Mat4::TRS({0, -0.02f, 0.12f}, Quat::Identity(), {0.22f, 0.05f, 0.26f}), wood);
            for (int sd : {-1, 1}) mb.AddBox(Mat4::TRS({sd * 0.10f, 0.03f, 0.12f}, Quat::Identity(), {0.02f, 0.08f, 0.26f}), HexColor(0xd4a45e));
            mb.AddBox(Mat4::TRS({0, 0.03f, 0.00f}, Quat::Identity(), {0.22f, 0.08f, 0.02f}), HexColor(0xd4a45e));
        } else if (id == "kapal_camp") {
            mb.AddBox(Mat4::TRS({0, -0.02f, 0.12f}, Quat::Identity(), {0.24f, 0.06f, 0.32f}), HexColor(0x1b344c));
            mb.AddBox(Mat4::TRS({-0.06f, 0.05f, 0.04f}, Quat::Identity(), {0.09f, 0.08f, 0.12f}), HexColor(0x4a5238));
            mb.AddBox(Mat4::TRS({0.06f, 0.04f, 0.16f}, Quat::Identity(), {0.07f, 0.06f, 0.07f}), HexColor(0xff6b22));
        } else if (id == "gelas" || id == "gelasA") {
            mb.AddCylinder({0,-0.05f,0.06f}, {0,1,0}, 0.10f, 0.044f, 0.048f, 10, HexColor(id == "gelas" ? 0xf4f3ef : 0xbfe3f5));
            if (id == "gelasA") mb.AddCylinder({0,-0.03f,0.06f}, {0,1,0}, 0.07f, 0.04f, 0.043f, 10, HexColor(0x4aa3f0));
        } else {
            uint32_t hex = 0xaaaaaa;
            if (id == "kayu") hex = 0xa9713a; else if (id == "batu") hex = 0x8d8b99;
            else if (id == "besi") hex = 0xb5602a; else if (id == "serat") hex = 0x8fb43a;
            else if (id == "beri") hex = 0x34508f; else if (id == "kaktus") hex = 0x4aaa5a;
            else if (id == "tenda") hex = 0xd65a4a; else if (id == "api") hex = 0x6b4423;
            else if (id == "perahu") hex = 0x9a6a3a; else if (id == "meja_kerja") hex = 0xa6743d;
            else if (id == "helm_besi" || id == "baju_besi" || id == "celana_besi" || id == "sepatu_besi") hex = 0xc8ccd6;
            else if (id == "dagingM") hex = 0xc94242; else if (id == "daging") hex = 0x8b4620;
            else if (id == "wol") hex = 0xf2efe9; else if (id == "kulit") hex = 0x8a522c;
            else if (id == "busuk") hex = 0x4b6a38;
            mb.AddBlob({0,-0.02f,0.06f}, {0.08f,0.07f,0.11f}, 0.1f, 7, HexColor(hex), 3, 5);
        }
        mb.Upload(heldMesh);
    }

    void TriggerAction(bool swing, bool pickup) { swingT = swing ? 0.50f : 0.45f; actionSwing = swing; actionPickup = pickup; restartAction = true; }
    void TriggerHit() { hitT = 0.34f; restartAction = true; }
    void TriggerJump() { jumpT = 0.32f; restartClip = true; }
    void TriggerSit(bool sitting) { if (sitting) { sitEnterT = 0.45f; sitExitT = 0; } else { sitExitT = 0.38f; sitEnterT = 0; } restartClip = true; }
    void TriggerBowRelease() { bowReleaseT = 0.30f; }
    void TriggerSkillAnim(SkillAnim sa, float dur) { skillAnim = sa; skillAnimT = 0.0f; skillAnimDur = std::max(0.15f, dur); restartClip = true; }
    void ResetAnim() {
        swingT = hitT = jumpT = sitEnterT = sitExitT = ld = bowAimBlend = bowPullSmooth = bowReleaseT = skillAnimT = 0;
        upperBlend = smoothVel = heldCarryBlend = leanRoll = 0;
        prevGait = 0;
        skillAnim = SkillAnim::None; wasAir = false; restartClip = false; restartAction = false;
        fingerInit = false;
        for (int b = 0; b < kFingerRotCount; ++b) fingerRot[b] = Quat::Identity();
        anim.Reset(); upperAnim.Reset();
    }

    void UpdateAnimation(PlayerState& s, const World& world, float dt, float now, bool busy,
                         float boatWheelAngle, bool rodOverride, bool rodTwoHand, bool rodLegs, bool rodSpinePose,
                         const Quat& olSpine, const Quat& olArmR, const Quat& olForeR,
                         const Quat& olArmL, const Quat& olForeL, float olKneeDeg,
                         bool firstPerson = false, float camPitch = 0.0f,
                         bool spyglass = false, float bowCharge = 0.0f) {
        if (swingT > 0) swingT = std::max(0.0f, swingT - dt);
        if (hitT > 0) hitT = std::max(0.0f, hitT - dt);
        if (jumpT > 0) jumpT = std::max(0.0f, jumpT - dt);
        if (sitEnterT > 0) sitEnterT = std::max(0.0f, sitEnterT - dt);
        if (sitExitT > 0) sitExitT = std::max(0.0f, sitExitT - dt);
        if (bowReleaseT > 0) bowReleaseT = std::max(0.0f, bowReleaseT - dt);
        if (skillAnim != SkillAnim::None) {
            skillAnimT += dt;
            if (skillAnimT >= skillAnimDur) { skillAnim = SkillAnim::None; skillAnimT = 0.0f; }
        }

        if (!s.sw && s.boatIdx < 0 && s.mountIdx < 0) {
            if (wasAir && !s.air) ld = 0.24f;
            wasAir = s.air;
            if (ld > 0) ld = std::max(0.0f, ld - dt);
        } else wasAir = false;

        // Actual world ground velocity drives locomotion clip selection & stride playback speed (no ice-skating!)
        float rawVel = 0.0f;
        if (s.sl > 0.0f) rawVel = s.slsp * 3.2f;
        else if (s.sit || s.boatIdx >= 0 || s.mountIdx >= 0) rawVel = 0.0f;
        else if (busy) rawVel = (s.mv > 0.05f) ? (s.mv * 3.4f) : 0.0f;
        else rawVel = std::hypot(s.vx, s.vz);

        float velRate = (rawVel > smoothVel) ? 16.0f : 12.0f;
        smoothVel += (rawVel - smoothVel) * std::min(1.0f, dt * velRate);
        if (smoothVel < 0.04f && rawVel < 0.04f) smoothVel = 0.0f;
        walkPhase += dt * smoothVel * 1.92f;

        float angVel = (!s.sit && s.boatIdx < 0 && s.mountIdx < 0 && dt > 0.0005f)
            ? Clamp(WrapAngle(s.ry - prevRy) / dt, -7.5f, 7.5f) : 0.0f;
        prevRy = s.ry;
        leanRoll += (angVel * 1.35f - leanRoll) * std::min(1.0f, dt * 9.0f);

        std::string target = "Idle_Loop";
        float speed = 1.0f, fade = 0.16f;
        float sp = s.sl > 0.0f ? s.slsp : (busy ? (s.sit ? 0.0f : s.mv) : Clamp01(smoothVel / 5.4f));
        bool isTool = heldId == "kapak" || heldId == "beliung" || heldId == "pedang" || heldId == "pedangB" ||
                      heldId == "tombak" || heldId == "pedang_api" || heldId == "kapak_perang" || heldId == "tombak_petir";
        bool hasHeld = !heldId.empty() && heldId.rfind("pancing", 0) != 0;

        if (s.hp <= 0.0f) { prevGait = 0; target = "Death01"; speed = 1.0f; fade = 0.14f; }
        else if (s.sl > 0.0f || s.sit) { prevGait = 0; target = sitEnterT > 0 ? "Sitting_Enter" : "Sitting_Idle_Loop"; speed = sitEnterT > 0 ? 2.2f : 0.9f; fade = 0.16f; }
        else if (s.mountIdx >= 0) { prevGait = 0; target = "Sitting_Idle_Loop"; speed = 0.9f + Clamp01(s.mv) * 1.0f; fade = 0.15f; }
        else if (sitExitT > 0.0f && smoothVel < 0.45f && s.boatIdx < 0) { prevGait = 0; target = "Sitting_Exit"; speed = 2.2f; fade = 0.12f; }
        else if (s.boatIdx >= 0) { prevGait = 0; target = "Sitting_Idle_Loop"; speed = 0.85f; fade = 0.16f; }
        else if (s.sw) {
            prevGait = 0;
            bool swMove = (smoothVel > 0.32f || s.mv > 0.15f || s.diving);
            target = swMove ? "Swim_Fwd_Loop" : "Swim_Idle_Loop";
            speed = swMove ? Clamp(std::max(smoothVel, s.mv * 2.5f) / 2.20f, 0.78f, 1.50f) : 1.0f;
            fade = 0.18f;
        }
        else if (skillAnim != SkillAnim::None) {
            prevGait = 0;
            float su = Clamp01(skillAnimT / std::max(0.05f, skillAnimDur));
            if (skillAnim == SkillAnim::HydroE) { target = "Swim_Fwd_Loop"; speed = 2.4f; fade = 0.08f; }
            else if (skillAnim == SkillAnim::ElectroQ) {
                target = (su < 0.72f) ? "Jump_Loop" : "Jump_Land";
                speed = (su < 0.72f) ? 1.5f : 2.1f;
                fade = 0.07f;
            } else if (skillAnim == SkillAnim::PyroQ || skillAnim == SkillAnim::GeoQ) {
                target = (su < 0.42f) ? "Interact" : "Sword_Regular_C";
                speed = (su < 0.42f) ? 1.4f : 1.75f;
                fade = 0.08f;
            } else if (skillAnim == SkillAnim::CryoE || skillAnim == SkillAnim::CryoQ) {
                target = (skillAnim == SkillAnim::CryoE && su < 0.45f) ? "Jump_Start" : "Sword_Idle";
                speed = 1.6f; fade = 0.07f;
            } else if (skillAnim == SkillAnim::GeoE) {
                target = "TreeChopping_Loop"; speed = 1.75f; fade = 0.07f;
            } else if (skillAnim == SkillAnim::AnemoE || skillAnim == SkillAnim::AnemoQ) {
                target = (su < 0.35f) ? "Punch_Cross" : "Melee_Hook";
                speed = 1.65f; fade = 0.07f;
            } else if (skillAnim == SkillAnim::ElectroE) {
                target = (su < 0.35f) ? "Sprint_Loop" : "Sword_Regular_B";
                speed = 2.0f; fade = 0.06f;
            } else {
                target = "Sword_Attack"; speed = 1.75f; fade = 0.06f;
            }
        }
        else if (s.air) { prevGait = 0; target = jumpT > 0 ? "Jump_Start" : "Jump_Loop"; speed = jumpT > 0 ? 2.15f : 1.0f; fade = jumpT > 0 ? 0.08f : 0.14f; }
        else if (ld > 0.0f && smoothVel < 0.55f) { prevGait = 0; target = "Jump_Land"; speed = 2.2f; fade = 0.09f; }
        else if (s.sneakA > 0.35f) {
            bool crouchMove = (prevGait > 0) ? (smoothVel > 0.22f) : (smoothVel > 0.34f);
            prevGait = crouchMove ? 1 : 0;
            target = crouchMove ? "Crouch_Fwd_Loop" : "Crouch_Idle_Loop";
            speed = crouchMove ? Clamp(smoothVel / 1.68f, 0.65f, 1.75f) : 1.0f;
            fade = 0.15f;
        }
        else {
            bool moveOn = (prevGait > 0) ? (smoothVel > 0.22f) : (smoothVel > 0.34f);
            if (!moveOn) {
                prevGait = 0;
                if (isTool) target = "Sword_Idle";
                else if (hasHeld) target = "Idle_Torch_Loop";
                else target = "Idle_Loop";
                fade = 0.18f;
            } else {
                if (s.runNow && (prevGait == 3 ? smoothVel > 4.60f : smoothVel > 5.45f)) prevGait = 3;
                else if (prevGait >= 2 ? smoothVel > 2.10f : smoothVel > 2.65f) prevGait = 2;
                else prevGait = 1;

                if (prevGait == 3) {
                    target = "Sprint_Loop";
                    speed = Clamp(smoothVel / 5.45f, 1.02f, 1.62f);
                    fade = 0.13f;
                } else if (prevGait == 2) {
                    target = "Jog_Fwd_Loop";
                    speed = Clamp(smoothVel / 3.45f, 0.78f, 1.62f);
                    fade = 0.14f;
                } else {
                    target = "Walk_Loop";
                    speed = Clamp(smoothVel / 2.00f, 0.55f, 1.48f);
                    fade = 0.16f;
                }
            }
        }

        if (hasAnim) {
            anim.CrossFadeSynced(bank, target, fade, speed, restartClip);
            restartClip = false;
            curPose = anim.Evaluate(bank, dt);
        }

        // Upper-body combat / harvest / hit-reaction layering (keeps legs moving naturally at full speed while attacking!)
        bool allowUpperAct = (s.hp > 0.0f && s.sl <= 0.0f && !s.sit && s.boatIdx < 0 && skillAnim == SkillAnim::None && !rodOverride && bowAimBlend < 0.08f && !spyglass);
        bool hasUpperAct = allowUpperAct && (hitT > 0.0f || swingT > 0.0f || s.at > 0.0f);
        if (hasAnim && hasUpperAct) {
            std::string uClip = "Punch_Jab";
            float uSpd = 1.80f;
            if (hitT > 0.0f) { uClip = "Hit_Chest"; uSpd = 1.20f; }
            else if (actionPickup) { uClip = "Consume"; uSpd = 2.05f; }
            else if (heldId == "kapak" || heldId == "beliung" || heldId == "kapak_perang") { uClip = "TreeChopping_Loop"; uSpd = heldId == "kapak_perang" ? 1.75f : 1.95f; }
            else if (actionSwing || isTool) {
                static const char* kSw[3] = {"Sword_Regular_A", "Sword_Attack", "Sword_Regular_B"};
                static const float kSwSpd[3] = {1.05f, 2.55f, 1.15f};
                int si = s.pn % 3;
                uClip = kSw[si]; uSpd = kSwSpd[si];
            } else {
                static const char* kPn[2] = {"Punch_Jab", "Punch_Cross"};
                static const float kPnSpd[2] = {1.80f, 2.10f};
                int pi = s.pn & 1;
                uClip = kPn[pi]; uSpd = kPnSpd[pi];
            }
            upperAnim.CrossFade(uClip, 0.06f, uSpd, restartAction);
            restartAction = false;
            upperBlend += (1.0f - upperBlend) * std::min(1.0f, dt * 22.0f);
        } else {
            restartAction = false;
            upperBlend = std::max(0.0f, upperBlend - dt * 8.5f);
        }
        if (hasAnim && upperBlend > 0.005f) {
            AnimPose uPose = upperAnim.Evaluate(bank, dt);
            float uw = Smooth(Clamp01(upperBlend));
            float spineW = uw * (smoothVel > 0.35f ? 0.76f : 0.90f);
            float headW  = uw * 0.55f;
            curPose.rot[B_SPINE]  = Quat::Slerp(curPose.rot[B_SPINE],  uPose.rot[B_SPINE],  spineW);
            curPose.rot[B_HEAD]   = Quat::Slerp(curPose.rot[B_HEAD],   uPose.rot[B_HEAD],   headW);
            curPose.rot[B_ARM_L]  = Quat::Slerp(curPose.rot[B_ARM_L],  uPose.rot[B_ARM_L],  uw);
            curPose.rot[B_FORE_L] = Quat::Slerp(curPose.rot[B_FORE_L], uPose.rot[B_FORE_L], uw);
            curPose.rot[B_ARM_R]  = Quat::Slerp(curPose.rot[B_ARM_R],  uPose.rot[B_ARM_R],  uw);
            curPose.rot[B_FORE_R] = Quat::Slerp(curPose.rot[B_FORE_R], uPose.rot[B_FORE_R], uw);
        }

        // Subtle organic landing cushion, wading knee lift, turn banking & held-item swing polish
        if (!s.sw && s.boatIdx < 0 && s.mountIdx < 0) {
            if (ld > 0.0f && smoothVel >= 0.55f) {
                float lq = std::sin(Clamp01(ld / 0.24f) * kPi);
                curPose.hipsPos.y -= 0.07f * lq;
                curPose.rot[B_SPINE]  = curPose.rot[B_SPINE]  * Quat::EulerDeg(8.0f * lq, 0, 0);
                curPose.rot[B_LEG_L]  = curPose.rot[B_LEG_L]  * Quat::EulerDeg(-10.0f * lq, 0, 0);
                curPose.rot[B_LEG_R]  = curPose.rot[B_LEG_R]  * Quat::EulerDeg(-10.0f * lq, 0, 0);
                curPose.rot[B_KNEE_L] = curPose.rot[B_KNEE_L] * Quat::EulerDeg(16.0f * lq, 0, 0);
                curPose.rot[B_KNEE_R] = curPose.rot[B_KNEE_R] * Quat::EulerDeg(16.0f * lq, 0, 0);
            }
            if (s.wd > 0.05f && smoothVel > 0.35f) {
                float wl = s.wd * Clamp01(smoothVel / 3.8f);
                curPose.rot[B_KNEE_L] = curPose.rot[B_KNEE_L] * Quat::EulerDeg(20.0f * wl * std::max(0.0f,  std::sin(walkPhase)), 0, 0);
                curPose.rot[B_KNEE_R] = curPose.rot[B_KNEE_R] * Quat::EulerDeg(20.0f * wl * std::max(0.0f, -std::sin(walkPhase)), 0, 0);
            }
            if (!s.sit && s.sl <= 0.0f && !firstPerson) {
                float fwdLean = Clamp(smoothVel / 8.5f, 0.0f, 1.0f) * 6.0f;
                curPose.rot[B_SPINE] = curPose.rot[B_SPINE] * Quat::EulerDeg(fwdLean, 0.0f, -leanRoll);
            }
        }

        // Smooth right-arm tool/torch carry while moving (lets Sword_Idle/Idle_Torch_Loop breathe when still, zero snap after swing!)
        float targetCarry = (hasHeld && heldId != "busur" && !s.sw && s.boatIdx < 0 && s.mountIdx < 0 && !s.sit && s.sl <= 0.0f &&
                             swingT <= 0.0f && s.at <= 0.0f && upperBlend < 0.15f && !rodOverride && skillAnim == SkillAnim::None &&
                             smoothVel > 0.35f) ? 1.0f : 0.0f;
        heldCarryBlend += (targetCarry - heldCarryBlend) * std::min(1.0f, dt * 10.0f);

        float br = std::sin(now * 1.8f);
        if (heldId == "busur" && !s.sw && s.boatIdx < 0 && s.mountIdx < 0 && !s.sit && s.sl <= 0.0f && bowCharge <= 0.001f && bowReleaseT <= 0.001f && !rodOverride && upperBlend < 0.15f) {
            float mv01 = Clamp01(smoothVel / 5.4f);
            float bob = std::sin(walkPhase) * mv01;
            curPose.rot[B_ARM_L]  = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(-22.0f + bob * 10.0f + br * 1.5f, 8.0f, 8.0f), 0.70f);
            curPose.rot[B_FORE_L] = Quat::Slerp(curPose.rot[B_FORE_L], Quat::EulerDeg(-46.0f + bob * 5.0f, 0, 0), 0.70f);
        } else if (heldCarryBlend > 0.01f && hasHeld && heldId != "busur") {
            float mv01 = Clamp01(smoothVel / 5.4f);
            float bob = std::sin(walkPhase) * mv01;
            float armX = isTool ? (-22.0f + bob * 14.0f + br * 1.5f) : (-36.0f + bob * 10.0f + br * 1.5f);
            float foreX = isTool ? (-54.0f + bob * 7.0f) : (-62.0f + bob * 5.0f);
            float cw = Smooth(heldCarryBlend) * Lerp(0.35f, 0.72f, mv01);
            curPose.rot[B_ARM_R]  = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(armX, 8.0f, -8.0f), cw);
            curPose.rot[B_FORE_R] = Quat::Slerp(curPose.rot[B_FORE_R], Quat::EulerDeg(foreX, 0, 0), cw);
        }

        // Boat Captain Helm Posture (seated cleanly in Captain's chair, leaning slightly forward & looking into turn)
        if (s.boatIdx >= 0) {
            float sr = Clamp(boatWheelAngle / 2.4f, -1.0f, 1.0f);
            float breath = std::sin(now * 2.1f) * 1.1f;
            curPose.rot[B_SPINE] = curPose.rot[B_SPINE] * Quat::EulerDeg(10.0f + breath, sr * 5.0f, -sr * 4.0f);
            curPose.rot[B_HEAD]  = curPose.rot[B_HEAD]  * Quat::EulerDeg(-6.0f, sr * 14.0f, -sr * 3.0f);
        }

        // Horse riding astride pose (hands holding reins, legs hugging custom horse saddle cleanly)
        if (s.mountIdx >= 0) {
            float gallBob = std::sin(now * (4.0f + sp * 6.0f)) * (0.015f + 0.032f * sp);
            float armPump = std::sin(now * (4.0f + sp * 6.0f)) * 4.5f * sp;
            curPose.hipsPos = {0, 1.26f + gallBob, -0.02f};
            curPose.rot[B_HIPS]   = Quat::EulerDeg(6.0f, 0, 0);
            curPose.rot[B_SPINE]  = Quat::EulerDeg(8.0f + sp * 12.0f, 0, 0);
            curPose.rot[B_HEAD]   = Quat::EulerDeg(-8.0f - sp * 4.0f, 0, 0);
            curPose.rot[B_LEG_L]  = Quat::EulerDeg(-50.0f, -10.0f, -32.0f);
            curPose.rot[B_LEG_R]  = Quat::EulerDeg(-50.0f,  10.0f,  32.0f);
            curPose.rot[B_KNEE_L] = Quat::EulerDeg(62.0f, 0, 0);
            curPose.rot[B_KNEE_R] = Quat::EulerDeg(62.0f, 0, 0);
            curPose.rot[B_FOOT_L] = Quat::EulerDeg(-12.0f, 0, 0);
            curPose.rot[B_FOOT_R] = Quat::EulerDeg(-12.0f, 0, 0);
            if (swingT <= 0.0f) {
                curPose.rot[B_ARM_L]  = Quat::EulerDeg(-48.0f + armPump, -6.0f, -8.0f);
                curPose.rot[B_FORE_L] = Quat::EulerDeg(-42.0f, 0, 0);
                if (!hasHeld) {
                    curPose.rot[B_ARM_R]  = Quat::EulerDeg(-48.0f + armPump, 6.0f, 8.0f);
                    curPose.rot[B_FORE_R] = Quat::EulerDeg(-42.0f, 0, 0);
                }
            }
        }

        // Tent sleeping lie & stretch blend
        if (s.sl > 0.0f && s.lieA > 0.001f) {
            float ly = Smooth(Clamp01(s.lieA)), st = Smooth(Clamp01(s.str));
            curPose.hipsPos = Lerp(curPose.hipsPos, {0, 0.18f, 0}, ly);
            curPose.rot[B_SPINE] = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(st > 0.01f ? -8.0f : -86.0f, 0, 0), ly);
            curPose.rot[B_HEAD]  = Quat::Slerp(curPose.rot[B_HEAD],  Quat::EulerDeg(st > 0.01f ? -17.0f : 6.0f, 0, 0), ly);
            curPose.rot[B_LEG_L] = Quat::Slerp(curPose.rot[B_LEG_L], Quat::EulerDeg(-86.0f, 0, 1.8f), ly);
            curPose.rot[B_LEG_R] = Quat::Slerp(curPose.rot[B_LEG_R], Quat::EulerDeg(-89.0f, 0, -1.8f), ly);
            curPose.rot[B_KNEE_L]= Quat::Slerp(curPose.rot[B_KNEE_L],Quat::EulerDeg(3.0f, 0, 0), ly);
            curPose.rot[B_KNEE_R]= Quat::Slerp(curPose.rot[B_KNEE_R],Quat::EulerDeg(5.0f, 0, 0), ly);
            float ax = Lerp(3.0f, -172.0f, st), ex = Lerp(-20.0f, -7.0f, st);
            curPose.rot[B_ARM_L] = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(ax, 0, 4.0f), ly);
            curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(ax, 0, -4.0f), ly);
            curPose.rot[B_FORE_L]= Quat::Slerp(curPose.rot[B_FORE_L],Quat::EulerDeg(ex, 0, 0), ly);
            curPose.rot[B_FORE_R]= Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(ex, 0, 0), ly);
        }

        // Spyglass & Fluid Left-Hold + Right-Hand Draw Archer Pose
        float tgtAim = (bowCharge > 0.001f && (heldId == "busur" || heldId == "crossbow") && s.sl <= 0.0f && s.hp > 0.0f && s.boatIdx < 0) ? 1.0f : 0.0f;
        bowAimBlend += (tgtAim - bowAimBlend) * std::min(1.0f, dt * 11.0f);
        float tgtPull = (tgtAim > 0.5f) ? Smooth(Clamp01(bowCharge)) : 0.0f;
        bowPullSmooth += (tgtPull - bowPullSmooth) * std::min(1.0f, dt * 15.0f);

        if (spyglass && s.sl <= 0.0f && s.hp > 0.0f) {
            curPose.rot[B_ARM_R]  = Quat::EulerDeg(-98.0f + Clamp(camPitch * kRad2Deg * 0.55f, -24.0f, 24.0f), 14.0f, 16.0f);
            curPose.rot[B_FORE_R] = Quat::EulerDeg(-92.0f, -10.0f, 0);
        } else if ((bowAimBlend > 0.005f || bowReleaseT > 0.001f) && heldId == "crossbow" && s.sl <= 0.0f && s.hp > 0.0f && s.boatIdx < 0) {
            float rec = (bowReleaseT > 0.0f) ? std::sin(Clamp01(bowReleaseT / 0.30f) * kPi) : 0.0f;
            float b = Clamp01(std::max(bowAimBlend, (bowReleaseT > 0.0f) ? 0.85f * Clamp01(bowReleaseT / 0.30f) : 0.0f));
            float pt = Clamp(camPitch * kRad2Deg * 0.72f, -36.0f, 36.0f);
            curPose.rot[B_SPINE]  = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(2.0f, -12.0f, 0), b * 0.8f);
            curPose.rot[B_HEAD]   = Quat::Slerp(curPose.rot[B_HEAD],  Quat::EulerDeg(-2.0f + pt * 0.5f, 14.0f, 0), b);
            curPose.rot[B_ARM_R]  = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(-88.0f + pt - rec * 9.0f, 6.0f, 0), b);
            curPose.rot[B_FORE_R] = Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(-10.0f + rec * 14.0f, 0, 0), b);
            curPose.rot[B_ARM_L]  = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(-66.0f + pt, 38.0f, 4.0f), b);
            curPose.rot[B_FORE_L] = Quat::Slerp(curPose.rot[B_FORE_L],Quat::EulerDeg(-42.0f, 0, 0), b);
        } else if ((bowAimBlend > 0.005f || bowReleaseT > 0.001f) && heldId == "busur" && s.sl <= 0.0f && s.hp > 0.0f && s.boatIdx < 0) {
            float rec = (bowReleaseT > 0.0f) ? std::sin(Clamp01(bowReleaseT / 0.30f) * kPi) : 0.0f;
            float b = Clamp01(std::max(bowAimBlend, (bowReleaseT > 0.0f) ? 0.85f * Clamp01(bowReleaseT / 0.30f) : 0.0f));
            float p = bowPullSmooth;
            float breath = std::sin(now * 2.4f) * 1.4f;
            float quiver = (p > 0.85f) ? std::sin(now * 28.0f) * 0.85f : 0.0f;
            float pt = Clamp(camPitch * kRad2Deg * 0.65f, -34.0f, 34.0f);

            curPose.rot[B_HIPS]   = Quat::Slerp(curPose.rot[B_HIPS],  Quat::EulerDeg(0, -10.0f, 0), b * 0.65f);
            curPose.rot[B_SPINE]  = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(4.0f + breath * 0.25f, -32.0f, 0), b);
            curPose.rot[B_HEAD]   = Quat::Slerp(curPose.rot[B_HEAD],  Quat::EulerDeg(-4.0f + pt * 0.55f, 40.0f, -3.0f), b);
            curPose.rot[B_ARM_L]  = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(-90.0f + pt + breath * 0.35f + quiver * 0.3f - rec * 6.0f, 54.0f, 6.0f), b);
            curPose.rot[B_FORE_L] = Quat::Slerp(curPose.rot[B_FORE_L],Quat::EulerDeg(-6.0f + rec * 5.0f, 0, 0), b);

            Quat armR0  = Quat::EulerDeg(-84.0f + pt, -6.0f, 12.0f);
            Quat foreR0 = Quat::EulerDeg(-44.0f, -12.0f, -6.0f);
            Quat armR1  = Quat::EulerDeg(-90.0f + pt * 0.8f + breath * 0.4f - rec * 10.0f, 108.0f + rec * 14.0f, 8.0f);
            Quat foreR1 = Quat::EulerDeg(-134.0f + quiver + rec * 28.0f, -15.0f, -15.0f);
            curPose.rot[B_ARM_R]  = Quat::Slerp(curPose.rot[B_ARM_R],  Quat::Slerp(armR0, armR1, p), b);
            curPose.rot[B_FORE_R] = Quat::Slerp(curPose.rot[B_FORE_R], Quat::Slerp(foreR0, foreR1, p), b);
        }

        // Fishing rod / Leap / Show bone overlay
        if (rodOverride) {
            if (rodSpinePose) curPose.rot[B_SPINE] = curPose.rot[B_SPINE] * olSpine;
            curPose.rot[B_ARM_R] = olArmR;
            curPose.rot[B_FORE_R] = olForeR;
            if (rodTwoHand) { curPose.rot[B_ARM_L] = olArmL; curPose.rot[B_FORE_L] = olForeL; }
            if (rodLegs) {
                curPose.rot[B_LEG_L] = Quat::EulerDeg(-olKneeDeg * 0.6f, 0, 2.0f);
                curPose.rot[B_LEG_R] = Quat::EulerDeg(-olKneeDeg * 0.6f, 0, -2.0f);
                curPose.rot[B_KNEE_L] = Quat::EulerDeg(olKneeDeg, 0, 0);
                curPose.rot[B_KNEE_R] = Quat::EulerDeg(olKneeDeg, 0, 0);
            }
        }

        // First-person realistic view: keep arms/tools extended naturally in front-lower frame & pitch-responsive without chest clipping
        if (firstPerson && s.sl <= 0.0f && s.hp > 0.0f) {
            float pitchDeg = Clamp(camPitch * kRad2Deg, -45.0f, 65.0f);
            float lookDown = Clamp01((camPitch - 0.15f) / 0.85f);
            if (lookDown > 0.0f) {
                curPose.rot[B_SPINE] = curPose.rot[B_SPINE] * Quat::EulerDeg(-9.0f * lookDown, 0, 0);
            }
            if (s.boatIdx < 0 && !s.sw && swingT <= 0.0f && skillAnim == SkillAnim::None && !spyglass && bowAimBlend < 0.05f) {
                float bob = std::sin(s.wk) * Clamp01(sp) * 4.2f + std::sin(now * 1.9f) * 1.4f;
                float armTilt = Clamp(pitchDeg * 0.40f, -22.0f, 20.0f);
                if (rodOverride) {
                    curPose.rot[B_ARM_R] = curPose.rot[B_ARM_R] * Quat::EulerDeg(armTilt * 0.65f, 0, 0);
                    if (rodTwoHand) curPose.rot[B_ARM_L] = curPose.rot[B_ARM_L] * Quat::EulerDeg(armTilt * 0.65f, 0, 0);
                } else if (hasHeld) {
                    curPose.rot[B_ARM_R]  = Quat::EulerDeg(-50.0f + bob + armTilt * 0.45f, 12.0f, -10.0f);
                    curPose.rot[B_FORE_R] = Quat::EulerDeg(-44.0f + bob * 0.35f, 6.0f, 0);
                    curPose.rot[B_ARM_L]  = Quat::EulerDeg(-36.0f - bob * 0.55f + armTilt * 0.35f, -12.0f, 10.0f);
                    curPose.rot[B_FORE_L] = Quat::EulerDeg(-42.0f, -6.0f, 0);
                } else {
                    curPose.rot[B_ARM_R]  = Quat::EulerDeg(-42.0f + bob + armTilt * 0.40f, 12.0f, -10.0f);
                    curPose.rot[B_FORE_R] = Quat::EulerDeg(-44.0f + bob * 0.3f, 6.0f, 0);
                    curPose.rot[B_ARM_L]  = Quat::EulerDeg(-42.0f - bob + armTilt * 0.40f, -12.0f, 10.0f);
                    curPose.rot[B_FORE_L] = Quat::EulerDeg(-44.0f - bob * 0.3f, -6.0f, 0);
                }
            }
        }

        // Genshin Elemental Skill & Burst Heroic Poses (clean in both 3P and 1P!)
        if (skillAnim != SkillAnim::None && s.sl <= 0.0f && s.hp > 0.0f && s.boatIdx < 0) {
            float u = Clamp01(skillAnimT / std::max(0.05f, skillAnimDur));
            float env = Clamp01(std::min(u * 10.0f, (1.0f - u) * 7.5f));
            if (skillAnim == SkillAnim::PyroE) {
                float swU = Smooth(Clamp01((u - 0.16f) / 0.56f));
                float yawS = Lerp(-48.0f, 56.0f, swU);
                curPose.rot[B_SPINE] = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(18.0f, yawS * 0.65f, 0), env);
                curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(-82.0f, yawS, Lerp(-28.0f, 34.0f, swU)), env);
                curPose.rot[B_FORE_R]= Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(-14.0f, 0, 0), env);
                curPose.rot[B_ARM_L] = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(-38.0f, -24.0f, -26.0f), env * 0.8f);
            } else if (skillAnim == SkillAnim::PyroQ) {
                float raise = Clamp01(u / 0.38f), slam = Clamp01((u - 0.38f) / 0.34f);
                float pitchS = Lerp(-18.0f, 40.0f, Smooth(slam));
                float armX = Lerp(-168.0f, -22.0f, Smooth(slam));
                curPose.hipsPos.y += (0.14f * std::sin(raise * kPi) - 0.12f * std::sin(slam * kPi)) * env;
                curPose.rot[B_SPINE] = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(pitchS, 0, 0), env);
                curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(armX, 12.0f, 16.0f), env);
                curPose.rot[B_FORE_R]= Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(-10.0f, 0, 0), env);
                curPose.rot[B_ARM_L] = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(Lerp(-90.0f, 28.0f, Smooth(slam)), -24.0f, 18.0f), env * 0.85f);
            } else if (skillAnim == SkillAnim::ElectroE) {
                float thrust = std::sin(Clamp01(u / 0.85f) * kPi);
                curPose.hipsPos.y -= 0.14f * thrust * env;
                curPose.rot[B_SPINE] = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(28.0f * thrust, 18.0f * thrust, 0), env);
                curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(-88.0f, 6.0f, -6.0f), env);
                curPose.rot[B_FORE_R]= Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(-8.0f, 0, 0), env);
                curPose.rot[B_ARM_L] = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(34.0f * thrust, -14.0f, -24.0f), env);
            } else if (skillAnim == SkillAnim::ElectroQ) {
                if (u < 0.44f) {
                    float sp = Smooth(u / 0.44f);
                    curPose.rot[B_HIPS]  = curPose.rot[B_HIPS] * Quat::EulerDeg(0, 360.0f * sp, 0);
                    curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(-155.0f, 8.0f, -14.0f), env);
                    curPose.rot[B_FORE_R]= Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(-12.0f, 0, 0), env);
                } else {
                    float land = Clamp01((u - 0.78f) / 0.22f);
                    curPose.hipsPos.y -= 0.22f * std::sin(land * kPi);
                    curPose.rot[B_SPINE] = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(26.0f, 0, 0), env);
                    curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(-12.0f, 18.0f, 10.0f), env);
                    curPose.rot[B_ARM_L] = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(-16.0f, -18.0f, -10.0f), env);
                    curPose.rot[B_FORE_R]= Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(-10.0f, 0, 0), env);
                    curPose.rot[B_FORE_L]= Quat::Slerp(curPose.rot[B_FORE_L],Quat::EulerDeg(-10.0f, 0, 0), env);
                }
            } else if (skillAnim == SkillAnim::CryoE || skillAnim == SkillAnim::CryoQ) {
                float skyT = (skillAnim == SkillAnim::CryoQ) ? Smooth(Clamp01(u / 0.55f)) : 0.0f;
                float armTilt = Lerp(-90.0f, -142.0f, skyT);
                curPose.rot[B_SPINE] = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(Lerp(4.0f, -18.0f, skyT), -30.0f, 0), env);
                curPose.rot[B_ARM_L] = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(armTilt, 52.0f, 6.0f), env);
                curPose.rot[B_FORE_L]= Quat::Slerp(curPose.rot[B_FORE_L],Quat::EulerDeg(-6.0f, 0, 0), env);
                curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(armTilt, 95.0f, 8.0f), env);
                curPose.rot[B_FORE_R]= Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(Lerp(-122.0f, -35.0f, Smooth(Clamp01((u - 0.35f) / 0.4f))), -12.0f, 0), env);
            } else if (skillAnim == SkillAnim::GeoE) {
                float slam = Smooth(Clamp01((u - 0.25f) / 0.45f));
                curPose.hipsPos.y -= 0.16f * std::sin(slam * kPi) * env;
                curPose.rot[B_SPINE] = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(Lerp(-22.0f, 38.0f, slam), 0, 0), env);
                curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(Lerp(-165.0f, -18.0f, slam), 8.0f, -8.0f), env);
                curPose.rot[B_FORE_R]= Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(-15.0f, 0, 0), env);
            } else if (skillAnim == SkillAnim::GeoQ) {
                float fold = Smooth(Clamp01(u / 0.44f));
                float drop = Smooth(Clamp01((u - 0.46f) / 0.32f));
                curPose.hipsPos.y += 0.16f * std::sin(Clamp01(u / 0.85f) * kPi);
                if (drop < 0.05f) {
                    curPose.rot[B_SPINE] = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(-8.0f, 0, 0), env * fold);
                    curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(-58.0f, 44.0f, 16.0f), env * fold);
                    curPose.rot[B_ARM_L] = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(-58.0f, -44.0f, -16.0f), env * fold);
                    curPose.rot[B_FORE_R]= Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(-86.0f, 0, 0), env * fold);
                    curPose.rot[B_FORE_L]= Quat::Slerp(curPose.rot[B_FORE_L],Quat::EulerDeg(-86.0f, 0, 0), env * fold);
                } else {
                    curPose.rot[B_SPINE] = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(20.0f, 0, 0), env * drop);
                    curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(-18.0f, -18.0f, -32.0f), env * drop);
                    curPose.rot[B_ARM_L] = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(-18.0f, 18.0f, 32.0f), env * drop);
                    curPose.rot[B_FORE_R]= Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(-12.0f, 0, 0), env * drop);
                    curPose.rot[B_FORE_L]= Quat::Slerp(curPose.rot[B_FORE_L],Quat::EulerDeg(-12.0f, 0, 0), env * drop);
                }
            } else if (skillAnim == SkillAnim::AnemoE) {
                float thrust = Smooth(Clamp01((u - 0.25f) / 0.38f));
                curPose.rot[B_SPINE] = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(12.0f * thrust, Lerp(22.0f, -34.0f, thrust), 0), env);
                curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(Lerp(16.0f, -92.0f, thrust), Lerp(-22.0f, -6.0f, thrust), 0), env);
                curPose.rot[B_FORE_R]= Quat::Slerp(curPose.rot[B_FORE_R],Quat::EulerDeg(Lerp(-88.0f, -4.0f, thrust), 0, 0), env);
                curPose.rot[B_ARM_L] = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(-64.0f, 22.0f, 8.0f), env);
            } else if (skillAnim == SkillAnim::AnemoQ) {
                float spin = Smooth(Clamp01(u / 0.52f));
                curPose.rot[B_HIPS]  = curPose.rot[B_HIPS] * Quat::EulerDeg(0, 360.0f * spin, 0);
                curPose.rot[B_SPINE] = Quat::Slerp(curPose.rot[B_SPINE], Quat::EulerDeg(14.0f, 0, 0), env);
                curPose.rot[B_ARM_R] = Quat::Slerp(curPose.rot[B_ARM_R], Quat::EulerDeg(-74.0f, -42.0f, -24.0f), env);
                curPose.rot[B_ARM_L] = Quat::Slerp(curPose.rot[B_ARM_L], Quat::EulerDeg(-74.0f, 42.0f, 24.0f), env);
            }
        }

        // Compute world matrices for all bones
        float bPitch = 0, bRoll = 0, bY = s.y;
        if (s.boatIdx >= 0 && s.boatIdx < int(world.placed.size())) {
            const auto& bp = world.placed[s.boatIdx];
            bPitch = bp.bs.pitch * kRad2Deg;
            bRoll = bp.bs.roll * kRad2Deg;
            bY = bp.y;
        }
        if (s.boatIdx >= 0) {
            float seatZ = -1.03f;
            if (s.boatIdx < int(world.placed.size()) && world.placed[s.boatIdx].id == "kapal_camp") seatZ = 1.50f;
            rootWorld = Mat4::TRS({s.x, bY, s.z}, Quat::EulerDeg(bPitch, s.ry * kRad2Deg, bRoll), {1,1,1})
                      * Mat4::Translate({0.0f, 0.74f, seatZ});
        } else {
            float py = s.y + (s.sw ? std::sin(now * 2.38f) * 0.05f * (1.0f - 0.5f * s.sa) : 0.0f);
            rootWorld = Mat4::TRS({s.x, py, s.z}, Quat::EulerDeg(0, s.ry * kRad2Deg, 0), {1,1,1});
        }

        auto boneMat = [](const Vec3& locPos, const Quat& locRot) { return Mat4::TRS(locPos, locRot, {1,1,1}); };
        int gIdx = 0;
        if (playerModels[gIdx].valid) {
            const SkinnedPlayerModel& pm = playerModels[gIdx];
            const Vec3* pv = pm.pivs;
            Vec3 hipDelta = (curPose.hipsPos - Vec3{0, 0.95f, 0}) * (pv[B_HIPS].y / 0.95f);
            Mat4 lb[PB_COUNT];
            lb[B_HIPS]   = boneMat(pv[B_HIPS] + hipDelta, curPose.rot[B_HIPS]);
            lb[B_SPINE]  = lb[B_HIPS]   * boneMat(pv[B_SPINE]  - pv[B_HIPS],  curPose.rot[B_SPINE]);
            lb[B_HEAD]   = lb[B_SPINE]  * boneMat(pv[B_HEAD]   - pv[B_SPINE], curPose.rot[B_HEAD]);
            if (s.boatIdx >= 0) {
                auto invMulDir = [](const Mat4& M, const Vec3& d) -> Vec3 {
                    return {
                        M.m[0] * d.x + M.m[1] * d.y + M.m[2] * d.z,
                        M.m[4] * d.x + M.m[5] * d.y + M.m[6] * d.z,
                        M.m[8] * d.x + M.m[9] * d.y + M.m[10] * d.z
                    };
                };
                auto fromToQuat = [](Vec3 u, Vec3 v) -> Quat {
                    u = u.Normalized(); v = v.Normalized();
                    float d = Dot(u, v);
                    if (d > 0.99999f) return Quat::Identity();
                    if (d < -0.99999f) {
                        Vec3 ax = Cross(u, std::abs(u.x) < 0.9f ? Vec3{1,0,0} : Vec3{0,1,0}).Normalized();
                        return {ax.x, ax.y, ax.z, 0.0f};
                    }
                    Vec3 ax = Cross(u, v);
                    return Quat{ax.x, ax.y, ax.z, 1.0f + d}.Normalized();
                };
                auto solveBoatArmIK = [&](int armB, int foreB, const Vec3& handRest, const Vec3& H, float sideSign) {
                    Vec3 S = lb[B_SPINE].TransformPoint(pv[armB] - pv[B_SPINE]);
                    Vec3 vUp = pv[foreB] - pv[armB], vLo = handRest - pv[foreB];
                    float L1 = vUp.Len(), L2 = vLo.Len();
                    Vec3 v = H - S;
                    float d = v.Len();
                    float dc = Clamp(d, std::abs(L1 - L2) + 0.004f, L1 + L2 - 0.004f);
                    Vec3 fwd = (d > 1e-5f) ? (v * (1.0f / d)) : Vec3{0, 0, 1};
                    Vec3 pole = S + Vec3{sideSign * 0.28f, -0.52f, -0.35f};
                    Vec3 pvP = pole - S; pvP = pvP - fwd * Dot(pvP, fwd);
                    if (pvP.LenSq() < 1e-6f) pvP = Vec3{0, -1, 0} - fwd * Dot({0, -1, 0}, fwd);
                    Vec3 bendDir = pvP.Normalized();
                    float cosA = Clamp((L1 * L1 + dc * dc - L2 * L2) / (2.0f * L1 * dc), -1.0f, 1.0f);
                    float sinA = std::sqrt(std::max(0.0f, 1.0f - cosA * cosA));
                    Vec3 E = S + fwd * (L1 * cosA) + bendDir * (L1 * sinA);
                    Vec3 dirU = (E - S).Normalized();
                    Vec3 dirL = (H - E).Normalized();
                    curPose.rot[armB] = fromToQuat(vUp, invMulDir(lb[B_SPINE], dirU));
                    Mat4 mArm = lb[B_SPINE] * boneMat(pv[armB] - pv[B_SPINE], curPose.rot[armB]);
                    curPose.rot[foreB] = fromToQuat(vLo, invMulDir(mArm, dirL));
                };
                float wDeg = -Clamp(boatWheelAngle / 2.4f, -1.0f, 1.0f) * 52.0f;
                Mat4 wheelInChar = Mat4::TRS({0.0f, 1.04f, 0.25f}, Quat::EulerDeg(-15.0f, 0.0f, wDeg), {1,1,1});
                solveBoatArmIK(B_ARM_L, B_FORE_L, pm.handL, wheelInChar.TransformPoint({-0.22f, 0.0f, 0.0f}), -1.0f);
                solveBoatArmIK(B_ARM_R, B_FORE_R, pm.handR, wheelInChar.TransformPoint({ 0.22f, 0.0f, 0.0f}),  1.0f);
            }
            lb[B_ARM_L]  = lb[B_SPINE]  * boneMat(pv[B_ARM_L]  - pv[B_SPINE], curPose.rot[B_ARM_L]);
            lb[B_FORE_L] = lb[B_ARM_L]  * boneMat(pv[B_FORE_L] - pv[B_ARM_L], curPose.rot[B_FORE_L]);
            lb[B_ARM_R]  = lb[B_SPINE]  * boneMat(pv[B_ARM_R]  - pv[B_SPINE], curPose.rot[B_ARM_R]);
            lb[B_FORE_R] = lb[B_ARM_R]  * boneMat(pv[B_FORE_R] - pv[B_ARM_R], curPose.rot[B_FORE_R]);
            lb[B_LEG_L]  = lb[B_HIPS]   * boneMat(pv[B_LEG_L]  - pv[B_HIPS],  curPose.rot[B_LEG_L]);
            lb[B_KNEE_L] = lb[B_LEG_L]  * boneMat(pv[B_KNEE_L] - pv[B_LEG_L], curPose.rot[B_KNEE_L]);
            lb[B_FOOT_L] = lb[B_KNEE_L] * boneMat(pv[B_FOOT_L] - pv[B_KNEE_L],curPose.rot[B_FOOT_L]);
            lb[B_LEG_R]  = lb[B_HIPS]   * boneMat(pv[B_LEG_R]  - pv[B_HIPS],  curPose.rot[B_LEG_R]);
            lb[B_KNEE_R] = lb[B_LEG_R]  * boneMat(pv[B_KNEE_R] - pv[B_LEG_R], curPose.rot[B_KNEE_R]);
            lb[B_FOOT_R] = lb[B_KNEE_R] * boneMat(pv[B_FOOT_R] - pv[B_KNEE_R],curPose.rot[B_FOOT_R]);
            // Note: BuildHandChains is invoked right after updating fingerRot below!

            // Natural anatomical Left & Right Hand + 10-Finger Posing (never stiff straight fingers!)
            {
                struct HandTarget {
                    float wristIn = 6.0f, wristFwd = 0.0f, thumb1 = 20.0f, thumb2 = 18.0f;
                    float mcp[4] = {18, 23, 29, 35}, pip[4] = {24, 30, 36, 42};
                };
                auto lerpHand = [](const HandTarget& a, const HandTarget& b, float u) -> HandTarget {
                    HandTarget o;
                    o.wristIn = Lerp(a.wristIn, b.wristIn, u);
                    o.wristFwd = Lerp(a.wristFwd, b.wristFwd, u);
                    o.thumb1 = Lerp(a.thumb1, b.thumb1, u);
                    o.thumb2 = Lerp(a.thumb2, b.thumb2, u);
                    for (int k = 0; k < 4; ++k) {
                        o.mcp[k] = Lerp(a.mcp[k], b.mcp[k], u);
                        o.pip[k] = Lerp(a.pip[k], b.pip[k], u);
                    }
                    return o;
                };
                float sway = std::sin(now * 2.1f) * 2.5f;
                HandTarget tRelax{5.5f, 0.0f, 20.0f, 18.0f, {17 + sway*0.4f, 22 + sway*0.5f, 28 + sway*0.6f, 34 + sway*0.7f}, {24 + sway*0.5f, 30 + sway*0.6f, 36 + sway*0.7f, 42 + sway*0.8f}};
                HandTarget tJog  {8.0f, 6.0f, 32.0f, 28.0f, {44, 50, 56, 62}, {52, 58, 64, 70}};
                HandTarget tFist {9.0f, 6.0f, 44.0f, 40.0f, {76, 80, 82, 84}, {84, 88, 90, 90}};
                HandTarget tGrip {8.0f, 8.0f, 42.0f, 38.0f, {68, 74, 78, 80}, {76, 82, 84, 84}};
                HandTarget tHook {6.0f, 10.0f, 28.0f, 24.0f, {66, 70, 72, 82}, {76, 82, 84, 86}};
                HandTarget tSwim {4.0f, 4.0f, 14.0f, 12.0f, {12, 15, 19, 24}, {15, 18, 23, 28}};
                HandTarget tSleep{2.5f, 0.0f, 16.0f, 14.0f, {20, 26, 32, 38}, {26, 33, 39, 45}};

                float runU = Smooth(Clamp01(smoothVel / 6.5f));
                HandTarget tL = lerpHand(tRelax, tJog, runU);
                HandTarget tR = lerpHand(tRelax, tJog, runU);

                if (busy && s.sit && s.boatIdx < 0 && !s.sw) {
                    tL = tGrip; tL.wristFwd = 6.0f;
                    tR = tRelax; tR.wristIn = 7.0f;
                } else if (s.boatIdx >= 0) {
                    tL = tGrip; tR = tGrip;
                } else if (s.sl > 0.0f && s.lieA > 0.25f) {
                    tL = tSleep; tR = tSleep;
                } else if (s.mountIdx >= 0) {
                    tL = tGrip;
                    tR = (swingT > 0.0f && heldId.empty()) ? tFist : tGrip;
                } else if ((bowAimBlend > 0.04f || bowReleaseT > 0.01f) && heldId == "busur") {
                    tL = tGrip;
                    float drawU = Clamp01(std::max(bowAimBlend, bowReleaseT > 0.0f ? 0.5f : 0.0f));
                    tR = lerpHand(tRelax, tHook, drawU);
                } else if (rodOverride) {
                    tR = tGrip; tR.wristFwd = 12.0f;
                    if (rodTwoHand) tL = tGrip;
                } else if (s.sw) {
                    tL = tSwim;
                    tR = !heldId.empty() ? tGrip : tSwim;
                } else {
                    if (skillAnim != SkillAnim::None) {
                        tR = !heldId.empty() ? tGrip : tFist;
                        tL = tFist;
                    } else if (swingT > 0.0f && heldId.empty()) {
                        tR = tFist;
                        if (actionSwing) tL = lerpHand(tRelax, tFist, 0.65f);
                    } else if (!heldId.empty()) {
                        if (heldId == "busur") {
                            tL = tGrip;
                            tR = lerpHand(tRelax, tJog, runU * 0.6f);
                        } else {
                            tR = tGrip;
                            if (heldId == "pedang" || heldId == "pedangB" || heldId == "pedang_api" || heldId == "tombak" || heldId == "tombak_petir") tR.wristFwd = 14.0f;
                            else if (heldId == "kapak" || heldId == "beliung" || heldId == "kapak_perang" || heldId == "crossbow") tR.wristFwd = 10.0f;
                        }
                    }
                }

                float fBlend = !fingerInit ? 1.0f : std::min(1.0f, dt * 14.0f);
                fingerInit = true;
                auto applyHandSide = [&](int baseB, float sd, const HandTarget& ht) {
                    auto sm = [&](int idx, const Quat& tgt) {
                        fingerRot[idx] = Quat::Slerp(fingerRot[idx], tgt, fBlend);
                    };
                    sm(baseB - B_COUNT + 0, Quat::EulerDeg(-ht.wristFwd, 0.0f, -sd * ht.wristIn));
                    sm(baseB - B_COUNT + 1, Quat::AxisAngle(Vec3{0.35f, -0.85f * sd, 0.0f}, ht.thumb1 * kDeg2Rad));
                    sm(baseB - B_COUNT + 2, Quat::AxisAngle(Vec3{0.15f, -0.95f * sd, 0.0f}, ht.thumb2 * kDeg2Rad));
                    for (int f = 0; f < 4; ++f) {
                        sm(baseB - B_COUNT + 3 + f * 2, Quat::AxisAngle({0.0f, 0.0f, 1.0f}, -sd * ht.mcp[f] * kDeg2Rad));
                        sm(baseB - B_COUNT + 4 + f * 2, Quat::AxisAngle({0.0f, 0.0f, 1.0f}, -sd * ht.pip[f] * kDeg2Rad));
                    }
                };
                applyHandSide(PB_HAND_L, -1.0f, tL);
                applyHandSide(PB_HAND_R,  1.0f, tR);
            }

            BuildHandChains(lb, pv);

            for (int b = 0; b < PB_COUNT; ++b) {
                boneWorld[b] = rootWorld * lb[b];
                skinMats[b]  = lb[b] * Mat4::Translate(-pv[b]);
                fpsSkinMats[b] = skinMats[b];
            }
            // In FPS mode, collapse ONLY the head cleanly inside upper chest so arms/tools/legs/feet stay 100% visible!
            fpsSkinMats[B_HEAD] = lb[B_SPINE] * Mat4::Translate({0.0f, -0.22f, -0.14f}) * Mat4::Scale({0.001f, 0.001f, 0.001f}) * Mat4::Translate(-pv[B_HEAD]);
            handLWorld = boneWorld[PB_HAND_L] * Mat4::Translate(pm.handL - pv[PB_HAND_L]);
            handRWorld = boneWorld[PB_HAND_R] * Mat4::Translate(pm.handR - pv[PB_HAND_R]);
        } else {
            boneWorld[B_HIPS]   = rootWorld * boneMat(curPose.hipsPos, curPose.rot[B_HIPS]);
            boneWorld[B_SPINE]  = boneWorld[B_HIPS] * boneMat({0, 0.06f, 0}, curPose.rot[B_SPINE]);
            boneWorld[B_HEAD]   = boneWorld[B_SPINE] * boneMat({0, 0.64f, 0}, curPose.rot[B_HEAD]);
            boneWorld[B_ARM_L]  = boneWorld[B_SPINE] * boneMat({-0.26f, 0.56f, 0}, curPose.rot[B_ARM_L]);
            boneWorld[B_FORE_L] = boneWorld[B_ARM_L] * boneMat({0, -0.30f, 0}, curPose.rot[B_FORE_L]);
            handLWorld          = boneWorld[B_FORE_L] * Mat4::Translate({0, -0.28f, 0});
            boneWorld[B_ARM_R]  = boneWorld[B_SPINE] * boneMat({ 0.26f, 0.56f, 0}, curPose.rot[B_ARM_R]);
            boneWorld[B_FORE_R] = boneWorld[B_ARM_R] * boneMat({0, -0.30f, 0}, curPose.rot[B_FORE_R]);
            handRWorld          = boneWorld[B_FORE_R] * Mat4::Translate({0, -0.28f, 0});
            boneWorld[B_LEG_L]  = boneWorld[B_HIPS] * boneMat({-0.11f, 0, 0}, curPose.rot[B_LEG_L]);
            boneWorld[B_KNEE_L] = boneWorld[B_LEG_L] * boneMat({0, -0.46f, 0}, curPose.rot[B_KNEE_L]);
            boneWorld[B_FOOT_L] = boneWorld[B_KNEE_L] * boneMat({0, -0.43f, 0}, curPose.rot[B_FOOT_L]);
            boneWorld[B_LEG_R]  = boneWorld[B_HIPS] * boneMat({ 0.11f, 0, 0}, curPose.rot[B_LEG_R]);
            boneWorld[B_KNEE_R] = boneWorld[B_LEG_R] * boneMat({0, -0.46f, 0}, curPose.rot[B_KNEE_R]);
            boneWorld[B_FOOT_R] = boneWorld[B_KNEE_R] * boneMat({0, -0.43f, 0}, curPose.rot[B_FOOT_R]);
        }
    }
};

class Boats {
public:
    float wheelAngle = 0, throttle = 0, speed = 0, waveTime = 0;
    bool anchored = false, wheelDown = false;
    float bsT = 0, chugT = 0;

    void Reset() { wheelAngle = throttle = speed = 0; anchored = wheelDown = false; }

    void Board(PlacedObj& b, int idx, PlayerState& s, RimbaAudio& audio, std::string& toast) {
        s.sit = false; s.sitA = 0;
        s.boatIdx = idx;
        s.x = b.x; s.y = b.y + 0.74f; s.z = b.z; s.ry = b.ry;
        s.sw = false; s.air = false; s.vy = 0;
        Reset();
        audio.Play("place");
        toast = "Naik kapal! Geser GAS untuk jalan & geser kemudi kiri/kanan.";
    }

    void Dismount(World& world, PlayerState& s, RimbaAudio& audio, std::string& toast) {
        if (s.boatIdx < 0 || s.boatIdx >= int(world.placed.size())) { s.boatIdx = -1; return; }
        const PlacedObj& b = world.placed[s.boatIdx];
        float sy = std::sin(b.ry), cy = std::cos(b.ry);
        float exitZ = (b.id == "kapal_camp") ? -0.65f : -2.68f;
        s.boatIdx = -1;
        s.x = b.x + sy * exitZ; s.z = b.z + cy * exitZ;
        float deck = world.BoatDeck(s.x, s.z);
        s.y = (deck > -1e8f) ? (deck + 0.04f) : (b.y + 0.61f);
        s.dk = true; s.sw = false; s.sa = 0; s.vx = s.vz = s.vy = 0; s.air = false;
        speed = 0; throttle = 0;
        toast = "Berdiri di dek kapal (lompat untuk keluar / Interaksi untuk kemudi)";
        audio.Play("step_deck", 0.72f);
    }

    void PoseCargo(PlacedObj& b, float dt, uint32_t seed) const {
        if (!b.hasCargo) return;
        CargoPhysics& c = b.cargo;
        if (!c.init) World::InitCargoHinge(b);
        dt = std::min(dt, 0.05f);
        float syB = std::sin(b.ry), cyB = std::cos(b.ry);
        float pinX = b.x - syB * 3.55f;
        float pinZ = b.z - cyB * 3.55f;

        // True speed-coupled trailer hinge physics:
        // - Stationary boat (speed ~ 0): cargo retains its bent angle calmly in the water (zero fake snap-back!)
        // - Moving forward: straightening rate scales smoothly with actual forward speed / velocity!
        constexpr float L_tow = 2.85f;
        float prevCenterX = c.x - std::sin(c.ry) * L_tow;
        float prevCenterZ = c.z - std::cos(c.ry) * L_tow;
        float pullX = pinX - prevCenterX, pullZ = pinZ - prevCenterZ;
        float trailYaw = std::atan2(pullX, pullZ);
        float dPinX = pinX - c.x, dPinZ = pinZ - c.z;
        float pinDist = std::hypot(dPinX, dPinZ);
        float pinSpeed = pinDist / std::max(0.004f, dt);

        float spdFactor = Clamp01(pinSpeed / 0.85f);
        float alongDot = dPinX * std::sin(c.ry) + dPinZ * std::cos(c.ry);
        float relHinge = WrapAngle(c.ry - b.ry);
        float trailErr = WrapAngle(trailYaw - c.ry);

        float kTrack = (pinSpeed / L_tow) * (alongDot >= -0.0005f ? 1.85f : 2.15f);
        float targetAngVel = trailErr * kTrack;
        if (alongDot > 0.0002f) {
            float forwardSpd = alongDot / std::max(0.004f, dt);
            targetAngVel += (-relHinge) * Clamp(forwardSpd / 4.8f, 0.0f, 2.4f);
        }
        float blendRate = 2.6f + pinSpeed * 1.1f;
        float desiredVel = targetAngVel * spdFactor;
        c.angVelY += (desiredVel - c.angVelY) * std::min(1.0f, dt * blendRate);
        if (pinSpeed < 0.08f) c.angVelY *= std::exp(-dt * 4.2f);
        c.ry = WrapAngle(c.ry + c.angVelY * dt);

        relHinge = WrapAngle(c.ry - b.ry);
        constexpr float kMaxHingeRad = 0.63f; // ~36 deg physical hinge limit
        if (relHinge > kMaxHingeRad) { c.ry = WrapAngle(b.ry + kMaxHingeRad); c.angVelY = std::min(0.0f, c.angVelY); }
        else if (relHinge < -kMaxHingeRad) { c.ry = WrapAngle(b.ry - kMaxHingeRad); c.angVelY = std::max(0.0f, c.angVelY); }

        c.x = pinX;
        c.z = pinZ;

        // Independent slower wave suspension behind the ship's stern
        float syC = std::sin(c.ry), cyC = std::cos(c.ry);
        float cxW = c.x - syC * 2.65f, czW = c.z - cyC * 2.65f;
        float hb = WaterSystem::WaveHeightWorld(c.x - syC * 0.8f, c.z - cyC * 0.8f, waveTime, seed);
        float hs = WaterSystem::WaveHeightWorld(c.x - syC * 4.4f, c.z - cyC * 4.4f, waveTime, seed);
        float hr = WaterSystem::WaveHeightWorld(cxW + cyC * 1.3f, czW - syC * 1.3f, waveTime, seed);
        float hl = WaterSystem::WaveHeightWorld(cxW - cyC * 1.3f, czW + syC * 1.3f, waveTime, seed);
        float hc = WaterSystem::WaveHeightWorld(cxW, czW, waveTime, seed);

        float rawWaveY = -0.82f + std::sin(waveTime) * 0.05f + (hb + hs + hr + hl + hc * 2.0f) / 6.0f;
        float targetY = Lerp(rawWaveY, b.y, 0.25f);
        float targetPitch = -std::atan2(hb - hs, 3.6f) * 0.88f;
        float targetRoll  =  std::atan2(hr - hl, 2.6f) + c.angVelY * 0.09f;

        c.vy += ((targetY - c.y) * 9.2f - c.vy * 3.3f) * dt; c.y += c.vy * dt;
        c.vp += ((targetPitch - c.pitch) * 8.2f - c.vp * 3.0f) * dt; c.pitch += c.vp * dt;
        c.vr += ((targetRoll  - c.roll)  * 7.6f - c.vr * 2.8f) * dt; c.roll  += c.vr * dt;
        c.y = Clamp(c.y, b.y - 0.34f, b.y + 0.34f);
    }

    void Pose(PlacedObj& b, float dt, bool me, uint32_t seed = 1) const {
        float t = waveTime;
        float sy = std::sin(b.ry), cy = std::cos(b.ry);
        constexpr float L = 3.6f, W = 1.4f;
        float hb = WaterSystem::WaveHeightWorld(b.x + sy * L, b.z + cy * L, t, seed);
        float hs = WaterSystem::WaveHeightWorld(b.x - sy * L, b.z - cy * L, t, seed);
        float hr = WaterSystem::WaveHeightWorld(b.x + cy * W, b.z - sy * W, t, seed);
        float hl = WaterSystem::WaveHeightWorld(b.x - cy * W, b.z + sy * W, t, seed);
        float hc = WaterSystem::WaveHeightWorld(b.x, b.z, t, seed);

        dt = std::min(dt, 0.05f);
        BoatPhysics& q = b.bs;
        float ty = (hb + hs + hr + hl + hc * 2.0f) / 6.0f;
        float tp = -std::atan2(hb - hs, 2.0f * L) - (me ? Clamp(speed / 11.0f, -0.5f, 1.0f) * 0.07f : 0.0f);
        float tr = std::atan2(hr - hl, 2.0f * W) - (me ? (wheelAngle / 2.4f) * 0.14f * std::abs(speed) / 11.0f : 0.0f);
        q.vy += ((ty - q.y) * 16.0f - q.vy * 4.5f) * dt; q.y += q.vy * dt;
        q.vp += ((tp - q.pitch) * 14.0f - q.vp * 4.0f) * dt; q.pitch += q.vp * dt;
        q.vr += ((tr - q.roll) * 12.0f - q.vr * 3.2f) * dt; q.roll += q.vr * dt;
        q.sl = (hb - hs) / (2.0f * L);
        b.y = -0.82f + std::sin(t) * 0.05f + q.y;
        PoseCargo(b, dt, seed);
    }

    void Step(float dt, World& world, WaterSystem& water, PlayerState& s, RimbaAudio& audio,
              float& yaw, bool camDragging, std::string& toast, int& outVib) {
        if (s.boatIdx < 0 || s.boatIdx >= int(world.placed.size())) return;
        PlacedObj& b = world.placed[s.boatIdx];
        constexpr float MV = 11.0f;
        float steer = wheelAngle / 2.4f;
        float target = anchored ? 0.0f : (throttle >= 0.0f ? throttle * MV : throttle * MV * 0.5f);
        float rate = anchored ? 2.5f : (std::abs(target) < std::abs(speed) ? 0.9f : 0.65f);
        speed += (target - speed) * std::min(1.0f, dt * rate);

        speed -= b.bs.sl * 5.0f * dt;
        bsT -= dt;
        if (b.bs.vp > 0.35f && speed > 4.0f && bsT <= 0.0f) {
            bsT = 0.45f;
            float s0 = std::sin(s.ry), c0 = std::cos(s.ry);
            water.Splash(s.x + s0 * 3.4f, s.z + c0 * 3.4f, Clamp(0.35f + b.bs.vp * 0.3f, 0.35f, 0.9f), waveTime);
            outVib = 15;
        }

        // Rudder only turns the hull while actually moving in water (never rotates while stopped/anchored)
        float spdAbs = std::abs(speed);
        float speedTurn = (anchored || spdAbs < 0.28f) ? 0.0f : Clamp01((spdAbs - 0.28f) / 2.6f);
        float nextRy = s.ry + steer * 1.45f * speedTurn * (speed < 0.0f ? -1.0f : 1.0f) * dt;
        std::string hitWhy;
        if (world.IsBoatClear(s.boatIdx, b.x, b.z, nextRy, b.y, hitWhy)) {
            s.ry = nextRy;
        }
        float sy = std::sin(s.ry), cy = std::cos(s.ry);
        float nx = s.x + sy * speed * dt, nz = s.z + cy * speed * dt;
        if (world.IsBoatClear(s.boatIdx, nx, nz, s.ry, b.y, hitWhy)) {
            s.x = nx; s.z = nz;
        } else if (world.IsBoatClear(s.boatIdx, nx, s.z, s.ry, b.y, hitWhy)) {
            s.x = nx; speed *= 0.65f;
        } else if (world.IsBoatClear(s.boatIdx, s.x, nz, s.ry, b.y, hitWhy)) {
            s.z = nz; speed *= 0.65f;
        } else {
            if (std::abs(speed) > 2.2f) { toast = hitWhy.empty() ? "Kandas! Ada halangan" : hitWhy; audio.Play("hit"); outVib = 50; }
            speed *= -0.22f;
        }

        s.mv = std::abs(speed) / MV;
        if (!wheelDown) wheelAngle *= std::exp(-dt * 6.5f);
        if (!camDragging && std::abs(speed) > 1.0f) yaw += WrapAngle(s.ry - yaw) * std::min(1.0f, dt * 1.4f);

        water.EmitWake(dt, s.x, s.z, sy, cy, speed, MV, waveTime);
        chugT -= dt;
        if (chugT <= 0.0f && !anchored && std::abs(speed) > 0.4f) {
            chugT = 0.55f - 0.28f * std::abs(speed) / MV;
            audio.Play("chug", 0.32f * std::abs(speed) / MV);
        }

        b.x = s.x; b.z = s.z; b.ry = s.ry;
        Pose(b, dt, true, world.seed);
        s.y = b.y + 0.74f;
    }

    std::string ThrottleText() const {
        if (anchored) return "Jangkar";
        if (throttle < -0.05f) return "Mundur";
        if (std::abs(throttle) < 0.01f) return "Netral";
        return throttle < 0.5f ? "Pelan" : "Cepat";
    }
    int Knots() const { return int(std::round(std::abs(speed) * 1.94f)); }
};

} // namespace rimba
