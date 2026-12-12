using System.Collections.Generic;
using UnityEngine;

namespace RimbaSunyi
{
    public sealed class WaterSystem
    {
        private readonly RimbaGame g;
        private GameObject waterGo;
        private Material waterMat, ringMat, wakeMat;
        private Texture2D depthTex;
        private Color32[] depthPixels;
        private const int DpN = 96;
        private const float DpSize = 260f;
        private bool dpOk;
        private uint dpSeed;
        private float dpCenterX, dpCenterZ;

        private readonly Vector4[] boatPosArr = new Vector4[4];
        private readonly Vector4[] boatPoseArr = new Vector4[4];

        // Static wave table matching WV in script.js (zero per-frame GC)
        private static readonly float[] WaveDx = { 0.8f, -0.4f, 0.98f, -0.7f };
        private static readonly float[] WaveDz = { 0.6f, 0.92f, -0.2f, -0.71f };
        private static readonly float[] WaveK  = { 0.2856f, 0.449f, 0.698f, 0.898f };
        private static readonly float[] WaveW  = { 1.673f, 2.098f, 2.616f, 2.966f };
        private static readonly float[] WaveA  = { 0.5f, 0.3f, 0.17f, 0.08f };

        // Pooled ripple rings
        private sealed class Ripple
        {
            public GameObject go;
            public Material mat;
            public bool active;
            public float t, dur, s0, s1, op;
        }
        private readonly List<Ripple> rings = new List<Ripple>();
        private int ringIdx;

        // Splash particle system
        private ParticleSystem splashPS;
        private ParticleSystem.EmitParams emitParams;

        // Boat wake ribbon
        private const int WkN = 64;
        private const float WkLife = 4.2f;
        private struct WakeSample
        {
            public float t, d, sy, cy, cx, cz, bx, bz, k;
        }
        private readonly List<WakeSample> wkSamples = new List<WakeSample>(WkN);
        private float wkOdo, wkAcc, wkClk, wkSprayT;
        private bool wkOn;
        private WakeSample wkHead;
        private GameObject wakeGo;
        private Mesh wakeMesh;
        private readonly Vector3[] wkVerts = new Vector3[3 * WkN * 4];
        private readonly Color[] wkAux = new Color[3 * WkN * 4];

        private float fxX, fxZ, fxVy, rgT, stT;
        private bool fxAir;

        public WaterSystem(RimbaGame game) { g = game; }

