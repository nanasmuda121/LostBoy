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
                ArmorModel& am = armor[gid][key];
                am.mesh.Upload(verts.data(), verts.size(), idx.data(), idx.size());
                am.tex = knightTex;
                am.valid = true;
            }
        }
        return !statics.empty() || !armor[0].empty();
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
