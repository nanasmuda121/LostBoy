#pragma once
#include "rimba_math.hpp"
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <unordered_map>
#include <vector>
#include <string>
#include <mutex>
#include <cmath>
#include <cstring>
#include <algorithm>

namespace rimba {

class RimbaAudio {
public:
    static constexpr int kRate = 22050;
    static constexpr int kFramesPerBuf = 1024;

    bool Init() {
        SLresult res = slCreateEngine(&engineObj, 0, nullptr, 0, nullptr, nullptr);
        if (res != SL_RESULT_SUCCESS) return false;
        if ((*engineObj)->Realize(engineObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return false;
        if ((*engineObj)->GetInterface(engineObj, SL_IID_ENGINE, &engineItf) != SL_RESULT_SUCCESS) return false;

        if ((*engineItf)->CreateOutputMix(engineItf, &mixObj, 0, nullptr, nullptr) != SL_RESULT_SUCCESS) return false;
        if ((*mixObj)->Realize(mixObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return false;

        SLDataLocator_AndroidSimpleBufferQueue locBq = {SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 2};
        SLDataFormat_PCM fmt = {
            SL_DATAFORMAT_PCM, 2, SL_SAMPLINGRATE_22_05,
            SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16,
            SL_SPEAKER_FRONT_LEFT | SL_SPEAKER_FRONT_RIGHT, SL_BYTEORDER_LITTLEENDIAN
        };
        SLDataSource src = {&locBq, &fmt};
        SLDataLocator_OutputMix locMix = {SL_DATALOCATOR_OUTPUTMIX, mixObj};
        SLDataSink sink = {&locMix, nullptr};
        const SLInterfaceID ids[] = {SL_IID_BUFFERQUEUE};
        const SLboolean req[] = {SL_BOOLEAN_TRUE};

        if ((*engineItf)->CreateAudioPlayer(engineItf, &playerObj, &src, &sink, 1, ids, req) != SL_RESULT_SUCCESS) return false;
        if ((*playerObj)->Realize(playerObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return false;
        (*playerObj)->GetInterface(playerObj, SL_IID_PLAY, &playItf);
        (*playerObj)->GetInterface(playerObj, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &bqItf);
        (*bqItf)->RegisterCallback(bqItf, BufferCallback, this);
        (*playItf)->SetPlayState(playItf, SL_PLAYSTATE_PLAYING);

        for (int b = 0; b < 2; ++b) {
            std::memset(outBuf[b], 0, sizeof(outBuf[b]));
            (*bqItf)->Enqueue(bqItf, outBuf[b], sizeof(outBuf[b]));
        }
        active = true;
        return true;
    }

    // Load pre-packed open-source PCM sound bank ("RAUD": rate u32, count u32, {nameLen u16, name, smpCount u32, int16[]})
    bool LoadPack(const uint8_t* data, size_t size) {
        if (!data || size < 12 || std::memcmp(data, "RAUD", 4) != 0) return false;
        size_t off = 4;
        auto readBytes = [&](void* dst, size_t len) -> bool {
            if (off + len > size) return false;
            std::memcpy(dst, data + off, len);
            off += len;
            return true;
        };
        uint32_t rate = 0, count = 0;
        if (!readBytes(&rate, 4) || !readBytes(&count, 4)) return false;
        if (rate == 0 || count == 0 || count > 512) return false;

        std::unordered_map<std::string, std::vector<float>> newClips;
        std::vector<float> newRainHi, newRainLo, newWind, newOcean, newBoat, newBoatWake, newMusicBg, newNight, newHeli;

        for (uint32_t i = 0; i < count; ++i) {
            uint16_t nlen = 0;
            if (!readBytes(&nlen, 2) || nlen == 0 || nlen > 128) return false;
            std::string name(nlen, '\0');
            if (!readBytes(name.data(), nlen)) return false;
            uint32_t sc = 0;
            if (!readBytes(&sc, 4) || sc > 2000000) return false;
            std::vector<int16_t> pcm(sc);
            if (sc > 0 && !readBytes(pcm.data(), sc * sizeof(int16_t))) return false;

            std::vector<float> fbuf(sc);
            for (uint32_t s = 0; s < sc; ++s) fbuf[s] = pcm[s] / 32768.0f;

            if (name == "loopRainHi") newRainHi = std::move(fbuf);
            else if (name == "loopRainLo") newRainLo = std::move(fbuf);
            else if (name == "loopWind") newWind = std::move(fbuf);
            else if (name == "loopOcean") newOcean = std::move(fbuf);
            else if (name == "loopBoat") newBoat = std::move(fbuf);
            else if (name == "loopBoatWake") newBoatWake = std::move(fbuf);
            else if (name == "musicBg") newMusicBg = std::move(fbuf);
            else if (name == "loopNight") newNight = std::move(fbuf);
            else if (name == "loopHeli") newHeli = std::move(fbuf);
            else newClips[std::move(name)] = std::move(fbuf);
        }

        std::lock_guard<std::mutex> lk(mtx);
        for (auto& v : voices) { v.active = false; v.clip = nullptr; v.pos = 0.0f; }
        clips = std::move(newClips);
        loopRainHi = std::move(newRainHi);
        loopRainLo = std::move(newRainLo);
        loopWind = std::move(newWind);
        loopOcean = std::move(newOcean);
        loopBoat = std::move(newBoat);
        loopBoatWake = std::move(newBoatWake);
        musicBg = std::move(newMusicBg);
        loopNight = std::move(newNight);
        loopHeli = std::move(newHeli);
        idxHi = idxLo = idxWd = idxOc = idxBw = idxMus = idxNt = idxHe = 0;
        fIdxBt = 0.0f;
        BuildSkillSfx();
        packLoaded = true;
        return true;
    }

    bool IsLoaded() const { return packLoaded; }

    void Shutdown() {
        active = false;
        if (playerObj) { (*playItf)->SetPlayState(playItf, SL_PLAYSTATE_STOPPED); (*playerObj)->Destroy(playerObj); playerObj = nullptr; }
        if (mixObj) { (*mixObj)->Destroy(mixObj); mixObj = nullptr; }
        if (engineObj) { (*engineObj)->Destroy(engineObj); engineObj = nullptr; }
    }

    void SetPaused(bool p) {
        if (!playItf) return;
        (*playItf)->SetPlayState(playItf, p ? SL_PLAYSTATE_PAUSED : SL_PLAYSTATE_PLAYING);
    }

    void Set(bool sfx, bool music, float vol) {
        std::lock_guard<std::mutex> lk(mtx);
        sfxOn = sfx;
        musicOn = music;
        masterVol = Clamp01(vol);
    }

    void Play(const std::string& name, float intensity = 1.0f, float pitchOverride = 0.0f) {
        if (!sfxOn || masterVol <= 0.001f || !active || !packLoaded) return;
        const std::vector<float>* clipPtr = nullptr;
        {
            std::lock_guard<std::mutex> lk(mtx);
            auto it = clips.find(name);
            if (it == clips.end() || it->second.empty()) return;
            clipPtr = &it->second;
        }

        float pitch = pitchOverride > 0.05f ? pitchOverride : 1.0f;
        if (pitchOverride <= 0.05f &&
            (name == "chop" || name == "mine" || name == "hit" || name == "reel" || name == "chug" ||
             name == "swing" || name == "bow_shoot" || name == "arrow_wood" || name == "arrow_ground" ||
             name == "arrow_mob" || name == "horse_hoof")) {
            pitch = 0.93f + rng.Next() * 0.14f;
        }
        if (name == "chug") pitch += Clamp01(intensity) * 0.22f;
        PushVoice(clipPtr, pitch, Clamp(intensity, 0.06f, 1.3f));
    }

    void Play3D(const std::string& name, float dist, float maxDist = 34.0f, float baseGain = 0.95f, float pitchSpread = 0.08f) {
        if (dist > maxDist || !sfxOn || masterVol <= 0.001f || !active || !packLoaded) return;
        float atten = 1.0f - Smooth(Clamp01(dist / maxDist));
        float gain = atten * baseGain;
        if (gain <= 0.04f) return;
        float pitch = 1.0f + (rng.Next() - 0.5f) * 2.0f * pitchSpread;
        Play(name, gain, pitch);
    }

    void StepSound(Biome b, bool run, bool wading, bool wet, bool onDeck = false) {
        float v = (run ? 0.95f : 0.68f) * (wet ? 1.08f : 1.0f);
        if (onDeck) { Play("step_deck", v * 0.85f); return; }
        if (wading) { Play("step_wade", v); return; }
        switch (b) {
            case Biome::Snow: Play("step_snow", v); break;
            case Biome::Beach:
            case Biome::Desert:
            case Biome::Air: Play("step_sand", v); break;
            case Biome::Mountain: Play("step_rock", v); break;
            case Biome::Forest:
            case Biome::Autumn: Play("step_forest", v); break;
            default: Play("step_grass", v); break;
        }
    }

    void TickMusic(float dt, bool started, bool night, float rainK, float wind, int gfx, bool snow,
                   float oceanProx = 0.0f, float boatEngineAmt = 0.0f, float boatSpdNorm = 0.0f,
                   float nightAmt = 0.0f, float heliAmt = 0.0f) {
        std::lock_guard<std::mutex> lk(mtx);
        float hiT = (sfxOn && !snow) ? rainK * (gfx >= 1 ? 0.24f : 0.14f) : 0.0f;
        float loT = (sfxOn && !snow && gfx >= 2) ? rainK * 0.30f : 0.0f;
        float wdT = sfxOn ? (wind * (0.09f + 0.14f * rainK) + (snow ? rainK * 0.08f : 0.0f) + nightAmt * 0.06f) : 0.0f;
        float ocT = (sfxOn && started && !loopOcean.empty()) ? Clamp01(oceanProx) * (0.42f + 0.22f * wind + 0.18f * rainK) : 0.0f;
        float btT = (sfxOn && started && !loopBoat.empty()) ? Clamp01(boatEngineAmt) * 0.44f : 0.0f;
        float bwT = (sfxOn && started && !loopBoatWake.empty()) ? Clamp01(boatSpdNorm) * 0.46f : 0.0f;
        float btP = Lerp(0.76f, 1.38f, Clamp01(boatSpdNorm));
        float ntT = (sfxOn && started && !loopNight.empty()) ? Clamp01(night ? std::max(0.25f, nightAmt) : nightAmt) * 0.42f : 0.0f;
        float heT = (sfxOn && started && !loopHeli.empty()) ? Clamp01(heliAmt) * 0.78f : 0.0f;
        float mT  = (musicOn && started && !musicBg.empty()) ? 0.26f * (1.0f - Clamp01(nightAmt) * 0.75f) : 0.0f;
        float k = std::min(1.0f, dt * 3.0f);
        gRainHi   += (hiT - gRainHi) * k;
        gRainLo   += (loT - gRainLo) * k;
        gWind     += (wdT - gWind) * k;
        gOcean    += (ocT - gOcean) * std::min(1.0f, dt * 2.2f);
        gBoat     += (btT - gBoat) * std::min(1.0f, dt * 4.5f);
        gBoatWake += (bwT - gBoatWake) * std::min(1.0f, dt * 4.0f);
        boatPitch += (btP - boatPitch) * std::min(1.0f, dt * 4.5f);
        gNight    += (ntT - gNight) * std::min(1.0f, dt * 2.0f);
        gHeli     += (heT - gHeli) * std::min(1.0f, dt * 2.5f);
        gMusic    += (mT  - gMusic) * std::min(1.0f, dt * 1.8f);
    }

private:
    struct Voice {
        const std::vector<float>* clip = nullptr;
        float pos = 0, step = 1, gain = 0;
        bool active = false;
    };

    SLObjectItf engineObj = nullptr, mixObj = nullptr, playerObj = nullptr;
    SLEngineItf engineItf = nullptr;
    SLPlayItf playItf = nullptr;
    SLAndroidSimpleBufferQueueItf bqItf = nullptr;
    int16_t outBuf[2][kFramesPerBuf * 2]{};
    int curBuf = 0;
    bool active = false;
    bool packLoaded = false;

    std::mutex mtx;
    Voice voices[18];
    int nextVoice = 0;
    std::unordered_map<std::string, std::vector<float>> clips;
    std::vector<float> loopRainHi, loopRainLo, loopWind, loopOcean, loopBoat, loopBoatWake, musicBg, loopNight, loopHeli;
    size_t idxHi = 0, idxLo = 0, idxWd = 0, idxOc = 0, idxBw = 0, idxMus = 0, idxNt = 0, idxHe = 0;
    float fIdxBt = 0.0f;
    float gRainHi = 0, gRainLo = 0, gWind = 0, gOcean = 0, gBoat = 0, gBoatWake = 0, boatPitch = 0.76f, gMusic = 0, gNight = 0, gHeli = 0;
    bool sfxOn = true, musicOn = true;
    float masterVol = 0.7f;
    Mulberry rng{1337u};

    void BuildSkillSfx() {
        auto addIfMissing = [&](const std::string& key, std::vector<float>&& pcm) {
            if (clips.find(key) == clips.end() && !pcm.empty()) clips[key] = std::move(pcm);
        };
        auto mkSfx = [](float durSec, auto genFn) {
            int n = std::max(64, int(durSec * float(kRate)));
            std::vector<float> buf(n);
            for (int i = 0; i < n; ++i) {
                float t = float(i) / float(kRate);
                float u = float(i) / float(n);
                buf[i] = Clamp(genFn(t, u), -0.90f, 0.90f);
            }
            return buf;
        };
        Mulberry lrng(778899u);
        auto wnoise = [&]() { return lrng.Next() * 2.0f - 1.0f; };

        addIfMissing("orb_collect", mkSfx(0.24f, [](float t, float u) {
            float env = std::min(1.0f, t / 0.008f) * std::exp(-u * 6.5f);
            return (std::sin(kTau * 987.77f * t) * 0.45f + std::sin(kTau * 1479.98f * t) * 0.35f) * env * 0.42f;
        }));
        addIfMissing("burst_ready", mkSfx(0.52f, [](float t, float u) {
            float env1 = std::min(1.0f, t / 0.01f) * std::exp(-u * 4.2f);
            float t2 = std::max(0.0f, t - 0.10f);
            float env2 = (t > 0.10f) ? (std::min(1.0f, t2 / 0.01f) * std::exp(-(t2 / 0.42f) * 4.0f)) : 0.0f;
            float a = (std::sin(kTau * 659.25f * t) + 0.5f * std::sin(kTau * 1318.5f * t)) * env1;
            float b = (std::sin(kTau * 987.77f * t2) + 0.45f * std::sin(kTau * 1975.5f * t2)) * env2;
            return (a * 0.45f + b * 0.55f) * 0.42f;
        }));
        addIfMissing("skill_pyro", mkSfx(0.55f, [&](float t, float u) {
            float env = std::min(1.0f, t / 0.015f) * std::exp(-u * 4.8f);
            float sweep = Lerp(220.0f, 75.0f, u);
            float core = std::sin(kTau * sweep * t) * 0.42f + std::sin(kTau * 540.0f * (1.0f - u * 0.4f) * t) * 0.22f;
            return (core + wnoise() * 0.48f * std::exp(-u * 2.5f)) * env * 0.72f;
        }));
        addIfMissing("skill_electro", mkSfx(0.46f, [&](float t, float u) {
            float env = std::min(1.0f, t / 0.005f) * std::exp(-u * 5.8f);
            float snap = std::sin(kTau * (1100.0f - 780.0f * u) * t) * 0.35f + std::sin(kTau * 2240.0f * t) * std::exp(-u * 9.0f) * 0.25f;
            float sub = std::sin(kTau * 125.0f * (1.0f - 0.5f * u) * t) * 0.45f;
            return (snap + sub + wnoise() * 0.38f * std::exp(-u * 4.0f)) * env * 0.72f;
        }));
        addIfMissing("skill_cryo", mkSfx(0.52f, [&](float t, float u) {
            float env = std::min(1.0f, t / 0.01f) * std::exp(-u * 4.4f);
            float chime = std::sin(kTau * 1396.9f * t) * 0.36f + std::sin(kTau * 2093.0f * t) * 0.28f + std::sin(kTau * 2793.8f * t) * 0.20f;
            return (chime + wnoise() * 0.24f * std::exp(-u * 5.0f)) * env * 0.56f;
        }));
        addIfMissing("skill_geo", mkSfx(0.62f, [&](float t, float u) {
            float env = std::min(1.0f, t / 0.012f) * std::exp(-u * 3.6f);
            float rumble = std::sin(kTau * Lerp(115.0f, 44.0f, u) * t) * 0.75f + std::sin(kTau * 523.25f * t) * std::exp(-u * 6.0f) * 0.28f;
            return (rumble + wnoise() * 0.32f * std::exp(-u * 4.5f)) * env * 0.78f;
        }));
        addIfMissing("skill_anemo", mkSfx(0.50f, [&](float t, float u) {
            float env = std::min(1.0f, t / 0.025f) * std::exp(-u * 3.9f);
            float flute = std::sin(kTau * Lerp(420.0f, 840.0f, u) * t) * 0.30f + std::sin(kTau * 660.0f * t) * 0.22f;
            return (flute + wnoise() * 0.45f * std::sin(u * kPi)) * env * 0.62f;
        }));
        addIfMissing("burst_unleash", mkSfx(0.78f, [&](float t, float u) {
            float chimeEnv = std::min(1.0f, t / 0.01f) * std::exp(-u * 3.8f);
            float boomT = std::max(0.0f, t - 0.16f);
            float boomU = Clamp01(boomT / 0.62f);
            float boomEnv = (t > 0.16f) ? (std::min(1.0f, boomT / 0.012f) * std::exp(-boomU * 3.6f)) : 0.0f;
            float chime = (std::sin(kTau * 880.0f * t) * 0.35f + std::sin(kTau * 1318.5f * t) * 0.32f + std::sin(kTau * 1760.0f * t) * 0.25f) * chimeEnv;
            float boom = (std::sin(kTau * Lerp(140.0f, 42.0f, boomU) * boomT) * 0.78f + wnoise() * 0.42f * std::exp(-boomU * 3.5f)) * boomEnv;
            return (chime * 0.55f + boom * 0.85f) * 0.78f;
        }));
    }

    void PushVoice(const std::vector<float>* clip, float pitch, float gain) {
        std::lock_guard<std::mutex> lk(mtx);
        Voice& v = voices[nextVoice];
        nextVoice = (nextVoice + 1) % 18;
        v.clip = clip;
        v.pos = 0.0f;
        v.step = Clamp(pitch, 0.25f, 3.0f);
        v.gain = gain;
        v.active = true;
    }

    static void BufferCallback(SLAndroidSimpleBufferQueueItf, void* ctx) {
        static_cast<RimbaAudio*>(ctx)->MixAndEnqueue();
    }

    void MixAndEnqueue() {
        int16_t* dst = outBuf[curBuf];
        curBuf ^= 1;
        {
            std::lock_guard<std::mutex> lk(mtx);
            float mVol = masterVol, rH = gRainHi, rL = gRainLo, wG = gWind, ocG = gOcean, btG = gBoat, bwG = gBoatWake, btSp = boatPitch, muG = gMusic, ntG = gNight, heG = gHeli;
            for (int i = 0; i < kFramesPerBuf; ++i) {
                float mix = 0.0f;
                for (auto& v : voices) {
                    if (!v.active || !v.clip) continue;
                    size_t idx = static_cast<size_t>(v.pos);
                    if (idx + 1 >= v.clip->size()) { v.active = false; continue; }
                    float frac = v.pos - idx;
                    float s = Lerp((*v.clip)[idx], (*v.clip)[idx + 1], frac);
                    mix += s * v.gain;
                    v.pos += v.step;
                }
                if (rH > 0.002f && !loopRainHi.empty())   { mix += loopRainHi[idxHi] * rH;     idxHi = (idxHi + 1) % loopRainHi.size(); }
                if (rL > 0.002f && !loopRainLo.empty())   { mix += loopRainLo[idxLo] * rL;     idxLo = (idxLo + 1) % loopRainLo.size(); }
                if (wG > 0.002f && !loopWind.empty())     { mix += loopWind[idxWd] * wG;       idxWd = (idxWd + 1) % loopWind.size(); }
                if (ocG > 0.002f && !loopOcean.empty())   { mix += loopOcean[idxOc] * ocG;     idxOc = (idxOc + 1) % loopOcean.size(); }
                if (bwG > 0.002f && !loopBoatWake.empty()){ mix += loopBoatWake[idxBw] * bwG;  idxBw = (idxBw + 1) % loopBoatWake.size(); }
                if (btG > 0.002f && loopBoat.size() > 2)  {
                    size_t sz = loopBoat.size();
                    size_t i0 = size_t(fIdxBt) % sz;
                    size_t i1 = (i0 + 1) % sz;
                    float fr = fIdxBt - std::floor(fIdxBt);
                    mix += Lerp(loopBoat[i0], loopBoat[i1], fr) * btG;
                    fIdxBt += btSp;
                    if (fIdxBt >= float(sz)) fIdxBt -= float(sz);
                }
                if (ntG > 0.002f && !loopNight.empty())   { mix += loopNight[idxNt] * ntG;    idxNt = (idxNt + 1) % loopNight.size(); }
                if (heG > 0.002f && !loopHeli.empty())    { mix += loopHeli[idxHe] * heG;     idxHe = (idxHe + 1) % loopHeli.size(); }
                if (muG > 0.002f && !musicBg.empty())     { mix += musicBg[idxMus] * muG;      idxMus = (idxMus + 1) % musicBg.size(); }

                float val = Clamp(mix * mVol, -0.98f, 0.98f);
                int16_t q = static_cast<int16_t>(val * 32760.0f);
                dst[i * 2] = q;
                dst[i * 2 + 1] = q;
            }
        }
        if (bqItf && active) (*bqItf)->Enqueue(bqItf, dst, kFramesPerBuf * 2 * sizeof(int16_t));
    }
};

} // namespace rimba