        public void Init()
        {
            RimbaTextures.Ensure();
            waterMat = RimbaMaterials.Load("RimbaWater", "Rimba/Water");
            depthTex = new Texture2D(DpN, DpN, TextureFormat.RGBA32, false);
            depthTex.wrapMode = TextureWrapMode.Clamp;
            depthTex.filterMode = FilterMode.Bilinear;
            depthPixels = new Color32[DpN * DpN];
            waterMat.SetTexture("_DepthTex", depthTex);
            waterMat.SetTexture("_NormalTex", RimbaTextures.WaterNormal);

            waterGo = new GameObject("OceanWater");
            waterGo.transform.SetParent(g.transform, false);
            waterGo.AddComponent<MeshFilter>().sharedMesh = BuildOceanGrid(448f, 112);
            MeshRenderer mr = waterGo.AddComponent<MeshRenderer>();
            mr.sharedMaterial = waterMat;
            mr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            mr.receiveShadows = false;
            waterGo.transform.position = new Vector3(0f, -0.35f, 0f);

            // Ripple ring pool
            Mesh ringMesh = BuildQuadMesh();
            ringMat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            ringMat.mainTexture = RimbaTextures.SplashRing;
            for (int i = 0; i < 28; i++)
            {
                GameObject rgo = new GameObject("Ripple" + i);
                rgo.transform.SetParent(g.transform, false);
                rgo.transform.rotation = Quaternion.Euler(90f, 0f, 0f);
                rgo.AddComponent<MeshFilter>().sharedMesh = ringMesh;
                Material rm = new Material(ringMat);
                rm.color = new Color(0.9f, 0.97f, 1f, 0f);
                MeshRenderer rmr = rgo.AddComponent<MeshRenderer>();
                rmr.sharedMaterial = rm;
                rmr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
                rgo.SetActive(false);
                rings.Add(new Ripple { go = rgo, mat = rm });
            }

            // Splash droplet particle system
            GameObject spGo = new GameObject("WaterSplashes");
            spGo.transform.SetParent(g.transform, false);
            splashPS = spGo.AddComponent<ParticleSystem>();
            var main = splashPS.main;
            main.playOnAwake = false;
            main.loop = false;
            main.simulationSpace = ParticleSystemSimulationSpace.World;
            main.gravityModifier = 1.3f;
            main.maxParticles = 320;
            main.startLifetime = 0.85f;
            main.startSize = 0.1f;
            var em = splashPS.emission;
            em.enabled = false;
            var colLife = splashPS.colorOverLifetime;
            colLife.enabled = true;
            Gradient grad = new Gradient();
            grad.SetKeys(
                new[] { new GradientColorKey(Color.white, 0f), new GradientColorKey(new Color(0.45f, 0.82f, 1f), 1f) },
                new[] { new GradientAlphaKey(0.9f, 0f), new GradientAlphaKey(0f, 1f) });
            colLife.color = grad;
            ParticleSystemRenderer psr = spGo.GetComponent<ParticleSystemRenderer>();
            Material pMat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            pMat.mainTexture = RimbaTextures.CircleSoft;
            psr.sharedMaterial = pMat;

            // Wake mesh
            wakeMat = RimbaMaterials.Load("RimbaWake", "Rimba/Wake");
            wakeGo = new GameObject("BoatWake");
            wakeGo.transform.SetParent(g.transform, false);
            wakeMesh = new Mesh();
            wakeMesh.MarkDynamic();
            int[] idx = new int[3 * WkN * 6];
            Vector2[] dummyUv = new Vector2[3 * WkN * 4];
            for (int q = 0; q < 3 * WkN; q++)
            {
                int b = q * 4;
                int j = q * 6;
                idx[j] = b; idx[j + 1] = b + 1; idx[j + 2] = b + 2;
                idx[j + 3] = b + 1; idx[j + 4] = b + 3; idx[j + 5] = b + 2;
            }
            wakeMesh.vertices = wkVerts;
            wakeMesh.colors = wkAux;
            wakeMesh.uv = dummyUv;
            wakeMesh.triangles = idx;
            wakeMesh.bounds = new Bounds(Vector3.zero, Vector3.one * 2000f);
            wakeGo.AddComponent<MeshFilter>().sharedMesh = wakeMesh;
            MeshRenderer wmr = wakeGo.AddComponent<MeshRenderer>();
            wmr.sharedMaterial = wakeMat;
            wmr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            wakeGo.SetActive(false);
        }

        private static Mesh BuildOceanGrid(float size, int segs)
        {
            Mesh m = new Mesh();
            int vCount = (segs + 1) * (segs + 1);
            Vector3[] vs = new Vector3[vCount];
            int[] tris = new int[segs * segs * 6];
            float half = size * 0.5f;
            for (int j = 0; j <= segs; j++)
                for (int i = 0; i <= segs; i++)
                {
                    int k = j * (segs + 1) + i;
                    vs[k] = new Vector3(i / (float)segs * size - half, 0f, j / (float)segs * size - half);
                }
            int ti = 0;
            for (int j = 0; j < segs; j++)
                for (int i = 0; i < segs; i++)
                {
                    int a = j * (segs + 1) + i, b = a + 1, c = a + segs + 1, d = c + 1;
                    tris[ti++] = a; tris[ti++] = c; tris[ti++] = b;
                    tris[ti++] = b; tris[ti++] = c; tris[ti++] = d;
                }
            m.vertices = vs;
            m.triangles = tris;
            m.bounds = new Bounds(Vector3.zero, new Vector3(size, 10f, size));
            return m;
        }

