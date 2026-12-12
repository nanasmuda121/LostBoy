using System;
using System.Collections.Generic;
using UnityEngine;

namespace RimbaSunyi
{
    public sealed class RimbaAudio
    {
        private const int SampleRate = 22050;
        private readonly RimbaGame g;
        private readonly Dictionary<string, AudioClip> clips = new Dictionary<string, AudioClip>();
        private readonly AudioSource[] sfxPool = new AudioSource[8];
        private readonly AudioSource[] musicPool = new AudioSource[4];
        private AudioSource rainHiSrc, rainLoSrc, windSrc;
        private AudioClip musicTriClip, musicBassClip;

        private int sfxIdx, musicIdx, musicStep;
        private float musicTimer;
        private bool sfxOn = true, musicOn = true;
        private float masterVol = 0.7f;
        private System.Random rng = new System.Random(1337);

        private enum Wave { Sine, Square, Saw, Triangle }

        public RimbaAudio(RimbaGame game)
        {
            g = game;
            Transform root = new GameObject("AudioRoot").transform;
            root.SetParent(game.transform, false);

            for (int i = 0; i < sfxPool.Length; i++)
            {
                AudioSource s = root.gameObject.AddComponent<AudioSource>();
                s.playOnAwake = false;
                s.spatialBlend = 0f;
                sfxPool[i] = s;
            }
            for (int i = 0; i < musicPool.Length; i++)
            {
                AudioSource s = root.gameObject.AddComponent<AudioSource>();
                s.playOnAwake = false;
                s.spatialBlend = 0f;
                musicPool[i] = s;
            }

            BakeAllClips();

            rainHiSrc = MakeLoopSource(root.gameObject, clips["_rainHi"]);
            rainLoSrc = MakeLoopSource(root.gameObject, clips["_rainLo"]);
            windSrc = MakeLoopSource(root.gameObject, clips["_wind"]);
        }

        public void Set(bool sfx, bool music, float vol)
        {
            sfxOn = sfx;
            musicOn = music;
            masterVol = Mathf.Clamp01(vol);
            if (!sfxOn)
            {
                rainHiSrc.volume = 0f;
                rainLoSrc.volume = 0f;
                windSrc.volume = 0f;
            }
        }

        public void Play(string name, float intensity = 1f)
        {
            if (!sfxOn || masterVol <= 0.001f || string.IsNullOrEmpty(name)) return;
            AudioClip clip;
            if (!clips.TryGetValue(name, out clip)) return;

            AudioSource src = sfxPool[sfxIdx];
            sfxIdx = (sfxIdx + 1) % sfxPool.Length;
            src.clip = clip;
            float pitch = 1f;
            if (name == "chop" || name == "mine" || name == "hit" || name == "reel" || name == "chug")
                pitch = 0.94f + (float)rng.NextDouble() * 0.12f;
            if (name == "chug") pitch += Mathf.Clamp01(intensity) * 0.25f;
            src.pitch = pitch;
            src.volume = masterVol * Mathf.Clamp(intensity, 0.15f, 1.3f);
            src.Play();
        }

        public void StepSound(Biome b, bool run, bool wading, bool wetGround)
        {
            if (!sfxOn || masterVol <= 0.001f) return;
            float v = (run ? 1f : 0.7f) * (wetGround ? 1.08f : 1f);
            string id;
            if (wading) id = "step_wade";
            else
            {
                switch (b)
                {
                    case Biome.Snow: id = "step_snow"; break;
                    case Biome.Beach:
                    case Biome.Desert:
                    case Biome.Air: id = "step_sand"; break;
                    case Biome.Mountain: id = "step_rock"; break;
                    case Biome.Forest:
                    case Biome.Autumn: id = "step_forest"; break;
                    default: id = "step_grass"; break;
                }
            }
            Play(id, v);
        }

