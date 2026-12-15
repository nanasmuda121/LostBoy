#pragma once
#include "rimba_math.hpp"
#include "rimba_meshes.hpp"
#include "rimba_world.hpp"
#include "rimba_player_boat.hpp"
#include "rimba_audio.hpp"
#include <vector>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <string>

namespace rimba {

enum class EntityType { Zombie = 0, Sheep, Cow, Horse, Chicken, Pig };

struct EntityMeshSet {
    // Procedural fallback / Sheep meshes
    GPUMesh body, head, armL, armR, legL, legR, backLegL, backLegR, tail;

    // Continuous GPU-skinned mesh loaded from CustomModels.bin ('CSKN')
    SkinnedGPUMesh skinnedMesh;
    GLuint customTex = 0;
    std::vector<Vec3> pivs;
    bool hasCustom = false;
    bool doubleSided = true;

    void Destroy() {
        body.Destroy(); head.Destroy(); armL.Destroy(); armR.Destroy();
        legL.Destroy(); legR.Destroy(); backLegL.Destroy(); backLegR.Destroy(); tail.Destroy();
        skinnedMesh.Destroy();
        pivs.clear();
        customTex = 0;
        hasCustom = false;
    }
};

struct RagdollLink { uint8_t a = 0, b = 0; float len = 0.3f; };

struct WorldEntity {
    static constexpr int kRopeNodes = 12;
    int id = 0;
    EntityType type = EntityType::Sheep;
    float x = 0, y = 0, z = 0, ry = 0;
    float vx = 0, vz = 0, vy = 0;
    float hp = 12, maxHp = 12;
    float radius = 0.55f;
    float walkPhase = 0;
    float stateTimer = 0;
    float attackCd = 0;
    float attackAnimT = 0;
    float hitFlash = 0;
    float chillT = 0.0f, stunT = 0.0f, burnT = 0.0f;
    float grazeAmt = 0;
    float wanderYaw = 0;
    bool moving = false;
    bool fleeing = false;
    bool angry = false;
    bool mounted = false;
    bool burning = false;
    bool leashed = false;
    bool hitched = false;
    Vec3 hitchPos{};
    std::string hitchObjKey;
    int boatIdx = -1;
    bool onCargo = false;
    Vec2 boatLocal{};
    float boatPitch = 0.0f, boatRoll = 0.0f;
    float speed = 0;
    float soundCd = 4.0f;
    float hoofAccum = 0.0f;

    // Continuous 12-node Verlet rope chain (slack/taut/swinging foley-free rope physics)
    Vec3 ropePos[kRopeNodes]{};
    Vec3 ropePrev[kRopeNodes]{};
    bool ropeInit = false;

    // Articulated death ragdoll (Verlet nodes + rigid core truss + flailing limbs)
    bool dead = false;
    float deadTimer = 0.0f;
    uint8_t variant = 0;
    Vec3 rdPos[16]{};
    Vec3 rdPrev[16]{};
    RagdollLink rdLinks[28]{};
    int rdNodeCount = 0;
    int rdLinkCount = 0;
    Vec3 rdTorsoRestOff{}; // Offset from quad/bird core center to entity root origin
    Vec3 rdRefDir[6]{};    // Initial direction vectors at rest so death transition has zero snap/fold

    // Independent UAL2 animation player for custom rigged Zombies
    AnimPlayer anim;
};

class EntityManager {
public:
    EntityMeshSet meshes[6]{};
    std::vector<EntityMeshSet> zombieExtras;
    std::vector<GLuint> customTexPool;
    const AnimBank* animBankPtr = nullptr;
    std::vector<WorldEntity> list;
    float spawnTimer = 1.5f;
    int nextId = 1;
    Mulberry rng{7331u};

    void InitGL() {
        BuildZombieMesh();
        BuildSheepMesh();
        BuildCowMesh();
        BuildHorseMesh();
        BuildChickenMesh();
        BuildPigMesh();
    }

    bool LoadCustomModels(const uint8_t* data, size_t size) {
        if (!data || size < 12 || std::memcmp(data, "CSKN", 4) != 0) return false;
        size_t off = 4;
        auto readBytes = [&](void* dst, size_t len) -> bool {
            if (off + len > size) return false;
            std::memcpy(dst, data + off, len);
            off += len;
            return true;
        };

        uint32_t numTex = 0, numModels = 0;
        if (!readBytes(&numTex, 4) || !readBytes(&numModels, 4)) return false;

        for (GLuint t : customTexPool) if (t) glDeleteTextures(1, &t);
        customTexPool.clear();
        for (auto& zv : zombieExtras) zv.Destroy();
        zombieExtras.clear();

        for (uint32_t ti = 0; ti < numTex; ++ti) {
            uint16_t nlen = 0, w = 0, h = 0;
            if (!readBytes(&nlen, 2) || !readBytes(&w, 2) || !readBytes(&h, 2)) return false;
            std::string tname(nlen, '\0');
            if (nlen && !readBytes(&tname[0], nlen)) return false;
            size_t pxBytes = size_t(w) * size_t(h) * 4;
            if (off + pxBytes > size) return false;
            GLuint tex = 0;
            glGenTextures(1, &tex);
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data + off);
            glGenerateMipmap(GL_TEXTURE_2D);
            off += pxBytes;
            customTexPool.push_back(tex);
        }

        for (uint32_t mi = 0; mi < numModels; ++mi) {
            uint16_t mlen = 0, nv16 = 0;
            int16_t texIdx = -1;
            uint8_t dsFlag = 1, nPivs = 0;
            uint32_t ni = 0;
            if (!readBytes(&mlen, 2) || !readBytes(&texIdx, 2) || !readBytes(&dsFlag, 1) ||
                !readBytes(&nPivs, 1) || !readBytes(&nv16, 2) || !readBytes(&ni, 4)) return false;
            uint32_t nv = nv16;
            std::string mname(mlen, '\0');
            if (mlen && !readBytes(&mname[0], mlen)) return false;

            std::vector<Vec3> pv(nPivs);
            if (nPivs && !readBytes(pv.data(), size_t(nPivs) * sizeof(Vec3))) return false;
            std::vector<SkinnedVertex> verts(nv);
            std::vector<uint32_t> idx(ni);
            if (nv && !readBytes(verts.data(), size_t(nv) * sizeof(SkinnedVertex))) return false;
            if (ni && !readBytes(idx.data(), size_t(ni) * sizeof(uint32_t))) return false;

            int etIdx = -1;
            bool isZombieExtra = false;
            if (mname == "zombie") etIdx = int(EntityType::Zombie);
            else if (mname.rfind("zombie_", 0) == 0) isZombieExtra = true;
            else if (mname == "cow") etIdx = int(EntityType::Cow);
            else if (mname == "chicken") etIdx = int(EntityType::Chicken);
            else if (mname == "horse") etIdx = int(EntityType::Horse);
            else if (mname == "pig") etIdx = int(EntityType::Pig);

            if (isZombieExtra && ni > 0) {
                EntityMeshSet em;
                em.skinnedMesh.Upload(verts.data(), verts.size(), idx.data(), idx.size());
                em.customTex = (texIdx >= 0 && texIdx < int(customTexPool.size())) ? customTexPool[texIdx] : 0;
                em.pivs = std::move(pv);
                em.doubleSided = (dsFlag != 0);
                em.hasCustom = true;
                zombieExtras.push_back(std::move(em));
            } else if (etIdx >= 0 && ni > 0) {
                EntityMeshSet& em = meshes[etIdx];
                em.skinnedMesh.Upload(verts.data(), verts.size(), idx.data(), idx.size());
                em.customTex = (texIdx >= 0 && texIdx < int(customTexPool.size())) ? customTexPool[texIdx] : 0;
                em.pivs = std::move(pv);
                em.doubleSided = (dsFlag != 0);
                em.hasCustom = true;
            }
        }
        return true;
    }

    void DestroyGL() {
        for (int i = 0; i < 6; ++i) meshes[i].Destroy();
        for (auto& zv : zombieExtras) zv.Destroy();
        zombieExtras.clear();
        for (GLuint t : customTexPool) if (t) glDeleteTextures(1, &t);
        customTexPool.clear();
    }

    const EntityMeshSet& MeshFor(const WorldEntity& e) const {
        if (e.type == EntityType::Zombie && !zombieExtras.empty()) {
            uint32_t idx = uint32_t(e.variant) % uint32_t(1 + zombieExtras.size());
            return (idx == 0) ? meshes[int(EntityType::Zombie)] : zombieExtras[idx - 1];
        }
        return meshes[int(e.type)];
    }

    void Reset() {
        list.clear();
        spawnTimer = 1.0f;
        nextId = 1;
    }

    static std::string TypeName(EntityType t) {
        switch (t) {
            case EntityType::Zombie: return "Zombie";
            case EntityType::Sheep: return "Domba";
            case EntityType::Cow: return "Sapi";
            case EntityType::Horse: return "Kuda";
            case EntityType::Chicken: return "Ayam";
            case EntityType::Pig: return "Babi Hutan";
        }
        return "Hewan";
    }

    WorldEntity* FindById(int id) {
        for (auto& e : list) if (e.id == id) return &e;
        return nullptr;
    }

    WorldEntity* FindLeashed() {
        for (auto& e : list) if (e.leashed) return &e;
        return nullptr;
    }

    const WorldEntity* FindLeashedConst() const {
        for (const auto& e : list) if (e.leashed) return &e;
        return nullptr;
    }

    int CountLeashed() const {
        int c = 0;
        for (const auto& e : list) if (!e.dead && e.leashed) ++c;
        return c;
    }

    int CountHitched() const {
        int c = 0;
        for (const auto& e : list) if (!e.dead && e.hitched) ++c;
        return c;
    }

    WorldEntity* FindLeashedClosestTo(const Vec3& pos) {
        WorldEntity* best = nullptr; float bd2 = 1e9f;
        for (auto& e : list) {
            if (e.dead || !e.leashed) continue;
            float d2 = (e.x - pos.x)*(e.x - pos.x) + (e.z - pos.z)*(e.z - pos.z);
            if (d2 < bd2) { bd2 = d2; best = &e; }
        }
        return best;
    }

    WorldEntity* FindNearestTiedOrTame(const Vec3& pos, float maxDist, bool onlyTied) {
        WorldEntity* best = nullptr;
        float bestD2 = maxDist * maxDist;
        for (auto& e : list) {
            if (e.dead || e.type == EntityType::Zombie || e.mounted || e.boatIdx >= 0) continue;
            if (onlyTied && !e.leashed && !e.hitched) continue;
            float dx = e.x - pos.x, dz = e.z - pos.z;
            float d2 = dx * dx + dz * dz;
            if (d2 < bestD2) { bestD2 = d2; best = &e; }
        }
        return best;
    }

    int CountOnBoat(int bi) const {
        int c = 0;
        for (const auto& e : list) if (!e.dead && e.boatIdx == bi) ++c;
        return c;
    }

    static void StepRopeChain(WorldEntity& e, const Vec3& aPos, const Vec3& bPos, const World& world, float waveTime, float dt) {
        constexpr int N = WorldEntity::kRopeNodes;
        float d0 = (bPos - aPos).Len();
        if (!e.ropeInit || (e.ropePos[0] - aPos).LenSq() > 36.0f || (e.ropePos[N - 1] - bPos).LenSq() > 36.0f) {
            for (int k = 0; k < N; ++k) {
                float u = float(k) / float(N - 1);
                Vec3 p = Lerp(aPos, bPos, u);
                p.y -= Clamp(d0 * 0.14f, 0.08f, 0.45f) * std::sin(u * kPi);
                e.ropePos[k] = p;
                e.ropePrev[k] = p;
            }
            e.ropeInit = true;
            return;
        }
        float sdt = Clamp(dt, 0.001f, 0.032f);
        float maxLen = e.leashed ? 5.2f : 3.9f;
        float slackCurve = Clamp01(1.0f - d0 / (maxLen * 0.85f));
        float totalLen = Clamp(d0 * 1.07f + slackCurve * 0.45f, d0 + 0.03f, std::max(d0 + 0.03f, maxLen));
        float segLen = totalLen / float(N - 1);

        e.ropePos[0] = aPos; e.ropePrev[0] = aPos;
        e.ropePos[N - 1] = bPos; e.ropePrev[N - 1] = bPos;

        float gStep = -14.5f * sdt * sdt;
        for (int k = 1; k < N - 1; ++k) {
            Vec3 vel = (e.ropePos[k] - e.ropePrev[k]) * 0.90f;
            float sway = std::sin(waveTime * 2.1f + float(k) * 0.7f + float(e.id)) * 0.18f * sdt * sdt;
            e.ropePrev[k] = e.ropePos[k];
            e.ropePos[k] += vel + Vec3{sway, gStep, -sway * 0.7f};
        }

        for (int iter = 0; iter < 10; ++iter) {
            e.ropePos[0] = aPos;
            e.ropePos[N - 1] = bPos;
            for (int k = 0; k < N - 1; ++k) {
                Vec3 delta = e.ropePos[k + 1] - e.ropePos[k];
                float len = delta.Len();
                if (len < 1e-5f) continue;
                float diff = (len - segLen) / len;
                if (k == 0) {
                    e.ropePos[k + 1] = e.ropePos[k + 1] - delta * diff;
                } else if (k + 1 == N - 1) {
                    e.ropePos[k] = e.ropePos[k] + delta * diff;
                } else {
                    e.ropePos[k]     = e.ropePos[k]     + delta * (0.5f * diff);
                    e.ropePos[k + 1] = e.ropePos[k + 1] - delta * (0.5f * diff);
                }
            }
            for (int k = 1; k < N - 1; ++k) {
                Vec3& p = e.ropePos[k];
                float minY = std::max(world.Ground(p.x, p.z, p.y) + 0.03f,
                                      -0.35f + WaterSystem::WaveHeightWorld(p.x, p.z, waveTime, world.seed) + 0.01f);
                if (p.y < minY) p.y = minY;
            }
        }
        e.ropePos[0] = aPos;
        e.ropePos[N - 1] = bPos;
    }

