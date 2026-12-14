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
        SkinnedGPUMesh fpsMesh;
        GLuint tex = 0;
        bool hasFpsMesh = false;
        bool valid = false;
    };

    std::unordered_map<std::string, GLuint> textures;
    std::unordered_map<std::string, StaticModel> statics;
    std::unordered_map<std::string, ArmorModel> armor[2]; // 0 = Boy, 1 = Girl

    void Destroy() {
        for (auto& kv : statics) kv.second.mesh.Destroy();
        statics.clear();
        for (int g = 0; g < 2; ++g) {
            for (auto& kv : armor[g]) {
                kv.second.mesh.Destroy();
                kv.second.fpsMesh.Destroy();
            }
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
                if (key == "baju_besi") {
                    // Build 1P chestplate variant: keeps sleeves, bracers & lower belt while hiding neck/upper-chest collar that clips the camera!
                    auto domBone = [&](uint32_t vi) {
                        const SkinnedVertex& v = verts[vi];
                        int bi = 0;
                        for (int k = 1; k < 4; ++k) if (v.w[k] > v.w[bi]) bi = k;
                        return int(v.j[bi]);
                    };
                    std::vector<uint32_t> fpsIdx;
                    fpsIdx.reserve(idx.size());
                    for (size_t t = 0; t + 2 < idx.size(); t += 3) {
                        uint32_t i0 = idx[t], i1 = idx[t + 1], i2 = idx[t + 2];
                        int b0 = domBone(i0), b1 = domBone(i1), b2 = domBone(i2);
                        int b = (b1 == b2) ? b1 : b0;
                        float cy = (verts[i0].pos.y + verts[i1].pos.y + verts[i2].pos.y) / 3.0f;
                        float ax = (std::abs(verts[i0].pos.x) + std::abs(verts[i1].pos.x) + std::abs(verts[i2].pos.x)) / 3.0f;
                        bool isArm = (b == 3 || b == 4 || b == 5 || b == 6);
                        bool isLowWaist = (b == 0 && cy < 1.03f);
                        if ((isArm && !(cy > 1.37f && ax < 0.175f)) || isLowWaist) {
                            fpsIdx.push_back(i0);
                            fpsIdx.push_back(i1);
                            fpsIdx.push_back(i2);
                        }
                    }
                    if (!fpsIdx.empty()) {
                        am.fpsMesh.Upload(verts.data(), verts.size(), fpsIdx.data(), fpsIdx.size());
                        am.hasFpsMesh = true;
                    }
                }
                am.tex = knightTex;
                am.valid = true;
            }
        }
        return !statics.empty() || !armor[0].empty();
    }

    // Scale & refit armor piece limbs smoothly around each bone axis to fit Man anatomically!
    static void RefitArmorMesh(std::vector<SkinnedVertex>& verts, const std::string& key, int = 0) {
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
        for (auto& v : verts) {
            int b = domBone(v);
            if (key == "helm_besi") {
                scaleXZ(v, 0.0f, -0.045f, 1.02f, 1.00f);
                shift(v, {0.0f, -0.025f, 0.014f});
            } else if (key == "baju_besi") {
                if (b == 0 || b == 1) {
                    scaleXZ(v, 0.0f, 0.010f, 0.68f, 0.72f);
                    shift(v, {0.0f, -0.022f, -0.018f});
                } else if (b == 3 || b == 5) {
                    float sd = (b == 3) ? -1.0f : 1.0f;
                    scaleXZ(v, sd * 0.134f, -0.038f, 0.80f, 0.76f);
                    shift(v, {sd * 0.078f, -0.024f, 0.006f});
                } else if (b == 4 || b == 6) {
                    float sd = (b == 4) ? -1.0f : 1.0f;
                    scaleXZ(v, sd * 0.194f, -0.015f, 0.82f, 0.80f);
                    shift(v, {sd * 0.064f, -0.030f, -0.002f});
                }
            } else if (key == "celana_besi") {
                if (b == 0) {
                    scaleXZ(v, 0.0f, -0.020f, 1.05f, 1.02f);
                    shift(v, {0.0f, -0.015f, -0.010f});
                } else if (b == 7 || b == 10) {
                    float sd = (b == 7) ? -1.0f : 1.0f;
                    scaleXZ(v, sd * 0.094f, -0.011f, 0.98f, 0.95f);
                    shift(v, {sd * 0.028f, -0.018f, -0.015f});
                } else if (b == 8 || b == 11) {
                    float sd = (b == 8) ? -1.0f : 1.0f;
                    scaleXZ(v, sd * 0.090f, -0.017f, 0.94f, 0.92f);
                    shift(v, {sd * 0.030f, -0.018f, -0.018f});
                }
            } else if (key == "sepatu_besi") {
                float sd = (b == 9) ? -1.0f : 1.0f;
                scaleXZ(v, sd * 0.107f, 0.006f, 0.92f, 1.05f);
                shift(v, {sd * 0.030f, 0.0f, 0.006f});
            }
        }
    }

    const StaticModel* GetStatic(const std::string& id) const {
        auto it = statics.find(id);
        return (it != statics.end() && it->second.valid) ? &it->second : nullptr;
    }

    const ArmorModel* GetArmor(int, const std::string& id) const {
        auto it0 = armor[0].find(id);
        return (it0 != armor[0].end() && it0->second.valid) ? &it0->second : nullptr;
    }
};

} // namespace rimba
