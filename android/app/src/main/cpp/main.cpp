#include <android_native_app_glue.h>
#include <android/native_window.h>
#include <android/asset_manager.h>
#include <android/log.h>
#include <jni.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#ifndef GL_TEXTURE_EXTERNAL_OES
#define GL_TEXTURE_EXTERNAL_OES 0x8D65
#endif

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
#include "rimba_models.hpp"
#include "rimba_player_boat.hpp"
#include "rimba_fishing.hpp"
#include "rimba_entities.hpp"
#include "rimba_monsters.hpp"
#include "rimba_skills.hpp"
#include "rimba_ui.hpp"

#include <chrono>
#include <thread>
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
    jmethodID midVidInit = nullptr, midVidPrep = nullptr, midVidStart = nullptr, midVidVol = nullptr;
    jmethodID midVidStop = nullptr, midVidRel = nullptr, midVidUpd = nullptr;

    enum class IntroState { SPLASH, LOADING, PRESS_TO_PLAY, ENTER_MAIN_MENU, DONE };
    IntroState introState = IntroState::SPLASH;
    GLuint oesTex[2]{0, 0};
    bool videoEngineReady = false;
    bool assetsPreloaded = false;
    int preloadStage = 0;
    float introStateTime = 0.0f;
    int activeVidSlot = 0, prevVidSlot = -1;
    float crossfadeRem = 0.0f, crossfadeDur = 0.0f;
    bool splashSkipping = false;
    float splashSkipT = 0.0f;
    bool loadingNextPreloaded = false, loadingHoldLastFrame = false;
    bool pressNextPreloaded = false, pressInputLocked = false, pressExiting = false;
    float pressExitT = 0.0f;
    bool portalClearedPrev = false;

    jfloatArray jVidSt0 = nullptr, jVidSt1 = nullptr;
    jintArray jVidInfo = nullptr;
    float vidStMat[2][16]{};
    struct VidSlotInfo { bool hasFrame = false, prepared = false, completed = false; int posMs = 0, durMs = 0, w = 1280, h = 720; } vidInfo[2]{};

    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    int winW = 1280, winH = 720;
    float touchScaleX = 1.0f, touchScaleY = 1.0f;

    // Shadow Map & Mirror Water Reflection FBOs
    GLuint shadowFbo = 0, shadowTex = 0;
    int shadowRes = 1024;
    bool hasShadowFbo = false;
    GLuint reflFbo = 0, reflTex = 0, reflDepth = 0;
    int reflW = 0, reflH = 0;
    bool hasReflFbo = false;

    ShaderBank shaders;
    TextureBank textures;
    ObjectMeshBank objMeshes;
    UserModelBank userModels;
    RimbaAudio audio;
    World world;
    WaterSystem water;
    WeatherSystem weather;
    BoyRig boy;
    Boats boats;
    FishingSystem fishing;
    EntityManager entities;
    MonsterAssetBank monsterBank;
    StorySystem story;
    SkillSystem skills;
    RimbaUI ui;

    SettingsData settings;
    Inventory inv;
    PlayerState ps;

    uint32_t seed = 1;
    float gameT = 0.3f, yaw = 0, pitch = 0.45f, zoomMul = 1.0f, zs = 1.0f;
    int day = 1, difficulty = 1, gameMode = 0; // 0 = Story 77H, 1 = Kreatif, 2 = Klasik, 3 = Tester Story
    int snapshotSavedDay = -1;
    bool StoryModeNow() const { return gameMode == 0 || gameMode == 3; }
    bool TesterModeNow() const { return gameMode == 3; }
    int filmMode = 0; // 0 = gameplay, 1 = IntroHome (Kakek di Rumah -> Portal Dapur), 2 = OutroHome (Kembali ke Rumah)
    float filmT = 0.0f;
    int filmCues = 0;
    PlayerState filmPs{};
    bool started = false;
    std::string worldId, worldName = "Dunia Baru", playerName = "Man";
    Vec2 spawn{};
    bool hasBedSpawn = false;
    Vec2 bedSpawn{};

    float actionCd = 0, walkAccum = 0, saveTimer = 0, sleepT = 0, simNow = 0, waterDripTimer = 0, drownTimer = 0;
    float hungerAlertCd = 0.0f, thirstAlertCd = 0.0f;
    bool askedFood = false, sleeping = false, cachedHasWorlds = false, paused = false;
    bool spyglassActive = false, bowDrawing = false;
    float bowCharge = 0.0f, bowCamBlend = 0.0f;
    float appliedRes = -1.0f;
    int rawWinW = 0, rawWinH = 0;
    int sleepTentIdx = -1;
    Vec3 sleepFrom{};
    Vec3 camPos{0, 5, -10}, camTarget{0, 1, 0};
    float fovDeg = 65.0f, camArmDist = 7.0f;
    Mulberry rng{12345u};

    void Init(android_app* a) {
        app = a;
        if (app->activity && app->activity->internalDataPath) {
            SaveSys::SetDir(app->activity->internalDataPath);
        }
        AttachJNI();
        settings = SaveSys::LoadSettings();
        settings.gender = 0;
        ps.gender = 0;
        playerName = "Man";
        audio.Init();
        audio.Set(settings.sfx, settings.music, settings.vol);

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
        cachedHasWorlds = !SaveSys::LoadIndex().empty();
        ui.screen = RimbaUI::Screen::MainMenu;
    }

    void Shutdown() {
        if (started && settings.autoSave) SaveCurrentWorld();
        ReleaseVideoEngine();
        audio.Shutdown();
        DestroyGL();
        if (env && jVidSt0) { env->DeleteGlobalRef(jVidSt0); jVidSt0 = nullptr; }
        if (env && jVidSt1) { env->DeleteGlobalRef(jVidSt1); jVidSt1 = nullptr; }
        if (env && jVidInfo) { env->DeleteGlobalRef(jVidInfo); jVidInfo = nullptr; }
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
        if (!eglChooseConfig(display, cfgAttribs, &config, 1, &numCfg) || numCfg == 0) {
            eglChooseConfig(display, cfgAttribs16, &config, 1, &numCfg);
        }
        rawWinW = app->window ? ANativeWindow_getWidth(app->window) : 0;
        rawWinH = app->window ? ANativeWindow_getHeight(app->window) : 0;
        appliedRes = Clamp(settings.res, 0.55f, 1.0f);
        if (rawWinW > 0 && rawWinH > 0) {
            float maxShort = 660.0f * appliedRes;
            int minSide = std::min(rawWinW, rawWinH);
            if (float(minSide) > maxShort) {
                float sc = maxShort / float(minSide);
                ANativeWindow_setBuffersGeometry(app->window, std::max(320, int(rawWinW * sc + 0.5f)), std::max(240, int(rawWinH * sc + 0.5f)), 0);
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
        touchScaleX = (rawWinW > 0 && winW > 0) ? (float(winW) / float(rawWinW)) : 1.0f;
        touchScaleY = (rawWinH > 0 && winH > 0) ? (float(winH) / float(rawWinH)) : 1.0f;
        eglSwapInterval(display, 0);

        if (!shaders.CompileCoreShaders()) return false;
        textures.BuildCore();
        ui.InitGL();
        BakeNativeFontAtlas();

        int insets[4] = {0, 0, 0, 0};
        QuerySafeInsets(insets);
        ui.Resize(winW, winH, insets[0], insets[1], insets[2], insets[3]);

        if (introState == IntroState::DONE) {
            if (videoEngineReady) ReleaseVideoEngine();
            EnsureWorldAssetsLoaded();
        } else {
            InitVideoEngineForIntroState();
        }
        return true;
    }

    void DestroyGL() {
        ReleaseVideoEngine();
        ui.font.Destroy();
        ui.DestroyGL();
        entities.DestroyGL();
        fishing.DestroyMeshes();
        boy.DestroyMeshes();
        monsterBank.Destroy();
        userModels.Destroy();
        weather.Destroy();
        water.Destroy();
        objMeshes.DestroyAll();
        for (auto& kv : world.chunks) kv.second.mesh.Destroy();
        textures.DestroyAll();
        shaders.DestroyAll();
        assetsPreloaded = false;
        preloadStage = 0;
        if (shadowFbo) { glDeleteFramebuffers(1, &shadowFbo); shadowFbo = 0; }
        if (shadowTex) { glDeleteTextures(1, &shadowTex); shadowTex = 0; }
        hasShadowFbo = false;
        if (reflFbo) { glDeleteFramebuffers(1, &reflFbo); reflFbo = 0; }
        if (reflTex) { glDeleteTextures(1, &reflTex); reflTex = 0; }
        if (reflDepth) { glDeleteTextures(1, &reflDepth); reflDepth = 0; }
        hasReflFbo = false;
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
        if (introState != IntroState::DONE) {
            if (type == AINPUT_EVENT_TYPE_KEY) {
                int key = AKeyEvent_getKeyCode(ev);
                int act = AKeyEvent_getAction(ev);
                if (key == 24 || key == 25 || key == 164) return 0; // Allow hardware volume keys
                if (key == AKEYCODE_BACK && act == AKEY_EVENT_ACTION_UP) {
                    if (ui.ev.onQuit) ui.ev.onQuit();
                    return 1;
                }
                if (act == AKEY_EVENT_ACTION_DOWN && key != AKEYCODE_BACK) {
                    TriggerIntroInteraction();
                }
                return 1;
            }
            if (type == AINPUT_EVENT_TYPE_MOTION) {
                int code = AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK;
                if (code == AMOTION_EVENT_ACTION_DOWN || code == AMOTION_EVENT_ACTION_POINTER_DOWN) {
                    TriggerIntroInteraction();
                }
                return 1;
            }
            return 0;
        }
        if (type == AINPUT_EVENT_TYPE_KEY) {
            int key = AKeyEvent_getKeyCode(ev);
            int act = AKeyEvent_getAction(ev);
            if (key == AKEYCODE_BACK && act == AKEY_EVENT_ACTION_UP) {
                if (filmMode != 0) { SkipStoryFilm(); }
                else if (ui.storyGuideOpen) { ui.storyGuideOpen = false; }
                else if (ui.cfmOpen) { ui.cfmOpen = false; }
                else if (ui.screen == RimbaUI::Screen::Playing) { ui.screen = RimbaUI::Screen::Pause; }
                else if (ui.screen == RimbaUI::Screen::Pause || ui.screen == RimbaUI::Screen::Bag || ui.screen == RimbaUI::Screen::Map || ui.screen == RimbaUI::Screen::StoryJournal || ui.screen == RimbaUI::Screen::StoryTester) { ui.screen = RimbaUI::Screen::Playing; }
                else if (ui.screen == RimbaUI::Screen::Settings || ui.screen == RimbaUI::Screen::Help) { ui.screen = ui.returnFromSub; }
                else if (ui.screen == RimbaUI::Screen::HudEdit) { SaveSys::SaveSettings(settings); ui.screen = RimbaUI::Screen::Settings; }
                else if (ui.screen == RimbaUI::Screen::NewWorld || ui.screen == RimbaUI::Screen::WorldList) { ui.screen = RimbaUI::Screen::MainMenu; }
                return 1;
            }
            if (act == AKEY_EVENT_ACTION_DOWN && ui.screen == RimbaUI::Screen::Playing && !ui.IsBusy() && !sleeping && !story.IsBlockingControls()) {
                if (key == 33 && ui.ev.onSkillE) { ui.ev.onSkillE(); return 1; } // 'E'
                if (key == 45 && ui.ev.onBurstQ) { ui.ev.onBurstQ(); return 1; } // 'Q'
            }
            return 0;
        }
        if (type != AINPUT_EVENT_TYPE_MOTION) return 0;

        int action = AMotionEvent_getAction(ev);
        int code = action & AMOTION_EVENT_ACTION_MASK;
        int pIdx = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;

        if (code == AMOTION_EVENT_ACTION_DOWN || code == AMOTION_EVENT_ACTION_POINTER_DOWN) {
            ui.OnPointerDown(AMotionEvent_getPointerId(ev, pIdx),
                             AMotionEvent_getX(ev, pIdx) * touchScaleX, AMotionEvent_getY(ev, pIdx) * touchScaleY,
                             settings, inv, boats, fishing, ps.boatIdx >= 0);
        } else if (code == AMOTION_EVENT_ACTION_MOVE) {
            size_t cnt = AMotionEvent_getPointerCount(ev);
            for (size_t i = 0; i < cnt; ++i) {
                ui.ProcessMove(AMotionEvent_getPointerId(ev, i),
                               AMotionEvent_getX(ev, i) * touchScaleX, AMotionEvent_getY(ev, i) * touchScaleY,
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

        if (introState != IntroState::DONE) {
            StepAndRenderIntro(dt);
            eglSwapBuffers(display, surface);
            return;
        }

        // Apply accumulated touch camera deltas
        if (ui.yawDelta != 0 || ui.pitchDelta != 0) {
            yaw += ui.yawDelta;
            pitch = Clamp(pitch + ui.pitchDelta, FirstPersonNow() ? -1.18f : -0.82f, 1.36f);
            ui.yawDelta = ui.pitchDelta = 0;
        }
        if (ui.zoomMulFactor != 1.0f) {
            int zNow = int(Clamp(std::round(settings.zoom), 0, 3));
            if (zNow >= 3 && ui.zoomMulFactor > 1.06f) {
                // Pinching out from 1P smoothly exits back to 3P Dekat
                settings.zoom = 2.0f; zoomMul = 1.0f;
            } else {
                zoomMul = Clamp(zoomMul * ui.zoomMulFactor, 0.03f, 2.5f);
            }
            ui.zoomMulFactor = 1.0f;
        }

        ui.Tick(dt, dt);
        float oceanProx = 0.0f, boatEngineAmt = 0.0f, boatSpdNorm = 0.0f;
        if (started) {
            if (ps.boatIdx >= 0 || ps.sw) {
                oceanProx = 1.0f;
            } else {
                float ghHere = world.H(ps.x, ps.z);
                if (ghHere < 1.8f) oceanProx = std::max(oceanProx, Clamp01((1.8f - ghHere) / 2.2f));
                if (ps.y < 14.0f) {
                    float minSeaD = 32.0f;
                    for (int k = 0; k < 8; ++k) {
                        float a = float(k) * (kTau / 8.0f);
                        float cs = std::cos(a), sn = std::sin(a);
                        if (world.H(ps.x + sn * 13.0f, ps.z + cs * 13.0f) < -0.25f) { minSeaD = std::min(minSeaD, 13.0f); }
                        else if (world.H(ps.x + sn * 24.0f, ps.z + cs * 24.0f) < -0.25f) { minSeaD = std::min(minSeaD, 24.0f); }
                    }
                    oceanProx = std::max(oceanProx, Clamp01(1.0f - minSeaD / 28.0f) * 0.82f);
                }
            }
            if (ps.boatIdx >= 0) {
                boatSpdNorm = Clamp01(std::abs(boats.speed) / 11.0f);
                if (!boats.anchored) {
                    boatEngineAmt = 0.34f + 0.66f * std::max(boatSpdNorm, Clamp01(std::abs(boats.throttle)));
                }
            }
        }
        bool menuActive = (!started && introState == IntroState::DONE);
        audio.TickMusic(dt, started || menuActive,
                        started ? (weather.dayLight < 0.44f) : false,
                        started ? weather.K : 0.0f,
                        started ? weather.wind : 0.25f,
                        int(std::round(settings.gfx)),
                        started ? weather.isSnow : true,
                        oceanProx, boatEngineAmt, boatSpdNorm,
                        (started && StoryModeNow()) ? weather.nightF : 0.0f,
                        started ? story.heliAudioAmt : 0.0f);

        if (!started) {
            ui.interactLabel.clear();
            simNow += dt;
            RenderMainMenuScene(dt);
            ui.Render(shaders, textures, ps, settings, inv, boats, fishing, gameT, day, weather.WeatherWord(), cachedHasWorlds, worldName, world, bedSpawn, hasBedSpawn, &weather.screenDrops);
            eglSwapBuffers(display, surface);
            return;
        }

        if (filmMode != 0) {
            ui.filmActive = true;
            UpdateStoryFilm(dt);
            RenderStoryFilmScene(dt);
            RimbaUI::StoryHUDInfo sHud = BuildStoryHUDInfo();
            ui.Render(shaders, textures, ps, settings, inv, boats, fishing, gameT, day, weather.WeatherWord(), cachedHasWorlds, worldName, world, bedSpawn, hasBedSpawn, &weather.screenDrops, &sHud);
            eglSwapBuffers(display, surface);
            return;
        }
        ui.filmActive = false;

        StepGame(dt);

        // Apply live resolution changes cleanly without wasting shader work
        float targetRes = Clamp(settings.res, 0.55f, 1.0f);
        if (rawWinW > 0 && rawWinH > 0 && app->window && std::abs(targetRes - appliedRes) > 0.04f) {
            appliedRes = targetRes;
            float maxShort = 660.0f * appliedRes;
            int minSide = std::min(rawWinW, rawWinH);
            int bw = (float(minSide) > maxShort) ? std::max(320, int(rawWinW * (maxShort / float(minSide)) + 0.5f)) : rawWinW;
            int bh = (float(minSide) > maxShort) ? std::max(240, int(rawWinH * (maxShort / float(minSide)) + 0.5f)) : rawWinH;
            ANativeWindow_setBuffersGeometry(app->window, bw, bh, 0);
            eglQuerySurface(display, surface, EGL_WIDTH, &winW);
            eglQuerySurface(display, surface, EGL_HEIGHT, &winH);
            touchScaleX = (winW > 0) ? (float(winW) / float(rawWinW)) : 1.0f;
            touchScaleY = (winH > 0) ? (float(winH) / float(rawWinH)) : 1.0f;
            int insets[4] = {0, 0, 0, 0}; QuerySafeInsets(insets);
            ui.Resize(winW, winH, insets[0], insets[1], insets[2], insets[3]);
        }

        RenderScene(dt);
        RimbaUI::StoryHUDInfo sHud = BuildStoryHUDInfo();
        SkillHUDInfo skHud = skills.BuildHUDInfo(inv.HeldId(), ps.sw);
        ui.Render(shaders, textures, ps, settings, inv, boats, fishing, gameT, day, weather.WeatherWord(), cachedHasWorlds, worldName, world, bedSpawn, hasBedSpawn, &weather.screenDrops, &sHud, &skHud);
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
        midVidInit = env->GetMethodID(actCls, "initVideoSlots", "(II)V");
        midVidPrep = env->GetMethodID(actCls, "prepareVideoSlot", "(ILjava/lang/String;Z)V");
        midVidStart = env->GetMethodID(actCls, "startVideoSlot", "(IF)V");
        midVidVol = env->GetMethodID(actCls, "setVideoSlotVolume", "(IF)V");
        midVidStop = env->GetMethodID(actCls, "stopVideoSlot", "(I)V");
        midVidRel = env->GetMethodID(actCls, "releaseAllVideos", "()V");
        midVidUpd = env->GetMethodID(actCls, "updateVideoFrames", "([F[F[I)V");
        jfloatArray s0 = env->NewFloatArray(16);
        jfloatArray s1 = env->NewFloatArray(16);
        jintArray inf = env->NewIntArray(12);
        jVidSt0 = static_cast<jfloatArray>(env->NewGlobalRef(s0));
        jVidSt1 = static_cast<jfloatArray>(env->NewGlobalRef(s1));
        jVidInfo = static_cast<jintArray>(env->NewGlobalRef(inf));
        env->DeleteLocalRef(s0); env->DeleteLocalRef(s1); env->DeleteLocalRef(inf);
    }

    float VidBaseVolume() const {
        return settings.vol > 0.01f ? Clamp01(settings.vol) : 1.0f;
    }

    void EnsureVideoSlotsAllocated() {
        if (!env || !midVidInit) return;
        if (!oesTex[0] && !oesTex[1]) {
            glGenTextures(2, oesTex);
            for (int i = 0; i < 2; ++i) {
                glBindTexture(GL_TEXTURE_EXTERNAL_OES, oesTex[i]);
                glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            }
            glBindTexture(GL_TEXTURE_EXTERNAL_OES, 0);
        }
        env->CallVoidMethod(app->activity->clazz, midVidInit, jint(oesTex[0]), jint(oesTex[1]));
        videoEngineReady = true;
    }

    void PrepareVideo(int slot, const char* assetName, bool loop) {
        if (!env || !midVidPrep) return;
        jstring js = env->NewStringUTF(assetName);
        env->CallVoidMethod(app->activity->clazz, midVidPrep, slot, js, jboolean(loop ? 1 : 0));
        env->DeleteLocalRef(js);
    }

    void StartVideo(int slot, float vol) {
        if (env && midVidStart) env->CallVoidMethod(app->activity->clazz, midVidStart, slot, vol);
    }

    void SetVideoVol(int slot, float vol) {
        if (env && midVidVol) env->CallVoidMethod(app->activity->clazz, midVidVol, slot, Clamp01(vol));
    }

    void StopVideo(int slot) {
        if (env && midVidStop) env->CallVoidMethod(app->activity->clazz, midVidStop, slot);
    }

    void ReleaseVideoEngine() {
        if (env && midVidRel) env->CallVoidMethod(app->activity->clazz, midVidRel);
        if (oesTex[0] || oesTex[1]) {
            glDeleteTextures(2, oesTex);
            oesTex[0] = oesTex[1] = 0;
        }
        videoEngineReady = false;
    }

    void PollVideoFrames() {
        if (!videoEngineReady || !env || !midVidUpd) return;
        env->CallVoidMethod(app->activity->clazz, midVidUpd, jVidSt0, jVidSt1, jVidInfo);
        env->GetFloatArrayRegion(jVidSt0, 0, 16, vidStMat[0]);
        env->GetFloatArrayRegion(jVidSt1, 0, 16, vidStMat[1]);
        jint buf[12]{};
        env->GetIntArrayRegion(jVidInfo, 0, 12, buf);
        for (int i = 0; i < 2; ++i) {
            int b = i * 6;
            vidInfo[i].hasFrame = (buf[b + 0] != 0);
            vidInfo[i].prepared = (buf[b + 1] != 0);
            vidInfo[i].completed = (buf[b + 2] != 0);
            vidInfo[i].posMs = buf[b + 3];
            vidInfo[i].durMs = buf[b + 4];
            int wh = buf[b + 5];
            int w = (wh >> 16) & 0xFFFF, h = wh & 0xFFFF;
            vidInfo[i].w = w > 0 ? w : 1280;
            vidInfo[i].h = h > 0 ? h : 720;
        }
    }

    void InitVideoEngineForIntroState() {
        if (!env || !midVidInit) return;
        EnsureVideoSlotsAllocated();
        crossfadeRem = 0.0f; crossfadeDur = 0.0f; prevVidSlot = -1;

        if (introState == IntroState::SPLASH) {
            introStateTime = 0.0f;
            splashSkipping = false; splashSkipT = 0.0f;
            activeVidSlot = 0;
            PrepareVideo(0, "intro_splash.mp4", false);
            StartVideo(0, VidBaseVolume());
            PrepareVideo(1, "intro_loading.mp4", false);
        } else if (introState == IntroState::LOADING) {
            introStateTime = 0.0f;
            activeVidSlot = 1;
            loadingNextPreloaded = false; loadingHoldLastFrame = false;
            PrepareVideo(1, "intro_loading.mp4", false);
            StartVideo(1, VidBaseVolume());
        } else if (introState == IntroState::PRESS_TO_PLAY) {
            introStateTime = 0.0f;
            activeVidSlot = 0;
            pressNextPreloaded = false; pressInputLocked = false; pressExiting = false;
            PrepareVideo(0, "intro_press.mp4", true);
            StartVideo(0, VidBaseVolume());
        } else if (introState == IntroState::ENTER_MAIN_MENU) {
            introStateTime = 0.0f;
            activeVidSlot = 1;
            portalClearedPrev = true;
            PrepareVideo(1, "intro_portal.mp4", false);
            StartVideo(1, VidBaseVolume());
        }
    }

    bool StepIntroPreload() {
        if (assetsPreloaded) return true;
        int gfxInit = Clamp(int(std::round(settings.gfx)), 0, 3);
        switch (preloadStage) {
            case 0:
                textures.BuildWorldTextures(gfxInit >= 3);
                LoadUIIconsAsset();
                LoadGameAudioAsset();
                break;
            case 1:
                objMeshes.BuildAll();
                water.Init();
                break;
            case 2:
                entities.InitGL();
                LoadCustomModelsAsset();
                break;
            case 3:
                LoadPlayerModelsAsset();
                LoadMonsterModelsAsset();
                boy.BuildMeshes();
                fishing.InitMeshes();
                break;
            case 4:
                LoadQuaterniusClips();
                entities.animBankPtr = &boy.bank;
                LoadUserModelsAsset();
                break;
            case 5:
                shaders.CompileWorldShaders();
                BuildShadowFBO(gfxInit >= 3 ? 1024 : 768);
                BuildReflFBO(gfxInit >= 3 ? 512 : 384, gfxInit >= 3 ? 288 : 216);
                break;
            case 6:
            default:
                for (auto& kv : world.chunks) BuildTerrainChunkMesh(kv.second.cx, kv.second.cz, seed, kv.second.mesh);
                if (world.chunks.empty()) world.UpdateChunks(ps.x, ps.z, GetViewRadius(), true);
                assetsPreloaded = true;
                break;
        }
        ++preloadStage;
        return assetsPreloaded;
    }

    void EnsureWorldAssetsLoaded() {
        while (!assetsPreloaded) StepIntroPreload();
    }

    void TriggerIntroInteraction() {
        if (introState == IntroState::SPLASH) {
            if (!splashSkipping) {
                splashSkipping = true;
                splashSkipT = 0.25f;
            }
        } else if (introState == IntroState::PRESS_TO_PLAY) {
            if (!pressInputLocked && !pressExiting && crossfadeRem <= 0.0f) {
                pressInputLocked = true;
                pressExiting = true;
                pressExitT = 0.30f;
                audio.Play("ui");
            }
        }
    }

    void TransitionSplashToLoading() {
        bool wasSkip = splashSkipping;
        introState = IntroState::LOADING;
        introStateTime = 0.0f;
        splashSkipping = false;
        loadingNextPreloaded = false;
        loadingHoldLastFrame = false;
        if (wasSkip) {
            StopVideo(0);
            prevVidSlot = -1;
            crossfadeRem = 0.0f; crossfadeDur = 0.0f;
        } else {
            prevVidSlot = 0;
            crossfadeDur = 0.12f; crossfadeRem = 0.12f;
        }
        activeVidSlot = 1;
        StartVideo(1, VidBaseVolume());
    }

    void FinishIntroToMainMenu() {
        introState = IntroState::DONE;
        StopVideo(0);
        StopVideo(1);
        ReleaseVideoEngine();
        EnsureWorldAssetsLoaded();
        boy.ResetAnim();
        boy.RebuildHeld("");
        cachedHasWorlds = !SaveSys::LoadIndex().empty();
        ui.screen = RimbaUI::Screen::MainMenu;
        ui.introCurtainRgb = {0.992f, 0.984f, 0.933f};
        ui.introCurtainAlpha = 1.0f;
    }

    void DrawVideoSlotQuad(int slot, float alpha) {
        if (slot < 0 || slot > 1 || !vidInfo[slot].hasFrame || !oesTex[slot] || !shaders.videoOES.prog || alpha <= 0.005f) return;
        float scrAsp = float(std::max(1, winW)) / float(std::max(1, winH));
        float vidAsp = float(std::max(1, vidInfo[slot].w)) / float(std::max(1, vidInfo[slot].h));
        float uvSx = 1.0f, uvSy = 1.0f;
        if (scrAsp > vidAsp) uvSy = vidAsp / scrAsp;
        else uvSx = scrAsp / vidAsp;

        glUseProgram(shaders.videoOES.prog);
        shaders.videoOES.SetV2("u_uvScale", uvSx, uvSy);
        glUniformMatrix4fv(shaders.videoOES.Loc("u_stMat"), 1, GL_FALSE, vidStMat[slot]);
        shaders.videoOES.SetF1("u_alpha", Clamp01(alpha));
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_EXTERNAL_OES, oesTex[slot]);
        shaders.videoOES.SetI1("u_tex", 0);
        glBindVertexArray(ui.QuadVAO());
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
    }

    void StepAndRenderIntro(float dt) {
        PollVideoFrames();
        ui.Tick(dt, dt);

        if (crossfadeRem > 0.0f) {
            crossfadeRem = std::max(0.0f, crossfadeRem - dt);
            float u = (crossfadeDur > 0.001f) ? (1.0f - crossfadeRem / crossfadeDur) : 1.0f;
            if (prevVidSlot >= 0) SetVideoVol(prevVidSlot, VidBaseVolume() * (1.0f - u));
            SetVideoVol(activeVidSlot, VidBaseVolume() * u);
            if (crossfadeRem <= 0.0f && prevVidSlot >= 0) {
                if (introState == IntroState::LOADING) StopVideo(0);
                else if (introState == IntroState::PRESS_TO_PLAY) StopVideo(1);
                else if (introState == IntroState::ENTER_MAIN_MENU) {
                    StopVideo(0);
                    portalClearedPrev = true;
                }
                prevVidSlot = -1;
            }
        }

        Vec4 curtain{0, 0, 0, 0};
        bool showLoadingUi = false;
        float loadProg = 0.0f;
        bool showPressPrompt = false;
        float pressAlpha = 0.0f;

        if (introState == IntroState::SPLASH) {
            if (vidInfo[0].hasFrame || introStateTime > 0.6f) introStateTime += dt;
            if (splashSkipping) {
                splashSkipT = std::max(0.0f, splashSkipT - dt);
                float k = Clamp01(splashSkipT / 0.25f);
                SetVideoVol(0, VidBaseVolume() * k);
                curtain = {0, 0, 0, 1.0f - k};
                if (splashSkipT <= 0.0f) TransitionSplashToLoading();
            } else if (vidInfo[0].completed || (vidInfo[0].durMs > 1000 && vidInfo[0].posMs >= vidInfo[0].durMs - 60) || introStateTime >= 5.6f) {
                TransitionSplashToLoading();
            }
        } else if (introState == IntroState::LOADING) {
            introStateTime += dt;
            if (!loadingNextPreloaded && crossfadeRem <= 0.0f && introStateTime >= 0.20f) {
                PrepareVideo(0, "intro_press.mp4", true);
                loadingNextPreloaded = true;
            }
            if (!assetsPreloaded) StepIntroPreload();
            bool vidDone = vidInfo[1].completed || (vidInfo[1].durMs > 2000 && vidInfo[1].posMs >= vidInfo[1].durMs - 140) || introStateTime >= 14.35f;
            if (vidDone) loadingHoldLastFrame = true;
            showLoadingUi = true;
            {
                float vidDur = (vidInfo[1].durMs > 2000) ? float(vidInfo[1].durMs) * 0.001f : 14.0f;
                float vidFrac = Clamp01(introStateTime / std::max(1.0f, vidDur));
                float assetFrac = assetsPreloaded ? 1.0f : Clamp01(float(preloadStage) / 7.0f);
                loadProg = assetsPreloaded ? vidFrac : std::min(0.96f, vidFrac * 0.55f + assetFrac * 0.45f);
            }
            if (vidDone && assetsPreloaded) {
                if (!loadingNextPreloaded) { PrepareVideo(0, "intro_press.mp4", true); loadingNextPreloaded = true; }
                introState = IntroState::PRESS_TO_PLAY;
                introStateTime = 0.0f;
                prevVidSlot = 1;
                activeVidSlot = 0;
                crossfadeDur = 0.15f; crossfadeRem = 0.15f;
                pressNextPreloaded = false; pressInputLocked = false; pressExiting = false;
                StartVideo(0, 0.0f);
            }
        } else if (introState == IntroState::PRESS_TO_PLAY) {
            introStateTime += dt;
            if (!pressNextPreloaded && crossfadeRem <= 0.0f) {
                StopVideo(1);
                PrepareVideo(1, "intro_portal.mp4", false);
                pressNextPreloaded = true;
            }
            showPressPrompt = true;
            if (pressExiting) {
                pressExitT = std::max(0.0f, pressExitT - dt);
                pressAlpha = Clamp01(pressExitT / 0.30f);
                if (pressExitT <= 0.0f) {
                    if (!pressNextPreloaded) { PrepareVideo(1, "intro_portal.mp4", false); pressNextPreloaded = true; }
                    introState = IntroState::ENTER_MAIN_MENU;
                    introStateTime = 0.0f;
                    prevVidSlot = 0;
                    activeVidSlot = 1;
                    crossfadeDur = 0.14f; crossfadeRem = 0.14f;
                    portalClearedPrev = false;
                    StartVideo(1, VidBaseVolume());
                }
            } else {
                pressAlpha = Clamp01(introStateTime / 0.45f);
            }
        } else if (introState == IntroState::ENTER_MAIN_MENU) {
            introStateTime += dt;
            EnsureWorldAssetsLoaded();
            if (!portalClearedPrev && crossfadeRem <= 0.0f) {
                StopVideo(0);
                portalClearedPrev = true;
            }
            simNow += dt * 0.5f;
            cachedHasWorlds = !SaveSys::LoadIndex().empty();
            if (vidInfo[1].completed || (vidInfo[1].hasFrame && vidInfo[1].posMs >= 11350) || introStateTime >= 12.2f) {
                FinishIntroToMainMenu();
                glClearColor(0.992f, 0.984f, 0.933f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                return;
            }
        }

        // Render full-screen aspect-cover video layers + minimal intro UI overlays
        glViewport(0, 0, winW, winH);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        if (crossfadeRem > 0.0f && prevVidSlot >= 0) {
            float u = (crossfadeDur > 0.001f) ? (1.0f - crossfadeRem / crossfadeDur) : 1.0f;
            DrawVideoSlotQuad(prevVidSlot, 1.0f);
            DrawVideoSlotQuad(activeVidSlot, u);
        } else {
            DrawVideoSlotQuad(activeVidSlot, 1.0f);
        }

        ui.RenderIntroOverlay(shaders, textures, showLoadingUi, loadProg, assetsPreloaded, introStateTime, showPressPrompt, pressAlpha, curtain);
        glEnable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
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

    void LoadCustomModelsAsset() {
        if (!app || !app->activity || !app->activity->assetManager) return;
        AAsset* a = AAssetManager_open(app->activity->assetManager, "CustomModels.bin", AASSET_MODE_BUFFER);
        if (!a) return;
        off_t sz = AAsset_getLength(a);
        if (sz > 0) {
            std::vector<uint8_t> buf(static_cast<size_t>(sz));
            AAsset_read(a, buf.data(), buf.size());
            entities.LoadCustomModels(buf.data(), buf.size());
        }
        AAsset_close(a);
    }

    void LoadPlayerModelsAsset() {
        if (!app || !app->activity || !app->activity->assetManager) return;
        AAsset* a = AAssetManager_open(app->activity->assetManager, "PlayerModels.bin", AASSET_MODE_BUFFER);
        if (!a) return;
        off_t sz = AAsset_getLength(a);
        if (sz > 0) {
            std::vector<uint8_t> buf(static_cast<size_t>(sz));
            AAsset_read(a, buf.data(), buf.size());
            boy.LoadPlayerModels(buf.data(), buf.size());
        }
        AAsset_close(a);
    }

    void LoadGameAudioAsset() {
        if (!app || !app->activity || !app->activity->assetManager) return;
        AAsset* a = AAssetManager_open(app->activity->assetManager, "GameAudio.bin", AASSET_MODE_BUFFER);
        if (!a) return;
        off_t sz = AAsset_getLength(a);
        if (sz > 0) {
            std::vector<uint8_t> buf(static_cast<size_t>(sz));
            AAsset_read(a, buf.data(), buf.size());
            audio.LoadPack(buf.data(), buf.size());
        }
        AAsset_close(a);
    }

    void LoadUIIconsAsset() {
        if (!app || !app->activity || !app->activity->assetManager) return;
        AAsset* a = AAssetManager_open(app->activity->assetManager, "UIIcons.bin", AASSET_MODE_BUFFER);
        if (!a) return;
        off_t sz = AAsset_getLength(a);
        if (sz > 0) {
            std::vector<uint8_t> buf(static_cast<size_t>(sz));
            AAsset_read(a, buf.data(), buf.size());
            textures.LoadUIIcons(buf.data(), buf.size());
        }
        AAsset_close(a);
    }

    void LoadUserModelsAsset() {
        if (!app || !app->activity || !app->activity->assetManager) return;
        AAsset* a = AAssetManager_open(app->activity->assetManager, "UserModels.bin", AASSET_MODE_BUFFER);
        if (!a) return;
        off_t sz = AAsset_getLength(a);
        if (sz > 0) {
            std::vector<uint8_t> buf(static_cast<size_t>(sz));
            AAsset_read(a, buf.data(), buf.size());
            userModels.LoadFromMemory(buf.data(), buf.size());
        }
        AAsset_close(a);
    }

    void LoadMonsterModelsAsset() {
        if (!app || !app->activity || !app->activity->assetManager) return;
        AAsset* a = AAssetManager_open(app->activity->assetManager, "MonsterModels.bin", AASSET_MODE_BUFFER);
        if (!a) return;
        off_t sz = AAsset_getLength(a);
        if (sz > 0) {
            std::vector<uint8_t> buf(static_cast<size_t>(sz));
            AAsset_read(a, buf.data(), buf.size());
            monsterBank.LoadFromMemory(buf.data(), buf.size());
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

    void BuildReflFBO(int w = 512, int h = 288) {
        reflW = std::max(128, w); reflH = std::max(72, h);
        if (reflFbo) { glDeleteFramebuffers(1, &reflFbo); reflFbo = 0; }
        if (reflTex) { glDeleteTextures(1, &reflTex); reflTex = 0; }
        if (reflDepth) { glDeleteTextures(1, &reflDepth); reflDepth = 0; }

        glGenTextures(1, &reflTex);
        glBindTexture(GL_TEXTURE_2D, reflTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, reflW, reflH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        glGenTextures(1, &reflDepth);
        glBindTexture(GL_TEXTURE_2D, reflDepth);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, reflW, reflH, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        glGenFramebuffers(1, &reflFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, reflFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, reflTex, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, reflDepth, 0);
        GLenum colBuf = GL_COLOR_ATTACHMENT0;
        glDrawBuffers(1, &colBuf);
        hasReflFbo = (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void WireUIEvents() {
        ui.ev.onStartNew = [&](const std::string& wn, const std::string& pn, int diff, int mode, bool dc, bool wc, const std::string& sd, int) {
            StartNewWorld(wn, pn, diff, dc, wc, sd, 0, mode);
        };
        ui.ev.onContinueWorld = [&](const std::string& id) { ContinueWorld(id); };
        ui.ev.onDeleteWorld = [&](const std::string& id) {
            std::string target = (id == "__CURRENT__") ? worldId : id;
            if (!target.empty()) SaveSys::DeleteWorld(target);
            if (id == "__CURRENT__") { started = false; worldId.clear(); }
            cachedHasWorlds = !SaveSys::LoadIndex().empty();
            ui.worldListDirty = true;
        };
        ui.ev.onDeleteAllWorlds = [&]() {
            for (const auto& w : SaveSys::LoadIndex()) SaveSys::DeleteWorld(w.id);
            started = false; worldId.clear();
            cachedHasWorlds = false;
            ui.worldListDirty = true;
            ui.screen = RimbaUI::Screen::MainMenu;
            boy.ResetAnim(); boy.RebuildHeld("");
        };
        ui.ev.onBackToMenu = [&]() {
            started = false;
            worldId.clear();
            story.cine = CinematicKind::None;
            filmMode = 0; ui.filmActive = false; ui.storyGuideOpen = false; ui.storyTesterMode = false;
            ui.introCurtainAlpha = 0.0f;
            boy.ResetAnim(); boy.RebuildHeld("");
        };
        ui.ev.onSave = [&]() { SaveCurrentWorld(); };
        ui.ev.onSaveSettings = [&]() {
            SaveSys::SaveSettings(settings);
            audio.Set(settings.sfx, settings.music, settings.vol);
            settings.gender = 0;
            ps.gender = 0;
        };
        ui.ev.onRespawn = [&]() { Respawn(); };
        ui.ev.onRetryDay = [&]() { RetryDay(); };
        ui.ev.onNewGame = [&]() { NewStoryGame(); };
        ui.ev.onSkipCinematic = [&]() { story.SkipCinematic(); };
        ui.ev.onSkipStoryFilm = [&]() { SkipStoryFilm(); };
        ui.ev.onCloseGuideModal = [&]() { ui.storyGuideOpen = false; };
        ui.ev.onTesterJumpDay = [&](int td, int tp) { TesterJumpDay(td, tp); };
        ui.ev.onTesterToggleGod = [&]() {
            ps.creative = !ps.creative;
            if (ps.creative) { ps.hp = ps.hu = ps.th = ps.st = ps.o2 = 100.0f; ps.tp = 36.6f; ps.cold = ps.hot = 0.0f; ps.exh = false; }
            ui.ShowFeed(ps.creative ? "Tester: Kebal (God Mode) AKTIF" : "Tester: Kebal MATI");
        };
        ui.ev.onTesterGiveGear = [&]() { TesterGiveCombatGear(false); };
        ui.ev.onTesterSpawnQueen = [&]() { TesterSpawnQueen(); };
        ui.ev.onTesterKillQueen = [&]() { TesterKillQueen(); };
        ui.ev.onTesterTpLandmark = [&](int which) {
            story.EnsureLandmarks(world, ps.x, ps.z);
            Vec3 p = (which == 0) ? story.nestPos : story.prisonPos;
            ps.x = p.x; ps.z = p.z - 6.0f; ps.y = std::max(0.5f, world.H(ps.x, ps.z));
            world.UpdateChunks(ps.x, ps.z, GetViewRadius(), true);
            ui.ShowFeed(which == 0 ? "Teleport ke Sarang The Queen" : "Teleport ke Penjara Kuno");
        };
        ui.ev.onTesterPlayFilm = [&](int wf) { StartStoryFilm(wf); };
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
        ui.ev.onActionUp = [&]() { ReleaseHeldToolAction(); };
        ui.ev.onJump = [&]() { Jump(); };
        ui.ev.onInteract = [&]() { DoInteract(); };
        ui.ev.onSkillE = [&]() {
            if (ui.IsBusy() || sleeping || fishing.Busy() || story.IsBlockingControls()) return;
            std::string skMsg;
            if (skills.TriggerSkillE(ps, inv.HeldId(), boy, world, entities, story, audio, StoryModeNow(), yaw, skMsg)) {
                Vibrate(35);
            }
            if (!skMsg.empty()) ui.ShowFeed(skMsg);
        };
        ui.ev.onBurstQ = [&]() {
            if (ui.IsBusy() || sleeping || fishing.Busy() || story.IsBlockingControls()) return;
            std::string skMsg;
            if (skills.TriggerBurstQ(ps, inv.HeldId(), boy, world, entities, story, audio, StoryModeNow(), yaw, skMsg)) {
                Vibrate(55);
            }
            if (!skMsg.empty()) ui.ShowFeed(skMsg);
        };
        ui.ev.onToggleRun = [&]() {
            if (ui.IsBusy() || ps.boatIdx >= 0 || sleeping) return;
            if (ps.exh) { ui.ShowFeed("Masih kehabisan napas"); return; }
            ps.run = !ps.run;
            if (ps.run) ps.sneak = false;
            ui.ShowFeed(ps.mountIdx >= 0 ? (ps.run ? "Kuda berpacu cepat!" : "Kuda berjalan") : (ps.run ? "Lari aktif" : "Jalan biasa"));
        };
        ui.ev.onToggleSit = [&]() {
            if (ps.mountIdx >= 0) {
                if (WorldEntity* m = entities.FindById(ps.mountIdx)) m->mounted = false;
                ps.mountIdx = -1; ps.sit = false; audio.Play("step_grass", 0.55f); ui.ShowFeed("Turun dari kuda");
                return;
            }
            if (!ps.sit) ps.sneak = false;
            SetSit(!ps.sit);
        };
        ui.ev.onToggleSneak = [&]() {
            if (ui.IsBusy() || ps.boatIdx >= 0 || ps.mountIdx >= 0 || sleeping) return;
            if (ps.sw) {
                float gh = world.H(ps.x, ps.z);
                if (-0.36f - gh < 1.25f) {
                    ui.ShowFeed("Air terlalu dangkal untuk menyelam");
                    return;
                }
                ps.diving = !ps.diving;
                if (ps.diving) {
                    ps.air = false;
                    ps.sneak = false;
                    ps.vy = std::min(ps.vy, -2.6f);
                    ps.y = std::min(ps.y, -0.82f);
                    ui.ShowFeed("Menyelam! Tahan lompat untuk naik");
                } else {
                    ui.ShowFeed("Naik ke permukaan");
                }
                return;
            }
            ps.sneak = !ps.sneak;
            if (ps.sneak) { ps.run = false; SetSit(false, true); }
            ui.ShowFeed(ps.sneak ? "Mode mengendap aktif" : "Berdiri biasa");
        };
        ui.ev.onEat = [&](const std::string& id) { Eat(id); };
        ui.ev.onDropOne = [&](const std::string& id) {
            if (!ps.creative) inv.Remove(id, 1);
            Vec2 fw{std::sin(ps.ry), std::cos(ps.ry)};
            world.SpawnDrop(id, 1, {ps.x + fw.x * 0.8f, ps.y + 1.2f, ps.z + fw.y * 0.8f}, {fw.x * 3, 2.5f, fw.y * 3}, 2.0f);
        };
        ui.ev.onToggleAnchor = [&]() { boats.anchored = !boats.anchored; ui.ShowFeed(boats.anchored ? "Jangkar diturunkan" : "Jangkar diangkat"); };
        ui.ev.onHorn = [&]() { audio.Play("horn"); };
        ui.ev.onDismount = [&]() { std::string t; boats.Dismount(world, ps, audio, t); ui.ShowFeed(t); };
        ui.ev.onGrillFlip = [&]() { fishing.Flip(audio); };
        ui.ev.onGrillLift = [&]() { std::string t; fishing.Lift(inv, ps, audio, t); ui.ShowFeed(t); };
        ui.ev.onFishTap = [&]() {
            std::string t;
            fishing.TapFight(ps, water, boats, audio, t);
            if (fishing.outVib > 0) { Vibrate(fishing.outVib); fishing.outVib = 0; }
            if (!t.empty()) ui.ShowFeed(t);
        };
        ui.ev.onToggleFps = [&]() {
            if (int(std::round(settings.zoom)) >= 3) {
                settings.zoom = 1.0f; zoomMul = 1.0f; zs = 1.0f;
                ui.ShowFeed("Kamera Orang Ketiga (3P)");
            } else {
                settings.zoom = 3.0f; zoomMul = 1.0f; zs = 1.0f;
                ui.ShowFeed("Kamera Orang Pertama (1P)");
            }
            SaveSys::SaveSettings(settings);
        };
        ui.ev.onCloseBag = [&]() {
            Vec2 fw{std::sin(ps.ry), std::cos(ps.ry)};
            if (!inv.cursor.empty()) {
                int rm = inv.FreeRoom(inv.cursor.id);
                int keep = std::min(inv.cursor.n, rm);
                if (keep > 0) inv.Add(inv.cursor.id, keep);
                int left = inv.cursor.n - keep;
                if (left > 0) {
                    world.SpawnDrop(inv.cursor.id, left, {ps.x + fw.x * 0.8f, ps.y + 1.2f, ps.z + fw.y * 0.8f}, {fw.x * 2.5f, 2.5f, fw.y * 2.5f}, 1.5f);
                }
                inv.cursor = Slot{}; inv.dirty = true;
            }
            inv.ReturnCraftGrid([&](const std::string& did, int cnt) {
                world.SpawnDrop(did, cnt, {ps.x + fw.x * 0.8f, ps.y + 1.2f, ps.z + fw.y * 0.8f}, {fw.x * 2.5f, 2.5f, fw.y * 2.5f}, 1.5f);
            });
        };
        ui.ev.onNearCraftTable = [&]() {
            for (const auto& p : world.placed) {
                if (p.id == "meja_kerja" && (p.x - ps.x)*(p.x - ps.x) + (p.z - ps.z)*(p.z - ps.z) < 16.0f) return true;
            }
            return false;
        };
    }

    void StartNewWorld(const std::string& wn, const std::string& pn, int diff, bool dc, bool wc, const std::string& sd, int = 0, int mode = 0) {
        ReleaseVideoEngine();
        seed = sd.empty() ? (uint32_t(std::chrono::steady_clock::now().time_since_epoch().count()) | 1u) : StrSeed(sd);
        worldName = wn.empty() ? "Dunia Baru" : wn;
        playerName = (pn.empty() || pn == "Woman" || pn == "Girl" || pn == "Boy") ? "Man" : pn;
        difficulty = std::max(0, std::min(2, diff));
        gameMode = std::max(0, std::min(3, mode));
        worldId = "w" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count());

        world.Clear(); water.Reset(); inv.Clear(); boats.Reset(); fishing.Reset(""); entities.Reset(); story.Reset(); skills.ResetForWorld();
        ps = PlayerState{}; ps.gender = 0; ps.creative = (gameMode == 1); world.seed = seed;
        ui.storyTesterMode = TesterModeNow();
        ui.storyGuideOpen = false;
        filmMode = 0; ui.filmActive = false; ui.introCurtainAlpha = 0.0f;
        if (ps.creative || TesterModeNow()) {
            TesterGiveCombatGear(true);
        }
        settings.dc = dc; settings.wc = wc; settings.gender = 0; SaveSys::SaveSettings(settings);
        day = 1; gameT = 0.05f; snapshotSavedDay = -1;
        spawn = WorldGen::FindSpawn(seed);
        ps.x = spawn.x; ps.z = spawn.y; ps.y = std::max(world.H(ps.x, ps.z), -0.95f);
        hasBedSpawn = false; sleeping = false; spyglassActive = false; bowDrawing = false; bowCharge = 0.0f; ui.sleepFade = 0;
        boy.ResetAnim();
        weather.Reset(dc, wc);
        if (StoryModeNow()) story.EnsureLandmarks(world, spawn.x, spawn.y);
        world.UpdateChunks(ps.x, ps.z, GetViewRadius(), true);

        auto idx = SaveSys::LoadIndex();
        idx.insert(idx.begin(), {worldId, worldName, playerName, 1, difficulty, 0, gameMode, std::time(nullptr)});
        SaveSys::SaveIndex(idx);
        cachedHasWorlds = true;
        ui.worldListDirty = true;
        started = true;
        SaveCurrentWorld();
        if (StoryModeNow()) {
            // Skip duplicate beach Day1Prologue banner if Intro House Film already covers how grandpa arrived
            story.storyFlags |= 128u;
            StartStoryFilm(1);
        } else {
            ui.ShowFeed(ps.creative ? ("Mode Kreatif (Kebal) · " + playerName) : ("Selamat datang, " + playerName));
        }
    }

    void ApplyWorldSave(const WorldSave& d, bool preserveFlags) {
        world.Clear(); water.Reset(); inv.Clear(); boats.Reset(); fishing.Reset(""); entities.Reset();
        uint32_t oldFlags = story.storyFlags;
        story.Reset();
        skills.ResetForWorld();
        if (preserveFlags) story.storyFlags = oldFlags | d.storyFlags;
        else story.storyFlags = d.storyFlags;

        ps = PlayerState{};
        seed = d.seed; world.seed = seed;
        gameMode = std::max(0, std::min(3, d.mode));
        ps.creative = (gameMode == 1);
        ui.storyTesterMode = TesterModeNow();
        ui.storyGuideOpen = false;
        filmMode = 0; ui.filmActive = false; ui.introCurtainAlpha = 0.0f;
        ps.x = d.px; ps.z = d.pz; ps.hp = d.hp; ps.hu = d.hu; ps.th = d.th;
        ps.st = d.st; ps.tp = d.tp; ps.wet = d.wet; ps.gender = 0;
        if (ps.creative) { ps.hp = ps.hu = ps.th = ps.st = ps.o2 = 100.0f; ps.tp = 36.6f; ps.cold = ps.hot = 0.0f; ps.exh = false; }
        settings.gender = 0;
        gameT = d.T; day = std::max(1, d.day); difficulty = d.diff;
        playerName = (d.playerName.empty() || d.playerName == "Woman" || d.playerName == "Girl" || d.playerName == "Boy") ? "Man" : d.playerName;
        for (int i = 0; i < Inventory::Size; ++i) inv.slots[i] = d.inv[i];
        for (int i = 0; i < 4; ++i) inv.armor[i] = d.armor[i];
        inv.held = d.hd;
        for (const auto& r : d.removed) world.removed.insert(r);
        for (const auto& pl : d.placed) {
            world.placed.push_back({pl.id, pl.x, world.PlY(pl.id, pl.x, pl.z), pl.z, pl.ry, pl.fuel, 0, 0, false, (pl.flags & 1) != 0, -1, false, {}, {}, {}});
            if (world.placed.back().hasCargo) World::InitCargoHinge(world.placed.back());
        }
        for (size_t i = 0; i < world.placed.size(); ++i) {
            auto& obj = world.placed[i];
            if (obj.id != "obor" && obj.id != "lentera") continue;
            bool onC = false; Vec3 loc{}; float dkY = 0;
            int bi = world.FindBoatUnder(obj.x, obj.z, onC, loc, dkY);
            if (bi >= 0) { obj.parentBoatIdx = bi; obj.parentOnCargo = onC; obj.boatLocalPos = loc; obj.y = dkY; }
        }
        for (const auto& dr : d.drops) world.SpawnDrop(dr.id, dr.n, {dr.x, world.H(dr.x, dr.z) + 0.3f, dr.z}, {0,0,0}, 0);
        spawn = {d.spX, d.spZ}; hasBedSpawn = d.hasBed; bedSpawn = {d.bdX, d.bdZ};
        settings.dc = d.dc != 0; settings.wc = d.wc != 0;
        weather.Reset(settings.dc, settings.wc);
        if (StoryModeNow()) {
            if (std::abs(d.nestX) > 0.5f || std::abs(d.nestZ) > 0.5f) {
                story.nestPos = {d.nestX, world.H(d.nestX, d.nestZ), d.nestZ};
                story.prisonPos = {d.prisonX, world.H(d.prisonX, d.prisonZ), d.prisonZ};
                story.landmarksReady = true;
            } else {
                story.EnsureLandmarks(world, spawn.x, spawn.y);
            }
            if (day >= 77 && ((story.storyFlags & 16u) != 0u) && ((story.storyFlags & 32u) == 0u)) {
                story.SpawnMonster(MonsterKind::TheQueen, ps.x + 18.0f, ps.z + 12.0f, world, 77, difficulty, true);
            }
        }
        ps.y = std::max(world.H(ps.x, ps.z), -0.95f);
        spyglassActive = false; bowDrawing = false; bowCharge = 0.0f; sleeping = false; ps.sl = 0; ui.sleepFade = 0;
        boy.ResetAnim();
        world.UpdateChunks(ps.x, ps.z, GetViewRadius(), true);
        started = true;
        ui.screen = RimbaUI::Screen::Playing;
    }

    void ContinueWorld(const std::string& id) {
        ReleaseVideoEngine();
        WorldSave d;
        if (!SaveSys::LoadWorld(id, d)) { ui.ShowFeed("Data dunia rusak"); return; }
        worldId = id;
        auto idx = SaveSys::LoadIndex();
        for (const auto& w : idx) if (w.id == id) { worldName = w.name; break; }
        ApplyWorldSave(d, false);
        snapshotSavedDay = day;
        WorldSave checkSnap;
        if (StoryModeNow() && !SaveSys::LoadDaySnapshot(worldId, checkSnap)) {
            snapshotSavedDay = -1;
            SaveCurrentWorld();
        }
        ui.ShowFeed(ps.creative ? ("Mode Kreatif (Kebal) · " + playerName) : ("Selamat datang, " + playerName));
    }

    void RetryDay() {
        if (worldId.empty()) { Respawn(); return; }
        WorldSave snap;
        if (!SaveSys::LoadDaySnapshot(worldId, snap)) {
            Respawn();
            return;
        }
        snap.hp = 100.0f;
        snap.hu = std::max(72.0f, snap.hu);
        snap.th = std::max(72.0f, snap.th);
        snap.st = 100.0f;
        snap.tp = 36.6f;
        snap.wet = 0.0f;
        ApplyWorldSave(snap, false);
        snapshotSavedDay = day;
        SaveCurrentWorld();
        ui.ShowFeed("RETRY DAY: Mengulang Hari ke-" + std::to_string(day) + "!");
    }

    void NewStoryGame() {
        std::string curName = worldName, curP = playerName;
        int curDiff = difficulty;
        bool curDc = settings.dc, curWc = settings.wc;
        int keepMode = (gameMode == 3) ? 3 : 0;
        if (!worldId.empty()) {
            SaveSys::ClearDaySnapshot(worldId);
        }
        StartNewWorld(curName, curP, curDiff, curDc, curWc, std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()), 0, keepMode);
        ui.ShowFeed("NEW GAME: Memulai ulang dari Day 01 / 77!");
    }

    void TesterGiveCombatGear(bool quiet = false) {
        auto addIf = [&](const char* id, int cnt) { if (inv.Count(id) < cnt) inv.Add(id, cnt - inv.Count(id)); };
        addIf("pedangB", 1); addIf("kapak", 1); addIf("beliung", 1);
        addIf("pancing3", 1); addIf("tenda", 1); addIf("perahu", 1); addIf("kapal_camp", 1);
        addIf("obor", 16); addIf("lentera", 4); addIf("peta", 1); addIf("teropong", 1);
        addIf("busur", 1); addIf("anak_panah", 48); addIf("kompas", 1); addIf("tombak", 1);
        addIf("tali", 4); addIf("kargo_kapal", 1);
        addIf("dagingMatang", 8); addIf("gelasA", 2);
        if (inv.armor[0].empty()) inv.armor[0] = {"helmB", 1};
        if (inv.armor[1].empty()) inv.armor[1] = {"bajuB", 1};
        if (inv.armor[2].empty()) inv.armor[2] = {"celanaB", 1};
        if (inv.armor[3].empty()) inv.armor[3] = {"sepatuB", 1};
        if (!quiet) ui.ShowFeed("Perlengkapan tempur & bertahan hidup ditambahkan!");
    }

    void TesterJumpDay(int targetDay, int timePreset) {
        day = std::max(1, std::min(77, targetDay));
        if (timePreset == 0) gameT = 1.0f / 24.0f;         // 07:00 Pagi
        else if (timePreset == 1) gameT = 12.18f / 24.0f;  // 18:10 Senja
        else if (timePreset == 2) gameT = 16.25f / 24.0f;  // 22:15 Malam (Boleh Tidur!)

        uint32_t keepExplore = story.storyFlags & (128u | 256u | 512u | 1024u);
        story.storyFlags = keepExplore | 128u;
        if (day > 20) story.storyFlags |= 1u;
        if (day > 21) story.storyFlags |= 2u;
        if (day > 41) story.storyFlags |= 4u;
        if (day > 61) story.storyFlags |= 8u;
        story.lastNotifiedDay = -1;
        story.cine = CinematicKind::None;
        story.rescueStep = 0;
        story.wasNight = false;
        for (auto& m : story.pool) m.active = false;
        for (auto& b : story.bolts) b.active = false;
        float fDayDummy = 0.0f;
        TerrainInfo ti = WorldGen::Info(ps.x, ps.z, seed);
        weather.Step(0.01f, gameT, day, fDayDummy, audio, water, {ps.x, ps.y, ps.z}, ti.biome, false, false, 0.0f, settings.dark, Clamp(int(std::round(settings.gfx)), 0, 3), seed);
        SaveCurrentWorld();
        ui.ShowFeed("Tester: Lompat ke Hari " + std::to_string(day) + " / 77");
    }

    void TesterSpawnQueen() {
        day = 77;
        gameT = 12.5f / 24.0f; // 18:30 dusk battle phase
        story.storyFlags |= (128u | 1u | 2u | 4u | 8u | 16u);
        story.storyFlags &= ~(32u | 64u);
        story.rescueStep = 0;
        story.cine = CinematicKind::None;
        for (auto& m : story.pool) if (m.active) m.active = false;
        float qx = ps.x + std::sin(ps.ry) * 14.0f;
        float qz = ps.z + std::cos(ps.ry) * 14.0f;
        if (world.H(qx, qz) < 0.8f) { qx = ps.x + 10.0f; qz = ps.z + 10.0f; }
        story.SpawnMonster(MonsterKind::TheQueen, qx, qz, world, 77, difficulty, true);
        audio.Play("queen_roar", 1.0f);
        ui.ShowFeed("Tester: THE QUEEN muncul di hadapanmu!");
    }

    void TesterKillQueen() {
        MonsterInst* q = story.FindQueen();
        if (!q) {
            day = 77;
            gameT = 12.5f / 24.0f;
            float qx = ps.x + std::sin(ps.ry) * 7.5f;
            float qz = ps.z + std::cos(ps.ry) * 7.5f;
            q = story.SpawnMonster(MonsterKind::TheQueen, qx, qz, world, 77, difficulty, true);
        }
        if (q) {
            std::string dummy;
            story.DamageMonster(*q, q->hp + 999.0f, std::sin(ps.ry), std::cos(ps.ry), ps, world, audio, dummy);
        }
    }

    void StartStoryFilm(int mode) {
        filmMode = mode;
        filmT = 0.0f;
        filmCues = 0;
        filmPs = PlayerState{};
        filmPs.gender = 0;
        filmPs.hp = 100.0f;
        boy.ResetAnim();
        ui.filmActive = true;
        ui.storyGuideOpen = false;
        ui.introCurtainAlpha = 1.0f;
        ui.introCurtainRgb = {0.0f, 0.0f, 0.0f};
        if (mode == 1) {
            filmPs.sit = true;
            filmPs.x = -1.35f; filmPs.y = 0.0f; filmPs.z = -2.15f; filmPs.ry = 1.05f;
            ui.filmTitle = "PROLOG · RUMAH KAKEK";
            ui.filmSub = "Suatu malam yang tenang, Kakek tua sedang bersantai di ruang tamunya...";
        } else {
            filmPs.air = true;
            filmPs.x = 0.0f; filmPs.y = 1.15f; filmPs.z = 2.65f; filmPs.ry = kPi;
            ui.filmTitle = "EPILOG · KEMBALI KE RUMAH";
            ui.filmSub = "Melalui portal perut Monster Ratu, Kakek terlempar pulang ke dapurnya!";
        }
    }

    void SkipStoryFilm() {
        int m = filmMode;
        filmMode = 0;
        ui.filmActive = false;
        ui.introCurtainAlpha = 0.0f;
        boy.ResetAnim();
        if (m == 1) {
            ui.screen = RimbaUI::Screen::Playing;
            ui.storyGuideOpen = true;
            SaveCurrentWorld();
            ui.ShowFeed("STORY 77 HARI DIMULAI! Kalahkan The Queen di Hari ke-77!");
        } else if (m == 2) {
            story.rescueStep = 6;
            story.storyFlags |= 64u;
            ui.screen = RimbaUI::Screen::VictoryEnding;
            SaveCurrentWorld();
        }
    }

    void UpdateStoryFilm(float dt) {
        simNow += dt;
        filmT += dt;
        if (filmMode == 1) {
            // 0..18.2s IntroHouse Film
            if (filmT < 0.7f) {
                ui.introCurtainRgb = {0, 0, 0};
                ui.introCurtainAlpha = 1.0f - Clamp01(filmT / 0.7f);
            } else if (filmT < 17.2f) {
                ui.introCurtainAlpha = 0.0f;
            } else {
                ui.introCurtainRgb = {0.90f, 0.96f, 1.0f};
                ui.introCurtainAlpha = Clamp01((filmT - 17.2f) / 0.95f);
            }

            if (filmT < 5.0f) {
                filmPs.sit = true; filmPs.mv = 0.0f; filmPs.air = false;
                filmPs.x = -1.35f; filmPs.y = 0.0f; filmPs.z = -2.15f; filmPs.ry = 1.05f;
                ui.filmTitle = "PROLOG · MALAM YANG TENANG";
                ui.filmSub = "Kakek tua sedang bersantai di kursi ruang tamu rumahnya...";
            } else if (filmT < 8.5f) {
                if ((filmCues & 1) == 0) {
                    filmCues |= 1;
                    boy.TriggerHit();
                    audio.Play("hit", 1.0f, 0.78f);
                    audio.Play("chop", 0.95f, 0.65f);
                }
                filmPs.sit = false; filmPs.mv = 0.0f;
                float u = Clamp01((filmT - 5.0f) / 1.3f);
                filmPs.x = Lerp(-1.35f, -0.75f, Smooth(u));
                filmPs.z = Lerp(-2.15f, -1.75f, Smooth(u));
                filmPs.ry = Lerp(1.05f, 0.28f, u);
                ui.filmTitle = "BRAK!! KRANG!!";
                ui.filmSub = "Tiba-tiba terdengar suara gaduh panci berjatuhan dari arah dapur!";
            } else if (filmT < 13.0f) {
                if ((filmCues & 2) == 0) {
                    filmCues |= 2;
                    audio.Play("seal_break", 1.0f, 0.85f);
                    audio.Play("flare", 0.75f);
                }
                float u = Clamp01((filmT - 8.5f) / 4.2f);
                filmPs.sit = false;
                filmPs.mv = (u < 0.88f) ? 0.55f : 0.0f;
                filmPs.x = Lerp(-0.75f, -0.15f, Smooth(u));
                filmPs.z = Lerp(-1.75f, 0.95f, Smooth(u));
                filmPs.ry = Lerp(0.28f, 0.04f, u);
                ui.filmTitle = "PORTAL TERBUKA DI DAPUR!";
                ui.filmSub = "Sebuah portal dimensi biru-ungu raksasa muncul dan menarik seluruh isi dapur!";
            } else {
                if ((filmCues & 4) == 0) {
                    filmCues |= 4;
                    boy.TriggerHit();
                    audio.Play("queen_roar", 0.75f, 0.72f);
                    audio.Play("hurt", 0.85f);
                }
                float u = Clamp01((filmT - 13.0f) / 4.8f);
                float su = u * u;
                filmPs.air = true; filmPs.mv = 0.0f;
                filmPs.x = Lerp(-0.15f, 0.0f, su) + std::sin(filmT * 10.0f) * 0.14f * (1.0f - u);
                filmPs.y = Lerp(0.0f, 1.55f, su);
                filmPs.z = Lerp(0.95f, 3.05f, su);
                filmPs.ry = filmT * (4.5f * su);
                ui.filmTitle = "KAKEK TERSEDOT MASUK PORTAL!";
                ui.filmSub = "Tarikan portal begitu kuat... Kakek terlempar masuk ke dunia LostBoy!";
                if (filmT >= 18.2f) {
                    SkipStoryFilm();
                    return;
                }
            }
            boy.UpdateAnimation(filmPs, world, dt, simNow, true, 0.0f, false, false, false, false,
                                Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), 0.0f);
        } else if (filmMode == 2) {
            // 0..13.5s OutroHome Film
            if (filmT < 0.8f) {
                ui.introCurtainRgb = {0.90f, 0.96f, 1.0f};
                ui.introCurtainAlpha = 1.0f - Clamp01(filmT / 0.8f);
            } else if (filmT < 12.0f) {
                ui.introCurtainAlpha = 0.0f;
            } else {
                ui.introCurtainRgb = {0, 0, 0};
                ui.introCurtainAlpha = Clamp01((filmT - 12.0f) / 1.4f);
            }

            if (filmT < 3.6f) {
                if ((filmCues & 1) == 0) {
                    filmCues |= 1;
                    audio.Play("seal_break", 0.85f, 1.1f);
                }
                float u = Clamp01(filmT / 2.2f);
                filmPs.air = (u < 0.72f);
                filmPs.sit = false;
                filmPs.mv = (u >= 0.72f) ? 0.35f : 0.0f;
                filmPs.x = 0.0f;
                filmPs.y = (u < 0.72f) ? Lerp(1.35f, 0.0f, Smooth(u / 0.72f)) : 0.0f;
                filmPs.z = Lerp(2.75f, 1.35f, Smooth(u));
                filmPs.ry = kPi;
                ui.filmTitle = "KEMBALI DARI DUNIA MONSTER";
                ui.filmSub = "Portal menyusut lalu menutup rapat — Kakek berhasil kembali ke dapurnya!";
            } else if (filmT < 8.8f) {
                if ((filmCues & 2) == 0) {
                    filmCues |= 2;
                    audio.Play("catch", 0.9f);
                }
                float u = Clamp01((filmT - 3.6f) / 4.8f);
                filmPs.air = false; filmPs.sit = false;
                filmPs.mv = (u < 0.90f) ? 0.50f : 0.0f;
                filmPs.x = Lerp(0.0f, -1.35f, Smooth(u));
                filmPs.y = 0.0f;
                filmPs.z = Lerp(1.35f, -2.15f, Smooth(u));
                filmPs.ry = Lerp(kPi, -2.45f, u);
                ui.filmTitle = "77 HARI TELAH BERAKHIR";
                ui.filmSub = "Cahaya pagi yang hangat menyinari rumah yang kembali damai...";
            } else {
                filmPs.air = false; filmPs.mv = 0.0f; filmPs.sit = true;
                filmPs.x = -1.35f; filmPs.y = 0.0f; filmPs.z = -2.15f; filmPs.ry = 1.05f;
                ui.filmTitle = "SELAMAT PULANG, KAKEK!";
                ui.filmSub = "Setelah mengalahkan The Queen, Kakek kembali santai menikmati ketenangan rumah.";
                if (filmT >= 13.5f) {
                    SkipStoryFilm();
                    return;
                }
            }
            boy.UpdateAnimation(filmPs, world, dt, simNow, true, 0.0f, false, false, false, false,
                                Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), Quat::Identity(), 0.0f);
        }
    }

    void RenderMainMenuScene(float dt) {
        EnsureWorldAssetsLoaded();
        if (!boy.heldId.empty()) boy.RebuildHeld("");

        static PlayerState menuPs{};
        static bool menuPsInit = false;
        const float manX = 1.42f, manZ = 0.08f;
        const float manG = ObjectMeshBank::MenuSnowH(manX, manZ);
        const float manRy = -2.36f; // Seated 3/4 facing campfire & camera
        if (!menuPsInit) {
            menuPs = PlayerState{};
            menuPs.hp = 100.0f;
            menuPs.boatIdx = -1;
            menuPs.mountIdx = -1;
            menuPs.sit = true;
            menuPsInit = true;
        }
        menuPs.x = manX; menuPs.y = manG; menuPs.z = manZ; menuPs.ry = manRy;
        menuPs.sit = true; menuPs.sl = 0.0f; menuPs.air = false; menuPs.sw = false; menuPs.sneakA = 0.0f;
        boy.sitEnterT = 0.0f; boy.sitExitT = 0.0f;

        float animDt = Clamp(dt, 0.001f, 0.05f);
        float br = std::sin(simNow * 1.85f);
        Quat olSpine = Quat::EulerDeg(5.0f + br * 1.3f, -6.0f, 0.0f);
        Quat olArmR  = Quat::EulerDeg(-24.0f + br * 0.8f, 4.0f, 8.0f);
        Quat olForeR = Quat::EulerDeg(-58.0f, -10.0f, 0.0f);
        Quat olArmL  = Quat::EulerDeg(-44.0f + br * 0.7f, -4.0f, -10.0f);
        Quat olForeL = Quat::EulerDeg(-56.0f, 6.0f, 0.0f);
        boy.UpdateAnimation(menuPs, world, animDt, simNow, true, 0.0f, true, true, false, true,
                            olSpine, olArmR, olForeR, olArmL, olForeL, 86.0f);

        float asp = float(winW) / float(std::max(1, winH));
        Vec3 camPos{-0.95f + std::sin(simNow * 0.28f) * 0.045f, 1.98f + std::cos(simNow * 0.34f) * 0.020f, -5.85f};
        Vec3 camTarget{-0.55f, 1.02f, 0.35f};
        Mat4 view = Mat4::LookAtLH(camPos, camTarget, {0, 1, 0});
        Mat4 proj = Mat4::PerspectiveLH(52.0f, asp, 0.1f, 260.0f);
        Mat4 vp = proj * view;
        Vec3 camFwd = (camTarget - camPos).Normalized();
        Vec3 camRight = Cross({0, 1, 0}, camFwd).Normalized();
        Vec3 camUp = Cross(camFwd, camRight).Normalized();

        glViewport(0, 0, winW, winH);
        glClearColor(0.025f, 0.045f, 0.095f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);

        // 1. Starry Alpine Twilight SkyDome + Slowly Drifting Twinkle Stars
        const Vec3 horCol{0.055f, 0.095f, 0.195f};
        const Vec3 midCol{0.028f, 0.052f, 0.120f};
        const Vec3 zenCol{0.010f, 0.020f, 0.055f};
        const Vec3 moonDir = Vec3{-0.52f, 0.64f, 0.56f}.Normalized();

        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        glUseProgram(shaders.sky.prog);
        shaders.sky.SetM4("u_mvp", vp * Mat4::TRS(camPos, Quat::Identity(), {210, 210, 210}));
        shaders.sky.SetV3("u_hor", horCol);
        shaders.sky.SetV3("u_mid", midCol);
        shaders.sky.SetV3("u_zen", zenCol);
        shaders.sky.SetV3("u_sunDir", -moonDir);
        shaders.sky.SetV3("u_moonDir", moonDir);
        shaders.sky.SetF1("u_sunset", 0.0f);
        shaders.sky.SetF1("u_night", 0.96f);
        shaders.sky.SetF1("u_glowK", 0.32f);
        shaders.sky.SetF1("u_cloudCov", 0.0f);
        shaders.sky.SetF1("u_aces", 1.0f);
        objMeshes.skyDome.Draw();

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(shaders.unlit.prog);
        shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(camPos, Quat::EulerDeg(0, simNow * 0.42f, 0), {205, 205, 205}));
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.white); shaders.unlit.SetI1("u_tex", 0);
        shaders.unlit.SetV4("u_tint", {0.92f, 0.96f, 1.0f, 0.94f});
        objMeshes.starPoints.Draw();
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glEnable(GL_CULL_FACE);

        // 2. Snowy Night Lighting + Warm Flickering Campfire Point Light + Soft Tent Glow
        const Vec3 firePos{0.18f, ObjectMeshBank::MenuSnowH(0.18f, -0.35f), -0.35f};
        const float tentX = 3.12f, tentZ = 1.48f;
        const float tentG = ObjectMeshBank::MenuSnowH(tentX, tentZ);
        float flick = 1.0f + 0.11f * std::sin(simNow * 9.3f) + 0.07f * std::cos(simNow * 17.1f);
        Vec4 pts[12]{}; Vec3 pCols[12]{};
        pts[0] = {firePos.x, firePos.y + 0.65f, firePos.z, 3.85f * flick}; pCols[0] = {1.0f, 0.54f, 0.16f};
        pts[1] = {tentX - 0.35f, tentG + 0.55f, tentZ - 0.35f, 0.72f};      pCols[1] = {1.0f, 0.66f, 0.26f};

        static const char* kPtsNames[12] = {"u_pts[0]","u_pts[1]","u_pts[2]","u_pts[3]","u_pts[4]","u_pts[5]","u_pts[6]","u_pts[7]","u_pts[8]","u_pts[9]","u_pts[10]","u_pts[11]"};
        static const char* kPtColNames[12] = {"u_ptCols[0]","u_ptCols[1]","u_ptCols[2]","u_ptCols[3]","u_ptCols[4]","u_ptCols[5]","u_ptCols[6]","u_ptCols[7]","u_ptCols[8]","u_ptCols[9]","u_ptCols[10]","u_ptCols[11]"};
        auto setupLitProg = [&](const GLShader& sh) {
            glUseProgram(sh.prog);
            sh.SetM4("u_vp", vp);
            sh.SetM4("u_lightVP", Mat4::Identity());
            sh.SetV3("u_camPos", camPos);
            sh.SetF1("u_useShadow", 0.0f);
            sh.SetF1("u_shSize", 512.0f);
            sh.SetF1("u_aces", 1.0f);
            sh.SetF1("u_reflClip", 0.0f);
            sh.SetV3("u_sunDir", moonDir);
            sh.SetV3("u_sunCol", {0.34f, 0.45f, 0.72f});
            sh.SetV3("u_ambCol", {0.11f, 0.16f, 0.29f});
            sh.SetV3("u_hemiSky", {0.16f, 0.24f, 0.42f});
            sh.SetV3("u_hemiGnd", {0.06f, 0.08f, 0.14f});
            sh.SetV3("u_fogCol", {0.042f, 0.072f, 0.145f});
            sh.SetF1("u_fogNear", 26.0f);
            sh.SetF1("u_fogFar", 92.0f);
            for (int i = 0; i < 12; ++i) { sh.SetV4(kPtsNames[i], pts[i]); sh.SetV3(kPtColNames[i], pCols[i]); }
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, textures.white); sh.SetI1("u_shadowMap", 1);
            sh.SetI1("u_tex", 0);
        };

        setupLitProg(shaders.object);
        auto drawObjMesh = [&](const GPUMesh& m, const Mat4& M, GLuint tex = 0, Vec4 tint = {1,1,1,1}, Vec3 em = {0,0,0}) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, tex ? tex : textures.white);
            shaders.object.SetF1("u_hasTex", tex ? 1.0f : 0.0f);
            shaders.object.SetV4("u_tint", tint);
            shaders.object.SetV3("u_emissive", em);
            shaders.object.SetM4("u_model", M);
            m.Draw();
        };

        // Snow Ground
        drawObjMesh(objMeshes.menuSnowGround, Mat4::Identity(), textures.snow, {0.92f, 0.95f, 1.0f, 1.0f});

        // Distant Alpine Snow-Capped Mountains Silhouette
        struct MtnDef { float x, z, rx, h, rz, yaw; };
        static const MtnDef kMtns[] = {
            {-44.0f, 48.0f, 16.0f, 14.5f, 14.0f,  12.0f},
            {-28.0f, 44.0f, 15.0f, 13.0f, 13.0f, -24.0f},
            {-12.0f, 46.0f, 18.0f, 16.5f, 15.0f,  35.0f},
            {  5.0f, 43.0f, 15.0f, 12.5f, 13.0f, -15.0f},
            { 20.0f, 47.0f, 17.0f, 15.5f, 14.0f,  22.0f},
            { 36.0f, 45.0f, 16.0f, 14.0f, 14.0f, -38.0f},
            { 50.0f, 49.0f, 16.0f, 13.5f, 13.0f,  14.0f},
        };
        for (const auto& mt : kMtns) {
            drawObjMesh(objMeshes.menuSnowMtn,
                        Mat4::TRS({mt.x, 2.2f, mt.z}, Quat::EulerDeg(0, mt.yaw, 0), {mt.rx, mt.h, mt.rz}),
                        0, {0.82f, 0.88f, 1.0f, 1.0f});
        }

        // Snowy Pine Forest Ring (framing left buttons & background vista without blocking center clearing)
        struct PineDef { float x, z, sc, yaw; };
        static const PineDef kPines[] = {
            {-8.6f,  2.2f, 1.35f,  18.0f}, {-6.8f,  6.4f, 1.48f, 102.0f}, {-9.8f,  9.8f, 1.62f, 210.0f},
            {-4.6f,  8.8f, 1.32f,  64.0f}, {-2.6f, 11.4f, 1.55f, 148.0f}, { 0.4f, 12.6f, 1.45f, 280.0f},
            { 3.8f, 11.8f, 1.50f,  38.0f}, { 6.6f,  9.2f, 1.42f, 172.0f}, { 8.4f,  4.8f, 1.38f, 245.0f},
            { 6.2f,  2.6f, 1.18f,  88.0f}, { 9.8f, 12.2f, 1.68f, 315.0f}, {-11.8f, 5.2f, 1.58f,  52.0f},
            {-7.5f, 15.5f, 1.75f, 194.0f}, {-1.5f, 16.8f, 1.72f, 112.0f}, { 4.8f, 16.2f, 1.66f,  15.0f},
            {11.6f, 16.5f, 1.80f, 232.0f}, {-14.2f,12.5f, 1.85f,  82.0f}, { 7.6f, -1.8f, 1.24f, 155.0f},
            {-6.4f, -1.4f, 1.15f, 265.0f}, {-10.6f,-0.6f, 1.44f,  42.0f},
        };
        for (const auto& pn : kPines) {
            float py = ObjectMeshBank::MenuSnowH(pn.x, pn.z);
            drawObjMesh(objMeshes.menuSnowPine,
                        Mat4::TRS({pn.x, py, pn.z}, Quat::EulerDeg(0, pn.yaw, 0), {pn.sc, pn.sc, pn.sc}),
                        0, {0.88f, 0.92f, 0.98f, 1.0f});
        }

        // Boulders beside Campfire & Chopped Campfire Seat Log
        float r1Y = ObjectMeshBank::MenuSnowH(-1.38f, 1.25f);
        drawObjMesh(objMeshes.rock, Mat4::TRS({-1.38f, r1Y - 0.12f, 1.25f}, Quat::EulerDeg(4, 38, -3), {1.32f, 1.18f, 1.28f}),
                    textures.rock, {0.80f, 0.84f, 0.92f, 1.0f});
        float r2Y = ObjectMeshBank::MenuSnowH(-2.12f, 0.35f);
        drawObjMesh(objMeshes.rock, Mat4::TRS({-2.12f, r2Y - 0.08f, 0.35f}, Quat::EulerDeg(-6, 124, 5), {0.62f, 0.54f, 0.58f}),
                    textures.rock, {0.78f, 0.82f, 0.90f, 1.0f});
        float logY = ObjectMeshBank::MenuSnowH(-0.56f, -0.58f);
        drawObjMesh(objMeshes.unitCube, Mat4::TRS({-0.56f, logY + 0.12f, -0.58f}, Quat::EulerDeg(0, 26.0f, 0), {0.82f, 0.24f, 0.26f}),
                    textures.barkPine, {0.68f, 0.50f, 0.36f, 1.0f});

        // Stone-ring Campfire Logs & Emissive Ember Core
        drawObjMesh(objMeshes.fireLogs, Mat4::TRS(firePos, Quat::EulerDeg(0, 22.0f, 0), {1.12f, 1.12f, 1.12f}),
                    textures.barkTree, {1, 1, 1, 1}, {0.35f * flick, 0.10f * flick, 0.02f});

        // Olive / Beige A-Frame Tent
        glDisable(GL_CULL_FACE);
        drawObjMesh(objMeshes.tentMesh,
                    Mat4::TRS({tentX, tentG - 0.02f, tentZ}, Quat::EulerDeg(0, -118.0f, 0), {1.08f, 1.08f, 1.08f}),
                    0, {0.76f, 0.74f, 0.64f, 1.0f});
        glEnable(GL_CULL_FACE);

        // Rustic Wooden Chair Calibrated Under Seated Man's Hips
        {
            float seatY = boy.boneWorld[B_HIPS].m[13] - 0.075f;
            float legH = Clamp(seatY - manG, 0.26f, 0.62f);
            float seatW = 0.56f, seatD = 0.52f;
            Quat mq = Quat::EulerDeg(0, manRy * kRad2Deg, 0);
            Vec3 baseP{manX, manG, manZ};
            Vec4 woodCol{0.64f, 0.44f, 0.28f, 1.0f};
            auto drawChairPart = [&](const Vec3& loc, const Vec3& scl) {
                drawObjMesh(objMeshes.unitCube, Mat4::TRS(baseP + mq.Rotate(loc), mq, scl), textures.plank, woodCol);
            };
            drawChairPart({0.0f, legH, -0.02f}, {seatW, 0.055f, seatD});
            float lx = seatW * 0.41f, lzf = seatD * 0.40f - 0.02f, lzb = -seatD * 0.40f - 0.02f;
            drawChairPart({-lx, legH * 0.5f, lzf}, {0.065f, legH, 0.065f});
            drawChairPart({ lx, legH * 0.5f, lzf}, {0.065f, legH, 0.065f});
            drawChairPart({-lx, (legH + 0.54f) * 0.5f, lzb}, {0.065f, legH + 0.54f, 0.065f});
            drawChairPart({ lx, (legH + 0.54f) * 0.5f, lzb}, {0.065f, legH + 0.54f, 0.065f});
            drawChairPart({0.0f, legH + 0.28f, lzb}, {seatW - 0.04f, 0.09f, 0.05f});
            drawChairPart({0.0f, legH + 0.46f, lzb}, {seatW - 0.02f, 0.11f, 0.05f});
        }

        // Upright Camp Spear Gripped Beside Man's Left Side
        {
            Vec3 handLPos{boy.handLWorld.m[12], boy.handLWorld.m[13], boy.handLWorld.m[14]};
            float sx = boy.playerModels[0].valid ? handLPos.x : (manX + 0.34f);
            float sz = boy.playerModels[0].valid ? handLPos.z : (manZ - 0.22f);
            float sg = ObjectMeshBank::MenuSnowH(sx, sz);
            drawObjMesh(objMeshes.menuSpear,
                        Mat4::TRS({sx, sg + 0.84f, sz}, Quat::EulerDeg(2.5f, 0.0f, -4.5f), {1.0f, 1.0f, 1.0f}),
                        0, {0.96f, 0.96f, 1.0f, 1.0f});
        }

        // Seated Explorer Man (default Man model without helmet/armor clutter)
        setupLitProg(shaders.skinnedObj);
        const auto& pm = boy.playerModels[0];
        if (pm.valid && pm.mesh.vao) {
            if (pm.doubleSided) glDisable(GL_CULL_FACE); else glEnable(GL_CULL_FACE);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, pm.tex ? pm.tex : textures.white);
            shaders.skinnedObj.SetF1("u_hasTex", pm.tex ? 1.0f : 0.0f);
            shaders.skinnedObj.SetF1("u_alphaCut", pm.alphaCut ? 0.45f : 0.0f);
            shaders.skinnedObj.SetV4("u_tint", {1, 1, 1, 1});
            shaders.skinnedObj.SetV3("u_emissive", {0, 0, 0});
            shaders.skinnedObj.SetM4("u_model", boy.rootWorld);
            shaders.skinnedObj.SetM4Array("u_bones[0]", boy.skinMats, 16);
            pm.mesh.Draw();
            if (pm.doubleSided) glEnable(GL_CULL_FACE);
        }

        // Soft Contact Shadows Under Hero Props + Warm Campfire Snow Glow + Billowing Flame + Rising Embers + Snowflakes
        glEnable(GL_BLEND);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);

        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(shaders.unlit.prog);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.circleSoft); shaders.unlit.SetI1("u_tex", 0);
        auto drawGroundShadow = [&](float sx, float sz, float rx, float rz, float alpha) {
            float sy = ObjectMeshBank::MenuSnowH(sx, sz) + 0.03f;
            shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS({sx, sy, sz}, Quat::EulerDeg(-90.0f, 0, 0), {rx, rz, 1.0f}));
            shaders.unlit.SetV4("u_tint", {0.03f, 0.05f, 0.11f, alpha});
            objMeshes.dropQuad.Draw();
        };
        drawGroundShadow(-1.38f, 1.25f, 2.35f, 2.15f, 0.56f);
        drawGroundShadow(manX, manZ, 1.45f, 1.45f, 0.54f);
        drawGroundShadow(tentX, tentZ, 3.15f, 2.85f, 0.58f);

        // Additive Firelight Pool on Snow
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glBindTexture(GL_TEXTURE_2D, textures.fireGlow);
        shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS({firePos.x, firePos.y + 0.04f, firePos.z}, Quat::Identity(), {1.35f * flick, 1.0f, 1.35f * flick}));
        shaders.unlit.SetV4("u_tint", {1.0f, 0.62f, 0.24f, 0.85f});
        objMeshes.fireGlowDisc.Draw();

        // Multi-Layer Flickering Campfire Flames
        glUseProgram(shaders.flame.prog);
        shaders.flame.SetM4("u_vp", vp);
        shaders.flame.SetV3("u_camRight", camRight);
        shaders.flame.SetV3("u_up", {0, 1, 0});
        shaders.flame.SetF1("u_style", 0.0f);
        shaders.flame.SetF1("u_time", simNow);
        float layers[4][4] = {{0,0,1.02f,1.56f}, {0.13f,0.10f,0.64f,1.08f}, {-0.12f,-0.13f,0.56f,0.96f}, {0,0,0.40f,0.78f}};
        float seeds[4] = {1.3f, 4.7f, 8.1f, 11.9f};
        float flScale = 0.92f + 0.14f * std::sin(simNow * 13.0f);
        for (int l = 0; l < 4; ++l) {
            shaders.flame.SetV3("u_origin", {firePos.x + layers[l][0], firePos.y + 0.14f, firePos.z + layers[l][1]});
            shaders.flame.SetF1("u_width", layers[l][2] * flScale);
            shaders.flame.SetF1("u_height", layers[l][3] * flScale);
            shaders.flame.SetF1("u_seed", seeds[l]);
            shaders.flame.SetF1("u_intensity", 1.1f);
            objMeshes.flameQuad.Draw();
        }

        // Animated Rising Fire Embers & Gently Drifting Snowflakes
        Mat4 camBillRot = Mat4::Identity();
        camBillRot.m[0] = camRight.x; camBillRot.m[1] = camRight.y; camBillRot.m[2] = camRight.z;
        camBillRot.m[4] = camUp.x;    camBillRot.m[5] = camUp.y;    camBillRot.m[6] = camUp.z;
        camBillRot.m[8] = camFwd.x;   camBillRot.m[9] = camFwd.y;   camBillRot.m[10] = camFwd.z;

        glUseProgram(shaders.unlit.prog);
        glBindTexture(GL_TEXTURE_2D, textures.circleSoft);
        for (int i = 0; i < 28; ++i) {
            float period = 2.4f + float(i % 5) * 0.42f;
            float phase = std::fmod(simNow + float(i) * 0.37f, period) / period;
            float ang = float(i) * 2.39996f + phase * 3.8f + simNow * 0.6f;
            float rad = 0.08f + phase * 0.56f + 0.10f * std::sin(phase * 6.28f + float(i));
            Vec3 ep{
                firePos.x + std::cos(ang) * rad,
                firePos.y + 0.25f + phase * 3.35f,
                firePos.z + std::sin(ang) * rad
            };
            float sz = (0.045f + 0.025f * float(i % 3)) * (1.0f - phase * 0.55f);
            float al = std::sin(phase * kPi) * 0.88f;
            Mat4 EM = Mat4::Translate(ep) * camBillRot * Mat4::Scale({sz, sz, 1.0f});
            shaders.unlit.SetM4("u_mvp", vp * EM);
            shaders.unlit.SetV4("u_tint", {1.0f, Lerp(0.76f, 0.32f, phase), 0.14f, al});
            objMeshes.dropQuad.Draw();
        }

        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBindTexture(GL_TEXTURE_2D, textures.snowTex);
        for (int i = 0; i < 72; ++i) {
            float cycle = 6.5f + float(i % 7) * 0.75f;
            float tNorm = std::fmod(simNow * (0.85f + 0.06f * float(i % 4)) + float(i) * 0.61f, cycle) / cycle;
            uint32_t h1 = uint32_t(i) * 747796405u + 2891336453u;
            uint32_t h2 = h1 * 277803737u + 1234567u;
            float fx = -6.2f + float(h1 & 1023u) / 1023.0f * 13.0f + std::sin(simNow * 0.9f + float(i)) * 0.35f;
            float fz = -4.2f + float((h1 >> 10) & 1023u) / 1023.0f * 12.8f + std::cos(simNow * 0.7f + float(i)) * 0.25f;
            float fy = Lerp(5.8f, -0.2f, tNorm);
            float sz = 0.038f + float(h2 & 7u) * 0.008f;
            float al = Clamp01(std::min(tNorm * 6.0f, (1.0f - tNorm) * 4.5f)) * 0.72f;
            float dFire = std::hypot(fx - firePos.x, fz - firePos.z);
            float warm = Clamp01(1.0f - dFire / 4.2f) * Clamp01(1.0f - fy / 3.5f);
            Vec4 sc = LerpColor({0.84f, 0.91f, 1.0f, al}, {1.0f, 0.78f, 0.50f, al}, warm * 0.65f);
            Mat4 SM = Mat4::Translate({fx, fy, fz}) * camBillRot * Mat4::Scale({sz, sz, 1.0f});
            shaders.unlit.SetM4("u_mvp", vp * SM);
            shaders.unlit.SetV4("u_tint", sc);
            objMeshes.dropQuad.Draw();
        }

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
    }

    void RenderStoryFilmScene(float /*dt*/) {
        float asp = float(winW) / std::max(1, winH);
        bool isOutro = (filmMode == 2);
        Vec3 cPos{2.6f, 2.2f, -3.9f}, cTgt{0.0f, 1.1f, 0.0f};
        float fov = 66.0f;
        if (filmMode == 1) {
            if (filmT < 5.0f) {
                float u = filmT / 5.0f;
                cTgt = {-0.35f, 1.05f, -0.75f};
                cPos = {Lerp(2.45f, 1.85f, u), Lerp(2.05f, 1.85f, u), Lerp(-3.85f, -3.45f, u)};
                fov = 66.0f;
            } else if (filmT < 8.5f) {
                float u = Clamp01((filmT - 5.0f) / 3.5f);
                cTgt = {Lerp(-0.35f, 0.65f, u), 1.15f, Lerp(-0.75f, 1.65f, u)};
                cPos = {Lerp(1.85f, -1.95f, u), Lerp(1.85f, 2.15f, u), Lerp(-3.45f, -2.55f, u)};
                fov = 68.0f;
            } else if (filmT < 13.0f) {
                float u = Clamp01((filmT - 8.5f) / 4.5f);
                cTgt = {0.0f, 1.35f, Lerp(1.4f, 2.85f, u)};
                cPos = {Lerp(-1.95f, -2.35f, u), Lerp(2.15f, 2.05f, u), Lerp(-2.55f, -0.55f, u)};
                fov = Lerp(68.0f, 72.0f, u);
            } else {
                float u = Clamp01((filmT - 13.0f) / 5.2f);
                cTgt = {0.0f, 1.55f, 3.05f};
                cPos = {Lerp(-2.35f, 1.35f, u), Lerp(2.05f, 1.80f, u), Lerp(-0.55f, 0.55f, u)};
                fov = Lerp(72.0f, 82.0f, u);
            }
        } else {
            if (filmT < 4.0f) {
                float u = Clamp01(filmT / 4.0f);
                cTgt = {0.0f, 1.25f, Lerp(2.55f, 1.35f, u)};
                cPos = {Lerp(2.35f, 2.15f, u), 2.05f, Lerp(-0.35f, -1.15f, u)};
                fov = 68.0f;
            } else if (filmT < 9.0f) {
                float u = Clamp01((filmT - 4.0f) / 5.0f);
                cTgt = {filmPs.x * 0.5f, 1.05f, filmPs.z * 0.6f};
                cPos = {Lerp(2.15f, 2.55f, u), 2.05f, Lerp(-1.15f, -3.75f, u)};
                fov = 66.0f;
            } else {
                float u = Clamp01((filmT - 9.0f) / 4.5f);
                cTgt = {-0.55f, 1.05f, -1.65f};
                cPos = {Lerp(2.55f, 2.85f, u), Lerp(2.05f, 2.25f, u), Lerp(-3.75f, -4.15f, u)};
                fov = Lerp(66.0f, 70.0f, u);
            }
        }

        // NOTE: PerspectiveLH expects fov in DEGREES (it multiplies kDeg2Rad internally)!
        Mat4 vp = Mat4::PerspectiveLH(fov, asp, 0.12f, 80.0f) * Mat4::LookAtLH(cPos, cTgt, {0, 1, 0});
        glViewport(0, 0, winW, winH);
        glClearColor(isOutro ? 0.18f : 0.02f, isOutro ? 0.24f : 0.03f, isOutro ? 0.34f : 0.07f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);

        // Interior lighting: warm Living Room lamp + overhead bulb + dynamic Portal glow
        float portalPow = 0.0f;
        if (filmMode == 1 && filmT >= 8.2f) portalPow = Clamp01((filmT - 8.2f) / 1.4f) * (3.6f + 0.6f * std::sin(simNow * 14.0f));
        else if (filmMode == 2 && filmT < 4.2f) portalPow = (1.0f - Clamp01((filmT - 2.2f) / 1.8f)) * 3.2f;

        float lampPow = (filmMode == 1 && filmT > 5.0f && filmT < 8.5f) ? (1.5f + 1.0f * std::sin(simNow * 28.0f)) : 3.2f;
        Vec4 pts[12]{}; Vec3 pCols[12]{};
        pts[0] = {0.15f, 1.55f, -2.35f, lampPow};  pCols[0] = {1.0f, 0.78f, 0.42f};
        pts[1] = {0.0f, 1.65f, 3.05f, portalPow};   pCols[1] = isOutro ? Vec3{0.35f, 0.92f, 1.0f} : Vec3{0.58f, 0.32f, 1.0f};
        pts[2] = {0.0f, 2.95f, -1.0f, isOutro ? 2.6f : 1.7f}; pCols[2] = isOutro ? Vec3{1.0f, 0.92f, 0.72f} : Vec3{0.92f, 0.85f, 0.72f};
        pts[3] = {0.0f, 2.95f,  2.2f, isOutro ? 2.6f : 1.4f}; pCols[3] = isOutro ? Vec3{1.0f, 0.92f, 0.72f} : Vec3{0.78f, 0.84f, 0.95f};

        static const char* kPtsNames[12] = {"u_pts[0]","u_pts[1]","u_pts[2]","u_pts[3]","u_pts[4]","u_pts[5]","u_pts[6]","u_pts[7]","u_pts[8]","u_pts[9]","u_pts[10]","u_pts[11]"};
        static const char* kPtColNames[12] = {"u_ptCols[0]","u_ptCols[1]","u_ptCols[2]","u_ptCols[3]","u_ptCols[4]","u_ptCols[5]","u_ptCols[6]","u_ptCols[7]","u_ptCols[8]","u_ptCols[9]","u_ptCols[10]","u_ptCols[11]"};

        auto setupLitProg = [&](const GLShader& sh) {
            glUseProgram(sh.prog);
            sh.SetM4("u_vp", vp);
            sh.SetM4("u_lightVP", Mat4::Identity());
            sh.SetV3("u_camPos", cPos);
            sh.SetF1("u_useShadow", 0.0f);
            sh.SetF1("u_shSize", 512.0f);
            sh.SetF1("u_aces", 1.0f);
            sh.SetF1("u_reflClip", 0.0f);
            sh.SetV3("u_sunDir", Vec3{0.4f, 0.8f, -0.3f}.Normalized());
            sh.SetV3("u_sunCol", isOutro ? Vec3{0.95f, 0.88f, 0.74f} : Vec3{0.38f, 0.42f, 0.56f});
            sh.SetV3("u_ambCol", isOutro ? Vec3{0.62f, 0.58f, 0.52f} : Vec3{0.42f, 0.38f, 0.44f});
            sh.SetV3("u_hemiSky", isOutro ? Vec3{0.60f, 0.58f, 0.55f} : Vec3{0.36f, 0.36f, 0.46f});
            sh.SetV3("u_hemiGnd", Vec3{0.26f, 0.20f, 0.16f});
            sh.SetV3("u_fogCol", {0.06f, 0.06f, 0.10f});
            sh.SetF1("u_fogNear", 28.0f);
            sh.SetF1("u_fogFar", 80.0f);
            for (int i = 0; i < 12; ++i) { sh.SetV4(kPtsNames[i], pts[i]); sh.SetV3(kPtColNames[i], pCols[i]); }
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, textures.white); sh.SetI1("u_shadowMap", 1);
            sh.SetI1("u_tex", 0);
        };

        setupLitProg(shaders.object);
        auto drawBox = [&](const Vec3& pos, const Quat& rot, const Vec3& scl, GLuint tex, const Vec4& tint, const Vec3& em = {0,0,0}) {
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex ? tex : textures.white);
            shaders.object.SetF1("u_hasTex", tex ? 1.0f : 0.0f);
            shaders.object.SetV4("u_tint", tint);
            shaders.object.SetV3("u_emissive", em);
            shaders.object.SetM4("u_model", Mat4::TRS(pos, rot, scl));
            objMeshes.unitCube.Draw();
        };

        Quat idQ = Quat::Identity();
        // Living Room & Kitchen House Structure (wide open archway x=[-2.0, +2.0] for unobstructed camera view!)
        drawBox({0.0f, -0.06f, 0.0f}, idQ, {9.2f, 0.12f, 9.6f}, textures.plank, {0.72f, 0.54f, 0.36f, 1.0f});
        drawBox({0.0f, 3.65f, 0.0f}, idQ, {9.2f, 0.14f, 9.6f}, textures.plank, {0.52f, 0.38f, 0.25f, 1.0f});
        drawBox({-4.5f, 1.8f, 0.0f}, idQ, {0.2f, 3.6f, 9.6f}, textures.plank, {0.82f, 0.76f, 0.66f, 1.0f}); // Left wall
        drawBox({ 4.5f, 1.8f, 0.0f}, idQ, {0.2f, 3.6f, 9.6f}, textures.plank, {0.82f, 0.76f, 0.66f, 1.0f}); // Right wall
        drawBox({0.0f, 1.8f, 4.7f}, idQ, {9.2f, 3.6f, 0.2f}, textures.rock,  {0.78f, 0.74f, 0.70f, 1.0f});  // Kitchen back wall
        drawBox({-1.8f, 2.0f, 4.58f}, idQ, {1.5f, 1.1f, 0.06f}, 0, isOutro ? Vec4{1.0f, 0.92f, 0.66f, 1.0f} : Vec4{0.10f, 0.15f, 0.30f, 1.0f},
                isOutro ? Vec3{0.85f, 0.72f, 0.35f} : Vec3{0.08f, 0.12f, 0.26f});
        drawBox({-3.25f, 1.8f, 0.25f}, idQ, {2.5f, 3.6f, 0.18f}, textures.plank, {0.76f, 0.68f, 0.58f, 1.0f});
        drawBox({ 3.25f, 1.8f, 0.25f}, idQ, {2.5f, 3.6f, 0.18f}, textures.plank, {0.76f, 0.68f, 0.58f, 1.0f});
        drawBox({0.0f, 3.15f, 0.25f}, idQ, {4.0f, 0.9f, 0.18f}, textures.plank, {0.76f, 0.68f, 0.58f, 1.0f});

        // Living Room Furniture: Rug, Angled Cozy Armchair (facing camera-right toward room center!), Table & Lamp
        drawBox({-0.45f, 0.015f, -2.05f}, idQ, {3.0f, 0.03f, 2.5f}, 0, {0.58f, 0.16f, 0.14f, 1.0f});
        Vec3 chairC{-1.35f, 0.0f, -2.15f};
        Quat chairQ = Quat::AxisAngle({0, 1, 0}, 1.05f);
        auto drawChairBox = [&](const Vec3& loc, const Vec3& scl, const Vec4& col) {
            drawBox(chairC + chairQ.Rotate(loc), chairQ, scl, textures.plank, col);
        };
        drawChairBox({0.0f, 0.26f, 0.0f},   {0.92f, 0.50f, 0.85f}, {0.54f, 0.25f, 0.16f, 1.0f});
        drawChairBox({0.0f, 0.75f, -0.37f}, {0.92f, 0.85f, 0.18f}, {0.48f, 0.22f, 0.14f, 1.0f});
        drawChairBox({-0.41f, 0.48f, 0.0f}, {0.14f, 0.44f, 0.82f}, {0.42f, 0.18f, 0.12f, 1.0f});
        drawChairBox({ 0.41f, 0.48f, 0.0f}, {0.14f, 0.44f, 0.82f}, {0.42f, 0.18f, 0.12f, 1.0f});

        drawBox({0.15f, 0.36f, -2.35f}, idQ, {0.76f, 0.72f, 0.76f}, textures.plank, {0.58f, 0.38f, 0.20f, 1.0f});  // Table
        drawBox({0.15f, 0.82f, -2.35f}, idQ, {0.10f, 0.24f, 0.10f}, 0, {0.35f, 0.25f, 0.18f, 1.0f});              // Lamp stand
        drawBox({0.15f, 1.06f, -2.35f}, idQ, {0.36f, 0.28f, 0.36f}, 0, {1.0f, 0.86f, 0.56f, 1.0f}, {0.9f, 0.65f, 0.25f}); // Lamp shade

        // Kitchen Counters, Stove, Shelf & Crash Pots!
        drawBox({2.55f, 0.48f, 2.75f}, idQ, {1.05f, 0.96f, 3.2f}, textures.plank, {0.64f, 0.48f, 0.34f, 1.0f});  // Counter
        drawBox({2.55f, 0.98f, 2.75f}, idQ, {1.12f, 0.08f, 3.28f}, textures.rock, {0.82f, 0.82f, 0.84f, 1.0f});   // Countertop
        drawBox({2.52f, 0.50f, 1.95f}, idQ, {0.98f, 0.92f, 0.95f}, 0, {0.22f, 0.24f, 0.28f, 1.0f});              // Stove
        // Two kitchen pots that clatter to the floor at t = 5.0s and swirl into portal during suction!
        Vec3 pot1Pos{2.35f, 1.14f, 2.0f}, pot2Pos{2.45f, 1.14f, 2.65f};
        Quat pot1Q = idQ, pot2Q = idQ;
        if (filmMode == 1 && filmT >= 5.0f) {
            if (filmT < 13.0f) {
                float dropU = Clamp01((filmT - 5.0f) / 0.55f);
                float bounce = std::abs(std::sin(dropU * kPi * 2.0f)) * (1.0f - dropU) * 0.25f;
                pot1Pos = {Lerp(2.35f, 1.45f, dropU), Lerp(1.14f, 0.16f, dropU) + bounce, Lerp(2.0f, 2.15f, dropU)};
                pot2Pos = {Lerp(2.45f, 1.75f, dropU), Lerp(1.14f, 0.14f, dropU) + bounce * 0.8f, Lerp(2.65f, 3.1f, dropU)};
                pot1Q = Quat::EulerDeg(dropU * 82.0f, dropU * 35.0f, dropU * 40.0f);
                pot2Q = Quat::EulerDeg(-dropU * 70.0f, dropU * 55.0f, dropU * 25.0f);
            } else {
                float su = Clamp01((filmT - 13.0f) / 4.2f);
                pot1Pos = Lerp({1.45f, 0.16f, 2.15f}, {0.0f, 1.65f, 3.05f}, su * su);
                pot2Pos = Lerp({1.75f, 0.14f, 3.1f}, {0.0f, 1.65f, 3.05f}, su * su);
                pot1Pos.y += std::sin(simNow * 7.0f) * 0.28f * su;
                pot1Q = Quat::EulerDeg(simNow * 220.0f, simNow * 140.0f, 0);
                pot2Q = Quat::EulerDeg(-simNow * 190.0f, simNow * 180.0f, 0);
            }
        }
        drawBox(pot1Pos, pot1Q, {0.34f, 0.28f, 0.34f}, 0, {0.72f, 0.76f, 0.82f, 1.0f});
        drawBox(pot2Pos, pot2Q, {0.42f, 0.16f, 0.42f}, 0, {0.42f, 0.44f, 0.48f, 1.0f});

        // Kakek Tua (Skinned character + iconic silver-white Grandpa hair, mustache, beard!)
        setupLitProg(shaders.skinnedObj);
        DrawSkinnedCharacterAndArmor(0, boy.skinMats, false, [&](const SkinnedGPUMesh& m, const Mat4& M, const Mat4* bones, GLuint tex, const Vec4& /*tint*/, bool ds, float alphaCut) {
            if (ds) glDisable(GL_CULL_FACE); else glEnable(GL_CULL_FACE);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, tex ? tex : textures.white);
            shaders.skinnedObj.SetF1("u_hasTex", tex ? 1.0f : 0.0f);
            shaders.skinnedObj.SetF1("u_alphaCut", alphaCut);
            shaders.skinnedObj.SetV4("u_tint", {0.95f, 0.92f, 0.90f, 1.0f});
            shaders.skinnedObj.SetV3("u_emissive", {0, 0, 0});
            shaders.skinnedObj.SetM4("u_model", M);
            shaders.skinnedObj.SetM4Array("u_bones[0]", bones, 16);
            m.Draw();
            if (ds) glEnable(GL_CULL_FACE);
        });
        setupLitProg(shaders.object);
        {
            Mat4 hm = boy.boneWorld[B_HEAD];
            auto drawHeadProp = [&](const Vec3& loc, const Vec3& scl, const Vec4& col) {
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.white);
                shaders.object.SetF1("u_hasTex", 0.0f);
                shaders.object.SetV4("u_tint", col);
                shaders.object.SetV3("u_emissive", {0, 0, 0});
                shaders.object.SetM4("u_model", hm * Mat4::TRS(loc, Quat::Identity(), scl));
                objMeshes.unitCube.Draw();
            };
            Vec4 whiteHair{0.92f, 0.92f, 0.94f, 1.0f};
            drawHeadProp({0.0f,  0.22f, -0.02f}, {0.26f, 0.09f, 0.26f}, whiteHair); // Silver hair top
            drawHeadProp({-0.13f, 0.14f, -0.02f}, {0.06f, 0.14f, 0.22f}, whiteHair); // Sideburn L
            drawHeadProp({ 0.13f, 0.14f, -0.02f}, {0.06f, 0.14f, 0.22f}, whiteHair); // Sideburn R
            drawHeadProp({0.0f,  0.08f,  0.135f}, {0.15f, 0.045f, 0.045f}, whiteHair); // Mustache
            drawHeadProp({0.0f,  0.01f,  0.120f}, {0.13f, 0.13f, 0.07f}, whiteHair); // Grandpa Beard
        }

        // Swirling Glowing Dimensional Kitchen Portal!
        float pScale = 0.0f;
        if (filmMode == 1 && filmT >= 8.2f) pScale = Clamp01((filmT - 8.2f) / 1.5f);
        else if (filmMode == 2 && filmT < 4.2f) pScale = (filmT < 2.2f) ? 1.0f : (1.0f - Clamp01((filmT - 2.2f) / 2.0f));
        if (pScale > 0.01f) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glUseProgram(shaders.unlit.prog);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.white); shaders.unlit.SetI1("u_tex", 0);
            Vec3 pCtr{0.0f, 1.65f, 3.05f};
            float rad = 1.15f * pScale;
            for (int k = 0; k < 14; ++k) {
                float a = (float(k) / 14.0f) * kTau + simNow * 3.4f;
                Vec3 off{std::cos(a) * rad * 0.92f, std::sin(a) * rad * 1.25f, std::sin(a * 2.0f + simNow * 4.0f) * 0.12f};
                shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(pCtr + off, Quat::AxisAngle({0, 0, 1}, a), {0.24f * pScale, 0.48f * pScale, 0.24f}));
                shaders.unlit.SetV4("u_tint", (k % 2 == 0) ? Vec4{0.25f, 0.85f, 1.0f, 0.92f} : Vec4{0.68f, 0.24f, 1.0f, 0.92f});
                objMeshes.unitCube.Draw();
            }
            for (int k = 0; k < 8; ++k) {
                float a = -(float(k) / 8.0f) * kTau - simNow * 5.2f;
                Vec3 off{std::cos(a) * rad * 0.45f, std::sin(a) * rad * 0.65f, -0.06f};
                shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(pCtr + off, Quat::AxisAngle({0, 0, 1}, a), {0.18f * pScale, 0.32f * pScale, 0.18f}));
                shaders.unlit.SetV4("u_tint", {0.95f, 0.98f, 1.0f, 0.95f});
                objMeshes.unitCube.Draw();
            }
            shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(pCtr, Quat::AxisAngle({0, 0, 1}, simNow * 6.0f), {rad * 0.85f, rad * 1.15f, 0.15f}));
            shaders.unlit.SetV4("u_tint", {0.42f, 0.88f, 1.0f, 0.78f});
            objMeshes.unitCube.Draw();
            glDisable(GL_BLEND);
        }
    }

    RimbaUI::StoryHUDInfo BuildStoryHUDInfo() {
        RimbaUI::StoryHUDInfo h;
        h.storyActive = StoryModeNow();
        h.dangerNight = h.storyActive && story.IsDangerNight(weather.dayLight, day);
        h.day = day;
        h.storyFlags = story.storyFlags;
        if (const MonsterInst* q = const_cast<StorySystem&>(story).FindQueen()) {
            h.bossActive = true;
            h.bossHp = q->hp;
            h.bossMaxHp = q->maxHp;
            h.bossPhase = q->bossPhase;
        }
        h.cinematicActive = story.IsBlockingControls();
        h.canSkipCine = (story.cine != CinematicKind::None && story.cine != CinematicKind::RescueEnding && story.cineT > 1.2f);
        h.cineTitle = story.cineTitle;
        h.cineSub = story.cineSubtitle;
        h.waveBannerT = story.waveBannerT;
        h.waveTitle = story.waveBannerTitle;
        h.waveSub = story.waveBannerSub;
        h.endingFade = story.endingFade;
        if (h.storyActive) {
            StoryQuestInfo qi = story.GetQuestState(day, weather.dayLight, ps, world, inv);
            h.questChapter = qi.chapter;
            h.questObjective = qi.objective;
            h.questDetail = qi.detail;
            h.nestXZ = {story.nestPos.x, story.nestPos.z};
            h.prisonXZ = {story.prisonPos.x, story.prisonPos.z};
            h.landmarksReady = story.landmarksReady;
        }
        return h;
    }

