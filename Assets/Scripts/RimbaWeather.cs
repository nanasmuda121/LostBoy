using System.Collections.Generic;
using UnityEngine;

namespace RimbaSunyi
{
    public sealed class WeatherSystem
    {
        public enum WType { Clear, Cloud, Rain, Storm, Snow }
        public WType cur = WType.Clear;
        public float t = 90f, cl, k, K, wind = 0.12f, wg, flash;
        public string pt = "rain";
        public Biome bm = Biome.Grassland;
        public bool dry, dc = true, wc = true;
        public float shel;
        public float bx, bz, bt;
        public LineRenderer bolt;

        private readonly RimbaGame g;
        private readonly List<Transform> clouds = new List<Transform>();
        private Material cloudMat, skyMat, starMat;
        private Transform skyDome, starPivot;
        private ParticleSystem rain, snow;
        private Light sun, amb;
        private Color pA = new Color(0.7f, 0.82f, 0.95f), pB = new Color(0.45f, 0.68f, 0.95f), pC = new Color(0.22f, 0.48f, 0.9f);
        private float sf, nf, lt = 8f, splashAccum;
        private bool duskFed;
        private string wxWord = "Cerah";
        private string tempColor = "#fff3cf";
        private float lightLevel = 1f;

        private struct ThunderEvt { public float t, v; }
        private readonly List<ThunderEvt> thunders = new List<ThunderEvt>();

        public Color HorizonColor { get { return pA; } }
        public Color ZenithColor { get { return pC; } }
        public string WeatherWord { get { return wxWord; } }
        public string TempColor { get { return tempColor; } }
        public float LightLevel { get { return lightLevel; } }

        public WeatherSystem(RimbaGame game) { g = game; }

        public void Init(Light sunLight, Light ambient)
        {
            sun = sunLight;
            amb = ambient;
            RimbaTextures.Ensure();

            // Sky dome sphere
            skyMat = RimbaMaterials.Load("RimbaSkyDome", "Rimba/SkyDome");
            GameObject skyGo = GameObject.CreatePrimitive(PrimitiveType.Sphere);
            skyGo.name = "SkyDome";
            Object.Destroy(skyGo.GetComponent<Collider>());
            skyGo.transform.SetParent(g.transform, false);
            skyGo.transform.localScale = Vector3.one * 460f;
            MeshRenderer skyMr = skyGo.GetComponent<MeshRenderer>();
            skyMr.sharedMaterial = skyMat;
            skyMr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            skyMr.receiveShadows = false;
            skyDome = skyGo.transform;

            // Star field mesh (600 crisp star quads in upper hemisphere)
            starMat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            starMat.mainTexture = RimbaTextures.CircleSoft;
            GameObject starGo = new GameObject("Stars");
            starGo.transform.SetParent(g.transform, false);
            starGo.AddComponent<MeshFilter>().sharedMesh = BuildStarsMesh(600, 220f);
            MeshRenderer smr = starGo.AddComponent<MeshRenderer>();
            smr.sharedMaterial = starMat;
            smr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            smr.receiveShadows = false;
            starPivot = starGo.transform;

            // Low-poly clouds
            cloudMat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            cloudMat.color = new Color(0.95f, 0.96f, 0.98f, 0.92f);
            GameObject cloudRoot = new GameObject("Clouds");
            cloudRoot.transform.SetParent(g.transform, false);
            for (int i = 0; i < 30; i++)
            {
                GameObject c = new GameObject("Cloud" + i);
                c.transform.SetParent(cloudRoot.transform, false);
                for (int j = 0; j < 4; j++)
                {
                    GameObject q = GameObject.CreatePrimitive(PrimitiveType.Sphere);
                    Object.Destroy(q.GetComponent<Collider>());
                    q.transform.SetParent(c.transform, false);
                    q.transform.localPosition = new Vector3((j - 1.5f) * 5f + Random.Range(-1f, 1f), Random.Range(-0.5f, 1.5f), Random.Range(-2f, 2f));
                    q.transform.localScale = new Vector3(Random.Range(5f, 8f), Random.Range(2f, 3f), Random.Range(3.5f, 5.5f));
                    MeshRenderer cmr = q.GetComponent<MeshRenderer>();
                    cmr.sharedMaterial = cloudMat;
                    cmr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
                    cmr.receiveShadows = false;
                }
                c.transform.position = new Vector3(Random.Range(-120f, 120f), Random.Range(48f, 62f), Random.Range(-120f, 120f));
                clouds.Add(c.transform);
            }

            // Rain and snow particles
            rain = MakeParticles("Rain", 1200, 0.08f, 22f, new Color(0.84f, 0.91f, 1f, 0.55f), true);
            snow = MakeParticles("Snow", 600, 0.14f, 1.8f, new Color(1f, 1f, 1f, 0.92f), false);

            // Lightning line
            GameObject boltGo = new GameObject("Lightning");
            boltGo.transform.SetParent(g.transform, false);
            bolt = boltGo.AddComponent<LineRenderer>();
            bolt.positionCount = 15;
            bolt.startWidth = 0.35f;
            bolt.endWidth = 0.25f;
            Material bMat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            bMat.color = RM.Hex(0xdfe8ff);
            bolt.sharedMaterial = bMat;
            bolt.enabled = false;
        }

