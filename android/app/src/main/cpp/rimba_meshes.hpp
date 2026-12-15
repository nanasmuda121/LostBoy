#pragma once
#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include <GLES3/gl3.h>
#include <vector>
#include <cmath>
#include <cstdint>

namespace rimba {

struct Vertex {
    Vec3 pos;
    Vec3 nrm;
    Vec2 uv;
    Vec4 col;
};

struct SkinnedVertex {
    Vec3 pos;
    Vec3 nrm;
    Vec2 uv;
    Vec4 col;
    uint8_t j[4];
    uint8_t w[4];
};
static_assert(sizeof(SkinnedVertex) == 56, "SkinnedVertex must match packed 56B binary layout");

struct TerrainVertex {
    Vec3 pos;
    Vec3 nrm;
    Vec2 uv;
    Vec4 col;
    Vec3 wt; // grass, sand, snow
};

struct GPUMesh {
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLsizei indexCount = 0;
    bool isDynamic = false;

    void Destroy() {
        if (ebo) { glDeleteBuffers(1, &ebo); ebo = 0; }
        if (vbo) { glDeleteBuffers(1, &vbo); vbo = 0; }
        if (vao) { glDeleteVertexArrays(1, &vao); vao = 0; }
        indexCount = 0;
    }

    void Upload(const std::vector<Vertex>& verts, const std::vector<uint32_t>& idx, bool dyn = false) {
        Destroy();
        if (verts.empty() || idx.empty()) return;
        isDynamic = dyn;
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), dyn ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(uint32_t), idx.data(), dyn ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, nrm));
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
        glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, col));
        glBindVertexArray(0);
        indexCount = static_cast<GLsizei>(idx.size());
    }

    void UploadTerrain(const std::vector<TerrainVertex>& verts, const std::vector<uint32_t>& idx) {
        Destroy();
        if (verts.empty() || idx.empty()) return;
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(TerrainVertex), verts.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(uint32_t), idx.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex), (void*)offsetof(TerrainVertex, pos));
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex), (void*)offsetof(TerrainVertex, nrm));
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex), (void*)offsetof(TerrainVertex, uv));
        glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex), (void*)offsetof(TerrainVertex, col));
        glEnableVertexAttribArray(4); glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex), (void*)offsetof(TerrainVertex, wt));
        glBindVertexArray(0);
        indexCount = static_cast<GLsizei>(idx.size());
    }

    void UpdateDynamic(const std::vector<Vertex>& verts, const std::vector<uint32_t>& idx) {
        if (!vao) { Upload(verts, idx, true); return; }
        if (verts.empty() || idx.empty()) { indexCount = 0; return; }
        // Bind our own VAO first so GL_ELEMENT_ARRAY_BUFFER never overwrites the previously bound mesh's VAO (e.g. player character!)
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(uint32_t), idx.data(), GL_DYNAMIC_DRAW);
        glBindVertexArray(0);
        indexCount = static_cast<GLsizei>(idx.size());
    }

    void Draw(GLenum mode = GL_TRIANGLES) const {
        if (!vao || indexCount <= 0) return;
        glBindVertexArray(vao);
        glDrawElements(mode, indexCount, GL_UNSIGNED_INT, nullptr);
    }
};

struct SkinnedGPUMesh {
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLsizei indexCount = 0;

    void Destroy() {
        if (ebo) { glDeleteBuffers(1, &ebo); ebo = 0; }
        if (vbo) { glDeleteBuffers(1, &vbo); vbo = 0; }
        if (vao) { glDeleteVertexArrays(1, &vao); vao = 0; }
        indexCount = 0;
    }

    void Upload(const SkinnedVertex* verts, size_t nVerts, const uint32_t* idx, size_t nIdx) {
        Destroy();
        if (!verts || !idx || nVerts == 0 || nIdx == 0) return;
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, nVerts * sizeof(SkinnedVertex), verts, GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, nIdx * sizeof(uint32_t), idx, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(SkinnedVertex), (void*)offsetof(SkinnedVertex, pos));
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(SkinnedVertex), (void*)offsetof(SkinnedVertex, nrm));
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(SkinnedVertex), (void*)offsetof(SkinnedVertex, uv));
        glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(SkinnedVertex), (void*)offsetof(SkinnedVertex, col));
        glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_FALSE, sizeof(SkinnedVertex), (void*)offsetof(SkinnedVertex, j));
        glEnableVertexAttribArray(5); glVertexAttribPointer(5, 4, GL_UNSIGNED_BYTE, GL_TRUE,  sizeof(SkinnedVertex), (void*)offsetof(SkinnedVertex, w));
        glBindVertexArray(0);
        indexCount = static_cast<GLsizei>(nIdx);
    }

    void Draw() const {
        if (!vao || indexCount <= 0) return;
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
    }
};

class MeshBuilder {
public:
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;

    void Clear() { verts.clear(); idx.clear(); }

    void AddTriCCW(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& nrm,
                   const Vec2& ua, const Vec2& ub, const Vec2& uc, const Vec4& col) {
        uint32_t i0 = static_cast<uint32_t>(verts.size());
        // In LookAtLH, outward front-facing CCW satisfies Dot(Cross(b-a, c-a), nrm) < 0
        if (Dot(Cross(b - a, c - a), nrm) > 0.0f) {
            verts.push_back({a, nrm, ua, col});
            verts.push_back({c, nrm, uc, col});
            verts.push_back({b, nrm, ub, col});
        } else {
            verts.push_back({a, nrm, ua, col});
            verts.push_back({b, nrm, ub, col});
            verts.push_back({c, nrm, uc, col});
        }
        idx.push_back(i0); idx.push_back(i0 + 1); idx.push_back(i0 + 2);
    }

    void AddQuad(const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3, const Vec3& nrm, const Vec4& col,
                 Vec2 uv0 = {0,0}, Vec2 uv1 = {1,0}, Vec2 uv2 = {1,1}, Vec2 uv3 = {0,1}) {
        AddTriCCW(p0, p1, p2, nrm, uv0, uv1, uv2, col);
        AddTriCCW(p0, p2, p3, nrm, uv0, uv2, uv3, col);
    }

    void AddBox(const Mat4& M, const Vec4& col, float uvScale = 1.0f) {
        Vec3 c[8] = {
            {-0.5f,-0.5f,-0.5f}, { 0.5f,-0.5f,-0.5f}, { 0.5f, 0.5f,-0.5f}, {-0.5f, 0.5f,-0.5f},
            {-0.5f,-0.5f, 0.5f}, { 0.5f,-0.5f, 0.5f}, { 0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}
        };
        for (int i = 0; i < 8; ++i) c[i] = M.TransformPoint(c[i]);
        auto face = [&](int a, int b, int d, int e, Vec3 n) {
            Vec3 nw = M.TransformDir(n).Normalized();
            AddQuad(c[a], c[b], c[d], c[e], nw, col, {0,0}, {uvScale,0}, {uvScale,uvScale}, {0,uvScale});
        };
        face(0,1,2,3, { 0, 0,-1});
        face(5,4,7,6, { 0, 0, 1});
        face(4,0,3,7, {-1, 0, 0});
        face(1,5,6,2, { 1, 0, 0});
        face(3,2,6,7, { 0, 1, 0});
        face(4,5,1,0, { 0,-1, 0});
    }

    void AddCylinder(const Vec3& base, const Vec3& axis, float h, float r0, float r1, int segs, const Vec4& col,
                     bool capTop = true, bool capBot = false, float uvVScale = 1.0f) {
        Vec3 up = axis.Normalized();
        Vec3 t = std::abs(up.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
        Vec3 rx = Cross(t, up).Normalized(), rz = Cross(up, rx).Normalized();
        Vec3 top = base + up * h;
        for (int i = 0; i < segs; ++i) {
            float a0 = i * kTau / segs, a1 = (i + 1) * kTau / segs;
            float u0 = i / float(segs), u1 = (i + 1) / float(segs);
            Vec3 d0 = rx * std::cos(a0) + rz * std::sin(a0);
            Vec3 d1 = rx * std::cos(a1) + rz * std::sin(a1);
            Vec3 p0 = base + d0 * r0, p1 = base + d1 * r0;
            Vec3 q0 = top + d0 * r1, q1 = top + d1 * r1;
            Vec3 n = ((d0 + d1) * 0.5f).Normalized();
            AddQuad(p0, p1, q1, q0, n, col, {u0, 0}, {u1, 0}, {u1, h * uvVScale}, {u0, h * uvVScale});
            if (capTop && r1 > 0.005f) AddTriCCW(top, q0, q1, up, {0.5f,0.5f}, {u0,1}, {u1,1}, col);
            if (capBot && r0 > 0.005f) AddTriCCW(base, p1, p0, -up, {0.5f,0.5f}, {u1,0}, {u0,0}, col);
        }
    }

    void AddTorusRing(const Mat4& M, float majR, float minR, int segU, int segV, const Vec4& col) {
        std::vector<Vec3> ringPts((segU + 1) * (segV + 1));
        std::vector<Vec3> ringNrm((segU + 1) * (segV + 1));
        for (int i = 0; i <= segU; ++i) {
            float u = i * kTau / segU;
            float cu = std::cos(u), su = std::sin(u);
            for (int j = 0; j <= segV; ++j) {
                float v = j * kTau / segV;
                float cv = std::cos(v), sv = std::sin(v);
                Vec3 lp{(majR + minR * cv) * cu, (majR + minR * cv) * su, minR * sv};
                Vec3 ln{cv * cu, cv * su, sv};
                int k = i * (segV + 1) + j;
                ringPts[k] = M.TransformPoint(lp);
                ringNrm[k] = M.TransformDir(ln).Normalized();
            }
        }
        for (int i = 0; i < segU; ++i) for (int j = 0; j < segV; ++j) {
            int k0 = i * (segV + 1) + j, k1 = (i + 1) * (segV + 1) + j;
            int k2 = k1 + 1, k3 = k0 + 1;
            AddQuad(ringPts[k0], ringPts[k1], ringPts[k2], ringPts[k3], ringNrm[k0], col);
        }
    }

    void AddBlob(const Vec3& center, const Vec3& radii, float noiseAmp, uint32_t sd, const Vec4& col,
                 int rings = 6, int slices = 10, bool rib = false, int ribs = 8, float ribDepth = 0.0f) {
        auto pt = [&](float u, float v, Vec3& outNrm, Vec2& outUV) -> Vec3 {
            float phi = u * kTau, theta = v * kPi;
            Vec3 d{std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi)};
            float n = 1.0f + (noiseAmp > 0 ? (N2(d.x * 3.1f + d.y * 1.9f, d.z * 3.1f - d.y * 2.3f, sd) - 0.5f) * 2.0f * noiseAmp : 0.0f);
            if (rib) {
                float rf = std::cos(ribs * phi) * std::sqrt(std::max(0.0f, 1.0f - d.y * d.y));
                n *= (1.0f + ribDepth * rf);
            }
            outNrm = d;
            outUV = {u, v};
            return center + Vec3{d.x * radii.x * n, d.y * radii.y * n, d.z * radii.z * n};
        };
        for (int r = 0; r < rings; ++r) {
            float v0 = r / float(rings), v1 = (r + 1) / float(rings);
            for (int s = 0; s < slices; ++s) {
                float u0 = s / float(slices), u1 = (s + 1) / float(slices);
                Vec3 n0, n1, n2, n3; Vec2 t0, t1, t2, t3;
                Vec3 p0 = pt(u0, v0, n0, t0), p1 = pt(u1, v0, n1, t1);
                Vec3 p2 = pt(u1, v1, n2, t2), p3 = pt(u0, v1, n3, t3);
                Vec3 nm = (n0 + n1 + n2 + n3).Normalized();
                if (r == 0) AddTriCCW(p0, p2, p3, nm, t0, t2, t3, col);
                else if (r == rings - 1) AddTriCCW(p0, p1, p2, nm, t0, t1, t2, col);
                else AddQuad(p0, p1, p2, p3, nm, col, t0, t1, t2, t3);
            }
        }
    }

    // Oriented textured foil/leaf card with outward lighting normal
    void AddLeafCard(const Vec3& c, const Vec3& norm, float roll, float w, float h, const Vec4& col, const Vec3& radialNrm) {
        Vec3 n = norm.Normalized();
        Vec3 ref = std::abs(n.y) < 0.92f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
        Vec3 u = Cross(ref, n).Normalized(), v = Cross(n, u).Normalized();
        float cr = std::cos(roll), sr = std::sin(roll);
        Vec3 ru = (u * cr + v * sr) * (w * 0.5f);
        Vec3 rv = (v * cr - u * sr) * (h * 0.5f);
        AddQuad(c - ru - rv, c + ru - rv, c + ru + rv, c - ru + rv, radialNrm.Normalized(), col,
                {0, 1}, {1, 1}, {1, 0}, {0, 0});
    }

    // Pine/foliage sprig card extending from s along dir (matching sprig() in script.js:108-110)
    void AddSprigCard(const Vec3& s, const Vec3& dir, float len, float w, float tilt, const Vec4& col, const Vec3& radNrm) {
        Vec3 d = dir.Normalized();
        Vec3 up = std::abs(d.y) > 0.94f ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
        Vec3 x = Cross(d, up).Normalized(), z = Cross(x, d).Normalized();
        if (std::abs(tilt) > 1e-4f) {
            float ct = std::cos(tilt), st = std::sin(tilt);
            Vec3 nx = x * ct + z * st;
            z = z * ct - x * st;
            x = nx;
        }
        Vec3 pS = s, pE = s + d * (len * 1.1f);
        Vec3 hx = x * (w * 0.5f);
        AddQuad(pS - hx, pS + hx, pE + hx, pE - hx, radNrm.Normalized(), col, {0, 1}, {1, 1}, {1, 0}, {0, 0});
    }

    void AddBillboardQuad(float w, float h, const Vec4& col) {
        AddQuad({-w * 0.5f, h * 0.5f, 0}, {w * 0.5f, h * 0.5f, 0},
                {w * 0.5f, -h * 0.5f, 0}, {-w * 0.5f, -h * 0.5f, 0}, {0, 0, -1}, col,
                {0, 0}, {1, 0}, {1, 1}, {0, 1});
    }