    Vec3 NeckPos(const WorldEntity& e) const {
        float sy = std::sin(e.ry), cy = std::cos(e.ry);
        switch (e.type) {
            case EntityType::Horse:   return {e.x + sy * 0.56f, e.y + 1.24f, e.z + cy * 0.56f};
            case EntityType::Cow:     return {e.x + sy * 0.52f, e.y + 0.96f, e.z + cy * 0.52f};
            case EntityType::Sheep:   return {e.x + sy * 0.36f, e.y + 0.72f, e.z + cy * 0.36f};
            case EntityType::Chicken: return {e.x + sy * 0.16f, e.y + 0.42f, e.z + cy * 0.16f};
            case EntityType::Pig:     return {e.x + sy * 0.34f, e.y + 0.62f, e.z + cy * 0.34f};
            default:                  return {e.x, e.y + 1.0f, e.z};
        }
    }

    bool BoardOnBoat(WorldEntity& e, int bi, const PlacedObj& boat, RimbaAudio& audio, std::string& outToast) {
        if (e.dead || e.type == EntityType::Zombie) return false;
        int cap = boat.hasCargo ? 4 : 1;
        bool used[4]{};
        static const float kCargoSlots[4][2] = {{-0.58f, -1.90f}, {0.58f, -1.90f}, {-0.58f, -3.35f}, {0.58f, -3.35f}};
        for (const auto& other : list) {
            if (other.dead || other.boatIdx != bi) continue;
            if (!boat.hasCargo) { used[0] = true; break; }
            int bestS = 0; float bd = 1e9f;
            for (int k = 0; k < 4; ++k) {
                float dd = std::hypot(other.boatLocal.x - kCargoSlots[k][0], other.boatLocal.y - kCargoSlots[k][1]);
                if (dd < bd) { bd = dd; bestS = k; }
            }
            used[bestS] = true;
        }
        int pick = -1;
        for (int k = 0; k < cap; ++k) if (!used[k]) { pick = k; break; }
        if (pick < 0) {
            outToast = boat.hasCargo ? "Kargo kapal penuh! (Maks 4 hewan)" : "Kapal penuh! Pasang Kargo Kapal untuk muat lebih banyak";
            return false;
        }
        Vec2 loc = boat.hasCargo ? Vec2{kCargoSlots[pick][0], kCargoSlots[pick][1]}
                                 : Vec2{0.0f, boat.id == "kapal_camp" ? -2.75f : -2.55f};
        e.boatIdx = bi;
        e.onCargo = boat.hasCargo;
        e.boatLocal = loc;
        e.leashed = false;
        e.hitched = false;
        e.ropeInit = false;
        e.mounted = false;
        e.fleeing = false;
        e.speed = 0.0f; e.vx = e.vz = e.vy = 0.0f;
        Vec3 wp = e.onCargo
            ? World::CargoWorldPoint(boat, loc.x, 0.57f, loc.y)
            : World::BoatPointWorld(boat, {loc.x, 0.57f, loc.y});
        e.x = wp.x; e.y = wp.y; e.z = wp.z;
        e.ry = e.onCargo && boat.cargo.init ? boat.cargo.ry : boat.ry;
        e.boatPitch = e.onCargo && boat.cargo.init ? boat.cargo.pitch : boat.bs.pitch;
        e.boatRoll = e.onCargo && boat.cargo.init ? boat.cargo.roll : boat.bs.roll;
        audio.Play(VoiceKey(e.type, "idle"), 0.85f);
        outToast = TypeName(e.type) + (boat.hasCargo ? " dinaikkan ke kargo kapal!" : " dinaikkan ke kapal!");
        return true;
    }

    int UnloadFromBoat(int bi, const PlacedObj& boat, const World& world, RimbaAudio& audio) {
        int unloaded = 0;
        Vec3 cargoCtr = boat.hasCargo ? World::CargoCenterWorld(boat)
                                      : World::BoatPointWorld(boat, {0.0f, 0.57f, -2.8f});
        float refRy = (boat.hasCargo && boat.cargo.init) ? boat.cargo.ry : boat.ry;
        float sy = std::sin(refRy), cy = std::cos(refRy);
        Vec3 dropOrigin{cargoCtr.x - sy * 2.8f, cargoCtr.y, cargoCtr.z - cy * 2.8f};
        float bestX = dropOrigin.x, bestZ = dropOrigin.z, bestScore = -1e9f;
        for (int r = 1; r <= 7; ++r) {
            for (int k = 0; k < 12; ++k) {
                float a = k * (kTau / 12.0f);
                float tx = cargoCtr.x + std::cos(a) * float(r) * 1.4f;
                float tz = cargoCtr.z + std::sin(a) * float(r) * 1.4f;
                float h = world.H(tx, tz);
                if (h < -0.55f || !world.CanOccupy(tx, tz, h)) continue;
                float sc = h - float(r) * 0.12f;
                if (h >= 0.05f) sc += 2.0f;
                if (sc > bestScore) { bestScore = sc; bestX = tx; bestZ = tz; }
            }
            if (bestScore > 1.2f) break;
        }
        int slotIdx = 0;
        for (auto& e : list) {
            if (e.dead || e.boatIdx != bi) continue;
            float ang = slotIdx * 1.75f;
            float rad = 0.65f * float(slotIdx > 0 ? 1 : 0);
            e.boatIdx = -1; e.onCargo = false;
            e.boatPitch = e.boatRoll = 0.0f;
            e.x = bestX + std::cos(ang) * rad;
            e.z = bestZ + std::sin(ang) * rad;
            e.y = std::max(world.H(e.x, e.z), -0.35f);
            e.vy = 0.0f; e.speed = 0.0f;
            e.leashed = false; e.hitched = false; e.ropeInit = false;
            ++slotIdx;
            ++unloaded;
        }
        if (unloaded > 0) audio.Play("step_deck", 0.65f);
        return unloaded;
    }

    void ResolveCollisions(PlayerState& ps, const World& world) {
        const float playerR = 0.36f;
        // 1. Solid entity-entity separation (horses, cows, sheep, chickens, zombies never fuse inside each other)
        for (size_t i = 0; i < list.size(); ++i) {
            WorldEntity& a = list[i];
            if (a.dead || a.mounted || a.boatIdx >= 0) continue;
            for (size_t j = i + 1; j < list.size(); ++j) {
                WorldEntity& b = list[j];
                if (b.dead || b.mounted || b.boatIdx >= 0) continue;
                if (std::abs((a.y + 0.6f) - (b.y + 0.6f)) > 1.35f) continue;
                float dx = a.x - b.x, dz = a.z - b.z;
                float minD = (a.radius + b.radius) * 0.90f;
                float d2 = dx * dx + dz * dz;
                if (d2 < minD * minD) {
                    float d = std::sqrt(d2);
                    float nx = (d > 0.001f) ? dx / d : 1.0f;
                    float nz = (d > 0.001f) ? dz / d : 0.0f;
                    float push = (minD - d) * 0.5f;
                    float ax = a.x + nx * push, az = a.z + nz * push;
                    float bx = b.x - nx * push, bz = b.z - nz * push;
                    if (world.CanOccupy(ax, az, a.y)) { a.x = ax; a.z = az; }
                    if (world.CanOccupy(bx, bz, b.y)) { b.x = bx; b.z = bz; }
                }
            }
        }
        // 2. Solid player <-> entity collision (animals and zombies physically block walking through them!)
        if (ps.boatIdx < 0 && !ps.sl) {
            for (auto& e : list) {
                if (e.dead || e.mounted || (ps.mountIdx == e.id)) continue;
                if (std::abs((ps.y + 0.72f) - (e.y + 0.65f)) > 1.35f) continue;
                float dx = ps.x - e.x, dz = ps.z - e.z;
                float minD = playerR + e.radius;
                float d2 = dx * dx + dz * dz;
                if (d2 < minD * minD) {
                    float d = std::sqrt(d2);
                    float nx = (d > 0.001f) ? dx / d : 0.0f;
                    float nz = (d > 0.001f) ? dz / d : 1.0f;
                    float overlap = minD - d;
                    if (e.boatIdx >= 0) {
                        ps.x += nx * overlap; ps.z += nz * overlap;
                    } else {
                        float npx = ps.x + nx * overlap * 0.70f;
                        float npz = ps.z + nz * overlap * 0.70f;
                        float nex = e.x - nx * overlap * 0.30f;
                        float nez = e.z - nz * overlap * 0.30f;
                        ps.x = npx; ps.z = npz;
                        if (world.CanOccupy(nex, nez, e.y)) { e.x = nex; e.z = nez; }
                    }
                }
            }
        }
    }

    void SpawnAround(const PlayerState& ps, const World& world, float dayLight, bool storySafeDay = false) {
        int animalCnt = 0, zombieCnt = 0;
        for (const auto& e : list) {
            if (e.type == EntityType::Zombie) zombieCnt++;
            else animalCnt++;
        }

        if (animalCnt < 16) {
            for (int tries = 0; tries < 6; ++tries) {
                float ang = rng.Next() * kTau;
                float dist = 16.0f + rng.Next() * 34.0f;
                float sx = ps.x + std::sin(ang) * dist;
                float sz = ps.z + std::cos(ang) * dist;
                TerrainInfo inf = WorldGen::Info(sx, sz, world.seed);
                if (inf.h < 0.7f || inf.biome == Biome::Snow || inf.biome == Biome::Desert) continue;
                float slp = std::abs(world.H(sx + 1, sz) - world.H(sx - 1, sz)) + std::abs(world.H(sx, sz + 1) - world.H(sx, sz - 1));
                if (slp > 1.8f) continue;

                float r = rng.Next();
                EntityType et = (r < 0.25f) ? EntityType::Sheep
                              : (r < 0.46f) ? EntityType::Cow
                              : (r < 0.64f) ? EntityType::Horse
                              : (r < 0.82f) ? EntityType::Pig
                                            : EntityType::Chicken;
                AddEntity(et, sx, inf.h, sz);
                break;
            }
        }

        bool nightNow = dayLight < 0.44f && !storySafeDay;
        if (nightNow && zombieCnt < 4) {
            for (int tries = 0; tries < 5; ++tries) {
                float ang = rng.Next() * kTau;
                float dist = 18.0f + rng.Next() * 24.0f;
                float sx = ps.x + std::sin(ang) * dist;
                float sz = ps.z + std::cos(ang) * dist;
                float h = world.H(sx, sz);
                if (h < 0.6f) continue;
                if (world.TentNear(sx, sz) > 0.5f) continue;
                AddEntity(EntityType::Zombie, sx, h, sz);
                break;
            }
        }
    }

    int AddEntity(EntityType t, float x, float y, float z) {
        WorldEntity e;
        e.id = nextId++;
        e.type = t;
        e.x = x; e.y = y; e.z = z;
        e.ry = rng.Next() * kTau;
        e.wanderYaw = e.ry;
        e.stateTimer = 1.0f + rng.Next() * 3.0f;
        e.soundCd = 1.8f + rng.Next() * 7.0f;
        e.hoofAccum = 0.0f;
        e.anim.Reset();
        if (t == EntityType::Zombie) {
            e.anim.cur = "Zombie_Idle_Loop";
            e.variant = zombieExtras.empty() ? 0 : uint8_t(rng.RangeInt(0, 1 + int(zombieExtras.size())));
        }
        switch (t) {
            case EntityType::Zombie:  e.hp = e.maxHp = 14.0f; e.radius = 0.48f; break;
            case EntityType::Sheep:   e.hp = e.maxHp = 12.0f; e.radius = 0.55f; break;
            case EntityType::Cow:     e.hp = e.maxHp = 18.0f; e.radius = 0.72f; break;
            case EntityType::Horse:   e.hp = e.maxHp = 24.0f; e.radius = 0.78f; break;
            case EntityType::Chicken: e.hp = e.maxHp =  6.0f; e.radius = 0.34f; break;
            case EntityType::Pig:     e.hp = e.maxHp = 20.0f; e.radius = 0.56f; break;
        }
        list.push_back(e);
        return e.id;
    }

    WorldEntity* FindTarget(const Vec3& pos, const Vec2& fwd, float maxDist = 3.4f) {
        WorldEntity* best = nullptr;
        float bestSc = 1e9f;
        for (auto& e : list) {
            if (e.dead || e.mounted) continue;
            float dx = e.x - pos.x, dz = e.z - pos.z;
            float d = std::sqrt(dx * dx + dz * dz);
            if (d > maxDist + e.radius) continue;
            float dot = (d < 0.35f) ? 1.0f : (dx * fwd.x + dz * fwd.y) / d;
            if (d > 1.1f && dot < 0.25f) continue;
            float sc = d - dot * 1.4f;
            if (sc < bestSc) { bestSc = sc; best = &e; }
        }
        return best;
    }

