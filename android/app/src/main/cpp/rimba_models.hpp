#pragma once
#include "rimba_math.hpp"
#include "rimba_meshes.hpp"
#include <GLES3/gl3.h>
#include <unordered_map>
#include <string>
#include <vector>
#include <cstring>

namespace rimba {

static_assert(sizeof(Vertex) == 48, "Vertex must match UMOD 48B layout");
static_assert(sizeof(SkinnedVertex) == 56, "SkinnedVertex must match UMOD 56B layout");

class UserModelBank {
public:
    struct StaticModel {
        GPUMesh mesh;
        GLuint tex = 0;
        bool valid = false;
    };
    struct ArmorModel {
        SkinnedGPUMesh mesh;
        GLuint tex = 0;
        bool valid = false;
    };

    std::unordered_map<std::string, GLuint> textures;
    std::unordered_map<std::string, StaticModel> statics;
    std::unordered_map<std::string, ArmorModel> armor[2]; // 0 = Boy, 1 = Girl

    void Destroy() {
        for (auto& kv : statics) kv.second.mesh.Destroy();
        statics.clear();
        for (int g = 0; g < 2; ++g) {
            for (auto& kv : armor[g]) kv.second.mesh.Destroy();
            armor[g].clear();
        }
        for (auto& kv : textures) {
            if (kv.second) glDeleteTextures(1, &kv.second);
        }
        textures.clear();
    }

    bool LoadFromMemory(const uint8_t* data, size_t size) {
        Destroy();
        if (!data || size < 12 || std::memcmp(data, "UMOD", 4) != 0) return false;
        size_t off = 4;
        auto readBytes = [&](void* dst, size_t len) -> bool {
            if (off + len > size) return false;
            if (len > 0) std::memcpy(dst, data + off, len);
            off += len;
            return true;
        };

        auto uploadTex = [&](uint16_t w, uint16_t h, const uint8_t* px) -> GLuint {
            GLuint tex = 0;
            glGenTextures(1, &tex);
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
            glGenerateMipmap(GL_TEXTURE_2D);
            return tex;
        };

        uint32_t nTex = 0;
        if (!readBytes(&nTex, 4)) return false;
        for (uint32_t i = 0; i < nTex; ++i) {
            uint16_t klen = 0, w = 0, h = 0;
            if (!readBytes(&klen, 2) || !readBytes(&w, 2) || !readBytes(&h, 2)) return false;
            std::string key(klen, '\0');
            if (!readBytes(&key[0], klen)) return false;
            size_t pxBytes = size_t(w) * size_t(h) * 4u;
            if (off + pxBytes > size) return false;
            if (pxBytes > 0) textures[key] = uploadTex(w, h, data + off);
            off += pxBytes;
        }

        uint32_t nStatic = 0;
        if (!readBytes(&nStatic, 4)) return false;
        for (uint32_t i = 0; i < nStatic; ++i) {
            uint16_t klen = 0, tlen = 0;
            uint32_t nv = 0, ni = 0;
            if (!readBytes(&klen, 2) || !readBytes(&tlen, 2)) return false;
            std::string key(klen, '\0'), tkey(tlen, '\0');
            if (!readBytes(&key[0], klen) || !readBytes(&tkey[0], tlen)) return false;
            if (!readBytes(&nv, 4) || !readBytes(&ni, 4)) return false;
            std::vector<Vertex> verts(nv);
            std::vector<uint32_t> idx(ni);
            if (!readBytes(verts.data(), size_t(nv) * sizeof(Vertex)) ||
                !readBytes(idx.data(), size_t(ni) * sizeof(uint32_t))) return false;
            if (nv > 0 && ni > 0) {
                StaticModel& sm = statics[key];
                sm.mesh.Upload(verts, idx, false);
                auto tit = textures.find(tkey);
                sm.tex = (tit != textures.end()) ? tit->second : 0;
                sm.valid = true;
            }
        }

        uint32_t nArmor = 0;
        if (!readBytes(&nArmor, 4)) return false;
        GLuint knightTex = textures.count("knight") ? textures["knight"] : 0;
        for (uint32_t i = 0; i < nArmor; ++i) {
            uint16_t klen = 0;
            uint8_t gid = 0;
            uint32_t nv = 0, ni = 0;
            if (!readBytes(&klen, 2) || !readBytes(&gid, 1) || !readBytes(&nv, 4) || !readBytes(&ni, 4)) return false;
            std::string key(klen, '\0');
            if (!readBytes(&key[0], klen)) return false;
            std::vector<SkinnedVertex> verts(nv);
            std::vector<uint32_t> idx(ni);
            if (!readBytes(verts.data(), size_t(nv) * sizeof(SkinnedVertex)) ||
                !readBytes(idx.data(), size_t(ni) * sizeof(uint32_t))) return false;
            if (gid < 2 && nv > 0 && ni > 0) {
                RefitArmorMesh(verts, key, gid);
                ArmorModel& am = armor[gid][key];
                am.mesh.Upload(verts.data(), verts.size(), idx.data(), idx.size());
                am.tex = knightTex;
                am.valid = true;
            }
        }
        return !statics.empty() || !armor[0].empty();
    }

