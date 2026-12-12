using System;
using System.Collections.Generic;
using UnityEngine;

namespace RimbaSunyi
{
    public static class RimbaIcons
    {
        private delegate void DrawRect(string hex, int x, int y, int w = 1, int h = 1);

        private static bool built;
        private static readonly Dictionary<string, Texture2D> Textures = new Dictionary<string, Texture2D>();
        private static readonly Dictionary<string, Sprite> Sprites = new Dictionary<string, Sprite>();
        private static readonly Color32 OutlineCol = new Color32(0x2a, 0x1a, 0x1e, 255);

        public static void Ensure()
        {
            if (built) return;
            built = true;

            Icon("kayu", r =>
            {
                r("#a9713a", 2, 9, 11, 4); r("#c98b4b", 2, 9, 11, 1); r("#6e4420", 2, 12, 11, 1); r("#e0b070", 12, 9, 2, 4);
                r("#a9713a", 3, 3, 11, 4); r("#c98b4b", 3, 3, 11, 1); r("#6e4420", 3, 6, 11, 1); r("#e0b070", 13, 3, 2, 4);
            });
            Icon("batu", r => Blob(r, 8, 9, 5, new[] { "#5d5b6b", "#7f7d8e", "#a2a0b2", "#c9c7d6" }, 2));
            Icon("serat", r =>
            {
                for (int k = 0; k < 5; k++) Line(r, 3 + k * 2, 13, 5 + k, 3, (k & 1) != 0 ? "#c9d96a" : "#8fb43a");
                r("#a8742e", 3, 8, 10, 2);
            });
            Icon("besi", r =>
            {
                Blob(r, 8, 9, 5, new[] { "#5d5b6b", "#7f7d8e", "#a2a0b2", "#c9c7d6" }, 3);
                int[,] spots = { { 5, 6 }, { 9, 8 }, { 7, 11 }, { 10, 5 } };
                for (int i = 0; i < 4; i++)
                {
                    r("#b5602a", spots[i, 0], spots[i, 1], 2, 2);
                    r("#e8a06a", spots[i, 0], spots[i, 1], 1, 1);
                }
            });
            Icon("beri", r =>
            {
                r("#3a9a44", 7, 2, 4, 2); r("#58bf52", 8, 2, 2, 1);
                int[,] berries = { { 3, 7 }, { 8, 6 }, { 6, 10 } };
                for (int i = 0; i < 3; i++)
                {
                    int a = berries[i, 0], b = berries[i, 1];
                    r("#34508f", a, b, 4, 4); r("#4d6fb8", a, b, 3, 3); r("#cfe0ff", a, b, 1, 1);
                }
            });
            Icon("matang", r =>
            {
                Blob(r, 6, 7, 4, new[] { "#5a2a14", "#8a4a24", "#b8743a", "#e0a060" }, 5);
                r("#f2efe9", 9, 10, 3, 2); r("#f2efe9", 12, 11, 2, 3); r("#ffffff", 13, 13, 2, 2);
            });
            Icon("kaktus", r =>
            {
                int[,] rows = { { 8, 2, 1 }, { 7, 4, 3 }, { 6, 6, 5 }, { 5, 8, 7 }, { 5, 10, 7 }, { 6, 12, 5 } };
                for (int i = 0; i < 6; i++) r("#4aaa5a", rows[i, 0], rows[i, 1], rows[i, 2], 2);
                r("#2a7a3a", 10, 8, 2, 5); r("#a8e8b0", 6, 6, 1, 5);
            });

            Icon("kapak", ToolDrawer("axe", "#9a9aa8", "#d4d4e0"));
            Icon("beliung", ToolDrawer("pick", "#9a9aa8", "#d4d4e0"));
            Icon("pedang", ToolDrawer("sword", "#9a9aa8", "#d4d4e0"));
            Icon("pedangB", ToolDrawer("sword", "#c8d8f0", "#ffffff"));

            Icon("obor", r =>
            {
                r("#8a5a2c", 7, 7, 3, 8); r("#b07a40", 7, 7, 1, 8);
                r("#ff7a2a", 6, 2, 5, 5); r("#ffd24a", 7, 3, 3, 3); r("#fff2a0", 8, 4, 1, 2);
            });
            Icon("api", r =>
            {
                r("#8a5a2c", 2, 11, 12, 3); r("#b07a40", 2, 11, 12, 1);
                r("#8a8898", 1, 13, 3, 2); r("#8a8898", 12, 13, 3, 2);
                r("#e8481c", 6, 4, 5, 7); r("#ff9a2a", 7, 6, 3, 5); r("#ffe27a", 8, 8, 1, 3);
            });
            Icon("tenda", r =>
            {
                for (int j = 0; j < 10; j++)
                {
                    int h = Mathf.RoundToInt(7f * (j + 1) / 10f);
                    r("#d65a4a", 8 - h, 3 + j, h, 1);
                    r("#a83e36", 8, 3 + j, h, 1);
                }
                for (int j = 0; j < 5; j++)
                {
                    int h = Mathf.RoundToInt(3f * (j + 1) / 5f);
                    r("#2a1a22", 8 - h, 8 + j, h * 2, 1);
                }
            });
            Icon("perahu", r =>
            {
                r("#7b4a22", 8, 2, 1, 8);
                for (int j = 0; j < 5; j++) r("#f2efe9", 9, 3 + j, 1 + j, 1);
                r("#a9713a", 2, 10, 12, 2); r("#c98b4b", 2, 10, 12, 1); r("#6e4420", 3, 12, 10, 1);
                r("#a9713a", 1, 9, 2, 1); r("#a9713a", 13, 9, 2, 1);
            });

            Art("heart", new[] { ".xx..xx.", "xxxxxxxx", "xxxxxxxx", "xxxxxxxx", ".xxxxxx.", "..xxxx..", "...xx..." }, "x", new[] { "#e8434f" });
            Art("drop", new[] { "...x...", "..xxx..", "..xxx..", ".xxxxx.", "xxxxxxx", "xxxxxxx", ".xxxxx.", "..xxx.." }, "x", new[] { "#4aa3f0" });
            Art("bag", new[] { "..xxxx..", "...xx...", "..xxxx..", ".xxxxxx.", "xxxxxxxx", "xxxxxxxx", "xxxxxxxx", ".xxxxxx." }, "x", new[] { "#a8703a" });
            Art("gear", new[] { "..x..x..", ".xxxxxx.", ".xx..xx.", "xx....xx", "xx....xx", ".xx..xx.", ".xxxxxx.", "..x..x.." }, "x", new[] { "#9a8aaa" });
            Art("hand", new[] { "..x.x.x...", "..x.x.x.x.", "..x.x.x.x.", "x.xxxxxxx.", "xxxxxxxxx.", ".xxxxxxxx.", "..xxxxxx..", "..ssssss.." }, "xs", new[] { "#f0c09a", "#d9a07a" });
            Art("fs", new[] { "xxx...xxx", "x.......x", "x.......x", ".........", ".........", ".........", "x.......x", "x.......x", "xxx...xxx" }, "x", new[] { "#ffffff" });
            Art("x", new[] { "x.....x", ".x...x.", "..x.x..", "...x...", "..x.x..", ".x...x.", "x.....x" }, "x", new[] { "#ffffff" });
            Art("up", new[] { "...x...", "..xxx..", ".xxxxx.", "xxxxxxx", "..xxx..", "..xxx..", "..xxx.." }, "x", new[] { "#ffffff" });
            Art("sit", new[] { "..xx.....", "..xx.....", ".xxx.....", ".xxx.....", ".xxxxxxx.", ".xxxxxxx.", ".......xx", ".......xx" }, "x", new[] { "#ffffff" });
            Art("stand", new[] { "..xx..", "..xx..", ".xxxx.", "x.xx.x", "x.xx.x", "..xx..", ".x..x.", ".x..x.", ".x..x." }, "x", new[] { "#ffffff" });
            Art("run", new[] { "....xx..", "....xx..", "..xxxx..", ".x.xx.x.", "x.xxx..x", "..xxxx..", ".xx..xx.", "xx....x.", "x.....xx" }, "x", new[] { "#ffffff" });
            Art("bolt", new[] { "....xx", "...xx.", "..xxx.", ".xxxxx", "...xx.", "..xx..", ".xx..." }, "x", new[] { "#fff3a0" });
            Art("gelas", new[] { ".xxxxxx..", ".xaaaaxxx", ".xaabbxax", ".xaabbxax", ".xaaaaxxx", ".xaaaax..", "..xxxx..." }, "xab", new[] { "#dcdcd6", "#ffffff", "#e9e9e4" });
            Art("gelasA", new[] { "xxxxxxx", "xhwwwwx", "xhwwwwx", ".xwwwx.", ".xwwwx.", ".xxxxx." }, "xhw", new[] { "#cfe6f2", "#ffffff", "#4aa3f0" });

            Icon("pancing1", Rod("#c9a24a", "#3a8a3a"));
            Icon("pancing2", Rod("#4a6a9a", "#1f8a3a"));
            Icon("pancing3", Rod("#44444c", "#d4a017"));

            foreach (FishSpecies s in GameData.Fish)
            {
                bool sh = s.pattern == "shark";
                bool st = s.pattern == "stripe";
                FishIcon(s.id, Hex(s.colorA), Hex(s.colorB), Hex(s.colorC), sh, false, st);
                FishIcon("b_" + s.id, "#5a3014", "#a0602a", "#d8a060", sh, true, false);
            }
            FishIcon("gosong", "#140c08", "#2a1a10", "#3a2a1e", false, true, false);
        }

