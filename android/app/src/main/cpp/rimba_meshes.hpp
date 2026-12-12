#pragma once
#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include <GLES3/gl3.h>
#include <vector>
#include <cmath>

namespace rimba {

struct Vertex {
    Vec3 pos;
    Vec3 nrm;
    Vec2 uv;
    Vec4 col;
};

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
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(uint32_t), idx.data(), GL_DYNAMIC_DRAW);
        indexCount = static_cast<GLsizei>(idx.size());
    }

    void Draw(GLenum mode = GL_TRIANGLES) const {
        if (!vao || indexCount <= 0) return;
        glBindVertexArray(vao);
        glDrawElements(mode, indexCount, GL_UNSIGNED_INT, nullptr);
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
        uint32_t i0 = static_cast<uint32_t>(verts.size());
        if (Dot(Cross(p1 - p0, p2 - p0), nrm) > 0.0f) {
            verts.push_back({p0, nrm, uv0, col});
            verts.push_back({p3, nrm, uv3, col});
            verts.push_back({p2, nrm, uv2, col});
            verts.push_back({p1, nrm, uv1, col});
        } else {
            verts.push_back({p0, nrm, uv0, col});
            verts.push_back({p1, nrm, uv1, col});
            verts.push_back({p2, nrm, uv2, col});
            verts.push_back({p3, nrm, uv3, col});
        }
        idx.push_back(i0); idx.push_back(i0 + 1); idx.push_back(i0 + 2);
        idx.push_back(i0); idx.push_back(i0 + 2); idx.push_back(i0 + 3);
    }

    void AddBox(const Mat4& M, const Vec4& col) {
        static const Vec3 p[8] = {
            {-0.5f,-0.5f,-0.5f},{0.5f,-0.5f,-0.5f},{0.5f,0.5f,-0.5f},{-0.5f,0.5f,-0.5f},
            {-0.5f,-0.5f, 0.5f},{0.5f,-0.5f, 0.5f},{0.5f,0.5f, 0.5f},{-0.5f,0.5f, 0.5f}
        };
        static const int f[6][4] = {{0,1,2,3},{5,4,7,6},{1,5,6,2},{4,0,3,7},{3,2,6,7},{4,5,1,0}};
        static const Vec3 fn[6] = {{0,0,-1},{0,0,1},{1,0,0},{-1,0,0},{0,1,0},{0,-1,0}};
        for (int k = 0; k < 6; ++k) {
            Vec3 n = M.TransformDir(fn[k]).Normalized();
            AddQuad(M.TransformPoint(p[f[k][0]]), M.TransformPoint(p[f[k][1]]),
                    M.TransformPoint(p[f[k][2]]), M.TransformPoint(p[f[k][3]]), n, col);
        }
    }

    void AddCylinder(const Vec3& base, const Vec3& dir, float len, float r0, float r1, int seg, const Vec4& col, bool caps = true) {
        Vec3 d = dir.Normalized();
        Vec3 u = Cross(d, std::abs(d.y) < 0.9f ? Vec3{0,1,0} : Vec3{1,0,0}).Normalized();
        Vec3 v = Cross(d, u).Normalized();
        for (int i = 0; i < seg; ++i) {
            float a0 = i * kTau / seg, a1 = (i + 1) * kTau / seg;
            Vec3 n0 = u * std::cos(a0) + v * std::sin(a0);
            Vec3 n1 = u * std::cos(a1) + v * std::sin(a1);
            Vec3 b0 = base + n0 * r0, b1 = base + n1 * r0;
            Vec3 t0 = base + d * len + n0 * r1, t1 = base + d * len + n1 * r1;
            Vec3 nm = (n0 + n1).Normalized();
            AddQuad(b0, b1, t1, t0, nm, col, {i / float(seg), 0}, {(i + 1) / float(seg), 0}, {(i + 1) / float(seg), 1}, {i / float(seg), 1});
            if (caps && r1 > 0.001f) AddTriCCW(base + d * len, t0, t1, d, {0.5f,0.5f}, {1,0}, {1,1}, col);
            if (caps && r0 > 0.001f) AddTriCCW(base, b1, b0, -d, {0.5f,0.5f}, {1,0}, {1,1}, col);
        }
    }

    void AddBlob(const Vec3& center, const Vec3& scale, float noiseAmp, uint32_t sd, const Vec4& col, int rings = 6, int segs = 10) {
        std::vector<Vec3> ringPts((rings + 1) * (segs + 1));
        for (int r = 0; r <= rings; ++r) {
            float phi = (r / float(rings)) * kPi;
            float sp = std::sin(phi), cp = std::cos(phi);
            for (int s = 0; s <= segs; ++s) {
                float th = (s / float(segs)) * kTau;
                Vec3 dir{sp * std::cos(th), cp, sp * std::sin(th)};
                float d = 1.0f + (noiseAmp > 0.0f ? (N2(dir.x * 2.1f + dir.y * 1.3f, dir.z * 2.1f - dir.y * 0.9f, sd) - 0.5f) * 2.0f * noiseAmp : 0.0f);
                ringPts[r * (segs + 1) + s] = center + Vec3{dir.x * scale.x * d, dir.y * scale.y * d, dir.z * scale.z * d};
            }
        }
        for (int r = 0; r < rings; ++r) {
            for (int s = 0; s < segs; ++s) {
                Vec3 p0 = ringPts[r * (segs + 1) + s];
                Vec3 p1 = ringPts[r * (segs + 1) + s + 1];
                Vec3 p2 = ringPts[(r + 1) * (segs + 1) + s + 1];
                Vec3 p3 = ringPts[(r + 1) * (segs + 1) + s];
                Vec3 nm = ((p0 + p1 + p2 + p3) * 0.25f - center).Normalized();
                AddQuad(p0, p1, p2, p3, nm, col);
            }
        }
    }

    void AddBillboardQuad(float w, float h, const Vec4& col) {
        // Vertical billboard in XY facing -Z: top has uv.y=0, bottom has uv.y=1
        AddQuad({-w * 0.5f, h * 0.5f, 0}, {w * 0.5f, h * 0.5f, 0},
                {w * 0.5f, -h * 0.5f, 0}, {-w * 0.5f, -h * 0.5f, 0}, {0, 0, -1}, col,
                {0, 0}, {1, 0}, {1, 1}, {0, 1});
    }

    void Upload(GPUMesh& m, bool dyn = false) const { m.Upload(verts, idx, dyn); }
};

