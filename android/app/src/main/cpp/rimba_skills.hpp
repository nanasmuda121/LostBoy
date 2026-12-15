#pragma once
#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include "rimba_world.hpp"
#include "rimba_audio.hpp"
#include "rimba_player_boat.hpp"
#include "rimba_entities.hpp"
#include "rimba_monsters.hpp"
#include "rimba_meshes.hpp"
#include "rimba_shaders.hpp"
#include "rimba_textures.hpp"
#include <GLES3/gl3.h>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>

namespace rimba {

enum class SkillElem : uint8_t {
    Anemo = 0, // Barehand / Angin
    Pyro,      // Pedang / Obor / Api
    Electro,   // Tombak / Petir
    Cryo,      // Busur / Es
    Geo,       // Kapak & Beliung / Batu-Zamrud
    Hydro      // Berenang / Air
};

struct SkillMeta {
    SkillElem elem;
    const char* elemName;
    const char* skillName;
    const char* burstName;
    const char* skillIcon;
    const char* burstIcon;
    Vec4 col;
    Vec4 coreCol;
    float skillCd;
    float burstCd;
};

inline const SkillMeta& GetSkillMeta(SkillElem el) {
    static const SkillMeta kMeta[6] = {
        {SkillElem::Anemo,   "ANEMO",   "Tinju Topan",       "Angin Puyuh",    "skill_anemo",   "burst_anemo",
         {0.22f, 0.96f, 0.74f, 1.0f}, {0.86f, 1.00f, 0.94f, 1.0f}, 5.0f, 13.0f},
        {SkillElem::Pyro,    "PYRO",    "Tebasan Api",       "Pilar Fajar",    "skill_pyro",    "burst_pyro",
         {1.00f, 0.36f, 0.12f, 1.0f}, {1.00f, 0.92f, 0.56f, 1.0f}, 6.0f, 14.0f},
        {SkillElem::Electro, "ELECTRO", "Terjang Halilintar","Tombak Badai",   "skill_electro", "burst_electro",
         {0.70f, 0.34f, 1.00f, 1.0f}, {0.86f, 0.96f, 1.00f, 1.0f}, 5.5f, 14.0f},
        {SkillElem::Cryo,    "CRYO",    "Hujan Panah Es",    "Bintang Jatuh",  "skill_cryo",    "burst_cryo",
         {0.34f, 0.88f, 1.00f, 1.0f}, {0.92f, 0.99f, 1.00f, 1.0f}, 6.0f, 14.0f},
        {SkillElem::Geo,     "GEO",     "Benteng Zamrud",    "Meteor Langit",  "skill_geo",     "burst_geo",
         {1.00f, 0.72f, 0.18f, 1.0f}, {1.00f, 0.96f, 0.72f, 1.0f}, 7.0f, 15.0f},
        {SkillElem::Hydro,   "HYDRO",   "Terjang Ombak",     "Angin Puyuh",    "skill_hydro",   "burst_anemo",
         {0.18f, 0.74f, 1.00f, 1.0f}, {0.84f, 0.98f, 1.00f, 1.0f}, 4.5f, 13.0f},
    };
    return kMeta[std::min(5, int(el))];
}

struct SkillHUDInfo {
    SkillElem elem = SkillElem::Anemo;
    float skillCd = 0.0f, skillMaxCd = 5.0f;
    float burstCd = 0.0f, burstMaxCd = 13.0f;
    float energy = 100.0f;
    float shieldHp = 0.0f, shieldMaxHp = 50.0f;
    float infuseT = 0.0f;
    SkillElem infuseElem = SkillElem::Anemo;
    float skillFlashT = 0.0f, burstFlashT = 0.0f, burstReadyFlashT = 0.0f;
    std::string skillIcon = "skill_anemo", burstIcon = "burst_anemo";
    std::string elemName = "ANEMO", skillName = "Tinju Topan", burstName = "Angin Puyuh";
    Vec4 accentCol{0.22f, 0.96f, 0.74f, 1.0f};
    Vec4 infuseCol{0.22f, 0.96f, 0.74f, 1.0f};
};

class SkillSystem {
public:
    struct SkillVfx {
        enum class Shape : uint8_t { Disc = 0, Crescent, Pillar, Orb, CubeBeam };
        Shape shape = Shape::Disc;
        Vec3 pos{}, vel{};
        Vec3 rotDeg{}, spinVelDeg{};
        Vec3 scale0{1, 1, 1}, scale1{1, 1, 1};
        Vec4 col{1, 1, 1, 1}, coreCol{1, 1, 1, 1};
        float age = 0.0f, life = 0.6f;
        int shaderMode = 0; // 0=ring, 1=crescent, 2=vortex, 3=orb, 4=beam
    };

    struct SkillProj {
        enum class Kind : uint8_t {
            PyroWave = 0, CryoArrow, StarfallDomain, GeoMeteor,
            AnemoTornado, DelayedPhoenix, DelayedPlunge
        };
        Kind kind = Kind::PyroWave;
        Vec3 pos{}, vel{};
        float radius = 2.0f, damage = 16.0f;
        float age = 0.0f, life = 1.0f, tickCd = 0.0f;
        float ry = 0.0f;
        bool triggered = false;
        std::vector<int> hitEntIds, hitMobIds;
    };

    struct EnergyOrb {
        Vec3 pos{}, vel{};
        Vec4 col{1, 1, 1, 1};
        float amount = 7.0f, age = 0.0f, life = 3.5f;
    };

    float energy = 100.0f;
    float skillCd = 0.0f, skillMaxCd = 5.0f;
    float burstCd = 0.0f, burstMaxCd = 13.0f;
    float shieldHp = 0.0f, shieldMaxHp = 50.0f, shieldT = 0.0f;
    float infuseT = 0.0f;
    SkillElem infuseElem = SkillElem::Anemo;
    float skillFlashT = 0.0f, burstFlashT = 0.0f, burstReadyFlashT = 0.0f;
    float plungeImmuneT = 0.0f, burstIFrameT = 0.0f;

    // Camera impact juice exported cleanly to LostBoyApp
    float camShakeT = 0.0f, camShakeAmp = 0.0f;
    float camZoomPunch = 0.0f;
    float fxLightPower = 0.0f;
    Vec3 fxLightPos{}, fxLightCol{1.0f, 0.65f, 0.25f};

    std::vector<SkillVfx> vfx;
    std::vector<SkillProj> projs;
    std::vector<EnergyOrb> orbs;
    Mulberry rng{42429u};

    static SkillElem ElemForWeapon(const std::string& heldId, bool swimming) {
        if (swimming) return SkillElem::Hydro;
        if (heldId == "pedang" || heldId == "pedangB" || heldId == "pedang_api" || heldId == "obor" || heldId == "lentera") return SkillElem::Pyro;
        if (heldId == "tombak" || heldId == "tombak_petir") return SkillElem::Electro;
        if (heldId == "busur" || heldId == "crossbow") return SkillElem::Cryo;
        if (heldId == "kapak" || heldId == "beliung" || heldId == "kapak_perang") return SkillElem::Geo;
        return SkillElem::Anemo;
    }

    void ResetForWorld() {
        energy = 100.0f;
        skillCd = 0.0f; burstCd = 0.0f;
        shieldHp = 0.0f; shieldT = 0.0f;
        infuseT = 0.0f; plungeImmuneT = 0.0f; burstIFrameT = 0.0f;
        skillFlashT = burstFlashT = burstReadyFlashT = 0.0f;
        camShakeT = camShakeAmp = camZoomPunch = 0.0f;
        fxLightPower = 0.0f;
        vfx.clear(); projs.clear(); orbs.clear();
    }

    SkillHUDInfo BuildHUDInfo(const std::string& heldId, bool swimming) const {
        SkillElem el = ElemForWeapon(heldId, swimming);
        const auto& m = GetSkillMeta(el);
        SkillHUDInfo info;
        info.elem = el;
        info.skillCd = skillCd;
        info.skillMaxCd = std::max(0.5f, skillMaxCd);
        info.burstCd = burstCd;
        info.burstMaxCd = std::max(1.0f, burstMaxCd);
        info.energy = energy;
        info.shieldHp = shieldHp;
        info.shieldMaxHp = shieldMaxHp;
        info.infuseT = infuseT;
        info.infuseElem = infuseElem;
        info.skillFlashT = skillFlashT;
        info.burstFlashT = burstFlashT;
        info.burstReadyFlashT = burstReadyFlashT;
        info.skillIcon = m.skillIcon;
        info.burstIcon = m.burstIcon;
        info.elemName = m.elemName;
        info.skillName = m.skillName;
        info.burstName = m.burstName;
        info.accentCol = m.col;
        info.infuseCol = GetSkillMeta(infuseElem).col;
        return info;
    }