    // Re-tailor imported knight armor shells per bone so they fit Boy (0) & Girl (1) proportions cleanly
    static void RefitArmorMesh(std::vector<SkinnedVertex>& verts, const std::string& key, int gid) {
        auto domBone = [](const SkinnedVertex& v) {
            int bi = 0;
            for (int k = 1; k < 4; ++k) if (v.w[k] > v.w[bi]) bi = k;
            return int(v.j[bi]);
        };
        auto fit = [&](SkinnedVertex& v, Vec3 srcC, Vec3 dstC, Vec3 sc) {
            v.pos.x = dstC.x + (v.pos.x - srcC.x) * sc.x;
            v.pos.y = dstC.y + (v.pos.y - srcC.y) * sc.y;
            v.pos.z = dstC.z + (v.pos.z - srcC.z) * sc.z;
            v.nrm = Vec3{v.nrm.x / std::max(0.1f, sc.x), v.nrm.y / std::max(0.1f, sc.y), v.nrm.z / std::max(0.1f, sc.z)}.Normalized();
        };
        const bool g = (gid == 1);
        for (auto& v : verts) {
            int b = domBone(v);
            if (key == "helm_besi") {
                fit(v, {0, g ? 1.542f : 1.635f, g ? -0.026f : -0.049f},
                       {g ? 0.004f : 0.0f, g ? 1.525f : 1.615f, g ? 0.034f : -0.022f},
                       {g ? 0.70f : 0.72f, 0.88f, g ? 0.80f : 0.82f});
            } else if (key == "baju_besi") {
                if (b == 0 || b == 1) {
                    fit(v, {0, g ? 1.10f : 1.12f, g ? 0.075f : 0.065f},
                           {0, g ? 1.10f : 1.12f, g ? 0.034f : -0.028f},
                           {g ? 0.46f : 0.52f, g ? 0.90f : 0.90f, g ? 0.74f : 0.78f});
                } else if (b == 3 || b == 5) {
                    float sd = (b == 3) ? -1.0f : 1.0f;
                    fit(v, {sd * (g ? 0.102f : 0.150f), g ? 1.24f : 1.31f, g ? 0.002f : -0.037f},
                           {sd * (g ? 0.118f : 0.135f), g ? 1.25f : 1.31f, g ? 0.005f : -0.024f},
                           {g ? 0.64f : 0.68f, 0.90f, g ? 0.64f : 0.68f});
                } else if (b == 4 || b == 6) {
                    float sd = (b == 4) ? -1.0f : 1.0f;
                    fit(v, {sd * (g ? 0.152f : 0.206f), g ? 0.98f : 1.03f, g ? 0.024f : -0.011f},
                           {sd * (g ? 0.158f : 0.180f), g ? 0.96f : 1.01f, g ? 0.016f : -0.024f},
                           {g ? 0.62f : 0.66f, 0.94f, g ? 0.62f : 0.66f});
                }
            } else if (key == "celana_besi") {
                if (b == 0) {
                    fit(v, {0, 1.026f, g ? -0.002f : -0.013f}, {0, g ? 1.02f : 1.01f, g ? 0.018f : -0.012f},
                           {g ? 0.80f : 0.84f, 1.0f, 0.88f});
                } else if (b == 7 || b == 10) {
                    float sd = (b == 7) ? -1.0f : 1.0f;
                    fit(v, {sd * (g ? 0.081f : 0.091f), g ? 0.72f : 0.75f, g ? -0.002f : -0.013f},
                           {sd * (g ? 0.074f : 0.084f), g ? 0.73f : 0.76f, g ? 0.024f : 0.001f},
                           {g ? 0.68f : 0.70f, 0.94f, g ? 0.72f : 0.78f});
                } else if (b == 8 || b == 11) {
                    float sd = (b == 8) ? -1.0f : 1.0f;
                    fit(v, {sd * (g ? 0.082f : 0.090f), g ? 0.30f : 0.35f, g ? 0.0f : -0.010f},
                           {sd * (g ? 0.081f : 0.084f), g ? 0.30f : 0.34f, g ? -0.030f : -0.036f},
                           {g ? 0.66f : 0.68f, 0.96f, g ? 0.70f : 0.74f});
                }
            } else if (key == "sepatu_besi") {
                float sd = (b == 9) ? -1.0f : 1.0f;
                fit(v, {sd * (g ? 0.106f : 0.108f), g ? 0.043f : 0.048f, g ? -0.011f : 0.015f},
                       {sd * (g ? 0.082f : 0.084f), g ? 0.042f : 0.060f, g ? 0.032f : 0.024f},
                       {g ? 0.54f : 0.58f, g ? 0.86f : 0.90f, 0.86f});
            }
        }
    }

    const StaticModel* GetStatic(const std::string& id) const {
        auto it = statics.find(id);
        return (it != statics.end() && it->second.valid) ? &it->second : nullptr;
    }

    const ArmorModel* GetArmor(int gender, const std::string& id) const {
        int g = (gender == 1) ? 1 : 0;
        auto it = armor[g].find(id);
        if (it != armor[g].end() && it->second.valid) return &it->second;
        auto it0 = armor[0].find(id);
        return (it0 != armor[0].end() && it0->second.valid) ? &it0->second : nullptr;
    }
};

} // namespace rimba