        public void TickMusic(float dt, bool night, float rainK, float wind, bool snow)
        {
            // Ambient loops (rain & wind)
            float hiTarget = (sfxOn && !snow) ? rainK * (g.Gfx >= 1 ? 0.16f : 0.10f) * masterVol : 0f;
            float loTarget = (sfxOn && !snow && g.Gfx >= 2) ? rainK * 0.26f * masterVol : 0f;
            float wdTarget = sfxOn ? (wind * (0.05f + 0.10f * rainK) + (snow ? rainK * 0.06f : 0f)) * masterVol : 0f;

            StepLoop(rainHiSrc, hiTarget, dt);
            StepLoop(rainLoSrc, loTarget, dt);
            StepLoop(windSrc, wdTarget, dt);

            if (!musicOn || masterVol <= 0.001f || !g.Started) return;

            musicTimer += dt;
            while (musicTimer >= 0.28f)
            {
                musicTimer -= 0.28f;
                musicStep++;
                int[] scale = night
                    ? new[] { 0, 3, 5, 7, 10, 12 }
                    : new[] { 0, 2, 4, 7, 9, 12 };
                float b = night ? 110f : 196f;
                float chance = night ? 0.40f : 0.65f;

                if (rng.NextDouble() < chance)
                {
                    int semi = scale[rng.Next(scale.Length)];
                    float freq = b * 2f * Mathf.Pow(2f, semi / 12f);
                    PlayMusicVoice(musicTriClip, freq / 261.63f, 0.07f * 0.45f * masterVol);
                }
                if (musicStep % 8 == 0)
                {
                    float freq = b * 0.5f;
                    PlayMusicVoice(musicBassClip, freq / 110f, 0.12f * 0.45f * masterVol);
                }
            }
        }

        private void PlayMusicVoice(AudioClip clip, float pitch, float volume)
        {
            AudioSource s = musicPool[musicIdx];
            musicIdx = (musicIdx + 1) % musicPool.Length;
            s.clip = clip;
            s.pitch = Mathf.Clamp(pitch, 0.25f, 3f);
            s.volume = Mathf.Clamp01(volume);
            s.Play();
        }

        private static AudioSource MakeLoopSource(GameObject go, AudioClip clip)
        {
            AudioSource s = go.AddComponent<AudioSource>();
            s.clip = clip;
            s.loop = true;
            s.playOnAwake = false;
            s.spatialBlend = 0f;
            s.volume = 0f;
            return s;
        }

        private static void StepLoop(AudioSource s, float target, float dt)
        {
            s.volume += (target - s.volume) * Mathf.Min(1f, dt * 3f);
            if (s.volume > 0.002f)
            {
                if (!s.isPlaying) s.Play();
            }
            else if (target <= 0.0005f && s.isPlaying)
            {
                s.Stop();
            }
        }