inline Vec4 TerrainVertexColor(float h, Biome b, float x, float z, uint32_t sd) {
    Vec4 grass = HexColor(0x5da446), forest = HexColor(0x468339), autumn = HexColor(0xb66d32);
    Vec4 desert = HexColor(0xdcc278), beach = HexColor(0xe6d69a), snow = HexColor(0xe8eff8);
    Vec4 rock = HexColor(0x6e6f78), deep = HexColor(0x284e60);
    float n = FBM(x * 0.08f, z * 0.08f, sd + 901u, 2);
    Vec4 c = grass;
    switch (b) {
        case Biome::Air: c = LerpColor(deep, beach, SmoothStep(-4.5f, -0.35f, h)); break;
        case Biome::Beach: c = LerpColor(beach, grass, SmoothStep(-0.1f, 0.7f, h)); break;
        case Biome::Forest: c = LerpColor(forest, grass, n * 0.5f); break;
        case Biome::Autumn: c = LerpColor(autumn, HexColor(0xd49635), n); break;
        case Biome::Desert: c = LerpColor(desert, HexColor(0xcab068), n); break;
        case Biome::Snow: c = snow; break;
        case Biome::Mountain: c = LerpColor(rock, snow, SmoothStep(15.0f, 22.0f, h)); break;
        default: c = LerpColor(grass, HexColor(0x6eb64f), n * 0.6f); break;
    }
    return c;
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
            v[z * (N + 1) + x] = {{wx, inf.h, wz}, nrm, {wx * 0.2f, wz * 0.2f}, col, {inf.wGrass, inf.wSand, inf.wSnow}};
        }
    }
    // CCW viewed from +Y looking down in LookAtLH (+X right, +Z up): p0(0,0) -> p1(1,0) -> p2(1,1) -> p3(0,1)
    for (int z = 0; z < N; ++z) {
        for (int x = 0; x < N; ++x) {
            uint32_t i0 = z * (N + 1) + x;
            uint32_t i1 = i0 + 1;
            uint32_t i2 = i0 + (N + 1) + 1;
            uint32_t i3 = i0 + (N + 1);
            idx.push_back(i0); idx.push_back(i1); idx.push_back(i2);
            idx.push_back(i0); idx.push_back(i2); idx.push_back(i3);
        }
    }
    out.UploadTerrain(v, idx);
}

