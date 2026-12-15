#pragma once
#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include "rimba_meshes.hpp"
#include "rimba_textures.hpp"
#include "rimba_shaders.hpp"
#include "rimba_weather_water.hpp"
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <string>

namespace rimba {

struct WorldObject {
    std::string key;
    ObjType type;
    float x, y, z, scale, rotY, radius, shakeRot = 0;
    int hp, variant;
};

struct BoatPhysics { float y = 0, vy = 0, pitch = 0, vp = 0, roll = 0, vr = 0, sl = 0; };

struct CargoPhysics {
    bool init = false;
    float x = 0, y = 0, z = 0; // World coords of stern tow-hinge pivot!
    float ry = 0, pitch = 0, roll = 0;
    float angVelY = 0, vy = 0, vp = 0, vr = 0;
};

struct PlacedObj {
    std::string id;
    float x = 0, y = 0, z = 0, ry = 0, fuel = 1.0f, dw = 0, wt = 0;
    bool isOut = false;
    bool hasCargo = false;
    int parentBoatIdx = -1;
    bool parentOnCargo = false;
    Vec3 boatLocalPos{};
    float boatLocalRy = 0.0f;
    BoatPhysics bs;
    CargoPhysics cargo;
};

struct WorldDrop {
    std::string id;
    int n = 1;
    Vec3 pos, vel;
    float age = 0, gameAge = 0, pd = 0.5f, ph = 0;
    bool fullNotified = false;
    int parentBoatIdx = -1;
    bool parentOnCargo = false;
    Vec3 boatLocalPos{};
};

struct FallingTree {
    ObjType type;
    Vec3 pos;
    Vec2 dir;
    float angle = 0.04f, w = 0.2f, length = 6.0f, yaw = 0, rest = 0, scale = 1.0f;
    bool landed = false, dropped = false, hurt = false;
    std::vector<std::string> drops;
    int dropMin = 1, dropMax = 2;
};

struct Particle { Vec3 pos, vel; float age = 0, life = 1, size = 0.1f; Vec4 col; };

struct Chunk {
    int cx = 0, cz = 0;
    GPUMesh mesh;
    std::vector<WorldObject> objs;
};

struct ArrowProj {
    Vec3 pos{}, vel{}, dir{0, 0, 1};
    float age = 0.0f;
    bool stuck = false;
    int damage = 5;
    int stuckEntId = -1;
    Vec3 localOff{};
    float localYaw = 0.0f;
    float pitchUp = 0.0f;
    std::string stuckObjKey;
    bool isCrossbow = false;
    std::vector<Vec3> trail;
};

struct ArrowTraceFx {
    std::vector<Vec3> pts;
    float age = 0.0f;
    float life = 0.48f;
    bool hitEnemy = false;
    float halfW = 0.065f;
    Vec4 col{1.0f, 0.86f, 0.36f, 1.0f};
};

class World {
public:
    static constexpr int ChunkSize = 16;
    std::unordered_map<int64_t, Chunk> chunks;
    std::unordered_set<std::string> removed;
    std::vector<PlacedObj> placed;
    std::vector<WorldDrop> drops;
    std::vector<FallingTree> falling;
    std::vector<ArrowProj> arrows;
    std::vector<ArrowTraceFx> arrowTraces;
    std::vector<Particle> embers, smoke;

    std::string ghostId;
    bool ghostValid = false;
    Vec3 ghostPos{0, 0, 0};
    float ghostRotY = 0;
    uint32_t seed = 1;

    static int64_t ChunkKey(int cx, int cz) { return (static_cast<int64_t>(cx) << 32) ^ static_cast<uint32_t>(cz); }

    float H(float x, float z) const { return WorldGen::Height(x, z, seed); }

    void Clear() {
        for (auto& kv : chunks) kv.second.mesh.Destroy();
        chunks.clear();
        removed.clear();
        placed.clear();
        drops.clear();
        falling.clear();
        arrows.clear();
        arrowTraces.clear();
        embers.clear();
        smoke.clear();
        ghostId.clear();
        ghostValid = false;
    }

    void DetachArrowsForObj(const std::string& objKey) {
        if (objKey.empty()) return;
        for (size_t i = 0; i < arrows.size();) {
            if (arrows[i].stuck && arrows[i].stuckObjKey == objKey) {
                arrows.erase(arrows.begin() + i);
            } else {
                ++i;
            }
        }
    }

    static bool IsBoat(const std::string& id) { return id == "perahu" || id == "kapal_camp"; }
    static bool CanPlaceOnBoat(const std::string& id) {
        return id == "obor" || id == "lentera" || id == "api" || id == "meja_kerja";
    }

    static Vec3 BoatPointWorld(const PlacedObj& b, const Vec3& lp) {
        return Mat4::TRS({b.x, b.y, b.z}, Quat::EulerDeg(b.bs.pitch * kRad2Deg, b.ry * kRad2Deg, b.bs.roll * kRad2Deg), {1,1,1}).TransformPoint(lp);
    }
    static Vec3 CampTentWorld(const PlacedObj& b)  { return BoatPointWorld(b, {-0.90f, 0.57f, -1.35f}); }
    static Vec3 CampBenchWorld(const PlacedObj& b) { return BoatPointWorld(b, { 1.05f, 0.57f,  0.15f}); }
    static Vec3 CampFireWorld(const PlacedObj& b)  { return BoatPointWorld(b, { 0.96f, 0.57f, -2.02f}); }
    static Vec3 CampHelmWorld(const PlacedObj& b)  { return BoatPointWorld(b, { 0.00f, 0.74f,  1.50f}); }
    static Vec3 FireWorldPos(const PlacedObj& p) {
        return (p.id == "kapal_camp") ? CampFireWorld(p) : Vec3{p.x, p.y, p.z};
    }

    static void InitCargoHinge(PlacedObj& b) {
        float sy = std::sin(b.ry), cy = std::cos(b.ry);
        b.cargo.x = b.x - sy * 3.55f;
        b.cargo.z = b.z - cy * 3.55f;
        b.cargo.y = b.y;
        b.cargo.ry = b.ry;
        b.cargo.pitch = b.bs.pitch * 0.6f;
        b.cargo.roll = b.bs.roll * 0.6f;
        b.cargo.angVelY = b.cargo.vy = b.cargo.vp = b.cargo.vr = 0.0f;
        b.cargo.init = true;
    }

    static void CargoAnchor(const PlacedObj& b, float& outX, float& outY, float& outZ, float& outRy, float& outPitch, float& outRoll) {
        if (b.cargo.init) {
            outX = b.cargo.x; outY = b.cargo.y; outZ = b.cargo.z;
            outRy = b.cargo.ry; outPitch = b.cargo.pitch; outRoll = b.cargo.roll;
        } else {
            float sy = std::sin(b.ry), cy = std::cos(b.ry);
            outX = b.x - sy * 3.55f; outY = b.y; outZ = b.z - cy * 3.55f;
            outRy = b.ry; outPitch = b.bs.pitch; outRoll = b.bs.roll;
        }
    }

    static Mat4 CargoMatrix(const PlacedObj& b) {
        float x, y, z, ry, pitch, roll;
        CargoAnchor(b, x, y, z, ry, pitch, roll);
        return Mat4::TRS({x, y, z}, Quat::EulerDeg(pitch * kRad2Deg, ry * kRad2Deg, roll * kRad2Deg), {1, 1, 1});
    }

    static Vec3 CargoCenterWorld(const PlacedObj& b) {
        float x, y, z, ry, pitch, roll;
        CargoAnchor(b, x, y, z, ry, pitch, roll);
        return {x - std::sin(ry) * 2.63f, y, z - std::cos(ry) * 2.63f};
    }

    static Vec3 CargoWorldPoint(const PlacedObj& b, float cx, float cy, float cz) {
        return CargoMatrix(b).TransformPoint({cx, cy, cz});
    }

    static float BoatHalfBeam(float locZ) {
        constexpr float stern = -3.4f, bow = 4.6f, LL = bow - stern, MB = 1.3f;
        float u = Clamp01((locZ - stern) / LL);
        return u < 0.55f ? MB * (0.82f + 0.18f * std::min(1.0f, u / 0.12f))
                         : MB * std::pow(std::max(0.0f, 1.0f - std::pow((u - 0.55f) / 0.45f, 2.0f)), 0.55f);
    }