        private void BakeAllClips()
        {
            clips["horn"] = BuildClip("sfx_horn", 1.15f, buf =>
            {
                AddTone(buf, 147f, 147f, 0.90f, Wave.Saw, 0.22f, 0f);
                AddTone(buf, 110f, 110f, 1.10f, Wave.Square, 0.12f, 0f);
            });
            clips["chop"] = BuildClip("sfx_chop", 0.15f, buf =>
            {
                AddNoise(buf, 0.12f, 0.50f, 500f, 1.1f, true, 0f);
                AddTone(buf, 140f, 80f, 0.08f, Wave.Square, 0.12f, 0f);
            });
            clips["mine"] = BuildClip("sfx_mine", 0.12f, buf =>
            {
                AddNoise(buf, 0.08f, 0.45f, 2500f, 1.2f, true, 0f);
                AddTone(buf, 520f, 320f, 0.06f, Wave.Square, 0.12f, 0f);
            });
            clips["pick"] = BuildClip("sfx_pick", 0.18f, buf =>
            {
                AddTone(buf, 660f, 660f, 0.07f, Wave.Square, 0.12f, 0f);
                AddTone(buf, 880f, 880f, 0.09f, Wave.Square, 0.12f, 0.06f);
            });
            clips["hit"] = BuildClip("sfx_hit", 0.18f, buf =>
            {
                AddNoise(buf, 0.15f, 0.55f, 300f, 1.0f, true, 0f);
                AddTone(buf, 200f, 80f, 0.10f, Wave.Saw, 0.18f, 0f);
            });
            clips["hurt"] = BuildClip("sfx_hurt", 0.28f, buf =>
                AddTone(buf, 220f, 70f, 0.25f, Wave.Saw, 0.22f, 0f));
            clips["ui"] = BuildClip("sfx_ui", 0.07f, buf =>
                AddTone(buf, 520f, 520f, 0.05f, Wave.Square, 0.09f, 0f));
            clips["drink"] = BuildClip("sfx_drink", 0.23f, buf =>
            {
                AddNoise(buf, 0.20f, 0.30f, 1500f, 1.2f, true, 0f);
                AddTone(buf, 400f, 700f, 0.15f, Wave.Sine, 0.12f, 0f);
            });
            clips["eat"] = BuildClip("sfx_eat", 0.13f, buf =>
            {
                AddNoise(buf, 0.10f, 0.40f, 700f, 1.0f, true, 0f);
                AddTone(buf, 300f, 300f, 0.10f, Wave.Square, 0.09f, 0f);
            });
            clips["craft"] = BuildClip("sfx_craft", 0.32f, buf =>
            {
                AddTone(buf, 520f, 520f, 0.08f, Wave.Square, 0.11f, 0f);
                AddTone(buf, 660f, 660f, 0.08f, Wave.Square, 0.11f, 0.08f);
                AddTone(buf, 880f, 880f, 0.12f, Wave.Square, 0.12f, 0.16f);
            });
            clips["die"] = BuildClip("sfx_die", 0.65f, buf =>
                AddTone(buf, 330f, 70f, 0.60f, Wave.Saw, 0.22f, 0f));
            clips["place"] = BuildClip("sfx_place", 0.13f, buf =>
            {
                AddNoise(buf, 0.10f, 0.40f, 300f, 1.0f, true, 0f);
                AddTone(buf, 180f, 180f, 0.10f, Wave.Square, 0.11f, 0f);
            });
            clips["splash"] = BuildClip("sfx_splash", 0.38f, buf =>
            {
                AddNoise(buf, 0.35f, 0.55f, 1100f, 0.9f, true, 0f);
                AddNoise(buf, 0.25f, 0.30f, 2400f, 1.0f, true, 0f);
                AddTone(buf, 180f, 90f, 0.20f, Wave.Sine, 0.10f, 0f);
            });
            clips["hiss"] = BuildClip("sfx_hiss", 1.15f, buf =>
            {
                AddNoise(buf, 1.10f, 0.28f, 4200f, 0.9f, true, 0f);
                AddNoise(buf, 0.60f, 0.18f, 6500f, 1.0f, true, 0f);
            });
            clips["bite"] = BuildClip("sfx_bite", 0.18f, buf =>
            {
                AddNoise(buf, 0.15f, 0.40f, 900f, 1.0f, true, 0f);
                AddTone(buf, 300f, 180f, 0.10f, Wave.Sine, 0.12f, 0f);
            });
            clips["reel"] = BuildClip("sfx_reel", 0.06f, buf =>
                AddNoise(buf, 0.05f, 0.15f, 3500f, 1.4f, true, 0f));
            clips["snap"] = BuildClip("sfx_snap", 0.14f, buf =>
            {
                AddTone(buf, 1200f, 300f, 0.08f, Wave.Square, 0.14f, 0f);
                AddNoise(buf, 0.10f, 0.50f, 4000f, 1.2f, true, 0f);
            });
            clips["catch"] = BuildClip("sfx_catch", 0.44f, buf =>
            {
                AddTone(buf, 523f, 523f, 0.10f, Wave.Square, 0.12f, 0f);
                AddTone(buf, 659f, 659f, 0.10f, Wave.Square, 0.12f, 0.10f);
                AddTone(buf, 784f, 784f, 0.20f, Wave.Square, 0.13f, 0.20f);
            });
            clips["cast"] = BuildClip("sfx_cast", 0.32f, buf =>
                AddNoise(buf, 0.30f, 0.25f, 2500f, 1.0f, true, 0f));

            clips["thunder"] = BuildClip("sfx_thunder", 1.80f, buf =>
            {
                AddNoise(buf, 1.75f, 0.65f, 110f, 0.6f, false, 0f);
                AddTone(buf, 58f, 32f, 1.40f, Wave.Sine, 0.25f, 0f);
            });
            clips["chug"] = BuildClip("sfx_chug", 0.16f, buf =>
            {
                AddNoise(buf, 0.12f, 0.18f, 240f, 0.9f, false, 0f);
                AddTone(buf, 72f, 42f, 0.14f, Wave.Triangle, 0.16f, 0f);
            });

            // Footsteps
            clips["step_wade"] = BuildClip("step_wade", 0.16f, buf =>
            {
                AddNoise(buf, 0.14f, 0.28f, 1300f, 1.0f, true, 0f);
                AddNoise(buf, 0.07f, 0.14f, 3000f, 1.1f, true, 0f);
            });
            clips["step_snow"] = BuildClip("step_snow", 0.11f, buf =>
            {
                AddNoise(buf, 0.09f, 0.20f, 1100f, 1.0f, true, 0f);
                AddNoise(buf, 0.06f, 0.12f, 2600f, 1.1f, true, 0f);
            });
            clips["step_sand"] = BuildClip("step_sand", 0.12f, buf =>
                AddNoise(buf, 0.10f, 0.14f, 3300f, 1.0f, true, 0f));
            clips["step_rock"] = BuildClip("step_rock", 0.08f, buf =>
            {
                AddNoise(buf, 0.05f, 0.22f, 650f, 1.0f, true, 0f);
                AddTone(buf, 170f, 110f, 0.04f, Wave.Square, 0.06f, 0f);
            });
            clips["step_forest"] = BuildClip("step_forest", 0.13f, buf =>
            {
                AddNoise(buf, 0.11f, 0.15f, 2300f, 1.0f, true, 0f);
                AddNoise(buf, 0.05f, 0.08f, 900f, 1.0f, true, 0f);
            });
            clips["step_grass"] = BuildClip("step_grass", 0.10f, buf =>
                AddNoise(buf, 0.08f, 0.13f, 1700f, 1.0f, true, 0f));

            // Seamless looping rain / wind ambient
            clips["_rainHi"] = BuildLoopClip("_rainHi", 2.0f, 2600f, 0.5f, true);
            clips["_rainLo"] = BuildLoopClip("_rainLo", 2.0f, 650f, 0.7f, false);
            clips["_wind"] = BuildLoopClip("_wind", 2.0f, 420f, 1.2f, true);

            // Music base voices
            musicTriClip = BuildClip("mus_tri", 0.52f, buf =>
                AddTone(buf, 261.63f, 261.63f, 0.50f, Wave.Triangle, 0.90f, 0f));
            musicBassClip = BuildClip("mus_bass", 1.25f, buf =>
                AddTone(buf, 110f, 110f, 1.20f, Wave.Sine, 0.90f, 0f));
        }