    static const char* VoiceKey(EntityType t, const char* kind) {
        switch (t) {
            case EntityType::Zombie:
                return std::strcmp(kind, "die") == 0 ? "zombie_die" : (std::strcmp(kind, "hurt") == 0 ? "zombie_hurt" : "zombie_idle");
            case EntityType::Sheep:
                return std::strcmp(kind, "die") == 0 ? "sheep_die" : (std::strcmp(kind, "hurt") == 0 ? "sheep_hurt" : "sheep_idle");
            case EntityType::Cow:
                return std::strcmp(kind, "die") == 0 ? "cow_die" : (std::strcmp(kind, "hurt") == 0 ? "cow_hurt" : "cow_idle");
            case EntityType::Horse:
                return std::strcmp(kind, "die") == 0 ? "horse_die" : (std::strcmp(kind, "hurt") == 0 ? "horse_hurt" : "horse_idle");
            case EntityType::Chicken:
                return std::strcmp(kind, "die") == 0 ? "chicken_die" : (std::strcmp(kind, "hurt") == 0 ? "chicken_hurt" : "chicken_idle");
            case EntityType::Pig:
                return std::strcmp(kind, "die") == 0 ? "pig_die" : (std::strcmp(kind, "hurt") == 0 ? "pig_hurt" : "pig_idle");
        }
        return "sheep_idle";
    }

    void AddRagdollLink(WorldEntity& e, uint8_t a, uint8_t b, float scaleLen = 1.0f) {
        if (e.rdLinkCount >= 28) return;
        float d = (e.rdPos[b] - e.rdPos[a]).Len() * scaleLen;
        e.rdLinks[e.rdLinkCount++] = {a, b, std::max(0.06f, d)};
    }

    void InitRagdoll(WorldEntity& e, float kbX, float kbZ, World& world, float waveTime) {
        e.dead = true;
        e.deadTimer = 0.0f;
        e.rdNodeCount = 0;
        e.rdLinkCount = 0;
        e.mounted = false;
        e.speed = 0.0f;
        float spin = (rng.Next() - 0.5f) * 1.8f;
        Mat4 root = Mat4::TRS({e.x, e.y, e.z},
                              e.boatIdx >= 0 ? Quat::EulerDeg(e.boatPitch * kRad2Deg, e.ry * kRad2Deg, e.boatRoll * kRad2Deg)
                                             : Quat::EulerDeg(0, e.ry * kRad2Deg, 0),
                              {1, 1, 1});
        auto setNode = [&](int idx, const Vec3& wp, const Vec3& initVel) {
            e.rdPos[idx] = wp;
            e.rdPrev[idx] = wp - initVel * 0.016f;
        };
        Vec3 baseVel{e.vx + kbX * 3.8f, 1.8f, e.vz + kbZ * 3.8f};
        Vec3 topVel{e.vx + kbX * 5.8f + std::cos(e.ry) * spin, 2.8f, e.vz + kbZ * 5.8f - std::sin(e.ry) * spin};
        const EntityMeshSet& m = MeshFor(e);

        if (e.type == EntityType::Zombie) {
            Vec3 restP[16] = {
                {0,0.89f,0}, {0,0.97f,0.01f}, {0,1.53f,0},
                {-0.18f,1.43f,-0.04f}, {-0.23f,1.18f,-0.05f},
                {0.18f,1.43f,-0.04f}, {0.23f,1.18f,-0.05f},
                {-0.10f,0.89f,0}, {-0.12f,0.51f,0.01f}, {-0.13f,0.10f,-0.05f},
                {0.10f,0.89f,0}, {0.12f,0.51f,0.01f}, {0.13f,0.10f,-0.05f},
                {0,1.76f,0}, {-0.25f,0.90f,-0.04f}, {0.25f,0.90f,-0.04f}
            };
            if (m.hasCustom && m.pivs.size() >= 13) {
                for (int k = 0; k < 13; ++k) restP[k] = m.pivs[k];
                restP[13] = m.pivs[2] + Vec3{0, 0.24f, 0};
                restP[14] = m.pivs[4] + Vec3{-0.03f, -0.26f, 0.02f};
                restP[15] = m.pivs[6] + Vec3{0.03f, -0.26f, 0.02f};
            }
            AnimPose pose;
            if (animBankPtr && !animBankPtr->clips.empty()) pose = e.anim.Evaluate(*animBankPtr, 0.0f);
            Mat4 lb[13];
            lb[0]  = Mat4::TRS(restP[0], pose.rot[0], {1,1,1});
            lb[1]  = lb[0] * Mat4::TRS(restP[1] - restP[0], pose.rot[1], {1,1,1});
            lb[2]  = lb[1] * Mat4::TRS(restP[2] - restP[1], pose.rot[2], {1,1,1});
            lb[3]  = lb[1] * Mat4::TRS(restP[3] - restP[1], pose.rot[3], {1,1,1});
            lb[4]  = lb[3] * Mat4::TRS(restP[4] - restP[3], pose.rot[4], {1,1,1});
            lb[5]  = lb[1] * Mat4::TRS(restP[5] - restP[1], pose.rot[5], {1,1,1});
            lb[6]  = lb[5] * Mat4::TRS(restP[6] - restP[5], pose.rot[6], {1,1,1});
            lb[7]  = lb[0] * Mat4::TRS(restP[7] - restP[0], pose.rot[7], {1,1,1});
            lb[8]  = lb[7] * Mat4::TRS(restP[8] - restP[7], pose.rot[8], {1,1,1});
            lb[9]  = lb[8] * Mat4::TRS(restP[9] - restP[8], pose.rot[9], {1,1,1});
            lb[10] = lb[0] * Mat4::TRS(restP[10] - restP[0], pose.rot[10], {1,1,1});
            lb[11] = lb[10] * Mat4::TRS(restP[11] - restP[10], pose.rot[11], {1,1,1});
            lb[12] = lb[11] * Mat4::TRS(restP[12] - restP[11], pose.rot[12], {1,1,1});
            for (int k = 0; k < 13; ++k) {
                Vec3 iv = (k >= 1 && k <= 6) ? topVel : baseVel;
                setNode(k, root.TransformPoint({lb[k].m[12], lb[k].m[13], lb[k].m[14]}), iv);
            }
            setNode(13, root.TransformPoint(lb[2].TransformPoint(restP[13] - restP[2])), topVel);
            setNode(14, root.TransformPoint(lb[4].TransformPoint(restP[14] - restP[4])), topVel);
            setNode(15, root.TransformPoint(lb[6].TransformPoint(restP[15] - restP[6])), topVel);
            e.rdNodeCount = 16;
            // Rigid torso & pelvis tetrahedra + limb bone links
            uint8_t pairs[][2] = {
                {0,1},{1,2},{2,13}, {0,3},{0,5},{1,3},{1,5},{3,5},
                {0,7},{0,10},{7,10},{7,5},{10,3},
                {3,4},{4,14}, {5,6},{6,15},
                {7,8},{8,9}, {10,11},{11,12}
            };
            for (auto& pr : pairs) AddRagdollLink(e, pr[0], pr[1]);
        } else if (e.type == EntityType::Chicken) {
            // 5-node rigid octahedron core (0=rear, 1=front, 2=top, 3=left, 4=right) + single ball-joint head, wings & legs!
            float by = (m.hasCustom && m.pivs.size() >= 6) ? m.pivs[0].y : 0.28f;
            float tipBiasX = (rng.Next() < 0.5f ? -1.0f : 1.0f) * (1.2f + rng.Next() * 0.9f);
            Vec3 sideVel = topVel + Vec3{std::cos(e.ry) * tipBiasX, 0.7f, -std::sin(e.ry) * tipBiasX};
            Vec3 loc[10] = {
                {0, by, -0.13f}, {0, by, 0.13f}, {0, by + 0.16f, 0}, {-0.09f, by, 0}, {0.09f, by, 0},
                {0, 0.50f, 0.21f}, {-0.23f, by - 0.02f, 0}, {0.23f, by - 0.02f, 0}, {-0.045f, 0.03f, 0}, {0.045f, 0.03f, 0}
            };
            e.rdTorsoRestOff = {0, by, 0};
            if (m.hasCustom && m.pivs.size() >= 6) {
                e.rdRefDir[0] = (loc[5] - m.pivs[1]).Normalized();
                e.rdRefDir[1] = (loc[6] - m.pivs[2]).Normalized();
                e.rdRefDir[2] = (loc[7] - m.pivs[3]).Normalized();
                e.rdRefDir[3] = (loc[8] - m.pivs[4]).Normalized();
                e.rdRefDir[4] = (loc[9] - m.pivs[5]).Normalized();
            }
            for (int k = 0; k < 10; ++k) setNode(k, root.TransformPoint(loc[k]), k < 8 ? sideVel : baseVel);
            e.rdNodeCount = 10;
            uint8_t pairs[][2] = {
                {0,1},{0,2},{0,3},{0,4},{1,2},{1,3},{1,4},{2,3},{2,4},{3,4},
                {1,5}, {3,6}, {4,7}, {3,8}, {4,9}
            };
            for (auto& pr : pairs) AddRagdollLink(e, pr[0], pr[1]);
        } else {
            // Quadruped (Horse, Cow, Sheep, Pig): rigid 5-point torso box + floppy head, hooves & tail!
            bool customQuad = (m.hasCustom && (e.type == EntityType::Cow || e.type == EntityType::Horse || e.type == EntityType::Pig) && m.pivs.size() >= 7);
            float bodyY = customQuad ? m.pivs[0].y : 0.62f;
            float fz = customQuad ? m.pivs[2].z : 0.34f;
            float bz = customQuad ? m.pivs[4].z : -0.34f;
            float cz = 0.5f * (fz + bz);
            float hw = customQuad ? std::abs(m.pivs[2].x) : 0.20f;
            Vec3 headTip = (e.type == EntityType::Sheep) ? Vec3{0, 0.74f, 0.78f}
                         : (e.type == EntityType::Cow)   ? Vec3{0, 1.20f, 1.02f}
                         : (e.type == EntityType::Pig)   ? Vec3{0, 0.60f, 0.80f}
                                                         : Vec3{0, 1.38f, 0.94f};
            Vec3 headNeck = customQuad ? m.pivs[1] : Vec3{0, 0.76f, 0.42f};
            Vec3 tailTip = customQuad ? (m.pivs[6] + Vec3{0, (e.type == EntityType::Pig ? 0.04f : -0.45f), (e.type == EntityType::Pig ? -0.18f : -0.22f)}) : Vec3{0, 0.37f, -0.66f};
            float hoofBz = (customQuad && e.type != EntityType::Pig) ? (bz - 0.10f) : bz;
            float tipBiasX = (rng.Next() < 0.5f ? -1.0f : 1.0f) * (2.3f + rng.Next() * 1.4f);
            Vec3 sideTopVel = topVel + Vec3{std::cos(e.ry) * tipBiasX, 0.9f, -std::sin(e.ry) * tipBiasX};
            Vec3 loc[12] = {
                {0, bodyY, bz}, {0, bodyY, fz}, {0, bodyY + 0.30f, cz},
                {-hw, bodyY, cz}, {hw, bodyY, cz},
                headNeck, headTip,
                {-hw, 0.05f, fz}, {hw, 0.05f, fz}, {-hw, 0.05f, hoofBz}, {hw, 0.05f, hoofBz},
                tailTip
            };
            e.rdTorsoRestOff = {0, bodyY, cz};
            if (customQuad) {
                e.rdRefDir[0] = (headTip - m.pivs[1]).Normalized();
                for (int leg = 0; leg < 4; ++leg) e.rdRefDir[1 + leg] = (loc[7 + leg] - m.pivs[2 + leg]).Normalized();
                e.rdRefDir[5] = (tailTip - m.pivs[6]).Normalized();
            }
            for (int k = 0; k < 12; ++k) {
                Vec3 iv = (k >= 2 && k <= 6) ? sideTopVel : baseVel;
                if (k >= 7 && k <= 10) {
                    float legSide = (k == 7 || k == 9) ? -1.0f : 1.0f;
                    iv += Vec3{std::cos(e.ry) * legSide * 1.15f, 0.2f, -std::sin(e.ry) * legSide * 1.15f};
                }
                setNode(k, root.TransformPoint(loc[k]), iv);
            }
            e.rdNodeCount = 12;
            // Rigid 5-point torso frame + single ball-joint head/tail + flexible leg hinges (no over-constrained box)
            uint8_t pairs[][2] = {
                {0,1},{0,2},{0,3},{0,4},{1,2},{1,3},{1,4},{2,3},{2,4},{3,4},
                {1,5},{2,5},{5,6},
                {3,7},{1,7}, {4,8},{1,8}, {3,9},{0,9}, {4,10},{0,10},
                {0,11}
            };
            for (auto& pr : pairs) AddRagdollLink(e, pr[0], pr[1]);
        }
        (void)world; (void)waveTime;
    }

