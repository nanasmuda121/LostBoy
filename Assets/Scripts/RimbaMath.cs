using System;
using UnityEngine;

namespace RimbaSunyi
{
    public static class RM
    {
        public const float PI = Mathf.PI;
        public const float TAU = Mathf.PI * 2f;

        public static float Clamp(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
        public static float Clamp01(float v) { return v < 0f ? 0f : (v > 1f ? 1f : v); }
        public static float Lerp(float a, float b, float t) { return a + (b - a) * t; }
        public static float Smooth(float t) { return t * t * (3f - 2f * t); }
        public static float SmoothRange(float a, float b, float x) { return Smooth(Clamp01((x - a) / (b - a))); }
        public static int ClampInt(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }

        public static float Hs(int x, int y, int s)
        {
            uint h = unchecked((uint)(x * 374761393 + y * 668265263 + s * 1442695041));
            h = unchecked((h ^ (h >> 13)) * 1274126177u);
            return ((h ^ (h >> 16)) & 0xffffffffu) / 4294967296f;
        }

        public static float Hs(float x, float y, int s)
        {
            return Hs(Mathf.FloorToInt(x), Mathf.FloorToInt(y), s);
        }

        public static float Vn(float x, float y, int s)
        {
            int xi = Mathf.FloorToInt(x), yi = Mathf.FloorToInt(y);
            float u = x - xi, v = y - yi;
            float a = Smooth(u), b = Smooth(v);
            return Hs(xi, yi, s) * (1f - a) * (1f - b)
                 + Hs(xi + 1, yi, s) * a * (1f - b)
                 + Hs(xi, yi + 1, s) * (1f - a) * b
                 + Hs(xi + 1, yi + 1, s) * a * b;
        }

        public static float Fb(float x, float y, int s)
        {
            return Vn(x, y, s) * 0.55f + Vn(x * 2f, y * 2f, s + 1) * 0.30f + Vn(x * 4f, y * 4f, s + 2) * 0.15f;
        }

        // Periodic tileable value noise for procedural textures (mirrors pn/fp in script.js).
        public static float Pn(float x, float y, int px, int py, int s)
        {
            int xi = Mathf.FloorToInt(x), yi = Mathf.FloorToInt(y);
            float u = x - xi, v = y - yi;
            float a = Smooth(u), b = Smooth(v);
            int X0 = ((xi % px) + px) % px, X1 = (X0 + 1) % px;
            int Y0 = ((yi % py) + py) % py, Y1 = (Y0 + 1) % py;
            return Hs(X0, Y0, s) * (1f - a) * (1f - b)
                 + Hs(X1, Y0, s) * a * (1f - b)
                 + Hs(X0, Y1, s) * (1f - a) * b
                 + Hs(X1, Y1, s) * a * b;
        }

        public static float Fp(float u, float v, int p, int octaves, int s)
        {
            float r = 0f, a = 0.5f, t = 0f;
            int f = 1;
            for (int i = 0; i < octaves; i++)
            {
                r += a * Pn(u * p * f, v * p * f, p * f, p * f, s + i * 3);
                t += a;
                a *= 0.5f;
                f *= 2;
            }
            return r / t;
        }

        public static uint StrSeed(string t)
        {
            uint h = 2166136261u;
            for (int i = 0; i < t.Length; i++)
            {
                h ^= (uint)t[i];
                h = unchecked(h * 16777619u);
            }
            return h;
        }

        // Exact mulberry32 RNG matching JS mb(seed)
        public sealed class Mulberry
        {
            private uint a;
            public Mulberry(uint seed) { a = seed; }
            public Mulberry(int seed) { a = unchecked((uint)seed); }

            public float Next()
            {
                a = unchecked(a + 0x6D2B79F5u);
                uint t = unchecked((a ^ (a >> 15)) * (1u | a));
                t = unchecked(t ^ (t + unchecked((t ^ (t >> 7)) * (61u | t))));
                return ((t ^ (t >> 14)) & 0xffffffffu) / 4294967296f;
            }

            public int Range(int min, int max)
            {
                return min + Mathf.FloorToInt(Next() * (max - min + 1));
            }

            public float Range(float min, float max) { return Lerp(min, max, Next()); }
            public bool Chance(float p) { return Next() < p; }
        }

        public static float WrapAngle(float a)
        {
            while (a > PI) a -= TAU;
            while (a < -PI) a += TAU;
            return a;
        }

        public static Color Hex(int hex, float alpha = 1f)
        {
            return new Color(((hex >> 16) & 255) / 255f, ((hex >> 8) & 255) / 255f, (hex & 255) / 255f, alpha);
        }

        public static Color HexStr(string s)
        {
            Color c;
            return ColorUtility.TryParseHtmlString(s, out c) ? c : Color.white;
        }
    }