    static float BoatHalfBeamFor(const std::string& id, float locZ) {
        if (id == "kapal_camp") {
            constexpr float stern = -3.4f, bow = 4.8f, LL = bow - stern, MB = 1.72f;
            float u = Clamp01((locZ - stern) / LL);
            return u < 0.62f ? MB * (0.86f + 0.14f * std::min(1.0f, u / 0.14f))
                             : MB * std::pow(std::max(0.0f, 1.0f - std::pow((u - 0.62f) / 0.38f, 2.0f)), 0.55f);
        }
        return BoatHalfBeam(locZ);
    }

    static float BoatGunwaleH(float locZ) {
        constexpr float stern = -3.4f, bow = 4.6f, LL = bow - stern;
        float u = Clamp01((locZ - stern) / LL);
        return 1.12f + (u > 0.55f ? 0.55f * std::pow((u - 0.55f) / 0.45f, 2.0f) : 0.0f);
    }

    float BoatDeck(float x, float z) const {
        for (const auto& p : placed) {
            if (!IsBoat(p.id)) continue;
            float sy = std::sin(p.ry), cy = std::cos(p.ry);
            float dx = x - p.x, dz = z - p.z;
            float locX = dx * cy - dz * sy, locZ = dx * sy + dz * cy;
            float bowLim = (p.id == "kapal_camp") ? 4.55f : 4.35f;
            if (locZ >= -3.38f && locZ <= bowLim) {
                float bm = BoatHalfBeamFor(p.id, locZ) * 0.96f;
                if (std::abs(locX) <= bm) {
                    if (p.id == "perahu" && std::abs(locX) < 0.50f && locZ > 0.34f && locZ < 1.26f) return p.y + 0.90f;
                    return p.y + 0.57f;
                }
            }
            if (p.hasCargo) {
                float cx0, cy0, cz0, cry, cpitch, croll;
                CargoAnchor(p, cx0, cy0, cz0, cry, cpitch, croll);
                float csy = std::sin(cry), ccy = std::cos(cry);
                float cdx = x - cx0, cdz = z - cz0;
                float cLocX = cdx * ccy - cdz * csy, cLocZ = cdx * csy + cdz * ccy;
                if (cLocZ >= -4.55f && cLocZ <= -0.63f && std::abs(cLocX) <= 1.38f) return cy0 + 0.57f;
                if (cLocZ > -0.63f && cLocZ <= 0.25f && std::abs(cLocX) <= 0.68f) return cy0 + 0.57f;
            }
        }
        return -1e9f;
    }

    int FindBoatUnder(float x, float z, bool& outOnCargo, Vec3& outLocal, float& outDeckY) const {
        outOnCargo = false;
        outLocal = {};
        outDeckY = -1e9f;
        for (int i = 0; i < int(placed.size()); ++i) {
            const auto& p = placed[i];
            if (!IsBoat(p.id)) continue;
            float sy = std::sin(p.ry), cy = std::cos(p.ry);
            float dx = x - p.x, dz = z - p.z;
            float locX = dx * cy - dz * sy, locZ = dx * sy + dz * cy;
            float bowLim = (p.id == "kapal_camp") ? 4.55f : 4.35f;
            if (locZ >= -3.38f && locZ <= bowLim) {
                float bm = BoatHalfBeamFor(p.id, locZ) * 0.96f;
                if (std::abs(locX) <= bm) {
                    float ly = (p.id == "perahu" && std::abs(locX) < 0.50f && locZ > 0.34f && locZ < 1.26f) ? 0.90f : 0.57f;
                    outOnCargo = false;
                    outLocal = {locX, ly, locZ};
                    outDeckY = p.y + ly;
                    return i;
                }
            }
            if (p.hasCargo) {
                float cx0, cy0, cz0, cry, cpitch, croll;
                CargoAnchor(p, cx0, cy0, cz0, cry, cpitch, croll);
                float csy = std::sin(cry), ccy = std::cos(cry);
                float cdx = x - cx0, cdz = z - cz0;
                float cLocX = cdx * ccy - cdz * csy, cLocZ = cdx * csy + cdz * ccy;
                if ((cLocZ >= -4.55f && cLocZ <= -0.63f && std::abs(cLocX) <= 1.38f) ||
                    (cLocZ > -0.63f && cLocZ <= 0.25f && std::abs(cLocX) <= 0.68f)) {
                    outOnCargo = true;
                    outLocal = {cLocX, 0.57f, cLocZ};
                    outDeckY = cy0 + 0.57f;
                    return i;
                }
            }
        }
        return -1;
    }

    void SyncBoatChildren() {
        for (auto& obj : placed) {
            if (obj.parentBoatIdx < 0) continue;
            if (obj.parentBoatIdx >= int(placed.size())) { obj.parentBoatIdx = -1; continue; }
            const PlacedObj& b = placed[obj.parentBoatIdx];
            if (!IsBoat(b.id) || (obj.parentOnCargo && !b.hasCargo)) {
                obj.parentBoatIdx = -1;
                continue;
            }
            float parentYaw = (obj.parentOnCargo && b.cargo.init) ? b.cargo.ry : b.ry;
            Vec3 wp = obj.parentOnCargo
                ? CargoWorldPoint(b, obj.boatLocalPos.x, obj.boatLocalPos.y, obj.boatLocalPos.z)
                : BoatPointWorld(b, obj.boatLocalPos);
            obj.x = wp.x; obj.y = wp.y; obj.z = wp.z;
            obj.ry = WrapAngle(parentYaw + obj.boatLocalRy);
            obj.bs.pitch = (obj.parentOnCargo && b.cargo.init) ? b.cargo.pitch : b.bs.pitch;
            obj.bs.roll  = (obj.parentOnCargo && b.cargo.init) ? b.cargo.roll  : b.bs.roll;
        }
    }

    bool IsPointSheltered(const Vec3& fp) const {
        if (TentClose(fp.x, fp.z)) return true;
        for (const auto& p : placed) {
            if (p.id != "kapal_camp") continue;
            float sy = std::sin(p.ry), cy = std::cos(p.ry);
            float dx = fp.x - p.x, dz = fp.z - p.z;
            float locX = dx * cy - dz * sy, locZ = dx * sy + dz * cy;
            if (locZ >= -1.78f && locZ <= 2.45f && std::abs(locX) <= BoatHalfBeamFor("kapal_camp", locZ) * 0.90f && fp.y <= p.y + 2.85f) {
                return true;
            }
        }
        return false;
    }

    static bool IsSurfaceObj(const WorldObject& o) {
        return o.type == ObjType::Rock || o.type == ObjType::Ore || o.type == ObjType::Bush;
    }

    static float SurfaceObjRadius(const WorldObject& o) {
        return o.radius * (o.type == ObjType::Bush ? 0.98f : 0.96f) * o.scale + 0.24f;
    }

    static float ObjectTopSurface(const WorldObject& o, float x, float z) {
        if (!IsSurfaceObj(o)) return -1e9f;
        float dx = x - o.x, dz = z - o.z;
        float r = SurfaceObjRadius(o);
        float d2 = dx * dx + dz * dz;
        if (d2 > r * r) return -1e9f;
        float t = std::sqrt(d2) / std::max(0.05f, r);
        float peak = (o.type == ObjType::Ore ? 1.02f : (o.type == ObjType::Rock ? 0.94f : 0.92f)) * o.scale;
        return o.y + peak * (1.0f - 0.34f * t * t);
    }

    static float TentRoofY(const PlacedObj& p, float locX, float locZ) {
        if (locZ < -2.35f || locZ > 2.35f || std::abs(locX) > 1.88f) return -1e9f;
        return p.y + 2.08f * (1.0f - 0.56f * std::min(1.0f, std::abs(locX) / 1.88f));
    }

