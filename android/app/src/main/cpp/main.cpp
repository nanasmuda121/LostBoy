#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/log.h>
#include <jni.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include "rimba_math.hpp"
#include "rimba_data.hpp"
#include "rimba_save.hpp"
#include "rimba_textures.hpp"
#include "rimba_shaders.hpp"
#include "rimba_meshes.hpp"
#include "rimba_anim.hpp"
#include "rimba_audio.hpp"
#include "rimba_weather_water.hpp"
#include "rimba_world.hpp"
#include "rimba_player_boat.hpp"
#include "rimba_fishing.hpp"
#include "rimba_ui.hpp"

#include <chrono>
#include <mutex>
#include <queue>
#include <vector>
#include <string>
#include <cmath>

using namespace rimba;

namespace {
    struct TextPromptMsg { int tag; std::string text; };
    std::mutex g_promptMtx;
    std::queue<TextPromptMsg> g_promptQueue;
}

extern "C" JNIEXPORT void JNICALL
Java_com_lostboy_nanas_LostBoyActivity_nativeOnTextResult(JNIEnv* env, jclass, jint tag, jstring val) {
    if (!val) return;
    const char* s = env->GetStringUTFChars(val, nullptr);
    std::string str = s ? s : "";
    if (s) env->ReleaseStringUTFChars(val, s);
    std::lock_guard<std::mutex> lk(g_promptMtx);
    g_promptQueue.push({tag, str});
}

class LostBoyApp {
public:
    android_app* app = nullptr;
    JNIEnv* env = nullptr;
    jclass actCls = nullptr;
    jmethodID midVib = nullptr, midSafe = nullptr, midPrompt = nullptr, midQuit = nullptr, midAtlas = nullptr;

    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    int winW = 1280, winH = 720;

    // Shadow Map FBO
    GLuint shadowFbo = 0, shadowTex = 0;
    int shadowRes = 1024;
    bool hasShadowFbo = false;

    ShaderBank shaders;
    TextureBank textures;
    ObjectMeshBank objMeshes;
    RimbaAudio audio;
    World world;
    WaterSystem water;
    WeatherSystem weather;
    BoyRig boy;
    Boats boats;
    FishingSystem fishing;
    RimbaUI ui;

    SettingsData settings;
    Inventory inv;
    PlayerState ps;

    uint32_t seed = 1;
    float gameT = 0.3f, yaw = 0, pitch = 0.45f, zoomMul = 1.0f, zs = 1.0f;
    int day = 1, difficulty = 1;
    bool started = false;
    std::string worldId, worldName = "Dunia Baru", playerName = "Boy";
    Vec2 spawn{};
    bool hasBedSpawn = false;
    Vec2 bedSpawn{};

    float actionCd = 0, walkAccum = 0, saveTimer = 0, sleepT = 0, simNow = 0, waterDripTimer = 0;
    bool askedFood = false, sleeping = false;
    int sleepTentIdx = -1;
    Vec3 sleepFrom{};
    Vec3 camPos{0, 5, -10}, camTarget{0, 1, 0};
    float fovDeg = 65.0f;
    Mulberry rng{12345u};

    void Init(android_app* a) {
        app = a;
        if (app->activity && app->activity->internalDataPath) {
            SaveSys::SetDir(app->activity->internalDataPath);
        }
        AttachJNI();
        settings = SaveSys::LoadSettings();
        audio.Init();
        audio.Set(settings.sfx, settings.music, settings.vol);
        LoadQuaterniusClips();

        ui.editSettingsPtr = &settings;
        ui.editInvPtr = &inv;
        ui.editBoatsPtr = &boats;
        ui.audioPtr = &audio;
        fishing.activeInvPtr = &inv;
        WireUIEvents();

        seed = uint32_t(std::chrono::steady_clock::now().time_since_epoch().count()) | 1u;
        world.seed = seed;
        spawn = WorldGen::FindSpawn(seed);
        ps.x = spawn.x; ps.z = spawn.y; ps.y = world.H(ps.x, ps.z);
        weather.Init();
        weather.Reset(settings.dc, settings.wc);
        ui.screen = RimbaUI::Screen::MainMenu;
    }

    void Shutdown() {
        if (started && settings.autoSave) SaveCurrentWorld();
        audio.Shutdown();
        DestroyGL();
        if (env && actCls) { env->DeleteGlobalRef(actCls); actCls = nullptr; }
        if (app && app->activity && app->activity->vm && env) {
            app->activity->vm->DetachCurrentThread();
            env = nullptr;
        }
    }

