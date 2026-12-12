#pragma once
#include "rimba_math.hpp"
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <unordered_map>
#include <vector>
#include <string>
#include <mutex>
#include <cmath>
#include <algorithm>

namespace rimba {

class RimbaAudio {
public:
    static constexpr int kRate = 22050;
    static constexpr int kFramesPerBuf = 1024;

    bool Init() {
        BakeAll();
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

    void Play(const std::string& name, float intensity = 1.0f) {
        if (!sfxOn || masterVol <= 0.001f || !active) return;
        auto it = clips.find(name);
        if (it == clips.end() || it->second.empty()) return;

        float pitch = 1.0f;
        if (name == "chop" || name == "mine" || name == "hit" || name == "reel" || name == "chug")
            pitch = 0.94f + rng.Next() * 0.12f;
        if (name == "chug") pitch += Clamp01(intensity) * 0.25f;
        PushVoice(&it->second, pitch, Clamp(intensity, 0.15f, 1.3f));
    }

    void StepSound(Biome b, bool run, bool wading, bool wet) {
        float v = (run ? 1.0f : 0.7f) * (wet ? 1.08f : 1.0f);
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

    void TickMusic(float dt, bool started, bool night, float rainK, float wind, int gfx, bool snow) {
        {
            std::lock_guard<std::mutex> lk(mtx);
            float hiT = (sfxOn && !snow) ? rainK * (gfx >= 1 ? 0.16f : 0.10f) : 0.0f;
            float loT = (sfxOn && !snow && gfx >= 2) ? rainK * 0.26f : 0.0f;
            float wdT = sfxOn ? (wind * (0.05f + 0.10f * rainK) + (snow ? rainK * 0.06f : 0.0f)) : 0.0f;
            float k = std::min(1.0f, dt * 3.0f);
            gRainHi += (hiT - gRainHi) * k;
            gRainLo += (loT - gRainLo) * k;
            gWind += (wdT - gWind) * k;
        }
        if (!musicOn || !started || masterVol <= 0.001f || !active) return;
        musicTimer += dt;
        while (musicTimer >= 0.28f) {
            musicTimer -= 0.28f;
            musicStep++;
            static const int scN[6] = {0, 3, 5, 7, 10, 12};
            static const int scD[6] = {0, 2, 4, 7, 9, 12};
            const int* sc = night ? scN : scD;
            float base = night ? 110.0f : 196.0f;
            if (rng.Next() < (night ? 0.40f : 0.65f)) {
                int semi = sc[rng.RangeInt(0, 6)];
                float freq = base * 2.0f * std::pow(2.0f, semi / 12.0f);
                PushVoice(&musicTri, freq / 261.63f, 0.07f * 0.45f);
            }
            if (musicStep % 8 == 0) {
                PushVoice(&musicBass, (base * 0.5f) / 110.0f, 0.12f * 0.45f);
            }
        }
    }

private:
    enum Wave { Sine, Square, Saw, Triangle };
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

    std::mutex mtx;
    Voice voices[18];
    int nextVoice = 0;
    std::unordered_map<std::string, std::vector<float>> clips;
    std::vector<float> loopRainHi, loopRainLo, loopWind, musicTri, musicBass;
    size_t idxHi = 0, idxLo = 0, idxWd = 0;
    float gRainHi = 0, gRainLo = 0, gWind = 0;
    bool sfxOn = true, musicOn = true;
    float masterVol = 0.7f, musicTimer = 0;
    int musicStep = 0;
    Mulberry rng{1337u};

    void PushVoice(const std::vector<float>* clip, float pitch, float gain) {
        std::lock_guard<std::mutex> lk(mtx);
        Voice& v = voices[nextVoice];
        nextVoice = (nextVoice + 1) % 18;
        v.clip = clip; v.pos = 0.0f; v.step = Clamp(pitch, 0.25f, 3.0f); v.gain = gain; v.active = true;
    }

    static void BufferCallback(SLAndroidSimpleBufferQueueItf, void* ctx) {
        static_cast<RimbaAudio*>(ctx)->MixAndEnqueue();
    }

    void MixAndEnqueue() {
        int16_t* dst = outBuf[curBuf];
        curBuf ^= 1;
        float mVol = 0, rH = 0, rL = 0, wG = 0;
        {
            std::lock_guard<std::mutex> lk(mtx);
            mVol = masterVol; rH = gRainHi; rL = gRainLo; wG = gWind;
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
                if (rH > 0.002f && !loopRainHi.empty()) { mix += loopRainHi[idxHi] * rH; idxHi = (idxHi + 1) % loopRainHi.size(); }
                if (rL > 0.002f && !loopRainLo.empty()) { mix += loopRainLo[idxLo] * rL; idxLo = (idxLo + 1) % loopRainLo.size(); }
                if (wG > 0.002f && !loopWind.empty()) { mix += loopWind[idxWd] * wG; idxWd = (idxWd + 1) % loopWind.size(); }

                float val = Clamp(mix * mVol, -0.98f, 0.98f);
                int16_t q = static_cast<int16_t>(val * 32760.0f);
                dst[i * 2] = q;
                dst[i * 2 + 1] = q;
            }
        }
        if (bqItf && active) (*bqItf)->Enqueue(bqItf, dst, kFramesPerBuf * 2 * sizeof(int16_t));
    }

    static void AddTone(std::vector<float>& buf, float f0, float f1, float dur, Wave wv, float gain, float delay = 0) {
        int s0 = std::max(0, int(delay * kRate));
        int len = std::max(1, int(dur * kRate));
        int s1 = std::min<int>(buf.size(), s0 + len);
        double phase = 0.0;
        for (int i = s0; i < s1; ++i) {
            float u = (i - s0) / float(len);
            float f = f0 * std::pow(std::max(40.0f, f1) / std::max(40.0f, f0), u);
            phase += f / kRate;
            float p = float(phase - std::floor(phase));
            float s = (wv == Square) ? (p < 0.5f ? 1.0f : -1.0f) :
                      (wv == Saw) ? (p * 2.0f - 1.0f) :
                      (wv == Triangle) ? (1.0f - 4.0f * std::abs(p - 0.5f)) : std::sin(p * kTau);
            float atk = std::min(1.0f, (i - s0) / (0.004f * kRate));
            float env = atk * std::pow(0.001f, u);
            buf[i] += s * gain * env;
        }
    }

    static void Biquad(const std::vector<float>& src, std::vector<float>& dst, float freq, float q, bool bp) {
        float w0 = kTau * Clamp(freq, 40.0f, kRate * 0.45f) / kRate;
        float cs = std::cos(w0), al = std::sin(w0) / (2.0f * std::max(0.2f, q));
        float a0 = 1.0f + al, a1 = (-2.0f * cs) / a0, a2 = (1.0f - al) / a0;
        float b0 = bp ? al / a0 : ((1.0f - cs) * 0.5f) / a0;
        float b1 = bp ? 0.0f : (1.0f - cs) / a0;
        float b2 = bp ? -al / a0 : b0;
        float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        dst.resize(src.size());
        for (size_t i = 0; i < src.size(); ++i) {
            float x0 = src[i];
            float y0 = b0 * x0 + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            dst[i] = y0; x2 = x1; x1 = x0; y2 = y1; y1 = y0;
        }
    }

    void AddNoise(std::vector<float>& buf, float dur, float gain, float freq, float q, bool bp, float delay = 0) {
        int s0 = std::max(0, int(delay * kRate));
        int len = std::max(1, int(dur * kRate));
        int s1 = std::min<int>(buf.size(), s0 + len);
        int actual = s1 - s0;
        if (actual <= 0) return;
        std::vector<float> raw(actual), flt;
        for (int i = 0; i < actual; ++i) raw[i] = rng.Next() * 2.0f - 1.0f;
        Biquad(raw, flt, freq, q, bp);
        for (int i = 0; i < actual; ++i) {
            float u = i / float(actual);
            float atk = std::min(1.0f, i / (0.004f * kRate));
            buf[s0 + i] += flt[i] * gain * atk * std::pow(0.001f, u);
        }
    }

    template<typename Fn>
    std::vector<float> MakeClip(float dur, Fn fn) {
        std::vector<float> buf(std::max(64, int(std::ceil(dur * kRate))), 0.0f);
        fn(buf);
        for (float& v : buf) v = Clamp(v, -1.0f, 1.0f);
        return buf;
    }

    std::vector<float> MakeLoop(float dur, float freq, float q, bool bp) {
        int n = int(dur * kRate);
        std::vector<float> raw(n), flt;
        for (int i = 0; i < n; ++i) raw[i] = rng.Next() * 2.0f - 1.0f;
        Biquad(raw, flt, freq, q, bp);
        int cf = std::min(512, n / 4);
        for (int i = 0; i < cf; ++i) flt[i] = Lerp(flt[n - cf + i], flt[i], i / float(cf));
        return flt;
    }

    void BakeAll() {
        clips["horn"] = MakeClip(1.15f, [](auto& b) { AddTone(b,147,147,0.9f,Saw,0.22f); AddTone(b,110,110,1.1f,Square,0.12f); });
        clips["chop"] = MakeClip(0.15f, [&](auto& b) { AddNoise(b,0.12f,0.5f,500,1.1f,true); AddTone(b,140,80,0.08f,Square,0.12f); });
        clips["mine"] = MakeClip(0.12f, [&](auto& b) { AddNoise(b,0.08f,0.45f,2500,1.2f,true); AddTone(b,520,320,0.06f,Square,0.12f); });
        clips["pick"] = MakeClip(0.18f, [](auto& b) { AddTone(b,660,660,0.07f,Square,0.12f); AddTone(b,880,880,0.09f,Square,0.12f,0.06f); });
        clips["hit"]  = MakeClip(0.18f, [&](auto& b) { AddNoise(b,0.15f,0.55f,300,1.0f,true); AddTone(b,200,80,0.1f,Saw,0.18f); });
        clips["hurt"] = MakeClip(0.28f, [](auto& b) { AddTone(b,220,70,0.25f,Saw,0.22f); });
        clips["ui"]   = MakeClip(0.07f, [](auto& b) { AddTone(b,520,520,0.05f,Square,0.09f); });
        clips["drink"]= MakeClip(0.23f, [&](auto& b) { AddNoise(b,0.2f,0.3f,1500,1.2f,true); AddTone(b,400,700,0.15f,Sine,0.12f); });
        clips["eat"]  = MakeClip(0.13f, [&](auto& b) { AddNoise(b,0.1f,0.4f,700,1.0f,true); AddTone(b,300,300,0.1f,Square,0.09f); });
        clips["craft"]= MakeClip(0.32f, [](auto& b) { AddTone(b,520,520,0.08f,Square,0.11f); AddTone(b,660,660,0.08f,Square,0.11f,0.08f); AddTone(b,880,880,0.12f,Square,0.12f,0.16f); });
        clips["die"]  = MakeClip(0.65f, [](auto& b) { AddTone(b,330,70,0.6f,Saw,0.22f); });
        clips["place"]= MakeClip(0.13f, [&](auto& b) { AddNoise(b,0.1f,0.4f,300,1.0f,true); AddTone(b,180,180,0.1f,Square,0.11f); });
        clips["splash"]=MakeClip(0.38f, [&](auto& b) { AddNoise(b,0.35f,0.55f,1100,0.9f,true); AddNoise(b,0.25f,0.3f,2400,1.0f,true); AddTone(b,180,90,0.2f,Sine,0.1f); });
        clips["hiss"] = MakeClip(1.15f, [&](auto& b) { AddNoise(b,1.1f,0.28f,4200,0.9f,true); AddNoise(b,0.6f,0.18f,6500,1.0f,true); });
        clips["bite"] = MakeClip(0.18f, [&](auto& b) { AddNoise(b,0.15f,0.4f,900,1.0f,true); AddTone(b,300,180,0.1f,Sine,0.12f); });
        clips["reel"] = MakeClip(0.06f, [&](auto& b) { AddNoise(b,0.05f,0.15f,3500,1.4f,true); });
        clips["snap"] = MakeClip(0.14f, [&](auto& b) { AddTone(b,1200,300,0.08f,Square,0.14f); AddNoise(b,0.1f,0.5f,4000,1.2f,true); });
        clips["catch"]= MakeClip(0.44f, [](auto& b) { AddTone(b,523,523,0.1f,Square,0.12f); AddTone(b,659,659,0.1f,Square,0.12f,0.1f); AddTone(b,784,784,0.2f,Square,0.13f,0.2f); });
        clips["cast"] = MakeClip(0.32f, [&](auto& b) { AddNoise(b,0.3f,0.25f,2500,1.0f,true); });
        clips["thunder"]=MakeClip(1.8f, [&](auto& b) { AddNoise(b,1.75f,0.65f,110,0.6f,false); AddTone(b,58,32,1.4f,Sine,0.25f); });
        clips["chug"] = MakeClip(0.16f, [&](auto& b) { AddNoise(b,0.12f,0.18f,240,0.9f,false); AddTone(b,72,42,0.14f,Triangle,0.16f); });

        clips["step_wade"]  = MakeClip(0.16f, [&](auto& b) { AddNoise(b,0.14f,0.28f,1300,1.0f,true); AddNoise(b,0.07f,0.14f,3000,1.1f,true); });
        clips["step_snow"]  = MakeClip(0.11f, [&](auto& b) { AddNoise(b,0.09f,0.2f,1100,1.0f,true); AddNoise(b,0.06f,0.12f,2600,1.1f,true); });
        clips["step_sand"]  = MakeClip(0.12f, [&](auto& b) { AddNoise(b,0.1f,0.14f,3300,1.0f,true); });
        clips["step_rock"]  = MakeClip(0.08f, [&](auto& b) { AddNoise(b,0.05f,0.22f,650,1.0f,true); AddTone(b,170,110,0.04f,Square,0.06f); });
        clips["step_forest"]= MakeClip(0.13f, [&](auto& b) { AddNoise(b,0.11f,0.15f,2300,1.0f,true); AddNoise(b,0.05f,0.08f,900,1.0f,true); });
        clips["step_grass"] = MakeClip(0.10f, [&](auto& b) { AddNoise(b,0.08f,0.13f,1700,1.0f,true); });

        loopRainHi = MakeLoop(2.0f, 2600.0f, 0.5f, true);
        loopRainLo = MakeLoop(2.0f, 650.0f, 0.7f, false);
        loopWind   = MakeLoop(2.0f, 420.0f, 1.2f, true);
        musicTri   = MakeClip(0.52f, [](auto& b) { AddTone(b, 261.63f, 261.63f, 0.50f, Triangle, 0.9f); });
        musicBass  = MakeClip(1.25f, [](auto& b) { AddTone(b, 110.0f, 110.0f, 1.20f, Sine, 0.9f); });
    }
};

} // namespace rimba
