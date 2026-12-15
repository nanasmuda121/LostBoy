#pragma once
#include "rimba_data.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
#include <unordered_set>

namespace rimba {

struct SettingsData {
    static constexpr int kHudCount = 11; // 0:Joy 1:Act 2:Jmp 3:Run 4:Sit 5:Snk 6:Hand 7:Hotbar 8:Bars 9:SkillE 10:BurstQ
    bool music = true, sfx = true, vib = true, cloud = true, fps = false, left = false, autoSave = true, clk = true, dc = true, wc = true;
    int gender = 0; // 0 = Boy, 1 = Girl
    float vol = 0.7f, gfx = 2.0f, res = 1.0f, sens = 1.0f, joy = 1.0f, zoom = 1.0f, bright = 1.0f, view = 1.0f;
    float hudDx[kHudCount]{};
    float hudDy[kHudCount]{};
    float hudSc[kHudCount]{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
};

struct WorldEntry {
    std::string id, name, playerName = "Boy";
    int day = 1, diff = 1, gender = 0, mode = 0; // mode: 0 = Story 77H, 1 = Kreatif, 2 = Klasik, 3 = Tester Story
    int64_t timestamp = 0;
};

struct PlacedSave { std::string id; float x = 0, z = 0, ry = 0, fuel = 1.0f; int flags = 0; };
struct DropSave { std::string id; int n = 1; float x = 0, z = 0; };

struct WorldSave {
    uint32_t seed = 1;
    float px = 0, pz = 0, hp = 100, hu = 100, th = 100;
    float T = 0.05f;
    int day = 1, hd = -1, diff = 1, dc = 1, wc = 1, gender = 0, mode = 0;
    std::string playerName = "Boy";
    float spX = 0, spZ = 0;
    bool hasBed = false;
    float bdX = 0, bdZ = 0;
    float st = 100, tp = 36.6f, wet = 0;
    float wx[5]{};
    uint32_t storyFlags = 0;
    float nestX = 0, nestZ = 0, prisonX = 0, prisonZ = 0;
    Slot inv[Inventory::Size];
    Slot armor[4];
    std::vector<std::string> removed;
    std::vector<PlacedSave> placed;
    std::vector<DropSave> drops;
};

namespace SaveSys {

inline std::string& BaseDir() {
    static std::string dir = "/tmp";
    return dir;
}

inline void SetDir(const std::string& d) { BaseDir() = d; }

inline std::string ReadText(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return "";
    std::fseek(f, 0, SEEK_END);
    long len = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    std::string s(static_cast<size_t>(std::max(0L, len)), '\0');
    if (len > 0) {
        size_t got = std::fread(&s[0], 1, static_cast<size_t>(len), f);
        s.resize(got);
    }
    std::fclose(f);
    return s;
}

inline bool WriteText(const std::string& path, const std::string& content) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::fwrite(content.data(), 1, content.size(), f);
    std::fclose(f);
    return true;
}

inline std::string Esc(const std::string& s) {
    std::string o; o.reserve(s.size() + 4);
    for (char c : s) {
        if (c == '\\' || c == '"') { o.push_back('\\'); o.push_back(c); }
        else if (c == '\n') o += "\\n";
        else if (static_cast<unsigned char>(c) >= 32) o.push_back(c);
    }
    return o;
}

// Ultra-simple line-based key=value persistence (-fno-exceptions safe, human readable, zero parser bugs!)
inline void SaveSettings(const SettingsData& s) {
    std::string out;
    out += "music=" + std::string(s.music ? "1" : "0") + "\n";
    out += "sfx=" + std::string(s.sfx ? "1" : "0") + "\n";
    out += "vib=" + std::string(s.vib ? "1" : "0") + "\n";
    out += "cloud=" + std::string(s.cloud ? "1" : "0") + "\n";
    out += "fps=" + std::string(s.fps ? "1" : "0") + "\n";
    out += "left=" + std::string(s.left ? "1" : "0") + "\n";
    out += "auto=" + std::string(s.autoSave ? "1" : "0") + "\n";
    out += "clk=" + std::string(s.clk ? "1" : "0") + "\n";
    out += "dc=" + std::string(s.dc ? "1" : "0") + "\n";
    out += "wc=" + std::string(s.wc ? "1" : "0") + "\n";
    out += "gender=" + std::to_string(s.gender) + "\n";
    char buf[128];
    std::snprintf(buf, sizeof(buf), "vol=%.3f\ngfx=%.2f\nres=%.2f\nsens=%.2f\njoy=%.2f\nzoom=%.2f\nbright=%.2f\nview=%.2f\n",
        s.vol, s.gfx, s.res, s.sens, s.joy, s.zoom, s.bright, s.view);
    out += buf;
    for (int i = 0; i < SettingsData::kHudCount; ++i) {
        char hbuf[64];
        std::snprintf(hbuf, sizeof(hbuf), "hud%d=%.1f,%.1f,%.2f\n", i, s.hudDx[i], s.hudDy[i], s.hudSc[i]);
        out += hbuf;
    }
    WriteText(BaseDir() + "/lb_settings.dat", out);
}

inline SettingsData LoadSettings() {
    SettingsData s;
    std::string txt = ReadText(BaseDir() + "/lb_settings.dat");
    if (txt.empty()) return s;
    size_t pos = 0;
    while (pos < txt.size()) {
        size_t nl = txt.find('\n', pos);
        if (nl == std::string::npos) nl = txt.size();
        std::string line = txt.substr(pos, nl - pos);
        pos = nl + 1;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        float fv = std::strtof(v.c_str(), nullptr);
        bool bv = (v == "1");
        if (k == "music") s.music = bv;
        else if (k == "sfx") s.sfx = bv;
        else if (k == "vib") s.vib = bv;
        else if (k == "cloud") s.cloud = bv;
        else if (k == "fps") s.fps = bv;
        else if (k == "left") s.left = bv;
        else if (k == "auto") s.autoSave = bv;
        else if (k == "clk") s.clk = bv;
        else if (k == "dc") s.dc = bv;
        else if (k == "wc") s.wc = bv;
        else if (k == "vol") s.vol = fv;
        else if (k == "gfx") s.gfx = fv;
        else if (k == "res") s.res = fv;
        else if (k == "sens") s.sens = fv;
        else if (k == "joy") s.joy = fv;
        else if (k == "zoom") s.zoom = fv;
        else if (k == "bright") s.bright = std::max(0.40f, std::min(1.60f, fv));
        else if (k == "view") s.view = fv;
        else if (k == "gender") s.gender = 0;
        else if (k.rfind("hud", 0) == 0 && k.size() >= 4) {
            char* endp = nullptr;
            long idx = std::strtol(k.c_str() + 3, &endp, 10);
            if (endp && *endp == '\0' && idx >= 0 && idx < SettingsData::kHudCount) {
                float dx = 0.0f, dy = 0.0f, sc = 1.0f;
                if (std::sscanf(v.c_str(), "%f,%f,%f", &dx, &dy, &sc) >= 2) {
                    s.hudDx[idx] = std::max(-700.0f, std::min(700.0f, dx));
                    s.hudDy[idx] = std::max(-450.0f, std::min(450.0f, dy));
                    s.hudSc[idx] = std::max(0.65f, std::min(1.55f, sc));
                }
            }
        }
    }
    return s;
}

inline std::vector<WorldEntry> LoadIndex() {
    std::vector<WorldEntry> out;
    std::string txt = ReadText(BaseDir() + "/lb_worlds.dat");
    size_t pos = 0;
    while (pos < txt.size()) {
        size_t nl = txt.find('\n', pos);
        if (nl == std::string::npos) nl = txt.size();
        std::string line = txt.substr(pos, nl - pos);
        pos = nl + 1;
        if (line.empty()) continue;
        // Format: id|name|player|day|diff|timestamp
        std::vector<std::string> parts;
        size_t p0 = 0;
        while (p0 <= line.size()) {
            size_t bar = line.find('|', p0);
            if (bar == std::string::npos) { parts.push_back(line.substr(p0)); break; }
            parts.push_back(line.substr(p0, bar - p0));
            p0 = bar + 1;
        }
        if (parts.size() >= 6) {
            WorldEntry w;
            w.id = parts[0]; w.name = parts[1]; w.playerName = parts[2];
            w.day = static_cast<int>(std::strtol(parts[3].c_str(), nullptr, 10));
            w.diff = static_cast<int>(std::strtol(parts[4].c_str(), nullptr, 10));
            w.timestamp = std::strtoll(parts[5].c_str(), nullptr, 10);
            if (parts.size() >= 7) w.gender = 0;
            if (parts.size() >= 8) {
                int m = static_cast<int>(std::strtol(parts[7].c_str(), nullptr, 10));
                w.mode = (m >= 0 && m <= 3) ? m : 0;
            }
            out.push_back(w);
        }
    }
    std::sort(out.begin(), out.end(), [](const WorldEntry& a, const WorldEntry& b) { return a.timestamp > b.timestamp; });
    return out;
}

inline std::string CleanPipe(std::string s) {
    for (char& c : s) if (c == '|' || c == '\n' || c == '\r') c = ' ';
    return s;
}

inline void SaveIndex(const std::vector<WorldEntry>& list) {
    std::string out;
    for (const auto& w : list) {
        out += CleanPipe(w.id) + "|" + CleanPipe(w.name) + "|" + CleanPipe(w.playerName) + "|" +
               std::to_string(w.day) + "|" + std::to_string(w.diff) + "|" + std::to_string(w.timestamp) + "|" +
               std::to_string(w.gender) + "|" + std::to_string(w.mode) + "\n";
    }
    WriteText(BaseDir() + "/lb_worlds.dat", out);
}

inline bool SaveWorldToPath(const std::string& path, const WorldSave& d) {
    std::string out;
    char buf[512];
    std::snprintf(buf, sizeof(buf),
        "seed=%u\np=%.3f,%.3f,%.2f,%.2f,%.2f\nT=%.5f\nday=%d\nhd=%d\ndiff=%d\ndc=%d\nwc=%d\ngender=%d\nmode=%d\n"
        "sp=%.3f,%.3f\nbed=%d,%.3f,%.3f\nq=%.2f,%.2f,%.3f\nwx=%.4f,%.4f,%.4f,%.4f,%.4f\nstf=%u\nlm=%.3f,%.3f,%.3f,%.3f\n",
        d.seed, d.px, d.pz, d.hp, d.hu, d.th, d.T, d.day, d.hd, d.diff, d.dc, d.wc, d.gender, d.mode,
        d.spX, d.spZ, d.hasBed ? 1 : 0, d.bdX, d.bdZ, d.st, d.tp, d.wet,
        d.wx[0], d.wx[1], d.wx[2], d.wx[3], d.wx[4],
        d.storyFlags, d.nestX, d.nestZ, d.prisonX, d.prisonZ);
    out += buf;
    out += "n=" + CleanPipe(d.playerName) + "\n";
    for (int i = 0; i < Inventory::Size; ++i) {
        if (!d.inv[i].empty()) {
            out += "inv=" + std::to_string(i) + "," + d.inv[i].id + "," + std::to_string(d.inv[i].n) + "\n";
        }
    }
    for (int i = 0; i < 4; ++i) {
        if (!d.armor[i].empty()) {
            out += "arm=" + std::to_string(i) + "," + d.armor[i].id + "," + std::to_string(d.armor[i].n) + "\n";
        }
    }
    for (const auto& r : d.removed) out += "rm=" + r + "\n";
    for (const auto& pl : d.placed) {
        std::snprintf(buf, sizeof(buf), "pl=%s,%.3f,%.3f,%.4f,%.3f,%d\n", pl.id.c_str(), pl.x, pl.z, pl.ry, pl.fuel, pl.flags);
        out += buf;
    }
    for (const auto& dr : d.drops) {
        std::snprintf(buf, sizeof(buf), "dr=%s,%d,%.3f,%.3f\n", dr.id.c_str(), dr.n, dr.x, dr.z);
        out += buf;
    }
    return WriteText(path, out);
}

inline bool LoadWorldFromPath(const std::string& path, WorldSave& d) {
    std::string txt = ReadText(path);
    if (txt.empty()) return false;
    d = WorldSave{};
    size_t pos = 0;
    while (pos < txt.size()) {
        size_t nl = txt.find('\n', pos);
        if (nl == std::string::npos) nl = txt.size();
        std::string line = txt.substr(pos, nl - pos);
        pos = nl + 1;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "seed") d.seed = static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 10));
        else if (k == "p") std::sscanf(v.c_str(), "%f,%f,%f,%f,%f", &d.px, &d.pz, &d.hp, &d.hu, &d.th);
        else if (k == "T") d.T = std::strtof(v.c_str(), nullptr);
        else if (k == "day") d.day = static_cast<int>(std::strtol(v.c_str(), nullptr, 10));
        else if (k == "hd") d.hd = static_cast<int>(std::strtol(v.c_str(), nullptr, 10));
        else if (k == "diff") d.diff = static_cast<int>(std::strtol(v.c_str(), nullptr, 10));
        else if (k == "dc") d.dc = static_cast<int>(std::strtol(v.c_str(), nullptr, 10));
        else if (k == "wc") d.wc = static_cast<int>(std::strtol(v.c_str(), nullptr, 10));
        else if (k == "gender") d.gender = 0;
        else if (k == "mode") {
            int m = static_cast<int>(std::strtol(v.c_str(), nullptr, 10));
            d.mode = (m >= 0 && m <= 3) ? m : 0;
        }
        else if (k == "stf") d.storyFlags = static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 10));
        else if (k == "lm") std::sscanf(v.c_str(), "%f,%f,%f,%f", &d.nestX, &d.nestZ, &d.prisonX, &d.prisonZ);
        else if (k == "n") d.playerName = v;
        else if (k == "sp") std::sscanf(v.c_str(), "%f,%f", &d.spX, &d.spZ);
        else if (k == "bed") { int b = 0; std::sscanf(v.c_str(), "%d,%f,%f", &b, &d.bdX, &d.bdZ); d.hasBed = (b != 0); }
        else if (k == "q") std::sscanf(v.c_str(), "%f,%f,%f", &d.st, &d.tp, &d.wet);
        else if (k == "wx") std::sscanf(v.c_str(), "%f,%f,%f,%f,%f", &d.wx[0], &d.wx[1], &d.wx[2], &d.wx[3], &d.wx[4]);
        else if (k == "rm") d.removed.push_back(v);
        else if (k == "inv") {
            size_t c1 = v.find(','), c2 = c1 == std::string::npos ? std::string::npos : v.find(',', c1 + 1);
            if (c2 != std::string::npos) {
                int idx = static_cast<int>(std::strtol(v.substr(0, c1).c_str(), nullptr, 10));
                int cnt = static_cast<int>(std::strtol(v.substr(c2 + 1).c_str(), nullptr, 10));
                if (idx >= 0 && idx < Inventory::Size) d.inv[idx] = {v.substr(c1 + 1, c2 - c1 - 1), cnt};
            }
        } else if (k == "arm") {
            size_t c1 = v.find(','), c2 = c1 == std::string::npos ? std::string::npos : v.find(',', c1 + 1);
            if (c2 != std::string::npos) {
                int idx = static_cast<int>(std::strtol(v.substr(0, c1).c_str(), nullptr, 10));
                int cnt = static_cast<int>(std::strtol(v.substr(c2 + 1).c_str(), nullptr, 10));
                if (idx >= 0 && idx < 4) d.armor[idx] = {v.substr(c1 + 1, c2 - c1 - 1), cnt};
            }
        } else if (k == "pl") {
            size_t c1 = v.find(',');
            if (c1 != std::string::npos) {
                PlacedSave ps; ps.id = v.substr(0, c1);
                std::sscanf(v.substr(c1 + 1).c_str(), "%f,%f,%f,%f,%d", &ps.x, &ps.z, &ps.ry, &ps.fuel, &ps.flags);
                d.placed.push_back(ps);
            }
        } else if (k == "dr") {
            size_t c1 = v.find(',');
            if (c1 != std::string::npos) {
                DropSave ds; ds.id = v.substr(0, c1);
                std::sscanf(v.substr(c1 + 1).c_str(), "%d,%f,%f", &ds.n, &ds.x, &ds.z);
                d.drops.push_back(ds);
            }
        }
    }
    return true;
}