    int AbsorbShieldDamage(int rawDmg, PlayerState& ps, RimbaAudio& audio) {
        if (shieldHp <= 0.0f || rawDmg <= 0) return rawDmg;
        float used = std::min(shieldHp, float(rawDmg));
        shieldHp -= used;
        int rem = std::max(0, int(std::ceil(float(rawDmg) - used)));
        const auto& gm = GetSkillMeta(SkillElem::Geo);
        SpawnRing({ps.x, ps.y + 0.45f, ps.z}, 1.0f, 2.2f, 0.35f, gm.col, gm.coreCol, 0.0f);
        if (shieldHp <= 0.0f) {
            shieldHp = 0.0f; shieldT = 0.0f;
            audio.Play("seal_break", 0.55f, 1.35f);
        } else {
            audio.Play("hit", 0.55f, 1.45f);
        }
        return rem;
    }

    void AddEnergy(float amt, RimbaAudio& audio) {
        bool wasFull = (energy >= 99.9f);
        energy = Clamp(energy + amt, 0.0f, 100.0f);
        if (!wasFull && energy >= 99.9f) {
            burstReadyFlashT = 0.85f;
            audio.Play("burst_ready", 0.88f);
        }
    }

    void SpawnOrbs(const Vec3& at, SkillElem el, int count, float perOrbEnergy) {
        const auto& gm = GetSkillMeta(el);
        for (int i = 0; i < count && orbs.size() < 28; ++i) {
            float a = rng.Next() * kTau;
            float sp = 1.6f + rng.Next() * 2.0f;
            orbs.push_back({at + Vec3{0, 0.75f, 0}, {std::cos(a) * sp, 3.2f + rng.Next() * 2.0f, std::sin(a) * sp},
                            gm.col, perOrbEnergy, 0.0f, 3.6f});
        }
    }

    void EmitWorldSparks(World& world, const Vec3& center, SkillElem el, int count, float spd, float sz = 0.14f) {
        const auto& gm = GetSkillMeta(el);
        for (int i = 0; i < count && world.embers.size() < 260; ++i) {
            float a = rng.Next() * kTau;
            float s = (0.35f + 0.65f * rng.Next()) * spd;
            float vy = (0.25f + 0.85f * rng.Next()) * spd * 0.75f;
            Vec4 c = LerpColor(gm.col, gm.coreCol, rng.Next() * 0.55f);
            world.embers.push_back({center + Vec3{(rng.Next()-0.5f)*0.5f, rng.Next()*0.4f, (rng.Next()-0.5f)*0.5f},
                                    {std::cos(a)*s, vy, std::sin(a)*s}, 0.0f, 0.38f + rng.Next()*0.38f, sz, c});
        }
    }

    void SpawnRing(const Vec3& pos, float r0, float r1, float life, const Vec4& col, const Vec4& coreCol, float spinDeg = 90.0f) {
        if (vfx.size() >= 64) vfx.erase(vfx.begin());
        vfx.push_back({SkillVfx::Shape::Disc, pos, {}, {0, rng.Next()*360.0f, 0}, {0, spinDeg, 0},
                       {r0, 1.0f, r0}, {r1, 1.0f, r1}, col, coreCol, 0.0f, life, 0});
    }

    void SpawnCrescent(const Vec3& pos, float yawDeg, float rollDeg, float pitchDeg, float sc0, float sc1, float life,
                       const Vec4& col, const Vec4& coreCol, const Vec3& vel = {}) {
        if (vfx.size() >= 64) vfx.erase(vfx.begin());
        vfx.push_back({SkillVfx::Shape::Crescent, pos, vel, {pitchDeg, yawDeg, rollDeg}, {0, 0, 0},
                       {sc0, sc0, sc0}, {sc1, sc1, sc1}, col, coreCol, 0.0f, life, 1});
    }

    void SpawnPillar(const Vec3& pos, float rad0, float h0, float rad1, float h1, float life,
                     const Vec4& col, const Vec4& coreCol, float spinY = 320.0f, const Vec3& vel = {}) {
        if (vfx.size() >= 64) vfx.erase(vfx.begin());
        vfx.push_back({SkillVfx::Shape::Pillar, pos, vel, {0, rng.Next()*360.0f, 0}, {0, spinY, 0},
                       {rad0, h0, rad0}, {rad1, h1, rad1}, col, coreCol, 0.0f, life, 2});
    }

    void SpawnOrbVfx(const Vec3& pos, float r0, float r1, float life, const Vec4& col, const Vec4& coreCol, const Vec3& vel = {}) {
        if (vfx.size() >= 64) vfx.erase(vfx.begin());
        vfx.push_back({SkillVfx::Shape::Orb, pos, vel, {0, 0, 0}, {18.0f, 80.0f, 0},
                       {r0, r0, r0}, {r1, r1, r1}, col, coreCol, 0.0f, life, 3});
    }

    void SpawnLightningBolt(const Vec3& groundPos, float height, const Vec4& col, const Vec4& coreCol, float life = 0.28f) {
        Vec3 cur = groundPos + Vec3{0, height, 0};
        const int segs = 6;
        for (int i = 0; i < segs; ++i) {
            float f = float(i + 1) / float(segs);
            Vec3 nxt = Lerp(groundPos + Vec3{0, height, 0}, groundPos, f);
            if (i + 1 < segs) {
                nxt.x += (rng.Next() - 0.5f) * 1.25f;
                nxt.z += (rng.Next() - 0.5f) * 1.25f;
            }
            Vec3 mid = (cur + nxt) * 0.5f;
            Vec3 d = nxt - cur;
            float len = std::max(0.1f, d.Len());
            float yawD = std::atan2(d.x, d.z) * kRad2Deg;
            float pitchD = std::asin(Clamp(-d.y / len, -1.0f, 1.0f)) * kRad2Deg;
            if (vfx.size() >= 64) vfx.erase(vfx.begin());
            vfx.push_back({SkillVfx::Shape::CubeBeam, mid, {}, {pitchD, yawD, 0}, {},
                           {0.11f, 0.11f, len * 1.06f}, {0.03f, 0.03f, len * 1.06f}, col, coreCol, 0.0f, life, 4});
            cur = nxt;
        }
    }

    // Called from main.cpp on normal swing/hit to emit Genshin slash trails & build Burst Energy
    void OnNormalSwing(const PlayerState& ps, const std::string& heldId, int comboStep) {
        if (ps.boatIdx >= 0 || ps.sl > 0.0f || ps.sw) return;
        bool isMeleeTool = (heldId == "pedang" || heldId == "pedangB" || heldId == "pedang_api" ||
                            heldId == "tombak" || heldId == "tombak_petir" ||
                            heldId == "kapak" || heldId == "beliung" || heldId == "kapak_perang");
        if (!isMeleeTool && infuseT <= 0.0f) return;

        SkillElem el = (infuseT > 0.0f) ? infuseElem : ElemForWeapon(heldId, false);
        const auto& gm = GetSkillMeta(el);
        float yawD = ps.ry * kRad2Deg;
        float rollD = ((comboStep % 3) == 0) ? -18.0f : ((comboStep % 3) == 1 ? 20.0f : 4.0f);
        float sc = (infuseT > 0.0f) ? 1.15f : 0.78f;
        Vec3 arcPos = {ps.x + std::sin(ps.ry) * 0.35f, ps.y + 1.12f, ps.z + std::cos(ps.ry) * 0.35f};
        SpawnCrescent(arcPos, yawD, rollD, 0.0f, sc * 0.85f, sc * 1.25f, 0.24f, gm.col, gm.coreCol);
    }

    void OnNormalEnemyHit(const Vec3& hitPos, const std::string& heldId, bool killed, World& world, RimbaAudio& audio) {
        SkillElem el = (infuseT > 0.0f) ? infuseElem : ElemForWeapon(heldId, false);
        bool fastCharge = (heldId == "tombak_petir" || heldId == "pedang_api");
        SpawnOrbs(hitPos, el, killed ? 2 : 1, (killed ? 8.0f : 6.0f) + (fastCharge ? 3.5f : 0.0f));
        if (infuseT > 0.0f) {
            EmitWorldSparks(world, hitPos + Vec3{0, 0.85f, 0}, el, 8, 4.2f, 0.11f);
            audio.Play("orb_collect", 0.55f);
        }
    }

    // Visual impact confirmation ring & sparks for arrow/bolt tracers (bright crimson-gold on hit, cool slate dust on miss)
    void SpawnArrowImpact(const Vec3& pos, bool hitEnemy, bool isCrossbow, World& world) {
        if (hitEnemy) {
            Vec4 col  = isCrossbow ? Vec4{0.32f, 0.92f, 1.00f, 0.98f} : Vec4{1.00f, 0.34f, 0.16f, 0.98f};
            Vec4 core = isCrossbow ? Vec4{0.92f, 0.98f, 1.00f, 1.00f} : Vec4{1.00f, 0.95f, 0.62f, 1.00f};
            SpawnOrbVfx(pos, 0.14f, isCrossbow ? 0.72f : 0.56f, 0.24f, col, core);
            SpawnRing(pos, 0.18f, isCrossbow ? 1.45f : 1.15f, 0.32f, col, core, 260.0f);
            for (int k = 0; k < (isCrossbow ? 12 : 8) && world.embers.size() < 260; ++k) {
                float a = rng.Next() * kTau;
                float sp = 2.4f + rng.Next() * 3.8f;
                world.embers.push_back({pos, {std::cos(a) * sp, 1.2f + rng.Next() * 2.4f, std::sin(a) * sp},
                                        0.0f, 0.28f + rng.Next() * 0.18f, 0.085f, col});
            }
        } else {
            Vec4 col{0.78f, 0.84f, 0.92f, 0.55f}, core{0.92f, 0.96f, 1.0f, 0.70f};
            SpawnRing(pos + Vec3{0, 0.04f, 0}, 0.08f, 0.52f, 0.22f, col, core, 90.0f);
            for (int k = 0; k < 4 && world.smoke.size() < 48; ++k) {
                float a = rng.Next() * kTau;
                world.smoke.push_back({pos + Vec3{0, 0.06f, 0}, {std::cos(a) * 0.9f, 0.8f + rng.Next() * 0.6f, std::sin(a) * 0.9f},
                                       0.0f, 0.38f, 0.16f, {0.82f, 0.82f, 0.84f, 0.45f}});
            }
        }
    }

