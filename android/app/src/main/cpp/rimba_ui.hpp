#pragma once
#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include "rimba_save.hpp"
#include "rimba_shaders.hpp"
#include "rimba_textures.hpp"
#include "rimba_audio.hpp"
#include "rimba_world.hpp"
#include "rimba_fishing.hpp"
#include "rimba_skills.hpp"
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
    std::function<void(const std::string& wname, const std::string& pname, int diff, int mode, bool dc, bool wc, const std::string& seed, int gender)> onStartNew;
    std::function<void(const std::string& id)> onContinueWorld;
    std::function<void(const std::string& id)> onDeleteWorld;
    std::function<void()> onDeleteAllWorlds;
    std::function<void()> onSave;
    std::function<void()> onSaveSettings;
    std::function<void()> onRespawn;
    std::function<void()> onRetryDay;
    std::function<void()> onNewGame;
    std::function<void()> onSkipCinematic;
    std::function<void()> onSkipStoryFilm;
    std::function<void()> onCloseGuideModal;
    std::function<void(int targetDay, int timePreset)> onTesterJumpDay;
    std::function<void()> onTesterToggleGod;
    std::function<void()> onTesterGiveGear;
    std::function<void()> onTesterSpawnQueen;
    std::function<void()> onTesterKillQueen;
    std::function<void(int which)> onTesterTpLandmark;
    std::function<void(int whichFilm)> onTesterPlayFilm;
    std::function<void()> onQuit;
    std::function<void(const std::string& url)> onOpenUrl;
    std::function<void(int tag, const std::string& title, const std::string& init)> onPromptText;
    std::function<void()> onActionDown;
    std::function<void()> onActionUp;
    std::function<void()> onJump;
    std::function<void()> onToggleRun;
    std::function<void()> onToggleSit;
    std::function<void()> onToggleSneak;
    std::function<void()> onSkillE;
    std::function<void()> onBurstQ;
    std::function<void(const std::string& id)> onEat;
    std::function<void(const std::string& id)> onDropOne;
    std::function<void()> onToggleAnchor;
    std::function<void()> onHorn;
    std::function<void()> onDismount;
    std::function<void()> onGrillFlip;
    std::function<void()> onGrillLift;
    std::function<void()> onFishTap;
    std::function<void()> onToggleFps;
    std::function<void()> onInteract;
    std::function<void()> onCloseBag;
    std::function<bool()> onNearCraftTable;
    std::function<void()> onBackToMenu;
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
    enum HudWidget { HW_JOY = 0, HW_ACT, HW_JMP, HW_RUN, HW_SIT, HW_SNK, HW_HAND, HW_HB, HW_BARS, HW_SKILL, HW_BURST, HW_COUNT };
    enum class Screen { MainMenu, NewWorld, WorldList, Settings, Help, Credits, Playing, Pause, Bag, Death, HudEdit, Map, VictoryEnding, StoryJournal, StoryTester };
    Screen screen = Screen::MainMenu;
    Screen returnFromSub = Screen::MainMenu;
    int selHudIdx = 0;

    struct StoryHUDInfo {
        bool storyActive = true;
        bool dangerNight = false;
        int day = 1;
        uint32_t storyFlags = 0;
        bool bossActive = false;
        float bossHp = 0, bossMaxHp = 1;
        int bossPhase = 1;
        bool cinematicActive = false;
        bool canSkipCine = false;
        std::string cineTitle, cineSub;
        float waveBannerT = 0.0f;
        std::string waveTitle, waveSub;
        float endingFade = 0.0f;
        std::string questChapter, questObjective, questDetail;
        Vec2 nestXZ{0, 0}, prisonXZ{0, 0};
        bool landmarksReady = false;
    };

    // Web-proportioned virtual space (~440p landscape mobile CSS scale)
    float virtW = 780.0f, virtH = 440.0f, uiScale = 1.0f;
    int pxW = 1280, pxH = 720;
    float safeL = 0, safeT = 0, safeR = 0, safeB = 0;

    // Live Touch State exported to Game Loop
    float joyX = 0, joyY = 0;
    bool joyActive = false;
    Vec2 joyAnchor{0, 0};
    bool actHeld = false, jmpHeld = false, leftHeld = false, rightHeld = false, reelHeld = false, aimHeld = false;
    float actFlashT = 0.0f, jmpFlashT = 0.0f, runFlashT = 0.0f, sitFlashT = 0.0f, snkFlashT = 0.0f, handFlashT = 0.0f;
    float btnFlashT = 0.0f, btnFlashX = -9999.0f, btnFlashY = -9999.0f;
    bool camDragging = false;
    float yawDelta = 0, pitchDelta = 0, zoomMulFactor = 1.0f;
    float scrollY = 0, maxScroll = 0;

    // Modal & toast states
    bool cfmOpen = false;
    std::string cfmMsg;
    std::function<void()> cfmYes, cfmNo;
    std::string feedMsg;
    float feedTimer = 0, dmgAlpha = 0, sleepFade = 0;
    float introCurtainAlpha = 0.0f;
    Vec3 introCurtainRgb{0.992f, 0.984f, 0.933f};
    int fpsDisplay = 60, fpsCounter = 0;
    float fpsTimer = 0;
    bool hudSpyglass = false;
    bool hudBowDrawing = false;
    float hudBowCharge = 0.0f;
    float hitMarkerT = 0.0f;
    bool hitMarkerCrit = false;
    std::string compassText;

    void OpenMap(float px, float pz) {
        mapCx = px; mapCz = pz;
        mapZoom = 1.0f;
        mapDirty = true;
        screen = Screen::Map;
    }

    // New World form & Story Film states
    std::string nwWorld = "Dunia Baru", nwPlayer = "Man", nwSeed = "";
    int nwDiff = 1, nwGender = 0, nwMode = 0; // nwMode: 0=Story 77H, 1=Kreatif, 2=Klasik, 3=Tester Story
    bool nwDC = true, nwWC = true;
    bool storyTesterMode = false;
    bool storyGuideOpen = false;
    bool filmActive = false;
    bool filmHouseExplore = false;
    std::string filmTitle, filmSub;

    // Bag / Minecraft Craft / Creative Catalog / Contextual Interact state
    bool craft3x3 = false;
    bool uiCraftView = false;
    bool uiCreativeView = false;
    std::string selCreativeId = "pedangB";
    std::string interactLabel;
    int recipeFilter = 0; // 0 = Semua, 1 = Siap, 2 = Alat/Zirah
    std::string previewRecipeId = "meja_kerja";
    int selSlot = -1;
    int mcSplitMode = 0; // 0 = Semua, 1 = /2, 2 = x1
    Vec2 lastPtrPos{390, 220};
    bool inScrollBuild = false;
    float scrollClipY0 = 0.0f, scrollClipY1 = 9999.0f;
    std::vector<WorldEntry> cachedWorlds;
    bool worldListDirty = true;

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
        if (mapTex) { glDeleteTextures(1, &mapTex); mapTex = 0; }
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
        else if (tag == 2) nwPlayer = val.empty() ? "Man" : val.substr(0, 12);
        else if (tag == 3) nwSeed = val.substr(0, 20);
    }

    void ShowFeed(const std::string& msg) {
        if (msg.empty()) return;
        feedMsg = msg;
        feedTimer = 3.2f;
    }
    void FlashDamage() { dmgAlpha = 0.55f; }
    void TriggerHitMarker(bool crit = false) { hitMarkerT = 0.28f; hitMarkerCrit = crit; }

    void AskConfirm(const std::string& msg, std::function<void()> yes, std::function<void()> no = nullptr) {
        cfmMsg = msg; cfmYes = std::move(yes); cfmNo = std::move(no); cfmOpen = true;
    }

    bool IsBusy() const { return screen != Screen::Playing || cfmOpen || filmActive || storyGuideOpen; }

    void Tick(float dt, float unscaledDt) {
        if (feedTimer > 0) feedTimer = std::max(0.0f, feedTimer - dt);
        if (dmgAlpha > 0) dmgAlpha = std::max(0.0f, dmgAlpha - dt * 2.5f);
        if (introCurtainAlpha > 0) introCurtainAlpha = std::max(0.0f, introCurtainAlpha - unscaledDt / 0.30f);
        auto dec = [&](float& v) { if (v > 0.0f) v = std::max(0.0f, v - unscaledDt); };
        dec(actFlashT); dec(jmpFlashT); dec(runFlashT); dec(sitFlashT); dec(snkFlashT); dec(handFlashT); dec(btnFlashT); dec(hitMarkerT);
        fpsTimer += unscaledDt;
        fpsCounter++;
        if (fpsTimer >= 0.4f) {
            fpsDisplay = int(std::round(fpsCounter / fpsTimer));
            fpsTimer = 0; fpsCounter = 0;
        }
    }

    // ---- Multi-touch Pointer Router ----------------------------------
    enum PtrRole { R_NONE, R_CAM, R_JOY, R_ACT, R_JMP, R_STEER, R_THR, R_FISH_L, R_FISH_R, R_FISH_G, R_SCROLL, R_SLIDER, R_HUD_DRAG, R_MAP_PAN };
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

    void DrawGenshinAnalog(const ShaderBank& sh, const TextureBank& tx, const SettingsData& S, bool hudPreview = false) const {
        Vec2 jc = (joyActive && !hudPreview) ? joyAnchor : JoyCenter(S);
        float jRad = 58.0f * Clamp(S.joy * HudSc(S, HW_JOY), 0.65f, 1.85f);
        DrawRect(sh, tx.genshinCircle, jc.x - jRad, jc.y - jRad, jRad * 2, jRad * 2, {1, 1, 1, joyActive ? 0.85f : 0.48f});
        float kRad = jRad * 0.42f;
        DrawRect(sh, tx.circle, jc.x + joyX * jRad * 0.5f - kRad * 0.85f, jc.y + joyY * jRad * 0.5f - kRad * 0.85f,
                 kRad * 1.7f, kRad * 1.7f, {0.92f, 0.82f, 0.56f, 0.36f});
        DrawRect(sh, tx.genshinCircle, jc.x + joyX * jRad * 0.5f - kRad, jc.y + joyY * jRad * 0.5f - kRad, kRad * 2, kRad * 2, {1, 1, 1, 0.96f});
    }

    bool HandleExploreHudDown(int pid, float x, float y, const SettingsData& S) {
        for (int i = int(hitboxes.size()) - 1; i >= 0; --i) {
            const auto& h = hitboxes[i];
            if (x >= h.x && x <= h.x + h.w && y >= h.y && y <= h.y + h.h) {
                if (audioPtr) audioPtr->Play("ui");
                btnFlashX = h.x; btnFlashY = h.y; btnFlashT = 0.20f;
                auto fn = h.onClick;
                if (fn) fn();
                return true;
            }
        }
        Vec2 ac = ActCenter(S);
        if (std::hypot(x - ac.x, y - ac.y) < 48.0f * HudSc(S, HW_ACT)) {
            actHeld = true; actFlashT = 0.24f; ptrs[pid] = {R_ACT, x, y, x, y};
            if (ev.onActionDown) ev.onActionDown();
            return true;
        }
        Vec2 jpc = JmpCenter(S);
        if (std::hypot(x - jpc.x, y - jpc.y) < 36.0f * HudSc(S, HW_JMP)) {
            jmpHeld = true; jmpFlashT = 0.24f; ptrs[pid] = {R_JMP, x, y, x, y};
            if (ev.onJump) ev.onJump();
            return true;
        }
        float jx0, jy0, jx1, jy1;
        JoyTouchRect(S, jx0, jy0, jx1, jy1);
        if (x >= jx0 && x <= jx1 && y >= jy0 && y <= jy1) {
            float rad = 58.0f * Clamp(S.joy * HudSc(S, HW_JOY), 0.65f, 1.85f);
            float pad = rad * 0.35f;
            joyAnchor = {Clamp(x, jx0 + pad, jx1 - pad), Clamp(y, jy0 + pad, jy1 - pad)};
            joyActive = true;
            ptrs[pid] = {R_JOY, x, y, x, y};
            UpdateJoystick(x, y, S);
            return true;
        }
        return false;
    }

    void OnPointerDown(int pid, float rawX, float rawY, const SettingsData& S, const Inventory& inv,
                       const Boats& boats, const FishingSystem& fishing, bool onBoat) {
        float x = rawX / uiScale, y = rawY / uiScale;
        if (filmActive && filmHouseExplore && !cfmOpen && !storyGuideOpen && screen == Screen::Playing) {
            if (HandleExploreHudDown(pid, x, y, S)) return;
            ptrs[pid] = {R_CAM, x, y, x, y, 0, 0, -1, false};
            RefreshCamPointers();
            return;
        }
        if (cfmOpen || filmActive || storyGuideOpen || screen != Screen::Playing) {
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
            bool ok = hid.empty() || hid == "kapak" || hid == "beliung" || hid == "pedang" || hid == "pedangB" ||
                      hid == "pedang_api" || hid == "kapak_perang" || hid == "tombak_petir" ||
                      hid == "tombak" || hid == "busur" || hid == "crossbow" || hid == "teropong";
            if (!ok) return;
            if (!ap.moved && std::hypot(x - ap.sx, y - ap.sy) < 6.0f) return;
            ap.moved = true; aimHeld = true;
            float dx = x - ap.lx, dy = y - ap.ly;
            float sensMul = (hid == "teropong") ? 0.35f : 1.0f;
            yawDelta += dx * 0.006f * S.sens * sensMul;
            pitchDelta += dy * 0.004f * S.sens * sensMul;
            Vec2 off{x - ap.sx, y - ap.sy};
            if (off.Len() > 54.0f) off = off * (54.0f / off.Len());
            if (ap.role == R_ACT) actBtnOff = off; else jmpBtnOff = off;
        } else if (ap.role == R_MAP_PAN) {
            float span = 320.0f / std::max(0.25f, mapZoom);
            float mpp = span / std::max(64.0f, mapRectSz);
            mapCx -= (x - ap.lx) * mpp;
            mapCz += (y - ap.ly) * mpp;
            mapDirty = true;
        } else if (ap.role == R_STEER && onBoat) {
            SetSteerAtX(x, boats);
            boats.wheelDown = true;
        } else if (ap.role == R_THR && onBoat) {
            SetThrottleAtY(y, boats);
        } else if (ap.role == R_SLIDER && ap.sliderId >= 0) {
            UpdateSliderDrag(ap.sliderId, x, S);
        } else if (ap.role == R_HUD_DRAG && ap.sliderId >= 0 && ap.sliderId < HW_COUNT) {
            float wx, wy, ww, wh;
            HudWidgetRect(S, ap.sliderId, wx, wy, ww, wh);
            float minX = safeL + 4.0f, maxX = std::max(minX, virtW - safeR - ww - 4.0f);
            float minY = safeT + 4.0f, maxY = std::max(minY, virtH - safeB - wh - 4.0f);
            S.hudDx[ap.sliderId] += Clamp(wx + (x - ap.lx), minX, maxX) - wx;
            S.hudDy[ap.sliderId] += Clamp(wy + (y - ap.ly), minY, maxY) - wy;
        } else if (ap.role == R_SCROLL) {
            if (!ap.moved && std::hypot(x - ap.sx, y - ap.sy) > 6.5f) ap.moved = true;
            scrollY = Clamp(scrollY - (y - ap.ly), 0.0f, std::max(0.0f, maxScroll));
        }
        ap.lx = x; ap.ly = y;
    }

    void OnPointerUp(int pid, Boats& boats) {
        auto it = ptrs.find(pid);
        if (it == ptrs.end()) return;
        ActivePtr ap = it->second;
        PtrRole r = ap.role;
        ptrs.erase(it);
        if (r == R_JOY) { joyActive = false; joyX = joyY = 0; }
        else if (r == R_ACT) { actHeld = false; aimHeld = false; actBtnOff = {0,0}; if (ev.onActionUp) ev.onActionUp(); }
        else if (r == R_JMP) { jmpHeld = false; aimHeld = false; jmpBtnOff = {0,0}; }
        else if (r == R_STEER) {
            bool anySteer = false;
            for (const auto& kv : ptrs) if (kv.second.role == R_STEER) anySteer = true;
            if (!anySteer) boats.wheelDown = false;
        }
        else if (r == R_FISH_L) leftHeld = false;
        else if (r == R_FISH_R) rightHeld = false;
        else if (r == R_FISH_G) reelHeld = false;
        else if (r == R_SCROLL) {
            if (!ap.moved && ap.sliderId >= 0 && ap.sliderId < int(hitboxes.size())) {
                if (audioPtr) audioPtr->Play("ui");
                btnFlashX = hitboxes[ap.sliderId].x; btnFlashY = hitboxes[ap.sliderId].y; btnFlashT = 0.20f;
                auto fn = hitboxes[ap.sliderId].onClick;
                if (fn) fn();
            }
        }
        else if (r == R_HUD_DRAG) { if (ev.onSaveSettings) ev.onSaveSettings(); }
        else if (r == R_CAM) RefreshCamPointers();
    }

    GLuint QuadVAO() const { return quadVao; }

    void RenderIntroOverlay(const ShaderBank& sh, const TextureBank& tx,
                            bool showLoadingUi, float loadProgress, bool assetsReady, float timeNow,
                            bool showPressPrompt, float pressAlpha,
                            const Vec4& curtainCol) const {
        if (!quadVao || !sh.ui.prog) return;
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(sh.ui.prog);
        sh.ui.SetF1("u_sweep", 0.0f);
        sh.ui.SetV2("u_screen", virtW, virtH);
        glBindVertexArray(quadVao);

        if (showLoadingUi && tx.white) {
            // Subtle bottom gradient strip for sharp readability over the underwater video
            const int kStrips = 8;
            float gh = 148.0f + safeB;
            for (int i = 0; i < kStrips; ++i) {
                float u = float(i) / float(kStrips);
                float a = u * u * 0.62f;
                float sy = virtH - gh + (gh / float(kStrips)) * float(i);
                DrawRect(sh, tx.white, 0.0f, sy, virtW, (gh / float(kStrips)) + 1.0f, {0.02f, 0.06f, 0.12f, a});
            }

            // Top creator credit badge & version indicator
            DrawText(sh, tx, "LOSTBOY", safeL + 20.0f, safeT + 14.0f, 15.5f, CGGold());
            DrawText(sh, tx, "Dibuat oleh NanasMuda", safeL + 20.0f, safeT + 34.0f, 11.2f, {0.56f, 0.90f, 1.0f, 0.96f});

            // Rotating Survival FAQ & Tips (cardless crisp overlay)
            static const char* kTips[5] = {
                "TIPS: Tekan Lari atau Endap untuk atur gerak & hindari perhatian Zombie di malam hari.",
                "FAQ: Cara simpan titik spawn? Buat Tenda & tidurlah mulai 22:00 untuk menyimpan posisi.",
                "TIPS: Buat Meja Kerja (Crafting 3x3) untuk merakit Kapal Cruiser, Busur, Tombak & Peta.",
                "FAQ: Zombie akan terbakar sinar matahari siang kecuali ia berteduh di bawah pohon/tenda.",
                "TIPS: Tahan tombol Selam saat berenang di laut dan pantau bilah oksigen sebelum habis."
            };
            int tipIdx = int(std::floor(timeNow / 3.2f)) % 5;
            float tipLocal = std::fmod(std::max(0.0f, timeNow), 3.2f);
            float tipAlpha = Clamp01(tipLocal / 0.35f) * Clamp01((3.2f - tipLocal) / 0.35f);
            float cx = virtW * 0.5f;
            float tipY = virtH - safeB - 96.0f;
            DrawText(sh, tx, kTips[tipIdx], cx, tipY, 11.4f, {1.0f, 0.96f, 0.84f, 0.95f * tipAlpha}, 1);

            // Yellow-bluish progress bar (0% -> 100%)
            float barW = std::min(430.0f, virtW - safeL - safeR - 64.0f);
            float barH = 11.0f;
            float bx = cx - barW * 0.5f;
            float by = virtH - safeB - 58.0f;
            float p = Clamp01(loadProgress);
            int pct = Clamp(int(std::round(p * 100.0f)), 0, 100);
            char loadLbl[64];
            std::snprintf(loadLbl, sizeof(loadLbl), "%s %d%%", assetsReady ? "Menyiapkan Dunia..." : "Memuat Aset & Audio...", pct);
            DrawText(sh, tx, loadLbl, bx + barW * 0.5f, by - 17.5f, 10.6f, {0.92f, 0.96f, 1.0f, 0.92f}, 1);

            GLuint rt = tx.rounded ? tx.rounded : tx.white;
            DrawRect(sh, rt, bx - 1.5f, by - 1.5f, barW + 3.0f, barH + 3.0f, {0.93f, 0.80f, 0.40f, 0.92f});
            DrawRect(sh, rt, bx, by, barW, barH, {0.05f, 0.14f, 0.24f, 0.88f});
            float fw = std::max(8.0f, barW * p);
            if (p > 0.005f) {
                GLuint fillT = tx.lostboyBtn ? tx.lostboyBtn : rt;
                DrawRect(sh, fillT, bx, by, fw, barH, {1.25f, 1.15f, 0.78f, 0.98f}, {0, 0, p, 1});
                if (tx.circleSoft) DrawRect(sh, tx.circleSoft, bx + fw - 7.0f, by - 2.5f, 14.0f, barH + 5.0f, {1.0f, 0.92f, 0.55f, 0.72f});
            }

            // Bottom centered creator signature
            DrawText(sh, tx, "Dibuat oleh NanasMuda", cx, virtH - safeB - 34.0f, 12.2f, CGold(), 1);
        }

        if (showPressPrompt && pressAlpha > 0.01f && tx.white) {
            float pulse = 0.72f + 0.28f * std::sin(timeNow * 2.8f);
            float a = Clamp01(pressAlpha) * pulse;
            float cy = virtH - safeB - 58.0f;
            float cx = virtW * 0.5f;
            float barW = 280.0f;
            DrawRect(sh, tx.rounded, cx - barW * 0.5f, cy - 10.0f, barW, 42.0f, {0.04f, 0.07f, 0.12f, 0.34f * Clamp01(pressAlpha)});
            DrawRect(sh, tx.white, cx - 108.0f, cy - 9.0f, 216.0f, 1.4f, {0.96f, 0.86f, 0.58f, 0.55f * a});
            DrawRect(sh, tx.white, cx - 108.0f, cy + 30.0f, 216.0f, 1.4f, {0.96f, 0.86f, 0.58f, 0.55f * a});
            DrawText(sh, tx, "PRESS TO PLAY", cx, cy - 2.0f, 15.5f, {1.0f, 0.95f, 0.80f, a}, 1);
            DrawText(sh, tx, "Ketuk layar atau tekan tombol apa saja", cx, cy + 16.5f, 9.6f, {0.92f, 0.96f, 0.99f, 0.82f * a}, 1);
        }

        if (curtainCol.w > 0.005f && tx.white) {
            DrawRect(sh, tx.white, 0, 0, virtW, virtH, curtainCol);
        }

        glBindVertexArray(0);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

    // ---- Rendering ---------------------------------------------------
    void Render(const ShaderBank& sh, const TextureBank& tx, const PlayerState& ps, const SettingsData& S,
                const Inventory& inv, const Boats& boats, const FishingSystem& fishing,
                float gameT, int day, const std::string& wxWord, bool hasWorldContinue,
                const std::string& curWorldName, const World& world, const Vec2& bedSpawn, bool hasBed,
                const std::vector<WeatherSystem::ScreenDrop>* screenDrops = nullptr,
                const StoryHUDInfo* storyHud = nullptr,
                const SkillHUDInfo* skillHud = nullptr) {
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(sh.ui.prog);
        sh.ui.SetF1("u_sweep", 0.0f);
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

        if (filmActive) {
            if (filmHouseExplore) {
                RenderHouseExploreHUD(sh, tx, S);
            } else {
                RenderFilmOverlay(sh, tx);
            }
            if (introCurtainAlpha > 0.005f && tx.white) {
                DrawRect(sh, tx.white, 0, 0, virtW, virtH,
                         {introCurtainRgb.x, introCurtainRgb.y, introCurtainRgb.z, Clamp01(introCurtainAlpha)});
            }
            glBindVertexArray(0);
            glDisable(GL_BLEND);
            glEnable(GL_DEPTH_TEST);
            return;
        }

        if (screen == Screen::Playing || screen == Screen::Pause || screen == Screen::Bag || screen == Screen::Death || screen == Screen::HudEdit || screen == Screen::Map) {
            if (!(storyHud && storyHud->cinematicActive && screen == Screen::Playing)) {
                RenderHUD(sh, tx, ps, S, inv, boats, fishing, gameT, day, wxWord, screen == Screen::HudEdit, storyHud, skillHud);
            } else {
                RenderStoryOverlay(sh, tx, *storyHud);
            }
        }
        if (screen != Screen::Playing || cfmOpen || storyGuideOpen) hitboxes.clear();

        if (screen == Screen::MainMenu) RenderMainMenu(sh, tx, hasWorldContinue, S);
        else if (screen == Screen::NewWorld) RenderNewWorld(sh, tx);
        else if (screen == Screen::WorldList) RenderWorldList(sh, tx);
        else if (screen == Screen::Settings) RenderSettings(sh, tx, S);
        else if (screen == Screen::Help) RenderHelp(sh, tx);
        else if (screen == Screen::Credits) RenderCredits(sh, tx);
        else if (screen == Screen::Pause) RenderPause(sh, tx, curWorldName);
        else if (screen == Screen::Bag) RenderBagModal(sh, tx, inv, ps);
        else if (screen == Screen::Death) RenderDeath(sh, tx, day, storyHud ? storyHud->storyActive : false);
        else if (screen == Screen::HudEdit) RenderHudEditor(sh, tx, S);
        else if (screen == Screen::Map) RenderMap(sh, tx, ps, world, bedSpawn, hasBed, storyHud);
        else if (screen == Screen::VictoryEnding) RenderVictoryEnding(sh, tx);
        else if (screen == Screen::StoryJournal) RenderStoryJournal(sh, tx, day, ps, storyHud);
        else if (screen == Screen::StoryTester) RenderStoryTester(sh, tx, ps, gameT, day, storyHud);

        if (storyGuideOpen && !cfmOpen) RenderStoryGuideModal(sh, tx);

        if (storyHud && storyHud->endingFade > 0.01f && screen == Screen::Playing) {
            DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0, 0, 0, Clamp01(storyHud->endingFade)});
        }

        if (cfmOpen) RenderConfirm(sh, tx);
        if (introCurtainAlpha > 0.005f && tx.white) {
            DrawRect(sh, tx.white, 0, 0, virtW, virtH,
                     {introCurtainRgb.x, introCurtainRgb.y, introCurtainRgb.z, Clamp01(introCurtainAlpha)});
        }

        glBindVertexArray(0);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