inline bool SaveWorld(const std::string& id, const WorldSave& d) {
    return SaveWorldToPath(BaseDir() + "/lb_w_" + id + ".dat", d);
}

inline bool LoadWorld(const std::string& id, WorldSave& d) {
    return LoadWorldFromPath(BaseDir() + "/lb_w_" + id + ".dat", d);
}

inline bool SaveDaySnapshot(const std::string& id, const WorldSave& d) {
    return SaveWorldToPath(BaseDir() + "/lb_w_" + id + "_day.dat", d);
}

inline bool LoadDaySnapshot(const std::string& id, WorldSave& d) {
    return LoadWorldFromPath(BaseDir() + "/lb_w_" + id + "_day.dat", d);
}

inline void ClearDaySnapshot(const std::string& id) {
    std::remove((BaseDir() + "/lb_w_" + id + "_day.dat").c_str());
}

inline void DeleteWorld(const std::string& id) {
    std::remove((BaseDir() + "/lb_w_" + id + ".dat").c_str());
    std::remove((BaseDir() + "/lb_w_" + id + "_day.dat").c_str());
    auto list = LoadIndex();
    list.erase(std::remove_if(list.begin(), list.end(), [&](const WorldEntry& w) { return w.id == id; }), list.end());
    SaveIndex(list);
}

} // namespace SaveSys
} // namespace rimba