        private static Mesh BuildQuadMesh()
        {
            Mesh m = new Mesh();
            m.vertices = new[] { new Vector3(-0.5f, -0.5f, 0), new Vector3(0.5f, -0.5f, 0), new Vector3(0.5f, 0.5f, 0), new Vector3(-0.5f, 0.5f, 0) };
            m.uv = new[] { Vector2.zero, Vector2.right, Vector2.one, Vector2.up };
            m.triangles = new[] { 0, 2, 1, 0, 3, 2 };
            return m;
        }

        public float WaveAmp(float x, float z)
        {
            float d = -0.35f - g.World.H(x, z);
            if (d <= 0.4f) return 0f;
            float t = RM.Clamp01((d - 0.4f) / 6.1f);
            return RM.Smooth(t) * 0.85f;
        }

        public float WaveHeight(float x, float z, float t)
        {
            float a = WaveAmp(x, z);
            if (a <= 0f) return 0f;
            float h = 0f;
            for (int i = 0; i < 4; i++)
                h += WaveA[i] * Mathf.Sin(WaveK[i] * (WaveDx[i] * x + WaveDz[i] * z) - WaveW[i] * t);
            return h * a;
        }

        public float SurfaceY(float x, float z)
        {
            return waterGo.transform.position.y + WaveHeight(x, z, g.Boats.waveTime);
        }

        private void RefreshDepthMap()
        {
            Vector3 cp = g.Cam != null ? g.Cam.transform.position : g.PlayerPos;
            if (dpOk && dpSeed == g.Seed && Mathf.Abs(cp.x - dpCenterX) < 35f && Mathf.Abs(cp.z - dpCenterZ) < 35f) return;
            dpOk = true;
            dpSeed = g.Seed;
            dpCenterX = Mathf.Round(cp.x / 5f) * 5f;
            dpCenterZ = Mathf.Round(cp.z / 5f) * 5f;
            for (int j = 0; j < DpN; j++)
                for (int i = 0; i < DpN; i++)
                {
                    float wx = dpCenterX + ((i + 0.5f) / DpN - 0.5f) * DpSize;
                    float wz = dpCenterZ + ((j + 0.5f) / DpN - 0.5f) * DpSize;
                    byte v = (byte)Mathf.RoundToInt(WaveAmp(wx, wz) * 255f);
                    depthPixels[j * DpN + i] = new Color32(v, 0, 0, 255);
                }
            depthTex.SetPixels32(depthPixels);
            depthTex.Apply(false, false);
            waterMat.SetVector("_DepthRegion", new Vector4(dpCenterX, dpCenterZ, DpSize, 0f));
        }

        public void ResetDepth() { dpOk = false; wkSamples.Clear(); wkOn = false; if (wakeGo != null) wakeGo.SetActive(false); }

        public void Ring(float x, float z, float s0, float s1, float dur, float op, float delay = 0f)
        {
            Ripple r = rings[ringIdx];
            ringIdx = (ringIdx + 1) % rings.Count;
            r.active = true;
            r.t = -delay;
            r.dur = dur;
            r.s0 = s0;
            r.s1 = s1;
            r.op = op;
            r.go.transform.position = new Vector3(x, waterGo.transform.position.y + 0.04f, z);
            r.go.SetActive(false);
        }

        public void DropParticle(Vector3 pos, Vector3 vel, float size, float life)
        {
            if (splashPS == null) return;
            emitParams.position = pos;
            emitParams.velocity = vel;
            emitParams.startSize = size;
            emitParams.startLifetime = life;
            emitParams.startColor = Color.white;
            splashPS.Emit(emitParams, 1);
        }