    static void StepRagdoll(WorldEntity& e, const World& world, float waveTime, float dt) {
        e.deadTimer += dt;
        float sdt = Clamp(dt, 0.001f, 0.025f);
        if (e.rdNodeCount <= 0) return;

        float gStep = -18.5f * sdt * sdt;
        for (int k = 0; k < e.rdNodeCount; ++k) {
            Vec3 vel = e.rdPos[k] - e.rdPrev[k];
            Vec3 p = e.rdPos[k];
            float gnd = world.Ground(p.x, p.z, p.y);
            float wy = -0.35f + WaterSystem::WaveHeightWorld(p.x, p.z, waveTime, world.seed) - 0.22f;
            if (world.BoatDeck(p.x, p.z) < -1e8f && gnd < wy) gnd = wy;
            float minY = gnd + ((e.type == EntityType::Chicken) ? 0.04f : 0.07f);
            bool touching = (p.y <= minY + 0.04f);
            vel = vel * (touching ? 0.62f : 0.96f);
            e.rdPrev[k] = p;
            e.rdPos[k] = p + vel + Vec3{0, gStep, 0};
        }

        for (int iter = 0; iter < 10; ++iter) {
            for (int li = 0; li < e.rdLinkCount; ++li) {
                int a = e.rdLinks[li].a, b = e.rdLinks[li].b;
                Vec3 d = e.rdPos[b] - e.rdPos[a];
                float len = d.Len();
                if (len < 1e-5f) continue;
                float diff = (len - e.rdLinks[li].len) / len;
                e.rdPos[a] += d * (0.5f * diff);
                e.rdPos[b] -= d * (0.5f * diff);
            }
            for (int k = 0; k < e.rdNodeCount; ++k) {
                Vec3& p = e.rdPos[k];
                float gnd = world.Ground(p.x, p.z, p.y);
                float wy = -0.35f + WaterSystem::WaveHeightWorld(p.x, p.z, waveTime, world.seed) - 0.22f;
                if (world.BoatDeck(p.x, p.z) < -1e8f && gnd < wy) gnd = wy;
                float minY = gnd + ((e.type == EntityType::Chicken) ? 0.04f : 0.07f);
                if (p.y < minY) p.y = minY;
            }
            // Keep non-zombie core box (0=rear, 1=front, 2=top, 3=left, 4=right) from inverting inside-out on impact
            if (e.type != EntityType::Zombie && e.rdNodeCount >= 5) {
                Vec3 mid = (e.rdPos[0] + e.rdPos[1]) * 0.5f;
                Vec3 upN = Cross(e.rdPos[1] - e.rdPos[0], e.rdPos[4] - e.rdPos[3]).Normalized();
                Vec3 d2 = e.rdPos[2] - mid;
                float proj = Dot(d2, upN);
                if (proj < 0.05f) e.rdPos[2] += upN * (0.14f - proj);
            }
        }
        // Keep root pos centered over ragdoll body for frustum culling & drop alignment
        Vec3 c = (e.type == EntityType::Zombie) ? e.rdPos[0] : (e.rdPos[0] + e.rdPos[1]) * 0.5f;
        e.x = c.x; e.y = c.y; e.z = c.z;
    }

    bool KillWithRagdoll(WorldEntity& e, float kbX, float kbZ, World& world, RimbaAudio& audio, std::string& outToast, bool playSfx = true) {
        if (e.dead) return false;
        Vec3 dp{e.x, e.y + 0.55f, e.z};
        auto dropItem = [&](const std::string& id, int n) {
            world.SpawnDrop(id, n, dp, {(rng.Next() - 0.5f) * 1.6f, 3.0f, (rng.Next() - 0.5f) * 1.6f});
        };
        if (e.leashed || e.hitched) {
            e.leashed = false; e.hitched = false; e.ropeInit = false;
            dropItem("tali", 1);
        }
        switch (e.type) {
            case EntityType::Zombie:
                dropItem("busuk", 1 + rng.RangeInt(0, 2));
                dropItem(rng.Next() < 0.25f ? "besi" : "serat", 1);
                break;
            case EntityType::Sheep:
                dropItem("wol", 1 + rng.RangeInt(0, 2));
                dropItem("dagingM", 1);
                break;
            case EntityType::Cow:
                dropItem("dagingM", 2 + rng.RangeInt(0, 2));
                dropItem("kulit", 1 + rng.RangeInt(0, 2));
                break;
            case EntityType::Horse:
                dropItem("kulit", 1 + rng.RangeInt(0, 2));
                dropItem("dagingM", 1);
                break;
            case EntityType::Chicken:
                dropItem("dagingM", 1);
                dropItem("serat", 1);
                break;
            case EntityType::Pig:
                dropItem("dagingM", 1 + rng.RangeInt(0, 2));
                if (rng.Next() < 0.45f) dropItem("kulit", 1);
                break;
        }
        if (playSfx) audio.Play(VoiceKey(e.type, "die"), 0.95f, 0.94f + rng.Next() * 0.12f);
        outToast = TypeName(e.type) + " dikalahkan!";
        InitRagdoll(e, kbX, kbZ, world, 0.0f);
        return true;
    }

    bool DamageEntity(WorldEntity& e, float dmg, float kbX, float kbZ, World& world, RimbaAudio& audio, std::string& outToast) {
        if (e.dead) return false;
        e.hp -= dmg;
        e.hitFlash = 0.28f;
        float kbMul = (e.type == EntityType::Pig) ? 2.4f : 4.5f;
        e.vx += kbX * kbMul;
        e.vz += kbZ * kbMul;
        e.vy = std::max(e.vy, (e.type == EntityType::Pig) ? 1.4f : 2.4f);
        audio.Play("hit");
        if (e.hp > 0.0f) {
            audio.Play(VoiceKey(e.type, "hurt"), 0.92f, (e.type == EntityType::Pig ? 0.78f : 0.94f) + rng.Next() * 0.12f);
            e.soundCd = std::max(e.soundCd, 2.2f);
        }

        if (e.type == EntityType::Zombie) {
            e.angry = true;
            if (animBankPtr) e.anim.CrossFade("Hit_Chest", 0.06f, 1.3f, true);
        } else if (e.type == EntityType::Pig) {
            // Wild Boar fights back furiously when attacked!
            e.fleeing = false;
            e.angry = true;
            e.stateTimer = 14.0f;
            e.wanderYaw = std::atan2(-kbX, -kbZ);
            if (e.hp > 0.0f) outToast = "Babi Hutan marah dan menyerang balik!";
        } else {
            e.fleeing = true;
            e.stateTimer = 4.5f;
            e.wanderYaw = std::atan2(kbX, kbZ);
        }

        if (e.hp <= 0.0f) {
            return KillWithRagdoll(e, kbX, kbZ, world, audio, outToast, true);
        }
        return false;
    }

