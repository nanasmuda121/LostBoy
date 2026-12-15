#pragma once
#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include "rimba_meshes.hpp"
#include "rimba_shaders.hpp"
#include "rimba_audio.hpp"
#include "rimba_world.hpp"
#include <GLES3/gl3.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace rimba {

// 9 distinct 3D monster species from MonsterModels.bin (+ Zombie #0 in EntityManager = 10 total species!)
enum class MonsterKind : uint8_t {
    Crawler = 0,       // Spider (CC0 Quaternius) - Day 1+
    Runner,            // Frostfire Hound (Unlicense Khovax) - Day 1+
    Brute,             // Tolvakkor Titan (Unlicense Khovax) - Day 21+
    Screamer,          // Undead Skeleton Screamer (CC0 Quaternius) - Day 21+
    ShadowStalker,     // Phantom Ghost Stalker (CC0 Quaternius) - Day 41+
    FlyingHorror,      // Winged Night Bat (CC0 Quaternius) - Day 41+
    Mutant,            // Kalvrakkor 9-Tail Magma Beast (Unlicense Khovax) - Day 41+
    EliteGuardian,     // Dark Knight w/ Greatsword (CC0 Quaternius) - Day 61+
    TheQueen,          // Horned Trident Demon Queen Final Boss (CC0 Quaternius) - Day 77
    Count
};

struct MonsterClip {
    std::string name;
    float duration = 1.0f;
    bool loop = true;
    int frameCount = 0;
    int boneCount = 1;
    std::vector<float> mats; // frameCount * boneCount * 12 floats (row-major 3x4)
};

struct MonsterModel {
    std::string name;
    uint8_t boneCount = 1;
    float radius = 0.6f;
    float height = 1.8f;
    std::vector<Vec3> pivots;
    int texIdx = -1;
    GLuint vao = 0, vbo = 0, ibo = 0;
    GLsizei idxCount = 0;
    std::vector<MonsterClip> clips;

    const MonsterClip* FindClip(const char* cname) const {
        for (const auto& c : clips) if (c.name == cname) return &c;
        return clips.empty() ? nullptr : &clips[0];
    }
};

class MonsterAssetBank {
public:
    std::vector<GLuint> textures;
    std::vector<MonsterModel> models;
    bool loaded = false;

    void Destroy() {
        for (auto& m : models) {
            if (m.vao) glDeleteVertexArrays(1, &m.vao);
            if (m.vbo) glDeleteBuffers(1, &m.vbo);
            if (m.ibo) glDeleteBuffers(1, &m.ibo);
            m.vao = m.vbo = m.ibo = 0;
        }
        for (GLuint t : textures) if (t) glDeleteTextures(1, &t);
        textures.clear();
        models.clear();
        loaded = false;
    }

    bool LoadFromMemory(const uint8_t* data, size_t size) {
        Destroy();
        if (!data || size < 12 || std::memcmp(data, "MSKN", 4) != 0) return false;
        size_t off = 4;
        auto rd = [&](void* dst, size_t len) -> bool {
            if (off + len > size) return false;
            std::memcpy(dst, data + off, len);
            off += len;
            return true;
        };

        uint32_t texCount = 0;
        if (!rd(&texCount, 4) || texCount > 64) return false;
        for (uint32_t ti = 0; ti < texCount; ++ti) {
            uint16_t w = 0, h = 0;
            if (!rd(&w, 2) || !rd(&h, 2) || w == 0 || h == 0 || w > 1024 || h > 1024) return false;
            size_t bsz = size_t(w) * size_t(h) * 4;
            std::vector<uint8_t> px(bsz);
            if (!rd(px.data(), bsz)) return false;
            GLuint tex = 0;
            glGenTextures(1, &tex);
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            textures.push_back(tex);
        }

        uint32_t modelCount = 0;
        if (!rd(&modelCount, 4) || modelCount > 64) return false;
        for (uint32_t mi = 0; mi < modelCount; ++mi) {
            uint16_t nlen = 0; uint8_t bcnt = 1; float rad = 0.5f, ht = 1.8f;
            if (!rd(&nlen, 2) || !rd(&bcnt, 1) || !rd(&rad, 4) || !rd(&ht, 4)) return false;
            if (nlen == 0 || nlen > 128 || bcnt == 0 || bcnt > 46) return false;
            MonsterModel m;
            m.name.resize(nlen);
            if (!rd(m.name.data(), nlen)) return false;
            m.boneCount = bcnt;
            m.radius = rad;
            m.height = ht;
            m.pivots.resize(bcnt);
            if (!rd(m.pivots.data(), size_t(bcnt) * sizeof(Vec3))) return false;

            int32_t tIdx = -1; uint32_t nv = 0, ni = 0;
            if (!rd(&tIdx, 4) || !rd(&nv, 4) || !rd(&ni, 4)) return false;
            if (nv == 0 || nv > 65000 || ni == 0 || ni > 180000) return false;
            m.texIdx = tIdx;

            std::vector<SkinnedVertex> verts(nv);
            std::vector<uint32_t> inds(ni);
            if (!rd(verts.data(), size_t(nv) * sizeof(SkinnedVertex))) return false;
            if (!rd(inds.data(), size_t(ni) * sizeof(uint32_t))) return false;

            glGenVertexArrays(1, &m.vao);
            glGenBuffers(1, &m.vbo);
            glGenBuffers(1, &m.ibo);
            glBindVertexArray(m.vao);
            glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
            glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(SkinnedVertex), verts.data(), GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ibo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, inds.size() * sizeof(uint32_t), inds.data(), GL_STATIC_DRAW);

            const GLsizei st = sizeof(SkinnedVertex);
            glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, (void*)offsetof(SkinnedVertex, pos));
            glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, st, (void*)offsetof(SkinnedVertex, nrm));
            glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, st, (void*)offsetof(SkinnedVertex, uv));
            glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, st, (void*)offsetof(SkinnedVertex, col));
            glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_FALSE, st, (void*)offsetof(SkinnedVertex, j));
            glEnableVertexAttribArray(5); glVertexAttribPointer(5, 4, GL_UNSIGNED_BYTE, GL_TRUE, st, (void*)offsetof(SkinnedVertex, w));
            glBindVertexArray(0);
            m.idxCount = static_cast<GLsizei>(ni);

            uint8_t clipCount = 0;
            if (!rd(&clipCount, 1)) return false;
            for (uint8_t ci = 0; ci < clipCount; ++ci) {
                uint16_t clen = 0;
                if (!rd(&clen, 2) || clen == 0 || clen > 128) return false;
                MonsterClip cl;
                cl.name.resize(clen);
                if (!rd(cl.name.data(), clen)) return false;
                uint8_t lp = 1; uint16_t nf = 0;
                if (!rd(&cl.duration, 4) || !rd(&lp, 1) || !rd(&nf, 2)) return false;
                cl.loop = (lp != 0);
                cl.frameCount = nf;
                cl.boneCount = bcnt;
                size_t fFloats = size_t(nf) * size_t(bcnt) * 12;
                cl.mats.resize(fFloats);
                if (fFloats > 0 && !rd(cl.mats.data(), fFloats * sizeof(float))) return false;
                m.clips.push_back(std::move(cl));
            }
            models.push_back(std::move(m));
        }
        loaded = !models.empty();
        return loaded;
    }

    const MonsterModel* Find(const char* nm) const {
        for (const auto& m : models) if (m.name == nm) return &m;
        return nullptr;
    }

    static void SampleClip(const MonsterClip* cl, float timeSec, Mat4* outBones, int maxB) {
        if (!cl || cl->frameCount <= 0) {
            for (int b = 0; b < maxB; ++b) outBones[b] = Mat4::Identity();
            return;
        }
        float dur = std::max(0.05f, cl->duration);
        float t = cl->loop ? std::fmod(std::max(0.0f, timeSec), dur) : Clamp(timeSec, 0.0f, dur);
        float fIdx = (t / dur) * float(std::max(1, cl->frameCount - 1));
        int f0 = Clamp(int(std::floor(fIdx)), 0, cl->frameCount - 1);
        int f1 = std::min(f0 + 1, cl->frameCount - 1);
        float u = fIdx - float(f0);
        int nb = std::min(maxB, cl->boneCount);
        const float* a0 = cl->mats.data() + size_t(f0) * cl->boneCount * 12;
        const float* a1 = cl->mats.data() + size_t(f1) * cl->boneCount * 12;
        for (int b = 0; b < nb; ++b) {
            const float* p0 = a0 + b * 12;
            const float* p1 = a1 + b * 12;
            Mat4& dst = outBones[b];
            dst = Mat4::Identity();
            // Fill column-major Mat4 from row-major 3x4 affine matrix!
            dst.m[0]  = Lerp(p0[0],  p1[0],  u); dst.m[4]  = Lerp(p0[1],  p1[1],  u); dst.m[8]  = Lerp(p0[2],  p1[2],  u); dst.m[12] = Lerp(p0[3],  p1[3],  u);
            dst.m[1]  = Lerp(p0[4],  p1[4],  u); dst.m[5]  = Lerp(p0[5],  p1[5],  u); dst.m[9]  = Lerp(p0[6],  p1[6],  u); dst.m[13] = Lerp(p0[7],  p1[7],  u);
            dst.m[2]  = Lerp(p0[8],  p1[8],  u); dst.m[6]  = Lerp(p0[9],  p1[9],  u); dst.m[10] = Lerp(p0[10], p1[10], u); dst.m[14] = Lerp(p0[11], p1[11], u);
        }
    }

    static void BlendPose(const MonsterClip* clA, float tA, const MonsterClip* clB, float tB, float wB, int nb, Mat4* outBones) {
        if (!clB || wB <= 0.01f) { SampleClip(clA, tA, outBones, nb); return; }
        if (!clA || wB >= 0.99f) { SampleClip(clB, tB, outBones, nb); return; }
        Mat4 bA[46], bB[46];
        SampleClip(clA, tA, bA, nb);
        SampleClip(clB, tB, bB, nb);
        for (int b = 0; b < nb; ++b) {
            for (int k = 0; k < 16; ++k) outBones[b].m[k] = Lerp(bA[b].m[k], bB[b].m[k], wB);
        }
    }
};