    // Move player safely in substeps for dashes / backsteps without phasing into obstacles or boats
    static void DashPlayerSafely(PlayerState& ps, World& world, float dx, float dz) {
        const int steps = 8;
        float sx = dx / float(steps), sz = dz / float(steps);
        for (int i = 0; i < steps; ++i) {
            if (world.CanOccupy(ps.x + sx, ps.z + sz, ps.y)) { ps.x += sx; ps.z += sz; }
            else if (world.CanOccupy(ps.x + sx, ps.z, ps.y)) { ps.x += sx; }
            else if (world.CanOccupy(ps.x, ps.z + sz, ps.y)) { ps.z += sz; }
            else break;
        }
        float gy = world.Ground(ps.x, ps.z, ps.y);
        if (!ps.air && !ps.sw) ps.y = std::max(gy, ps.y);
    }

    // Apply elemental damage uniformly across WorldEntity mobs (Zombies + nearby untamed wildlife) and Story Monsters
    int ApplyElementalAoE(const Vec3& center, float radius, float dmg, float kbMag, SkillElem el,
                          bool hitAllAnimals, float arcFwdDotMin, const Vec2& fwd,
                          PlayerState& ps, World& world, EntityManager& entities, StorySystem& story,
                          RimbaAudio& audio, bool storyActive, std::string& outToast,
                          std::vector<int>* skipEntIds = nullptr, std::vector<int>* skipMobIds = nullptr) {
        int hits = 0;
        const auto& gm = GetSkillMeta(el);
        for (auto& e : entities.list) {
            if (e.dead || e.mounted || e.leashed || e.hitched || e.boatIdx >= 0) continue;
            if (!hitAllAnimals && e.type != EntityType::Zombie) continue;
            if (skipEntIds && std::find(skipEntIds->begin(), skipEntIds->end(), e.id) != skipEntIds->end()) continue;

            float dx = e.x - center.x, dz = e.z - center.z;
            float d = std::hypot(dx, dz);
            if (d > radius + e.radius) continue;
            if (arcFwdDotMin > -0.99f && d > 0.7f) {
                float dot = (dx * fwd.x + dz * fwd.y) / d;
                if (dot < arcFwdDotMin) continue;
            }
            if (skipEntIds) skipEntIds->push_back(e.id);
            float invL = 1.0f / std::max(0.15f, d);
            float kbx = (d > 0.05f ? dx * invL : fwd.x) * kbMag;
            float kbz = (d > 0.05f ? dz * invL : fwd.y) * kbMag;
            if (el == SkillElem::Pyro) { e.burnT = std::max(e.burnT, 2.5f); e.burning = true; }
            else if (el == SkillElem::Cryo) { e.chillT = std::max(e.chillT, 3.2f); }
            else if (el == SkillElem::Geo) { e.stunT = std::max(e.stunT, 2.0f); }
            else if (el == SkillElem::Electro) { e.stunT = std::max(e.stunT, 0.75f); }
            std::string et;
            bool killed = entities.DamageEntity(e, dmg, (el == SkillElem::Anemo && kbMag < 0.0f) ? 0.0f : kbx, (el == SkillElem::Anemo && kbMag < 0.0f) ? 0.0f : kbz, world, audio, et);
            if (el == SkillElem::Anemo && kbMag < 0.0f) {
                // Pull inward cleanly toward tornado vortex center
                e.vx += (center.x - e.x) * 2.4f;
                e.vz += (center.z - e.z) * 2.4f;
            }
            if (!et.empty() && outToast.empty()) outToast = et;
            SpawnOrbs({e.x, e.y + 0.6f, e.z}, el, killed ? 2 : 1, killed ? 8.0f : 7.0f);
            EmitWorldSparks(world, {e.x, e.y + 0.8f, e.z}, el, 8, 4.5f, 0.12f);
            hits++;
        }

        if (storyActive) {
            for (auto& m : story.pool) {
                if (!m.active || m.state == MonsterInst::State::Death) continue;
                if (skipMobIds && std::find(skipMobIds->begin(), skipMobIds->end(), m.id) != skipMobIds->end()) continue;
                float dx = m.x - center.x, dz = m.z - center.z;
                float d = std::hypot(dx, dz);
                if (d > radius + m.radius) continue;
                if (arcFwdDotMin > -0.99f && d > 0.7f) {
                    float dot = (dx * fwd.x + dz * fwd.y) / d;
                    if (dot < arcFwdDotMin) continue;
                }
                if (skipMobIds) skipMobIds->push_back(m.id);
                float invL = 1.0f / std::max(0.15f, d);
                float kbx = (d > 0.05f ? dx * invL : fwd.x) * kbMag;
                float kbz = (d > 0.05f ? dz * invL : fwd.y) * kbMag;
                bool isQueen = (m.kind == MonsterKind::TheQueen);
                if (el == SkillElem::Pyro) m.burnT = std::max(m.burnT, isQueen ? 1.8f : 2.5f);
                else if (el == SkillElem::Cryo) m.chillT = std::max(m.chillT, isQueen ? 1.8f : 3.2f);
                else if (el == SkillElem::Geo) m.stunT = std::max(m.stunT, isQueen ? 0.35f : 2.0f);
                else if (el == SkillElem::Electro) m.stunT = std::max(m.stunT, isQueen ? 0.22f : 0.75f);
                std::string mt;
                bool killed = story.DamageMonster(m, dmg, (el == SkillElem::Anemo && kbMag < 0.0f) ? 0.0f : kbx, (el == SkillElem::Anemo && kbMag < 0.0f) ? 0.0f : kbz, ps, world, audio, mt);
                if (el == SkillElem::Anemo && kbMag < 0.0f) {
                    m.vx += (center.x - m.x) * 2.2f;
                    m.vz += (center.z - m.z) * 2.2f;
                }
                if (!mt.empty()) outToast = mt;
                SpawnOrbs({m.x, m.y + 0.8f, m.z}, el, killed ? 3 : 1, killed ? 10.0f : 7.5f);
                EmitWorldSparks(world, {m.x, m.y + m.height * 0.5f, m.z}, el, 10, 5.2f, 0.14f);
                if (el == SkillElem::Electro) {
                    SpawnLightningBolt({m.x, m.y, m.z}, 5.5f, gm.col, gm.coreCol, 0.24f);
                }
                hits++;
            }
        }
        return hits;
    }

    // Harvest brittle rocks/trees nearby with Heavy Geo Cleave / Meteor!
    static void CrackGeoResources(const Vec3& center, float radius, int harvestDmg, World& world, RimbaAudio& audio) {
        const GameData& gd = GameData::Get();
        for (auto& kv : world.chunks) {
            auto& objs = kv.second.objs;
            for (int i = int(objs.size()) - 1; i >= 0; --i) {
                WorldObject& wo = objs[i];
                float dx = wo.x - center.x, dz = wo.z - center.z;
                if (dx * dx + dz * dz > radius * radius) continue;
                const ObjDef& def = gd.objects.at(int(wo.type));
                if (def.need > 0 && harvestDmg < 8) continue;
                wo.hp -= harvestDmg;
                wo.shakeRot = (dx + dz >= 0.0f ? 1.0f : -1.0f) * 10.0f;
                if (wo.hp <= 0) {
                    world.removed.insert(wo.key);
                    world.DetachArrowsForObj(wo.key);
                    if (def.tree) {
                        Vec2 dir{dx, dz}; if (dir.Len() < 0.05f) dir = {0, 1}; dir = dir * (1.0f / dir.Len());
                        world.falling.push_back({wo.type, {wo.x, wo.y, wo.z}, dir, 0.06f, 0.25f,
                            GameData::TreeHeight(wo.type) * wo.scale, wo.rotY * kRad2Deg, 0, wo.scale, false, false, false,
                            def.drops, def.dropMin, def.dropMax});
                    } else {
                        for (const auto& drId : def.drops) {
                            world.SpawnDrop(drId, def.dropMin, {wo.x, wo.y + 0.6f, wo.z}, {0, 4.0f, 0});
                        }
                    }
                    audio.Play(def.tree ? "chop" : "mine", 0.72f);
                    objs.erase(objs.begin() + i);
                }
            }
        }
    }