    float Ground(float x, float z, float curY) const {
        float h = H(x, z);
        float dk = BoatDeck(x, z);
        if (dk > -1e8f && curY >= dk - 0.95f) h = std::max(h, dk);
        // Solid walkable tops on rocks, ore nodes, and berry bushes (prevents sinking inside when jumping on top)
        int cx0 = int(std::floor(x / ChunkSize)), cz0 = int(std::floor(z / ChunkSize));
        for (int dz = -1; dz <= 1; ++dz) for (int dx = -1; dx <= 1; ++dx) {
            auto it = chunks.find(ChunkKey(cx0 + dx, cz0 + dz));
            if (it == chunks.end()) continue;
            for (const auto& o : it->second.objs) {
                float surf = ObjectTopSurface(o, x, z);
                if (surf > -1e8f && curY >= surf - 0.52f) h = std::max(h, surf);
            }
        }
        for (const auto& p : placed) {
            float sy = std::sin(p.ry), cy = std::cos(p.ry);
            float dx = x - p.x, dz = z - p.z;
            float locX = dx * cy - dz * sy, locZ = dx * sy + dz * cy;
            if (p.id == "perahu") {
                float roofY = p.y + 2.71f;
                if (std::abs(locX) < 1.18f && locZ > -2.55f && locZ < 0.08f && curY >= roofY - 0.45f) {
                    h = std::max(h, roofY);
                }
            } else if (p.id == "kapal_camp") {
                float roofY = p.y + 2.66f;
                if (std::abs(locX) < 1.06f && locZ > 1.02f && locZ < 2.42f && curY >= roofY - 0.45f) {
                    h = std::max(h, roofY);
                }
            } else if (p.id == "meja_kerja") {
                float topY = p.y + 0.98f;
                if (std::abs(locX) < 0.74f && std::abs(locZ) < 0.74f && curY >= topY - 0.46f) {
                    h = std::max(h, topY);
                }
            } else if (p.id == "tenda") {
                float roofY = TentRoofY(p, locX, locZ);
                if (roofY > -1e8f && curY >= roofY - 0.46f) {
                    h = std::max(h, roofY);
                }
            }
        }
        return h;
    }

    bool TentCover(float x, float z) const {
        for (const auto& p : placed) {
            if (p.id != "tenda") continue;
            float sy = std::sin(p.ry), cy = std::cos(p.ry);
            float dx = x - p.x, dz = z - p.z;
            if (std::abs(dx * cy - dz * sy) < 1.95f && std::abs(dx * sy + dz * cy) < 2.2f) return true;
        }
        return false;
    }

    static float TreeShadeRadius(const WorldObject& o) {
        if (o.type == ObjType::Tree || o.type == ObjType::Birch || o.type == ObjType::AutumnTree) return 3.85f * o.scale;
        if (o.type == ObjType::Pine) return 3.25f * o.scale;
        return 0.0f;
    }