// Projectile fired by Mutant / The Queen
struct MonsterBolt {
    bool active = false;
    Vec3 pos{}, vel{};
    float age = 0, life = 4.0f;
    float radius = 0.35f;
    int dmg = 10;
    Vec3 col{1.0f, 0.38f, 0.08f};
};

// Pooled Monster instance (max 24 slots, zero GC/heap allocation per frame!)
struct MonsterInst {
    bool active = false;
    int id = 0;
    MonsterKind kind = MonsterKind::Crawler;
    float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, ry = 0;
    float hp = 30.0f, maxHp = 30.0f;
    float radius = 0.65f, height = 1.6f, visualScale = 1.0f;
    float moveSpeed = 3.5f, detectRange = 22.0f, atkRange = 2.0f;
    int damage = 8;

    // Animation state machine
    enum class State : uint8_t { Idle, Walk, Run, Attack, Hit, Special, Death };
    State state = State::Idle;
    State prevState = State::Idle;
    float stateT = 0.0f, prevT = 0.0f, blendW = 1.0f;

    float atkCd = 0.0f, hitCd = 0.0f, spCd = 0.0f, sndCd = 2.0f;
    float hitFlash = 0.0f;
    float chillT = 0.0f, stunT = 0.0f, burnT = 0.0f;
    float deathTimer = 0.0f;
    float dayBurnTimer = 0.0f;
    bool burningOut = false;
    bool angry = false;
    float hoverY = 0.0f;       // Flying Horror aerial elevation
    float wanderYaw = 0.0f, aiTimer = 0.0f;
    float screamRingT = 0.0f;  // Expanding sonar FX for Screamer/Queen
    int bossPhase = 1;         // 1, 2, 3 for The Queen
    bool atkDealt = false;     // hit window flag per swing
    float lodAcc = 0.0f;
    float curSpd = 0.0f;       // smoothed horizontal movement speed
    float fearT = 0.0f;        // light-repulsion flee timer
    float turnBank = 0.0f;     // smoothed roll bank during turns
    float awayYaw = 0.0f;      // last light escape heading
};

enum class CinematicKind : uint8_t {
    None = 0,
    Day1Prologue,    // Intro storyline: stranded on cursed archipelago, 77-day mission!
    Day20Roar,       // Camera pans to Queen's Nest after distant roar
    Day21Repro,      // Queen awakens at nest surrounded by newly hatched generation
    Day41Prison,     // Ancient seal breaks, Divine Prison gate blasts open
    Day61Invasion,   // Queen calls invasion army from Nest toward base
    Day77Queen,      // Final boss leaves nest & confronts player directly
    RescueEnding     // Queen falls -> crimson flare -> helicopter lands -> rescue -> fade to black -> credits
};

struct StoryQuestInfo {
    std::string chapter;
    std::string objective;
    std::string detail;
    int nestDistM = 0;
    int prisonDistM = 0;
    bool hasBase = false;
    bool hasWeapon = false;
    bool foundNest = false;
    bool foundPrison = false;
};

struct StorySystem {
    static constexpr int kMaxMonsters = 22;
    static constexpr int kMaxBolts = 16;

    MonsterInst pool[kMaxMonsters];
    MonsterBolt bolts[kMaxBolts];
    int nextMonsterId = 1000;

    // Landmarks generated once per Story world & persisted in SaveSys
    bool landmarksReady = false;
    Vec3 nestPos{74.0f, 5.0f, 52.0f};
    Vec3 prisonPos{-66.0f, 5.0f, -54.0f};
    uint32_t storyFlags = 0; // bit0=d20, 1=d21, 2=d41, 3=d61, 4=d77, 5=cleared, 6=ending, 7=prologue, 8=baseBuilt, 9=foundNest, 10=foundPrison
    float discoveryBannerT = 0.0f;

    // Timers & Wave state
    float spawnCd = 2.0f;
    float waveBannerT = 0.0f;
    float torchToastCd = 0.0f;
    std::string waveBannerTitle, waveBannerSub;
    bool wasNight = false;
    int lastNotifiedDay = -1;

    // Cinematic & Rescue Ending state
    CinematicKind cine = CinematicKind::None;
    float cineT = 0.0f, cineDur = 0.0f;
    std::string cineTitle, cineSubtitle;

    int rescueStep = 0; // 0=none, 1=QueenFallSplit, 2=BellyPortalOpen, 3=WalkIntoPortal, 4=OutroFilmPending, 6=Done
    float rescueT = 0.0f;
    float flareH = 0.0f;  // 0..1 belly split + portal expansion progress
    float endingFade = 0.0f;
    Vec3 queenDeathPos{};
    Vec3 heliPos{}, heliLandPos{};
    float heliYaw = 0.0f, rotorAngle = 0.0f;
    float heliAudioAmt = 0.0f;

    Mulberry rng{77777u};

    void Reset() {
        for (auto& m : pool) m = MonsterInst{};
        for (auto& b : bolts) b = MonsterBolt{};
        landmarksReady = false;
        storyFlags = 0;
        spawnCd = 2.0f;
        waveBannerT = 0.0f;
        torchToastCd = 0.0f;
        wasNight = false;
        lastNotifiedDay = -1;
        cine = CinematicKind::None;
        cineT = cineDur = 0.0f;
        cineTitle.clear(); cineSubtitle.clear();
        rescueStep = 0; rescueT = 0.0f; flareH = 0.0f; endingFade = 0.0f;
        heliAudioAmt = 0.0f;
    }

    static const char* KindName(MonsterKind k) {
        switch (k) {
            case MonsterKind::Crawler:       return "Crawler";
            case MonsterKind::Runner:        return "Runner";
            case MonsterKind::Brute:         return "Brute";
            case MonsterKind::Screamer:      return "Screamer";
            case MonsterKind::ShadowStalker: return "Shadow Stalker";
            case MonsterKind::FlyingHorror:  return "Flying Horror";
            case MonsterKind::Mutant:        return "Mutant";
            case MonsterKind::EliteGuardian: return "Elite Guardian";
            case MonsterKind::TheQueen:      return "THE QUEEN";
            default:                         return "Monster";
        }
    }

    static const char* ModelKey(MonsterKind k) {
        switch (k) {
            case MonsterKind::Crawler:       return "crawler";
            case MonsterKind::Runner:        return "runner";
            case MonsterKind::Brute:         return "brute";
            case MonsterKind::Screamer:      return "screamer";
            case MonsterKind::ShadowStalker: return "stalker";
            case MonsterKind::FlyingHorror:  return "flying";
            case MonsterKind::Mutant:        return "mutant";
            case MonsterKind::EliteGuardian: return "guardian";
            case MonsterKind::TheQueen:      return "queen";
            default:                         return "crawler";
        }
    }

    static const char* ChapterName(int day) {
        if (day <= 20) return "BAB I: THE AWAKENING";
        if (day <= 40) return "BAB II: THE REPRODUCTION";
        if (day <= 60) return "BAB III: THE DIVINE PRISON";
        if (day <= 76) return "BAB IV: THE INVASION";
        return "FINAL: THE QUEEN";
    }

    static const char* ChapterDiff(int day) {
        if (day <= 20) return "Easy";
        if (day <= 40) return "Medium";
        if (day <= 60) return "Hard";
        if (day <= 76) return "Very Hard";
        return "Final Boss";
    }

    // Strict Daytime Safe Rule:
    // Day 1..76: Day phase is dayLight >= 0.42f (06:00 - ~18:05). Zero spawns & all active monsters burn/dissolve.
    // Day 77: Day remains safe until Dusk (dayLight < 0.44f or The Queen already engaged!).
    bool IsDangerNight(float dayLight, int day) const {
        if (day >= 77 && ((storyFlags & 16u) != 0u) && ((storyFlags & 32u) == 0u)) return true; // Final battle locks danger phase!
        return dayLight < 0.42f;
    }

    void EnsureLandmarks(const World& world, float spX, float spZ) {
        if (landmarksReady) return;
        auto findDry = [&](float baseAng, float targetR) -> Vec3 {
            for (float r = targetR; r <= targetR + 65.0f; r += 8.0f) {
                for (int a = 0; a < 12; ++a) {
                    float ang = baseAng + ((a % 2 == 0) ? 1.0f : -1.0f) * float(a / 2) * 0.25f;
                    float x = spX + std::cos(ang) * r;
                    float z = spZ + std::sin(ang) * r;
                    float h = world.H(x, z);
                    if (h > 1.8f && h < 18.0f) {
                        float slp = std::abs(world.H(x + 2, z) - world.H(x - 2, z)) + std::abs(world.H(x, z + 2) - world.H(x, z - 2));
                        if (slp < 2.2f) return {x, h, z};
                    }
                }
            }
            float fx = spX + std::cos(baseAng) * 52.0f, fz = spZ + std::sin(baseAng) * 52.0f;
            return {fx, std::max(0.8f, world.H(fx, fz)), fz};
        };
        nestPos = findDry(0.85f, 76.0f);
        prisonPos = findDry(-2.25f, 66.0f);
        landmarksReady = true;
    }

    MonsterInst* FindQueen() {
        for (auto& m : pool) if (m.active && m.kind == MonsterKind::TheQueen && m.state != MonsterInst::State::Death) return &m;
        return nullptr;
    }

    int CountAlive() const {
        int c = 0;
        for (const auto& m : pool) if (m.active && m.state != MonsterInst::State::Death) ++c;
        return c;
    }