        public void Splash(float x, float z, float k)
        {
            float y = waterGo.transform.position.y + WaveHeight(x, z, g.Boats.waveTime) + 0.02f;
            int n = Mathf.RoundToInt(36 * k);
            for (int j = 0; j < n; j++)
            {
                float a = Random.value * RM.TAU, r = 0.2f + Random.value * 0.25f * k;
                float sp = (1.1f + Random.value * 2.1f) * k, up = (2.6f + Random.value * 3.6f) * k;
                DropParticle(new Vector3(x + Mathf.Cos(a) * r, y, z + Mathf.Sin(a) * r),
                    new Vector3(Mathf.Cos(a) * sp, up, Mathf.Sin(a) * sp), 0.07f + Random.value * 0.1f, 0.7f + Random.value * 0.5f);
            }
            Ring(x, z, 0.5f, 3f * k + 1f, 1.2f, 0.75f);
            Ring(x, z, 0.4f, 4.4f * k + 1f, 1.9f, 0.45f, 0.16f);
        }

        public void EmitWake(float dt, float sy, float cy, float bv, float maxV)
        {
            float sp = Mathf.Abs(bv);
            if (bv > 1.2f)
            {
                wkOdo += sp * dt;
                WakeSample s = new WakeSample
                {
                    t = wkClk, d = wkOdo, sy = sy, cy = cy,
                    cx = g.Player.s.x - sy * 3.5f, cz = g.Player.s.z - cy * 3.5f,
                    bx = g.Player.s.x + sy * 4.4f, bz = g.Player.s.z + cy * 4.4f,
                    k = RM.Clamp(sp / 8f, 0.25f, 1f)
                };
                wkHead = s;
                wkOn = true;
                wkAcc -= dt;
                if (wkAcc <= 0f)
                {
                    wkAcc = 0.07f;
                    wkSamples.Insert(0, s);
                    if (wkSamples.Count > WkN - 1) wkSamples.RemoveAt(wkSamples.Count - 1);
                }
            }
            else wkOn = false;

            wkSprayT -= dt;
            if (wkSprayT <= 0f && sp > 2.2f)
            {
                wkSprayT = 0.06f;
                float f = RM.Clamp01(sp / maxV);
                float wy = waterGo.transform.position.y + WaveHeight(g.Player.s.x, g.Player.s.z, g.Boats.waveTime) + 0.06f;
                if (bv > 0f)
                {
                    int n = Mathf.RoundToInt(2 + f * 5);
                    for (int j = 0; j < n; j++)
                    {
                        float sd = Random.value < 0.5f ? -1f : 1f;
                        float lat = sd * (1.1f + Random.value * 2.2f) * (0.5f + f);
                        float up = (1.8f + Random.value * 2.8f) * (0.5f + f * 0.8f);
                        float fw = sp * 0.8f + Random.value * 1.2f;
                        DropParticle(new Vector3(g.Player.s.x + sy * 3.4f + cy * sd * 0.7f, wy, g.Player.s.z + cy * 3.4f - sy * sd * 0.7f),
                            new Vector3(sy * fw + cy * lat, up, cy * fw - sy * lat), 0.06f + Random.value * 0.08f, 0.45f + Random.value * 0.4f);
                    }
                }
            }
        }

        private float BeamAt(float lz)
        {
            float u = (lz + 3.4f) / 8f;
            if (u < 0f || u > 1f) return 0f;
            float t = (u - 0.55f) / 0.45f;
            return u < 0.55f ? 1.3f * (0.82f + 0.18f * Mathf.Min(1f, u / 0.12f)) : 1.3f * Mathf.Pow(Mathf.Max(0f, 1f - t * t), 0.55f);
        }