    bool TriggerSkillE(PlayerState& ps, const std::string& heldId, BoyRig& boy, World& world,
                       EntityManager& entities, StorySystem& story, RimbaAudio& audio, bool storyActive,
                       float camYaw, std::string& outToast) {
        if (ps.boatIdx >= 0 || ps.hp <= 0.0f) return false;
        if (skillCd > 0.0f) {
            outToast = "Jurus E sedang cooldown (" + std::to_string(int(std::ceil(skillCd))) + "d)";
            return false;
        }
        if (ps.mountIdx >= 0) {
            if (WorldEntity* m = entities.FindById(ps.mountIdx)) m->mounted = false;
            ps.mountIdx = -1;
        }
        ps.sit = false; ps.sneak = false;
        ps.ry = camYaw;
        Vec2 fw{std::sin(ps.ry), std::cos(ps.ry)};
        float yawD = ps.ry * kRad2Deg;

        SkillElem el = ElemForWeapon(heldId, ps.sw);
        const auto& gm = GetSkillMeta(el);
        float cdScale = ps.creative ? 0.35f : 1.0f;
        skillMaxCd = gm.skillCd * cdScale;
        skillCd = skillMaxCd;
        skillFlashT = 0.35f;

        // Grant brief elemental weapon infusion & cast light
        infuseElem = el;
        infuseT = std::max(infuseT, 4.5f);
        fxLightPos = {ps.x + fw.x * 1.4f, ps.y + 1.2f, ps.z + fw.y * 1.4f};
        fxLightCol = {gm.col.x, gm.col.y, gm.col.z};
        fxLightPower = 3.8f;

        std::string hitFeed;
        if (el == SkillElem::Hydro) {
            boy.TriggerSkillAnim(BoyRig::SkillAnim::HydroE, 0.55f);
            std::vector<int> sEnt, sMob;
            int hits = ApplyElementalAoE({ps.x + fw.x * 1.2f, ps.y, ps.z + fw.y * 1.2f}, 3.6f, 8.0f, 3.0f, el, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, hitFeed, &sEnt, &sMob);
            DashPlayerSafely(ps, world, fw.x * 5.2f, fw.y * 5.2f);
            SpawnRing({ps.x, -0.30f, ps.z}, 0.5f, 3.2f, 0.52f, gm.col, gm.coreCol, 180.0f);
            SpawnCrescent({ps.x + fw.x * 0.6f, ps.y + 0.55f, ps.z + fw.y * 0.6f}, yawD, 0.0f, 0.0f, 0.9f, 1.55f, 0.40f, gm.col, gm.coreCol, {fw.x * 8.0f, 0, fw.y * 8.0f});
            EmitWorldSparks(world, {ps.x, ps.y + 0.6f, ps.z}, el, 18, 5.5f, 0.16f);
            audio.Play("splash", 0.95f); audio.Play("skill_anemo", 0.72f);
            hits += ApplyElementalAoE({ps.x, ps.y, ps.z}, 3.8f, 8.0f, 3.0f, el, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, hitFeed, &sEnt, &sMob);
            AddEnergy(hits > 0 ? 14.0f : 12.0f, audio);
            outToast = hitFeed.empty() ? "JURUS HYDRO: Terjang Ombak!" : hitFeed;
            return true;
        }

        if (el == SkillElem::Pyro) {
            boy.TriggerSkillAnim(BoyRig::SkillAnim::PyroE, 0.62f);
            float baseDmg = (heldId == "pedang_api") ? 16.0f : ((heldId == "pedangB") ? 11.0f : 8.5f);
            std::vector<int> sEnt, sMob;
            int hits = 0;
            for (int st = 0; st < 2; ++st) {
                DashPlayerSafely(ps, world, fw.x * 1.7f, fw.y * 1.7f);
                hits += ApplyElementalAoE({ps.x + fw.x * 0.8f, ps.y, ps.z + fw.y * 0.8f}, 3.6f, baseDmg, 2.8f, el, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, hitFeed, &sEnt, &sMob);
            }
            Vec3 slashP{ps.x + fw.x * 1.0f, ps.y + 1.15f, ps.z + fw.y * 1.0f};
            SpawnCrescent(slashP, yawD, -22.0f, 0.0f, 1.1f, 2.05f, 0.36f, gm.col, gm.coreCol, {fw.x * 3.2f, 0, fw.y * 3.2f});
            SpawnCrescent(slashP + Vec3{0, 0.1f, 0}, yawD, 24.0f, 0.0f, 1.0f, 1.95f, 0.42f, gm.coreCol, {1, 1, 0.85f, 1}, {fw.x * 4.5f, 0, fw.y * 4.5f});
            SpawnRing({ps.x + fw.x * 1.2f, world.H(ps.x + fw.x * 1.2f, ps.z + fw.y * 1.2f) + 0.08f, ps.z + fw.y * 1.2f}, 0.6f, 3.8f, 0.55f, gm.col, gm.coreCol);
            EmitWorldSparks(world, slashP, el, 24, 6.2f, 0.15f);
            audio.Play("skill_pyro", 0.96f); audio.Play("swing", 0.82f, 0.88f);
            camShakeT = 0.22f; camShakeAmp = 0.09f;
            AddEnergy(hits > 0 ? 12.0f : 10.0f, audio);
            outToast = hitFeed.empty() ? "JURUS PYRO: Tebasan Api!" : hitFeed;
        } else if (el == SkillElem::Electro) {
            boy.TriggerSkillAnim(BoyRig::SkillAnim::ElectroE, 0.56f);
            Vec3 p0{ps.x, ps.y + 0.9f, ps.z};
            float eDmg = (heldId == "tombak_petir") ? 15.0f : 10.5f;
            std::vector<int> sEnt, sMob;
            int hits = ApplyElementalAoE({ps.x, ps.y, ps.z}, 2.8f, eDmg, 2.2f, el, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, hitFeed, &sEnt, &sMob);
            for (int st = 1; st <= 3; ++st) {
                DashPlayerSafely(ps, world, fw.x * 1.9f, fw.y * 1.9f);
                Vec3 curP{ps.x, ps.y + 0.95f, ps.z};
                SpawnCrescent(curP, yawD, float(st * 18 - 36), 12.0f, 0.75f, 1.35f, 0.30f, gm.col, gm.coreCol);
                hits += ApplyElementalAoE(curP, 3.0f, eDmg, 2.2f, el, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, hitFeed, &sEnt, &sMob);
            }
            SpawnLightningBolt({ps.x, ps.y, ps.z}, 7.0f, gm.col, gm.coreCol, 0.34f);
            SpawnRing({ps.x, world.H(ps.x, ps.z) + 0.08f, ps.z}, 0.6f, 3.6f, 0.48f, gm.col, gm.coreCol, 220.0f);
            EmitWorldSparks(world, (p0 + Vec3{ps.x, ps.y + 0.9f, ps.z}) * 0.5f, el, 22, 6.8f, 0.14f);
            audio.Play("skill_electro", 0.95f); audio.Play("swing", 0.75f, 1.18f);
            camShakeT = 0.24f; camShakeAmp = 0.11f;
            AddEnergy(hits > 0 ? 14.0f : 12.0f, audio);
            outToast = hitFeed.empty() ? "JURUS ELECTRO: Terjang Halilintar!" : hitFeed;
        } else if (el == SkillElem::Cryo) {
            boy.TriggerSkillAnim(BoyRig::SkillAnim::CryoE, 0.58f);
            // Close-range frost sweep + acrobatic vault hop back & fire 5 gleaming Cryo frost arrows!
            float cSweepDmg = (heldId == "crossbow") ? 8.5f : 5.5f;
            float cArrowDmg = (heldId == "crossbow") ? 7.2f : 4.5f;
            ApplyElementalAoE({ps.x + fw.x * 1.5f, ps.y, ps.z + fw.y * 1.5f}, 3.0f, cSweepDmg, 2.0f, el, true, -0.35f, fw, ps, world, entities, story, audio, storyActive, hitFeed);
            DashPlayerSafely(ps, world, -fw.x * 2.2f, -fw.y * 2.2f);
            if (!ps.air) { ps.vy = 4.6f; ps.air = true; }
            SpawnRing({ps.x, world.H(ps.x, ps.z) + 0.08f, ps.z}, 0.5f, 2.8f, 0.52f, gm.col, gm.coreCol);
            Vec3 muzzle{ps.x + fw.x * 0.65f, ps.y + 1.12f, ps.z + fw.y * 0.65f};
            for (int k = -2; k <= 2; ++k) {
                float ang = ps.ry + float(k) * 0.14f;
                Vec3 dir{std::sin(ang), -0.09f, std::cos(ang)};
                dir = dir.Normalized();
                projs.push_back({SkillProj::Kind::CryoArrow, muzzle, dir * 30.0f, 1.6f, cArrowDmg, 0.0f, 1.35f, 0.0f, ang, false, {}, {}});
            }
            EmitWorldSparks(world, muzzle, el, 18, 5.2f, 0.13f);
            audio.Play("skill_cryo", 0.95f); audio.Play("bow_shoot", 0.85f, 1.15f);
            AddEnergy(12.0f, audio);
            outToast = hitFeed.empty() ? "JURUS CRYO: Hujan Panah Es!" : hitFeed;
        } else if (el == SkillElem::Geo) {
            boy.TriggerSkillAnim(BoyRig::SkillAnim::GeoE, 0.64f);
            Vec3 imp{ps.x + fw.x * 1.4f, world.H(ps.x + fw.x * 1.4f, ps.z + fw.y * 1.4f) + 0.08f, ps.z + fw.y * 1.4f};
            SpawnRing(imp, 0.6f, 5.6f, 0.72f, gm.col, gm.coreCol, 110.0f);
            SpawnRing(imp + Vec3{0, 0.1f, 0}, 0.3f, 3.4f, 0.58f, HexColor(0x36e67a), gm.coreCol, -140.0f);
            SpawnPillar(imp, 0.55f, 0.1f, 1.15f, 3.2f, 0.50f, HexColor(0x36e67a), gm.coreCol, 280.0f);
            EmitWorldSparks(world, imp + Vec3{0, 0.6f, 0}, el, 26, 7.2f, 0.16f);
            shieldHp = std::min(shieldMaxHp, std::max(shieldHp, 30.0f));
            shieldT = std::max(shieldT, 9.0f);
            audio.Play("skill_geo", 0.98f); audio.Play("mine", 0.82f, 0.80f);
            camShakeT = 0.28f; camShakeAmp = 0.13f;
            int hits = ApplyElementalAoE(imp, 5.4f, (heldId == "kapak_perang" ? 16.0f : 10.0f), 4.2f, el, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, hitFeed);
            CrackGeoResources(imp, 4.2f, 6, world, audio);
            AddEnergy(hits > 0 ? 12.0f : 10.0f, audio);
            outToast = hitFeed.empty() ? "JURUS GEO: Perisai & Hantaman Zamrud!" : hitFeed;
        } else {
            boy.TriggerSkillAnim(BoyRig::SkillAnim::AnemoE, 0.64f);
            DashPlayerSafely(ps, world, fw.x * 1.2f, fw.y * 1.2f);
            Vec3 core{ps.x + fw.x * 1.35f, ps.y + 1.05f, ps.z + fw.y * 1.35f};
            SpawnOrbVfx(core, 0.22f, 1.35f, 0.45f, gm.col, gm.coreCol, {fw.x * 4.5f, 0, fw.y * 4.5f});
            SpawnPillar({core.x, world.H(core.x, core.z), core.z}, 0.45f, 0.3f, 1.45f, 3.0f, 0.56f, gm.col, gm.coreCol, 520.0f, {fw.x * 4.0f, 0, fw.y * 4.0f});
            SpawnCrescent(core, yawD, 0.0f, 0.0f, 0.95f, 1.85f, 0.42f, gm.col, gm.coreCol, {fw.x * 7.0f, 0, fw.y * 7.0f});
            SpawnRing({core.x, world.H(core.x, core.z) + 0.08f, core.z}, 0.4f, 4.4f, 0.56f, gm.col, gm.coreCol, 280.0f);
            EmitWorldSparks(world, core, el, 22, 6.4f, 0.14f);
            audio.Play("skill_anemo", 0.96f); audio.Play("swing", 0.72f, 1.25f);
            camShakeT = 0.20f; camShakeAmp = 0.09f;
            int hits = ApplyElementalAoE({ps.x + fw.x * 1.3f, ps.y, ps.z + fw.y * 1.3f}, 4.6f, 8.0f, 4.4f, el, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, hitFeed);
            AddEnergy(hits > 0 ? 12.0f : 10.0f, audio);
            outToast = hitFeed.empty() ? "JURUS ANEMO: Tinju Topan!" : hitFeed;
        }
        return true;
    }