    MonsterInst* SpawnMonster(MonsterKind kind, float x, float z, const World& world, int day, int diff, bool forceAngry = false) {
        int slot = -1;
        for (int i = 0; i < kMaxMonsters; ++i) {
            if (!pool[i].active) { slot = i; break; }
        }
        if (slot < 0) return nullptr;

        MonsterInst& m = pool[slot];
        m = MonsterInst{};
        m.active = true;
        m.id = nextMonsterId++;
        m.kind = kind;
        float gh = world.H(x, z);
        m.x = x; m.z = z;
        float sc = 1.0f + Clamp(float(day - 1) / 76.0f, 0.0f, 1.0f) * 0.65f + float(diff) * 0.22f;

        switch (kind) {
            case MonsterKind::Crawler:
                m.hp = m.maxHp = 22.0f * sc; m.radius = 0.68f; m.height = 0.90f; m.visualScale = 0.95f;
                m.moveSpeed = 2.65f; m.detectRange = 24.0f; m.atkRange = 1.75f; m.damage = int(6 * sc);
                break;
            case MonsterKind::Runner:
                m.hp = m.maxHp = 30.0f * sc; m.radius = 0.62f; m.height = 1.15f; m.visualScale = 1.05f;
                m.moveSpeed = 3.85f; m.detectRange = 28.0f; m.atkRange = 1.85f; m.damage = int(9 * sc);
                break;
            case MonsterKind::Brute:
                m.hp = m.maxHp = 95.0f * sc; m.radius = 1.12f; m.height = 2.75f; m.visualScale = 1.12f;
                m.moveSpeed = 2.00f; m.detectRange = 22.0f; m.atkRange = 2.75f; m.damage = int(17 * sc);
                break;
            case MonsterKind::Screamer:
                m.hp = m.maxHp = 28.0f * sc; m.radius = 0.52f; m.height = 1.92f; m.visualScale = 1.0f;
                m.moveSpeed = 2.55f; m.detectRange = 30.0f; m.atkRange = 1.9f; m.damage = int(7 * sc);
                break;
            case MonsterKind::ShadowStalker:
                m.hp = m.maxHp = 44.0f * sc; m.radius = 0.60f; m.height = 2.05f; m.visualScale = 1.05f;
                m.moveSpeed = 3.40f; m.detectRange = 32.0f; m.atkRange = 2.05f; m.damage = int(14 * sc);
                break;
            case MonsterKind::FlyingHorror:
                m.hp = m.maxHp = 26.0f * sc; m.radius = 0.65f; m.height = 1.25f; m.visualScale = 1.15f;
                m.moveSpeed = 3.55f; m.detectRange = 30.0f; m.atkRange = 2.2f; m.damage = int(10 * sc);
                m.hoverY = 2.9f;
                break;
            case MonsterKind::Mutant:
                m.hp = m.maxHp = 72.0f * sc; m.radius = 0.88f; m.height = 2.20f; m.visualScale = 1.05f;
                m.moveSpeed = 2.95f; m.detectRange = 28.0f; m.atkRange = 2.3f; m.damage = int(13 * sc);
                break;
            case MonsterKind::EliteGuardian:
                m.hp = m.maxHp = 135.0f * sc; m.radius = 0.78f; m.height = 2.45f; m.visualScale = 1.15f;
                m.moveSpeed = 2.75f; m.detectRange = 26.0f; m.atkRange = 2.65f; m.damage = int(20 * sc);
                break;
            case MonsterKind::TheQueen:
                m.hp = m.maxHp = 680.0f + float(diff) * 220.0f; m.radius = 1.45f; m.height = 4.40f; m.visualScale = 1.16f;
                m.moveSpeed = 3.15f; m.detectRange = 95.0f; m.atkRange = 3.60f; m.damage = 22 + diff * 6;
                break;
            default: break;
        }
        m.y = gh + m.hoverY;
        m.ry = rng.Next() * kTau;
        m.wanderYaw = m.ry;
        m.angry = forceAngry;
        m.sndCd = 1.5f + rng.Next() * 4.0f;
        return &m;
    }

    MonsterKind PickNightKind(int day) {
        float r = rng.Next();
        if (day <= 20) {
            return (r < 0.65f) ? MonsterKind::Crawler : MonsterKind::Runner;
        } else if (day <= 40) {
            if (r < 0.30f) return MonsterKind::Crawler;
            if (r < 0.58f) return MonsterKind::Runner;
            if (r < 0.80f) return MonsterKind::Brute;
            return MonsterKind::Screamer;
        } else if (day <= 60) {
            if (r < 0.16f) return MonsterKind::Crawler;
            if (r < 0.32f) return MonsterKind::Runner;
            if (r < 0.48f) return MonsterKind::Brute;
            if (r < 0.62f) return MonsterKind::Screamer;
            if (r < 0.76f) return MonsterKind::ShadowStalker;
            if (r < 0.89f) return MonsterKind::FlyingHorror;
            return MonsterKind::Mutant;
        } else {
            if (r < 0.12f) return MonsterKind::Runner;
            if (r < 0.28f) return MonsterKind::Brute;
            if (r < 0.40f) return MonsterKind::Screamer;
            if (r < 0.54f) return MonsterKind::ShadowStalker;
            if (r < 0.68f) return MonsterKind::FlyingHorror;
            if (r < 0.82f) return MonsterKind::Mutant;
            return MonsterKind::EliteGuardian;
        }
    }

    int NightCap(int day, int diff) const {
        if (day >= 77) return 0; // Day 77 is strictly 1v1 against The Queen!
        int base = 3 + (day / 6) + diff;
        if (day <= 20) return Clamp(base, 3, 6);
        if (day <= 40) return Clamp(base + 1, 5, 10);
        if (day <= 60) return Clamp(base + 2, 8, 13);
        return Clamp(base + 3, 11, 17);
    }

    void FireBolt(const Vec3& from, const Vec3& to, float spd, int dmg, const Vec3& col) {
        for (auto& b : bolts) {
            if (b.active) continue;
            b.active = true;
            b.pos = from;
            Vec3 d = (to - from);
            float l = std::max(0.1f, d.Len());
            b.vel = d * (spd / l);
            b.age = 0.0f; b.life = 3.2f; b.dmg = dmg; b.col = col;
            break;
        }
    }

    void StartCinematic(CinematicKind k, float dur, const std::string& title, const std::string& sub, RimbaAudio& audio, const char* sfx = nullptr) {
        cine = k;
        cineT = 0.0f;
        cineDur = dur;
        cineTitle = title;
        cineSubtitle = sub;
        if (sfx) audio.Play(sfx, 1.0f);
    }

    void SkipCinematic() {
        if (cine == CinematicKind::RescueEnding) {
            if (rescueStep >= 1 && rescueStep <= 3) {
                rescueStep = 4;
                endingFade = 1.0f;
                cine = CinematicKind::None;
                heliAudioAmt = 0.0f;
            }
            return;
        }
        if (cine != CinematicKind::None && cineT > 0.5f) {
            cine = CinematicKind::None;
        }
    }

    bool IsBlockingControls() const {
        return cine != CinematicKind::None || (rescueStep >= 1 && rescueStep <= 4);
    }

    void TriggerRescueEnding(const Vec3& qPos, const PlayerState& ps, const World& world, RimbaAudio& audio) {
        if (rescueStep > 0) return;
        // Dissolve all minion monsters dramatically upon Queen's defeat!
        for (auto& m : pool) {
            if (m.active && m.kind != MonsterKind::TheQueen && m.state != MonsterInst::State::Death) {
                m.burningOut = true; m.dayBurnTimer = 0.0f;
            }
        }
        storyFlags |= 32u;
        queenDeathPos = {qPos.x, std::max(0.4f, world.H(qPos.x, qPos.z)), qPos.z};
        rescueStep = 1;
        rescueT = 0.0f;
        flareH = 0.0f;
        endingFade = 0.0f;
        heliLandPos = queenDeathPos;
        heliPos = queenDeathPos + Vec3{0.0f, 1.55f, 0.0f};
        heliYaw = std::atan2(ps.x - queenDeathPos.x, ps.z - queenDeathPos.z);
        cine = CinematicKind::RescueEnding;
        cineTitle = "THE QUEEN TELAH KALAH!";
        cineSubtitle = "Monster Ratu tumbang... perutnya mulai retak dan bercahaya!";
        audio.Play("queen_roar", 1.0f, 0.72f);
    }