    bool IsInSunlightShade(float x, float z) const {
        if (TentCover(x, z)) return true;
        int pcx = static_cast<int>(std::floor(x / ChunkSize));
        int pcz = static_cast<int>(std::floor(z / ChunkSize));
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                auto it = chunks.find(ChunkKey(pcx + dx, pcz + dz));
                if (it == chunks.end()) continue;
                for (const auto& o : it->second.objs) {
                    float sr = TreeShadeRadius(o);
                    if (sr <= 0.0f) continue;
                    float ox = o.x - x, oz = o.z - z;
                    if (ox * ox + oz * oz <= sr * sr) return true;
                }
            }
        }
        return false;
    }

    bool FindNearestShade(float x, float z, float maxDist, float& outX, float& outZ) const {
        float bestD2 = maxDist * maxDist;
        bool found = false;
        int pcx = static_cast<int>(std::floor(x / ChunkSize));
        int pcz = static_cast<int>(std::floor(z / ChunkSize));
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                auto it = chunks.find(ChunkKey(pcx + dx, pcz + dz));
                if (it == chunks.end()) continue;
                for (const auto& o : it->second.objs) {
                    float sr = TreeShadeRadius(o);
                    if (sr <= 0.0f) continue;
                    float ox = o.x - x, oz = o.z - z;
                    float d2 = ox * ox + oz * oz;
                    if (d2 < bestD2) {
                        bestD2 = d2;
                        outX = o.x;
                        outZ = o.z;
                        found = true;
                    }
                }
            }
        }
        for (const auto& p : placed) {
            if (p.id != "tenda") continue;
            float px = p.x - x, pz = p.z - z;
            float d2 = px * px + pz * pz;
            if (d2 < bestD2) {
                bestD2 = d2;
                outX = p.x;
                outZ = p.z;
                found = true;
            }
        }
        return found;
    }

    bool TentClose(float x, float z) const {
        for (const auto& p : placed) {
            if (p.id == "tenda" && (p.x - x)*(p.x - x) + (p.z - z)*(p.z - z) < 3.24f) return true;
            if (p.id == "kapal_camp") {
                Vec3 tp = CampTentWorld(p);
                if ((tp.x - x)*(tp.x - x) + (tp.z - z)*(tp.z - z) < 4.84f) return true;
            }
        }
        return false;
    }

    float TentNear(float x, float z) const {
        for (const auto& p : placed) {
            if (p.id == "tenda" && (p.x - x)*(p.x - x) + (p.z - z)*(p.z - z) < 12.96f) return 1.0f;
            if (p.id == "kapal_camp") {
                Vec3 tp = CampTentWorld(p);
                if ((tp.x - x)*(tp.x - x) + (tp.z - z)*(tp.z - z) < 12.96f) return 1.0f;
            }
        }
        return 0.0f;
    }

    float HeatNear(const Vec3& pos, const std::string& heldId) const {
        float h = 0.0f;
        for (const auto& p : placed) {
            if (p.id == "kapal_camp") {
                Vec3 fp = CampFireWorld(p), tp = CampTentWorld(p);
                if (!p.isOut) {
                    float dF = std::sqrt((fp.x - pos.x)*(fp.x - pos.x) + (fp.z - pos.z)*(fp.z - pos.z));
                    if (dF < 7.0f) h += 16.0f * std::pow(1.0f - dF / 7.0f, 1.2f);
                }
                float dT = std::sqrt((tp.x - pos.x)*(tp.x - pos.x) + (tp.z - pos.z)*(tp.z - pos.z));
                if (dT < 3.6f) h += 4.0f;
                continue;
            }
            float d = std::sqrt((p.x - pos.x)*(p.x - pos.x) + (p.z - pos.z)*(p.z - pos.z));
            if (p.id == "api" && !p.isOut && d < 7.0f) h += 16.0f * std::pow(1.0f - d / 7.0f, 1.2f);
            else if (p.id == "obor" && !p.isOut && d < 3.0f) h += 3.0f * (1.0f - d / 3.0f);
            else if (p.id == "lentera" && d < 3.5f) h += 3.5f * (1.0f - d / 3.5f);
            else if (p.id == "tenda" && d < 3.6f) h += 4.0f;
        }
        if (heldId == "obor") h += 1.5f;
        else if (heldId == "lentera") h += 1.8f;
        return h;
    }

    PlacedObj* NearFire(float x, float z, float maxDist, bool includeTorch = false) {
        PlacedObj* best = nullptr; float bd = maxDist;
        for (auto& p : placed) {
            if (p.id != "api" && p.id != "kapal_camp" && (!includeTorch || p.id != "obor")) continue;
            Vec3 fp = FireWorldPos(p);
            float d = std::sqrt((fp.x - x)*(fp.x - x) + (fp.z - z)*(fp.z - z));
            if (d < bd) { bd = d; best = &p; }
        }
        return best;
    }

    PlacedObj* NearBoat(const Vec3& pos) {
        PlacedObj* best = nullptr; float bd = 6.2f;
        for (auto& p : placed) {
            if (!IsBoat(p.id)) continue;
            float d = std::sqrt((p.x - pos.x)*(p.x - pos.x) + (p.z - pos.z)*(p.z - pos.z));
            if (p.hasCargo) {
                Vec3 cc = CargoCenterWorld(p);
                d = std::min(d, std::sqrt((cc.x - pos.x)*(cc.x - pos.x) + (cc.z - pos.z)*(cc.z - pos.z)));
            }
            if (d < bd) { bd = d; best = &p; }
        }
        return best;
    }

    bool CanOccupy(float nx, float nz, float y) const {
        int cx0 = int(std::floor(nx / ChunkSize)), cz0 = int(std::floor(nz / ChunkSize));
        for (int dz = -1; dz <= 1; ++dz) for (int dx = -1; dx <= 1; ++dx) {
            auto it = chunks.find(ChunkKey(cx0 + dx, cz0 + dz));
            if (it == chunks.end()) continue;
            for (const auto& o : it->second.objs) {
                if (o.radius <= 0.01f) continue;
                if (IsSurfaceObj(o)) {
                    float surf = ObjectTopSurface(o, nx, nz);
                    if (surf > -1e8f && y < surf - 0.42f) return false;
                } else {
                    float r = o.radius + 0.32f;
                    if ((nx - o.x)*(nx - o.x) + (nz - o.z)*(nz - o.z) < r * r) {
                        const ObjDef& def = GameData::Get().objects.at(int(o.type));
                        if (y < o.y + def.height * o.scale) return false;
                    }
                }
            }
        }
        for (const auto& p : placed) {
            if (p.id == "api") {
                if ((nx - p.x)*(nx - p.x) + (nz - p.z)*(nz - p.z) < 0.72f * 0.72f && y < p.y + 0.75f) return false;
            } else if (p.id == "obor") {
                if ((nx - p.x)*(nx - p.x) + (nz - p.z)*(nz - p.z) < 0.30f * 0.30f && y < p.y + 1.35f) return false;
            } else if (p.id == "lentera") {
                if ((nx - p.x)*(nx - p.x) + (nz - p.z)*(nz - p.z) < 0.28f * 0.28f && y < p.y + 0.60f) return false;
            } else if (p.id == "meja_kerja") {
                float sy = std::sin(p.ry), cy = std::cos(p.ry);
                float dx = nx - p.x, dz = nz - p.z;
                float locX = dx * cy - dz * sy, locZ = dx * sy + dz * cy;
                if (std::abs(locX) < 0.78f && std::abs(locZ) < 0.78f && y < p.y + 0.82f) return false;
            } else if (p.id == "tenda") {
                float sy = std::sin(p.ry), cy = std::cos(p.ry);
                float dx = nx - p.x, dz = nz - p.z;
                float locX = dx * cy - dz * sy, locZ = dx * sy + dz * cy;
                float roofY = TentRoofY(p, locX, locZ);
                if (roofY > -1e8f && y < roofY - 0.25f) {
                    if (locZ >= -2.35f && locZ <= 1.85f && std::abs(locX) >= 1.28f && std::abs(locX) <= 2.02f) return false; // side walls
                    if (locZ >= -2.42f && locZ <= -1.62f && std::abs(locX) <= 2.02f) return false; // back wall
                    if (locZ >= 1.45f && locZ <= 2.35f && std::abs(locX) >= 0.86f && std::abs(locX) <= 2.02f) return false; // front side flaps
                }
            } else if (IsBoat(p.id)) {
                float sy = std::sin(p.ry), cy = std::cos(p.ry);
                float dx = nx - p.x, dz = nz - p.z;
                float locX = dx * cy - dz * sy, locZ = dx * sy + dz * cy;
                float bowLim = (p.id == "kapal_camp") ? 4.90f : 4.75f;
                if (locZ >= -3.55f && locZ <= bowLim) {
                    float bm = BoatHalfBeamFor(p.id, locZ);
                    // Only block submerged divers well beneath the waterline/deck; let swimmers/jumpers climb smoothly up onto +0.57 deck!
                    if (y < p.y - 0.55f) {
                        if (std::abs(locX) <= bm + 0.24f) return false;
                    } else if (y >= p.y + 0.22f && y < p.y + 2.45f) {
                        if (p.id == "perahu") {
                            if (locZ >= -2.40f && locZ <= -0.20f && std::abs(locX) >= 0.66f && std::abs(locX) <= 0.96f) return false;
                            if (locZ >= -0.74f && locZ <= -0.22f && std::abs(locX) <= 0.86f) return false;
                            if (locZ >= -1.42f && locZ <= -0.92f && std::abs(locX) <= 0.34f && y < p.y + 1.75f) return false;
                            if (std::abs(locX) < 0.52f && locZ > 0.34f && locZ < 1.26f && y < p.y + 0.96f) return false;
                            if (std::hypot(locX, locZ - 1.60f) < 0.26f) return false;
                        } else {
                            // Kapal Camp interior fixtures (forward windshield/console, captain seat, port tent wall, workbench, firepit)
                            if (locZ >= 1.80f && locZ <= 2.40f && std::abs(locX) <= 0.96f) return false;
                            if (locZ >= 1.24f && locZ <= 1.66f && std::abs(locX) <= 0.30f && y < p.y + 1.65f) return false;
                            if (locX >= -1.52f && locX <= -0.35f && locZ >= -2.35f && locZ <= -0.35f && y < p.y + 2.00f) return false;
                            if (std::abs(locX - 1.05f) < 0.46f && std::abs(locZ - 0.15f) < 0.46f && y < p.y + 1.48f) return false;
                            if (std::hypot(locX - 0.96f, locZ + 2.02f) < 0.48f && y < p.y + 1.25f) return false;
                            if (std::hypot(locX, locZ - 3.35f) < 0.22f) return false;
                        }
                    }
                } else if (p.hasCargo) {
                    float cx0, cy0, cz0, cry, cpitch, croll;
                    CargoAnchor(p, cx0, cy0, cz0, cry, cpitch, croll);
                    float csy = std::sin(cry), ccy = std::cos(cry);
                    float cdx = nx - cx0, cdz = nz - cz0;
                    float cLocX = cdx * ccy - cdz * csy, cLocZ = cdx * csy + cdz * ccy;
                    if (cLocZ >= -4.65f && cLocZ <= -0.65f) {
                        if (y < cy0 - 0.55f) {
                            if (std::abs(cLocX) <= 1.48f) return false;
                        } else if (y >= cy0 + 0.22f && y < cy0 + 1.22f) {
                            if (std::abs(cLocX) >= 1.18f && std::abs(cLocX) <= 1.48f) return false;
                            if (cLocZ <= -4.27f && std::abs(cLocX) <= 1.48f) return false;
                            if (cLocZ >= -0.93f && std::abs(cLocX) >= 0.66f && std::abs(cLocX) <= 1.48f) return false;
                        }
                    }
                }
            }
        }
        return true;
    }

    // Emergency radial push-out so player can never become trapped inside an obstacle or placement
    void PushOut(float& x, float& z, float y) const {
        for (int pass = 0; pass < 2; ++pass) {
            int cx0 = int(std::floor(x / ChunkSize)), cz0 = int(std::floor(z / ChunkSize));
            for (int dz = -1; dz <= 1; ++dz) for (int dx = -1; dx <= 1; ++dx) {
                auto it = chunks.find(ChunkKey(cx0 + dx, cz0 + dz));
                if (it == chunks.end()) continue;
                for (const auto& o : it->second.objs) {
                    if (o.radius <= 0.01f) continue;
                    float r = 0.0f;
                    if (IsSurfaceObj(o)) {
                        float surf = ObjectTopSurface(o, x, z);
                        if (surf <= -1e8f || y >= surf - 0.42f) continue;
                        r = SurfaceObjRadius(o);
                    } else {
                        const ObjDef& def = GameData::Get().objects.at(int(o.type));
                        if (y >= o.y + def.height * o.scale) continue;
                        r = o.radius + 0.34f;
                    }
                    float ox = x - o.x, oz = z - o.z;
                    float d2 = ox * ox + oz * oz;
                    if (d2 < r * r) {
                        float d = std::sqrt(d2);
                        if (d < 0.001f) { ox = 1.0f; oz = 0.0f; d = 1.0f; }
                        float push = (r + 0.03f) / d;
                        x = o.x + ox * push;
                        z = o.z + oz * push;
                    }
                }
            }
            for (const auto& p : placed) {
                if (p.id == "api" || p.id == "obor" || p.id == "lentera" || p.id == "meja_kerja") {
                    float minR = (p.id == "api") ? 0.75f : (p.id == "obor" ? 0.33f : (p.id == "lentera" ? 0.28f : 0.86f));
                    float maxH = (p.id == "api") ? 0.75f : (p.id == "obor" ? 1.35f : (p.id == "lentera" ? 0.60f : 0.82f));
                    if (y >= p.y + maxH) continue;
                    float ox = x - p.x, oz = z - p.z;
                    float d2 = ox * ox + oz * oz;
                    if (d2 < minR * minR) {
                        float d = std::sqrt(d2);
                        if (d < 0.001f) { ox = 0.0f; oz = 1.0f; d = 1.0f; }
                        x = p.x + ox * (minR + 0.03f) / d;
                        z = p.z + oz * (minR + 0.03f) / d;
                    }
                } else if (p.id == "tenda") {
                    float sy = std::sin(p.ry), cy = std::cos(p.ry);
                    float dx = x - p.x, dz = z - p.z;
                    float locX = dx * cy - dz * sy, locZ = dx * sy + dz * cy;
                    float roofY = TentRoofY(p, locX, locZ);
                    if (roofY > -1e8f && y < roofY - 0.25f) {
                        bool inSide = (locZ >= -2.35f && locZ <= 1.85f && std::abs(locX) >= 1.28f && std::abs(locX) <= 2.02f);
                        bool inBack = (locZ >= -2.42f && locZ <= -1.62f && std::abs(locX) <= 2.02f);
                        bool inFlap = (locZ >= 1.45f && locZ <= 2.35f && std::abs(locX) >= 0.86f && std::abs(locX) <= 2.02f);
                        if (inSide || inBack || inFlap) {
                            if (inBack && locZ > -1.85f && std::abs(locX) < 1.25f) locZ = -1.60f;
                            else if (inBack) locZ = -2.46f;
                            else if (inFlap && std::abs(locX) < 1.10f) locX = (locX >= 0 ? 0.82f : -0.82f);
                            else if (inSide && std::abs(locX) < 1.45f) locX = (locX >= 0 ? 1.24f : -1.24f);
                            else locX = (locX >= 0 ? 2.06f : -2.06f);
                            x = p.x + locX * cy + locZ * sy;
                            z = p.z - locX * sy + locZ * cy;
                        }
                    }
                } else if (IsBoat(p.id)) {
                    float sy = std::sin(p.ry), cy = std::cos(p.ry);
                    float dx = x - p.x, dz = z - p.z;
                    float locX = dx * cy - dz * sy, locZ = dx * sy + dz * cy;
                    float bowLim = (p.id == "kapal_camp") ? 4.90f : 4.75f;
                    // CRITICAL FIX: Deck is at p.y + 0.57f! Only push deep divers out below p.y - 0.35f so standing on deck / dismounting never ejects player!
                    if (locZ >= -3.55f && locZ <= bowLim && y < p.y - 0.35f) {
                        float bm = BoatHalfBeamFor(p.id, locZ);
                        if (std::abs(locX) <= bm + 0.24f) {
                            locX = (locX >= 0.0f) ? (bm + 0.28f) : -(bm + 0.28f);
                            x = p.x + locX * cy + locZ * sy;
                            z = p.z - locX * sy + locZ * cy;
                        }
                    } else if (p.hasCargo) {
                        float cx0, cy0, cz0, cry, cpitch, croll;
                        CargoAnchor(p, cx0, cy0, cz0, cry, cpitch, croll);
                        float csy = std::sin(cry), ccy = std::cos(cry);
                        float cdx = x - cx0, cdz = z - cz0;
                        float cLocX = cdx * ccy - cdz * csy, cLocZ = cdx * csy + cdz * ccy;
                        if (cLocZ >= -4.65f && cLocZ <= -0.65f && y < cy0 - 0.35f && std::abs(cLocX) <= 1.48f) {
                            cLocX = (cLocX >= 0.0f) ? 1.52f : -1.52f;
                            x = cx0 + cLocX * ccy + cLocZ * csy;
                            z = cz0 - cLocX * csy + cLocZ * ccy;
                        }
                    }
                }
            }
        }
    }

    bool IsBoatClear(int selfIdx, float bx, float bz, float bry, float boatY, std::string& outReason) const {
        float sy = std::sin(bry), cy = std::cos(bry);
        bool isCamp = (selfIdx >= 0 && selfIdx < int(placed.size()) && placed[selfIdx].id == "kapal_camp");
        float wS = isCamp ? 1.32f : 1.0f;
        static const float pts[18][2] = {
            { 0.0f,  4.75f}, {-0.65f,  3.3f}, { 0.65f,  3.3f},
            {-1.18f,  1.8f}, { 1.18f,  1.8f}, {-1.38f,  0.2f},
            { 1.38f,  0.2f}, {-1.34f, -1.6f}, { 1.34f, -1.6f},
            {-1.18f, -3.45f}, { 1.18f, -3.45f}, { 0.0f, -3.50f}, { 0.0f, 0.0f},
            {-1.40f, -4.45f}, { 1.40f, -4.45f}, {-1.40f, -8.12f}, { 1.40f, -8.12f}, { 0.0f, -8.20f}
        };
        float relCargoYaw = 0.0f;
        if (selfIdx >= 0 && selfIdx < int(placed.size()) && placed[selfIdx].hasCargo && placed[selfIdx].cargo.init) {
            relCargoYaw = WrapAngle(placed[selfIdx].cargo.ry - placed[selfIdx].ry);
        }
        float csyTest = std::sin(bry + relCargoYaw), ccyTest = std::cos(bry + relCargoYaw);
        float cPinX = bx - sy * 3.55f, cPinZ = bz - cy * 3.55f;
        int ptCount = (selfIdx >= 0 && selfIdx < int(placed.size()) && placed[selfIdx].hasCargo) ? 18 : 13;
        for (int pi = 0; pi < ptCount; ++pi) {
            float lpx = (pi < 13 ? pts[pi][0] * wS : pts[pi][0]);
            float lpz = pts[pi][1];
            float wx, wz;
            if (pi < 13) {
                wx = bx + sy * lpz + cy * lpx;
                wz = bz + cy * lpz - sy * lpx;
            } else {
                float clz = lpz + 3.55f;
                wx = cPinX + csyTest * clz + ccyTest * lpx;
                wz = cPinZ + ccyTest * clz - csyTest * lpx;
            }
            if (H(wx, wz) >= -0.45f) { outReason = "Kandas! Ada daratan"; return false; }

            int pcx = int(std::floor(wx / ChunkSize)), pcz = int(std::floor(wz / ChunkSize));
            for (int dz = -1; dz <= 1; ++dz) for (int dx = -1; dx <= 1; ++dx) {
                auto it = chunks.find(ChunkKey(pcx + dx, pcz + dz));
                if (it == chunks.end()) continue;
                for (const auto& o : it->second.objs) {
                    if (o.radius <= 0.01f) continue;
                    float r = o.radius + 0.38f;
                    if ((wx - o.x)*(wx - o.x) + (wz - o.z)*(wz - o.z) < r * r && boatY < o.y + 3.5f) {
                        outReason = "Menabrak batu atau pohon!";
                        return false;
                    }
                }
            }
            for (int j = 0; j < int(placed.size()); ++j) {
                if (j == selfIdx) continue;
                const auto& p = placed[j];
                if (p.parentBoatIdx == selfIdx) continue;
                if (IsBoat(p.id)) {
                    float osy = std::sin(p.ry), ocy = std::cos(p.ry);
                    float pdx = wx - p.x, pdz = wz - p.z;
                    float lx = pdx * ocy - pdz * osy, lz = pdx * osy + pdz * ocy;
                    if (lz >= -3.55f && lz <= 4.90f && std::abs(lx) <= BoatHalfBeamFor(p.id, lz) + 0.25f) {
                        outReason = "Menabrak kapal lain!";
                        return false;
                    }
                    if (p.hasCargo) {
                        float cx0, cy0, cz0, cry, cpitch, croll;
                        CargoAnchor(p, cx0, cy0, cz0, cry, cpitch, croll);
                        float csy = std::sin(cry), ccy = std::cos(cry);
                        float cdx = wx - cx0, cdz = wz - cz0;
                        float clx = cdx * ccy - cdz * csy, clz = cdx * csy + cdz * ccy;
                        if (clz >= -4.67f && clz <= -0.63f && std::abs(clx) <= 1.50f) {
                            outReason = "Menabrak kargo kapal!";
                            return false;
                        }
                    }
                } else {
                    float rr = (p.id == "tenda" ? 2.4f : 0.9f);
                    if ((wx - p.x)*(wx - p.x) + (wz - p.z)*(wz - p.z) < rr * rr) {
                        outReason = "Menabrak bangunan!";
                        return false;
                    }
                }
            }
        }
        return true;
    }

    struct HitchAnchor { bool found = false; Vec3 pos{}; std::string objKey; std::string label; };
    HitchAnchor FindNearestHitchAnchor(float px, float pz, float maxDist = 3.8f) const {
        HitchAnchor best;
        float bestD2 = maxDist * maxDist;
        int pcx = int(std::floor(px / ChunkSize)), pcz = int(std::floor(pz / ChunkSize));
        for (int dz = -1; dz <= 1; ++dz) for (int dx = -1; dx <= 1; ++dx) {
            auto it = chunks.find(ChunkKey(pcx + dx, pcz + dz));
            if (it == chunks.end()) continue;
            for (const auto& o : it->second.objs) {
                if (o.type == ObjType::Grass) continue;
                float d2 = (o.x - px)*(o.x - px) + (o.z - pz)*(o.z - pz);
                if (d2 < bestD2) {
                    bestD2 = d2;
                    best.found = true;
                    best.objKey = o.key;
                    float hOff = (o.type == ObjType::Rock || o.type == ObjType::Ore || o.type == ObjType::Bush) ? 0.55f * o.scale : 1.05f;
                    best.pos = {o.x, o.y + hOff, o.z};
                    best.label = (o.type == ObjType::Rock || o.type == ObjType::Ore) ? "Batu"
                               : (o.type == ObjType::Bush ? "Semak" : (o.type == ObjType::Cactus ? "Kaktus" : "Pohon"));
                }
            }
        }
        for (const auto& p : placed) {
            if (IsBoat(p.id)) continue;
            float d2 = (p.x - px)*(p.x - px) + (p.z - pz)*(p.z - pz);
            if (d2 < bestD2) {
                bestD2 = d2;
                best.found = true;
                best.objKey.clear();
                best.pos = {p.x, p.y + (p.id == "tenda" ? 0.9f : 0.72f), p.z};
                const ItemDef* def = GameData::Get().FindItem(p.id);
                best.label = def ? def->name : "Benda";
            }
        }
        return best;
    }

    void UpdateChunks(float px, float pz, int viewRadius, bool immediate) {
        int pcx = int(std::floor(px / ChunkSize)), pcz = int(std::floor(pz / ChunkSize));
        for (auto it = chunks.begin(); it != chunks.end();) {
            if (std::abs(it->second.cx - pcx) > viewRadius + 1 || std::abs(it->second.cz - pcz) > viewRadius + 1) {
                it->second.mesh.Destroy();
                it = chunks.erase(it);
            } else ++it;
        }
        int built = 0;
        for (int r = 0; r <= viewRadius; ++r) {
            for (int dz = -r; dz <= r; ++dz) {
                for (int dx = -r; dx <= r; ++dx) {
                    if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
                    int cx = pcx + dx, cz = pcz + dz;
                    int64_t key = ChunkKey(cx, cz);
                    if (chunks.find(key) == chunks.end()) {
                        Chunk ch;
                        ch.cx = cx; ch.cz = cz;
                        BuildTerrainChunkMesh(cx, cz, seed, ch.mesh);
                        PopulateChunkObjects(ch);
                        chunks[key] = std::move(ch);
                        if (!immediate && ++built >= 2) return;
                    }
                }
            }
        }
    }

    WorldObject* FindTarget(const Vec3& pos, const Vec2& forward, Chunk** outChunk = nullptr) {
        WorldObject* best = nullptr; float bestScore = 1e9f;
        int pcx = int(std::floor(pos.x / ChunkSize)), pcz = int(std::floor(pos.z / ChunkSize));
        for (int dz = -1; dz <= 1; ++dz) for (int dx = -1; dx <= 1; ++dx) {
            auto it = chunks.find(ChunkKey(pcx + dx, pcz + dz));
            if (it == chunks.end()) continue;
            for (auto& o : it->second.objs) {
                float ddx = o.x - pos.x, ddz = o.z - pos.z;
                float d = std::sqrt(ddx * ddx + ddz * ddz);
                if (d > 3.6f) continue;
                float dot = (d < 0.3f) ? 1.0f : (ddx * forward.x + ddz * forward.y) / d;
                if (d > 1.0f && dot < 0.25f) continue;
                float sc = d - dot * 1.4f;
                if (sc < bestScore) { bestScore = sc; best = &o; if (outChunk) *outChunk = &it->second; }
            }
        }
        return best;
    }

    void SpawnDrop(const std::string& id, int n, const Vec3& pos, const Vec3& vel, float pd = 0.5f) {
        if (n <= 0) return;
        if (drops.size() >= 120) drops.erase(drops.begin());
        drops.push_back({id, n, pos, vel, 0.0f, 0.0f, pd, rng.Next() * kTau, false});
    }

    static float Footprint(const std::string& id) { return id == "tenda" ? 5.0f : 1.0f; }

    float PlY(const std::string& id, float x, float z) const {
        if (IsBoat(id)) return -0.9f;
        if (CanPlaceOnBoat(id)) {
            float dk = BoatDeck(x, z);
            if (dk > -1e8f) return dk;
        }
        if (id == "tenda") {
            float mn = 1e9f;
            float pts[5][2] = {{0,0},{-1.9f,-1.9f},{1.9f,-1.9f},{-1.9f,1.9f},{1.9f,1.9f}};
            for (auto& pt : pts) mn = std::min(mn, H(x + pt[0], z + pt[1]));
            return std::max(0.0f, mn) - 0.03f;
        }
        return std::max(0.0f, H(x, z));
    }

    std::string PlacementFailReason(float x, float z, const std::string& id, float ry) const {
        if (id == "kargo_kapal") {
            return "Dekati bagian belakang Perahu atau Kapal Camp untuk memasang Kargo!";
        }
        if (IsBoat(id)) {
            float sy = std::sin(ry), cy = std::cos(ry);
            float along[6] = {-3.6f,-1.8f,0,1.8f,3.6f,4.9f};
            for (float a : along) if (H(x + sy * a, z + cy * a) > -0.5f) return "Kapal harus diletakkan di air dalam";
            float sdOff = (id == "kapal_camp") ? 1.80f : 1.4f;
            float side[2] = {-sdOff, sdOff};
            for (float sd : side) if (H(x + cy * sd, z - sy * sd) > -0.5f) return "Terlalu dekat daratan";
            for (const auto& p : placed) if ((p.x - x)*(p.x - x) + (p.z - z)*(p.z - z) < 72.0f) return "Terlalu dekat bangunan lain";
            return "";
        }
        {
            bool onC = false; Vec3 loc{}; float dkY = 0.0f;
            int bi = FindBoatUnder(x, z, onC, loc, dkY);
            if (bi >= 0) {
                if (!CanPlaceOnBoat(id)) {
                    return (id == "tenda") ? "Tenda terlalu besar untuk dek kapal (pakai Kapal Camp)" : "Benda ini tidak bisa ditaruh di kapal";
                }
                const PlacedObj& b = placed[bi];
                bool small = (id == "obor" || id == "lentera");
                if (!onC) {
                    float bm = BoatHalfBeamFor(b.id, loc.z);
                    float margin = small ? 0.14f : 0.42f;
                    float maxBow = (b.id == "kapal_camp") ? 4.05f : 3.90f;
                    if (std::abs(loc.x) > std::max(0.18f, bm - margin) || loc.z < -3.22f || loc.z > maxBow) {
                        return "Terlalu dekat tepi dek kapal";
                    }
                    if (b.id == "perahu") {
                        if (std::hypot(loc.x, loc.z + 1.03f) < (small ? 0.46f : 0.86f)) return "Terlalu dekat kemudi kapal";
                        if (!small && std::abs(loc.x) < 0.88f && loc.z > -0.78f && loc.z < 1.32f) return "Terhalang kabin perahu";
                    } else if (b.id == "kapal_camp") {
                        if (std::hypot(loc.x, loc.z - 1.50f) < (small ? 0.46f : 0.82f)) return "Terlalu dekat kemudi kapal";
                        if (!small) {
                            if (loc.x < -0.25f && loc.z > -2.55f && loc.z < -0.25f) return "Terhalang tenda kapal";
                            if (std::hypot(loc.x - 1.05f, loc.z - 0.15f) < 0.80f) return "Terhalang meja kerja kapal";
                            if (std::hypot(loc.x - 0.96f, loc.z + 2.02f) < 0.80f) return "Terhalang api unggun kapal";
                            if (std::abs(loc.x) < 1.02f && loc.z > 1.75f && loc.z < 2.55f) return "Terhalang konsol kapal";
                        }
                    }
                } else {
                    float margin = small ? 0.14f : 0.42f;
                    if (loc.z > -0.82f || loc.z < -4.35f + (small ? 0.0f : 0.32f) || std::abs(loc.x) > 1.24f - (small ? 0.0f : margin)) {
                        return "Terlalu dekat tepi kargo kapal";
                    }
                }
                for (const auto& p : placed) {
                    if (IsBoat(p.id)) continue;
                    bool pSmall = (p.id == "obor" || p.id == "lentera");
                    float minD = (small && pSmall) ? 0.26f : (small || pSmall ? 0.56f : 0.92f);
                    if ((p.x - x)*(p.x - x) + (p.z - z)*(p.z - z) < minD * minD) return "Terlalu dekat benda lain";
                }
                return "";
            }
        }
        float n = Footprint(id), hw = n * 0.45f;
        float pts[5][2] = {{0,0},{-hw,-hw},{hw,-hw},{-hw,hw},{hw,hw}};
        float mn = 1e9f, mx = -1e9f;
        for (auto& pt : pts) {
            float h = H(x + pt[0], z + pt[1]);
            if (h < 0.35f) return "Terlalu dekat air";
            mn = std::min(mn, h); mx = std::max(mx, h);
        }
        if (mx - mn > (id == "tenda" ? 1.55f : 0.70f)) return "Tanah terlalu miring";
        float r = id == "tenda" ? 2.15f : 0.55f;
        for (const auto& kv : chunks) {
            for (const auto& o : kv.second.objs) {
                if (o.radius <= 0.01f) continue; // Ignore non-blocking grass tufts
                if ((o.x - x)*(o.x - x) + (o.z - z)*(o.z - z) < (r + o.radius)*(r + o.radius)) return "Terhalang pohon atau batu";
            }
        }
        for (const auto& p : placed) {
            if (IsBoat(p.id)) continue;
            float mm = (Footprint(p.id) + n) * 0.5f - 0.02f;
            if (std::abs(p.x - x) < mm && std::abs(p.z - z) < mm) return "Terhalang bangunan lain";
        }
        return "";
    }

    bool ValidPlacement(float x, float z, const std::string& id, float ry) const {
        return PlacementFailReason(x, z, id, ry).empty();
    }

    void ClearGrassNear(float x, float z, float radius) {
        float r2 = radius * radius;
        for (auto& kv : chunks) {
            auto& objs = kv.second.objs;
            for (int i = int(objs.size()) - 1; i >= 0; --i) {
                if (objs[i].type == ObjType::Grass &&
                    (objs[i].x - x)*(objs[i].x - x) + (objs[i].z - z)*(objs[i].z - z) < r2) {
                    removed.insert(objs[i].key);
                    objs.erase(objs.begin() + i);
                }
            }
        }
    }

    void UpdateGhost(const std::string& heldId, const Vec3& pos, const Vec2& fwd, float ry) {
        const ItemDef* it = GameData::Get().FindItem(heldId);
        if (!it || it->kind != ItemKind::Put) { ghostId.clear(); ghostValid = false; return; }
        ghostId = heldId;
        if (heldId == "kargo_kapal") {
            int bestBi = -1; float bd2 = 72.25f;
            for (int i = 0; i < int(placed.size()); ++i) {
                const auto& p = placed[i];
                if (!IsBoat(p.id) || p.hasCargo) continue;
                float sy = std::sin(p.ry), cy = std::cos(p.ry);
                float cx = p.x - sy * 3.0f, cz = p.z - cy * 3.0f;
                float d2 = std::min((p.x - pos.x)*(p.x - pos.x) + (p.z - pos.z)*(p.z - pos.z),
                                    (cx - pos.x)*(cx - pos.x) + (cz - pos.z)*(cz - pos.z));
                if (d2 < bd2) { bd2 = d2; bestBi = i; }
            }
            if (bestBi >= 0) {
                const auto& b = placed[bestBi];
                float sy = std::sin(b.ry), cy = std::cos(b.ry);
                ghostPos = {b.x - sy * 3.55f, b.y, b.z - cy * 3.55f};
                ghostRotY = b.ry;
                ghostValid = true;
            } else {
                ghostPos = {pos.x + fwd.x * 4.5f, -0.9f, pos.z + fwd.y * 4.5f};
                ghostRotY = ry;
                ghostValid = false;
            }
            return;
        }
        if (IsBoat(heldId)) {
            ghostPos = {pos.x + fwd.x * 5.8f, -0.9f, pos.z + fwd.y * 5.8f};
            ghostRotY = ry;
        } else {
            float dd = (heldId == "tenda") ? 4.8f : 2.15f;
            float tx = pos.x + fwd.x * dd, tz = pos.z + fwd.y * dd;
            bool onC = false; Vec3 loc{}; float dkY = 0.0f;
            int bi = FindBoatUnder(tx, tz, onC, loc, dkY);
            if (bi >= 0) {
                const PlacedObj& b = placed[bi];
                float parentYaw = (onC && b.cargo.init) ? b.cargo.ry : b.ry;
                float q = kPi * 0.5f;
                ghostPos = {tx, dkY, tz};
                ghostRotY = parentYaw + std::round(WrapAngle(ry - parentYaw) / q) * q;
            } else {
                float gx = std::floor(tx) + 0.5f, gz = std::floor(tz) + 0.5f;
                ghostPos = {gx, PlY(heldId, gx, gz), gz};
                float q = kPi * 0.5f;
                ghostRotY = std::round((heldId == "tenda" ? ry + kPi : ry) / q) * q;
            }
        }
        ghostValid = ValidPlacement(ghostPos.x, ghostPos.z, heldId, ghostRotY);
    }

    void StepVisuals(float dt, float now, float rainX, const Vec3& playerPos, std::string& outFireFeed) {
        for (auto& kv : chunks) {
            for (auto& o : kv.second.objs) {
                if (std::abs(o.shakeRot) > 0.2f) {
                    o.shakeRot *= std::exp(-dt * 12.0f);
                    if (std::abs(o.shakeRot) < 0.4f) o.shakeRot = 0;
                }
            }
        }
        for (auto& p : placed) {
            if (p.id != "api" && p.id != "obor" && p.id != "kapal_camp") continue;
            Vec3 fp = FireWorldPos(p);
            bool sheltered = IsPointSheltered(fp);
            float waterY = -0.35f + WaterSystem::WaveHeightWorld(fp.x, fp.z, now, seed);
            bool isBoatSurface = (p.id == "kapal_camp") || (p.parentBoatIdx >= 0);
            bool inWater = !isBoatSurface && (fp.y < waterY + 0.06f);
            bool near = (fp.x - playerPos.x)*(fp.x - playerPos.x) + (fp.z - playerPos.z)*(fp.z - playerPos.z) < 625.0f;
            if (inWater) {
                if (!p.isOut) {
                    p.isOut = true; p.fuel = 0.0f; p.dw = 1.2f; p.wt = 20.0f;
                    if (near) outFireFeed = (p.id == "obor") ? "Obor padam terkena air!" : "Api unggun padam terkena air!";
                }
                continue;
            }
            if (p.id == "api" || p.id == "kapal_camp") {
                float ex = rainX * (sheltered ? 0.10f : 1.0f);
                p.dw = Clamp(p.dw + (ex > 0.05f ? dt * ex / 7.5f : -dt / 30.0f), 0.0f, 1.2f);
                if (!p.isOut) {
                    p.fuel -= dt / 380.0f * (1.0f + 5.0f * ex) + dt / 24.0f * ex;
                    float lim = 0.45f + 0.45f * std::min(1.0f, p.fuel * 2.0f);
                    if (p.fuel <= 0.0f || p.dw >= lim) {
                        bool wet = p.dw >= lim && ex > 0.05f;
                        p.fuel = 0; p.isOut = true;
                        if (near) outFireFeed = wet ? "Api unggun padam diguyur hujan!" : "Api unggun padam. Nyalakan lagi dengan kayu";
                    }
                }
            } else {
                float wx = rainX * (sheltered ? 0.08f : 1.0f);
                p.wt = Clamp(p.wt + (wx > 0.35f ? dt * (0.8f + wx) : -dt * 0.45f), 0.0f, 12.0f);
                if (!p.isOut && p.wt >= 6.0f) {
                    p.isOut = true; p.fuel = 0.0f;
                    if (near) outFireFeed = "Obor padam diguyur hujan!";
                }
            }
            if (!p.isOut && (fp.x - playerPos.x)*(fp.x - playerPos.x) + (fp.z - playerPos.z)*(fp.z - playerPos.z) < 1600.0f) {
                if ((p.id == "api" || p.id == "kapal_camp") && rng.Next() < dt * 10.0f && embers.size() < 48) {
                    embers.push_back({{fp.x + (rng.Next()-0.5f)*0.32f, fp.y + 0.55f, fp.z + (rng.Next()-0.5f)*0.32f},
                                      {(rng.Next()-0.5f)*0.5f, 0.8f + rng.Next()*0.8f, (rng.Next()-0.5f)*0.5f}, 0, 1.1f, 0.08f, {1, 0.65f, 0.15f, 1}});
                }
                if ((p.id == "api" || p.id == "kapal_camp") && rng.Next() < dt * 2.5f && smoke.size() < 28) {
                    smoke.push_back({{fp.x + (rng.Next()-0.5f)*0.2f, fp.y + 1.05f, fp.z + (rng.Next()-0.5f)*0.2f},
                                     {(rng.Next()-0.5f)*0.25f, 0.65f + rng.Next()*0.3f, (rng.Next()-0.5f)*0.25f}, 0, 2.8f, 0.35f, {0.72f, 0.72f, 0.76f, 0.4f}});
                }
            }
        }
        auto stepP = [&](std::vector<Particle>& list) {
            for (int i = int(list.size()) - 1; i >= 0; --i) {
                list[i].age += dt;
                list[i].pos += list[i].vel * dt;
                if (list[i].age >= list[i].life) list.erase(list.begin() + i);
            }
        };
        stepP(embers);
        stepP(smoke);
        for (int i = int(arrowTraces.size()) - 1; i >= 0; --i) {
            arrowTraces[i].age += dt;
            if (arrowTraces[i].age >= arrowTraces[i].life) {
                arrowTraces.erase(arrowTraces.begin() + i);
            }
        }
    }

    void FillPointLights(const Vec3& refPos, Vec4 outPts[12], Vec3 outCols[12], const Vec3* heldLightPos = nullptr, float heldLightPower = 0.0f,
                         const Vec3* fxLightPos = nullptr, const Vec3* fxLightCol = nullptr, float fxLightPower = 0.0f) const {
        for (int i = 0; i < 12; ++i) { outPts[i] = {0,0,0,0}; outCols[i] = {0,0,0}; }
        struct Cand { float d2; Vec4 pt; Vec3 col; };
        std::vector<Cand> cands;
        if (heldLightPos && heldLightPower > 0.05f) {
            cands.push_back({0.0f, {heldLightPos->x, heldLightPos->y, heldLightPos->z, heldLightPower}, {1.0f, 0.78f, 0.36f}});
        }
        if (fxLightPos && fxLightCol && fxLightPower > 0.05f) {
            cands.push_back({0.0f, {fxLightPos->x, fxLightPos->y, fxLightPos->z, fxLightPower}, *fxLightCol});
        }
        for (const auto& p : placed) {
            bool isLantern = (p.id == "lentera");
            if (!isLantern && p.isOut) continue;
            if (p.id != "api" && p.id != "kapal_camp" && p.id != "obor" && !isLantern) continue;
            Vec3 lp = (p.id == "kapal_camp") ? CampFireWorld(p) : Vec3{p.x, p.y, p.z};
            float d2 = (lp.x - refPos.x)*(lp.x - refPos.x) + (lp.z - refPos.z)*(lp.z - refPos.z);
            if (d2 > 3600.0f) continue; // Keep placed lights active up to 60m away across the island/water!
            bool isFire = (p.id == "api" || p.id == "kapal_camp");
            float I = isLantern ? 2.45f : (isFire ? 2.70f * (0.45f + 0.55f * p.fuel) : 2.15f);
            Vec3 col = isFire ? Vec3{1.0f, 0.58f, 0.20f} : (isLantern ? Vec3{1.0f, 0.82f, 0.40f} : Vec3{1.0f, 0.72f, 0.32f});
            cands.push_back({d2, {lp.x, lp.y + (isFire ? 0.95f : isLantern ? 0.38f : 1.48f), lp.z, I}, col});
        }
        std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.d2 < b.d2; });
        int nOut = std::min(12, int(cands.size()));
        for (int i = 0; i < nOut; ++i) {
            // Damp overlapping clustered torches/lanterns so closely stacked lights pool warmly without stacking linearly
            int nearCnt = 0;
            for (int j = 0; j < i; ++j) {
                Vec3 d = Vec3{cands[i].pt.x - outPts[j].x, cands[i].pt.y - outPts[j].y, cands[i].pt.z - outPts[j].z};
                if (d.LenSq() < 6.76f) ++nearCnt;
            }
            outPts[i] = cands[i].pt;
            if (nearCnt > 0) outPts[i].w *= 1.0f / (1.0f + float(nearCnt) * 0.72f);
            outCols[i] = cands[i].col;
        }
    }

