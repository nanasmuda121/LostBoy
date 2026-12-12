#pragma once
#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include "rimba_save.hpp"
#include "rimba_shaders.hpp"
#include "rimba_textures.hpp"
#include "rimba_audio.hpp"
#include "rimba_fishing.hpp"
#include <GLES3/gl3.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <cmath>
#include <cstdio>
#include <ctime>

namespace rimba {

// Callback signatures from UI -> Main Engine
struct UIEvents {
    std::function<void(const std::string& wname, const std::string& pname, int diff, bool dc, bool wc, const std::string& seed)> onStartNew;
    std::function<void(const std::string& id)> onContinueWorld;
    std::function<void(const std::string& id)> onDeleteWorld;
    std::function<void()> onDeleteAllWorlds;
    std::function<void()> onSave;
    std::function<void()> onSaveSettings;
    std::function<void()> onRespawn;
    std::function<void()> onQuit;
    std::function<void(int tag, const std::string& title, const std::string& init)> onPromptText;
    std::function<void()> onActionDown;
    std::function<void()> onActionUp;
    std::function<void()> onJump;
    std::function<void()> onToggleRun;
    std::function<void()> onToggleSit;
    std::function<void(const std::string& id)> onEat;
    std::function<void(const std::string& id)> onDropOne;
    std::function<void()> onToggleAnchor;
    std::function<void()> onHorn;
    std::function<void()> onDismount;
    std::function<void()> onGrillFlip;
    std::function<void()> onGrillLift;
};

struct FontAtlas {
    static constexpr int kGlyphCount = 100; // 95 ASCII + ° · ◀ ▶ —
    GLuint tex = 0;
    bool hasNative = false;
    struct Metric { float u0, v0, u1, v1, adv, aspect; } m[kGlyphCount]{};

    void Destroy() { if (tex) { glDeleteTextures(1, &tex); tex = 0; } hasNative = false; }

    void UploadNative(const uint8_t* rgba, int w, int h, const float* metricsFlat, int count) {
        Destroy();
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        int n = std::min(count, kGlyphCount);
        for (int i = 0; i < n; ++i) {
            m[i] = {metricsFlat[i*6+0], metricsFlat[i*6+1], metricsFlat[i*6+2], metricsFlat[i*6+3], metricsFlat[i*6+4], metricsFlat[i*6+5]};
        }
        hasNative = true;
    }

    static int DecodeGlyphIndex(const char*& p) {
        uint8_t c = static_cast<uint8_t>(*p);
        if (!c) return -1;
        if (c < 0x80) { ++p; return (c >= 32 && c <= 126) ? (c - 32) : 0; }
        uint32_t cp = '?';
        if ((c & 0xE0) == 0xC0 && p[1]) {
            cp = ((c & 0x1F) << 6) | (static_cast<uint8_t>(p[1]) & 0x3F);
            p += 2;
        } else if ((c & 0xF0) == 0xE0 && p[1] && p[2]) {
            cp = ((c & 0x0F) << 12) | ((static_cast<uint8_t>(p[1]) & 0x3F) << 6) | (static_cast<uint8_t>(p[2]) & 0x3F);
            p += 3;
        } else if ((c & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
            p += 4;
        } else { ++p; }
        if (cp == 0x00B0) return 95; // °
        if (cp == 0x00B7) return 96; // ·
        if (cp == 0x25C0) return 97; // ◀
        if (cp == 0x25B6) return 98; // ▶
        if (cp == 0x2014) return 99; // —
        return 0;
    }

    float MeasureWidth(const std::string& txt, float size) const {
        if (!hasNative) return txt.size() * size * 0.52f;
        float w = 0;
        const char* p = txt.c_str();
        while (*p) {
            int g = DecodeGlyphIndex(p);
            if (g >= 0) w += m[g].adv * size;
        }
        return w;
    }
};

class RimbaUI {
public:
    enum class Screen { MainMenu, NewWorld, WorldList, Settings, Help, Playing, Pause, Bag, Death };
    Screen screen = Screen::MainMenu;
    Screen returnFromSub = Screen::MainMenu;

    // Layout dimensions in virtual 720p space
    float virtW = 1280.0f, virtH = 720.0f, uiScale = 1.0f;
    int pxW = 1280, pxH = 720;
    float safeL = 0, safeT = 0, safeR = 0, safeB = 0;

    // Live Touch State exported to Game Loop
    float joyX = 0, joyY = 0;
    bool actHeld = false, leftHeld = false, rightHeld = false, reelHeld = false, aimHeld = false;
    bool camDragging = false;
    float yawDelta = 0, pitchDelta = 0, zoomMulFactor = 1.0f;
    float scrollY = 0, maxScroll = 0;

    // Modal & toast states
    bool cfmOpen = false;
    std::string cfmMsg;
    std::function<void()> cfmYes, cfmNo;
    std::string feedMsg;
    float feedTimer = 0, dmgAlpha = 0, sleepFade = 0;
    int fpsDisplay = 60, fpsCounter = 0;
    float fpsTimer = 0;

    // New World form
    std::string nwWorld = "Dunia Baru", nwPlayer = "Boy", nwSeed = "";
    int nwDiff = 1;
    bool nwDC = true, nwWC = true;

    // Bag / Craft state
    bool craftTab = false;
    int selSlot = -1;
    bool moveMode = false;

    FontAtlas font;
    UIEvents ev;

    void InitGL() {
        DestroyGL();
        float verts[] = { 0,0, 0,0,  1,0, 1,0,  1,1, 1,1,  0,1, 0,1 };
        uint32_t idx[] = { 0, 2, 1, 0, 3, 2 };
        glGenVertexArrays(1, &quadVao);
        glGenBuffers(1, &quadVbo);
        glGenBuffers(1, &quadEbo);
        glBindVertexArray(quadVao);
        glBindBuffer(GL_ARRAY_BUFFER, quadVbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, quadEbo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(idx), idx, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, (void*)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, (void*)8);
        glBindVertexArray(0);
    }

    void DestroyGL() {
        if (quadEbo) { glDeleteBuffers(1, &quadEbo); quadEbo = 0; }
        if (quadVbo) { glDeleteBuffers(1, &quadVbo); quadVbo = 0; }
        if (quadVao) { glDeleteVertexArrays(1, &quadVao); quadVao = 0; }
    }

    void Resize(int w, int h, int sl, int st, int sr, int sb) {
        pxW = std::max(1, w); pxH = std::max(1, h);
        uiScale = pxH / 720.0f;
        virtH = 720.0f;
        virtW = pxW / uiScale;
        safeL = sl / uiScale; safeT = st / uiScale;
        safeR = sr / uiScale; safeB = sb / uiScale;
    }

    void OnTextPromptResult(int tag, const std::string& val) {
        if (tag == 1 && !val.empty()) nwWorld = val.substr(0, 16);
        else if (tag == 2) nwPlayer = val.empty() ? "Boy" : val.substr(0, 12);
        else if (tag == 3) nwSeed = val.substr(0, 20);
    }

    void ShowFeed(const std::string& msg) {
        if (msg.empty()) return;
        feedMsg = msg;
        feedTimer = 3.2f;
    }
    void FlashDamage() { dmgAlpha = 0.55f; }

    void AskConfirm(const std::string& msg, std::function<void()> yes, std::function<void()> no = nullptr) {
        cfmMsg = msg; cfmYes = std::move(yes); cfmNo = std::move(no); cfmOpen = true;
    }

    bool IsBusy() const { return screen != Screen::Playing || cfmOpen; }

    void Tick(float dt, float unscaledDt) {
        if (feedTimer > 0) feedTimer = std::max(0.0f, feedTimer - dt);
        if (dmgAlpha > 0) dmgAlpha = std::max(0.0f, dmgAlpha - dt * 2.5f);
        fpsTimer += unscaledDt;
        fpsCounter++;
        if (fpsTimer >= 0.4f) {
            fpsDisplay = int(std::round(fpsCounter / fpsTimer));
            fpsTimer = 0; fpsCounter = 0;
        }
    }

    // ---- Multi-touch Pointer Router ----------------------------------
    enum PtrRole { R_NONE, R_CAM, R_JOY, R_ACT, R_JMP, R_WHEEL, R_THR, R_FISH_L, R_FISH_R, R_FISH_G, R_SCROLL, R_SLIDER };
    struct ActivePtr {
        PtrRole role = R_NONE;
        float sx = 0, sy = 0, lx = 0, ly = 0;
        float baseVal = 0, baseAng = 0;
        int sliderId = -1;
        bool moved = false;
    };
    std::unordered_map<int, ActivePtr> ptrs;

    void ClearAllTouches() {
        ptrs.clear();
        joyX = joyY = 0;
        actHeld = leftHeld = rightHeld = reelHeld = aimHeld = camDragging = false;
        actBtnOff = jmpBtnOff = {0, 0};
    }

