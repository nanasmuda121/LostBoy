#pragma once
#include "rimba_math.hpp"
#include <vector>
#include <string>
#include <unordered_map>
#include <cstring>
#include <cstdio>

namespace rimba {

enum BoneId {
    B_HIPS = 0, B_SPINE, B_HEAD,
    B_ARM_L, B_FORE_L,
    B_ARM_R, B_FORE_R,
    B_LEG_L, B_KNEE_L, B_FOOT_L,
    B_LEG_R, B_KNEE_R, B_FOOT_R,
    B_COUNT
};

inline int PathToBone(const std::string& p) {
    if (p == "Hips") return B_HIPS;
    if (p == "Hips/Spine") return B_SPINE;
    if (p == "Hips/Spine/Head") return B_HEAD;
    if (p == "Hips/Spine/ArmL") return B_ARM_L;
    if (p == "Hips/Spine/ArmL/ForeL") return B_FORE_L;
    if (p == "Hips/Spine/ArmR") return B_ARM_R;
    if (p == "Hips/Spine/ArmR/ForeR") return B_FORE_R;
    if (p == "Hips/LegL") return B_LEG_L;
    if (p == "Hips/LegL/KneeL") return B_KNEE_L;
    if (p == "Hips/LegL/KneeL/FootL") return B_FOOT_L;
    if (p == "Hips/LegR") return B_LEG_R;
    if (p == "Hips/LegR/KneeR") return B_KNEE_R;
    if (p == "Hips/LegR/KneeR/FootR") return B_FOOT_R;
    return -1;
}

struct AnimPose {
    Vec3 hipsPos{0, 0.97f, 0};
    Quat rot[B_COUNT];
    AnimPose() {
        for (int i = 0; i < B_COUNT; ++i) rot[i] = Quat::Identity();
    }
};

struct QuatClipData {
    std::string name;
    float duration = 1.0f;
    bool loop = true;
    bool clamp = false;
    std::vector<float> times;
    std::vector<Vec3> hipsPos;
    std::vector<Quat> boneFrames[B_COUNT];
    bool hasBone[B_COUNT]{};

    AnimPose Sample(float t) const {
        AnimPose out;
        int n = static_cast<int>(times.size());
        if (n <= 0) return out;
        if (duration > 1e-4f) {
            if (loop) {
                t = std::fmod(t, duration);
                if (t < 0.0f) t += duration;
            } else {
                t = Clamp(t, 0.0f, duration);
            }
        } else t = 0.0f;

        int i0 = 0;
        while (i0 + 1 < n && times[i0 + 1] <= t) ++i0;
        int i1 = std::min(i0 + 1, n - 1);
        float span = times[i1] - times[i0];
        float u = span > 1e-6f ? Clamp01((t - times[i0]) / span) : 0.0f;

        out.hipsPos = Lerp(hipsPos[i0], hipsPos[i1], u);
        for (int b = 0; b < B_COUNT; ++b) {
            if (hasBone[b]) out.rot[b] = Quat::Slerp(boneFrames[b][i0], boneFrames[b][i1], u);
        }
        return out;
    }
};

class AnimBank {
public:
    std::unordered_map<std::string, QuatClipData> clips;

    bool LoadFromMemory(const uint8_t* data, size_t size) {
        clips.clear();
        if (!data || size < 8 || std::memcmp(data, "QUAL", 4) != 0) return false;
        size_t off = 4;
        auto readBytes = [&](void* dst, size_t len) -> bool {
            if (off + len > size) return false;
            std::memcpy(dst, data + off, len);
            off += len;
            return true;
        };
        uint32_t numClips = 0;
        if (!readBytes(&numClips, 4)) return false;

        for (uint32_t c = 0; c < numClips; ++c) {
            uint16_t nameLen = 0, nf = 0, nt = 0;
            float dur = 1.0f;
            uint8_t flags = 0;
            if (!readBytes(&nameLen, 2) || !readBytes(&dur, 4) || !readBytes(&flags, 1) ||
                !readBytes(&nf, 2) || !readBytes(&nt, 2)) return false;

            std::string name(nameLen, '\0');
            if (!readBytes(&name[0], nameLen)) return false;

            QuatClipData clip;
            clip.name = name;
            clip.duration = dur;
            clip.loop = (flags & 1) != 0;
            clip.clamp = (flags & 2) != 0;
            clip.times.resize(nf);
            std::vector<float> hx(nf), hy(nf), hz(nf);
            if (!readBytes(clip.times.data(), nf * 4) || !readBytes(hx.data(), nf * 4) ||
                !readBytes(hy.data(), nf * 4) || !readBytes(hz.data(), nf * 4)) return false;
            clip.hipsPos.resize(nf);
            for (uint16_t i = 0; i < nf; ++i) clip.hipsPos[i] = {hx[i], hy[i], hz[i]};

            for (uint16_t tr = 0; tr < nt; ++tr) {
                uint16_t plen = 0;
                if (!readBytes(&plen, 2)) return false;
                std::string path(plen, '\0');
                if (!readBytes(&path[0], plen)) return false;
                std::vector<float> qx(nf), qy(nf), qz(nf), qw(nf);
                if (!readBytes(qx.data(), nf * 4) || !readBytes(qy.data(), nf * 4) ||
                    !readBytes(qz.data(), nf * 4) || !readBytes(qw.data(), nf * 4)) return false;
                int bid = PathToBone(path);
                if (bid >= 0) {
                    clip.hasBone[bid] = true;
                    clip.boneFrames[bid].resize(nf);
                    for (uint16_t i = 0; i < nf; ++i) clip.boneFrames[bid][i] = Quat{qx[i], qy[i], qz[i], qw[i]}.Normalized();
                }
            }
            clips[name] = std::move(clip);
        }
        return !clips.empty();
    }