private:
    Mulberry rng{5151u};

    void PopulateChunkObjects(Chunk& ch) {
        const GameData& gd = GameData::Get();
        float ox = ch.cx * ChunkSize, oz = ch.cz * ChunkSize;
        int treeCnt = 0;
        for (int j = 0; j < 12; ++j) {
            uint32_t cellSeed = seed ^ (uint32_t(ch.cx) * 73856093u) ^ (uint32_t(ch.cz) * 19349663u) ^ (uint32_t(j) * 83492791u);
            Mulberry mr(cellSeed);
            float lx = mr.Next() * ChunkSize, lz = mr.Next() * ChunkSize;
            float wx = ox + lx, wz = oz + lz;
            TerrainInfo inf = WorldGen::Info(wx, wz, seed);
            if (inf.h < 0.45f) continue;
            ObjType ot;
            if (!gd.PickSpawn(inf.biome, mr.Next(), ot)) continue;
            const ObjDef& def = gd.objects.at(int(ot));
            if (def.tree) {
                if (treeCnt >= 3) continue;
                bool crowded = false;
                for (const auto& prev : ch.objs) {
                    const ObjDef& pdef = gd.objects.at(int(prev.type));
                    float dx = prev.x - wx, dz = prev.z - wz;
                    float minD = pdef.tree ? 5.8f : 2.1f;
                    if (dx * dx + dz * dz < minD * minD) { crowded = true; break; }
                }
                if (crowded) continue;
            }
            std::string key = std::to_string(ch.cx) + "," + std::to_string(ch.cz) + "," + std::to_string(j);
            if (removed.find(key) != removed.end()) continue;
            WorldObject o;
            o.key = key; o.type = ot; o.x = wx; o.y = inf.h - 0.05f; o.z = wz;
            o.scale = def.tree ? (0.92f + mr.Next() * 0.36f) : (0.85f + mr.Next() * 0.45f);
            o.rotY = mr.Next() * kTau;
            o.radius = def.radius * o.scale;
            o.hp = def.hp;
            o.variant = mr.RangeInt(0, std::max(1, def.variants));
            ch.objs.push_back(std::move(o));
            if (def.tree) ++treeCnt;
        }
    }
};

