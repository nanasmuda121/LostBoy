using System;
using UnityEngine;

namespace RimbaSunyi
{
    public static class RimbaMaterials
    {
        public static Material Load(string name, string shaderFallback)
        {
            Material res = Resources.Load<Material>("Materials/" + name);
            if (res != null) return new Material(res);
            Shader sh = Shader.Find(shaderFallback);
            return new Material(sh != null ? sh : Shader.Find("Standard"));
        }
    }

    public static class RimbaTextures
    {
        public static Texture2D Grass, Rock, Sand, Snow, Water, Macro, WaterNormal;
        public static Texture2D Leaf, Needle, BushLeaf, BarkTree, BarkBirch, BarkAutumn, BarkPine, Plank;
        public static Texture2D CircleSoft, SplashRing;
        private static bool built;

        public static void Ensure()
        {
            if (built) return;
            built = true;

            const int TS = 128;
            Grass = BakeGrass(TS);
            Rock = BakeHeightShaded(TS, 2.5f, RockFn);
            Sand = BakeHeightShaded(TS, 2.2f, SandFn);
            Snow = BakeHeightShaded(TS, 1.5f, SnowFn);
            Water = BakeHeightShaded(TS, 0f, WaterFn);
            Macro = BakeMacro(64);
            WaterNormal = BakeWaterNormal(TS);

            Leaf = BakeLeaf(128);
            Needle = BakeNeedle(128);
            BushLeaf = BakeBushLeaf(64);
            BarkTree = BakeBark(64, ObjType.Tree);
            BarkBirch = BakeBark(64, ObjType.Birch);
            BarkAutumn = BakeBark(64, ObjType.AutumnTree);
            BarkPine = BakeBark(64, ObjType.Pine);
            Plank = BakePlank(64);
            CircleSoft = BakeCircleSoft(32);
            SplashRing = BakeSplashRing(32);
        }

        private delegate void PixelFn(float u, float v, int x, int y, out float h, out float r, out float g, out float b);

        private static Texture2D BakeHeightShaded(int n, float k, PixelFn fn)
        {
            float[] H = new float[n * n];
            float[] Q = new float[n * n * 3];
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++)
                {
                    float h, r, g, b;
                    fn(x / (float)n, y / (float)n, x, y, out h, out r, out g, out b);
                    int i = y * n + x;
                    H[i] = h; Q[i * 3] = r; Q[i * 3 + 1] = g; Q[i * 3 + 2] = b;
                }

            Color32[] cols = new Color32[n * n];
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++)
                {
                    int i = y * n + x;
                    int xm = (x + n - 1) % n, xp = (x + 1) % n, ym = (y + n - 1) % n, yp = (y + 1) % n;
                    float gVal = ((H[ym * n + xm] + H[y * n + xm] * 0.5f + H[ym * n + x] * 0.5f) -
                                  (H[yp * n + xp] + H[y * n + xp] * 0.5f + H[yp * n + x] * 0.5f)) * k;
                    float sh = 1f + Mathf.Clamp(gVal, -0.45f, 0.45f);
                    byte r = (byte)Mathf.Clamp(Mathf.RoundToInt(Q[i * 3] * sh), 0, 255);
                    byte g = (byte)Mathf.Clamp(Mathf.RoundToInt(Q[i * 3 + 1] * sh), 0, 255);
                    byte b = (byte)Mathf.Clamp(Mathf.RoundToInt(Q[i * 3 + 2] * sh), 0, 255);
                    cols[i] = new Color32(r, g, b, 255);
                }