    // Build live cohesive Storyline Quest & Progression state!
    StoryQuestInfo GetQuestState(int day, float dayLight, const PlayerState& ps, const World& world, const Inventory& inv) {
        StoryQuestInfo q;
        q.chapter = ChapterName(day);
        EnsureLandmarks(world, ps.x, ps.z);

        bool hasTent = false;
        for (const auto& p : world.placed) {
            if (p.id == "tenda" || p.id == "kapal_camp") { hasTent = true; break; }
        }
        bool hasWep = inv.Count("pedang") > 0 || inv.Count("pedangB") > 0 || inv.Count("tombak") > 0 || inv.Count("busur") > 0;
        q.hasBase = hasTent || ((storyFlags & 256u) != 0u);
        q.hasWeapon = hasWep;
        q.foundNest = (storyFlags & 512u) != 0u;
        q.foundPrison = (storyFlags & 1024u) != 0u;
        q.nestDistM = int(std::round(std::hypot(nestPos.x - ps.x, nestPos.z - ps.z)));
        q.prisonDistM = int(std::round(std::hypot(prisonPos.x - ps.x, prisonPos.z - ps.z)));

        auto dirStr = [&](const Vec3& tgt) -> std::string {
            float dx = tgt.x - ps.x, dz = tgt.z - ps.z;
            std::string ns = (dz >= 0) ? "U" : "S";
            std::string ew = (dx >= 0) ? "T" : "B";
            if (std::abs(dz) > std::abs(dx) * 2.0f) return ns;
            if (std::abs(dx) > std::abs(dz) * 2.0f) return ew;
            return ns + ew;
        };

        if (rescueStep > 0 || (storyFlags & 32u)) {
            q.chapter = "EPILOG: PORTAL PULANG";
            q.objective = "Masuk ke Portal Pulang yang muncul dari perut The Queen!";
            q.detail = "Perut Monster Ratu terbelah menjadi gerbang portal pulang ke rumah.";
            return q;
        }
        if (day >= 77) {
            q.objective = (storyFlags & 16u) ? "Kalahkan THE QUEEN untuk menyalakan suar!"
                                             : "Persiapan Final: Perbaiki zirah, makan & tunggu senja Hari 77!";
            q.detail = "Pertarungan terakhir menentukan apakah kamu bisa keluar dari pulau.";
            return q;
        }
        if (day >= 61) {
            q.objective = "Tahan invasi Elite Guardian (Sisa " + std::to_string(std::max(1, 77 - day)) + " hari ke Boss)";
            q.detail = "The Queen memanggil pasukannya tiap malam untuk menghancurkan kemahmu.";
            return q;
        }
        if (day >= 41) {
            if (!q.foundPrison) {
                q.objective = "Periksa reruntuhan Penjara Kuno (" + std::to_string(q.prisonDistM) + "m " + dirStr(prisonPos) + ")";
                q.detail = "Segel kuno hancur di Hari 41! Waspadai Mutant & Flying Horror.";
            } else {
                q.objective = "Perkuat zirah & Busur Panah hadapi Mutant (" + std::to_string(41 <= day ? 61 - day : 20) + " hari ke Invasi)";
                q.detail = "Makhluk tersegel berkeliaran tiap malam hingga The Queen menyerbu.";
            }
            return q;
        }
        if (day >= 21) {
            if (!q.foundPrison && day >= 26) {
                q.objective = "Selidiki getaran Penjara Kuno (" + std::to_string(q.prisonDistM) + "m " + dirStr(prisonPos) + ")";
                q.detail = "Jarak Penjara: " + std::to_string(q.prisonDistM) + "m. Runner & Brute memburu di malam hari.";
            } else {
                q.objective = "Buat Pedang/Tombak & bertahan dari Brute & Screamer";
                q.detail = "The Queen telah bangun & melahirkan ras monster yang lebih buas.";
            }
            return q;
        }
        // Bab I (Day 1..20)
        if (!hasTent) {
            q.objective = "Bangun Tenda di tempat aman (tebang kayu & serat)";
            q.detail = "Langkah 1 Alur Cerita: Siapkan tempat tidur & respawn sebelum malam.";
        } else if (!hasWep) {
            q.objective = "Buat senjata (Pedang/Tombak/Busur) untuk malam hari";
            q.detail = "Langkah 2: Monster hanya menyerang malam hari — siap siaga saat siang!";
        } else if (!q.foundNest && day >= 5) {
            q.objective = "Lacak sumber getaran Sarang Ratu (" + std::to_string(q.nestDistM) + "m " + dirStr(nestPos) + ")";
            q.detail = "Peta menunjuk sarang misterius di pulau. Hati-hati saat malam!";
        } else {
            q.objective = "Bertahan & kumpulkan bekal hingga Hari ke-20 (Saat ini H-" + std::to_string(day) + ")";
            q.detail = "Tunggu perkembangan dari Sarang Ratu; kumpulkan besi, batu, & makanan.";
        }
        return q;
    }

    // Check milestones for Day 1, 20, 21, 41, 61, 77 & world exploration triggers
    void CheckMilestones(int day, float dayLight, bool storyEnabled, const PlayerState& ps, const World& world, const Inventory& inv, RimbaAudio& audio, std::string& outToast) {
        if (!storyEnabled || cine != CinematicKind::None || rescueStep > 0) return;
        EnsureLandmarks(world, ps.x, ps.z);

        // Day 1 Opening Prologue Story Intro!
        if (day == 1 && !(storyFlags & 128u)) {
            storyFlags |= 128u;
            StartCinematic(CinematicKind::Day1Prologue, 4.8f,
                "PROLOG · TERDAMPAR DI DUNIA LOSTBOY",
                "Tersedot portal dapur! Bertahanlah 77 hari & kalahkan The Queen!", audio, "horn");
            return;
        }

        // Dynamic World Exploration & Base Milestones (so plot connects to player exploration!)
        if (!(storyFlags & 256u)) {
            for (const auto& p : world.placed) {
                if (p.id == "tenda" || p.id == "kapal_camp") {
                    storyFlags |= 256u;
                    outToast = "ALUR CERITA: Kemah berdiri! Sekarang buat senjata & bersiap hadapi malam.";
                    audio.Play("catch", 0.72f);
                    break;
                }
            }
        }
        float dNest = std::hypot(ps.x - nestPos.x, ps.z - nestPos.z);
        if (!(storyFlags & 512u) && dNest < 22.0f) {
            storyFlags |= 512u;
            waveBannerT = 4.6f;
            waveBannerTitle = "PENEMUAN · SARANG THE QUEEN";
            waveBannerSub = "Tentakel gelap & hawa panas terasa dari sarang induk monster!";
            audio.Play("queen_roar", 0.55f, 0.85f);
        }
        float dPris = std::hypot(ps.x - prisonPos.x, ps.z - prisonPos.z);
        if (!(storyFlags & 1024u) && dPris < 22.0f) {
            storyFlags |= 1024u;
            waveBannerT = 4.6f;
            waveBannerTitle = "PENEMUAN · PENJARA KUNO";
            waveBannerSub = (day < 41) ? "Segel batu masih menahan makhluk purba di dalamnya..."
                                       : "Gerbang besi penjara telah hancur terbuka!";
            audio.Play("seal_break", 0.50f, 1.05f);
        }
        (void)inv;

        if (day != lastNotifiedDay) {
            lastNotifiedDay = day;
            waveBannerT = 4.6f;
            char b[64];
            std::snprintf(b, sizeof(b), "DAY %02d / 77", std::max(1, std::min(77, day)));
            waveBannerTitle = b;
            waveBannerSub = (day >= 77 && dayLight >= 0.52f)
                ? "SIANG AMAN TERAKHIR — THE QUEEN MENYERBU SAAT SENJA!"
                : (std::string(ChapterName(day)) + " (" + ChapterDiff(day) + ")");
        }

        if (day == 20 && !(storyFlags & 1u)) {
            storyFlags |= 1u;
            StartCinematic(CinematicKind::Day20Roar, 6.2f,
                "HARI KE-20 · SUARA DARI KEJAUHAN",
                "Raungan dahsyat menggema dari Sarang Misterius milik The Queen...", audio, "queen_roar");
        } else if (day == 21 && !(storyFlags & 2u)) {
            storyFlags |= 2u;
            // Show newly hatched crawlers & runners near Nest for visual drama!
            SpawnMonster(MonsterKind::Crawler, nestPos.x + 3.2f, nestPos.z + 2.5f, world, day, 1);
            SpawnMonster(MonsterKind::Runner,  nestPos.x - 3.5f, nestPos.z + 2.2f, world, day, 1);
            StartCinematic(CinematicKind::Day21Repro, 7.0f,
                "HARI KE-21 · THE REPRODUCTION",
                "The Queen terbangun dan melahirkan generasi monster baru!", audio, "queen_roar");
        } else if (day == 41 && !(storyFlags & 4u)) {
            storyFlags |= 4u;
            SpawnMonster(MonsterKind::Mutant,        prisonPos.x + 2.5f, prisonPos.z + 3.0f, world, day, 1);
            SpawnMonster(MonsterKind::ShadowStalker, prisonPos.x - 2.8f, prisonPos.z + 2.2f, world, day, 1);
            StartCinematic(CinematicKind::Day41Prison, 7.2f,
                "HARI KE-41 · THE DIVINE PRISON",
                "Segel penjara kuno hancur! Monster tersegel mulai berhamburan keluar!", audio, "seal_break");
        } else if (day == 61 && !(storyFlags & 8u)) {
            storyFlags |= 8u;
            SpawnMonster(MonsterKind::EliteGuardian, nestPos.x + 3.8f, nestPos.z - 2.2f, world, day, 1);
            SpawnMonster(MonsterKind::Brute,         nestPos.x - 3.2f, nestPos.z - 2.6f, world, day, 1);
            StartCinematic(CinematicKind::Day61Invasion, 7.2f,
                "HARI KE-61 · THE INVASION",
                "The Queen memanggil seluruh pasukannya untuk menyerbu pulau ini!", audio, "queen_roar");
        } else if (day >= 77 && dayLight < 0.52f && !(storyFlags & 16u)) {
            storyFlags |= 16u;
            for (auto& m : pool) if (m.active && m.kind != MonsterKind::TheQueen) m.active = false;
            // Spawn Final Boss The Queen ~24m ahead of player on dry ground!
            float qx = ps.x + 18.0f, qz = ps.z + 14.0f;
            if (world.H(qx, qz) < 0.8f) { qx = nestPos.x; qz = nestPos.z + 4.0f; }
            SpawnMonster(MonsterKind::TheQueen, qx, qz, world, 77, 1, true);
            StartCinematic(CinematicKind::Day77Queen, 7.8f,
                "HARI KE-77 · THE QUEEN",
                "The Queen meninggalkan sarangnya! Pertarungan terakhir untuk pulang dimulai!", audio, "queen_roar");
        }
    }