public:
    bool FirstPersonNow() const {
        if (spyglassActive) return true;
        int zIdx = int(Clamp(std::round(settings.zoom), 0, 3));
        if (ps.sl > 0.0f || ps.hp <= 0.0f) return false;
        if (fishing.state == FishingSystem::State::Leap || fishing.state == FishingSystem::State::Show) return false;
        float baseD = zIdx == 0 ? 10.0f : zIdx == 1 ? 7.0f : 4.5f;
        return (zIdx >= 3) || (baseD * zs * (ps.boatIdx >= 0 ? 1.7f : (ps.mountIdx >= 0 ? 1.25f : 1.0f)) < 0.95f);
    }

    void SaveCurrentWorld() {
        SaveSys::SaveSettings(settings);
        if (!started || worldId.empty()) return;
        auto idx = SaveSys::LoadIndex();
        for (auto& w : idx) if (w.id == worldId) { w.day = day; w.name = worldName; w.playerName = playerName; w.diff = difficulty; w.gender = ps.gender; w.mode = gameMode; w.timestamp = std::time(nullptr); }
        SaveSys::SaveIndex(idx);
        cachedHasWorlds = !idx.empty();
        ui.worldListDirty = true;

        WorldSave d;
        d.seed = seed; d.px = ps.x; d.pz = ps.z; d.hp = ps.hp; d.hu = ps.hu; d.th = ps.th;
        d.st = ps.st; d.tp = ps.tp; d.wet = ps.wet; d.T = gameT; d.day = day;
        d.hd = inv.held; d.diff = difficulty; d.dc = settings.dc ? 1 : 0; d.wc = settings.wc ? 1 : 0;
        d.gender = ps.gender; d.mode = gameMode;
        d.storyFlags = story.storyFlags;
        d.nestX = story.nestPos.x; d.nestZ = story.nestPos.z;
        d.prisonX = story.prisonPos.x; d.prisonZ = story.prisonPos.z;
        d.playerName = playerName; d.spX = spawn.x; d.spZ = spawn.y;
        d.hasBed = hasBedSpawn; d.bdX = bedSpawn.x; d.bdZ = bedSpawn.y;
        inv.ReturnCraftGrid();
        for (int i = 0; i < Inventory::Size; ++i) d.inv[i] = inv.slots[i];
        for (int i = 0; i < 4; ++i) d.armor[i] = inv.armor[i];
        for (const auto& r : world.removed) d.removed.push_back(r);
        for (const auto& pl : world.placed) d.placed.push_back({pl.id, pl.x, pl.z, pl.ry, pl.fuel, pl.hasCargo ? 1 : 0});
        for (size_t i = 0; i < world.drops.size() && i < 60; ++i) d.drops.push_back({world.drops[i].id, world.drops[i].n, world.drops[i].pos.x, world.drops[i].pos.z});
        SaveSys::SaveWorld(worldId, d);
        if (StoryModeNow() && snapshotSavedDay != day) {
            snapshotSavedDay = day;
            SaveSys::SaveDaySnapshot(worldId, d);
        }
    }