    int Step(float dt, PlayerState& ps, World& world, float dayLight, float rainK, bool busy, int difficulty, RimbaAudio& audio, float waveTime = 0.0f, bool storySafeDay = false, const std::string& heldId = "") {
        spawnTimer -= dt;
        if (spawnTimer <= 0.0f) {
            spawnTimer = 2.4f;
            SpawnAround(ps, world, dayLight, storySafeDay);
        }

        int playerHurtDmg = 0;
        float sneakFactor = ps.sneak ? 0.52f : 1.0f;

        for (int i = int(list.size()) - 1; i >= 0; --i) {
            auto& e = list[i];
            float pd = std::hypot(e.x - ps.x, e.z - ps.z);

            if (e.dead) {
                if (e.hitFlash > 0) e.hitFlash = std::max(0.0f, e.hitFlash - dt);
                StepRagdoll(e, world, waveTime, dt);
                if (e.deadTimer >= 4.2f) {
                    list.erase(list.begin() + i);
                }
                continue;
            }

            if (!e.mounted && e.boatIdx < 0 && !e.leashed && !e.hitched && pd > 74.0f) {
                list.erase(list.begin() + i);
                continue;
            }

            if (e.hitFlash > 0) e.hitFlash = std::max(0.0f, e.hitFlash - dt);
            if (e.chillT > 0) e.chillT = std::max(0.0f, e.chillT - dt);
            if (e.stunT > 0) e.stunT = std::max(0.0f, e.stunT - dt);
            if (e.burnT > 0) e.burnT = std::max(0.0f, e.burnT - dt);
            if (e.attackCd > 0) e.attackCd = std::max(0.0f, e.attackCd - dt);
            if (e.attackAnimT > 0) e.attackAnimT = std::max(0.0f, e.attackAnimT - dt);

            // Sync tethered animals hitched to cut trees
            if (e.hitched && !e.hitchObjKey.empty() && world.removed.count(e.hitchObjKey) > 0) {
                e.hitched = false;
                e.hitchObjKey.clear();
                e.ropeInit = false;
            }

            if (e.boatIdx >= 0) {
                if (e.boatIdx >= int(world.placed.size()) || !World::IsBoat(world.placed[e.boatIdx].id)) {
                    e.boatIdx = -1; e.onCargo = false; e.boatPitch = e.boatRoll = 0.0f;
                } else {
                    const PlacedObj& b = world.placed[e.boatIdx];
                    Vec3 wp = (e.onCargo && b.hasCargo)
                        ? World::CargoWorldPoint(b, e.boatLocal.x, 0.57f, e.boatLocal.y)
                        : World::BoatPointWorld(b, {e.boatLocal.x, 0.57f, e.boatLocal.y});
                    e.x = wp.x; e.y = wp.y; e.z = wp.z;
                    float baseRy = (e.onCargo && b.hasCargo && b.cargo.init) ? b.cargo.ry : b.ry;
                    e.ry = baseRy + std::sin(waveTime * 0.45f + float(e.id) * 1.7f) * 0.28f;
                    e.boatPitch = (e.onCargo && b.hasCargo && b.cargo.init) ? b.cargo.pitch : b.bs.pitch;
                    e.boatRoll  = (e.onCargo && b.hasCargo && b.cargo.init) ? b.cargo.roll  : b.bs.roll;
                    e.moving = false; e.speed = 0.0f;
                    e.walkPhase += dt * 1.5f;
                    e.grazeAmt = 0.15f + 0.15f * std::sin(waveTime + float(e.id));
                    e.soundCd -= dt;
                    if (e.soundCd <= 0.0f) {
                        e.soundCd = 9.0f + rng.Next() * 12.0f;
                        if (pd < 32.0f) audio.Play3D(VoiceKey(e.type, "idle"), pd, 32.0f, 0.78f, 0.08f);
                    }
                    continue;
                }
            }

            if (e.mounted) {
                e.x = ps.x;
                e.y = ps.y;
                e.z = ps.z;
                e.ry = ps.ry;
                e.speed = ps.mv * (ps.runNow ? 7.6f : 4.6f);
                e.moving = ps.mv > 0.12f;
                e.walkPhase += dt * (e.moving ? (4.0f + ps.mv * (ps.runNow ? 6.2f : 3.8f)) : 1.5f);
                e.grazeAmt = 0.0f;
                if (e.moving && e.type == EntityType::Horse) {
                    e.hoofAccum += e.speed * dt;
                    if (e.hoofAccum >= 1.95f) {
                        e.hoofAccum = 0.0f;
                        audio.Play("horse_hoof", ps.runNow ? 0.62f : 0.44f);
                    }
                }
                e.soundCd -= dt;
                if (e.soundCd <= 0.0f) {
                    e.soundCd = 11.0f + rng.Next() * 14.0f;
                    audio.Play("horse_idle", 0.55f, 0.95f + rng.Next() * 0.10f);
                }
                continue;
            }

            float targetSpd = 0.0f;
            bool wantMove = false;
            float dxP = ps.x - e.x, dzP = ps.z - e.z;

            if (e.type == EntityType::Zombie) {
                bool brightSun = (dayLight > 0.72f && rainK < 0.45f);
                if (storySafeDay) {
                    e.burning = true;
                    e.hp -= 28.0f * dt;
                    if (e.hp <= 0.0f) {
                        std::string dummy;
                        KillWithRagdoll(e, std::sin(e.ry), std::cos(e.ry), world, audio, dummy, false);
                        continue;
                    }
                } else {
                    e.burning = (brightSun && !world.IsInSunlightShade(e.x, e.z)) || (e.burnT > 0.0f);
                    if (e.burning) {
                        e.hp -= (e.burnT > 0.0f ? 2.5f : 5.8f) * dt;
                        if (e.hp <= 0.0f) {
                            std::string dummy;
                            audio.Play3D("zombie_die", pd, 30.0f, 0.88f);
                            KillWithRagdoll(e, std::sin(e.ry), std::cos(e.ry), world, audio, dummy, false);
                            continue;
                        }
                    }
                }
                float aggroR = 16.0f * sneakFactor;
                if (e.angry) aggroR = 22.0f;
                bool playerTarget = (pd < aggroR && ps.hp > 0 && !ps.sl && !ps.creative);
                float shX = 0.0f, shZ = 0.0f;
                bool seekShade = !storySafeDay && e.burning && e.burnT <= 0.0f && !(playerTarget && pd < 5.5f) && world.FindNearestShade(e.x, e.z, 26.0f, shX, shZ);
                bool hasHeldLight = (ps.boatIdx < 0 && !ps.diving && (heldId == "obor" || heldId == "lentera"));
                float heldBaseR = (heldId == "lentera") ? 8.8f : 7.5f;
                Vec3 zLight{}; float zLightR = 0.0f; bool zLightHeld = false;
                bool fearLight = FindBrightLightSource(world, e.x, e.z, {ps.x, ps.y, ps.z}, hasHeldLight, heldBaseR,
                                                       0.0f, 1.0f, zLight, zLightR, zLightHeld);
                if (e.stunT > 0.0f) {
                    wantMove = false;
                    targetSpd = 0.0f;
                } else if (seekShade) {
                    e.angry = false;
                    e.wanderYaw = std::atan2(shX - e.x, shZ - e.z);
                    wantMove = true;
                    targetSpd = 2.75f + difficulty * 0.20f;
                } else if (fearLight) {
                    e.angry = false;
                    e.wanderYaw = std::atan2(e.x - zLight.x, e.z - zLight.z);
                    wantMove = true;
                    targetSpd = 2.55f;
                } else if (playerTarget) {
                    e.angry = true;
                    e.wanderYaw = std::atan2(dxP, dzP);
                    if (pd > 1.35f) {
                        wantMove = true;
                        targetSpd = 2.00f + difficulty * 0.22f;
                    } else if (e.attackCd <= 0.0f && !busy && ps.boatIdx < 0) {
                        e.attackCd = 1.85f;
                        e.attackAnimT = 0.72f;
                        if (animBankPtr) e.anim.CrossFade("Zombie_Scratch", 0.08f, 1.8f, true);
                        audio.Play3D("zombie_attack", pd, 24.0f, 0.95f);
                        int dmg = 5 + difficulty * 2;
                        playerHurtDmg += dmg;
                    }
                } else {
                    e.angry = false;
                    if (brightSun && !e.burning) {
                        // Stay sheltered under tree/tent shade instead of wandering back out into sunlight.
                        wantMove = false;
                        targetSpd = 0.0f;
                    } else {
                        e.stateTimer -= dt;
                        if (e.stateTimer <= 0.0f) {
                            e.stateTimer = 2.0f + rng.Next() * 3.5f;
                            e.wanderYaw += (rng.Next() - 0.5f) * 2.4f;
                            e.moving = rng.Next() < 0.6f;
                        }
                        wantMove = e.moving;
                        targetSpd = wantMove ? 1.45f : 0.0f;
                    }
                }
                e.grazeAmt = 0.0f;
                if (e.chillT > 0.0f) targetSpd *= 0.50f;

                if (animBankPtr) {
                    std::string zClip = "Zombie_Idle_Loop";
                    float zSp = 1.0f;
                    if (e.attackAnimT > 0.0f) { zClip = "Zombie_Scratch"; zSp = 1.8f; }
                    else if (e.speed > 0.25f) { zClip = "Zombie_Walk_Fwd_Loop"; zSp = Clamp(e.speed * 0.68f, 0.75f, 1.65f); }
                    if (e.anim.cur != zClip && e.attackAnimT <= 0.0f) {
                        e.anim.CrossFade(zClip, 0.16f, zSp);
                    }
                    e.anim.speed = zSp;
                }
            } else if (e.leashed) {
                e.fleeing = false;
                // Spread multiple leashed animals into natural fan trailing behind player
                float herdAng = ps.ry + kPi + (float((e.id % 5) - 2) * 0.42f);
                float tX = ps.x + std::sin(herdAng) * 1.65f;
                float tZ = ps.z + std::cos(herdAng) * 1.65f;
                float fx = tX - e.x, fz = tZ - e.z;
                float ld = std::hypot(fx, fz);
                if (ld > 1.15f) {
                    wantMove = true;
                    e.wanderYaw = std::atan2(fx, fz);
                    targetSpd = Clamp(ld * 2.6f, 2.0f, 7.8f);
                } else {
                    wantMove = false;
                    targetSpd = 0.0f;
                }
                e.grazeAmt = 0.0f;
                if (e.chillT > 0.0f) targetSpd *= 0.50f;
            } else {
                e.burning = (e.burnT > 0.0f);
                if (e.burning) {
                    e.hp -= 2.5f * dt;
                    if (e.hp <= 0.0f) {
                        std::string dummy;
                        KillWithRagdoll(e, std::sin(e.ry), std::cos(e.ry), world, audio, dummy, true);
                        continue;
                    }
                }
                if (e.stunT > 0.0f) {
                    wantMove = false;
                    targetSpd = 0.0f;
                    e.grazeAmt = 0.0f;
                } else if (e.type == EntityType::Pig && e.angry) {
                    e.fleeing = false;
                    e.grazeAmt = 0.0f;
                    e.stateTimer -= dt;
                    if (e.stateTimer <= 0.0f || ps.hp <= 0 || ps.creative || ps.sl || ps.boatIdx >= 0 || pd > 26.0f) {
                        e.angry = false;
                        e.stateTimer = 2.0f;
                        wantMove = false;
                        targetSpd = 0.0f;
                    } else {
                        e.wanderYaw = std::atan2(dxP, dzP);
                        bool hitchHold = e.hitched && std::hypot(e.x - e.hitchPos.x, e.z - e.hitchPos.z) > 3.4f;
                        if (pd > 1.42f && !hitchHold) {
                            wantMove = true;
                            targetSpd = 4.75f + difficulty * 0.25f;
                        } else {
                            wantMove = false;
                            targetSpd = 0.0f;
                            if (pd <= 1.55f && e.attackCd <= 0.0f && !busy && ps.boatIdx < 0) {
                                e.attackCd = 1.40f;
                                e.attackAnimT = 0.65f;
                                e.stateTimer = std::max(e.stateTimer, 10.0f);
                                e.vx += std::sin(e.ry) * 2.2f;
                                e.vz += std::cos(e.ry) * 2.2f;
                                audio.Play("pig_hurt", 0.92f, 0.76f);
                                audio.Play("hit", 0.75f, 0.90f);
                                playerHurtDmg += 6 + difficulty * 2;
                            }
                        }
                    }
                } else if (e.fleeing) {
                    e.stateTimer -= dt;
                    wantMove = true;
                    targetSpd = (e.type == EntityType::Horse) ? 5.0f : (e.type == EntityType::Chicken ? 3.8f : (e.type == EntityType::Pig ? 4.4f : 4.2f));
                    if (e.stateTimer <= 0.0f) e.fleeing = false;
                } else if (e.type == EntityType::Chicken && !e.hitched && pd < 5.5f * sneakFactor && ps.mv > 0.3f) {
                    e.fleeing = true;
                    e.stateTimer = 2.2f;
                    e.wanderYaw = std::atan2(-dxP, -dzP);
                    wantMove = true;
                    targetSpd = 3.8f;
                } else {
                    e.stateTimer -= dt;
                    if (e.stateTimer <= 0.0f) {
                        e.stateTimer = 2.2f + rng.Next() * 4.0f;
                        if (rng.Next() < 0.55f) {
                            e.moving = true;
                            if (e.hitched && std::hypot(e.x - e.hitchPos.x, e.z - e.hitchPos.z) > 2.6f) {
                                e.wanderYaw = std::atan2(e.hitchPos.x - e.x, e.hitchPos.z - e.z);
                            } else {
                                e.wanderYaw += (rng.Next() - 0.5f) * 2.2f;
                            }
                        } else {
                            e.moving = false;
                        }
                    }
                    if (e.hitched && std::hypot(e.x - e.hitchPos.x, e.z - e.hitchPos.z) > 3.25f) {
                        e.moving = true;
                        e.wanderYaw = std::atan2(e.hitchPos.x - e.x, e.hitchPos.z - e.z);
                    }
                    wantMove = e.moving;
                    targetSpd = wantMove ? (e.type == EntityType::Horse ? 1.95f : (e.type == EntityType::Pig ? 1.50f : 1.35f)) : 0.0f;
                    e.grazeAmt = Lerp(e.grazeAmt, wantMove ? 0.0f : 1.0f, std::min(1.0f, dt * 4.0f));
                }
                if (e.chillT > 0.0f) targetSpd *= 0.50f;
            }

            if (wantMove && !e.leashed) {
                float aheadX = e.x + std::sin(e.wanderYaw) * 1.8f;
                float aheadZ = e.z + std::cos(e.wanderYaw) * 1.8f;
                if (world.H(aheadX, aheadZ) < 0.15f && world.BoatDeck(aheadX, aheadZ) < -1e8f) e.wanderYaw += kPi * 0.72f;
            }

            float turnDiff = WrapAngle(e.wanderYaw - e.ry);
            e.ry += turnDiff * std::min(1.0f, dt * (e.fleeing || e.angry || e.leashed ? 7.0f : 4.0f));
            float dv = (targetSpd * (wantMove ? 1.0f : 0.0f) - e.speed);
            e.speed += dv * std::min(1.0f, dt * 6.0f);

            float moveVx = std::sin(e.ry) * e.speed + e.vx;
            float moveVz = std::cos(e.ry) * e.speed + e.vz;
            e.vx *= std::exp(-dt * 8.0f);
            e.vz *= std::exp(-dt * 8.0f);

            float nx = e.x + moveVx * dt;
            float nz = e.z + moveVz * dt;
            float nh = world.H(nx, nz);
            bool onDeckMove = (world.BoatDeck(nx, nz) > -1e8f);
            bool canStepWater = e.leashed || onDeckMove || nh > -0.15f;
            if (canStepWater && world.CanOccupy(nx, nz, e.y)) {
                e.x = nx; e.z = nz;
            } else if (e.fleeing || e.angry || e.leashed) {
                e.wanderYaw += 0.9f * dt * 6.0f;
            } else {
                e.moving = false;
            }

            // Elastic rope pull bounds for leashed and hitched animals
            if (e.leashed) {
                float rdx = e.x - ps.x, rdz = e.z - ps.z;
                float rd = std::hypot(rdx, rdz);
                if (rd > 5.4f) {
                    float pullX = ps.x + rdx * (5.4f / rd);
                    float pullZ = ps.z + rdz * (5.4f / rd);
                    if (world.CanOccupy(pullX, pullZ, e.y)) { e.x = pullX; e.z = pullZ; }
                }
            } else if (e.hitched) {
                float rdx = e.x - e.hitchPos.x, rdz = e.z - e.hitchPos.z;
                float rd = std::hypot(rdx, rdz);
                if (rd > 3.85f) {
                    float pullX = e.hitchPos.x + rdx * (3.85f / rd);
                    float pullZ = e.hitchPos.z + rdz * (3.85f / rd);
                    if (world.CanOccupy(pullX, pullZ, e.y)) { e.x = pullX; e.z = pullZ; }
                }
            }

            float gnd = world.Ground(e.x, e.z, e.y);
            if (e.leashed || world.H(e.x, e.z) < -0.55f) {
                float waveY = WaterSystem::WaveHeightWorld(e.x, e.z, waveTime, world.seed);
                float swimFloor = waveY - 0.55f;
                if (world.BoatDeck(e.x, e.z) < -1e8f && gnd < swimFloor) gnd = swimFloor;
            }
            if (e.y > gnd + 0.02f || e.vy > 0.0f) {
                e.vy -= 18.0f * dt;
                e.y += e.vy * dt;
                if (e.y <= gnd) { e.y = gnd; e.vy = 0.0f; }
            } else {
                e.y = gnd;
            }

            e.walkPhase += dt * (e.speed > 0.25f ? (2.2f + e.speed * 2.1f) : 1.6f);

            // Real open-source ambient voice playback attenuated by distance + horse hoofsteps
            e.soundCd -= dt;
            if (e.soundCd <= 0.0f) {
                bool activeChasing = ((e.type == EntityType::Zombie || e.type == EntityType::Pig) && e.angry) || e.fleeing;
                e.soundCd = activeChasing ? (2.8f + rng.Next() * 4.0f) : (7.0f + rng.Next() * 11.5f);
                if (pd < 32.0f) {
                    const char* vkey = (e.type == EntityType::Pig && e.angry) ? VoiceKey(e.type, "hurt") : VoiceKey(e.type, "idle");
                    if (e.type == EntityType::Pig && e.angry) {
                        float att = 1.0f - Smooth(Clamp01(pd / 28.0f));
                        if (att > 0.05f) audio.Play(vkey, att * 0.90f, 0.78f + rng.Next() * 0.08f);
                    } else {
                        audio.Play3D(vkey, pd, 32.0f, e.type == EntityType::Zombie ? 0.90f : 0.80f, 0.08f);
                    }
                }
            }
            if (e.type == EntityType::Horse && e.speed > 1.2f && pd < 22.0f) {
                e.hoofAccum += e.speed * dt;
                if (e.hoofAccum >= 1.95f) {
                    e.hoofAccum = 0.0f;
                    audio.Play3D("horse_hoof", pd, 22.0f, 0.48f, 0.07f);
                }
            }
        }
        ResolveCollisions(ps, world);
        return playerHurtDmg;
    }

    template <typename DrawStdFn, typename DrawSkinnedFn>
    void RenderAll(const Frustum& frustum, float dt, float now, DrawStdFn&& drawStd, DrawSkinnedFn&& drawSkinned) {
        for (auto& e : list) {
            if (!frustum.SphereVisible({e.x, e.y + 1.0f, e.z}, 2.4f)) continue;
            RenderOne(e, dt, now, drawStd, drawSkinned, false);
        }
    }

    template <typename DrawStdFn, typename DrawSkinnedFn>
    void RenderShadows(const Vec3& center, float maxDist, float now, DrawStdFn&& drawStd, DrawSkinnedFn&& drawSkinned) const {
        float m2 = maxDist * maxDist;
        for (const auto& e : list) {
            if ((e.x - center.x)*(e.x - center.x) + (e.z - center.z)*(e.z - center.z) > m2) continue;
            RenderOne(const_cast<WorldEntity&>(e), 0.0f, now, drawStd, drawSkinned, true);
        }
    }

private:
    struct QuadDims { float hipY, fz, lx, headY, headZ, ty; };
    static QuadDims GetQuadDims(EntityType t) {
        switch (t) {
            case EntityType::Cow:   return {0.56f, 0.44f, 0.24f, 0.88f, 0.65f, 0.92f};
            case EntityType::Horse: return {0.76f, 0.56f, 0.22f, 1.24f, 0.74f, 1.06f};
            case EntityType::Pig:   return {0.52f, 0.28f, 0.20f, 0.59f, 0.45f, 0.68f};
            default:                return {0.45f, 0.34f, 0.18f, 0.72f, 0.48f, 0.62f}; // Sheep fallback
        }
    }