    void OnPointerDown(int pid, float rawX, float rawY, const SettingsData& S, const Inventory& inv,
                       const Boats& boats, const FishingSystem& fishing, bool onBoat) {
        float x = rawX / uiScale, y = rawY / uiScale;
        if (cfmOpen || screen != Screen::Playing) {
            HandleModalDown(pid, x, y, S);
            return;
        }
        // HUD Active Gameplay Touch Hitboxes
        if (HandleHudDown(pid, x, y, S, inv, boats, fishing, onBoat)) return;

        // Background camera drag / 2-finger pinch zoom
        ActivePtr ap{R_CAM, x, y, x, y, 0, 0, -1, false};
        ptrs[pid] = ap;
        RefreshCamPointers();
    }

    void ProcessMove(int pid, float rawX, float rawY, SettingsData& S, const Inventory& inv, Boats& boats, bool onBoat) {
        auto it = ptrs.find(pid);
        if (it == ptrs.end()) return;
        float x = rawX / uiScale, y = rawY / uiScale;
        ActivePtr& ap = it->second;

        if (ap.role == R_CAM) {
            std::vector<int> cams;
            for (const auto& kv : ptrs) if (kv.second.role == R_CAM) cams.push_back(kv.first);
            if (cams.size() >= 2) {
                Vec2 p0{ptrs[cams[0]].lx, ptrs[cams[0]].ly}, p1{ptrs[cams[1]].lx, ptrs[cams[1]].ly};
                float prevD = (p1 - p0).Len();
                ap.lx = x; ap.ly = y;
                Vec2 q0{ptrs[cams[0]].lx, ptrs[cams[0]].ly}, q1{ptrs[cams[1]].lx, ptrs[cams[1]].ly};
                float curD = (q1 - q0).Len();
                if (prevD > 4.0f && curD > 4.0f) zoomMulFactor *= Clamp(prevD / curD, 0.85f, 1.18f);
            } else {
                float dx = x - ap.lx, dy = y - ap.ly;
                ap.lx = x; ap.ly = y;
                yawDelta += dx * 0.006f * S.sens;
                pitchDelta += dy * 0.004f * S.sens;
            }
            return;
        }
        if (ap.role == R_JOY) { UpdateJoystick(x, y, S); }
        else if (ap.role == R_ACT || ap.role == R_JMP) {
            std::string hid = inv.HeldId();
            bool ok = hid.empty() || hid == "kapak" || hid == "beliung" || hid == "pedang" || hid == "pedangB";
            if (!ok) return;
            if (!ap.moved && std::hypot(x - ap.sx, y - ap.sy) < 8.0f) return;
            ap.moved = true; aimHeld = true;
            float dx = x - ap.lx, dy = y - ap.ly;
            yawDelta += dx * 0.006f * S.sens;
            pitchDelta += dy * 0.004f * S.sens;
            Vec2 off{x - ap.sx, y - ap.sy};
            if (off.Len() > 70.0f) off = off * (70.0f / off.Len());
            if (ap.role == R_ACT) actBtnOff = off; else jmpBtnOff = off;
        } else if (ap.role == R_WHEEL && onBoat) {
            Vec2 ctr = WheelCenter();
            float curA = std::atan2(y - ctr.y, x - ctr.x);
            boats.wheelAngle = Clamp(ap.baseVal + WrapAngle(curA - ap.baseAng), -2.4f, 2.4f);
            boats.wheelDown = true;
        } else if (ap.role == R_THR && onBoat) {
            SetThrottleAtY(y, boats);
        } else if (ap.role == R_SLIDER && ap.sliderId >= 0) {
            UpdateSliderDrag(ap.sliderId, x, S);
        } else if (ap.role == R_SCROLL) {
            scrollY = Clamp(scrollY - (y - ap.ly), 0.0f, std::max(0.0f, maxScroll));
        }
        ap.lx = x; ap.ly = y;
    }

    void OnPointerUp(int pid, Boats& boats) {
        auto it = ptrs.find(pid);
        if (it == ptrs.end()) return;
        PtrRole r = it->second.role;
        ptrs.erase(it);
        if (r == R_JOY) { joyX = joyY = 0; }
        else if (r == R_ACT) { actHeld = false; aimHeld = false; actBtnOff = {0,0}; if (ev.onActionUp) ev.onActionUp(); }
        else if (r == R_JMP) { aimHeld = false; jmpBtnOff = {0,0}; }
        else if (r == R_WHEEL) { boats.wheelDown = false; }
        else if (r == R_FISH_L) leftHeld = false;
        else if (r == R_FISH_R) rightHeld = false;
        else if (r == R_FISH_G) reelHeld = false;
        else if (r == R_CAM) RefreshCamPointers();
    }

    // ---- Rendering ---------------------------------------------------
    void Render(const ShaderBank& sh, const TextureBank& tx, const PlayerState& ps, const SettingsData& S,
                const Inventory& inv, const Boats& boats, const FishingSystem& fishing,
                float gameT, int day, const std::string& wxWord, bool hasWorldContinue,
                const std::string& curWorldName) {
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(sh.ui.prog);
        sh.ui.SetV2("u_screen", virtW, virtH);
        glBindVertexArray(quadVao);

        // Fullscreen vignettes (Temperature, Damage flash, Sleep Fade)
        if (ps.cold > 0.01f || ps.hot > 0.01f) {
            Vec4 vc = ps.cold >= ps.hot ? Vec4{0.35f,0.62f,1.0f,ps.cold*0.32f} : Vec4{1.0f,0.45f,0.15f,ps.hot*0.32f};
            DrawRect(sh, tx.white, 0, 0, virtW, virtH, vc);
        }
        if (dmgAlpha > 0.01f) DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.85f, 0.1f, 0.1f, dmgAlpha});
        if (sleepFade > 0.01f) DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0, 0, 0, Clamp01(sleepFade)});

        hitboxes.clear();

        if (screen == Screen::Playing || screen == Screen::Pause || screen == Screen::Bag || screen == Screen::Death) {
            RenderHUD(sh, tx, ps, S, inv, boats, fishing, gameT, day, wxWord);
        }
        if (screen != Screen::Playing || cfmOpen) hitboxes.clear();

        if (screen == Screen::MainMenu) RenderMainMenu(sh, tx, hasWorldContinue);
        else if (screen == Screen::NewWorld) RenderNewWorld(sh, tx);
        else if (screen == Screen::WorldList) RenderWorldList(sh, tx);
        else if (screen == Screen::Settings) RenderSettings(sh, tx, S);
        else if (screen == Screen::Help) RenderHelp(sh, tx);
        else if (screen == Screen::Pause) RenderPause(sh, tx, curWorldName);
        else if (screen == Screen::Bag) RenderBagModal(sh, tx, inv);
        else if (screen == Screen::Death) RenderDeath(sh, tx);

        if (cfmOpen) RenderConfirm(sh, tx);

        glBindVertexArray(0);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