    bool InitGL() {
        if (display == EGL_NO_DISPLAY) {
            display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
            eglInitialize(display, nullptr, nullptr);
        }
        const EGLint cfgMsaa[] = {
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
            EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
            EGL_DEPTH_SIZE, 24,
            EGL_SAMPLE_BUFFERS, 1, EGL_SAMPLES, 4,
            EGL_NONE
        };
        const EGLint cfgAttribs[] = {
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
            EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
            EGL_DEPTH_SIZE, 24, EGL_NONE
        };
        const EGLint cfgAttribs16[] = {
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
            EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
            EGL_DEPTH_SIZE, 16, EGL_NONE
        };
        EGLConfig config = nullptr; EGLint numCfg = 0;
        if (!eglChooseConfig(display, cfgMsaa, &config, 1, &numCfg) || numCfg == 0) {
            if (!eglChooseConfig(display, cfgAttribs, &config, 1, &numCfg) || numCfg == 0) {
                eglChooseConfig(display, cfgAttribs16, &config, 1, &numCfg);
            }
        }
        if (context == EGL_NO_CONTEXT) {
            const EGLint ctxAttribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
            context = eglCreateContext(display, config, EGL_NO_CONTEXT, ctxAttribs);
        }
        if (surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
        surface = eglCreateWindowSurface(display, config, app->window, nullptr);
        if (surface == EGL_NO_SURFACE || !eglMakeCurrent(display, surface, surface, context)) return false;

        eglQuerySurface(display, surface, EGL_WIDTH, &winW);
        eglQuerySurface(display, surface, EGL_HEIGHT, &winH);
        eglSwapInterval(display, 1);

        if (!shaders.CompileAll()) return false;
        int gfxInit = Clamp(int(std::round(settings.gfx)), 0, 3);
        textures.BuildAll(gfxInit >= 3);
        objMeshes.BuildAll();
        water.Init();
        boy.BuildMeshes();
        fishing.InitMeshes();
        ui.InitGL();
        BuildShadowFBO(gfxInit >= 3 ? 2048 : 1024);
        BakeNativeFontAtlas();

        int insets[4] = {0, 0, 0, 0};
        QuerySafeInsets(insets);
        ui.Resize(winW, winH, insets[0], insets[1], insets[2], insets[3]);

        // Rebuild chunk VBOs if GL context recreated
        for (auto& kv : world.chunks) {
            BuildTerrainChunkMesh(kv.second.cx, kv.second.cz, seed, kv.second.mesh);
        }
        if (world.chunks.empty()) world.UpdateChunks(ps.x, ps.z, GetViewRadius(), true);
        return true;
    }

    void DestroyGL() {
        ui.font.Destroy();
        ui.DestroyGL();
        fishing.DestroyMeshes();
        boy.DestroyMeshes();
        weather.Destroy();
        water.Destroy();
        objMeshes.DestroyAll();
        for (auto& kv : world.chunks) kv.second.mesh.Destroy();
        textures.DestroyAll();
        shaders.DestroyAll();
        if (shadowFbo) { glDeleteFramebuffers(1, &shadowFbo); shadowFbo = 0; }
        if (shadowTex) { glDeleteTextures(1, &shadowTex); shadowTex = 0; }
        hasShadowFbo = false;
        if (display != EGL_NO_DISPLAY) {
            eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            if (surface != EGL_NO_SURFACE) { eglDestroySurface(display, surface); surface = EGL_NO_SURFACE; }
            if (context != EGL_NO_CONTEXT) { eglDestroyContext(display, context); context = EGL_NO_CONTEXT; }
            eglTerminate(display);
            display = EGL_NO_DISPLAY;
        }
    }

    int32_t HandleInput(AInputEvent* ev) {
        int type = AInputEvent_getType(ev);
        if (type == AINPUT_EVENT_TYPE_KEY) {
            int key = AKeyEvent_getKeyCode(ev);
            int act = AKeyEvent_getAction(ev);
            if (key == AKEYCODE_BACK && act == AKEY_EVENT_ACTION_UP) {
                if (ui.cfmOpen) { ui.cfmOpen = false; }
                else if (ui.screen == RimbaUI::Screen::Playing) { ui.screen = RimbaUI::Screen::Pause; }
                else if (ui.screen == RimbaUI::Screen::Pause || ui.screen == RimbaUI::Screen::Bag) { ui.screen = RimbaUI::Screen::Playing; }
                else if (ui.screen == RimbaUI::Screen::Settings || ui.screen == RimbaUI::Screen::Help) { ui.screen = ui.returnFromSub; }
                else if (ui.screen == RimbaUI::Screen::NewWorld || ui.screen == RimbaUI::Screen::WorldList) { ui.screen = RimbaUI::Screen::MainMenu; }
                return 1;
            }
            return 0;
        }
        if (type != AINPUT_EVENT_TYPE_MOTION) return 0;

        int action = AMotionEvent_getAction(ev);
        int code = action & AMOTION_EVENT_ACTION_MASK;
        int pIdx = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;

        if (code == AMOTION_EVENT_ACTION_DOWN || code == AMOTION_EVENT_ACTION_POINTER_DOWN) {
            ui.OnPointerDown(AMotionEvent_getPointerId(ev, pIdx), AMotionEvent_getX(ev, pIdx), AMotionEvent_getY(ev, pIdx),
                             settings, inv, boats, fishing, ps.boatIdx >= 0);
        } else if (code == AMOTION_EVENT_ACTION_MOVE) {
            size_t cnt = AMotionEvent_getPointerCount(ev);
            for (size_t i = 0; i < cnt; ++i) {
                ui.ProcessMove(AMotionEvent_getPointerId(ev, i), AMotionEvent_getX(ev, i), AMotionEvent_getY(ev, i),
                               settings, inv, boats, ps.boatIdx >= 0);
            }
        } else if (code == AMOTION_EVENT_ACTION_UP || code == AMOTION_EVENT_ACTION_POINTER_UP) {
            ui.OnPointerUp(AMotionEvent_getPointerId(ev, pIdx), boats);
        } else if (code == AMOTION_EVENT_ACTION_CANCEL) {
            ui.ClearAllTouches();
            boats.wheelDown = false;
        }
        return 1;
    }

    void TickAndRender(float dt) {
        DrainPrompts();
        if (surface == EGL_NO_SURFACE) return;

        // Apply accumulated touch camera deltas
        if (ui.yawDelta != 0 || ui.pitchDelta != 0) {
            yaw += ui.yawDelta;
            pitch = Clamp(pitch + ui.pitchDelta, -0.95f, 1.2f);
            ui.yawDelta = ui.pitchDelta = 0;
        }
        if (ui.zoomMulFactor != 1.0f) {
            zoomMul = Clamp(zoomMul * ui.zoomMulFactor, 0.03f, 2.5f);
            ui.zoomMulFactor = 1.0f;
        }

        ui.Tick(dt, dt);
        audio.TickMusic(dt, started, weather.dayLight < 0.4f, weather.K, weather.wind, int(std::round(settings.gfx)), weather.isSnow);

        if (!started) {
            simNow += dt;
            boats.waveTime += dt;
            float a = simNow * 0.08f;
            camPos = {ps.x + std::sin(a) * 22.0f, ps.y + 9.0f, ps.z + std::cos(a) * 22.0f};
            camTarget = {ps.x, ps.y + 2.0f, ps.z};
            std::string fmsg;
            float fday = 0; int dummyDay = day; float dummyT = gameT;
            weather.Step(dt, dummyT, dummyDay, fday, audio, water, {ps.x, ps.y, ps.z}, Biome::Grassland, false, false, 0, settings.dark, int(std::round(settings.gfx)), seed);
            water.Step(dt, boats.waveTime);
            boy.UpdateAnimation(ps, world, dt, simNow, true, 0, false, false, false, {},{},{},{}, 0);
        } else {
            StepGame(dt);
        }

        RenderScene();
        auto list = SaveSys::LoadIndex();
        ui.Render(shaders, textures, ps, settings, inv, boats, fishing, gameT, day, weather.WeatherWord(), !list.empty(), worldName, &weather.screenDrops);
        eglSwapBuffers(display, surface);
    }

private:
    int GetViewRadius() const {
        int vi = Clamp(int(std::round(settings.view)), 0, 2) > 1 ? 2 : (std::round(settings.view) > 0.5f ? 1 : 0);
        return vi + 1;
    }
    float GetFogFar() const {
        int vi = Clamp(int(std::round(settings.view)), 0, 2) > 1 ? 2 : (std::round(settings.view) > 0.5f ? 1 : 0);
        float base = vi == 0 ? 40.0f : vi == 1 ? 70.0f : 105.0f;
        return base * (1.0f - 0.5f * weather.K - 0.2f * weather.cl);
    }

    void AttachJNI() {
        if (!app || !app->activity || !app->activity->vm) return;
        app->activity->vm->AttachCurrentThread(&env, nullptr);
        jclass local = env->GetObjectClass(app->activity->clazz);
        actCls = static_cast<jclass>(env->NewGlobalRef(local));
        env->DeleteLocalRef(local);
        midVib = env->GetMethodID(actCls, "vibrateMs", "(I)V");
        midSafe = env->GetMethodID(actCls, "getSafeInsets", "()[I");
        midPrompt = env->GetMethodID(actCls, "showTextPrompt", "(ILjava/lang/String;Ljava/lang/String;)V");
        midQuit = env->GetMethodID(actCls, "quitApp", "()V");
        midAtlas = env->GetMethodID(actCls, "buildFontAtlas", "([F)[B");
    }

    void Vibrate(int ms) {
        if (!settings.vib || !env || !midVib) return;
        env->CallVoidMethod(app->activity->clazz, midVib, ms);
    }

    void QuerySafeInsets(int out[4]) {
        if (!env || !midSafe) return;
        jintArray arr = static_cast<jintArray>(env->CallObjectMethod(app->activity->clazz, midSafe));
        if (arr) {
            jint* p = env->GetIntArrayElements(arr, nullptr);
            for (int i = 0; i < 4; ++i) out[i] = p[i];
            env->ReleaseIntArrayElements(arr, p, JNI_ABORT);
            env->DeleteLocalRef(arr);
        }
    }

    void BakeNativeFontAtlas() {
        if (!env || !midAtlas) return;
        jfloatArray mArr = env->NewFloatArray(FontAtlas::kGlyphCount * 6);
        jbyteArray pArr = static_cast<jbyteArray>(env->CallObjectMethod(app->activity->clazz, midAtlas, mArr));
        if (pArr && mArr) {
            jbyte* px = env->GetByteArrayElements(pArr, nullptr);
            jfloat* mt = env->GetFloatArrayElements(mArr, nullptr);
            ui.font.UploadNative(reinterpret_cast<const uint8_t*>(px), 1024, 512, mt, FontAtlas::kGlyphCount);
            env->ReleaseByteArrayElements(pArr, px, JNI_ABORT);
            env->ReleaseFloatArrayElements(mArr, mt, JNI_ABORT);
        }
        if (pArr) env->DeleteLocalRef(pArr);
        if (mArr) env->DeleteLocalRef(mArr);
    }

    void DrainPrompts() {
        std::lock_guard<std::mutex> lk(g_promptMtx);
        while (!g_promptQueue.empty()) {
            auto m = g_promptQueue.front(); g_promptQueue.pop();
            ui.OnTextPromptResult(m.tag, m.text);
        }
    }

    void LoadQuaterniusClips() {
        if (!app || !app->activity || !app->activity->assetManager) return;
        AAsset* a = AAssetManager_open(app->activity->assetManager, "QuaterniusUAL.bin", AASSET_MODE_BUFFER);
        if (!a) return;
        off_t sz = AAsset_getLength(a);
        if (sz > 0) {
            std::vector<uint8_t> buf(static_cast<size_t>(sz));
            AAsset_read(a, buf.data(), buf.size());
            boy.hasAnim = boy.bank.LoadFromMemory(buf.data(), buf.size());
        }
        AAsset_close(a);
    }

    void BuildShadowFBO(int res = 1024) {
        shadowRes = res;
        if (shadowFbo) { glDeleteFramebuffers(1, &shadowFbo); shadowFbo = 0; }
        if (shadowTex) { glDeleteTextures(1, &shadowTex); shadowTex = 0; }
        glGenTextures(1, &shadowTex);
        glBindTexture(GL_TEXTURE_2D, shadowTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, res, res, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        glGenFramebuffers(1, &shadowFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex, 0);
        GLenum none = GL_NONE;
        glDrawBuffers(1, &none);
        glReadBuffer(GL_NONE);
        hasShadowFbo = (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void WireUIEvents() {
        ui.ev.onStartNew = [&](const std::string& wn, const std::string& pn, int diff, bool dc, bool wc, const std::string& sd) {
            StartNewWorld(wn, pn, diff, dc, wc, sd);
        };
        ui.ev.onContinueWorld = [&](const std::string& id) { ContinueWorld(id); };
        ui.ev.onDeleteWorld = [&](const std::string& id) {
            std::string target = (id == "__CURRENT__") ? worldId : id;
            if (!target.empty()) SaveSys::DeleteWorld(target);
            if (id == "__CURRENT__") { started = false; worldId.clear(); }
        };
        ui.ev.onDeleteAllWorlds = [&]() {
            for (const auto& w : SaveSys::LoadIndex()) SaveSys::DeleteWorld(w.id);
            started = false; worldId.clear(); ui.screen = RimbaUI::Screen::MainMenu;
        };
        ui.ev.onSave = [&]() { SaveCurrentWorld(); };
        ui.ev.onSaveSettings = [&]() {
            SaveSys::SaveSettings(settings);
            audio.Set(settings.sfx, settings.music, settings.vol);
        };
        ui.ev.onRespawn = [&]() { Respawn(); };
        ui.ev.onQuit = [&]() { if (env && midQuit) env->CallVoidMethod(app->activity->clazz, midQuit); };
        ui.ev.onPromptText = [&](int tag, const std::string& title, const std::string& init) {
            if (!env || !midPrompt) return;
            jstring jt = env->NewStringUTF(title.c_str()), ji = env->NewStringUTF(init.c_str());
            env->CallVoidMethod(app->activity->clazz, midPrompt, tag, jt, ji);
            env->DeleteLocalRef(jt); env->DeleteLocalRef(ji);
        };
        ui.ev.onActionDown = [&]() {
            if (ui.IsBusy() || sleeping) return;
            if (ps.sit) SetSit(false);
            DoAction(true);
        };
        ui.ev.onActionUp = [&]() {};
        ui.ev.onJump = [&]() { Jump(); };
        ui.ev.onToggleRun = [&]() {
            if (ui.IsBusy() || ps.boatIdx >= 0 || sleeping) return;
            if (ps.exh) { ui.ShowFeed("Masih kehabisan napas"); return; }
            ps.run = !ps.run;
            ui.ShowFeed(ps.run ? "Lari aktif" : "Jalan biasa");
        };
        ui.ev.onToggleSit = [&]() { SetSit(!ps.sit); };
        ui.ev.onEat = [&](const std::string& id) { Eat(id); };
        ui.ev.onDropOne = [&](const std::string& id) {
            inv.Remove(id, 1);
            Vec2 fw{std::sin(ps.ry), std::cos(ps.ry)};
            world.SpawnDrop(id, 1, {ps.x + fw.x * 0.8f, ps.y + 1.2f, ps.z + fw.y * 0.8f}, {fw.x * 3, 2.5f, fw.y * 3}, 2.0f);
        };
        ui.ev.onToggleAnchor = [&]() { boats.anchored = !boats.anchored; ui.ShowFeed(boats.anchored ? "Jangkar diturunkan" : "Jangkar diangkat"); };
        ui.ev.onHorn = [&]() { audio.Play("horn"); };
        ui.ev.onDismount = [&]() { std::string t; boats.Dismount(world, ps, audio, t); ui.ShowFeed(t); };
        ui.ev.onGrillFlip = [&]() { fishing.Flip(audio); };
        ui.ev.onGrillLift = [&]() { std::string t; fishing.Lift(inv, ps, audio, t); ui.ShowFeed(t); };
    }

    void StartNewWorld(const std::string& wn, const std::string& pn, int diff, bool dc, bool wc, const std::string& sd) {
        seed = sd.empty() ? (uint32_t(std::chrono::steady_clock::now().time_since_epoch().count()) | 1u) : StrSeed(sd);
        worldName = wn.empty() ? "Dunia Baru" : wn;
        playerName = pn.empty() ? "Boy" : pn;
        difficulty = std::max(0, std::min(2, diff));
        worldId = "w" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count());

        world.Clear(); water.Reset(); inv.Clear(); boats.Reset(); fishing.Reset("");
        ps = PlayerState{}; world.seed = seed;
        settings.dc = dc; settings.wc = wc; SaveSys::SaveSettings(settings);
        day = 1; gameT = 0.05f;
        spawn = WorldGen::FindSpawn(seed);
        ps.x = spawn.x; ps.z = spawn.y; ps.y = std::max(world.H(ps.x, ps.z), -0.95f);
        hasBedSpawn = false; sleeping = false; ui.sleepFade = 0;
        boy.ResetAnim();
        weather.Reset(dc, wc);
        world.UpdateChunks(ps.x, ps.z, GetViewRadius(), true);

        auto idx = SaveSys::LoadIndex();
        idx.insert(idx.begin(), {worldId, worldName, playerName, 1, difficulty, std::time(nullptr)});
        SaveSys::SaveIndex(idx);
        started = true;
        SaveCurrentWorld();
        ui.ShowFeed("Selamat datang, " + playerName);
    }

    void ContinueWorld(const std::string& id) {
        WorldSave d;
        if (!SaveSys::LoadWorld(id, d)) { ui.ShowFeed("Data dunia rusak"); return; }
        world.Clear(); water.Reset(); inv.Clear(); boats.Reset(); fishing.Reset("");
        ps = PlayerState{};
        worldId = id; seed = d.seed; world.seed = seed;
        ps.x = d.px; ps.z = d.pz; ps.hp = d.hp; ps.hu = d.hu; ps.th = d.th;
        ps.st = d.st; ps.tp = d.tp; ps.wet = d.wet;
        gameT = d.T; day = std::max(1, d.day); difficulty = d.diff;
        playerName = d.playerName.empty() ? "Boy" : d.playerName;
        for (int i = 0; i < Inventory::Size; ++i) inv.slots[i] = d.inv[i];
        inv.held = d.hd;
        for (const auto& r : d.removed) world.removed.insert(r);
        for (const auto& pl : d.placed) world.placed.push_back({pl.id, pl.x, world.PlY(pl.id, pl.x, pl.z), pl.z, pl.ry, pl.fuel, 0, 0, false, {}});
        for (const auto& dr : d.drops) world.SpawnDrop(dr.id, dr.n, {dr.x, world.H(dr.x, dr.z) + 0.3f, dr.z}, {0,0,0}, 0);
        spawn = {d.spX, d.spZ}; hasBedSpawn = d.hasBed; bedSpawn = {d.bdX, d.bdZ};
        settings.dc = d.dc != 0; settings.wc = d.wc != 0;
        weather.Reset(settings.dc, settings.wc);
        auto idx = SaveSys::LoadIndex();
        for (const auto& w : idx) if (w.id == id) { worldName = w.name; break; }
        ps.y = std::max(world.H(ps.x, ps.z), -0.95f);
        boy.ResetAnim();
        world.UpdateChunks(ps.x, ps.z, GetViewRadius(), true);
        started = true;
        ui.screen = RimbaUI::Screen::Playing;
        ui.ShowFeed("Selamat datang, " + playerName);
    }

public:
    void SaveCurrentWorld() {
        SaveSys::SaveSettings(settings);
        if (!started || worldId.empty()) return;
        auto idx = SaveSys::LoadIndex();
        for (auto& w : idx) if (w.id == worldId) { w.day = day; w.name = worldName; w.playerName = playerName; w.diff = difficulty; w.timestamp = std::time(nullptr); }
        SaveSys::SaveIndex(idx);

        WorldSave d;
        d.seed = seed; d.px = ps.x; d.pz = ps.z; d.hp = ps.hp; d.hu = ps.hu; d.th = ps.th;
        d.st = ps.st; d.tp = ps.tp; d.wet = ps.wet; d.T = gameT; d.day = day;
        d.hd = inv.held; d.diff = difficulty; d.dc = settings.dc ? 1 : 0; d.wc = settings.wc ? 1 : 0;
        d.playerName = playerName; d.spX = spawn.x; d.spZ = spawn.y;
        d.hasBed = hasBedSpawn; d.bdX = bedSpawn.x; d.bdZ = bedSpawn.y;
        for (int i = 0; i < Inventory::Size; ++i) d.inv[i] = inv.slots[i];
        for (const auto& r : world.removed) d.removed.push_back(r);
        for (const auto& pl : world.placed) d.placed.push_back({pl.id, pl.x, pl.z, pl.ry, pl.fuel});
        for (size_t i = 0; i < world.drops.size() && i < 60; ++i) d.drops.push_back({world.drops[i].id, world.drops[i].n, world.drops[i].pos.x, world.drops[i].pos.z});
        SaveSys::SaveWorld(worldId, d);
    }

private:
    void SetSit(bool v, bool quiet = false) {
        if (ps.sit == v) return;
        if (v && (ui.IsBusy() || sleeping || ps.boatIdx >= 0 || ps.sw || ps.air || std::hypot(ui.joyX, ui.joyY) > 0.2f)) return;
        ps.sit = v; boy.TriggerSit(v);
        if (!quiet) audio.Play("pick");
    }

    void Jump() {
        if (ps.sit) { SetSit(false); return; }
        if (ui.IsBusy() || sleeping) return;
        if (ps.boatIdx >= 0) { std::string t; boats.Dismount(world, ps, audio, t); ui.ShowFeed(t); return; }
        if (!ps.air) {
            if (ps.st < 6.0f && !ps.sw) { ui.ShowFeed("Tenaga habis"); return; }
            ps.st = std::max(0.0f, ps.st - 6.0f);
            ps.air = true; ps.vy = ps.sw ? 5.5f : 8.0f;
            boy.TriggerJump();
            audio.Play(ps.sw ? "splash" : "pick");
        }
    }

    void Hurt(int d) {
        ps.hp -= d; boy.TriggerHit(); audio.Play("hurt"); Vibrate(60); ui.FlashDamage();
    }

    void Eat(const std::string& id) {
        if (inv.Count(id) <= 0) return;
        const ItemDef* it = GameData::Get().FindItem(id);
        if (!it) return;
        ps.hu = std::min(100.0f, ps.hu + it->hunger);
        ps.th = std::min(100.0f, ps.th + it->thirst);
        if (id == "gelasA") {
            inv.Remove("gelasA", 1); inv.Add("gelas", 1);
            ui.ShowFeed("Minum air, gelas kosong kembali"); audio.Play("drink");
        } else {
            inv.Remove(id, 1); ui.ShowFeed(it->name + " dimakan"); audio.Play("eat");
        }
        boy.TriggerAction(false, true);
    }

    void DoAction(bool first) {
        std::string id = inv.HeldId();
        const ItemDef* it = GameData::Get().FindItem(id);
        Vec2 fw{std::sin(ps.ry), std::cos(ps.ry)};

        if (it && it->kind == ItemKind::Rod) {
            if (first) { std::string t; fishing.Press(id, ps, world, water, boats, audio, t); if (!t.empty()) ui.ShowFeed(t); }
            return;
        }
        if (fishing.Busy()) return;

        if (id == "kayu") {
            if (PlacedObj* f = world.NearFire(ps.x, ps.z, 2.8f)) {
                if (first) {
                    bool hard = f->isOut && weather.RainX() * (world.TentClose(f->x, f->z) ? 0.3f : 1.0f) > 0.5f;
                    int need = hard ? 2 : 1;
                    if (!f->isOut && f->fuel > 0.95f) ui.ShowFeed("Api sudah penuh");
                    else if (inv.Count("kayu") < need) ui.ShowFeed(need > 1 ? "Hujan deras, butuh 2 kayu" : "Tidak ada kayu");
                    else {
                        inv.Remove("kayu", need); f->fuel = std::min(1.0f, f->fuel + 0.35f);
                        bool wasOut = f->isOut; f->isOut = false; f->dw = std::max(0.0f, f->dw - 0.1f);
                        ui.ShowFeed(wasOut ? "Api menyala lagi" : "Kayu ditambahkan"); audio.Play("place"); boy.TriggerAction(false, true);
                    }
                }
                return;
            }
        }
        if (id == "gelas" && first) {
            bool wat = ps.sw || ps.boatIdx >= 0 || world.H(ps.x + fw.x * 1.7f, ps.z + fw.y * 1.7f) < -0.3f;
            bool rain = weather.K > 0.25f && !weather.isSnow && weather.shel < 0.5f;
            if (wat || rain) {
                inv.Remove("gelas", 1); inv.Add("gelasA", 1);
                waterDripTimer = 1.4f;
                ui.ShowFeed("Gelas terisi air"); audio.Play("drink"); boy.TriggerAction(false, true);
            } else ui.ShowFeed("Hadap air atau hujan untuk mengisi gelas");
            return;
        }
        if (id == "gelasA") { if (first) Eat(id); return; }
        if (it && it->kind == ItemKind::Food && first) {
            std::string t;
            if (fishing.Grill(id, ps, world, inv, audio, t)) { ui.ShowFeed(t); return; }
        }
        if (ps.boatIdx >= 0) { ps.th = std::min(100.0f, ps.th + 15.0f); ui.ShowFeed("+Air minum"); audio.Play("drink"); return; }
        if (it && it->kind == ItemKind::Food) {
            if (first && !askedFood) {
                askedFood = true; std::string nm = it->name, fid = id;
                ui.AskConfirm("Makan " + nm + "?", [&, fid]() { askedFood = false; Eat(fid); }, [&]() { askedFood = false; });
            }
            return;
        }
        if (it && it->kind == ItemKind::Put && first) {
            if (world.ghostValid) {
                world.placed.push_back({id, world.ghostPos.x, world.ghostPos.y, world.ghostPos.z, world.ghostRotY, 1.0f, 0, 0, false, {}});
                inv.Remove(id, 1); boy.TriggerAction(false, true); audio.Play("place"); ui.ShowFeed(it->name + " diletakkan");
            } else {
                PlacedObj* bt = world.NearBoat({ps.x, ps.y, ps.z});
                if (bt) {
                    int bidx = int(bt - world.placed.data());
                    std::string t; boats.Board(*bt, bidx, ps, audio, t); ui.ShowFeed(t);
                } else ui.ShowFeed("Tidak bisa diletakkan di sini");
            }
            return;
        }

        actionCd = 0.4f; ps.at = 0.38f; ps.pn++;
        boy.TriggerAction(it && it->kind == ItemKind::Tool, false);

        if (first) {
            int pIdx = -1; float pd = 1e9f;
            for (int i = 0; i < int(world.placed.size()); ++i) {
                const auto& p = world.placed[i];
                if (p.id == "perahu") continue;
                float dx = p.x - ps.x, dz = p.z - ps.z, d = std::sqrt(dx * dx + dz * dz);
                float rngD = p.id == "tenda" ? 4.8f : 2.4f;
                if (d < rngD && (d < 0.9f || (dx * fw.x + dz * fw.y) / d > 0.4f) && d < pd) { pd = d; pIdx = i; }
            }
            bool isAxe = it && it->tool == "axe";
            if (pIdx >= 0 && (isAxe || (id.empty() && world.placed[pIdx].id != "tenda"))) {
                std::string pid = world.placed[pIdx].id;
                if (inv.FreeRoom(pid) < 1) { ui.ShowFeed("Tas penuh"); return; }
                if (pid == "tenda" && hasBedSpawn && std::abs(bedSpawn.x - world.placed[pIdx].x) < 0.1f) hasBedSpawn = false;
                world.placed.erase(world.placed.begin() + pIdx);
                inv.Add(pid, 1); audio.Play("pick"); boy.TriggerAction(false, true);
                const ItemDef* pdDef = GameData::Get().FindItem(pid);
                ui.ShowFeed((pdDef ? pdDef->name : pid) + " diambil");
                return;
            }
        }
        // Sleep in tent
        for (int i = 0; i < int(world.placed.size()); ++i) {
            const auto& p = world.placed[i];
            if (p.id == "tenda" && (p.x - ps.x)*(p.x - ps.x) + (p.z - ps.z)*(p.z - ps.z) < 21.0f) {
                if (weather.dayLight < 0.45f || !weather.dc) {
                    sleeping = true; sleepTentIdx = i; sleepT = 0; sleepFrom = {ps.x, ps.y, ps.z}; ps.sl = 1.0f; ps.sit = false;
                } else ui.ShowFeed("Belum mengantuk. Tidur hanya malam hari.");
                return;
            }
        }
        // Hit Tree/Rock/Bush
        Chunk* ch = nullptr;
        if (WorldObject* wo = world.FindTarget({ps.x, ps.y, ps.z}, fw, &ch)) {
            const ObjDef& def = GameData::Get().objects.at(int(wo->type));
            if (def.need > 0 && (!it || it->tool != "pick")) { ui.ShowFeed("Butuh beliung untuk ini"); audio.Play("hit"); return; }
            int dmg = (it && it->tool == def.tool) ? it->power : 1;
            wo->hp -= dmg;
            wo->shakeRot = (rng.Next() < 0.5f ? -1.0f : 1.0f) * 8.0f;
            audio.Play(def.tool == "axe" ? "chop" : def.tool == "pick" ? "mine" : "pick");
            if (wo->hp <= 0 && ch) {
                world.removed.insert(wo->key);
                if (def.tree) {
                    Vec2 dir{wo->x - ps.x, wo->z - ps.z}; if (dir.Len() < 0.05f) dir = fw; dir = dir * (1.0f / dir.Len());
                    world.falling.push_back({wo->type, {wo->x, wo->y, wo->z}, dir, 0.04f, 0.2f,
                        GameData::TreeHeight(wo->type) * wo->scale, wo->rotY * kRad2Deg, 0, wo->scale, false, false, false,
                        def.drops, def.dropMin, def.dropMax});
                    audio.Play("hit");
                } else {
                    for (const auto& drId : def.drops) {
                        int n = def.dropMin + rng.RangeInt(0, def.dropMax - def.dropMin + 1);
                        float a = rng.Next() * kTau, s = 1.0f + rng.Next() * 1.8f;
                        world.SpawnDrop(drId, n, {wo->x, wo->y + 0.5f, wo->z}, {std::cos(a)*s, 4.0f + rng.Next()*2.0f, std::sin(a)*s});
                    }
                    if (wo->type == ObjType::Grass && rng.Next() < 0.25f) world.SpawnDrop("beri", 1, {wo->x, wo->y+0.5f, wo->z}, {0, 4.0f, 0});
                }
                for (size_t k = 0; k < ch->objs.size(); ++k) if (&ch->objs[k] == wo) { ch->objs.erase(ch->objs.begin() + k); break; }
            }
            return;
        }
        // Board boat or drink water
        if (first) {
            if (PlacedObj* bt = world.NearBoat({ps.x, ps.y, ps.z})) {
                int bidx = int(bt - world.placed.data());
                std::string t; boats.Board(*bt, bidx, ps, audio, t); ui.ShowFeed(t); return;
            }
        }
        if (ps.sw || world.H(ps.x + fw.x * 1.7f, ps.z + fw.y * 1.7f) < -0.3f) {
            ps.th = std::min(100.0f, ps.th + 15.0f); ui.ShowFeed("+Air minum"); audio.Play("drink");
        }
    }

    void Respawn() {
        ps.sit = false; ps.sitA = 0; ps.boatIdx = -1; boats.Reset();
        ps.hp = 100; ps.hu = 80; ps.th = 80; ps.st = 100; ps.tp = 36.6f; ps.wet = 0;
        ps.vx = ps.vz = 0; ps.run = false; ps.exh = false; sleeping = false; ui.sleepFade = 0;
        boy.ResetAnim();
        ps.x = hasBedSpawn ? bedSpawn.x : spawn.x;
        ps.z = hasBedSpawn ? bedSpawn.y : spawn.y;
        ps.y = std::max(world.H(ps.x, ps.z), -0.95f);
        world.UpdateChunks(ps.x, ps.z, GetViewRadius(), true);
    }

    void StepSleep(float dt) {
        if (sleepTentIdx < 0 || sleepTentIdx >= int(world.placed.size())) { sleeping = false; ps.sl = 0; ui.sleepFade = 0; return; }
        const PlacedObj& tent = world.placed[sleepTentIdx];
        constexpr float walk = 1.3f, turn = 1.7f, sit = 2.4f, lie = 3.6f, fo = 3.7f, sleepEnd = 5.0f, fi = 6.0f, up0 = 6.3f, up1 = 7.5f, st1 = 8.6f, sd1 = 9.3f, outT = 10.1f;
        float pt = sleepT, t = pt + dt; sleepT = t; ps.slt = t; ps.sl = 1.0f;
        float yb = tent.y + 0.38f;
        Vec2 bed{tent.x - std::sin(tent.ry) * 0.69f, tent.z - std::cos(tent.ry) * 0.69f};
        Vec2 exitP{tent.x + std::sin(tent.ry) * 2.6f, tent.z + std::cos(tent.ry) * 2.6f};

        if (t < walk) {
            float a = Smooth(Clamp01(t / walk));
            ps.x = Lerp(sleepFrom.x, bed.x, a); ps.z = Lerp(sleepFrom.z, bed.y, a);
            ps.y = Lerp(sleepFrom.y, yb, a); ps.slsp = 0.6f;
        } else if (t < sd1) {
            ps.x = bed.x; ps.z = bed.y; ps.y = yb; ps.slsp = 0; ps.ry = tent.ry;
        } else {
            float a = Smooth(Clamp01((t - sd1) / (outT - sd1)));
            ps.x = Lerp(bed.x, exitP.x, a); ps.z = Lerp(bed.y, exitP.y, a);
            ps.y = Lerp(yb, world.Ground(exitP.x, exitP.y, ps.y), a); ps.slsp = 0.6f;
        }
        ps.sitA = t < turn ? 0 : t < sit ? Smooth(Clamp01((t - turn)/(sit - turn))) : t < st1 ? 1.0f : 1.0f - Smooth(Clamp01((t - st1)/(sd1 - st1)));
        ps.lieA = t < sit ? 0 : t < lie ? Smooth(Clamp01((t - sit)/(lie - sit))) : t < up0 ? 1.0f : 1.0f - Smooth(Clamp01((t - up0)/(up1 - up0)));
        ps.str  = t < up1 ? 0 : t < st1 ? std::sin(kPi * (t - up1) / (st1 - up1)) : 0;
        if (pt < fo && t >= fo) { ui.sleepFade = 1.0f; ui.ShowFeed("Zzz..."); }
        if (pt < sleepEnd && t >= sleepEnd) {
            gameT = 0.02f; ps.st = 100; ps.tp = 36.6f; ps.wet = 0; ps.exh = false;
            day++; ps.hp = std::min(100.0f, ps.hp + 25.0f); hasBedSpawn = true; bedSpawn = {tent.x, tent.z};
            SaveCurrentWorld(); ui.ShowFeed("Titik spawn disimpan di tenda ini");
        }
        if (pt < fi && t >= fi) { ui.sleepFade = 0; ui.ShowFeed("Hari ke-" + std::to_string(day) + " · Selamat pagi!"); }
        if (t >= outT) { sleeping = false; ps.sl = 0; ps.sitA = ps.lieA = ps.str = ps.slsp = 0; ui.sleepFade = 0; }
    }

    void StepGame(float dt) {
        simNow += dt;
        float sdt = dt * fishing.timeScale;
        boats.waveTime += sdt;

        TerrainInfo ti = WorldGen::Info(ps.x, ps.z, seed);
        bool snowB = (ti.biome == Biome::Snow || GameData::AmbientTemp(ti.biome) < 0);
        bool shel = world.TentCover(ps.x, ps.z);
        int gfx = Clamp(int(std::round(settings.gfx)), 0, 3);
        float fDayMsg = 0;
        weather.Step(sdt, gameT, day, fDayMsg, audio, water, {ps.x, ps.y, ps.z}, ti.biome, snowB, shel, shel ? 1.0f : 0.0f, settings.dark, gfx, seed);
        if (fDayMsg > 0.5f) ui.ShowFeed("Hari ke-" + std::to_string(day));

        if (sleeping) StepSleep(sdt);
        actionCd -= sdt;

        bool busy = ui.IsBusy() || sleeping;
        if (!busy) {
            // Movement
            ps.mv = 0;
            if (ps.sit && (ps.boatIdx >= 0 || ps.sw || ps.air || ps.hp <= 0)) SetSit(false, true);
            ps.sitA = Clamp01(ps.sitA + (ps.sit ? sdt / 0.6f : -sdt / 0.4f));
            if (ps.boatIdx < 0) {
                float mg = std::min(1.0f, std::hypot(ui.joyX, ui.joyY));
                if (ps.sit && mg > 0.35f) SetSit(false);
                bool move = mg > 0.15f && !ps.sit;
                float tvx = 0, tvz = 0; ps.runNow = false; ps.moving = false;
                if (move) {
                    ps.mv = mg; ps.moving = true;
                    float sy = std::sin(yaw), cy = std::cos(yaw);
                    float vx = sy * -ui.joyY + cy * ui.joyX, vz = cy * -ui.joyY - sy * ui.joyX;
                    float n = std::max(1e-4f, std::hypot(vx, vz));
                    float ux = vx / n, uz = vz / n;
                    bool run = ps.run && !ps.exh && !ps.sw && mg > 0.35f && ps.st > 0;
                    ps.runNow = run;
                    float sp = 5.0f * mg * (1 - 0.85f * ps.sitA) * (ps.sw ? 0.5f : 1 - 0.45f * ps.wd) * (1 - 0.35f * inv.BagK()) * (run ? 1.7f : 1.0f);
                    tvx = ux * sp; tvz = uz * sp;
                    ps.ry += WrapAngle(std::atan2(vx, vz) - ps.ry) * std::min(1.0f, sdt * 12.0f);
                    ps.wk += sdt * 10.0f * (run ? 1.45f : 1.0f);
                } else ps.wk = 0;

                float grip = ti.biome == Biome::Snow ? 4.5f : 14.0f;
                if (ps.air) grip = 3.0f;
                ps.vx += (tvx - ps.vx) * std::min(1.0f, sdt * grip);
                ps.vz += (tvz - ps.vz) * std::min(1.0f, sdt * grip);
                float spd = std::hypot(ps.vx, ps.vz);
                if (spd > 0.04f) {
                    float dx = ps.vx * sdt, dz = ps.vz * sdt;
                    if (world.CanOccupy(ps.x + dx, ps.z + dz, ps.y)) { ps.x += dx; ps.z += dz; }
                    else if (world.CanOccupy(ps.x + dx, ps.z, ps.y)) { ps.x += dx; ps.vz = 0; }
                    else if (world.CanOccupy(ps.x, ps.z + dz, ps.y)) { ps.z += dz; ps.vx = 0; }
                    else { ps.vx = ps.vz = 0; }
                    if (!ps.air && !ps.sw && !ps.sit) {
                        walkAccum += spd * sdt;
                        if (walkAccum > (ps.runNow ? 2.3f : 1.75f)) { walkAccum = 0; audio.StepSound(ti.biome, ps.runNow, ps.wd > 0.25f, weather.wg > 0.5f); }
                    }
                } else ps.vx = ps.vz = 0;
            }

            // Survival stats
            float DK = difficulty == 0 ? 0.6f : difficulty == 2 ? 1.5f : 1.0f;
            float A = GameData::AmbientTemp(ti.biome) + (weather.dayLight - 0.5f) * 13.0f - weather.cl * 2.5f - weather.K * (snowB ? 1.0f : 4.0f);
            float heat = world.HeatNear({ps.x, ps.y, ps.z}, inv.HeldId());
            if (ps.sw) ps.wet = std::min(1.0f, ps.wet + sdt * 0.5f);
            else ps.wet = std::max(0.0f, ps.wet - sdt * (0.01f + heat * 0.006f));
            float E = A + heat - 7.0f * ps.wet;
            float tg = 36.6f; if (E < 14) tg -= (14 - E) * 0.2f; else if (E > 31) tg += (E - 31) * 0.17f;
            ps.tp += (Clamp(tg, 30, 41) - ps.tp) * std::min(1.0f, sdt * 0.02f);
            ps.cold = Clamp01((35.4f - ps.tp) / 2.2f); ps.hot = Clamp01((ps.tp - 37.6f) / 2.0f);
            ps.hu = std::max(0.0f, ps.hu - 0.35f * DK * sdt);
            ps.th = std::max(0.0f, ps.th - 0.50f * DK * sdt);
            if (ps.hu <= 0 || ps.th <= 0 || ps.tp < 33.6f || ps.tp > 39.4f) ps.hp -= 1.5f * sdt;
            else if (ps.hu > 50 && ps.th > 50) ps.hp = std::min(100.0f, ps.hp + sdt);

            float cost = ps.sw ? (ps.moving ? 4.0f : 1.0f) : ps.runNow ? 15.0f * (1 + inv.BagK()) : 0.0f;
            float reg = (!ps.sw && !ps.runNow) ? (ps.moving ? 6.0f : 15.0f) : 0.0f;
            ps.st = Clamp(ps.st - cost * sdt + reg * sdt, 0.0f, 100.0f);
            if (ps.st <= 0 && !ps.exh) { ps.exh = true; ps.run = false; ui.ShowFeed("Kehabisan napas!"); }
            if (ps.exh && ps.st >= 28) ps.exh = false;
            if (ps.hp <= 0) { ui.screen = RimbaUI::Screen::Death; audio.Play("die"); }

            // Physics & Swimming
            if (ps.boatIdx >= 0) {
                std::string bt; int bv = 0;
                boats.Step(sdt, world, water, ps, audio, yaw, ui.camDragging, bt, bv);
                if (!bt.empty()) ui.ShowFeed(bt); if (bv) Vibrate(bv);
            } else {
                float gh = world.H(ps.x, ps.z), dep = -0.35f - gh;
                bool onDeck = world.BoatDeck(ps.x, ps.z) > -1e8f;
                ps.wd = Clamp01((dep - 0.12f) / 0.7f);
                if (!ps.sw && dep > 1.4f && !onDeck) { ps.sw = true; ps.sa = 0; audio.Play("splash"); Vibrate(25); }
                else if (ps.sw && (dep < 1.05f || onDeck)) { ps.sw = false; ps.air = false; ps.vy = 0; audio.Play("splash"); }

                if (ps.sw) {
                    ps.sa += ((ps.mv > 0.15f ? 1.0f : 0.0f) - ps.sa) * std::min(1.0f, sdt * 3.5f);
                    float fl = std::max(gh + 0.2f, -1.8f + 0.74f * ps.sa + WaterSystem::WaveHeightWorld(ps.x, ps.z, boats.waveTime, seed));
                    if (ps.air) { ps.vy -= 14.0f * sdt; ps.y += ps.vy * sdt; if (ps.y <= fl && ps.vy <= 0) { ps.y = fl; ps.vy = 0; ps.air = false; audio.Play("splash"); } }
                    else ps.y += (fl - ps.y) * std::min(1.0f, sdt * 4.0f);
                } else {
                    float gy = world.Ground(ps.x, ps.z, ps.y);
                    if (ps.air) {
                        ps.vy -= 22.0f * sdt; ps.y += ps.vy * sdt;
                        if (ps.y <= gy && ps.vy <= 0) {
                            float v = -ps.vy;
                            if (v > 14.0f) { int dm = int((v - 14.0f) * 3.4f); Hurt(dm); ui.ShowFeed("Jatuh! -" + std::to_string(dm) + " HP"); }
                            ps.y = gy; ps.vy = 0; ps.air = false;
                        }
                    } else if (ps.y - gy > 0.6f) { ps.air = true; ps.vy = 0; }
                    else ps.y += (gy - ps.y) * std::min(1.0f, sdt * 12.0f);
                }
            }
            if (ui.aimHeld && ps.boatIdx < 0 && !ps.sit) ps.ry += WrapAngle(yaw - ps.ry) * std::min(1.0f, sdt * 12.0f);
            if (ui.actHeld && actionCd <= 0.0f) DoAction(false);
        }

        ps.at = std::max(0.0f, ps.at - sdt);

        // Pose unboarded boats & update drops / falling trees
        for (int i = 0; i < int(world.placed.size()); ++i) {
            if (world.placed[i].id == "perahu" && i != ps.boatIdx) boats.Pose(world.placed[i], sdt, false, world.seed);
        }
        for (int i = int(world.falling.size()) - 1; i >= 0; --i) {
            auto& f = world.falling[i];
            if (!f.landed) {
                f.w += (3.3f * std::sin(f.angle) + 0.45f) * sdt; f.angle += f.w * sdt;
                if (f.angle >= 1.5f) {
                    f.angle = 1.5f;
                    if (!f.dropped) {
                        f.dropped = true;
                        for (const auto& id : f.drops) {
                            int n = f.dropMin + rng.RangeInt(0, f.dropMax - f.dropMin + 1);
                            float x = f.pos.x + f.dir.x * f.length * 0.55f, z = f.pos.z + f.dir.y * f.length * 0.55f;
                            world.SpawnDrop(id, n, {x, world.H(x, z) + 0.6f, z}, {(rng.Next()-0.5f)*1.2f, 3.0f, (rng.Next()-0.5f)*1.2f});
                        }
                    }
                    if (f.w > 0.9f) { f.w = -f.w * 0.24f; audio.Play("hit"); Vibrate(35); } else { f.w = 0; f.landed = true; }
                }
            } else f.rest += sdt;
            if (f.rest > 2.2f) world.falling.erase(world.falling.begin() + i);
        }
        for (int i = int(world.drops.size()) - 1; i >= 0; --i) {
            auto& d = world.drops[i]; d.age += sdt;
            if (d.age > 900.0f) { world.drops.erase(world.drops.begin() + i); continue; }
            float gh = world.H(d.pos.x, d.pos.z);
            d.vel.y -= 18.0f * sdt; d.pos += d.vel * sdt;
            if (gh < -0.35f && !GameData::IsHeavy(d.id)) {
                float sf = -0.3f + std::sin(simNow * 1.4f + d.ph) * 0.03f;
                if (d.pos.y <= sf && d.vel.y <= 0) { d.pos.y = sf; d.vel.y = 0; d.vel.x *= 0.95f; d.vel.z *= 0.95f; }
            } else {
                float fy = gh + 0.16f;
                if (d.pos.y <= fy && d.vel.y <= 0) { d.pos.y = fy; if (d.vel.y < -1.6f) d.vel.y = -d.vel.y * 0.38f; else d.vel = {0,0,0}; }
            }
            if (d.age > d.pd && !busy && ps.hp > 0) {
                float dd = std::hypot(ps.x - d.pos.x, ps.z - d.pos.z);
                if (dd < 1.15f) {
                    int rm = inv.FreeRoom(d.id);
                    if (rm > 0) {
                        int tk = std::min(d.n, rm); std::string tf; inv.Add(d.id, tk, &tf); ui.ShowFeed(tf);
                        d.n -= tk; audio.Play("pick");
                        if (d.n <= 0) world.drops.erase(world.drops.begin() + i);
                    }
                } else if (dd < 2.8f && d.age > 0.9f) {
                    d.pos = Lerp(d.pos, {ps.x, ps.y + 0.8f, ps.z}, std::min(1.0f, sdt * 7.0f));
                }
            }
        }

        world.UpdateChunks(ps.x, ps.z, GetViewRadius(), false);
        std::string fireMsg;
        world.StepVisuals(sdt, simNow, weather.RainX(), {ps.x, ps.y, ps.z}, fireMsg);
        if (!fireMsg.empty()) ui.ShowFeed(fireMsg);

        // 1:1 Swimming & Wading Ripples + Splash Spray + Held Water Glass Drips
        {
            float gh = world.H(ps.x, ps.z);
            bool onDeck = world.BoatDeck(ps.x, ps.z) > -1e8f;
            water.UpdatePlayerRipples(sdt, ps.x, ps.z, ps.vy, gh, started, ps.air, ps.sw,
                                      ps.boatIdx >= 0, onDeck, ps.mv, boats.waveTime);
            if (waterDripTimer > 0.0f) {
                waterDripTimer -= sdt;
                Vec3 hp = boy.handRWorld.TransformPoint({0, 0.04f, 0.08f});
                if (rng.Next() < sdt * 30.0f) {
                    water.Drop({hp.x + (rng.Next()-0.5f)*0.03f, hp.y + 0.14f, hp.z + (rng.Next()-0.5f)*0.03f},
                               {(rng.Next()-0.5f)*0.45f, 0.45f + rng.Next()*0.45f, (rng.Next()-0.5f)*0.45f},
                               0.055f + rng.Next()*0.035f, 0.45f + rng.Next()*0.25f);
                }
            }
        }
        water.Step(sdt, boats.waveTime);

        boy.RebuildHeld(ps.boatIdx >= 0 ? "" : inv.HeldId());
        fishing.Step(sdt, simNow, ps, world, water, boats, inv, audio, ui.leftHeld, ui.rightHeld, ui.reelHeld, busy, fireMsg, fovDeg);
        if (!fireMsg.empty()) ui.ShowFeed(fireMsg);

        boy.UpdateAnimation(ps, world, sdt, simNow, busy, boats.wheelAngle,
                            fishing.hasRodPose, fishing.twoHand, fishing.legPose,
                            fishing.poseArmR, fishing.poseForeR, fishing.poseArmL, fishing.poseForeL, fishing.poseKneeDeg);

        world.UpdateGhost(ps.boatIdx >= 0 ? "" : inv.HeldId(), {ps.x, ps.y, ps.z}, {std::sin(ps.ry), std::cos(ps.ry)}, ps.ry);

        // Camera Update
        zs += (zoomMul - zs) * std::min(1.0f, dt * 12.0f);
        int zIdx = int(Clamp(std::round(settings.zoom), 0, 2));
        float baseD = zIdx == 0 ? 10.0f : zIdx == 1 ? 7.0f : 4.5f;
        float d0 = baseD * zs * (ps.boatIdx >= 0 ? 1.7f : 1.0f);
        float ty = ps.y + 1.6f - 0.78f * Smooth(ps.sitA) - 0.55f * Smooth(ps.lieA) + (ps.boatIdx >= 0 ? 0.9f : 0);
        if (d0 < 1.0f) {
            float cp = std::cos(pitch);
            camPos = {ps.x + std::sin(yaw)*0.12f, ty, ps.z + std::cos(yaw)*0.12f};
            camTarget = camPos + Vec3{std::sin(yaw)*cp, -std::sin(pitch), std::cos(yaw)*cp};
        } else {
            float d = Clamp(d0, 1.2f, 24.0f), pc = std::max(pitch, 0.08f), cp = std::cos(pc);
            camPos = {ps.x - std::sin(yaw)*cp*d, ty + std::sin(pc)*d, ps.z - std::cos(yaw)*cp*d};
            camPos.y = std::max(camPos.y, std::max(world.H(camPos.x, camPos.z), -0.3f) + 1.0f);
            camTarget = {ps.x, ty + (pitch < 0.08f ? (0.08f - pitch) * 14.0f : 0), ps.z};
        }
        fishing.UpdateLineAndCamera(boy.handRWorld.TransformPoint({0,0.2f,2.0f}), camPos, camTarget, ps, world, sdt);

        saveTimer += dt;
        if (saveTimer > 30.0f) { saveTimer = 0; if (settings.autoSave) SaveCurrentWorld(); }
    }

    void RenderScene() {
        int gfx = Clamp(int(std::round(settings.gfx)), 0, 3);
        textures.SetTreeDetail(gfx >= 3);
        int targetShRes = (gfx >= 3) ? 2048 : 1024;
        if (hasShadowFbo && shadowRes != targetShRes) BuildShadowFBO(targetShRes);
        bool useShadows = (gfx >= 2 && hasShadowFbo);
        float useAces = (gfx >= 3) ? 1.0f : 0.0f;

        // 1. Directional Shadow Pass
        Mat4 lightVP = Mat4::Identity();
        if (useShadows) {
            Vec3 ld = weather.sunDir.Normalized();
            float qx = (gfx >= 3) ? std::round(ps.x) : ps.x, qz = (gfx >= 3) ? std::round(ps.z) : ps.z;
            Vec3 lightPos = Vec3{qx, ps.y, qz} + ld * 60.0f;
            Mat4 lv = Mat4::LookAtLH(lightPos, {qx, ps.y, qz}, {0, 1, 0});
            Mat4 lp = Mat4::OrthoLH(45.0f, 45.0f, 1.0f, 180.0f);
            lightVP = lp * lv;
            glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
            glViewport(0, 0, shadowRes, shadowRes);
            glClear(GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);
            glEnable(GL_CULL_FACE);
            glUseProgram(shaders.shadow.prog);
            auto shDraw = [&](const GPUMesh& m, const Mat4& M) { shaders.shadow.SetM4("u_mvp", lightVP * M); m.Draw(); };
            for (const auto& kv : world.chunks) {
                for (const auto& o : kv.second.objs) {
                    if ((o.x - ps.x)*(o.x - ps.x) + (o.z - ps.z)*(o.z - ps.z) > 2200.0f) continue;
                    Mat4 M = Mat4::TRS({o.x, o.y, o.z}, Quat::EulerDeg(0, o.rotY * kRad2Deg, o.shakeRot), {o.scale, o.scale, o.scale});
                    if (o.type == ObjType::Tree) { shDraw(objMeshes.trunkTree, M); shDraw(objMeshes.crownTree, M); }
                    else if (o.type == ObjType::Birch) { shDraw(objMeshes.trunkBirch, M); shDraw(objMeshes.crownBirch, M); }
                    else if (o.type == ObjType::AutumnTree) { shDraw(objMeshes.trunkAutumn, M); shDraw(objMeshes.crownAutumn, M); }
                    else if (o.type == ObjType::Pine) { shDraw(objMeshes.trunkPine, M); shDraw(objMeshes.crownPine, M); }
                    else if (o.type == ObjType::Cactus) { shDraw(objMeshes.cactus[o.variant % 3], M); }
                    else if (o.type == ObjType::Rock) shDraw(objMeshes.rock, M);
                    else if (o.type == ObjType::Ore) shDraw(objMeshes.ore, M);
                    else if (o.type == ObjType::Bush) { shDraw(objMeshes.bushWood, M); }
                }
            }
            for (const auto& p : world.placed) {
                Mat4 M = Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(p.bs.pitch * kRad2Deg, p.ry * kRad2Deg, p.bs.roll * kRad2Deg), {1,1,1});
                if (p.id == "perahu") shDraw(objMeshes.boatHull, M);
                else if (p.id == "tenda") shDraw(objMeshes.tentMesh, M);
            }
            shDraw(boy.torsoM, boy.boneWorld[B_SPINE]);
            shDraw(boy.headM, boy.boneWorld[B_HEAD]);
            shDraw(boy.hipsM, boy.boneWorld[B_HIPS]);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        // 2. Main Camera Pass
        glViewport(0, 0, winW, winH);
        glClearColor(weather.horCol.x, weather.horCol.y, weather.horCol.z, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);

        Mat4 view = Mat4::LookAtLH(camPos, camTarget, {0, 1, 0});
        Mat4 proj = Mat4::PerspectiveLH(fovDeg, winW / float(std::max(1, winH)), 0.1f, 260.0f);
        Mat4 vp = proj * view;

        // SkyDome, Stars & Overcast Sky Veil
        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        glUseProgram(shaders.sky.prog);
        shaders.sky.SetM4("u_mvp", vp * Mat4::TRS(camPos, Quat::Identity(), {210, 210, 210}));
        shaders.sky.SetV3("u_hor", weather.horCol);
        shaders.sky.SetV3("u_mid", weather.midCol);
        shaders.sky.SetV3("u_zen", weather.zenCol);
        shaders.sky.SetV3("u_sunDir", weather.sunDir);
        shaders.sky.SetV3("u_moonDir", weather.moonDir);
        shaders.sky.SetF1("u_sunset", weather.sunsetF);
        shaders.sky.SetF1("u_night", weather.nightF);
        shaders.sky.SetF1("u_glowK", weather.glowK);
        shaders.sky.SetF1("u_cloudCov", weather.cl);
        shaders.sky.SetF1("u_aces", useAces);
        objMeshes.skyDome.Draw();

        if (weather.nightF > 0.04f) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(shaders.unlit.prog);
            shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(camPos, Quat::EulerDeg(0, gameT * 180.0f, 0), {205, 205, 205}));
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.white); shaders.unlit.SetI1("u_tex", 0);
            shaders.unlit.SetV4("u_tint", {1, 1, 1, weather.nightF * 0.9f});
            objMeshes.starPoints.Draw();
            glDisable(GL_BLEND);
        }
        if (weather.cl > 0.02f) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(shaders.overcast.prog);
            shaders.overcast.SetM4("u_mvp", vp * Mat4::TRS(camPos, Quat::Identity(), {202, 202, 202}));
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.overcast); shaders.overcast.SetI1("u_tex", 0);
            float l = weather.dayLight, fl = weather.flash;
            shaders.overcast.SetF1("u_opacity", Clamp01(weather.cl * 1.1f - 0.08f) * 0.88f);
            shaders.overcast.SetV3("u_color", {0.5f * l + 0.1f + fl * 0.5f, 0.53f * l + 0.12f + fl * 0.5f, 0.6f * l + 0.16f + fl * 0.55f});
            shaders.overcast.SetV2("u_offset", weather.ovOffsetX, 0.0f);
            objMeshes.overcastDome.Draw();
            glDisable(GL_BLEND);
        }
        glDepthMask(GL_TRUE);
        glEnable(GL_CULL_FACE);

        Vec4 ptLights[4]; Vec3 ptCols[4];
        world.FillPointLights({ps.x, ps.y, ps.z}, ptLights, ptCols);
        float fogF = GetFogFar(), fogN = fogF * 0.25f;

        // Terrain
        glUseProgram(shaders.terrain.prog);
        shaders.terrain.SetM4("u_mvp", vp);
        shaders.terrain.SetM4("u_lightVP", lightVP);
        shaders.terrain.SetV3("u_camPos", camPos);
        shaders.terrain.SetF1("u_useTex", gfx >= 1 ? 1.0f : 0.0f);
        shaders.terrain.SetF1("u_useShadow", useShadows ? 1.0f : 0.0f);
        shaders.terrain.SetF1("u_shSize", float(shadowRes));
        shaders.terrain.SetF1("u_aces", useAces);
        shaders.terrain.SetF1("u_time", simNow);
        shaders.terrain.SetF1("u_day", weather.dayLight);
        shaders.terrain.SetF1("u_wetDark", 1.0f - 0.3f * weather.wg);
        shaders.terrain.SetV3("u_sunDir", weather.sunDir);
        shaders.terrain.SetV3("u_sunCol", weather.sunCol);
        shaders.terrain.SetV3("u_ambCol", weather.ambCol);
        shaders.terrain.SetV3("u_hemiSky", weather.hemiSky);
        shaders.terrain.SetV3("u_hemiGnd", weather.hemiGnd);
        shaders.terrain.SetV3("u_fogCol", weather.horCol);
        shaders.terrain.SetF1("u_fogNear", fogN);
        shaders.terrain.SetF1("u_fogFar", fogF);
        for (int i = 0; i < 4; ++i) {
            char pn[16], pc[16]; std::snprintf(pn, 16, "u_pts[%d]", i); std::snprintf(pc, 16, "u_ptCols[%d]", i);
            shaders.terrain.SetV4(pn, ptLights[i]); shaders.terrain.SetV3(pc, ptCols[i]);
        }
        GLuint tTex[7] = {textures.grass, textures.rock, textures.sand, textures.snow, textures.macro, textures.water, useShadows ? shadowTex : textures.white};
        const char* tNames[7] = {"u_grass", "u_rock", "u_sand", "u_snow", "u_macro", "u_water", "u_shadowMap"};
        for (int i = 0; i < 7; ++i) {
            glActiveTexture(GL_TEXTURE0 + i);
            glBindTexture(GL_TEXTURE_2D, tTex[i]);
            shaders.terrain.SetI1(tNames[i], i);
        }
        for (const auto& kv : world.chunks) kv.second.mesh.Draw();

        // Objects Setup Helper
        auto bindObjProg = [&](const Mat4& M, GLuint tex = 0, Vec4 tint = {1,1,1,1}, Vec3 emissive = {0,0,0}) {
            glUseProgram(shaders.object.prog);
            shaders.object.SetM4("u_model", M);
            shaders.object.SetM4("u_vp", vp);
            shaders.object.SetM4("u_lightVP", lightVP);
            shaders.object.SetV3("u_camPos", camPos);
            shaders.object.SetF1("u_hasTex", tex ? 1.0f : 0.0f);
            shaders.object.SetF1("u_useShadow", useShadows ? 1.0f : 0.0f);
            shaders.object.SetF1("u_shSize", float(shadowRes));
            shaders.object.SetF1("u_aces", useAces);
            shaders.object.SetV4("u_tint", tint);
            shaders.object.SetV3("u_emissive", emissive);
            shaders.object.SetV3("u_sunDir", weather.sunDir);
            shaders.object.SetV3("u_sunCol", weather.sunCol);
            shaders.object.SetV3("u_ambCol", weather.ambCol);
            shaders.object.SetV3("u_hemiSky", weather.hemiSky);
            shaders.object.SetV3("u_hemiGnd", weather.hemiGnd);
            shaders.object.SetV3("u_fogCol", weather.horCol);
            shaders.object.SetF1("u_fogNear", fogN);
            shaders.object.SetF1("u_fogFar", fogF);
            for (int i = 0; i < 4; ++i) {
                char pn[16], pc[16]; std::snprintf(pn, 16, "u_pts[%d]", i); std::snprintf(pc, 16, "u_ptCols[%d]", i);
                shaders.object.SetV4(pn, ptLights[i]); shaders.object.SetV3(pc, ptCols[i]);
            }
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex ? tex : textures.white); shaders.object.SetI1("u_tex", 0);
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, useShadows ? shadowTex : textures.white); shaders.object.SetI1("u_shadowMap", 1);
        };

        // Opaque World Objects (with Rock, Bark & Cactus textures!)
        for (const auto& kv : world.chunks) {
            for (const auto& o : kv.second.objs) {
                if ((o.x - ps.x)*(o.x - ps.x) + (o.z - ps.z)*(o.z - ps.z) > fogF * fogF + 400.0f) continue;
                Mat4 M = Mat4::TRS({o.x, o.y, o.z}, Quat::EulerDeg(0, o.rotY * kRad2Deg, o.shakeRot), {o.scale, o.scale, o.scale});
                if (o.type == ObjType::Tree) { bindObjProg(M, textures.barkTree); objMeshes.trunkTree.Draw(); }
                else if (o.type == ObjType::Birch) { bindObjProg(M, textures.barkBirch); objMeshes.trunkBirch.Draw(); }
                else if (o.type == ObjType::AutumnTree) { bindObjProg(M, textures.barkAutumn); objMeshes.trunkAutumn.Draw(); }
                else if (o.type == ObjType::Pine) { bindObjProg(M, textures.barkPine); objMeshes.trunkPine.Draw(); }
                else if (o.type == ObjType::Cactus) { bindObjProg(M); objMeshes.cactus[o.variant % 3].Draw(); }
                else if (o.type == ObjType::Rock) { bindObjProg(M, textures.rock); objMeshes.rock.Draw(); }
                else if (o.type == ObjType::Ore) { bindObjProg(M, textures.rock); objMeshes.ore.Draw(); }
                else if (o.type == ObjType::Bush) { bindObjProg(M, textures.barkTree); objMeshes.bushWood.Draw(); bindObjProg(M); objMeshes.bushBerries.Draw(); }
            }
        }

        // Textured Wind-Swayed Foliage Canopies, Pine Boughs, Bush Leaves & Curved Grass Tufts
        glDisable(GL_CULL_FACE);
        glUseProgram(shaders.foliage.prog);
        shaders.foliage.SetM4("u_vp", vp);
        shaders.foliage.SetV3("u_camPos", camPos);
        shaders.foliage.SetF1("u_windAmp", gfx >= 3 ? (1.0f + 1.8f * weather.wind) : 0.0f);
        shaders.foliage.SetF1("u_windTime", simNow);
        shaders.foliage.SetF1("u_aces", useAces);
        shaders.foliage.SetV3("u_sunDir", weather.sunDir);
        shaders.foliage.SetV3("u_sunCol", weather.sunCol);
        shaders.foliage.SetV3("u_ambCol", weather.ambCol);
        shaders.foliage.SetV3("u_hemiSky", weather.hemiSky);
        shaders.foliage.SetV3("u_hemiGnd", weather.hemiGnd);
        shaders.foliage.SetV3("u_fogCol", weather.horCol);
        shaders.foliage.SetF1("u_fogNear", fogN);
        shaders.foliage.SetF1("u_fogFar", fogF);
        glActiveTexture(GL_TEXTURE0);
        shaders.foliage.SetI1("u_tex", 0);

        for (const auto& kv : world.chunks) {
            for (const auto& o : kv.second.objs) {
                if ((o.x - ps.x)*(o.x - ps.x) + (o.z - ps.z)*(o.z - ps.z) > fogF * fogF + 400.0f) continue;
                Mat4 M = Mat4::TRS({o.x, o.y, o.z}, Quat::EulerDeg(0, o.rotY * kRad2Deg, o.shakeRot), {o.scale, o.scale, o.scale});
                shaders.foliage.SetM4("u_model", M);
                if (o.type == ObjType::Tree) {
                    shaders.foliage.SetF1("u_hasTex", 1.0f); glBindTexture(GL_TEXTURE_2D, textures.leaf);
                    shaders.foliage.SetF1("u_swayHeight", 6.5f); objMeshes.crownTree.Draw();
                } else if (o.type == ObjType::Birch) {
                    shaders.foliage.SetF1("u_hasTex", 1.0f); glBindTexture(GL_TEXTURE_2D, textures.leaf);
                    shaders.foliage.SetF1("u_swayHeight", 6.5f); objMeshes.crownBirch.Draw();
                } else if (o.type == ObjType::AutumnTree) {
                    shaders.foliage.SetF1("u_hasTex", 1.0f); glBindTexture(GL_TEXTURE_2D, textures.leaf);
                    shaders.foliage.SetF1("u_swayHeight", 6.5f); objMeshes.crownAutumn.Draw();
                } else if (o.type == ObjType::Pine) {
                    shaders.foliage.SetF1("u_hasTex", 1.0f); glBindTexture(GL_TEXTURE_2D, textures.needle);
                    shaders.foliage.SetF1("u_swayHeight", 7.0f); objMeshes.crownPine.Draw();
                } else if (o.type == ObjType::Bush) {
                    shaders.foliage.SetF1("u_hasTex", 1.0f); glBindTexture(GL_TEXTURE_2D, textures.bushLeaf);
                    shaders.foliage.SetF1("u_swayHeight", 1.3f); objMeshes.bushLeaves.Draw();
                } else if (o.type == ObjType::Grass) {
                    shaders.foliage.SetF1("u_hasTex", 0.0f); glBindTexture(GL_TEXTURE_2D, textures.white);
                    shaders.foliage.SetF1("u_swayHeight", 1.0f); objMeshes.grassMesh.Draw();
                }
            }
        }
        glEnable(GL_CULL_FACE);

        // Falling trees
        for (const auto& f : world.falling) {
            Quat fallQ = Quat::AxisAngle({f.dir.y, 0, -f.dir.x}, f.angle) * Quat::EulerDeg(0, f.yaw, 0);
            Mat4 M = Mat4::TRS({f.pos.x, f.pos.y - (f.rest > 1.2f ? (f.rest - 1.2f)*0.6f : 0), f.pos.z}, fallQ, {f.scale, f.scale, f.scale});
            if (f.type == ObjType::Pine) { bindObjProg(M, textures.barkPine); objMeshes.trunkPine.Draw(); }
            else if (f.type == ObjType::Birch) { bindObjProg(M, textures.barkBirch); objMeshes.trunkBirch.Draw(); }
            else if (f.type == ObjType::AutumnTree) { bindObjProg(M, textures.barkAutumn); objMeshes.trunkAutumn.Draw(); }
            else { bindObjProg(M, textures.barkTree); objMeshes.trunkTree.Draw(); }

            glDisable(GL_CULL_FACE);
            glUseProgram(shaders.foliage.prog);
            shaders.foliage.SetM4("u_model", M);
            shaders.foliage.SetF1("u_hasTex", 1.0f);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, f.type == ObjType::Pine ? textures.needle : textures.leaf);
            if (f.type == ObjType::Pine) objMeshes.crownPine.Draw();
            else if (f.type == ObjType::Birch) objMeshes.crownBirch.Draw();
            else if (f.type == ObjType::AutumnTree) objMeshes.crownAutumn.Draw();
            else objMeshes.crownTree.Draw();
            glEnable(GL_CULL_FACE);
        }

        // Placed Objects (Boats, Tents, Campfires, Torches)
        for (const auto& p : world.placed) {
            if (p.id == "perahu") {
                Mat4 M = Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(p.bs.pitch * kRad2Deg, p.ry * kRad2Deg, p.bs.roll * kRad2Deg), {1,1,1});
                glDisable(GL_CULL_FACE);
                bindObjProg(M, textures.plank); objMeshes.boatHull.Draw();
                glEnable(GL_CULL_FACE);
                float wDeg = (&p - world.placed.data() == ps.boatIdx) ? -boats.wheelAngle * kRad2Deg : 0;
                Mat4 WM = M * Mat4::TRS({0, 1.83f, -0.68f}, Quat::EulerDeg(-15, 0, wDeg), {1,1,1});
                bindObjProg(WM); objMeshes.boatWheel.Draw();
            } else if (p.id == "tenda") {
                glDisable(GL_CULL_FACE);
                bindObjProg(Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(0, p.ry * kRad2Deg, 0), {1,1,1}));
                objMeshes.tentMesh.Draw();
                glEnable(GL_CULL_FACE);
            } else if (p.id == "obor") {
                bindObjProg(Mat4::TRS({p.x, p.y, p.z}, Quat::Identity(), {1,1,1}), textures.barkTree); objMeshes.torchBody.Draw();
            } else if (p.id == "api") {
                bindObjProg(Mat4::TRS({p.x, p.y, p.z}, Quat::Identity(), {1,1,1}), textures.barkTree); objMeshes.fireLogs.Draw();
            }
        }

        // Boy Character Hierarchy (hide in first person zoom)
        if ((camPos - Vec3{ps.x, ps.y + 1.2f, ps.z}).Len() > 1.1f || !started) {
            bindObjProg(boy.boneWorld[B_HIPS]);   boy.hipsM.Draw();
            bindObjProg(boy.boneWorld[B_SPINE]);  boy.torsoM.Draw();
            bindObjProg(boy.boneWorld[B_HEAD]);   boy.headM.Draw();
            bindObjProg(boy.boneWorld[B_ARM_L]);  boy.upArmM.Draw();
            bindObjProg(boy.boneWorld[B_FORE_L]); boy.foreArmM.Draw();
            bindObjProg(boy.boneWorld[B_ARM_R]);  boy.upArmM.Draw();
            bindObjProg(boy.boneWorld[B_FORE_R]); boy.foreArmM.Draw();
            bindObjProg(boy.handRWorld);          boy.handM.Draw();
            bindObjProg(boy.boneWorld[B_LEG_L]);  boy.thighM.Draw();
            bindObjProg(boy.boneWorld[B_KNEE_L]); boy.shinM.Draw();
            bindObjProg(boy.boneWorld[B_FOOT_L]); boy.footM.Draw();
            bindObjProg(boy.boneWorld[B_LEG_R]);  boy.thighM.Draw();
            bindObjProg(boy.boneWorld[B_KNEE_R]); boy.shinM.Draw();
            bindObjProg(boy.boneWorld[B_FOOT_R]); boy.footM.Draw();
            if (boy.heldMesh.vao) { bindObjProg(boy.handRWorld); boy.heldMesh.Draw(); }
        }

        // Fishing Rod / Bobber / Fish / Grill visual render
        if (fishing.rodVisible) {
            Mat4 RM = boy.handRWorld * Mat4::TRS({0,0,0}, Quat::EulerDeg(fishing.rodBasePitch, 0, 0), {1,1,1});
            Vec3 tip = RM.TransformPoint({0, 1.9f, 0});
            fishing.UpdateLineAndCamera(tip, camPos, camTarget, ps, world, 0);
            bindObjProg(boy.handRWorld * Mat4::TRS({0,0,0}, Quat::EulerDeg(65,0,0), {0.03f, 2.0f, 0.03f}));
            fishing.rodSegMesh.Draw();
        }
        if (fishing.bobVisible) {
            bindObjProg(Mat4::TRS(fishing.bobPos, Quat::Identity(), {1,1,1})); fishing.bobberMesh.Draw();
        }
        if (fishing.fishVisible) {
            Mat4 FM = Mat4::TRS(fishing.fishPos, Quat::EulerDeg(fishing.fishRotDeg.x, fishing.fishRotDeg.y, fishing.fishRotDeg.z), {1,1,1});
            bindObjProg(FM); fishing.fishBodyMesh.Draw();
            bindObjProg(FM * Mat4::TRS({0,0,-0.25f}, Quat::EulerDeg(0, fishing.tailYawDeg, 0), {1,1,1}));
            fishing.fishTailMesh.Draw();
        }
        if (fishing.grillActive) {
            Mat4 GM = Mat4::TRS(fishing.grillPos, Quat::EulerDeg(0, fishing.grillBaseYaw, 0), {1,1,1});
            bindObjProg(GM * Mat4::TRS({0,0,0.42f}, Quat::Identity(), {1,1,1})); fishing.spitPostMesh.Draw();
            bindObjProg(GM * Mat4::TRS({0,0,-0.42f}, Quat::Identity(), {1,1,1})); fishing.spitPostMesh.Draw();
            Mat4 SpitM = GM * Mat4::TRS({0,0,0}, Quat::EulerDeg(0,0,fishing.grillRot), {1,1,1});
            bindObjProg(SpitM); fishing.spitStickMesh.Draw();
            bindObjProg(SpitM, 0, fishing.grillTint, fishing.grillEmissive); fishing.fishBodyMesh.Draw();
        }

        // Soft multi-puff Clouds
        if (settings.cloud) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(shaders.unlit.prog);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.white); shaders.unlit.SetI1("u_tex", 0);
            shaders.unlit.SetV4("u_tint", {weather.cloudCol.x, weather.cloudCol.y, weather.cloudCol.z, 0.90f});
            float cS = 1.0f + 0.6f * weather.cl, cY = 1.0f + 0.5f * weather.cl;
            for (const auto& c : weather.clouds) {
                shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(c.pos, Quat::Identity(), {c.scale.x * cS, c.scale.y * cY, c.scale.z * cS}));
                objMeshes.cloudCluster.Draw();
            }
            glDisable(GL_BLEND);
        }

        // Water (shoreline wave damping + up to 4 boat hull exclusions + Kelvin V-wake + rings!)
        water.UpdateDepthMap(camPos.x, camPos.z, seed);
        WaterSystem::BoatShaderInfo boatArr[4];
        int boatCnt = 0;
        {
            struct CandB { float d2; const PlacedObj* b; };
            std::vector<CandB> bList;
            for (const auto& p : world.placed) {
                if (p.id == "perahu") bList.push_back({(p.x - ps.x)*(p.x - ps.x) + (p.z - ps.z)*(p.z - ps.z), &p});
            }
            std::sort(bList.begin(), bList.end(), [](const CandB& a, const CandB& b) { return a.d2 < b.d2; });
            for (size_t i = 0; i < bList.size() && i < 4; ++i) {
                const PlacedObj* b = bList[i].b;
                boatArr[boatCnt++] = {{b->x, b->z, b->ry, 1.0f}, {b->y, b->bs.pitch, b->bs.roll}};
            }
        }
        water.Render(shaders, textures, vp, camPos, {ps.x, ps.y, ps.z}, weather.sunDir, weather.sunCol,
                     weather.horCol, weather.zenCol, weather.horCol, fogN, fogF, weather.dayLight, gfx, boats.waveTime, boatArr, boatCnt);

        // Transparent Glass, Campfire Ground Glow, Flames, Drops, Water Spray, Rain & Lightning
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);

        // Cabin windows (translucent glass)
        for (const auto& p : world.placed) {
            if (p.id == "perahu") {
                Mat4 M = Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(p.bs.pitch * kRad2Deg, p.ry * kRad2Deg, p.bs.roll * kRad2Deg), {1,1,1});
                bindObjProg(M, 0, {1, 1, 1, 1});
                objMeshes.boatGlass.Draw();
            }
        }

        // Placement ghost preview
        if (!world.ghostId.empty()) {
            Vec4 gc = world.ghostValid ? Vec4{0.3f, 1.0f, 0.4f, 0.45f} : Vec4{1.0f, 0.3f, 0.3f, 0.45f};
            Mat4 GM = Mat4::TRS(world.ghostPos, Quat::EulerDeg(0, world.ghostRotY * kRad2Deg, 0), {1,1,1});
            bindObjProg(GM, 0, gc);
            if (world.ghostId == "tenda") objMeshes.tentMesh.Draw();
            else if (world.ghostId == "perahu") objMeshes.boatHull.Draw();
            else if (world.ghostId == "api") objMeshes.fireLogs.Draw();
            else objMeshes.torchBody.Draw();
        }

        Vec3 camRight = Cross({0, 1, 0}, (camTarget - camPos).Normalized()).Normalized();
        Quat bQuat = Quat::EulerDeg(0, std::atan2(camPos.x - ps.x, camPos.z - ps.z) * kRad2Deg + 180.0f, 0);

        // Additive Warm Ground Glow & Billowing Multi-Layer Flames
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glUseProgram(shaders.unlit.prog);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.fireGlow); shaders.unlit.SetI1("u_tex", 0);
        for (const auto& p : world.placed) {
            if (!p.isOut && p.id == "api") {
                float glowA = (0.24f + 0.56f * (1.0f - weather.dayLight)) * Clamp01(p.fuel * 3.0f);
                shaders.unlit.SetM4("u_mvp", vp * Mat4::Translate({p.x, p.y, p.z}));
                shaders.unlit.SetV4("u_tint", {1, 0.65f, 0.28f, glowA});
                objMeshes.fireGlowDisc.Draw();
            }
        }

        glUseProgram(shaders.flame.prog);
        shaders.flame.SetM4("u_vp", vp);
        shaders.flame.SetV3("u_camRight", camRight);
        shaders.flame.SetF1("u_time", simNow);
        for (const auto& p : world.placed) {
            if (p.isOut) continue;
            if (p.id == "api") {
                float fk = (0.45f + 0.55f * std::min(1.0f, p.fuel * 3.0f)) * (1.0f - 0.45f * Clamp01(p.dw));
                float sc = (0.85f + 0.2f * std::sin(simNow * 14 + p.x)) * fk;
                float layers[4][4] = {{0,0,0.95f,1.45f}, {0.13f,0.10f,0.60f,1.02f}, {-0.12f,-0.13f,0.52f,0.90f}, {0,0,0.38f,0.72f}};
                float seeds[4] = {1.3f, 4.7f, 8.1f, 11.9f};
                for (int l = 0; l < 4; ++l) {
                    shaders.flame.SetV3("u_origin", {p.x + layers[l][0], p.y + 0.14f, p.z + layers[l][1]});
                    shaders.flame.SetF1("u_width", layers[l][2] * sc);
                    shaders.flame.SetF1("u_height", layers[l][3] * sc);
                    shaders.flame.SetF1("u_seed", p.x * 0.5f + seeds[l]);
                    shaders.flame.SetF1("u_intensity", 1.0f);
                    objMeshes.flameQuad.Draw();
                }
            } else if (p.id == "obor") {
                shaders.flame.SetV3("u_origin", {p.x, p.y + 1.32f, p.z});
                shaders.flame.SetF1("u_width", 0.34f); shaders.flame.SetF1("u_height", 0.60f);
                shaders.flame.SetF1("u_seed", p.z * 0.7f); shaders.flame.SetF1("u_intensity", 1.0f);
                objMeshes.flameQuad.Draw();
            }
        }
        if (boy.heldHasFlame) {
            Vec3 fp = boy.handRWorld.TransformPoint({0, 0.06f, 0.45f});
            shaders.flame.SetV3("u_origin", fp);
            shaders.flame.SetF1("u_width", 0.24f); shaders.flame.SetF1("u_height", 0.42f);
            shaders.flame.SetF1("u_seed", 3.1f); shaders.flame.SetF1("u_intensity", 1.0f);
            objMeshes.flameQuad.Draw();
        }
        // Lightning bolt additive flash
        if (weather.boltLife > 0.0f && weather.boltMesh.indexCount > 0) {
            glUseProgram(shaders.unlit.prog);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.white); shaders.unlit.SetI1("u_tex", 0);
            shaders.unlit.SetM4("u_mvp", vp);
            shaders.unlit.SetV4("u_tint", {0.88f, 0.94f, 1.0f, 0.55f + rng.Next() * 0.45f});
            weather.boltMesh.Draw(GL_LINES);
        }

        // Standard Alpha Blend for Drops, Zzz, Water Splashes, Rain & Smoke
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        // Glowing Aqua-White Water Splash & Wake Spray Droplets
        glUseProgram(shaders.splashDrop.prog);
        shaders.splashDrop.SetF1("u_day", weather.dayLight);
        for (const auto& d : water.droplets) {
            if (!d.active) continue;
            float f = Clamp01(1.0f - d.age / d.life);
            float al = std::min(1.0f, f * 2.5f) * 0.92f;
            shaders.splashDrop.SetM4("u_mvp", vp * Mat4::TRS(d.pos, bQuat, {d.size * 2.2f, d.size * 2.2f, 1.0f}));
            shaders.splashDrop.SetV4("u_tint", {1, 1, 1, al});
            objMeshes.dropQuad.Draw();
        }

        glUseProgram(shaders.unlit.prog);
        // Item Drops
        for (const auto& d : world.drops) {
            float bob = std::sin(simNow * 2.0f + d.ph) * 0.04f;
            Mat4 M = Mat4::TRS(d.pos + Vec3{0, 0.28f + bob, 0}, bQuat, {0.62f, 0.62f, 0.62f});
            shaders.unlit.SetM4("u_mvp", vp * M);
            shaders.unlit.SetV4("u_tint", {1, 1, 1, 1});
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.GetIcon(d.id)); shaders.unlit.SetI1("u_tex", 0);
            objMeshes.dropQuad.Draw();
        }
        // Zzz sprites while sleeping
        if (sleeping && ps.lieA > 0.9f && (ps.slt < 4.7f || (ps.slt > 6.0f && ps.slt < 6.8f)) && sleepTentIdx >= 0) {
            const auto& t = world.placed[sleepTentIdx];
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.zSprite); shaders.unlit.SetI1("u_tex", 0);
            for (int i = 0; i < 3; ++i) {
                float k = std::fmod(simNow * 0.32f + i / 3.0f, 1.0f);
                Vec3 zp{t.x - std::sin(t.ry) * 1.54f + std::sin(k * 5.0f + i) * 0.12f, t.y + 0.93f + k * 0.95f, t.z - std::cos(t.ry) * 1.54f};
                shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(zp, bQuat, {0.25f + 0.35f * k, 0.25f + 0.35f * k, 1}));
                shaders.unlit.SetV4("u_tint", {1, 1, 1, std::sin(kPi * k) * 0.9f});
                objMeshes.dropQuad.Draw();
            }
        }
        // Ground Rain Splashes (High & Ultra)
        if (gfx >= 2 && !weather.isSnow) {
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.rainSplash); shaders.unlit.SetI1("u_tex", 0);
            for (const auto& rs : weather.rainSplashes) {
                if (!rs.active) continue;
                float u = rs.t / 0.38f;
                float sz = 0.22f + 0.72f * u;
                shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(rs.pos, Quat::EulerDeg(90, 0, 0), {sz, sz, 1}));
                shaders.unlit.SetV4("u_tint", {0.86f, 0.93f, 1.0f, (1.0f - u) * 0.75f});
                objMeshes.dropQuad.Draw();
            }
        }
        // Embers & Smoke
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.circleSoft); shaders.unlit.SetI1("u_tex", 0);
        auto drawPart = [&](const Vec3& p, float sx, float sy, const Vec4& col) {
            shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(p, bQuat, {sx, sy, 1}));
            shaders.unlit.SetV4("u_tint", col);
            objMeshes.dropQuad.Draw();
        };
        for (const auto& e : world.embers) drawPart(e.pos, e.size, e.size, {e.col.x, e.col.y, e.col.z, 1.0f - e.age / e.life});
        for (const auto& s : world.smoke) { float sc = s.size * (0.5f + 1.2f * s.age / s.life); drawPart(s.pos, sc, sc, {s.col.x, s.col.y, s.col.z, 0.35f * (1.0f - s.age / s.life)}); }

        // Rain streaks & Snowflakes (occluded inside tents!)
        if (weather.K > 0.03f) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, weather.isSnow ? textures.snowTex : textures.rainTex);
            shaders.unlit.SetI1("u_tex", 0);
            float qDens = gfx == 0 ? 0.35f : gfx == 1 ? 0.6f : gfx == 2 ? 0.85f : 1.0f;
            int maxP = int(weather.precip.size() * Clamp01(weather.K) * qDens);
            float rl = 0.35f + 0.65f * weather.dayLight + weather.flash * 0.8f;
            float w = weather.isSnow ? (0.14f + 0.02f * gfx) : (0.045f + 0.015f * gfx);
            float h = weather.isSnow ? w : (1.1f + 0.35f * gfx);
            Quat rainQ = bQuat * Quat::EulerDeg(0, 0, weather.isSnow ? 0.0f : -weather.wind * 14.0f);
            for (int i = 0; i < maxP; ++i) {
                const auto& pr = weather.precip[i];
                if (world.TentCover(pr.pos.x, pr.pos.z) && pr.pos.y < ps.y + 3.2f) continue;
                shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(pr.pos, rainQ, {w, h, 1}));
                shaders.unlit.SetV4("u_tint", weather.isSnow ? Vec4{rl, rl, rl * 1.02f, 0.92f}
                                                             : Vec4{0.82f * rl, 0.90f * rl, 1.0f * rl, 0.82f});
                objMeshes.dropQuad.Draw();
            }
        }

        // Fishing Line
        if (fishing.lineVisible && fishing.lineMesh.indexCount > 0) {
            shaders.unlit.SetM4("u_mvp", vp); shaders.unlit.SetV4("u_tint", {1,1,1,1});
            glBindTexture(GL_TEXTURE_2D, textures.white);
            fishing.lineMesh.Draw(GL_LINES);
        }

        glDepthMask(GL_TRUE);
        glEnable(GL_CULL_FACE);
        glDisable(GL_BLEND);
    }
};