    template <typename DrawStdFn, typename DrawSkinnedFn>
    void RenderRagdoll(const WorldEntity& e, const EntityMeshSet& m, GLuint tex, const Vec4& tint,
                       DrawStdFn&& drawStd, DrawSkinnedFn&& drawSkinned) const {
        if (e.rdNodeCount <= 0) return;
        const Vec3* p = e.rdPos;

        if (m.hasCustom) {
            Mat4 bones[16];
            for (int b = 0; b < 16; ++b) bones[b] = Mat4::Identity();

            if (e.type == EntityType::Zombie && m.pivs.size() >= 13) {
                const Vec3* pv = m.pivs.data();
                Quat qHips = Quat::FromAxes(p[10] - p[7], {0,1,0}, Cross(p[10] - p[7], p[1] - p[0]));
                Quat qSpine = Quat::FromAxes(p[5] - p[3], {0,1,0}, Cross(p[5] - p[3], p[2] - p[1]));
                auto boneFrom = [&](int pi, const Vec3& targetDir, const Vec3& restDir, const Quat& parentQ) -> Mat4 {
                    Quat qb = Quat::FromTo(parentQ.Rotate(restDir), targetDir) * parentQ;
                    return Mat4::TRS(p[pi], qb, {1,1,1}) * Mat4::Translate(-pv[pi]);
                };
                bones[0]  = Mat4::TRS(p[0], qHips, {1,1,1}) * Mat4::Translate(-pv[0]);
                bones[1]  = Mat4::TRS(p[1], qSpine, {1,1,1}) * Mat4::Translate(-pv[1]);
                bones[2]  = boneFrom(2, p[13] - p[2], {0,1,0}, qSpine);
                bones[3]  = boneFrom(3, p[4] - p[3], (pv[4] - pv[3]), qSpine);
                bones[4]  = boneFrom(4, p[14] - p[4], {0,-1,0}, Quat::FromTo(qSpine.Rotate(pv[4] - pv[3]), p[4] - p[3]) * qSpine);
                bones[5]  = boneFrom(5, p[6] - p[5], (pv[6] - pv[5]), qSpine);
                bones[6]  = boneFrom(6, p[15] - p[6], {0,-1,0}, Quat::FromTo(qSpine.Rotate(pv[6] - pv[5]), p[6] - p[5]) * qSpine);
                bones[7]  = boneFrom(7, p[8] - p[7], (pv[8] - pv[7]), qHips);
                Quat qKL  = Quat::FromTo(qHips.Rotate(pv[8] - pv[7]), p[8] - p[7]) * qHips;
                bones[8]  = boneFrom(8, p[9] - p[8], (pv[9] - pv[8]), qKL);
                Quat qFL  = Quat::FromTo(qKL.Rotate(pv[9] - pv[8]), p[9] - p[8]) * qKL;
                bones[9]  = Mat4::TRS(p[9], qFL, {1,1,1}) * Mat4::Translate(-pv[9]);
                bones[10] = boneFrom(10, p[11] - p[10], (pv[11] - pv[10]), qHips);
                Quat qKR  = Quat::FromTo(qHips.Rotate(pv[11] - pv[10]), p[11] - p[10]) * qHips;
                bones[11] = boneFrom(11, p[12] - p[11], (pv[12] - pv[11]), qKR);
                Quat qFR  = Quat::FromTo(qKR.Rotate(pv[12] - pv[11]), p[12] - p[11]) * qKR;
                bones[12] = Mat4::TRS(p[12], qFR, {1,1,1}) * Mat4::Translate(-pv[12]);
            } else if ((e.type == EntityType::Cow || e.type == EntityType::Horse || e.type == EntityType::Pig) && m.pivs.size() >= 7) {
                const Vec3* pv = m.pivs.data();
                Vec3 coreC = (p[0] + p[1]) * 0.5f;
                Quat qBody = Quat::FromAxes(p[4] - p[3], p[2] - coreC, p[1] - p[0]);
                Mat4 bMat = Mat4::TRS(coreC - qBody.Rotate(e.rdTorsoRestOff), qBody, {1,1,1});
                bones[0] = bMat;
                Vec3 wP1 = bMat.TransformPoint(pv[1]);
                bones[1] = Mat4::TRS(wP1, Quat::FromTo(qBody.Rotate(e.rdRefDir[0]), p[6] - wP1) * qBody, {1,1,1}) * Mat4::Translate(-pv[1]);
                for (int leg = 0; leg < 4; ++leg) {
                    Vec3 ws = bMat.TransformPoint(pv[2 + leg]);
                    Quat ql = Quat::FromTo(qBody.Rotate(e.rdRefDir[1 + leg]), p[7 + leg] - ws) * qBody;
                    bones[2 + leg] = Mat4::TRS(ws, ql, {1,1,1}) * Mat4::Translate(-pv[2 + leg]);
                }
                Vec3 wTail = bMat.TransformPoint(pv[6]);
                bones[6] = Mat4::TRS(wTail, Quat::FromTo(qBody.Rotate(e.rdRefDir[5]), p[11] - wTail) * qBody, {1,1,1}) * Mat4::Translate(-pv[6]);
                if (m.pivs.size() >= 12) {
                    bones[7] = bones[0];
                    for (int leg = 0; leg < 4; ++leg) bones[8 + leg] = bones[2 + leg];
                }
            } else if (e.type == EntityType::Chicken && m.pivs.size() >= 6) {
                const Vec3* pv = m.pivs.data();
                Vec3 coreC = (p[0] + p[1]) * 0.5f;
                Quat qBody = Quat::FromAxes(p[4] - p[3], p[2] - coreC, p[1] - p[0]);
                Mat4 bMat = Mat4::TRS(coreC - qBody.Rotate(e.rdTorsoRestOff), qBody, {1,1,1});
                bones[0] = bMat;
                Vec3 wH = bMat.TransformPoint(pv[1]);
                bones[1] = Mat4::TRS(wH, Quat::FromTo(qBody.Rotate(e.rdRefDir[0]), p[5] - wH) * qBody, {1,1,1}) * Mat4::Translate(-pv[1]);
                Vec3 wWL = bMat.TransformPoint(pv[2]), wWR = bMat.TransformPoint(pv[3]);
                bones[2] = Mat4::TRS(wWL, Quat::FromTo(qBody.Rotate(e.rdRefDir[1]), p[6] - wWL) * qBody, {1,1,1}) * Mat4::Translate(-pv[2]);
                bones[3] = Mat4::TRS(wWR, Quat::FromTo(qBody.Rotate(e.rdRefDir[2]), p[7] - wWR) * qBody, {1,1,1}) * Mat4::Translate(-pv[3]);
                Vec3 wLL = bMat.TransformPoint(pv[4]), wLR = bMat.TransformPoint(pv[5]);
                bones[4] = Mat4::TRS(wLL, Quat::FromTo(qBody.Rotate(e.rdRefDir[3]), p[8] - wLL) * qBody, {1,1,1}) * Mat4::Translate(-pv[4]);
                bones[5] = Mat4::TRS(wLR, Quat::FromTo(qBody.Rotate(e.rdRefDir[4]), p[9] - wLR) * qBody, {1,1,1}) * Mat4::Translate(-pv[5]);
            }
            drawSkinned(m.skinnedMesh, Mat4::Identity(), bones, tex, tint, m.doubleSided);
            return;
        }

        // Procedural Sheep / fallback multi-limb ragdoll
        if (e.type == EntityType::Sheep || e.type == EntityType::Cow || e.type == EntityType::Horse || e.type == EntityType::Pig) {
            Vec3 coreC = (p[0] + p[1]) * 0.5f;
            Quat qBody = Quat::FromAxes(p[4] - p[3], {0,1,0}, p[1] - p[0]);
            Mat4 bMat = Mat4::TRS(coreC - qBody.Rotate(e.rdTorsoRestOff), qBody, {1,1,1});
            drawStd(m.body, bMat, 0, tint);
            QuadDims qd = GetQuadDims(e.type);
            Vec3 wH = bMat.TransformPoint({0, qd.headY, qd.headZ});
            drawStd(m.head, Mat4::TRS(wH, Quat::FromTo(qBody.Rotate({0,0,1}), p[6] - wH) * qBody, {1,1,1}), 0, tint);
            Vec3 sockets[4] = {{-qd.lx, qd.hipY, qd.fz}, {qd.lx, qd.hipY, qd.fz}, {-qd.lx, qd.hipY, -qd.fz}, {qd.lx, qd.hipY, -qd.fz}};
            const GPUMesh* legMs[4] = {&m.legL, &m.legR, &m.backLegL, &m.backLegR};
            for (int l = 0; l < 4; ++l) {
                Vec3 ws = bMat.TransformPoint(sockets[l]);
                Quat ql = Quat::FromTo(qBody.Rotate({0,-1,0}), p[7 + l] - ws) * qBody;
                drawStd(*legMs[l], Mat4::TRS(ws, ql, {1,1,1}), 0, tint);
            }
            if (m.tail.vao) {
                Vec3 wT = bMat.TransformPoint({0, qd.ty, -qd.fz - 0.16f});
                drawStd(m.tail, Mat4::TRS(wT, Quat::FromTo(qBody.Rotate({0,-0.4f,-1}), p[11] - wT) * qBody, {1,1,1}), 0, tint);
            }
        } else {
            Vec3 coreC = (p[0] + p[1]) * 0.5f;
            Quat qBody = Quat::FromAxes(p[3] - coreC, {0,1,0}, p[1] - p[0]);
            drawStd(m.body, Mat4::TRS(coreC - qBody.Rotate(e.rdTorsoRestOff), qBody, {1,1,1}), 0, tint);
        }
    }

