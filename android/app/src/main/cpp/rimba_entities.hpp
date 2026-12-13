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

struct EntityPartMesh {
    GPUMesh mesh;
    Vec3 pivot{0, 0, 0};
    bool valid = false;
    void Destroy() { mesh.Destroy(); valid = false; }
};

struct EntityMeshSet {
    // Legacy procedural fallback meshes
    GPUMesh body, head, armL, armR, legL, legR, backLegL, backLegR, tail;

    // Rigged custom meshes loaded from CustomModels.bin ('CMOD')
    bool hasCustom = false;
    GLuint customTex = 0;
    // Zombie: 13 articulated skeletal parts (0..12 match BoneId B_HIPS..B_FOOT_R)
    EntityPartMesh boneParts[B_COUNT]{};
    // Animals: named articulated parts around exact joint pivots
    EntityPartMesh cBody, cHead, cLegFL, cLegFR, cLegBL, cLegBR, cTail, cWingL, cWingR;

    void Destroy() {
        body.Destroy(); head.Destroy(); armL.Destroy(); armR.Destroy();
        legL.Destroy(); legR.Destroy(); backLegL.Destroy(); backLegR.Destroy(); tail.Destroy();
        for (int i = 0; i < B_COUNT; ++i) boneParts[i].Destroy();
        cBody.Destroy(); cHead.Destroy(); cLegFL.Destroy(); cLegFR.Destroy();
        cLegBL.Destroy(); cLegBR.Destroy(); cTail.Destroy(); cWingL.Destroy(); cWingR.Destroy();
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
    float speed = 0;

    // Independent UAL2 animation player for custom rigged Zombies
    AnimPlayer anim;
    std::string curAnim = "Zombie_Idle_Loop";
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
        if (!data || size < 12 || std::memcmp(data, "CMOD", 4) != 0) return false;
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
            if (!readBytes(&tname[0], nlen)) return false;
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
            uint16_t mlen = 0, nparts = 0;
            int16_t texIdx = -1;
            if (!readBytes(&mlen, 2) || !readBytes(&texIdx, 2) || !readBytes(&nparts, 2)) return false;
            std::string mname(mlen, '\0');
            if (!readBytes(&mname[0], mlen)) return false;

            int etIdx = -1;
            if (mname == "zombie") etIdx = int(EntityType::Zombie);
            else if (mname == "cow") etIdx = int(EntityType::Cow);
            else if (mname == "chicken") etIdx = int(EntityType::Chicken);
            else if (mname == "horse") etIdx = int(EntityType::Horse);

            GLuint resolvedTex = (texIdx >= 0 && texIdx < int(customTexPool.size())) ? customTexPool[texIdx] : 0;
            if (etIdx >= 0) {
                meshes[etIdx].customTex = resolvedTex;
                meshes[etIdx].hasCustom = true;
            }

            for (uint16_t pi = 0; pi < nparts; ++pi) {
                uint16_t plen = 0;
                float px = 0, py = 0, pz = 0;
                uint32_t nv = 0, ni = 0;
                if (!readBytes(&plen, 2) || !readBytes(&px, 4) || !readBytes(&py, 4) || !readBytes(&pz, 4) ||
                    !readBytes(&nv, 4) || !readBytes(&ni, 4)) return false;
                std::string pname(plen, '\0');
                if (!readBytes(&pname[0], plen)) return false;

                std::vector<Vertex> verts(nv);
                std::vector<uint32_t> idx(ni);
                if (nv && !readBytes(verts.data(), size_t(nv) * sizeof(Vertex))) return false;
                if (ni && !readBytes(idx.data(), size_t(ni) * sizeof(uint32_t))) return false;

                if (etIdx < 0 || ni == 0) continue;
                auto uploadTo = [&](EntityPartMesh& dst) {
                    dst.Destroy();
                    dst.pivot = {px, py, pz};
                    dst.mesh.Upload(verts, idx, false);
                    dst.valid = true;
                };

                if (etIdx == int(EntityType::Zombie) && pname.rfind("bone_", 0) == 0) {
                    int b = std::atoi(pname.c_str() + 5);
                    if (b >= 0 && b < B_COUNT) uploadTo(meshes[etIdx].boneParts[b]);
                } else {
                    if (pname == "body") uploadTo(meshes[etIdx].cBody);
                    else if (pname == "head") uploadTo(meshes[etIdx].cHead);
                    else if (pname == "leg_fl" || pname == "leg_l") uploadTo(meshes[etIdx].cLegFL);
                    else if (pname == "leg_fr" || pname == "leg_r") uploadTo(meshes[etIdx].cLegFR);
                    else if (pname == "leg_bl") uploadTo(meshes[etIdx].cLegBL);
                    else if (pname == "leg_br") uploadTo(meshes[etIdx].cLegBR);
                    else if (pname == "tail") uploadTo(meshes[etIdx].cTail);
                    else if (pname == "wing_l") uploadTo(meshes[etIdx].cWingL);
                    else if (pname == "wing_r") uploadTo(meshes[etIdx].cWingR);
                }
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
        if (nightNow && zombieCnt < 6) {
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
        e.anim.Reset();
        if (t == EntityType::Zombie) e.anim.cur = "Zombie_Idle_Loop";
        switch (t) {
            case EntityType::Zombie:  e.hp = e.maxHp = 26.0f; e.radius = 0.48f; break;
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

    bool DamageEntity(WorldEntity& e, float dmg, float kbX, float kbZ, World& world, RimbaAudio& audio, std::string& outToast) {
        e.hp -= dmg;
        e.hitFlash = 0.28f;
        e.vx += kbX * 4.5f;
        e.vz += kbZ * 4.5f;
        e.vy = std::max(e.vy, 2.4f);
        audio.Play("hit");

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
            audio.Play("pick");
            int deadId = e.id;
            list.erase(std::remove_if(list.begin(), list.end(), [deadId](const WorldEntity& x) { return x.id == deadId; }), list.end());
            return true;
        }
        return false;
    }

    int Step(float dt, PlayerState& ps, World& world, float dayLight, bool busy, int difficulty, RimbaAudio& audio) {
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

            if (!e.mounted && pd > 74.0f) {
                list.erase(list.begin() + i);
                continue;
            }

            if (e.hitFlash > 0) e.hitFlash = std::max(0.0f, e.hitFlash - dt);
            if (e.attackCd > 0) e.attackCd = std::max(0.0f, e.attackCd - dt);
            if (e.attackAnimT > 0) e.attackAnimT = std::max(0.0f, e.attackAnimT - dt);

            if (e.mounted) {
                e.x = ps.x;
                e.y = ps.y;
                e.z = ps.z;
                e.ry = ps.ry;
                e.speed = ps.mv * (ps.runNow ? 9.5f : 5.2f);
                e.moving = ps.mv > 0.12f;
                e.walkPhase += dt * (e.moving ? (4.5f + ps.mv * (ps.runNow ? 7.5f : 4.2f)) : 1.5f);
                e.grazeAmt = 0.0f;
                continue;
            }

            float targetSpd = 0.0f;
            bool wantMove = false;
            float dxP = ps.x - e.x, dzP = ps.z - e.z;

            if (e.type == EntityType::Zombie) {
                if (dayLight > 0.85f && rng.Next() < dt * 0.8f) {
                    e.hp -= 1.2f * dt;
                    if (e.hp <= 0.0f) {
                        audio.Play("hit");
                        world.SpawnDrop("busuk", 1, {e.x, e.y + 0.5f, e.z}, {0, 2.0f, 0});
                        list.erase(list.begin() + i);
                        continue;
                    }
                }
                float aggroR = 21.0f * sneakFactor;
                if (e.angry) aggroR = 28.0f;
                if (pd < aggroR && ps.hp > 0 && !ps.sl) {
                    e.angry = true;
                    e.wanderYaw = std::atan2(dxP, dzP);
                    if (pd > 1.35f) {
                        wantMove = true;
                        targetSpd = 2.75f + difficulty * 0.35f;
                    } else if (e.attackCd <= 0.0f && !busy && ps.boatIdx < 0) {
                        e.attackCd = 1.35f;
                        e.attackAnimT = 0.72f;
                        if (animBankPtr) e.anim.CrossFade("Zombie_Scratch", 0.08f, 1.8f, true);
                        int dmg = 8 + difficulty * 4;
                        playerHurtDmg += dmg;
                    }
                } else {
                    e.angry = false;
                    e.stateTimer -= dt;
                    if (e.stateTimer <= 0.0f) {
                        e.stateTimer = 2.0f + rng.Next() * 3.5f;
                        e.wanderYaw += (rng.Next() - 0.5f) * 2.4f;
                        e.moving = rng.Next() < 0.6f;
                    }
                    wantMove = e.moving;
                    targetSpd = wantMove ? 1.45f : 0.0f;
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
            } else {
                if (e.fleeing) {
                    e.stateTimer -= dt;
                    wantMove = true;
                    targetSpd = (e.type == EntityType::Horse) ? 6.4f : (e.type == EntityType::Chicken ? 3.8f : 4.2f);
                    if (e.stateTimer <= 0.0f) e.fleeing = false;
                } else if (e.type == EntityType::Chicken && pd < 5.5f * sneakFactor && ps.mv > 0.3f) {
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
                            e.wanderYaw += (rng.Next() - 0.5f) * 2.2f;
                        } else {
                            e.moving = false;
                        }
                    }
                    wantMove = e.moving;
                    targetSpd = wantMove ? (e.type == EntityType::Horse ? 2.4f : 1.35f) : 0.0f;
                    e.grazeAmt = Lerp(e.grazeAmt, wantMove ? 0.0f : 1.0f, std::min(1.0f, dt * 4.0f));
                }
            }

            if (wantMove) {
                float aheadX = e.x + std::sin(e.wanderYaw) * 1.8f;
                float aheadZ = e.z + std::cos(e.wanderYaw) * 1.8f;
                if (world.H(aheadX, aheadZ) < 0.15f) e.wanderYaw += kPi * 0.72f;
            }

            float turnDiff = WrapAngle(e.wanderYaw - e.ry);
            e.ry += turnDiff * std::min(1.0f, dt * (e.fleeing || e.angry ? 7.0f : 4.0f));
            float dv = (targetSpd * (wantMove ? 1.0f : 0.0f) - e.speed);
            e.speed += dv * std::min(1.0f, dt * 6.0f);

            float moveVx = std::sin(e.ry) * e.speed + e.vx;
            float moveVz = std::cos(e.ry) * e.speed + e.vz;
            e.vx *= std::exp(-dt * 8.0f);
            e.vz *= std::exp(-dt * 8.0f);

            float nx = e.x + moveVx * dt;
            float nz = e.z + moveVz * dt;
            float nh = world.H(nx, nz);
            if (nh > -0.15f && world.CanOccupy(nx, nz, e.y)) {
                e.x = nx; e.z = nz;
            } else if (e.fleeing || e.angry) {
                e.wanderYaw += 0.9f * dt * 6.0f;
            } else {
                e.moving = false;
            }

            float gnd = world.H(e.x, e.z);
            if (e.y > gnd + 0.02f || e.vy > 0.0f) {
                e.vy -= 18.0f * dt;
                e.y += e.vy * dt;
                if (e.y <= gnd) { e.y = gnd; e.vy = 0.0f; }
            } else {
                e.y = gnd;
            }

            e.walkPhase += dt * (e.speed > 0.25f ? (2.2f + e.speed * 2.1f) : 1.6f);
        }
        return playerHurtDmg;
    }

    template <typename DrawFn>
    void RenderAll(const Frustum& frustum, float dt, float now, DrawFn&& drawPart) {
        for (auto& e : list) {
            if (!frustum.SphereVisible({e.x, e.y + 1.0f, e.z}, 2.4f)) continue;
            RenderOne(e, dt, now, drawPart, false);
        }
    }

    template <typename DrawFn>
    void RenderShadows(const Vec3& center, float maxDist, float now, DrawFn&& drawPart) const {
        float m2 = maxDist * maxDist;
        for (const auto& e : list) {
            if ((e.x - center.x)*(e.x - center.x) + (e.z - center.z)*(e.z - center.z) > m2) continue;
            RenderOne(const_cast<WorldEntity&>(e), 0.0f, now, drawPart, true);
        }
    }

private:
    template <typename DrawFn>
    void RenderOne(WorldEntity& e, float dt, float now, DrawFn&& drawPart, bool shadowOnly) const {
        const EntityMeshSet& m = meshes[int(e.type)];
        float ph = e.walkPhase;
        float stride = Clamp01(e.speed / 2.6f);
        Vec4 tint = (e.hitFlash > 0.01f && !shadowOnly) ? Vec4{1.45f, 0.55f, 0.55f, 1.0f} : Vec4{1.0f, 1.0f, 1.0f, 1.0f};
        float hop = (e.type == EntityType::Chicken && stride > 0.1f) ? std::abs(std::sin(ph * 2.0f)) * 0.06f : 0.0f;

        Mat4 root = Mat4::TRS({e.x, e.y + hop, e.z}, Quat::EulerDeg(0, e.ry * kRad2Deg, 0), {1, 1, 1});
        GLuint tex = shadowOnly ? 0 : m.customTex;

        // Custom rigged Zombie driven by Quaternius UAL2 animations (Zombie_Idle_Loop / Zombie_Walk_Fwd_Loop / Zombie_Scratch)
        if (e.type == EntityType::Zombie && m.hasCustom) {
            AnimPose pose;
            if (animBankPtr && !animBankPtr->clips.empty()) {
                pose = dt > 0.0f ? e.anim.Evaluate(*animBankPtr, dt) : e.anim.Evaluate(*animBankPtr, 0.0f);
            }
            const auto& p = m.boneParts;
            Vec3 pv[B_COUNT];
            for (int b = 0; b < B_COUNT; ++b) pv[b] = p[b].pivot;
            Mat4 bw[B_COUNT];
            bw[B_HIPS]   = root * Mat4::TRS({pv[B_HIPS].x, pose.hipsPos.y - (0.928f - pv[B_HIPS].y), pv[B_HIPS].z}, pose.rot[B_HIPS], {1,1,1});
            bw[B_SPINE]  = bw[B_HIPS]   * Mat4::TRS(pv[B_SPINE] - pv[B_HIPS],   pose.rot[B_SPINE], {1,1,1});
            bw[B_HEAD]   = bw[B_SPINE]  * Mat4::TRS(pv[B_HEAD] - pv[B_SPINE],   pose.rot[B_HEAD], {1,1,1});
            bw[B_ARM_L]  = bw[B_SPINE]  * Mat4::TRS(pv[B_ARM_L] - pv[B_SPINE],  pose.rot[B_ARM_L], {1,1,1});
            bw[B_FORE_L] = bw[B_ARM_L]  * Mat4::TRS(pv[B_FORE_L] - pv[B_ARM_L], pose.rot[B_FORE_L], {1,1,1});
            bw[B_ARM_R]  = bw[B_SPINE]  * Mat4::TRS(pv[B_ARM_R] - pv[B_SPINE],  pose.rot[B_ARM_R], {1,1,1});
            bw[B_FORE_R] = bw[B_ARM_R]  * Mat4::TRS(pv[B_FORE_R] - pv[B_ARM_R], pose.rot[B_FORE_R], {1,1,1});
            bw[B_LEG_L]  = bw[B_HIPS]   * Mat4::TRS(pv[B_LEG_L] - pv[B_HIPS],   pose.rot[B_LEG_L], {1,1,1});
            bw[B_KNEE_L] = bw[B_LEG_L]  * Mat4::TRS(pv[B_KNEE_L] - pv[B_LEG_L], pose.rot[B_KNEE_L], {1,1,1});
            bw[B_FOOT_L] = bw[B_KNEE_L] * Mat4::TRS(pv[B_FOOT_L] - pv[B_KNEE_L],pose.rot[B_FOOT_L], {1,1,1});
            bw[B_LEG_R]  = bw[B_HIPS]   * Mat4::TRS(pv[B_LEG_R] - pv[B_HIPS],   pose.rot[B_LEG_R], {1,1,1});
            bw[B_KNEE_R] = bw[B_LEG_R]  * Mat4::TRS(pv[B_KNEE_R] - pv[B_LEG_R], pose.rot[B_KNEE_R], {1,1,1});
            bw[B_FOOT_R] = bw[B_KNEE_R] * Mat4::TRS(pv[B_FOOT_R] - pv[B_KNEE_R],pose.rot[B_FOOT_R], {1,1,1});

            for (int b = 0; b < B_COUNT; ++b) {
                if (p[b].valid) drawPart(p[b].mesh, bw[b], tex, tint);
            }
            return;
        }

        // Custom rigged Quadrupeds (Cow, Horse) & Chicken from /skingta/model/
        if (m.hasCustom && (e.type == EntityType::Cow || e.type == EntityType::Horse)) {
            float legAng = (e.type == EntityType::Horse ? 34.0f : 26.0f) * stride * std::sin(ph);
            float legOpp = -legAng;
            float grazePitch = e.grazeAmt * (26.0f + 8.0f * std::sin(now * 3.2f + e.id));
            float gallPitch = (e.type == EntityType::Horse) ? std::cos(ph) * 6.0f * stride : 0.0f;
            float bodyBob = std::abs(std::sin(ph)) * 0.025f * stride;
            Mat4 bRoot = root * Mat4::Translate({0, bodyBob, 0});

            if (m.cBody.valid)  drawPart(m.cBody.mesh,  bRoot * Mat4::Translate(m.cBody.pivot), tex, tint);
            if (m.cHead.valid)  drawPart(m.cHead.mesh,  bRoot * Mat4::TRS(m.cHead.pivot, Quat::EulerDeg(grazePitch + gallPitch, std::sin(now * 0.9f + e.id) * 5.0f, 0), {1,1,1}), tex, tint);
            if (m.cLegFL.valid) drawPart(m.cLegFL.mesh, bRoot * Mat4::TRS(m.cLegFL.pivot, Quat::EulerDeg(legAng, 0, 0), {1,1,1}), tex, tint);
            if (m.cLegFR.valid) drawPart(m.cLegFR.mesh, bRoot * Mat4::TRS(m.cLegFR.pivot, Quat::EulerDeg(legOpp, 0, 0), {1,1,1}), tex, tint);
            if (m.cLegBL.valid) drawPart(m.cLegBL.mesh, bRoot * Mat4::TRS(m.cLegBL.pivot, Quat::EulerDeg(legOpp * 0.95f, 0, 0), {1,1,1}), tex, tint);
            if (m.cLegBR.valid) drawPart(m.cLegBR.mesh, bRoot * Mat4::TRS(m.cLegBR.pivot, Quat::EulerDeg(legAng * 0.95f, 0, 0), {1,1,1}), tex, tint);
            if (m.cTail.valid)  drawPart(m.cTail.mesh,  bRoot * Mat4::TRS(m.cTail.pivot, Quat::EulerDeg(12.0f + stride * 20.0f, std::sin(now * 3.0f + e.id) * (8.0f + 16.0f * stride), 0), {1,1,1}), tex, tint);
            return;
        }
        if (m.hasCustom && e.type == EntityType::Chicken) {
            float legAng = 32.0f * stride * std::sin(ph);
            float flap = e.fleeing ? std::abs(std::sin(now * 22.0f)) * 50.0f : 4.0f;
            float peck = e.grazeAmt * (22.0f + 14.0f * std::max(0.0f, std::sin(now * 5.5f + e.id)));
            if (m.cBody.valid)  drawPart(m.cBody.mesh,  root * Mat4::Translate(m.cBody.pivot), tex, tint);
            if (m.cHead.valid)  drawPart(m.cHead.mesh,  root * Mat4::TRS(m.cHead.pivot, Quat::EulerDeg(peck, 0, 0), {1,1,1}), tex, tint);
            if (m.cWingL.valid) drawPart(m.cWingL.mesh, root * Mat4::TRS(m.cWingL.pivot, Quat::EulerDeg(0, 0, -flap), {1,1,1}), tex, tint);
            if (m.cWingR.valid) drawPart(m.cWingR.mesh, root * Mat4::TRS(m.cWingR.pivot, Quat::EulerDeg(0, 0,  flap), {1,1,1}), tex, tint);
            if (m.cLegFL.valid) drawPart(m.cLegFL.mesh, root * Mat4::TRS(m.cLegFL.pivot, Quat::EulerDeg(legAng, 0, 0), {1,1,1}), tex, tint);
            if (m.cLegFR.valid) drawPart(m.cLegFR.mesh, root * Mat4::TRS(m.cLegFR.pivot, Quat::EulerDeg(-legAng, 0, 0), {1,1,1}), tex, tint);
            return;
        }

        // Procedural fallback (Sheep & fallback if CustomModels.bin not present)
        drawPart(m.body, root, 0, tint);
        if (e.type == EntityType::Zombie) {
            float lSw = std::sin(ph) * 32.0f * stride;
            float rSw = -std::sin(ph) * 32.0f * stride;
            float armBob = std::sin(now * 2.4f + e.id) * 6.0f;
            float headNod = std::sin(now * 1.9f + e.id) * 5.0f + (e.angry ? -8.0f : 6.0f);
            drawPart(m.head, root * Mat4::TRS({0, 1.50f, 0.02f}, Quat::EulerDeg(headNod, std::sin(ph * 0.5f) * 6.0f, 0), {1,1,1}), 0, tint);
            drawPart(m.armL, root * Mat4::TRS({-0.27f, 1.38f, 0.03f}, Quat::EulerDeg(-82.0f + armBob, 0, 4.0f), {1,1,1}), 0, tint);
            drawPart(m.armR, root * Mat4::TRS({ 0.27f, 1.38f, 0.03f}, Quat::EulerDeg(-82.0f - armBob, 0, -4.0f), {1,1,1}), 0, tint);
            drawPart(m.legL, root * Mat4::TRS({-0.11f, 0.78f, 0}, Quat::EulerDeg(lSw, 0, 0), {1,1,1}), 0, tint);
            drawPart(m.legR, root * Mat4::TRS({ 0.11f, 0.78f, 0}, Quat::EulerDeg(rSw, 0, 0), {1,1,1}), 0, tint);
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

            drawPart(m.head,     root * Mat4::TRS({0, headY, headZ}, Quat::EulerDeg(grazePitch + gallopPitch, std::sin(now * 0.9f + e.id) * 5.0f, 0), {1,1,1}), 0, tint);
            drawPart(m.legL,     root * Mat4::TRS({-lx, hipY, fz}, Quat::EulerDeg(legAng, 0, 0), {1,1,1}), 0, tint);
            drawPart(m.legR,     root * Mat4::TRS({ lx, hipY, fz}, Quat::EulerDeg(legOpp, 0, 0), {1,1,1}), 0, tint);
            drawPart(m.backLegL, root * Mat4::TRS({-lx, hipY, bz}, Quat::EulerDeg(legOpp * 0.95f, 0, 0), {1,1,1}), 0, tint);
            drawPart(m.backLegR, root * Mat4::TRS({ lx, hipY, bz}, Quat::EulerDeg(legAng * 0.95f, 0, 0), {1,1,1}), 0, tint);
            if (m.tail.vao) {
                float tw = std::sin(now * 3.0f + e.id) * (10.0f + 18.0f * stride);
                float ty = (e.type == EntityType::Horse) ? 1.06f : (e.type == EntityType::Cow ? 0.92f : 0.62f);
                drawPart(m.tail, root * Mat4::TRS({0, ty, bz - 0.16f}, Quat::EulerDeg(18.0f + stride * 25.0f, tw, 0), {1,1,1}), 0, tint);
            }
        } else {
            float legAng = 34.0f * stride * std::sin(ph);
            float flap = e.fleeing ? std::abs(std::sin(now * 22.0f)) * 55.0f : 6.0f;
            float peck = e.grazeAmt * (25.0f + 16.0f * std::max(0.0f, std::sin(now * 5.5f + e.id)));
            drawPart(m.head, root * Mat4::TRS({0, 0.50f, 0.16f}, Quat::EulerDeg(peck, 0, 0), {1,1,1}), 0, tint);
            drawPart(m.armL, root * Mat4::TRS({-0.16f, 0.36f, 0.02f}, Quat::EulerDeg(0, 0, -flap), {1,1,1}), 0, tint);
            drawPart(m.armR, root * Mat4::TRS({ 0.16f, 0.36f, 0.02f}, Quat::EulerDeg(0, 0,  flap), {1,1,1}), 0, tint);
            drawPart(m.legL, root * Mat4::TRS({-0.07f, 0.22f, 0}, Quat::EulerDeg(legAng, 0, 0), {1,1,1}), 0, tint);
            drawPart(m.legR, root * Mat4::TRS({ 0.07f, 0.22f, 0}, Quat::EulerDeg(-legAng, 0, 0), {1,1,1}), 0, tint);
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