        private static Mesh BuildStarsMesh(int count, float radius)
        {
            MeshBuilder mb = new MeshBuilder();
            RM.Mulberry rnd = new RM.Mulberry(991);
            for (int i = 0; i < count; i++)
            {
                float u = rnd.Next(), v = rnd.Next() * RM.TAU;
                float y = 0.04f + u * 0.96f;
                float r = Mathf.Sqrt(1f - y * y);
                Vector3 pos = new Vector3(Mathf.Cos(v) * r * radius, y * radius, Mathf.Sin(v) * r * radius);
                float sz = 0.8f + rnd.Next() * 1.1f;
                mb.AddCard(pos, -pos.normalized, 0f, sz, sz, Color.white, 0);
            }
            return mb.Build();
        }

        private ParticleSystem MakeParticles(string name, int count, float size, float speed, Color col, bool stretch)
        {
            GameObject go = new GameObject(name);
            go.transform.SetParent(g.transform, false);
            ParticleSystem ps = go.AddComponent<ParticleSystem>();
            var main = ps.main;
            main.maxParticles = count;
            main.loop = true;
            main.playOnAwake = true;
            main.startLifetime = stretch ? 0.9f : 4.5f;
            main.startSpeed = speed;
            main.startSize = size;
            main.simulationSpace = ParticleSystemSimulationSpace.World;
            main.gravityModifier = 0f;
            var em = ps.emission;
            em.rateOverTime = 0f;
            var sh = ps.shape;
            sh.shapeType = ParticleSystemShapeType.Box;
            sh.scale = new Vector3(26f, 1f, 26f);
            var vel = ps.velocityOverLifetime;
            vel.enabled = true;
            vel.x = stretch ? 4.5f : 0.8f;
            vel.y = -speed;
            vel.z = stretch ? 2.5f : 0.4f;

            ParticleSystemRenderer renderer = ps.GetComponent<ParticleSystemRenderer>();
            if (stretch)
            {
                renderer.renderMode = ParticleSystemRenderMode.Stretch;
                renderer.lengthScale = 6f;
                renderer.velocityScale = 0.06f;
            }
            Material mat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            mat.mainTexture = RimbaTextures.CircleSoft;
            mat.color = col;
            renderer.sharedMaterial = mat;
            return ps;
        }

        public void Reset(bool dayCycle, bool weatherCycle, bool fromSave, float[] w)
        {
            dc = dayCycle; wc = weatherCycle;
            if (fromSave && w != null && w.Length >= 5)
            {
                cur = (WType)Mathf.Clamp(Mathf.RoundToInt(w[0]), 0, 4);
                t = w[1]; cl = w[2]; k = w[3]; wg = w[4];
            }
            else { cur = WType.Clear; t = 90f + Random.Range(0f, 90f); cl = k = wg = 0f; }
            if (!wc) { cur = WType.Clear; cl = k = wg = 0f; }
            wind = cur == WType.Clear ? 0.12f : cur == WType.Cloud ? 0.35f : cur == WType.Rain ? 0.5f : 1f;
            K = k * (dry ? 0.15f : 1f);
            flash = 0f; lt = 8f; thunders.Clear();
            if (bolt != null) bolt.enabled = false;
            if (rain != null) { var em = rain.emission; em.rateOverTime = 0f; }
            if (snow != null) { var em = snow.emission; em.rateOverTime = 0f; }
        }