private:
    GLuint quadVao = 0, quadVbo = 0, quadEbo = 0;
    Vec2 actBtnOff{0, 0}, jmpBtnOff{0, 0};
    GLuint mapTex = 0;
    bool mapDirty = true;
    float mapCx = 0.0f, mapCz = 0.0f, mapZoom = 1.0f;
    float mapRectX = 0.0f, mapRectY = 0.0f, mapRectSz = 260.0f;
    uint32_t mapBakedSeed = 0;
    float mapBakedCx = 0.0f, mapBakedCz = 0.0f, mapBakedZoom = 0.0f;

    struct HitBox { float x, y, w, h; std::function<void()> onClick; bool inScroll = false; };
    std::vector<HitBox> hitboxes;

    void PushHit(float x, float y, float w, float h, std::function<void()> onClick) {
        if (inScrollBuild) {
            float y0 = std::max(y, scrollClipY0);
            float y1 = std::min(y + h, scrollClipY1);
            if (y1 <= y0) return;
            hitboxes.push_back({x, y0, w, y1 - y0, std::move(onClick), true});
        } else {
            hitboxes.push_back({x, y, w, h, std::move(onClick), false});
        }
    }

    struct SliderHit { int id; float x, y, w, h, minV, maxV; };
    std::vector<SliderHit> sliders;

    // LostBoy Warm Wood & Genshin Impact Champagne-Gold Accent Palette
    static Vec4 CWood()  { return HexColor(0x4a220c); }
    static Vec4 CPanel() { return HexColor(0x6b3415); }
    static Vec4 CSlot()  { return HexColor(0x3a1a09); }
    static Vec4 CDark()  { return HexColor(0x281307); }
    static Vec4 CGold()  { return HexColor(0xf6cf63); }
    static Vec4 CTeal()  { return HexColor(0xf6cf63); }
    static Vec4 CAmber() { return HexColor(0xd9893a); }
    static Vec4 CRed()   { return HexColor(0xe2553e); }
    static Vec4 CGreen() { return HexColor(0x8fcf4a); }
    static Vec4 CCream() { return HexColor(0xfff7df); }
    static Vec4 CGSlate(){ return {0.07f, 0.09f, 0.14f, 0.72f}; }
    static Vec4 CGGold() { return HexColor(0xf0deb2); }
    static Vec4 CGHp()   { return HexColor(0x94d842); }
    static Vec4 CBtnGreen(float intensity = 1.0f) { return {0.16f, 0.90f, 0.38f, Clamp01(intensity) * 0.92f}; }
    static Vec4 CGAqua() { return HexColor(0x52e0ff); }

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

    void DrawRectSweep(const ShaderBank& sh, GLuint tex, float x, float y, float w, float h, const Vec4& col, float sweep) const {
        sh.ui.SetF1("u_sweep", sweep);
        DrawRect(sh, tex, x, y, w, h, col);
        sh.ui.SetF1("u_sweep", 0.0f);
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

    void DrawGenshinCircleBtn(const ShaderBank& sh, const TextureBank& tx, float cx, float cy, float rad,
                              GLuint iconTex, const Vec4& innerGlow, const Vec4& iconTint = {0.98f, 0.96f, 0.90f, 1.0f}) const {
        if (innerGlow.w > 0.01f) {
            DrawRect(sh, tx.circleSoft, cx - rad * 1.18f, cy - rad * 1.18f, rad * 2.36f, rad * 2.36f,
                     {innerGlow.x, innerGlow.y, innerGlow.z, innerGlow.w * 0.45f});
        }
        DrawRect(sh, tx.genshinCircle, cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, {1, 1, 1, 1});
        if (innerGlow.w > 0.01f) {
            DrawRect(sh, tx.circle, cx - rad * 0.79f, cy - rad * 0.79f, rad * 1.58f, rad * 1.58f, innerGlow);
        }
        float isz = rad * 1.16f;
        Vec4 ic = (innerGlow.w > 0.15f) ? Vec4{1.0f, 1.0f, 0.98f, 1.0f} : iconTint;
        DrawRect(sh, iconTex, cx - isz * 0.5f, cy - isz * 0.5f, isz, isz, ic);
    }

    void DrawBtn(const ShaderBank& sh, const TextureBank& tx, float x, float y, float w, float h,
                 const std::string& label, const Vec4& bg, const Vec4& fg, float fontSize, std::function<void()> onClick) {
        bool flash = (btnFlashT > 0.0f && std::abs(x - btnFlashX) < 3.0f && std::abs(y - btnFlashY) < 3.0f);
        if (flash) {
            DrawRect(sh, tx.rounded, x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f, {0.35f, 1.0f, 0.52f, 1.0f});
            DrawRect(sh, tx.rounded, x, y, w, h, CGreen());
            DrawText(sh, tx, label, x + w * 0.5f, y + (h - fontSize * 1.15f) * 0.5f, fontSize, CDark(), 1);
        } else if (tx.lostboyBtn) {
            // Yellow-bluish LostBoy crest button (warm gold accent on primary, deeper blue-gold on neutral, warm ruby tint on destructive)
            bool isDanger = (bg.x > 0.72f && bg.y < 0.45f && bg.z < 0.35f);
            bool isAccent = (bg.y > 0.65f && !isDanger);
            bool isDim    = (bg.x < 0.25f && bg.y < 0.14f && bg.z < 0.08f);
            Vec4 tint = isDanger ? Vec4{1.28f, 0.74f, 0.76f, 0.96f}
                      : isAccent ? Vec4{1.22f, 1.14f, 0.78f, 1.00f}
                      : isDim    ? Vec4{0.62f, 0.68f, 0.76f, 0.78f}
                                 : Vec4{1.00f, 1.02f, 1.06f, 0.96f};
            Vec4 txtCol = isDim ? Vec4{0.78f, 0.84f, 0.90f, 0.78f} : Vec4{1.0f, 0.97f, 0.86f, 1.0f};
            DrawRect(sh, tx.lostboyBtn, x, y, w, h, tint);
            DrawText(sh, tx, label, x + w * 0.5f, y + (h - fontSize * 1.15f) * 0.5f, fontSize, txtCol, 1);
        } else {
            DrawRect(sh, tx.rounded, x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f, CGGold());
            DrawRect(sh, tx.rounded, x, y, w, h, bg);
            DrawText(sh, tx, label, x + w * 0.5f, y + (h - fontSize * 1.15f) * 0.5f, fontSize, fg, 1);
        }
        PushHit(x, y, w, h, std::move(onClick));
    }

    // ---- Customizable HUD Geometry (Single Source of Truth!) ----
    static float HudSc(const SettingsData& S, int id) {
        return Clamp(S.hudSc[id], 0.65f, 1.55f);
    }
    Vec2 JoyCenter(const SettingsData& S) const {
        float rad = 58.0f * Clamp(S.joy * HudSc(S, HW_JOY), 0.65f, 1.85f);
        float x = (S.left ? (virtW - safeR - 22.0f - rad) : (safeL + 22.0f + rad)) + S.hudDx[HW_JOY];
        float y = (virtH - safeB - 18.0f - rad) + S.hudDy[HW_JOY];
        return {x, y};
    }
    void JoyTouchRect(const SettingsData& S, float& x0, float& y0, float& x1, float& y1) const {
        float hx, hy, hw, hh;
        HotbarRect(S, hx, hy, hw, hh);
        Vec2 jc = JoyCenter(S);
        float rad = 58.0f * Clamp(S.joy * HudSc(S, HW_JOY), 0.65f, 1.85f);
        if (std::abs(S.hudDx[HW_JOY]) < 2.0f && std::abs(S.hudDy[HW_JOY]) < 2.0f) {
            y0 = virtH * 0.42f;
            y1 = virtH - safeB;
            if (S.left) {
                x0 = hx + hw + 6.0f;
                x1 = virtW - safeR;
            } else {
                x0 = safeL;
                x1 = hx - 6.0f;
            }
        } else {
            x0 = std::max(safeL, jc.x - rad * 1.65f);
            x1 = std::min(virtW - safeR, jc.x + rad * 1.65f);
            y0 = std::max(safeT, jc.y - rad * 1.65f);
            y1 = std::min(virtH - safeB, jc.y + rad * 1.65f);
        }
    }
    Vec2 ActCenter(const SettingsData& S) const {
        float x = (S.left ? (safeL + 66.0f) : (virtW - safeR - 66.0f)) + S.hudDx[HW_ACT];
        return {x, virtH - safeB - 60.0f + S.hudDy[HW_ACT]};
    }
    Vec2 JmpCenter(const SettingsData& S) const {
        float x = (S.left ? (safeL + 156.0f) : (virtW - safeR - 156.0f)) + S.hudDx[HW_JMP];
        return {x, virtH - safeB - 50.0f + S.hudDy[HW_JMP]};
    }
    void RunPos(const SettingsData& S, float& rx, float& ry) const {
        float sz = 52.0f * HudSc(S, HW_RUN);
        float cx = (S.left ? (safeL + 148.0f) : (virtW - safeR - 148.0f)) + S.hudDx[HW_RUN];
        float cy = (virtH - safeB - 134.0f) + S.hudDy[HW_RUN];
        rx = cx - sz * 0.5f; ry = cy - sz * 0.5f;
    }
    void SitPos(const SettingsData& S, float& sx, float& sy) const {
        float sz = 52.0f * HudSc(S, HW_SIT);
        float cx = (S.left ? (safeL + 68.0f) : (virtW - safeR - 68.0f)) + S.hudDx[HW_SIT];
        float cy = (virtH - safeB - 144.0f) + S.hudDy[HW_SIT];
        sx = cx - sz * 0.5f; sy = cy - sz * 0.5f;
    }
    void SneakPos(const SettingsData& S, float& nx, float& ny) const {
        float sz = 48.0f * HudSc(S, HW_SNK);
        float cx = (S.left ? (safeL + 214.0f) : (virtW - safeR - 214.0f)) + S.hudDx[HW_SNK];
        float cy = (virtH - safeB - 118.0f) + S.hudDy[HW_SNK];
        nx = cx - sz * 0.5f; ny = cy - sz * 0.5f;
    }
    Vec2 InteractCenter(const SettingsData& S) const {
        float x = (S.left ? (safeL + 224.0f) : (virtW - safeR - 224.0f)) + S.hudDx[HW_HAND];
        return {x, virtH - safeB - 186.0f + S.hudDy[HW_HAND]};
    }
    Vec2 SkillCenter(const SettingsData& S) const {
        float x = (S.left ? (safeL + 126.0f) : (virtW - safeR - 126.0f)) + S.hudDx[HW_SKILL];
        return {x, virtH - safeB - 246.0f + S.hudDy[HW_SKILL]};
    }
    Vec2 BurstCenter(const SettingsData& S) const {
        float x = (S.left ? (safeL + 56.0f) : (virtW - safeR - 56.0f)) + S.hudDx[HW_BURST];
        return {x, virtH - safeB - 230.0f + S.hudDy[HW_BURST]};
    }
    void HotbarRect(const SettingsData& S, float& hx, float& hy, float& hw, float& hh) const {
        float sc = HudSc(S, HW_HB);
        hw = 414.0f * sc; hh = 50.0f * sc;
        hx = (virtW - hw) * 0.5f + S.hudDx[HW_HB];
        hy = virtH - safeB - hh - 8.0f + S.hudDy[HW_HB];
    }
    void BarsRect(const SettingsData& S, float& bx, float& by, float& bw, float& bh) const {
        float sc = HudSc(S, HW_BARS);
        bw = 186.0f * sc; bh = 64.0f * sc;
        bx = safeL + 10.0f + S.hudDx[HW_BARS];
        by = safeT + 8.0f + S.hudDy[HW_BARS];
    }
    void HudWidgetRect(const SettingsData& S, int id, float& x, float& y, float& w, float& h) const {
        switch (id) {
            case HW_JOY: {
                float r = 58.0f * Clamp(S.joy * HudSc(S, HW_JOY), 0.65f, 1.85f);
                Vec2 c = JoyCenter(S); x = c.x - r; y = c.y - r; w = h = r * 2.0f; break;
            }
            case HW_ACT: {
                float r = 44.0f * HudSc(S, HW_ACT);
                Vec2 c = ActCenter(S); x = c.x - r; y = c.y - r; w = h = r * 2.0f; break;
            }
            case HW_JMP: {
                float r = 32.0f * HudSc(S, HW_JMP);
                Vec2 c = JmpCenter(S); x = c.x - r; y = c.y - r; w = h = r * 2.0f; break;
            }
            case HW_RUN: w = h = 52.0f * HudSc(S, HW_RUN); RunPos(S, x, y); break;
            case HW_SIT: w = h = 52.0f * HudSc(S, HW_SIT); SitPos(S, x, y); break;
            case HW_SNK: w = h = 48.0f * HudSc(S, HW_SNK); SneakPos(S, x, y); break;
            case HW_HAND: {
                float r = 30.0f * HudSc(S, HW_HAND);
                Vec2 c = InteractCenter(S); x = c.x - r; y = c.y - r; w = h = r * 2.0f; break;
            }
            case HW_HB: HotbarRect(S, x, y, w, h); break;
            case HW_SKILL: {
                float r = 28.0f * HudSc(S, HW_SKILL);
                Vec2 c = SkillCenter(S); x = c.x - r; y = c.y - r; w = h = r * 2.0f; break;
            }
            case HW_BURST: {
                float r = 32.0f * HudSc(S, HW_BURST);
                Vec2 c = BurstCenter(S); x = c.x - r; y = c.y - r; w = h = r * 2.0f; break;
            }
            case HW_BARS: default: BarsRect(S, x, y, w, h); break;
        }
    }
    void BoatSteerBarRect(float& x, float& y, float& w, float& h) const {
        w = 158.0f; h = 60.0f;
        x = safeL + 14.0f;
        y = virtH - safeB - h - 18.0f;
    }
    void ThrRect(float& x, float& y, float& w, float& h) const {
        w = 56.0f; h = 158.0f; x = virtW - safeR - 18.0f - w; y = virtH - safeB - 14.0f - h;
    }

    void RenderHUD(const ShaderBank& sh, const TextureBank& tx, const PlayerState& ps, const SettingsData& S,
                   const Inventory& inv, const Boats& boats, const FishingSystem& fishing,
                   float gameT, int day, const std::string& wxWord, bool hudPreview = false,
                   const StoryHUDInfo* storyHud = nullptr,
                   const SkillHUDInfo* skillHud = nullptr) {
        Vec4 glassBg = CGSlate();
        Vec4 goldBd  = CGGold();

        // 1. Top-Left Genshin Impact Frosted Obsidian & Champagne-Gold Status Capsule (#bars)
        float bx, by, bw, bh;
        BarsRect(S, bx, by, bw, bh);
        float bsc = HudSc(S, HW_BARS);
        DrawBox(sh, tx, bx, by, bw, bh, glassBg, goldBd);

        // Primary Genshin-green HP bar + numeric HP
        DrawRect(sh, tx.GetUIIcon("heart"), bx + 7.0f * bsc, by + 6.0f * bsc, 16.0f * bsc, 16.0f * bsc, {1,1,1,1});
        DrawBox(sh, tx, bx + 27.0f * bsc, by + 8.0f * bsc, 122.0f * bsc, 11.0f * bsc, {0.04f,0.06f,0.10f,0.85f}, {0.85f,0.75f,0.52f,0.45f});
        float hpw = 122.0f * bsc * Clamp01(ps.hp / 100.0f);
        if (hpw > 1.0f) DrawRect(sh, tx.rounded, bx + 27.0f * bsc, by + 8.0f * bsc, hpw, 11.0f * bsc, ps.hp < 25.0f ? CRed() : CGHp());
        DrawText(sh, tx, std::to_string(int(std::ceil(ps.hp))), bx + 178.0f * bsc, by + 6.0f * bsc, 11.5f * bsc, CCream(), 2);

        // Stamina Bar + Dual Side-by-Side Vitals (Hunger & Thirst%)
        DrawRect(sh, tx.GetUIIcon("bolt"), bx + 7.0f * bsc, by + 26.0f * bsc, 14.0f * bsc, 14.0f * bsc, {1,1,1,1});
        DrawBox(sh, tx, bx + 27.0f * bsc, by + 28.0f * bsc, 150.0f * bsc, 9.0f * bsc, {0.04f,0.06f,0.10f,0.85f}, {0.85f,0.75f,0.52f,0.45f});
        float stw = 150.0f * bsc * Clamp01(ps.st / 100.0f);
        if (stw > 1.0f) DrawRect(sh, tx.rounded, bx + 27.0f * bsc, by + 28.0f * bsc, stw, 9.0f * bsc, ps.exh ? CRed() : CGold());

        DrawRect(sh, tx.GetUIIcon("hunger"), bx + 8.0f * bsc, by + 43.0f * bsc, 14.0f * bsc, 14.0f * bsc, {1,1,1,1});
        DrawText(sh, tx, std::to_string(int(std::ceil(ps.hu))) + "%", bx + 25.0f * bsc, by + 44.0f * bsc, 11.0f * bsc, CGGold());
        DrawRect(sh, tx.GetUIIcon("drop"), bx + 68.0f * bsc, by + 43.0f * bsc, 14.0f * bsc, 14.0f * bsc, {1,1,1,1});
        DrawText(sh, tx, std::to_string(int(std::ceil(ps.th))) + "%", bx + 84.0f * bsc, by + 44.0f * bsc, 11.0f * bsc, CGAqua());
        char tbuf[20]; std::snprintf(tbuf, sizeof(tbuf), "%.0f°C", ps.tp);
        Vec4 tcol = ps.tp < 35.2f ? HexColor(0x7ec8ff) : ps.tp > 38.2f ? HexColor(0xff9a6a) : CCream();
        DrawText(sh, tx, tbuf, bx + 178.0f * bsc, by + 44.0f * bsc, 10.8f * bsc, tcol, 2);

        float nextSubY = by + bh + 6.0f;
        int armorDef = inv.TotalDefense();
        bool hasShield = (skillHud && skillHud->shieldHp > 0.0f);
        bool hasInfuse = (skillHud && skillHud->infuseT > 0.0f);
        if (armorDef > 0 || ps.creative || hasShield || hasInfuse) {
            float pillX = bx;
            if (armorDef > 0) {
                DrawRect(sh, tx.genshinPill, pillX, nextSubY, 70.0f, 22.0f, {1,1,1,1});
                DrawRect(sh, tx.GetUIIcon("shield"), pillX + 6.0f, nextSubY + 3.0f, 16.0f, 16.0f, {1,1,1,1});
                DrawText(sh, tx, "DEF +" + std::to_string(armorDef), pillX + 25.0f, nextSubY + 5.0f, 10.5f, CCream());
                pillX += 76.0f;
            }
            if (hasShield) {
                DrawRect(sh, tx.genshinPill, pillX, nextSubY, 96.0f, 22.0f, {1.15f, 1.04f, 0.72f, 1.0f});
                DrawRect(sh, tx.GetUIIcon("skill_geo"), pillX + 6.0f, nextSubY + 3.0f, 15.0f, 15.0f, CGold());
                DrawText(sh, tx, "ZIRAH " + std::to_string(int(std::ceil(skillHud->shieldHp))), pillX + 25.0f, nextSubY + 5.0f, 10.0f, CGold());
                pillX += 102.0f;
            }
            if (hasInfuse) {
                const auto& im = GetSkillMeta(skillHud->infuseElem);
                DrawRect(sh, tx.genshinPill, pillX, nextSubY, 82.0f, 22.0f, {0.85f + im.col.x*0.35f, 0.85f + im.col.y*0.35f, 0.85f + im.col.z*0.35f, 1.0f});
                DrawText(sh, tx, std::string(im.elemName) + " " + std::to_string(int(std::ceil(skillHud->infuseT))) + "s", pillX + 41.0f, nextSubY + 5.0f, 9.8f, im.coreCol, 1);
                pillX += 88.0f;
            }
            if (ps.creative) {
                DrawRect(sh, tx.genshinPill, pillX, nextSubY, 110.0f, 22.0f, {1.15f,1.02f,0.75f,1});
                DrawText(sh, tx, "KREATIF · KEBAL", pillX + 55.0f, nextSubY + 5.0f, 10.2f, CGold(), 1);
            }
            nextSubY += 27.0f;
        }
        if (ps.diving || ps.o2 < 99.5f) {
            DrawBox(sh, tx, bx, nextSubY, 186.0f, 22.0f, glassBg, CGAqua());
            DrawRect(sh, tx.circle, bx + 6.0f, nextSubY + 4.0f, 14.0f, 14.0f, CGAqua());
            DrawBox(sh, tx, bx + 26.0f, nextSubY + 5.0f, 152.0f, 11.0f, {0.04f,0.06f,0.10f,0.85f}, {0.4f,0.8f,1.0f,0.4f});
            float ow = 152.0f * Clamp01(ps.o2 / 100.0f);
            if (ow > 1.0f) DrawRect(sh, tx.rounded, bx + 26.0f, nextSubY + 5.0f, ow, 11.0f, ps.o2 < 25.0f ? CRed() : CGAqua());
            nextSubY += 27.0f;
        }
        // Compact Tappable Story Quest Tracker Pill (Alur Cerita aktif!)
        if (!hudPreview && storyHud && storyHud->storyActive && !storyHud->questObjective.empty()) {
            float qw = 204.0f, qh = 38.0f;
            DrawBox(sh, tx, bx, nextSubY, qw, qh, {0.06f, 0.08f, 0.14f, 0.78f}, {0.92f, 0.78f, 0.42f, 0.72f});
            DrawText(sh, tx, storyHud->questChapter, bx + 8.0f, nextSubY + 3.5f, 9.2f, CGGold());
            DrawText(sh, tx, storyHud->questObjective.size() > 33 ? (storyHud->questObjective.substr(0, 31) + "..") : storyHud->questObjective,
                     bx + 8.0f, nextSubY + 17.5f, 9.8f, CCream());
            PushHit(bx, nextSubY, qw, qh, [&]() { scrollY = 0; screen = Screen::StoryJournal; });
        }

        // 2. Top-Center Floating Telemetry & Story Day/Phase Strip
        auto* pS = editSettingsPtr;
        bool isStory = storyHud && storyHud->storyActive;
        bool isDanger = isStory && storyHud->dangerNight;
        if (S.clk) {
            float hr = std::fmod(gameT * 24.0f + 6.0f, 24.0f);
            int hh = int(hr), mm = std::min(59, int((hr - hh) * 60.0f));
            char cbuf[112];
            if (isStory) {
                std::snprintf(cbuf, sizeof(cbuf), "DAY %02d/77 · %02d:%02d · %s",
                              std::max(1, std::min(77, day)), hh, mm, isDanger ? "MALAM BAHAYA" : "SIANG AMAN");
            } else {
                std::snprintf(cbuf, sizeof(cbuf), "HARI %d · %02d:%02d · %s", day, hh, mm, wxWord.c_str());
            }
            float cw = isStory ? 248.0f : 216.0f, cx = (virtW - cw) * 0.5f, cy = safeT + 8.0f;
            DrawRect(sh, tx.genshinPill, cx, cy, cw, 26.0f, isDanger ? Vec4{1.0f, 0.72f, 0.72f, 1.0f} : Vec4{1, 1, 1, 1});
            DrawText(sh, tx, cbuf, cx + cw * 0.5f - 10.0f, cy + 5.5f, 11.2f,
                     isDanger ? HexColor(0xffb4b4) : (isStory ? HexColor(0xdcf8d0) : CCream()), 1);
            DrawBtn(sh, tx, cx + cw - 24.0f, cy + 2.0f, 22.0f, 22.0f, "-", {0.10f,0.13f,0.20f,0.85f}, CGGold(), 13.0f, [&, pS]() {
                if (pS) { pS->clk = false; ev.onSaveSettings(); }
            });
            if (S.fps) DrawText(sh, tx, std::to_string(fpsDisplay) + " FPS", virtW * 0.5f, cy + 30.0f, 10.5f, CGGold(), 1);
        } else {
            DrawBtn(sh, tx, virtW * 0.5f - 18.0f, safeT + 8.0f, 36.0f, 24.0f, "+", glassBg, CGGold(), 13.5f, [&, pS]() {
                if (pS) { pS->clk = true; ev.onSaveSettings(); }
            });
            if (S.fps) DrawText(sh, tx, std::to_string(fpsDisplay) + " FPS", virtW * 0.5f, safeT + 35.0f, 10.5f, CGGold(), 1);
        }

        // Story Danger Warning / Queen Boss Bar / Wave Transition Banner
        if (storyHud && storyHud->bossActive && !hudPreview) {
            float bw = 310.0f, bx0 = (virtW - bw) * 0.5f, by0 = safeT + 42.0f;
            DrawBox(sh, tx, bx0, by0, bw, 28.0f, {0.12f, 0.02f, 0.04f, 0.88f}, {0.95f, 0.25f, 0.30f, 1.0f});
            float r = Clamp01(storyHud->bossHp / std::max(1.0f, storyHud->bossMaxHp));
            if (r > 0.005f) DrawRect(sh, tx.rounded, bx0 + 4.0f, by0 + 16.0f, (bw - 8.0f) * r, 8.0f, {0.92f, 0.14f, 0.22f, 1.0f});
            char bt[64];
            std::snprintf(bt, sizeof(bt), "THE QUEEN · FASE %d  (%d/%d)", storyHud->bossPhase, int(std::ceil(storyHud->bossHp)), int(storyHud->bossMaxHp));
            DrawText(sh, tx, bt, virtW * 0.5f, by0 + 2.5f, 10.5f, CGold(), 1);
        }
        if (storyHud && storyHud->waveBannerT > 0.01f && !hudPreview) {
            float ba = Clamp01(std::min(storyHud->waveBannerT * 1.4f, 1.0f));
            float bw = 350.0f, bx0 = (virtW - bw) * 0.5f, by0 = safeT + (storyHud->bossActive ? 78.0f : 56.0f);
            DrawBox(sh, tx, bx0, by0, bw, 46.0f, {0.06f, 0.08f, 0.14f, 0.82f * ba}, {0.92f, 0.78f, 0.42f, ba});
            DrawText(sh, tx, storyHud->waveTitle, virtW * 0.5f, by0 + 6.0f, 14.0f, {0.95f, 0.84f, 0.48f, ba}, 1);
            DrawText(sh, tx, storyHud->waveSub,   virtW * 0.5f, by0 + 26.0f, 10.5f, {0.92f, 0.94f, 0.98f, ba}, 1);
        }

        if (!hudPreview && storyTesterMode && isStory) {
            float ty = safeT + (storyHud && storyHud->bossActive ? 74.0f : 38.0f);
            DrawBtn(sh, tx, safeL + 10.0f, ty + 48.0f, 118.0f, 26.0f, "TESTER H1-77", HexColor(0x7c36a8), CGGold(), 10.2f, [&]() {
                scrollY = 0; screen = Screen::StoryTester;
            });
        }

        // Feed toast cleanly below top strip
        if (feedTimer > 0.0f && !feedMsg.empty() && !hudPreview) {
            float fy = (storyHud && storyHud->waveBannerT > 0.01f) ? (safeT + 112.0f) : (safeT + 50.0f);
            DrawText(sh, tx, feedMsg, virtW * 0.5f, fy, 14.0f, CGGold(), 1);
        }

        // 3. Top-Right Genshin Impact Circular Navigation Medallions (Map, 1P, Bag, Craft, Pause)
        if (!hudPreview) {
            float r = 22.0f;
            float ucx = virtW - safeR - 10.0f - r, ucy = safeT + 8.0f + r;
            auto drawUtil = [&](float cx, const char* ic, const Vec4& glow, std::function<void()> cb) {
                float hx = cx - r, hy = ucy - r;
                bool flash = (btnFlashT > 0.0f && std::abs(hx - btnFlashX) < 3.0f && std::abs(hy - btnFlashY) < 3.0f);
                DrawGenshinCircleBtn(sh, tx, cx, ucy, r, tx.GetUIIcon(ic), flash ? CBtnGreen(Clamp01(btnFlashT / 0.20f)) : glow);
                PushHit(hx, hy, r * 2.0f, r * 2.0f, std::move(cb));
            };
            bool is1pNow = int(std::round(S.zoom)) >= 3;
            drawUtil(ucx, "gear", {0,0,0,0}, [&]() { screen = Screen::Pause; });
            drawUtil(ucx - 50.0f, "craft", {0,0,0,0}, [&]() {
                craft3x3 = ev.onNearCraftTable ? ev.onNearCraftTable() : false;
                uiCraftView = true; uiCreativeView = false; selSlot = -1; scrollY = 0; screen = Screen::Bag;
            });
            drawUtil(ucx - 100.0f, "bag", {0,0,0,0}, [&]() {
                craft3x3 = ev.onNearCraftTable ? ev.onNearCraftTable() : false;
                uiCraftView = false; uiCreativeView = false; selSlot = -1; scrollY = 0; screen = Screen::Bag;
            });
            drawUtil(ucx - 150.0f, "eye", is1pNow ? CBtnGreen(0.95f) : Vec4{0,0,0,0}, [&]() {
                if (ev.onToggleFps) ev.onToggleFps();
            });
            if (ps.creative || inv.Count("peta") > 0) {
                drawUtil(ucx - 200.0f, "peta", {0,0,0,0}, [&]() { OpenMap(ps.x, ps.z); });
            }
        }
        if (!hudPreview && !compassText.empty()) {
            float cw = 188.0f, cx = virtW - safeR - 10.0f - cw, cy = safeT + 58.0f;
            DrawRect(sh, tx.genshinPill, cx, cy, cw, 24.0f, {1,1,1,1});
            DrawRect(sh, tx.GetUIIcon("kompas"), cx + 5.0f, cy + 3.0f, 18.0f, 18.0f, {1,1,1,1});
            DrawText(sh, tx, compassText, cx + 27.0f, cy + 5.5f, 10.0f, CCream());
        }

        // 4. Bottom Floating Genshin Frosted Obsidian & Champagne-Gold Hotbar Dock (#hb)
        float hx, hy, hw, hh; HotbarRect(S, hx, hy, hw, hh);
        float hsc = HudSc(S, HW_HB);
        DrawBox(sh, tx, hx, hy, hw, hh, glassBg, goldBd);
        for (int i = 0; i < Inventory::Hotbar; ++i) {
            float sx = hx + (7.0f + i * 45.0f) * hsc, sy = hy + 4.5f * hsc, ssz = 41.0f * hsc;
            bool act = (i == inv.held);
            DrawBox(sh, tx, sx, sy, ssz, ssz, act ? Vec4{0.24f,0.20f,0.12f,0.88f} : Vec4{0.05f,0.07f,0.11f,0.78f},
                    act ? CGold() : Vec4{0.82f,0.72f,0.48f,0.42f});
            const Slot& sl = inv.slots[i];
            if (!sl.empty()) {
                DrawRect(sh, tx.GetIcon(sl.id), sx + 5.0f * hsc, sy + 5.0f * hsc, 31.0f * hsc, 31.0f * hsc, {1,1,1,1});
                if (sl.n > 1) DrawText(sh, tx, std::to_string(sl.n), sx + 39.0f * hsc, sy + 26.0f * hsc, 11.0f * hsc, CCream(), 2);
            }
            if (act) DrawRect(sh, tx.rounded, sx + 10.0f * hsc, sy + 37.5f * hsc, 21.0f * hsc, 2.5f * hsc, CGGold());
        }

        // 5. Boat Proportional Horizontal Slide-Steer & Vertical GAS Lever
        if (ps.boatIdx >= 0 && !hudPreview) {
            // Left: Horizontal proportional Slide-Steer track (geser kiri/kanan = belok pelan -> tajam)
            float bx0, by0, bw0, bh0;
            BoatSteerBarRect(bx0, by0, bw0, bh0);
            float steerN = Clamp(boats.wheelAngle / 2.4f, -1.0f, 1.0f);
            float absS = std::abs(steerN);
            DrawBox(sh, tx, bx0, by0, bw0, bh0, glassBg, absS > 0.08f ? CGold() : goldBd);
            DrawBox(sh, tx, bx0 + 10.0f, by0 + bh0 * 0.5f - 6.0f, bw0 - 20.0f, 12.0f, CSlot(), CPanel());
            DrawRect(sh, tx.rounded, bx0 + bw0 * 0.5f - 1.5f, by0 + 12.0f, 3.0f, bh0 - 24.0f, {CCream().x, CCream().y, CCream().z, 0.45f});
            for (int k : {-2, -1, 1, 2}) {
                float txTick = bx0 + bw0 * 0.5f + float(k) * ((bw0 - 36.0f) * 0.25f);
                DrawRect(sh, tx.rounded, txTick - 1.0f, by0 + 18.0f, 2.0f, bh0 - 36.0f, {CGold().x, CGold().y, CGold().z, 0.45f});
            }
            float pad = 18.0f;
            float thumbX = bx0 + pad + ((steerN + 1.0f) * 0.5f) * (bw0 - pad * 2.0f);
            Vec4 kCol = (absS > 0.65f) ? CGold() : (absS > 0.08f ? CAmber() : CPanel());
            DrawBox(sh, tx, thumbX - 16.0f, by0 + 7.0f, 32.0f, bh0 - 14.0f, kCol, CCream());
            DrawText(sh, tx, "◀", bx0 + 9.0f, by0 + bh0 * 0.5f - 9.0f, 15.0f, steerN < -0.08f ? CCream() : CGold(), 1);
            DrawText(sh, tx, "▶", bx0 + bw0 - 9.0f, by0 + bh0 * 0.5f - 9.0f, 15.0f, steerN > 0.08f ? CCream() : CGold(), 1);
            DrawText(sh, tx, "<->", thumbX, by0 + bh0 * 0.5f - 6.0f, 10.5f, absS > 0.08f ? CDark() : CCream(), 1);

            const char* sTxt = (absS < 0.08f) ? "GESER KIRI / KANAN"
                : (steerN < -0.65f ? "KIRI TAJAM" : steerN < 0.0f ? "KIRI PELAN" : steerN > 0.65f ? "KANAN TAJAM" : "KANAN PELAN");
            DrawBox(sh, tx, bx0, by0 - 24.0f, bw0, 19.0f, glassBg, CPanel());
            DrawText(sh, tx, std::abs(boats.speed) < 0.28f && !boats.anchored ? "JALAN DULU U/ BELOK" : sTxt,
                     bx0 + bw0 * 0.5f, by0 - 21.0f, 9.2f, std::abs(boats.speed) < 0.28f ? CGold() : CCream(), 1);

            // Right: Classic Vertical Sliding GAS Throttle Lever + Anchor / Horn / Dismount
            float tx0, ty0, tw0, th0; ThrRect(tx0, ty0, tw0, th0);
            DrawBox(sh, tx, tx0, ty0, tw0, th0, glassBg, goldBd);
            float thrNorm = Clamp01((boats.throttle + 0.4f) / 1.4f);
            float ky = ty0 + th0 - 20.0f - thrNorm * (th0 - 40.0f);
            float neutY = ty0 + th0 - 20.0f - (0.4f / 1.4f) * (th0 - 40.0f);
            DrawRect(sh, tx.rounded, tx0 + 6.0f, neutY - 1.0f, tw0 - 12.0f, 2.0f, {CGold().x, CGold().y, CGold().z, 0.55f});
            DrawBox(sh, tx, tx0 + 4.0f, ky - 14.0f, tw0 - 8.0f, 28.0f, CAmber(), CCream());
            DrawText(sh, tx, "GAS", tx0 + tw0 * 0.5f, ky - 6.0f, 11.0f, CDark(), 1);

            char binfo[64]; std::snprintf(binfo, sizeof(binfo), "%s · %d kt", boats.ThrottleText().c_str(), boats.Knots());
            DrawBox(sh, tx, tx0 - 114.0f, ty0, 104.0f, 22.0f, glassBg, goldBd);
            DrawText(sh, tx, binfo, tx0 - 62.0f, ty0 + 4.0f, 11.5f, CGold(), 1);
            DrawBtn(sh, tx, tx0 - 106.0f, ty0 + 30.0f,  94.0f, 36.0f, "Jangkar", boats.anchored ? CGreen() : CPanel(), boats.anchored ? CDark() : CCream(), 12.5f, ev.onToggleAnchor);
            DrawBtn(sh, tx, tx0 - 106.0f, ty0 + 74.0f,  94.0f, 36.0f, "Klakson", CAmber(), CDark(), 12.5f, ev.onHorn);
            DrawBtn(sh, tx, tx0 - 106.0f, ty0 + 118.0f, 94.0f, 36.0f, "Turun", CRed(), CCream(), 12.5f, ev.onDismount);
        } else {
            // Floating dynamic Genshin Analog (#joy) - centers wherever the player taps inside its area
            DrawGenshinAnalog(sh, tx, S, hudPreview);

            // Genshin Impact Radial Combat & Action Cluster (#act, #jmp, #runB, #sitB, #snk, #hand)
            Vec2 ac = ActCenter(S) + (hudPreview ? Vec2{0, 0} : actBtnOff);
            float asc = HudSc(S, HW_ACT);
            std::string hid = inv.HeldId();
            GLuint actTex = hid.empty() ? tx.GetUIIcon("hand")
                          : (hid == "kapak") ? tx.GetUIIcon("axe_btn")
                          : (hid == "beliung") ? tx.GetUIIcon("pick_btn")
                          : (hid == "pedang" || hid == "pedangB") ? tx.GetUIIcon("sword_btn")
                          : tx.GetIcon(hid);
            float actF = (actHeld || actFlashT > 0.0f) ? std::max(actHeld ? 1.0f : 0.0f, Clamp01(actFlashT / 0.24f)) : 0.0f;
            DrawGenshinCircleBtn(sh, tx, ac.x, ac.y, 44.0f * asc, actTex,
                                 actF > 0.0f ? CBtnGreen(actF) : Vec4{0, 0, 0, 0});

            Vec2 jpc = JmpCenter(S) + (hudPreview ? Vec2{0, 0} : jmpBtnOff);
            float jsc = HudSc(S, HW_JMP);
            float jmpF = (jmpHeld || jmpFlashT > 0.0f) ? std::max(jmpHeld ? 1.0f : 0.0f, Clamp01(jmpFlashT / 0.24f)) : 0.0f;
            DrawGenshinCircleBtn(sh, tx, jpc.x, jpc.y, 32.0f * jsc, tx.GetUIIcon("up"),
                                 jmpF > 0.0f ? CBtnGreen(jmpF) : Vec4{0, 0, 0, 0});

            float rx, ry; RunPos(S, rx, ry);
            float rsc = HudSc(S, HW_RUN);
            Vec4 runGlow = ps.run ? CBtnGreen(1.0f) : (runFlashT > 0.0f ? CBtnGreen(Clamp01(runFlashT / 0.18f) * 0.85f) : Vec4{0, 0, 0, 0});
            DrawGenshinCircleBtn(sh, tx, rx + 26.0f * rsc, ry + 26.0f * rsc, 26.0f * rsc, tx.GetUIIcon("run"), runGlow);

            float sx, sy; SitPos(S, sx, sy);
            float ssc = HudSc(S, HW_SIT);
            Vec4 sitGlow = ps.mountIdx >= 0 ? Vec4{0.82f, 0.24f, 0.20f, 0.78f}
                         : ps.sit ? CBtnGreen(1.0f)
                         : (sitFlashT > 0.0f ? CBtnGreen(Clamp01(sitFlashT / 0.20f) * 0.85f) : Vec4{0, 0, 0, 0});
            DrawGenshinCircleBtn(sh, tx, sx + 26.0f * ssc, sy + 26.0f * ssc, 26.0f * ssc,
                                 tx.GetUIIcon(ps.sit || ps.mountIdx >= 0 ? "stand" : "sit"), sitGlow);

            if (ps.mountIdx < 0 || hudPreview) {
                float snx, sny; SneakPos(S, snx, sny);
                float nsc = HudSc(S, HW_SNK);
                bool activeS = ps.sw ? ps.diving : ps.sneak;
                Vec4 sGlow = activeS ? CBtnGreen(1.0f) : (snkFlashT > 0.0f ? CBtnGreen(Clamp01(snkFlashT / 0.18f) * 0.85f) : Vec4{0, 0, 0, 0});
                DrawGenshinCircleBtn(sh, tx, snx + 24.0f * nsc, sny + 24.0f * nsc, 24.0f * nsc,
                                     tx.GetUIIcon(ps.sw ? "dive" : "sneak"), sGlow);
            }
            // Floating Genshin Impact Interaction Prompt Pill (Board Boat, Sleep Tent, Open 3x3, Ride Horse!)
            if (!interactLabel.empty() || hudPreview) {
                Vec2 ic = InteractCenter(S);
                float hndSc = HudSc(S, HW_HAND);
                Vec4 hGlow = handFlashT > 0.0f ? CBtnGreen(Clamp01(handFlashT / 0.24f)) : Vec4{0.88f, 0.68f, 0.24f, 0.42f};
                DrawRect(sh, tx.genshinPill, ic.x - 10.0f * hndSc, ic.y - 18.0f * hndSc, 114.0f * hndSc, 36.0f * hndSc, {1, 1, 1, 1});
                DrawGenshinCircleBtn(sh, tx, ic.x, ic.y, 24.0f * hndSc, tx.GetUIIcon("hand"), hGlow);
                DrawText(sh, tx, hudPreview ? "AKSI" : interactLabel, ic.x + 26.0f * hndSc, ic.y - 5.5f * hndSc, 10.2f * hndSc,
                         handFlashT > 0.0f ? CGreen() : CGGold());
            }

            // Genshin Impact Elemental Skill (E) & Elemental Burst (Q) Medallions!
            if (skillHud || hudPreview) {
                SkillHUDInfo defSkill;
                const SkillHUDInfo& sk = skillHud ? *skillHud : defSkill;

                // 1) Elemental Skill (E) Button (#skill)
                Vec2 ec = SkillCenter(S);
                float esc = HudSc(S, HW_SKILL);
                float er = 28.0f * esc;
                bool eCd = sk.skillCd > 0.02f;
                Vec4 eCol = sk.accentCol;
                Vec4 eGlow = (sk.skillFlashT > 0.0f)
                    ? Vec4{eCol.x, eCol.y, eCol.z, 0.90f * Clamp01(sk.skillFlashT / 0.35f)}
                    : (eCd ? Vec4{0, 0, 0, 0} : Vec4{eCol.x * 0.65f, eCol.y * 0.65f, eCol.z * 0.65f, 0.34f});
                Vec4 eIconTint = eCd ? Vec4{0.62f, 0.65f, 0.72f, 0.80f} : Vec4{0.94f + eCol.x*0.06f, 0.94f + eCol.y*0.06f, 0.94f + eCol.z*0.06f, 1.0f};
                DrawGenshinCircleBtn(sh, tx, ec.x, ec.y, er, tx.GetUIIcon(sk.skillIcon), eGlow, eIconTint);
                if (eCd) {
                    float frac = Clamp01(sk.skillCd / std::max(0.5f, sk.skillMaxCd));
                    DrawRectSweep(sh, tx.circle, ec.x - er * 0.80f, ec.y - er * 0.80f, er * 1.60f, er * 1.60f,
                                  {0.02f, 0.03f, 0.06f, 0.72f}, frac);
                    char ebuf[16];
                    if (sk.skillCd >= 1.5f) std::snprintf(ebuf, sizeof(ebuf), "%d", int(std::ceil(sk.skillCd)));
                    else std::snprintf(ebuf, sizeof(ebuf), "%.1f", sk.skillCd);
                    DrawText(sh, tx, ebuf, ec.x, ec.y - 6.5f * esc, 12.0f * esc, CCream(), 1);
                }
                DrawBox(sh, tx, ec.x + er * 0.42f, ec.y - er * 1.02f, 15.0f * esc, 14.0f * esc, {0.06f, 0.08f, 0.14f, 0.90f}, eCol);
                DrawText(sh, tx, "E", ec.x + er * 0.42f + 7.5f * esc, ec.y - er * 1.02f + 1.5f * esc, 9.2f * esc, CGGold(), 1);

                // 2) Elemental Burst (Q / Ulti) Button (#burst)
                Vec2 qc = BurstCenter(S);
                float qsc = HudSc(S, HW_BURST);
                float qr = 32.0f * qsc;
                bool qCd = sk.burstCd > 0.02f;
                float enNorm = ps.creative ? 1.0f : Clamp01(sk.energy / 100.0f);
                bool qReady = !qCd && (enNorm >= 0.995f);

                if (qReady) {
                    float pulse = 0.78f + 0.22f * std::sin(gameT * 5.2f);
                    DrawRect(sh, tx.circleSoft, qc.x - qr * 1.38f, qc.y - qr * 1.38f, qr * 2.76f, qr * 2.76f,
                             {eCol.x, eCol.y, eCol.z, 0.48f * pulse});
                }
                Vec4 qGlow = (sk.burstFlashT > 0.0f || sk.burstReadyFlashT > 0.0f)
                    ? Vec4{1.0f, 0.92f, 0.56f, 0.90f * std::max(Clamp01(sk.burstFlashT / 0.55f), Clamp01(sk.burstReadyFlashT / 0.85f))}
                    : (qReady ? Vec4{eCol.x, eCol.y, eCol.z, 0.42f} : Vec4{0, 0, 0, 0});
                Vec4 qIconTint = qReady ? Vec4{1.0f, 1.0f, 0.96f, 1.0f} : Vec4{0.58f, 0.62f, 0.68f, 0.72f};
                DrawGenshinCircleBtn(sh, tx, qc.x, qc.y, qr, tx.GetUIIcon(sk.burstIcon), qGlow, qIconTint);

                // 360-deg Elemental Energy Progress Ring around rim
                if (enNorm > 0.01f) {
                    Vec4 ringCol = qReady ? Vec4{eCol.x * 0.7f + 0.3f, eCol.y * 0.7f + 0.3f, eCol.z * 0.7f + 0.3f, 0.96f}
                                          : Vec4{eCol.x, eCol.y, eCol.z, 0.78f};
                    DrawRectSweep(sh, tx.circle, qc.x - qr * 0.96f, qc.y - qr * 0.96f, qr * 1.92f, qr * 1.92f, ringCol, -enNorm);
                }
                if (qCd) {
                    float frac = Clamp01(sk.burstCd / std::max(1.0f, sk.burstMaxCd));
                    DrawRectSweep(sh, tx.circle, qc.x - qr * 0.80f, qc.y - qr * 0.80f, qr * 1.60f, qr * 1.60f,
                                  {0.02f, 0.03f, 0.06f, 0.74f}, frac);
                    DrawText(sh, tx, std::to_string(int(std::ceil(sk.burstCd))), qc.x, qc.y - 7.5f * qsc, 13.0f * qsc, CCream(), 1);
                } else if (!qReady && !hudPreview) {
                    DrawText(sh, tx, std::to_string(int(std::floor(sk.energy))) + "%", qc.x, qc.y + qr * 0.36f, 8.6f * qsc, CCream(), 1);
                }
                DrawBox(sh, tx, qc.x + qr * 0.44f, qc.y - qr * 1.02f, 16.0f * qsc, 14.0f * qsc, {0.06f, 0.08f, 0.14f, 0.90f}, qReady ? CGold() : eCol);
                DrawText(sh, tx, "Q", qc.x + qr * 0.44f + 8.0f * qsc, qc.y - qr * 1.02f + 1.5f * qsc, 9.2f * qsc, qReady ? CGold() : CGGold(), 1);
            }
        }

        // Fishing & Grill HUD ("99 Nights" Oscillating Needle-Tap Bar!)
        if (!hudPreview && fishing.state != FishingSystem::State::Idle && !fishing.infoText.empty() && !fishing.fightActive) {
            float iw = 320.0f, ix = (virtW - iw) * 0.5f, iy = safeT + 56.0f;
            DrawBox(sh, tx, ix, iy, iw, 28.0f, {0.14f,0.07f,0.03f,0.88f}, CGold());
            DrawText(sh, tx, fishing.infoText, virtW * 0.5f, iy + 6.0f, 12.5f, CCream(), 1);
        }
        if (!hudPreview && fishing.fightActive) {
            float pw = 360.0f, px = (virtW - pw) * 0.5f, py = safeT + 56.0f;
            Vec4 flashBorder = fishing.feedbackT > 0.0f
                ? (fishing.hitFeedback > 0 ? CGreen() : CRed()) : CGold();
            DrawBox(sh, tx, px, py, pw, 102.0f, {0.14f,0.07f,0.03f,0.92f}, flashBorder);
            DrawText(sh, tx, fishing.fishName, px + 12.0f, py + 7.0f, 13.0f, CGold());
            char db[24]; std::snprintf(db, sizeof(db), "%.1fm", fishing.distance);
            DrawText(sh, tx, db, px + pw - 12.0f, py + 7.0f, 12.0f, CCream(), 2);

            // Oscillating Needle Track Bar
            float bx0 = px + 14.0f, bw = pw - 28.0f, by0 = py + 29.0f, bh = 24.0f;
            DrawBox(sh, tx, bx0, by0, bw, bh, HexColor(0x281307), CSlot());
            float z0 = bx0 + bw * Clamp01(fishing.zoneStart);
            float z1 = bx0 + bw * Clamp01(fishing.zoneEnd);
            DrawRect(sh, tx.white, z0, by0 + 2.0f, std::max(4.0f, z1 - z0), bh - 4.0f, HexColor(0x289948));
            float zMid = (z0 + z1) * 0.5f, zCore = std::max(6.0f, (z1 - z0) * 0.36f);
            DrawRect(sh, tx.white, zMid - zCore * 0.5f, by0 + 2.0f, zCore, bh - 4.0f, CGold());
            bool inZone = (fishing.needlePos >= fishing.zoneStart - 0.028f && fishing.needlePos <= fishing.zoneEnd + 0.028f);
            float nx = bx0 + bw * Clamp01(fishing.needlePos);
            DrawRect(sh, tx.white, nx - 4.0f, by0 - 3.0f, 8.0f, bh + 6.0f, inZone ? HexColor(0xaaff88) : CCream());
            DrawRect(sh, tx.white, nx - 1.5f, by0 - 4.0f, 3.0f, bh + 8.0f, HexColor(0x180b04));

            // Dual Bottom Gauges: Catch Progress + Tension
            float gw = (bw - 12.0f) * 0.5f;
            DrawText(sh, tx, "TARIKAN", bx0, py + 58.0f, 10.0f, CGreen());
            DrawBox(sh, tx, bx0, py + 71.0f, gw, 10.0f, HexColor(0x281307), CSlot());
            DrawRect(sh, tx.white, bx0, py + 71.0f, gw * Clamp01(fishing.catchProgress), 10.0f, HexColor(0x52d669));

            DrawText(sh, tx, "TEGANG", bx0 + gw + 12.0f, py + 58.0f, 10.0f, fishing.tension > 0.72f ? CRed() : CAmber());
            DrawBox(sh, tx, bx0 + gw + 12.0f, py + 71.0f, gw, 10.0f, HexColor(0x281307), CSlot());
            DrawRect(sh, tx.white, bx0 + gw + 12.0f, py + 71.0f, gw * Clamp01(fishing.tension), 10.0f, fishing.tension > 0.72f ? CRed() : CAmber());

            DrawText(sh, tx, fishing.feedbackT > 0.0f ? fishing.infoText : fishing.directionText,
                     virtW * 0.5f, py + 84.0f, 11.2f, inZone ? CGreen() : CCream(), 1);

            // Big Right-Hand 99-Nights "TARIK!" Tap Button
            float tapX = virtW - safeR - 126.0f, tapY = virtH - safeB - 126.0f;
            DrawBox(sh, tx, tapX, tapY, 102.0f, 102.0f, inZone ? CGreen() : CAmber(), CGold(), true);
            DrawRect(sh, tx.GetUIIcon("fish_btn"), tapX + 29.0f, tapY + 14.0f, 44.0f, 44.0f, {1,1,1,1});
            DrawText(sh, tx, "TARIK!", tapX + 51.0f, tapY + 64.0f, 15.0f, CDark(), 1);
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

        // Spyglass Scope Aperture & Bow Aiming Reticle Overlays
        if (!hudPreview && hudSpyglass) {
            float cx = virtW * 0.5f, cy = virtH * 0.5f, R = virtH * 0.43f;
            const int kStrips = 36;
            float dyStrip = virtH / float(kStrips);
            Vec4 maskCol{0.02f, 0.015f, 0.01f, 0.92f};
            Vec4 rimCol{0.85f, 0.65f, 0.25f, 0.78f};
            for (int s = 0; s < kStrips; ++s) {
                float y0 = s * dyStrip, ym = y0 + dyStrip * 0.5f - cy;
                float r2 = R * R - ym * ym;
                if (r2 <= 0.0f) {
                    DrawRect(sh, tx.white, 0.0f, y0, virtW, dyStrip + 0.6f, maskCol);
                } else {
                    float hw = std::sqrt(r2);
                    if (cx - hw > 0.0f) DrawRect(sh, tx.white, 0.0f, y0, cx - hw, dyStrip + 0.6f, maskCol);
                    if (cx + hw < virtW) DrawRect(sh, tx.white, cx + hw, y0, virtW - (cx + hw), dyStrip + 0.6f, maskCol);
                    DrawRect(sh, tx.white, cx - hw - 3.0f, y0, 3.0f, dyStrip + 0.6f, rimCol);
                    DrawRect(sh, tx.white, cx + hw, y0, 3.0f, dyStrip + 0.6f, rimCol);
                }
            }
            DrawRect(sh, tx.white, cx - 20.0f, cy - 1.0f, 12.0f, 2.0f, {0.98f, 0.85f, 0.45f, 0.85f});
            DrawRect(sh, tx.white, cx + 8.0f, cy - 1.0f, 12.0f, 2.0f, {0.98f, 0.85f, 0.45f, 0.85f});
            DrawRect(sh, tx.white, cx - 1.0f, cy - 20.0f, 2.0f, 12.0f, {0.98f, 0.85f, 0.45f, 0.85f});
            DrawRect(sh, tx.white, cx - 1.0f, cy + 8.0f, 2.0f, 12.0f, {0.98f, 0.85f, 0.45f, 0.85f});
            DrawText(sh, tx, "TEROPONG 4.0x · GESER BIDIK", cx, cy + R - 20.0f, 11.5f, CGold(), 1);
        } else if (!hudPreview && (hudBowDrawing || inv.HeldId() == "busur" || inv.HeldId() == "crossbow" || inv.HeldId() == "teropong") && !fishing.fightActive && !fishing.grillActive) {
            float cx = virtW * 0.5f, cy = virtH * 0.5f;
            bool isCb = (inv.HeldId() == "crossbow");
            float gap = hudBowDrawing ? Lerp(22.0f, 4.0f, hudBowCharge) : 14.0f;
            Vec4 rc = (hudBowDrawing && hudBowCharge > 0.72f) ? CGreen() : (isCb ? HexColor(0x68eaff) : CGold());
            DrawRect(sh, tx.white, cx - 2.0f, cy - 2.0f, 4.0f, 4.0f, CCream());
            DrawRect(sh, tx.white, cx - gap - 9.0f, cy - 1.0f, 9.0f, 2.0f, rc);
            DrawRect(sh, tx.white, cx + gap, cy - 1.0f, 9.0f, 2.0f, rc);
            DrawRect(sh, tx.white, cx - 1.0f, cy - gap - 9.0f, 2.0f, 9.0f, rc);
            DrawRect(sh, tx.white, cx - 1.0f, cy + gap, 2.0f, 9.0f, rc);
            if (hudBowDrawing) {
                float bw = 88.0f;
                DrawBox(sh, tx, cx - bw * 0.5f, cy + 32.0f, bw, 8.0f, CSlot(), CPanel());
                DrawRect(sh, tx.rounded, cx - bw * 0.5f, cy + 32.0f, bw * Clamp01(hudBowCharge), 8.0f, hudBowCharge > 0.72f ? CGreen() : rc);
            }
        }
        // Crisp Hit-Confirmation Crosshair X-Marker when projectile/strike connects!
        if (!hudPreview && hitMarkerT > 0.0f && !fishing.fightActive && !fishing.grillActive) {
            float cx = virtW * 0.5f, cy = virtH * 0.5f;
            float u = Clamp01(hitMarkerT / 0.28f);
            float r0 = Lerp(12.0f, 6.0f, u), r1 = r0 + 7.5f;
            Vec4 hc = hitMarkerCrit ? Vec4{0.42f, 0.96f, 1.0f, u} : Vec4{1.0f, 0.36f, 0.16f, u};
            auto drawDiag = [&](float sx, float sy) {
                for (int k = 0; k < 5; ++k) {
                    float t = Lerp(r0, r1, k / 4.0f);
                    DrawRect(sh, tx.white, cx + sx * t - 1.5f, cy + sy * t - 1.5f, 3.0f, 3.0f, hc);
                }
            };
            drawDiag(-1, -1); drawDiag(1, -1); drawDiag(-1, 1); drawDiag(1, 1);
        }
    }

    void RenderMainMenu(const ShaderBank& sh, const TextureBank& tx, bool hasCont, const SettingsData& /*S*/) {
        // Cardless Left-Aligned Yellow-Bluish Menu over Live 3D Snowy Campsite Scene!
        float logoW = 216.0f, logoH = 98.0f;
        float logoX = safeL + 22.0f, logoY = safeT + 10.0f;
        if (tx.circleSoft) {
            DrawRect(sh, tx.circleSoft, logoX - 24.0f, logoY - 12.0f, logoW + 48.0f, logoH + 24.0f, {0.20f, 0.52f, 0.88f, 0.22f});
        }
        DrawRect(sh, tx.GetUIIcon("logo"), logoX, logoY, logoW, logoH, {1.0f, 1.0f, 1.0f, 1.0f});

        float btnX = safeL + 24.0f, btnW = 216.0f;
        float topY = std::max(safeT + 116.0f, virtH * 0.295f);
        float availH = (virtH - safeB - 14.0f) - topY;
        float stepY = std::min(39.0f, availH / 7.0f);
        float bh = std::max(30.0f, stepY - 6.0f);

        DrawBtn(sh, tx, btnX, topY + stepY * 0, btnW, bh, "Lanjutkan Terakhir", hasCont ? CGreen() : CSlot(), CCream(), 13.5f, [&]() {
            if (!hasCont) return;
            auto list = SaveSys::LoadIndex();
            if (!list.empty() && ev.onContinueWorld) ev.onContinueWorld(list[0].id);
        });
        DrawBtn(sh, tx, btnX, topY + stepY * 1, btnW, bh, "+ Buat Dunia Baru", CGold(), CCream(), 13.5f, [&]() {
            nwGender = 0;
            if (nwPlayer == "Woman" || nwPlayer == "Girl" || nwPlayer == "Boy") nwPlayer = "Man";
            screen = Screen::NewWorld;
        });
        DrawBtn(sh, tx, btnX, topY + stepY * 2, btnW, bh, "Daftar Dunia", CPanel(), CCream(), 13.5f, [&]() { scrollY = 0; worldListDirty = true; screen = Screen::WorldList; });
        DrawBtn(sh, tx, btnX, topY + stepY * 3, btnW, bh, "Pengaturan", CPanel(), CCream(), 13.5f, [&]() { returnFromSub = Screen::MainMenu; scrollY = 0; screen = Screen::Settings; });
        DrawBtn(sh, tx, btnX, topY + stepY * 4, btnW, bh, "Panduan Bermain", CPanel(), CCream(), 13.5f, [&]() { returnFromSub = Screen::MainMenu; scrollY = 0; screen = Screen::Help; });
        DrawBtn(sh, tx, btnX, topY + stepY * 5, btnW, bh, "Kredit", CPanel(), CCream(), 13.5f, [&]() { returnFromSub = Screen::MainMenu; scrollY = 0; screen = Screen::Credits; });
        DrawBtn(sh, tx, btnX, topY + stepY * 6, btnW, bh, "Keluar", CRed(), CCream(), 13.5f, ev.onQuit);

        // Top-right clean survivor badge (no card framing menu buttons)
        float cx = virtW - safeR - 184.0f, cy = safeT + 14.0f;
        DrawRect(sh, tx.genshinPill, cx, cy, 170.0f, 32.0f, {1, 1, 1, 0.92f});
        DrawText(sh, tx, "KARAKTER: MAN", cx + 85.0f, cy + 8.5f, 11.2f, CGGold(), 1);

        // Bottom-right Main Menu Creator Credit watermark ("Dibuat oleh NanasMuda")
        float crX = virtW - safeR - 18.0f, crY = virtH - safeB - 38.0f;
        DrawText(sh, tx, "Dibuat oleh NanasMuda", crX, crY, 13.0f, CGold(), 2);
        DrawText(sh, tx, "adnan-ferdiansyah.my.id · TikTok @nanasofc", crX, crY + 17.0f, 9.8f, {0.82f, 0.93f, 1.0f, 0.88f}, 2);
    }

    void RenderHeader(const ShaderBank& sh, const TextureBank& tx, float x, float y, float w, const std::string& title, std::function<void()> onClose) {
        DrawText(sh, tx, title, x + w * 0.5f, y + 14, 16.5f, CGold(), 1);
        DrawRect(sh, tx.white, x + 20, y + 40, w - 40, 1.5f, {0.93f, 0.80f, 0.42f, 0.55f});
        DrawBtn(sh, tx, x + w - 46, y + 8, 32, 30, "X", CRed(), CCream(), 13.5f, std::move(onClose));
    }

    void RenderNewWorld(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.02f, 0.05f, 0.11f, 0.72f});
        float w = 500, h = std::min(404.0f, virtH - 12.0f), x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        RenderHeader(sh, tx, x, y, w, "DUNIA BARU LOSTBOY", [&]() { screen = Screen::MainMenu; });

        DrawText(sh, tx, "Nama Dunia:", x + 20, y + 58, 13.5f, CCream());
        DrawBtn(sh, tx, x + 195, y + 52, 285, 29, nwWorld, CPanel(), CCream(), 13.0f, [&]() { if (ev.onPromptText) ev.onPromptText(1, "Nama Dunia", nwWorld); });

        DrawText(sh, tx, "Nama Karakter:", x + 20, y + 93, 13.5f, CCream());
        DrawBtn(sh, tx, x + 195, y + 87, 285, 29, nwPlayer, CPanel(), CCream(), 13.0f, [&]() { if (ev.onPromptText) ev.onPromptText(2, "Nama Karakter", nwPlayer); });

        DrawText(sh, tx, "Mode Permainan:", x + 20, y + 128, 13.5f, CCream());
        DrawBtn(sh, tx, x + 195, y + 122, 68, 29, "Story 77H", nwMode == 0 ? CGreen() : CPanel(), CCream(), 10.4f, [&]() { nwMode = 0; });
        DrawBtn(sh, tx, x + 266, y + 122, 74, 29, "Tester", nwMode == 3 ? HexColor(0x7c36a8) : CPanel(), CCream(), 10.8f, [&]() { nwMode = 3; });
        DrawBtn(sh, tx, x + 343, y + 122, 66, 29, "Klasik", nwMode == 2 ? CGAqua() : CPanel(), CCream(), 10.8f, [&]() { nwMode = 2; });
        DrawBtn(sh, tx, x + 412, y + 122, 68, 29, "Kreatif", nwMode == 1 ? CGold() : CPanel(), CCream(), 10.8f, [&]() { nwMode = 1; });
        DrawText(sh, tx, nwMode == 1 ? "Kebal serangan/lapar & bebas ambil semua item!"
                       : (nwMode == 2 ? "Survival bebas tanpa progres cerita 77 hari."
                       : (nwMode == 3 ? "Tester Story: Bisa lompat Hari 1-77, atur waktu, & uji Boss Ratu!"
                                      : "Story 77 Hari: Siang aman, malam monster, Boss Ratu Day 77!")),
                 x + 195, y + 156, 9.8f, nwMode == 1 ? CGold() : (nwMode == 3 ? HexColor(0xe6b8ff) : HexColor(0xbcd6ef)));

        DrawText(sh, tx, "Kesulitan:", x + 20, y + 181, 13.5f, CCream());
        const char* diffs[3] = {"Mudah", "Normal", "Sulit"};
        for (int i = 0; i < 3; ++i) {
            DrawBtn(sh, tx, x + 195 + i * 97, y + 175, 91, 29, diffs[i], nwDiff == i ? CGold() : CPanel(), CCream(), 12.5f, [&, i]() { nwDiff = i; });
        }

        DrawText(sh, tx, "Siang/Malam:", x + 20, y + 216, 13.5f, CCream());
        DrawBtn(sh, tx, x + 342, y + 210, 138, 29, nwDC ? "Aktif" : "Mati", nwDC ? CGold() : CPanel(), CCream(), 13.0f, [&]() { nwDC = !nwDC; });

        DrawText(sh, tx, "Perubahan Cuaca:", x + 20, y + 251, 13.5f, CCream());
        DrawBtn(sh, tx, x + 342, y + 245, 138, 29, nwWC ? "Aktif" : "Mati", nwWC ? CGold() : CPanel(), CCream(), 13.0f, [&]() { nwWC = !nwWC; });

        DrawText(sh, tx, "Seed (opsional):", x + 20, y + 286, 13.5f, CCream());
        DrawBtn(sh, tx, x + 195, y + 280, 285, 29, nwSeed.empty() ? "(Acak)" : nwSeed, CPanel(), CCream(), 13.0f, [&]() { if (ev.onPromptText) ev.onPromptText(3, "Seed Dunia", nwSeed); });

        DrawBtn(sh, tx, x + 130, y + h - 54.0f, 240, 42, "Mulai Main", CGold(), CCream(), 16, [&]() {
            screen = Screen::Playing;
            if (ev.onStartNew) ev.onStartNew(nwWorld, nwPlayer, nwDiff, nwMode, nwDC, nwWC, nwSeed, 0);
        });
    }

    void BeginScroll(float x, float y, float w, float h) {
        inScrollBuild = true;
        scrollClipY0 = y;
        scrollClipY1 = y + h;
        int sx = int(x * uiScale);
        int sw = int(w * uiScale);
        int sh = int(h * uiScale);
        int sy = pxH - int((y + h) * uiScale);
        glEnable(GL_SCISSOR_TEST);
        glScissor(std::max(0, sx), std::max(0, sy), std::max(1, sw), std::max(1, sh));
    }
    void EndScroll() {
        inScrollBuild = false;
        glDisable(GL_SCISSOR_TEST);
    }
    void DrawScrollBar(const ShaderBank& sh, const TextureBank& tx, float x, float y, float h) const {
        if (maxScroll <= 1.0f) return;
        DrawRect(sh, tx.rounded, x, y, 5.0f, h, {0.1f, 0.06f, 0.03f, 0.72f});
        float frac = Clamp01(h / (h + maxScroll));
        float th = std::max(22.0f, h * frac);
        float u = Clamp01(scrollY / std::max(1.0f, maxScroll));
        float ty = y + (h - th) * u;
        DrawRect(sh, tx.rounded, x, ty, 5.0f, th, CGold());
    }

    void RenderWorldList(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.02f, 0.05f, 0.11f, 0.72f});
        float w = std::min(580.0f, virtW - 36.0f), h = std::min(410.0f, virtH - 20.0f), x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        RenderHeader(sh, tx, x, y, w, "DAFTAR DUNIA", [&]() { screen = Screen::MainMenu; });

        if (worldListDirty) {
            cachedWorlds = SaveSys::LoadIndex();
            worldListDirty = false;
        }
        const auto& list = cachedWorlds;
        float bodyY = y + 50, bodyH = h - 108;
        BeginScroll(x + 12, bodyY, w - 24, bodyH);
        const char* diffs[3] = {"Mudah", "Normal", "Sulit"};
        float ry = bodyY + 4 - scrollY;
        if (list.empty()) {
            DrawText(sh, tx, "Belum ada dunia tersimpan.", x + w * 0.5f, ry + 36, 15, CCream(), 1);
            maxScroll = 0;
        } else {
            for (const auto& it : list) {
                if (ry + 58 > bodyY && ry < bodyY + bodyH) {
                    DrawText(sh, tx, it.name, x + 22, ry + 6, 15.0f, CGold());
                    char sub[80];
                    const char* mLabel = (it.mode == 1) ? "Kreatif" : (it.mode == 2 ? "Survival Klasik" : (it.mode == 3 ? "Tester Story" : "Story 77H"));
                    std::snprintf(sub, sizeof(sub), "Hari %d · %s · %s · %s", it.day, mLabel,
                                  diffs[Clamp(float(it.diff), 0, 2) > 1.5f ? 2 : Clamp(float(it.diff), 0, 2) > 0.5f ? 1 : 0], it.playerName.c_str());
                    DrawText(sh, tx, sub, x + 22, ry + 30, 12.2f, {0.82f, 0.92f, 1.0f, 0.92f});
                    std::string id = it.id, nm = it.name;
                    DrawBtn(sh, tx, x + w - 178, ry + 9, 74, 34, "Main", CGold(), CCream(), 13.5f, [&, id]() {
                        screen = Screen::Playing; if (ev.onContinueWorld) ev.onContinueWorld(id);
                    });
                    DrawBtn(sh, tx, x + w - 96, ry + 9, 74, 34, "Hapus", CRed(), CCream(), 13.5f, [&, id, nm]() {
                        AskConfirm("Hapus dunia \"" + nm + "\"?", [&, id]() {
                            if (ev.onDeleteWorld) ev.onDeleteWorld(id);
                            worldListDirty = true;
                        });
                    });
                    DrawRect(sh, tx.white, x + 20, ry + 54, w - 40, 1.0f, {0.93f, 0.80f, 0.42f, 0.22f});
                }
                ry += 60.0f;
            }
            maxScroll = std::max(0.0f, float(list.size()) * 60.0f - bodyH + 10.0f);
        }
        EndScroll();
        DrawScrollBar(sh, tx, x + w - 11, bodyY + 2, bodyH - 4);
        DrawBtn(sh, tx, x + (w - 220) * 0.5f, y + h - 48, 220, 38, "+ Buat Dunia Baru", CGold(), CCream(), 14.5f, [&]() { screen = Screen::NewWorld; });
    }

    void RenderSettings(const ShaderBank& sh, const TextureBank& tx, const SettingsData& S) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.02f, 0.05f, 0.11f, 0.74f});
        float w = std::min(580.0f, virtW - 36.0f), h = std::min(412.0f, virtH - 20.0f), x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        RenderHeader(sh, tx, x, y, w, "PENGATURAN LOSTBOY", [&]() { screen = returnFromSub; });

        sliders.clear();
        float bodyY = y + 50, bodyH = h - 106;
        BeginScroll(x + 12, bodyY, w - 24, bodyH);
        float ry = bodyY + 4 - scrollY;

        auto sec = [&](const char* t) {
            if (ry + 28 > bodyY && ry < bodyY + bodyH) DrawText(sh, tx, t, x + w * 0.5f, ry + 4, 13.5f, CGold(), 1);
            ry += 28.0f;
        };
        auto tog = [&](const char* lbl, bool v, std::function<void()> flip) {
            if (ry + 36 > bodyY && ry < bodyY + bodyH) {
                DrawText(sh, tx, lbl, x + 26, ry + 8, 13.5f, CCream());
                DrawBtn(sh, tx, x + w - 114, ry + 3, 88, 28, v ? "Aktif" : "Mati", v ? CGold() : CSlot(), CCream(), 12.5f, std::move(flip));
                DrawRect(sh, tx.white, x + 22, ry + 35, w - 44, 1.0f, {0.93f, 0.80f, 0.42f, 0.16f});
            }
            ry += 38.0f;
        };
        auto sld = [&](int sid, const char* lbl, float v, float mn, float mx) {
            if (ry + 36 > bodyY && ry < bodyY + bodyH) {
                DrawText(sh, tx, lbl, x + 26, ry + 8, 13.5f, CCream());
                float sx = x + w - 206, sw = 172, sy = ry + 12;
                DrawRect(sh, tx.rounded, sx, sy, sw, 10, {0.06f, 0.15f, 0.25f, 0.90f});
                float u = Clamp01((v - mn) / (mx - mn));
                DrawRect(sh, tx.rounded, sx, sy, sw * u, 10, CGAqua());
                DrawRect(sh, tx.circle, sx + sw * u - 10, sy - 5, 20, 20, CGold());
                sliders.push_back({sid, sx - 10, ry, sw + 20, 34, mn, mx});
                DrawRect(sh, tx.white, x + 22, ry + 35, w - 44, 1.0f, {0.93f, 0.80f, 0.42f, 0.16f});
            }
            ry += 38.0f;
        };
        auto chc = [&](const char* lbl, const char* valTxt, std::function<void()> next) {
            if (ry + 36 > bodyY && ry < bodyY + bodyH) {
                DrawText(sh, tx, lbl, x + 26, ry + 8, 13.5f, CCream());
                DrawBtn(sh, tx, x + w - 168, ry + 3, 142, 28, valTxt, CGold(), CCream(), 12.5f, std::move(next));
                DrawRect(sh, tx.white, x + 22, ry + 35, w - 44, 1.0f, {0.93f, 0.80f, 0.42f, 0.16f});
            }
            ry += 38.0f;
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
        sld(2, "Brightness", S.bright, 0.40f, 1.60f);
        tog("Tampilkan FPS", S.fps, [&, pS]() { pS->fps = !pS->fps; ev.onSaveSettings(); });

        sec("— KONTROL —");
        tog("Mode Kidal", S.left, [&, pS]() { pS->left = !pS->left; ev.onSaveSettings(); });
        sld(3, "Ukuran Joystick", S.joy, 0.7f, 1.5f);
        sld(4, "Kepekaan Kamera", S.sens, 0.5f, 2.0f);
        const char* zooms[4] = {"Jauh", "Normal", "Dekat", "Orang Pertama"};
        chc("Mode / Zoom Kamera", zooms[int(Clamp(std::round(S.zoom), 0, 3))], [&, pS]() { pS->zoom = float((int(std::round(pS->zoom)) + 1) % 4); ev.onSaveSettings(); });
        chc("Tata Letak HUD", "Atur HUD", [&]() { selHudIdx = 0; screen = Screen::HudEdit; });

        sec("— UMUM —");
        tog("Simpan Otomatis", S.autoSave, [&, pS]() { pS->autoSave = !pS->autoSave; ev.onSaveSettings(); });
        tog("Jam & Cuaca", S.clk, [&, pS]() { pS->clk = !pS->clk; ev.onSaveSettings(); });

        maxScroll = std::max(0.0f, (ry + scrollY - bodyY) - bodyH + 12.0f);
        EndScroll();
        DrawScrollBar(sh, tx, x + w - 11, bodyY + 2, bodyH - 4);
        DrawBtn(sh, tx, x + (w - 220) * 0.5f, y + h - 46, 220, 36, "Hapus Semua Dunia", CRed(), CCream(), 13.5f, [&]() {
            AskConfirm("Hapus SEMUA dunia tersimpan? Pengaturan aman.", ev.onDeleteAllWorlds);
        });
    }

    void RenderHelp(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.02f, 0.05f, 0.11f, 0.74f});
        float w = std::min(580.0f, virtW - 36.0f), h = std::min(410.0f, virtH - 20.0f), x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        RenderHeader(sh, tx, x, y, w, "CARA MAIN LOSTBOY", [&]() { screen = returnFromSub; });

        static const std::vector<std::string> lines = {
            "— KONTROL DASAR —",
            "· Gerakkan karakter memakai joystick di kiri layar.",
            "· Geser layar untuk putar kamera, cubit 2 jari untuk zoom.",
            "· Tekan/tahan Aksi untuk menebang, menambang, & memetik.",
            "· Aktifkan Lari untuk lari cepat; Duduk pulihkan tenaga.",
            "",
            "— BERTAHAN HIDUP & TIDUR —",
            "· Jaga Darah, Lapar, Haus, Tenaga, dan Suhu tubuh karakter.",
            "· Kumpulkan kayu, batu, serat lewat menu Tas / Buat.",
            "· Buat Kapak, Beliung, Pedang, Obor, Api Unggun, Tenda, Kapal.",
            "· Nyalakan Api Unggun agar hangat dan bisa membakar ikan.",
            "· Di Story Mode tidur mulai pukul 22:00; di Kreatif/Klasik bebas malam.",
            "",
            "— MEMANCING & KAPAL —",
            "· Pegang pancing menghadap air dalam lalu tekan Aksi.",
            "· Saat SAMBAR, tekan Aksi lagi untuk bertarung.",
            "· Ketuk TARIK! tepat saat jarum berada di zona HIJAU.",
            "· Ketuk tombol Mata di kanan atas untuk mode 1P (Orang Pertama).",
            "· Pegang ikan dekat api unggun untuk memanggang.",
            "· Letakkan Kapal Cruiser di laut lalu naiki; geser GAS & geser kemudi kiri/kanan.",
            "",
            "— JURUS & ULTI (GENSHIN STYLE) —",
            "· Tombol [E] (Jurus Unsur) & [Q] (Ulti) di kanan layar otomatis menyesuaikan senjata yang dipegang!",
            "· Pedang/Obor (PYRO): [E] Tebasan Api · [Q] Gelombang Phoenix Fajar + Infusi Api.",
            "· Tombak Besi (ELECTRO): [E] Terjang Halilintar · [Q] Lompat Plunge Tombak Badai + Petir.",
            "· Busur Panah (CRYO): [E] 5 Panah Es Kipas · [Q] Badai Bintang Jatuh Cryo dari langit.",
            "· Kapak/Beliung (GEO): [E] Banteng & Perisai Zamrud · [Q] Meteor Langit + Stun area!",
            "· Tangan Kosong (ANEMO): [E] Tinju Topan · [Q] Tornado Angin Puyuh (di laut: Hydro Dash).",
            "· Serang musuh & kumpulkan bola energi bercahaya untuk mengisi Ulti Q hingga 100%!",
            "",
            "— PETA, TEROPONG & ITEM BARU —",
            "· Buat Peta Dunia untuk memunculkan tombol Peta di kanan atas.",
            "· Tahan Teropong untuk memperbesar jarak pandang dan mengintip pulau.",
            "· Tahan Busur Panah untuk membidik, lalu lepas untuk menembak Anak Panah.",
            "· Buat Lentera Badai (tahan hujan), Tombak Besi, & Kompas arah pulang.",
            "· Buat Tali dari 3 Serat untuk mengikat beberapa hewan sekaligus sesuai jumlah tali yang dimiliki (tali kembali saat dilepas).",
            "· Buat Kargo Kapal di Meja 3x3 & pasang di belakang kapal untuk mengangkut hingga 4 hewan!",
            "· Buat Kapal Camp di Meja 3x3: kapal markas lengkap dengan Tenda, Meja 3x3, Api Unggun, & support Kargo!",
            "· Obor & Lentera dapat ditaruh bebas di atas dek kapal; Api & Obor padam jika kena air/hujan.",
            "· Kegunaan Daging Busuk (dari Zombie): Umpan ikan besar/Hiu otomatis saat memancing, bahan bakar api unggun, & bahan Obor/Kulit!",
            "· Tekan Lompat di air dekat kapal untuk naik kembali ke dek."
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
        DrawScrollBar(sh, tx, x + w - 11, bodyY + 2, bodyH - 4);
    }

    void RenderCredits(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.02f, 0.05f, 0.11f, 0.76f});
        float w = 460.0f, h = 294.0f, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, {0.05f, 0.09f, 0.17f, 0.92f}, {0.93f, 0.80f, 0.42f, 0.85f});
        RenderHeader(sh, tx, x, y, w, "KREDIT", [&]() { screen = returnFromSub; });

        DrawText(sh, tx, "Dibuat oleh NanasMuda", virtW * 0.5f, y + 64.0f, 20.0f, CGold(), 1);
        DrawText(sh, tx, "LostBoy", virtW * 0.5f, y + 92.0f, 13.5f, CCream(), 1);

        DrawBtn(sh, tx, x + 50.0f, y + 124.0f, w - 100.0f, 38.0f, "Portofolio: adnan-ferdiansyah.my.id", CPanel(), CGAqua(), 13.5f, [&]() {
            if (ev.onOpenUrl) ev.onOpenUrl("https://adnan-ferdiansyah.my.id/");
            ShowFeed("Membuka adnan-ferdiansyah.my.id");
        });
        DrawBtn(sh, tx, x + 50.0f, y + 172.0f, w - 100.0f, 38.0f, "TikTok: @nanasofc", CPanel(), CGGold(), 13.5f, [&]() {
            if (ev.onOpenUrl) ev.onOpenUrl("https://www.tiktok.com/@nanasofc");
            ShowFeed("Membuka TikTok @nanasofc");
        });
        DrawBtn(sh, tx, x + (w - 180.0f) * 0.5f, y + h - 52.0f, 180.0f, 36.0f, "Kembali", CGold(), CCream(), 14.0f, [&]() { screen = returnFromSub; });
    }

    void RenderPause(const ShaderBank& sh, const TextureBank& tx, const std::string& wName) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.02f, 0.05f, 0.11f, 0.72f});
        float w = 340, h = storyTesterMode ? 430.0f : 400.0f, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        RenderHeader(sh, tx, x, y, w, "JEDA · LOSTBOY", [&]() { screen = Screen::Playing; });
        float py = y + 50.0f, step = storyTesterMode ? 42.0f : 46.0f, bh = storyTesterMode ? 36.0f : 38.0f;
        DrawBtn(sh, tx, x + 25, py, 290, bh, "Lanjutkan", CGold(), CCream(), 14.5f, [&]() { screen = Screen::Playing; }); py += step;
        if (storyTesterMode) {
            DrawBtn(sh, tx, x + 25, py, 290, bh, "Tester Story (Hari 1-77)", HexColor(0x7c36a8), CGGold(), 14.0f, [&]() { scrollY = 0; screen = Screen::StoryTester; }); py += step;
        }
        DrawBtn(sh, tx, x + 25, py, 290, bh, "Alur Cerita (77 Hari)", HexColor(0x5b3478), CCream(), 14.0f, [&]() { scrollY = 0; screen = Screen::StoryJournal; }); py += step;
        DrawBtn(sh, tx, x + 25, py, 290, bh, "Simpan Game", CGold(), CCream(), 14.5f, [&]() { if (ev.onSave) ev.onSave(); ShowFeed("Game tersimpan"); }); py += step;
        DrawBtn(sh, tx, x + 25, py, 290, bh, "Pengaturan", CPanel(), CCream(), 14.5f, [&]() { returnFromSub = Screen::Pause; scrollY = 0; screen = Screen::Settings; }); py += step;
        DrawBtn(sh, tx, x + 25, py, 290, bh, "Cara Main", CPanel(), CCream(), 14.5f, [&]() { returnFromSub = Screen::Pause; scrollY = 0; screen = Screen::Help; }); py += step;
        DrawBtn(sh, tx, x + 25, py, 290, bh, "Kembali ke Menu", CPanel(), CCream(), 14.5f, [&]() { if (ev.onSave) ev.onSave(); screen = Screen::MainMenu; if (ev.onBackToMenu) ev.onBackToMenu(); }); py += step;
        DrawBtn(sh, tx, x + 25, py, 290, bh, "Hapus Dunia Ini", CRed(), CCream(), 14.5f, [&, wName]() {
            AskConfirm("Hapus dunia \"" + wName + "\" selamanya?", [&]() { if (ev.onDeleteWorld) ev.onDeleteWorld("__CURRENT__"); screen = Screen::MainMenu; if (ev.onBackToMenu) ev.onBackToMenu(); });
        });
    }

    void RenderStoryJournal(const ShaderBank& sh, const TextureBank& tx, int day, const PlayerState& ps, const StoryHUDInfo* st) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.02f, 0.04f, 0.10f, 0.78f});
        float w = std::min(620.0f, virtW - 28.0f), h = std::min(410.0f, virtH - 18.0f);
        float x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        RenderHeader(sh, tx, x, y, w, "ALUR CERITA · LOSTBOY 77 HARI", [&]() { screen = Screen::Playing; });

        float bodyY = y + 50.0f, bodyH = h - 62.0f;
        BeginScroll(x + 12.0f, bodyY, w - 24.0f, bodyH);
        float ry = bodyY + 4.0f - scrollY;

        if (st && st->storyActive) {
            if (ry + 62 > bodyY && ry < bodyY + bodyH) {
                DrawBox(sh, tx, x + 18, ry, w - 38, 56, {0.10f, 0.12f, 0.20f, 0.90f}, CGold());
                DrawText(sh, tx, "MISI SAAT INI: " + st->questObjective, x + 28, ry + 8, 12.5f, CGold());
                DrawText(sh, tx, st->questDetail, x + 28, ry + 28, 10.8f, CCream());
            }
            ry += 66.0f;
            if (st->landmarksReady && ry + 34 > bodyY && ry < bodyY + bodyH) {
                int dN = int(std::round(std::hypot(st->nestXZ.x - ps.x, st->nestXZ.y - ps.z)));
                int dP = int(std::round(std::hypot(st->prisonXZ.x - ps.x, st->prisonXZ.y - ps.z)));
                char lbuf[96];
                std::snprintf(lbuf, sizeof(lbuf), "Lokasi: Sarang Ratu (%dm) · Penjara Kuno (%dm)", dN, dP);
                DrawText(sh, tx, lbuf, x + 22, ry + 6, 11.5f, CGAqua());
            }
            ry += 32.0f;
        }

        struct Beat { int minDay; const char* title; const char* l1; const char* l2; };
        static const Beat kBeats[6] = {
            {1,  "PROLOG & BAB I: THE AWAKENING (Hari 1-20 · Easy)",
                 "Terdampar sendirian pasca badai. Siang hari aman untuk menebang pohon & membangun tenda.",
                 "Malam ke-1 hingga ke-20 hanya Zombie, Crawler & Runner awal. Hari 20: Raungan dari Sarang Ratu!"},
            {21, "BAB II: THE REPRODUCTION (Hari 21-40 · Medium)",
                 "The Queen bangun dari tidurnya dan melahirkan Runner, Brute bertanduk, serta Screamer!",
                 "Siapkan Pedang Besi, Zirah & periksa getaran Penjara Kuno sebelum Hari ke-41."},
            {41, "BAB III: THE DIVINE PRISON (Hari 41-60 · Hard)",
                 "Segel Penjara Kuno hancur! Shadow Stalker, Flying Horror (kelelawar), & Mutant tersegel bebas.",
                 "Gunakan Busur & Panah untuk menembak musuh terbang dan zirah baja sebelum invasi."},
            {61, "BAB IV: THE INVASION (Hari 61-76 · Very Hard)",
                 "The Queen memanggil seluruh pasukannya termasuk Elite Guardian Kegelapan menyerang tiap malam.",
                 "Bertahan hingga Hari ke-76 dan penuhi HP, lapar, haus, serta amunisi untuk pertempuran terakhir."},
            {77, "BAB V: FINAL BOSS — THE QUEEN (Hari 77)",
                 "The Queen meninggalkan sarangnya menghadapi pemain langsung dalam pertarungan 3 Fase.",
                 "Kalahkan sang Ratu! Cahaya merah naik menjadi suar pemanggil Helikopter Penyelamat!"},
            {78, "EPILOG: PENYELAMATAN PULANG",
                 "Tim evakuasi tiba menembus kegelapan malam menyorot pulau dengan lampu penyelamatan.",
                 "LOSTBOY · 77 DAYS SURVIVED · YOU ARE FINALLY GOING HOME."}
        };

        for (int i = 0; i < 6; ++i) {
            bool unlocked = (i < 5) ? (day >= kBeats[i].minDay) : (st && ((st->storyFlags & 32u) != 0u));
            if (ry + 68 > bodyY && ry < bodyY + bodyH) {
                DrawBox(sh, tx, x + 18, ry, w - 38, 62, unlocked ? HexColor(0x2d170c) : HexColor(0x161214), unlocked ? CAmber() : CSlot());
                DrawText(sh, tx, unlocked ? kBeats[i].title : ("TERKUNCI · TERBUKA HARI KE-" + std::to_string(kBeats[i].minDay)),
                         x + 28, ry + 7, 11.8f, unlocked ? CGold() : HexColor(0x887c70));
                DrawText(sh, tx, unlocked ? kBeats[i].l1 : "Terus bertahan melewati malam untuk membuka bab cerita ini...",
                         x + 28, ry + 25, 10.2f, unlocked ? CCream() : HexColor(0x6e645a));
                if (unlocked) DrawText(sh, tx, kBeats[i].l2, x + 28, ry + 41, 10.0f, HexColor(0xdcc8a0));
            }
            ry += 68.0f;
        }
        maxScroll = std::max(0.0f, (ry + scrollY - bodyY) - bodyH + 14.0f);
        EndScroll();
        DrawScrollBar(sh, tx, x + w - 11.0f, bodyY + 2.0f, bodyH - 4.0f);
    }

    void DrawBeveledSlot(const ShaderBank& sh, const TextureBank& tx, float sx, float sy, float sz,
                         const Slot& sl, const Vec4& bg, const Vec4& bd, const char* ghostIcon,
                         bool locked, std::function<void()> onTap) {
        DrawBox(sh, tx, sx, sy, sz, sz, bg, bd);
        // Classic Minecraft 3D-beveled inner recess
        DrawRect(sh, tx.white, sx + 1.5f, sy + 1.5f, sz - 3.0f, 2.0f, {0, 0, 0, 0.35f});
        DrawRect(sh, tx.white, sx + 1.5f, sy + 1.5f, 2.0f, sz - 3.0f, {0, 0, 0, 0.35f});
        DrawRect(sh, tx.white, sx + 1.5f, sy + sz - 3.5f, sz - 3.0f, 2.0f, {1, 1, 1, 0.14f});
        DrawRect(sh, tx.white, sx + sz - 3.5f, sy + 1.5f, 2.0f, sz - 3.0f, {1, 1, 1, 0.14f});
        if (!sl.empty()) {
            DrawRect(sh, tx.GetIcon(sl.id), sx + 4.0f, sy + 4.0f, sz - 8.0f, sz - 8.0f, {1, 1, 1, locked ? 0.45f : 1.0f});
            if (sl.n > 1) DrawText(sh, tx, std::to_string(sl.n), sx + sz - 3.0f, sy + sz - 15.0f, 11.0f, CCream(), 2);
        } else if (ghostIcon) {
            DrawRect(sh, tx.GetIcon(ghostIcon), sx + 6.0f, sy + 6.0f, sz - 12.0f, sz - 12.0f, {1, 1, 1, locked ? 0.18f : 0.42f});
        }
        if (locked) {
            DrawRect(sh, tx.white, sx + 2.0f, sy + 2.0f, sz - 4.0f, sz - 4.0f, {0.06f, 0.04f, 0.03f, 0.48f});
        }
        if (onTap) PushHit(sx, sy, sz, sz, std::move(onTap));
    }

    void DrawPaperDoll(const ShaderBank& sh, const TextureBank& tx, float x, float y, float w, float h,
                       const PlayerState& ps, const Inventory& inv) const {
        DrawBox(sh, tx, x, y, w, h, HexColor(0x221208), CPanel());
        float cx = x + 42.0f, baseY = y + 26.0f;
        Vec4 skin = HexColor(0xd5a486);
        Vec4 hair = HexColor(0x1e1612);
        Vec4 shirt = HexColor(0x455a3b);
        Vec4 pants = HexColor(0x3f392c);
        Vec4 boot = HexColor(0x231b15);
        Vec4 steel = HexColor(0xc8d2e0), steelDk = HexColor(0x8894a8), goldTrim = HexColor(0xe6be56);

        // Background glow behind character silhouette
        DrawRect(sh, tx.circle, cx - 28.0f, baseY + 6.0f, 56.0f, 96.0f, {0.95f, 0.80f, 0.45f, 0.08f});

        // Legs + Pants / Steel Greaves
        bool hasLegArm = !inv.armor[2].empty();
        bool hasBootArm = !inv.armor[3].empty();
        DrawRect(sh, tx.white, cx - 10.0f, baseY + 62.0f, 9.0f, 26.0f, hasLegArm ? steelDk : pants);
        DrawRect(sh, tx.white, cx + 1.0f,  baseY + 62.0f, 9.0f, 26.0f, hasLegArm ? steelDk : pants);
        if (hasLegArm) {
            DrawRect(sh, tx.white, cx - 10.0f, baseY + 62.0f, 20.0f, 5.0f, steel);
        }
        // Feet / Boots
        DrawRect(sh, tx.white, cx - 11.0f, baseY + 86.0f, 10.0f, 9.0f, hasBootArm ? steel : boot);
        DrawRect(sh, tx.white, cx + 1.0f,  baseY + 86.0f, 10.0f, 9.0f, hasBootArm ? steel : boot);

        // Arms & Shirt / Chestplate
        bool hasChest = !inv.armor[1].empty();
        DrawRect(sh, tx.white, cx - 19.0f, baseY + 26.0f, 8.0f, 28.0f, hasChest ? steelDk : shirt);
        DrawRect(sh, tx.white, cx + 11.0f, baseY + 26.0f, 8.0f, 28.0f, hasChest ? steelDk : shirt);
        DrawRect(sh, tx.white, cx - 19.0f, baseY + 50.0f, 8.0f, 7.0f, skin);
        DrawRect(sh, tx.white, cx + 11.0f, baseY + 50.0f, 8.0f, 7.0f, skin);

        // Held item mini icon next to right hand!
        std::string hid = inv.HeldId();
        if (!hid.empty()) {
            DrawRect(sh, tx.GetIcon(hid), cx + 14.0f, baseY + 38.0f, 18.0f, 18.0f, {1, 1, 1, 1});
        }

        // Torso
        DrawRect(sh, tx.white, cx - 11.0f, baseY + 26.0f, 22.0f, 36.0f, hasChest ? steel : shirt);
        if (hasChest) {
            DrawRect(sh, tx.white, cx - 3.0f, baseY + 34.0f, 6.0f, 10.0f, goldTrim);
            DrawRect(sh, tx.white, cx - 13.0f, baseY + 26.0f, 26.0f, 6.0f, steelDk);
        }
        // Belt
        DrawRect(sh, tx.white, cx - 11.0f, baseY + 56.0f, 22.0f, 5.0f, HexColor(0x2c1b10));
        DrawRect(sh, tx.white, cx - 3.0f,  baseY + 56.0f, 6.0f, 5.0f, CGold());

        // Head + Hair / Helmet
        DrawRect(sh, tx.white, cx - 11.0f, baseY + 4.0f, 22.0f, 22.0f, skin);
        DrawRect(sh, tx.white, cx - 7.0f, baseY + 13.0f, 4.0f, 4.0f, HexColor(0x201814));
        DrawRect(sh, tx.white, cx + 3.0f, baseY + 13.0f, 4.0f, 4.0f, HexColor(0x201814));
        if (!inv.armor[0].empty()) {
            DrawRect(sh, tx.white, cx - 12.0f, baseY + 1.0f, 24.0f, 11.0f, steel);
            DrawRect(sh, tx.white, cx - 12.0f, baseY + 10.0f, 4.0f, 12.0f, steelDk);
            DrawRect(sh, tx.white, cx + 8.0f,  baseY + 10.0f, 4.0f, 12.0f, steelDk);
            DrawRect(sh, tx.white, cx - 2.0f,  baseY + 1.0f, 4.0f, 12.0f, goldTrim);
        } else {
            DrawRect(sh, tx.white, cx - 12.0f, baseY + 2.0f, 24.0f, 9.0f, hair);
        }

        // Right-side Stats inside Paper Doll card
        float sx = x + 78.0f;
        DrawText(sh, tx, "MAN", x + w * 0.5f, y + 6.0f, 13.5f, CGold(), 1);
        DrawRect(sh, tx.GetUIIcon("heart"), sx, y + 32.0f, 14.0f, 14.0f, {1, 1, 1, 1});
        DrawText(sh, tx, std::to_string(int(std::ceil(ps.hp))), sx + 18.0f, y + 32.0f, 12.0f, CCream());
        DrawRect(sh, tx.GetUIIcon("shield"), sx, y + 54.0f, 14.0f, 14.0f, {1, 1, 1, 1});
        DrawText(sh, tx, "+" + std::to_string(inv.TotalDefense()), sx + 18.0f, y + 54.0f, 12.0f, HexColor(0xbad8ff));
        DrawRect(sh, tx.GetUIIcon("hunger"), sx, y + 76.0f, 14.0f, 14.0f, {1, 1, 1, 1});
        DrawText(sh, tx, std::to_string(int(std::ceil(ps.hu))) + "%", sx + 18.0f, y + 76.0f, 12.0f, CAmber());
        char wb[24]; std::snprintf(wb, sizeof(wb), "%.0fkg", inv.BagWeight());
        DrawRect(sh, tx.GetUIIcon("bag"), sx, y + 98.0f, 14.0f, 14.0f, {1, 1, 1, 1});
        DrawText(sh, tx, wb, sx + 18.0f, y + 98.0f, 11.5f, CCream());
    }

    void RenderBagModal(const ShaderBank& sh, const TextureBank& tx, const Inventory& inv, const PlayerState& ps) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0, 0, 0, 0.66f});
        float w = 704.0f, h = std::min(408.0f, virtH - 12.0f);
        float x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        Inventory* pI = editInvPtr;
        auto closeBag = [this]() {
            screen = Screen::Playing;
            if (ev.onCloseBag) ev.onCloseBag();
        };

        // Main Stone + Oak Framed Minecraft Container
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        DrawRect(sh, tx.white, x + 4.0f, y + 40.0f, w - 8.0f, 2.0f, {0, 0, 0, 0.38f});

        // Header Tabs: TAS & BUAT / MEJA KERJA (+ SEMUA ITEM in Creative Mode!) + Weight Pill + Split + Close [X]
        if (!ps.creative) {
            uiCreativeView = false;
            DrawBtn(sh, tx, x + 12.0f, y + 7.0f, 112.0f, 30.0f, "TAS", !uiCraftView ? CGold() : CPanel(), !uiCraftView ? CDark() : CCream(), 13.5f, [&]() {
                uiCraftView = false; scrollY = 0; maxScroll = 0;
            });
            DrawBtn(sh, tx, x + 130.0f, y + 7.0f, 152.0f, 30.0f, craft3x3 ? "MEJA KERJA 3x3" : "BUAT / RESEP",
                    uiCraftView ? CGold() : CPanel(), uiCraftView ? CDark() : CCream(), 13.0f, [&]() {
                uiCraftView = true; scrollY = 0;
            });
            char wb[32]; std::snprintf(wb, sizeof(wb), "%.0f/%.0fkg", inv.BagWeight(), GameData::BagCapacity);
            DrawBox(sh, tx, x + 292.0f, y + 8.0f, 96.0f, 27.0f, CDark(), CSlot());
            DrawText(sh, tx, wb, x + 340.0f, y + 14.0f, 11.5f, inv.BagWeight() > GameData::BagCapacity * 0.85f ? CAmber() : CCream(), 1);
        } else {
            DrawBtn(sh, tx, x + 12.0f, y + 7.0f, 92.0f, 30.0f, "TAS",
                    (!uiCraftView && !uiCreativeView) ? CGold() : CPanel(), (!uiCraftView && !uiCreativeView) ? CDark() : CCream(), 13.0f, [&]() {
                uiCraftView = false; uiCreativeView = false; scrollY = 0; maxScroll = 0;
            });
            DrawBtn(sh, tx, x + 110.0f, y + 7.0f, 122.0f, 30.0f, craft3x3 ? "MEJA 3x3" : "BUAT",
                    (uiCraftView && !uiCreativeView) ? CGold() : CPanel(), (uiCraftView && !uiCreativeView) ? CDark() : CCream(), 12.5f, [&]() {
                uiCraftView = true; uiCreativeView = false; scrollY = 0;
            });
            DrawBtn(sh, tx, x + 238.0f, y + 7.0f, 128.0f, 30.0f, "SEMUA ITEM",
                    uiCreativeView ? CGold() : HexColor(0x2a6a38), uiCreativeView ? CDark() : CCream(), 12.2f, [&]() {
                uiCreativeView = true; uiCraftView = false; scrollY = 0;
            });
            DrawBox(sh, tx, x + 372.0f, y + 8.0f, 88.0f, 27.0f, HexColor(0x3a2a0a), CGold());
            DrawText(sh, tx, "KEBAL MAX", x + 416.0f, y + 14.0f, 11.0f, CGold(), 1);
        }

        const char* spLbls[3] = {"Semua", "1/2", "x1"};
        for (int m = 0; m < 3; ++m) {
            DrawBtn(sh, tx, x + 478.0f + m * 57.0f, y + 7.0f, 53.0f, 29.0f, spLbls[m],
                    mcSplitMode == m ? CAmber() : CPanel(), mcSplitMode == m ? CDark() : CCream(), 11.5f, [&, m]() {
                mcSplitMode = m;
            });
        }
        DrawBtn(sh, tx, x + w - 42.0f, y + 7.0f, 30.0f, 29.0f, "X", CRed(), CCream(), 14.0f, closeBag);

        float topY = y + 46.0f;

        if (uiCreativeView && ps.creative) {
            // === TAB 3: KREATIF SEMUA ITEM KATALOG ===
            const auto& allOrder = GameData::Get().itemOrder;
            float cx0 = x + 14.0f, cw0 = 454.0f, ch0 = 278.0f;
            DrawBox(sh, tx, cx0, topY, cw0, ch0, HexColor(0x221208), CGold());
            BeginScroll(cx0 + 4.0f, topY + 4.0f, cw0 - 12.0f, ch0 - 8.0f);
            float pitch = 53.0f;
            int cols = 8;
            int totalRows = (int(allOrder.size()) + cols - 1) / cols;
            float baseSy = topY + 6.0f - scrollY;
            for (int k = 0; k < int(allOrder.size()); ++k) {
                int r = k / cols, c = k % cols;
                float sx = cx0 + 8.0f + c * pitch;
                float sy = baseSy + r * pitch;
                if (sy + 48.0f > topY && sy < topY + ch0) {
                    const std::string& cid = allOrder[k];
                    bool sel = (cid == selCreativeId);
                    DrawBeveledSlot(sh, tx, sx, sy, 48.0f, Slot{cid, 1}, sel ? HexColor(0x284e22) : CSlot(),
                                    sel ? CGold() : CPanel(), nullptr, false, [&, pI, cid]() {
                        selCreativeId = cid;
                        int amt = (GameData::MaxStack(cid) == 1) ? 1 : 16;
                        if (pI->FreeRoom(cid) > 0) {
                            pI->Add(cid, std::min(amt, pI->FreeRoom(cid)));
                            if (audioPtr) audioPtr->Play("ui");
                            const ItemDef* cd = GameData::Get().FindItem(cid);
                            ShowFeed("+ " + std::to_string(amt) + " " + (cd ? cd->name : cid));
                        } else ShowFeed("Tas penuh!");
                    });
                }
            }
            maxScroll = std::max(0.0f, float(totalRows) * pitch - (ch0 - 12.0f));
            EndScroll();
            DrawScrollBar(sh, tx, cx0 + cw0 - 8.0f, topY + 4.0f, ch0 - 8.0f);

            // Right Action Card for Selected Creative Item
            float ix0 = x + 476.0f, iw0 = 214.0f;
            DrawBox(sh, tx, ix0, topY, iw0, ch0, HexColor(0x26150a), CPanel());
            const ItemDef* selDef = GameData::Get().FindItem(selCreativeId);
            DrawBox(sh, tx, ix0 + 12.0f, topY + 10.0f, 52.0f, 52.0f, CSlot(), CGold());
            DrawRect(sh, tx.GetIcon(selCreativeId), ix0 + 17.0f, topY + 15.0f, 42.0f, 42.0f, {1, 1, 1, 1});
            DrawText(sh, tx, selDef ? selDef->name : selCreativeId, ix0 + 72.0f, topY + 14.0f, 12.5f, CGold());
            std::string cdesc = "Ketuk icon u/ ambil cepat";
            if (selDef && selDef->kind == ItemKind::Armor) cdesc = "Zirah · Def +" + std::to_string(selDef->power);
            else if (selDef && selDef->kind == ItemKind::Tool) cdesc = "Alat/Senjata · Atk " + std::to_string(selDef->power);
            else if (selDef && selDef->kind == ItemKind::Food) cdesc = "Makanan / Minuman";
            else if (selDef && selDef->kind == ItemKind::Put) cdesc = "Bangunan / Benda";
            DrawText(sh, tx, cdesc, ix0 + 72.0f, topY + 34.0f, 10.0f, CCream());

            DrawBtn(sh, tx, ix0 + 12.0f, topY + 74.0f, iw0 - 24.0f, 34.0f, "+1 ke Tas / Hotbar", CGreen(), CDark(), 12.0f, [&, pI, selDef]() {
                if (pI->FreeRoom(selCreativeId) > 0) {
                    pI->Add(selCreativeId, 1);
                    if (audioPtr) audioPtr->Play("ui");
                    ShowFeed("+1 " + (selDef ? selDef->name : selCreativeId));
                } else ShowFeed("Tas penuh!");
            });
            DrawBtn(sh, tx, ix0 + 12.0f, topY + 114.0f, iw0 - 24.0f, 34.0f, "+Ambil 1 Stack (Penuh)", CAmber(), CDark(), 11.5f, [&, pI, selDef]() {
                int amt = (GameData::MaxStack(selCreativeId) == 1) ? 1 : 64;
                int addN = std::min(amt, pI->FreeRoom(selCreativeId));
                if (addN > 0) {
                    pI->Add(selCreativeId, addN);
                    if (audioPtr) audioPtr->Play("ui");
                    ShowFeed("+" + std::to_string(addN) + " " + (selDef ? selDef->name : selCreativeId));
                } else ShowFeed("Tas penuh!");
            });
            DrawBtn(sh, tx, ix0 + 12.0f, topY + 154.0f, iw0 - 24.0f, 34.0f, "Pasang / Pegang Sekarang", HexColor(0x4ba8db), CDark(), 11.5f, [&, pI, selDef, closeBag]() {
                int as = Inventory::ArmorSlotFor(selCreativeId);
                if (as >= 0) {
                    pI->armor[as] = {selCreativeId, 1};
                    pI->dirty = true;
                    if (audioPtr) audioPtr->Play("place");
                    ShowFeed("Dipakai: " + (selDef ? selDef->name : selCreativeId));
                    return;
                }
                int tgt = (pI->held >= 0 && pI->held < Inventory::Hotbar) ? pI->held : 0;
                for (int q = 0; q < Inventory::Hotbar; ++q) if (pI->slots[q].empty()) { tgt = q; break; }
                int cnt = (GameData::MaxStack(selCreativeId) == 1) ? 1 : 64;
                pI->slots[tgt] = {selCreativeId, cnt};
                pI->held = tgt;
                pI->dirty = true;
                if (audioPtr) audioPtr->Play("ui");
                closeBag();
            });
            DrawBtn(sh, tx, ix0 + 12.0f, topY + 234.0f, iw0 - 24.0f, 32.0f, "Kosongkan Semua Tas", CRed(), CCream(), 11.5f, [&, pI]() {
                pI->Clear();
                if (audioPtr) audioPtr->Play("hit");
                ShowFeed("Tas dikosongkan");
            });

            // Bottom Bar inside Creative Catalog: 4 Armor Slots + 1x9 Hotbar
            float botY = topY + 286.0f;
            const char* armKinds[4] = {"helm", "baju", "celana", "sepatu"};
            const char* armGhost[4] = {"slot_helm", "slot_baju", "slot_celana", "slot_sepatu"};
            for (int a = 0; a < 4; ++a) {
                std::string k = armKinds[a];
                DrawBeveledSlot(sh, tx, x + 14.0f + a * 40.0f, botY + 10.0f, 36.0f, inv.armor[a],
                                CSlot(), inv.armor[a].empty() ? CPanel() : CGold(), armGhost[a], false, [&, pI, a, k]() {
                    pI->ClickSlot(pI->armor[a], mcSplitMode, k);
                });
            }
            DrawText(sh, tx, "HOTBAR AKTIF", x + 198.0f, botY - 2.0f, 10.0f, HexColor(0x9fc88a));
            for (int i = 0; i < 9; ++i) {
                float sx = x + 198.0f + i * 54.0f, sy = botY + 10.0f;
                Vec4 bg = (i == inv.held) ? HexColor(0x284e22) : CSlot();
                Vec4 bd = (i == selSlot) ? CGold() : (i == inv.held) ? CGreen() : CPanel();
                DrawBeveledSlot(sh, tx, sx, sy, 42.0f, inv.slots[i], bg, bd, nullptr, false, [&, pI, i]() {
                    selSlot = i; pI->ClickSlot(pI->slots[i], mcSplitMode);
                });
            }
        } else if (!uiCraftView) {
            maxScroll = 0.0f;
            // === TAB 1: SURVIVAL INVENTORY (ARMOR + PAPER DOLL + 2x2 + DETAIL + BAG + HOTBAR) ===

            // Left: 4 Armor Slots (Helm, Baju, Celana, Sepatu)
            const char* armKinds[4] = {"helm", "baju", "celana", "sepatu"};
            const char* armGhost[4] = {"slot_helm", "slot_baju", "slot_celana", "slot_sepatu"};
            for (int a = 0; a < 4; ++a) {
                std::string k = armKinds[a];
                DrawBeveledSlot(sh, tx, x + 14.0f, topY + a * 38.0f, 34.0f, inv.armor[a],
                                CSlot(), inv.armor[a].empty() ? CPanel() : CGold(), armGhost[a], false, [&, pI, a, k]() {
                    pI->ClickSlot(pI->armor[a], mcSplitMode, k);
                });
            }

            // Center-Left: Live 2D Armor Paper Doll Card
            DrawPaperDoll(sh, tx, x + 56.0f, topY, 148.0f, 150.0f, ps, inv);

            // Center: 2x2 Quick Survival Craft Box
            DrawBox(sh, tx, x + 212.0f, topY, 170.0f, 150.0f, HexColor(0x27160b), CPanel());
            DrawText(sh, tx, "BUAT CEPAT 2x2", x + 297.0f, topY + 5.0f, 11.0f, CGold(), 1);
            for (int r = 0; r < 2; ++r) for (int c = 0; c < 2; ++c) {
                int gi = r * 3 + c;
                DrawBeveledSlot(sh, tx, x + 220.0f + c * 42.0f, topY + 24.0f + r * 42.0f, 38.0f,
                                inv.craftGrid[gi], CSlot(), CPanel(), nullptr, false, [&, pI, gi]() {
                    pI->ClickSlot(pI->craftGrid[gi], mcSplitMode);
                });
            }
            DrawText(sh, tx, "▶", x + 306.0f, topY + 54.0f, 15.0f, CGold());
            const Recipe* m2 = inv.MatchCraft(false);
            Slot out2 = m2 ? Slot{m2->id, m2->count} : Slot{};
            DrawBeveledSlot(sh, tx, x + 324.0f, topY + 42.0f, 44.0f, out2,
                            m2 ? HexColor(0x264b20) : CSlot(), m2 ? CGold() : CPanel(), nullptr, false, [&, pI]() {
                std::string f;
                if (pI->TakeCraftOutput(false, false, &f)) { if (audioPtr) audioPtr->Play("craft"); if (!f.empty()) ShowFeed(f); }
                else if (!f.empty()) ShowFeed(f);
            });
            if (m2) {
                DrawBtn(sh, tx, x + 220.0f, topY + 114.0f, 74.0f, 26.0f, "Buat x1", CGreen(), CDark(), 11.0f, [&, pI]() {
                    std::string f;
                    if (pI->TakeCraftOutput(false, false, &f)) { if (audioPtr) audioPtr->Play("craft"); if (!f.empty()) ShowFeed(f); }
                    else if (!f.empty()) ShowFeed(f);
                });
                DrawBtn(sh, tx, x + 298.0f, topY + 114.0f, 74.0f, 26.0f, "Semua", CAmber(), CDark(), 11.0f, [&, pI]() {
                    std::string f;
                    if (pI->TakeCraftOutput(false, true, &f)) { if (audioPtr) audioPtr->Play("craft"); if (!f.empty()) ShowFeed(f); }
                    else if (!f.empty()) ShowFeed(f);
                });
            } else {
                DrawBtn(sh, tx, x + 224.0f, topY + 114.0f, 146.0f, 26.0f, "Bersihkan Grid", CPanel(), CCream(), 11.0f, [&]() {
                    if (ev.onCloseBag) ev.onCloseBag();
                });
            }

            // Right: Detail & Working Actions Card (works for BOTH cursor item OR selected slot!)
            float ix0 = x + 390.0f, iw0 = 300.0f;
            DrawBox(sh, tx, ix0, topY, iw0, 150.0f, HexColor(0x24140a), CPanel());
            const bool hasCur = !inv.cursor.empty();
            const bool hasSel = (selSlot >= 0 && selSlot < Inventory::Size && !inv.slots[selSlot].empty());
            const Slot* inspect = hasCur ? &inv.cursor : (hasSel ? &inv.slots[selSlot] : nullptr);

            if (inspect) {
                const ItemDef* it = GameData::Get().FindItem(inspect->id);
                std::string nm = it ? it->name : inspect->id;
                DrawRect(sh, tx.GetIcon(inspect->id), ix0 + 10.0f, topY + 8.0f, 36.0f, 36.0f, {1, 1, 1, 1});
                DrawText(sh, tx, nm, ix0 + 54.0f, topY + 8.0f, 13.5f, CGold());
                std::string desc = (hasCur ? "[Di Kursor] x" : "x") + std::to_string(inspect->n);
                if (it && it->kind == ItemKind::Armor) desc += " · Def +" + std::to_string(it->power);
                else if (it && it->kind == ItemKind::Tool) desc += " · Atk " + std::to_string(it->power);
                else if (it && it->kind == ItemKind::Food) {
                    if (it->hunger != 0) desc += " · Lapar " + std::string(it->hunger > 0 ? "+" : "") + std::to_string(it->hunger);
                    if (it->thirst != 0) desc += " · Haus " + std::string(it->thirst > 0 ? "+" : "") + std::to_string(it->thirst);
                }
                DrawText(sh, tx, desc, ix0 + 54.0f, topY + 27.0f, 11.0f, CCream());

                float bw = (iw0 - 28.0f) * 0.5f;
                bool isSelHeld = (!hasCur && selSlot >= 0 && selSlot == inv.held);
                const char* quickLbl = (it && it->kind == ItemKind::Armor) ? "Pakai Zirah" : "Pindah Cepat";
                DrawBtn(sh, tx, ix0 + 10.0f, topY + 54.0f, bw, 32.0f, quickLbl, CAmber(), CDark(), 11.5f, [&, pI, hasCur]() {
                    if (!hasCur) {
                        if (selSlot >= 0 && selSlot < Inventory::Size) { pI->QuickEquipOrMove(selSlot); selSlot = -1; }
                        return;
                    }
                    int as = Inventory::ArmorSlotFor(pI->cursor.id);
                    if (as >= 0) {
                        std::swap(pI->armor[as], pI->cursor);
                    } else {
                        int lo = (selSlot >= Inventory::Hotbar) ? 0 : Inventory::Hotbar;
                        int hi = (selSlot >= Inventory::Hotbar) ? Inventory::Hotbar : Inventory::Size;
                        for (int q = lo; q < hi && !pI->cursor.empty(); ++q) {
                            if (!pI->slots[q].empty() && pI->slots[q].id == pI->cursor.id && pI->slots[q].n < GameData::MaxStack(pI->slots[q].id)) {
                                int put = std::min(pI->cursor.n, GameData::MaxStack(pI->slots[q].id) - pI->slots[q].n);
                                pI->slots[q].n += put; pI->cursor.n -= put;
                            }
                        }
                        for (int q = lo; q < hi && !pI->cursor.empty(); ++q) {
                            if (pI->slots[q].empty()) { pI->slots[q] = pI->cursor; pI->cursor = Slot{}; break; }
                        }
                        if (pI->cursor.n <= 0) pI->cursor = Slot{};
                    }
                    pI->dirty = true;
                });

                DrawBtn(sh, tx, ix0 + 18.0f + bw, topY + 54.0f, bw, 32.0f, isSelHeld ? "Lepas Tangan" : "Pegang", CGreen(), CDark(), 11.5f, [&, pI, hasCur, closeBag]() {
                    if (hasCur) {
                        int tgt = (selSlot >= 0 && selSlot < Inventory::Hotbar && pI->slots[selSlot].empty()) ? selSlot : -1;
                        if (tgt < 0) for (int q = 0; q < Inventory::Hotbar; ++q) if (pI->slots[q].empty()) { tgt = q; break; }
                        if (tgt < 0) tgt = (pI->held >= 0 && pI->held < Inventory::Hotbar) ? pI->held : 0;
                        std::swap(pI->slots[tgt], pI->cursor);
                        if (pI->cursor.empty() || tgt >= 0) { pI->held = tgt; }
                        if (pI->cursor.n > 0) pI->Add(pI->cursor.id, pI->cursor.n);
                        pI->cursor = Slot{}; pI->dirty = true;
                    } else if (selSlot >= 0 && selSlot < Inventory::Size && !pI->slots[selSlot].empty()) {
                        if (selSlot < Inventory::Hotbar) {
                            pI->held = (pI->held == selSlot) ? -1 : selSlot;
                        } else {
                            int tgt = -1;
                            for (int q = 0; q < Inventory::Hotbar; ++q) if (pI->slots[q].empty()) { tgt = q; break; }
                            if (tgt < 0) tgt = (pI->held >= 0 && pI->held < Inventory::Hotbar) ? pI->held : 0;
                            std::swap(pI->slots[tgt], pI->slots[selSlot]);
                            pI->held = tgt; pI->dirty = true;
                        }
                    }
                    closeBag();
                });

                bool canEat = (it && it->kind == ItemKind::Food);
                std::string iid = inspect->id;
                if (canEat) {
                    DrawBtn(sh, tx, ix0 + 10.0f, topY + 94.0f, bw, 32.0f, iid == "gelasA" ? "Minum" : "Makan", HexColor(0x52c462), CDark(), 12.0f, [&, iid, nm, pI, hasCur, closeBag]() {
                        if (hasCur && !pI->cursor.empty()) {
                            pI->Add(pI->cursor.id, pI->cursor.n);
                            pI->cursor = Slot{};
                            pI->dirty = true;
                        }
                        pI->ReturnCraftGrid();
                        closeBag();
                        if (iid == "gelasA") { if (ev.onEat) ev.onEat(iid); }
                        else AskConfirm("Makan " + nm + "?", [&, iid]() { if (ev.onEat) ev.onEat(iid); });
                    });
                }
                float dropX = canEat ? (ix0 + 18.0f + bw) : (ix0 + 10.0f);
                float dropW = canEat ? bw : (iw0 - 20.0f);
                DrawBtn(sh, tx, dropX, topY + 94.0f, dropW, 32.0f, "Buang 1", CRed(), CCream(), 11.5f, [&, iid, pI, hasCur]() {
                    if (hasCur && !pI->cursor.empty()) {
                        pI->cursor.n -= 1;
                        if (pI->cursor.n <= 0) pI->cursor = Slot{};
                        pI->dirty = true;
                        pI->Add(iid, 1); // balance main.cpp's inv.Remove(id, 1) cleanly!
                    } else if (selSlot >= 0 && selSlot < Inventory::Size && !pI->slots[selSlot].empty()) {
                        // Make sure targeted slot loses the 1 item cleanly if multiple stacks exist
                        if (pI->slots[selSlot].id == iid) {
                            pI->slots[selSlot].n -= 1;
                            if (pI->slots[selSlot].n <= 0) { if (pI->held == selSlot) pI->held = -1; pI->slots[selSlot] = Slot{}; }
                            pI->dirty = true;
                            pI->Add(iid, 1);
                        }
                    }
                    if (ev.onDropOne) ev.onDropOne(iid);
                });
                DrawText(sh, tx, "Ketuk slot lain u/ taruh atau tukar", ix0 + iw0 * 0.5f, topY + 132.0f, 10.0f, HexColor(0xc5b89e), 1);
            } else {
                DrawText(sh, tx, "KETUK BARANG", ix0 + 12.0f, topY + 18.0f, 13.0f, CGold());
                DrawText(sh, tx, "· Angkat & geser ke slot / grid", ix0 + 12.0f, topY + 44.0f, 11.0f, CCream());
                DrawText(sh, tx, "· Pakai tombol Atas (Semua/÷2/x1)", ix0 + 12.0f, topY + 64.0f, 11.0f, CCream());
                DrawText(sh, tx, "· Ketuk 'BUAT' u/ lihat Buku Resep", ix0 + 12.0f, topY + 84.0f, 11.0f, CAmber());
                if (inv.TotalDefense() > 0) {
                    DrawText(sh, tx, "Pertahanan Zirah: +" + std::to_string(inv.TotalDefense()), ix0 + 12.0f, topY + 114.0f, 11.5f, HexColor(0x9fc8ff));
                }
            }

            // Bottom Left: 3x9 Backpack + 1x9 Hotbar (aligned cleanly with gap between bag and hotbar)
            float bagY = y + 200.0f;
            DrawText(sh, tx, "TAS PENYIMPANAN (27 SLOT)", x + 16.0f, bagY, 10.5f, CGold());
            for (int i = 9; i < 36; ++i) {
                int row = (i - 9) / 9, col = (i - 9) % 9;
                float sx = x + 16.0f + col * 48.0f, sy = bagY + 14.0f + row * 43.5f;
                Vec4 bd = (i == selSlot) ? CGold() : CPanel();
                DrawBeveledSlot(sh, tx, sx, sy, 40.5f, inv.slots[i], CSlot(), bd, nullptr, false, [&, pI, i]() {
                    selSlot = i; pI->ClickSlot(pI->slots[i], mcSplitMode);
                });
            }
            float hbY = bagY + 147.0f;
            DrawText(sh, tx, "HOTBAR CEPAT", x + 16.0f, hbY, 10.0f, HexColor(0x9fc88a));
            for (int i = 0; i < 9; ++i) {
                float sx = x + 16.0f + i * 48.0f, sy = hbY + 12.0f;
                Vec4 bg = (i == inv.held) ? HexColor(0x284e22) : CSlot();
                Vec4 bd = (i == selSlot) ? CGold() : (i == inv.held) ? CGreen() : CPanel();
                DrawBeveledSlot(sh, tx, sx, sy, 41.0f, inv.slots[i], bg, bd, nullptr, false, [&, pI, i]() {
                    selSlot = i; pI->ClickSlot(pI->slots[i], mcSplitMode);
                });
            }

            // Bottom Right: Craft & Mode Quick Panel
            float rx = x + 462.0f, ry = y + 216.0f, rw = 228.0f, rh = 180.0f;
            DrawBox(sh, tx, rx, ry, rw, rh, HexColor(0x26150a), CPanel());
            DrawText(sh, tx, "KERAJINAN & INFO", rx + rw * 0.5f, ry + 10.0f, 12.5f, CGold(), 1);
            DrawText(sh, tx, craft3x3 ? "Meja Kerja 3x3 aktif!" : "Mode grid saku 2x2", rx + 12.0f, ry + 34.0f, 11.2f, craft3x3 ? CGreen() : CCream());
            DrawText(sh, tx, "Pasang Zirah Besi di kiri atas", rx + 12.0f, ry + 54.0f, 10.5f, HexColor(0xc5b89e));
            DrawText(sh, tx, "untuk mengurangi serangan!", rx + 12.0f, ry + 70.0f, 10.5f, HexColor(0xc5b89e));
            DrawBtn(sh, tx, rx + 14.0f, ry + 96.0f, rw - 28.0f, 36.0f, "Buka Buku Resep", CAmber(), CDark(), 13.0f, [&]() {
                uiCraftView = true; scrollY = 0;
            });
            DrawBtn(sh, tx, rx + 14.0f, ry + 138.0f, rw - 28.0f, 32.0f, "Rapikan Grid -> Tas", CPanel(), CCream(), 11.5f, [&]() {
                if (ev.onCloseBag) ev.onCloseBag();
            });
        } else {
            // === TAB 2: MINECRAFT BUKU RESEP (LEFT) + 3x3 WORKBENCH & BAG MATERIALS (RIGHT) ===
            float lx = x + 14.0f, lw = 312.0f;
            const char* fltLbl[3] = {"Semua", "Siap Buat", "Alat/Zirah"};
            float fw[3] = {96.0f, 104.0f, 104.0f};
            float fx = lx;
            for (int f = 0; f < 3; ++f) {
                DrawBtn(sh, tx, fx, topY, fw[f], 26.0f, fltLbl[f], recipeFilter == f ? CGold() : CPanel(),
                        recipeFilter == f ? CDark() : CCream(), 11.5f, [&, f]() {
                    recipeFilter = f; scrollY = 0;
                });
                fx += fw[f] + 4.0f;
            }

            // Build filtered recipe list
            std::vector<const Recipe*> list;
            for (const auto& r : GameData::Get().recipes) {
                bool can = inv.CanCraft(r) && (craft3x3 || (r.gw <= 2 && r.gh <= 2));
                const ItemDef* rd = GameData::Get().FindItem(r.id);
                if (recipeFilter == 1 && !can) continue;
                if (recipeFilter == 2 && (!rd || (rd->kind != ItemKind::Tool && rd->kind != ItemKind::Armor && rd->kind != ItemKind::Rod))) continue;
                list.push_back(&r);
            }

            // Scrollable Buku Resep
            float bodyY = topY + 32.0f, bodyH = 216.0f;
            DrawBox(sh, tx, lx, bodyY, lw, bodyH, HexColor(0x221208), CPanel());
            BeginScroll(lx + 4.0f, bodyY + 2.0f, lw - 12.0f, bodyH - 4.0f);
            float ry = bodyY + 5.0f - scrollY;
            if (list.empty()) {
                DrawText(sh, tx, "Tidak ada resep yang cocok.", lx + lw * 0.5f, ry + 70.0f, 12.5f, CCream(), 1);
            }
            for (const Recipe* rp : list) {
                const Recipe& rec = *rp;
                bool fits2 = (rec.gw <= 2 && rec.gh <= 2);
                bool can = inv.CanCraft(rec);
                bool usable = can && (craft3x3 || fits2);
                bool selected = (previewRecipeId == rec.id);
                if (ry + 48.0f > bodyY && ry < bodyY + bodyH) {
                    const ItemDef* res = GameData::Get().FindItem(rec.id);
                    Vec4 rowBg = selected ? HexColor(0x3a4822) : (usable ? HexColor(0x233b1d) : CSlot());
                    Vec4 rowBd = selected ? CGold() : (usable ? CGreen() : CPanel());
                    DrawBox(sh, tx, lx + 8.0f, ry, lw - 22.0f, 46.0f, rowBg, rowBd);
                    DrawRect(sh, tx.GetIcon(rec.id), lx + 13.0f, ry + 7.0f, 32.0f, 32.0f, {1, 1, 1, 1});
                    std::string title = (res ? res->name : rec.id) + (rec.count > 1 ? " x" + std::to_string(rec.count) : "");
                    DrawText(sh, tx, title, lx + 50.0f, ry + 5.0f, 12.0f, CGold());
                    std::string need = fits2 ? "[2x2] " : "[3x3] ";
                    for (size_t k = 0; k < rec.cost.size(); ++k) {
                        const ItemDef* kd = GameData::Get().FindItem(rec.cost[k].first);
                        if (k > 0) need += ", ";
                        need += (kd ? kd->name.substr(0, 6) : rec.cost[k].first) + std::to_string(rec.cost[k].second);
                    }
                    DrawText(sh, tx, need, lx + 50.0f, ry + 24.0f, 10.2f,
                             usable ? CGreen() : (fits2 || craft3x3 ? HexColor(0xff9284) : CAmber()));
                    Recipe copy = rec;
                    PushHit(lx + 8.0f, ry, lw - 22.0f, 46.0f, [&, pI, copy]() {
                        previewRecipeId = copy.id;
                        std::string m;
                        if (pI->AutoFillCraft(copy, craft3x3, &m)) {
                            if (audioPtr) audioPtr->Play("ui");
                            ShowFeed("Pola dimasukkan ke grid");
                        } else if (!m.empty()) {
                            ShowFeed(m);
                        }
                    });
                }
                ry += 50.0f;
            }
            maxScroll = std::max(0.0f, float(list.size()) * 50.0f - bodyH + 12.0f);
            EndScroll();
            DrawScrollBar(sh, tx, lx + lw - 9.0f, bodyY + 4.0f, bodyH - 8.0f);

            // Bottom Left: Ghost Blueprint Pattern Preview Card
            float py0 = bodyY + bodyH + 6.0f;
            DrawBox(sh, tx, lx, py0, lw, 94.0f, HexColor(0x1f1108), CGold());
            const Recipe* prevRec = nullptr;
            for (const auto& r : GameData::Get().recipes) if (r.id == previewRecipeId) { prevRec = &r; break; }
            if (!prevRec && !GameData::Get().recipes.empty()) prevRec = &GameData::Get().recipes[0];
            if (prevRec) {
                for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) {
                    float px = lx + 10.0f + c * 26.0f, py = py0 + 8.0f + r * 26.0f;
                    DrawBox(sh, tx, px, py, 24.0f, 24.0f, CSlot(), CPanel());
                    if (r < prevRec->gh && c < prevRec->gw) {
                        const std::string& tok = prevRec->pattern[r * prevRec->gw + c];
                        if (!tok.empty()) DrawRect(sh, tx.GetIcon(tok), px + 3.0f, py + 3.0f, 18.0f, 18.0f, {1, 1, 1, 0.92f});
                    }
                }
                const ItemDef* pd = GameData::Get().FindItem(prevRec->id);
                DrawText(sh, tx, pd ? pd->name : prevRec->id, lx + 96.0f, py0 + 8.0f, 12.5f, CGold());
                bool fits2 = (prevRec->gw <= 2 && prevRec->gh <= 2);
                bool can = inv.CanCraft(*prevRec);
                std::string stTxt = (!craft3x3 && !fits2) ? "Butuh Meja Kerja 3x3"
                                  : (can ? "Siap! Ketuk daftar di atas u/ isi" : "Bahan di tas kurang");
                DrawText(sh, tx, stTxt, lx + 96.0f, py0 + 30.0f, 10.5f, (can && (craft3x3 || fits2)) ? CGreen() : CAmber());
                DrawBtn(sh, tx, lx + 96.0f, py0 + 54.0f, 150.0f, 30.0f, "Isi Pola ke Grid",
                        (can && (craft3x3 || fits2)) ? CGreen() : CPanel(), (can && (craft3x3 || fits2)) ? CDark() : CCream(), 11.5f, [&, pI, prevRec]() {
                    std::string m;
                    if (pI->AutoFillCraft(*prevRec, craft3x3, &m)) { if (audioPtr) audioPtr->Play("ui"); ShowFeed("Pola dimasukkan!"); }
                    else if (!m.empty()) ShowFeed(m);
                });
                DrawRect(sh, tx.GetIcon(prevRec->id), lx + 258.0f, py0 + 34.0f, 42.0f, 42.0f, {1, 1, 1, 1});
            }

            // Right Side: 3x3 Workbench + Controls + 4x9 Material Picker
            float rx = x + 336.0f, rw = 354.0f;
            DrawBox(sh, tx, rx, topY, rw, 148.0f, HexColor(0x27160b), craft3x3 ? CGold() : CPanel());
            DrawText(sh, tx, craft3x3 ? "MEJA KERJA 3x3 AKTIF" : "GRID KERAJINAN (SAKU 2x2)", rx + 10.0f, topY + 5.0f, 11.5f, CGold());
            for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) {
                int gi = r * 3 + c;
                bool locked = (!craft3x3 && (r >= 2 || c >= 2));
                DrawBeveledSlot(sh, tx, rx + 10.0f + c * 41.0f, topY + 23.0f + r * 41.0f, 38.0f,
                                inv.craftGrid[gi], CSlot(), CPanel(), nullptr, locked, [&, pI, gi, locked]() {
                    if (locked) { ShowFeed("Gunakan Meja Kerja untuk slot 3x3!"); return; }
                    pI->ClickSlot(pI->craftGrid[gi], mcSplitMode);
                });
            }
            DrawText(sh, tx, "▶", rx + 139.0f, topY + 72.0f, 17.0f, CGold());
            const Recipe* mCur = inv.MatchCraft(craft3x3);
            Slot outCur = mCur ? Slot{mCur->id, mCur->count} : Slot{};
            DrawBeveledSlot(sh, tx, rx + 160.0f, topY + 58.0f, 48.0f, outCur,
                            mCur ? HexColor(0x285222) : CSlot(), mCur ? CGold() : CPanel(), nullptr, false, [&, pI]() {
                std::string f;
                if (pI->TakeCraftOutput(craft3x3, false, &f)) { if (audioPtr) audioPtr->Play("craft"); if (!f.empty()) ShowFeed(f); }
                else if (!f.empty()) ShowFeed(f);
            });
            DrawBtn(sh, tx, rx + 220.0f, topY + 24.0f, 122.0f, 34.0f, "BUAT x1",
                    mCur ? CGreen() : CPanel(), mCur ? CDark() : CCream(), 12.5f, [&, pI]() {
                std::string f;
                if (pI->TakeCraftOutput(craft3x3, false, &f)) { if (audioPtr) audioPtr->Play("craft"); if (!f.empty()) ShowFeed(f); }
                else ShowFeed(f.empty() ? "Susun pola bahan dulu!" : f);
            });
            DrawBtn(sh, tx, rx + 220.0f, topY + 64.0f, 122.0f, 34.0f, "BUAT SEMUA",
                    mCur ? CAmber() : CPanel(), mCur ? CDark() : CCream(), 12.0f, [&, pI]() {
                std::string f;
                if (pI->TakeCraftOutput(craft3x3, true, &f)) { if (audioPtr) audioPtr->Play("craft"); if (!f.empty()) ShowFeed(f); }
                else ShowFeed(f.empty() ? "Susun pola bahan dulu!" : f);
            });
            DrawBtn(sh, tx, rx + 220.0f, topY + 104.0f, 122.0f, 32.0f, "Bersihkan Grid",
                    CPanel(), CCream(), 11.5f, [&]() { if (ev.onCloseBag) ev.onCloseBag(); });

            // Bottom Right: Compact 3x9 Backpack + 1x9 Hotbar Material Picker
            float matY = topY + 154.0f;
            DrawText(sh, tx, "STOK TAS & HOTBAR (KETUK TARUH)", rx + 4.0f, matY, 10.5f, CGold());
            for (int i = 9; i < 36; ++i) {
                int row = (i - 9) / 9, col = (i - 9) % 9;
                float sx = rx + 6.0f + col * 38.0f, sy = matY + 15.0f + row * 38.0f;
                Vec4 bd = (i == selSlot) ? CGold() : CPanel();
                DrawBeveledSlot(sh, tx, sx, sy, 35.0f, inv.slots[i], CSlot(), bd, nullptr, false, [&, pI, i]() {
                    selSlot = i; pI->ClickSlot(pI->slots[i], mcSplitMode);
                });
            }
            float mhbY = matY + 134.0f;
            for (int i = 0; i < 9; ++i) {
                float sx = rx + 6.0f + i * 38.0f;
                Vec4 bg = (i == inv.held) ? HexColor(0x284e22) : CSlot();
                Vec4 bd = (i == selSlot) ? CGold() : (i == inv.held) ? CGreen() : CPanel();
                DrawBeveledSlot(sh, tx, sx, mhbY, 35.0f, inv.slots[i], bg, bd, nullptr, false, [&, pI, i]() {
                    selSlot = i; pI->ClickSlot(pI->slots[i], mcSplitMode);
                });
            }
        }

        // Floating Minecraft Item Stack on Touch Cursor
        if (!inv.cursor.empty()) {
            float fx = Clamp(lastPtrPos.x - 19.0f, x, x + w - 40.0f);
            float fy = Clamp(lastPtrPos.y - 44.0f, y, y + h - 40.0f);
            DrawBox(sh, tx, fx, fy, 38.0f, 38.0f, {0.15f, 0.09f, 0.04f, 0.94f}, CGold());
            DrawRect(sh, tx.GetIcon(inv.cursor.id), fx + 4.0f, fy + 4.0f, 30.0f, 30.0f, {1, 1, 1, 1});
            if (inv.cursor.n > 1) DrawText(sh, tx, std::to_string(inv.cursor.n), fx + 35.0f, fy + 24.0f, 11.5f, CGold(), 2);
        }
    }

    void RenderStoryOverlay(const ShaderBank& sh, const TextureBank& tx, const StoryHUDInfo& st) {
        // Cinema letterbox bars top & bottom
        float barH = 44.0f;
        DrawRect(sh, tx.white, 0, 0, virtW, barH, {0.0f, 0.0f, 0.0f, 0.94f});
        DrawRect(sh, tx.white, 0, virtH - barH, virtW, barH, {0.0f, 0.0f, 0.0f, 0.94f});
        DrawText(sh, tx, st.cineTitle, virtW * 0.5f, 12.0f, 15.0f, CGGold(), 1);
        DrawText(sh, tx, st.cineSub,   virtW * 0.5f, virtH - 31.0f, 13.0f, CCream(), 1);
        if (st.canSkipCine) {
            DrawBtn(sh, tx, virtW - safeR - 98.0f, virtH - barH - 36.0f, 84.0f, 28.0f, "Lewati >>",
                    {0.08f, 0.10f, 0.16f, 0.78f}, CGGold(), 12.0f, [&]() { if (ev.onSkipCinematic) ev.onSkipCinematic(); });
        }
    }

    void RenderHouseExploreHUD(const ShaderBank& sh, const TextureBank& tx, const SettingsData& S) {
        // Pure exploration HUD inside Grandpa's House: ONLY Walk analog, Jump, Punch, Camera drag & Skip!
        float ow = std::min(430.0f, virtW - safeL - safeR - 140.0f);
        float ox = (virtW - ow) * 0.5f, oy = safeT + 10.0f;
        DrawBox(sh, tx, ox, oy, ow, 38.0f, {0.06f, 0.08f, 0.14f, 0.80f}, {0.92f, 0.78f, 0.42f, 0.75f});
        DrawText(sh, tx, filmTitle.empty() ? "RUMAH KAKEK" : filmTitle, virtW * 0.5f, oy + 4.5f, 11.2f, CGGold(), 1);
        DrawText(sh, tx, filmSub.empty() ? "Pergi ke dapur untuk memeriksa suara ribut!" : filmSub, virtW * 0.5f, oy + 20.5f, 10.0f, CCream(), 1);

        if (feedTimer > 0.0f && !feedMsg.empty()) {
            DrawText(sh, tx, feedMsg, virtW * 0.5f, oy + 46.0f, 13.5f, CGGold(), 1);
        }

        DrawBtn(sh, tx, virtW - safeR - 108.0f, safeT + 12.0f, 94.0f, 30.0f, "Lewati >>",
                {0.08f, 0.10f, 0.16f, 0.86f}, CGGold(), 12.0f, [&]() { if (ev.onSkipStoryFilm) ev.onSkipStoryFilm(); });

        DrawGenshinAnalog(sh, tx, S, false);

        Vec2 ac = ActCenter(S) + actBtnOff;
        float asc = HudSc(S, HW_ACT);
        float actF = (actHeld || actFlashT > 0.0f) ? std::max(actHeld ? 1.0f : 0.0f, Clamp01(actFlashT / 0.24f)) : 0.0f;
        DrawGenshinCircleBtn(sh, tx, ac.x, ac.y, 44.0f * asc, tx.GetUIIcon("hand"),
                             actF > 0.0f ? CBtnGreen(actF) : Vec4{0, 0, 0, 0});

        Vec2 jpc = JmpCenter(S) + jmpBtnOff;
        float jsc = HudSc(S, HW_JMP);
        float jmpF = (jmpHeld || jmpFlashT > 0.0f) ? std::max(jmpHeld ? 1.0f : 0.0f, Clamp01(jmpFlashT / 0.24f)) : 0.0f;
        DrawGenshinCircleBtn(sh, tx, jpc.x, jpc.y, 32.0f * jsc, tx.GetUIIcon("up"),
                             jmpF > 0.0f ? CBtnGreen(jmpF) : Vec4{0, 0, 0, 0});
    }

    void RenderFilmOverlay(const ShaderBank& sh, const TextureBank& tx) {
        float barH = 48.0f;
        DrawRect(sh, tx.white, 0, 0, virtW, barH, {0.0f, 0.0f, 0.0f, 0.94f});
        DrawRect(sh, tx.white, 0, virtH - barH, virtW, barH, {0.0f, 0.0f, 0.0f, 0.94f});
        DrawText(sh, tx, filmTitle, virtW * 0.5f, 14.0f, 15.0f, CGGold(), 1);
        DrawText(sh, tx, filmSub,   virtW * 0.5f, virtH - 33.0f, 12.8f, CCream(), 1);
        DrawBtn(sh, tx, virtW - safeR - 112.0f, virtH - barH - 38.0f, 96.0f, 30.0f, "Lewati >>",
                {0.08f, 0.10f, 0.16f, 0.85f}, CGGold(), 12.5f, [&]() { if (ev.onSkipStoryFilm) ev.onSkipStoryFilm(); });
    }

    void RenderStoryGuideModal(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.01f, 0.02f, 0.06f, 0.76f});
        float w = std::min(530.0f, virtW - 32.0f), h = 294.0f, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, {0.07f, 0.09f, 0.16f, 0.96f}, CGold());
        DrawText(sh, tx, "PANDUAN STORY MODE · 77 HARI", virtW * 0.5f, y + 18.0f, 16.5f, CGGold(), 1);
        DrawRect(sh, tx.white, x + 24.0f, y + 46.0f, w - 48.0f, 1.5f, {0.93f, 0.78f, 0.40f, 0.45f});
        DrawText(sh, tx, "Kakek tersedot portal dapur ke pulau monster LostBoy!", x + 24.0f, y + 58.0f, 12.2f, HexColor(0xd2ebff));
        DrawText(sh, tx, "1. Siang (Aman): Tebang kayu, buat tenda, zirah, obor & senjata.", x + 24.0f, y + 86.0f, 11.8f, CCream());
        DrawText(sh, tx, "2. Tidur di Story Mode hanya diperbolehkan mulai pukul 22:00 malam.", x + 24.0f, y + 112.0f, 11.8f, CCream());
        DrawText(sh, tx, "3. Malam (Bahaya): Pegang Obor/Lentera — monster takut cahaya!", x + 24.0f, y + 138.0f, 11.8f, CCream());
        DrawText(sh, tx, "4. Bertahan hingga HARI KE-77 & kalahkan MONSTER RATU (The Queen)!", x + 24.0f, y + 164.0f, 11.8f, CGold());
        DrawText(sh, tx, "5. Perut Monster Ratu akan terbelah menjadi PORTAL PULANG!", x + 24.0f, y + 190.0f, 11.8f, HexColor(0xffb4c8));
        DrawBtn(sh, tx, virtW * 0.5f - 105.0f, y + h - 56.0f, 210.0f, 40.0f, "SIAP BERTAHAN!", CGold(), CDark(), 14.5f, [&]() {
            storyGuideOpen = false;
            if (ev.onCloseGuideModal) ev.onCloseGuideModal();
        });
    }

    void RenderStoryTester(const ShaderBank& sh, const TextureBank& tx, const PlayerState& ps, float gameT, int day, const StoryHUDInfo* st) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.02f, 0.03f, 0.09f, 0.80f});
        float w = std::min(610.0f, virtW - 24.0f), h = std::min(410.0f, virtH - 18.0f);
        float x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        RenderHeader(sh, tx, x, y, w, "MODE TESTER STORY · HARI 1-77", [&]() { screen = Screen::Playing; });

        float hr = std::fmod(std::max(0.0f, gameT) * 24.0f + 6.0f, 24.0f);
        int hh = int(hr), mm = std::min(59, int((hr - hh) * 60.0f));
        char hdr[96];
        std::snprintf(hdr, sizeof(hdr), "Hari Aktif: %02d / 77  ·  Jam %02d:%02d  ·  %s",
                      std::max(1, std::min(77, day)), hh, mm,
                      (st && st->dangerNight) ? "MALAM BAHAYA" : "SIANG AMAN");
        DrawText(sh, tx, hdr, virtW * 0.5f, y + 50.0f, 13.0f, CGold(), 1);

        float bodyY = y + 74.0f, bodyH = h - 86.0f;
        BeginScroll(x + 12.0f, bodyY, w - 24.0f, bodyH);
        float ry = bodyY + 4.0f - scrollY;
        float bx0 = x + 20.0f, bw = w - 48.0f;

        if (ry + 36 > bodyY && ry < bodyY + bodyH) {
            DrawText(sh, tx, "Geser Hari (+/-):", bx0, ry + 7.0f, 12.0f, CCream());
            float cw = (bw - 130.0f) / 4.0f;
            DrawBtn(sh, tx, bx0 + 130.0f, ry, cw - 6.0f, 32.0f, "-10 H", CPanel(), CCream(), 12.0f, [&, day]() { if (ev.onTesterJumpDay) ev.onTesterJumpDay(std::max(1, day - 10), -1); });
            DrawBtn(sh, tx, bx0 + 130.0f + cw, ry, cw - 6.0f, 32.0f, "-1 H", CPanel(), CCream(), 12.0f, [&, day]() { if (ev.onTesterJumpDay) ev.onTesterJumpDay(std::max(1, day - 1), -1); });
            DrawBtn(sh, tx, bx0 + 130.0f + cw * 2, ry, cw - 6.0f, 32.0f, "+1 H", CGreen(), CCream(), 12.0f, [&, day]() { if (ev.onTesterJumpDay) ev.onTesterJumpDay(std::min(77, day + 1), -1); });
            DrawBtn(sh, tx, bx0 + 130.0f + cw * 3, ry, cw - 6.0f, 32.0f, "+10 H", CGreen(), CCream(), 12.0f, [&, day]() { if (ev.onTesterJumpDay) ev.onTesterJumpDay(std::min(77, day + 10), -1); });
        }
        ry += 42.0f;

        if (ry + 78 > bodyY && ry < bodyY + bodyH) {
            DrawText(sh, tx, "Loncat Langsung ke Hari Milestone (1-77):", bx0, ry, 12.0f, CGGold());
            static const int kPresets[8] = {1, 10, 20, 21, 41, 61, 76, 77};
            static const char* kNames[8] = {"H1 Awal", "H10", "H20 Raung", "H21 Repro", "H41 Penjara", "H61 Invasi", "H76", "H77 RATU"};
            float pw4 = bw / 4.0f;
            for (int i = 0; i < 8; ++i) {
                int col = i % 4, row = i / 4;
                int td = kPresets[i];
                DrawBtn(sh, tx, bx0 + col * pw4, ry + 20.0f + row * 34.0f, pw4 - 6.0f, 29.0f, kNames[i],
                        td == 77 ? CRed() : (td == day ? CGold() : CPanel()), CCream(), 11.2f,
                        [&, td]() { if (ev.onTesterJumpDay) ev.onTesterJumpDay(td, -1); });
            }
        }
        ry += 94.0f;

        if (ry + 44 > bodyY && ry < bodyY + bodyH) {
            DrawText(sh, tx, "Atur Jam:", bx0, ry + 7.0f, 12.0f, CCream());
            float tw3 = (bw - 90.0f) / 3.0f;
            DrawBtn(sh, tx, bx0 + 90.0f, ry, tw3 - 6.0f, 32.0f, "Pagi (07:00)", CGAqua(), CDark(), 11.2f, [&, day]() { if (ev.onTesterJumpDay) ev.onTesterJumpDay(day, 0); });
            DrawBtn(sh, tx, bx0 + 90.0f + tw3, ry, tw3 - 6.0f, 32.0f, "Senja (18:10)", CAmber(), CDark(), 11.2f, [&, day]() { if (ev.onTesterJumpDay) ev.onTesterJumpDay(day, 1); });
            DrawBtn(sh, tx, bx0 + 90.0f + tw3 * 2, ry, tw3 - 6.0f, 32.0f, "Malam (22:15)", HexColor(0x4b3b8f), CCream(), 11.2f, [&, day]() { if (ev.onTesterJumpDay) ev.onTesterJumpDay(day, 2); });
        }
        ry += 44.0f;

        float bw2 = bw * 0.5f;
        if (ry + 40 > bodyY && ry < bodyY + bodyH) {
            DrawBtn(sh, tx, bx0, ry, bw2 - 6.0f, 34.0f, ps.creative ? "Kebal (God): AKTIF" : "Kebal (God): MATI",
                    ps.creative ? CGold() : CPanel(), CCream(), 12.2f, [&]() { if (ev.onTesterToggleGod) ev.onTesterToggleGod(); });
            DrawBtn(sh, tx, bx0 + bw2, ry, bw2 - 6.0f, 34.0f, "Isi Senjata, Zirah & Obor",
                    CGreen(), CCream(), 12.0f, [&]() { if (ev.onTesterGiveGear) ev.onTesterGiveGear(); });
        }
        ry += 42.0f;

        if (ry + 40 > bodyY && ry < bodyY + bodyH) {
            DrawBtn(sh, tx, bx0, ry, bw2 - 6.0f, 34.0f, "Spawn Monster Ratu",
                    HexColor(0x8e2438), CCream(), 12.2f, [&]() { screen = Screen::Playing; if (ev.onTesterSpawnQueen) ev.onTesterSpawnQueen(); });
            DrawBtn(sh, tx, bx0 + bw2, ry, bw2 - 6.0f, 34.0f, "Kalahkan Ratu (Portal Pulang)",
                    HexColor(0xb24a20), CGGold(), 11.5f, [&]() { screen = Screen::Playing; if (ev.onTesterKillQueen) ev.onTesterKillQueen(); });
        }
        ry += 42.0f;

        if (ry + 40 > bodyY && ry < bodyY + bodyH) {
            DrawBtn(sh, tx, bx0, ry, bw2 - 6.0f, 34.0f, "Teleport -> Sarang Ratu",
                    CPanel(), CCream(), 11.8f, [&]() { screen = Screen::Playing; if (ev.onTesterTpLandmark) ev.onTesterTpLandmark(0); });
            DrawBtn(sh, tx, bx0 + bw2, ry, bw2 - 6.0f, 34.0f, "Teleport -> Penjara Kuno",
                    CPanel(), CCream(), 11.8f, [&]() { screen = Screen::Playing; if (ev.onTesterTpLandmark) ev.onTesterTpLandmark(1); });
        }
        ry += 42.0f;

        if (ry + 40 > bodyY && ry < bodyY + bodyH) {
            DrawBtn(sh, tx, bx0, ry, bw2 - 6.0f, 34.0f, "Putar Film Awal (Rumah)",
                    HexColor(0x3a4d78), CCream(), 12.0f, [&]() { screen = Screen::Playing; if (ev.onTesterPlayFilm) ev.onTesterPlayFilm(1); });
            DrawBtn(sh, tx, bx0 + bw2, ry, bw2 - 6.0f, 34.0f, "Putar Film Pulang",
                    HexColor(0x3a6458), CCream(), 12.0f, [&]() { screen = Screen::Playing; if (ev.onTesterPlayFilm) ev.onTesterPlayFilm(2); });
        }
        ry += 44.0f;

        maxScroll = std::max(0.0f, (ry + scrollY - bodyY) - bodyH + 10.0f);
        EndScroll();
        DrawScrollBar(sh, tx, x + w - 11, bodyY + 2, bodyH - 4);
    }

    void RenderDeath(const ShaderBank& sh, const TextureBank& tx, int day = 1, bool storyMode = true) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.14f, 0.02f, 0.04f, 0.82f});
        float w = 420.0f, h = 236.0f, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, {0.08f, 0.03f, 0.04f, 0.92f}, {0.92f, 0.25f, 0.28f, 0.90f});
        DrawText(sh, tx, storyMode ? ("KAMU GUGUR DI HARI KE-" + std::to_string(day)) : "KAMU KEHABISAN NYAWA!", virtW * 0.5f, y + 30.0f, 18.5f, CRed(), 1);
        DrawText(sh, tx, storyMode ? "Pilih mengulang hari terakhir atau mulai petualangan baru:" : "Kamu pingsan di alam liar.",
                 virtW * 0.5f, y + 72.0f, 12.8f, CCream(), 1);
        if (storyMode) {
            DrawBtn(sh, tx, x + 26.0f, y + 132.0f, 174.0f, 46.0f, "RETRY DAY", CGold(), CCream(), 15.0f, [&]() {
                screen = Screen::Playing;
                if (ev.onRetryDay) ev.onRetryDay(); else if (ev.onRespawn) ev.onRespawn();
            });
            DrawBtn(sh, tx, x + 220.0f, y + 132.0f, 174.0f, 46.0f, "NEW GAME", CRed(), CCream(), 15.0f, [&]() {
                AskConfirm("Mulai ulang Story Mode dari Day 1?", [&]() {
                    screen = Screen::Playing;
                    if (ev.onNewGame) ev.onNewGame();
                });
            });
            DrawText(sh, tx, "Retry Day menjaga semua progres sebelum hari ini", virtW * 0.5f, y + 194.0f, 10.5f, HexColor(0xd2c0a0), 1);
        } else {
            DrawBtn(sh, tx, x + 100.0f, y + 138.0f, 220.0f, 44.0f, "Bangun Kembali", CGold(), CCream(), 16.0f, [&]() {
                screen = Screen::Playing; if (ev.onRespawn) ev.onRespawn();
            });
        }
    }

    void RenderVictoryEnding(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.01f, 0.01f, 0.02f, 0.99f});
        float cy = virtH * 0.5f;
        DrawText(sh, tx, "LOSTBOY",                 virtW * 0.5f, cy - 92.0f, 34.0f, CGGold(), 1);
        DrawText(sh, tx, "77 DAYS SURVIVED",        virtW * 0.5f, cy - 30.0f, 22.0f, CCream(), 1);
        DrawText(sh, tx, "YOU ARE FINALLY GOING HOME.", virtW * 0.5f, cy + 16.0f, 16.5f, HexColor(0x98e6b4), 1);

        DrawBtn(sh, tx, virtW * 0.5f - 210.0f, cy + 84.0f, 196.0f, 42.0f, "Menu Utama", CGold(), CCream(), 14.5f, [&]() {
            if (ev.onSave) ev.onSave();
            screen = Screen::MainMenu;
            if (ev.onBackToMenu) ev.onBackToMenu();
        });
        DrawBtn(sh, tx, virtW * 0.5f + 14.0f, cy + 84.0f, 196.0f, 42.0f, "Main Lagi (Hari 1)", CPanel(), CCream(), 14.0f, [&]() {
            screen = Screen::Playing;
            if (ev.onNewGame) ev.onNewGame();
        });
    }

    void RenderHudEditor(const ShaderBank& sh, const TextureBank& tx, const SettingsData& S) {
        static const char* kNames[HW_COUNT] = {
            "Joystick", "Tombol Pukul", "Lompat", "Lari", "Duduk", "Endap/Selam", "Tangan/Aksi", "Hotbar", "Status HP", "Jurus E", "Ulti Q"
        };
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.06f, 0.03f, 0.01f, 0.42f});
        int cur = Clamp(float(selHudIdx), 0, HW_COUNT - 1) > 0.5f ? std::min(HW_COUNT - 1, std::max(0, selHudIdx)) : 0;
        for (int i = 0; i < HW_COUNT; ++i) {
            float wx, wy, ww, wh;
            HudWidgetRect(S, i, wx, wy, ww, wh);
            bool sel = (i == cur);
            Vec4 bd = sel ? CGold() : HexColor(0xd9893a);
            float t = sel ? 2.5f : 1.5f;
            DrawRect(sh, tx.white, wx - t, wy - t, ww + t * 2, t, bd);
            DrawRect(sh, tx.white, wx - t, wy + wh, ww + t * 2, t, bd);
            DrawRect(sh, tx.white, wx - t, wy, t, wh, bd);
            DrawRect(sh, tx.white, wx + ww, wy, t, wh, bd);
            DrawText(sh, tx, kNames[i], wx + ww * 0.5f, wy - 14.0f, 9.5f, sel ? CGold() : CCream(), 1);
        }

        auto* pS = editSettingsPtr;
        float tw = 344.0f, th = 68.0f, tx0 = (virtW - tw) * 0.5f, ty0 = safeT + 38.0f;
        DrawBox(sh, tx, tx0, ty0, tw, th, CWood(), CGold());
        char hdr[64];
        std::snprintf(hdr, sizeof(hdr), "ATUR HUD: %s (%.2fx)", kNames[cur], HudSc(S, cur));
        DrawText(sh, tx, hdr, tx0 + tw * 0.5f, ty0 + 7.0f, 12.0f, CGold(), 1);
        DrawBtn(sh, tx, tx0 + 10.0f, ty0 + 30.0f, 70.0f, 28.0f, "Kecil -", CPanel(), CCream(), 11.5f, [&, pS, cur]() {
            if (pS) { pS->hudSc[cur] = Clamp(pS->hudSc[cur] - 0.10f, 0.65f, 1.55f); ev.onSaveSettings(); }
        });
        DrawBtn(sh, tx, tx0 + 86.0f, ty0 + 30.0f, 70.0f, 28.0f, "Besar +", CPanel(), CCream(), 11.5f, [&, pS, cur]() {
            if (pS) { pS->hudSc[cur] = Clamp(pS->hudSc[cur] + 0.10f, 0.65f, 1.55f); ev.onSaveSettings(); }
        });
        DrawBtn(sh, tx, tx0 + 166.0f, ty0 + 30.0f, 76.0f, 28.0f, "Reset", CAmber(), CDark(), 12.0f, [&, pS]() {
            if (pS) {
                for (int k = 0; k < SettingsData::kHudCount; ++k) { pS->hudDx[k] = 0.0f; pS->hudDy[k] = 0.0f; pS->hudSc[k] = 1.0f; }
                ev.onSaveSettings();
                ShowFeed("Tata letak HUD di-reset!");
            }
        });
        DrawBtn(sh, tx, tx0 + 250.0f, ty0 + 30.0f, 84.0f, 28.0f, "Simpan", CGreen(), CDark(), 12.5f, [&]() {
            if (ev.onSaveSettings) ev.onSaveSettings();
            ShowFeed("Tata letak HUD disimpan!");
            screen = Screen::Settings;
        });
    }

    static const char* BiomeNameId(Biome b) {
        switch (b) {
            case Biome::Air: return "Laut Dalam";
            case Biome::Beach: return "Pantai";
            case Biome::Grassland: return "Padang Rumput";
            case Biome::Forest: return "Hutan Rimba";
            case Biome::Autumn: return "Musim Gugur";
            case Biome::Desert: return "Gurun Pasir";
            case Biome::Snow: return "Salju Tundra";
            case Biome::Mountain: return "Pegunungan";
        }
        return "Laut";
    }

    void RebuildMapTexture(uint32_t seed) {
        const int S = 160;
        std::vector<uint8_t> px(S * S * 4);
        float span = 320.0f / std::max(0.25f, mapZoom);
        float dStep = span / float(S);
        for (int py = 0; py < S; ++py) {
            float v = (py + 0.5f) / float(S);
            float wz = mapCz - (v - 0.5f) * span;
            for (int pxIdx = 0; pxIdx < S; ++pxIdx) {
                float u = (pxIdx + 0.5f) / float(S);
                float wx = mapCx + (u - 0.5f) * span;
                TerrainInfo inf = WorldGen::Info(wx, wz, seed);
                TerrainInfo nw = WorldGen::Info(wx - dStep, wz + dStep, seed);
                float shade = Clamp(1.0f + (inf.h - nw.h) * 0.14f, 0.70f, 1.24f);
                uint8_t r = 30, g = 90, b = 140;
                if (inf.h < -0.35f) {
                    float depth = Clamp01((-0.35f - inf.h) / 9.0f);
                    r = uint8_t(Lerp(58.0f, 18.0f, depth));
                    g = uint8_t(Lerp(178.0f, 64.0f, depth));
                    b = uint8_t(Lerp(198.0f, 118.0f, depth));
                    if (inf.h > -0.62f) { r = std::min(255, r + 42); g = std::min(255, g + 35); b = std::min(255, b + 20); }
                } else {
                    float cr = 100, cg = 170, cb = 75;
                    switch (inf.biome) {
                        case Biome::Beach:     cr = 236; cg = 216; cb = 152; break;
                        case Biome::Grassland: cr = 102; cg = 175; cb = 72;  break;
                        case Biome::Forest:    cr = 46;  cg = 126; cb = 60;  break;
                        case Biome::Autumn:    cr = 212; cg = 124; cb = 46;  break;
                        case Biome::Desert:    cr = 226; cg = 190; cb = 100; break;
                        case Biome::Snow:      cr = 226; cg = 238; cb = 248; break;
                        case Biome::Mountain:
                            if (inf.h > 19.5f) { cr = 240; cg = 244; cb = 248; }
                            else { cr = 144; cg = 140; cb = 136; }
                            break;
                        default: break;
                    }
                    r = uint8_t(Clamp(cr * shade, 0.0f, 255.0f));
                    g = uint8_t(Clamp(cg * shade, 0.0f, 255.0f));
                    b = uint8_t(Clamp(cb * shade, 0.0f, 255.0f));
                }
                if (((int(std::floor(wx)) & 63) == 0) || ((int(std::floor(wz)) & 63) == 0)) {
                    r = uint8_t(r * 0.88f); g = uint8_t(g * 0.88f); b = uint8_t(b * 0.88f);
                }
                int idx = (py * S + pxIdx) * 4;
                px[idx + 0] = r; px[idx + 1] = g; px[idx + 2] = b; px[idx + 3] = 255;
            }
        }
        if (!mapTex) glGenTextures(1, &mapTex);
        glBindTexture(GL_TEXTURE_2D, mapTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, S, S, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);
        mapDirty = false;
        mapBakedSeed = seed; mapBakedCx = mapCx; mapBakedCz = mapCz; mapBakedZoom = mapZoom;
    }

    void RenderMap(const ShaderBank& sh, const TextureBank& tx, const PlayerState& ps,
                   const World& world, const Vec2& bedSpawn, bool hasBed, const StoryHUDInfo* st = nullptr) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0, 0, 0, 0.65f});
        float w = std::min(680.0f, virtW - 22.0f), h = std::min(406.0f, virtH - 18.0f);
        float x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawBox(sh, tx, x, y, w, h, CWood(), CGold());
        RenderHeader(sh, tx, x, y, w, "PETA DUNIA & BIOMA", [&]() { screen = Screen::Playing; });

        float mx = x + 16.0f, my = y + 54.0f, msz = h - 72.0f;
        mapRectX = mx; mapRectY = my; mapRectSz = msz;
        if (mapTex == 0 || mapDirty || mapBakedSeed != world.seed ||
            std::abs(mapBakedCx - mapCx) > 0.5f || std::abs(mapBakedCz - mapCz) > 0.5f || std::abs(mapBakedZoom - mapZoom) > 0.01f) {
            RebuildMapTexture(world.seed);
        }
        DrawBox(sh, tx, mx, my, msz, msz, CSlot(), CGold());
        DrawRect(sh, mapTex, mx + 2.0f, my + 2.0f, msz - 4.0f, msz - 4.0f, {1, 1, 1, 1});

        // Compass cardinals around map edge
        DrawText(sh, tx, "U", mx + msz * 0.5f, my + 4.0f, 11.0f, CGold(), 1);
        DrawText(sh, tx, "S", mx + msz * 0.5f, my + msz - 16.0f, 11.0f, CGold(), 1);
        DrawText(sh, tx, "B", mx + 6.0f, my + msz * 0.5f - 6.0f, 11.0f, CGold(), 0);
        DrawText(sh, tx, "T", mx + msz - 6.0f, my + msz * 0.5f - 6.0f, 11.0f, CGold(), 2);

        float span = 320.0f / std::max(0.25f, mapZoom);
        auto toMap = [&](float wx, float wz, float& sx, float& sy) {
            sx = mx + ((wx - mapCx) / span + 0.5f) * msz;
            sy = my + (0.5f - (wz - mapCz) / span) * msz;
            return sx >= mx + 4.0f && sx <= mx + msz - 4.0f && sy >= my + 4.0f && sy <= my + msz - 4.0f;
        };

        for (const auto& p : world.placed) {
            float sx, sy;
            if (!toMap(p.x, p.z, sx, sy)) continue;
            if (p.id == "perahu") {
                DrawBox(sh, tx, sx - 4.5f, sy - 4.5f, 9.0f, 9.0f, HexColor(0x4be3ff), CDark());
            } else if (p.id == "kapal_camp") {
                DrawBox(sh, tx, sx - 5.5f, sy - 5.5f, 11.0f, 11.0f, HexColor(0x58f288), CGold());
            } else if (p.id == "tenda") {
                DrawBox(sh, tx, sx - 4.5f, sy - 4.5f, 9.0f, 9.0f, HexColor(0xff9f2e), CDark());
            } else if (p.id == "meja_kerja") {
                DrawBox(sh, tx, sx - 3.5f, sy - 3.5f, 7.0f, 7.0f, HexColor(0xd18a49), CDark());
            } else if (p.id == "api" || p.id == "lentera") {
                DrawRect(sh, tx.circle, sx - 3.0f, sy - 3.0f, 6.0f, 6.0f, HexColor(0xffe066));
            }
        }
        if (hasBed) {
            float bx, by;
            if (toMap(bedSpawn.x, bedSpawn.y, bx, by)) {
                DrawBox(sh, tx, bx - 5.0f, by - 5.0f, 10.0f, 10.0f, CGold(), CDark(), true);
            }
        }
        if (st && st->storyActive && st->landmarksReady) {
            float nsx, nsy;
            if (toMap(st->nestXZ.x, st->nestXZ.y, nsx, nsy)) {
                DrawBox(sh, tx, nsx - 6.0f, nsy - 6.0f, 12.0f, 12.0f, HexColor(0xd82848), CGold(), true);
                DrawText(sh, tx, "SARANG", nsx, nsy - 16.0f, 8.8f, HexColor(0xff9eb0), 1);
            }
            float psx, psy;
            if (toMap(st->prisonXZ.x, st->prisonXZ.y, psx, psy)) {
                DrawBox(sh, tx, psx - 6.0f, psy - 6.0f, 12.0f, 12.0f, HexColor(0x9a48ff), CGAqua());
                DrawText(sh, tx, "PENJARA", psx, psy - 16.0f, 8.8f, HexColor(0xd0b0ff), 1);
            }
        }
        float px, py;
        if (toMap(ps.x, ps.z, px, py)) {
            float dx = std::sin(ps.ry), dy = -std::cos(ps.ry);
            for (int k = 1; k <= 3; ++k) {
                float txp = px + dx * (k * 4.5f), typ = py + dy * (k * 4.5f);
                DrawRect(sh, tx.circle, txp - 2.0f, typ - 2.0f, 4.0f, 4.0f, CGold());
            }
            DrawBox(sh, tx, px - 5.5f, py - 5.5f, 11.0f, 11.0f, CRed(), CCream(), true);
        }

        // Right-Hand Cartography Readout, Zoom & Biome Legend
        float rx = mx + msz + 14.0f, rw = x + w - 14.0f - rx;
        DrawBox(sh, tx, rx, my, rw, 78.0f, CSlot(), CPanel());
        TerrainInfo pInf = WorldGen::Info(ps.x, ps.z, world.seed);
        char posBuf[64];
        std::snprintf(posBuf, sizeof(posBuf), "POSISI: X %d  Z %d", int(std::round(ps.x)), int(std::round(ps.z)));
        DrawText(sh, tx, posBuf, rx + 10.0f, my + 8.0f, 12.0f, CGold());
        DrawText(sh, tx, std::string("Bioma: ") + BiomeNameId(pInf.biome), rx + 10.0f, my + 28.0f, 11.5f, CCream());
        char zBuf[40];
        std::snprintf(zBuf, sizeof(zBuf), "Zoom: %.1fx (%.0fm)", mapZoom, span);
        DrawText(sh, tx, zBuf, rx + 10.0f, my + 48.0f, 10.5f, CAmber());

        float bY = my + 86.0f, bw3 = (rw - 12.0f) / 3.0f;
        DrawBtn(sh, tx, rx, bY, bw3, 30.0f, "Jauh -", CPanel(), CCream(), 11.5f, [&]() {
            mapZoom = Clamp(mapZoom * 0.68f, 0.35f, 3.2f); mapDirty = true;
        });
        DrawBtn(sh, tx, rx + bw3 + 6.0f, bY, bw3, 30.0f, "Pusat", CAmber(), CDark(), 11.5f, [&, ps]() {
            mapCx = ps.x; mapCz = ps.z; mapDirty = true;
        });
        DrawBtn(sh, tx, rx + (bw3 + 6.0f) * 2.0f, bY, bw3, 30.0f, "Dekat +", CGreen(), CDark(), 11.5f, [&]() {
            mapZoom = Clamp(mapZoom * 1.45f, 0.35f, 3.2f); mapDirty = true;
        });

        float ly = bY + 38.0f;
        DrawBox(sh, tx, rx, ly, rw, my + msz - ly, HexColor(0x281307), CPanel());
        DrawText(sh, tx, "WARNA BIOMA & PENANDA", rx + 10.0f, ly + 8.0f, 11.0f, CGold());
        struct Leg { const char* nm; Vec4 c; };
        static const Leg kLegs[10] = {
            {"Laut", HexColor(0x22789e)}, {"Pantai", HexColor(0xecd898)},
            {"Rumput", HexColor(0x66af48)}, {"Hutan", HexColor(0x2e7e3c)},
            {"Gugur", HexColor(0xd47c2e)}, {"Gurun", HexColor(0xe2be64)},
            {"Salju", HexColor(0xe2eef8)}, {"Gunung", HexColor(0x908c88)},
            {"Kamu", CRed()}, {"Tenda/Kapal", HexColor(0x4be3ff)}
        };
        float colW = (rw - 16.0f) * 0.5f;
        for (int i = 0; i < 10; ++i) {
            int col = i & 1, row = i >> 1;
            float lx0 = rx + 10.0f + col * colW, ly0 = ly + 30.0f + row * 22.0f;
            DrawBox(sh, tx, lx0, ly0 + 2.0f, 12.0f, 12.0f, kLegs[i].c, CDark());
            DrawText(sh, tx, kLegs[i].nm, lx0 + 18.0f, ly0 + 1.0f, 10.5f, CCream());
        }
        DrawText(sh, tx, "Geser peta ke segala arah untuk eksplorasi.", rx + 10.0f, my + msz - 22.0f, 9.8f, HexColor(0xd2bfa0));
    }

    void RenderConfirm(const ShaderBank& sh, const TextureBank& tx) {
        DrawRect(sh, tx.white, 0, 0, virtW, virtH, {0.02f, 0.05f, 0.11f, 0.80f});
        float w = 410, h = 172, x = (virtW - w) * 0.5f, y = (virtH - h) * 0.5f;
        DrawText(sh, tx, cfmMsg, virtW * 0.5f, y + 40, 14.8f, CCream(), 1);
        DrawRect(sh, tx.white, x + 36, y + 78, w - 72, 1.2f, {0.93f, 0.80f, 0.42f, 0.36f});
        DrawBtn(sh, tx, x + 52, y + 106, 132, 42, "Tidak", CPanel(), CCream(), 15, [&]() {
            cfmOpen = false; auto cb = cfmNo; cfmYes = nullptr; cfmNo = nullptr; if (cb) cb();
        });
        DrawBtn(sh, tx, x + 226, y + 106, 132, 42, "Ya", CGold(), CCream(), 15, [&]() {
            cfmOpen = false; auto cb = cfmYes; cfmYes = nullptr; cfmNo = nullptr; if (cb) cb();
        });
    }

    // ---- Hit Tests ---------------------------------------------------
    void HandleModalDown(int pid, float x, float y, const SettingsData& S) {
        lastPtrPos = {x, y};
        if (screen == Screen::Settings) {
            for (const auto& s : sliders) {
                if (x >= s.x && x <= s.x + s.w && y >= s.y && y <= s.y + s.h) {
                    ptrs[pid] = {R_SLIDER, x, y, x, y, 0, 0, s.id, false};
                    UpdateSliderDrag(s.id, x, *editSettingsPtr);
                    return;
                }
            }
        }
        int hitIdx = -1;
        for (int i = int(hitboxes.size()) - 1; i >= 0; --i) {
            const auto& h = hitboxes[i];
            if (x >= h.x && x <= h.x + h.w && y >= h.y && y <= h.y + h.h) {
                hitIdx = i;
                break;
            }
        }
        if (hitIdx >= 0 && !hitboxes[hitIdx].inScroll) {
            if (audioPtr) audioPtr->Play("ui");
            btnFlashX = hitboxes[hitIdx].x; btnFlashY = hitboxes[hitIdx].y; btnFlashT = 0.20f;
            auto fn = hitboxes[hitIdx].onClick;
            if (fn) fn();
            return;
        }
        if (screen == Screen::HudEdit && !cfmOpen) {
            int best = -1; float bestArea = 1e9f;
            for (int i = 0; i < HW_COUNT; ++i) {
                float wx, wy, ww, wh;
                HudWidgetRect(S, i, wx, wy, ww, wh);
                if (x >= wx - 8.0f && x <= wx + ww + 8.0f && y >= wy - 8.0f && y <= wy + wh + 8.0f) {
                    float area = ww * wh;
                    if (area < bestArea) { bestArea = area; best = i; }
                }
            }
            if (best >= 0) {
                selHudIdx = best;
                ptrs[pid] = {R_HUD_DRAG, x, y, x, y, 0, 0, best, false};
            }
            return;
        }
        if (screen == Screen::WorldList || screen == Screen::Settings || screen == Screen::Help || screen == Screen::Bag || screen == Screen::Credits || screen == Screen::StoryJournal || screen == Screen::StoryTester) {
            ptrs[pid] = {R_SCROLL, x, y, x, y, 0, 0, hitIdx, false};
            return;
        }
        if (screen == Screen::Map && x >= mapRectX && x <= mapRectX + mapRectSz && y >= mapRectY && y <= mapRectY + mapRectSz) {
            ptrs[pid] = {R_MAP_PAN, x, y, x, y};
            return;
        }
        if (hitIdx >= 0) {
            if (audioPtr) audioPtr->Play("ui");
            btnFlashX = hitboxes[hitIdx].x; btnFlashY = hitboxes[hitIdx].y; btnFlashT = 0.20f;
            auto fn = hitboxes[hitIdx].onClick;
            if (fn) fn();
        }
    }

    bool HandleHudDown(int pid, float x, float y, const SettingsData& S, const Inventory& inv,
                       const Boats& boats, const FishingSystem& fishing, bool onBoat) {
        if (fishing.fightActive) {
            float tapCx = virtW - safeR - 126.0f + 51.0f, tapCy = virtH - safeB - 126.0f + 51.0f;
            if (std::hypot(x - tapCx, y - tapCy) < 58.0f) {
                reelHeld = true; ptrs[pid] = {R_FISH_G, x, y, x, y};
                if (ev.onFishTap) ev.onFishTap();
                return true;
            }
        }
        for (int i = int(hitboxes.size()) - 1; i >= 0; --i) {
            const auto& h = hitboxes[i];
            if (x >= h.x && x <= h.x + h.w && y >= h.y && y <= h.y + h.h) {
                if (audioPtr) audioPtr->Play("ui");
                btnFlashX = h.x; btnFlashY = h.y; btnFlashT = 0.20f;
                auto fn = h.onClick;
                if (fn) fn();
                return true;
            }
        }
        float hx, hy, hw, hh; HotbarRect(S, hx, hy, hw, hh);
        if (x >= hx && x <= hx + hw && y >= hy && y <= hy + hh) {
            float hsc = HudSc(S, HW_HB);
            int idx = int((x - hx - 7.0f * hsc) / (45.0f * hsc));
            if (idx >= 0 && idx < Inventory::Hotbar && editInvPtr) {
                if (audioPtr) audioPtr->Play("ui");
                if (!editInvPtr->slots[idx].empty()) editInvPtr->held = (editInvPtr->held == idx) ? -1 : idx;
            }
            return true;
        }
        if (onBoat) {
            float bx0, by0, bw0, bh0;
            BoatSteerBarRect(bx0, by0, bw0, bh0);
            if (x >= bx0 && x <= bx0 + bw0 && y >= by0 && y <= by0 + bh0 && editBoatsPtr) {
                ptrs[pid] = {R_STEER, x, y, x, y};
                SetSteerAtX(x, *editBoatsPtr);
                editBoatsPtr->wheelDown = true;
                return true;
            }
            float tx0, ty0, tw0, th0; ThrRect(tx0, ty0, tw0, th0);
            if (x >= tx0 && x <= tx0 + tw0 && y >= ty0 && y <= ty0 + th0 && editBoatsPtr) {
                ptrs[pid] = {R_THR, x, y, x, y};
                SetThrottleAtY(y, *editBoatsPtr);
                return true;
            }
            return false;
        }
        Vec2 ac = ActCenter(S);
        if (std::hypot(x - ac.x, y - ac.y) < 48.0f * HudSc(S, HW_ACT)) {
            actHeld = true; actFlashT = 0.24f; ptrs[pid] = {R_ACT, x, y, x, y};
            if (ev.onActionDown) ev.onActionDown();
            return true;
        }
        Vec2 jpc = JmpCenter(S);
        if (std::hypot(x - jpc.x, y - jpc.y) < 36.0f * HudSc(S, HW_JMP)) {
            jmpHeld = true; jmpFlashT = 0.24f;
            ptrs[pid] = {R_JMP, x, y, x, y};
            if (ev.onJump) ev.onJump();
            return true;
        }
        float rx, ry; RunPos(S, rx, ry);
        float rsc = HudSc(S, HW_RUN);
        if (std::hypot(x - (rx + 26.0f * rsc), y - (ry + 26.0f * rsc)) < 29.0f * rsc) {
            if (audioPtr) audioPtr->Play("ui");
            runFlashT = 0.18f;
            if (ev.onToggleRun) ev.onToggleRun();
            return true;
        }
        float sx, sy; SitPos(S, sx, sy);
        float ssc = HudSc(S, HW_SIT);
        if (std::hypot(x - (sx + 26.0f * ssc), y - (sy + 26.0f * ssc)) < 29.0f * ssc) {
            if (audioPtr) audioPtr->Play("ui");
            sitFlashT = 0.20f;
            if (ev.onToggleSit) ev.onToggleSit();
            return true;
        }
        float snx, sny; SneakPos(S, snx, sny);
        float nsc = HudSc(S, HW_SNK);
        if (std::hypot(x - (snx + 24.0f * nsc), y - (sny + 24.0f * nsc)) < 27.0f * nsc) {
            if (audioPtr) audioPtr->Play("ui");
            snkFlashT = 0.18f;
            if (ev.onToggleSneak) ev.onToggleSneak();
            return true;
        }
        if (!interactLabel.empty()) {
            Vec2 ic = InteractCenter(S);
            float hsc = HudSc(S, HW_HAND);
            if (x >= ic.x - 32.0f * hsc && x <= ic.x + 108.0f * hsc && std::abs(y - ic.y) < 32.0f * hsc) {
                if (audioPtr) audioPtr->Play("ui");
                handFlashT = 0.24f;
                if (ev.onInteract) ev.onInteract();
                return true;
            }
        }
        {
            Vec2 ec = SkillCenter(S);
            if (std::hypot(x - ec.x, y - ec.y) < 31.0f * HudSc(S, HW_SKILL)) {
                if (audioPtr) audioPtr->Play("ui");
                if (ev.onSkillE) ev.onSkillE();
                return true;
            }
            Vec2 qc = BurstCenter(S);
            if (std::hypot(x - qc.x, y - qc.y) < 35.0f * HudSc(S, HW_BURST)) {
                if (audioPtr) audioPtr->Play("ui");
                if (ev.onBurstQ) ev.onBurstQ();
                return true;
            }
        }
        float jx0, jy0, jx1, jy1;
        JoyTouchRect(S, jx0, jy0, jx1, jy1);
        if (x >= jx0 && x <= jx1 && y >= jy0 && y <= jy1) {
            float rad = 58.0f * Clamp(S.joy * HudSc(S, HW_JOY), 0.65f, 1.85f);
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
        float r = 58.0f * Clamp(S.joy * HudSc(S, HW_JOY), 0.65f, 1.85f);
        Vec2 d{(x - jc.x) / r, (y - jc.y) / r};
        if (d.Len() > 1.0f) d = d * (1.0f / d.Len());
        joyX = d.x; joyY = d.y;
    }

    void SetSteerAtX(float x, Boats& boats) const {
        float bx, by, bw, bh; BoatSteerBarRect(bx, by, bw, bh);
        float pad = 18.0f;
        float u = Clamp01((x - (bx + pad)) / std::max(1.0f, bw - pad * 2.0f));
        float v = u * 2.0f - 1.0f;
        if (std::abs(v) < 0.08f) v = 0.0f;
        boats.wheelAngle = Clamp(v * 2.4f, -2.4f, 2.4f);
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
            else if (sid == 2) S.bright = val;
            else if (sid == 3) S.joy = val;
            else if (sid == 4) S.sens = val;
            if (ev.onSaveSettings) ev.onSaveSettings();
        }
    }
};

} // namespace rimba