    bool TriggerBurstQ(PlayerState& ps, const std::string& heldId, BoyRig& boy, World& world,
                       EntityManager& entities, StorySystem& story, RimbaAudio& audio, bool storyActive,
                       float camYaw, std::string& outToast) {
        if (ps.boatIdx >= 0 || ps.hp <= 0.0f) return false;
        if (burstCd > 0.0f) {
            outToast = "Ulti Q sedang cooldown (" + std::to_string(int(std::ceil(burstCd))) + "d)";
            return false;
        }
        if (energy < 99.5f && !ps.creative) {
            outToast = "Energi Ulti " + std::to_string(int(std::floor(energy))) + "% · Pakai Jurus E atau serang!";
            return false;
        }
        if (ps.mountIdx >= 0) {
            if (WorldEntity* m = entities.FindById(ps.mountIdx)) m->mounted = false;
            ps.mountIdx = -1;
        }
        ps.sit = false; ps.sneak = false;
        ps.ry = camYaw;
        Vec2 fw{std::sin(ps.ry), std::cos(ps.ry)};

        SkillElem el = ElemForWeapon(heldId, false); // Ulti uses weapon mastery (even if knee-deep!)
        const auto& gm = GetSkillMeta(el);
        float cdScale = ps.creative ? 0.30f : 1.0f;
        burstMaxCd = gm.burstCd * cdScale;
        burstCd = burstMaxCd;
        if (!ps.creative) energy = 0.0f;
        burstFlashT = 0.55f;
        burstIFrameT = 1.25f;

        infuseElem = el;
        infuseT = 9.0f;
        fxLightPos = {ps.x + fw.x * 2.0f, ps.y + 1.8f, ps.z + fw.y * 2.0f};
        fxLightCol = {gm.col.x, gm.col.y, gm.col.z};
        fxLightPower = 6.2f;
        camZoomPunch = 1.0f;
        camShakeT = 0.25f; camShakeAmp = 0.10f;

        audio.Play("burst_unleash", 0.96f);
        // Dramatic activation sigil beneath feet
        SpawnRing({ps.x, world.H(ps.x, ps.z) + 0.09f, ps.z}, 0.6f, 4.6f, 0.75f, gm.col, gm.coreCol, 220.0f);
        EmitWorldSparks(world, {ps.x, ps.y + 1.0f, ps.z}, el, 26, 5.5f, 0.16f);

        if (el == SkillElem::Pyro) {
            boy.TriggerSkillAnim(BoyRig::SkillAnim::PyroQ, 1.05f);
            audio.Play("skill_pyro", 0.90f, 0.85f);
            float pDmg = (heldId == "pedang_api") ? 34.0f : (heldId == "pedangB" ? 24.0f : 20.0f);
            projs.push_back({SkillProj::Kind::DelayedPhoenix, {ps.x, ps.y, ps.z}, {fw.x, 0, fw.y},
                             6.0f, pDmg, 0.0f, 0.44f, 0.0f, ps.ry, false, {}, {}});
            outToast = "ULTI PYRO: PILAR FAJAR!";
        } else if (el == SkillElem::Electro) {
            boy.TriggerSkillAnim(BoyRig::SkillAnim::ElectroQ, 1.15f);
            audio.Play("skill_electro", 0.95f, 0.90f);
            plungeImmuneT = 2.4f;
            if (!ps.sw) { ps.vy = 14.5f; ps.air = true; }
            SpawnPillar({ps.x, ps.y, ps.z}, 0.65f, 0.5f, 1.85f, 4.8f, 0.65f, gm.col, gm.coreCol, 420.0f);
            projs.push_back({SkillProj::Kind::DelayedPlunge, {ps.x, ps.y, ps.z}, {fw.x, 0, fw.y},
                             7.6f, (heldId == "tombak_petir" ? 38.0f : 28.0f), 0.0f, 1.25f, 0.0f, ps.ry, false, {}, {}});
            outToast = "ULTI ELECTRO: TOMBAK BADAI!";
        } else if (el == SkillElem::Cryo) {
            boy.TriggerSkillAnim(BoyRig::SkillAnim::CryoQ, 0.95f);
            audio.Play("skill_cryo", 0.95f, 0.85f);
            float tx = ps.x + fw.x * 6.5f, tz = ps.z + fw.y * 6.5f;
            float ty = world.H(tx, tz) + 0.08f;
            float crDmg = (heldId == "crossbow") ? 8.5f : 5.0f;
            projs.push_back({SkillProj::Kind::CryoArrow, {ps.x, ps.y + 1.5f, ps.z}, {fw.x * 4.0f, 26.0f, fw.y * 4.0f}, 1.8f, crDmg + 1.5f, 0.0f, 0.60f, 0.0f, ps.ry, false, {}, {}});
            projs.push_back({SkillProj::Kind::StarfallDomain, {tx, ty, tz}, {}, 7.8f, crDmg, 0.25f, 4.10f, 0.28f, ps.ry, false, {}, {}});
            SpawnRing({tx, ty, tz}, 1.2f, 7.8f, 4.10f, gm.col, gm.coreCol, 75.0f);
            outToast = "ULTI CRYO: HUJAN BINTANG JATUH!";
        } else if (el == SkillElem::Geo) {
            boy.TriggerSkillAnim(BoyRig::SkillAnim::GeoQ, 1.15f);
            audio.Play("skill_geo", 0.95f, 0.82f);
            shieldHp = shieldMaxHp;
            shieldT = 12.0f;
            float tx = ps.x + fw.x * 6.2f, tz = ps.z + fw.y * 6.2f;
            float ty = std::max(-0.2f, world.H(tx, tz));
            projs.push_back({SkillProj::Kind::GeoMeteor, {tx, ty + 14.5f, tz}, {0, -22.5f, 0}, 8.5f, (heldId == "kapak_perang" ? 44.0f : 32.0f), 0.0f, 1.40f, 0.0f, ps.ry, false, {}, {}});
            SpawnRing({tx, ty + 0.08f, tz}, 8.5f, 8.2f, 0.72f, gm.col, gm.coreCol, 90.0f);
            outToast = "ULTI GEO: METEOR LANGIT!";
        } else {
            boy.TriggerSkillAnim(BoyRig::SkillAnim::AnemoQ, 0.98f);
            audio.Play("skill_anemo", 0.95f, 0.85f);
            Vec3 t0{ps.x + fw.x * 2.2f, std::max(-0.2f, world.H(ps.x + fw.x * 2.2f, ps.z + fw.y * 2.2f)), ps.z + fw.y * 2.2f};
            projs.push_back({SkillProj::Kind::AnemoTornado, t0, {fw.x * 3.8f, 0, fw.y * 3.8f}, 5.2f, 2.5f, 0.0f, 3.30f, 0.42f, ps.ry, false, {}, {}});
            outToast = "ULTI ANEMO: ANGIN PUYUH!";
        }
        return true;
    }