    template <typename DrawStdFn, typename DrawSkinnedFn>
    void RenderOne(WorldEntity& e, float dt, float now, DrawStdFn&& drawStd, DrawSkinnedFn&& drawSkinned, bool shadowOnly) const {
        const EntityMeshSet& m = MeshFor(e);
        float ph = e.walkPhase;
        float stride = Clamp01(e.speed / 2.6f);
        Vec4 tint = {1.0f, 1.0f, 1.0f, 1.0f};
        if (!shadowOnly) {
            if (e.dead && e.deadTimer > 3.1f) {
                tint.w = Clamp01(1.0f - (e.deadTimer - 3.1f) / 1.1f);
            }
            if (e.hitFlash > 0.01f) tint = {1.45f, 0.55f, 0.55f, tint.w};
            else if (e.stunT > 0.01f) tint = {1.40f, 1.18f, 0.52f, tint.w};
            else if (e.chillT > 0.01f) tint = {0.62f, 0.92f, 1.45f, tint.w};
            else if (e.burning) {
                float pulse = 0.85f + 0.25f * std::sin(now * 16.0f + e.x);
                tint = {1.85f * pulse, 0.62f * pulse, 0.22f, tint.w};
            }
        }
        GLuint tex = shadowOnly ? 0 : m.customTex;
        if (e.dead) {
            RenderRagdoll(e, m, tex, tint, drawStd, drawSkinned);
            return;
        }
        float hop = (e.type == EntityType::Chicken && stride > 0.1f) ? std::abs(std::sin(ph * 2.0f)) * 0.06f : 0.0f;

        Mat4 root = Mat4::TRS({e.x, e.y + hop, e.z},
                              e.boatIdx >= 0 ? (Quat::EulerDeg(e.boatPitch * kRad2Deg, e.ry * kRad2Deg, e.boatRoll * kRad2Deg))
                                             : Quat::EulerDeg(0, e.ry * kRad2Deg, 0),
                              {1, 1, 1});

        // 1. Continuous GPU-Skinned Entities (Zombie + Cow + Horse + Chicken -> zero seams/holes!)
        if (m.hasCustom) {
            Mat4 bones[16];
            for (int b = 0; b < 16; ++b) bones[b] = Mat4::Identity();

            if (e.type == EntityType::Zombie && m.pivs.size() >= size_t(B_COUNT)) {
                AnimPose pose;
                if (animBankPtr && !animBankPtr->clips.empty()) {
                    pose = dt > 0.0f ? e.anim.Evaluate(*animBankPtr, dt) : e.anim.Evaluate(*animBankPtr, 0.0f);
                }
                const Vec3* pv = m.pivs.data();
                Vec3 hipDelta = (pose.hipsPos - Vec3{0, 0.95f, 0}) * (pv[B_HIPS].y / 0.95f);
                Mat4 lb[B_COUNT];
                lb[B_HIPS]   = Mat4::TRS(pv[B_HIPS] + hipDelta, pose.rot[B_HIPS], {1,1,1});
                lb[B_SPINE]  = lb[B_HIPS]   * Mat4::TRS(pv[B_SPINE]  - pv[B_HIPS],   pose.rot[B_SPINE], {1,1,1});
                lb[B_HEAD]   = lb[B_SPINE]  * Mat4::TRS(pv[B_HEAD]   - pv[B_SPINE],  pose.rot[B_HEAD],  {1,1,1});
                lb[B_ARM_L]  = lb[B_SPINE]  * Mat4::TRS(pv[B_ARM_L]  - pv[B_SPINE],  pose.rot[B_ARM_L], {1,1,1});
                lb[B_FORE_L] = lb[B_ARM_L]  * Mat4::TRS(pv[B_FORE_L] - pv[B_ARM_L],  pose.rot[B_FORE_L],{1,1,1});
                lb[B_ARM_R]  = lb[B_SPINE]  * Mat4::TRS(pv[B_ARM_R]  - pv[B_SPINE],  pose.rot[B_ARM_R], {1,1,1});
                lb[B_FORE_R] = lb[B_ARM_R]  * Mat4::TRS(pv[B_FORE_R] - pv[B_ARM_R],  pose.rot[B_FORE_R],{1,1,1});
                lb[B_LEG_L]  = lb[B_HIPS]   * Mat4::TRS(pv[B_LEG_L]  - pv[B_HIPS],   pose.rot[B_LEG_L], {1,1,1});
                lb[B_KNEE_L] = lb[B_LEG_L]  * Mat4::TRS(pv[B_KNEE_L] - pv[B_LEG_L],  pose.rot[B_KNEE_L],{1,1,1});
                lb[B_FOOT_L] = lb[B_KNEE_L] * Mat4::TRS(pv[B_FOOT_L] - pv[B_KNEE_L], pose.rot[B_FOOT_L],{1,1,1});
                lb[B_LEG_R]  = lb[B_HIPS]   * Mat4::TRS(pv[B_LEG_R]  - pv[B_HIPS],   pose.rot[B_LEG_R], {1,1,1});
                lb[B_KNEE_R] = lb[B_LEG_R]  * Mat4::TRS(pv[B_KNEE_R] - pv[B_LEG_R],  pose.rot[B_KNEE_R],{1,1,1});
                lb[B_FOOT_R] = lb[B_KNEE_R] * Mat4::TRS(pv[B_FOOT_R] - pv[B_KNEE_R], pose.rot[B_FOOT_R],{1,1,1});
                for (int b = 0; b < B_COUNT; ++b) bones[b] = lb[b] * Mat4::Translate(-pv[b]);
            } else if (e.type == EntityType::Pig && m.pivs.size() >= 12) {
                const Vec3* pv = m.pivs.data();
                float spdNorm = Clamp01(e.speed / (e.angry ? 4.4f : 1.9f));
                float swingAmp = (e.angry ? 38.0f : 28.0f) * spdNorm;
                float swingFL = swingAmp * std::sin(ph);
                float swingFR = -swingFL;
                // Diagonal gait + gallop asymmetry when charging
                float swingBL = e.angry ? (swingAmp * std::sin(ph + 0.65f)) : swingFR;
                float swingBR = e.angry ? (swingAmp * std::sin(ph + 0.95f)) : swingFL;
                float liftFL = std::max(0.0f, std::cos(ph)) * spdNorm;
                float liftFR = std::max(0.0f, -std::cos(ph)) * spdNorm;
                float liftBL = std::max(0.0f, e.angry ? -std::cos(ph + 0.65f) : -std::cos(ph)) * spdNorm;
                float liftBR = std::max(0.0f, e.angry ? -std::cos(ph + 0.95f) : std::cos(ph)) * spdNorm;

                float hipsPitch = (e.angry ? std::sin(ph) * 6.5f : std::sin(ph) * 2.0f) * spdNorm;
                float chestPitch = (e.angry ? 5.5f : 0.0f) + std::cos(ph) * (e.angry ? 4.5f : 1.5f) * spdNorm;
                float headPitch = e.angry ? (8.0f + std::sin(now * 6.0f + e.id) * 3.0f)
                                          : (e.grazeAmt * (26.0f + 9.0f * std::sin(now * 3.4f + e.id)));
                float headYaw = e.angry ? (std::sin(now * 3.2f + e.id) * 5.0f)
                                        : (std::sin(now * 0.9f + e.id) * 6.0f);
                float bodyBob = std::abs(std::sin(ph)) * (e.angry ? 0.048f : 0.022f) * spdNorm;
                float crouchY = 0.0f, lungeZ = 0.0f;

                if (e.attackAnimT > 0.0f) {
                    // Tusk Gore Strike synced to ACattack windup -> upward tusk slash -> recovery!
                    float u = Clamp01(1.0f - e.attackAnimT / 0.65f);
                    if (u < 0.28f) {
                        float k = u / 0.28f;
                        crouchY = -0.06f * k; lungeZ = -0.07f * k;
                        chestPitch += 20.0f * k; headPitch += 26.0f * k; headYaw -= 16.0f * k;
                    } else if (u < 0.62f) {
                        float k = (u - 0.28f) / 0.34f;
                        crouchY = Lerp(-0.06f, 0.02f, k); lungeZ = Lerp(-0.07f, 0.16f, k);
                        hipsPitch -= 8.0f * k;
                        chestPitch += Lerp(20.0f, -18.0f, k);
                        headPitch += Lerp(26.0f, -34.0f, k);
                        headYaw += Lerp(-16.0f, 24.0f, k);
                    } else {
                        float k = 1.0f - (u - 0.62f) / 0.38f;
                        lungeZ = 0.16f * k;
                        hipsPitch -= 8.0f * k;
                        chestPitch -= 18.0f * k; headPitch -= 34.0f * k; headYaw += 24.0f * k;
                    }
                }

                float tailPitch = e.angry ? (-26.0f + std::sin(now * 9.0f) * 8.0f) : (6.0f + 12.0f * spdNorm);
                float tailYaw = std::sin(now * (e.angry ? 10.0f : 5.5f) + e.id) * (14.0f + 20.0f * spdNorm);

                Mat4 lb[12];
                lb[0]  = Mat4::TRS(pv[0] + Vec3{0.0f, bodyBob + crouchY, lungeZ}, Quat::EulerDeg(hipsPitch, 0, 0), {1,1,1});
                lb[7]  = lb[0]  * Mat4::TRS(pv[7] - pv[0],  Quat::EulerDeg(chestPitch, 0, 0), {1,1,1});
                lb[1]  = lb[7]  * Mat4::TRS(pv[1] - pv[7],  Quat::EulerDeg(headPitch, headYaw, 0), {1,1,1});
                lb[6]  = lb[0]  * Mat4::TRS(pv[6] - pv[0],  Quat::EulerDeg(tailPitch, tailYaw, 0), {1,1,1});
                lb[2]  = lb[7]  * Mat4::TRS(pv[2] - pv[7],  Quat::EulerDeg(swingFL, 0, 0), {1,1,1});
                lb[8]  = lb[2]  * Mat4::TRS(pv[8] - pv[2],  Quat::EulerDeg(42.0f * liftFL, 0, 0), {1,1,1});
                lb[3]  = lb[7]  * Mat4::TRS(pv[3] - pv[7],  Quat::EulerDeg(swingFR, 0, 0), {1,1,1});
                lb[9]  = lb[3]  * Mat4::TRS(pv[9] - pv[3],  Quat::EulerDeg(42.0f * liftFR, 0, 0), {1,1,1});
                lb[4]  = lb[0]  * Mat4::TRS(pv[4] - pv[0],  Quat::EulerDeg(swingBL, 0, 0), {1,1,1});
                lb[10] = lb[4]  * Mat4::TRS(pv[10] - pv[4], Quat::EulerDeg(-28.0f * liftBL, 0, 0), {1,1,1});
                lb[5]  = lb[0]  * Mat4::TRS(pv[5] - pv[0],  Quat::EulerDeg(swingBR, 0, 0), {1,1,1});
                lb[11] = lb[5]  * Mat4::TRS(pv[11] - pv[5], Quat::EulerDeg(-28.0f * liftBR, 0, 0), {1,1,1});
                for (int b = 0; b < 12; ++b) bones[b] = lb[b] * Mat4::Translate(-pv[b]);
            } else if ((e.type == EntityType::Cow || e.type == EntityType::Horse || e.type == EntityType::Pig) && m.pivs.size() >= 7) {
                float legAng = (e.type == EntityType::Horse ? 34.0f : (e.type == EntityType::Pig ? 30.0f : 26.0f)) * stride * std::sin(ph);
                float legOpp = -legAng;
                float grazePitch = e.grazeAmt * (26.0f + 8.0f * std::sin(now * 3.2f + e.id));
                float gallPitch = (e.type == EntityType::Horse) ? std::cos(ph) * 6.0f * stride : 0.0f;
                float bodyBob = std::abs(std::sin(ph)) * 0.025f * stride;
                Mat4 bMat = Mat4::Translate({0, bodyBob, 0});
                auto setBone = [&](int idx, const Quat& rot) {
                    const Vec3& pv = m.pivs[idx];
                    bones[idx] = bMat * Mat4::TRS(pv, rot, {1,1,1}) * Mat4::Translate(-pv);
                };
                bones[0] = bMat;
                setBone(1, Quat::EulerDeg(grazePitch + gallPitch, std::sin(now * 0.9f + e.id) * 5.0f, 0));
                setBone(2, Quat::EulerDeg(legAng, 0, 0));
                setBone(3, Quat::EulerDeg(legOpp, 0, 0));
                setBone(4, Quat::EulerDeg(legOpp * 0.95f, 0, 0));
                setBone(5, Quat::EulerDeg(legAng * 0.95f, 0, 0));
                float tailPitch = (e.type == EntityType::Pig) ? (4.0f + stride * 12.0f) : (12.0f + stride * 20.0f);
                float tailYaw = std::sin(now * (e.type == EntityType::Pig ? 6.5f : 3.0f) + e.id)
                              * (e.type == EntityType::Pig ? (14.0f + 22.0f * stride) : (8.0f + 16.0f * stride));
                setBone(6, Quat::EulerDeg(tailPitch, tailYaw, 0));
            } else if (e.type == EntityType::Chicken && m.pivs.size() >= 6) {
                float legAng = 32.0f * stride * std::sin(ph);
                float flap = e.fleeing ? std::abs(std::sin(now * 22.0f)) * 50.0f : 4.0f;
                float peck = e.grazeAmt * (22.0f + 14.0f * std::max(0.0f, std::sin(now * 5.5f + e.id)));
                auto setBone = [&](int idx, const Quat& rot) {
                    const Vec3& pv = m.pivs[idx];
                    bones[idx] = Mat4::TRS(pv, rot, {1,1,1}) * Mat4::Translate(-pv);
                };
                bones[0] = Mat4::Identity();
                setBone(1, Quat::EulerDeg(peck, 0, 0));
                setBone(2, Quat::EulerDeg(0, 0, -flap));
                setBone(3, Quat::EulerDeg(0, 0,  flap));
                setBone(4, Quat::EulerDeg(legAng, 0, 0));
                setBone(5, Quat::EulerDeg(-legAng, 0, 0));
            }

            drawSkinned(m.skinnedMesh, root, bones, tex, tint, m.doubleSided);
            return;
        }

        // 2. Procedural Sheep (and fallback if CustomModels.bin absent)
        drawStd(m.body, root, 0, tint);
        if (e.type == EntityType::Zombie) {
            float lSw = std::sin(ph) * 32.0f * stride;
            float rSw = -std::sin(ph) * 32.0f * stride;
            float armBob = std::sin(now * 2.4f + e.id) * 6.0f;
            float headNod = std::sin(now * 1.9f + e.id) * 5.0f + (e.angry ? -8.0f : 6.0f);
            drawStd(m.head, root * Mat4::TRS({0, 1.50f, 0.02f}, Quat::EulerDeg(headNod, std::sin(ph * 0.5f) * 6.0f, 0), {1,1,1}), 0, tint);
            drawStd(m.armL, root * Mat4::TRS({-0.27f, 1.38f, 0.03f}, Quat::EulerDeg(-82.0f + armBob, 0, 4.0f), {1,1,1}), 0, tint);
            drawStd(m.armR, root * Mat4::TRS({ 0.27f, 1.38f, 0.03f}, Quat::EulerDeg(-82.0f - armBob, 0, -4.0f), {1,1,1}), 0, tint);
            drawStd(m.legL, root * Mat4::TRS({-0.11f, 0.78f, 0}, Quat::EulerDeg(lSw, 0, 0), {1,1,1}), 0, tint);
            drawStd(m.legR, root * Mat4::TRS({ 0.11f, 0.78f, 0}, Quat::EulerDeg(rSw, 0, 0), {1,1,1}), 0, tint);
        } else if (e.type == EntityType::Sheep || e.type == EntityType::Cow || e.type == EntityType::Horse || e.type == EntityType::Pig) {
            float legAng = (e.type == EntityType::Horse ? 36.0f : 28.0f) * stride * std::sin(ph);
            float legOpp = -legAng;
            QuadDims qd = GetQuadDims(e.type);
            float grazePitch = e.grazeAmt * (28.0f + 10.0f * std::sin(now * 3.4f + e.id));
            float gallopPitch = (e.type == EntityType::Horse) ? std::cos(ph) * 6.0f * stride : 0.0f;

            drawStd(m.head,     root * Mat4::TRS({0, qd.headY, qd.headZ}, Quat::EulerDeg(grazePitch + gallopPitch, std::sin(now * 0.9f + e.id) * 5.0f, 0), {1,1,1}), 0, tint);
            drawStd(m.legL,     root * Mat4::TRS({-qd.lx, qd.hipY,  qd.fz}, Quat::EulerDeg(legAng, 0, 0), {1,1,1}), 0, tint);
            drawStd(m.legR,     root * Mat4::TRS({ qd.lx, qd.hipY,  qd.fz}, Quat::EulerDeg(legOpp, 0, 0), {1,1,1}), 0, tint);
            drawStd(m.backLegL, root * Mat4::TRS({-qd.lx, qd.hipY, -qd.fz}, Quat::EulerDeg(legOpp * 0.95f, 0, 0), {1,1,1}), 0, tint);
            drawStd(m.backLegR, root * Mat4::TRS({ qd.lx, qd.hipY, -qd.fz}, Quat::EulerDeg(legAng * 0.95f, 0, 0), {1,1,1}), 0, tint);
            if (m.tail.vao) {
                float tw = std::sin(now * 3.0f + e.id) * (10.0f + 18.0f * stride);
                drawStd(m.tail, root * Mat4::TRS({0, qd.ty, -qd.fz - 0.16f}, Quat::EulerDeg(18.0f + stride * 25.0f, tw, 0), {1,1,1}), 0, tint);
            }
        } else {
            float legAng = 34.0f * stride * std::sin(ph);
            float flap = e.fleeing ? std::abs(std::sin(now * 22.0f)) * 55.0f : 6.0f;
            float peck = e.grazeAmt * (25.0f + 16.0f * std::max(0.0f, std::sin(now * 5.5f + e.id)));
            drawStd(m.head, root * Mat4::TRS({0, 0.50f, 0.16f}, Quat::EulerDeg(peck, 0, 0), {1,1,1}), 0, tint);
            drawStd(m.armL, root * Mat4::TRS({-0.16f, 0.36f, 0.02f}, Quat::EulerDeg(0, 0, -flap), {1,1,1}), 0, tint);
            drawStd(m.armR, root * Mat4::TRS({ 0.16f, 0.36f, 0.02f}, Quat::EulerDeg(0, 0,  flap), {1,1,1}), 0, tint);
            drawStd(m.legL, root * Mat4::TRS({-0.07f, 0.22f, 0}, Quat::EulerDeg(legAng, 0, 0), {1,1,1}), 0, tint);
            drawStd(m.legR, root * Mat4::TRS({ 0.07f, 0.22f, 0}, Quat::EulerDeg(-legAng, 0, 0), {1,1,1}), 0, tint);
        }
    }