    // Main simulation step: returns player hurt damage this frame + optional HUD toast
    int Step(float dt, PlayerState& ps, World& world, const Inventory& inv, float dayLight, int day, int diff,
             bool storyEnabled, RimbaAudio& audio, std::string& outToast, const MonsterAssetBank* assetBank = nullptr) {
        if (waveBannerT > 0.0f) waveBannerT = std::max(0.0f, waveBannerT - dt);
        if (torchToastCd > 0.0f) torchToastCd = std::max(0.0f, torchToastCd - dt);

        if (!storyEnabled) {
            for (auto& m : pool) m.active = false;
            return 0;
        }

        CheckMilestones(day, dayLight, true, ps, world, inv, audio, outToast);

        // Advance Belly-Split Return Portal Ending sequence!
        if (rescueStep > 0 && rescueStep < 4) {
            rotorAngle += dt * 4.5f;
            rescueT += dt;
            heliAudioAmt = 0.0f;
            if (rescueStep == 1) { // Queen falls & abdomen crack glows
                flareH = Clamp01(rescueT / 3.0f) * 0.35f;
                if (rescueT >= 3.0f) {
                    rescueStep = 2; rescueT = 0.0f;
                    audio.Play("seal_break", 1.0f, 0.85f);
                    audio.Play("flare", 0.9f);
                    cineTitle = "PERUT RATU TERBELAH MENJADI PORTAL!";
                    cineSubtitle = "Retakan energi dari tubuh The Queen terbuka lebar menjadi Portal Pulang...";
                }
            } else if (rescueStep == 2) { // Belly splits wide into swirling return portal
                flareH = 0.35f + 0.65f * Clamp01(rescueT / 2.2f);
                if (rescueT >= 3.4f) {
                    rescueStep = 3; rescueT = 0.0f;
                    cineTitle = "GERBANG MENUJU RUMAH TERBUKA";
                    cineSubtitle = "Kakek berjalan melangkah masuk ke dalam pusaran portal pulang!";
                }
            } else if (rescueStep == 3) { // Player walks into Queen's split belly portal & fades to Outro Home film!
                flareH = 1.0f;
                Vec3 toP = queenDeathPos - Vec3{ps.x, ps.y, ps.z};
                float d = std::hypot(toP.x, toP.z);
                if (d > 1.05f) {
                    ps.ry = std::atan2(toP.x, toP.z);
                    float sp = std::min(3.4f, d * 1.4f + 1.2f);
                    ps.x += (toP.x / d) * sp * dt;
                    ps.z += (toP.z / d) * sp * dt;
                    ps.y = world.H(ps.x, ps.z);
                }
                endingFade = Clamp01((rescueT - 2.0f) / 1.8f);
                if (rescueT >= 3.9f) {
                    rescueStep = 4; // main.cpp intercepts 4 -> launches OutroHome 3D film!
                    rescueT = 0.0f;
                    endingFade = 1.0f;
                    cine = CinematicKind::None;
                    audio.Play("catch", 0.85f);
                }
            }
            for (auto& m : pool) {
                if (m.active && m.kind == MonsterKind::TheQueen && m.state == MonsterInst::State::Death) {
                    m.stateT += dt;
                }
            }
            return 0;
        }

        // Advance Story Cinematic (Day 20/21/41/61/77)
        if (cine != CinematicKind::None) {
            cineT += dt;
            for (auto& m : pool) {
                if (m.active) m.stateT += dt;
            }
            if (cineT >= cineDur) {
                cine = CinematicKind::None;
            }
            return 0;
        }

        bool nightNow = IsDangerNight(dayLight, day);
        if (nightNow != wasNight) {
            wasNight = nightNow;
            waveBannerT = 3.8f;
            if (nightNow) {
                waveBannerTitle = day >= 77 ? "MALAM KE-77 · FINAL BATTLE!" : ("MALAM HARI KE-" + std::to_string(day));
                waveBannerSub = day >= 77 ? "Kalahkan The Queen untuk bertahan hidup!" : "FASE BAHAYA · Monster bermunculan dari kegelapan";
            } else {
                waveBannerTitle = "FAJAR TIBA · SIANG AMAN";
                waveBannerSub = "Monster mundur terkena cahaya siang. Kumpulkan resource & bersiaplah!";
            }
        }

        // Spawn logic: STRICTLY NIGHTTIME ONLY (and no regular minions on Day 77 — Queen solo fight!)
        if (nightNow && day < 77) {
            spawnCd -= dt;
            if (spawnCd <= 0.0f) {
                spawnCd = day >= 61 ? 2.4f : (day >= 21 ? 3.2f : 4.2f);
                int cap = NightCap(day, diff);
                if (CountAlive() < cap) {
                    for (int tr = 0; tr < 6; ++tr) {
                        float ang = rng.Next() * kTau;
                        float dist = 17.0f + rng.Next() * 20.0f;
                        float sx = ps.x + std::cos(ang) * dist;
                        float sz = ps.z + std::sin(ang) * dist;
                        float h = world.H(sx, sz);
                        if (h < 0.7f) continue;
                        if (world.TentNear(sx, sz) > 0.5f) continue;
                        MonsterKind k = PickNightKind(day);
                        SpawnMonster(k, sx, sz, world, day, diff, (day >= 61));
                        break;
                    }
                }
            }
        }

        int hurtDmg = 0;
        float sneakF = ps.sneak ? 0.55f : 1.0f;

        // Update Boss & Pool AI
        for (int i = 0; i < kMaxMonsters; ++i) {
            MonsterInst& m = pool[i];
            if (!m.active) continue;

            if (m.state == MonsterInst::State::Death) {
                m.stateT += dt;
                m.deathTimer += dt;
                if (m.deathTimer >= (m.kind == MonsterKind::TheQueen ? 8.0f : 3.2f)) {
                    m.active = false;
                }
                continue;
            }

            // Daytime vanishes EVERY monster; Day 77 vanishes all non-Queen monsters for pure 1v1 Boss Duel
            if ((!nightNow || (day >= 77 && m.kind != MonsterKind::TheQueen)) && !m.burningOut) {
                m.burningOut = true;
                m.dayBurnTimer = 0.0f;
            }
            if (m.burningOut) {
                m.dayBurnTimer += dt;
                m.hitFlash = 0.25f;
                if (m.dayBurnTimer >= 1.35f) {
                    m.active = false;
                    continue;
                }
            }

            float dxP = ps.x - m.x, dzP = ps.z - m.z;
            float pd = std::hypot(dxP, dzP);

            // Despawn far non-boss monsters cleanly to save CPU
            if (m.kind != MonsterKind::TheQueen && pd > 72.0f) {
                m.active = false;
                continue;
            }

            if (m.atkCd > 0) m.atkCd = std::max(0.0f, m.atkCd - dt);
            if (m.hitCd > 0) m.hitCd = std::max(0.0f, m.hitCd - dt);
            if (m.spCd > 0) m.spCd = std::max(0.0f, m.spCd - dt);
            if (m.fearT > 0) m.fearT = std::max(0.0f, m.fearT - dt);
            if (m.hitFlash > 0) m.hitFlash = std::max(0.0f, m.hitFlash - dt);
            if (m.chillT > 0) m.chillT = std::max(0.0f, m.chillT - dt);
            if (m.stunT > 0) m.stunT = std::max(0.0f, m.stunT - dt);
            if (m.burnT > 0) {
                m.burnT = std::max(0.0f, m.burnT - dt);
                m.hp -= 2.5f * dt;
                if (world.embers.size() < 240 && rng.Next() < dt * 14.0f) {
                    world.embers.push_back({{m.x + (rng.Next()-0.5f)*0.5f, m.y + 0.5f + rng.Next()*m.height*0.65f, m.z + (rng.Next()-0.5f)*0.5f},
                                            {(rng.Next()-0.5f)*0.5f, 1.0f + rng.Next()*0.9f, (rng.Next()-0.5f)*0.5f},
                                            0, 0.42f, 0.11f, {1.0f, 0.48f, 0.12f, 0.95f}});
                }
                if (m.hp <= 0.0f) {
                    std::string burnDummy;
                    m.burnT = 0.0f;
                    DamageMonster(m, 1.0f, 0.0f, 0.0f, ps, world, audio, burnDummy);
                    continue;
                }
            }
            if (m.screamRingT > 0) m.screamRingT = std::max(0.0f, m.screamRingT - dt * 1.4f);
            m.sndCd -= dt;
            if (m.blendW < 1.0f) m.blendW = std::min(1.0f, m.blendW + dt * 6.5f);

            // Distance AI LOD: skip full AI updates when far away
            bool aiStep = true;
            if (pd > 36.0f && m.kind != MonsterKind::TheQueen) {
                m.lodAcc += dt;
                if (m.lodAcc < 0.22f) aiStep = false;
                else m.lodAcc = 0.0f;
            }

            auto setState = [&](MonsterInst::State s) {
                if (m.state != s) {
                    m.prevState = m.state; m.prevT = m.stateT;
                    m.state = s; m.stateT = 0.0f; m.blendW = 0.0f; m.atkDealt = false;
                }
            };

            // Ambient sounds
            if (m.sndCd <= 0.0f && pd < 30.0f) {
                m.sndCd = 4.5f + rng.Next() * 6.5f;
                const char* skey = "mob_brute";
                if (m.kind == MonsterKind::Crawler) skey = "mob_crawler";
                else if (m.kind == MonsterKind::Runner) skey = "mob_runner";
                else if (m.kind == MonsterKind::ShadowStalker) skey = "mob_ghost";
                else if (m.kind == MonsterKind::FlyingHorror) skey = "mob_bat";
                else if (m.kind == MonsterKind::Screamer) skey = "screamer_scream";
                else if (m.kind == MonsterKind::TheQueen) skey = "queen_roar";
                audio.Play3D(skey, pd, 32.0f, m.kind == MonsterKind::TheQueen ? 1.0f : 0.72f);
            }

            bool inAttackOrHit = (m.state == MonsterInst::State::Attack || m.state == MonsterInst::State::Hit || m.state == MonsterInst::State::Special);
            const MonsterModel* mdClip = assetBank ? assetBank->Find(ModelKey(m.kind)) : nullptr;
            const MonsterClip* activeClip = mdClip ? mdClip->FindClip(ClipForState(m.state)) : nullptr;
            float clipDur = activeClip ? std::max(0.35f, activeClip->duration) : 0.85f;
            float animRate = 1.0f;
            if (m.state == MonsterInst::State::Walk || m.state == MonsterInst::State::Run) {
                float spRatio = m.curSpd / std::max(0.6f, m.moveSpeed * 0.80f);
                animRate = (m.kind == MonsterKind::FlyingHorror) ? std::max(1.0f, spRatio) : Clamp(spRatio, 0.72f, 1.38f);
            } else if (inAttackOrHit) {
                animRate = (m.kind == MonsterKind::TheQueen && m.state == MonsterInst::State::Hit) ? 2.4f : 1.05f;
            }
            m.stateT += dt * animRate;
            m.prevT += dt;

            // Boss phase tracking (pure 1v1 Boss power-up without summoning extra minions!)
            if (m.kind == MonsterKind::TheQueen) {
                float rhp = m.hp / std::max(1.0f, m.maxHp);
                int newPh = (rhp > 0.66f) ? 1 : (rhp > 0.33f ? 2 : 3);
                if (newPh != m.bossPhase) {
                    m.bossPhase = newPh;
                    audio.Play("queen_roar", 1.0f, newPh == 3 ? 1.15f : 0.92f);
                    outToast = "THE QUEEN MEMASUKI FASE " + std::to_string(newPh) + "!";
                }
            }

            float hitRecover = (m.kind == MonsterKind::TheQueen) ? 0.18f : std::max(0.45f, clipDur * 0.92f);
            if (m.state == MonsterInst::State::Hit && m.stateT >= hitRecover) setState(MonsterInst::State::Idle);
            if ((m.state == MonsterInst::State::Attack || m.state == MonsterInst::State::Special) && m.stateT >= std::max(0.68f, clipDur * 0.94f)) setState(MonsterInst::State::Idle);

            // Apply attack damage synced to strike peak of Attack clip
            if (m.state == MonsterInst::State::Attack && !m.atkDealt && m.stateT >= std::min(0.46f, clipDur * 0.42f)) {
                m.atkDealt = true;
                if (pd <= m.atkRange + 0.95f && ps.hp > 0 && !ps.creative && ps.boatIdx < 0 && !ps.sl) {
                    hurtDmg += m.damage;
                }
            }

            // Knockback velocity integration
            m.x += m.vx * dt; m.z += m.vz * dt;
            m.vx *= std::max(0.0f, 1.0f - dt * 8.0f);
            m.vz *= std::max(0.0f, 1.0f - dt * 8.0f);

            // Light Fear check (torches held in hand, placed burning torches, lanterns, & campfires)
            std::string heldId = inv.HeldId();
            bool hasHeldLight = (ps.boatIdx < 0 && !ps.diving && (heldId == "obor" || heldId == "lentera"));
            float heldLightR = (heldId == "lentera") ? 8.8f : 7.5f;
            float lightExtraR = (m.kind == MonsterKind::ShadowStalker) ? 2.2f : 0.0f;
            float lightScaleR = (m.kind == MonsterKind::Brute || m.kind == MonsterKind::EliteGuardian) ? 0.80f : 1.0f;
            Vec3 threatLight{}; float threatR = 0.0f; bool fromHeld = false;
            bool inBrightLight = (m.kind != MonsterKind::TheQueen) && !m.burningOut &&
                FindBrightLightSource(world, m.x, m.z, {ps.x, ps.y, ps.z}, hasHeldLight, heldLightR,
                                      lightExtraR, lightScaleR, threatLight, threatR, fromHeld);

            float prevRy = m.ry;
            float frameSpd = 0.0f;
            if (inBrightLight) {
                bool firstFright = (m.fearT <= 0.15f);
                m.fearT = 1.65f;
                m.angry = false;
                m.awayYaw = std::atan2(m.x - threatLight.x, m.z - threatLight.z);
                if (firstFright) {
                    m.hitFlash = 0.18f;
                    setState(MonsterInst::State::Hit);
                    if (fromHeld && torchToastCd <= 0.0f) {
                        torchToastCd = 10.0f;
                        outToast = "Cahaya obor membuat monster takut & mundur!";
                    }
                }
                if (m.kind == MonsterKind::ShadowStalker) {
                    float ld = std::hypot(m.x - threatLight.x, m.z - threatLight.z);
                    if (ld < threatR * 0.52f) {
                        m.hp -= 2.8f * dt;
                        m.hitFlash = 0.14f;
                        if (m.hp <= 0.0f) {
                            m.hp = 0.0f;
                            m.prevState = m.state; m.prevT = m.stateT;
                            m.state = MonsterInst::State::Death; m.stateT = 0.0f; m.blendW = 0.0f; m.deathTimer = 0.0f;
                            audio.Play3D("mob_ghost", pd, 30.0f, 0.9f);
                            continue;
                        }
                    }
                }
            }

            if (m.stunT > 0.0f && !m.burningOut) {
                frameSpd = 0.0f;
                if (m.state == MonsterInst::State::Run || m.state == MonsterInst::State::Walk || m.state == MonsterInst::State::Attack) {
                    setState(MonsterInst::State::Idle);
                }
            } else if (m.fearT > 0.0f && !m.burningOut) {
                float escSp = m.moveSpeed * 1.15f;
                m.ry += WrapAngle(m.awayYaw - m.ry) * std::min(1.0f, dt * 9.5f);
                m.x += std::sin(m.awayYaw) * escSp * dt;
                m.z += std::cos(m.awayYaw) * escSp * dt;
                frameSpd = escSp;
                if (m.state != MonsterInst::State::Hit) setState(MonsterInst::State::Run);
            } else if (!inAttackOrHit && aiStep && !m.burningOut) {
                float effDetect = m.detectRange * sneakF;
                if (m.angry) effDetect = std::max(effDetect, 34.0f);
                bool canTarget = (pd < effDetect) && ps.hp > 0 && !ps.creative && !ps.sl;

                if (canTarget) {
                    m.angry = true;
                    float tgtYaw = std::atan2(dxP, dzP);
                    m.ry += WrapAngle(tgtYaw - m.ry) * std::min(1.0f, dt * 7.5f);

                    // Unique per-monster abilities!
                    if (m.kind == MonsterKind::Screamer && m.spCd <= 0.0f && pd > 3.5f && pd < 19.0f) {
                        m.spCd = 11.5f;
                        m.screamRingT = 1.0f;
                        setState(MonsterInst::State::Special);
                        audio.Play3D("screamer_scream", pd, 38.0f, 0.95f);
                        outToast = "Screamer berteriak memanggil kawanan monster!";
                        if (CountAlive() < NightCap(day, diff) + 2) {
                            SpawnMonster(MonsterKind::Crawler, m.x + (rng.Next()-0.5f)*5.0f, m.z + (rng.Next()-0.5f)*5.0f, world, day, diff, true);
                        }
                    } else if ((m.kind == MonsterKind::Mutant || m.kind == MonsterKind::TheQueen) && m.spCd <= 0.0f && pd > 4.5f && pd < 18.0f) {
                        m.spCd = (m.kind == MonsterKind::TheQueen) ? (m.bossPhase == 3 ? 4.2f : 6.0f) : 7.5f;
                        setState(MonsterInst::State::Special);
                        Vec3 from{m.x, m.y + m.height * 0.65f, m.z};
                        Vec3 tgt{ps.x, ps.y + 1.05f, ps.z};
                        FireBolt(from, tgt, 16.0f, m.kind == MonsterKind::TheQueen ? 16 : 11,
                                 m.kind == MonsterKind::TheQueen ? Vec3{1.0f, 0.14f, 0.22f} : Vec3{1.0f, 0.52f, 0.10f});
                        if (m.kind == MonsterKind::TheQueen && m.bossPhase >= 2) {
                            FireBolt(from, tgt + Vec3{1.8f, 0, -1.2f}, 15.0f, 14, {1.0f, 0.14f, 0.22f});
                            FireBolt(from, tgt + Vec3{-1.8f, 0, 1.2f}, 15.0f, 14, {1.0f, 0.14f, 0.22f});
                        }
                        audio.Play3D(m.kind == MonsterKind::TheQueen ? "queen_roar" : "mob_brute", pd, 38.0f, 0.9f);
                    } else if (m.kind == MonsterKind::Brute && m.spCd <= 0.0f && pd < 3.4f) {
                        m.spCd = 7.0f;
                        m.screamRingT = 1.0f;
                        setState(MonsterInst::State::Special);
                        if (pd < 3.4f && !ps.creative && ps.boatIdx < 0) hurtDmg += int(float(m.damage) * 1.25f);
                        audio.Play3D("mob_brute", pd, 30.0f, 0.95f);
                    } else if (pd <= m.atkRange && m.atkCd <= 0.0f && ps.boatIdx < 0) {
                        m.atkCd = (m.kind == MonsterKind::Runner || m.kind == MonsterKind::Crawler) ? 1.25f : 1.65f;
                        setState(MonsterInst::State::Attack);
                        audio.Play3D("zombie_attack", pd, 26.0f, 0.85f);
                    } else if (pd > m.atkRange * 0.92f) {
                        float chillMul = (m.chillT > 0.0f) ? ((m.kind == MonsterKind::TheQueen) ? 0.78f : 0.52f) : 1.0f;
                        float sp = m.moveSpeed * chillMul * (m.kind == MonsterKind::TheQueen && m.bossPhase >= 2 ? 1.18f : 1.0f);
                        if (m.kind == MonsterKind::FlyingHorror) {
                            float targetH = (pd < 5.2f) ? 1.15f : 3.0f;
                            m.hoverY += (targetH - m.hoverY) * std::min(1.0f, dt * 3.5f);
                        }
                        float moveYaw = tgtYaw;
                        if (m.kind == MonsterKind::ShadowStalker && pd > 3.2f && pd < 10.0f) {
                            moveYaw += 0.52f * std::sin(m.aiTimer + float(m.id));
                        }
                        m.x += std::sin(moveYaw) * sp * dt;
                        m.z += std::cos(moveYaw) * sp * dt;
                        frameSpd = sp;
                        setState(MonsterInst::State::Run);
                    } else {
                        // Circle-strafe smoothly while attack cooldown recovers so monster stays alive instead of freezing!
                        float strafeYaw = tgtYaw + ((m.id % 2 == 0) ? 1.35f : -1.35f);
                        float sp = m.moveSpeed * 0.42f;
                        m.x += std::sin(strafeYaw) * sp * dt;
                        m.z += std::cos(strafeYaw) * sp * dt;
                        frameSpd = sp;
                        setState(MonsterInst::State::Walk);
                    }
                } else {
                    m.angry = false;
                    m.aiTimer -= dt;
                    if (m.aiTimer <= 0.0f) {
                        m.aiTimer = 2.0f + rng.Next() * 3.5f;
                        m.wanderYaw += (rng.Next() - 0.5f) * 2.2f;
                    }
                    float sp = m.moveSpeed * 0.46f;
                    m.ry += WrapAngle(m.wanderYaw - m.ry) * std::min(1.0f, dt * 4.0f);
                    m.x += std::sin(m.wanderYaw) * sp * dt;
                    m.z += std::cos(m.wanderYaw) * sp * dt;
                    frameSpd = sp;
                    setState(MonsterInst::State::Walk);
                }
            }
            m.curSpd += (frameSpd - m.curSpd) * std::min(1.0f, dt * 9.0f);
            float yawRate = WrapAngle(m.ry - prevRy) / std::max(0.005f, dt);
            m.turnBank += (Clamp(yawRate * 0.07f, -0.26f, 0.26f) - m.turnBank) * std::min(1.0f, dt * 8.0f);

            // Ground lock & keep out of deep water (except FlyingHorror hovering over surface)
            float gh = world.H(m.x, m.z);
            if (m.kind != MonsterKind::FlyingHorror && gh < -0.25f) {
                // Steer gently back toward player / land
                m.x += (ps.x - m.x) * dt * 1.5f;
                m.z += (ps.z - m.z) * dt * 1.5f;
                gh = world.H(m.x, m.z);
            }
            m.y = std::max(gh, -0.35f) + m.hoverY;
        }

        // Update active monster projectiles
        for (auto& b : bolts) {
            if (!b.active) continue;
            b.age += dt;
            b.pos += b.vel * dt;
            if (b.age >= b.life || b.pos.y <= world.H(b.pos.x, b.pos.z)) {
                b.active = false;
                continue;
            }
            float pd2 = (b.pos.x - ps.x)*(b.pos.x - ps.x) + (b.pos.z - ps.z)*(b.pos.z - ps.z);
            if (pd2 < 0.72f && b.pos.y >= ps.y && b.pos.y <= ps.y + 1.85f) {
                b.active = false;
                if (!ps.creative && ps.boatIdx < 0 && !ps.sl) hurtDmg += b.dmg;
            }
        }

        // Push monsters gently apart so they never stack cleanly into 1 silhouette
        for (int a = 0; a < kMaxMonsters; ++a) {
            if (!pool[a].active || pool[a].state == MonsterInst::State::Death) continue;
            for (int b = a + 1; b < kMaxMonsters; ++b) {
                if (!pool[b].active || pool[b].state == MonsterInst::State::Death) continue;
                float dx = pool[b].x - pool[a].x, dz = pool[b].z - pool[a].z;
                float minD = pool[a].radius + pool[b].radius;
                float d2 = dx*dx + dz*dz;
                if (d2 > 1e-4f && d2 < minD * minD) {
                    float d = std::sqrt(d2), pen = (minD - d) * 0.45f;
                    pool[a].x -= (dx / d) * pen; pool[a].z -= (dz / d) * pen;
                    pool[b].x += (dx / d) * pen; pool[b].z += (dz / d) * pen;
                }
            }
        }
        return hurtDmg;
    }