    void Step(float dt, PlayerState& ps, const std::string& heldId, BoyRig& boy, World& world,
              EntityManager& entities, StorySystem& story, RimbaAudio& audio, bool storyActive,
              float now, std::string& outToast) {
        (void)heldId;
        if (skillCd > 0.0f) skillCd = std::max(0.0f, skillCd - dt);
        if (burstCd > 0.0f) burstCd = std::max(0.0f, burstCd - dt);
        if (plungeImmuneT > 0.0f) plungeImmuneT = std::max(0.0f, plungeImmuneT - dt);
        if (burstIFrameT > 0.0f) burstIFrameT = std::max(0.0f, burstIFrameT - dt);
        if (skillFlashT > 0.0f) skillFlashT = std::max(0.0f, skillFlashT - dt);
        if (burstFlashT > 0.0f) burstFlashT = std::max(0.0f, burstFlashT - dt);
        if (burstReadyFlashT > 0.0f) burstReadyFlashT = std::max(0.0f, burstReadyFlashT - dt);
        if (camShakeT > 0.0f) camShakeT = std::max(0.0f, camShakeT - dt);
        camZoomPunch = std::max(0.0f, camZoomPunch - dt * 1.45f);
        fxLightPower = std::max(0.0f, fxLightPower - dt * 2.8f);

        if (shieldT > 0.0f) {
            shieldT = std::max(0.0f, shieldT - dt);
            if (shieldT <= 0.0f) shieldHp = 0.0f;
        }
        if (infuseT > 0.0f) infuseT = std::max(0.0f, infuseT - dt);
        if (ps.creative && energy < 100.0f) energy = std::min(100.0f, energy + dt * 45.0f);

        // Emit subtle aura sparks on player during elemental weapon infusion
        if (infuseT > 0.0f && ps.boatIdx < 0 && world.embers.size() < 240 && rng.Next() < dt * 16.0f) {
            Vec3 hp = boy.handRWorld.TransformPoint({0, 0.02f, 0.35f});
            const auto& gm = GetSkillMeta(infuseElem);
            world.embers.push_back({hp + Vec3{(rng.Next()-0.5f)*0.12f, (rng.Next()-0.5f)*0.12f, (rng.Next()-0.5f)*0.12f},
                                    {(rng.Next()-0.5f)*0.5f, 0.8f + rng.Next()*0.8f, (rng.Next()-0.5f)*0.5f},
                                    0.0f, 0.34f, 0.08f, gm.col});
        }

        // Update Active Energy Orbs homing into player
        Vec3 chest{ps.x, ps.y + 1.1f, ps.z};
        for (int i = int(orbs.size()) - 1; i >= 0; --i) {
            auto& o = orbs[i];
            o.age += dt;
            if (o.age >= o.life) { orbs.erase(orbs.begin() + i); continue; }
            if (o.age < 0.28f) {
                o.vel.y -= 10.0f * dt;
                o.pos += o.vel * dt;
            } else {
                Vec3 toP = chest - o.pos;
                float d = toP.Len();
                if (d < 0.55f) {
                    AddEnergy(o.amount, audio);
                    audio.Play("orb_collect", 0.45f, 0.92f + rng.Next() * 0.16f);
                    orbs.erase(orbs.begin() + i);
                    continue;
                }
                float spd = Lerp(8.0f, 18.0f, Clamp01((o.age - 0.28f) / 0.65f));
                o.pos += (toP * (1.0f / std::max(0.01f, d))) * spd * dt;
            }
        }

        // Update Active Skill Projectiles & Timed Ulti Sequences
        for (int i = int(projs.size()) - 1; i >= 0; --i) {
            auto& pr = projs[i];
            pr.age += dt;
            if (pr.age >= pr.life && pr.kind != SkillProj::Kind::DelayedPlunge) {
                projs.erase(projs.begin() + i);
                continue;
            }

            if (pr.kind == SkillProj::Kind::DelayedPhoenix) {
                if (!pr.triggered && pr.age >= 0.36f) {
                    pr.triggered = true;
                    const auto& gm = GetSkillMeta(SkillElem::Pyro);
                    Vec2 fw{pr.vel.x, pr.vel.z};
                    Vec3 orig{ps.x + fw.x * 1.1f, std::max(-0.2f, world.H(ps.x + fw.x * 1.1f, ps.z + fw.y * 1.1f)) + 0.12f, ps.z + fw.y * 1.1f};
                    fxLightPos = orig + Vec3{0, 1.5f, 0}; fxLightCol = {1.0f, 0.42f, 0.12f}; fxLightPower = 7.2f;
                    camShakeT = 0.45f; camShakeAmp = 0.22f;
                    audio.Play("flare", 1.0f); audio.Play("thunder", 0.65f, 1.25f);
                    SpawnRing(orig, 0.6f, 6.2f, 0.72f, gm.col, gm.coreCol, 180.0f);
                    SpawnPillar(orig, 0.8f, 0.3f, 2.4f, 4.8f, 0.75f, gm.col, gm.coreCol, 340.0f);
                    ApplyElementalAoE(orig, 5.2f, pr.damage * 0.65f, 4.5f, SkillElem::Pyro, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, outToast);
                    // Launch blazing soaring Pyro Wave traveling 13m forward!
                    projs.push_back({SkillProj::Kind::PyroWave, orig + Vec3{0, 0.85f, 0}, {fw.x * 13.5f, 0, fw.y * 13.5f},
                                     3.6f, pr.damage, 0.0f, 0.98f, 0.0f, pr.ry, false, {}, {}});
                    projs.erase(projs.begin() + i);
                }
            } else if (pr.kind == SkillProj::Kind::PyroWave) {
                pr.pos += pr.vel * dt;
                float gh = std::max(-0.2f, world.H(pr.pos.x, pr.pos.z));
                pr.pos.y = gh + 0.95f;
                fxLightPos = pr.pos + Vec3{0, 0.9f, 0}; fxLightCol = {1.0f, 0.42f, 0.10f}; fxLightPower = 6.0f;
                const auto& gm = GetSkillMeta(SkillElem::Pyro);
                pr.tickCd -= dt;
                if (pr.tickCd <= 0.0f) {
                    pr.tickCd = 0.08f;
                    float yawD = pr.ry * kRad2Deg;
                    SpawnCrescent(pr.pos, yawD, 0.0f, 0.0f, 1.45f, 2.55f, 0.34f, gm.col, gm.coreCol);
                    SpawnPillar({pr.pos.x, gh, pr.pos.z}, 0.65f, 0.2f, 1.85f, 3.8f, 0.42f, gm.col, gm.coreCol, 280.0f);
                    EmitWorldSparks(world, pr.pos, SkillElem::Pyro, 8, 5.5f, 0.18f);
                }
                Vec2 fw{std::sin(pr.ry), std::cos(pr.ry)};
                ApplyElementalAoE(pr.pos, pr.radius, pr.damage * 0.72f, 4.8f, SkillElem::Pyro, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, outToast, &pr.hitEntIds, &pr.hitMobIds);
            } else if (pr.kind == SkillProj::Kind::DelayedPlunge) {
                const auto& gm = GetSkillMeta(SkillElem::Electro);
                if (!pr.triggered && pr.age >= 0.44f) {
                    pr.triggered = true;
                    DashPlayerSafely(ps, world, std::sin(pr.ry) * 2.4f, std::cos(pr.ry) * 2.4f);
                    if (ps.air) ps.vy = -26.0f;
                }
                float gy = world.Ground(ps.x, ps.z, ps.y);
                bool landed = pr.triggered && (ps.y <= gy + 0.28f || !ps.air || pr.age >= 1.12f);
                if (landed) {
                    Vec3 imp{ps.x, gy + 0.08f, ps.z};
                    ps.vy = 0.0f;
                    fxLightPos = imp + Vec3{0, 1.8f, 0}; fxLightCol = {0.72f, 0.42f, 1.0f}; fxLightPower = 7.8f;
                    camShakeT = 0.55f; camShakeAmp = 0.26f;
                    audio.Play("thunder", 1.0f); audio.Play("skill_electro", 1.0f, 0.85f);
                    SpawnRing(imp, 0.8f, pr.radius, 0.78f, gm.col, gm.coreCol, 240.0f);
                    SpawnRing(imp + Vec3{0, 0.12f, 0}, 0.4f, pr.radius * 0.65f, 0.58f, gm.coreCol, {1, 1, 1, 1}, -260.0f);
                    SpawnPillar(imp, 0.75f, 0.5f, 2.2f, 7.5f, 0.68f, gm.col, gm.coreCol, 480.0f);
                    SpawnLightningBolt(imp, 12.0f, gm.col, gm.coreCol, 0.36f);
                    for (int k = 0; k < 4; ++k) {
                        float a = float(k) * kHalfPi + rng.Next() * 0.5f;
                        Vec3 bp{imp.x + std::cos(a) * 3.4f, std::max(-0.2f, world.H(imp.x + std::cos(a) * 3.4f, imp.z + std::sin(a) * 3.4f)), imp.z + std::sin(a) * 3.4f};
                        SpawnLightningBolt(bp, 10.0f, gm.col, gm.coreCol, 0.32f);
                    }
                    EmitWorldSparks(world, imp + Vec3{0, 0.8f, 0}, SkillElem::Electro, 38, 9.5f, 0.18f);
                    Vec2 fw{std::sin(pr.ry), std::cos(pr.ry)};
                    ApplyElementalAoE(imp, pr.radius, pr.damage, 6.2f, SkillElem::Electro, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, outToast);
                    projs.erase(projs.begin() + i);
                }
            } else if (pr.kind == SkillProj::Kind::CryoArrow) {
                const auto& gm = GetSkillMeta(SkillElem::Cryo);
                Vec3 prevPos = pr.pos;
                pr.vel.y -= 9.5f * dt;
                Vec3 nextPos = pr.pos + pr.vel * dt;
                bool hit = false;
                for (int s = 1; s <= 3 && !hit; ++s) {
                    Vec3 tp = Lerp(prevPos, nextPos, float(s) / 3.0f);
                    if (tp.y <= world.H(tp.x, tp.z) + 0.08f) {
                        pr.pos = tp; hit = true; break;
                    }
                    for (const auto& e : entities.list) {
                        if (!e.dead && !e.mounted && !e.leashed && !e.hitched && e.boatIdx < 0 &&
                            std::hypot(e.x - tp.x, e.z - tp.z) < e.radius + 0.55f && tp.y <= e.y + 1.95f) {
                            pr.pos = tp; hit = true; break;
                        }
                    }
                    if (!hit && storyActive) {
                        for (const auto& m : story.pool) {
                            if (m.active && m.state != MonsterInst::State::Death &&
                                std::hypot(m.x - tp.x, m.z - tp.z) < m.radius + 0.55f && tp.y <= m.y + m.height + 0.4f) {
                                pr.pos = tp; hit = true; break;
                            }
                        }
                    }
                }
                if (!hit) pr.pos = nextPos;
                if (world.embers.size() < 240 && rng.Next() < dt * 32.0f) {
                    world.embers.push_back({pr.pos, {(rng.Next()-0.5f)*0.8f, (rng.Next()-0.5f)*0.8f, (rng.Next()-0.5f)*0.8f}, 0.0f, 0.28f, 0.10f, gm.col});
                }
                if (hit) {
                    Vec3 imp{pr.pos.x, std::max(world.H(pr.pos.x, pr.pos.z) + 0.08f, pr.pos.y), pr.pos.z};
                    SpawnRing({imp.x, std::max(-0.2f, world.H(imp.x, imp.z)) + 0.08f, imp.z}, 0.35f, pr.radius, 0.48f, gm.col, gm.coreCol, 160.0f);
                    SpawnOrbVfx(imp + Vec3{0, 0.35f, 0}, 0.3f, 1.35f, 0.36f, gm.col, gm.coreCol);
                    EmitWorldSparks(world, imp + Vec3{0, 0.5f, 0}, SkillElem::Cryo, 14, 5.2f, 0.14f);
                    audio.Play("arrow_mob", 0.65f, 1.18f);
                    Vec2 fw{std::sin(pr.ry), std::cos(pr.ry)};
                    ApplyElementalAoE(imp, pr.radius, pr.damage, 1.8f, SkillElem::Cryo, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, outToast);
                    projs.erase(projs.begin() + i);
                }
            } else if (pr.kind == SkillProj::Kind::StarfallDomain) {
                const auto& gm = GetSkillMeta(SkillElem::Cryo);
                fxLightPos = pr.pos + Vec3{0, 2.0f, 0}; fxLightCol = {0.42f, 0.88f, 1.0f}; fxLightPower = 4.6f;
                pr.tickCd -= dt;
                if (pr.age > 0.32f && pr.tickCd <= 0.0f) {
                    pr.tickCd = 0.28f;
                    // Target nearby monster or entity inside domain if available, else random scatter inside radius
                    float tx = pr.pos.x + (rng.Next() - 0.5f) * pr.radius * 1.45f;
                    float tz = pr.pos.z + (rng.Next() - 0.5f) * pr.radius * 1.45f;
                    if (rng.Next() < 0.78f) {
                        bool locked = false;
                        if (storyActive) {
                            for (const auto& m : story.pool) {
                                if (m.active && m.state != MonsterInst::State::Death && std::hypot(m.x - pr.pos.x, m.z - pr.pos.z) < pr.radius) {
                                    tx = m.x + (rng.Next() - 0.5f) * 1.1f; tz = m.z + (rng.Next() - 0.5f) * 1.1f; locked = true; break;
                                }
                            }
                        }
                        if (!locked) {
                            for (const auto& e : entities.list) {
                                if (!e.dead && !e.mounted && !e.leashed && !e.hitched && e.boatIdx < 0 &&
                                    std::hypot(e.x - pr.pos.x, e.z - pr.pos.z) < pr.radius) {
                                    tx = e.x + (rng.Next() - 0.5f) * 1.1f; tz = e.z + (rng.Next() - 0.5f) * 1.1f; break;
                                }
                            }
                        }
                    }
                    Vec3 dropP{tx, world.H(tx, tz) + 12.5f, tz};
                    projs.push_back({SkillProj::Kind::CryoArrow, dropP, {(rng.Next()-0.5f)*2.0f, -29.0f, (rng.Next()-0.5f)*2.0f},
                                     1.85f, pr.damage, 0.0f, 0.90f, 0.0f, pr.ry, false, {}, {}});
                    if (int(rng.Next() * 3) == 0) audio.Play("skill_cryo", 0.45f, 1.15f + rng.Next() * 0.2f);
                }
            } else if (pr.kind == SkillProj::Kind::GeoMeteor) {
                const auto& gm = GetSkillMeta(SkillElem::Geo);
                pr.pos += pr.vel * dt;
                fxLightPos = pr.pos; fxLightCol = {1.0f, 0.72f, 0.18f}; fxLightPower = 8.0f;
                EmitWorldSparks(world, pr.pos, SkillElem::Geo, 4, 4.5f, 0.24f);
                float gh = world.H(pr.pos.x, pr.pos.z);
                if (pr.pos.y <= gh + 1.1f) {
                    Vec3 imp{pr.pos.x, std::max(-0.2f, gh) + 0.08f, pr.pos.z};
                    camShakeT = 0.65f; camShakeAmp = 0.34f;
                    audio.Play("thunder", 1.0f, 0.72f); audio.Play("seal_break", 1.0f, 0.78f); audio.Play("skill_geo", 1.0f, 0.75f);
                    SpawnRing(imp, 0.8f, pr.radius, 0.95f, gm.col, gm.coreCol, 140.0f);
                    SpawnRing(imp + Vec3{0, 0.14f, 0}, 0.4f, pr.radius * 0.68f, 0.72f, gm.coreCol, {1, 1, 1, 1}, -180.0f);
                    SpawnPillar(imp, 1.35f, 0.4f, 1.15f, 5.2f, 2.20f, gm.col, gm.coreCol, 45.0f);
                    SpawnOrbVfx(imp + Vec3{0, 0.9f, 0}, 1.4f, 3.6f, 0.55f, gm.col, gm.coreCol);
                    EmitWorldSparks(world, imp + Vec3{0, 0.9f, 0}, SkillElem::Geo, 46, 11.0f, 0.22f);
                    Vec2 fw{std::sin(pr.ry), std::cos(pr.ry)};
                    ApplyElementalAoE(imp, pr.radius, pr.damage, 6.5f, SkillElem::Geo, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, outToast);
                    CrackGeoResources(imp, 6.0f, 12, world, audio);
                    projs.erase(projs.begin() + i);
                }
            } else if (pr.kind == SkillProj::Kind::AnemoTornado) {
                const auto& gm = GetSkillMeta(SkillElem::Anemo);
                pr.pos += pr.vel * dt;
                float gh = std::max(-0.2f, world.H(pr.pos.x, pr.pos.z));
                pr.pos.y = gh;
                fxLightPos = pr.pos + Vec3{0, 2.2f, 0}; fxLightCol = {0.22f, 0.96f, 0.74f}; fxLightPower = 5.4f;
                pr.tickCd -= dt;
                if (pr.tickCd <= 0.0f) {
                    pr.tickCd = 0.42f;
                    SpawnPillar(pr.pos, 0.75f, 0.4f, 2.65f, 5.4f, 0.42f, gm.col, gm.coreCol, 640.0f);
                    SpawnRing(pr.pos + Vec3{0, 0.1f, 0}, 1.2f, 4.4f, 0.42f, gm.col, gm.coreCol, 320.0f);
                    EmitWorldSparks(world, pr.pos + Vec3{0, 2.2f, 0}, SkillElem::Anemo, 10, 6.2f, 0.15f);
                    Vec2 fw{std::sin(pr.ry), std::cos(pr.ry)};
                    ApplyElementalAoE(pr.pos, pr.radius, pr.damage, -3.5f, SkillElem::Anemo, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, outToast);
                }
                if (pr.age + dt >= pr.life) {
                    SpawnRing(pr.pos + Vec3{0, 0.1f, 0}, 1.0f, 6.4f, 0.65f, gm.coreCol, {1, 1, 1, 1}, -360.0f);
                    EmitWorldSparks(world, pr.pos + Vec3{0, 1.5f, 0}, SkillElem::Anemo, 28, 9.5f, 0.18f);
                    audio.Play("skill_anemo", 0.92f, 1.15f);
                    Vec2 fw{std::sin(pr.ry), std::cos(pr.ry)};
                    ApplyElementalAoE(pr.pos, 6.0f, 10.0f, 6.8f, SkillElem::Anemo, true, -1.0f, fw, ps, world, entities, story, audio, storyActive, outToast);
                }
            }
        }

        // Update 3D VFX lifetimes & motion
        for (int i = int(vfx.size()) - 1; i >= 0; --i) {
            auto& v = vfx[i];
            v.age += dt;
            if (v.age >= v.life) { vfx.erase(vfx.begin() + i); continue; }
            v.pos += v.vel * dt;
            v.rotDeg += v.spinVelDeg * dt;
        }
    }