        private AudioClip BuildClip(string name, float lengthSec, Action<float[]> render)
        {
            int n = Mathf.Max(64, Mathf.CeilToInt(lengthSec * SampleRate));
            float[] buf = new float[n];
            render(buf);
            for (int i = 0; i < n; i++) buf[i] = Mathf.Clamp(buf[i], -1f, 1f);
            AudioClip clip = AudioClip.Create(name, n, 1, SampleRate, false);
            clip.SetData(buf, 0);
            return clip;
        }

        private AudioClip BuildLoopClip(string name, float lengthSec, float freq, float q, bool bandpass)
        {
            int n = Mathf.CeilToInt(lengthSec * SampleRate);
            float[] raw = new float[n];
            for (int i = 0; i < n; i++) raw[i] = (float)(rng.NextDouble() * 2.0 - 1.0);
            float[] filtered = new float[n];
            ApplyBiquad(raw, filtered, freq, q, bandpass);
            // Crossfade loop seam (first/last 512 samples)
            int cf = Mathf.Min(512, n / 4);
            for (int i = 0; i < cf; i++)
            {
                float t = i / (float)cf;
                float a = filtered[i];
                float b = filtered[n - cf + i];
                filtered[i] = Mathf.Lerp(b, a, t);
            }
            AudioClip clip = AudioClip.Create(name, n, 1, SampleRate, false);
            clip.SetData(filtered, 0);
            return clip;
        }

