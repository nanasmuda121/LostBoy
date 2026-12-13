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
    std::function<void(const std::string& wname, const std::string& pname, int diff, bool dc, bool wc, const std::string& seed, int gender)> onStartNew;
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
    std::function<void()> onToggleSneak;
    std::function<void(const std::string& id)> onEat;
    std::function<void(const std::string& id)> onDropOne;
    std::function<void()> onToggleAnchor;
    std::function<void()> onHorn;
    std::function<void()> onDismount;
    std::function<void()> onGrillFlip;
    std::function<void()> onGrillLift;
    std::function<void()> onCloseBag;
    std::function<bool()> onNearCraftTable;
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

    // Web-proportioned virtual space (~440p landscape mobile CSS scale)
    float virtW = 780.0f, virtH = 440.0f, uiScale = 1.0f;
    int pxW = 1280, pxH = 720;
    float safeL = 0, safeT = 0, safeR = 0, safeB = 0;

    // Live Touch State exported to Game Loop
    float joyX = 0, joyY = 0;
    bool joyActive = false;
    Vec2 joyAnchor{0, 0};
    bool actHeld = false, jmpHeld = false, leftHeld = false, rightHeld = false, reelHeld = false, aimHeld = false;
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
    int nwDiff = 1, nwGender = 0;
    bool nwDC = true, nwWC = true;

    // Bag / Minecraft Craft state
    bool craft3x3 = false;
    bool recipeBook = false;
    int selSlot = -1;
    int mcSplitMode = 0; // 0 = Semua, 1 = /2, 2 = x1
    Vec2 lastPtrPos{390, 220};

    FontAtlas font;
    UIEvents ev;

    // Non-owning pointers set once by main app
    SettingsData* editSettingsPtr = nullptr;
    Inventory* editInvPtr = nullptr;
    Boats* editBoatsPtr = nullptr;
    RimbaAudio* audioPtr = nullptr;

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
        uiScale = std::max(0.75f, std::min(pxH / 440.0f, pxW / 780.0f));
        virtH = pxH / uiScale;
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
        joyActive = false;
        actHeld = jmpHeld = leftHeld = rightHeld = reelHeld = aimHeld = camDragging = false;
        actBtnOff = jmpBtnOff = {0, 0};
    }

    void OnPointerDown(int pid, float rawX, float rawY, const SettingsData& S, const Inventory& inv,
                       const Boats& boats, const FishingSystem& fishing, bool onBoat) {
        float x = rawX / uiScale, y = rawY / uiScale;
        if (cfmOpen || screen != Screen::Playing) {
            HandleModalDown(pid, x, y, S);
            return;
        }
        if (HandleHudDown(pid, x, y, S, inv, boats, fishing, onBoat)) return;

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
            if (!ap.moved && std::hypot(x - ap.sx, y - ap.sy) < 6.0f) return;
            ap.moved = true; aimHeld = true;
            float dx = x - ap.lx, dy = y - ap.ly;
            yawDelta += dx * 0.006f * S.sens;
            pitchDelta += dy * 0.004f * S.sens;
            Vec2 off{x - ap.sx, y - ap.sy};
            if (off.Len() > 54.0f) off = off * (54.0f / off.Len());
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
        if (r == R_JOY) { joyActive = false; joyX = joyY = 0; }
        else if (r == R_ACT) { actHeld = false; aimHeld = false; actBtnOff = {0,0}; if (ev.onActionUp) ev.onActionUp(); }
        else if (r == R_JMP) { jmpHeld = false; aimHeld = false; jmpBtnOff = {0,0}; }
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
                const std::string& curWorldName, const std::vector<WeatherSystem::ScreenDrop>* screenDrops = nullptr) {
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(sh.ui.prog);
        sh.ui.SetV2("u_screen", virtW, virtH);
        glBindVertexArray(quadVao);

        // Camera rain droplets sliding on glass in Ultra
        if (screenDrops && screen == Screen::Playing) {
            for (const auto& d : *screenDrops) {
                if (!d.active) continue;
                float u = d.age / 3.2f;
                float a = u < 0.12f ? (u / 0.12f) * 0.72f : Lerp(0.72f, 0.0f, (u - 0.12f) / 0.88f);
                float dy = u > 0.70f ? ((u - 0.70f) / 0.30f) * 44.0f : (u * 8.0f);
                float sx = d.w * (u < 0.12f ? Lerp(0.45f, 1.0f, u / 0.12f) : 1.0f);
                float sy = d.h * (u > 0.70f ? 1.25f : 1.0f);
                DrawRect(sh, tx.circleSoft, d.x * virtW, d.y * virtH + dy, sx, sy, {0.82f, 0.90f, 1.0f, a});
            }
        }

        // Underwater depth tint vignette
        if (ps.y < -0.45f) {
            float uw = Clamp01((-0.45f - ps.y) / 1.8f);
            DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.04f, 0.28f, 0.48f, 0.16f + 0.24f * uw});
        }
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

        if (screen == Screen::MainMenu) RenderMainMenu(sh, tx, hasWorldContinue, S);
        else if (screen == Screen::NewWorld) RenderNewWorld(sh, tx);
        else if (screen == Screen::WorldList) RenderWorldList(sh, tx);
        else if (screen == Screen::Settings) RenderSettings(sh, tx, S);
        else if (screen == Screen::Help) RenderHelp(sh, tx);
        else if (screen == Screen::Pause) RenderPause(sh, tx, curWorldName);
        else if (screen == Screen::Bag) RenderBagModal(sh, tx, inv, ps);
        else if (screen == Screen::Death) RenderDeath(sh, tx, ps.gender);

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

    static Vec4 CWood()  { return HexColor(0x4a220c); }
    static Vec4 CPanel() { return HexColor(0x6b3415); }
    static Vec4 CSlot()  { return HexColor(0x3a1a09); }
    static Vec4 CDark()  { return HexColor(0x281307); }
    static Vec4 CGold()  { return HexColor(0xf6cf63); }
    static Vec4 CAmber() { return HexColor(0xd9893a); }
    static Vec4 CRed()   { return HexColor(0xe2553e); }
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
        DrawRect(sh, t, x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, border);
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
        renderPass(1.2f, 1.2f, {0, 0, 0, col.w * 0.85f});
        renderPass(0, 0, col);
    }

    void DrawBtn(const ShaderBank& sh, const TextureBank& tx, float x, float y, float w, float h,
                 const std::string& label, const Vec4& bg, const Vec4& fg, float fontSize, std::function<void()> onClick) {
        DrawBox(sh, tx, x, y, w, h, bg, CDark());
        DrawText(sh, tx, label, x + w * 0.5f, y + (h - fontSize * 1.15f) * 0.5f, fontSize, fg, 1);
        hitboxes.push_back({x, y, w, h, std::move(onClick)});
    }

    // ---- Shared HUD Geometry (1:1 matching web style.css in 440p space!) ----
    Vec2 JoyCenter(const SettingsData& S) const {
        float rad = 58.0f * Clamp(S.joy, 0.7f, 1.5f);
        float x = S.left ? (virtW - safeR - 22.0f - rad) : (safeL + 22.0f + rad);
        float y = virtH - safeB - 18.0f - rad;
        return {x, y};
    }
    void JoyTouchRect(const SettingsData& S, float& x0, float& y0, float& x1, float& y1) const {
        float hx, hy, hw, hh;
        HotbarRect(hx, hy, hw, hh);
        y0 = virtH * 0.42f;
        y1 = virtH - safeB;
        if (S.left) {
            x0 = hx + hw + 6.0f;
            x1 = virtW - safeR;
        } else {
            x0 = safeL;
            x1 = hx - 6.0f;
        }
    }
    Vec2 ActCenter(const SettingsData& S) const {
        float x = S.left ? (safeL + 66.0f) : (virtW - safeR - 66.0f);
        return {x, virtH - safeB - 60.0f};
    }
    Vec2 JmpCenter(const SettingsData& S) const {
        float x = S.left ? (safeL + 156.0f) : (virtW - safeR - 156.0f);
        return {x, virtH - safeB - 50.0f};
    }
    void RunPos(const SettingsData& S, float& rx, float& ry) const {
        rx = S.left ? (safeL + 122.0f) : (virtW - safeR - 122.0f - 52.0f);
        ry = virtH - safeB - 108.0f - 52.0f;
    }
    void SitPos(const SettingsData& S, float& sx, float& sy) const {
        sx = S.left ? (safeL + 42.0f) : (virtW - safeR - 42.0f - 52.0f);
        sy = virtH - safeB - 118.0f - 52.0f;
    }
    void SneakPos(const SettingsData& S, float& nx, float& ny) const {
        nx = S.left ? (safeL + 190.0f) : (virtW - safeR - 190.0f - 48.0f);
        ny = virtH - safeB - 94.0f - 48.0f;
    }
    void HotbarRect(float& hx, float& hy, float& hw, float& hh) const {
        hw = 414.0f; hh = 50.0f; hx = (virtW - hw) * 0.5f; hy = virtH - safeB - hh - 8.0f;
    }
    Vec2 WheelCenter() const { return {safeL + 84.0f, virtH - safeB - 78.0f}; }
    void ThrRect(float& x, float& y, float& w, float& h) const {
        w = 56.0f; h = 158.0f; x = virtW - safeR - 18.0f - w; y = virtH - safeB - 14.0f - h;
    }

    void RenderHUD(const ShaderBank& sh, const TextureBank& tx, const PlayerState& ps, const SettingsData& S,
                   const Inventory& inv, const Boats& boats, const FishingSystem& fishing,
                   float gameT, int day, const std::string& wxWord) {
        // Top-left status bars (#bars)
        float bx = safeL + 10.0f, by = safeT + 8.0f;
        Vec4 cardBg = CDark(); cardBg.w = 0.78f;
        DrawBox(sh, tx, bx, by, 148.0f, 88.0f, cardBg, CGold());
        struct BarDef { const char* ic; float val; Vec4 col; };
        BarDef bars[4] = {
            {"heart", ps.hp / 100.0f, HexColor(0xe8434f)},
            {"hunger", ps.hu / 100.0f, CAmber()},
            {"drop", ps.th / 100.0f, HexColor(0x4aa3f0)},
            {"bolt", ps.st / 100.0f, ps.exh ? HexColor(0xd06a4a) : HexColor(0x7ad06a)}
        };
        for (int i = 0; i < 4; ++i) {
            float ry = by + 6.0f + i * 20.0f;
            DrawRect(sh, tx.GetUIIcon(bars[i].ic), bx + 6.0f, ry, 16.0f, 16.0f, {1,1,1,1});
            DrawBox(sh, tx, bx + 26.0f, ry + 2.0f, 114.0f, 12.0f, CDark(), CSlot());
            float fw = 114.0f * Clamp01(bars[i].val);
            if (fw > 1.0f) DrawRect(sh, tx.rounded, bx + 26.0f, ry + 2.0f, fw, 12.0f, bars[i].col);
        }
        int armorDef = inv.TotalDefense();
        if (armorDef > 0) {
            DrawBox(sh, tx, bx + 154.0f, by + 2.0f, 66.0f, 26.0f, cardBg, HexColor(0x9fb8dc));
            DrawRect(sh, tx.GetUIIcon("shield"), bx + 159.0f, by + 6.0f, 18.0f, 18.0f, {1,1,1,1});
            DrawText(sh, tx, "+" + std::to_string(armorDef), bx + 181.0f, by + 8.0f, 12.0f, HexColor(0xdce8fa));
        }
        if (ps.diving || ps.o2 < 99.5f) {
            float o2y = by + 92.0f;
            DrawBox(sh, tx, bx, o2y, 148.0f, 22.0f, cardBg, HexColor(0x52d4f0));
            DrawRect(sh, tx.circle, bx + 7.0f, o2y + 4.0f, 14.0f, 14.0f, HexColor(0x5ae6ff));
            DrawBox(sh, tx, bx + 26.0f, o2y + 5.0f, 114.0f, 11.0f, CDark(), CSlot());
            float ow = 114.0f * Clamp01(ps.o2 / 100.0f);
            if (ow > 1.0f) DrawRect(sh, tx.rounded, bx + 26.0f, o2y + 5.0f, ow, 11.0f, ps.o2 < 25.0f ? CRed() : HexColor(0x4ae0ff));
        }

        // Clock & Weather chevron toggle (#clkT right beside bars!)
        float clkBtnX = bx + 154.0f, clkBtnY = by + 60.0f;
        auto* pS = editSettingsPtr;
        DrawBtn(sh, tx, clkBtnX, clkBtnY, 28.0f, 26.0f, S.clk ? "-" : "+", CPanel(), CGold(), 15.0f, [&, pS]() {
            if (pS) { pS->clk = !pS->clk; ev.onSaveSettings(); }
        });
        if (S.fps) {
            DrawText(sh, tx, std::to_string(fpsDisplay) + " FPS", clkBtnX + 34.0f, clkBtnY + 5.0f, 12.0f, CGold());
        }

        // Clock & Weather bar (#clk)
        if (S.clk) {
            float hr = std::fmod(gameT * 24.0f + 6.0f, 24.0f);
            int hh = int(hr), mm = std::min(59, int((hr - hh) * 60.0f));
            char cbuf[96];
            std::snprintf(cbuf, sizeof(cbuf), "Hari %d · %02d:%02d · %s · %.1f°C", day, hh, mm, wxWord.c_str(), ps.tp);
            float cw = 310.0f, cx = bx, cy = by + ((ps.diving || ps.o2 < 99.5f) ? 118.0f : 94.0f);
            DrawBox(sh, tx, cx, cy, cw, 26.0f, cardBg, CGold());
            Vec4 tcol = ps.tp < 35.2f ? HexColor(0x7ec8ff) : ps.tp > 38.2f ? HexColor(0xff9a6a) : CCream();
            DrawText(sh, tx, cbuf, cx + 10.0f, cy + 5.0f, 12.0f, tcol, 0);
        }

        // Feed toast
        if (feedTimer > 0.0f && !feedMsg.empty()) {
            DrawText(sh, tx, feedMsg, virtW * 0.5f, safeT + 46.0f, 14.5f, CGold(), 1);
        }

        // Top-right utility buttons (Bag, Craft, Pause) (#tr)
        float ux = virtW - safeR - 10.0f - 46.0f, uy = safeT + 8.0f;
        auto drawUtil = [&](float x, const char* ic, const Vec4& bg, std::function<void()> cb) {
            DrawBox(sh, tx, x, uy, 46.0f, 46.0f, bg, CGold());
            DrawRect(sh, tx.GetUIIcon(ic), x + 8.0f, uy + 8.0f, 30.0f, 30.0f, {1,1,1,1});
            hitboxes.push_back({x, uy, 46.0f, 46.0f, std::move(cb)});
        };
        drawUtil(ux, "gear", CWood(), [&]() { screen = Screen::Pause; });
        drawUtil(ux - 52.0f, "craft", CAmber(), [&]() {
            craft3x3 = ev.onNearCraftTable ? ev.onNearCraftTable() : false;
            recipeBook = true; selSlot = -1; scrollY = 0; screen = Screen::Bag;
        });
        drawUtil(ux - 104.0f, "bag", CPanel(), [&]() {
            craft3x3 = false; recipeBook = false; selSlot = -1; scrollY = 0; screen = Screen::Bag;
        });

        // Bottom Hotbar (#hb) — 9 Minecraft slots
        float hx, hy, hw, hh; HotbarRect(hx, hy, hw, hh);
        DrawBox(sh, tx, hx, hy, hw, hh, cardBg, CGold());
        for (int i = 0; i < Inventory::Hotbar; ++i) {
            float sx = hx + 7.0f + i * 45.0f, sy = hy + 4.0f;
            DrawBox(sh, tx, sx, sy, 41.0f, 41.0f, (i == inv.held) ? CGreen() : CSlot(), CWood());
            const Slot& sl = inv.slots[i];
            if (!sl.empty()) {
                DrawRect(sh, tx.GetIcon(sl.id), sx + 5.0f, sy + 5.0f, 31.0f, 31.0f, {1,1,1,1});
                if (sl.n > 1) DrawText(sh, tx, std::to_string(sl.n), sx + 39.0f, sy + 26.0f, 11.0f, CCream(), 2);
            }
            if (i == inv.held) DrawRect(sh, tx.circle, sx + 3.0f, sy + 3.0f, 7.0f, 7.0f, CGreen());
        }

        // Boat vs On-Foot HUD Controls
        if (ps.boatIdx >= 0) {
            Vec2 wc = WheelCenter();
            DrawBox(sh, tx, wc.x - 62, wc.y - 62, 124, 124, {CWood().x, CWood().y, CWood().z, 0.88f}, CGold(), true);
            DrawBox(sh, tx, wc.x - 46, wc.y - 46, 92, 92, HexColor(0xa66b35), CCream(), true);
            float a = boats.wheelAngle - kPi * 0.5f;
            DrawBox(sh, tx, wc.x + std::cos(a) * 30 - 9, wc.y + std::sin(a) * 30 - 9, 18, 18, CGold(), CDark(), true);
            DrawText(sh, tx, "KEMUDI", wc.x, wc.y - 6.0f, 11.0f, CCream(), 1);

            float tx0, ty0, tw0, th0; ThrRect(tx0, ty0, tw0, th0);
            DrawBox(sh, tx, tx0, ty0, tw0, th0, cardBg, CGold());
            float thrNorm = Clamp01((boats.throttle + 0.4f) / 1.4f);
            float ky = ty0 + th0 - 20.0f - thrNorm * (th0 - 40.0f);
            DrawBox(sh, tx, tx0 + 4.0f, ky - 14.0f, tw0 - 8.0f, 28.0f, CAmber(), CCream());
            DrawText(sh, tx, "GAS", tx0 + tw0 * 0.5f, ky - 6.0f, 11.0f, CDark(), 1);

            char binfo[64]; std::snprintf(binfo, sizeof(binfo), "%s · %d kt", boats.ThrottleText().c_str(), boats.Knots());
            DrawText(sh, tx, binfo, tx0 - 10.0f, ty0 + 4.0f, 13.0f, CGold(), 2);
            DrawBtn(sh, tx, tx0 - 106.0f, ty0 + 34.0f, 94.0f, 34.0f, "Jangkar", boats.anchored ? CGreen() : CPanel(), CCream(), 12.5f, ev.onToggleAnchor);
            DrawBtn(sh, tx, tx0 - 106.0f, ty0 + 76.0f, 94.0f, 34.0f, "Klakson", CAmber(), CDark(), 12.5f, ev.onHorn);
            DrawBtn(sh, tx, tx0 - 106.0f, ty0 + 118.0f, 94.0f, 34.0f, "Turun", CRed(), CCream(), 12.5f, ev.onDismount);
        } else {
            // Floating dynamic Analog (#joy) - centers wherever the player taps inside its area
            Vec2 jc = joyActive ? joyAnchor : JoyCenter(S);
            float jRad = 58.0f * Clamp(S.joy, 0.7f, 1.5f);
            DrawBox(sh, tx, jc.x - jRad, jc.y - jRad, jRad * 2, jRad * 2, {1, 1, 1, joyActive ? 0.26f : 0.14f}, CGold(), true);
            float kRad = jRad * 0.44f;
            DrawRect(sh, tx.circle, jc.x + joyX * jRad * 0.5f - kRad, jc.y + joyY * jRad * 0.5f - kRad, kRad * 2, kRad * 2, {CGold().x, CGold().y, CGold().z, 0.90f});

            // Action (#act), Jump (#jmp), Run (#runB), Sit (#sitB)
            Vec2 ac = ActCenter(S) + actBtnOff;
            DrawBox(sh, tx, ac.x - 44, ac.y - 44, 88, 88, CRed(), CGold(), true);
            std::string hid = inv.HeldId();
            GLuint actTex = hid.empty() ? tx.GetUIIcon("hand")
                          : (hid == "kapak") ? tx.GetUIIcon("axe_btn")
                          : (hid == "beliung") ? tx.GetUIIcon("pick_btn")
                          : (hid == "pedang" || hid == "pedangB") ? tx.GetUIIcon("sword_btn")
                          : tx.GetIcon(hid);
            DrawRect(sh, actTex, ac.x - 26, ac.y - 26, 52, 52, {1,1,1,1});

            Vec2 jpc = JmpCenter(S) + jmpBtnOff;
            DrawBox(sh, tx, jpc.x - 32, jpc.y - 32, 64, 64, HexColor(0x3d97d6), CGold(), true);
            DrawRect(sh, tx.GetUIIcon("up"), jpc.x - 18, jpc.y - 18, 36, 36, {1,1,1,1});

            float rx, ry; RunPos(S, rx, ry);
            DrawBox(sh, tx, rx, ry, 52, 52, ps.run ? CGreen() : CAmber(), CGold(), true);
            DrawRect(sh, tx.GetUIIcon("run"), rx + 10, ry + 10, 32, 32, {1,1,1,1});

            float sx, sy; SitPos(S, sx, sy);
            DrawBox(sh, tx, sx, sy, 52, 52, ps.sit ? CAmber() : (ps.mountIdx >= 0 ? CRed() : CGreen()), CGold(), true);
            DrawRect(sh, tx.GetUIIcon(ps.sit || ps.mountIdx >= 0 ? "stand" : "sit"), sx + 10, sy + 10, 32, 32, {1,1,1,1});

            if (ps.mountIdx < 0) {
                float snx, sny; SneakPos(S, snx, sny);
                bool activeS = ps.sw ? ps.diving : ps.sneak;
                Vec4 sCol = ps.sw ? (activeS ? HexColor(0x1fa3d6) : HexColor(0x285670))
                                  : (activeS ? HexColor(0x289098) : CPanel());
                DrawBox(sh, tx, snx, sny, 48, 48, sCol, CGold(), true);
                DrawRect(sh, tx.GetUIIcon(ps.sw ? "dive" : "sneak"), snx + 9, sny + 9, 30, 30, {1,1,1,1});
            }
        }

        // Fishing & Grill HUD
        if (fishing.state != FishingSystem::State::Idle && !fishing.infoText.empty()) {
            float iw = 310.0f, ix = (virtW - iw) * 0.5f, iy = safeT + 66.0f;
            DrawBox(sh, tx, ix, iy, iw, 28.0f, {0.04f,0.09f,0.15f,0.85f}, CGold());
            DrawText(sh, tx, fishing.infoText, virtW * 0.5f, iy + 6.0f, 12.5f, CCream(), 1);
        }
        if (fishing.fightActive) {
            float pw = 320.0f, px = (virtW - pw) * 0.5f, py = safeT + 100.0f;
            DrawBox(sh, tx, px, py, pw, 94.0f, {0.04f,0.09f,0.15f,0.88f}, CGold());
            DrawText(sh, tx, fishing.fishName, px + 10.0f, py + 7.0f, 13.0f, CGold());
            DrawBox(sh, tx, px + 10.0f, py + 30.0f, pw - 20.0f, 12.0f, HexColor(0x1f2b36), CSlot());
            float tn = Clamp01(fishing.tension);
            Vec4 tCol = tn > 0.78f ? CRed() : tn > 0.5f ? CAmber() : HexColor(0x4aa3f0);
            DrawRect(sh, tx.white, px + 10.0f, py + 30.0f, (pw - 20.0f) * tn, 12.0f, tCol);
            DrawRect(sh, tx.white, px + 10.0f + (pw - 20.0f) * 0.84f, py + 27.0f, 3.0f, 18.0f, {1,1,1,0.85f});
            DrawBox(sh, tx, px + 10.0f, py + 50.0f, pw - 20.0f, 9.0f, HexColor(0x1f2b36), CSlot());
            DrawRect(sh, tx.white, px + 10.0f, py + 50.0f, (pw - 20.0f) * Clamp01(fishing.fishStamina), 9.0f, HexColor(0xf2993a));
            DrawText(sh, tx, fishing.directionText, px + 10.0f, py + 68.0f, 12.0f, CCream());
            char db[24]; std::snprintf(db, sizeof(db), "%.1fm", fishing.distance);
            DrawText(sh, tx, db, px + pw - 10.0f, py + 68.0f, 12.0f, CCream(), 2);

            DrawBox(sh, tx, safeL + 22, virtH - safeB - 98, 74, 74, leftHeld ? HexColor(0x4aa3f0) : HexColor(0x2c6fb0), CGold(), true);
            DrawText(sh, tx, "◀", safeL + 59, virtH - safeB - 72, 20, CCream(), 1);
            DrawBox(sh, tx, safeL + 108, virtH - safeB - 98, 74, 74, rightHeld ? HexColor(0x4aa3f0) : HexColor(0x2c6fb0), CGold(), true);
            DrawText(sh, tx, "▶", safeL + 145, virtH - safeB - 72, 20, CCream(), 1);
            DrawBox(sh, tx, virtW - safeR - 116, virtH - safeB - 118, 92, 92, reelHeld ? HexColor(0x55c46e) : HexColor(0x2f9a4a), CGold(), true);
            DrawText(sh, tx, "GULUNG", virtW - safeR - 70, virtH - safeB - 80, 14, CCream(), 1);
        }
        if (fishing.grillActive) {
            float pw = 330.0f, px = (virtW - pw) * 0.5f, py = safeT + 96.0f;
            DrawBox(sh, tx, px, py, pw, 106.0f, {0.10f,0.05f,0.02f,0.92f}, CGold());
            DrawText(sh, tx, "Bakar " + fishing.grillName, virtW * 0.5f, py + 7.0f, 13.5f, CGold(), 1);
            auto drawGrillTrack = [&](const char* lbl, float ry, float prog) {
                DrawText(sh, tx, lbl, px + 10.0f, ry, 11.5f, CCream());
                float gx = px + 130.0f, gw = pw - 142.0f;
                DrawRect(sh, tx.grillGrad, gx, ry, gw, 14.0f, {1,1,1,1});
                float mx = gx + gw * Clamp01(prog / 1.15f);
                DrawRect(sh, tx.white, mx - 2.0f, ry - 3.0f, 4.0f, 20.0f, {1,1,1,1});
            };
            drawGrillTrack("Sisi Bawah (api)", py + 34.0f, fishing.grillA);
            drawGrillTrack("Sisi Atas", py + 58.0f, fishing.grillB);
            const char* stMsg = fishing.grillFlipHint ? "Sisi bawah matang, BALIK sekarang!" :
                                fishing.grillLiftHint ? "Matang sempurna! Tekan ANGKAT!" : "Panggang merata kedua sisi";
            DrawText(sh, tx, stMsg, virtW * 0.5f, py + 82.0f, 11.5f, CGold(), 1);

            DrawBtn(sh, tx, safeL + 22, virtH - safeB - 86, 104, 56, "BALIK", fishing.grillFlipHint ? CGold() : CAmber(), CDark(), 14, ev.onGrillFlip);
            DrawBtn(sh, tx, virtW - safeR - 126, virtH - safeB - 86, 106, 56, "ANGKAT", fishing.grillLiftHint ? CGreen() : CPanel(), CCream(), 14, ev.onGrillLift);
        }
    }

    void RenderMainMenu(const ShaderBank& sh, const TextureBank& tx, bool hasCont, const SettingsData& S) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.04f,0.02f,0.01f,0.42f});
        float w = 340, h = 402, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        DrawBox(sh, tx, x + 16, y + 12, w - 32, 62, CRed(), CGold());
        DrawText(sh, tx, "LOSTBOY", x + w * 0.5f, y + 17, 26, CGold(), 1);
        DrawText(sh, tx, S.gender == 1 ? "Girl · Bertahan Hidup & Berlayar" : "Boy · Bertahan Hidup & Berlayar", x + w * 0.5f, y + 49, 12, CCream(), 1);

        DrawBtn(sh, tx, x + 28, y + 86, 284, 40, "Lanjutkan Terakhir", hasCont ? CGreen() : CSlot(), hasCont ? CDark() : CCream(), 14.5f, [&]() {
            if (!hasCont) return;
            auto list = SaveSys::LoadIndex();
            if (!list.empty() && ev.onContinueWorld) ev.onContinueWorld(list[0].id);
        });
        DrawBtn(sh, tx, x + 28, y + 136, 284, 40, "Dunia Baru", CAmber(), CDark(), 14.5f, [&]() {
            nwGender = S.gender;
            if (nwPlayer == "Boy" || nwPlayer == "Girl") nwPlayer = (nwGender == 1) ? "Girl" : "Boy";
            screen = Screen::NewWorld;
        });
        DrawBtn(sh, tx, x + 28, y + 186, 284, 40, "Daftar Dunia", CPanel(), CCream(), 14.5f, [&]() { scrollY = 0; screen = Screen::WorldList; });
        DrawBtn(sh, tx, x + 28, y + 236, 284, 40, "Pengaturan", CPanel(), CCream(), 14.5f, [&]() { returnFromSub = Screen::MainMenu; scrollY = 0; screen = Screen::Settings; });
        DrawBtn(sh, tx, x + 28, y + 286, 284, 40, "Cara Main", CPanel(), CCream(), 14.5f, [&]() { returnFromSub = Screen::MainMenu; scrollY = 0; screen = Screen::Help; });
        DrawBtn(sh, tx, x + 28, y + 336, 284, 40, "Keluar", CRed(), CCream(), 14.5f, ev.onQuit);
    }

    void RenderHeader(const ShaderBank& sh, const TextureBank& tx, float x, float y, float w, const std::string& title, std::function<void()> onClose) {
        DrawBox(sh, tx, x + 10, y + 8, w - 20, 36, CRed(), CGold());
        DrawText(sh, tx, title, x + w * 0.5f, y + 16, 16, CGold(), 1);
        DrawBtn(sh, tx, x + w - 42, y + 11, 30, 30, "X", CDark(), CCream(), 14, std::move(onClose));
    }

    void RenderNewWorld(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.6f});
        float w = 470, h = 422, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        RenderHeader(sh, tx, x, y, w, "DUNIA BARU LOSTBOY", [&]() { screen = Screen::MainMenu; });

        DrawText(sh, tx, "Nama Dunia:", x + 20, y + 60, 14, CCream());
        DrawBtn(sh, tx, x + 195, y + 54, 250, 30, nwWorld, CSlot(), CGold(), 13.5f, [&]() { if (ev.onPromptText) ev.onPromptText(1, "Nama Dunia", nwWorld); });

        DrawText(sh, tx, "Nama Karakter:", x + 20, y + 98, 14, CCream());
        DrawBtn(sh, tx, x + 195, y + 92, 250, 30, nwPlayer, CSlot(), CGold(), 13.5f, [&]() { if (ev.onPromptText) ev.onPromptText(2, "Nama Karakter", nwPlayer); });

        DrawText(sh, tx, "Gender Karakter:", x + 20, y + 136, 14, CCream());
        DrawBtn(sh, tx, x + 195, y + 130, 121, 30, "Laki-laki (Boy)", nwGender == 0 ? CGreen() : CPanel(), nwGender == 0 ? CDark() : CCream(), 12.0f, [&]() {
            nwGender = 0;
            if (nwPlayer == "Girl") nwPlayer = "Boy";
        });
        DrawBtn(sh, tx, x + 324, y + 130, 121, 30, "Perempuan (Girl)", nwGender == 1 ? CGreen() : CPanel(), nwGender == 1 ? CDark() : CCream(), 12.0f, [&]() {
            nwGender = 1;
            if (nwPlayer == "Boy") nwPlayer = "Girl";
        });

        DrawText(sh, tx, "Kesulitan:", x + 20, y + 174, 14, CCream());
        const char* diffs[3] = {"Mudah", "Normal", "Sulit"};
        for (int i = 0; i < 3; ++i) {
            DrawBtn(sh, tx, x + 195 + i * 84, y + 168, 78, 30, diffs[i], nwDiff == i ? CGreen() : CPanel(), nwDiff == i ? CDark() : CCream(), 12.5f, [&, i]() { nwDiff = i; });
        }

        DrawText(sh, tx, "Siang/Malam:", x + 20, y + 212, 14, CCream());
        DrawBtn(sh, tx, x + 325, y + 206, 120, 30, nwDC ? "Aktif" : "Mati", nwDC ? CGreen() : CPanel(), nwDC ? CDark() : CCream(), 13.5f, [&]() { nwDC = !nwDC; });

        DrawText(sh, tx, "Perubahan Cuaca:", x + 20, y + 250, 14, CCream());
        DrawBtn(sh, tx, x + 325, y + 244, 120, 30, nwWC ? "Aktif" : "Mati", nwWC ? CGreen() : CPanel(), nwWC ? CDark() : CCream(), 13.5f, [&]() { nwWC = !nwWC; });

        DrawText(sh, tx, "Seed (opsional):", x + 20, y + 288, 14, CCream());
        DrawBtn(sh, tx, x + 195, y + 282, 250, 30, nwSeed.empty() ? "(Acak)" : nwSeed, CSlot(), CCream(), 13.5f, [&]() { if (ev.onPromptText) ev.onPromptText(3, "Seed Dunia", nwSeed); });

        DrawBtn(sh, tx, x + 115, y + 356, 240, 44, "Mulai Main", CGreen(), CDark(), 16, [&]() {
            screen = Screen::Playing;
            if (ev.onStartNew) ev.onStartNew(nwWorld, nwPlayer, nwDiff, nwDC, nwWC, nwSeed, nwGender);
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
        float w = 540, h = std::min(410.0f, virtH - 20.0f), x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        RenderHeader(sh, tx, x, y, w, "DAFTAR DUNIA", [&]() { screen = Screen::MainMenu; });

        auto list = SaveSys::LoadIndex();
        float bodyY = y + 52, bodyH = h - 110;
        BeginScroll(x + 12, bodyY, w - 24, bodyH);
        const char* diffs[3] = {"Mudah", "Normal", "Sulit"};
        float ry = bodyY + 4 - scrollY;
        if (list.empty()) {
            DrawText(sh, tx, "Belum ada dunia tersimpan.", x + w * 0.5f, ry + 30, 15, CCream(), 1);
            maxScroll = 0;
        } else {
            for (const auto& it : list) {
                if (ry + 62 > bodyY && ry < bodyY + bodyH) {
                    DrawBox(sh, tx, x + 16, ry, w - 32, 58, CSlot(), CPanel());
                    DrawText(sh, tx, it.name, x + 28, ry + 7, 14.5f, CGold());
                    char sub[64];
                    std::snprintf(sub, sizeof(sub), "Hari %d · %s · %s", it.day, diffs[Clamp(float(it.diff), 0, 2) > 1.5f ? 2 : Clamp(float(it.diff), 0, 2) > 0.5f ? 1 : 0], it.playerName.c_str());
                    DrawText(sh, tx, sub, x + 28, ry + 32, 12.5f, CCream());
                    std::string id = it.id, nm = it.name;
                    DrawBtn(sh, tx, x + w - 172, ry + 11, 70, 34, "Main", CGreen(), CDark(), 13.5f, [&, id]() {
                        screen = Screen::Playing; if (ev.onContinueWorld) ev.onContinueWorld(id);
                    });
                    DrawBtn(sh, tx, x + w - 94, ry + 11, 70, 34, "Hapus", CRed(), CCream(), 13.5f, [&, id, nm]() {
                        AskConfirm("Hapus dunia \"" + nm + "\"?", [&, id]() { if (ev.onDeleteWorld) ev.onDeleteWorld(id); });
                    });
                }
                ry += 64.0f;
            }
            maxScroll = std::max(0.0f, float(list.size()) * 64.0f - bodyH + 10.0f);
        }
        EndScroll();
        DrawBtn(sh, tx, x + (w - 220) * 0.5f, y + h - 48, 220, 38, "+ Buat Dunia Baru", CGreen(), CDark(), 14.5f, [&]() { screen = Screen::NewWorld; });
    }

    void RenderSettings(const ShaderBank& sh, const TextureBank& tx, const SettingsData& S) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.6f});
        float w = 550, h = std::min(412.0f, virtH - 20.0f), x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        RenderHeader(sh, tx, x, y, w, "PENGATURAN LOSTBOY", [&]() { screen = returnFromSub; });

        sliders.clear();
        float bodyY = y + 52, bodyH = h - 108;
        BeginScroll(x + 12, bodyY, w - 24, bodyH);
        float ry = bodyY + 4 - scrollY;

        auto sec = [&](const char* t) {
            if (ry + 28 > bodyY && ry < bodyY + bodyH) DrawText(sh, tx, t, x + w * 0.5f, ry + 4, 13.5f, CGold(), 1);
            ry += 28.0f;
        };
        auto tog = [&](const char* lbl, bool v, std::function<void()> flip) {
            if (ry + 36 > bodyY && ry < bodyY + bodyH) {
                DrawBox(sh, tx, x + 16, ry, w - 32, 34, CSlot(), CPanel());
                DrawText(sh, tx, lbl, x + 28, ry + 8, 13.5f, CCream());
                DrawBtn(sh, tx, x + w - 110, ry + 4, 84, 26, v ? "Aktif" : "Mati", v ? CGreen() : CPanel(), v ? CDark() : CCream(), 12.5f, std::move(flip));
            }
            ry += 38.0f;
        };
        auto sld = [&](int sid, const char* lbl, float v, float mn, float mx) {
            if (ry + 36 > bodyY && ry < bodyY + bodyH) {
                DrawBox(sh, tx, x + 16, ry, w - 32, 34, CSlot(), CPanel());
                DrawText(sh, tx, lbl, x + 28, ry + 8, 13.5f, CCream());
                float sx = x + w - 206, sw = 172, sy = ry + 12;
                DrawRect(sh, tx.white, sx, sy, sw, 10, CDark());
                float u = Clamp01((v - mn) / (mx - mn));
                DrawRect(sh, tx.white, sx, sy, sw * u, 10, CAmber());
                DrawRect(sh, tx.circle, sx + sw * u - 10, sy - 5, 20, 20, CGold());
                sliders.push_back({sid, sx - 10, ry, sw + 20, 34, mn, mx});
            }
            ry += 38.0f;
        };
        auto chc = [&](const char* lbl, const char* valTxt, std::function<void()> next) {
            if (ry + 36 > bodyY && ry < bodyY + bodyH) {
                DrawBox(sh, tx, x + 16, ry, w - 32, 34, CSlot(), CPanel());
                DrawText(sh, tx, lbl, x + 28, ry + 8, 13.5f, CCream());
                DrawBtn(sh, tx, x + w - 166, ry + 4, 140, 26, valTxt, CAmber(), CDark(), 12.5f, std::move(next));
            }
            ry += 38.0f;
        };

        auto* pS = editSettingsPtr;
        sec("— KARAKTER —");
        chc("Gender Karakter", S.gender == 1 ? "Perempuan (Girl)" : "Laki-laki (Boy)", [&, pS]() {
            pS->gender = (pS->gender == 1) ? 0 : 1;
            ev.onSaveSettings();
        });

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

        maxScroll = std::max(0.0f, (ry + scrollY - bodyY) - bodyH + 12.0f);
        EndScroll();
        DrawBtn(sh, tx, x + (w - 220) * 0.5f, y + h - 46, 220, 36, "Hapus Semua Dunia", CRed(), CCream(), 13.5f, [&]() {
            AskConfirm("Hapus SEMUA dunia tersimpan? Pengaturan aman.", ev.onDeleteAllWorlds);
        });
    }

    void RenderHelp(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.6f});
        float w = 560, h = std::min(410.0f, virtH - 20.0f), x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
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
        float bodyY = y + 52, bodyH = h - 66;
        BeginScroll(x + 12, bodyY, w - 24, bodyH);
        float ry = bodyY + 6 - scrollY;
        for (const auto& l : lines) {
            if (ry + 24 > bodyY && ry < bodyY + bodyH) {
                bool isHdr = !l.empty() && l[0] == '\xe2';
                DrawText(sh, tx, l, x + 24, ry, isHdr ? 14.5f : 13.0f, isHdr ? CGold() : CCream());
            }
            ry += 23.0f;
        }
        maxScroll = std::max(0.0f, float(lines.size()) * 23.0f - bodyH + 14.0f);
        EndScroll();
    }

    void RenderPause(const ShaderBank& sh, const TextureBank& tx, const std::string& wName) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.6f});
        float w = 340, h = 382, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        RenderHeader(sh, tx, x, y, w, "JEDA · LOSTBOY", [&]() { screen = Screen::Playing; });
        DrawBtn(sh, tx, x + 25, y + 56, 290, 42, "Lanjutkan", CGreen(), CDark(), 15, [&]() { screen = Screen::Playing; });
        DrawBtn(sh, tx, x + 25, y + 108, 290, 42, "Simpan Game", CAmber(), CDark(), 15, [&]() { if (ev.onSave) ev.onSave(); ShowFeed("Game tersimpan"); });
        DrawBtn(sh, tx, x + 25, y + 160, 290, 42, "Pengaturan", CPanel(), CCream(), 15, [&]() { returnFromSub = Screen::Pause; scrollY = 0; screen = Screen::Settings; });
        DrawBtn(sh, tx, x + 25, y + 212, 290, 42, "Cara Main", CPanel(), CCream(), 15, [&]() { returnFromSub = Screen::Pause; scrollY = 0; screen = Screen::Help; });
        DrawBtn(sh, tx, x + 25, y + 264, 290, 42, "Kembali ke Menu", CPanel(), CCream(), 15, [&]() { if (ev.onSave) ev.onSave(); screen = Screen::MainMenu; });
        DrawBtn(sh, tx, x + 25, y + 316, 290, 42, "Hapus Dunia Ini", CRed(), CCream(), 15, [&, wName]() {
            AskConfirm("Hapus dunia \"" + wName + "\" selamanya?", [&]() { if (ev.onDeleteWorld) ev.onDeleteWorld("__CURRENT__"); screen = Screen::MainMenu; });
        });
    }

    void RenderBagModal(const ShaderBank& sh, const TextureBank& tx, const Inventory& inv, const PlayerState& ps) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.62f});
        float w = 456.0f, h = std::min(416.0f, virtH - 12.0f);
        float bw = 224.0f;
        float bx0 = (virtW - (w + bw + 10.0f)) * 0.5f;
        float x = recipeBook ? std::max(safeL + 8.0f + bw + 10.0f, bx0 + bw + 10.0f) : (virtW - w) * 0.5f;
        float y = (virtH - h) * 0.5f;
        Inventory* pI = editInvPtr;
        auto closeBag = [&]() {
            screen = Screen::Playing;
            if (ev.onCloseBag) ev.onCloseBag();
        };

        // Optional Left Drawer: Minecraft Recipe Book
        if (recipeBook) {
            float rx0 = x - bw - 10.0f;
            DrawBox(sh, tx, rx0, y, bw, h, CWood(), CGold());
            DrawText(sh, tx, "BUKU RESEP", rx0 + 12.0f, y + 12.0f, 14.0f, CGold());
            DrawText(sh, tx, craft3x3 ? "Mode 3x3" : "Ketuk isi grid", rx0 + bw - 10.0f, y + 13.0f, 11.0f, CGreen(), 2);
            float bodyY = y + 38.0f, bodyH = h - 46.0f;
            BeginScroll(rx0 + 6.0f, bodyY, bw - 12.0f, bodyH);
            float ry = bodyY + 2.0f - scrollY;
            const auto& recs = GameData::Get().recipes;
            for (const auto& rec : recs) {
                bool fits2 = (rec.gw <= 2 && rec.gh <= 2);
                bool can = inv.CanCraft(rec);
                bool usable = can && (craft3x3 || fits2);
                if (ry + 50.0f > bodyY && ry < bodyY + bodyH) {
                    const ItemDef* res = GameData::Get().FindItem(rec.id);
                    Vec4 rowBg = usable ? HexColor(0x274224) : (can ? HexColor(0x3f2c15) : CSlot());
                    DrawBox(sh, tx, rx0 + 10.0f, ry, bw - 20.0f, 46.0f, rowBg, usable ? CGreen() : CPanel());
                    DrawRect(sh, tx.GetIcon(rec.id), rx0 + 14.0f, ry + 7.0f, 30.0f, 30.0f, {1,1,1,1});
                    std::string title = (res ? res->name : rec.id) + (rec.count > 1 ? " x" + std::to_string(rec.count) : "");
                    DrawText(sh, tx, title, rx0 + 49.0f, ry + 5.0f, 11.8f, CGold());
                    // Tiny mini ingredient list + 2x2/3x3 tag
                    std::string need = fits2 ? "[2x2] " : "[3x3] ";
                    for (size_t k = 0; k < rec.cost.size(); ++k) {
                        const ItemDef* kd = GameData::Get().FindItem(rec.cost[k].first);
                        if (k > 0) need += ", ";
                        need += (kd ? kd->name.substr(0, 6) : rec.cost[k].first) + std::to_string(rec.cost[k].second);
                    }
                    DrawText(sh, tx, need, rx0 + 49.0f, ry + 23.0f, 10.0f, usable ? CGreen() : (fits2 || craft3x3 ? HexColor(0xff9284) : CAmber()));
                    Recipe copy = rec;
                    hitboxes.push_back({rx0 + 10.0f, ry, bw - 20.0f, 46.0f, [&, pI, copy]() {
                        std::string m;
                        if (pI->AutoFillCraft(copy, craft3x3, &m)) {
                            if (audioPtr) audioPtr->Play("pick");
                            ShowFeed("Pola dimuat ke grid");
                        } else if (!m.empty()) ShowFeed(m);
                    }});
                }
                ry += 50.0f;
            }
            maxScroll = std::max(0.0f, float(recs.size()) * 50.0f - bodyH + 8.0f);
            EndScroll();
        } else {
            maxScroll = 0.0f;
        }

        // Main Minecraft Survival Inventory / Workbench Panel
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        DrawText(sh, tx, craft3x3 ? "MEJA KERJA (3x3)" : "TAS KARAKTER", x + 12.0f, y + 11.0f, 14.5f, CGold());
        // Toggle Recipe Book icon button
        DrawBox(sh, tx, x + 178.0f, y + 7.0f, 34.0f, 26.0f, recipeBook ? CGreen() : CPanel(), CGold());
        DrawRect(sh, tx.GetUIIcon("book"), x + 185.0f, y + 10.0f, 20.0f, 20.0f, {1,1,1,1});
        hitboxes.push_back({x + 178.0f, y + 7.0f, 34.0f, 26.0f, [&]() { recipeBook = !recipeBook; scrollY = 0; }});
        // Split / place-one mode toggles (Minecraft mobile touch UX)
        const char* spLbls[3] = {"Semua", "÷2", "x1"};
        for (int m = 0; m < 3; ++m) {
            float sx = x + 220.0f + m * 58.0f;
            DrawBtn(sh, tx, sx, y + 7.0f, 54.0f, 26.0f, spLbls[m], mcSplitMode == m ? CAmber() : CPanel(), mcSplitMode == m ? CDark() : CCream(), 11.5f, [&, m]() {
                mcSplitMode = m;
            });
        }
        DrawBtn(sh, tx, x + w - 38.0f, y + 7.0f, 28.0f, 26.0f, "X", CRed(), CCream(), 13.5f, closeBag);

        // Helper for drawing a stackable Minecraft slot
        auto drawMcSlot = [&](float sx, float sy, float sz, const Slot& sl, const Vec4& bg, const Vec4& bd, const char* emptyIcon, std::function<void()> onTap) {
            DrawBox(sh, tx, sx, sy, sz, sz, bg, bd);
            if (!sl.empty()) {
                DrawRect(sh, tx.GetIcon(sl.id), sx + 4.0f, sy + 4.0f, sz - 8.0f, sz - 8.0f, {1,1,1,1});
                if (sl.n > 1) DrawText(sh, tx, std::to_string(sl.n), sx + sz - 3.0f, sy + sz - 15.0f, 11.0f, CCream(), 2);
            } else if (emptyIcon) {
                DrawRect(sh, tx.GetIcon(emptyIcon), sx + 6.0f, sy + 6.0f, sz - 12.0f, sz - 12.0f, {1,1,1,0.45f});
            }
            hitboxes.push_back({sx, sy, sz, sz, std::move(onTap)});
        };

        float topY = y + 40.0f;
        if (!craft3x3) {
            // Left: 4 Minecraft Armor Slots (Helmet, Chestplate, Leggings, Boots)
            const char* armKinds[4] = {"helm", "baju", "celana", "sepatu"};
            const char* armGhost[4] = {"slot_helm", "slot_baju", "slot_celana", "slot_sepatu"};
            for (int a = 0; a < 4; ++a) {
                std::string k = armKinds[a];
                drawMcSlot(x + 12.0f, topY + a * 35.0f, 32.0f, inv.armor[a], CSlot(), inv.armor[a].empty() ? CPanel() : CGold(), armGhost[a], [&, pI, a, k]() {
                    pI->ClickSlot(pI->armor[a], mcSplitMode, k);
                });
            }
            // Center-Left: Player Paper Doll Stats Box
            DrawBox(sh, tx, x + 50.0f, topY, 108.0f, 137.0f, HexColor(0x20150d), CPanel());
            DrawText(sh, tx, ps.gender == 1 ? "GIRL" : "BOY", x + 104.0f, topY + 6.0f, 13.5f, CGold(), 1);
            DrawRect(sh, tx.GetUIIcon("heart"), x + 58.0f, topY + 30.0f, 15.0f, 15.0f, {1,1,1,1});
            DrawText(sh, tx, std::to_string(int(std::ceil(ps.hp))) + "/100", x + 78.0f, topY + 31.0f, 11.5f, CCream());
            DrawRect(sh, tx.GetUIIcon("shield"), x + 58.0f, topY + 52.0f, 15.0f, 15.0f, {1,1,1,1});
            DrawText(sh, tx, "Def +" + std::to_string(inv.TotalDefense()), x + 78.0f, topY + 53.0f, 11.5f, HexColor(0xbad4ff));
            DrawRect(sh, tx.GetUIIcon("bag"), x + 58.0f, topY + 74.0f, 15.0f, 15.0f, {1,1,1,1});
            char wb[32]; std::snprintf(wb, sizeof(wb), "%.0f/%.0fkg", inv.BagWeight(), GameData::BagCapacity);
            DrawText(sh, tx, wb, x + 78.0f, topY + 75.0f, 11.0f, CCream());
            DrawText(sh, tx, "Ketuk Buku Resep", x + 104.0f, topY + 101.0f, 10.0f, CAmber(), 1);
            DrawText(sh, tx, "u/ buat Meja 3x3!", x + 104.0f, topY + 115.0f, 10.0f, CGreen(), 1);

            // Personal 2x2 Minecraft Crafting Grid + Output Slot
            DrawText(sh, tx, "Buat 2x2", x + 168.0f, topY + 2.0f, 11.5f, CGold());
            for (int r = 0; r < 2; ++r) for (int c = 0; c < 2; ++c) {
                int gi = r * 3 + c;
                drawMcSlot(x + 168.0f + c * 39.0f, topY + 20.0f + r * 39.0f, 36.0f, inv.craftGrid[gi], CSlot(), CPanel(), nullptr, [&, pI, gi]() {
                    pI->ClickSlot(pI->craftGrid[gi], mcSplitMode);
                });
            }
            DrawText(sh, tx, "▶", x + 250.0f, topY + 49.0f, 16.0f, CGold());
            const Recipe* m2 = inv.MatchCraft(false);
            Slot out2 = m2 ? Slot{m2->id, m2->count} : Slot{};
            drawMcSlot(x + 266.0f, topY + 38.0f, 38.0f, out2, m2 ? HexColor(0x284d22) : CSlot(), m2 ? CGold() : CPanel(), nullptr, [&, pI]() {
                std::string f; if (pI->TakeCraftOutput(false, false, &f)) { if (audioPtr) audioPtr->Play("craft"); if (!f.empty()) ShowFeed(f); }
                else if (!f.empty()) ShowFeed(f);
            });
            if (m2) {
                DrawBtn(sh, tx, x + 262.0f, topY + 82.0f, 46.0f, 22.0f, "All", CAmber(), CDark(), 11.0f, [&, pI]() {
                    std::string f; if (pI->TakeCraftOutput(false, true, &f)) { if (audioPtr) audioPtr->Play("craft"); if (!f.empty()) ShowFeed(f); }
                    else if (!f.empty()) ShowFeed(f);
                });
            }
        } else {
            // 3x3 Meja Kerja Workbench Grid + Big Output Slot
            for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) {
                int gi = r * 3 + c;
                drawMcSlot(x + 18.0f + c * 40.0f, topY + 4.0f + r * 40.0f, 37.0f, inv.craftGrid[gi], CSlot(), CPanel(), nullptr, [&, pI, gi]() {
                    pI->ClickSlot(pI->craftGrid[gi], mcSplitMode);
                });
            }
            DrawText(sh, tx, "▶", x + 144.0f, topY + 52.0f, 18.0f, CGold());
            const Recipe* m3 = inv.MatchCraft(true);
            Slot out3 = m3 ? Slot{m3->id, m3->count} : Slot{};
            drawMcSlot(x + 166.0f, topY + 40.0f, 44.0f, out3, m3 ? HexColor(0x284d22) : CSlot(), m3 ? CGold() : CPanel(), nullptr, [&, pI]() {
                std::string f; if (pI->TakeCraftOutput(true, false, &f)) { if (audioPtr) audioPtr->Play("craft"); if (!f.empty()) ShowFeed(f); }
                else if (!f.empty()) ShowFeed(f);
            });
            if (m3) {
                DrawBtn(sh, tx, x + 162.0f, topY + 90.0f, 52.0f, 24.0f, "Semua", CAmber(), CDark(), 11.0f, [&, pI]() {
                    std::string f; if (pI->TakeCraftOutput(true, true, &f)) { if (audioPtr) audioPtr->Play("craft"); if (!f.empty()) ShowFeed(f); }
                    else if (!f.empty()) ShowFeed(f);
                });
            }
        }

        // Right-Top Info & Quick Actions Box (Shared for 2x2 & 3x3)
        float ix0 = craft3x3 ? (x + 226.0f) : (x + 314.0f);
        float iw0 = (x + w - 10.0f) - ix0;
        DrawBox(sh, tx, ix0, topY, iw0, 137.0f, CSlot(), CPanel());
        const Slot* inspect = !inv.cursor.empty() ? &inv.cursor : (selSlot >= 0 && selSlot < Inventory::Size && !inv.slots[selSlot].empty()) ? &inv.slots[selSlot] : nullptr;
        if (inspect) {
            const ItemDef* it = GameData::Get().FindItem(inspect->id);
            std::string nm = it ? it->name : inspect->id;
            DrawText(sh, tx, nm, ix0 + 8.0f, topY + 6.0f, 12.0f, CGold());
            std::string desc = (!inv.cursor.empty() ? "[Di Tangan] " : "") + std::string("x") + std::to_string(inspect->n);
            if (it && it->kind == ItemKind::Armor) desc += " · Def +" + std::to_string(it->power);
            else if (it && it->kind == ItemKind::Tool) desc += " · Atk " + std::to_string(it->power);
            DrawText(sh, tx, desc, ix0 + 8.0f, topY + 25.0f, 10.5f, CCream());

            float bwBtn = (iw0 - 20.0f) * 0.5f;
            if (selSlot >= 0 && selSlot < Inventory::Size && !inv.slots[selSlot].empty()) {
                DrawBtn(sh, tx, ix0 + 7.0f, topY + 46.0f, bwBtn, 26.0f, "Cepat", CAmber(), CDark(), 11.0f, [&, pI]() {
                    pI->QuickEquipOrMove(selSlot); selSlot = -1;
                });
                DrawBtn(sh, tx, ix0 + 13.0f + bwBtn, topY + 46.0f, bwBtn, 26.0f, selSlot == inv.held ? "Lepas" : "Pegang", CGreen(), CDark(), 11.0f, [&, pI, closeBag]() {
                    pI->held = (selSlot == pI->held) ? -1 : selSlot; closeBag();
                });
            }
            if (it && it->kind == ItemKind::Food) {
                std::string eid = inspect->id;
                DrawBtn(sh, tx, ix0 + 7.0f, topY + 76.0f, bwBtn, 26.0f, eid == "gelasA" ? "Minum" : "Makan", CGreen(), CDark(), 11.0f, [&, eid, nm, pI, closeBag]() {
                    pI->ReturnCraftGrid(); closeBag();
                    if (eid == "gelasA") { if (ev.onEat) ev.onEat(eid); }
                    else AskConfirm("Makan " + nm + "?", [&, eid]() { if (ev.onEat) ev.onEat(eid); });
                });
            }
            std::string did = inspect->id;
            DrawBtn(sh, tx, ix0 + (it && it->kind == ItemKind::Food ? (13.0f + bwBtn) : 7.0f), topY + 76.0f, bwBtn, 26.0f, "Buang 1", CRed(), CCream(), 11.0f, [&, did, pI]() {
                if (!pI->cursor.empty()) {
                    pI->cursor.n -= 1;
                    if (pI->cursor.n <= 0) pI->cursor = Slot{};
                    pI->dirty = true;
                }
                if (ev.onDropOne) ev.onDropOne(did);
            });
            DrawText(sh, tx, "Ketuk Resep/Grid", ix0 + 8.0f, topY + 111.0f, 10.0f, HexColor(0xc5b89e));
        } else {
            DrawText(sh, tx, "Ketuk barang u/ angkat", ix0 + 8.0f, topY + 24.0f, 10.8f, CCream());
            DrawText(sh, tx, "Taruh di grid 2x2/3x3", ix0 + 8.0f, topY + 42.0f, 10.8f, CCream());
            DrawText(sh, tx, "Atau pakai ÷2 / x1", ix0 + 8.0f, topY + 60.0f, 10.8f, CAmber());
            if (!inv.armor[0].empty() || !inv.armor[1].empty() || !inv.armor[2].empty() || !inv.armor[3].empty()) {
                DrawText(sh, tx, "Armor aktif: +" + std::to_string(inv.TotalDefense()), ix0 + 8.0f, topY + 86.0f, 11.0f, HexColor(0x9fc8ff));
            }
        }

        // Main Backpack 3x9 (slots 9..35)
        float bagY = topY + 144.0f;
        DrawText(sh, tx, "TAS (27 SLOT)", x + 14.0f, bagY, 11.0f, CGold());
        for (int i = 9; i < 36; ++i) {
            int row = (i - 9) / 9, col = (i - 9) % 9;
            float sx = x + 14.0f + col * 48.0f, sy = bagY + 16.0f + row * 45.0f;
            Vec4 bd = (i == selSlot) ? CGold() : CPanel();
            drawMcSlot(sx, sy, 42.0f, inv.slots[i], CSlot(), bd, nullptr, [&, pI, i]() {
                selSlot = i; pI->ClickSlot(pI->slots[i], mcSplitMode);
            });
        }

        // Bottom Hotbar (slots 0..8)
        float hbY = bagY + 154.0f;
        DrawText(sh, tx, "HOTBAR", x + 14.0f, hbY, 11.0f, CGold());
        for (int i = 0; i < 9; ++i) {
            float sx = x + 14.0f + i * 48.0f, sy = hbY + 15.0f;
            Vec4 bg = (i == inv.held) ? HexColor(0x2f5a27) : CSlot();
            Vec4 bd = (i == selSlot) ? CGold() : (i == inv.held) ? CGreen() : CPanel();
            drawMcSlot(sx, sy, 42.0f, inv.slots[i], bg, bd, nullptr, [&, pI, i]() {
                selSlot = i; pI->ClickSlot(pI->slots[i], mcSplitMode);
            });
        }

        // Floating Minecraft Item Stack on Touch Cursor
        if (!inv.cursor.empty()) {
            float fx = Clamp(lastPtrPos.x - 19.0f, x, x + w - 40.0f);
            float fy = Clamp(lastPtrPos.y - 44.0f, y, y + h - 40.0f);
            DrawBox(sh, tx, fx, fy, 38.0f, 38.0f, {0.15f, 0.09f, 0.04f, 0.92f}, CGold());
            DrawRect(sh, tx.GetIcon(inv.cursor.id), fx + 4.0f, fy + 4.0f, 30.0f, 30.0f, {1,1,1,1});
            if (inv.cursor.n > 1) DrawText(sh, tx, std::to_string(inv.cursor.n), fx + 35.0f, fy + 24.0f, 11.5f, CGold(), 2);
        }
    }

    void RenderDeath(const ShaderBank& sh, const TextureBank& tx, int gender = 0) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.22f,0,0,0.72f});
        float w = 360, h = 210, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CRed());
        DrawText(sh, tx, gender == 1 ? "GIRL KEHABISAN NYAWA!" : "BOY KEHABISAN NYAWA!", virtW * 0.5f, y + 32, 19, CRed(), 1);
        DrawText(sh, tx, "Kamu pingsan di alam liar.", virtW * 0.5f, y + 76, 14, CCream(), 1);
        DrawBtn(sh, tx, x + 70, y + 136, 220, 44, "Bangun Kembali", CGreen(), CDark(), 16, [&]() {
            screen = Screen::Playing; if (ev.onRespawn) ev.onRespawn();
        });
    }

    void RenderConfirm(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0,0,0,0.65f});
        float w = 390, h = 180, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        DrawText(sh, tx, cfmMsg, virtW * 0.5f, y + 46, 14.5f, CCream(), 1);
        DrawBtn(sh, tx, x + 46, y + 114, 128, 42, "Tidak", CPanel(), CCream(), 15, [&]() {
            cfmOpen = false; auto cb = cfmNo; cfmYes = nullptr; cfmNo = nullptr; if (cb) cb();
        });
        DrawBtn(sh, tx, x + 216, y + 114, 128, 42, "Ya", CGreen(), CDark(), 15, [&]() {
            cfmOpen = false; auto cb = cfmYes; cfmYes = nullptr; cfmNo = nullptr; if (cb) cb();
        });
    }

    // ---- Hit Tests ---------------------------------------------------
    void HandleModalDown(int pid, float x, float y, const SettingsData& S) {
        lastPtrPos = {x, y};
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
        if (fishing.fightActive) {
            if (std::hypot(x - (safeL + 59), y - (virtH - safeB - 61)) < 42) { leftHeld = true; ptrs[pid] = {R_FISH_L, x,y,x,y}; return true; }
            if (std::hypot(x - (safeL + 145), y - (virtH - safeB - 61)) < 42) { rightHeld = true; ptrs[pid] = {R_FISH_R, x,y,x,y}; return true; }
            if (std::hypot(x - (virtW - safeR - 70), y - (virtH - safeB - 72)) < 50) { reelHeld = true; ptrs[pid] = {R_FISH_G, x,y,x,y}; return true; }
        }
        for (int i = int(hitboxes.size()) - 1; i >= 0; --i) {
            const auto& h = hitboxes[i];
            if (x >= h.x && x <= h.x + h.w && y >= h.y && y <= h.y + h.h) {
                if (audioPtr) audioPtr->Play("ui");
                auto fn = h.onClick;
                if (fn) fn();
                return true;
            }
        }
        float hx, hy, hw, hh; HotbarRect(hx, hy, hw, hh);
        if (x >= hx && x <= hx + hw && y >= hy && y <= hy + hh) {
            int idx = int((x - hx - 7.0f) / 45.0f);
            if (idx >= 0 && idx < Inventory::Hotbar && editInvPtr) {
                if (audioPtr) audioPtr->Play("ui");
                if (!editInvPtr->slots[idx].empty()) editInvPtr->held = (editInvPtr->held == idx) ? -1 : idx;
            }
            return true;
        }
        if (onBoat) {
            Vec2 wc = WheelCenter();
            if (std::hypot(x - wc.x, y - wc.y) < 68.0f) {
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
        Vec2 ac = ActCenter(S);
        if (std::hypot(x - ac.x, y - ac.y) < 48.0f) {
            actHeld = true; ptrs[pid] = {R_ACT, x, y, x, y};
            if (ev.onActionDown) ev.onActionDown();
            return true;
        }
        Vec2 jpc = JmpCenter(S);
        if (std::hypot(x - jpc.x, y - jpc.y) < 36.0f) {
            jmpHeld = true;
            ptrs[pid] = {R_JMP, x, y, x, y};
            if (ev.onJump) ev.onJump();
            return true;
        }
        float rx, ry; RunPos(S, rx, ry);
        if (std::hypot(x - (rx + 26.0f), y - (ry + 26.0f)) < 29.0f) {
            if (audioPtr) audioPtr->Play("ui");
            if (ev.onToggleRun) ev.onToggleRun();
            return true;
        }
        float sx, sy; SitPos(S, sx, sy);
        if (std::hypot(x - (sx + 26.0f), y - (sy + 26.0f)) < 29.0f) {
            if (audioPtr) audioPtr->Play("ui");
            if (ev.onToggleSit) ev.onToggleSit();
            return true;
        }
        float snx, sny; SneakPos(S, snx, sny);
        if (std::hypot(x - (snx + 24.0f), y - (sny + 24.0f)) < 27.0f) {
            if (audioPtr) audioPtr->Play("ui");
            if (ev.onToggleSneak) ev.onToggleSneak();
            return true;
        }
        float jx0, jy0, jx1, jy1;
        JoyTouchRect(S, jx0, jy0, jx1, jy1);
        if (x >= jx0 && x <= jx1 && y >= jy0 && y <= jy1) {
            float rad = 58.0f * Clamp(S.joy, 0.7f, 1.5f);
            float pad = rad * 0.35f;
            joyAnchor = {Clamp(x, jx0 + pad, jx1 - pad), Clamp(y, jy0 + pad, jy1 - pad)};
            joyActive = true;
            ptrs[pid] = {R_JOY, x, y, x, y};
            UpdateJoystick(x, y, S);
            return true;
        }
        return false;
    }

    void UpdateJoystick(float x, float y, const SettingsData& S) {
        Vec2 jc = joyActive ? joyAnchor : JoyCenter(S);
        float r = 58.0f * Clamp(S.joy, 0.7f, 1.5f);
        Vec2 d{(x - jc.x) / r, (y - jc.y) / r};
        if (d.Len() > 1.0f) d = d * (1.0f / d.Len());
        joyX = d.x; joyY = d.y;
    }

    void SetThrottleAtY(float y, Boats& boats) const {
        float tx0, ty0, tw0, th0; ThrRect(tx0, ty0, tw0, th0);
        float pad = 16.0f;
        float f = Clamp01(1.0f - (y - ty0 - pad) / std::max(1.0f, th0 - pad * 2.0f));
        float v = f * 1.4f - 0.4f;
        if (std::abs(v) < 0.07f) v = 0.0f;
        boats.throttle = Clamp(v, -0.4f, 1.0f);
    }

    void UpdateSliderDrag(int sid, float x, SettingsData& S) {
        for (const auto& s : sliders) {
            if (s.id != sid) continue;
            float u = Clamp01((x - (s.x + 10)) / std::max(1.0f, s.w - 20));
            float val = Lerp(s.minV, s.maxV, u);
            if (sid == 0) S.vol = val;
            else if (sid == 1) S.res = val;
            else if (sid == 2) S.dark = val;
            else if (sid == 3) S.joy = val;
            else if (sid == 4) S.sens = val;
            if (ev.onSaveSettings) ev.onSaveSettings();
        }
    }
};

} // namespace rimba