    void Render(const ShaderBank& shaders, const ObjectMeshBank& meshes, const TextureBank& textures,
                const Mat4& vp, const PlayerState& ps, const Frustum& frustum, float now) const {
        if (!shaders.skillVfx.prog) return;
        bool hasShield = (shieldHp > 0.0f && ps.boatIdx < 0 && ps.hp > 0.0f);
        bool hasMeteor = false, hasCryoArrow = false;
        for (const auto& p : projs) {
            if (p.kind == SkillProj::Kind::GeoMeteor) hasMeteor = true;
            else if (p.kind == SkillProj::Kind::CryoArrow) hasCryoArrow = true;
        }
        if (vfx.empty() && orbs.empty() && !hasShield && !hasMeteor && !hasCryoArrow) return;

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);

        glUseProgram(shaders.skillVfx.prog);
        shaders.skillVfx.SetF1("u_time", now);

        for (const auto& v : vfx) {
            if (!frustum.SphereVisible(v.pos, 8.0f)) continue;
            float u = Clamp01(v.age / std::max(0.01f, v.life));
            float easeU = Smooth(u);
            Vec3 sc = Lerp(v.scale0, v.scale1, easeU);
            float alpha = std::min(1.0f, u * 10.0f) * (1.0f - Smooth(Clamp01((u - 0.55f) / 0.45f))) * v.col.w;
            Mat4 M = Mat4::TRS(v.pos, Quat::EulerDeg(v.rotDeg.x, v.rotDeg.y, v.rotDeg.z), sc);
            shaders.skillVfx.SetM4("u_mvp", vp * M);
            shaders.skillVfx.SetV4("u_color", {v.col.x, v.col.y, v.col.z, alpha});
            shaders.skillVfx.SetV4("u_coreCol", v.coreCol);
            shaders.skillVfx.SetF1("u_progress", u);
            shaders.skillVfx.SetF1("u_mode", float(v.shaderMode));
            if (v.shape == SkillVfx::Shape::Disc) meshes.vfxDisc.Draw();
            else if (v.shape == SkillVfx::Shape::Crescent) meshes.vfxCrescent.Draw();
            else if (v.shape == SkillVfx::Shape::Pillar) meshes.vfxPillar.Draw();
            else if (v.shape == SkillVfx::Shape::Orb) meshes.vfxOrb.Draw();
            else meshes.unitCube.Draw();
        }