static LostBoyApp g_app;

static void HandleCmd(android_app* app, int32_t cmd) {
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            if (app->window) g_app.InitGL();
            break;
        case APP_CMD_TERM_WINDOW:
            if (g_app.started && g_app.settings.autoSave) g_app.SaveCurrentWorld();
            g_app.DestroyGL();
            break;
        case APP_CMD_PAUSE:
            g_app.audio.SetPaused(true);
            if (g_app.started && g_app.settings.autoSave) g_app.SaveCurrentWorld();
            break;
        case APP_CMD_RESUME:
        case APP_CMD_GAINED_FOCUS:
            g_app.audio.SetPaused(false);
            break;
        case APP_CMD_LOST_FOCUS:
            g_app.ui.ClearAllTouches();
            break;
    }
}

static int32_t HandleInput(android_app*, AInputEvent* ev) {
    return g_app.HandleInput(ev);
}

void android_main(android_app* state) {
    state->onAppCmd = HandleCmd;
    state->onInputEvent = HandleInput;
    g_app.Init(state);

    auto prev = std::chrono::steady_clock::now();
    while (true) {
        int events;
        android_poll_source* source;
        int timeout = (g_app.surface != EGL_NO_SURFACE) ? 0 : -1;
        while (ALooper_pollOnce(timeout, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(state, source);
            if (state->destroyRequested) {
                g_app.Shutdown();
                return;
            }
            timeout = (g_app.surface != EGL_NO_SURFACE) ? 0 : -1;
        }
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - prev).count();
        prev = now;
        dt = Clamp(dt, 0.001f, 0.05f);
        if (g_app.surface != EGL_NO_SURFACE) {
            g_app.TickAndRender(dt);
        }
    }
}