private:
    GLuint quadVao = 0, quadVbo = 0, quadEbo = 0;
    Vec2 actBtnOff{0, 0}, jmpBtnOff{0, 0};

    struct HitBox { float x, y, w, h; std::function<void()> onClick; };
    std::vector<HitBox> hitboxes;

    struct SliderHit { int id; float x, y, w, h, minV, maxV; };
    std::vector<SliderHit> sliders;

    // Warm Wood/Gold Palette
    static Vec4 CWood() { return HexColor(0x4a220c); }
    static Vec4 CPanel() { return HexColor(0x6b3415); }
    static Vec4 CSlot() { return HexColor(0x3a1a09); }
    static Vec4 CDark() { return HexColor(0x281307); }
    static Vec4 CGold() { return HexColor(0xf6cf63); }
    static Vec4 CAmber() { return HexColor(0xd9893a); }
    static Vec4 CRed() { return HexColor(0xe2553e); }
    static Vec4 CGreen() { return HexColor(0x8fcf4a); }
    static Vec4 CCream() { return HexColor(0xfff7df); }

    void RefreshCamPointers() {
        camDragging = false;
        for (const auto& kv : ptrs) if (kv.second.role == R_CAM) { camDragging = true; break; }
    }

    // ---- Draw Helpers ------------------------------------------------
    void DrawRect(const ShaderBank& sh, GLuint tex, float x, float y, float w, float h, const Vec4& col,
                  Vec4 uv = {0, 0, 1, 1}) const {
        sh.ui.SetV4("u_rect", {x, y, w, h});
        sh.ui.SetV4("u_uvRect", uv);
        sh.ui.SetV4("u_color", col);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        sh.ui.SetI1("u_tex", 0);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);
    }

    void DrawBox(const ShaderBank& sh, const TextureBank& tx, float x, float y, float w, float h,
                 const Vec4& bg, const Vec4& border, bool circle = false) const {
        GLuint t = circle ? tx.circle : tx.rounded;
        DrawRect(sh, t, x - 2.5f, y - 2.5f, w + 5.0f, h + 5.0f, border);
        DrawRect(sh, t, x, y, w, h, bg);
    }

    void DrawText(const ShaderBank& sh, const TextureBank& tx, const std::string& txt,
                  float x, float y, float size, const Vec4& col, int align = 0) const {
        if (txt.empty() || !font.hasNative) return;
        float tw = font.MeasureWidth(txt, size);
        float px = align == 1 ? x - tw * 0.5f : (align == 2 ? x - tw : x);
        float py = y;
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, font.tex);
        sh.ui.SetI1("u_tex", 0);

        auto renderPass = [&](float ox, float oy, const Vec4& c) {
            sh.ui.SetV4("u_color", c);
            const char* p = txt.c_str();
            float cx = px + ox;
            while (*p) {
                int g = FontAtlas::DecodeGlyphIndex(p);
                if (g < 0) break;
                const auto& gm = font.m[g];
                float ch = size * 1.15f;
                float cw = ch * gm.aspect;
                sh.ui.SetV4("u_rect", {cx, py + oy, cw, ch});
                sh.ui.SetV4("u_uvRect", {gm.u0, gm.v0, gm.u1, gm.v1});
                glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);
                cx += gm.adv * size;
            }
        };
        renderPass(1.5f, 1.5f, {0, 0, 0, col.w * 0.85f});
        renderPass(0, 0, col);
    }

    void DrawBtn(const ShaderBank& sh, const TextureBank& tx, float x, float y, float w, float h,
                 const std::string& label, const Vec4& bg, const Vec4& fg, float fontSize, std::function<void()> onClick) {
        DrawBox(sh, tx, x, y, w, h, bg, CDark());
        DrawText(sh, tx, label, x + w * 0.5f, y + (h - fontSize * 1.15f) * 0.5f, fontSize, fg, 1);
        hitboxes.push_back({x, y, w, h, std::move(onClick)});
    }

    // ---- HUD Positions (adaptive + lefty support) --------------------
    Vec2 JoyCenter(const SettingsData& S) const {
        float rad = 66.0f * Clamp(S.joy, 0.7f, 1.5f);
        float x = S.left ? (virtW - safeR - 46.0f - rad) : (safeL + 46.0f + rad);
        float y = virtH - safeB - 40.0f - rad;
        return {x, y};
    }
    Vec2 ActCenter(const SettingsData& S) const {
        float x = S.left ? (safeL + 72.0f) : (virtW - safeR - 72.0f);
        return {x, virtH - safeB - 72.0f};
    }
    Vec2 JmpCenter(const SettingsData& S) const {
        float x = S.left ? (safeL + 178.0f) : (virtW - safeR - 178.0f);
        return {x, virtH - safeB - 62.0f};
    }
    Vec2 WheelCenter() const { return {safeL + 98.0f, virtH - safeB - 98.0f}; }
    void ThrRect(float& x, float& y, float& w, float& h) const {
        w = 68.0f; h = 178.0f; x = virtW - safeR - 28.0f - w; y = virtH - safeB - 24.0f - h;
    }

    void RenderHUD(const ShaderBank& sh, const TextureBank& tx, const PlayerState& ps, const SettingsData& S,
                   const Inventory& inv, const Boats& boats, const FishingSystem& fishing,
                   float gameT, int day, const std::string& wxWord) {
        // Top-left status bars
        float bx = safeL + 14.0f, by = safeT + 12.0f;
        Vec4 cardBg = CDark(); cardBg.w = 0.76f;
        DrawBox(sh, tx, bx, by, 215.0f, 108.0f, cardBg, CGold());
        struct BarDef { const char* ic; float val; Vec4 col; };
        BarDef bars[4] = {
            {"heart", ps.hp / 100.0f, HexColor(0xe8434f)},
            {"matang", ps.hu / 100.0f, CAmber()},
            {"drop", ps.th / 100.0f, HexColor(0x4aa3f0)},
            {"bolt", ps.st / 100.0f, ps.exh ? HexColor(0xd06a4a) : HexColor(0x7ad06a)}
        };
        for (int i = 0; i < 4; ++i) {
            float ry = by + 9.0f + i * 24.0f;
            DrawRect(sh, tx.GetIcon(bars[i].ic), bx + 8.0f, ry, 18.0f, 18.0f, {1,1,1,1});
            DrawBox(sh, tx, bx + 32.0f, ry + 2.0f, 172.0f, 13.0f, CDark(), CSlot());
            float fw = 172.0f * Clamp01(bars[i].val);
            if (fw > 1.0f) DrawRect(sh, tx.rounded, bx + 32.0f, ry + 2.0f, fw, 13.0f, bars[i].col);
        }
        if (S.fps) {
            DrawText(sh, tx, std::to_string(fpsDisplay) + " FPS", bx + 2.0f, by + 116.0f, 14.0f, CGold());
        }

        // Clock & Weather pill
        if (S.clk) {
            float hr = std::fmod(gameT * 24.0f + 6.0f, 24.0f);
            int hh = int(hr), mm = std::min(59, int((hr - hh) * 60.0f));
            char cbuf[96];
            std::snprintf(cbuf, sizeof(cbuf), "Hari %d · %02d:%02d · %s · %.1f°C", day, hh, mm, wxWord.c_str(), ps.tp);
            float cw = 370.0f, cx = (virtW - cw) * 0.5f, cy = safeT + 12.0f;
            DrawBox(sh, tx, cx, cy, cw, 34.0f, cardBg, CGold());
            Vec4 tcol = ps.tp < 35.2f ? HexColor(0x7ec8ff) : ps.tp > 38.2f ? HexColor(0xff9a6a) : CCream();
            DrawText(sh, tx, cbuf, cx + cw * 0.5f, cy + 7.0f, 14.0f, tcol, 1);
        }

        // Feed toast
        if (feedTimer > 0.0f && !feedMsg.empty()) {
            DrawText(sh, tx, feedMsg, virtW * 0.5f, safeT + 54.0f, 17.0f, CGold(), 1);
        }

        // Top-right utility buttons (Bag, Craft, Pause)
        float ux = virtW - safeR - 14.0f - 50.0f, uy = safeT + 12.0f;
        auto drawUtil = [&](float x, const char* ic, const Vec4& bg, std::function<void()> cb) {
            DrawBox(sh, tx, x, uy, 50.0f, 50.0f, bg, CGold());
            DrawRect(sh, tx.GetIcon(ic), x + 8.0f, uy + 8.0f, 34.0f, 34.0f, {1,1,1,1});
            hitboxes.push_back({x, uy, 50.0f, 50.0f, std::move(cb)});
        };
        drawUtil(ux, "gear", CWood(), [&]() { screen = Screen::Pause; });
        drawUtil(ux - 58.0f, "kapak", CAmber(), [&]() { craftTab = true; moveMode = false; scrollY = 0; screen = Screen::Bag; });
        drawUtil(ux - 116.0f, "bag", CPanel(), [&]() { craftTab = false; moveMode = false; scrollY = 0; screen = Screen::Bag; });

        // Bottom Hotbar (8 slots)
        float hw = 436.0f, hh = 56.0f, hx = (virtW - hw) * 0.5f, hy = virtH - safeB - hh - 14.0f;
        DrawBox(sh, tx, hx, hy, hw, hh, cardBg, CGold());
        for (int i = 0; i < Inventory::Hotbar; ++i) {
            float sx = hx + 8.0f + i * 53.0f, sy = hy + 4.0f;
            DrawBox(sh, tx, sx, sy, 48.0f, 48.0f, (i == inv.held) ? CGreen() : CSlot(), CWood());
            const Slot& sl = inv.slots[i];
            if (!sl.empty()) {
                DrawRect(sh, tx.GetIcon(sl.id), sx + 6.0f, sy + 6.0f, 36.0f, 36.0f, {1,1,1,1});
                if (sl.n > 1) DrawText(sh, tx, std::to_string(sl.n), sx + 45.0f, sy + 30.0f, 13.0f, CCream(), 2);
            }
        }

        // Boat vs On-Foot HUD Controls
        if (ps.boatIdx >= 0) {
            Vec2 wc = WheelCenter();
            DrawBox(sh, tx, wc.x - 68, wc.y - 68, 136, 136, {CWood().x, CWood().y, CWood().z, 0.85f}, CGold(), true);
            DrawBox(sh, tx, wc.x - 52, wc.y - 52, 104, 104, HexColor(0xa66b35), CCream(), true);
            // Steering spoke indicator reflecting wheelAngle
            float a = boats.wheelAngle - kPi * 0.5f;
            DrawBox(sh, tx, wc.x + std::cos(a) * 34 - 10, wc.y + std::sin(a) * 34 - 10, 20, 20, CGold(), CDark(), true);
            DrawText(sh, tx, "KEMUDI", wc.x, wc.y - 7.0f, 13.0f, CCream(), 1);

            float tx0, ty0, tw0, th0; ThrRect(tx0, ty0, tw0, th0);
            DrawBox(sh, tx, tx0, ty0, tw0, th0, cardBg, CGold());
            float thrNorm = Clamp01((boats.throttle + 0.4f) / 1.4f);
            float ky = ty0 + th0 - 22.0f - thrNorm * (th0 - 44.0f);
            DrawBox(sh, tx, tx0 + 5.0f, ky - 15.0f, tw0 - 10.0f, 30.0f, CAmber(), CCream());
            DrawText(sh, tx, "GAS", tx0 + tw0 * 0.5f, ky - 7.0f, 12.0f, CDark(), 1);

            char binfo[64]; std::snprintf(binfo, sizeof(binfo), "%s · %d kt", boats.ThrottleText().c_str(), boats.Knots());
            DrawText(sh, tx, binfo, tx0 - 14.0f, ty0 + 10.0f, 15.0f, CGold(), 2);
            DrawBtn(sh, tx, tx0 - 122.0f, ty0 + 44.0f, 108.0f, 38.0f, "Jangkar", boats.anchored ? CGreen() : CPanel(), CCream(), 14.0f, ev.onToggleAnchor);
            DrawBtn(sh, tx, tx0 - 122.0f, ty0 + 90.0f, 108.0f, 38.0f, "Klakson", CAmber(), CDark(), 14.0f, ev.onHorn);
            DrawBtn(sh, tx, tx0 - 122.0f, ty0 + 136.0f, 108.0f, 38.0f, "Turun", CRed(), CCream(), 14.0f, ev.onDismount);
        } else {
            // Joystick
            Vec2 jc = JoyCenter(S);
            float jRad = 66.0f * Clamp(S.joy, 0.7f, 1.5f);
            DrawBox(sh, tx, jc.x - jRad, jc.y - jRad, jRad * 2, jRad * 2, {1, 1, 1, 0.16f}, CGold(), true);
            float kRad = jRad * 0.42f;
            DrawRect(sh, tx.circle, jc.x + joyX * jRad * 0.5f - kRad, jc.y + joyY * jRad * 0.5f - kRad, kRad * 2, kRad * 2, {CGold().x, CGold().y, CGold().z, 0.88f});

            // Action / Jump / Run / Sit
            Vec2 ac = ActCenter(S) + actBtnOff;
            DrawBox(sh, tx, ac.x - 48, ac.y - 48, 96, 96, CRed(), CDark(), true);
            std::string hid = inv.HeldId();
            DrawRect(sh, tx.GetIcon(hid.empty() ? "hand" : hid), ac.x - 28, ac.y - 28, 56, 56, {1,1,1,1});

            Vec2 jpc = JmpCenter(S) + jmpBtnOff;
            DrawBox(sh, tx, jpc.x - 36, jpc.y - 36, 72, 72, CPanel(), CDark(), true);
            DrawRect(sh, tx.GetIcon("up"), jpc.x - 20, jpc.y - 20, 40, 40, {1,1,1,1});

            float sideX = S.left ? (safeL + 20.0f) : (virtW - safeR - 80.0f);
            DrawBox(sh, tx, sideX, virtH - safeB - 188.0f, 58, 58, ps.run ? CGreen() : CWood(), CDark(), true);
            DrawRect(sh, tx.GetIcon("run"), sideX + 12, virtH - safeB - 176.0f, 34, 34, {1,1,1,1});

            float sitX = S.left ? (safeL + 92.0f) : (virtW - safeR - 152.0f);
            DrawBox(sh, tx, sitX, virtH - safeB - 174.0f, 58, 58, ps.sit ? CGreen() : CWood(), CDark(), true);
            DrawRect(sh, tx.GetIcon(ps.sit ? "stand" : "sit"), sitX + 12, virtH - safeB - 162.0f, 34, 34, {1,1,1,1});
        }

        // Fishing & Grill HUD
        if (fishing.state != FishingSystem::State::Idle && !fishing.infoText.empty()) {
            float iw = 360.0f, ix = (virtW - iw) * 0.5f, iy = safeT + 88.0f;
            DrawBox(sh, tx, ix, iy, iw, 32.0f, {0.04f,0.09f,0.15f,0.82f}, CGold());
            DrawText(sh, tx, fishing.infoText, virtW * 0.5f, iy + 6.0f, 14.0f, CCream(), 1);
        }
        if (fishing.fightActive) {
            float pw = 360.0f, px = (virtW - pw) * 0.5f, py = safeT + 128.0f;
            DrawBox(sh, tx, px, py, pw, 108.0f, {0.04f,0.09f,0.15f,0.86f}, CGold());
            DrawText(sh, tx, fishing.fishName, px + 12.0f, py + 8.0f, 14.0f, CGold());
            DrawBox(sh, tx, px + 12.0f, py + 34.0f, pw - 24.0f, 14.0f, HexColor(0x1f2b36), CSlot());
            float tn = Clamp01(fishing.tension);
            Vec4 tCol = tn > 0.78f ? CRed() : tn > 0.5f ? CAmber() : HexColor(0x4aa3f0);
            DrawRect(sh, tx.white, px + 12.0f, py + 34.0f, (pw - 24.0f) * tn, 14.0f, tCol);
            DrawRect(sh, tx.white, px + 12.0f + (pw - 24.0f) * 0.84f, py + 31.0f, 3.0f, 20.0f, {1,1,1,0.85f});
            DrawBox(sh, tx, px + 12.0f, py + 58.0f, pw - 24.0f, 10.0f, HexColor(0x1f2b36), CSlot());
            DrawRect(sh, tx.white, px + 12.0f, py + 58.0f, (pw - 24.0f) * Clamp01(fishing.fishStamina), 10.0f, HexColor(0xf2993a));
            DrawText(sh, tx, fishing.directionText, px + 12.0f, py + 78.0f, 13.0f, CCream());
            char db[24]; std::snprintf(db, sizeof(db), "%.1fm", fishing.distance);
            DrawText(sh, tx, db, px + pw - 12.0f, py + 78.0f, 13.0f, CCream(), 2);

            DrawBox(sh, tx, safeL + 28, virtH - safeB - 116, 84, 84, leftHeld ? HexColor(0x4aa3f0) : HexColor(0x2c6fb0), CDark(), true);
            DrawText(sh, tx, "◀", safeL + 70, virtH - safeB - 85, 22, CCream(), 1);
            DrawBox(sh, tx, safeL + 124, virtH - safeB - 116, 84, 84, rightHeld ? HexColor(0x4aa3f0) : HexColor(0x2c6fb0), CDark(), true);
            DrawText(sh, tx, "▶", safeL + 166, virtH - safeB - 85, 22, CCream(), 1);
            DrawBox(sh, tx, virtW - safeR - 134, virtH - safeB - 140, 106, 106, reelHeld ? HexColor(0x55c46e) : HexColor(0x2f9a4a), CDark(), true);
            DrawText(sh, tx, "GULUNG", virtW - safeR - 81, virtH - safeB - 96, 15, CCream(), 1);
        }
        if (fishing.grillActive) {
            float pw = 360.0f, px = (virtW - pw) * 0.5f, py = safeT + 122.0f;
            DrawBox(sh, tx, px, py, pw, 118.0f, {0.10f,0.05f,0.02f,0.9f}, CGold());
            DrawText(sh, tx, "Bakar " + fishing.grillName, virtW * 0.5f, py + 8.0f, 15.0f, CGold(), 1);
            auto drawGrillTrack = [&](const char* lbl, float ry, float prog) {
                DrawText(sh, tx, lbl, px + 12.0f, ry, 12.0f, CCream());
                float gx = px + 144.0f, gw = pw - 156.0f;
                DrawRect(sh, tx.grillGrad, gx, ry, gw, 16.0f, {1,1,1,1});
                float mx = gx + gw * Clamp01(prog / 1.15f);
                DrawRect(sh, tx.white, mx - 2.0f, ry - 3.0f, 4.0f, 22.0f, {1,1,1,1});
            };
            drawGrillTrack("Sisi Bawah (api)", py + 38.0f, fishing.grillA);
            drawGrillTrack("Sisi Atas", py + 66.0f, fishing.grillB);
            const char* stMsg = fishing.grillFlipHint ? "Sisi bawah matang, BALIK sekarang!" :
                                fishing.grillLiftHint ? "Matang sempurna! Tekan ANGKAT!" : "Panggang merata kedua sisi";
            DrawText(sh, tx, stMsg, virtW * 0.5f, py + 92.0f, 12.5f, CGold(), 1);

            DrawBtn(sh, tx, safeL + 30, virtH - safeB - 104, 108, 64, "BALIK", fishing.grillFlipHint ? CGold() : CAmber(), CDark(), 16, ev.onGrillFlip);
            DrawBtn(sh, tx, virtW - safeR - 144, virtH - safeB - 104, 114, 64, "ANGKAT", fishing.grillLiftHint ? CGreen() : CPanel(), CCream(), 16, ev.onGrillLift);
        }
    }

    void RenderMainMenu(const ShaderBank& sh, const TextureBank& tx, bool hasCont) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.04f,0.02f,0.01f,0.45f});
        float w = 380, h = 440, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        DrawBox(sh, tx, x + 20, y + 16, w - 40, 74, CRed(), CGold());
        DrawText(sh, tx, "LOSTBOY", x + w * 0.5f, y + 24, 30, CCream(), 1);
        DrawText(sh, tx, "Boy · Bertahan Hidup & Berlayar", x + w * 0.5f, y + 60, 13, CGold(), 1);

        DrawBtn(sh, tx, x + 35, y + 108, 310, 44, "Lanjutkan Terakhir", hasCont ? CGreen() : CSlot(), hasCont ? CDark() : CCream(), 16, [&]() {
            if (!hasCont) return;
            auto list = SaveSys::LoadIndex();
            if (!list.empty() && ev.onContinueWorld) ev.onContinueWorld(list[0].id);
        });
        DrawBtn(sh, tx, x + 35, y + 162, 310, 44, "Dunia Baru", CAmber(), CDark(), 16, [&]() { screen = Screen::NewWorld; });
        DrawBtn(sh, tx, x + 35, y + 216, 310, 44, "Daftar Dunia", CPanel(), CCream(), 16, [&]() { scrollY = 0; screen = Screen::WorldList; });
        DrawBtn(sh, tx, x + 35, y + 270, 310, 44, "Pengaturan", CPanel(), CCream(), 16, [&]() { returnFromSub = Screen::MainMenu; scrollY = 0; screen = Screen::Settings; });
        DrawBtn(sh, tx, x + 35, y + 324, 310, 44, "Cara Main", CPanel(), CCream(), 16, [&]() { returnFromSub = Screen::MainMenu; scrollY = 0; screen = Screen::Help; });
        DrawBtn(sh, tx, x + 35, y + 378, 310, 42, "Keluar", CRed(), CCream(), 16, ev.onQuit);
    }

    void RenderHeader(const ShaderBank& sh, const TextureBank& tx, float x, float y, float w, const std::string& title, std::function<void()> onClose) {
        DrawBox(sh, tx, x + 10, y + 10, w - 20, 40, CRed(), CGold());
        DrawText(sh, tx, title, x + w * 0.5f, y + 20, 18, CCream(), 1);
        DrawBtn(sh, tx, x + w - 48, y + 14, 32, 32, "X", CDark(), CCream(), 15, std::move(onClose));
    }

    void RenderNewWorld(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.6f});
        float w = 460, h = 440, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        RenderHeader(sh, tx, x, y, w, "DUNIA BARU LOSTBOY", [&]() { screen = Screen::MainMenu; });

        DrawText(sh, tx, "Nama Dunia:", x + 22, y + 76, 15, CCream());
        DrawBtn(sh, tx, x + 195, y + 68, 240, 34, nwWorld, CSlot(), CGold(), 14, [&]() { if (ev.onPromptText) ev.onPromptText(1, "Nama Dunia", nwWorld); });

        DrawText(sh, tx, "Nama Karakter:", x + 22, y + 120, 15, CCream());
        DrawBtn(sh, tx, x + 195, y + 112, 240, 34, nwPlayer, CSlot(), CGold(), 14, [&]() { if (ev.onPromptText) ev.onPromptText(2, "Nama Karakter", nwPlayer); });

        DrawText(sh, tx, "Kesulitan:", x + 22, y + 166, 15, CCream());
        const char* diffs[3] = {"Mudah", "Normal", "Sulit"};
        for (int i = 0; i < 3; ++i) {
            DrawBtn(sh, tx, x + 195 + i * 82, y + 158, 76, 34, diffs[i], nwDiff == i ? CGreen() : CPanel(), nwDiff == i ? CDark() : CCream(), 13, [&, i]() { nwDiff = i; });
        }

        DrawText(sh, tx, "Siang/Malam:", x + 22, y + 212, 15, CCream());
        DrawBtn(sh, tx, x + 315, y + 204, 120, 34, nwDC ? "Aktif" : "Mati", nwDC ? CGreen() : CPanel(), nwDC ? CDark() : CCream(), 14, [&]() { nwDC = !nwDC; });

        DrawText(sh, tx, "Perubahan Cuaca:", x + 22, y + 258, 15, CCream());
        DrawBtn(sh, tx, x + 315, y + 250, 120, 34, nwWC ? "Aktif" : "Mati", nwWC ? CGreen() : CPanel(), nwWC ? CDark() : CCream(), 14, [&]() { nwWC = !nwWC; });

        DrawText(sh, tx, "Seed (opsional):", x + 22, y + 304, 15, CCream());
        DrawBtn(sh, tx, x + 195, y + 296, 240, 34, nwSeed.empty() ? "(Acak)" : nwSeed, CSlot(), CCream(), 14, [&]() { if (ev.onPromptText) ev.onPromptText(3, "Seed Dunia", nwSeed); });

        DrawBtn(sh, tx, x + 110, y + 374, 240, 46, "Mulai Main", CGreen(), CDark(), 17, [&]() {
            screen = Screen::Playing;
            if (ev.onStartNew) ev.onStartNew(nwWorld, nwPlayer, nwDiff, nwDC, nwWC, nwSeed);
        });
    }

    void BeginScroll(float x, float y, float w, float h) const {
        int sx = int(x * uiScale);
        int sw = int(w * uiScale);
        int sh = int(h * uiScale);
        int sy = pxH - int((y + h) * uiScale);
        glEnable(GL_SCISSOR_TEST);
        glScissor(std::max(0, sx), std::max(0, sy), std::max(1, sw), std::max(1, sh));
    }
    void EndScroll() const { glDisable(GL_SCISSOR_TEST); }

    void RenderWorldList(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.6f});
        float w = 540, h = 470, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        RenderHeader(sh, tx, x, y, w, "DAFTAR DUNIA", [&]() { screen = Screen::MainMenu; });

        auto list = SaveSys::LoadIndex();
        float bodyY = y + 60, bodyH = h - 128;
        BeginScroll(x + 14, bodyY, w - 28, bodyH);
        const char* diffs[3] = {"Mudah", "Normal", "Sulit"};
        float ry = bodyY + 4 - scrollY;
        if (list.empty()) {
            DrawText(sh, tx, "Belum ada dunia tersimpan.", x + w * 0.5f, ry + 30, 16, CCream(), 1);
            maxScroll = 0;
        } else {
            for (const auto& it : list) {
                if (ry + 66 > bodyY && ry < bodyY + bodyH) {
                    DrawBox(sh, tx, x + 20, ry, w - 40, 62, CSlot(), CPanel());
                    DrawText(sh, tx, it.name, x + 32, ry + 8, 15, CGold());
                    char sub[64];
                    std::snprintf(sub, sizeof(sub), "Hari %d · %s · %s", it.day, diffs[Clamp(float(it.diff), 0, 2) > 1.5f ? 2 : Clamp(float(it.diff), 0, 2) > 0.5f ? 1 : 0], it.playerName.c_str());
                    DrawText(sh, tx, sub, x + 32, ry + 34, 13, CCream());
                    std::string id = it.id, nm = it.name;
                    DrawBtn(sh, tx, x + w - 180, ry + 13, 72, 36, "Main", CGreen(), CDark(), 14, [&, id]() {
                        screen = Screen::Playing; if (ev.onContinueWorld) ev.onContinueWorld(id);
                    });
                    DrawBtn(sh, tx, x + w - 100, ry + 13, 70, 36, "Hapus", CRed(), CCream(), 14, [&, id, nm]() {
                        AskConfirm("Hapus dunia \"" + nm + "\"?", [&, id]() { if (ev.onDeleteWorld) ev.onDeleteWorld(id); });
                    });
                }
                ry += 70.0f;
            }
            maxScroll = std::max(0.0f, float(list.size()) * 70.0f - bodyH + 12.0f);
        }
        EndScroll();
        DrawBtn(sh, tx, x + (w - 230) * 0.5f, y + h - 54, 230, 42, "+ Buat Dunia Baru", CGreen(), CDark(), 15, [&]() { screen = Screen::NewWorld; });
    }

    void RenderSettings(const ShaderBank& sh, const TextureBank& tx, const SettingsData& S) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.6f});
        float w = 550, h = 500, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        RenderHeader(sh, tx, x, y, w, "PENGATURAN LOSTBOY", [&]() { screen = returnFromSub; });

        sliders.clear();
        float bodyY = y + 58, bodyH = h - 122;
        BeginScroll(x + 14, bodyY, w - 28, bodyH);
        float ry = bodyY + 4 - scrollY;

        auto sec = [&](const char* t) {
            if (ry + 30 > bodyY && ry < bodyY + bodyH) DrawText(sh, tx, t, x + w * 0.5f, ry + 4, 14, CGold(), 1);
            ry += 32.0f;
        };
        auto tog = [&](const char* lbl, bool v, std::function<void()> flip) {
            if (ry + 38 > bodyY && ry < bodyY + bodyH) {
                DrawBox(sh, tx, x + 20, ry, w - 40, 36, CSlot(), CPanel());
                DrawText(sh, tx, lbl, x + 32, ry + 8, 14, CCream());
                DrawBtn(sh, tx, x + w - 116, ry + 4, 86, 28, v ? "Aktif" : "Mati", v ? CGreen() : CPanel(), v ? CDark() : CCream(), 13, std::move(flip));
            }
            ry += 42.0f;
        };
        auto sld = [&](int sid, const char* lbl, float v, float mn, float mx) {
            if (ry + 38 > bodyY && ry < bodyY + bodyH) {
                DrawBox(sh, tx, x + 20, ry, w - 40, 36, CSlot(), CPanel());
                DrawText(sh, tx, lbl, x + 32, ry + 8, 14, CCream());
                float sx = x + w - 210, sw = 175, sy = ry + 13;
                DrawRect(sh, tx.white, sx, sy, sw, 10, CDark());
                float u = Clamp01((v - mn) / (mx - mn));
                DrawRect(sh, tx.white, sx, sy, sw * u, 10, CAmber());
                DrawRect(sh, tx.circle, sx + sw * u - 10, sy - 5, 20, 20, CGold());
                sliders.push_back({sid, sx - 10, ry, sw + 20, 36, mn, mx});
            }
            ry += 42.0f;
        };
        auto chc = [&](const char* lbl, const char* valTxt, std::function<void()> next) {
            if (ry + 38 > bodyY && ry < bodyY + bodyH) {
                DrawBox(sh, tx, x + 20, ry, w - 40, 36, CSlot(), CPanel());
                DrawText(sh, tx, lbl, x + 32, ry + 8, 14, CCream());
                DrawBtn(sh, tx, x + w - 170, ry + 4, 140, 28, valTxt, CAmber(), CDark(), 13, std::move(next));
            }
            ry += 42.0f;
        };

        auto* pS = editSettingsPtr;
        sec("— SUARA —");
        tog("Musik", S.music, [&, pS]() { pS->music = !pS->music; ev.onSaveSettings(); });
        tog("Efek Suara", S.sfx, [&, pS]() { pS->sfx = !pS->sfx; ev.onSaveSettings(); });
        sld(0, "Volume", S.vol, 0.0f, 1.0f);
        tog("Getaran", S.vib, [&, pS]() { pS->vib = !pS->vib; ev.onSaveSettings(); });

        sec("— GRAFIK —");
        const char* gfxs[4] = {"Rendah", "Sedang", "Tinggi", "Ultra Realistis"};
        int gi = Clamp(int(std::round(S.gfx)), 0, 3);
        chc("Kualitas Grafik", gfxs[gi], [&, pS]() { pS->gfx = float((int(std::round(pS->gfx)) + 1) % 4); ev.onSaveSettings(); });
        sld(1, "Resolusi", S.res, 0.5f, 1.0f);
        const char* views[3] = {"Dekat", "Normal", "Jauh"};
        chc("Jarak Pandang", views[int(Clamp(std::round(S.view), 0, 2))], [&, pS]() { pS->view = float((int(std::round(pS->view)) + 1) % 3); ev.onSaveSettings(); });
        tog("Awan", S.cloud, [&, pS]() { pS->cloud = !pS->cloud; ev.onSaveSettings(); });
        sld(2, "Kegelapan Malam", S.dark, 0.4f, 1.0f);
        tog("Tampilkan FPS", S.fps, [&, pS]() { pS->fps = !pS->fps; ev.onSaveSettings(); });

        sec("— KONTROL —");
        tog("Mode Kidal", S.left, [&, pS]() { pS->left = !pS->left; ev.onSaveSettings(); });
        sld(3, "Ukuran Joystick", S.joy, 0.7f, 1.5f);
        sld(4, "Kepekaan Kamera", S.sens, 0.5f, 2.0f);
        const char* zooms[3] = {"Jauh", "Normal", "Dekat"};
        chc("Zoom Kamera", zooms[int(Clamp(std::round(S.zoom), 0, 2))], [&, pS]() { pS->zoom = float((int(std::round(pS->zoom)) + 1) % 3); ev.onSaveSettings(); });

        sec("— UMUM —");
        tog("Simpan Otomatis", S.autoSave, [&, pS]() { pS->autoSave = !pS->autoSave; ev.onSaveSettings(); });
        tog("Jam & Cuaca", S.clk, [&, pS]() { pS->clk = !pS->clk; ev.onSaveSettings(); });

        maxScroll = std::max(0.0f, (ry + scrollY - bodyY) - bodyH + 14.0f);
        EndScroll();
        DrawBtn(sh, tx, x + (w - 220) * 0.5f, y + h - 52, 220, 40, "Hapus Semua Dunia", CRed(), CCream(), 14, [&]() {
            AskConfirm("Hapus SEMUA dunia tersimpan? Pengaturan aman.", ev.onDeleteAllWorlds);
        });
    }

    void RenderHelp(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.6f});
        float w = 560, h = 470, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        RenderHeader(sh, tx, x, y, w, "CARA MAIN LOSTBOY", [&]() { screen = returnFromSub; });

        static const std::vector<std::string> lines = {
            "— KONTROL DASAR —",
            "· Gerakkan Boy memakai joystick di kiri layar.",
            "· Geser layar untuk putar kamera, cubit 2 jari untuk zoom.",
            "· Tekan/tahan Aksi untuk menebang, menambang, & memetik.",
            "· Aktifkan Lari untuk lari cepat; Duduk pulihkan tenaga.",
            "",
            "— BERTAHAN HIDUP & TIDUR —",
            "· Jaga Darah, Lapar, Haus, Tenaga, dan Suhu tubuh Boy.",
            "· Kumpulkan kayu, batu, serat lewat menu Tas / Buat.",
            "· Buat Kapak, Beliung, Pedang, Obor, Api Unggun, Tenda, Kapal.",
            "· Nyalakan Api Unggun agar hangat dan bisa membakar ikan.",
            "· Tidur di Tenda saat malam untuk simpan titik spawn.",
            "",
            "— MEMANCING & KAPAL —",
            "· Pegang pancing menghadap air dalam lalu tekan Aksi.",
            "· Saat SAMBAR, tekan Aksi lagi untuk bertarung.",
            "· Tahan ◀ / ▶ berlawanan arah ikan, lalu tahan GULUNG.",
            "· Pegang ikan dekat api unggun untuk memanggang.",
            "· Letakkan Kapal Nelayan di laut lalu naiki untuk berlayar."
        };
        float bodyY = y + 58, bodyH = h - 76;
        BeginScroll(x + 14, bodyY, w - 28, bodyH);
        float ry = bodyY + 8 - scrollY;
        for (const auto& l : lines) {
            if (ry + 24 > bodyY && ry < bodyY + bodyH) {
                bool isHdr = !l.empty() && l[0] == '\xe2'; // —
                DrawText(sh, tx, l, x + 26, ry, isHdr ? 15.0f : 13.5f, isHdr ? CGold() : CCream());
            }
            ry += 24.0f;
        }
        maxScroll = std::max(0.0f, float(lines.size()) * 24.0f - bodyH + 16.0f);
        EndScroll();
    }

    void RenderPause(const ShaderBank& sh, const TextureBank& tx, const std::string& wName) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.6f});
        float w = 360, h = 400, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        RenderHeader(sh, tx, x, y, w, "JEDA · LOSTBOY", [&]() { screen = Screen::Playing; });
        DrawBtn(sh, tx, x + 25, y + 66, 310, 44, "Lanjutkan", CGreen(), CDark(), 16, [&]() { screen = Screen::Playing; });
        DrawBtn(sh, tx, x + 25, y + 120, 310, 44, "Simpan Game", CAmber(), CDark(), 16, [&]() { if (ev.onSave) ev.onSave(); ShowFeed("Game tersimpan"); });
        DrawBtn(sh, tx, x + 25, y + 174, 310, 44, "Pengaturan", CPanel(), CCream(), 16, [&]() { returnFromSub = Screen::Pause; scrollY = 0; screen = Screen::Settings; });
        DrawBtn(sh, tx, x + 25, y + 228, 310, 44, "Cara Main", CPanel(), CCream(), 16, [&]() { returnFromSub = Screen::Pause; scrollY = 0; screen = Screen::Help; });
        DrawBtn(sh, tx, x + 25, y + 282, 310, 44, "Kembali ke Menu", CPanel(), CCream(), 16, [&]() { if (ev.onSave) ev.onSave(); screen = Screen::MainMenu; });
        DrawBtn(sh, tx, x + 25, y + 336, 310, 42, "Hapus Dunia Ini", CRed(), CCream(), 16, [&, wName]() {
            AskConfirm("Hapus dunia \"" + wName + "\" selamanya?", [&]() { if (ev.onDeleteWorld) ev.onDeleteWorld("__CURRENT__"); screen = Screen::MainMenu; });
        });
    }

    void RenderBagModal(const ShaderBank& sh, const TextureBank& tx, const Inventory& inv) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.6f});
        float w = 560, h = 500, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        DrawBtn(sh, tx, x + 14, y + 12, 120, 36, "TAS", !craftTab ? CGreen() : CPanel(), !craftTab ? CDark() : CCream(), 15, [&]() { craftTab = false; scrollY = 0; });
        DrawBtn(sh, tx, x + 142, y + 12, 120, 36, "BUAT", craftTab ? CGreen() : CPanel(), craftTab ? CDark() : CCream(), 15, [&]() { craftTab = true; scrollY = 0; });
        DrawBtn(sh, tx, x + w - 48, y + 12, 36, 36, "X", CRed(), CCream(), 16, [&]() { screen = Screen::Playing; });

        Inventory* pI = editInvPtr;
        float bodyY = y + 58, bodyH = h - 72;
        BeginScroll(x + 14, bodyY, w - 28, bodyH);
        float ry = bodyY + 4 - scrollY;

        if (!craftTab) {
            DrawText(sh, tx, "HOTBAR", x + 22, ry, 13, CGold()); ry += 22;
            for (int i = 0; i < Inventory::Size; ++i) {
                if (i == 8) { ry += 62; DrawText(sh, tx, "TAS", x + 22, ry, 13, CGold()); ry += 22; }
                int col = (i < 8) ? i : ((i - 8) % 8);
                int row = (i < 8) ? 0 : ((i - 8) / 8);
                float sx = x + 22 + col * 64.0f, sy = ry + row * 60.0f;
                Vec4 bg = (moveMode && i == selSlot) ? CAmber() : (i == selSlot) ? CGold() : (i == inv.held) ? CGreen() : CSlot();
                DrawBox(sh, tx, sx, sy, 56, 56, bg, CWood());
                const Slot& sl = inv.slots[i];
                if (!sl.empty()) {
                    DrawRect(sh, tx.GetIcon(sl.id), sx + 8, sy + 8, 40, 40, {1,1,1,1});
                    DrawText(sh, tx, std::to_string(sl.n), sx + 52, sy + 36, 13, CCream(), 2);
                }
                hitboxes.push_back({sx, sy, 56, 56, [&, pI, i]() {
                    if (moveMode && selSlot >= 0 && !pI->slots[selSlot].empty() && i != selSlot) {
                        pI->MoveSlot(selSlot, i); moveMode = false; selSlot = i;
                    } else { moveMode = false; selSlot = i; }
                }});
            }
            ry += 126.0f;
            DrawBox(sh, tx, x + 20, ry, w - 40, 92, CSlot(), CPanel());
            if (selSlot >= 0 && selSlot < Inventory::Size && !inv.slots[selSlot].empty()) {
                const Slot& sl = inv.slots[selSlot];
                const ItemDef* it = GameData::Get().FindItem(sl.id);
                std::string nm = it ? it->name : sl.id;
                DrawText(sh, tx, nm + " x" + std::to_string(sl.n), x + 32, ry + 8, 15, CGold());
                float bx = x + 30.0f, by2 = ry + 44.0f;
                if (it && it->kind == ItemKind::Food) {
                    std::string eid = sl.id;
                    DrawBtn(sh, tx, bx, by2, 74, 34, eid == "gelasA" ? "Minum" : "Makan", CGreen(), CDark(), 13, [&, eid, nm]() {
                        screen = Screen::Playing;
                        if (eid == "gelasA") { if (ev.onEat) ev.onEat(eid); }
                        else AskConfirm("Makan " + nm + "?", [&, eid]() { if (ev.onEat) ev.onEat(eid); });
                    });
                    bx += 80;
                }
                DrawBtn(sh, tx, bx, by2, 76, 34, selSlot == inv.held ? "Lepas" : "Pegang", CAmber(), CDark(), 13, [&, pI]() {
                    pI->held = (selSlot == pI->held) ? -1 : selSlot; screen = Screen::Playing;
                });
                bx += 82;
                DrawBtn(sh, tx, bx, by2, 92, 34, selSlot >= 8 ? "Ke Hotbar" : "Ke Tas", CPanel(), CCream(), 13, [&, pI]() {
                    int lo = selSlot >= 8 ? 0 : 8, hi = selSlot >= 8 ? 8 : 24, k = -1;
                    for (int q = lo; q < hi; ++q) if (pI->slots[q].empty()) { k = q; break; }
                    if (k < 0) { ShowFeed(selSlot >= 8 ? "Hotbar penuh" : "Tas penuh"); return; }
                    pI->MoveSlot(selSlot, k); moveMode = false; selSlot = k;
                });
                bx += 98;
                DrawBtn(sh, tx, bx, by2, 76, 34, moveMode ? "Ketuk.." : "Pindah", moveMode ? CGreen() : CPanel(), CCream(), 13, [&]() { moveMode = !moveMode; });
                bx += 82;
                std::string did = sl.id;
                DrawBtn(sh, tx, bx, by2, 74, 34, "Buang 1", CRed(), CCream(), 13, [&, did]() { if (ev.onDropOne) ev.onDropOne(did); });
            } else {
                DrawText(sh, tx, moveMode ? "Ketuk slot tujuan untuk menukar." : "Pilih barang lalu Pegang / Pindah / Buang.", x + 32, ry + 34, 14, CCream());
            }
            char wb[64]; std::snprintf(wb, sizeof(wb), "Beban: %.0f / %.0f", inv.BagWeight(), GameData::BagCapacity);
            DrawText(sh, tx, wb, x + 24, ry + 100, 13, CGold());
            maxScroll = 0;
        } else {
            const auto& recs = GameData::Get().recipes;
            for (const auto& rec : recs) {
                if (ry + 62 > bodyY && ry < bodyY + bodyH) {
                    bool can = inv.CanCraft(rec);
                    const ItemDef* res = GameData::Get().FindItem(rec.id);
                    DrawBox(sh, tx, x + 20, ry, w - 40, 60, CSlot(), CPanel());
                    DrawRect(sh, tx.GetIcon(rec.id), x + 30, ry + 10, 40, 40, {1,1,1,1});
                    std::string title = (res ? res->name : rec.id) + (rec.count > 1 ? " x" + std::to_string(rec.count) : "");
                    DrawText(sh, tx, title, x + 80, ry + 8, 14, CGold());
                    std::string need;
                    for (const auto& kv : rec.cost) {
                        const ItemDef* kd = GameData::Get().FindItem(kv.first);
                        if (!need.empty()) need += ", ";
                        need += (kd ? kd->name : kv.first) + " " + std::to_string(inv.Count(kv.first)) + "/" + std::to_string(kv.second);
                    }
                    DrawText(sh, tx, need, x + 80, ry + 32, 12, can ? CGreen() : HexColor(0xff8278));
                    Recipe copy = rec;
                    DrawBtn(sh, tx, x + w - 156, ry + 12, 60, 36, "Buat", can ? CGreen() : CWood(), CDark(), 13, [&, pI, copy]() {
                        std::string f; if (pI->Craft(copy, false, &f)) { if (audioPtr) audioPtr->Play("craft"); ShowFeed(f); } else if (!f.empty()) ShowFeed(f);
                    });
                    DrawBtn(sh, tx, x + w - 90, ry + 12, 60, 36, "Max", can ? CAmber() : CWood(), CDark(), 13, [&, pI, copy]() {
                        std::string f; if (pI->Craft(copy, true, &f)) { if (audioPtr) audioPtr->Play("craft"); ShowFeed(f); } else if (!f.empty()) ShowFeed(f);
                    });
                }
                ry += 66.0f;
            }
            maxScroll = std::max(0.0f, float(recs.size()) * 66.0f - bodyH + 12.0f);
        }
        EndScroll();
    }

    void RenderDeath(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.22f,0,0,0.72f});
        float w = 360, h = 210, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CRed());
        DrawText(sh, tx, "BOY KEHABISAN NYAWA!", virtW * 0.5f, y + 32, 20, CRed(), 1);
        DrawText(sh, tx, "Kamu pingsan di alam liar.", virtW * 0.5f, y + 76, 14, CCream(), 1);
        DrawBtn(sh, tx, x + 70, y + 138, 220, 46, "Bangun Kembali", CGreen(), CDark(), 16, [&]() {
            screen = Screen::Playing; if (ev.onRespawn) ev.onRespawn();
        });
    }

    void RenderConfirm(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.65f});
        float w = 400, h = 185, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        DrawText(sh, tx, cfmMsg, virtW * 0.5f, y + 48, 15, CCream(), 1);
        DrawBtn(sh, tx, x + 52, y + 120, 128, 42, "Tidak", CPanel(), CCream(), 15, [&]() {
            cfmOpen = false; auto cb = cfmNo; cfmYes = nullptr; cfmNo = nullptr; if (cb) cb();
        });
        DrawBtn(sh, tx, x + 220, y + 120, 128, 42, "Ya", CGreen(), CDark(), 15, [&]() {
            cfmOpen = false; auto cb = cfmYes; cfmYes = nullptr; cfmNo = nullptr; if (cb) cb();
        });
    }

    // ---- Hit Tests ---------------------------------------------------
    void HandleModalDown(int pid, float x, float y, const SettingsData& S) {
        for (int i = int(hitboxes.size()) - 1; i >= 0; --i) {
            const auto& h = hitboxes[i];
            if (x >= h.x && x <= h.x + h.w && y >= h.y && y <= h.y + h.h) {
                if (audioPtr) audioPtr->Play("ui");
                auto fn = h.onClick;
                if (fn) fn();
                return;
            }
        }
        if (screen == Screen::Settings) {
            for (const auto& s : sliders) {
                if (x >= s.x && x <= s.x + s.w && y >= s.y && y <= s.y + s.h) {
                    ptrs[pid] = {R_SLIDER, x, y, x, y, 0, 0, s.id, false};
                    UpdateSliderDrag(s.id, x, *editSettingsPtr);
                    return;
                }
            }
        }
        if (screen == Screen::WorldList || screen == Screen::Settings || screen == Screen::Help || screen == Screen::Bag) {
            ptrs[pid] = {R_SCROLL, x, y, x, y, 0, 0, -1, false};
        }
    }

    bool HandleHudDown(int pid, float x, float y, const SettingsData& S, const Inventory& inv,
                       const Boats& boats, const FishingSystem& fishing, bool onBoat) {
        // Check Fishing buttons first
        if (fishing.fightActive) {
            if (std::hypot(x - (safeL + 70), y - (virtH - safeB - 74)) < 46) { leftHeld = true; ptrs[pid] = {R_FISH_L, x,y,x,y}; return true; }
            if (std::hypot(x - (safeL + 166), y - (virtH - safeB - 74)) < 46) { rightHeld = true; ptrs[pid] = {R_FISH_R, x,y,x,y}; return true; }
            if (std::hypot(x - (virtW - safeR - 81), y - (virtH - safeB - 87)) < 58) { reelHeld = true; ptrs[pid] = {R_FISH_G, x,y,x,y}; return true; }
        }
        // Check click hitboxes (top util buttons, grill/boat buttons)
        for (int i = int(hitboxes.size()) - 1; i >= 0; --i) {
            const auto& h = hitboxes[i];
            if (x >= h.x && x <= h.x + h.w && y >= h.y && y <= h.y + h.h) {
                if (audioPtr) audioPtr->Play("ui");
                auto fn = h.onClick;
                if (fn) fn();
                return true;
            }
        }
        // Check hotbar slots
        float hw = 436.0f, hh = 56.0f, hx = (virtW - hw) * 0.5f, hy = virtH - safeB - hh - 14.0f;
        if (x >= hx && x <= hx + hw && y >= hy && y <= hy + hh) {
            int idx = int((x - hx - 8.0f) / 53.0f);
            if (idx >= 0 && idx < Inventory::Hotbar && editInvPtr) {
                if (audioPtr) audioPtr->Play("ui");
                if (!editInvPtr->slots[idx].empty()) editInvPtr->held = (editInvPtr->held == idx) ? -1 : idx;
            }
            return true;
        }
        if (onBoat) {
            Vec2 wc = WheelCenter();
            if (std::hypot(x - wc.x, y - wc.y) < 74.0f) {
                ptrs[pid] = {R_WHEEL, x, y, x, y, boats.wheelAngle, std::atan2(y - wc.y, x - wc.x)};
                editBoatsPtr->wheelDown = true;
                return true;
            }
            float tx0, ty0, tw0, th0; ThrRect(tx0, ty0, tw0, th0);
            if (x >= tx0 && x <= tx0 + tw0 && y >= ty0 && y <= ty0 + th0) {
                ptrs[pid] = {R_THR, x, y, x, y};
                SetThrottleAtY(y, *editBoatsPtr);
                return true;
            }
            return false;
        }
        // Joystick
        Vec2 jc = JoyCenter(S);
        float jRad = 72.0f * Clamp(S.joy, 0.7f, 1.5f);
        if (std::hypot(x - jc.x, y - jc.y) < jRad) {
            ptrs[pid] = {R_JOY, x, y, x, y};
            UpdateJoystick(x, y, S);
            return true;
        }
        // Action / Jump / Run / Sit
        Vec2 ac = ActCenter(S);
        if (std::hypot(x - ac.x, y - ac.y) < 52.0f) {
            actHeld = true; ptrs[pid] = {R_ACT, x, y, x, y};
            if (ev.onActionDown) ev.onActionDown();
            return true;
        }
        Vec2 jpc = JmpCenter(S);
        if (std::hypot(x - jpc.x, y - jpc.y) < 40.0f) {
            ptrs[pid] = {R_JMP, x, y, x, y};
            if (ev.onJump) ev.onJump();
            return true;
        }
        float sideX = S.left ? (safeL + 20.0f) : (virtW - safeR - 80.0f);
        if (x >= sideX && x <= sideX + 60 && y >= virtH - safeB - 190 && y <= virtH - safeB - 130) {
            if (audioPtr) audioPtr->Play("ui");
            if (ev.onToggleRun) ev.onToggleRun();
            return true;
        }
        float sitX = S.left ? (safeL + 92.0f) : (virtW - safeR - 152.0f);
        if (x >= sitX && x <= sitX + 60 && y >= virtH - safeB - 176 && y <= virtH - safeB - 116) {
            if (audioPtr) audioPtr->Play("ui");
            if (ev.onToggleSit) ev.onToggleSit();
            return true;
        }
        return false;
    }

    void UpdateJoystick(float x, float y, const SettingsData& S) {
        Vec2 jc = JoyCenter(S);
        float r = 66.0f * Clamp(S.joy, 0.7f, 1.5f);
        Vec2 d{(x - jc.x) / r, (y - jc.y) / r};
        if (d.Len() > 1.0f) d = d * (1.0f / d.Len());
        joyX = d.x; joyY = d.y; // y up is negative, matches joyY < 0 == forward!
    }

    void SetThrottleAtY(float y, Boats& boats) const {
        float tx0, ty0, tw0, th0; ThrRect(tx0, ty0, tw0, th0);
        float pad = 18.0f;
        float f = Clamp01(1.0f - (y - ty0 - pad) / std::max(1.0f, th0 - pad * 2.0f));
        float v = f * 1.4f - 0.4f;
        if (std::abs(v) < 0.07f) v = 0.0f;
        boats.throttle = Clamp(v, -0.4f, 1.0f);
    }

    void UpdateSliderDrag(int sid, float x, SettingsData& S) {
        for (const auto& s : sliders) {
            if (s.id != sid) continue;
            float u = Clamp01((x - (s.x + 10.0f)) / std::max(1.0f, s.w - 20.0f));
            float val = Lerp(s.minV, s.maxV, u);
            if (sid == 0) S.vol = val;
            else if (sid == 1) S.res = val;
            else if (sid == 2) S.dark = val;
            else if (sid == 3) S.joy = val;
            else if (sid == 4) S.sens = val;
            if (ev.onSaveSettings) ev.onSaveSettings();
            break;
        }
    }

public:
    SettingsData* editSettingsPtr = nullptr;
    Inventory* editInvPtr = nullptr;
    Boats* editBoatsPtr = nullptr;
    RimbaAudio* audioPtr = nullptr;
};

} // namespace rimba