        public static Texture2D GetTexture(string id)
        {
            Ensure();
            Texture2D tex;
            if (id != null && Textures.TryGetValue(id, out tex)) return tex;
            return Textures["kayu"];
        }

        public static Sprite GetSprite(string id)
        {
            Ensure();
            Sprite sp;
            if (id != null && Sprites.TryGetValue(id, out sp)) return sp;
            return Sprites["hand"];
        }

        private static Action<DrawRect> ToolDrawer(string kind, string c1, string c2)
        {
            return r =>
            {
                if (kind == "sword")
                {
                    for (int k = 0; k < 9; k++)
                    {
                        r(c1, 5 + k, 10 - k, 2, 2);
                        r(c2, 6 + k, 10 - k, 1, 1);
                    }
                    r("#7b4a22", 3, 12, 2, 2);
                    Line(r, 6, 9, 8, 11, "#e8c27a");
                    Line(r, 5, 10, 9, 10, "#e8c27a");
                    r("#7b4a22", 2, 13, 2, 2);
                }
                else
                {
                    Line(r, 3, 13, 11, 5, "#7b4a22");
                    Line(r, 4, 13, 12, 5, "#a06a35");
                    if (kind == "axe")
                    {
                        r(c1, 8, 2, 6, 5); r(c2, 8, 2, 6, 1); r(c2, 8, 2, 1, 5);
                    }
                    else
                    {
                        Line(r, 5, 4, 13, 4, c1); Line(r, 5, 5, 13, 5, c1);
                        Line(r, 4, 5, 5, 7, c1); Line(r, 14, 5, 14, 7, c1);
                        r(c2, 5, 4, 8, 1);
                    }
                }
            };
        }