        public float[] Save()
        {
            return new[] { (float)cur, Mathf.Round(t), cl, k, wg };
        }

        public float DayLight()
        {
            return RM.Clamp01(Mathf.Cos((g.T - 0.25f) * RM.TAU) * 1.3f + 0.25f);
        }

        private void Palette()
        {
            float e = Mathf.Cos((g.T - 0.25f) * RM.TAU);
            float[] keys = { -0.4f, -0.18f, -0.06f, 0.02f, 0.14f, 0.38f };
            float[,] c =
            {
                {0.03f,0.05f,0.12f, 0.02f,0.03f,0.09f, 0.01f,0.015f,0.05f},
                {0.12f,0.08f,0.26f, 0.06f,0.05f,0.18f, 0.02f,0.025f,0.09f},
                {0.6f,0.22f,0.45f, 0.32f,0.15f,0.42f, 0.09f,0.08f,0.26f},
                {1f,0.42f,0.2f, 0.82f,0.28f,0.48f, 0.24f,0.18f,0.52f},
                {1f,0.68f,0.4f, 0.82f,0.55f,0.66f, 0.32f,0.4f,0.74f},
                {0.7f,0.82f,0.95f, 0.45f,0.68f,0.95f, 0.22f,0.48f,0.9f}
            };
            int i = 0;
            while (i < keys.Length - 2 && e > keys[i + 1]) i++;
            float u = RM.Clamp01((e - keys[i]) / (keys[i + 1] - keys[i]));
            float q = RM.Smooth(u);
            pA = new Color(RM.Lerp(c[i, 0], c[i + 1, 0], q), RM.Lerp(c[i, 1], c[i + 1, 1], q), RM.Lerp(c[i, 2], c[i + 1, 2], q));
            pB = new Color(RM.Lerp(c[i, 3], c[i + 1, 3], q), RM.Lerp(c[i, 4], c[i + 1, 4], q), RM.Lerp(c[i, 5], c[i + 1, 5], q));
            pC = new Color(RM.Lerp(c[i, 6], c[i + 1, 6], q), RM.Lerp(c[i, 7], c[i + 1, 7], q), RM.Lerp(c[i, 8], c[i + 1, 8], q));
            sf = Mathf.Exp(-Mathf.Pow((e - 0.03f) / 0.17f, 2f)) * (1f - 0.65f * cl);
            nf = RM.Clamp01((-e - 0.08f) * 5f) * (1f - 0.75f * cl);

            if (cl > 0.01f || flash > 0.01f)
            {
                pA = Desaturate(pA, cl, flash);
                pB = Desaturate(pB, cl, flash);
                pC = Desaturate(pC, cl, flash);
            }
        }

        private static Color Desaturate(Color col, float c, float f)
        {
            float lm = (col.r * 0.3f + col.g * 0.59f + col.b * 0.11f) * (1f - 0.32f * c);
            float m = c * 0.8f;
            col = Color.Lerp(col, new Color(lm * 0.93f, lm * 0.98f, lm * 1.06f), m);
            if (f > 0.01f) col = Color.Lerp(col, Color.white, f * 0.75f);
            return col;
        }

