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

    // Scale & refit armor piece limbs smoothly around each bone axis to fit Man (0) & Woman (1) anatomically!
    static void RefitArmorMesh(std::vector<SkinnedVertex>& verts, const std::string& key, int gid) {
        auto domBone = [](const SkinnedVertex& v) {
            int bi = 0;
            for (int k = 1; k < 4; ++k) if (v.w[k] > v.w[bi]) bi = k;
            return int(v.j[bi]);
        };
        auto scaleXZ = [&](SkinnedVertex& v, float cx, float cz, float sx, float sz) {
            v.pos.x = cx + (v.pos.x - cx) * sx;
            v.pos.z = cz + (v.pos.z - cz) * sz;
            Vec3 n{v.nrm.x / std::max(0.25f, sx), v.nrm.y, v.nrm.z / std::max(0.25f, sz)};
            v.nrm = n.Normalized();
        };
        auto shift = [&](SkinnedVertex& v, Vec3 d) {
            v.pos.x += d.x; v.pos.y += d.y; v.pos.z += d.z;
        };
        const bool g = (gid == 1);
        for (auto& v : verts) {
            int b = domBone(v);
            if (key == "helm_besi") {
                scaleXZ(v, 0.0f, g ? -0.025f : -0.045f, g ? 0.90f : 0.94f, g ? 0.88f : 0.94f);
                shift(v, {0.0f, g ? -0.025f : -0.01f, g ? -0.040f : 0.010f});
            } else if (key == "baju_besi") {
                if (b == 0 || b == 1) {
                    scaleXZ(v, 0.0f, g ? 0.025f : 0.010f, g ? 0.62f : 0.68f, g ? 0.68f : 0.74f);
                    shift(v, {0.0f, g ? -0.035f : -0.02f, g ? -0.035f : -0.015f});
                } else if (b == 3 || b == 4 || b == 5 || b == 6) {
                    float sd = (b == 3 || b == 4) ? -1.0f : 1.0f;
                    scaleXZ(v, sd * (g ? 0.125f : 0.148f), g ? 0.005f : -0.032f, g ? 0.74f : 0.76f, g ? 0.70f : 0.72f);
                    shift(v, {sd * (g ? 0.052f : 0.024f), g ? -0.055f : -0.018f, g ? -0.092f : 0.015f});
                }
            } else if (key == "celana_besi") {
                if (b == 0) {
                    scaleXZ(v, 0.0f, -0.01f, 0.90f, 0.88f);
                    if (g) shift(v, {0.0f, -0.030f, -0.015f});
                } else if (b == 7 || b == 10) {
                    float sd = (b == 7) ? -1.0f : 1.0f;
                    scaleXZ(v, sd * (g ? 0.082f : 0.095f), g ? 0.0f : -0.012f, g ? 0.90f : 0.95f, g ? 0.88f : 0.90f);
                    shift(v, {g ? 0.0f : sd * 0.015f, -0.020f, g ? -0.035f : 0.0f});
                } else if (b == 8 || b == 11) {
                    float sd = (b == 8) ? -1.0f : 1.0f;
                    scaleXZ(v, sd * (g ? 0.080f : 0.090f), g ? -0.010f : -0.024f, g ? 0.82f : 0.90f, g ? 0.82f : 0.86f);
                    shift(v, {g ? 0.0f : sd * 0.020f, g ? -0.015f : -0.020f, g ? -0.085f : 0.0f});
                }
            } else if (key == "sepatu_besi") {
                float sd = (b == 9) ? -1.0f : 1.0f;
                scaleXZ(v, sd * (g ? 0.088f : 0.095f), g ? -0.01f : 0.01f, g ? 0.72f : 0.78f, g ? 0.88f : 0.92f);
                shift(v, {g ? -sd * 0.015f : sd * 0.028f, 0.0f, g ? -0.075f : 0.0f});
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