struct ObjectMeshBank {
    GPUMesh trunkTree, trunkBirch, trunkAutumn, trunkPine;
    GPUMesh crownTree, crownBirch, crownAutumn, crownPine;
    GPUMesh cactus, rock, ore, bush, grassMesh;
    GPUMesh boatHull, boatWheel, torchBody, fireLogs, tentMesh;
    GPUMesh dropQuad, flameQuad, skyDome, starSphere, unitCube;

    void BuildAll() {
        MeshBuilder mb;
        auto buildTrunk = [&](GPUMesh& dst, uint32_t colHex, float h, float r0, float r1) {
            mb.Clear();
            mb.AddCylinder({0,0,0}, {0,1,0}, h, r0, r1, 8, HexColor(colHex));
            mb.Upload(dst);
        };
        buildTrunk(trunkTree, 0xffffff, 4.2f, 0.36f, 0.22f);
        buildTrunk(trunkBirch, 0xffffff, 4.0f, 0.26f, 0.16f);
        buildTrunk(trunkAutumn, 0xffffff, 4.1f, 0.34f, 0.20f);
        buildTrunk(trunkPine, 0xffffff, 4.8f, 0.30f, 0.12f);

        auto buildCanopy = [&](GPUMesh& dst, uint32_t c0, uint32_t c1, float y, float rx, float ry) {
            mb.Clear();
            mb.AddBlob({0, y, 0}, {rx, ry, rx}, 0.14f, 11, HexColor(c0), 5, 8);
            mb.AddBlob({0.55f * rx, y - 0.35f, 0.35f * rx}, {rx * 0.65f, ry * 0.7f, rx * 0.65f}, 0.14f, 19, HexColor(c1), 4, 7);
            mb.AddBlob({-0.55f * rx, y - 0.3f, -0.35f * rx}, {rx * 0.65f, ry * 0.7f, rx * 0.65f}, 0.14f, 23, HexColor(c1), 4, 7);
            mb.Upload(dst);
        };
        buildCanopy(crownTree, 0x3b8c32, 0x4ca43e, 4.8f, 2.0f, 1.55f);
        buildCanopy(crownBirch, 0x62ab44, 0x76bf4e, 4.5f, 1.65f, 1.4f);
        buildCanopy(crownAutumn, 0xd46a28, 0xe49234, 4.7f, 1.95f, 1.5f);

        mb.Clear();
        mb.AddCylinder({0,2.2f,0}, {0,1,0}, 2.4f, 1.7f, 0.05f, 8, HexColor(0x285634), true);
        mb.AddCylinder({0,4.0f,0}, {0,1,0}, 2.2f, 1.35f, 0.05f, 8, HexColor(0x2f643c), true);
        mb.AddCylinder({0,5.6f,0}, {0,1,0}, 2.0f, 0.95f, 0.04f, 8, HexColor(0x377246), true);
        mb.Upload(crownPine);

        mb.Clear();
        mb.AddCylinder({0,0,0}, {0,1,0}, 2.6f, 0.28f, 0.24f, 8, HexColor(0x3f964d));
        mb.AddCylinder({0.22f,1.25f,0}, {1,0.3f,0}, 0.65f, 0.15f, 0.14f, 7, HexColor(0x3a8d47));
        mb.AddCylinder({0.80f,1.45f,0}, {0,1,0}, 0.7f, 0.14f, 0.12f, 7, HexColor(0x47a455));
        mb.AddCylinder({-0.22f,1.05f,0}, {-1,0.25f,0}, 0.55f, 0.14f, 0.13f, 7, HexColor(0x3a8d47));
        mb.Upload(cactus);

        mb.Clear(); mb.AddBlob({0,0.42f,0}, {0.95f,0.68f,0.88f}, 0.25f, 77, HexColor(0x7c7d88), 5, 8); mb.Upload(rock);
        mb.Clear();
        mb.AddBlob({0,0.45f,0}, {0.95f,0.72f,0.90f}, 0.25f, 88, HexColor(0x646672), 5, 8);
        mb.AddBlob({0.35f,0.62f,0.3f}, {0.3f,0.25f,0.28f}, 0.15f, 99, HexColor(0xc86b32), 4, 6);
        mb.AddBlob({-0.38f,0.52f,-0.22f}, {0.28f,0.22f,0.26f}, 0.15f, 107, HexColor(0xde8240), 4, 6);
        mb.Upload(ore);

        mb.Clear();
        mb.AddBlob({0,0.48f,0}, {0.72f,0.55f,0.72f}, 0.2f, 33, HexColor(0x327d3c), 4, 7);
        for (int k = 0; k < 5; ++k) {
            float a = k * kTau / 5.0f;
            mb.AddBlob({std::cos(a)*0.52f, 0.48f + (k%2)*0.12f, std::sin(a)*0.52f}, {0.11f,0.11f,0.11f}, 0, 1, HexColor(0x3858a8), 3, 5);
        }
        mb.Upload(bush);

        mb.Clear();
        for (int k = 0; k < 5; ++k) {
            float x = (k - 2) * 0.11f;
            mb.AddQuad({x-0.06f,0,0}, {x+0.06f,0,0}, {x+0.12f,0.62f,0.06f}, {x+0.02f,0.62f,0.06f}, {0,0,-1}, HexColor(0x6bb842));
        }
        mb.Upload(grassMesh);

        // Boat Hull + Deck + Mast + Sail (facing +Z!)
        mb.Clear();
        Vec4 wood = HexColor(0x9a6432), deck = HexColor(0xb8844c), darkW = HexColor(0x5c391a), sail = HexColor(0xf4efe4);
        mb.AddBox(Mat4::TRS({0, 0.4f, 0}, Quat::Identity(), {2.7f, 0.72f, 6.2f}), wood);
        mb.AddBox(Mat4::TRS({0, 0.5f, 3.65f}, Quat::EulerDeg(0, 45, 0), {1.95f, 0.72f, 1.95f}), wood); // pointed bow (+Z)
        mb.AddBox(Mat4::TRS({0, 0.80f, -0.1f}, Quat::Identity(), {2.4f, 0.14f, 5.8f}), deck);
        mb.AddBox(Mat4::TRS({-1.35f, 1.02f, 0}, Quat::Identity(), {0.16f, 0.42f, 6.1f}), darkW);
        mb.AddBox(Mat4::TRS({1.35f, 1.02f, 0}, Quat::Identity(), {0.16f, 0.42f, 6.1f}), darkW);
        mb.AddBox(Mat4::TRS({0, 1.15f, -2.55f}, Quat::Identity(), {1.2f, 0.45f, 0.85f}), darkW); // helm pedestal
        mb.AddCylinder({0, 0.85f, 1.1f}, {0, 1, 0}, 4.3f, 0.11f, 0.08f, 8, darkW); // mast
        mb.AddBox(Mat4::TRS({0, 3.4f, 1.25f}, Quat::Identity(), {2.5f, 2.2f, 0.08f}), sail); // sail
        mb.Upload(boatHull);

        // Steering wheel child
        mb.Clear();
        mb.AddCylinder({0, 0, -0.1f}, {0, 0, 1}, 0.25f, 0.04f, 0.04f, 8, darkW);
        for (int k = 0; k < 6; ++k) {
            float a = k * kTau / 6.0f;
            mb.AddBox(Mat4::TRS({std::cos(a)*0.18f, std::sin(a)*0.18f, -0.1f}, Quat::EulerDeg(0, 0, a * kRad2Deg), {0.36f, 0.045f, 0.045f}), wood);
        }
        mb.Upload(boatWheel);

        // Torch
        mb.Clear();
        mb.AddCylinder({0,0,0}, {0,1,0}, 1.35f, 0.055f, 0.07f, 8, wood);
        mb.AddCylinder({0,1.25f,0}, {0,1,0}, 0.22f, 0.085f, 0.075f, 8, HexColor(0x281c16));
        mb.Upload(torchBody);

        // Campfire logs + stones
        mb.Clear();
        for (int k = 0; k < 7; ++k) {
            float a = k * kTau / 7.0f;
            mb.AddBlob({std::cos(a)*0.56f, 0.10f, std::sin(a)*0.56f}, {0.16f, 0.12f, 0.16f}, 0.2f, 200+k, HexColor(0x787684), 3, 5);
        }
        for (int k = 0; k < 4; ++k) {
            float a = k * kTau / 4.0f + 0.4f;
            mb.AddBox(Mat4::TRS({std::cos(a)*0.22f, 0.24f, std::sin(a)*0.22f}, Quat::EulerDeg(25, a*kRad2Deg, 0), {0.12f, 0.72f, 0.12f}), wood);
        }
        mb.Upload(fireLogs);

        // Tent (red triangular prism + dark interior floor/bed!)
        mb.Clear();
        Vec4 redA = HexColor(0xd65a4a), redB = HexColor(0xa83e36), floorC = HexColor(0x4c3424), bedC = HexColor(0xe6dec8);
        mb.AddBox(Mat4::TRS({0, 0.06f, 0}, Quat::Identity(), {3.6f, 0.12f, 4.2f}), floorC);
        mb.AddBox(Mat4::TRS({0, 0.24f, -0.6f}, Quat::Identity(), {1.35f, 0.26f, 2.2f}), bedC);
        // Slanted roof walls left & right
        mb.AddQuad({-1.9f,0,-2.1f}, {-1.9f,0,2.1f}, {0,2.25f,2.1f}, {0,2.25f,-2.1f}, {-0.75f, 0.65f, 0}, redA);
        mb.AddQuad({1.9f,0,2.1f}, {1.9f,0,-2.1f}, {0,2.25f,-2.1f}, {0,2.25f,2.1f}, {0.75f, 0.65f, 0}, redB);
        mb.AddTriCCW({-1.9f,0,-2.1f}, {0,2.25f,-2.1f}, {1.9f,0,-2.1f}, {0,0,-1}, {0,0},{0.5f,1},{1,0}, redB);
        mb.Upload(tentMesh);

        // Quads & Sky
        mb.Clear(); mb.AddBillboardQuad(1.0f, 1.0f, {1,1,1,1}); mb.Upload(dropQuad);
        mb.Clear(); mb.AddQuad({-0.5f,0,0}, {0.5f,0,0}, {0.5f,1,0}, {-0.5f,1,0}, {0,0,-1}, {1,1,1,1}, {0,0},{1,0},{1,1},{0,1}); mb.Upload(flameQuad);
        mb.Clear(); mb.AddBlob({0,0,0}, {1,1,1}, 0, 1, {1,1,1,1}, 12, 20); mb.Upload(skyDome);
        mb.Clear(); mb.AddBox(Mat4::Identity(), {1,1,1,1}); mb.Upload(unitCube);
    }

    void DestroyAll() {
        trunkTree.Destroy(); trunkBirch.Destroy(); trunkAutumn.Destroy(); trunkPine.Destroy();
        crownTree.Destroy(); crownBirch.Destroy(); crownAutumn.Destroy(); crownPine.Destroy();
        cactus.Destroy(); rock.Destroy(); ore.Destroy(); bush.Destroy(); grassMesh.Destroy();
        boatHull.Destroy(); boatWheel.Destroy(); torchBody.Destroy(); fireLogs.Destroy(); tentMesh.Destroy();
        dropQuad.Destroy(); flameQuad.Destroy(); skyDome.Destroy(); starSphere.Destroy(); unitCube.Destroy();
    }
};

} // namespace rimba