        private static Action<DrawRect> Rod(string c, string g)
        {
            return r =>
            {
                for (int i = 0; i < 11; i++) r(i < 4 ? "#c98b4b" : c, 3 + i, 13 - i, 1, 1);
                r("#2a2a30", 2, 13, 2, 2);
                r(g, 4, 9, 3, 3);
                r("#dddddd", 5, 10, 1, 1);
                for (int j = 2; j < 11; j++) r("#e8e8e8", 14, j, 1, 1);
                r("#e23a3a", 13, 10, 3, 2);
            };
        }

        private static void FishIcon(string id, string a, string b, string c, bool sh, bool gr, bool stripe)
        {
            Icon(id, r =>
            {
                for (int j = -3; j <= 3; j++)
                {
                    int w = Mathf.RoundToInt(Mathf.Sqrt(Mathf.Max(0f, 1f - (j / 3.6f) * (j / 3.6f))) * (sh ? 6f : 5f));
                    string col = j < -1 ? a : (j < 1 ? b : c);
                    r(col, 8 - w + 1, 8 + j, w * 2, 1);
                }
                r(a, 1, 4, 2, 3); r(a, 1, 9, 2, 3); r(a, 3, 7, 2, 2);
                r(a, sh ? 7 : 6, sh ? 2 : 4, 3, 2);
                if (gr) for (int i = 5; i < 13; i += 3) r("#2a140a", i, 5, 1, 7);
                r(gr ? "#e8d0a0" : "#ffffff", 12, 6, 2, 2);
                r("#111111", 13, 6, 1, 1);
                if (stripe) for (int i = 4; i < 13; i++) r("#3a3420", i, 7, 1, 1);
                if (gr) r("#6b4423", 0, 8, 16, 1);
            });
        }