private:
    void SetSit(bool v, bool quiet = false) {
        if (ps.sit == v) return;
        if (v && (ui.IsBusy() || sleeping || ps.boatIdx >= 0 || ps.sw || ps.air || std::hypot(ui.joyX, ui.joyY) > 0.2f)) return;
        ps.sit = v; boy.TriggerSit(v);
        (void)quiet;
    }

    void Jump() {
        if (ps.sit) { SetSit(false); return; }
        if (ps.sneak) { ps.sneak = false; }
        if (ui.IsBusy() || sleeping) return;
        if (ps.boatIdx >= 0) { std::string t; boats.Dismount(world, ps, audio, t); ui.ShowFeed(t); return; }
        if (ps.sw && ps.diving) {
            ps.vy = std::max(ps.vy, 2.8f);
            return;
        }
        if (!ps.air) {
            if (!ps.creative && ps.st < 3.0f && !ps.sw) { ui.ShowFeed("Tenaga habis"); return; }
            if (!ps.creative) ps.st = std::max(0.0f, ps.st - 3.0f);
            const PlacedObj* nearBt = ps.sw ? world.NearBoat({ps.x, ps.y, ps.z}) : nullptr;
            if (nearBt) {
                float sy = std::sin(nearBt->ry), cy = std::cos(nearBt->ry);
                float dx = ps.x - nearBt->x, dz = ps.z - nearBt->z;
                float locX = dx * cy - dz * sy, locZ = dx * sy + dz * cy;
                Vec3 tgt{};
                bool useCargo = false;
                if (nearBt->hasCargo) {
                    float cx0, cy0, cz0, cry, cpitch, croll;
                    World::CargoAnchor(*nearBt, cx0, cy0, cz0, cry, cpitch, croll);
                    float csy = std::sin(cry), ccy = std::cos(cry);
                    float cdx = ps.x - cx0, cdz = ps.z - cz0;
                    float cLocX = cdx * ccy - cdz * csy, cLocZ = cdx * csy + cdz * ccy;
                    if (cLocZ <= -0.15f && cLocZ >= -5.6f) {
                        useCargo = true;
                        tgt = World::CargoWorldPoint(*nearBt, Clamp(cLocX, -0.82f, 0.82f), 0.60f, Clamp(cLocZ, -4.15f, -0.95f));
                    }
                }
                if (!useCargo) {
                    float bx = 0.0f, bz = -0.65f;
                    if (nearBt->id == "kapal_camp") {
                        bx = Clamp(locX, -0.25f, 0.45f);
                        bz = Clamp(locZ, -3.05f, 1.05f);
                    } else {
                        if (locZ >= 1.85f) {
                            bx = Clamp(locX, -0.45f, 0.45f);
                            bz = Clamp(locZ, 1.95f, 2.85f);
                        } else if (locZ >= -0.25f) {
                            bx = (locX >= 0.0f) ? 0.65f : -0.65f;
                            bz = 1.95f;
                        } else {
                            bx = Clamp(locX, -0.78f, 0.78f);
                            bz = -2.82f;
                        }
                    }
                    tgt.x = nearBt->x + bx * cy + bz * sy;
                    tgt.z = nearBt->z - bx * sy + bz * cy;
                    tgt.y = nearBt->y + 0.60f;
                }
                float deckY = std::max(tgt.y, world.H(tgt.x, tgt.z) + 0.05f);
                ps.sw = false; ps.diving = false; ps.air = true;
                ps.vy = 5.6f;
                ps.y = std::max(ps.y, deckY);
                if (world.CanOccupy(tgt.x, tgt.z, ps.y)) { ps.x = tgt.x; ps.z = tgt.z; }
                boy.TriggerJump();
                audio.Play("splash");
                return;
            }
            ps.air = true; ps.vy = ps.sw ? 7.4f : (ps.mountIdx >= 0 ? 9.6f : 8.0f);
            boy.TriggerJump();
            if (ps.sw) audio.Play("splash");
        }
    }

    enum class InteractKind { None, Boat, Workbench, Tent, Horse, AttachCargo, TieLeash, HitchRope, UntieRope, BoardAnimal, UnloadAnimals, MountBoardAnimal };
    struct InteractCandidate {
        InteractKind kind = InteractKind::None;
        int idx = -1;
        int boatIdx = -1;
        const char* label = "";
    };

    float DistToBoatOrCargo(const PlacedObj& p) const {
        float sy = std::sin(p.ry), cy = std::cos(p.ry);
        float d2 = (p.x - ps.x)*(p.x - ps.x) + (p.z - ps.z)*(p.z - ps.z);
        if (p.hasCargo) {
            Vec3 cc = World::CargoCenterWorld(p);
            d2 = std::min(d2, (cc.x - ps.x)*(cc.x - ps.x) + (cc.z - ps.z)*(cc.z - ps.z));
        } else {
            float sx = p.x - sy * 2.4f, sz = p.z - cy * 2.4f;
            d2 = std::min(d2, (sx - ps.x)*(sx - ps.x) + (sz - ps.z)*(sz - ps.z));
        }
        return d2;
    }

    InteractCandidate FindNearestInteract() const {
        if (!started || ui.IsBusy() || sleeping || ps.hp <= 0 || ps.boatIdx >= 0) return {};

        if (ps.mountIdx >= 0) {
            for (int i = 0; i < int(world.placed.size()); ++i) {
                const auto& p = world.placed[i];
                if (!World::IsBoat(p.id)) continue;
                int cap = p.hasCargo ? 4 : 1;
                if (entities.CountOnBoat(i) < cap && DistToBoatOrCargo(p) < 36.0f) {
                    return {InteractKind::MountBoardAnimal, ps.mountIdx, i, p.hasCargo ? "NAIKKAN KARGO" : "NAIKKAN KAPAL"};
                }
            }
            return {};
        }

        std::string held = inv.HeldId();
        if (held == "kargo_kapal") {
            for (int i = 0; i < int(world.placed.size()); ++i) {
                const auto& p = world.placed[i];
                if (World::IsBoat(p.id) && !p.hasCargo && DistToBoatOrCargo(p) < 64.0f) {
                    return {InteractKind::AttachCargo, i, i, "PASANG KARGO"};
                }
            }
        }

        // Allow tying multiple animals cleanly whenever holding "tali" (even if others are already leashed!)
        if (held == "tali" && (ps.creative || inv.Count("tali") > 0)) {
            WorldEntity* nearUntied = nullptr;
            float bestD2 = 16.0f;
            for (const auto& e : entities.list) {
                if (e.dead || e.type == EntityType::Zombie || e.mounted || e.boatIdx >= 0 || e.leashed || e.hitched) continue;
                float d2 = (e.x - ps.x)*(e.x - ps.x) + (e.z - ps.z)*(e.z - ps.z);
                if (d2 < bestD2) { bestD2 = d2; nearUntied = const_cast<WorldEntity*>(&e); }
            }
            if (nearUntied) {
                return {InteractKind::TieLeash, nearUntied->id, -1, "IKAT TALI"};
            }
        }

        if (WorldEntity* leashed = const_cast<EntityManager&>(entities).FindLeashedClosestTo({ps.x, ps.y, ps.z})) {
            for (int i = 0; i < int(world.placed.size()); ++i) {
                const auto& p = world.placed[i];
                if (!World::IsBoat(p.id)) continue;
                int cap = p.hasCargo ? 4 : 1;
                if (entities.CountOnBoat(i) < cap && DistToBoatOrCargo(p) < 36.0f) {
                    return {InteractKind::BoardAnimal, leashed->id, i, p.hasCargo ? "MUAT KE KARGO" : "MUAT KE KAPAL"};
                }
            }
            if (world.FindNearestHitchAnchor(ps.x, ps.z, 3.6f).found) {
                return {InteractKind::HitchRope, leashed->id, -1, "TAMBAT TALI"};
            }
            return {InteractKind::UntieRope, leashed->id, -1, "LEPAS TALI"};
        }

        for (const auto& e : entities.list) {
            if (e.dead || !e.hitched || e.boatIdx >= 0) continue;
            if ((e.x - ps.x)*(e.x - ps.x) + (e.z - ps.z)*(e.z - ps.z) < 10.24f ||
                (e.hitchPos.x - ps.x)*(e.hitchPos.x - ps.x) + (e.hitchPos.z - ps.z)*(e.hitchPos.z - ps.z) < 9.0f) {
                return {InteractKind::UntieRope, e.id, -1, "LEPAS TALI"};
            }
        }

        InteractCandidate best;
        float bestD2 = 1e9f;
        bool onAnyDeck = !ps.sw && (world.BoatDeck(ps.x, ps.z) > -1e8f);
        for (int i = 0; i < int(world.placed.size()); ++i) {
            const auto& p = world.placed[i];
            float d2 = (p.x - ps.x)*(p.x - ps.x) + (p.z - ps.z)*(p.z - ps.z);
            if (World::IsBoat(p.id)) {
                int onboard = entities.CountOnBoat(i);
                float dCargo = DistToBoatOrCargo(p);
                if (onboard > 0 && dCargo < 32.0f) {
                    bool nearSternOrCargo = p.hasCargo;
                    if (!nearSternOrCargo) {
                        float sy = std::sin(p.ry), cy = std::cos(p.ry);
                        float locZ = (ps.x - p.x) * sy + (ps.z - p.z) * cy;
                        nearSternOrCargo = (locZ < (p.id == "kapal_camp" ? -3.45f : -2.45f));
                    } else {
                        Vec3 cc = World::CargoCenterWorld(p);
                        float dc2 = (cc.x - ps.x)*(cc.x - ps.x) + (cc.z - ps.z)*(cc.z - ps.z);
                        nearSternOrCargo = (dc2 < 20.25f) || ps.sw;
                    }
                    if (nearSternOrCargo || held == "tali") {
                        return {InteractKind::UnloadAnimals, i, i, "TURUNKAN HEWAN"};
                    }
                }
                if (p.id == "kapal_camp" && onAnyDeck) {
                    Vec3 wb = World::CampBenchWorld(p);
                    float dw2 = (wb.x - ps.x)*(wb.x - ps.x) + (wb.z - ps.z)*(wb.z - ps.z);
                    if (dw2 < 4.41f && dw2 < bestD2) { bestD2 = dw2; best = {InteractKind::Workbench, i, -1, "MEJA 3x3"}; }
                    Vec3 tp = World::CampTentWorld(p);
                    float dt2 = (tp.x - ps.x)*(tp.x - ps.x) + (tp.z - ps.z)*(tp.z - ps.z);
                    if (dt2 < 6.76f && dt2 < bestD2) { bestD2 = dt2; best = {InteractKind::Tent, i, -1, "TIDUR"}; }
                    Vec3 hp = World::CampHelmWorld(p);
                    float dh2 = (hp.x - ps.x)*(hp.x - ps.x) + (hp.z - ps.z)*(hp.z - ps.z);
                    if (dh2 < 12.25f && dh2 < bestD2) { bestD2 = dh2; best = {InteractKind::Boat, i, i, "NAIK KAPAL"}; }
                } else {
                    float db2 = std::min(d2, dCargo);
                    if (db2 < 30.25f && db2 < bestD2) {
                        bestD2 = db2; best = {InteractKind::Boat, i, i, "NAIK KAPAL"};
                    }
                }
            } else if (p.id == "meja_kerja" && d2 < 12.25f && d2 < bestD2) {
                bestD2 = d2; best = {InteractKind::Workbench, i, -1, "MEJA 3x3"};
            } else if (p.id == "tenda" && d2 < 21.0f && d2 < bestD2) {
                bestD2 = d2; best = {InteractKind::Tent, i, -1, "TIDUR"};
            }
        }
        for (const auto& e : entities.list) {
            if (e.dead || e.type != EntityType::Horse || e.mounted || e.boatIdx >= 0) continue;
            float d2 = (e.x - ps.x)*(e.x - ps.x) + (e.z - ps.z)*(e.z - ps.z);
            if (d2 < 14.44f && d2 < bestD2) {
                bestD2 = d2; best = {InteractKind::Horse, e.id, -1, "NAIK KUDA"};
            }
        }
        return best;
    }

    bool TryAttachCargoToBoat(int bi) {
        if (bi < 0 || bi >= int(world.placed.size())) return false;
        PlacedObj& b = world.placed[bi];
        if (!World::IsBoat(b.id) || b.hasCargo) return false;
        b.hasCargo = true;
        World::InitCargoHinge(b);
        for (auto& e : entities.list) {
            if (!e.dead && e.boatIdx == bi && !e.onCargo) {
                e.onCargo = true;
                e.boatLocal = {-0.58f, -1.90f};
            }
        }
        if (!ps.creative) inv.Remove("kargo_kapal", 1);
        boy.TriggerAction(false, true);
        audio.Play("craft");
        ui.ShowFeed("Kargo Kapal terpasang dengan engsel di belakang kapal! (Muat maks 4 hewan)");
        return true;
    }

    void DoInteract() {
        InteractCandidate c = FindNearestInteract();
        if (c.kind == InteractKind::None) return;
        if (c.kind == InteractKind::AttachCargo) {
            TryAttachCargoToBoat(c.idx);
        } else if (c.kind == InteractKind::TieLeash) {
            if (WorldEntity* e = entities.FindById(c.idx)) {
                e->leashed = true; e->hitched = false; e->fleeing = false; e->ropeInit = false;
                if (!ps.creative) inv.Remove("tali", 1);
                audio.Play("place");
                boy.TriggerAction(false, true);
                int nL = entities.CountLeashed();
                std::string msg = EntityManager::TypeName(e->type) + " diikat!";
                if (nL > 1) msg += " (" + std::to_string(nL) + " hewan ditarik)";
                if (!ps.creative) msg += " · Sisa tali: " + std::to_string(inv.Count("tali"));
                ui.ShowFeed(msg);
            }
        } else if (c.kind == InteractKind::HitchRope) {
            if (WorldEntity* e = entities.FindById(c.idx)) {
                World::HitchAnchor anch = world.FindNearestHitchAnchor(ps.x, ps.z, 3.6f);
                if (anch.found) {
                    e->leashed = false; e->hitched = true; e->hitchPos = anch.pos; e->hitchObjKey = anch.objKey; e->ropeInit = false;
                    audio.Play("place");
                    boy.TriggerAction(false, true);
                    int rem = entities.CountLeashed();
                    ui.ShowFeed(EntityManager::TypeName(e->type) + " ditambatkan ke " + anch.label +
                                (rem > 0 ? ("! (" + std::to_string(rem) + " masih ditarik)") : "!"));
                }
            }
        } else if (c.kind == InteractKind::UntieRope) {
            if (WorldEntity* e = entities.FindById(c.idx)) {
                e->leashed = false; e->hitched = false; e->hitchObjKey.clear(); e->ropeInit = false;
                if (!ps.creative) {
                    if (inv.FreeRoom("tali") > 0) inv.Add("tali", 1);
                    else world.SpawnDrop("tali", 1, {ps.x, ps.y + 0.6f, ps.z}, {0, 2.2f, 0}, 0.1f);
                }
                audio.Play("pick");
                ui.ShowFeed("Tali " + EntityManager::TypeName(e->type) + " dilepas (+1 Tali)");
            }
        } else if (c.kind == InteractKind::BoardAnimal || c.kind == InteractKind::MountBoardAnimal) {
            if (c.boatIdx >= 0 && c.boatIdx < int(world.placed.size())) {
                if (WorldEntity* e = entities.FindById(c.idx)) {
                    if (c.kind == InteractKind::MountBoardAnimal && ps.mountIdx == e->id) {
                        e->mounted = false;
                        ps.mountIdx = -1;
                        ps.sit = false;
                    }
                    std::string t;
                    if (entities.BoardOnBoat(*e, c.boatIdx, world.placed[c.boatIdx], audio, t)) {
                        if (c.kind == InteractKind::BoardAnimal && !ps.creative) {
                            if (inv.FreeRoom("tali") > 0) inv.Add("tali", 1);
                            else world.SpawnDrop("tali", 1, {ps.x, ps.y + 0.6f, ps.z}, {0, 2.2f, 0}, 0.1f);
                        }
                    }
                    if (!t.empty()) ui.ShowFeed(t);
                }
            }
        } else if (c.kind == InteractKind::UnloadAnimals) {
            if (c.boatIdx >= 0 && c.boatIdx < int(world.placed.size())) {
                int cnt = entities.UnloadFromBoat(c.boatIdx, world.placed[c.boatIdx], world, audio);
                ui.ShowFeed(cnt > 0 ? (std::to_string(cnt) + " hewan diturunkan ke darat") : "Tidak ada hewan di kapal");
            }
        } else if (c.kind == InteractKind::Boat && c.idx >= 0 && c.idx < int(world.placed.size())) {
            std::string t; boats.Board(world.placed[c.idx], c.idx, ps, audio, t); ui.ShowFeed(t);
        } else if (c.kind == InteractKind::Workbench) {
            ui.craft3x3 = true; ui.uiCraftView = true; ui.selSlot = -1; ui.scrollY = 0;
            ui.screen = RimbaUI::Screen::Bag;
            audio.Play("ui");
        } else if (c.kind == InteractKind::Tent && c.idx >= 0 && c.idx < int(world.placed.size())) {
            const auto& p = world.placed[c.idx];
            Vec3 spPos = (p.id == "kapal_camp") ? World::CampTentWorld(p) : Vec3{p.x, p.y, p.z};
            float hr = std::fmod(std::max(0.0f, gameT) * 24.0f + 6.0f, 24.0f);
            bool canSleep = StoryModeNow() ? (hr >= 22.0f || hr < 5.0f) : (weather.dayLight < 0.55f || !weather.dc);
            if (canSleep) {
                sleeping = true; sleepTentIdx = c.idx; sleepT = 0; sleepFrom = {ps.x, ps.y, ps.z}; ps.sl = 1.0f; ps.sit = false;
                hasBedSpawn = true; bedSpawn = {spPos.x, spPos.z};
                SaveCurrentWorld();
            } else {
                ui.ShowFeed(StoryModeNow() ? "Belum jam 10 malam! Di Story Mode tidur hanya mulai 22:00."
                                           : "Belum mengantuk. Tidur hanya malam hari.");
            }
        } else if (c.kind == InteractKind::Horse) {
            if (WorldEntity* ent = entities.FindById(c.idx)) {
                ent->leashed = false; ent->hitched = false;
                ps.mountIdx = ent->id;
                ent->mounted = true;
                ps.sneak = false; ps.run = false; ps.sit = false;
                ps.x = ent->x; ps.z = ent->z; ps.y = ent->y; ps.ry = ent->ry;
                audio.Play("place");
                ui.ShowFeed("Naik Kuda! Tekan Lari untuk berpacu");
            }
        }
    }

    void Hurt(int d) {
        if (ps.creative || skills.burstIFrameT > 0.0f) return;
        d = skills.AbsorbShieldDamage(d, ps, audio);
        if (d <= 0) { ui.ShowFeed("Serangan ditahan Perisai Geo!"); return; }
        int def = inv.TotalDefense();
        int dmg = d;
        if (def > 0 && d > 0) {
            float red = std::min(0.72f, def * 0.04f);
            dmg = std::max(1, int(std::round(float(d) * (1.0f - red))));
        }
        ps.hp -= dmg; boy.TriggerHit(); audio.Play("hurt"); Vibrate(60); ui.FlashDamage();
    }

    void Eat(const std::string& id) {
        if (inv.Count(id) <= 0) return;
        const ItemDef* it = GameData::Get().FindItem(id);
        if (!it) return;
        ps.hu = std::min(100.0f, ps.hu + it->hunger);
        ps.th = std::min(100.0f, ps.th + it->thirst);
        if (it->hunger > 0) ps.st = std::min(100.0f, ps.st + float(it->hunger) * 0.6f);
        if (id == "gelasA") {
            if (!ps.creative) { inv.Remove("gelasA", 1); inv.Add("gelas", 1); }
            ui.ShowFeed("Minum air, gelas kosong kembali"); audio.Play("drink");
        } else {
            if (!ps.creative) inv.Remove(id, 1);
            ui.ShowFeed(it->name + " dimakan"); audio.Play("eat");
        }
        boy.TriggerAction(false, true);
    }

    void DoAction(bool first) {
        std::string id = inv.HeldId();
        const ItemDef* it = GameData::Get().FindItem(id);
        Vec2 fw{std::sin(ps.ry), std::cos(ps.ry)};

        if (it && it->kind == ItemKind::Rod) {
            if (first) {
                if (fishing.state == FishingSystem::State::Fight) {
                    std::string t;
                    fishing.TapFight(ps, water, boats, audio, t);
                    if (fishing.outVib > 0) { Vibrate(fishing.outVib); fishing.outVib = 0; }
                    if (!t.empty()) ui.ShowFeed(t);
                } else {
                    std::string t;
                    fishing.Press(id, ps, world, water, boats, audio, t);
                    if (!t.empty()) ui.ShowFeed(t);
                }
            }
            return;
        }
        if (fishing.Busy()) return;

        if (it && it->tool == "map") {
            if (first) { audio.Play("map_open"); ui.OpenMap(ps.x, ps.z); }
            return;
        }
        if (it && it->tool == "spyglass") {
            if (first && !spyglassActive) audio.Play("spyglass");
            spyglassActive = true;
            return;
        }
        if (it && it->tool == "bow") {
            if (first) {
                if (!ps.creative && inv.Count("anak_panah") < 1) {
                    ui.ShowFeed("Butuh Anak Panah untuk menembak!");
                    return;
                }
                audio.Play("bow_draw");
                bowDrawing = true;
                bowCharge = 0.08f;
            }
            return;
        }
        if (it && it->tool == "compass") {
            if (first) {
                ui.ShowFeed(ui.compassText.empty() ? "Kompas menunjuk ke titik awal" : ("Arah Pulang: " + ui.compassText));
            }
            return;
        }

        if (id == "kayu" || id == "busuk") {
            if (PlacedObj* f = world.NearFire(ps.x, ps.z, 2.8f, true)) {
                if (first) {
                    Vec3 fp = World::FireWorldPos(*f);
                    bool hard = (id == "kayu") && f->isOut && weather.RainX() * (world.IsPointSheltered(fp) ? 0.1f : 1.0f) > 0.5f;
                    int need = hard ? 2 : 1;
                    if (!f->isOut && f->fuel > 0.95f) ui.ShowFeed("Api sudah penuh");
                    else if (!ps.creative && inv.Count(id) < need) ui.ShowFeed(need > 1 ? "Hujan deras, butuh 2 kayu" : "Bahan kurang");
                    else {
                        if (!ps.creative) inv.Remove(id, need);
                        f->fuel = std::min(1.0f, f->fuel + (id == "busuk" ? 0.25f : 0.35f));
                        bool wasOut = f->isOut; f->isOut = false; f->dw = std::max(0.0f, f->dw - 0.15f); f->wt = 0.0f;
                        ui.ShowFeed(id == "busuk" ? (wasOut ? "Api dinyalakan dengan Daging Busuk!" : "Daging Busuk dibakar (+Bahan Bakar)") : (wasOut ? "Api menyala lagi" : "Kayu ditambahkan"));
                        audio.Play("place"); boy.TriggerAction(false, true);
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
            if (id == "dagingM" && world.NearFire(ps.x, ps.z, 2.8f)) {
                PlacedObj* fr = world.NearFire(ps.x, ps.z, 2.8f);
                if (fr && !fr->isOut) {
                    inv.Remove("dagingM", 1); inv.Add("daging", 1);
                    boy.TriggerAction(false, true); audio.Play("catch");
                    ui.ShowFeed("Daging Panggang siap!");
                    return;
                }
            }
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
        if (it && it->kind == ItemKind::Armor && first) {
            int as = Inventory::ArmorSlotFor(id);
            if (as >= 0 && inv.held >= 0 && inv.held < Inventory::Size) {
                std::swap(inv.armor[as], inv.slots[inv.held]);
                if (inv.slots[inv.held].empty()) inv.held = -1;
                inv.dirty = true;
                audio.Play("place");
                boy.TriggerAction(false, true);
                ui.ShowFeed("Dipakai: " + it->name + " (Def +" + std::to_string(it->power) + ")");
                return;
            }
        }
        if (id == "tali" && first) {
            InteractCandidate ic = FindNearestInteract();
            if (ic.kind == InteractKind::TieLeash || ic.kind == InteractKind::HitchRope ||
                ic.kind == InteractKind::UntieRope || ic.kind == InteractKind::BoardAnimal) {
                DoInteract();
                return;
            }
        }
        if (it && it->kind == ItemKind::Put && first) {
            if (id == "kargo_kapal") {
                for (int i = 0; i < int(world.placed.size()); ++i) {
                    const auto& p = world.placed[i];
                    if (World::IsBoat(p.id) && !p.hasCargo && DistToBoatOrCargo(p) < 72.25f) {
                        TryAttachCargoToBoat(i);
                        return;
                    }
                }
                ui.ShowFeed("Dekati Perahu atau Kapal Camp untuk memasang Kargo Kapal!");
                return;
            }
            if (world.ghostValid) {
                world.ClearGrassNear(world.ghostPos.x, world.ghostPos.z, id == "tenda" ? 2.8f : 1.0f);
                int pBi = -1; bool pOnC = false; Vec3 pLoc{}; float pDkY = world.ghostPos.y;
                if (id == "obor" || id == "lentera") {
                    int bi = world.FindBoatUnder(world.ghostPos.x, world.ghostPos.z, pOnC, pLoc, pDkY);
                    if (bi >= 0) { pBi = bi; pLoc.y = 0.57f; }
                }
                world.placed.push_back({id, world.ghostPos.x, pBi >= 0 ? pDkY : world.ghostPos.y, world.ghostPos.z, world.ghostRotY, 1.0f, 0, 0, false, false, pBi, pOnC, pLoc, {}, {}});
                if (id == "tenda") {
                    hasBedSpawn = true;
                    bedSpawn = {world.ghostPos.x, world.ghostPos.z};
                    SaveCurrentWorld();
                }
                if (!ps.creative) inv.Remove(id, 1);
                boy.TriggerAction(false, true); audio.Play("place");
                ui.ShowFeed(id == "tenda" ? "Tenda & titik spawn disimpan!" : (pBi >= 0 ? (it->name + " dipasang di kapal!") : (it->name + " diletakkan")));
            } else {
                std::string reason = world.PlacementFailReason(world.ghostPos.x, world.ghostPos.z, id, world.ghostRotY);
                ui.ShowFeed(reason.empty() ? "Tidak bisa diletakkan di sini" : reason);
            }
            return;
        }

        // Strict attack/swing cooldown so punches cannot be spammed
        if (actionCd > 0.0f) return;
        actionCd = (it && it->kind == ItemKind::Tool) ? 0.46f : 0.52f;
        ps.at = 0.44f;
        ps.pn++;
        boy.TriggerAction(it && it->kind == ItemKind::Tool, false);
        skills.OnNormalSwing(ps, id, ps.pn);

        // Attack nearby Wildlife / Zombie / Story Monsters
        float entRange = (id == "tombak" || (it && it->tool == "spear")) ? 4.6f : 3.3f;
        if (WorldEntity* ent = entities.FindTarget({ps.x, ps.y, ps.z}, fw, entRange)) {
            float dmg = (it && it->kind == ItemKind::Tool) ? float(it->power) : 2.0f;
            if (skills.infuseT > 0.0f) {
                dmg += std::max(3.0f, dmg * 0.42f);
                if (skills.infuseElem == SkillElem::Pyro) { ent->burnT = std::max(ent->burnT, 3.0f); ent->burning = true; }
                else if (skills.infuseElem == SkillElem::Cryo) ent->chillT = std::max(ent->chillT, 3.0f);
            }
            float dx = ent->x - ps.x, dz = ent->z - ps.z;
            float invL = 1.0f / std::max(0.1f, std::hypot(dx, dz));
            std::string etoast;
            bool killed = entities.DamageEntity(*ent, dmg, dx * invL, dz * invL, world, audio, etoast);
            skills.OnNormalEnemyHit({ent->x, ent->y, ent->z}, id, killed, world, audio);
            if (!etoast.empty()) ui.ShowFeed(etoast);
            return;
        }
        if (StoryModeNow()) {
            if (MonsterInst* mob = story.FindTarget({ps.x, ps.y, ps.z}, fw, entRange)) {
                float dmg = (it && it->kind == ItemKind::Tool) ? float(it->power) : 2.0f;
                if (skills.infuseT > 0.0f) {
                    dmg += std::max(3.0f, dmg * 0.42f);
                    if (skills.infuseElem == SkillElem::Pyro) mob->burnT = std::max(mob->burnT, 3.0f);
                    else if (skills.infuseElem == SkillElem::Cryo) mob->chillT = std::max(mob->chillT, 3.0f);
                }
                float dx = mob->x - ps.x, dz = mob->z - ps.z;
                float invL = 1.0f / std::max(0.1f, std::hypot(dx, dz));
                std::string mtoast;
                bool killed = story.DamageMonster(*mob, dmg, dx * invL, dz * invL, ps, world, audio, mtoast);
                skills.OnNormalEnemyHit({mob->x, mob->y, mob->z}, id, killed, world, audio);
                if (!mtoast.empty()) ui.ShowFeed(mtoast);
                return;
            }
        }
        bool isAxe = it && it->tool == "axe";
        if (first) {
            int pIdx = -1; float pd = 1e9f;
            for (int i = 0; i < int(world.placed.size()); ++i) {
                const auto& p = world.placed[i];
                if (World::IsBoat(p.id)) continue;
                float dx = p.x - ps.x, dz = p.z - ps.z, d = std::sqrt(dx * dx + dz * dz);
                float rngD = p.id == "tenda" ? 4.8f : 2.4f;
                if (d < rngD && (d < 0.9f || (dx * fw.x + dz * fw.y) / d > 0.4f) && d < pd) { pd = d; pIdx = i; }
            }
            if (pIdx >= 0 && (isAxe || (id.empty() && world.placed[pIdx].id != "tenda" && world.placed[pIdx].id != "meja_kerja"))) {
                std::string pid = world.placed[pIdx].id;
                if (inv.FreeRoom(pid) < 1) { ui.ShowFeed("Tas penuh"); return; }
                if (pid == "tenda" && hasBedSpawn && std::hypot(bedSpawn.x - world.placed[pIdx].x, bedSpawn.y - world.placed[pIdx].z) < 1.5f) {
                    hasBedSpawn = false;
                }
                world.placed.erase(world.placed.begin() + pIdx);
                if (ps.boatIdx > pIdx) ps.boatIdx--;
                if (fishing.grillFireIdx == pIdx) fishing.grillFireIdx = -1;
                else if (fishing.grillFireIdx > pIdx) fishing.grillFireIdx--;
                for (auto& obj : world.placed) {
                    if (obj.parentBoatIdx == pIdx) obj.parentBoatIdx = -1;
                    else if (obj.parentBoatIdx > pIdx) obj.parentBoatIdx--;
                }
                for (auto& ent : entities.list) {
                    if (ent.boatIdx > pIdx) ent.boatIdx--;
                }
                inv.Add(pid, 1); audio.Play("pick"); boy.TriggerAction(false, true);
                const ItemDef* pdDef = GameData::Get().FindItem(pid);
                ui.ShowFeed((pdDef ? pdDef->name : pid) + " diambil");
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
                world.DetachArrowsForObj(wo->key);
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
        // Drink water
        if (ps.sw || world.H(ps.x + fw.x * 1.7f, ps.z + fw.y * 1.7f) < -0.3f) {
            ps.th = std::min(100.0f, ps.th + 15.0f); ui.ShowFeed("+Air minum"); audio.Play("drink");
        }
    }

    void ReleaseHeldToolAction() {
        spyglassActive = false;
        if (bowDrawing) {
            bool validShot = !ui.IsBusy() && !sleeping && ps.hp > 0 && ps.boatIdx < 0 &&
                             inv.HeldId() == "busur" && bowCharge >= 0.14f &&
                             (ps.creative || inv.Count("anak_panah") > 0);
            float charge = bowCharge;
            bowDrawing = false;
            bowCharge = 0.0f;
            if (validShot) {
                Vec3 camFwd = (camTarget - camPos).Normalized();
                if (camFwd.LenSq() < 0.01f) {
                    float cp0 = std::cos(pitch);
                    camFwd = {std::sin(yaw) * cp0, -std::sin(pitch), std::cos(yaw) * cp0};
                }
                Vec3 focalPt = camPos + camFwd * 36.0f;
                for (float d = 3.0f; d <= 52.0f; d += 0.65f) {
                    Vec3 rayP = camPos + camFwd * d;
                    bool hitAny = false;
                    for (const auto& e : entities.list) {
                        if (e.mounted || e.hp <= 0.0f) continue;
                        float dx = rayP.x - e.x, dz = rayP.z - e.z;
                        float topH = (e.type == EntityType::Zombie) ? 1.95f : 1.50f;
                        if (dx * dx + dz * dz <= (e.radius + 0.30f) * (e.radius + 0.30f) &&
                            rayP.y >= e.y && rayP.y <= e.y + topH) {
                            focalPt = rayP; hitAny = true; break;
                        }
                    }
                    if (!hitAny && StoryModeNow()) {
                        for (const auto& m : story.pool) {
                            if (!m.active || m.state == MonsterInst::State::Death) continue;
                            float dx = rayP.x - m.x, dz = rayP.z - m.z;
                            if (dx * dx + dz * dz <= (m.radius + 0.35f) * (m.radius + 0.35f) &&
                                rayP.y >= m.y - 0.1f && rayP.y <= m.y + m.height + 0.25f) {
                                focalPt = rayP; hitAny = true; break;
                            }
                        }
                    }
                    if (hitAny) break;
                    if (rayP.y <= world.H(rayP.x, rayP.z) + 0.06f) { focalPt = rayP; break; }
                }

                Vec3 bowGrip = FirstPersonNow()
                    ? (Vec3{ps.x, ps.y + 1.50f, ps.z} + camFwd * 0.45f)
                    : boy.handLWorld.TransformPoint({0, -0.02f, 0.02f});
                Vec3 aimDir = (focalPt - bowGrip).Normalized();
                Vec3 start = bowGrip + aimDir * 0.28f;
                float spd = Lerp(17.5f, 38.0f, charge);
                int dmg = int(std::round(Lerp(5.0f, 15.0f, charge)));
                world.arrows.push_back({start, aimDir * spd, aimDir, 0.0f, false, dmg, -1, {}, 0.0f, 0.0f, ""});
                if (!ps.creative) inv.Remove("anak_panah", 1);
                ps.ry = yaw;
                audio.Play("bow_shoot");
                boy.TriggerBowRelease();
            }
        }
    }

    void Respawn() {
        if (ps.mountIdx >= 0) {
            if (WorldEntity* m = entities.FindById(ps.mountIdx)) m->mounted = false;
            ps.mountIdx = -1;
        }
        ps.sit = false; ps.sitA = 0; ps.sneak = false; ps.sneakA = 0; ps.boatIdx = -1; boats.Reset();
        skills.shieldHp = 0; skills.shieldT = 0; skills.infuseT = 0; skills.vfx.clear(); skills.projs.clear(); skills.orbs.clear();
        skills.energy = std::max(skills.energy, 60.0f);
        ps.hp = 100; ps.hu = 80; ps.th = 80; ps.st = 100; ps.tp = 36.6f; ps.wet = 0;
        ps.vx = ps.vz = 0; ps.run = false; ps.exh = false; sleeping = false; spyglassActive = false; bowDrawing = false; bowCharge = 0.0f; bowCamBlend = 0.0f; ps.sl = 0; ui.sleepFade = 0;
        boy.ResetAnim();
        float rx = hasBedSpawn ? bedSpawn.x : spawn.x;
        float rz = hasBedSpawn ? bedSpawn.y : spawn.y;
        bool atTent = false;
        if (hasBedSpawn) {
            for (const auto& p : world.placed) {
                if (p.id == "tenda" && std::hypot(p.x - bedSpawn.x, p.z - bedSpawn.y) < 3.5f) {
                    rx = p.x + std::sin(p.ry) * 2.2f;
                    rz = p.z + std::cos(p.ry) * 2.2f;
                    ps.ry = p.ry;
                    yaw = p.ry;
                    atTent = true;
                    break;
                } else if (p.id == "kapal_camp") {
                    Vec3 tp = World::CampTentWorld(p);
                    if (std::hypot(tp.x - bedSpawn.x, tp.z - bedSpawn.y) < 5.5f) {
                        Vec3 dp = World::BoatPointWorld(p, {0.0f, 0.60f, -0.65f});
                        rx = dp.x; rz = dp.z;
                        ps.ry = p.ry; yaw = p.ry;
                        atTent = true;
                        break;
                    }
                }
            }
            if (!atTent) {
                for (const auto& p : world.placed) {
                    if (p.id == "kapal_camp") {
                        Vec3 dp = World::BoatPointWorld(p, {0.0f, 0.60f, -0.65f});
                        rx = dp.x; rz = dp.z;
                        ps.ry = p.ry; yaw = p.ry;
                        atTent = true;
                        break;
                    }
                }
            }
        }
        ps.x = rx;
        ps.z = rz;
        float dkR = world.BoatDeck(ps.x, ps.z);
        ps.y = (dkR > -1e8f) ? (dkR + 0.04f) : std::max(world.H(ps.x, ps.z), -0.95f);
        world.UpdateChunks(ps.x, ps.z, GetViewRadius(), true);
        SaveCurrentWorld();
        ui.ShowFeed(atTent ? "Bangun kembali di tenda" : "Bangun kembali di alam liar");
    }

    void StepSleep(float dt) {
        if (sleepTentIdx < 0 || sleepTentIdx >= int(world.placed.size())) { sleeping = false; ps.sl = 0; ui.sleepFade = 0; return; }
        const PlacedObj& tent = world.placed[sleepTentIdx];
        constexpr float walk = 1.3f, turn = 1.7f, sit = 2.4f, lie = 3.6f, fo = 3.7f, sleepEnd = 5.0f, fi = 6.0f, up0 = 6.3f, up1 = 7.5f, st1 = 8.6f, sd1 = 9.3f, outT = 10.1f;
        float pt = sleepT, t = pt + dt; sleepT = t; ps.slt = t; ps.sl = 1.0f;
        bool onBoat = (tent.id == "kapal_camp");
        Vec3 bed3 = onBoat ? World::BoatPointWorld(tent, {-1.04f, 0.78f, -1.55f})
                           : Vec3{tent.x - std::sin(tent.ry) * 0.69f, tent.y + 0.38f, tent.z - std::cos(tent.ry) * 0.69f};
        Vec3 exit3 = onBoat ? World::BoatPointWorld(tent, {0.0f, 0.60f, -0.65f})
                            : Vec3{tent.x + std::sin(tent.ry) * 2.6f, world.Ground(tent.x + std::sin(tent.ry) * 2.6f, tent.z + std::cos(tent.ry) * 2.6f, ps.y), tent.z + std::cos(tent.ry) * 2.6f};
        float sleepYaw = onBoat ? WrapAngle(tent.ry + kPi) : tent.ry;

        if (t < walk) {
            float a = Smooth(Clamp01(t / walk));
            ps.x = Lerp(sleepFrom.x, bed3.x, a); ps.z = Lerp(sleepFrom.z, bed3.z, a);
            ps.y = Lerp(sleepFrom.y, bed3.y, a); ps.slsp = 0.6f;
        } else if (t < sd1) {
            ps.x = bed3.x; ps.z = bed3.z; ps.y = bed3.y; ps.slsp = 0; ps.ry = sleepYaw;
        } else {
            float a = Smooth(Clamp01((t - sd1) / (outT - sd1)));
            ps.x = Lerp(bed3.x, exit3.x, a); ps.z = Lerp(bed3.z, exit3.z, a);
            ps.y = Lerp(bed3.y, exit3.y, a); ps.slsp = 0.6f;
        }
        ps.sitA = t < turn ? 0 : t < sit ? Smooth(Clamp01((t - turn)/(sit - turn))) : t < st1 ? 1.0f : 1.0f - Smooth(Clamp01((t - st1)/(sd1 - st1)));
        ps.lieA = t < sit ? 0 : t < lie ? Smooth(Clamp01((t - sit)/(lie - sit))) : t < up0 ? 1.0f : 1.0f - Smooth(Clamp01((t - up0)/(up1 - up0)));
        ps.str  = t < up1 ? 0 : t < st1 ? std::sin(kPi * (t - up1) / (st1 - up1)) : 0;
        if (pt < fo && t >= fo) { ui.sleepFade = 1.0f; ui.ShowFeed("Zzz..."); }
        if (pt < sleepEnd && t >= sleepEnd) {
            gameT = 0.02f; ps.st = 100; ps.tp = 36.6f; ps.wet = 0; ps.exh = false;
            day++; ps.hp = std::min(100.0f, ps.hp + 25.0f); hasBedSpawn = true;
            Vec3 spPos = onBoat ? World::CampTentWorld(tent) : Vec3{tent.x, tent.y, tent.z};
            bedSpawn = {spPos.x, spPos.z};
            SaveCurrentWorld(); ui.ShowFeed(onBoat ? "Titik spawn disimpan di Kapal Camp" : "Titik spawn disimpan di tenda ini");
        }
        if (pt < fi && t >= fi) { ui.sleepFade = 0; ui.ShowFeed("Hari ke-" + std::to_string(day) + " · Selamat pagi!"); }
        if (t >= outT) { sleeping = false; ps.sl = 0; ps.sitA = ps.lieA = ps.str = ps.slsp = 0; ui.sleepFade = 0; }
    }

    void StepGame(float dt) {
        simNow += dt;
        float sdt = dt * fishing.timeScale;
        boats.waveTime += sdt;

        float prevGameClock = float(day) + gameT;
        TerrainInfo ti = WorldGen::Info(ps.x, ps.z, seed);
        bool snowB = (ti.biome == Biome::Snow || GameData::AmbientTemp(ti.biome) < 0);
        bool shel = world.TentCover(ps.x, ps.z);
        int gfx = Clamp(int(std::round(settings.gfx)), 0, 3);
        float fDayMsg = 0;
        weather.Step(sdt, gameT, day, fDayMsg, audio, water, {ps.x, ps.y, ps.z}, ti.biome, snowB, shel, shel ? 1.0f : 0.0f, settings.dark, gfx, seed);
        if (fDayMsg > 0.5f) {
            ui.ShowFeed("Hari ke-" + std::to_string(day));
            if (StoryModeNow() && snapshotSavedDay != day) SaveCurrentWorld();
        }

        if (sleeping) StepSleep(sdt);
        float dGameDays = std::max(0.0f, (float(day) + gameT) - prevGameClock);
        actionCd -= sdt;

        bool busy = ui.IsBusy() || sleeping || story.IsBlockingControls();
        if (!busy) {
            // Movement
            ps.mv = 0;
            if (ps.sit && (ps.boatIdx >= 0 || ps.sw || ps.air || ps.hp <= 0)) SetSit(false, true);
            if (ps.sneak && (ps.boatIdx >= 0 || ps.mountIdx >= 0 || ps.sw)) ps.sneak = false;
            if (ps.mountIdx >= 0 && !entities.FindById(ps.mountIdx)) ps.mountIdx = -1;
            ps.sitA = Clamp01(ps.sitA + (ps.sit ? sdt / 0.6f : -sdt / 0.4f));
            ps.sneakA = Clamp01(ps.sneakA + (ps.sneak ? sdt / 0.24f : -sdt / 0.24f));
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
                    bool run = ps.run && !ps.sneak && !ps.exh && !ps.sw && mg > 0.35f && (ps.creative || ps.st > 0);
                    ps.runNow = run;
                    float mountMul = ps.mountIdx >= 0 ? 1.45f : 1.0f;
                    float sneakMul = 1.0f - 0.50f * ps.sneakA;
                    float sp = 5.4f * mg * sneakMul * mountMul * (1 - 0.85f * ps.sitA) * (ps.sw ? 0.54f : 1 - 0.45f * ps.wd) * (ps.creative ? 1.0f : (1.0f - 0.16f * inv.BagK())) * (run ? 1.56f : 1.0f);
                    tvx = ux * sp; tvz = uz * sp;
                    if (!FirstPersonNow()) ps.ry += WrapAngle(std::atan2(vx, vz) - ps.ry) * std::min(1.0f, sdt * 12.0f);
                    ps.wk += sdt * 10.2f * (run ? 1.38f : (ps.sneak ? 0.68f : 1.0f));
                } else ps.wk = 0;

                float grip = ti.biome == Biome::Snow ? 4.5f : 14.0f;
                if (ps.air) grip = (ps.vy > 0.0f && world.NearBoat({ps.x, ps.y, ps.z}) != nullptr) ? 11.0f : 3.0f;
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
                        bool onDeckNow = (world.BoatDeck(ps.x, ps.z) > -1e8f);
                        if (walkAccum > (ps.runNow ? 2.3f : 1.75f)) { walkAccum = 0; audio.StepSound(ti.biome, ps.runNow, ps.wd > 0.25f, weather.wg > 0.5f, onDeckNow); }
                    }
                } else ps.vx = ps.vz = 0;
            }

            // Survival stats (Creative mode has zero drain & complete invulnerability)
            ps.creative = (gameMode == 1);
            if (ps.creative) {
                ps.wet = std::max(0.0f, ps.wet - sdt * 0.25f);
                ps.tp = 36.6f; ps.cold = ps.hot = 0.0f;
                ps.hp = ps.hu = ps.th = ps.st = ps.o2 = 100.0f;
                ps.exh = false;
            } else {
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

                hungerAlertCd = std::max(0.0f, hungerAlertCd - sdt);
                thirstAlertCd = std::max(0.0f, thirstAlertCd - sdt);
                if (ps.hu > 30.0f) hungerAlertCd = 0.0f;
                else if (ps.hu <= 24.0f && hungerAlertCd <= 0.0f && ps.hp > 0.0f && !sleeping) {
                    ui.ShowFeed("Anda kelaparan! Segera makan!");
                    hungerAlertCd = 15.0f;
                }
                if (ps.th > 30.0f) thirstAlertCd = 0.0f;
                else if (ps.th <= 24.0f && thirstAlertCd <= 0.0f && ps.hp > 0.0f && !sleeping) {
                    ui.ShowFeed("Anda haus! Segera minum air!");
                    thirstAlertCd = 15.0f;
                }

                // Generous stamina pool (20+ seconds continuous sprint) & brisk recovery when resting
                float cost = ps.sw ? (ps.moving ? 1.8f : 0.35f) : ps.runNow ? (4.4f * (1.0f + inv.BagK() * 0.45f)) : 0.0f;
                float reg = (!ps.sw && !ps.runNow) ? (ps.sit ? 28.0f : (ps.moving ? 12.5f : 22.0f)) : 0.0f;
                ps.st = Clamp(ps.st - cost * sdt + reg * sdt, 0.0f, 100.0f);
                if (ps.st <= 0 && !ps.exh) { ps.exh = true; ps.run = false; ui.ShowFeed("Kehabisan napas!"); }
                if (ps.exh && ps.st >= 20) ps.exh = false;
                if (ps.hp <= 0) { ui.screen = RimbaUI::Screen::Death; audio.Play("die"); }
            }

            // Physics & Swimming
            if (ps.boatIdx >= 0) {
                std::string bt; int bv = 0;
                boats.Step(sdt, world, water, ps, audio, yaw, ui.camDragging, bt, bv);
                if (!bt.empty()) ui.ShowFeed(bt); if (bv) Vibrate(bv);
            } else {
                float gh = world.H(ps.x, ps.z), dep = -0.35f - gh;
                float dkY = world.BoatDeck(ps.x, ps.z);
                bool onDeck = (dkY > -1e8f && ps.y >= dkY - 0.55f);
                ps.wd = onDeck ? 0.0f : Clamp01((dep - 0.12f) / 0.7f);
                if (!ps.sw && dep > 1.4f && !onDeck) { ps.sw = true; ps.sa = 0; ps.diving = false; audio.Play("splash"); Vibrate(25); }
                else if (ps.sw && (dep < 1.05f || onDeck)) {
                    ps.sw = false; ps.diving = false;
                    if (ps.vy <= 0.0f) { ps.air = false; ps.vy = 0; }
                    audio.Play("splash");
                }

                float waveY = WaterSystem::WaveHeightWorld(ps.x, ps.z, boats.waveTime, seed);
                if (ps.sw) {
                    ps.sa += ((ps.mv > 0.15f ? 1.0f : 0.0f) - ps.sa) * std::min(1.0f, sdt * 3.5f);
                    float fl = std::max(gh + 0.2f, -1.8f + 0.74f * ps.sa + waveY);
                    if (ps.diving) {
                        float minDiveY = gh + 0.12f;
                        float surfY = -0.36f + waveY;
                        float maxDiveY = surfY - 0.38f;
                        if (minDiveY > maxDiveY) {
                            ps.diving = false;
                            ps.y = fl;
                            ps.vy = 0;
                        } else {
                            float targetVy = 0.0f;
                            if (ui.jmpHeld) {
                                targetVy = 3.8f;
                            } else if (ps.mv > 0.15f) {
                                targetVy = Clamp((0.12f - pitch) * 3.2f, -3.0f, 3.0f);
                            } else if (ps.y > surfY - 1.1f) {
                                targetVy = -1.4f;
                            }
                            ps.vy += (targetVy - ps.vy) * std::min(1.0f, sdt * 6.0f);
                            ps.y += ps.vy * sdt;
                            if (ps.y < minDiveY) { ps.y = minDiveY; ps.vy = std::max(0.0f, ps.vy); }
                            if (ps.y > maxDiveY) {
                                if (ui.jmpHeld) {
                                    ps.diving = false;
                                    ps.y = fl;
                                    ps.vy = 0;
                                    audio.Play("splash");
                                    ui.ShowFeed("Muncul ke permukaan");
                                } else {
                                    ps.y = maxDiveY;
                                    ps.vy = std::min(0.0f, ps.vy);
                                }
                            }
                        }
                    } else if (ps.air) {
                        ps.vy -= 14.0f * sdt; ps.y += ps.vy * sdt;
                        if (ps.y <= fl && ps.vy <= 0) { ps.y = fl; ps.vy = 0; ps.air = false; audio.Play("splash"); }
                    } else {
                        ps.y += (fl - ps.y) * std::min(1.0f, sdt * 4.0f);
                    }
                } else {
                    float gy = world.Ground(ps.x, ps.z, ps.y);
                    if (ps.air) {
                        ps.vy -= 22.0f * sdt; ps.y += ps.vy * sdt;
                        if (ps.y <= gy && ps.vy <= 0) {
                            float v = -ps.vy;
                            if (v > 14.0f && skills.plungeImmuneT <= 0.0f) { int dm = int((v - 14.0f) * 3.4f); Hurt(dm); ui.ShowFeed("Jatuh! -" + std::to_string(dm) + " HP"); }
                            else if (v > 3.6f) { audio.StepSound(ti.biome, false, false, weather.wg > 0.5f, world.BoatDeck(ps.x, ps.z) > -1e8f); }
                            ps.y = gy; ps.vy = 0; ps.air = false;
                        }
                    } else if (ps.y - gy > 0.6f) { ps.air = true; ps.vy = 0; }
                    else ps.y += (gy - ps.y) * std::min(1.0f, sdt * 12.0f);
                }

                // Oxygen & underwater bubbles while diving
                float surfNow = -0.36f + waveY;
                if (ps.sw && ps.diving && (ps.y + 1.38f < surfNow)) {
                    ps.o2 = std::max(0.0f, ps.o2 - 6.5f * sdt);
                    if (rng.Next() < sdt * 7.5f) {
                        water.Drop({ps.x + (rng.Next() - 0.5f) * 0.24f, ps.y + 1.36f, ps.z + (rng.Next() - 0.5f) * 0.24f},
                                   {(rng.Next() - 0.5f) * 0.18f, 0.85f + rng.Next() * 0.45f, (rng.Next() - 0.5f) * 0.18f},
                                   0.055f + rng.Next() * 0.045f, 1.35f, {0.82f, 0.96f, 1.0f, 0.92f}, true);
                    }
                    if (ps.o2 <= 0.0f) {
                        drownTimer += sdt;
                        if (drownTimer >= 1.15f) {
                            drownTimer = 0.0f;
                            Hurt(6);
                            ui.ShowFeed("Kehabisan oksigen! Segera naik!");
                        }
                    } else {
                        drownTimer = 0.0f;
                    }
                } else {
                    ps.o2 = std::min(100.0f, ps.o2 + 28.0f * sdt);
                    drownTimer = 0.0f;
                }
            }
            if (ps.boatIdx < 0 && ps.mountIdx < 0) world.PushOut(ps.x, ps.z, ps.y);
            if ((ui.aimHeld || FirstPersonNow()) && ps.boatIdx < 0 && !ps.sit && fishing.state != FishingSystem::State::Fight) {
                ps.ry += WrapAngle(yaw - ps.ry) * std::min(1.0f, sdt * 16.0f);
            }
            if (ui.actHeld && actionCd <= 0.0f) DoAction(false);
        }

        ps.at = std::max(0.0f, ps.at - sdt);

        // Pose unboarded boats, sync ship-mounted torches/lanterns, & update drops / falling trees
        for (int i = 0; i < int(world.placed.size()); ++i) {
            if (World::IsBoat(world.placed[i].id) && i != ps.boatIdx) boats.Pose(world.placed[i], sdt, false, world.seed);
        }
        for (auto& obj : world.placed) {
            if (obj.parentBoatIdx >= 0 && obj.parentBoatIdx < int(world.placed.size())) {
                const PlacedObj& b = world.placed[obj.parentBoatIdx];
                if (World::IsBoat(b.id) && (!obj.parentOnCargo || b.hasCargo)) {
                    Vec3 wp = obj.parentOnCargo
                        ? World::CargoWorldPoint(b, obj.boatLocalPos.x, obj.boatLocalPos.y, obj.boatLocalPos.z)
                        : World::BoatPointWorld(b, obj.boatLocalPos);
                    obj.x = wp.x; obj.y = wp.y; obj.z = wp.z;
                    obj.bs.pitch = (obj.parentOnCargo && b.cargo.init) ? b.cargo.pitch : b.bs.pitch;
                    obj.bs.roll  = (obj.parentOnCargo && b.cargo.init) ? b.cargo.roll  : b.bs.roll;
                } else {
                    obj.parentBoatIdx = -1;
                }
            }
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
            auto& d = world.drops[i];
            d.age += sdt;
            d.gameAge += dGameDays;
            if ((settings.dc && d.gameAge >= 1.0f) || (!settings.dc && d.age >= 300.0f)) {
                world.drops.erase(world.drops.begin() + i);
                continue;
            }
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
        if (!fireMsg.empty()) {
            ui.ShowFeed(fireMsg);
            if (fireMsg.find("padam") != std::string::npos) audio.Play("hiss", 0.72f);
        }

        // 1:1 Swimming & Wading Ripples + Splash Spray + Held Water Glass Drips
        {
            float gh = world.H(ps.x, ps.z);
            float dkY2 = world.BoatDeck(ps.x, ps.z);
            bool onDeck = (dkY2 > -1e8f && ps.y >= dkY2 - 0.55f);
            water.UpdatePlayerRipples(sdt, ps.x, ps.z, ps.vy, gh, started, ps.air, ps.sw && !ps.diving,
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
        water.Step(sdt, boats.waveTime, weather.K);

        boy.RebuildHeld(ps.boatIdx >= 0 ? "" : inv.HeldId());
        fishing.Step(sdt, simNow, ps, world, water, boats, inv, audio, ui.leftHeld, ui.rightHeld, ui.reelHeld, busy, fireMsg, fovDeg);
        if (fishing.outVib > 0) { Vibrate(fishing.outVib); fishing.outVib = 0; }
        if (!fireMsg.empty()) ui.ShowFeed(fireMsg);

        // Held Spyglass, Bow Draw & Arrow Projectile Physics + Compass Navigation
        {
            std::string curHeld = (ps.boatIdx >= 0) ? "" : inv.HeldId();
            if (busy || ps.hp <= 0.0f || curHeld != "teropong" || !ui.actHeld) spyglassActive = false;
            if (busy || ps.hp <= 0.0f || curHeld != "busur" || !ui.actHeld) { bowDrawing = false; bowCharge = 0.0f; }
            if (bowDrawing) {
                bowCharge = std::min(1.0f, bowCharge + sdt * 1.15f);
                ps.ry = yaw;
            }
            bowCamBlend += ((bowDrawing ? 1.0f : 0.0f) - bowCamBlend) * std::min(1.0f, sdt * 8.5f);
            if (spyglassActive) {
                ps.ry = yaw;
                fovDeg = 16.0f;
            } else if (bowCamBlend > 0.005f) {
                fovDeg = Lerp(FirstPersonNow() ? 78.0f : fovDeg, 50.0f, bowCamBlend * Lerp(0.25f, 0.95f, Smooth(bowCharge)));
            } else if (FirstPersonNow()) {
                fovDeg = 78.0f;
            }
            ui.hudSpyglass = spyglassActive;
            ui.hudBowDrawing = bowDrawing;
            ui.hudBowCharge = bowCharge;

            if (inv.Count("kompas") > 0) {
                Vec2 tgt = hasBedSpawn ? bedSpawn : spawn;
                float dx = tgt.x - ps.x, dz = tgt.y - ps.z;
                float dist = std::hypot(dx, dz);
                const char* dir = (std::abs(dx) > std::abs(dz) * 1.6f) ? (dx > 0 ? "Timur" : "Barat")
                                : (std::abs(dz) > std::abs(dx) * 1.6f) ? (dz > 0 ? "Utara" : "Selatan")
                                : (dz > 0 ? (dx > 0 ? "Timur Laut" : "Barat Laut") : (dx > 0 ? "Tenggara" : "Barat Daya"));
                char cbuf[64];
                std::snprintf(cbuf, sizeof(cbuf), "%s %.0fm · %s", dir, dist, hasBedSpawn ? "Tenda" : "Awal");
                ui.compassText = cbuf;
            } else {
                ui.compassText.clear();
            }

            if (!busy) {
                for (size_t i = 0; i < world.arrows.size();) {
                    ArrowProj& a = world.arrows[i];
                    a.age += sdt;
                    float maxT = a.stuck ? 25.0f : 12.0f;
                    if (a.age >= maxT) {
                        world.arrows.erase(world.arrows.begin() + i);
                        continue;
                    }
                    if (a.stuck) {
                        if (a.stuckEntId >= 0) {
                            if (const WorldEntity* e = entities.FindById(a.stuckEntId)) {
                                if (e->hp > 0.0f) {
                                    float sy = std::sin(e->ry), cy = std::cos(e->ry);
                                    a.pos = {e->x + a.localOff.x * cy + a.localOff.z * sy,
                                             e->y + a.localOff.y,
                                             e->z - a.localOff.x * sy + a.localOff.z * cy};
                                    float wy = e->ry + a.localYaw, cp = std::cos(a.pitchUp);
                                    a.dir = {std::sin(wy) * cp, std::sin(a.pitchUp), std::cos(wy) * cp};
                                } else {
                                    a.stuckEntId = -1;
                                    a.pos.y = world.H(a.pos.x, a.pos.z) + 0.04f;
                                    a.age = std::max(a.age, 18.0f);
                                }
                            } else {
                                world.arrows.erase(world.arrows.begin() + i);
                                continue;
                            }
                        }
                        ++i;
                        continue;
                    }

                    const int sub = 3;
                    float hdt = sdt / float(sub);
                    bool ended = false;
                    for (int s = 0; s < sub && !ended; ++s) {
                        a.vel.y -= 13.5f * hdt;
                        Vec3 next = a.pos + a.vel * hdt;
                        Vec3 curDir = (a.vel.LenSq() > 0.001f) ? a.vel.Normalized() : a.dir;
                        a.dir = curDir;

                        // 1. Check Living Entities (Mobs): pierce & stick cleanly into body!
                        for (auto& e : entities.list) {
                            if (e.mounted || e.hp <= 0.0f) continue;
                            float dx = next.x - e.x, dz = next.z - e.z;
                            float topH = (e.type == EntityType::Zombie) ? 1.95f : 1.50f;
                            if (dx * dx + dz * dz < (e.radius + 0.34f) * (e.radius + 0.34f) &&
                                next.y >= e.y - 0.10f && next.y <= e.y + topH) {
                                float kbL = std::max(0.1f, std::hypot(a.vel.x, a.vel.z));
                                std::string etoast;
                                bool killed = entities.DamageEntity(e, float(a.damage), a.vel.x / kbL, a.vel.z / kbL, world, audio, etoast);
                                skills.OnNormalEnemyHit({e.x, e.y, e.z}, "busur", killed, world, audio);
                                audio.Play("arrow_mob");
                                if (!etoast.empty()) ui.ShowFeed(etoast);
                                if (e.hp > 0.0f) {
                                    float distXZ = std::max(0.01f, std::hypot(dx, dz));
                                    float stickR = std::min(distXZ, e.radius * 0.62f);
                                    Vec3 wStick{e.x + (dx / distXZ) * stickR,
                                                Clamp(next.y, e.y + 0.25f, e.y + topH - 0.14f),
                                                e.z + (dz / distXZ) * stickR};
                                    Vec3 rel = wStick - Vec3{e.x, e.y, e.z};
                                    float sy = std::sin(e.ry), cy = std::cos(e.ry);
                                    a.localOff = {rel.x * cy - rel.z * sy, rel.y, rel.x * sy + rel.z * cy};
                                    a.localYaw = std::atan2(curDir.x, curDir.z) - e.ry;
                                    a.pitchUp  = std::atan2(curDir.y, std::max(0.01f, std::hypot(curDir.x, curDir.z)));
                                    a.pos = wStick;
                                    a.stuck = true; a.stuckEntId = e.id; a.age = 0.0f;
                                } else {
                                    a.pos = {next.x, world.H(next.x, next.z) + 0.04f, next.z};
                                    a.stuck = true; a.stuckEntId = -1; a.age = 15.0f;
                                }
                                ended = true;
                                break;
                            }
                        }

                        // 1b. Check Story Monsters (including aerial Flying Horror & Boss The Queen!)
                        if (!ended && StoryModeNow()) {
                            for (auto& m : story.pool) {
                                if (!m.active || m.state == MonsterInst::State::Death) continue;
                                float dx = next.x - m.x, dz = next.z - m.z;
                                float rr = m.radius + 0.36f;
                                if (dx * dx + dz * dz <= rr * rr &&
                                    next.y >= m.y - 0.15f && next.y <= m.y + m.height + 0.30f) {
                                    float kbL = std::max(0.1f, std::hypot(a.vel.x, a.vel.z));
                                    std::string mtoast;
                                    bool killed = story.DamageMonster(m, float(a.damage), a.vel.x / kbL, a.vel.z / kbL, ps, world, audio, mtoast);
                                    skills.OnNormalEnemyHit({m.x, m.y, m.z}, "busur", killed, world, audio);
                                    audio.Play("arrow_mob");
                                    if (!mtoast.empty()) ui.ShowFeed(mtoast);
                                    world.arrows.erase(world.arrows.begin() + i);
                                    ended = true;
                                    break;
                                }
                            }
                            if (ended) continue;
                        }

                        // 2. Check Trees, Cacti, Rocks & Ores in nearby chunks
                        if (!ended) {
                            int cx = int(std::floor(next.x / float(World::ChunkSize)));
                            int cz = int(std::floor(next.z / float(World::ChunkSize)));
                            for (int dzC = -1; dzC <= 1 && !ended; ++dzC) {
                                for (int dxC = -1; dxC <= 1 && !ended; ++dxC) {
                                    auto itC = world.chunks.find(World::ChunkKey(cx + dxC, cz + dzC));
                                    if (itC == world.chunks.end()) continue;
                                    for (const auto& o : itC->second.objs) {
                                        if (o.type == ObjType::Grass || o.type == ObjType::Bush) continue;
                                        if (o.type == ObjType::Rock || o.type == ObjType::Ore) {
                                            float rad = 1.05f * o.scale;
                                            Vec3 c{o.x, o.y + 0.52f * o.scale, o.z};
                                            if ((next - c).LenSq() <= rad * rad) {
                                                a.pos = next - curDir * 0.16f;
                                                a.stuck = true; a.stuckEntId = -1; a.stuckObjKey = o.key; a.age = 0.0f;
                                                audio.Play("arrow_wood");
                                                ended = true; break;
                                            }
                                        } else {
                                            float trunkH = GameData::TreeHeight(o.type) * o.scale;
                                            float trunkR = (o.type == ObjType::Cactus ? 0.52f : 0.44f) * o.scale;
                                            float dx = next.x - o.x, dz = next.z - o.z;
                                            if (dx * dx + dz * dz <= trunkR * trunkR &&
                                                next.y >= o.y - 0.1f && next.y <= o.y + trunkH * 0.85f) {
                                                a.pos = next - curDir * 0.16f;
                                                a.stuck = true; a.stuckEntId = -1; a.stuckObjKey = o.key; a.age = 0.0f;
                                                audio.Play("arrow_wood");
                                                ended = true; break;
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // 3. Check Placed Tents & Workbenches
                        if (!ended) {
                            for (const auto& p : world.placed) {
                                if (p.id == "tenda") {
                                    float dx = next.x - p.x, dz = next.z - p.z;
                                    if (dx * dx + dz * dz <= 1.35f * 1.35f && next.y >= p.y && next.y <= p.y + 1.85f) {
                                        a.pos = next - curDir * 0.14f;
                                        a.stuck = true; a.stuckEntId = -1; a.age = 0.0f;
                                        audio.Play("arrow_wood"); ended = true; break;
                                    }
                                } else if (p.id == "meja_kerja") {
                                    if (std::abs(next.x - p.x) <= 0.52f && std::abs(next.z - p.z) <= 0.52f &&
                                        next.y >= p.y && next.y <= p.y + 1.02f) {
                                        a.pos = next - curDir * 0.14f;
                                        a.stuck = true; a.stuckEntId = -1; a.age = 0.0f;
                                        audio.Play("arrow_wood"); ended = true; break;
                                    }
                                }
                            }
                        }

                        // 4. Check Ground Terrain
                        if (!ended) {
                            float gh = world.H(next.x, next.z);
                            if (next.y <= gh + 0.04f) {
                                a.pos = Vec3{next.x, gh + 0.04f, next.z} - curDir * 0.12f;
                                a.stuck = true; a.stuckEntId = -1; a.age = 0.0f;
                                audio.Play("arrow_ground");
                                ended = true;
                            } else {
                                a.pos = next;
                            }
                        }
                    }
                    ++i;
                }
            }
        }

        bool isFpsNow = FirstPersonNow();
        boy.UpdateAnimation(ps, world, sdt, simNow, busy, boats.wheelAngle,
                            fishing.hasRodPose, fishing.twoHand, fishing.legPose, fishing.spinePose,
                            fishing.poseSpine, fishing.poseArmR, fishing.poseForeR, fishing.poseArmL, fishing.poseForeL,
                            fishing.poseKneeDeg, isFpsNow, pitch, spyglassActive, bowDrawing ? bowCharge : 0.0f);

        // Held Weapon Effects Particles: Flaming Sword sparks & High/Ultra Axe emerald blade wisps
        if (ps.boatIdx < 0 && !sleeping && world.embers.size() < 240) {
            if (boy.heldId == "pedang" || boy.heldId == "pedangB") {
                float rate = (boy.swingT > 0.0f) ? 45.0f : 18.0f;
                if (rng.Next() < sdt * rate) {
                    float bz = 0.28f + rng.Next() * 0.80f;
                    Vec3 bp = boy.handRWorld.TransformPoint({(rng.Next() - 0.5f) * 0.04f, (rng.Next() - 0.5f) * 0.04f, bz});
                    world.embers.push_back({bp, {(rng.Next() - 0.5f) * 0.45f, 0.9f + rng.Next() * 0.9f, (rng.Next() - 0.5f) * 0.45f},
                                            0, 0.35f + rng.Next() * 0.25f, 0.075f, {1.0f, 0.52f + rng.Next() * 0.3f, 0.12f, 0.96f}});
                }
            } else if (boy.heldId == "kapak" && int(std::round(settings.gfx)) >= 2) {
                float rate = (boy.swingT > 0.0f) ? 28.0f : 11.0f;
                if (rng.Next() < sdt * rate) {
                    float bz = 0.48f + rng.Next() * 0.30f;
                    Vec3 bp = boy.handRWorld.TransformPoint({(rng.Next() - 0.5f) * 0.02f, -0.20f + (rng.Next() - 0.5f) * 0.02f, bz});
                    world.embers.push_back({bp, {(rng.Next() - 0.5f) * 0.32f, 0.45f + rng.Next() * 0.55f, (rng.Next() - 0.5f) * 0.32f},
                                            0, 0.32f + rng.Next() * 0.22f, 0.068f, {0.22f, 1.0f, 0.48f, 0.95f}});
                }
            } else if (boy.heldId == "obor" && rng.Next() < sdt * 10.0f) {
                Vec3 bp = boy.handRWorld.TransformPoint({(rng.Next() - 0.5f) * 0.04f, 0.08f, 0.45f});
                world.embers.push_back({bp, {(rng.Next() - 0.5f) * 0.35f, 0.7f + rng.Next() * 0.7f, (rng.Next() - 0.5f) * 0.35f},
                                        0, 0.32f + rng.Next() * 0.25f, 0.065f, {1.0f, 0.60f, 0.16f, 0.94f}});
            }
        }

        bool storySafeDayNow = StoryModeNow() && (day >= 77 || !story.IsDangerNight(weather.dayLight, day));
        int mobDmg = entities.Step(sdt, ps, world, weather.dayLight, weather.RainX(), busy, difficulty, audio, boats.waveTime, storySafeDayNow, inv.HeldId());
        std::string storyToast;
        int storyMobDmg = story.Step(sdt, ps, world, inv, weather.dayLight, day, difficulty, StoryModeNow(), audio, storyToast, &monsterBank);
        if (!storyToast.empty()) ui.ShowFeed(storyToast);
        std::string skillStepToast;
        skills.Step(sdt, ps, ps.boatIdx >= 0 ? "" : inv.HeldId(), boy, world, entities, story, audio, StoryModeNow(), simNow, skillStepToast);
        if (!skillStepToast.empty()) ui.ShowFeed(skillStepToast);
        for (auto& e : entities.list) {
            if (e.dead || (!e.leashed && !e.hitched)) continue;
            Vec3 aPos = e.leashed
                ? (FirstPersonNow()
                    ? (Vec3{ps.x, ps.y + 1.05f, ps.z} + Vec3{std::sin(yaw), -0.18f, std::cos(yaw)} * 0.36f)
                    : boy.handRWorld.TransformPoint({0.0f, -0.02f, 0.04f}))
                : e.hitchPos;
            EntityManager::StepRopeChain(e, aPos, entities.NeckPos(e), world, boats.waveTime, sdt);
        }
        if (ps.boatIdx < 0 && ps.mountIdx < 0) world.PushOut(ps.x, ps.z, ps.y);
        int totalMobDmg = mobDmg + storyMobDmg;
        if (totalMobDmg > 0 && ps.hp > 0) {
            Hurt(totalMobDmg);
            ui.ShowFeed(storyMobDmg > 0 ? ("Diserang Monster! -" + std::to_string(totalMobDmg) + " HP")
                                        : ("Diserang Zombie! -" + std::to_string(totalMobDmg) + " HP"));
            if (ps.hp <= 0) { ui.screen = RimbaUI::Screen::Death; audio.Play("die"); SaveCurrentWorld(); }
        }
        if (story.rescueStep == 4 && filmMode == 0 && ui.screen == RimbaUI::Screen::Playing) {
            story.rescueStep = 5;
            StartStoryFilm(2);
            SaveCurrentWorld();
            return;
        }
        if (story.rescueStep == 6 && ui.screen == RimbaUI::Screen::Playing) {
            story.storyFlags |= 64u;
            ui.screen = RimbaUI::Screen::VictoryEnding;
            SaveCurrentWorld();
        }
        for (const auto& e : entities.list) {
            if (!e.dead && e.burning && world.embers.size() < 240 && rng.Next() < sdt * 16.0f) {
                world.embers.push_back({{e.x + (rng.Next() - 0.5f) * 0.55f, e.y + 0.55f + rng.Next() * 1.05f, e.z + (rng.Next() - 0.5f) * 0.55f},
                                        {(rng.Next() - 0.5f) * 0.6f, 1.3f + rng.Next() * 1.1f, (rng.Next() - 0.5f) * 0.6f},
                                        0, 0.55f + rng.Next() * 0.35f, 0.14f, {1.0f, 0.52f, 0.12f, 0.95f}});
                if (world.smoke.size() < 160 && rng.Next() < 0.55f) {
                    world.smoke.push_back({{e.x + (rng.Next() - 0.5f) * 0.4f, e.y + 1.35f, e.z + (rng.Next() - 0.5f) * 0.4f},
                                           {(rng.Next() - 0.5f) * 0.3f, 0.9f + rng.Next() * 0.6f, (rng.Next() - 0.5f) * 0.3f},
                                           0, 0.9f, 0.24f, {0.26f, 0.24f, 0.22f, 0.65f}});
                }
            }
        }

        ui.interactLabel = FindNearestInteract().label;
        world.UpdateGhost(ps.boatIdx >= 0 ? "" : inv.HeldId(), {ps.x, ps.y, ps.z}, {std::sin(ps.ry), std::cos(ps.ry)}, ps.ry);

        // Camera Update (always locked on character target + spring-arm terrain/object collision + 1P eye camera)
        zs += (zoomMul - zs) * std::min(1.0f, dt * 12.0f);
        int zIdx = int(Clamp(std::round(settings.zoom), 0, 3));
        float baseD = zIdx == 0 ? 10.0f : zIdx == 1 ? 7.0f : 4.5f;
        float d0 = (zIdx >= 3) ? 0.5f : (baseD * zs * (ps.boatIdx >= 0 ? 1.7f : (ps.mountIdx >= 0 ? 1.25f : 1.0f)));
        float ty = ps.y + 1.62f - 0.76f * Smooth(ps.sitA) - 0.42f * Smooth(ps.sneakA) - 0.55f * Smooth(ps.lieA) + (ps.mountIdx >= 0 ? 0.62f : 0.0f);
        Vec3 playerPivot{ps.x, ty, ps.z};
        if (ps.boatIdx >= 0 && ps.boatIdx < int(world.placed.size())) {
            const auto& bp = world.placed[ps.boatIdx];
            Mat4 boatM = Mat4::TRS({bp.x, bp.y, bp.z}, Quat::EulerDeg(bp.bs.pitch * kRad2Deg, bp.ry * kRad2Deg, bp.bs.roll * kRad2Deg), {1,1,1});
            playerPivot = boatM.TransformPoint((bp.id == "kapal_camp") ? Vec3{0.0f, 1.98f, 1.54f} : Vec3{0.0f, 1.98f, -0.98f});
        }
        if (FirstPersonNow()) {
            float cp = std::cos(pitch);
            Vec3 eyeBoneW = boy.boneWorld[B_HEAD].TransformPoint({0.0f, 0.145f, 0.04f});
            Vec3 baseRootW{ps.x, ps.y, ps.z};
            if (ps.boatIdx >= 0 && ps.boatIdx < int(world.placed.size())) {
                const auto& bp = world.placed[ps.boatIdx];
                Mat4 boatM = Mat4::TRS({bp.x, bp.y, bp.z}, Quat::EulerDeg(bp.bs.pitch * kRad2Deg, bp.ry * kRad2Deg, bp.bs.roll * kRad2Deg), {1,1,1});
                baseRootW = boatM.TransformPoint((bp.id == "kapal_camp") ? Vec3{0.0f, 0.74f, 1.50f} : Vec3{0.0f, 0.74f, -1.03f});
            }
            float lookDownFrac = Clamp01(pitch / 1.15f);
            float eyeFwd = (ps.boatIdx >= 0 || ps.mountIdx >= 0) ? 0.18f : Lerp(0.16f, 0.27f, lookDownFrac);
            Vec3 headXZ{eyeBoneW.x, 0.0f, eyeBoneW.z};
            Vec3 rootXZ{baseRootW.x, 0.0f, baseRootW.z};
            Vec3 anchorXZ = Lerp(rootXZ, headXZ, (ps.sneakA > 0.05f || ps.sitA > 0.05f || ps.sw || ps.boatIdx >= 0) ? 0.85f : 0.35f);
            camPos = {anchorXZ.x + std::sin(yaw) * eyeFwd, eyeBoneW.y, anchorXZ.z + std::cos(yaw) * eyeFwd};
            camTarget = camPos + Vec3{std::sin(yaw) * cp, -std::sin(pitch), std::cos(yaw) * cp};
            camArmDist = 0.5f;
        } else {
            float drawZoom = bowCamBlend * Lerp(0.35f, 1.0f, Smooth(bowCharge));
            float burstZoom = Smooth(skills.camZoomPunch);
            float dDesired = Clamp(Lerp(d0, 2.45f, drawZoom) * (1.0f - 0.28f * burstZoom), 1.2f, 24.0f);
            float cp = std::cos(pitch), sp = std::sin(pitch);
            Vec3 armDir{-std::sin(yaw) * cp, sp, -std::cos(yaw) * cp};
            Vec3 camRightFlat{std::cos(yaw), 0.0f, -std::sin(yaw)};
            camTarget = Vec3{playerPivot.x, playerPivot.y - 0.05f * bowCamBlend, playerPivot.z} + camRightFlat * (0.68f * bowCamBlend);
            float minTgtG = world.H(camTarget.x, camTarget.z) + 0.35f;
            if (camTarget.y < minTgtG) camTarget.y = minTgtG;

            struct CamCol { float x, z, y0, y1, r2; };
            static std::vector<CamCol> camCols;
            camCols.clear();
            float reach = dDesired + 2.5f;
            for (const auto& kv : world.chunks) {
                float chX = kv.second.cx * float(World::ChunkSize) + 8.0f;
                float chZ = kv.second.cz * float(World::ChunkSize) + 8.0f;
                if (std::abs(chX - ps.x) > reach + 12.0f || std::abs(chZ - ps.z) > reach + 12.0f) continue;
                for (const auto& o : kv.second.objs) {
                    if (o.type == ObjType::Grass || o.type == ObjType::Bush) continue;
                    if (std::abs(o.x - ps.x) > reach || std::abs(o.z - ps.z) > reach) continue;
                    float rad = 0.48f * o.scale, yTop = o.y + 4.4f * o.scale;
                    if (o.type == ObjType::Rock || o.type == ObjType::Ore) { rad = 1.15f * o.scale; yTop = o.y + 1.45f * o.scale; }
                    else if (o.type == ObjType::Cactus) { rad = 0.55f * o.scale; yTop = o.y + 2.4f * o.scale; }
                    camCols.push_back({o.x, o.z, o.y - 0.5f, yTop, rad * rad});
                }
            }
            for (const auto& p : world.placed) {
                if (p.id == "tenda") {
                    if (std::abs(p.x - ps.x) <= reach && std::abs(p.z - ps.z) <= reach)
                        camCols.push_back({p.x, p.z, p.y - 0.3f, p.y + 1.95f, 1.65f * 1.65f});
                } else if (p.id == "meja_kerja") {
                    if (std::abs(p.x - ps.x) <= reach && std::abs(p.z - ps.z) <= reach)
                        camCols.push_back({p.x, p.z, p.y - 0.2f, p.y + 1.05f, 0.72f * 0.72f});
                }
            }

            float hitDist = dDesired;
            float prevD = 0.65f;
            const int kSteps = 22;
            for (int i = 1; i <= kSteps; ++i) {
                float dTry = 0.65f + (dDesired - 0.65f) * (float(i) / float(kSteps));
                Vec3 pt = camTarget + armDir * dTry;
                float minG = world.H(pt.x, pt.z) + 0.42f;
                if (!ps.diving && ps.y >= -0.35f) minG = std::max(minG, -0.22f);
                bool hit = (pt.y < minG);
                if (!hit) {
                    for (const auto& c : camCols) {
                        if (pt.y >= c.y0 && pt.y <= c.y1) {
                            float dx = pt.x - c.x, dz = pt.z - c.z;
                            if (dx * dx + dz * dz < c.r2) { hit = true; break; }
                        }
                    }
                }
                if (!hit) {
                    for (const auto& p : world.placed) {
                        if (!World::IsBoat(p.id) || (&p - world.placed.data()) == ps.boatIdx) continue;
                        float sy = std::sin(p.ry), cy = std::cos(p.ry);
                        float dx = pt.x - p.x, dz = pt.z - p.z;
                        float lx = dx * cy - dz * sy, lz = dx * sy + dz * cy;
                        float bowLim = (p.id == "kapal_camp") ? 4.90f : 4.70f;
                        if (lz >= -3.55f && lz <= bowLim && std::abs(lx) <= World::BoatHalfBeamFor(p.id, lz) + 0.15f) {
                            float topY = p.y + World::BoatGunwaleH(lz) + 0.15f;
                            if (p.id == "perahu" && lz >= -2.55f && lz <= 0.05f && std::abs(lx) <= 1.25f) topY = p.y + 2.75f;
                            else if (p.id == "kapal_camp" && lx >= -1.55f && lx <= -0.30f && lz >= -2.38f && lz <= -0.32f) topY = p.y + 2.05f;
                            if (pt.y >= p.y - 0.3f && pt.y <= topY) { hit = true; break; }
                        }
                    }
                }
                if (hit) {
                    hitDist = std::max(0.75f, prevD);
                    break;
                }
                prevD = dTry;
            }
            if (hitDist < camArmDist) camArmDist = hitDist;
            else camArmDist += (hitDist - camArmDist) * std::min(1.0f, dt * 10.0f);

            camPos = camTarget + armDir * camArmDist;
            float gAtCam = world.H(camPos.x, camPos.z) + 0.38f;
            if (!ps.diving && ps.y >= -0.35f) gAtCam = std::max(gAtCam, -0.22f);
            if (camPos.y < gAtCam) camPos.y = gAtCam;
        }
        if (skills.camShakeT > 0.0f && skills.camShakeAmp > 0.001f && !ui.IsBusy()) {
            float shAmt = skills.camShakeAmp * Clamp01(skills.camShakeT / 0.25f);
            Vec3 shOff{std::sin(simNow * 68.0f) * shAmt, std::cos(simNow * 84.0f) * shAmt * 0.75f, std::sin(simNow * 57.0f + 1.2f) * shAmt};
            camPos += shOff;
            camTarget += shOff * 0.5f;
        }
        if (skills.camZoomPunch > 0.005f && !spyglassActive && !ui.IsBusy()) {
            fovDeg = Clamp(fovDeg + (FirstPersonNow() ? 6.0f : -7.5f) * Smooth(skills.camZoomPunch), 16.0f, 92.0f);
        }
        fishing.UpdateLineAndCamera(boy.handRWorld.TransformPoint({0,0.2f,2.0f}), camPos, camTarget, ps, world, sdt);

        // Story Mode Cinematic & Rescue Ending Camera Overrides!
        if (StoryModeNow() && story.cine != CinematicKind::None) {
            float u = Clamp01(story.cineT / std::max(0.5f, story.cineDur));
            if (story.cine == CinematicKind::Day1Prologue) {
                camTarget = {ps.x, ps.y + 1.45f, ps.z};
                float ang = Lerp(ps.ry - 0.8f, ps.ry + 2.1f, u);
                float dist = Lerp(11.0f, 5.2f, u);
                camPos = camTarget + Vec3{std::sin(ang) * dist, 3.6f - u * 1.4f, std::cos(ang) * dist};
                if (u > 0.52f) {
                    story.cineTitle = "MISI BERTAHAN HIDUP 77 HARI";
                    story.cineSubtitle = "Bangun tenda siang hari, hindari monster malam, kalahkan The Queen!";
                }
                fovDeg = 58.0f;
            } else if (story.cine == CinematicKind::Day20Roar || story.cine == CinematicKind::Day21Repro || story.cine == CinematicKind::Day61Invasion) {
                camTarget = story.nestPos + Vec3{0.0f, 2.2f, 0.0f};
                float ang = u * 1.4f + 0.35f;
                camPos = camTarget + Vec3{std::cos(ang) * 12.5f, 5.2f - u * 1.4f, std::sin(ang) * 12.5f};
                fovDeg = 56.0f;
            } else if (story.cine == CinematicKind::Day41Prison) {
                camTarget = story.prisonPos + Vec3{0.0f, 2.3f, 0.0f};
                float dist = Lerp(14.5f, 8.2f, u);
                camPos = camTarget + Vec3{std::sin(u * 0.9f) * 4.0f, 3.8f, dist};
                fovDeg = 55.0f;
            } else if (story.cine == CinematicKind::Day77Queen) {
                Vec3 qp{ps.x + 18.0f, world.H(ps.x + 18.0f, ps.z + 14.0f), ps.z + 14.0f};
                if (MonsterInst* q = story.FindQueen()) qp = {q->x, q->y, q->z};
                camTarget = qp + Vec3{0.0f, 2.5f, 0.0f};
                camPos = camTarget + Vec3{std::cos(u * 1.1f) * 9.5f, 2.2f, std::sin(u * 1.1f) * 9.5f};
                fovDeg = 52.0f;
            } else if (story.cine == CinematicKind::RescueEnding) {
                fovDeg = 58.0f;
                if (story.rescueStep == 1) {
                    camTarget = story.queenDeathPos + Vec3{0.0f, 1.2f, 0.0f};
                    camPos = camTarget + Vec3{std::cos(story.rescueT * 0.5f) * 7.5f, 2.5f, std::sin(story.rescueT * 0.5f) * 7.5f};
                } else if (story.rescueStep == 2) {
                    camTarget = story.queenDeathPos + Vec3{0.0f, 1.65f, 0.0f};
                    float sx = std::sin(story.heliYaw), cx = std::cos(story.heliYaw);
                    camPos = story.queenDeathPos + Vec3{sx * 6.8f + cx * 2.2f, 2.4f, cx * 6.8f - sx * 2.2f};
                } else {
                    camTarget = story.queenDeathPos + Vec3{0.0f, 1.55f, 0.0f};
                    camPos = Vec3{ps.x - std::sin(ps.ry) * 4.2f, ps.y + 2.0f, ps.z - std::cos(ps.ry) * 4.2f};
                }
            }
            float gCam = world.H(camPos.x, camPos.z) + 0.8f;
            if (camPos.y < gCam) camPos.y = gCam;
            world.UpdateChunks(camTarget.x, camTarget.z, 1, false);
        }

        saveTimer += dt;
        if (saveTimer > 30.0f) { saveTimer = 0; if (settings.autoSave) SaveCurrentWorld(); }
    }

    template<typename DrawSkinnedFn>
    void DrawSkinnedCharacterAndArmor(int gIdx, const Mat4* activeSkinMats, bool isFps, DrawSkinnedFn&& drawSkinnedFn) {
        const UserModelBank::ArmorModel* slotM[4]{};
        for (int a = 0; a < 4; ++a) {
            if (!inv.armor[a].empty()) slotM[a] = userModels.GetArmor(gIdx, inv.armor[a].id);
        }
        const auto& pm = boy.playerModels[gIdx];
        if (pm.valid) {
            if (pm.hasParts) {
                float ac = pm.alphaCut ? 0.45f : 0.0f;
                bool hasHelm  = (slotM[0] != nullptr);
                bool hasVest  = (slotM[1] != nullptr);
                bool hasPants = (slotM[2] != nullptr);
                bool hasBoots = (slotM[3] != nullptr);
                auto drawPart = [&](int partId) {
                    if (pm.parts[partId].vao && pm.parts[partId].indexCount > 0) {
                        drawSkinnedFn(pm.parts[partId], boy.rootWorld, activeSkinMats, pm.tex, {1,1,1,1}, pm.doubleSided, ac);
                    }
                };
                if (!isFps && !hasHelm) drawPart(SkinnedPlayerModel::PART_HEAD);
                if (!hasVest) {
                    drawPart(isFps ? SkinnedPlayerModel::PART_TORSO_LOW : SkinnedPlayerModel::PART_TORSO);
                    drawPart(SkinnedPlayerModel::PART_ARMS);
                }
                drawPart(SkinnedPlayerModel::PART_HANDS);
                if (!hasVest && !hasPants) drawPart(SkinnedPlayerModel::PART_HIPS);
                if (!hasPants)             drawPart(SkinnedPlayerModel::PART_LEGS);
                if (!hasBoots)             drawPart(SkinnedPlayerModel::PART_FEET);
            } else {
                drawSkinnedFn(pm.mesh, boy.rootWorld, activeSkinMats, pm.tex, {1,1,1,1}, pm.doubleSided, pm.alphaCut ? 0.45f : 0.0f);
            }
        }
        for (int a = 0; a < 4; ++a) {
            if (isFps && a == 0) continue;
            if (const auto* am = slotM[a]) {
                const SkinnedGPUMesh& mUse = (isFps && a == 1 && am->hasFpsMesh) ? am->fpsMesh : am->mesh;
                drawSkinnedFn(mUse, boy.rootWorld, activeSkinMats, am->tex, {1,1,1,1}, true, 0.0f);
            }
        }
    }

    void RenderScene(float dt) {
        int gfx = Clamp(int(std::round(settings.gfx)), 0, 3);
        textures.SetTreeDetail(gfx >= 3);
        int targetShRes = (gfx >= 3) ? 1024 : 768;
        if (hasShadowFbo && shadowRes != targetShRes) BuildShadowFBO(targetShRes);
        bool useShadows = (gfx >= 2 && hasShadowFbo);
        float useAces = (gfx >= 3) ? 1.0f : 0.0f;

        // 1. Directional Shadow Pass (tight 68m frustum -> sharper character, tree & entity shadows)
        Mat4 lightVP = Mat4::Identity();
        if (useShadows) {
            Vec3 ld = weather.sunDir.Normalized();
            float qx = (gfx >= 3) ? std::round(ps.x) : ps.x, qz = (gfx >= 3) ? std::round(ps.z) : ps.z;
            Vec3 lightPos = Vec3{qx, ps.y, qz} + ld * 48.0f;
            Mat4 lv = Mat4::LookAtLH(lightPos, {qx, ps.y, qz}, {0, 1, 0});
            Mat4 lp = Mat4::OrthoLH(34.0f, 34.0f, 1.0f, 120.0f);
            lightVP = lp * lv;
            glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
            glViewport(0, 0, shadowRes, shadowRes);
            glClear(GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);
            glEnable(GL_CULL_FACE);
            glUseProgram(shaders.shadow.prog);
            auto shDraw = [&](const GPUMesh& m, const Mat4& M) { shaders.shadow.SetM4("u_mvp", lightVP * M); m.Draw(); };
            for (const auto& kv : world.chunks) {
                float chX = kv.second.cx * float(World::ChunkSize) + 8.0f;
                float chZ = kv.second.cz * float(World::ChunkSize) + 8.0f;
                if (std::abs(chX - qx) > 30.0f || std::abs(chZ - qz) > 30.0f) continue;
                for (const auto& o : kv.second.objs) {
                    if (o.type == ObjType::Grass) continue;
                    if (std::abs(o.x - qx) > 22.0f || std::abs(o.z - qz) > 22.0f) continue;
                    Mat4 M = Mat4::TRS({o.x, o.y, o.z}, Quat::EulerDeg(0, o.rotY * kRad2Deg, o.shakeRot), {o.scale, o.scale, o.scale});
                    if (o.type == ObjType::Tree) { shDraw(objMeshes.trunkTree, M); glDisable(GL_CULL_FACE); shDraw(objMeshes.crownTree, M); glEnable(GL_CULL_FACE); }
                    else if (o.type == ObjType::Birch) { shDraw(objMeshes.trunkBirch, M); glDisable(GL_CULL_FACE); shDraw(objMeshes.crownBirch, M); glEnable(GL_CULL_FACE); }
                    else if (o.type == ObjType::AutumnTree) { shDraw(objMeshes.trunkAutumn, M); glDisable(GL_CULL_FACE); shDraw(objMeshes.crownAutumn, M); glEnable(GL_CULL_FACE); }
                    else if (o.type == ObjType::Pine) { shDraw(objMeshes.trunkPine, M); glDisable(GL_CULL_FACE); shDraw(objMeshes.crownPine, M); glEnable(GL_CULL_FACE); }
                    else if (o.type == ObjType::Cactus) { shDraw(objMeshes.cactus[o.variant % 3], M); }
                    else if (o.type == ObjType::Rock) shDraw(objMeshes.rock, M);
                    else if (o.type == ObjType::Ore) shDraw(objMeshes.ore, M);
                    else if (o.type == ObjType::Bush) shDraw(objMeshes.bushWood, M);
                }
            }
            for (const auto& p : world.placed) {
                if (std::abs(p.x - qx) > 40.0f || std::abs(p.z - qz) > 40.0f) continue;
                Mat4 M = Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(p.bs.pitch * kRad2Deg, p.ry * kRad2Deg, p.bs.roll * kRad2Deg), {1,1,1});
                if (p.id == "perahu") {
                    shDraw(objMeshes.boatHull, M);
                    if (p.hasCargo) shDraw(objMeshes.boatCargo, World::CargoMatrix(p));
                } else if (p.id == "kapal_camp") {
                    glDisable(GL_CULL_FACE);
                    shDraw(objMeshes.boatCampHull, M);
                    glEnable(GL_CULL_FACE);
                    shDraw(objMeshes.boatCampBench, M);
                    if (p.hasCargo) shDraw(objMeshes.boatCargo, World::CargoMatrix(p));
                }
                else if (p.id == "tenda") {
                    glDisable(GL_CULL_FACE);
                    const auto* tm = userModels.GetStatic("tenda");
                    shDraw(tm ? tm->mesh : objMeshes.tentMesh, M);
                    glEnable(GL_CULL_FACE);
                } else if (p.id == "meja_kerja") shDraw(objMeshes.craftTable, M);
                else if (p.id == "api") shDraw(objMeshes.fireLogs, M);
                else if (p.id == "obor") shDraw(objMeshes.torchBody, M);
                else if (p.id == "lentera") shDraw(objMeshes.lanternMesh, M);
            }
            // Full Man Skeleton + Held Item + Armor + Entities cast real shadows!
            int gShIdx = 0;
            bool hasSkinnedPlayerSh = boy.playerModels[gShIdx].valid;
            if (!hasSkinnedPlayerSh) {
                shDraw(boy.hipsM,     boy.boneWorld[B_HIPS]);
                shDraw(boy.torsoM,    boy.boneWorld[B_SPINE]);
                shDraw(boy.headM,     boy.boneWorld[B_HEAD]);
                shDraw(boy.upArmM,    boy.boneWorld[B_ARM_L]);
                shDraw(boy.foreArmM,  boy.boneWorld[B_FORE_L]);
                shDraw(boy.handM,     boy.handLWorld);
                shDraw(boy.upArmM,    boy.boneWorld[B_ARM_R]);
                shDraw(boy.foreArmM,  boy.boneWorld[B_FORE_R]);
                shDraw(boy.handM,     boy.handRWorld);
                shDraw(boy.thighM,    boy.boneWorld[B_LEG_L]);
                shDraw(boy.shinM,     boy.boneWorld[B_KNEE_L]);
                shDraw(boy.footM,     boy.boneWorld[B_FOOT_L]);
                shDraw(boy.thighM,    boy.boneWorld[B_LEG_R]);
                shDraw(boy.shinM,     boy.boneWorld[B_KNEE_R]);
                shDraw(boy.footM,     boy.boneWorld[B_FOOT_R]);
            }
            {
                std::string skKey = (boy.heldId == "pedangB") ? "pedang" : boy.heldId;
                const auto* umHeld = userModels.GetStatic(skKey);
                if (umHeld) shDraw(umHeld->mesh, boy.handRWorld);
                else if (fishing.rodVisible || boy.heldId.rfind("pancing", 0) == 0) {
                    if (const auto* rodM = userModels.GetStatic("pancing")) {
                        shDraw(rodM->mesh, boy.handRWorld * Mat4::TRS({0,0,0}, Quat::EulerDeg(65, 0, 0), {1,1,1}));
                    }
                } else if (boy.heldId == "busur" && boy.heldMesh.vao) {
                    shDraw(boy.heldMesh, boy.handLWorld * Mat4::TRS({0, -0.02f, 0.02f}, Quat::EulerDeg(90, 0, 0), {1,1,1}));
                } else if (boy.heldMesh.vao) shDraw(boy.heldMesh, boy.handRWorld);
            }

            auto shSkinnedDraw = [&](const SkinnedGPUMesh& m, const Mat4& M, const Mat4* bones, GLuint, const Vec4&, bool ds, int boneCnt = 16) {
                if (ds) glDisable(GL_CULL_FACE); else glEnable(GL_CULL_FACE);
                shaders.skinnedShadow.SetM4("u_mvp", lightVP * M);
                shaders.skinnedShadow.SetM4Array("u_bones[0]", bones, std::min(46, std::max(1, boneCnt)));
                m.Draw();
                if (ds) glEnable(GL_CULL_FACE);
            };
            bool skShProgBound = false;
            auto ensureSkSh = [&]() {
                if (!skShProgBound) { glUseProgram(shaders.skinnedShadow.prog); skShProgBound = true; }
            };
            DrawSkinnedCharacterAndArmor(gShIdx, boy.skinMats, false,
                [&](const SkinnedGPUMesh& m, const Mat4& M, const Mat4* bones, GLuint tex, const Vec4& tint, bool ds, float) {
                    ensureSkSh();
                    shSkinnedDraw(m, M, bones, tex, tint, ds, 16);
                });
            entities.RenderShadows({qx, ps.y, qz}, 36.0f, simNow,
                [&](const GPUMesh& m, const Mat4& M, GLuint, const Vec4&) {
                    if (skShProgBound) { glUseProgram(shaders.shadow.prog); skShProgBound = false; }
                    shDraw(m, M);
                },
                [&](const SkinnedGPUMesh& m, const Mat4& M, const Mat4* bones, GLuint tex, const Vec4& tint, bool ds) {
                    ensureSkSh();
                    shSkinnedDraw(m, M, bones, tex, tint, ds, 16);
                });
            if (StoryModeNow()) {
                story.RenderAll(monsterBank, Frustum{}, simNow, day, true,
                    [&](const Mat4&, const Vec4&, bool) {},
                    [&](GLuint vao, GLsizei cnt, GLuint, const Mat4& M, const Mat4* bones, int boneCnt, const Vec4&, const Vec3&) {
                        ensureSkSh();
                        shaders.skinnedShadow.SetM4("u_mvp", lightVP * M);
                        shaders.skinnedShadow.SetM4Array("u_bones[0]", bones, std::min(46, std::max(1, boneCnt)));
                        glBindVertexArray(vao);
                        glDrawElements(GL_TRIANGLES, cnt, GL_UNSIGNED_INT, nullptr);
                        glBindVertexArray(0);
                    });
            }
            glEnable(GL_CULL_FACE);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        // 2. Main Camera & Mirror Water Reflection Setup
        bool camUnderwater = (camPos.y < -0.37f);
        Vec3 uwCol = Vec3{0.03f, 0.23f, 0.36f} * (0.28f + 0.72f * weather.dayLight);
        Vec3 clearCol = camUnderwater ? uwCol : weather.horCol;
        Mat4 view = Mat4::LookAtLH(camPos, camTarget, {0, 1, 0});
        Mat4 proj = Mat4::PerspectiveLH(fovDeg, winW / float(std::max(1, winH)), FirstPersonNow() ? 0.045f : 0.1f, 260.0f);
        Mat4 vp = proj * view;
        Frustum frustum = Frustum::FromVP(vp);

        Vec4 ptLights[12]; Vec3 ptCols[12];
        std::string curH = inv.HeldId();
        Vec3 heldLightPos = (curH == "obor") ? boy.handRWorld.TransformPoint({0, 0.10f, 0.48f})
                                             : boy.handRWorld.TransformPoint({0, -0.04f, 0.24f});
        float torchFlick = 2.55f + 0.22f * std::sin(simNow * 11.3f) + 0.12f * std::cos(simNow * 19.7f);
        float heldLightPow = (ps.boatIdx < 0 && !ps.diving && curH == "lentera") ? 2.95f
                           : (ps.boatIdx < 0 && !ps.diving && curH == "obor") ? torchFlick : 0.0f;
        Vec3 lightRef = Lerp({ps.x, ps.y, ps.z}, camTarget, 0.28f);
        world.FillPointLights(lightRef, ptLights, ptCols, &heldLightPos, heldLightPow,
                              &skills.fxLightPos, &skills.fxLightCol, skills.fxLightPower);
        float fogF = camUnderwater ? std::min(GetFogFar(), 26.0f) : GetFogFar();
        float fogN = camUnderwater ? 2.5f : fogF * 0.25f;
        Vec3 fogCol = camUnderwater ? uwCol : weather.horCol;
        float fogLim2 = (fogF + 14.0f) * (fogF + 14.0f);
        static const char* kPtsNames[12] = {"u_pts[0]","u_pts[1]","u_pts[2]","u_pts[3]","u_pts[4]","u_pts[5]","u_pts[6]","u_pts[7]","u_pts[8]","u_pts[9]","u_pts[10]","u_pts[11]"};
        static const char* kPtColNames[12] = {"u_ptCols[0]","u_ptCols[1]","u_ptCols[2]","u_ptCols[3]","u_ptCols[4]","u_ptCols[5]","u_ptCols[6]","u_ptCols[7]","u_ptCols[8]","u_ptCols[9]","u_ptCols[10]","u_ptCols[11]"};
        struct ObjDrawItem { Mat4 M; int variant; float dist2; };
        static std::vector<ObjDrawItem> buckets[9];

        auto drawWorldPass = [&](const Mat4& passVP, const Frustum& passFrustum, bool passShadows, float passAces, bool isRefl) {
            glEnable(GL_DEPTH_TEST);
            glCullFace(GL_BACK);
            glFrontFace(isRefl ? GL_CW : GL_CCW);

            // SkyDome, Stars & Overcast Sky Veil
            glDisable(GL_CULL_FACE);
            glDepthMask(GL_FALSE);
            glUseProgram(shaders.sky.prog);
            shaders.sky.SetM4("u_mvp", passVP * Mat4::TRS(camPos, Quat::Identity(), {210, 210, 210}));
            shaders.sky.SetV3("u_hor", weather.horCol);
            shaders.sky.SetV3("u_mid", weather.midCol);
            shaders.sky.SetV3("u_zen", weather.zenCol);
            shaders.sky.SetV3("u_sunDir", weather.sunDir);
            shaders.sky.SetV3("u_moonDir", weather.moonDir);
            shaders.sky.SetF1("u_sunset", weather.sunsetF);
            shaders.sky.SetF1("u_night", weather.nightF);
            shaders.sky.SetF1("u_glowK", weather.glowK);
            shaders.sky.SetF1("u_cloudCov", weather.cl);
            shaders.sky.SetF1("u_aces", passAces);
            objMeshes.skyDome.Draw();

            if (weather.nightF > 0.04f) {
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glUseProgram(shaders.unlit.prog);
                shaders.unlit.SetM4("u_mvp", passVP * Mat4::TRS(camPos, Quat::EulerDeg(0, gameT * 180.0f, 0), {205, 205, 205}));
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.white); shaders.unlit.SetI1("u_tex", 0);
                shaders.unlit.SetV4("u_tint", {1, 1, 1, weather.nightF * 0.9f});
                objMeshes.starPoints.Draw();
                glDisable(GL_BLEND);
            }
            if (weather.cl > 0.02f) {
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glUseProgram(shaders.overcast.prog);
                shaders.overcast.SetM4("u_mvp", passVP * Mat4::TRS(camPos, Quat::Identity(), {202, 202, 202}));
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

            // Terrain (frustum-culled chunks)
            glUseProgram(shaders.terrain.prog);
            shaders.terrain.SetM4("u_mvp", passVP);
            shaders.terrain.SetM4("u_lightVP", lightVP);
            shaders.terrain.SetV3("u_camPos", camPos);
            shaders.terrain.SetF1("u_useTex", gfx >= 1 ? 1.0f : 0.0f);
            shaders.terrain.SetF1("u_useShadow", passShadows ? 1.0f : 0.0f);
            shaders.terrain.SetF1("u_shSize", float(shadowRes));
            shaders.terrain.SetF1("u_aces", passAces);
            shaders.terrain.SetF1("u_reflClip", isRefl ? 1.0f : 0.0f);
            shaders.terrain.SetF1("u_time", simNow);
            shaders.terrain.SetF1("u_day", weather.dayLight);
            shaders.terrain.SetF1("u_wetDark", 1.0f - 0.3f * weather.wg);
            shaders.terrain.SetV3("u_sunDir", weather.sunDir);
            shaders.terrain.SetV3("u_sunCol", weather.sunCol);
            shaders.terrain.SetV3("u_ambCol", weather.ambCol);
            shaders.terrain.SetV3("u_hemiSky", weather.hemiSky);
            shaders.terrain.SetV3("u_hemiGnd", weather.hemiGnd);
            shaders.terrain.SetV3("u_fogCol", fogCol);
            shaders.terrain.SetF1("u_fogNear", fogN);
            shaders.terrain.SetF1("u_fogFar", fogF);
            for (int i = 0; i < 12; ++i) {
                shaders.terrain.SetV4(kPtsNames[i], ptLights[i]); shaders.terrain.SetV3(kPtColNames[i], ptCols[i]);
            }
            GLuint tTex[7] = {textures.grass, textures.rock, textures.sand, textures.snow, textures.macro, textures.water, passShadows ? shadowTex : textures.white};
            const char* tNames[7] = {"u_grass", "u_rock", "u_sand", "u_snow", "u_macro", "u_water", "u_shadowMap"};
            for (int i = 0; i < 7; ++i) {
                glActiveTexture(GL_TEXTURE0 + i);
                glBindTexture(GL_TEXTURE_2D, tTex[i]);
                shaders.terrain.SetI1(tNames[i], i);
            }
            for (const auto& kv : world.chunks) {
                float chX = kv.second.cx * float(World::ChunkSize) + 8.0f;
                float chZ = kv.second.cz * float(World::ChunkSize) + 8.0f;
                if (!passFrustum.SphereVisible({chX, 2.0f, chZ}, 22.0f)) continue;
                kv.second.mesh.Draw();
            }

            // Gather Frustum-Culled World Objects
            for (int b = 0; b < 9; ++b) buckets[b].clear();
            float grassMaxDist = (gfx >= 3) ? 26.0f : (gfx == 2) ? 20.0f : (gfx == 1) ? 14.0f : 10.0f;
            float grassLim2 = std::min(fogLim2 * 0.56f, grassMaxDist * grassMaxDist);
            for (const auto& kv : world.chunks) {
                float chX = kv.second.cx * float(World::ChunkSize) + 8.0f;
                float chZ = kv.second.cz * float(World::ChunkSize) + 8.0f;
                if (!passFrustum.SphereVisible({chX, 4.0f, chZ}, 24.0f)) continue;
                for (const auto& o : kv.second.objs) {
                    if (isRefl && o.type == ObjType::Grass) continue;
                    float d2 = (o.x - ps.x)*(o.x - ps.x) + (o.z - ps.z)*(o.z - ps.z);
                    if (d2 > fogLim2) continue;
                    if (o.type == ObjType::Grass && d2 > grassLim2) continue;
                    if (o.type == ObjType::Bush && d2 > 1764.0f) continue;
                    float rVis = (o.type == ObjType::Grass) ? 1.2f : (o.type == ObjType::Bush ? 2.0f : 6.0f);
                    if (!passFrustum.SphereVisible({o.x, o.y + rVis * 0.45f, o.z}, rVis)) continue;
                    buckets[int(o.type)].push_back({Mat4::TRS({o.x, o.y, o.z}, Quat::EulerDeg(0, o.rotY * kRad2Deg, o.shakeRot), {o.scale, o.scale, o.scale}), o.variant, d2});
                }
            }

            auto initObjFrame = [&]() {
                glUseProgram(shaders.object.prog);
                shaders.object.SetM4("u_vp", passVP);
                shaders.object.SetM4("u_lightVP", lightVP);
                shaders.object.SetV3("u_camPos", camPos);
                shaders.object.SetF1("u_useShadow", passShadows ? 1.0f : 0.0f);
                shaders.object.SetF1("u_shSize", float(shadowRes));
                shaders.object.SetF1("u_aces", passAces);
                shaders.object.SetF1("u_reflClip", isRefl ? 1.0f : 0.0f);
                shaders.object.SetV3("u_sunDir", weather.sunDir);
                shaders.object.SetV3("u_sunCol", weather.sunCol);
                shaders.object.SetV3("u_ambCol", weather.ambCol);
                shaders.object.SetV3("u_hemiSky", weather.hemiSky);
                shaders.object.SetV3("u_hemiGnd", weather.hemiGnd);
                shaders.object.SetV3("u_fogCol", fogCol);
                shaders.object.SetF1("u_fogNear", fogN);
                shaders.object.SetF1("u_fogFar", fogF);
                for (int i = 0; i < 12; ++i) {
                    shaders.object.SetV4(kPtsNames[i], ptLights[i]); shaders.object.SetV3(kPtColNames[i], ptCols[i]);
                }
                glActiveTexture(GL_TEXTURE1);
                glBindTexture(GL_TEXTURE_2D, passShadows ? shadowTex : textures.white);
                shaders.object.SetI1("u_shadowMap", 1);
                shaders.object.SetI1("u_tex", 0);
            };
            initObjFrame();

            GLuint boundObjTex = 0xFFFFFFFFu;
            Vec4 lastTint{-1,-1,-1,-1};
            Vec3 lastEmiss{-1,-1,-1};
            auto drawObjFast = [&](const GPUMesh& m, const Mat4& M, GLuint tex = 0, Vec4 tint = {1,1,1,1}, Vec3 emissive = {0,0,0}) {
                GLuint t = tex ? tex : textures.white;
                if (t != boundObjTex) {
                    boundObjTex = t;
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, t);
                    shaders.object.SetF1("u_hasTex", tex ? 1.0f : 0.0f);
                }
                if (tint.x != lastTint.x || tint.y != lastTint.y || tint.z != lastTint.z || tint.w != lastTint.w) {
                    lastTint = tint; shaders.object.SetV4("u_tint", tint);
                }
                if (emissive.x != lastEmiss.x || emissive.y != lastEmiss.y || emissive.z != lastEmiss.z) {
                    lastEmiss = emissive; shaders.object.SetV3("u_emissive", emissive);
                }
                shaders.object.SetM4("u_model", M);
                m.Draw();
            };

            for (const auto& it : buckets[int(ObjType::Tree)])       drawObjFast(objMeshes.trunkTree, it.M, textures.barkTree);
            for (const auto& it : buckets[int(ObjType::Birch)])      drawObjFast(objMeshes.trunkBirch, it.M, textures.barkBirch);
            for (const auto& it : buckets[int(ObjType::AutumnTree)]) drawObjFast(objMeshes.trunkAutumn, it.M, textures.barkAutumn);
            for (const auto& it : buckets[int(ObjType::Pine)])       drawObjFast(objMeshes.trunkPine, it.M, textures.barkPine);
            for (const auto& it : buckets[int(ObjType::Rock)])       drawObjFast(objMeshes.rock, it.M, textures.rock);
            for (const auto& it : buckets[int(ObjType::Ore)])        drawObjFast(objMeshes.ore, it.M, textures.rock);
            for (const auto& it : buckets[int(ObjType::Cactus)])     drawObjFast(objMeshes.cactus[it.variant % 3], it.M, 0);
            for (const auto& it : buckets[int(ObjType::Bush)]) {
                drawObjFast(objMeshes.bushWood, it.M, textures.barkTree);
                drawObjFast(objMeshes.bushBerries, it.M, 0);
            }

            auto initSkinnedFrame = [&]() {
                glUseProgram(shaders.skinnedObj.prog);
                shaders.skinnedObj.SetM4("u_vp", passVP);
                shaders.skinnedObj.SetM4("u_lightVP", lightVP);
                shaders.skinnedObj.SetV3("u_camPos", camPos);
                shaders.skinnedObj.SetF1("u_useShadow", passShadows ? 1.0f : 0.0f);
                shaders.skinnedObj.SetF1("u_shSize", float(shadowRes));
                shaders.skinnedObj.SetF1("u_aces", passAces);
                shaders.skinnedObj.SetF1("u_reflClip", isRefl ? 1.0f : 0.0f);
                shaders.skinnedObj.SetV3("u_sunDir", weather.sunDir);
                shaders.skinnedObj.SetV3("u_sunCol", weather.sunCol);
                shaders.skinnedObj.SetV3("u_ambCol", weather.ambCol);
                shaders.skinnedObj.SetV3("u_hemiSky", weather.hemiSky);
                shaders.skinnedObj.SetV3("u_hemiGnd", weather.hemiGnd);
                shaders.skinnedObj.SetV3("u_fogCol", fogCol);
                shaders.skinnedObj.SetF1("u_fogNear", fogN);
                shaders.skinnedObj.SetF1("u_fogFar", fogF);
                for (int i = 0; i < 12; ++i) {
                    shaders.skinnedObj.SetV4(kPtsNames[i], ptLights[i]); shaders.skinnedObj.SetV3(kPtColNames[i], ptCols[i]);
                }
                glActiveTexture(GL_TEXTURE1);
                glBindTexture(GL_TEXTURE_2D, passShadows ? shadowTex : textures.white);
                shaders.skinnedObj.SetI1("u_shadowMap", 1);
                shaders.skinnedObj.SetI1("u_tex", 0);
                shaders.skinnedObj.SetV3("u_emissive", {0, 0, 0});
            };
            bool skinnedBound = false;
            auto drawSkinnedFast = [&](const SkinnedGPUMesh& m, const Mat4& M, const Mat4* bones, GLuint tex, const Vec4& tint, bool ds, float alphaCut = 0.0f) {
                if (!skinnedBound) { initSkinnedFrame(); skinnedBound = true; }
                if (ds) glDisable(GL_CULL_FACE); else glEnable(GL_CULL_FACE);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, tex ? tex : textures.white);
                shaders.skinnedObj.SetF1("u_hasTex", tex ? 1.0f : 0.0f);
                shaders.skinnedObj.SetF1("u_alphaCut", alphaCut);
                shaders.skinnedObj.SetV4("u_tint", tint);
                shaders.skinnedObj.SetV3("u_emissive", {0, 0, 0});
                shaders.skinnedObj.SetM4("u_model", M);
                shaders.skinnedObj.SetM4Array("u_bones[0]", bones, 16);
                m.Draw();
                if (ds) glEnable(GL_CULL_FACE);
            };
            auto ensureObjProg = [&]() {
                if (skinnedBound) {
                    skinnedBound = false;
                    initObjFrame();
                    boundObjTex = 0xFFFFFFFFu; lastTint = {-1,-1,-1,-1}; lastEmiss = {-1,-1,-1};
                }
            };

            float entDt = (!isRefl && started && !ui.IsBusy() && !sleeping) ? dt : 0.0f;
            entities.RenderAll(passFrustum, entDt, simNow,
                [&](const GPUMesh& m, const Mat4& M, GLuint tex, const Vec4& tint) {
                    ensureObjProg();
                    drawObjFast(m, M, tex, tint);
                },
                [&](const SkinnedGPUMesh& m, const Mat4& M, const Mat4* bones, GLuint tex, const Vec4& tint, bool ds) {
                    drawSkinnedFast(m, M, bones, tex, tint, ds, 0.0f);
                });
            if (StoryModeNow()) {
                story.RenderAll(monsterBank, passFrustum, simNow, day, false,
                    [&](const Mat4& M, const Vec4& col, bool additive) {
                        if (skinnedBound) { skinnedBound = false; boundObjTex = 0xFFFFFFFFu; }
                        glEnable(GL_BLEND);
                        glBlendFunc(GL_SRC_ALPHA, additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
                        glUseProgram(shaders.unlit.prog);
                        glActiveTexture(GL_TEXTURE0);
                        glBindTexture(GL_TEXTURE_2D, textures.white);
                        shaders.unlit.SetI1("u_tex", 0);
                        shaders.unlit.SetM4("u_mvp", passVP * M);
                        shaders.unlit.SetV4("u_tint", col);
                        objMeshes.unitCube.Draw();
                        glDisable(GL_BLEND);
                    },
                    [&](GLuint vao, GLsizei cnt, GLuint tex, const Mat4& M, const Mat4* bones, int boneCnt, const Vec4& tint, const Vec3& em) {
                        if (!skinnedBound) { initSkinnedFrame(); skinnedBound = true; }
                        glDisable(GL_CULL_FACE);
                        glActiveTexture(GL_TEXTURE0);
                        glBindTexture(GL_TEXTURE_2D, tex ? tex : textures.white);
                        shaders.skinnedObj.SetF1("u_hasTex", tex ? 1.0f : 0.0f);
                        shaders.skinnedObj.SetF1("u_alphaCut", 0.0f);
                        shaders.skinnedObj.SetV4("u_tint", tint);
                        shaders.skinnedObj.SetV3("u_emissive", em);
                        shaders.skinnedObj.SetM4("u_model", M);
                        shaders.skinnedObj.SetM4Array("u_bones[0]", bones, std::min(46, std::max(1, boneCnt)));
                        glBindVertexArray(vao);
                        glDrawElements(GL_TRIANGLES, cnt, GL_UNSIGNED_INT, nullptr);
                        glBindVertexArray(0);
                        glEnable(GL_CULL_FACE);
                    });
                shaders.skinnedObj.SetV3("u_emissive", {0, 0, 0});
            }
            ensureObjProg();

            for (const auto& p : world.placed) {
                if (!passFrustum.SphereVisible({p.x, p.y + 1.0f, p.z}, World::IsBoat(p.id) ? 7.5f : 3.5f)) continue;
                if (p.id == "perahu") {
                    Mat4 M = Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(p.bs.pitch * kRad2Deg, p.ry * kRad2Deg, p.bs.roll * kRad2Deg), {1,1,1});
                    glDisable(GL_CULL_FACE);
                    drawObjFast(objMeshes.boatHull, M, textures.plank);
                    if (p.hasCargo) drawObjFast(objMeshes.boatCargo, World::CargoMatrix(p), textures.plank);
                    glEnable(GL_CULL_FACE);
                    float wDeg = (&p - world.placed.data() == ps.boatIdx) ? -Clamp(boats.wheelAngle / 2.4f, -1.0f, 1.0f) * 52.0f : 0;
                    Mat4 WM = M * Mat4::TRS({0, 1.78f, -0.78f}, Quat::EulerDeg(-15, 0, wDeg), {1,1,1});
                    drawObjFast(objMeshes.boatWheel, WM, 0);
                } else if (p.id == "kapal_camp") {
                    Mat4 M = Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(p.bs.pitch * kRad2Deg, p.ry * kRad2Deg, p.bs.roll * kRad2Deg), {1,1,1});
                    glDisable(GL_CULL_FACE);
                    drawObjFast(objMeshes.boatCampHull, M, textures.plank);
                    if (p.hasCargo) drawObjFast(objMeshes.boatCargo, World::CargoMatrix(p), textures.plank);
                    glEnable(GL_CULL_FACE);
                    drawObjFast(objMeshes.boatCampBench, M, textures.craftTableTop);
                    float wDeg = (&p - world.placed.data() == ps.boatIdx) ? -Clamp(boats.wheelAngle / 2.4f, -1.0f, 1.0f) * 52.0f : 0;
                    Mat4 WM = M * Mat4::TRS({0, 1.78f, 1.75f}, Quat::EulerDeg(-15, 0, wDeg), {1,1,1});
                    drawObjFast(objMeshes.boatWheel, WM, 0);
                } else if (p.id == "tenda") {
                    glDisable(GL_CULL_FACE);
                    const auto* tm = userModels.GetStatic("tenda");
                    drawObjFast(tm ? tm->mesh : objMeshes.tentMesh, Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(0, p.ry * kRad2Deg, 0), {1,1,1}), 0);
                    glEnable(GL_CULL_FACE);
                } else if (p.id == "meja_kerja") {
                    drawObjFast(objMeshes.craftTable, Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(0, p.ry * kRad2Deg, 0), {1,1,1}), textures.craftTableTop);
                } else if (p.id == "obor") {
                    Mat4 TM = Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(p.bs.pitch * kRad2Deg, 0, p.bs.roll * kRad2Deg), {1,1,1});
                    drawObjFast(objMeshes.torchBody, TM, textures.barkTree, {1,1,1,1}, p.isOut ? Vec3{0,0,0} : Vec3{0.58f, 0.22f, 0.04f});
                } else if (p.id == "lentera") {
                    glDisable(GL_CULL_FACE);
                    Mat4 LM = Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(p.bs.pitch * kRad2Deg, p.ry * kRad2Deg, p.bs.roll * kRad2Deg), {1,1,1});
                    drawObjFast(objMeshes.lanternMesh, LM, 0, {1,1,1,1}, {0.68f, 0.46f, 0.14f});
                    glEnable(GL_CULL_FACE);
                } else if (p.id == "api") {
                    drawObjFast(objMeshes.fireLogs, Mat4::TRS({p.x, p.y, p.z}, Quat::Identity(), {1,1,1}), textures.barkTree);
                }
            }
            if (!isRefl) {
                for (const auto& a : world.arrows) {
                    Vec3 fd = a.dir.LenSq() > 0.001f ? a.dir : a.vel;
                    float spdH = std::max(0.01f, std::hypot(fd.x, fd.z));
                    float ayaw = std::atan2(fd.x, fd.z);
                    float apitchUp = std::atan2(fd.y, spdH);
                    Quat aq = Quat::AxisAngle({0, 1, 0}, ayaw) * Quat::AxisAngle({1, 0, 0}, -apitchUp);
                    drawObjFast(objMeshes.arrowMesh, Mat4::TRS(a.pos, aq, {1,1,1}));
                }
            }

            {
                bool isFpsRender = (!isRefl) && FirstPersonNow() && started;
                int gIdx = 0;
                const Mat4* activeSkinMats = isFpsRender ? boy.fpsSkinMats : boy.skinMats;
                if (boy.playerModels[gIdx].valid) {
                    DrawSkinnedCharacterAndArmor(gIdx, activeSkinMats, isFpsRender, drawSkinnedFast);
                } else {
                    bool hasHelm  = !inv.armor[0].empty() && userModels.GetArmor(gIdx, inv.armor[0].id);
                    bool hasVest  = !inv.armor[1].empty() && userModels.GetArmor(gIdx, inv.armor[1].id);
                    bool hasPants = !inv.armor[2].empty() && userModels.GetArmor(gIdx, inv.armor[2].id);
                    bool hasBoots = !inv.armor[3].empty() && userModels.GetArmor(gIdx, inv.armor[3].id);
                    if (!hasVest)               drawObjFast(boy.hipsM,    boy.boneWorld[B_HIPS]);
                    if (!hasVest)               drawObjFast(boy.torsoM,   boy.boneWorld[B_SPINE]);
                    if (!isFpsRender && !hasHelm) drawObjFast(boy.headM,  boy.boneWorld[B_HEAD]);
                    if (!hasVest) {
                        drawObjFast(boy.upArmM,   boy.boneWorld[B_ARM_L]);
                        drawObjFast(boy.foreArmM, boy.boneWorld[B_FORE_L]);
                        drawObjFast(boy.upArmM,   boy.boneWorld[B_ARM_R]);
                        drawObjFast(boy.foreArmM, boy.boneWorld[B_FORE_R]);
                    }
                    drawObjFast(boy.handM, boy.handLWorld);
                    drawObjFast(boy.handM, boy.handRWorld);
                    if (!hasPants) {
                        drawObjFast(boy.thighM, boy.boneWorld[B_LEG_L]);
                        drawObjFast(boy.shinM,  boy.boneWorld[B_KNEE_L]);
                        drawObjFast(boy.thighM, boy.boneWorld[B_LEG_R]);
                        drawObjFast(boy.shinM,  boy.boneWorld[B_KNEE_R]);
                    }
                    if (!hasBoots) {
                        drawObjFast(boy.footM, boy.boneWorld[B_FOOT_L]);
                        drawObjFast(boy.footM, boy.boneWorld[B_FOOT_R]);
                    }
                    for (int a = 0; a < 4; ++a) {
                        if (isFpsRender && a == 0) continue;
                        if (inv.armor[a].empty()) continue;
                        if (const auto* am = userModels.GetArmor(gIdx, inv.armor[a].id)) {
                            drawSkinnedFast(am->mesh, boy.rootWorld, activeSkinMats, am->tex, {1,1,1,1}, true, 0.0f);
                        }
                    }
                }
                ensureObjProg();

                std::string hKey = (boy.heldId == "pedangB") ? "pedang" : boy.heldId;
                Vec3 hEm{0, 0, 0};
                if (boy.heldId == "pedang" || boy.heldId == "pedangB") hEm = {0.52f, 0.16f, 0.02f};
                else if (boy.heldId == "kapak" && gfx >= 2) hEm = {0.04f, 0.28f, 0.09f};
                if (const auto* umHeld = userModels.GetStatic(hKey)) {
                    Vec4 hTint = (boy.heldId == "pedang") ? Vec4{0.78f, 0.82f, 0.90f, 1.0f} : Vec4{1, 1, 1, 1};
                    drawObjFast(umHeld->mesh, boy.handRWorld, umHeld->tex, hTint, hEm);
                } else if (boy.heldId == "busur" && boy.heldMesh.vao) {
                    Mat4 BowM = boy.handLWorld * Mat4::TRS({0, -0.02f, 0.02f}, Quat::EulerDeg(90, 0, 0), {1,1,1});
                    drawObjFast(boy.heldMesh, BowM, 0, {1,1,1,1}, hEm);
                    Vec3 tipTop = BowM.TransformPoint({0,  0.43f, -0.12f});
                    Vec3 tipBot = BowM.TransformPoint({0, -0.43f, -0.12f});
                    bool drawing = (boy.bowAimBlend > 0.12f && bowDrawing && !isRefl);
                    Vec3 strMid = drawing ? boy.handRWorld.TransformPoint({0, -0.04f, 0.01f}) : BowM.TransformPoint({0, 0.0f, -0.12f});
                    auto drawSeg = [&](const Vec3& a, const Vec3& b) {
                        Vec3 d = b - a; float L = d.Len();
                        if (L < 0.005f) return;
                        Vec3 u = d * (1.0f / L);
                        Vec3 ax = Cross({0, 1, 0}, u);
                        float dotY = Clamp(u.y, -1.0f, 1.0f);
                        Quat q = (ax.LenSq() < 1e-6f) ? (dotY < 0 ? Quat::AxisAngle({1,0,0}, kPi) : Quat::Identity())
                                                      : Quat::AxisAngle(ax, std::acos(dotY));
                        drawObjFast(objMeshes.bowStringSeg, Mat4::TRS(a, q, {1.0f, L, 1.0f}));
                    };
                    drawSeg(tipTop, strMid);
                    drawSeg(tipBot, strMid);
                    if (drawing && (ps.creative || inv.Count("anak_panah") > 0)) {
                        Vec3 gripAim = BowM.TransformPoint({0, 0.02f, 0.03f});
                        Vec3 ad = (gripAim - strMid).Normalized();
                        float spdH = std::max(0.01f, std::hypot(ad.x, ad.z));
                        Quat aq = Quat::AxisAngle({0, 1, 0}, std::atan2(ad.x, ad.z)) *
                                  Quat::AxisAngle({1, 0, 0}, -std::atan2(ad.y, spdH));
                        drawObjFast(objMeshes.arrowMesh, Mat4::TRS(strMid + ad * 0.34f, aq, {1,1,1}));
                    }
                } else if (boy.heldMesh.vao) {
                    drawObjFast(boy.heldMesh, boy.handRWorld, 0, {1,1,1,1}, hEm);
                } else if (!fishing.rodVisible && boy.heldId.rfind("pancing", 0) == 0) {
                    if (const auto* rodM = userModels.GetStatic("pancing")) {
                        drawObjFast(rodM->mesh, boy.handRWorld * Mat4::TRS({0,0,0}, Quat::EulerDeg(65, 0, 0), {1,1,1}), rodM->tex);
                    }
                }
            }

            if (!isRefl) {
                for (const auto& e : entities.list) {
                    if (e.dead || (!e.leashed && !e.hitched) || !e.ropeInit) continue;
                    ObjectMeshBank::BuildContinuousRope(e.ropePos, WorldEntity::kRopeNodes, 0.024f, objMeshes.dynRope);
                    drawObjFast(objMeshes.dynRope, Mat4::Identity());
                }
                if (fishing.rodVisible) {
                    Mat4 RM = boy.handRWorld * Mat4::TRS({0,0,0}, Quat::EulerDeg(65, 0, 0), {1,1,1});
                    Vec3 tip = RM.TransformPoint({0, 1.98f, 0});
                    fishing.UpdateLineAndCamera(tip, camPos, camTarget, ps, world, 0);
                    if (const auto* rodM = userModels.GetStatic("pancing")) {
                        drawObjFast(rodM->mesh, RM, rodM->tex);
                    } else {
                        drawObjFast(fishing.rodSegMesh, boy.handRWorld * Mat4::TRS({0,0,0}, Quat::EulerDeg(65, 0, 0), {0.03f, 2.0f, 0.03f}));
                    }
                }
                if (fishing.bobVisible) {
                    drawObjFast(fishing.bobberMesh, Mat4::TRS(fishing.bobPos, Quat::Identity(), {1,1,1}));
                }
                if (fishing.fishVisible) {
                    Mat4 FM = Mat4::TRS(fishing.fishPos, Quat::EulerDeg(fishing.fishRotDeg.x, fishing.fishRotDeg.y, fishing.fishRotDeg.z), {1,1,1});
                    drawObjFast(fishing.fishBodyMesh, FM);
                    drawObjFast(fishing.fishTailMesh, FM * Mat4::TRS({0,0,-0.25f}, Quat::EulerDeg(0, fishing.tailYawDeg, 0), {1,1,1}));
                }
                if (fishing.grillActive) {
                    Mat4 GM = Mat4::TRS(fishing.grillPos, Quat::EulerDeg(0, fishing.grillBaseYaw, 0), {1,1,1});
                    drawObjFast(fishing.spitPostMesh, GM * Mat4::TRS({0,0,0.42f}, Quat::Identity(), {1,1,1}));
                    drawObjFast(fishing.spitPostMesh, GM * Mat4::TRS({0,0,-0.42f}, Quat::Identity(), {1,1,1}));
                    Mat4 SpitM = GM * Mat4::TRS({0,0,0}, Quat::EulerDeg(0,0,fishing.grillRot), {1,1,1});
                    drawObjFast(fishing.spitStickMesh, SpitM);
                    drawObjFast(fishing.fishBodyMesh, SpitM, 0, fishing.grillTint, fishing.grillEmissive);
                }
            }

            // Foliage Pass
            glDisable(GL_CULL_FACE);
            glUseProgram(shaders.foliage.prog);
            shaders.foliage.SetM4("u_vp", passVP);
            shaders.foliage.SetM4("u_lightVP", lightVP);
            shaders.foliage.SetV3("u_camPos", camPos);
            shaders.foliage.SetF1("u_windAmp", gfx >= 2 ? (1.0f + 1.8f * weather.wind) : 0.0f);
            shaders.foliage.SetF1("u_windTime", simNow);
            shaders.foliage.SetF1("u_useShadow", passShadows ? 1.0f : 0.0f);
            shaders.foliage.SetF1("u_shSize", float(shadowRes));
            shaders.foliage.SetF1("u_aces", passAces);
            shaders.foliage.SetF1("u_reflClip", isRefl ? 1.0f : 0.0f);
            shaders.foliage.SetV3("u_sunDir", weather.sunDir);
            shaders.foliage.SetV3("u_sunCol", weather.sunCol);
            shaders.foliage.SetV3("u_ambCol", weather.ambCol);
            shaders.foliage.SetV3("u_hemiSky", weather.hemiSky);
            shaders.foliage.SetV3("u_hemiGnd", weather.hemiGnd);
            shaders.foliage.SetV3("u_fogCol", fogCol);
            shaders.foliage.SetF1("u_fogNear", fogN);
            shaders.foliage.SetF1("u_fogFar", fogF);
            for (int i = 0; i < 12; ++i) {
                shaders.foliage.SetV4(kPtsNames[i], ptLights[i]); shaders.foliage.SetV3(kPtColNames[i], ptCols[i]);
            }
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, passShadows ? shadowTex : textures.white);
            shaders.foliage.SetI1("u_shadowMap", 1);
            glActiveTexture(GL_TEXTURE0);
            shaders.foliage.SetI1("u_tex", 0);

            if (!buckets[int(ObjType::Tree)].empty() || !buckets[int(ObjType::Birch)].empty() || !buckets[int(ObjType::AutumnTree)].empty()) {
                glBindTexture(GL_TEXTURE_2D, textures.leaf);
                shaders.foliage.SetF1("u_hasTex", 1.0f); shaders.foliage.SetF1("u_swayHeight", 6.5f);
                for (const auto& it : buckets[int(ObjType::Tree)])       { shaders.foliage.SetM4("u_model", it.M); objMeshes.crownTree.Draw(); }
                for (const auto& it : buckets[int(ObjType::Birch)])      { shaders.foliage.SetM4("u_model", it.M); objMeshes.crownBirch.Draw(); }
                for (const auto& it : buckets[int(ObjType::AutumnTree)]) { shaders.foliage.SetM4("u_model", it.M); objMeshes.crownAutumn.Draw(); }
            }
            if (!buckets[int(ObjType::Pine)].empty()) {
                glBindTexture(GL_TEXTURE_2D, textures.needle);
                shaders.foliage.SetF1("u_hasTex", 1.0f); shaders.foliage.SetF1("u_swayHeight", 7.0f);
                for (const auto& it : buckets[int(ObjType::Pine)]) { shaders.foliage.SetM4("u_model", it.M); objMeshes.crownPine.Draw(); }
            }
            if (!buckets[int(ObjType::Bush)].empty()) {
                glBindTexture(GL_TEXTURE_2D, textures.bushLeaf);
                shaders.foliage.SetF1("u_hasTex", 1.0f); shaders.foliage.SetF1("u_swayHeight", 1.3f);
                for (const auto& it : buckets[int(ObjType::Bush)]) { shaders.foliage.SetM4("u_model", it.M); objMeshes.bushLeaves.Draw(); }
            }
            if (!isRefl && !buckets[int(ObjType::Grass)].empty()) {
                glBindTexture(GL_TEXTURE_2D, textures.white);
                shaders.foliage.SetF1("u_hasTex", 0.0f); shaders.foliage.SetF1("u_swayHeight", 1.0f);
                for (const auto& it : buckets[int(ObjType::Grass)]) { shaders.foliage.SetM4("u_model", it.M); objMeshes.grassMesh.Draw(); }
            }

            if (!isRefl) {
                for (const auto& f : world.falling) {
                    Quat fallQ = Quat::AxisAngle({f.dir.y, 0, -f.dir.x}, f.angle) * Quat::EulerDeg(0, f.yaw, 0);
                    Mat4 M = Mat4::TRS({f.pos.x, f.pos.y - (f.rest > 1.2f ? (f.rest - 1.2f)*0.6f : 0), f.pos.z}, fallQ, {f.scale, f.scale, f.scale});
                    glEnable(GL_CULL_FACE);
                    initObjFrame(); boundObjTex = 0xFFFFFFFFu; lastTint = {-1,-1,-1,-1}; lastEmiss = {-1,-1,-1};
                    GLuint bt = f.type == ObjType::Pine ? textures.barkPine : f.type == ObjType::Birch ? textures.barkBirch : f.type == ObjType::AutumnTree ? textures.barkAutumn : textures.barkTree;
                    if (f.type == ObjType::Pine) drawObjFast(objMeshes.trunkPine, M, bt);
                    else if (f.type == ObjType::Birch) drawObjFast(objMeshes.trunkBirch, M, bt);
                    else if (f.type == ObjType::AutumnTree) drawObjFast(objMeshes.trunkAutumn, M, bt);
                    else drawObjFast(objMeshes.trunkTree, M, bt);

                    glDisable(GL_CULL_FACE);
                    glUseProgram(shaders.foliage.prog);
                    shaders.foliage.SetM4("u_model", M);
                    shaders.foliage.SetF1("u_hasTex", 1.0f); shaders.foliage.SetF1("u_swayHeight", 6.5f);
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, f.type == ObjType::Pine ? textures.needle : textures.leaf);
                    if (f.type == ObjType::Pine) objMeshes.crownPine.Draw();
                    else if (f.type == ObjType::Birch) objMeshes.crownBirch.Draw();
                    else if (f.type == ObjType::AutumnTree) objMeshes.crownAutumn.Draw();
                    else objMeshes.crownTree.Draw();
                }
            }
            glEnable(GL_CULL_FACE);

            if (settings.cloud) {
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glUseProgram(shaders.unlit.prog);
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.white); shaders.unlit.SetI1("u_tex", 0);
                shaders.unlit.SetV4("u_tint", {weather.cloudCol.x, weather.cloudCol.y, weather.cloudCol.z, 0.90f});
                float cS = 1.0f + 0.6f * weather.cl, cY = 1.0f + 0.5f * weather.cl;
                for (const auto& c : weather.clouds) {
                    shaders.unlit.SetM4("u_mvp", passVP * Mat4::TRS(c.pos, Quat::Identity(), {c.scale.x * cS, c.scale.y * cY, c.scale.z * cS}));
                    objMeshes.cloudCluster.Draw();
                }
                glDisable(GL_BLEND);
            }
            if (isRefl) glFrontFace(GL_CCW);
        };

        // 1b. Planar Mirror Water Reflection Pass (High & Ultra, while camera above waterline)
        int targetReflW = (gfx >= 3) ? 640 : 448, targetReflH = (gfx >= 3) ? 360 : 252;
        if (hasReflFbo && (reflW != targetReflW || reflH != targetReflH)) BuildReflFBO(targetReflW, targetReflH);
        bool reflReady = false;
        if (gfx >= 2 && hasReflFbo && !camUnderwater && camPos.y > -0.34f) {
            Mat4 reflVP = vp * Mat4::ReflectY(-0.35f);
            Frustum reflFrustum = Frustum::FromVP(reflVP);
            glBindFramebuffer(GL_FRAMEBUFFER, reflFbo);
            glViewport(0, 0, reflW, reflH);
            glClearColor(weather.horCol.x, weather.horCol.y, weather.horCol.z, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            drawWorldPass(reflVP, reflFrustum, false, 0.0f, true);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            reflReady = true;
        }

        // 2. Main Camera Pass
        glViewport(0, 0, winW, winH);
        glClearColor(clearCol.x, clearCol.y, clearCol.z, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        drawWorldPass(vp, frustum, useShadows, useAces, false);

        // Helper for post-water transparent overlays (Glass & Placement Ghost)
        auto bindTransObj = [&]() {
            glUseProgram(shaders.object.prog);
            shaders.object.SetM4("u_vp", vp);
            shaders.object.SetM4("u_lightVP", lightVP);
            shaders.object.SetV3("u_camPos", camPos);
            shaders.object.SetF1("u_useShadow", useShadows ? 1.0f : 0.0f);
            shaders.object.SetF1("u_shSize", float(shadowRes));
            shaders.object.SetF1("u_aces", useAces);
            shaders.object.SetF1("u_reflClip", 0.0f);
            shaders.object.SetV3("u_sunDir", weather.sunDir);
            shaders.object.SetV3("u_sunCol", weather.sunCol);
            shaders.object.SetV3("u_ambCol", weather.ambCol);
            shaders.object.SetV3("u_hemiSky", weather.hemiSky);
            shaders.object.SetV3("u_hemiGnd", weather.hemiGnd);
            shaders.object.SetV3("u_fogCol", fogCol);
            shaders.object.SetF1("u_fogNear", fogN);
            shaders.object.SetF1("u_fogFar", fogF);
            for (int i = 0; i < 12; ++i) {
                shaders.object.SetV4(kPtsNames[i], ptLights[i]); shaders.object.SetV3(kPtColNames[i], ptCols[i]);
            }
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, useShadows ? shadowTex : textures.white);
            shaders.object.SetI1("u_shadowMap", 1);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, textures.white);
            shaders.object.SetI1("u_tex", 0);
            shaders.object.SetF1("u_hasTex", 0.0f);
            shaders.object.SetV3("u_emissive", {0, 0, 0});
        };

        // Water (shoreline wave damping + up to 4 boat hull exclusions + Kelvin V-wake + rings!)
        water.UpdateDepthMap(camPos.x, camPos.z, seed);
        WaterSystem::BoatShaderInfo boatArr[4];
        int boatCnt = 0;
        {
            struct CandB { float d2; const PlacedObj* b; };
            std::vector<CandB> bList;
            for (const auto& p : world.placed) {
                if (World::IsBoat(p.id)) bList.push_back({(p.x - ps.x)*(p.x - ps.x) + (p.z - ps.z)*(p.z - ps.z), &p});
            }
            std::sort(bList.begin(), bList.end(), [](const CandB& a, const CandB& b) { return a.d2 < b.d2; });
            for (size_t i = 0; i < bList.size() && i < 4; ++i) {
                const PlacedObj* b = bList[i].b;
                boatArr[boatCnt++] = {{b->x, b->z, b->ry, 1.0f}, {b->y, b->bs.pitch, b->bs.roll}};
            }
        }
        water.Render(shaders, textures, vp, camPos, {ps.x, ps.y, ps.z}, weather.sunDir, weather.sunCol,
                     fogCol, weather.zenCol, fogCol, fogN, fogF, weather.dayLight, gfx, boats.waveTime,
                     boatArr, boatCnt, lightVP, shadowTex, shadowRes, useShadows, reflTex, winW, winH, reflReady);

        // Transparent Glass, Campfire Ground Glow, Flames, Drops, Water Spray, Rain & Lightning
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);

        // Cabin windows (translucent glass) & Placement ghost preview
        bindTransObj();
        for (const auto& p : world.placed) {
            if (p.id == "perahu" || p.id == "kapal_camp") {
                Mat4 M = Mat4::TRS({p.x, p.y, p.z}, Quat::EulerDeg(p.bs.pitch * kRad2Deg, p.ry * kRad2Deg, p.bs.roll * kRad2Deg), {1,1,1});
                shaders.object.SetV4("u_tint", {1, 1, 1, 1});
                shaders.object.SetM4("u_model", M);
                (p.id == "kapal_camp" ? objMeshes.boatCampGlass : objMeshes.boatGlass).Draw();
            }
        }
        if (!world.ghostId.empty()) {
            Vec4 gc = world.ghostValid ? Vec4{0.3f, 1.0f, 0.4f, 0.45f} : Vec4{1.0f, 0.3f, 0.3f, 0.45f};
            Mat4 GM = Mat4::TRS(world.ghostPos, Quat::EulerDeg(0, world.ghostRotY * kRad2Deg, 0), {1,1,1});
            const auto* tmG = (world.ghostId == "tenda") ? userModels.GetStatic("tenda") : nullptr;
            const GPUMesh& gm = (world.ghostId == "tenda") ? (tmG ? tmG->mesh : objMeshes.tentMesh)
                              : (world.ghostId == "perahu") ? objMeshes.boatHull
                              : (world.ghostId == "kapal_camp") ? objMeshes.boatCampHull
                              : (world.ghostId == "kargo_kapal") ? objMeshes.boatCargo
                              : (world.ghostId == "meja_kerja") ? objMeshes.craftTable
                              : (world.ghostId == "lentera") ? objMeshes.lanternMesh
                              : (world.ghostId == "api") ? objMeshes.fireLogs : objMeshes.torchBody;
            shaders.object.SetV4("u_tint", gc);
            shaders.object.SetM4("u_model", GM);
            gm.Draw();
        }

        Vec3 camRight = Cross({0, 1, 0}, (camTarget - camPos).Normalized()).Normalized();
        Quat bQuat = Quat::EulerDeg(0, std::atan2(camPos.x - ps.x, camPos.z - ps.z) * kRad2Deg + 180.0f, 0);

        // Additive Warm Ground Glow & Billowing Multi-Layer Flames
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glUseProgram(shaders.unlit.prog);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.fireGlow); shaders.unlit.SetI1("u_tex", 0);
        for (const auto& p : world.placed) {
            bool isLantern = (p.id == "lentera");
            if (!isLantern && p.isOut) continue;
            if (p.id == "api" || p.id == "kapal_camp") {
                Vec3 fp = World::FireWorldPos(p);
                float glowA = (0.28f + 0.62f * (1.0f - weather.dayLight)) * Clamp01(p.fuel * 3.0f);
                shaders.unlit.SetM4("u_mvp", vp * Mat4::Translate(fp));
                shaders.unlit.SetV4("u_tint", {1, 0.65f, 0.28f, glowA});
                objMeshes.fireGlowDisc.Draw();
            } else if (p.id == "obor" || isLantern) {
                float glowA = (0.22f + 0.55f * (1.0f - weather.dayLight)) * (isLantern ? 1.0f : 0.85f);
                shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS({p.x, p.y + 0.04f, p.z}, Quat::Identity(), {0.55f, 1.0f, 0.55f}));
                shaders.unlit.SetV4("u_tint", isLantern ? Vec4{1.0f, 0.80f, 0.36f, glowA} : Vec4{1.0f, 0.66f, 0.26f, glowA});
                objMeshes.fireGlowDisc.Draw();
            }
        }

        glUseProgram(shaders.flame.prog);
        shaders.flame.SetM4("u_vp", vp);
        shaders.flame.SetV3("u_camRight", camRight);
        shaders.flame.SetV3("u_up", {0, 1, 0});
        shaders.flame.SetF1("u_style", 0.0f);
        shaders.flame.SetF1("u_time", simNow);
        for (const auto& p : world.placed) {
            if (p.isOut) continue;
            if (p.id == "api" || p.id == "kapal_camp") {
                Vec3 fp = World::FireWorldPos(p);
                float fk = (0.45f + 0.55f * std::min(1.0f, p.fuel * 3.0f)) * (1.0f - 0.45f * Clamp01(p.dw));
                float sc = (0.85f + 0.2f * std::sin(simNow * 14 + p.x)) * fk * (p.id == "kapal_camp" ? 0.84f : 1.0f);
                float layers[4][4] = {{0,0,0.95f,1.45f}, {0.13f,0.10f,0.60f,1.02f}, {-0.12f,-0.13f,0.52f,0.90f}, {0,0,0.38f,0.72f}};
                float seeds[4] = {1.3f, 4.7f, 8.1f, 11.9f};
                for (int l = 0; l < 4; ++l) {
                    shaders.flame.SetV3("u_origin", {fp.x + layers[l][0], fp.y + 0.14f, fp.z + layers[l][1]});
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
            } else if (p.id == "lentera") {
                shaders.flame.SetV3("u_origin", {p.x, p.y + 0.25f, p.z});
                shaders.flame.SetF1("u_width", 0.16f); shaders.flame.SetF1("u_height", 0.26f);
                shaders.flame.SetF1("u_seed", p.x * 0.9f); shaders.flame.SetF1("u_intensity", 1.15f);
                objMeshes.flameQuad.Draw();
            }
        }
        if (boy.heldHasFlame && ps.boatIdx < 0) {
            Vec3 fp = boy.handRWorld.TransformPoint(boy.heldId == "lentera" ? Vec3{0, -0.14f, 0.24f} : Vec3{0, 0.06f, 0.45f});
            shaders.flame.SetV3("u_origin", fp);
            shaders.flame.SetF1("u_width", boy.heldId == "lentera" ? 0.15f : 0.24f);
            shaders.flame.SetF1("u_height", boy.heldId == "lentera" ? 0.24f : 0.42f);
            shaders.flame.SetF1("u_seed", 3.1f); shaders.flame.SetF1("u_intensity", 1.1f);
            objMeshes.flameQuad.Draw();
        }
        // Realistic Fire Plumes along Held Sword Blade
        if ((boy.heldId == "pedang" || boy.heldId == "pedangB") && ps.boatIdx < 0) {
            float flare = (boy.swingT > 0.0f) ? 1.32f : 1.0f;
            static constexpr float bz[6] = {0.28f, 0.43f, 0.58f, 0.73f, 0.88f, 1.03f};
            for (int k = 0; k < 6; ++k) {
                float u = k / 5.0f;
                Vec3 fp = boy.handRWorld.TransformPoint({0, 0, bz[k]});
                shaders.flame.SetV3("u_origin", fp - Vec3{0, 0.04f, 0});
                shaders.flame.SetF1("u_width", Lerp(0.22f, 0.13f, u) * flare);
                shaders.flame.SetF1("u_height", Lerp(0.36f, 0.22f, u) * flare);
                shaders.flame.SetF1("u_seed", 4.1f + k * 2.7f);
                shaders.flame.SetF1("u_intensity", 1.25f * flare);
                objMeshes.flameQuad.Draw();
            }
        }
        // Emerald Green Blade-Edge Aura on Held Axe (High & Ultra!)
        if (boy.heldId == "kapak" && gfx >= 2 && ps.boatIdx < 0) {
            Vec3 edgeDir = (boy.handRWorld.TransformPoint({0, -1, 0}) - boy.handRWorld.TransformPoint({0, 0, 0})).Normalized();
            Vec3 auraUp = (edgeDir * 0.58f + Vec3{0, 0.82f, 0}).Normalized();
            shaders.flame.SetV3("u_up", auraUp);
            shaders.flame.SetF1("u_style", 1.0f);
            float pulse = 0.94f + 0.14f * std::sin(simNow * 7.5f);
            static const Vec3 edgePts[4] = {{0, -0.17f, 0.49f}, {0, -0.20f, 0.58f}, {0, -0.21f, 0.67f}, {0, -0.18f, 0.76f}};
            for (int k = 0; k < 4; ++k) {
                Vec3 ep = boy.handRWorld.TransformPoint(edgePts[k]);
                shaders.flame.SetV3("u_origin", ep - auraUp * 0.055f);
                shaders.flame.SetF1("u_width", 0.14f * pulse);
                shaders.flame.SetF1("u_height", 0.22f * pulse);
                shaders.flame.SetF1("u_seed", 9.3f + k * 3.1f);
                shaders.flame.SetF1("u_intensity", 1.18f);
                objMeshes.flameQuad.Draw();
            }
            shaders.flame.SetV3("u_up", {0, 1, 0});
            shaders.flame.SetF1("u_style", 0.0f);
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
            if (!d.active || !frustum.SphereVisible(d.pos, 0.5f)) continue;
            float f = Clamp01(1.0f - d.age / d.life);
            float al = std::min(1.0f, f * 2.5f) * 0.92f;
            shaders.splashDrop.SetM4("u_mvp", vp * Mat4::TRS(d.pos, bQuat, {d.size * 2.2f, d.size * 2.2f, 1.0f}));
            shaders.splashDrop.SetV4("u_tint", d.bubble ? Vec4{0.84f, 0.97f, 1.0f, al * 0.9f} : Vec4{1, 1, 1, al});
            objMeshes.dropQuad.Draw();
        }

        glUseProgram(shaders.unlit.prog);
        shaders.unlit.SetI1("u_tex", 0);
        // Item Drops
        shaders.unlit.SetV4("u_tint", {1, 1, 1, 1});
        for (const auto& d : world.drops) {
            if (!frustum.SphereVisible(d.pos, 0.8f)) continue;
            float bob = std::sin(simNow * 2.0f + d.ph) * 0.04f;
            Mat4 M = Mat4::TRS(d.pos + Vec3{0, 0.28f + bob, 0}, bQuat, {0.62f, 0.62f, 0.62f});
            shaders.unlit.SetM4("u_mvp", vp * M);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.GetIcon(d.id));
            objMeshes.dropQuad.Draw();
        }
        // Zzz sprites while sleeping
        if (sleeping && ps.lieA > 0.9f && (ps.slt < 4.7f || (ps.slt > 6.0f && ps.slt < 6.8f)) && sleepTentIdx >= 0) {
            const auto& t = world.placed[sleepTentIdx];
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.zSprite);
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
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.rainSplash);
            for (const auto& rs : weather.rainSplashes) {
                if (!rs.active || !frustum.SphereVisible(rs.pos, 0.8f)) continue;
                float u = rs.t / 0.38f;
                float sz = 0.22f + 0.72f * u;
                shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(rs.pos, Quat::EulerDeg(90, 0, 0), {sz, sz, 1}));
                shaders.unlit.SetV4("u_tint", {0.86f, 0.93f, 1.0f, (1.0f - u) * 0.75f});
                objMeshes.dropQuad.Draw();
            }
        }
        // Embers & Smoke
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.circleSoft);
        auto drawPart = [&](const Vec3& p, float sx, float sy, const Vec4& col) {
            if (!frustum.SphereVisible(p, sx)) return;
            shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(p, bQuat, {sx, sy, 1}));
            shaders.unlit.SetV4("u_tint", col);
            objMeshes.dropQuad.Draw();
        };
        for (const auto& e : world.embers) drawPart(e.pos, e.size, e.size, {e.col.x, e.col.y, e.col.z, 1.0f - e.age / e.life});
        for (const auto& s : world.smoke) { float sc = s.size * (0.5f + 1.2f * s.age / s.life); drawPart(s.pos, sc, sc, {s.col.x, s.col.y, s.col.z, 0.35f * (1.0f - s.age / s.life)}); }

        // Rain streaks & Snowflakes (occluded inside tents + frustum culled!)
        if (weather.K > 0.03f) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, weather.isSnow ? textures.snowTex : textures.rainTex);
            float qDens = gfx == 0 ? 0.35f : gfx == 1 ? 0.6f : gfx == 2 ? 0.85f : 1.0f;
            int maxP = int(weather.precip.size() * Clamp01(weather.K) * qDens);
            float rl = 0.35f + 0.65f * weather.dayLight + weather.flash * 0.8f;
            float w = weather.isSnow ? (0.14f + 0.02f * gfx) : (0.045f + 0.015f * gfx);
            float h = weather.isSnow ? w : (1.1f + 0.35f * gfx);
            Quat rainQ = bQuat * Quat::EulerDeg(0, 0, weather.isSnow ? 0.0f : -weather.wind * 14.0f);
            shaders.unlit.SetV4("u_tint", weather.isSnow ? Vec4{rl, rl, rl * 1.02f, 0.92f}
                                                         : Vec4{0.82f * rl, 0.90f * rl, 1.0f * rl, 0.82f});
            for (int i = 0; i < maxP; ++i) {
                const auto& pr = weather.precip[i];
                if (!frustum.SphereVisible(pr.pos, 1.2f)) continue;
                if (world.TentCover(pr.pos.x, pr.pos.z) && pr.pos.y < ps.y + 3.2f) continue;
                shaders.unlit.SetM4("u_mvp", vp * Mat4::TRS(pr.pos, rainQ, {w, h, 1}));
                objMeshes.dropQuad.Draw();
            }
        }

        // Genshin Impact Elemental Skill & Burst 3D VFX + Energy Orbs + Shield Barrier
        skills.Render(shaders, objMeshes, textures, vp, ps, frustum, simNow);

        // Fishing Line
        if (fishing.lineVisible && fishing.lineMesh.indexCount > 0) {
            glUseProgram(shaders.unlit.prog);
            glEnable(GL_BLEND);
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
            g_app.paused = false;
            if (app->window) g_app.InitGL();
            break;
        case APP_CMD_TERM_WINDOW:
            if (g_app.started && g_app.settings.autoSave) g_app.SaveCurrentWorld();
            g_app.DestroyGL();
            break;
        case APP_CMD_PAUSE:
            g_app.paused = true;
            g_app.audio.SetPaused(true);
            if (g_app.started && g_app.settings.autoSave) g_app.SaveCurrentWorld();
            break;
        case APP_CMD_RESUME:
        case APP_CMD_GAINED_FOCUS:
            g_app.paused = false;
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
        bool activeRender = (g_app.surface != EGL_NO_SURFACE && !g_app.paused);
        int timeout = activeRender ? 0 : -1;
        while (ALooper_pollOnce(timeout, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(state, source);
            if (state->destroyRequested) {
                g_app.Shutdown();
                return;
            }
            activeRender = (g_app.surface != EGL_NO_SURFACE && !g_app.paused);
            timeout = activeRender ? 0 : -1;
        }
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - prev).count();
        prev = now;
        dt = Clamp(dt, 0.0002f, 0.05f);
        if (activeRender) {
            g_app.TickAndRender(dt);
        }
    }
}