        public void StepSky(float dt)
        {
            Palette();
            float e = Mathf.Cos((g.T - 0.25f) * RM.TAU);
            float l = DayLight() * (1f - 0.38f * cl);
            lightLevel = l;
            float a = (g.T - 0.25f) * RM.TAU;
            float sx = Mathf.Sin(a) * 90f, sy = Mathf.Cos(a) * 90f;
            Vector3 sunDir = new Vector3(sx, sy, 25f).normalized;
            Vector3 moonDir = -sunDir;
            Vector3 camPos = g.Cam != null ? g.Cam.transform.position : g.PlayerPos;

            if (skyDome != null)
            {
                skyDome.position = camPos;
                skyMat.SetColor("_HorColor", pA);
                skyMat.SetColor("_MidColor", pB);
                skyMat.SetColor("_ZenColor", pC);
                skyMat.SetVector("_SunDir", sunDir);
                skyMat.SetVector("_MoonDir", moonDir);
                skyMat.SetFloat("_SunsetFactor", sf);
                skyMat.SetFloat("_NightFactor", nf);
                skyMat.SetFloat("_GlowK", (sf * 1.1f + 0.25f * RM.Clamp01(e * 2f)) * (1f - 0.8f * cl));
                skyMat.SetFloat("_CloudCover", cl);
            }

            if (starPivot != null)
            {
                starPivot.position = camPos;
                starPivot.rotation = Quaternion.Euler(0f, g.T * 180f, 0f);
                starMat.color = new Color(1f, 1f, 1f, nf * 0.9f);
                starPivot.gameObject.SetActive(nf > 0.02f);
            }

            if (g.Cam != null) g.Cam.backgroundColor = pA;
            RenderSettings.fogColor = pA;

            if (sun != null)
            {
                bool dy = e >= 0f;
                Vector3 lightDir = dy ? sunDir : moonDir;
                if (lightDir.y < 0.15f) lightDir = new Vector3(lightDir.x, 0.15f, lightDir.z).normalized;
                sun.transform.rotation = Quaternion.LookRotation(-lightDir);
                sun.color = dy ? new Color(1f, RM.Lerp(0.93f, 0.5f, sf), RM.Lerp(0.82f, 0.28f, sf)) : RM.Hex(0x9fb4ff);
                sun.intensity = (dy ? 0.9f * RM.Clamp01(e * 3f) : 0.28f * RM.Clamp01(-e * 3f)) * (g.Gfx >= 3 ? 1.35f : 1f);
            }
            if (amb != null)
            {
                float ambI = (0.5f - 0.3f * g.Dark) * (1f - l) + 0.7f * l;
                RenderSettings.ambientLight = new Color(RM.Lerp(1f, 0.82f, sf), RM.Lerp(1f, 0.64f, sf), RM.Lerp(1f, 0.92f, sf)) * ambI;
                amb.intensity = 0f;
            }

            cloudMat.color = new Color(
                RM.Lerp(0.2f + 0.8f * l, 1f, sf * 0.8f) * (1f - 0.55f * cl),
                RM.Lerp(0.24f + 0.76f * l, 0.58f, sf * 0.8f) * (1f - 0.55f * cl),
                RM.Lerp(0.38f + 0.62f * l, 0.66f, sf * 0.8f) * (1f - 0.55f * cl),
                0.92f);

            if (g.Started && g.T > 0.25f && !duskFed && e < 0.3f && e > 0f) { duskFed = true; g.Feed("Senja tiba..."); }
            if (e > 0.5f || g.T < 0.25f) duskFed = false;

            foreach (Transform c in clouds)
            {
                c.position += Vector3.right * (dt * 1.5f);
                float dx = c.position.x - g.PlayerPos.x, dz = c.position.z - g.PlayerPos.z;
                if (dx > 120f) c.position -= new Vector3(240f, 0f, 0f);
                else if (dx < -120f) c.position += new Vector3(240f, 0f, 0f);
                if (dz > 120f) c.position -= new Vector3(0f, 0f, 240f);
                else if (dz < -120f) c.position += new Vector3(0f, 0f, 240f);
                c.gameObject.SetActive(g.ShowClouds);
                float sc = 1f + 0.6f * cl;
                c.localScale = new Vector3(sc, 1f + 0.5f * cl, sc);
            }
        }