            Texture2D tex = new Texture2D(n, n, TextureFormat.RGBA32, true);
            tex.wrapMode = TextureWrapMode.Repeat;
            tex.filterMode = FilterMode.Bilinear;
            tex.anisoLevel = 4;
            tex.SetPixels32(cols);
            tex.Apply(true, false);
            return tex;
        }

        private static void RockFn(float u, float v, int x, int y, out float hh, out float R, out float G, out float B)
        {
            float w1 = RM.Fp(u, v, 4, 4, 11);
            float vv = v * 10f + w1 * 3.2f;
            float st = RM.Pn(u * 3f, vv, 3, 10, 12) * 0.6f + RM.Pn(u * 6f, vv * 2.1f, 6, 21, 13) * 0.4f;
            float wx = RM.Fp(u, v, 3, 3, 14);
            float r1 = RM.Fp(u + wx * 0.08f, v, 8, 4, 15);
            float crack = Mathf.Max(0f, (1f - Mathf.Abs(2f * r1 - 1f) - 0.9f) * 10f);
            float r2 = RM.Fp(u, v, 16, 3, 16);
            hh = st * 0.6f + r2 * 0.3f - crack * 0.55f;
            float t = RM.Clamp01(hh * 1.2f + 0.1f);
            R = RM.Lerp(70f, 172f, t); G = RM.Lerp(63f, 160f, t); B = RM.Lerp(56f, 144f, t);
            float wm = RM.Fp(u, v, 2, 3, 17);
            R += wm * 22f; G += wm * 10f; B -= wm * 8f;
            float li = RM.Fp(u, v, 9, 4, 18);
            if (li > 0.6f)
            {
                float k = RM.Clamp01((li - 0.6f) * 7f) * (r2 > 0.4f ? 1f : 0.5f);
                R = RM.Lerp(R, 205f, k); G = RM.Lerp(G, 203f, k); B = RM.Lerp(B, 188f, k);
            }
            float yl = RM.Fp(u, v, 7, 3, 19);
            if (yl > 0.7f)
            {
                float k = RM.Clamp01((yl - 0.7f) * 9f);
                R = RM.Lerp(R, 205f, k); G = RM.Lerp(G, 170f, k); B = RM.Lerp(B, 60f, k);
            }
            if (crack > 0f)
            {
                float k = Mathf.Min(1f, crack) * 0.75f;
                R *= 1f - k; G *= 1f - k; B *= 1f - k;
            }
        }

        private static void SandFn(float u, float v, int x, int y, out float hh, out float R, out float G, out float B)
        {
            float wv = RM.Fp(u, v, 3, 3, 21);
            float ph = v * 8f + wv * 1.4f + RM.Fp(u, v, 6, 3, 22) * 0.35f;
            float rr = Mathf.Pow(Mathf.Sin(ph * RM.TAU) * 0.5f + 0.5f, 1.6f);
            float fine = RM.Fp(u, v, 48, 2, 23);
            float gr = RM.Hs(x, y, 24);
            hh = rr * 0.55f + fine * 0.3f + gr * 0.08f;
            float t = RM.Clamp01(hh * 1.15f);
            R = RM.Lerp(150f, 236f, t) + (gr - 0.5f) * 14f;
            G = RM.Lerp(117f, 209f, t) + (gr - 0.5f) * 12f;
            B = RM.Lerp(80f, 168f, t) + (gr - 0.5f) * 10f;
            if (RM.Hs(x, y, 25) > 0.9985f) { R = 60f; G = 45f; B = 30f; }
        }

        private static void SnowFn(float u, float v, int x, int y, out float hh, out float R, out float G, out float B)
        {
            float n1 = RM.Fp(u, v, 5, 4, 31);
            float n2 = RM.Fp(u, v, 24, 2, 32);
            hh = n1 * 0.6f + n2 * 0.3f;
            float t = RM.Clamp01(hh * 1.2f);
            if (RM.Hs(x, y, 33) > 0.996f) { R = G = B = 255f; return; }
            R = RM.Lerp(214f, 246f, t); G = RM.Lerp(226f, 249f, t); B = RM.Lerp(244f, 252f, t);
        }

        private static void WaterFn(float u, float v, int x, int y, out float hh, out float R, out float G, out float B)
        {
            hh = 0f;
            float a = RM.Fp(u, v, 4, 3, 41);
            float b = RM.Fp(u + a * 0.15f, v + a * 0.1f, 6, 3, 42);
            float c = Mathf.Pow(1f - Mathf.Abs(2f * b - 1f), 9f);
            float c2 = Mathf.Pow(1f - Mathf.Abs(2f * RM.Fp(u + 0.3f, v - b * 0.12f, 9, 2, 43) - 1f), 12f);
            float d = RM.Fp(u, v, 3, 3, 44);
            float l = RM.Clamp01(c * 1.3f + c2 * 0.5f);
            R = RM.Lerp(RM.Lerp(24f, 64f, d), 235f, l);
            G = RM.Lerp(RM.Lerp(112f, 170f, d), 245f, l);
            B = RM.Lerp(RM.Lerp(172f, 204f, d), 250f, l);
        }

        private static Texture2D BakeGrass(int n)
        {
            Color32[] cols = new Color32[n * n];
            for (int j = 0; j < n; j++)
                for (int i = 0; i < n; i++)
                {
                    float u = i / (float)n, v = j / (float)n;
                    float t = RM.Clamp01((RM.Fp(u, v, 5, 4, 51) - 0.35f) * 3f);
                    float s = RM.Hs(i, j, 53) * 14f;
                    float blade = RM.Fp(u, v, 24, 2, 54);
                    float r = RM.Lerp(74f, 128f, blade) * (0.85f + 0.25f * t) + s;
                    float g = RM.Lerp(110f, 176f, blade) * (0.85f + 0.30f * t) + s;
                    float b = RM.Lerp(38f, 62f, blade) + s * 0.5f;
                    cols[j * n + i] = new Color32((byte)Mathf.Clamp((int)r, 0, 255), (byte)Mathf.Clamp((int)g, 0, 255), (byte)Mathf.Clamp((int)b, 0, 255), 255);
                }
            Texture2D tex = new Texture2D(n, n, TextureFormat.RGBA32, true);
            tex.wrapMode = TextureWrapMode.Repeat;
            tex.filterMode = FilterMode.Bilinear;
            tex.anisoLevel = 4;
            tex.SetPixels32(cols);
            tex.Apply(true, false);
            return tex;
        }

        private static Texture2D BakeMacro(int n)
        {
            Color32[] cols = new Color32[n * n];
            for (int j = 0; j < n; j++)
                for (int i = 0; i < n; i++)
                {
                    byte v = (byte)Mathf.Clamp(Mathf.RoundToInt(RM.Clamp01(RM.Fp(i / (float)n, j / (float)n, 4, 4, 61) * 1.3f - 0.08f) * 255f), 0, 255);
                    cols[j * n + i] = new Color32(v, v, v, 255);
                }
            Texture2D tex = new Texture2D(n, n, TextureFormat.RGBA32, true);
            tex.wrapMode = TextureWrapMode.Repeat;
            tex.filterMode = FilterMode.Bilinear;
            tex.SetPixels32(cols);
            tex.Apply(true, false);
            return tex;
        }

        private static Texture2D BakeWaterNormal(int n)
        {
            float[] H = new float[n * n];
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++)
                {
                    float u = x / (float)n, v = y / (float)n;
                    H[y * n + x] = RM.Fp(u, v, 6, 5, 71) * 0.8f + RM.Fp(u + 0.2f, v - 0.1f, 16, 3, 72) * 0.5f;
                }
            Color32[] cols = new Color32[n * n];
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++)
                {
                    float dx = RM.Clamp((H[y * n + (x + 1) % n] - H[y * n + (x + n - 1) % n]) * -18f, -1f, 1f);
                    float dy = RM.Clamp((H[((y + 1) % n) * n + x] - H[((y + n - 1) % n) * n + x]) * -18f, -1f, 1f);
                    cols[y * n + x] = new Color32((byte)((dx * 0.5f + 0.5f) * 255f), (byte)((dy * 0.5f + 0.5f) * 255f), 200, 255);
                }
            Texture2D tex = new Texture2D(n, n, TextureFormat.RGBA32, true);
            tex.wrapMode = TextureWrapMode.Repeat;
            tex.filterMode = FilterMode.Bilinear;
            tex.anisoLevel = 4;
            tex.SetPixels32(cols);
            tex.Apply(true, false);
            return tex;
        }

        private static Texture2D BakeLeaf(int s)
        {
            Color32[] cols = new Color32[s * s];
            RM.Mulberry rnd = new RM.Mulberry(91 + (uint)s);
            int L0 = Mathf.Max(4, Mathf.RoundToInt(s * 0.13f));
            int N = Mathf.RoundToInt(s * s / (float)(L0 * L0) * 3.4f);
            for (int q = 0; q < N; q++)
            {
                float t = q / (float)N;
                float a = rnd.Next() * RM.TAU;
                float rr = Mathf.Sqrt(rnd.Next()) * (s * 0.5f - L0 * 0.5f);
                float cx = s * 0.5f + Mathf.Cos(a) * rr, cy = s * 0.5f + Mathf.Sin(a) * rr;
                float ang = a + 1.5708f + (rnd.Next() - 0.5f) * 1.6f;
                float sc = 0.8f + rnd.Next() * 0.4f;
                float rx = L0 * 0.42f * sc, ry = L0 * 0.5f * sc;
                float ca = Mathf.Cos(ang), sa = Mathf.Sin(ang);
                byte lv = (byte)Mathf.Min(255, Mathf.RoundToInt(120 + rnd.Next() * 45 + t * 90));
                int x0 = Mathf.Max(0, Mathf.FloorToInt(cx - L0)), x1 = Mathf.Min(s - 1, Mathf.CeilToInt(cx + L0));
                int y0 = Mathf.Max(0, Mathf.FloorToInt(cy - L0)), y1 = Mathf.Min(s - 1, Mathf.CeilToInt(cy + L0));
                for (int py = y0; py <= y1; py++)
                    for (int px = x0; px <= x1; px++)
                    {
                        float dx = px - cx, dy = py - cy;
                        float lx = (dx * ca + dy * sa) / rx;
                        float ly = (-dx * sa + dy * ca) / ry;
                        if (lx * lx + ly * ly <= 1f)
                        {
                            float shade = 0.82f + 0.25f * (-ly * 0.5f + 0.5f);
                            cols[py * s + px] = new Color32(
                                (byte)Mathf.Min(255, (int)(lv * shade)),
                                (byte)Mathf.Min(255, (int)(lv * shade)),
                                (byte)Mathf.Min(255, (int)(lv * 0.86f * shade)),
                                255);
                        }
                    }
            }
            Texture2D tex = new Texture2D(s, s, TextureFormat.RGBA32, true);
            tex.wrapMode = TextureWrapMode.Repeat;
            tex.filterMode = FilterMode.Bilinear;
            tex.SetPixels32(cols);
            tex.Apply(true, false);
            return tex;
        }

        private static Texture2D BakeNeedle(int s)
        {
            Color32[] cols = new Color32[s * s];
            RM.Mulberry rnd = new RM.Mulberry(37 + (uint)s);
            for (int y = (int)(s * 0.04f); y < (int)(s * 0.98f); y++)
            {
                int mid = s / 2;
                for (int dx = -2; dx <= 2; dx++) cols[y * s + mid + dx] = new Color32(95, 75, 55, 255);
                float t = 1f - y / (float)s;
                float w = s * 0.44f * Mathf.Pow(Mathf.Max(0.01f, 1f - t), 0.55f) * Mathf.Min(1f, 0.35f + t * 3f);
                for (int sd = -1; sd <= 1; sd += 2)
                {
                    int len = Mathf.RoundToInt(w * (0.5f + rnd.Next() * 0.5f));
                    byte v = (byte)(130 + rnd.Next() * 100);
                    for (int k = 1; k <= len; k++)
                    {
                        int px = mid + sd * k;
                        int py = Mathf.Clamp(y + Mathf.RoundToInt(k * 0.45f), 0, s - 1);
                        if (px >= 0 && px < s)
                        {
                            cols[py * s + px] = new Color32((byte)(v * 0.95f), v, (byte)(v * 0.82f), 255);
                            if (py + 1 < s) cols[(py + 1) * s + px] = new Color32((byte)(v * 0.9f), (byte)(v * 0.95f), (byte)(v * 0.8f), 255);
                        }
                    }
                }
            }
            Texture2D tex = new Texture2D(s, s, TextureFormat.RGBA32, true);
            tex.wrapMode = TextureWrapMode.Clamp;
            tex.filterMode = FilterMode.Bilinear;
            tex.SetPixels32(cols);
            tex.Apply(true, false);
            return tex;
        }

        private static Texture2D BakeBushLeaf(int s)
        {
            Color32[] cols = new Color32[s * s];
            for (int j = 0; j < s; j++)
                for (int i = 0; i < s; i++)
                {
                    float x = (i / (float)s - 0.5f) * 2f;
                    float y = j / (float)s;
                    float w = Mathf.Sin(y * RM.PI) * 0.85f;
                    if (Mathf.Abs(x) <= w)
                    {
                        float v = 215f - Mathf.Abs(x) * 35f + (RM.Hs(i, j, 81) - 0.5f) * 20f;
                        if (Mathf.Abs(x) < 0.05f) v *= 0.65f;
                        byte b = (byte)Mathf.Clamp((int)v, 0, 255);
                        cols[j * s + i] = new Color32(b, b, b, 255);
                    }
                }
            Texture2D tex = new Texture2D(s, s, TextureFormat.RGBA32, true);
            tex.wrapMode = TextureWrapMode.Clamp;
            tex.filterMode = FilterMode.Bilinear;
            tex.SetPixels32(cols);
            tex.Apply(true, false);
            return tex;
        }

        private static Texture2D BakeBark(int s, ObjType ty)
        {
            Color32[] cols = new Color32[s * s];
            RM.Mulberry rnd = new RM.Mulberry(200 + (uint)ty);
            Color baseC = ty == ObjType.Birch ? RM.Hex(0xece8dc) :
                          ty == ObjType.AutumnTree ? RM.Hex(0x7a766e) :
                          ty == ObjType.Pine ? RM.Hex(0x6e4a38) : RM.Hex(0x6b4a2a);
            Color32 bc = baseC;
            for (int i = 0; i < cols.Length; i++) cols[i] = bc;
            if (ty == ObjType.Birch)
            {
                for (int k = 0; k < s / 2; k++)
                {
                    int px = rnd.Range(0, s - 1), py = rnd.Range(0, s - 1), w = rnd.Range(4, s / 3);
                    for (int dx = 0; dx < w; dx++) cols[py * s + (px + dx) % s] = new Color32(42, 38, 32, 255);
                }
            }
            else
            {
                for (int k = 0; k < s * 2; k++)
                {
                    int px = rnd.Range(0, s - 1), py = rnd.Range(0, s - 1), h = rnd.Range(8, s / 2);
                    bool dark = rnd.Chance(0.6f);
                    for (int dy = 0; dy < h; dy++)
                    {
                        int idx = ((py + dy) % s) * s + px;
                        Color32 q = cols[idx];
                        float mul = dark ? 0.72f : 1.15f;
                        cols[idx] = new Color32((byte)Mathf.Min(255, (int)(q.r * mul)), (byte)Mathf.Min(255, (int)(q.g * mul)), (byte)Mathf.Min(255, (int)(q.b * mul)), 255);
                    }
                }
            }
            Texture2D tex = new Texture2D(s, s, TextureFormat.RGBA32, true);
            tex.wrapMode = TextureWrapMode.Repeat;
            tex.filterMode = FilterMode.Bilinear;
            tex.SetPixels32(cols);
            tex.Apply(true, false);
            return tex;
        }

        private static Texture2D BakePlank(int s)
        {
            Color32[] cols = new Color32[s * s];
            RM.Mulberry rnd = new RM.Mulberry(301);
            int bw = s / 4;
            for (int y = 0; y < s; y++)
            {
                bool seam = (y % bw) < 2;
                float l = 195f + ((y / bw) * 17 % 45);
                for (int x = 0; x < s; x++)
                {
                    float v = seam ? 55f : l + (rnd.Next() - 0.5f) * 18f;
                    cols[y * s + x] = new Color32((byte)v, (byte)(v * 0.94f), (byte)(v * 0.85f), 255);
                }
            }
            Texture2D tex = new Texture2D(s, s, TextureFormat.RGBA32, true);
            tex.wrapMode = TextureWrapMode.Repeat;
            tex.filterMode = FilterMode.Bilinear;
            tex.SetPixels32(cols);
            tex.Apply(true, false);
            return tex;
        }

        private static Texture2D BakeCircleSoft(int s)
        {
            Color32[] cols = new Color32[s * s];
            float half = s * 0.5f;
            for (int y = 0; y < s; y++)
                for (int x = 0; x < s; x++)
                {
                    float d = Vector2.Distance(new Vector2(x + 0.5f, y + 0.5f), new Vector2(half, half)) / half;
                    float a = RM.SmoothRange(1f, 0.1f, d);
                    cols[y * s + x] = new Color32(255, 255, 255, (byte)(a * 255f));
                }
            Texture2D tex = new Texture2D(s, s, TextureFormat.RGBA32, false);
            tex.wrapMode = TextureWrapMode.Clamp;
            tex.SetPixels32(cols);
            tex.Apply(false, false);
            return tex;
        }

        private static Texture2D BakeSplashRing(int s)
        {
            Color32[] cols = new Color32[s * s];
            float half = s * 0.5f;
            for (int y = 0; y < s; y++)
                for (int x = 0; x < s; x++)
                {
                    float d = Vector2.Distance(new Vector2(x + 0.5f, y + 0.5f), new Vector2(half, half)) / half;
                    float ring = Mathf.Exp(-Mathf.Pow((d - 0.72f) / 0.14f, 2f));
                    cols[y * s + x] = new Color32(230, 247, 255, (byte)(RM.Clamp01(ring) * 255f));
                }
            Texture2D tex = new Texture2D(s, s, TextureFormat.RGBA32, false);
            tex.wrapMode = TextureWrapMode.Clamp;
            tex.SetPixels32(cols);
            tex.Apply(false, false);
            return tex;
        }
    }
}