        private static void Art(string id, string[] rows, string keys, string[] colors)
        {
            Icon(id, r =>
            {
                int ox = (16 - rows[0].Length) / 2;
                int oy = (16 - rows.Length) / 2;
                for (int j = 0; j < rows.Length; j++)
                {
                    string row = rows[j];
                    for (int i = 0; i < row.Length; i++)
                    {
                        int idx = keys.IndexOf(row[i]);
                        if (idx >= 0) r(colors[idx], ox + i, oy + j, 1, 1);
                    }
                }
            });
        }

        private static void Blob(DrawRect r, int cx, int cy, int rad, string[] pal, int seed)
        {
            uint s = (uint)seed;
            Func<float> rng = () =>
            {
                s += 0x6D2B79F5u;
                uint t = s;
                t = (t ^ (t >> 15)) * (1u | t);
                uint u = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
                return u / 4294967296f;
            };
            for (int j = -rad; j <= rad; j++)
            {
                for (int i = -rad; i <= rad; i++)
                {
                    if (i * i + j * j > rad * rad + rad * 0.6f) continue;
                    float l = (-i - j) / (rad * 1.5f) + (rng() - 0.5f) * 0.55f;
                    string col = l > 0.6f ? pal[3] : l > 0.15f ? pal[2] : l > -0.35f ? pal[1] : pal[0];
                    r(col, cx + i, cy + j, 1, 1);
                }
            }
        }

        private static void Line(DrawRect r, int x0, int y0, int x1, int y1, string col)
        {
            int dx = Mathf.Abs(x1 - x0), dy = Mathf.Abs(y1 - y0);
            int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
            int e = dx - dy;
            for (int guard = 0; guard < 64; guard++)
            {
                r(col, x0, y0, 1, 1);
                if (x0 == x1 && y0 == y1) break;
                int e2 = 2 * e;
                if (e2 > -dy) { e -= dy; x0 += sx; }
                if (e2 < dx) { e += dx; y0 += sy; }
            }
        }

        private static void Icon(string id, Action<DrawRect> draw)
        {
            Color32[] buf = new Color32[256];
            DrawRect plot = (hex, x, y, w, h) =>
            {
                Color32 col = ParseHex(hex);
                for (int py = y; py < y + h; py++)
                {
                    if (py < 0 || py >= 16) continue;
                    for (int px = x; px < x + w; px++)
                    {
                        if (px < 0 || px >= 16) continue;
                        buf[py * 16 + px] = col;
                    }
                }
            };
            draw(plot);

            Color32[] outlined = new Color32[256];
            Array.Copy(buf, outlined, 256);
            for (int y = 0; y < 16; y++)
            {
                for (int x = 0; x < 16; x++)
                {
                    int idx = y * 16 + x;
                    if (buf[idx].a > 0) continue;
                    bool edge = (x > 0 && buf[idx - 1].a > 0) ||
                                (x < 15 && buf[idx + 1].a > 0) ||
                                (y > 0 && buf[idx - 16].a > 0) ||
                                (y < 15 && buf[idx + 16].a > 0);
                    if (edge) outlined[idx] = OutlineCol;
                }
            }

            // Flip Y when uploading to Unity Texture2D (canvas y=0 is top, Unity y=0 is bottom).
            Color32[] texPixels = new Color32[256];
            for (int y = 0; y < 16; y++)
            {
                int dstRow = (15 - y) * 16;
                int srcRow = y * 16;
                for (int x = 0; x < 16; x++) texPixels[dstRow + x] = outlined[srcRow + x];
            }

            Texture2D tex = new Texture2D(16, 16, TextureFormat.RGBA32, false);
            tex.filterMode = FilterMode.Point;
            tex.wrapMode = TextureWrapMode.Clamp;
            tex.SetPixels32(texPixels);
            tex.Apply(false, false);
            Textures[id] = tex;
            Sprites[id] = Sprite.Create(tex, new Rect(0, 0, 16, 16), new Vector2(0.5f, 0.5f), 16f);
        }

        private static string Hex(int rgb)
        {
            return "#" + (rgb & 0xFFFFFF).ToString("x6");
        }

        private static Color32 ParseHex(string hex)
        {
            if (string.IsNullOrEmpty(hex) || hex[0] != '#') return new Color32(255, 255, 255, 255);
            string s = hex.Substring(1);
            if (s.Length == 3) s = new string(new[] { s[0], s[0], s[1], s[1], s[2], s[2] });
            byte r = Convert.ToByte(s.Substring(0, 2), 16);
            byte g = Convert.ToByte(s.Substring(2, 2), 16);
            byte b = Convert.ToByte(s.Substring(4, 2), 16);
            return new Color32(r, g, b, 255);
        }
    }
}