        public void Step(float dt)
        {
            if (dc)
            {
                g.T += dt / 300f * (0.5f + 0.5f * Mathf.Min(1f, Mathf.Abs(Mathf.Cos((g.T - 0.25f) * RM.TAU)) / 0.4f));
                if (g.T >= 1f) { g.T -= 1f; g.Day++; g.Feed("Hari ke-" + g.Day); }
            }
            else
            {
                g.T += dt / 300f * 0.9f;
                if (g.T > 0.42f) { g.T = 0.08f; g.Day++; g.Feed("Hari ke-" + g.Day); }
                else if (g.T < 0.08f) g.T = 0.12f;
            }

            if (Time.frameCount % 20 == 0)
            {
                bm = WorldGen.Info(g.PlayerPos.x, g.PlayerPos.z, g.Seed).b;
                float am = (GameData.Ambient.ContainsKey(bm) ? GameData.Ambient[bm] : 20f) + (DayLight() - 0.5f) * 13f;
                pt = (bm == Biome.Snow || am < 0f) ? "snow" : "rain";
                dry = bm == Biome.Desert;
                float sh = 0f;
                if (g.World.TentCover(g.PlayerPos.x, g.PlayerPos.z)) sh = 1f;
                if (sh < 0.5f && g.Boat == null)
                {
                    foreach (var ch in g.World.chunks.Values)
                        for (int i = 0; i < ch.objs.Count; i++)
                        {
                            WorldObject o = ch.objs[i];
                            if (GameData.TreeHeight.ContainsKey(o.type) &&
                                (o.x - g.PlayerPos.x) * (o.x - g.PlayerPos.x) + (o.z - g.PlayerPos.z) * (o.z - g.PlayerPos.z) < 2.3f * 2.3f)
                            {
                                sh = 0.55f;
                                break;
                            }
                        }
                }
                shel = sh;
            }

            float[] durMin = { 120f, 60f, 90f, 50f };
            float[] durMax = { 260f, 140f, 200f, 110f };
            if (wc)
            {
                t -= dt;
                if (t <= 0f)
                {
                    WType pick = PickNext();
                    cur = pick;
                    int idx = Mathf.Clamp((int)cur, 0, 3);
                    t = Random.Range(durMin[idx], durMax[idx]);
                    if (g.Started)
                    {
                        g.Feed(pick == WType.Clear ? "Cuaca cerah kembali" :
                               pick == WType.Cloud ? "Langit mulai mendung" :
                               pick == WType.Rain ? (pt == "snow" ? "Salju mulai turun" : "Hujan mulai turun") :
                               (pt == "snow" ? "Badai salju datang!" : "Badai datang!"));
                    }
                }
            }
            float targetCl = cur == WType.Clear ? 0f : cur == WType.Cloud ? 0.55f : cur == WType.Rain ? 0.85f : 1f;
            float targetK = (cur == WType.Clear || cur == WType.Cloud) ? 0f : cur == WType.Rain ? 0.6f : 1f;
            float targetWind = cur == WType.Clear ? 0.12f : cur == WType.Cloud ? 0.35f : cur == WType.Rain ? 0.5f : 1f;
            cl += (targetCl - cl) * Mathf.Min(1f, dt * 0.25f);
            k += (targetK - k) * Mathf.Min(1f, dt * 0.3f);
            wind += (targetWind - wind) * Mathf.Min(1f, dt * 0.2f);
            K = k * (dry ? 0.15f : 1f);
            wg = RM.Clamp01(wg + (K > 0.1f ? K * dt * 0.04f : -dt * 0.012f));
            flash *= Mathf.Exp(-dt * 6f);

            if (wc && cur == WType.Storm && k > 0.6f)
            {
                lt -= dt;
                if (lt <= 0f) { lt = 3f + Random.Range(0f, 9f); Strike(); }
            }
            for (int i = thunders.Count - 1; i >= 0; i--)
            {
                ThunderEvt te = thunders[i];
                te.t -= dt;
                if (te.t <= 0f) { g.Sfx("thunder", te.v); thunders.RemoveAt(i); }
                else thunders[i] = te;
            }

            wxWord = K > 0.25f && cur != WType.Clear
                ? (cur == WType.Storm ? (pt == "snow" ? "Badai salju" : "Badai") : (pt == "snow" ? "Salju" : "Hujan"))
                : (cl > 0.35f ? "Berawan" : "Cerah");
            tempColor = g.Player.s.tp < 35.2f ? "#7ec8ff" : g.Player.s.tp > 38.2f ? "#ff9a6a" : "#fff3cf";
        }