    void BuildZombieMesh() {
        auto& s = meshes[int(EntityType::Zombie)];
        Vec4 skin = HexColor(0x5b8248), shirt = HexColor(0x285450), pants = HexColor(0x2a293a), shoe = HexColor(0x1e1c1a), dark = HexColor(0x141212);
        MeshBuilder mb;
        mb.AddBox(Mat4::TRS({0, 0.86f, 0}, Quat::Identity(), {0.38f, 0.18f, 0.24f}), pants);
        mb.AddBox(Mat4::TRS({0, 1.18f, 0}, Quat::Identity(), {0.42f, 0.56f, 0.26f}), shirt);
        mb.Upload(s.body);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, 0.14f, 0}, Quat::Identity(), {0.26f, 0.28f, 0.26f}), skin);
        mb.AddBox(Mat4::TRS({-0.06f, 0.16f, 0.132f}, Quat::Identity(), {0.045f, 0.032f, 0.015f}), dark);
        mb.AddBox(Mat4::TRS({ 0.06f, 0.16f, 0.132f}, Quat::Identity(), {0.045f, 0.032f, 0.015f}), dark);
        mb.AddBox(Mat4::TRS({0, 0.06f, 0.132f}, Quat::Identity(), {0.10f, 0.025f, 0.015f}), HexColor(0x2c3e26));
        mb.Upload(s.head);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, -0.10f, 0}, Quat::Identity(), {0.13f, 0.24f, 0.13f}), shirt);
        mb.AddBox(Mat4::TRS({0, -0.36f, 0}, Quat::Identity(), {0.11f, 0.34f, 0.11f}), skin);
        mb.Upload(s.armL); mb.Upload(s.armR);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, -0.32f, 0}, Quat::Identity(), {0.16f, 0.66f, 0.17f}), pants);
        mb.AddBox(Mat4::TRS({0, -0.71f, 0.03f}, Quat::Identity(), {0.17f, 0.12f, 0.24f}), shoe);
        mb.Upload(s.legL); mb.Upload(s.legR);
    }

    void BuildSheepMesh() {
        auto& s = meshes[int(EntityType::Sheep)];
        Vec4 wool = HexColor(0xf4f1ea), woolS = HexColor(0xe2ddd2), face = HexColor(0x2f2926), nose = HexColor(0xd49a96), eye = HexColor(0x111111);
        MeshBuilder mb;
        mb.AddBlob({0, 0.62f, 0}, {0.36f, 0.32f, 0.52f}, 0.08f, 11, wool, 5, 8);
        mb.AddBlob({0, 0.72f, 0.18f}, {0.26f, 0.24f, 0.26f}, 0.08f, 12, woolS, 4, 6);
        mb.Upload(s.body);
        mb.Clear();
        mb.AddBlob({0, 0, 0.04f}, {0.17f, 0.18f, 0.22f}, 0.03f, 13, face, 4, 6);
        mb.AddBlob({0, 0.13f, -0.02f}, {0.18f, 0.11f, 0.18f}, 0.07f, 14, wool, 4, 6);
        mb.AddBox(Mat4::TRS({-0.19f, 0.04f, -0.02f}, Quat::EulerDeg(0, 0, 28), {0.11f, 0.06f, 0.08f}), face);
        mb.AddBox(Mat4::TRS({ 0.19f, 0.04f, -0.02f}, Quat::EulerDeg(0, 0, -28), {0.11f, 0.06f, 0.08f}), face);
        mb.AddBox(Mat4::TRS({-0.08f, 0.03f, 0.21f}, Quat::Identity(), {0.035f, 0.035f, 0.02f}), eye);
        mb.AddBox(Mat4::TRS({ 0.08f, 0.03f, 0.21f}, Quat::Identity(), {0.035f, 0.035f, 0.02f}), eye);
        mb.AddBox(Mat4::TRS({0, -0.04f, 0.24f}, Quat::Identity(), {0.09f, 0.05f, 0.04f}), nose);
        mb.Upload(s.head);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, -0.21f, 0}, Quat::Identity(), {0.11f, 0.44f, 0.11f}), face);
        mb.Upload(s.legL); mb.Upload(s.legR); mb.Upload(s.backLegL); mb.Upload(s.backLegR);
        mb.Clear();
        mb.AddBlob({0, 0, 0}, {0.09f, 0.09f, 0.11f}, 0.05f, 15, wool, 3, 5);
        mb.Upload(s.tail);
    }

    void BuildCowMesh() {
        auto& s = meshes[int(EntityType::Cow)];
        Vec4 hide = HexColor(0xf2efe8), spot = HexColor(0x5c3620), snout = HexColor(0xdba29a), horn = HexColor(0xe6dec6), hoof = HexColor(0x231d19);
        MeshBuilder mb;
        mb.AddBox(Mat4::TRS({0, 0.84f, 0}, Quat::Identity(), {0.62f, 0.56f, 1.18f}), hide);
        mb.AddBox(Mat4::TRS({-0.12f, 0.94f, 0.15f}, Quat::Identity(), {0.42f, 0.36f, 0.46f}), spot);
        mb.AddBox(Mat4::TRS({ 0.14f, 0.80f, -0.25f}, Quat::Identity(), {0.38f, 0.36f, 0.42f}), spot);
        mb.Upload(s.body);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, 0, 0.05f}, Quat::Identity(), {0.34f, 0.34f, 0.38f}), hide);
        mb.AddBox(Mat4::TRS({0, -0.05f, 0.24f}, Quat::Identity(), {0.26f, 0.16f, 0.12f}), snout);
        mb.AddBox(Mat4::TRS({-0.16f, 0.20f, 0.02f}, Quat::EulerDeg(0, 0, 22), {0.06f, 0.14f, 0.06f}), horn);
        mb.AddBox(Mat4::TRS({ 0.16f, 0.20f, 0.02f}, Quat::EulerDeg(0, 0, -22), {0.06f, 0.14f, 0.06f}), horn);
        mb.Upload(s.head);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, -0.24f, 0}, Quat::Identity(), {0.15f, 0.48f, 0.15f}), hide);
        mb.AddBox(Mat4::TRS({0, -0.50f, 0}, Quat::Identity(), {0.16f, 0.10f, 0.16f}), hoof);
        mb.Upload(s.legL); mb.Upload(s.legR); mb.Upload(s.backLegL); mb.Upload(s.backLegR);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, -0.24f, -0.02f}, Quat::Identity(), {0.06f, 0.50f, 0.06f}), spot);
        mb.Upload(s.tail);
    }

    void BuildHorseMesh() {
        auto& s = meshes[int(EntityType::Horse)];
        Vec4 coat = HexColor(0x884c24), coatD = HexColor(0x6d3a1a), mane = HexColor(0x281810), hoof = HexColor(0x1c1816);
        MeshBuilder mb;
        mb.AddBox(Mat4::TRS({0, 1.00f, 0}, Quat::Identity(), {0.54f, 0.54f, 1.40f}), coat);
        mb.AddBox(Mat4::TRS({0, 1.32f, 0.54f}, Quat::EulerDeg(-32, 0, 0), {0.26f, 0.58f, 0.34f}), coatD);
        mb.Upload(s.body);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, 0.08f, 0.06f}, Quat::EulerDeg(28, 0, 0), {0.24f, 0.26f, 0.48f}), coat);
        mb.Upload(s.head);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, -0.34f, 0}, Quat::Identity(), {0.13f, 0.68f, 0.14f}), coatD);
        mb.AddBox(Mat4::TRS({0, -0.71f, 0}, Quat::Identity(), {0.15f, 0.12f, 0.16f}), hoof);
        mb.Upload(s.legL); mb.Upload(s.legR); mb.Upload(s.backLegL); mb.Upload(s.backLegR);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, -0.28f, -0.04f}, Quat::EulerDeg(-14, 0, 0), {0.10f, 0.64f, 0.12f}), mane);
        mb.Upload(s.tail);
    }

    void BuildChickenMesh() {
        auto& s = meshes[int(EntityType::Chicken)];
        Vec4 feather = HexColor(0xfaf8f2), beak = HexColor(0xebaa24), comb = HexColor(0xdc322f), leg = HexColor(0xe08a24);
        MeshBuilder mb;
        mb.AddBox(Mat4::TRS({0, 0.34f, 0}, Quat::Identity(), {0.28f, 0.26f, 0.36f}), feather);
        mb.Upload(s.body);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, 0.06f, 0.02f}, Quat::Identity(), {0.18f, 0.22f, 0.18f}), feather);
        mb.AddBox(Mat4::TRS({0, 0.06f, 0.14f}, Quat::Identity(), {0.10f, 0.06f, 0.12f}), beak);
        mb.AddBox(Mat4::TRS({0, 0.19f, 0.03f}, Quat::Identity(), {0.05f, 0.08f, 0.12f}), comb);
        mb.Upload(s.head);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, -0.04f, 0}, Quat::Identity(), {0.04f, 0.18f, 0.26f}), HexColor(0xece9e0));
        mb.Upload(s.armL); mb.Upload(s.armR);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, -0.10f, 0}, Quat::Identity(), {0.04f, 0.20f, 0.04f}), leg);
        mb.Upload(s.legL); mb.Upload(s.legR);
    }

    void BuildPigMesh() {
        auto& s = meshes[int(EntityType::Pig)];
        Vec4 fur = HexColor(0x4a3121), dark = HexColor(0x281b12), snout = HexColor(0x3a261c), tusk = HexColor(0xede6cf), eye = HexColor(0x141210), hoof = HexColor(0x1c1410);
        MeshBuilder mb;
        mb.AddBox(Mat4::TRS({0, 0.50f, -0.02f}, Quat::Identity(), {0.52f, 0.46f, 0.90f}), fur);
        mb.AddBox(Mat4::TRS({0, 0.75f, 0.08f}, Quat::EulerDeg(-6, 0, 0), {0.14f, 0.10f, 0.74f}), dark); // Bristled dorsal crest
        mb.Upload(s.body);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, 0.04f, 0.08f}, Quat::Identity(), {0.36f, 0.34f, 0.38f}), fur);
        mb.AddBox(Mat4::TRS({0, -0.03f, 0.28f}, Quat::Identity(), {0.19f, 0.14f, 0.12f}), snout);
        mb.AddBox(Mat4::TRS({-0.045f, -0.02f, 0.345f}, Quat::Identity(), {0.03f, 0.045f, 0.02f}), dark);
        mb.AddBox(Mat4::TRS({ 0.045f, -0.02f, 0.345f}, Quat::Identity(), {0.03f, 0.045f, 0.02f}), dark);
        mb.AddBox(Mat4::TRS({-0.11f, -0.02f, 0.29f}, Quat::EulerDeg(-25, 0, -18), {0.035f, 0.13f, 0.035f}), tusk);
        mb.AddBox(Mat4::TRS({ 0.11f, -0.02f, 0.29f}, Quat::EulerDeg(-25, 0,  18), {0.035f, 0.13f, 0.035f}), tusk);
        mb.AddBox(Mat4::TRS({-0.14f, 0.22f, 0.02f}, Quat::EulerDeg(10, 0, 18), {0.09f, 0.12f, 0.04f}), dark);
        mb.AddBox(Mat4::TRS({ 0.14f, 0.22f, 0.02f}, Quat::EulerDeg(10, 0, -18), {0.09f, 0.12f, 0.04f}), dark);
        mb.AddBox(Mat4::TRS({-0.11f, 0.08f, 0.23f}, Quat::Identity(), {0.04f, 0.04f, 0.02f}), eye);
        mb.AddBox(Mat4::TRS({ 0.11f, 0.08f, 0.23f}, Quat::Identity(), {0.04f, 0.04f, 0.02f}), eye);
        mb.Upload(s.head);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, -0.14f, 0}, Quat::Identity(), {0.13f, 0.28f, 0.13f}), fur);
        mb.AddBox(Mat4::TRS({0, -0.30f, 0}, Quat::Identity(), {0.13f, 0.07f, 0.13f}), hoof);
        mb.Upload(s.legL); mb.Upload(s.legR); mb.Upload(s.backLegL); mb.Upload(s.backLegR);
        mb.Clear();
        mb.AddBox(Mat4::TRS({0, 0.03f, -0.04f}, Quat::EulerDeg(-22, 0, 0), {0.045f, 0.14f, 0.045f}), dark);
        mb.Upload(s.tail);
    }
};

} // namespace rimba