    void Upload(GPUMesh& m, bool dyn = false) const { m.Upload(verts, idx, dyn); }
};

// Matches web BC + TN palette for crisp bright terrain contrast
inline Vec4 TerrainVertexColor(float h, Biome b, float x, float z, uint32_t sd) {
    Vec4 air    = HexColor(0x887f6d);
    Vec4 beach  = HexColor(0xe6d496);
    Vec4 grass  = HexColor(0x6db94c);
    Vec4 forest = HexColor(0x479642);
    Vec4 autumn = HexColor(0xc58e3b);
    Vec4 desert = HexColor(0xe2c374);
    Vec4 snow   = HexColor(0xf0f5fb);
    Vec4 rock   = HexColor(0x8c8b96);
    float n = 0.92f + Hash2(int(x * 3), int(z * 3), sd + 7u) * 0.16f;
    Vec4 c = grass;
    switch (b) {
        case Biome::Air: c = LerpColor(air, beach, SmoothStep(-3.5f, -0.35f, h)); break;
        case Biome::Beach: c = LerpColor(beach, grass, SmoothStep(-0.1f, 0.7f, h)); break;
        case Biome::Forest: c = LerpColor(forest, grass, 0.35f); break;
        case Biome::Autumn: c = autumn; break;
        case Biome::Desert: c = desert; break;
        case Biome::Snow: c = snow; break;
        case Biome::Mountain: c = LerpColor(rock, snow, SmoothStep(15.0f, 22.0f, h)); break;
        default: c = grass; break;
    }
    return {c.x * n, c.y * n, c.z * n, 1.0f};
}

inline void BuildTerrainChunkMesh(int cx, int cz, uint32_t seed, GPUMesh& out) {
    constexpr int N = 16;
    constexpr float S = 1.0f;
    float ox = cx * N * S, oz = cz * N * S;
    std::vector<TerrainVertex> v((N + 1) * (N + 1));
    std::vector<uint32_t> idx;
    idx.reserve(N * N * 6);

    for (int z = 0; z <= N; ++z) {
        for (int x = 0; x <= N; ++x) {
            float wx = ox + x * S, wz = oz + z * S;
            TerrainInfo inf = WorldGen::Info(wx, wz, seed);
            float hx = WorldGen::Height(wx + 0.5f, wz, seed) - WorldGen::Height(wx - 0.5f, wz, seed);
            float hz = WorldGen::Height(wx, wz + 0.5f, seed) - WorldGen::Height(wx, wz - 0.5f, seed);
            Vec3 nrm = Vec3{-hx, 1.0f, -hz}.Normalized();
            Vec4 col = TerrainVertexColor(inf.h, inf.biome, wx, wz, seed);
            v[z * (N + 1) + x] = {{wx, std::max(inf.h, -3.2f), wz}, nrm, {wx * 0.2f, wz * 0.2f}, col, {inf.wGrass, inf.wSand, inf.wSnow}};
        }
    }
    for (int z = 0; z < N; ++z) {
        for (int x = 0; x < N; ++x) {
            uint32_t i0 = z * (N + 1) + x, i1 = i0 + 1, i2 = i0 + (N + 1) + 1, i3 = i0 + (N + 1);
            idx.push_back(i0); idx.push_back(i1); idx.push_back(i2);
            idx.push_back(i0); idx.push_back(i2); idx.push_back(i3);
        }
    }
    out.UploadTerrain(v, idx);
}

struct ObjectMeshBank {
    GPUMesh trunkTree, trunkBirch, trunkAutumn, trunkPine;
    GPUMesh crownTree, crownBirch, crownAutumn, crownPine;
    GPUMesh cactus[3], rock, ore, bushWood, bushLeaves, bushBerries, grassMesh;
    GPUMesh boatHull, boatGlass, boatWheel, boatCargo, boatCampHull, boatCampGlass, boatCampBench, torchBody, lanternMesh, arrowMesh, bowStringSeg, ropeSeg, dynRope, dynTracer, fireLogs, fireGlowDisc, tentMesh, craftTable;
    GPUMesh dropQuad, flameQuad, skyDome, overcastDome, starPoints, cloudCluster, unitCube;
    GPUMesh vfxDisc, vfxCrescent, vfxPillar, vfxOrb;
    GPUMesh menuSnowGround, menuSnowPine, menuSpear, menuSnowMtn;

    static float MenuSnowH(float x, float z) {
        float r = std::hypot(x - 0.5f, z - 0.6f);
        float clearW = SmoothStep(4.5f, 11.5f, r);
        float slopeBack = SmoothStep(3.5f, 22.0f, z) * 3.1f;
        float sideRise = SmoothStep(6.0f, 24.0f, std::abs(x)) * 1.65f;
        float undul = std::sin(x * 0.22f + 0.4f) * std::cos(z * 0.19f - 0.3f) * 0.72f
                    + std::sin(x * 0.52f - z * 0.41f) * 0.22f;
        return clearW * (slopeBack + sideRise + undul);
    }

    // Build seamless continuous 3D tubular rope mesh using parallel-transport cross-section rings
    static void BuildContinuousRope(const Vec3* pts, int nPts, float rad, GPUMesh& dst) {
        if (!pts || nPts < 2) return;
        constexpr int kSides = 6;
        std::vector<Vertex> verts;
        std::vector<uint32_t> idx;
        verts.reserve(size_t(nPts) * kSides + 12);
        idx.reserve(size_t(nPts - 1) * kSides * 6);

        Vec3 prevTan = (pts[1] - pts[0]).Normalized();
        Vec3 upRef = (std::abs(prevTan.y) < 0.90f) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
        Vec3 right = Cross(upRef, prevTan).Normalized();
        Vec3 binorm = Cross(prevTan, right).Normalized();

        Vec4 colA = HexColor(0xdcb474), colB = HexColor(0xbd904e);
        for (int i = 0; i < nPts; ++i) {
            Vec3 tan = (i == 0) ? (pts[1] - pts[0])
                     : (i == nPts - 1) ? (pts[nPts - 1] - pts[nPts - 2])
                     : (pts[i + 1] - pts[i - 1]);
            tan = tan.Normalized();
            if (Dot(prevTan, tan) < 0.9999f) {
                Quat q = Quat::FromTo(prevTan, tan);
                right = q.Rotate(right).Normalized();
                binorm = Cross(tan, right).Normalized();
            }
            prevTan = tan;
            float twist = float(i) * 0.65f;
            float ct = std::cos(twist), st = std::sin(twist);
            Vec3 rT = (right * ct + binorm * st).Normalized();
            Vec3 bT = Cross(tan, rT).Normalized();
            float uDist = float(i) / float(nPts - 1);
            for (int s = 0; s < kSides; ++s) {
                float a = s * (kTau / float(kSides));
                Vec3 nrm = (rT * std::cos(a) + bT * std::sin(a)).Normalized();
                Vec3 p = pts[i] + nrm * rad;
                Vec4 c = (s % 2 == 0) ? colA : colB;
                verts.push_back({p, nrm, {float(s) / float(kSides), uDist * 8.0f}, c});
            }
        }
        for (int i = 0; i < nPts - 1; ++i) {
            uint32_t r0 = uint32_t(i * kSides);
            uint32_t r1 = uint32_t((i + 1) * kSides);
            for (int s = 0; s < kSides; ++s) {
                int ns = (s + 1) % kSides;
                idx.push_back(r0 + s);  idx.push_back(r1 + s);  idx.push_back(r1 + ns);
                idx.push_back(r0 + s);  idx.push_back(r1 + ns); idx.push_back(r0 + ns);
            }
        }
        dst.UpdateDynamic(verts, idx);
    }

    // Tapered screen-facing additive bullet/arrow tracer ribbon with glowing tip and clean tail fade
    static void BuildArrowTracerRibbon(const Vec3* pts, int nPts, const Vec3& camPos, float halfW,
                                       const Vec4& headCol, const Vec4& tailCol, GPUMesh& dst) {
        if (!pts || nPts < 2) return;
        std::vector<Vertex> verts;
        std::vector<uint32_t> idx;
        verts.reserve(size_t(nPts) * 2);
        idx.reserve(size_t(nPts - 1) * 6);
        for (int i = 0; i < nPts; ++i) {
            Vec3 tan = (i == 0) ? (pts[1] - pts[0])
                     : (i == nPts - 1) ? (pts[nPts - 1] - pts[nPts - 2])
                     : (pts[i + 1] - pts[i - 1]);
            if (tan.LenSq() < 1e-8f) tan = {0, 0, 1};
            else tan = tan.Normalized();
            Vec3 toCam = camPos - pts[i];
            Vec3 side = Cross(tan, toCam);
            if (side.LenSq() < 1e-8f) side = Cross(tan, {0, 1, 0});
            if (side.LenSq() < 1e-8f) side = {1, 0, 0};
            side = side.Normalized();
            float u = float(i) / float(nPts - 1);
            float w = halfW * (0.14f + 0.86f * u);
            Vec4 col = LerpColor(tailCol, headCol, u);
            verts.push_back({pts[i] - side * w, {0, 1, 0}, {0.0f, u}, col});
            verts.push_back({pts[i] + side * w, {0, 1, 0}, {1.0f, u}, col});
        }
        for (int i = 0; i < nPts - 1; ++i) {
            uint32_t a = uint32_t(i * 2), b = a + 1, c = a + 2, d = a + 3;
            idx.push_back(a); idx.push_back(b); idx.push_back(d);
            idx.push_back(a); idx.push_back(d); idx.push_back(c);
        }
        dst.UpdateDynamic(verts, idx);
    }