    MonsterInst* FindTarget(const Vec3& pos, const Vec2& fwd, float maxDist) {
        MonsterInst* best = nullptr;
        float bestSc = 1e9f;
        for (auto& m : pool) {
            if (!m.active || m.state == MonsterInst::State::Death) continue;
            float dx = m.x - pos.x, dz = m.z - pos.z;
            float d = std::hypot(dx, dz);
            if (d > maxDist + m.radius) continue;
            float dot = (d < 0.4f) ? 1.0f : (dx * fwd.x + dz * fwd.y) / d;
            if (d > 1.2f && dot < 0.15f) continue;
            float sc = d - dot * 1.4f;
            if (sc < bestSc) { bestSc = sc; best = &m; }
        }
        return best;
    }

    bool DamageMonster(MonsterInst& m, float dmg, float kbX, float kbZ, const PlayerState& ps,
                       World& world, RimbaAudio& audio, std::string& outToast) {
        if (!m.active || m.state == MonsterInst::State::Death) return false;
        m.hp -= dmg;
        m.hitFlash = 0.28f;
        m.angry = true;
        float kbScale = (m.kind == MonsterKind::TheQueen) ? 0.95f : (m.kind == MonsterKind::Brute ? 2.2f : 5.5f);
        m.vx += kbX * kbScale;
        m.vz += kbZ * kbScale;
        audio.Play("hit");

        if (m.hp <= 0.0f) {
            m.hp = 0.0f;
            m.prevState = m.state; m.prevT = m.stateT;
            m.state = MonsterInst::State::Death; m.stateT = 0.0f; m.blendW = 0.0f; m.deathTimer = 0.0f;
            audio.Play(m.kind == MonsterKind::TheQueen ? "queen_roar" : "mob_die", 0.95f);

            Vec3 dp{m.x, std::max(0.2f, world.H(m.x, m.z)) + 0.55f, m.z};
            if (m.kind == MonsterKind::Crawler) world.SpawnDrop("serat", 2, dp, {0, 3.0f, 0});
            else if (m.kind == MonsterKind::Runner) world.SpawnDrop("kulit", 2, dp, {0, 3.0f, 0});
            else if (m.kind == MonsterKind::Brute || m.kind == MonsterKind::EliteGuardian) world.SpawnDrop("besi", 2, dp, {0, 3.0f, 0});
            else world.SpawnDrop("busuk", 2, dp, {0, 3.0f, 0});

            if (m.kind == MonsterKind::TheQueen) {
                TriggerRescueEnding({m.x, m.y, m.z}, ps, world, audio);
            } else {
                outToast = std::string(KindName(m.kind)) + " dikalahkan!";
            }
            return true;
        }

        if (m.hitCd <= 0.0f) {
            bool isBoss = (m.kind == MonsterKind::TheQueen);
            bool bossMidSwing = isBoss && (m.state == MonsterInst::State::Attack || m.state == MonsterInst::State::Special);
            m.hitCd = isBoss ? 2.4f : 0.45f;
            if (!bossMidSwing) {
                m.prevState = m.state; m.prevT = m.stateT;
                m.state = MonsterInst::State::Hit; m.stateT = 0.0f; m.blendW = 0.0f;
            }
            audio.Play("mob_hurt", 0.85f);
        }
        return false;
    }