    const QuatClipData* Find(const std::string& n) const {
        auto it = clips.find(n);
        if (it != clips.end()) return &it->second;
        auto idle = clips.find("Idle_Loop");
        return idle == clips.end() ? nullptr : &idle->second;
    }
};

class AnimPlayer {
public:
    std::string cur = "Idle_Loop", prev = "";
    float tCur = 0.0f, tPrev = 0.0f;
    float fadeDur = 0.14f, fadePos = 1.0f;
    float speed = 1.0f;
    AnimPose lastPose, snapPose;
    bool hasLast = false, useSnap = false;

    static bool IsLocoCycle(const std::string& n) {
        return n == "Walk_Loop" || n == "Jog_Fwd_Loop" || n == "Sprint_Loop" ||
               n == "Crouch_Fwd_Loop" || n == "Swim_Fwd_Loop";
    }

    void Reset() {
        cur = "Idle_Loop"; prev = "";
        tCur = 0.0f; tPrev = 0.0f; fadePos = 1.0f; speed = 1.0f;
        hasLast = false; useSnap = false;
    }

    void CrossFade(const std::string& next, float fade, float sp, bool restart = false) {
        speed = sp;
        if (next == cur && !restart) return;
        if (restart && next == cur) {
            if (hasLast) { snapPose = lastPose; useSnap = true; fadeDur = std::max(0.03f, fade); fadePos = 0.0f; }
            tCur = 0.0f;
            return;
        }
        prev = cur;
        tPrev = tCur;
        cur = next;
        tCur = 0.0f;
        fadeDur = std::max(0.02f, fade);
        if (fadePos < 0.99f && hasLast) {
            snapPose = lastPose;
            useSnap = true;
        } else {
            useSnap = false;
        }
        fadePos = 0.0f;
    }

    void CrossFadeSynced(const AnimBank& bank, const std::string& next, float fade, float sp, bool restart = false) {
        if (next == cur) {
            speed = sp;
            if (restart) CrossFade(next, fade, sp, true);
            return;
        }
        bool matchPhase = (!restart && IsLocoCycle(cur) && IsLocoCycle(next));
        float targetPhaseTime = 0.0f;
        if (matchPhase) {
            const QuatClipData* cOld = bank.Find(cur);
            const QuatClipData* cNew = bank.Find(next);
            if (cOld && cNew && cOld->duration > 1e-4f) {
                float ph = std::fmod(std::max(0.0f, tCur) / cOld->duration, 1.0f);
                targetPhaseTime = ph * cNew->duration;
            }
        }
        CrossFade(next, fade, sp, restart);
        if (matchPhase) tCur = targetPhaseTime;
    }

    AnimPose Evaluate(const AnimBank& bank, float dt) {
        const QuatClipData* c = bank.Find(cur);
        if (!c) return AnimPose{};
        tCur += dt * speed;
        AnimPose p1 = c->Sample(tCur);
        AnimPose out = p1;
        if (fadePos < 1.0f) {
            fadePos = std::min(1.0f, fadePos + dt / fadeDur);
            float u = Smooth(fadePos);
            if (useSnap) {
                out.hipsPos = Lerp(snapPose.hipsPos, p1.hipsPos, u);
                for (int b = 0; b < B_COUNT; ++b) out.rot[b] = Quat::Slerp(snapPose.rot[b], p1.rot[b], u);
            } else if (!prev.empty()) {
                const QuatClipData* cp = bank.Find(prev);
                if (cp) {
                    tPrev += dt;
                    AnimPose p0 = cp->Sample(tPrev);
                    out.hipsPos = Lerp(p0.hipsPos, p1.hipsPos, u);
                    for (int b = 0; b < B_COUNT; ++b) out.rot[b] = Quat::Slerp(p0.rot[b], p1.rot[b], u);
                }
            }
        }
        lastPose = out;
        hasLast = true;
        return out;
    }
};

} // namespace rimba