        private WType PickNext()
        {
            float r = Random.value;
            switch (cur)
            {
                case WType.Clear: return r < 0.35f ? WType.Clear : WType.Cloud;
                case WType.Cloud: return r < 0.3f ? WType.Clear : r < 0.75f ? WType.Rain : r < 0.85f ? WType.Cloud : WType.Storm;
                case WType.Rain: return r < 0.45f ? WType.Cloud : r < 0.65f ? WType.Storm : r < 0.75f ? WType.Rain : WType.Clear;
                default: return r < 0.55f ? WType.Rain : WType.Cloud;
            }
        }

        private void Strike()
        {
            Vector3 pos = g.Cam != null ? g.Cam.transform.position : g.PlayerPos;
            float a = g.Yaw + (Random.value - 0.5f) * 2.4f;
            float d = 55f + Random.Range(0f, 80f);
            float x = pos.x + Mathf.Sin(a) * d, z = pos.z + Mathf.Cos(a) * d;
            float groundY = Mathf.Max(g.World.H(x, z), -0.35f);
            bolt.positionCount = 15;
            float px = 0f, pz = 0f;
            for (int i = 0; i <= 14; i++)
            {
                px += (Random.value - 0.5f) * 10f;
                pz += (Random.value - 0.5f) * 10f;
                bolt.SetPosition(i, new Vector3(x + px, groundY + 100f - i * 100f / 14f, z + pz));
            }
            bolt.enabled = true;
            bx = x; bz = z; flash = 1f; bt = 0.16f;
            thunders.Add(new ThunderEvt { t = d / 70f, v = RM.Clamp(1.2f - d / 160f, 0.3f, 1f) });
        }

        public void StepVisuals(float dt)
        {
            g.World.FireStep(dt, RainX());
            StepSky(dt);

            if (bt > 0f)
            {
                bt -= dt;
                bolt.enabled = bt > 0f;
            }
            if (sun != null)
            {
                float ovs = RM.Smooth(cl);
                sun.intensity *= Mathf.Max(0.04f, 1f - 0.9f * ovs - 0.06f * K);
                if (flash > 0.01f)
                {
                    RenderSettings.ambientLight += Color.white * (flash * 0.65f);
                    sun.intensity += flash * 1.3f;
                }
            }

            float fb = g.FogBase * (1f - 0.5f * K - 0.2f * cl);
            RenderSettings.fogEndDistance = fb;
            RenderSettings.fogStartDistance = fb * 0.2f;

            bool isSnow = pt == "snow";
            float rainScale = g.Gfx <= 0 ? 0.35f : g.Gfx == 1 ? 0.6f : 1f;
            float rainRate = (K > 0.03f && !isSnow) ? K * 900f * rainScale : 0f;
            float snowRate = (K > 0.03f && isSnow) ? K * 420f * rainScale : 0f;

            Vector3 camFollow = g.PlayerPos + new Vector3(0f, 15f, 0f);
            if (rain != null)
            {
                rain.transform.position = camFollow;
                var e = rain.emission;
                e.rateOverTime = rainRate;
                if (rainRate > 0f && !rain.isPlaying) rain.Play();
            }
            if (snow != null)
            {
                snow.transform.position = camFollow;
                var e = snow.emission;
                e.rateOverTime = snowRate;
                if (snowRate > 0f && !snow.isPlaying) snow.Play();
            }

            // Rain ground splash ripples when Gfx >= 2
            if (g.Gfx >= 2 && K > 0.08f && !isSnow && g.Water != null)
            {
                splashAccum += K * 28f * dt;
                while (splashAccum >= 1f)
                {
                    splashAccum -= 1f;
                    float a = Random.value * RM.TAU, r = 1.5f + Random.value * 11f;
                    float rx = g.PlayerPos.x + Mathf.Cos(a) * r, rz = g.PlayerPos.z + Mathf.Sin(a) * r;
                    if (!g.World.TentCover(rx, rz))
                    {
                        float hy = g.World.H(rx, rz);
                        if (hy < -0.3f) g.Water.Ring(rx, rz, 0.12f, 0.7f, 0.45f, 0.45f);
                    }
                }
            }
        }

        public float RainX() { return K * (pt == "snow" ? 0.5f : 1f); }
    }
}