        private void StepWake(float dt)
        {
            wkClk += dt;
            if (wkOn && wkClk - wkHead.t > 0.1f) wkOn = false;
            while (wkSamples.Count > 0 && wkClk - wkSamples[wkSamples.Count - 1].t > WkLife)
                wkSamples.RemoveAt(wkSamples.Count - 1);

            int total = (wkOn ? 1 : 0) + wkSamples.Count;
            if (total < 2) { wakeGo.SetActive(false); return; }

            float wy0 = waterGo.transform.position.y + 0.07f;
            for (int s = 0; s < 3; s++)
            {
                for (int i = 0; i < WkN; i++)
                {
                    int baseV = (s * WkN + i) * 4;
                    bool valid = i + 1 < total;
                    WakeSample A = default(WakeSample), B = default(WakeSample);
                    if (valid)
                    {
                        A = (wkOn && i == 0) ? wkHead : wkSamples[wkOn ? i - 1 : i];
                        B = wkSamples[wkOn ? i : i + 1];
                        if (A.t - B.t > 0.35f) valid = false;
                    }
                    if (!valid)
                    {
                        for (int v = 0; v < 4; v++) { wkVerts[baseV + v] = Vector3.zero; wkAux[baseV + v] = Color.clear; }
                        continue;
                    }
                    for (int e = 0; e < 2; e++)
                    {
                        WakeSample p = e == 0 ? A : B;
                        float age = wkClk - p.t, f = RM.Clamp01(age / WkLife), dist = wkOdo - p.d;
                        float ox, oz, off, hw, k;
                        if (s == 0) { ox = p.cx; oz = p.cz; off = 0f; hw = 0.5f + 1.5f * Mathf.Pow(f, 0.6f); k = p.k; }
                        else
                        {
                            float sg = s == 1 ? -1f : 1f;
                            ox = p.bx; oz = p.bz;
                            off = sg * (BeamAt(RM.Clamp(4.4f - dist, -3.3f, 4.6f)) * 0.97f + 0.24f * dist + 0.2f * age);
                            hw = 0.35f + 0.9f * Mathf.Pow(f, 0.7f);
                            k = p.k * 0.9f;
                        }
                        for (int q = 0; q < 2; q++)
                        {
                            float sd = q == 1 ? 1f : -1f;
                            float lat = off + sd * hw;
                            float x = ox + p.cy * lat, z = oz - p.sy * lat;
                            int idx = baseV + e * 2 + q;
                            wkVerts[idx] = new Vector3(x, wy0 + WaveHeight(x, z, g.Boats.waveTime), z);
                            wkAux[idx] = new Color(q, f, k, s == 0 ? 0f : 1f);
                        }
                    }
                }
            }
            wakeMesh.vertices = wkVerts;
            wakeMesh.colors = wkAux;
            wakeMat.SetFloat("_TimeVal", g.Boats.waveTime);
            wakeMat.SetFloat("_DayLevel", g.Weather.LightLevel);
            wakeGo.SetActive(true);
        }