        private static void AddTone(float[] buf, float fStart, float fEnd, float dur, Wave wave, float gain, float delay)
        {
            int startIdx = Mathf.Max(0, Mathf.FloorToInt(delay * SampleRate));
            int len = Mathf.Max(1, Mathf.FloorToInt(dur * SampleRate));
            int endIdx = Mathf.Min(buf.Length, startIdx + len);
            double phase = 0.0;
            float invRate = 1f / SampleRate;
            for (int i = startIdx; i < endIdx; i++)
            {
                float u = (i - startIdx) / (float)len;
                float f = fStart * Mathf.Pow(Mathf.Max(40f, fEnd) / Mathf.Max(40f, fStart), u);
                phase += f * invRate;
                float p = (float)(phase - Math.Floor(phase));
                float s;
                switch (wave)
                {
                    case Wave.Square: s = p < 0.5f ? 1f : -1f; break;
                    case Wave.Saw: s = p * 2f - 1f; break;
                    case Wave.Triangle: s = 1f - 4f * Mathf.Abs(p - 0.5f); break;
                    default: s = Mathf.Sin(p * 6.2831853f); break;
                }
                float atk = Mathf.Min(1f, (i - startIdx) / (0.004f * SampleRate));
                float env = atk * Mathf.Pow(0.001f, u);
                buf[i] += s * gain * env;
            }
        }

        private void AddNoise(float[] buf, float dur, float gain, float freq, float q, bool bandpass, float delay)
        {
            int startIdx = Mathf.Max(0, Mathf.FloorToInt(delay * SampleRate));
            int len = Mathf.Max(1, Mathf.FloorToInt(dur * SampleRate));
            int endIdx = Mathf.Min(buf.Length, startIdx + len);
            int actual = endIdx - startIdx;
            if (actual <= 0) return;

            float[] raw = new float[actual];
            for (int i = 0; i < actual; i++) raw[i] = (float)(rng.NextDouble() * 2.0 - 1.0);
            float[] filt = new float[actual];
            ApplyBiquad(raw, filt, freq, q, bandpass);

            for (int i = 0; i < actual; i++)
            {
                float u = i / (float)actual;
                float atk = Mathf.Min(1f, i / (0.004f * SampleRate));
                float env = atk * Mathf.Pow(0.001f, u);
                buf[startIdx + i] += filt[i] * gain * env;
            }
        }

        private static void ApplyBiquad(float[] src, float[] dst, float freq, float q, bool bandpass)
        {
            float w0 = 2f * Mathf.PI * Mathf.Clamp(freq, 40f, SampleRate * 0.45f) / SampleRate;
            float cos = Mathf.Cos(w0);
            float alpha = Mathf.Sin(w0) / (2f * Mathf.Max(0.2f, q));
            float a0 = 1f + alpha;
            float a1 = (-2f * cos) / a0;
            float a2 = (1f - alpha) / a0;
            float b0, b1, b2;
            if (bandpass)
            {
                b0 = alpha / a0;
                b1 = 0f;
                b2 = -alpha / a0;
            }
            else
            {
                b0 = ((1f - cos) * 0.5f) / a0;
                b1 = (1f - cos) / a0;
                b2 = ((1f - cos) * 0.5f) / a0;
            }
            float x1 = 0f, x2 = 0f, y1 = 0f, y2 = 0f;
            for (int i = 0; i < src.Length; i++)
            {
                float x0 = src[i];
                float y0 = b0 * x0 + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                dst[i] = y0;
                x2 = x1; x1 = x0;
                y2 = y1; y1 = y0;
            }
        }
    }
}