    public enum Biome { Air, Beach, Grassland, Forest, Autumn, Desert, Snow, Mountain }

    public struct WorldInfo
    {
        public float h;
        public Biome b;
    }

    public static class WorldGen
    {
        public static WorldInfo Info(float x, float z, uint seed)
        {
            int s = unchecked((int)seed);
            float e = RM.Fb(x / 150f, z / 150f, s);
            float m = RM.Fb(x / 200f + 9f, z / 200f + 9f, s + 5);
            float t = RM.Fb(x / 260f + 4f, z / 260f + 4f, s + 9);
            float mt = Mathf.Max(0f, e - 0.6f);
            float h = (e - 0.45f) * 30f + mt * mt * 500f + RM.Fb(x / 12f, z / 12f, s + 3) * 1.2f;

            Biome b;
            if (h < 0.6f) b = h < -0.3f ? Biome.Air : Biome.Beach;
            else if (h > 10f) b = Biome.Mountain;
            else if (t < 0.4f) b = Biome.Snow;
            else if (t > 0.6f && m < 0.5f) b = Biome.Desert;
            else if (m > 0.52f) b = t < 0.5f ? Biome.Autumn : Biome.Forest;
            else b = Biome.Grassland;
            return new WorldInfo { h = h, b = b };
        }

        public static float H(float x, float z, uint seed) { return Info(x, z, seed).h; }

        public static Color BiomeColor(Biome b)
        {
            switch (b)
            {
                case Biome.Air: return RM.Hex(0xc2b280);
                case Biome.Beach: return RM.Hex(0xe3d08a);
                case Biome.Grassland: return RM.Hex(0x6fb84a);
                case Biome.Forest: return RM.Hex(0x3f9a3a);
                case Biome.Autumn: return RM.Hex(0xb59a3a);
                case Biome.Desert: return RM.Hex(0xe0c070);
                case Biome.Snow: return RM.Hex(0xf2f6fa);
                case Biome.Mountain: return RM.Hex(0x8d8b99);
                default: return Color.white;
            }
        }

        public static Vector3 BiomeTint(Biome b)
        {
            switch (b)
            {
                case Biome.Air: return new Vector3(0.62f, 0.60f, 0.55f);
                case Biome.Beach: return new Vector3(1.02f, 0.98f, 0.92f);
                case Biome.Grassland: return new Vector3(1f, 1.02f, 0.9f);
                case Biome.Forest: return new Vector3(0.72f, 0.88f, 0.7f);
                case Biome.Autumn: return new Vector3(1.35f, 1f, 0.45f);
                case Biome.Desert: return new Vector3(1f, 0.88f, 0.68f);
                default: return Vector3.one;
            }
        }

        public static Vector2 FindSpawn(uint seed)
        {
            for (int strict = 1; strict >= 0; strict--)
                for (int r = 0; r < 400; r += 6)
                    for (int a = 0; a < 12; a++)
                    {
                        float x = Mathf.Sin(a * 0.52f) * r;
                        float z = Mathf.Cos(a * 0.52f) * r;
                        WorldInfo f = Info(x, z, seed);
                        if (f.h > 1f && f.h < 6f && f.b != Biome.Mountain &&
                            (strict == 0 || (f.b != Biome.Snow && f.b != Biome.Desert)))
                            return new Vector2(x, z);
                    }
            return Vector2.zero;
        }
    }
}