/// Returns true if (mx, mz) is inside an active bright light source (held obor/lentera, or placed burning obor/lentera/api/kapal_camp).
inline bool FindBrightLightSource(const World& world, float mx, float mz,
                                  const Vec3& heldLightPos, bool hasHeldLight, float heldBaseR,
                                  float extraR, float scaleR,
                                  Vec3& outPos, float& outR, bool& outFromHeld) {
    float bestPen = 0.0f;
    bool found = false;
    auto checkLight = [&](const Vec3& lp, float baseR, bool fromHeld) {
        float effR = (baseR + extraR) * scaleR;
        float dx = mx - lp.x, dz = mz - lp.z;
        float d2 = dx * dx + dz * dz;
        if (d2 < effR * effR) {
            float pen = effR - std::sqrt(d2);
            if (!found || pen > bestPen) {
                found = true; bestPen = pen;
                outPos = lp; outR = effR; outFromHeld = fromHeld;
            }
        }
    };
    if (hasHeldLight) checkLight(heldLightPos, heldBaseR, true);
    for (const auto& p : world.placed) {
        if (p.id == "lentera") {
            checkLight({p.x, p.y, p.z}, 8.5f, false);
        } else if (p.id == "obor") {
            if (!p.isOut) checkLight({p.x, p.y, p.z}, 7.6f, false);
        } else if (p.id == "api" || p.id == "kapal_camp") {
            if (!p.isOut && p.fuel > 0.05f) {
                checkLight(World::FireWorldPos(p), 9.2f, false);
            }
        }
    }
    return found;
}

} // namespace rimba