    static const char* ClipForState(MonsterInst::State s) {
        switch (s) {
            case MonsterInst::State::Walk:    return "walk";
            case MonsterInst::State::Run:     return "run";
            case MonsterInst::State::Attack:  return "attack";
            case MonsterInst::State::Hit:     return "hit";
            case MonsterInst::State::Special: return "special";
            case MonsterInst::State::Death:   return "death";
            default:                          return "idle";
        }
    }

    template <typename DrawCubeFn, typename DrawSkinnedFn>
    void RenderAll(const MonsterAssetBank& bank, const Frustum& fr, float now, int day, bool shadowPass,
                   DrawCubeFn&& drawCube, DrawSkinnedFn&& drawSkinned) const {
        if (!bank.loaded) return;

        // 1. Landmarks: Queen's Nest & Divine Prison Gate!
        if (landmarksReady) {
            if (const MonsterModel* nest = bank.Find("nest_gate")) {
                if (shadowPass || fr.SphereVisible(nestPos + Vec3{0, 2.2f, 0}, 6.0f)) {
                    Mat4 bm[46];
                    MonsterAssetBank::SampleClip(nest->FindClip("idle"), now * 0.75f, bm, nest->boneCount);
                    GLuint tx = (nest->texIdx >= 0 && nest->texIdx < int(bank.textures.size())) ? bank.textures[nest->texIdx] : 0;
                    float glow = (day >= 20) ? (0.28f + 0.14f * std::sin(now * 2.5f)) : 0.08f;
                    drawSkinned(nest->vao, nest->idxCount, tx, Mat4::TRS(nestPos, {0,0,0,1}, {1.25f, 1.25f, 1.25f}),
                                bm, nest->boneCount, Vec4{0.9f, 0.78f, 0.82f, 1.0f}, Vec3{glow, glow * 0.14f, glow * 0.25f});
                }
            }
            if (const MonsterModel* arch = bank.Find("prison_arch")) {
                if (shadowPass || fr.SphereVisible(prisonPos + Vec3{0, 2.2f, 0}, 6.0f)) {
                    Mat4 idB[1] = {Mat4::Identity()};
                    drawSkinned(arch->vao, arch->idxCount, 0, Mat4::TRS(prisonPos, {0,0,0,1}, {1.15f, 1.15f, 1.15f}),
                                idB, 1, Vec4{0.34f, 0.36f, 0.44f, 1.0f}, Vec3{0.05f, 0.08f, 0.14f});
                    if (const MonsterModel* bars = bank.Find("prison_bars")) {
                        bool open = (day >= 41) || ((storyFlags & 4u) != 0u);
                        Quat bq = open ? Quat::AxisAngle({0, 1, 0}, 1.35f) * Quat::AxisAngle({1, 0, 0}, 0.22f) : Quat{0,0,0,1};
                        Vec3 bOff = open ? Vec3{-1.8f, 0.0f, 1.5f} : Vec3{0, 0, 0};
                        float sealEm = open ? 0.04f : (0.35f + 0.2f * std::sin(now * 3.0f));
                        drawSkinned(bars->vao, bars->idxCount, 0, Mat4::TRS(prisonPos + bOff, bq, {1.05f, 1.05f, 1.05f}),
                                    idB, 1, Vec4{0.25f, 0.28f, 0.36f, 1.0f}, Vec3{sealEm * 0.2f, sealEm * 0.65f, sealEm});
                    }
                }
            }
        }

        // 2. Active Monsters from Pool
        for (const auto& m : pool) {
            if (!m.active) continue;
            if (!shadowPass && !fr.SphereVisible({m.x, m.y + m.height * 0.5f, m.z}, m.radius + 2.4f)) continue;
            const MonsterModel* md = bank.Find(ModelKey(m.kind));
            if (!md || !md->vao) continue;

            Mat4 bones[46];
            const MonsterClip* cA = md->FindClip(ClipForState(m.state));
            const MonsterClip* cB = md->FindClip(ClipForState(m.prevState));
            MonsterAssetBank::BlendPose(cB, m.prevT, cA, m.stateT, m.blendW, md->boneCount, bones);

            GLuint tx = (md->texIdx >= 0 && md->texIdx < int(bank.textures.size())) ? bank.textures[md->texIdx] : 0;
            Vec4 tint{1.0f, 1.0f, 1.0f, 1.0f};
            Vec3 em{0, 0, 0};
            if (m.kind == MonsterKind::ShadowStalker) { tint = {0.35f, 0.30f, 0.45f, 1.0f}; em = {0.14f, 0.06f, 0.28f}; }
            else if (m.kind == MonsterKind::Mutant) { em = {0.22f, 0.07f, 0.01f}; }
            else if (m.kind == MonsterKind::EliteGuardian) { em = {0.16f, 0.03f, 0.08f}; }
            else if (m.kind == MonsterKind::TheQueen) {
                float p = (m.bossPhase == 3) ? (0.45f + 0.25f * std::sin(now * 8.0f)) : (m.bossPhase == 2 ? 0.26f : 0.14f);
                tint = {1.0f, m.bossPhase == 3 ? 0.72f : 0.88f, 0.88f, 1.0f};
                em = {p, p * 0.08f, p * 0.12f};
            }
            if (m.chillT > 0.0f) { tint = {0.68f, 0.92f, 1.38f, 1.0f}; em += Vec3{0.06f, 0.24f, 0.42f}; }
            if (m.stunT > 0.0f)  { tint = {1.35f, 1.12f, 0.58f, 1.0f}; em += Vec3{0.34f, 0.22f, 0.04f}; }
            if (m.burnT > 0.0f)  { em += Vec3{0.48f, 0.18f, 0.04f}; }
            if (m.hitFlash > 0.0f) { em += Vec3{0.65f, 0.25f, 0.20f}; }
            if (m.burningOut) { tint = {1.0f, 0.55f, 0.20f, 1.0f}; em += Vec3{0.8f, 0.4f, 0.1f}; }

            // Species-tuned secondary organic motion layered smoothly atop skeletal keyframes
            float stride = Clamp01(m.curSpd / std::max(0.5f, m.moveSpeed));
            float phase = now * ((m.state == MonsterInst::State::Run) ? 9.5f : 6.2f) + float(m.id) * 1.7f;
            float yBob = 0.0f, pitch = 0.0f, roll = m.turnBank;
            float sc = m.visualScale * (m.burningOut ? std::max(0.05f, 1.0f - m.dayBurnTimer * 0.75f) : 1.0f);
            float scY = sc, scXZ = sc;

            if (m.state != MonsterInst::State::Death) {
                if (m.kind == MonsterKind::ShadowStalker) {
                    yBob = 0.24f + std::sin(now * 2.8f + m.id) * 0.14f;
                    pitch = 0.14f * stride + std::cos(now * 2.2f + m.id) * 0.05f;
                    roll += std::sin(now * 2.4f + m.id) * (0.09f + 0.07f * stride);
                } else if (m.kind == MonsterKind::FlyingHorror) {
                    yBob = std::sin(now * 5.2f + m.id) * 0.18f;
                    pitch = (m.state == MonsterInst::State::Attack) ? 0.34f : (0.12f * stride + std::cos(now * 4.5f) * 0.06f);
                    roll += std::sin(now * 3.2f + m.id) * 0.22f * stride;
                } else if (m.kind == MonsterKind::Crawler) {
                    yBob = std::abs(std::sin(phase)) * 0.05f * stride;
                    roll += std::sin(phase) * 0.08f * stride;
                    if (m.state == MonsterInst::State::Attack) {
                        float w = std::sin(std::min(kPi, m.stateT * 4.5f));
                        pitch = (m.stateT < 0.3f) ? -0.24f * w : 0.20f * w;
                    }
                } else if (m.kind == MonsterKind::Runner || m.kind == MonsterKind::Mutant) {
                    yBob = std::abs(std::sin(phase)) * 0.09f * stride;
                    pitch = std::sin(phase) * 0.11f * stride;
                    if (m.state == MonsterInst::State::Attack) {
                        float uA = std::min(1.0f, m.stateT / 0.7f);
                        pitch += (uA < 0.4f ? -0.20f : 0.28f) * std::sin(uA * kPi);
                    }
                } else if (m.kind == MonsterKind::Brute || m.kind == MonsterKind::TheQueen || m.kind == MonsterKind::EliteGuardian) {
                    yBob = std::abs(std::sin(phase * 0.8f)) * (m.kind == MonsterKind::TheQueen ? 0.12f : 0.06f) * stride;
                    roll += std::cos(phase * 0.8f) * 0.05f * stride;
                    if (m.state == MonsterInst::State::Idle) {
                        float breath = 1.0f + 0.025f * std::sin(now * 2.2f + m.id);
                        scY *= breath; scXZ *= (2.0f - breath);
                    }
                } else {
                    yBob = std::abs(std::sin(phase)) * 0.045f * stride;
                    roll += std::sin(phase * 0.5f) * 0.06f;
                }
                if (m.state == MonsterInst::State::Hit) {
                    float f = std::sin(std::min(kPi, m.stateT * 6.5f));
                    pitch -= 0.26f * f;
                }
            }

            Quat q = Quat::AxisAngle({0, 1, 0}, m.ry)
                   * Quat::AxisAngle({1, 0, 0}, pitch)
                   * Quat::AxisAngle({0, 0, 1}, roll);
            Mat4 mMat = Mat4::TRS({m.x, m.y + yBob, m.z}, q, {scXZ, scY, scXZ});
            drawSkinned(md->vao, md->idxCount, tx, mMat, bones, md->boneCount, tint, em);

            // Screamer/Brute sonic wave indicator
            if (!shadowPass && m.screamRingT > 0.01f) {
                float r = (1.0f - m.screamRingT) * 10.0f + 0.8f;
                drawCube(Mat4::TRS({m.x, m.y + 0.25f, m.z}, {0,0,0,1}, {r, 0.08f, r}),
                         Vec4{1.0f, 0.18f, 0.18f, 0.7f}, true);
            }
        }

        // 3. Projectiles (Magma / Queen Bolts)
        if (!shadowPass) {
            for (const auto& b : bolts) {
                if (!b.active) continue;
                drawCube(Mat4::TRS(b.pos, Quat::AxisAngle({0.5f, 1, 0.3f}, now * 8.0f), {0.42f, 0.42f, 0.42f}),
                         Vec4{b.col.x, b.col.y, b.col.z, 1.0f}, true);
            }
        }

        // 4. Queen Belly-Split Ending Portal Visuals!
        if (!shadowPass && rescueStep >= 1 && rescueStep <= 3) {
            float openU = Clamp01(flareH);
            float faceYaw = heliYaw;
            float rx = std::cos(faceYaw), rz = -std::sin(faceYaw);
            Vec3 baseP = queenDeathPos + Vec3{0.0f, 1.45f, 0.0f};
            Quat qFace = Quat::AxisAngle({0, 1, 0}, faceYaw);

            // Split Queen belly shell halves opening to left & right
            float spread = 0.30f + openU * 1.15f;
            for (int side = -1; side <= 1; side += 2) {
                Vec3 hp = queenDeathPos + Vec3{rx * spread * float(side), 0.72f + openU * 0.25f, rz * spread * float(side)};
                Quat hq = qFace * Quat::AxisAngle({0, 0, 1}, float(side) * (-0.25f - openU * 0.55f));
                drawCube(Mat4::TRS(hp, hq, {0.58f, 1.25f, 0.75f}), Vec4{0.26f, 0.05f, 0.12f, 0.95f}, false);
                drawCube(Mat4::TRS(hp + Vec3{-rx * 0.18f * float(side), 0.0f, -rz * 0.18f * float(side)}, hq, {0.16f, 1.18f, 0.55f}),
                         Vec4{1.0f, 0.18f, 0.35f, 0.85f}, true);
            }

            // Glowing Belly Crack Beam during step 1, expanding into Swirling Dimensional Return Portal in step 2-3!
            float pRad = 0.35f + openU * 1.35f;
            drawCube(Mat4::TRS(baseP, qFace, {0.22f + openU * 0.9f, 0.9f + openU * 2.2f, 0.22f}),
                     Vec4{0.35f, 0.88f, 1.0f, 0.78f}, true);

            if (rescueStep >= 2) {
                // Outer & inner counter-rotating glowing Portal rings
                for (int k = 0; k < 12; ++k) {
                    float ang = (float(k) / 12.0f) * kTau + now * 2.6f;
                    Vec3 off = qFace.Rotate({std::cos(ang) * pRad * 0.88f, std::sin(ang) * pRad * 1.22f, 0.0f});
                    Quat rq = qFace * Quat::AxisAngle({0, 0, 1}, ang);
                    drawCube(Mat4::TRS(baseP + off, rq, {0.26f, 0.52f, 0.24f}),
                             (k % 2 == 0) ? Vec4{0.20f, 0.88f, 1.0f, 0.92f} : Vec4{0.85f, 0.28f, 1.0f, 0.92f}, true);
                }
                for (int k = 0; k < 8; ++k) {
                    float ang = -(float(k) / 8.0f) * kTau - now * 4.2f;
                    Vec3 off = qFace.Rotate({std::cos(ang) * pRad * 0.45f, std::sin(ang) * pRad * 0.65f, 0.08f});
                    Quat rq = qFace * Quat::AxisAngle({0, 0, 1}, ang);
                    drawCube(Mat4::TRS(baseP + off, rq, {0.20f, 0.38f, 0.18f}), Vec4{1.0f, 0.92f, 0.55f, 0.95f}, true);
                }
                // Swirling vortex core + upward portal beam
                drawCube(Mat4::TRS(baseP, qFace * Quat::AxisAngle({0, 0, 1}, now * 5.0f), {pRad * 0.75f, pRad * 1.05f, 0.18f}),
                         Vec4{0.55f, 0.95f, 1.0f, 0.86f}, true);
                drawCube(Mat4::TRS(baseP + Vec3{0, 8.0f, 0}, qFace * Quat::AxisAngle({0, 1, 0}, now * 2.0f), {0.45f, 16.0f, 0.45f}),
                         Vec4{0.35f, 0.78f, 1.0f, 0.36f}, true);
            }
        }
    }
};

} // namespace rimba
