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

enum class EntityType { Zombie = 0, Sheep, Cow, Horse, Chicken };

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

struct WorldEntity {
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
    Vec2 boatLocal{};
    float boatPitch = 0.0f, boatRoll = 0.0f;
    float speed = 0;
    float soundCd = 4.0f;
    float hoofAccum = 0.0f;

    // Independent UAL2 animation player for custom rigged Zombies
    AnimPlayer anim;
};

class EntityManager {
public:
    EntityMeshSet meshes[5]{};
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
            if (mname == "zombie") etIdx = int(EntityType::Zombie);
            else if (mname == "cow") etIdx = int(EntityType::Cow);
            else if (mname == "chicken") etIdx = int(EntityType::Chicken);
            else if (mname == "horse") etIdx = int(EntityType::Horse);

            if (etIdx >= 0 && ni > 0) {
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
        for (int i = 0; i < 5; ++i) meshes[i].Destroy();
        for (GLuint t : customTexPool) if (t) glDeleteTextures(1, &t);
        customTexPool.clear();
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

    WorldEntity* FindNearestTiedOrTame(const Vec3& pos, float maxDist, bool onlyTied) {
        WorldEntity* best = nullptr;
        float bestD2 = maxDist * maxDist;
        for (auto& e : list) {
            if (e.type == EntityType::Zombie || e.mounted || e.boatIdx >= 0) continue;
            if (onlyTied && !e.leashed && !e.hitched) continue;
            float dx = e.x - pos.x, dz = e.z - pos.z;
            float d2 = dx * dx + dz * dz;
            if (d2 < bestD2) { bestD2 = d2; best = &e; }
        }
        return best;
    }

    int CountOnBoat(int bi) const {
        int c = 0;
        for (const auto& e : list) if (e.boatIdx == bi) ++c;
        return c;
    }

    Vec3 NeckPos(const WorldEntity& e) const {
        float sy = std::sin(e.ry), cy = std::cos(e.ry);
        switch (e.type) {
            case EntityType::Horse:   return {e.x + sy * 0.56f, e.y + 1.24f, e.z + cy * 0.56f};
            case EntityType::Cow:     return {e.x + sy * 0.52f, e.y + 0.96f, e.z + cy * 0.52f};
            case EntityType::Sheep:   return {e.x + sy * 0.36f, e.y + 0.72f, e.z + cy * 0.36f};
            case EntityType::Chicken: return {e.x + sy * 0.16f, e.y + 0.42f, e.z + cy * 0.16f};
            default:                  return {e.x, e.y + 1.0f, e.z};
        }
    }

    bool BoardOnBoat(WorldEntity& e, int bi, const PlacedObj& boat, RimbaAudio& audio, std::string& outToast) {
        if (e.type == EntityType::Zombie) return false;
        int cap = boat.hasCargo ? 4 : 1;
        bool used[4]{};
        for (const auto& other : list) {
            if (other.boatIdx != bi) continue;
            if (!boat.hasCargo) { used[0] = true; break; }
            static const float kC[4][2] = {{-0.58f, -5.45f}, {0.58f, -5.45f}, {-0.58f, -6.90f}, {0.58f, -6.90f}};
            int bestS = 0; float bd = 1e9f;
            for (int k = 0; k < 4; ++k) {
                float dd = std::hypot(other.boatLocal.x - kC[k][0], other.boatLocal.y - kC[k][1]);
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
        static const float kCargoSlots[4][2] = {{-0.58f, -5.45f}, {0.58f, -5.45f}, {-0.58f, -6.90f}, {0.58f, -6.90f}};
        Vec2 loc = boat.hasCargo ? Vec2{kCargoSlots[pick][0], kCargoSlots[pick][1]} : Vec2{0.0f, -2.55f};
        e.boatIdx = bi;
        e.boatLocal = loc;
        e.leashed = false;
        e.hitched = false;
        e.mounted = false;
        e.fleeing = false;
        e.speed = 0.0f; e.vx = e.vz = e.vy = 0.0f;
        Mat4 BM = Mat4::TRS({boat.x, boat.y, boat.z}, Quat::EulerDeg(boat.bs.pitch * kRad2Deg, boat.ry * kRad2Deg, boat.bs.roll * kRad2Deg), {1,1,1});
        Vec3 wp = BM.TransformPoint({loc.x, 0.57f, loc.y});
        e.x = wp.x; e.y = wp.y; e.z = wp.z; e.ry = boat.ry;
        e.boatPitch = boat.bs.pitch; e.boatRoll = boat.bs.roll;
        audio.Play(VoiceKey(e.type, "idle"), 0.85f);
        outToast = TypeName(e.type) + (boat.hasCargo ? " dinaikkan ke kargo kapal!" : " dinaikkan ke kapal!");
        return true;
    }

    int UnloadFromBoat(int bi, const PlacedObj& boat, const World& world, RimbaAudio& audio) {
        int unloaded = 0;
        float sy = std::sin(boat.ry), cy = std::cos(boat.ry);
        Vec3 dropOrigin{
            boat.x - sy * (boat.hasCargo ? 8.8f : 4.2f),
            boat.y,
            boat.z - cy * (boat.hasCargo ? 8.8f : 4.2f)
        };
        float bestX = dropOrigin.x, bestZ = dropOrigin.z, bestScore = -1e9f;
        for (int r = 1; r <= 7; ++r) {
            for (int k = 0; k < 12; ++k) {
                float a = k * (kTau / 12.0f);
                float tx = boat.x - sy * (boat.hasCargo ? 6.2f : 2.8f) + std::cos(a) * float(r) * 1.4f;
                float tz = boat.z - cy * (boat.hasCargo ? 6.2f : 2.8f) + std::sin(a) * float(r) * 1.4f;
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
            if (e.boatIdx != bi) continue;
            float ang = slotIdx * 1.75f;
            float rad = 0.65f * float(slotIdx > 0 ? 1 : 0);
            e.boatIdx = -1;
            e.boatPitch = e.boatRoll = 0.0f;
            e.x = bestX + std::cos(ang) * rad;
            e.z = bestZ + std::sin(ang) * rad;
            e.y = std::max(world.H(e.x, e.z), -0.35f);
            e.vy = 0.0f; e.speed = 0.0f;
            e.leashed = false; e.hitched = false;
            ++slotIdx;
            ++unloaded;
        }
        if (unloaded > 0) audio.Play("pick");
        return unloaded;
    }

    void ResolveCollisions(PlayerState& ps, const World& world) {
        const float playerR = 0.36f;
        // 1. Solid entity-entity separation (horses, cows, sheep, chickens, zombies never fuse inside each other)
        for (size_t i = 0; i < list.size(); ++i) {
            WorldEntity& a = list[i];
            if (a.mounted || a.boatIdx >= 0) continue;
            for (size_t j = i + 1; j < list.size(); ++j) {
                WorldEntity& b = list[j];
                if (b.mounted || b.boatIdx >= 0) continue;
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
                if (e.mounted || (ps.mountIdx == e.id)) continue;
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

    void SpawnAround(const PlayerState& ps, const World& world, float dayLight) {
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
                EntityType et = (r < 0.30f) ? EntityType::Sheep
                              : (r < 0.56f) ? EntityType::Cow
                              : (r < 0.78f) ? EntityType::Horse
                                            : EntityType::Chicken;
                AddEntity(et, sx, inf.h, sz);
                break;
            }
        }

        bool nightNow = dayLight < 0.56f;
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
        if (t == EntityType::Zombie) e.anim.cur = "Zombie_Idle_Loop";
        switch (t) {
            case EntityType::Zombie:  e.hp = e.maxHp = 14.0f; e.radius = 0.48f; break;
            case EntityType::Sheep:   e.hp = e.maxHp = 12.0f; e.radius = 0.55f; break;
            case EntityType::Cow:     e.hp = e.maxHp = 18.0f; e.radius = 0.72f; break;
            case EntityType::Horse:   e.hp = e.maxHp = 24.0f; e.radius = 0.78f; break;
            case EntityType::Chicken: e.hp = e.maxHp =  6.0f; e.radius = 0.34f; break;
        }
        list.push_back(e);
        return e.id;
    }

    WorldEntity* FindTarget(const Vec3& pos, const Vec2& fwd, float maxDist = 3.4f) {
        WorldEntity* best = nullptr;
        float bestSc = 1e9f;
        for (auto& e : list) {
            if (e.mounted) continue;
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
        }
        return "sheep_idle";
    }

    bool DamageEntity(WorldEntity& e, float dmg, float kbX, float kbZ, World& world, RimbaAudio& audio, std::string& outToast) {
        e.hp -= dmg;
        e.hitFlash = 0.28f;
        e.vx += kbX * 4.5f;
        e.vz += kbZ * 4.5f;
        e.vy = std::max(e.vy, 2.4f);
        audio.Play("hit");
        if (e.hp > 0.0f) {
            audio.Play(VoiceKey(e.type, "hurt"), 0.92f, 0.94f + rng.Next() * 0.12f);
            e.soundCd = std::max(e.soundCd, 2.2f);
        }

        if (e.type == EntityType::Zombie) {
            e.angry = true;
            if (animBankPtr) e.anim.CrossFade("Hit_Chest", 0.06f, 1.3f, true);
        } else {
            e.fleeing = true;
            e.stateTimer = 4.5f;
            e.wanderYaw = std::atan2(kbX, kbZ);
        }

        if (e.hp <= 0.0f) {
            Vec3 dp{e.x, e.y + 0.55f, e.z};
            auto dropItem = [&](const std::string& id, int n) {
                world.SpawnDrop(id, n, dp, {(rng.Next() - 0.5f) * 1.6f, 3.0f, (rng.Next() - 0.5f) * 1.6f});
            };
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
            }
            outToast = TypeName(e.type) + " dikalahkan!";
            audio.Play(VoiceKey(e.type, "die"), 0.95f, 0.94f + rng.Next() * 0.12f);
            audio.Play("pick", 0.65f);
            int deadId = e.id;
            list.erase(std::remove_if(list.begin(), list.end(), [deadId](const WorldEntity& x) { return x.id == deadId; }), list.end());
            return true;
        }
        return false;
    }

    int Step(float dt, PlayerState& ps, World& world, float dayLight, float rainK, bool busy, int difficulty, RimbaAudio& audio, float waveTime = 0.0f) {
        spawnTimer -= dt;
        if (spawnTimer <= 0.0f) {
            spawnTimer = 2.4f;
            SpawnAround(ps, world, dayLight);
        }

        int playerHurtDmg = 0;
        float sneakFactor = ps.sneak ? 0.52f : 1.0f;

        for (int i = int(list.size()) - 1; i >= 0; --i) {
            auto& e = list[i];
            float pd = std::hypot(e.x - ps.x, e.z - ps.z);

            if (!e.mounted && e.boatIdx < 0 && !e.leashed && !e.hitched && pd > 74.0f) {
                list.erase(list.begin() + i);
                continue;
            }

            if (e.hitFlash > 0) e.hitFlash = std::max(0.0f, e.hitFlash - dt);
            if (e.attackCd > 0) e.attackCd = std::max(0.0f, e.attackCd - dt);
            if (e.attackAnimT > 0) e.attackAnimT = std::max(0.0f, e.attackAnimT - dt);

            // Sync tethered animals hitched to cut trees
            if (e.hitched && !e.hitchObjKey.empty() && world.removed.count(e.hitchObjKey) > 0) {
                e.hitched = false;
                e.hitchObjKey.clear();
            }

            if (e.boatIdx >= 0) {
                if (e.boatIdx >= int(world.placed.size()) || !World::IsBoat(world.placed[e.boatIdx].id)) {
                    e.boatIdx = -1; e.boatPitch = e.boatRoll = 0.0f;
                } else {
                    const PlacedObj& b = world.placed[e.boatIdx];
                    Mat4 BM = Mat4::TRS({b.x, b.y, b.z}, Quat::EulerDeg(b.bs.pitch * kRad2Deg, b.ry * kRad2Deg, b.bs.roll * kRad2Deg), {1,1,1});
                    Vec3 wp = BM.TransformPoint({e.boatLocal.x, 0.57f, e.boatLocal.y});
                    e.x = wp.x; e.y = wp.y; e.z = wp.z;
                    e.ry = b.ry + std::sin(waveTime * 0.45f + float(e.id) * 1.7f) * 0.28f;
                    e.boatPitch = b.bs.pitch;
                    e.boatRoll = b.bs.roll;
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
                e.burning = brightSun && !world.IsInSunlightShade(e.x, e.z);
                if (e.burning) {
                    e.hp -= 5.8f * dt;
                    if (e.hp <= 0.0f) {
                        audio.Play3D("zombie_die", pd, 30.0f, 0.88f);
                        world.SpawnDrop("busuk", 1, {e.x, e.y + 0.5f, e.z}, {0, 2.0f, 0});
                        list.erase(list.begin() + i);
                        continue;
                    }
                }
                float aggroR = 16.0f * sneakFactor;
                if (e.angry) aggroR = 22.0f;
                bool playerTarget = (pd < aggroR && ps.hp > 0 && !ps.sl && !ps.creative);
                float shX = 0.0f, shZ = 0.0f;
                bool seekShade = e.burning && !(playerTarget && pd < 5.5f) && world.FindNearestShade(e.x, e.z, 26.0f, shX, shZ);
                if (seekShade) {
                    e.angry = false;
                    e.wanderYaw = std::atan2(shX - e.x, shZ - e.z);
                    wantMove = true;
                    targetSpd = 3.25f + difficulty * 0.22f;
                } else if (playerTarget) {
                    e.angry = true;
                    e.wanderYaw = std::atan2(dxP, dzP);
                    if (pd > 1.35f) {
                        wantMove = true;
                        targetSpd = 2.35f + difficulty * 0.28f;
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
                float ld = std::hypot(dxP, dzP);
                if (ld > 2.15f) {
                    wantMove = true;
                    e.wanderYaw = std::atan2(dxP, dzP);
                    targetSpd = Clamp((ld - 1.9f) * 2.8f, 2.2f, 7.6f);
                } else {
                    wantMove = false;
                    targetSpd = 0.0f;
                }
                e.grazeAmt = 0.0f;
            } else {
                if (e.fleeing) {
                    e.stateTimer -= dt;
                    wantMove = true;
                    targetSpd = (e.type == EntityType::Horse) ? 5.0f : (e.type == EntityType::Chicken ? 3.8f : 4.2f);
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
                    targetSpd = wantMove ? (e.type == EntityType::Horse ? 1.95f : 1.35f) : 0.0f;
                    e.grazeAmt = Lerp(e.grazeAmt, wantMove ? 0.0f : 1.0f, std::min(1.0f, dt * 4.0f));
                }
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
                bool activeChasing = (e.type == EntityType::Zombie && e.angry) || e.fleeing;
                e.soundCd = activeChasing ? (3.2f + rng.Next() * 4.5f) : (7.0f + rng.Next() * 11.5f);
                if (pd < 32.0f) {
                    audio.Play3D(VoiceKey(e.type, "idle"), pd, 32.0f, e.type == EntityType::Zombie ? 0.90f : 0.78f, 0.08f);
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
    template <typename DrawStdFn, typename DrawSkinnedFn>
    void RenderOne(WorldEntity& e, float dt, float now, DrawStdFn&& drawStd, DrawSkinnedFn&& drawSkinned, bool shadowOnly) const {
        const EntityMeshSet& m = meshes[int(e.type)];
        float ph = e.walkPhase;
        float stride = Clamp01(e.speed / 2.6f);
        Vec4 tint = {1.0f, 1.0f, 1.0f, 1.0f};
        if (!shadowOnly) {
            if (e.hitFlash > 0.01f) tint = {1.45f, 0.55f, 0.55f, 1.0f};
            else if (e.burning) {
                float pulse = 0.85f + 0.25f * std::sin(now * 16.0f + e.x);
                tint = {1.85f * pulse, 0.62f * pulse, 0.22f, 1.0f};
            }
        }
        float hop = (e.type == EntityType::Chicken && stride > 0.1f) ? std::abs(std::sin(ph * 2.0f)) * 0.06f : 0.0f;

        Mat4 root = Mat4::TRS({e.x, e.y + hop, e.z},
                              e.boatIdx >= 0 ? (Quat::EulerDeg(e.boatPitch * kRad2Deg, e.ry * kRad2Deg, e.boatRoll * kRad2Deg))
                                             : Quat::EulerDeg(0, e.ry * kRad2Deg, 0),
                              {1, 1, 1});
        GLuint tex = shadowOnly ? 0 : m.customTex;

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
            } else if ((e.type == EntityType::Cow || e.type == EntityType::Horse) && m.pivs.size() >= 7) {
                float legAng = (e.type == EntityType::Horse ? 34.0f : 26.0f) * stride * std::sin(ph);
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
                setBone(6, Quat::EulerDeg(12.0f + stride * 20.0f, std::sin(now * 3.0f + e.id) * (8.0f + 16.0f * stride), 0));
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
        } else if (e.type == EntityType::Sheep || e.type == EntityType::Cow || e.type == EntityType::Horse) {
            float legAng = (e.type == EntityType::Horse ? 36.0f : 28.0f) * stride * std::sin(ph);
            float legOpp = -legAng;
            float hipY = (e.type == EntityType::Sheep) ? 0.45f : (e.type == EntityType::Cow ? 0.56f : 0.76f);
            float fz = (e.type == EntityType::Sheep) ? 0.34f : (e.type == EntityType::Cow ? 0.44f : 0.56f);
            float bz = -fz;
            float lx = (e.type == EntityType::Sheep) ? 0.18f : (e.type == EntityType::Cow ? 0.24f : 0.22f);
            float headY = (e.type == EntityType::Sheep) ? 0.72f : (e.type == EntityType::Cow ? 0.88f : 1.24f);
            float headZ = (e.type == EntityType::Sheep) ? 0.48f : (e.type == EntityType::Cow ? 0.65f : 0.74f);
            float grazePitch = e.grazeAmt * (28.0f + 10.0f * std::sin(now * 3.4f + e.id));
            float gallopPitch = (e.type == EntityType::Horse) ? std::cos(ph) * 6.0f * stride : 0.0f;

            drawStd(m.head,     root * Mat4::TRS({0, headY, headZ}, Quat::EulerDeg(grazePitch + gallopPitch, std::sin(now * 0.9f + e.id) * 5.0f, 0), {1,1,1}), 0, tint);
            drawStd(m.legL,     root * Mat4::TRS({-lx, hipY, fz}, Quat::EulerDeg(legAng, 0, 0), {1,1,1}), 0, tint);
            drawStd(m.legR,     root * Mat4::TRS({ lx, hipY, fz}, Quat::EulerDeg(legOpp, 0, 0), {1,1,1}), 0, tint);
            drawStd(m.backLegL, root * Mat4::TRS({-lx, hipY, bz}, Quat::EulerDeg(legOpp * 0.95f, 0, 0), {1,1,1}), 0, tint);
            drawStd(m.backLegR, root * Mat4::TRS({ lx, hipY, bz}, Quat::EulerDeg(legAng * 0.95f, 0, 0), {1,1,1}), 0, tint);
            if (m.tail.vao) {
                float tw = std::sin(now * 3.0f + e.id) * (10.0f + 18.0f * stride);
                float ty = (e.type == EntityType::Horse) ? 1.06f : (e.type == EntityType::Cow ? 0.92f : 0.62f);
                drawStd(m.tail, root * Mat4::TRS({0, ty, bz - 0.16f}, Quat::EulerDeg(18.0f + stride * 25.0f, tw, 0), {1,1,1}), 0, tint);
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
};

} // namespace rimba