        // Falling Golden Geo Meteor Sphere + Equatorial Ring!
        const auto& geoMeta = GetSkillMeta(SkillElem::Geo);
        for (const auto& p : projs) {
            if (p.kind != SkillProj::Kind::GeoMeteor) continue;
            Mat4 M = Mat4::TRS(p.pos, Quat::EulerDeg(now * 90.0f, now * 140.0f, 0), {2.15f, 2.15f, 2.15f});
            shaders.skillVfx.SetM4("u_mvp", vp * M);
            shaders.skillVfx.SetV4("u_color", {geoMeta.col.x, geoMeta.col.y, geoMeta.col.z, 0.96f});
            shaders.skillVfx.SetV4("u_coreCol", geoMeta.coreCol);
            shaders.skillVfx.SetF1("u_progress", 0.25f);
            shaders.skillVfx.SetF1("u_mode", 3.0f);
            meshes.vfxOrb.Draw();

            Mat4 R = Mat4::TRS(p.pos, Quat::EulerDeg(14.0f, now * 210.0f, -12.0f), {3.1f, 1.0f, 3.1f});
            shaders.skillVfx.SetM4("u_mvp", vp * R);
            shaders.skillVfx.SetF1("u_mode", 0.0f);
            meshes.vfxDisc.Draw();
        }

        // Flying Glowing Cryo Frost Arrows (Skill E volley & Burst Q sky barrage)
        if (hasCryoArrow) {
            const auto& cryoMeta = GetSkillMeta(SkillElem::Cryo);
            for (const auto& p : projs) {
                if (p.kind != SkillProj::Kind::CryoArrow || !frustum.SphereVisible(p.pos, 2.0f)) continue;
                Vec3 dir = (p.vel.LenSq() > 0.01f) ? p.vel.Normalized() : Vec3{0, -1, 0};
                Quat q = Quat::FromTo({0, 1, 0}, dir);
                Mat4 AM = Mat4::TRS(p.pos - dir * 0.45f, q, {0.10f, 1.05f, 0.10f});
                shaders.skillVfx.SetM4("u_mvp", vp * AM);
                shaders.skillVfx.SetV4("u_color", {cryoMeta.col.x, cryoMeta.col.y, cryoMeta.col.z, 0.95f});
                shaders.skillVfx.SetV4("u_coreCol", cryoMeta.coreCol);
                shaders.skillVfx.SetF1("u_progress", 0.1f);
                shaders.skillVfx.SetF1("u_mode", 4.0f);
                meshes.vfxOrb.Draw();
            }
        }

        // Active Elemental Energy Orbs flying toward player
        for (const auto& o : orbs) {
            if (!frustum.SphereVisible(o.pos, 1.0f)) continue;
            float s = 0.16f + 0.04f * std::sin(now * 14.0f + o.pos.x);
            shaders.skillVfx.SetM4("u_mvp", vp * Mat4::TRS(o.pos, Quat::Identity(), {s, s, s}));
            shaders.skillVfx.SetV4("u_color", o.col);
            shaders.skillVfx.SetV4("u_coreCol", {1, 1, 1, 1});
            shaders.skillVfx.SetF1("u_progress", 0.1f);
            shaders.skillVfx.SetF1("u_mode", 3.0f);
            meshes.vfxOrb.Draw();
        }

        // Shimmering Jade/Geo Shield Barrier Ring around player
        if (hasShield) {
            float pulse = 0.85f + 0.15f * std::sin(now * 5.5f);
            Mat4 SM = Mat4::TRS({ps.x, ps.y + 0.95f, ps.z}, Quat::EulerDeg(10.0f * std::sin(now * 2.2f), now * 70.0f, 0), {1.12f, 1.12f, 1.12f});
            shaders.skillVfx.SetM4("u_mvp", vp * SM);
            shaders.skillVfx.SetV4("u_color", {geoMeta.col.x, geoMeta.col.y, geoMeta.col.z, 0.36f * pulse});
            shaders.skillVfx.SetV4("u_coreCol", geoMeta.coreCol);
            shaders.skillVfx.SetF1("u_progress", 0.15f);
            shaders.skillVfx.SetF1("u_mode", 0.0f);
            meshes.vfxDisc.Draw();
        }

        (void)textures;
        glDepthMask(GL_TRUE);
        glEnable(GL_CULL_FACE);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_BLEND);
    }
};

} // namespace rimba