    void BuildAll() {
        auto buildBroad = [](GPUMesh& trunkDst, GPUMesh& crownDst, uint32_t sd,
                             float th, float r0, float rt, int nl, float l0, float el0, float el1, float ll,
                             float cs, int nr, bool twinFork, const std::vector<std::pair<float, uint32_t>>& stops) {
            MeshBuilder tw, cl;
            Mulberry rng(sd);
            auto rv = [&]() { return Vec3{rng.Next() * 2 - 1, rng.Next() * 2 - 1, rng.Next() * 2 - 1}; };

            // Sculpted S-curve trunk with buttress base & collar taper
            constexpr int N = 7;
            Vec3 pts[N + 1]; float rad[N + 1];
            pts[0] = {0, -0.42f, 0};
            Vec3 dir{0, 1, 0};
            float leanX = (rng.Next() - 0.5f) * 0.14f, leanZ = (rng.Next() - 0.5f) * 0.14f;
            for (int i = 1; i <= N; ++i) {
                float u = i / float(N);
                pts[i] = pts[i - 1] + dir * ((th + 0.42f) / N);
                dir = (dir + Vec3{leanX * (0.6f - u) + (rng.Next() - 0.5f) * 0.11f, 0,
                                  leanZ * (0.6f - u) + (rng.Next() - 0.5f) * 0.11f}).Normalized();
            }
            for (int i = 0; i <= N; ++i) {
                float u = i / float(N);
                float butt = 1.0f + 0.48f * std::pow(std::max(0.0f, 1.0f - u * 3.6f), 1.4f);
                rad[i] = r0 * (1.0f - (1.0f - rt) * u) * butt;
                if (i > 0) tw.AddCylinder(pts[i - 1], pts[i] - pts[i - 1], (pts[i] - pts[i - 1]).Len(),
                                          rad[i - 1], rad[i], 8, {1, 1, 1, 1}, i == N, false, 1.6f);
            }
            // Flared anchoring root ribs
            for (int i = 0; i < nr; ++i) {
                float yw = i * kTau / std::max(1, nr) + rng.Next() * 0.55f;
                Vec3 rd = Vec3{std::cos(yw) * 0.86f, -0.52f, std::sin(yw) * 0.86f}.Normalized();
                tw.AddCylinder({std::cos(yw) * r0 * 0.42f, r0 * 0.72f, std::sin(yw) * r0 * 0.42f},
                               rd, r0 * 3.1f, r0 * 0.65f, r0 * 0.10f, 5, {1, 1, 1, 1}, false);
            }

            struct Tip { Vec3 p, d; };
            struct Seg { Vec3 s, e; };
            std::vector<Tip> tips;
            std::vector<Seg> segs;
            auto grow = [&](auto& self, Vec3 s, Vec3 d, float len, float rr, int dep) -> void {
                Vec3 e = s + d * len;
                float r2 = rr * 0.60f;
                tw.AddCylinder(s, d, len, rr, r2, dep == 0 ? 6 : 4, {1, 1, 1, 1}, dep >= 1, false, 1.5f);
                if (dep >= 2) { tips.push_back({e, d}); return; }
                segs.push_back({s, e});
                for (int i = 0; i < 2; ++i) {
                    float t = i == 0 ? 1.0f : (0.42f + rng.Next() * 0.42f);
                    Vec3 ns = Lerp(s, e, t);
                    Vec3 ax = Cross(d, rv());
                    if (ax.LenSq() < 1e-6f) ax = {1, 0, 0};
                    Vec3 nd = Quat::AxisAngle(ax.Normalized(), (i == 0 ? 0.34f : 0.65f + rng.Next() * 0.45f) * kRad2Deg).Rotate(d);
                    nd.y += (dep == 0 ? 0.24f : 0.16f);
                    self(self, ns, nd.Normalized(), len * (i == 0 ? 0.76f : 0.56f + rng.Next() * 0.18f),
                         r2 * (i == 0 ? 0.94f : 0.62f), dep + 1);
                }
            };
            // Primary boughs
            for (int i = 0; i < nl; ++i) {
                float t = l0 + (0.96f - l0) * (i / float(std::max(1, nl - 1)));
                float f = Clamp(t * N, 0.0f, float(N) - 0.001f);
                int idx0 = int(f); float fr = f - idx0;
                Vec3 bp = Lerp(pts[idx0], pts[idx0 + 1], fr);
                float br = Lerp(rad[idx0], rad[idx0 + 1], fr);
                float az = i * 2.399f + rng.Next() * 0.6f; // golden-angle phyllotaxis!
                float k = (t - l0) / std::max(0.05f, 1.0f - l0);
                float el = Lerp(el1, el0, k);
                Vec3 bd{std::sin(el) * std::cos(az), std::cos(el), std::sin(el) * std::sin(az)};
                grow(grow, bp, bd.Normalized(), ll * (1.0f - 0.36f * k), br * 0.64f, 0);
            }
            // Twin-forked or domed apical leader boughs
            int topForks = twinFork ? 3 : 2;
            for (int i = 0; i < topForks; ++i) {
                float a = i * kTau / topForks + rng.Next() * 0.5f;
                float sp = twinFork ? 0.46f : 0.36f;
                Vec3 td = Vec3{std::cos(a) * sp, 1.0f, std::sin(a) * sp}.Normalized();
                grow(grow, pts[N], td, ll * (twinFork ? 0.72f : 0.58f), rad[N] * 0.88f, twinFork ? 0 : 1);
            }

            Vec3 ctr{0, 0, 0};
            for (const auto& t : tips) ctr += t.p;
            if (!tips.empty()) ctr = ctr * (1.0f / tips.size());
            float Rc = 1.0f;
            for (const auto& t : tips) Rc = std::max(Rc, (t.p - ctr).Len());
            Rc += cs * 0.5f;

            auto sampleCol = [&](const Vec3& p) {
                Vec4 c = HexColor(stops.back().second);
                for (size_t i = 0; i + 1 < stops.size(); ++i) {
                    if (p.y <= stops[i + 1].first) {
                        float t = Clamp01((p.y - stops[i].first) / std::max(0.1f, stops[i + 1].first - stops[i].first));
                        c = LerpColor(HexColor(stops[i].second), HexColor(stops[i + 1].second), t);
                        break;
                    }
                    c = HexColor(stops.front().second);
                }
                if (p.y < stops.front().first) c = HexColor(stops.front().second);
                float ao = 0.60f + 0.40f * Clamp01((p - ctr).Len() / Rc);
                float j = 0.9f + rng.Next() * 0.2f;
                return Vec4{c.x * ao * j, c.y * ao * j, c.z * ao * j, 1.0f};
            };

            auto putCards = [&](const Vec3& pos, float sz) {
                Vec4 c = sampleCol(pos);
                Vec3 rN = Vec3{pos.x - ctr.x, (pos.y - ctr.y) * 0.7f + 0.35f, pos.z - ctr.z}.Normalized();
                Vec3 n = (rN * 0.62f + Vec3{0, 0.38f, 0} + rv() * 0.72f).Normalized();
                float s2 = sz * (0.94f + rng.Next() * 0.36f);
                cl.AddLeafCard(pos, n, rng.Next() * kTau, s2, s2, c, rN);
            };
            for (const auto& t : tips) putCards(t.p + rv() * (cs * 0.28f) + t.d * (cs * 0.14f), cs * 1.12f);
            for (const auto& g : segs) if (rng.Next() < 0.68f) putCards(Lerp(g.s, g.e, 0.55f + rng.Next() * 0.38f) + rv() * (cs * 0.24f), cs * 0.96f);
            for (int k = 0; k < 6 && !segs.empty(); ++k) {
                const auto& g = segs[rng.RangeInt(0, int(segs.size()))];
                putCards(Lerp(g.s, g.e, 0.45f + rng.Next() * 0.52f) + rv() * (cs * 0.32f), cs * 0.92f);
            }

            tw.Upload(trunkDst);
            cl.Upload(crownDst);
        };

        // Tall elevated trunks & airy high canopies (~55% less overdraw, well clear of camera & player head)
        buildBroad(trunkTree, crownTree, 31u, 5.40f, 0.35f, 0.46f, 5, 0.62f, 0.64f, 1.12f, 2.05f, 1.88f, 5, false,
                   {{4.8f, 0x2f7d2b}, {7.0f, 0x52ad42}, {9.4f, 0x8ad658}});
        buildBroad(trunkBirch, crownBirch, 53u, 6.80f, 0.19f, 0.40f, 6, 0.58f, 0.34f, 0.72f, 1.48f, 1.38f, 3, true,
                   {{5.2f, 0x9eb844}, {8.8f, 0xe4e276}});
        buildBroad(trunkAutumn, crownAutumn, 79u, 5.00f, 0.38f, 0.46f, 5, 0.60f, 0.80f, 1.24f, 2.00f, 1.96f, 5, false,
                   {{4.3f, 0x458b34}, {5.4f, 0x86b438}, {6.4f, 0xe0aa34}, {7.2f, 0xe8742c}, {8.6f, 0xc63420}});

        // Tall Remodeled Alpine Spruce (high clean trunk base, 8 tiered whorls, low overdraw)
        {
            MeshBuilder tw, cl;
            Mulberry rng(117u);
            float th = 9.40f, r0 = 0.27f, y0 = 3.10f, rb = 2.15f;
            int N = 7;
            Vec3 spPts[8];
            spPts[0] = {0, -0.42f, 0};
            for (int i = 1; i <= N; ++i) {
                spPts[i] = spPts[i - 1] + Vec3{(rng.Next() - 0.5f) * 0.05f, (th + 0.42f) / N, (rng.Next() - 0.5f) * 0.05f};
                float u0 = (i - 1) / float(N), u1 = i / float(N);
                float rA = r0 * (1.28f - 1.16f * u0) * (1.0f + 0.36f * std::max(0.0f, 1.0f - u0 * 4.0f));
                float rB = std::max(0.012f, r0 * (1.28f - 1.16f * u1) * (1.0f + 0.36f * std::max(0.0f, 1.0f - u1 * 4.0f)));
                tw.AddCylinder(spPts[i - 1], spPts[i] - spPts[i - 1], (spPts[i] - spPts[i - 1]).Len(),
                               rA, rB, 7, {1, 1, 1, 1}, i == N, false, 1.5f);
            }
            for (int i = 0; i < 4; ++i) {
                float yw = i * kTau / 4.0f + rng.Next() * 0.5f;
                tw.AddCylinder({std::cos(yw) * 0.12f, 0.18f, std::sin(yw) * 0.12f},
                               Vec3{std::cos(yw) * 0.86f, -0.48f, std::sin(yw) * 0.86f}.Normalized(), 0.72f, 0.16f, 0.025f, 5, {1,1,1,1});
            }
            auto pCol = [&](float y, float r) {
                float t = Clamp01((y - 3.0f) / 6.2f);
                Vec4 c = t < 0.5f ? LerpColor(HexColor(0x1a522c), HexColor(0x2d7c42), t * 2.0f)
                                  : LerpColor(HexColor(0x2d7c42), HexColor(0x4ea858), (t - 0.5f) * 2.0f);
                float k = 1.15f * (0.58f + 0.42f * Clamp01(r / 1.6f));
                return Vec4{c.x * k, c.y * k, c.z * k, 1.0f};
            };
            for (int i = 0; i < 8; ++i) {
                float t = i / 7.0f;
                float y = y0 + (th - y0 - 0.65f) * t;
                float Rl = rb * (1.0f - std::pow(t, 0.88f) * 0.86f) + 0.28f;
                int nb = 5 - (t > 0.72f ? 1 : 0);
                float off = rng.Next() * kTau;
                for (int j = 0; j < nb; ++j) {
                    float az = off + j * kTau / nb + (rng.Next() - 0.5f) * 0.35f;
                    Vec3 d0 = Vec3{std::cos(az), -0.26f * (1.0f - t * 0.65f), std::sin(az)}.Normalized();
                    Vec3 d1 = Vec3{std::cos(az),  0.18f + 0.18f * t, std::sin(az)}.Normalized();
                    float len = Rl * (0.90f + rng.Next() * 0.24f);
                    Vec3 s{std::cos(az) * 0.04f, y + (rng.Next() - 0.5f) * 0.08f, std::sin(az) * 0.04f};
                    Vec3 mid = s + d0 * (len * 0.55f);
                    tw.AddCylinder(s, d0, len * 0.55f, 0.048f, 0.025f, 4, {1,1,1,1}, false);
                    tw.AddCylinder(mid, d1, len * 0.48f, 0.025f, 0.010f, 4, {1,1,1,1}, false);
                    Vec4 col = pCol(y, len * 0.7f);
                    Vec3 rN = Vec3{std::cos(az), 0.45f, std::sin(az)}.Normalized();
                    cl.AddSprigCard(s + d0 * (len * 0.10f), (d1 * 0.65f + d0 * 0.35f).Normalized(), len * 1.05f, len * 0.96f, 0.28f * ((j & 1) ? 1.0f : -1.0f), col, rN);
                }
            }
            cl.AddSprigCard({0, th - 0.78f, 0}, {0, 1, 0}, 1.25f, 1.05f, 0.0f, HexColor(0x52aa5a), {0, 1, 0});
            cl.AddSprigCard({0, th - 0.78f, 0}, {0, 1, 0}, 1.25f, 1.05f, 1.57f, HexColor(0x52aa5a), {0, 1, 0});
            tw.Upload(trunkPine);
            cl.Upload(crownPine);
        }

        // 3 Diverse Cactus Variants (ribbed Saguaro, Organ-Pipe Cluster, Blooming Barrel)
        {
            MeshBuilder mb;
            auto addSpines = [&](const Vec3& p, const Vec3& d) {
                mb.AddCylinder(p, d, 0.09f, 0.011f, 0.001f, 3, HexColor(0xf3e8b8), false);
            };
            // Variant 0: Tall Ribbed Saguaro with two arms
            mb.AddBlob({0, 1.3f, 0}, {0.31f, 1.35f, 0.31f}, 0.04f, 10, HexColor(0x4a9a50), 8, 24, true, 10, 0.10f);
            mb.AddBox(Mat4::TRS({0.42f, 1.05f, 0}, Quat::EulerDeg(0, 0, -90), {0.32f, 0.68f, 0.32f}), HexColor(0x4a9a50));
            mb.AddBlob({0.72f, 1.52f, 0}, {0.19f, 0.56f, 0.19f}, 0.04f, 11, HexColor(0x4f9f55), 6, 16, true, 8, 0.10f);
            mb.AddBox(Mat4::TRS({-0.38f, 1.52f, 0}, Quat::EulerDeg(0, 0, 90), {0.28f, 0.55f, 0.28f}), HexColor(0x4a9a50));
            mb.AddBlob({-0.63f, 1.88f, 0}, {0.17f, 0.46f, 0.17f}, 0.04f, 12, HexColor(0x4f9f55), 6, 16, true, 8, 0.10f);
            for (int r = 0; r < 6; ++r) for (int k = 0; k < 8; ++k) {
                float a = k * kTau / 8.0f, y = 0.45f + r * 0.4f;
                addSpines({std::cos(a) * 0.32f, y, std::sin(a) * 0.32f}, {std::cos(a), 0.3f, std::sin(a)});
            }
            mb.Upload(cactus[0]);

            // Variant 1: Organ-pipe cactus cluster
            mb.Clear();
            float cs[4][4] = {{0,0,2.3f,0.22f},{0.36f,0.1f,1.7f,0.18f},{-0.32f,0.08f,1.35f,0.16f},{0.08f,-0.34f,1.0f,0.14f}};
            for (int q = 0; q < 4; ++q) {
                mb.AddBlob({cs[q][0], cs[q][2] * 0.5f, cs[q][1]}, {cs[q][3], cs[q][2] * 0.54f, cs[q][3]},
                           0.03f, 20 + q, HexColor(0x449858), 6, 18, true, 8, 0.10f);
                for (int r = 1; r <= 4; ++r) for (int k = 0; k < 6; ++k) {
                    float a = k * kTau / 6.0f;
                    addSpines({cs[q][0] + std::cos(a) * cs[q][3], cs[q][2] * r * 0.2f, cs[q][1] + std::sin(a) * cs[q][3]}, {std::cos(a), 0.35f, std::sin(a)});
                }
            }
            mb.Upload(cactus[1]);

            // Variant 2: Flowering Barrel Cactus with pink bloom
            mb.Clear();
            mb.AddBlob({0, 0.5f, 0}, {0.58f, 0.48f, 0.58f}, 0.02f, 30, HexColor(0x55a858), 7, 22, true, 12, 0.11f);
            for (int r = 0; r < 3; ++r) for (int k = 0; k < 10; ++k) {
                float a = k * kTau / 10.0f + r * 0.2f, el = -0.2f + r * 0.5f;
                addSpines({std::cos(a) * std::cos(el) * 0.58f, 0.5f + std::sin(el) * 0.46f, std::sin(a) * std::cos(el) * 0.58f},
                          {std::cos(a), 0.4f, std::sin(a)});
            }
            for (int i = 0; i < 8; ++i) {
                float a = i * kTau / 8.0f;
                mb.AddBlob({std::cos(a) * 0.10f, 1.02f, std::sin(a) * 0.10f}, {0.06f, 0.03f, 0.09f}, 0, 1, HexColor(0xe8509a), 3, 5);
            }
            mb.AddBlob({0, 1.05f, 0}, {0.07f, 0.05f, 0.07f}, 0, 2, HexColor(0xf4d03f), 3, 5);
            mb.Upload(cactus[2]);
        }

        // Remodeled Multi-Boulder Stratified Granite Tor & Crystalline Copper Ore Outcrop
        {
            MeshBuilder mb;
            mb.AddBlob({0, 0.42f, 0}, {0.90f, 0.64f, 0.80f}, 0.26f, 211, HexColor(0xdedfe6), 5, 8);
            mb.AddBlob({0.46f, 0.25f, -0.34f}, {0.50f, 0.36f, 0.46f}, 0.24f, 217, HexColor(0xbac0cc), 4, 7);
            mb.AddBlob({-0.44f, 0.22f, 0.36f}, {0.46f, 0.31f, 0.44f}, 0.25f, 223, HexColor(0xcbd0d8), 4, 7);
            mb.AddBlob({-0.14f, 0.66f, 0.06f}, {0.54f, 0.26f, 0.48f}, 0.20f, 229, HexColor(0xe6e8ee), 4, 6);
            mb.Upload(rock);

            mb.Clear();
            mb.AddBlob({0, 0.44f, 0}, {0.88f, 0.66f, 0.82f}, 0.27f, 307, HexColor(0x9a8f88), 5, 8);
            mb.AddBlob({-0.42f, 0.24f, 0.30f}, {0.46f, 0.32f, 0.42f}, 0.24f, 311, HexColor(0x7c7470), 4, 7);
            auto addCrystal = [&](Vec3 base, Vec3 dir, float len, float r0, uint32_t hex) {
                mb.AddCylinder(base, dir, len, r0, r0 * 0.55f, 5, HexColor(hex), false);
                mb.AddCylinder(base + dir.Normalized() * len, dir, r0 * 1.4f, r0 * 0.55f, 0.01f, 5, HexColor(hex), false);
            };
            addCrystal({0.28f, 0.42f, 0.22f},  {0.62f, 0.72f, 0.30f}, 0.46f, 0.16f, 0xd87430);
            addCrystal({0.44f, 0.34f, 0.06f},  {0.78f, 0.52f, -0.35f}, 0.36f, 0.12f, 0xeb9246);
            addCrystal({-0.30f, 0.46f, -0.20f}, {-0.58f, 0.74f, -0.34f}, 0.42f, 0.14f, 0xd26e2c);
            addCrystal({-0.12f, 0.62f, 0.26f}, {-0.22f, 0.88f, 0.42f}, 0.34f, 0.11f, 0xf2a854);
            mb.Upload(ore);
        }

        // Lush Bush: woody core + 46 veined bushLeaf wind cards + gleaming blue berries
        {
            MeshBuilder mw, ml, mb;
            Mulberry rng(4242u);
            for (int i = 0; i < 7; ++i) {
                float yw = i * 0.9f + rng.Next() * 0.4f, tl = 0.35f + rng.Next() * 0.35f;
                mw.AddCylinder({0, 0, 0}, {std::cos(yw) * std::sin(tl), std::cos(tl), std::sin(yw) * std::sin(tl)},
                               0.92f, 0.055f, 0.02f, 5, HexColor(0x6b4a2a), false);
            }
            for (int i = 0; i < 46; ++i) {
                float yw = rng.Next() * kTau, ph = 0.05f + rng.Next() * 1.3f, R = 0.22f + rng.Next() * 0.56f;
                Vec3 p{std::sin(yw) * R * std::cos(ph), 0.28f + R * std::sin(ph) * 1.05f, std::cos(yw) * R * std::cos(ph)};
                float yaw = yw + (rng.Next() - 0.5f) * 0.9f, pit = ph * 0.55f + (rng.Next() - 0.4f) * 0.7f;
                Vec3 dir{std::sin(yaw) * std::cos(pit), std::sin(pit), std::cos(yaw) * std::cos(pit)};
                float sc = 0.46f + rng.Next() * 0.24f;
                float yt = Clamp01((p.y - 0.15f) / 1.0f);
                Vec4 lc = yt < 0.45f ? LerpColor(HexColor(0x1f5a26), HexColor(0x3f8f36), yt / 0.45f)
                                     : LerpColor(HexColor(0x3f8f36), HexColor(0x6cc04a), (yt - 0.45f) / 0.55f);
                Vec3 rN = Vec3{p.x, p.y - 0.3f, p.z}.Normalized();
                ml.AddSprigCard(p, dir, sc * 1.48f, sc * 0.92f, (rng.Next() - 0.5f) * 0.6f, lc, rN);
            }
            for (int k = 0; k < 7; ++k) {
                float yw = rng.Next() * kTau, ph = 0.15f + rng.Next() * 0.9f, R = 0.62f + rng.Next() * 0.12f;
                Vec3 c{std::sin(yw) * R * std::cos(ph), 0.28f + R * std::sin(ph), std::cos(yw) * R * std::cos(ph)};
                mw.AddCylinder(c * 0.9f, {0, 1, 0}, 0.26f, 0.012f, 0.012f, 4, HexColor(0x3a5a22), false);
                for (int j = 0; j < 3; ++j) {
                    Vec3 bp = c + Vec3{(rng.Next() - 0.5f) * 0.18f, (rng.Next() - 0.5f) * 0.16f, (rng.Next() - 0.5f) * 0.18f};
                    Vec4 bc = LerpColor(HexColor(0x3f5fa6), HexColor(0x9fb4e0), 0.25f + rng.Next() * 0.25f);
                    mb.AddBlob(bp, {0.08f, 0.08f, 0.08f}, 0, 1, bc, 3, 5);
                }
            }
            mw.Upload(bushWood); ml.Upload(bushLeaves); mb.Upload(bushBerries);
        }

        // Dense Curved Meadow Grass Tuft (26 thicker curved blades per clump, wind-swayed, fast GPU)
        {
            MeshBuilder mb;
            Mulberry rng(901u);
            Vec4 c0 = HexColor(0x16340d), c1 = HexColor(0x3c7e1a), c2 = HexColor(0x88bc38);
            for (int b = 0; b < 26; ++b) {
                float a = rng.Next() * kTau, r = std::sqrt(rng.Next()) * 0.34f;
                float bx = std::cos(a) * r, bz = std::sin(a) * r;
                float H = (0.48f + rng.Next() * 0.56f) * (1.0f - 0.38f * r / 0.34f);
                float ph = rng.Next() * kTau, lean = (0.16f + rng.Next() * 0.50f) * (0.5f + r / 0.34f);
                float w = 0.044f + rng.Next() * 0.024f;
                float dx = std::sin(ph), dz = std::cos(ph), px = std::cos(ph), pz = -std::sin(ph);
                float v = 0.85f + rng.Next() * 0.3f;
                constexpr int sg = 3;
                for (int s = 0; s < sg; ++s) {
                    float t0 = s / float(sg), t1 = (s + 1) / float(sg);
                    float y0 = H * t0, y1 = H * t1;
                    float o0 = lean * H * t0 * t0, o1 = lean * H * t1 * t1;
                    float w0 = w * (1.0f - std::pow(t0, 1.6f) * 0.85f);
                    float w1 = (s == sg - 1) ? 0.002f : w * (1.0f - std::pow(t1, 1.6f) * 0.85f);
                    Vec4 k0 = t0 < 0.5f ? LerpColor(c0, c1, t0 * 2.0f) : LerpColor(c1, c2, (t0 - 0.5f) * 2.0f);
                    k0 = {k0.x * v, k0.y * v, k0.z * v, 1.0f};
                    Vec3 A0{bx + dx * o0 - px * w0, y0, bz + dz * o0 - pz * w0};
                    Vec3 A1{bx + dx * o0 + px * w0, y0, bz + dz * o0 + pz * w0};
                    Vec3 B0{bx + dx * o1 - px * w1, y1, bz + dz * o1 - pz * w1};
                    Vec3 B1{bx + dx * o1 + px * w1, y1, bz + dz * o1 + pz * w1};
                    Vec3 nrm{dx * 0.3f, 0.95f, dz * 0.3f};
                    if (s == sg - 1) mb.AddTriCCW(A0, A1, (B0 + B1) * 0.5f, nrm, {0,0},{1,0},{0.5f,1}, k0);
                    else mb.AddQuad(A0, A1, B1, B0, nrm, k0);
                }
            }
            mb.Upload(grassMesh);
        }

        // Remodeled Coastal Expedition Cruiser / Sport Trawler (navy-slate hull, silver chine, teak deck, raked panoramic bridge)
        {
            MeshBuilder mb, mg;
            constexpr float stern = -3.4f, bow = 4.6f, LL = bow - stern, MB = 1.3f, y0 = 0.55f;
            constexpr int NS = 24, NP = 7;
            auto beam = [](float u) {
                return u < 0.55f ? MB * (0.82f + 0.18f * std::min(1.0f, u / 0.12f))
                                 : MB * std::pow(std::max(0.0f, 1.0f - std::pow((u - 0.55f) / 0.45f, 2.0f)), 0.55f);
            };
            auto hg = [](float u) { return 1.12f + (u > 0.55f ? 0.55f * std::pow((u - 0.55f) / 0.45f, 2.0f) : 0.0f) + (u < 0.1f ? 0.04f : 0.0f); };
            auto ky = [](float u) { return (u < 0.15f ? 0.28f * (1.0f - u / 0.15f) : 0.0f) + (u > 0.5f ? 0.85f * std::pow((u - 0.5f) / 0.5f, 2.2f) : 0.0f); };
            auto paint = [](float t) {
                return HexColor(t < 0.26f ? 0x82241f : t < 0.34f ? 0xe8eff4 : t < 0.84f ? 0x1b344c : 0xd8e0e6);
            };

            auto loft = [&](bool inner) {
                int cols = 2 * NP + 2;
                std::vector<Vec3> grid((NS + 1) * cols);
                std::vector<Vec2> uvs((NS + 1) * cols);
                std::vector<Vec4> colsA((NS + 1) * cols);
                for (int i = 0; i <= NS; ++i) {
                    float u = i / float(NS), bm = beam(u) * (inner ? 0.9f : 1.0f);
                    float h = inner ? hg(u) - 0.04f : hg(u), k = ky(u) + (inner ? 0.1f : 0.0f);
                    for (int j = 0; j < cols; ++j) {
                        float sd = j <= NP ? -1.0f : 1.0f;
                        float t = j <= NP ? 1.0f - j / float(NP) : (j - NP - 1) / float(NP);
                        float flare = (!inner && u > 0.6f) ? (1.0f + 0.09f * t * (u - 0.6f) / 0.4f) : 1.0f;
                        float px = sd * bm * flare * (0.2f + 0.8f * std::pow(t, 0.7f));
                        float py = k + (h - k) * t, pz = stern + u * LL;
                        int idx0 = i * cols + j;
                        grid[idx0] = {px, py, pz};
                        uvs[idx0] = {u * LL * 0.32f, t * 2.2f};
                        colsA[idx0] = inner ? HexColor(0xb58d58) : paint(t);
                    }
                }
                for (int i = 0; i < NS; ++i) for (int j = 0; j < cols - 1; ++j) {
                    int A = i * cols + j, B = A + 1, Cc = A + cols, D = Cc + 1;
                    Vec3 pA = grid[A], pB = grid[B], pC = grid[Cc], pD = grid[D];
                    Vec3 nrm = Cross(pB - pA, pC - pA);
                    if (nrm.LenSq() < 1e-6f) nrm = {0, 1, 0}; else nrm = nrm.Normalized();
                    if (inner) nrm = -nrm;
                    Vec4 vc = (colsA[A] + colsA[B] + colsA[Cc] + colsA[D]) * 0.25f;
                    mb.AddQuad(pA, pB, pD, pC, nrm, vc, uvs[A], uvs[B], uvs[D], uvs[Cc]);
                }
                if (!inner) {
                    for (int i = 0; i < NS; ++i) {
                        float u0 = i / float(NS), u1 = (i + 1) / float(NS);
                        for (int sd = -1; sd <= 1; sd += 2) {
                            Vec3 o0{sd * beam(u0), hg(u0), stern + u0 * LL}, i0{sd * beam(u0) * 0.9f, hg(u0) - 0.04f, stern + u0 * LL};
                            Vec3 o1{sd * beam(u1), hg(u1), stern + u1 * LL}, i1{sd * beam(u1) * 0.9f, hg(u1) - 0.04f, stern + u1 * LL};
                            mb.AddQuad(o0, i0, i1, o1, {0, 1, 0}, HexColor(0x986736));
                        }
                    }
                }
            };
            loft(false); loft(true);
            // Transom stern wall + twin outboard trim tab steps + inner teak planking floor
            mb.AddBox(Mat4::TRS({0, 0.85f, stern + 0.05f}, Quat::Identity(), {2.1f, 0.56f, 0.12f}), HexColor(0x1b344c));
            mb.AddBox(Mat4::TRS({0, 0.56f, stern - 0.08f}, Quat::Identity(), {1.55f, 0.08f, 0.22f}), HexColor(0x8c5e32));
            for (int i = 0; i < NS; ++i) {
                float u0 = i / float(NS), u1 = (i + 1) / float(NS);
                auto fx = [&](float u) {
                    float bm = beam(u) * 0.9f, h = hg(u) - 0.04f, k = ky(u) + 0.1f, yf = std::max(y0, k + 0.02f);
                    float t = Clamp01((yf - k) / (h - k));
                    return Vec3{bm * (0.2f + 0.8f * std::pow(t, 0.7f)), yf, stern + u * LL};
                };
                Vec3 r0 = fx(u0), l0 = {-r0.x, r0.y, r0.z}, r1 = fx(u1), l1 = {-r1.x, r1.y, r1.z};
                mb.AddQuad(l0, r0, r1, l1, {0, 1, 0}, HexColor(0xa67c4c), {0, r0.z * 0.35f}, {1, r0.z * 0.35f}, {1, r1.z * 0.35f}, {0, r1.z * 0.35f});
            }

            // Sleek Raked Pilot Wheelhouse + Panoramic Tinted Glass + Radar Arch + Bow Pulpit
            Vec4 teak = HexColor(0x9a6b38), wh = HexColor(0xeef3f7);
            Vec4 navy = HexColor(0x1e3852), orange = HexColor(0xe86428), dark = HexColor(0x23262e), steel = HexColor(0xb6c2cc);
            Vec4 glassCol{0.34f, 0.62f, 0.78f, 0.42f};
            for (int sd = -1; sd <= 1; sd += 2) {
                float x = sd * 0.80f;
                // Lower solid navy coaming + pearl-white pillar mullions
                mb.AddBox(Mat4::TRS({x, y0 + 0.45f, -1.32f}, Quat::Identity(), {0.11f, 0.90f, 2.02f}), navy);
                mb.AddBox(Mat4::TRS({x, y0 + 0.94f, -1.32f}, Quat::Identity(), {0.13f, 0.09f, 2.06f}), teak);
                mb.AddBox(Mat4::TRS({x, y0 + 1.98f, -1.30f}, Quat::Identity(), {0.11f, 0.14f, 2.08f}), wh);
                mg.AddBox(Mat4::TRS({x, y0 + 1.48f, -0.82f}, Quat::Identity(), {0.03f, 0.92f, 0.88f}), glassCol);
                mg.AddBox(Mat4::TRS({x, y0 + 1.48f, -1.80f}, Quat::Identity(), {0.03f, 0.92f, 0.88f}), glassCol);
                float zs[3] = {-2.28f, -1.30f, -0.32f};
                for (float z : zs) mb.AddBox(Mat4::TRS({x, y0 + 1.48f, z}, Quat::Identity(), {0.10f, 1.00f, 0.12f}), wh);
                // Life rings mounted cleanly on outer cabin walls
                mb.AddTorusRing(Mat4::TRS({sd * 0.88f, y0 + 0.62f, -1.45f}, Quat::EulerDeg(0, 90, 0), {1, 1, 1}), 0.24f, 0.065f, 12, 6, orange);
                // Side grab rails
                mb.AddCylinder({sd * 0.88f, y0 + 1.92f, -2.1f}, {0, 0, 1}, 1.65f, 0.022f, 0.022f, 6, steel);
            }
            // Front raked bridge coaming & panoramic 3-pane windshield
            mb.AddBox(Mat4::TRS({0, y0 + 0.45f, -0.30f}, Quat::Identity(), {1.70f, 0.90f, 0.12f}), navy);
            mg.AddBox(Mat4::TRS({0, y0 + 1.48f, -0.29f}, Quat::EulerDeg(-8, 0, 0), {1.62f, 0.94f, 0.04f}), glassCol);
            mb.AddBox(Mat4::TRS({-0.38f, y0 + 1.48f, -0.29f}, Quat::EulerDeg(-8, 0, 0), {0.07f, 0.96f, 0.08f}), wh);
            mb.AddBox(Mat4::TRS({ 0.38f, y0 + 1.48f, -0.29f}, Quat::EulerDeg(-8, 0, 0), {0.07f, 0.96f, 0.08f}), wh);
            // Tiered sport-cruiser flybridge roof & sun-visor + radar dome & twin searchlights
            mb.AddBox(Mat4::TRS({0, y0 + 2.10f, -1.25f}, Quat::Identity(), {2.24f, 0.13f, 2.55f}), wh);
            mb.AddBox(Mat4::TRS({0, y0 + 2.04f, -0.02f}, Quat::EulerDeg(-14, 0, 0), {2.20f, 0.09f, 0.48f}), navy);
            mb.AddBox(Mat4::TRS({0, y0 + 2.22f, -1.75f}, Quat::Identity(), {1.80f, 0.16f, 0.14f}), navy); // Spoiler radar wing
            mb.AddCylinder({0, y0 + 2.30f, -1.75f}, {0, 1, 0}, 0.22f, 0.36f, 0.32f, 12, wh);          // Marine radar radome!
            mb.AddBlob({ 0.55f, y0 + 2.24f, -0.35f}, {0.09f, 0.09f, 0.12f}, 0, 1, steel, 4, 6);
            mb.AddBlob({-0.55f, y0 + 2.24f, -0.35f}, {0.09f, 0.09f, 0.12f}, 0, 1, steel, 4, 6);

            // Modern Helm Console + Sonar Display (aligned to rotating boatWheel at {0, 1.78, -0.78})
            mb.AddBox(Mat4::TRS({0, y0 + 0.96f, -0.56f}, Quat::Identity(), {1.62f, 0.16f, 0.58f}), navy);
            mb.AddBox(Mat4::TRS({0, y0 + 1.12f, -0.71f}, Quat::EulerDeg(-15, 0, 0), {0.16f, 0.32f, 0.16f}), dark);
            mb.AddBox(Mat4::TRS({0.46f, y0 + 1.10f, -0.50f}, Quat::Identity(), {0.36f, 0.22f, 0.20f}), dark);
            mb.AddBox(Mat4::TRS({0.46f, y0 + 1.13f, -0.39f}, Quat::Identity(), {0.28f, 0.14f, 0.02f}), HexColor(0x4ef0d0));
            // Marine Captain's Pedestal Helm Seat + Backrest + Armrests + Footrest Step (seat top y=1.275, z=-1.15)
            mb.AddCylinder({0, y0 + 0.01f, -1.16f}, {0, 1, 0}, 0.03f, 0.20f, 0.18f, 12, steel);
            mb.AddCylinder({0, y0 + 0.04f, -1.16f}, {0, 1, 0}, 0.62f, 0.055f, 0.055f, 10, steel);
            mb.AddBox(Mat4::TRS({0, 1.22f, -1.15f}, Quat::Identity(), {0.56f, 0.11f, 0.46f}), navy);
            mb.AddBox(Mat4::TRS({0, 1.23f, -0.92f}, Quat::Identity(), {0.54f, 0.09f, 0.06f}), teak);
            mb.AddBox(Mat4::TRS({0, 1.52f, -1.36f}, Quat::EulerDeg(-10, 0, 0), {0.54f, 0.54f, 0.10f}), navy);
            mb.AddBox(Mat4::TRS({0, 1.76f, -1.39f}, Quat::EulerDeg(-10, 0, 0), {0.42f, 0.07f, 0.09f}), HexColor(0xdcb452));
            for (int sd : {-1, 1}) {
                mb.AddBox(Mat4::TRS({sd * 0.29f, 1.40f, -1.18f}, Quat::Identity(), {0.075f, 0.07f, 0.36f}), dark);
            }
            mb.AddBox(Mat4::TRS({0, 0.77f, -0.71f}, Quat::Identity(), {0.58f, 0.045f, 0.24f}), teak);
            mb.AddBox(Mat4::TRS({0, 0.67f, -0.71f}, Quat::Identity(), {0.48f, 0.20f, 0.05f}), steel);
            // Twin chrome exhaust stacks + GPS whip antennas
            for (int sd = -1; sd <= 1; sd += 2) {
                mb.AddCylinder({sd * 0.68f, y0 + 2.16f, -2.10f}, {0, 1, 0}, 0.74f, 0.09f, 0.09f, 8, steel);
                mb.AddCylinder({sd * 0.68f, y0 + 2.90f, -2.10f}, {0, 1, 0}, 0.12f, 0.09f, 0.13f, 8, dark);
            }
            mb.AddCylinder({-0.78f, y0 + 2.15f, -1.75f}, {0, 1, 0}, 1.45f, 0.014f, 0.010f, 4, steel);

            // Brushed aluminum signal mast + forward boom + masthead lamp + stainless bow pulpit rail
            mb.AddCylinder({0, 0.65f, 1.55f}, {0, 1, 0}, 3.6f, 0.075f, 0.052f, 8, steel);
            mb.AddBox(Mat4::TRS({0, y0 + 2.65f, 1.55f}, Quat::Identity(), {1.15f, 0.06f, 0.06f}), steel);
            mb.AddBlob({0, y0 + 3.74f, 1.55f}, {0.11f, 0.11f, 0.11f}, 0, 1, HexColor(0xfff0aa), 4, 7);
            Vec3 bTip{0, y0 + 2.18f, 3.65f};
            mb.AddCylinder({0, y0 + 1.05f, 1.55f}, (bTip - Vec3{0, y0 + 1.05f, 1.55f}), (bTip - Vec3{0, y0 + 1.05f, 1.55f}).Len(), 0.042f, 0.032f, 6, steel);
            mb.AddBlob(bTip, {0.06f, 0.06f, 0.06f}, 0, 2, steel, 4, 6);
            mb.AddBlob({ 0.85f, 1.58f, 3.3f}, {0.075f, 0.075f, 0.075f}, 0, 1, HexColor(0xff3a3a), 4, 6);
            mb.AddBlob({-0.85f, 1.58f, 3.3f}, {0.075f, 0.075f, 0.075f}, 0, 2, HexColor(0x3aff6a), 4, 6);
            // Foredeck cold fish box + oak cargo locker + anchor bollard
            mb.AddBox(Mat4::TRS({0, y0 + 0.15f, 0.85f}, Quat::Identity(), {1.06f, 0.30f, 0.86f}), wh);
            mb.AddBox(Mat4::TRS({0, y0 + 0.32f, 0.85f}, Quat::Identity(), {1.10f, 0.06f, 0.90f}), HexColor(0x3b8ac4));
            mb.AddCylinder({0, 1.55f, 4.10f}, {0, 1, 0}, 0.22f, 0.07f, 0.09f, 8, steel);
            // Bow steel safety railing
            for (int sd = -1; sd <= 1; sd += 2) {
                mb.AddCylinder({sd * 0.72f, 1.28f, 2.55f}, {0, 1, 0}, 0.42f, 0.02f, 0.02f, 5, steel);
                mb.AddCylinder({sd * 0.38f, 1.50f, 3.65f}, {0, 1, 0}, 0.40f, 0.02f, 0.02f, 5, steel);
                Vec3 rA{sd * 0.72f, 1.70f, 2.55f}, rB{sd * 0.38f, 1.90f, 3.65f}, rBow{0, 1.96f, 4.35f};
                mb.AddCylinder(rA, rB - rA, (rB - rA).Len(), 0.02f, 0.02f, 5, steel, false);
                mb.AddCylinder(rB, rBow - rB, (rBow - rB).Len(), 0.02f, 0.02f, 5, steel, false);
            }
            // Side marine fender bumpers
            float zTires[3] = {0.2f, 1.25f, 2.25f};
            for (int sd = -1; sd <= 1; sd += 2) for (float zt : zTires) {
                float u = (zt - stern) / LL, bm = beam(u) * 0.92f;
                mb.AddCylinder({sd * (bm + 0.07f), 0.72f, zt}, {0, 1, 0}, 0.42f, 0.11f, 0.11f, 8, dark);
            }
            mb.Upload(boatHull); mg.Upload(boatGlass);

            // Stainless Marine 5-Spoke Steering Wheel with Teak Rim
            mb.Clear();
            mb.AddTorusRing(Mat4::Identity(), 0.25f, 0.032f, 14, 6, teak);
            for (int k = 0; k < 5; ++k) {
                float a = k * kTau / 5.0f;
                mb.AddCylinder({0, 0, 0}, {std::cos(a), std::sin(a), 0}, 0.25f, 0.018f, 0.014f, 5, steel, false);
            }
            mb.AddBlob({0, 0, 0}, {0.055f, 0.055f, 0.055f}, 0, 1, HexColor(0xdcb452), 4, 6);
            mb.Upload(boatWheel);

            // Towed Livestock & Expedition Cargo Barge (origin = stern tow-hinge pivot at z=0 -> deck spans z=-0.63..-4.55)
            mb.Clear();
            Vec4 ropeC = HexColor(0xc8a060), redHull = HexColor(0x82241f);
            constexpr float kz = 3.55f; // Shift old z=[-3.55..-8.20] so hinge pin sits cleanly at (0,0,0)!
            // Articulated Steel Tow-Hitch Clevis & Brass Hinge Pin at z=0
            mb.AddBox(Mat4::TRS({0.0f, 0.50f, -0.05f}, Quat::Identity(), {0.46f, 0.10f, 0.36f}), steel);
            mb.AddCylinder({0.0f, 0.44f, 0.0f}, {0, 1, 0}, 0.24f, 0.065f, 0.065f, 8, HexColor(0xdcb452));
            // Twin buoyant marine pontoons + hull collar
            for (int sd : {-1, 1}) {
                mb.AddBox(Mat4::TRS({sd * 1.06f, 0.28f, -6.18f + kz}, Quat::Identity(), {0.58f, 0.40f, 3.85f}), redHull);
                mb.AddBox(Mat4::TRS({sd * 1.06f, 0.44f, -4.18f + kz}, Quat::EulerDeg(-22, 0, 0), {0.54f, 0.30f, 0.42f}), navy);
                mb.AddBox(Mat4::TRS({sd * 1.28f, 0.56f, -6.18f + kz}, Quat::Identity(), {0.16f, 0.24f, 3.92f}), navy);
            }
            // Teak cargo deck + front articulated gangplank apron overlapping hinge pin
            mb.AddBox(Mat4::TRS({0.0f, 0.52f, -6.18f + kz}, Quat::Identity(), {2.76f, 0.12f, 3.86f}), teak, 1.0f);
            mb.AddBox(Mat4::TRS({0.0f, 0.53f, -3.92f + kz}, Quat::Identity(), {1.26f, 0.09f, 0.88f}), HexColor(0xb2824c), 1.0f);
            // Twin heavy braided tow hawsers + V-tongue tow beams from hinge pin to deck bow corners + bollards
            for (int sd : {-1, 1}) {
                mb.AddCylinder({0.0f, 0.50f, 0.0f}, {sd * 1.08f, 0.06f, -0.80f}, 1.35f, 0.042f, 0.042f, 6, steel);
                mb.AddCylinder({sd * 0.42f, 0.56f, -0.02f}, {sd * 0.72f, 0.02f, -0.82f}, 1.08f, 0.034f, 0.034f, 6, ropeC);
                mb.AddCylinder({sd * 1.24f, 0.58f, -4.38f + kz}, {0, 1, 0}, 0.68f, 0.055f, 0.055f, 7, steel);
                mb.AddCylinder({sd * 1.24f, 0.58f, -7.96f + kz}, {0, 1, 0}, 0.68f, 0.055f, 0.055f, 7, steel);
                mb.AddCylinder({sd * 1.28f, 0.58f, -5.58f + kz}, {0, 1, 0}, 0.64f, 0.045f, 0.045f, 6, teak);
                mb.AddCylinder({sd * 1.28f, 0.58f, -6.78f + kz}, {0, 1, 0}, 0.64f, 0.045f, 0.045f, 6, teak);
                // Side slatted oak livestock corral rails
                mb.AddBox(Mat4::TRS({sd * 1.30f, 0.86f, -6.18f + kz}, Quat::Identity(), {0.09f, 0.09f, 3.68f}), HexColor(0xc89858));
                mb.AddBox(Mat4::TRS({sd * 1.30f, 1.14f, -6.18f + kz}, Quat::Identity(), {0.10f, 0.09f, 3.72f}), HexColor(0xdcb46e));
                // Front side rails flanking central gangway opening
                mb.AddBox(Mat4::TRS({sd * 0.98f, 0.96f, -4.35f + kz}, Quat::Identity(), {0.68f, 0.42f, 0.10f}), teak);
            }
            // Rear transom gate & spare hay bale / supply crate
            mb.AddBox(Mat4::TRS({0.0f, 0.86f, -8.02f + kz}, Quat::Identity(), {2.58f, 0.09f, 0.10f}), HexColor(0xc89858));
            mb.AddBox(Mat4::TRS({0.0f, 1.14f, -8.02f + kz}, Quat::Identity(), {2.62f, 0.10f, 0.10f}), HexColor(0xdcb46e));
            mb.AddBox(Mat4::TRS({0.0f, 0.64f, -8.02f + kz}, Quat::Identity(), {2.54f, 0.18f, 0.10f}), navy);
            mb.Upload(boatCargo);

            // Kapal Camp: Wide Expedition Base Cruiser (Forward Helm + Port Tent + Starboard Workbench & Outdoor Campfire)
            {
                MeshBuilder cb, cg, cm;
                const int NS2 = 24, NP2 = 4;
                const float y0c = 0.57f, sternc = -3.4f, bowc = 4.8f, LLc = bowc - sternc, MBc = 1.72f;
                auto beamC = [&](float u) {
                    return u < 0.62f ? MBc * (0.86f + 0.14f * std::min(1.0f, u / 0.14f))
                                     : MBc * std::pow(std::max(0.0f, 1.0f - std::pow((u - 0.62f) / 0.38f, 2.0f)), 0.55f);
                };
                auto hgC = [&](float u) { return 1.05f + (u > 0.60f ? 0.56f * std::pow((u - 0.60f) / 0.40f, 2.0f) : 0.0f); };
                auto kyC = [&](float u) { return (u < 0.15f ? 0.25f * (1.0f - u / 0.15f) : 0.0f) + (u > 0.58f ? 0.85f * std::pow((u - 0.58f) / 0.42f, 2.2f) : 0.0f); };
                auto loftC = [&](bool inner) {
                    int cols = 2 * NP2 + 2;
                    std::vector<Vec3> grid((NS2 + 1) * cols);
                    std::vector<Vec2> uvs((NS2 + 1) * cols);
                    std::vector<Vec4> colsA((NS2 + 1) * cols);
                    for (int i = 0; i <= NS2; ++i) {
                        float u = i / float(NS2), bm = beamC(u) * (inner ? 0.92f : 1.0f);
                        float h = inner ? hgC(u) - 0.04f : hgC(u), k = kyC(u) + (inner ? 0.1f : 0.0f);
                        for (int j = 0; j < cols; ++j) {
                            float sd = j <= NP2 ? -1.0f : 1.0f;
                            float t = j <= NP2 ? 1.0f - j / float(NP2) : (j - NP2 - 1) / float(NP2);
                            float px = sd * bm * (0.22f + 0.78f * std::pow(t, 0.7f));
                            float py = k + (h - k) * t, pz = sternc + u * LLc;
                            int idx0 = i * cols + j;
                            grid[idx0] = {px, py, pz};
                            uvs[idx0] = {u * LLc * 0.32f, t * 2.2f};
                            colsA[idx0] = inner ? HexColor(0xb28a54) : paint(t);
                        }
                    }
                    for (int i = 0; i < NS2; ++i) for (int j = 0; j < cols - 1; ++j) {
                        int A = i * cols + j, B = A + 1, Cc = A + cols, D = Cc + 1;
                        Vec3 pA = grid[A], pB = grid[B], pC = grid[Cc], pD = grid[D];
                        Vec3 nrm = Cross(pB - pA, pC - pA);
                        if (nrm.LenSq() < 1e-6f) nrm = {0, 1, 0}; else nrm = nrm.Normalized();
                        if (inner) nrm = -nrm;
                        Vec4 vc = (colsA[A] + colsA[B] + colsA[Cc] + colsA[D]) * 0.25f;
                        cb.AddQuad(pA, pB, pD, pC, nrm, vc, uvs[A], uvs[B], uvs[D], uvs[Cc]);
                    }
                    if (!inner) {
                        for (int i = 0; i < NS2; ++i) {
                            float u0 = i / float(NS2), u1 = (i + 1) / float(NS2);
                            for (int sd = -1; sd <= 1; sd += 2) {
                                Vec3 o0{sd * beamC(u0), hgC(u0), sternc + u0 * LLc}, i0{sd * beamC(u0) * 0.92f, hgC(u0) - 0.04f, sternc + u0 * LLc};
                                Vec3 o1{sd * beamC(u1), hgC(u1), sternc + u1 * LLc}, i1{sd * beamC(u1) * 0.92f, hgC(u1) - 0.04f, sternc + u1 * LLc};
                                cb.AddQuad(o0, i0, i1, o1, {0, 1, 0}, HexColor(0x986736));
                            }
                        }
                    }
                };
                loftC(false); loftC(true);
                // Stern transom wall (low open step center for cargo gangway!) & wide teak planking deck
                for (int sd : {-1, 1}) {
                    cb.AddBox(Mat4::TRS({sd * 1.12f, 0.78f, sternc + 0.05f}, Quat::Identity(), {0.86f, 0.44f, 0.12f}), navy);
                }
                for (int i = 0; i < NS2; ++i) {
                    float u0 = i / float(NS2), u1 = (i + 1) / float(NS2);
                    auto fx = [&](float u) {
                        float bm = beamC(u) * 0.92f, h = hgC(u) - 0.04f, k = kyC(u) + 0.1f, yf = std::max(y0c, k + 0.02f);
                        float t = Clamp01((yf - k) / (h - k));
                        return Vec3{bm * (0.22f + 0.78f * std::pow(t, 0.7f)), yf, sternc + u * LLc};
                    };
                    Vec3 r0 = fx(u0), l0 = {-r0.x, r0.y, r0.z}, r1 = fx(u1), l1 = {-r1.x, r1.y, r1.z};
                    cb.AddQuad(l0, r0, r1, l1, {0, 1, 0}, HexColor(0xa67c4c), {0, r0.z * 0.35f}, {1, r0.z * 0.35f}, {1, r1.z * 0.35f}, {0, r1.z * 0.35f});
                }

                // Forward Pilot Bridge Console & Captain Seat at Z = +1.50 (wheel at Z = +1.75)
                cb.AddBox(Mat4::TRS({0, y0c + 0.45f, 2.25f}, Quat::Identity(), {1.92f, 0.90f, 0.14f}), navy);
                cb.AddBox(Mat4::TRS({0, y0c + 0.95f, 1.98f}, Quat::Identity(), {1.84f, 0.16f, 0.56f}), navy);
                cb.AddBox(Mat4::TRS({0, y0c + 1.12f, 1.82f}, Quat::EulerDeg(-15, 0, 0), {0.16f, 0.32f, 0.16f}), dark);
                cb.AddBox(Mat4::TRS({0.48f, y0c + 1.10f, 2.02f}, Quat::Identity(), {0.34f, 0.22f, 0.20f}), dark);
                cb.AddBox(Mat4::TRS({0.48f, y0c + 1.13f, 2.13f}, Quat::Identity(), {0.26f, 0.14f, 0.02f}), HexColor(0x4ef0d0));
                cg.AddBox(Mat4::TRS({0, y0c + 1.48f, 2.26f}, Quat::EulerDeg(-8, 0, 0), {1.82f, 0.92f, 0.04f}), glassCol);
                cb.AddBox(Mat4::TRS({-0.88f, y0c + 1.48f, 2.24f}, Quat::EulerDeg(-8, 0, 0), {0.09f, 0.96f, 0.10f}), wh);
                cb.AddBox(Mat4::TRS({ 0.88f, y0c + 1.48f, 2.24f}, Quat::EulerDeg(-8, 0, 0), {0.09f, 0.96f, 0.10f}), wh);
                // Hull-contoured wide ship canopy roof (follows beamC(u) * 0.88 from aft tent to helm bridge)
                {
                    constexpr int NRC = 12;
                    const float zMin = -1.78f, zMax = 2.45f, yRoof = y0c + 2.12f;
                    auto roofHalfW = [&](float z) {
                        float u = Clamp01((z - sternc) / LLc);
                        return beamC(u) * 0.88f;
                    };
                    for (int k = 0; k < NRC; ++k) {
                        float z0 = Lerp(zMin, zMax, float(k) / NRC);
                        float z1 = Lerp(zMin, zMax, float(k + 1) / NRC);
                        float w0 = roofHalfW(z0), w1 = roofHalfW(z1);
                        float crown = 0.10f;
                        // Crowned top & underside ceiling (left half & right half for sleek marine camber)
                        cb.AddQuad({-w0, yRoof, z0}, {0.0f, yRoof + crown, z0}, {0.0f, yRoof + crown, z1}, {-w1, yRoof, z1}, {-0.08f, 1.0f, 0.0f}, wh);
                        cb.AddQuad({0.0f, yRoof + crown, z0}, {w0, yRoof, z0}, {w1, yRoof, z1}, {0.0f, yRoof + crown, z1}, { 0.08f, 1.0f, 0.0f}, wh);
                        cb.AddQuad({-w0, yRoof - 0.07f, z0}, {-w1, yRoof - 0.07f, z1}, {0.0f, yRoof + crown - 0.07f, z1}, {0.0f, yRoof + crown - 0.07f, z0}, {0, -1, 0}, teak);
                        cb.AddQuad({0.0f, yRoof + crown - 0.07f, z0}, {0.0f, yRoof + crown - 0.07f, z1}, {w1, yRoof - 0.07f, z1}, {w0, yRoof - 0.07f, z0}, {0, -1, 0}, teak);
                        // Side trim fascia
                        cb.AddQuad({-w0, yRoof - 0.08f, z0}, {-w0, yRoof, z0}, {-w1, yRoof, z1}, {-w1, yRoof - 0.08f, z1}, {-1, 0, 0}, navy);
                        cb.AddQuad({ w0, yRoof, z0}, { w0, yRoof - 0.08f, z0}, { w1, yRoof - 0.08f, z1}, { w1, yRoof, z1}, { 1, 0, 0}, navy);
                    }
                    float wF = roofHalfW(zMax), wB = roofHalfW(zMin);
                    cb.AddQuad({-wF, yRoof - 0.07f, zMax}, {0, yRoof + 0.03f, zMax}, {0, yRoof + 0.10f, zMax}, {-wF, yRoof, zMax}, {0, 0, 1}, navy);
                    cb.AddQuad({0, yRoof + 0.03f, zMax}, {wF, yRoof - 0.07f, zMax}, {wF, yRoof, zMax}, {0, yRoof + 0.10f, zMax}, {0, 0, 1}, navy);
                    cb.AddQuad({wB, yRoof - 0.07f, zMin}, {0, yRoof + 0.03f, zMin}, {0, yRoof + 0.10f, zMin}, {wB, yRoof, zMin}, {0, 0, -1}, navy);
                    cb.AddQuad({0, yRoof + 0.03f, zMin}, {-wB, yRoof - 0.07f, zMin}, {-wB, yRoof, zMin}, {0, yRoof + 0.10f, zMin}, {0, 0, -1}, navy);
                    // Slim perimeter stainless support stanchions
                    float stZ[3] = {2.12f, 0.35f, -1.62f};
                    for (float sz : stZ) {
                        float sx = roofHalfW(sz) * 0.94f;
                        cb.AddCylinder({-sx, y0c + 0.45f, sz}, {0, 1, 0}, yRoof - (y0c + 0.45f), 0.038f, 0.038f, 6, steel);
                        cb.AddCylinder({ sx, y0c + 0.45f, sz}, {0, 1, 0}, yRoof - (y0c + 0.45f), 0.038f, 0.038f, 6, steel);
                    }
                }
                // Captain Seat aligned to {0, 0.74, +1.50}
                cb.AddCylinder({0, y0c + 0.01f, 1.38f}, {0, 1, 0}, 0.64f, 0.055f, 0.055f, 10, steel);
                cb.AddBox(Mat4::TRS({0, 1.22f, 1.38f}, Quat::Identity(), {0.54f, 0.11f, 0.44f}), navy);
                cb.AddBox(Mat4::TRS({0, 1.52f, 1.17f}, Quat::EulerDeg(-10, 0, 0), {0.52f, 0.52f, 0.10f}), navy);
                // Bow Mast & Nav Lights
                cb.AddCylinder({0, 0.65f, 3.35f}, {0, 1, 0}, 3.2f, 0.065f, 0.045f, 8, steel);
                cb.AddBox(Mat4::TRS({0, 3.20f, 3.35f}, Quat::Identity(), {1.05f, 0.06f, 0.06f}), steel);
                cb.AddBlob({0, 3.92f, 3.35f}, {0.10f, 0.10f, 0.10f}, 0, 1, HexColor(0xfff0aa), 4, 6);

                // Built-in Port Expedition Camp Tent at local {-0.90, y0c, -1.35} facing inboard (+X)
                Vec4 olive = HexColor(0x4a5238), beige = HexColor(0xa69874), quilt = HexColor(0x466b7e), pil = HexColor(0xd6ceb6);
                const float tx = -0.90f, tz = -1.35f, tW = 1.18f, tL = 1.98f, tH = 1.48f, tE = 0.38f;
                cb.AddBox(Mat4::TRS({tx, y0c + 0.04f, tz}, Quat::Identity(), {tW, 0.07f, tL}), HexColor(0x5a503a));
                // Back outer wall (-X) + Front open doorway facing +X + front/back ends + roof slopes
                cb.AddQuad({tx - tW*0.5f, y0c, tz - tL*0.5f}, {tx - tW*0.5f, y0c, tz + tL*0.5f}, {tx - tW*0.5f, y0c + tE, tz + tL*0.5f}, {tx - tW*0.5f, y0c + tE, tz - tL*0.5f}, {-1, 0, 0}, olive);
                cb.AddQuad({tx - tW*0.55f, y0c + tE, tz - tL*0.5f}, {tx - tW*0.55f, y0c + tE, tz + tL*0.5f}, {tx, y0c + tH, tz + tL*0.5f}, {tx, y0c + tH, tz - tL*0.5f}, {-0.7f, 0.7f, 0}, olive);
                cb.AddQuad({tx + tW*0.55f, y0c + tE, tz + tL*0.5f}, {tx + tW*0.55f, y0c + tE, tz - tL*0.5f}, {tx, y0c + tH, tz - tL*0.5f}, {tx, y0c + tH, tz + tL*0.5f}, { 0.7f, 0.7f, 0}, olive);
                cb.AddQuad({tx - tW*0.5f, y0c, tz - tL*0.5f}, {tx + tW*0.5f, y0c, tz - tL*0.5f}, {tx + tW*0.5f, y0c + tE, tz - tL*0.5f}, {tx - tW*0.5f, y0c + tE, tz - tL*0.5f}, {0,0,-1}, olive);
                cb.AddTriCCW({tx - tW*0.5f, y0c + tE, tz - tL*0.5f}, {tx, y0c + tH, tz - tL*0.5f}, {tx + tW*0.5f, y0c + tE, tz - tL*0.5f}, {0,0,-1}, {0,0},{0.5f,1},{1,0}, olive);
                cb.AddQuad({tx + tW*0.5f, y0c, tz + tL*0.5f}, {tx - tW*0.5f, y0c, tz + tL*0.5f}, {tx - tW*0.5f, y0c + tE, tz + tL*0.5f}, {tx + tW*0.5f, y0c + tE, tz + tL*0.5f}, {0,0,1}, olive);
                cb.AddTriCCW({tx + tW*0.5f, y0c + tE, tz + tL*0.5f}, {tx, y0c + tH, tz + tL*0.5f}, {tx - tW*0.5f, y0c + tE, tz + tL*0.5f}, {0,0,1}, {0,0},{0.5f,1},{1,0}, olive);
                cb.AddBox(Mat4::TRS({tx - 0.14f, y0c + 0.16f, tz}, Quat::Identity(), {0.66f, 0.16f, 1.54f}), quilt);
                cb.AddBlob({tx - 0.14f, y0c + 0.28f, tz + 0.56f}, {0.22f, 0.06f, 0.14f}, 0, 2, pil, 4, 6);
                cb.AddCylinder({tx + tW*0.52f, y0c, tz - tL*0.42f}, {0, 1, 0}, tE + 0.08f, 0.025f, 0.025f, 6, beige);
                cb.AddCylinder({tx + tW*0.52f, y0c, tz + tL*0.42f}, {0, 1, 0}, tE + 0.08f, 0.025f, 0.025f, 6, beige);

                // Built-in Outdoor Insulated Stone Campfire Pit at Starboard-Aft {0.96, y0c, -2.02}
                const float fx0 = 0.96f, fz0 = -2.02f;
                cb.AddCylinder({fx0, y0c, fz0}, {0, 1, 0}, 0.09f, 0.58f, 0.54f, 12, HexColor(0x4a4c54));
                for (int k = 0; k < 10; ++k) {
                    float a = k * kTau / 10.0f;
                    cb.AddBlob({fx0 + std::cos(a) * 0.44f, y0c + 0.12f, fz0 + std::sin(a) * 0.44f}, {0.13f, 0.09f, 0.13f}, 0.2f, 300 + k, HexColor(0x888692), 4, 6);
                }
                for (int k = 0; k < 6; ++k) {
                    float a = k * kTau / 6.0f + 0.3f;
                    cb.AddCylinder({fx0 + std::cos(a) * 0.24f, y0c + 0.09f, fz0 + std::sin(a) * 0.24f},
                                   {-std::cos(a) * 0.45f, 0.9f, -std::sin(a) * 0.45f}, 0.56f, 0.042f, 0.032f, 6, HexColor(0x9a6b42));
                }
                cb.AddBlob({fx0, y0c + 0.09f, fz0}, {0.16f, 0.05f, 0.16f}, 0.1f, 315, HexColor(0xff5a18), 3, 5);

                // Built-in Starboard Workbench at {1.05, y0c, +0.15} (separate mesh for craftTableTop UV texture!)
                const float wx0 = 1.05f, wz0 = 0.15f;
                cm.AddBox(Mat4::TRS({wx0, y0c + 0.40f, wz0}, Quat::Identity(), {0.78f, 0.80f, 0.78f}), HexColor(0xa6743d), 1.0f);
                cm.AddBox(Mat4::TRS({wx0, y0c + 0.85f, wz0}, Quat::Identity(), {0.86f, 0.10f, 0.86f}), {1, 1, 1, 1}, 1.0f);
                for (int sz : {-1, 1}) for (int sx : {-1, 1}) {
                    cm.AddBox(Mat4::TRS({wx0 + sx * 0.36f, y0c + 0.40f, wz0 + sz * 0.36f}, Quat::Identity(), {0.11f, 0.80f, 0.11f}), HexColor(0x5b3a1c));
                }

                cb.Upload(boatCampHull);
                cg.Upload(boatCampGlass);
                cm.Upload(boatCampBench);
            }
        }

        // Torch (twisted bark shaft + rope wrap + charred twigs + coal head)
        {
            MeshBuilder mb;
            mb.AddCylinder({0, 0, 0}, {0, 1, 0}, 1.32f, 0.05f, 0.065f, 8, HexColor(0xcfa884));
            for (int k = 0; k < 5; ++k) mb.AddCylinder({0, 1.05f + k * 0.04f, 0}, {0, 1, 0}, 0.025f, 0.075f, 0.075f, 10, HexColor(0xe0cfa8));
            mb.AddCylinder({0, 1.24f, 0}, {0, 1, 0}, 0.22f, 0.08f, 0.072f, 8, HexColor(0x281c16));
            mb.Upload(torchBody);
        }

        // Stormproof Brass Lantern (placeable frame + warm glass core)
        {
            MeshBuilder mb;
            Vec4 brass = HexColor(0x6e542a), darkFe = HexColor(0x2d2d34), glow = HexColor(0xffbe46);
            mb.AddBox(Mat4::TRS({0, 0.04f, 0}, Quat::Identity(), {0.28f, 0.08f, 0.28f}), darkFe);
            mb.AddBox(Mat4::TRS({0, 0.26f, 0}, Quat::Identity(), {0.18f, 0.34f, 0.18f}), glow);
            for (int sx : {-1, 1}) for (int sz : {-1, 1}) {
                mb.AddBox(Mat4::TRS({sx * 0.10f, 0.26f, sz * 0.10f}, Quat::Identity(), {0.03f, 0.38f, 0.03f}), darkFe);
            }
            mb.AddBox(Mat4::TRS({0, 0.46f, 0}, Quat::Identity(), {0.30f, 0.06f, 0.30f}), brass);
            mb.AddBox(Mat4::TRS({0, 0.52f, 0}, Quat::Identity(), {0.16f, 0.06f, 0.16f}), darkFe);
            mb.Upload(lanternMesh);
        }

        // Flying Arrow Projectile (oriented along +Z forward)
        {
            MeshBuilder mb;
            mb.AddCylinder({0, 0, -0.34f}, {0, 0, 1}, 0.66f, 0.016f, 0.015f, 6, HexColor(0x8a5a2c));
            mb.AddCylinder({0, 0, 0.30f}, {0, 0, 1}, 0.14f, 0.038f, 0.004f, 4, HexColor(0xb8c0cc));
            mb.AddBox(Mat4::TRS({0, 0, -0.30f}, Quat::Identity(), {0.09f, 0.012f, 0.14f}), HexColor(0xece6d8));
            mb.AddBox(Mat4::TRS({0, 0, -0.30f}, Quat::Identity(), {0.012f, 0.09f, 0.14f}), HexColor(0xece6d8));
            mb.Upload(arrowMesh);
        }

        // Dynamic Unit Bowstring & Rope Segment (+Y length 1.0)
        {
            MeshBuilder mb;
            mb.AddCylinder({0, 0, 0}, {0, 1, 0}, 1.0f, 0.006f, 0.006f, 5, HexColor(0xf4f0e4));
            mb.Upload(bowStringSeg);
            mb.Clear();
            mb.AddCylinder({0, 0, 0}, {0, 1, 0}, 1.0f, 0.024f, 0.024f, 6, HexColor(0xd4aa68));
            mb.Upload(ropeSeg);
        }

        // Campfire (stone ring + burning crossed logs + embers + ash)
        {
            MeshBuilder mb;
            for (int k = 0; k < 11; ++k) {
                float a = k * kTau / 11.0f;
                mb.AddBlob({std::cos(a) * 0.62f, 0.09f, std::sin(a) * 0.62f}, {0.17f, 0.11f, 0.16f}, 0.25f, 200 + k, HexColor(0x888692), 4, 6);
            }
            for (int k = 0; k < 7; ++k) {
                float a = k * kTau / 7.0f + 0.3f;
                mb.AddCylinder({std::cos(a) * 0.34f, 0.06f, std::sin(a) * 0.34f}, {-std::cos(a) * 0.45f, 0.9f, -std::sin(a) * 0.45f},
                               0.76f, 0.055f, 0.045f, 7, HexColor(0x9a6b42));
            }
            for (int k = 0; k < 6; ++k) {
                float a = k * kTau / 6.0f;
                mb.AddBlob({std::cos(a) * 0.12f, 0.05f, std::sin(a) * 0.12f}, {0.08f, 0.045f, 0.08f}, 0.2f, 240 + k, HexColor(0xff4a10), 3, 5);
            }
            mb.Upload(fireLogs);

            mb.Clear();
            mb.AddQuad({-1.6f, 0.03f, -1.6f}, {1.6f, 0.03f, -1.6f}, {1.6f, 0.03f, 1.6f}, {-1.6f, 0.03f, 1.6f}, {0, 1, 0}, {1,1,1,1});
            mb.Upload(fireGlowDisc);
        }

        // Minecraft-style Workbench / Meja Kerja (1.0 x 1.0 x 1.0m)
        {
            MeshBuilder mb;
            Vec4 wood = HexColor(0xa6743d), dk = HexColor(0x5b3a1c), topC = {1, 1, 1, 1};
            mb.AddBox(Mat4::TRS({0, 0.45f, 0}, Quat::Identity(), {0.92f, 0.90f, 0.92f}), wood, 1.0f);
            mb.AddBox(Mat4::TRS({0, 0.95f, 0}, Quat::Identity(), {1.00f, 0.10f, 1.00f}), topC, 1.0f);
            for (int sz = -1; sz <= 1; sz += 2) for (int sx = -1; sx <= 1; sx += 2) {
                mb.AddBox(Mat4::TRS({sx * 0.43f, 0.45f, sz * 0.43f}, Quat::Identity(), {0.14f, 0.90f, 0.14f}), dk);
            }
            // Side miniature crafting tools (hammer + saw + shelf trim)
            mb.AddBox(Mat4::TRS({0, 0.56f, 0.47f}, Quat::Identity(), {0.55f, 0.06f, 0.04f}), dk);
            mb.AddBox(Mat4::TRS({-0.18f, 0.46f, 0.47f}, Quat::Identity(), {0.06f, 0.34f, 0.04f}), wood);
            mb.AddBox(Mat4::TRS({-0.18f, 0.62f, 0.47f}, Quat::Identity(), {0.20f, 0.08f, 0.05f}), HexColor(0x9a9ea8));
            mb.AddBox(Mat4::TRS({ 0.20f, 0.45f, 0.47f}, Quat::Identity(), {0.14f, 0.32f, 0.03f}), HexColor(0xb8bcc6));
            mb.Upload(craftTable);
        }

        // Olive & Beige Canvas Tent + Poles + Bed + Pillow matching buildTent() (script.js:924-947)
        {
            MeshBuilder mb;
            Vec4 olive = HexColor(0x4a5238), beige = HexColor(0xa69874), floorC = HexColor(0x6e644c);
            Vec4 quilt = HexColor(0x466b7e), pil = HexColor(0xd6ceb6), pole = HexColor(0x8a5a2c);
            constexpr float S = 1.7f, W = 2.3f * S, L = 2.3f * S, Hh = 1.55f * S, E = 0.4f * S, hw = W * 0.5f + 0.1f * S;
            mb.AddBox(Mat4::TRS({0, 0.04f, 0}, Quat::Identity(), {W * 0.94f, 0.08f, L * 0.96f}), floorC);
            // Side walls + roof slopes
            mb.AddQuad({-W * 0.5f, 0, -L * 0.5f}, {-W * 0.5f, 0, L * 0.5f}, {-W * 0.5f, E + 0.1f, L * 0.5f}, {-W * 0.5f, E + 0.1f, -L * 0.5f}, {-1, 0, 0}, olive);
            mb.AddQuad({ W * 0.5f, 0, L * 0.5f}, { W * 0.5f, 0,-L * 0.5f}, { W * 0.5f, E + 0.1f,-L * 0.5f}, { W * 0.5f, E + 0.1f, L * 0.5f}, { 1, 0, 0}, olive);
            mb.AddQuad({-hw, E, -L * 0.5f - 0.15f}, {-hw, E, L * 0.5f + 0.15f}, {0, Hh, L * 0.5f + 0.15f}, {0, Hh, -L * 0.5f - 0.15f}, {-0.75f, 0.65f, 0}, olive);
            mb.AddQuad({ hw, E,  L * 0.5f + 0.15f}, { hw, E,-L * 0.5f - 0.15f}, {0, Hh,-L * 0.5f - 0.15f}, {0, Hh,  L * 0.5f + 0.15f}, { 0.75f, 0.65f, 0}, olive);
            mb.AddQuad({-W * 0.5f, 0, -L * 0.5f}, { W * 0.5f, 0, -L * 0.5f}, { W * 0.5f, E, -L * 0.5f}, {-W * 0.5f, E, -L * 0.5f}, {0, 0, -1}, olive);
            mb.AddTriCCW({-W * 0.5f, E, -L * 0.5f}, {0, Hh, -L * 0.5f}, {W * 0.5f, E, -L * 0.5f}, {0, 0, -1}, {0,0},{0.5f,1},{1,0}, olive);
            // Front rolled doorway flaps & ridge pole
            mb.AddQuad({-W * 0.48f, 0, L * 0.5f + 0.04f}, {-W * 0.25f, 0, L * 0.5f + 0.04f}, {-W * 0.14f, E + 0.6f, L * 0.5f + 0.04f}, {-W * 0.48f, E, L * 0.5f + 0.04f}, {0,0,1}, beige);
            mb.AddQuad({ W * 0.25f, 0, L * 0.5f + 0.04f}, { W * 0.48f, 0, L * 0.5f + 0.04f}, { W * 0.48f, E, L * 0.5f + 0.04f}, { W * 0.14f, E + 0.6f, L * 0.5f + 0.04f}, {0,0,1}, beige);
            mb.AddCylinder({0, 0, L * 0.5f + 0.08f}, {0, 1, 0}, Hh + 0.08f, 0.03f, 0.03f, 6, pole);
            mb.AddCylinder({0, Hh - 0.02f, -L * 0.5f - 0.15f}, {0, 0, 1}, L + 0.35f, 0.028f, 0.028f, 6, pole);
            // Quilted sleeping bed inside
            mb.AddBox(Mat4::TRS({0, 0.09f, -0.4f * S}, Quat::Identity(), {0.9f * S, 0.08f, 1.42f * S}), pole);
            mb.AddBlob({0, 0.16f * S, -0.4f * S}, {0.42f * S, 0.08f * S, 0.66f * S}, 0, 1, quilt, 5, 8);
            mb.AddBlob({0, 0.26f * S, -0.9f * S}, {0.18f * S, 0.045f * S, 0.12f * S}, 0, 2, pil, 4, 6);
            mb.Upload(tentMesh);
        }

        // Multi-puff Soft Cloud Cluster matching script.js:324
        {
            MeshBuilder mb;
            Mulberry rng(1234u);
            for (int k = 0; k < 4; ++k) {
                Vec3 pos{(k - 1.5f) * 0.48f + (rng.Next() - 0.5f) * 0.18f, (rng.Next() - 0.5f) * 0.25f, (rng.Next() - 0.5f) * 0.35f};
                Vec3 rad{0.52f + rng.Next() * 0.25f, 0.36f + rng.Next() * 0.18f, 0.42f + rng.Next() * 0.22f};
                mb.AddBlob(pos, rad, 0.08f, uint32_t(k + 1), {1, 1, 1, 1}, 3, 6);
            }
            mb.Upload(cloudCluster);
        }

        // Quads, SkyDome, Overcast Hemisphere
        {
            MeshBuilder mb;
            mb.AddBillboardQuad(1.0f, 1.0f, {1, 1, 1, 1});
            mb.Upload(dropQuad);

            mb.Clear();
            mb.AddQuad({-0.5f, 0, 0}, {0.5f, 0, 0}, {0.5f, 1, 0}, {-0.5f, 1, 0}, {0, 0, -1}, {1, 1, 1, 1}, {0,0},{1,0},{1,1},{0,1});
            mb.Upload(flameQuad);

            mb.Clear();
            mb.AddBlob({0, 0, 0}, {1, 1, 1}, 0, 1, {1, 1, 1, 1}, 14, 24);
            mb.Upload(skyDome);

            // Overcast dome (top hemisphere)
            mb.Clear();
            for (int r = 0; r < 8; ++r) {
                float th0 = r * kHalfPi / 8.0f, th1 = (r + 1) * kHalfPi / 8.0f;
                for (int s = 0; s < 20; ++s) {
                    float ph0 = s * kTau / 20.0f, ph1 = (s + 1) * kTau / 20.0f;
                    auto sp = [](float th, float ph) {
                        return Vec3{std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph)};
                    };
                    Vec3 p0 = sp(th0, ph0), p1 = sp(th0, ph1), p2 = sp(th1, ph1), p3 = sp(th1, ph0);
                    float u0 = s / 20.0f, u1 = (s + 1) / 20.0f, v0 = r / 8.0f, v1 = (r + 1) / 8.0f;
                    if (r == 0) mb.AddTriCCW(p0, p3, p2, -p0, {u0,v0}, {u0,v1}, {u1,v1}, {1,1,1,1});
                    else mb.AddQuad(p0, p3, p2, p1, -p0, {1,1,1,1}, {u0,v0}, {u0,v1}, {u1,v1}, {u1,v0});
                }
            }
            mb.Upload(overcastDome);

            // 700 twinkling star billboards on celestial dome
            mb.Clear();
            Mulberry sr(9991u);
            for (int i = 0; i < 650; ++i) {
                float u = sr.Next(), v = sr.Next() * kTau;
                float y = 0.04f + u * 0.96f, rad = std::sqrt(std::max(0.0f, 1.0f - y * y));
                Vec3 dir{std::cos(v) * rad, y, std::sin(v) * rad};
                float sz = 0.0032f + sr.Next() * 0.0042f;
                float b = 0.65f + 0.35f * sr.Next();
                mb.AddLeafCard(dir, -dir, 0.0f, sz, sz, {b, b * 1.02f, 1.0f, 1.0f}, -dir);
            }
            mb.Upload(starPoints);

            mb.Clear(); mb.AddBox(Mat4::Identity(), {1, 1, 1, 1}); mb.Upload(unitCube);

            // Genshin Elemental Skill 3D VFX Meshes (Disc / Magic Circle, Crescent Slash Wave, Cyclone Pillar, Meteor Orb)
            mb.Clear();
            mb.AddQuad({-1, 0, -1}, {1, 0, -1}, {1, 0, 1}, {-1, 0, 1}, {0, 1, 0}, {1, 1, 1, 1}, {0, 0}, {1, 0}, {1, 1}, {0, 1});
            mb.Upload(vfxDisc);

            mb.Clear();
            {
                const int seg = 24;
                std::vector<Vertex> cv;
                std::vector<uint32_t> ci;
                for (int i = 0; i <= seg; ++i) {
                    float u = float(i) / float(seg);
                    float ang = Lerp(-76.0f, 76.0f, u) * kDeg2Rad;
                    float arc = std::sin(u * kPi);
                    float rIn = Lerp(1.42f, 0.84f, arc);
                    float rOut = Lerp(1.52f, 2.15f, arc);
                    float sx = std::sin(ang), cz = std::cos(ang);
                    cv.push_back({{sx * rIn,  0.03f, cz * rIn},  {0, 1, 0}, {u, 0.0f}, {1, 1, 1, 1}});
                    cv.push_back({{sx * rOut, 0.00f, cz * rOut}, {0, 1, 0}, {u, 1.0f}, {1, 1, 1, 1}});
                }
                for (int i = 0; i < seg; ++i) {
                    uint32_t b = uint32_t(i * 2);
                    ci.push_back(b); ci.push_back(b + 2); ci.push_back(b + 3);
                    ci.push_back(b); ci.push_back(b + 3); ci.push_back(b + 1);
                }
                vfxCrescent.Upload(cv, ci, false);
            }

            {
                const int seg = 24, stacks = 4;
                std::vector<Vertex> pv;
                std::vector<uint32_t> pi;
                for (int j = 0; j <= stacks; ++j) {
                    float v = float(j) / float(stacks);
                    float rad = Lerp(0.56f, 1.15f, v);
                    for (int i = 0; i <= seg; ++i) {
                        float u = float(i) / float(seg);
                        float ang = u * kTau;
                        float cx = std::cos(ang), sz = std::sin(ang);
                        pv.push_back({{cx * rad, v, sz * rad}, {cx, 0.25f, sz}, {u, v}, {1, 1, 1, 1}});
                    }
                }
                int stride = seg + 1;
                for (int j = 0; j < stacks; ++j) {
                    for (int i = 0; i < seg; ++i) {
                        uint32_t a = uint32_t(j * stride + i);
                        uint32_t b = uint32_t((j + 1) * stride + i);
                        pi.push_back(a); pi.push_back(b); pi.push_back(b + 1);
                        pi.push_back(a); pi.push_back(b + 1); pi.push_back(a + 1);
                    }
                }
                vfxPillar.Upload(pv, pi, false);
            }

            mb.Clear();
            mb.AddBlob({0, 0, 0}, {1, 1, 1}, 0.0f, 777, {1, 1, 1, 1}, 8, 14);
            mb.Upload(vfxOrb);

            // Real-time Main Menu 3D Snow Campsite Meshes (ground drifts, snowy tiered pine, camp spear, snow-capped peaks)
            {
                const int N = 36;
                const float span = 62.0f;
                std::vector<Vertex> gv;
                std::vector<uint32_t> gi;
                gv.reserve((N + 1) * (N + 1));
                auto hAt = [](float px, float pz) { return MenuSnowH(px, pz); };
                for (int j = 0; j <= N; ++j) {
                    float v = float(j) / float(N);
                    float pz = Lerp(-18.0f, 44.0f, v);
                    for (int i = 0; i <= N; ++i) {
                        float u = float(i) / float(N);
                        float px = (u - 0.5f) * span;
                        float py = hAt(px, pz);
                        float hx = hAt(px + 0.45f, pz) - hAt(px - 0.45f, pz);
                        float hz = hAt(px, pz + 0.45f) - hAt(px, pz - 0.45f);
                        Vec3 nrm = Vec3{-hx, 0.90f, -hz}.Normalized();
                        Vec4 vc = LerpColor(HexColor(0xe6efff), HexColor(0xf8fbff), Clamp01(py * 0.25f + 0.35f));
                        gv.push_back({{px, py, pz}, nrm, {u * 14.0f, v * 14.0f}, vc});
                    }
                }
                int row = N + 1;
                for (int j = 0; j < N; ++j) {
                    for (int i = 0; i < N; ++i) {
                        uint32_t a = uint32_t(j * row + i);
                        uint32_t b = uint32_t((j + 1) * row + i);
                        gi.push_back(a); gi.push_back(a + 1); gi.push_back(b + 1);
                        gi.push_back(a); gi.push_back(b + 1); gi.push_back(b);
                    }
                }
                menuSnowGround.Upload(gv, gi, false);
            }

            mb.Clear();
            {
                Vec4 bark = HexColor(0x2a1810);
                Vec4 needle = HexColor(0x102820), needleTop = HexColor(0x16382b), snowCap = HexColor(0xdbe8f8);
                mb.AddCylinder({0, -0.25f, 0}, {0, 1, 0}, 1.55f, 0.25f, 0.16f, 7, bark);
                float tiers[3][4] = {{1.05f, 2.55f, 1.55f, 0.24f}, {2.40f, 2.25f, 1.25f, 0.18f}, {3.65f, 1.85f, 0.92f, 0.04f}};
                for (int t = 0; t < 3; ++t) {
                    float y0 = tiers[t][0], h = tiers[t][1], rB = tiers[t][2], rT = tiers[t][3];
                    mb.AddCylinder({0, y0, 0}, {0, 1, 0}, h, rB, rT, 9, t == 2 ? needleTop : needle);
                    float capY = y0 + h * 0.62f, capH = h * 0.39f + 0.04f;
                    float capRB = Lerp(rB, rT, 0.56f) * 1.03f;
                    mb.AddCylinder({0, capY, 0}, {0, 1, 0}, capH, capRB, rT * 0.92f, 9, snowCap);
                }
                mb.Upload(menuSnowPine);
            }

            mb.Clear();
            {
                Vec4 wood = HexColor(0x8a582b), iron = HexColor(0x98a4b4), gold = HexColor(0xc89a42);
                mb.AddCylinder({0, -0.82f, 0}, {0, 1, 0}, 2.24f, 0.028f, 0.026f, 8, wood);
                mb.AddBox(Mat4::TRS({0, 1.40f, 0}, Quat::Identity(), {0.068f, 0.048f, 0.068f}), gold);
                mb.AddCylinder({0, 1.42f, 0}, {0, 1, 0}, 0.34f, 0.056f, 0.004f, 4, iron);
                mb.Upload(menuSpear);
            }

            mb.Clear();
            {
                Vec4 darkMtn = HexColor(0x222c42), snowPk = HexColor(0xd2e0f5);
                mb.AddCylinder({0, -0.5f, 0}, {0, 1, 0}, 1.05f, 1.0f, 0.24f, 7, darkMtn);
                mb.AddCylinder({0, 0.50f, 0}, {0, 1, 0}, 0.52f, 0.52f, 0.02f, 7, snowPk);
                mb.Upload(menuSnowMtn);
            }
        }
    }

    void DestroyAll() {
        trunkTree.Destroy(); trunkBirch.Destroy(); trunkAutumn.Destroy(); trunkPine.Destroy();
        crownTree.Destroy(); crownBirch.Destroy(); crownAutumn.Destroy(); crownPine.Destroy();
        for (auto& c : cactus) c.Destroy();
        rock.Destroy(); ore.Destroy();
        bushWood.Destroy(); bushLeaves.Destroy(); bushBerries.Destroy(); grassMesh.Destroy();
        boatHull.Destroy(); boatGlass.Destroy(); boatWheel.Destroy(); boatCargo.Destroy(); boatCampHull.Destroy(); boatCampGlass.Destroy(); boatCampBench.Destroy();
        torchBody.Destroy(); lanternMesh.Destroy(); arrowMesh.Destroy(); bowStringSeg.Destroy(); ropeSeg.Destroy(); dynRope.Destroy(); dynTracer.Destroy(); fireLogs.Destroy(); fireGlowDisc.Destroy(); tentMesh.Destroy(); craftTable.Destroy();
        dropQuad.Destroy(); flameQuad.Destroy(); skyDome.Destroy(); overcastDome.Destroy();
        starPoints.Destroy(); cloudCluster.Destroy(); unitCube.Destroy();
        vfxDisc.Destroy(); vfxCrescent.Destroy(); vfxPillar.Destroy(); vfxOrb.Destroy();
        menuSnowGround.Destroy(); menuSnowPine.Destroy(); menuSpear.Destroy(); menuSnowMtn.Destroy();
    }
};

} // namespace rimba