        public void Step(float dt, float now)
        {
            g.Boats.waveTime = now;
            Vector3 pPos = g.PlayerPos;
            waterGo.transform.position = new Vector3(Mathf.Round(pPos.x / 2.5f) * 2.5f, -0.35f + Mathf.Sin(now) * 0.05f, Mathf.Round(pPos.z / 2.5f) * 2.5f);
            RefreshDepthMap();

            // Boat hull water exclusion uniforms (up to 4 nearest boats)
            int bi = 0;
            for (int i = 0; i < g.World.placed.Count && bi < 4; i++)
            {
                Placed p = g.World.placed[i];
                if (p.id != "perahu") continue;
                boatPosArr[bi] = new Vector4(p.x, p.z, p.ry, 1f);
                boatPoseArr[bi] = new Vector4(p.go.transform.position.y, p.bs != null ? p.bs.pitch : 0f, p.bs != null ? p.bs.roll : 0f, 0f);
                bi++;
            }
            while (bi < 4) { boatPosArr[bi] = Vector4.zero; boatPoseArr[bi] = Vector4.zero; bi++; }

            waterMat.SetVectorArray("_BoatPos", boatPosArr);
            waterMat.SetVectorArray("_BoatPose", boatPoseArr);
            waterMat.SetFloat("_TimeVal", now);
            waterMat.SetFloat("_DayLevel", g.Weather.LightLevel);
            waterMat.SetFloat("_Quality", g.Gfx >= 1 ? 1f : 0f);
            waterMat.SetColor("_HorColor", g.Weather.HorizonColor);
            waterMat.SetColor("_ZenColor", g.Weather.ZenithColor);
            waterMat.SetColor("_FogColor", RenderSettings.fogColor);
            waterMat.SetFloat("_FogNear", RenderSettings.fogStartDistance);
            waterMat.SetFloat("_FogFar", RenderSettings.fogEndDistance);
            if (g.SunLight != null)
            {
                waterMat.SetVector("_SunDir", -g.SunLight.transform.forward);
                waterMat.SetColor("_SunCol", g.SunLight.color * g.SunLight.intensity);
            }

            // Player swim/wade ripples
            PlayerState ps = g.Player.s;
            float dep = -0.35f - g.World.H(ps.x, ps.z);
            bool inW = g.Started && dep > 0.05f && ps.boat == null && !ps.dk;
            bool mv = ps.mv > 0.15f;
            float wy = SurfaceY(ps.x, ps.z);
            float dx = ps.x - fxX, dz = ps.z - fxZ;
            float dl = Mathf.Sqrt(dx * dx + dz * dz);
            fxX = ps.x; fxZ = ps.z;
            if (dl > 1e-4f && dl < 2f) { dx /= dl; dz /= dl; } else { dx = dz = 0f; }
            if (ps.air) fxVy = Mathf.Min(fxVy, ps.vy);
            if (fxAir && !ps.air && inW) Splash(ps.x, ps.z, RM.Clamp(0.55f - fxVy / 12f, 0.55f, 1.3f));
            if (!ps.air) fxVy = 0f;
            fxAir = ps.air;

            if (inW && mv && !ps.air)
            {
                float dk = RM.Clamp01(dep);
                rgT -= dt; stT -= dt;
                if (rgT <= 0f)
                {
                    rgT = ps.sw ? 0.3f : 0.22f;
                    Ring(ps.x + dx * 0.3f, ps.z + dz * 0.3f, ps.sw ? 0.8f : 0.55f, ps.sw ? 3.8f : 2.8f, ps.sw ? 1.8f : 1.4f, (ps.sw ? 0.5f : 0.42f) * (0.45f + 0.55f * dk));
                }
                if (stT <= 0f)
                {
                    stT = ps.sw ? 0.34f : 0.26f;
                    int cnt = ps.sw ? 6 : 4;
                    for (int j = 0; j < cnt; j++)
                    {
                        float a = Random.value * RM.TAU, sp = 0.3f + Random.value * 0.6f;
                        DropParticle(new Vector3(ps.x + dx * 0.3f + Mathf.Cos(a) * 0.2f, wy + 0.03f, ps.z + dz * 0.3f + Mathf.Sin(a) * 0.2f),
                            new Vector3(Mathf.Cos(a) * sp + dx * 1.1f, 1.3f + Random.value * 1.6f * (0.5f + dk), Mathf.Sin(a) * sp + dz * 1.1f),
                            0.05f + Random.value * 0.06f, 0.55f + Random.value * 0.3f);
                    }
                }
            }
            else { rgT = 0f; stT = 0f; }

            // Animate ripple rings
            for (int i = 0; i < rings.Count; i++)
            {
                Ripple r = rings[i];
                if (!r.active) continue;
                r.t += dt;
                if (r.t < 0f) continue;
                float k = r.t / r.dur;
                if (k >= 1f) { r.active = false; r.go.SetActive(false); continue; }
                float e = 1f - Mathf.Pow(1f - k, 2.2f);
                r.go.SetActive(true);
                float sc = RM.Lerp(r.s0, r.s1, e);
                r.go.transform.localScale = new Vector3(sc, sc, 1f);
                float ringY = waterGo.transform.position.y + WaveHeight(r.go.transform.position.x, r.go.transform.position.z, g.Boats.waveTime) + 0.04f;
                r.go.transform.position = new Vector3(r.go.transform.position.x, ringY, r.go.transform.position.z);
                float al = r.op * Mathf.Pow(1f - k, 1.4f) * Mathf.Min(1f, k * 8f);
                r.mat.color = new Color(0.9f, 0.97f, 1f, al);
            }

            StepWake(dt);
        }
    }
}
