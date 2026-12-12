using System.Collections.Generic;
using UnityEngine;

namespace RimbaSunyi
{
    public sealed class MeshBuilder
    {
        private readonly List<Vector3> v = new List<Vector3>();
        private readonly List<Vector3> n = new List<Vector3>();
        private readonly List<Color> c = new List<Color>();
        private readonly List<Vector2> uv = new List<Vector2>();
        private readonly List<int> t0 = new List<int>();
        private readonly List<int> t1 = new List<int>();

        private static Mesh unitBox, unitSphere;

        private static void EnsurePrimitives()
        {
            if (unitBox != null) return;
            GameObject g1 = GameObject.CreatePrimitive(PrimitiveType.Cube);
            unitBox = Object.Instantiate(g1.GetComponent<MeshFilter>().sharedMesh);
            Object.DestroyImmediate(g1);

            GameObject g2 = GameObject.CreatePrimitive(PrimitiveType.Sphere);
            unitSphere = Object.Instantiate(g2.GetComponent<MeshFilter>().sharedMesh);
            Object.DestroyImmediate(g2);
        }

        public void AddBox(Matrix4x4 m, Color col, int sub = 0)
        {
            EnsurePrimitives();
            AddMesh(unitBox, m, col, sub);
        }

        public void AddSphere(Matrix4x4 m, Color col, int sub = 0)
        {
            EnsurePrimitives();
            AddMesh(unitSphere, m, col, sub);
        }

        public void AddMesh(Mesh src, Matrix4x4 m, Color col, int sub = 0)
        {
            if (src == null) return;
            Vector3[] vs = src.vertices;
            Vector3[] ns = src.normals;
            Vector2[] uvs = src.uv;
            int[] tris = src.triangles;
            int off = v.Count;
            List<int> dst = sub == 1 ? t1 : t0;
            for (int i = 0; i < vs.Length; i++)
            {
                v.Add(m.MultiplyPoint3x4(vs[i]));
                n.Add(i < ns.Length ? m.MultiplyVector(ns[i]).normalized : Vector3.up);
                c.Add(col);
                uv.Add(i < uvs.Length ? uvs[i] : Vector2.zero);
            }
            for (int i = 0; i < tris.Length; i++) dst.Add(off + tris[i]);
        }

        public void AddCylinder(Vector3 p, Vector3 dir, float len, float rBot, float rTop, int seg, Color col, bool caps = true, int sub = 0)
        {
            Quaternion q = dir.sqrMagnitude > 1e-6f ? Quaternion.FromToRotation(Vector3.up, dir.normalized) : Quaternion.identity;
            Matrix4x4 m = Matrix4x4.TRS(p, q, Vector3.one);
            int off = v.Count;
            List<int> dst = sub == 1 ? t1 : t0;
            float uvScale = len / Mathf.Max(0.02f, Mathf.Max(rBot, rTop) * 3f);

            for (int row = 0; row <= 1; row++)
            {
                float y = row * len;
                float rad = row == 0 ? rBot : rTop;
                for (int j = 0; j <= seg; j++)
                {
                    float a = j / (float)seg * RM.TAU;
                    float ca = Mathf.Cos(a), sa = Mathf.Sin(a);
                    Vector3 lp = new Vector3(ca * rad, y, sa * rad);
                    Vector3 ln = new Vector3(ca, 0f, sa);
                    v.Add(m.MultiplyPoint3x4(lp));
                    n.Add(m.MultiplyVector(ln).normalized);
                    c.Add(col);
                    uv.Add(new Vector2(j / (float)seg, row * uvScale));
                }
            }
            for (int j = 0; j < seg; j++)
            {
                int a = off + j, b = a + 1, cc = a + seg + 1, d = cc + 1;
                dst.Add(a); dst.Add(cc); dst.Add(b);
                dst.Add(b); dst.Add(cc); dst.Add(d);
            }
            if (caps)
            {
                if (rBot > 0.001f)
                {
                    int ci = v.Count;
                    v.Add(m.MultiplyPoint3x4(Vector3.zero));
                    n.Add(m.MultiplyVector(Vector3.down).normalized);
                    c.Add(col); uv.Add(new Vector2(0.5f, 0.5f));
                    for (int j = 0; j < seg; j++) { dst.Add(ci); dst.Add(off + j); dst.Add(off + j + 1); }
                }
                if (rTop > 0.001f)
                {
                    int topOff = off + seg + 1;
                    int ci = v.Count;
                    v.Add(m.MultiplyPoint3x4(new Vector3(0, len, 0)));
                    n.Add(m.MultiplyVector(Vector3.up).normalized);
                    c.Add(col); uv.Add(new Vector2(0.5f, 0.5f));
                    for (int j = 0; j < seg; j++) { dst.Add(ci); dst.Add(topOff + j + 1); dst.Add(topOff + j); }
                }
            }
        }

        public void AddCard(Vector3 center, Vector3 normal, float roll, float w, float h, Color col, int sub = 1)
        {
            Quaternion q = Quaternion.AngleAxis(roll * Mathf.Rad2Deg, normal) * Quaternion.FromToRotation(Vector3.forward, normal.normalized);
            Matrix4x4 m = Matrix4x4.TRS(center, q, new Vector3(w, h, 1f));
            AddQuadMatrix(m, col, normal.normalized, sub);
        }

        public void AddSprig(Vector3 start, Vector3 dir, float len, float w, float tilt, Color col, int sub = 1)
        {
            Vector3 d = dir.normalized;
            Vector3 up = Mathf.Abs(d.y) > 0.95f ? Vector3.right : Vector3.up;
            Vector3 x = Vector3.Cross(d, up).normalized;
            Vector3 z = Vector3.Cross(x, d).normalized;
            if (Mathf.Abs(tilt) > 1e-4f)
            {
                Quaternion qt = Quaternion.AngleAxis(tilt * Mathf.Rad2Deg, d);
                x = qt * x;
                z = qt * z;
            }
            Vector3 pos = start + d * (len * 0.5f);
            Matrix4x4 m = new Matrix4x4();
            m.SetColumn(0, new Vector4(x.x * w, x.y * w, x.z * w, 0));
            m.SetColumn(1, new Vector4(d.x * len * 1.1f, d.y * len * 1.1f, d.z * len * 1.1f, 0));
            m.SetColumn(2, new Vector4(z.x, z.y, z.z, 0));
            m.SetColumn(3, new Vector4(pos.x, pos.y, pos.z, 1));
            AddQuadMatrix(m, col, z, sub);
        }

        private void AddQuadMatrix(Matrix4x4 m, Color col, Vector3 norm, int sub)
        {
            int off = v.Count;
            List<int> dst = sub == 1 ? t1 : t0;
            Vector3[] pts =
            {
                new Vector3(-0.5f, -0.5f, 0), new Vector3(0.5f, -0.5f, 0),
                new Vector3(0.5f, 0.5f, 0), new Vector3(-0.5f, 0.5f, 0)
            };
            Vector2[] uvs = { Vector2.zero, Vector2.right, Vector2.one, Vector2.up };
            for (int i = 0; i < 4; i++)
            {
                v.Add(m.MultiplyPoint3x4(pts[i]));
                n.Add(norm);
                c.Add(col);
                uv.Add(uvs[i]);
            }
            dst.Add(off); dst.Add(off + 2); dst.Add(off + 1);
            dst.Add(off); dst.Add(off + 3); dst.Add(off + 2);
        }

        public void AddTriangle(Vector3 a, Vector3 b, Vector3 c3, Color ca, Color cb, Color cc, int sub = 0)
        {
            int off = v.Count;
            List<int> dst = sub == 1 ? t1 : t0;
            Vector3 norm = Vector3.Cross(b - a, c3 - a).normalized;
            if (norm.sqrMagnitude < 1e-6f) norm = Vector3.up;
            v.Add(a); v.Add(b); v.Add(c3);
            n.Add(norm); n.Add(norm); n.Add(norm);
            c.Add(ca); c.Add(cb); c.Add(cc);
            uv.Add(Vector2.zero); uv.Add(Vector2.right); uv.Add(Vector2.up);
            dst.Add(off); dst.Add(off + 1); dst.Add(off + 2);
        }

        public void AddBlob(Vector3 center, Vector3 scale, float jitter, int seed, Color col, int sub = 0)
        {
            EnsurePrimitives();
            Vector3[] vs = unitSphere.vertices;
            Vector3[] ns = unitSphere.normals;
            int[] tris = unitSphere.triangles;
            int off = v.Count;
            List<int> dst = sub == 1 ? t1 : t0;
            for (int i = 0; i < vs.Length; i++)
            {
                Vector3 p = vs[i];
                float h = 1f + jitter * (RM.Hs(Mathf.RoundToInt(p.x * 40), Mathf.RoundToInt(p.y * 40) + Mathf.RoundToInt(p.z * 40) * 7, seed) - 0.5f);
                Vector3 wp = center + Vector3.Scale(p * h, scale);
                v.Add(wp);
                n.Add(ns[i]);
                c.Add(col);
                uv.Add(new Vector2(p.x * 0.5f + 0.5f, p.y * 0.5f + 0.5f));
            }
            for (int i = 0; i < tris.Length; i++) dst.Add(off + tris[i]);
        }

        public void RadialFoliageNormals(Vector3 center, bool axisOnly, int startVertex)
        {
            for (int i = startVertex; i < v.Count; i++)
            {
                Vector3 p = v[i];
                Vector3 d = new Vector3(p.x - center.x, axisOnly ? 0f : p.y - center.y, p.z - center.z);
                if (d.sqrMagnitude < 1e-6f) d = Vector3.up;
                d.Normalize();
                d.y = d.y * 0.65f + (axisOnly ? 0.55f : 0.35f);
                n[i] = d.normalized;
            }
        }

        public int VertexCount { get { return v.Count; } }

        public Mesh Build(bool twoSubmeshes = false)
        {
            Mesh mesh = new Mesh();
            if (v.Count > 65535) mesh.indexFormat = UnityEngine.Rendering.IndexFormat.UInt32;
            mesh.SetVertices(v);
            mesh.SetNormals(n);
            mesh.SetColors(c);
            mesh.SetUVs(0, uv);
            if (twoSubmeshes && t1.Count > 0)
            {
                mesh.subMeshCount = 2;
                mesh.SetTriangles(t0, 0);
                mesh.SetTriangles(t1, 1);
            }
            else
            {
                if (t1.Count > 0) t0.AddRange(t1);
                mesh.SetTriangles(t0, 0);
            }
            mesh.RecalculateBounds();
            return mesh;
        }
    }

    public static class ObjectMeshes
    {
        private static Color GradientColor(float x, float y, float z, float[] ys, int[] cols)
        {
            int a = 0, b = ys.Length - 1;
            for (int i = 0; i < ys.Length - 1; i++)
            {
                if (y <= ys[i + 1]) { a = i; b = i + 1; break; }
            }
            float t = RM.Clamp01((y - ys[a]) / (Mathf.Approximately(ys[b], ys[a]) ? 1f : ys[b] - ys[a]));
            Color col = Color.Lerp(RM.Hex(cols[a]), RM.Hex(cols[b]), t);
            float jitter = 1f + (RM.Hs(Mathf.RoundToInt(x * 9f), Mathf.RoundToInt(y * 9f) + Mathf.RoundToInt(z * 9f) * 5, 31) - 0.5f) * 0.3f;
            return col * jitter;
        }

        public static Mesh Tree(ObjType type, int variant, uint seed)
        {
            int[] oakSeeds = { 3, 19, 41 }, birchSeeds = { 5, 23, 47 }, mapleSeeds = { 7, 29, 53 }, pineSeeds = { 11, 31, 59 };
            int vIdx = Mathf.Clamp(variant, 0, 2);
            if (type == ObjType.Pine) return BuildConifer(pineSeeds[vIdx]);
            if (type == ObjType.Birch)
                return BuildBroad(birchSeeds[vIdx], 4.8f, 0.17f, 0.45f, 6, 0.4f, 0.35f, 0.75f, 1.35f, 0.33f, 0.10f, 1.15f, 2, 0.7f, 12, 2,
                    new[] { 3.5f, 6f }, new[] { 0xa8bc48, 0xe0e07a });
            if (type == ObjType.AutumnTree)
                return BuildBroad(mapleSeeds[vIdx], 2.7f, 0.38f, 0.50f, 5, 0.5f, 0.80f, 1.25f, 1.80f, 0.20f, 0.04f, 1.80f, 2, 0.8f, 20, 4,
                    new[] { 2.6f, 3.6f, 4.4f, 5f, 6.2f }, new[] { 0x3f8f35, 0x78b43a, 0xd8b43a, 0xe8803a, 0xc83c24 });
            return BuildBroad(oakSeeds[vIdx], 3.1f, 0.32f, 0.50f, 5, 0.5f, 0.75f, 1.20f, 1.90f, 0.22f, 0.04f, 1.70f, 2, 0.8f, 18, 4,
                new[] { 3f, 5f, 7f }, new[] { 0x3a8a32, 0x58b04a, 0x90d85e });
        }

        private static Mesh BuildBroad(int seed, float th, float r0, float rt, int nl, float l0, float el0, float el1, float ll,
            float up, float droop, float cs, int ct, float mid, int fill, int nr, float[] stY, int[] stC)
        {
            RM.Mulberry rnd = new RM.Mulberry((uint)seed);
            System.Func<Vector3> rv = () => new Vector3(rnd.Next() * 2f - 1f, rnd.Next() * 2f - 1f, rnd.Next() * 2f - 1f);
            MeshBuilder mb = new MeshBuilder();
            Color bark = Color.white;

            const int N = 6;
            float H = th + 0.4f;
            Vector3[] pts = new Vector3[N + 1];
            float[] rad = new float[N + 1];
            pts[0] = new Vector3(0, -0.4f, 0);
            Vector3 dir = Vector3.up;
            for (int i = 1; i <= N; i++)
            {
                pts[i] = pts[i - 1] + dir * (H / N);
                dir = (dir + new Vector3((rnd.Next() - 0.5f) * 0.07f, 0f, (rnd.Next() - 0.5f) * 0.07f)).normalized;
            }
            for (int i = 0; i <= N; i++)
                rad[i] = r0 * (1f - (1f - rt) * i / N) * (1f + 0.35f * Mathf.Max(0f, 1f - i * 5f / N));

            for (int i = 0; i < N; i++)
                mb.AddCylinder(pts[i], pts[i + 1] - pts[i], (pts[i + 1] - pts[i]).magnitude, rad[i], rad[i + 1], 7, bark, false, 0);

            // Roots
            for (int i = 0; i < nr; i++)
            {
                float yw = i * RM.TAU / nr + rnd.Next() * 0.8f;
                float c = Mathf.Cos(yw), s = Mathf.Sin(yw);
                Vector3 rd = new Vector3(c * 0.88f, -0.48f, s * 0.88f).normalized;
                mb.AddCylinder(new Vector3(c * r0 * 0.45f, r0 * 0.8f, s * r0 * 0.45f), rd, r0 * 3f * (0.8f + rnd.Next() * 0.4f), r0 * 0.75f, r0 * 0.1f, 5, bark, false, 0);
            }

            List<Vector3> tips = new List<Vector3>();
            List<Vector3> tipDirs = new List<Vector3>();
            List<Vector3> segS = new List<Vector3>();
            List<Vector3> segE = new List<Vector3>();

            System.Action<Vector3, Vector3, float, float, int> grow = null;
            grow = (s, d, len, rr, dep) =>
            {
                Vector3 e = s + d * len;
                float r2 = rr * 0.6f;
                mb.AddCylinder(s, d, len, rr, r2, dep < 2 ? 5 : 4, bark, false, 0);
                if (dep >= 2)
                {
                    tips.Add(e);
                    tipDirs.Add(d);
                    return;
                }
                segS.Add(s); segE.Add(e);
                int nk = dep == 0 ? 2 : 2;
                for (int i = 0; i < nk; i++)
                {
                    float t = i == 0 ? 1f : 0.4f + rnd.Next() * 0.45f;
                    Vector3 ns = s + d * (len * t);
                    Vector3 ax = Vector3.Cross(d, rv());
                    if (ax.sqrMagnitude < 1e-6f) ax = Vector3.right;
                    ax.Normalize();
                    Vector3 nd = Quaternion.AngleAxis((i == 0 ? 0.28f : 0.55f + rnd.Next() * 0.5f) * Mathf.Rad2Deg, ax) * d;
                    nd.y += up - dep * droop;
                    nd.Normalize();
                    grow(ns, nd, len * (i == 0 ? 0.8f : 0.55f + rnd.Next() * 0.2f), r2 * (i == 0 ? 0.98f : 0.62f), dep + 1);
                }
            };

            for (int i = 0; i < nl; i++)
            {
                float t = l0 + (0.97f - l0) * (i / Mathf.Max(1f, nl - 1));
                float k = (t - l0) / (1f - l0);
                float f = Mathf.Min(N - 0.001f, t * N);
                int idx = Mathf.FloorToInt(f);
                float fr = f - idx;
                Vector3 tp = Vector3.Lerp(pts[idx], pts[idx + 1], fr);
                float tr = RM.Lerp(rad[idx], rad[idx + 1], fr);
                float az = i * 2.4f + rnd.Next() * 0.7f;
                float el = el1 + (el0 - el1) * k;
                Vector3 bDir = new Vector3(Mathf.Sin(el) * Mathf.Cos(az), Mathf.Cos(el), Mathf.Sin(el) * Mathf.Sin(az)).normalized;
                grow(tp, bDir, ll * (1f - 0.45f * k), tr * 0.62f, 0);
            }
            for (int i = 0; i < 2; i++)
                grow(pts[N], new Vector3((rnd.Next() - 0.5f) * 0.8f, 1f, (rnd.Next() - 0.5f) * 0.8f).normalized, ll * 0.55f, r0 * rt * 0.9f, 1);

            Vector3 crownCenter = Vector3.zero;
            for (int i = 0; i < tips.Count; i++) crownCenter += tips[i];
            if (tips.Count > 0) crownCenter /= tips.Count;
            float Rc = 1f;
            for (int i = 0; i < tips.Count; i++) Rc = Mathf.Max(Rc, Vector3.Distance(tips[i], crownCenter));
            Rc += cs * 0.5f;

            int leafStart = mb.VertexCount;
            System.Action<Vector3, float> put = (pos, sz) =>
            {
                Color baseCol = GradientColor(pos.x, pos.y, pos.z, stY, stC);
                float distK = 0.58f + 0.42f * Mathf.Min(1f, Vector3.Distance(pos, crownCenter) / Rc);
                Color col = baseCol * distK;
                col.a = 1f;
                for (int k = 0; k < 2; k++)
                {
                    Vector3 n = ((pos - crownCenter).normalized * 0.5f + new Vector3(0, 0.35f, 0) + rv() * 0.9f).normalized;
                    mb.AddCard(pos, n, rnd.Next() * RM.TAU, sz * (0.85f + rnd.Next() * 0.35f), sz * (0.85f + rnd.Next() * 0.35f), col, 1);
                }
            };

            for (int i = 0; i < tips.Count; i++)
                for (int j = 0; j < ct; j++)
                    put(tips[i] + rv() * (cs * 0.35f) + tipDirs[i] * (cs * 0.15f), cs);
            for (int i = 0; i < segS.Count; i++)
                if (rnd.Next() < mid) put(Vector3.Lerp(segS[i], segE[i], 0.5f + rnd.Next() * 0.4f) + rv() * (cs * 0.3f), cs * 0.9f);
            for (int k = 0; k < fill; k++)
            {
                int gi = rnd.Range(0, segS.Count - 1);
                put(Vector3.Lerp(segS[gi], segE[gi], 0.3f + rnd.Next() * 0.7f) + rv() * (cs * 0.45f), cs * (0.8f + rnd.Next() * 0.3f));
            }

            mb.RadialFoliageNormals(crownCenter, false, leafStart);
            return mb.Build(true);
        }

        private static Mesh BuildConifer(int seed)
        {
            RM.Mulberry rnd = new RM.Mulberry((uint)seed);
            MeshBuilder mb = new MeshBuilder();
            Color bark = Color.white;
            const float th = 6.6f, r0 = 0.22f, y0 = 1.5f, rb = 1.9f, dr = 0.28f;
            const int nw = 10, nb = 6, nr = 3;
            float[] stY = { 1.5f, 4f, 7f };
            int[] stC = { 0x1e5a30, 0x2f7a40, 0x4aa050 };

            mb.AddCylinder(new Vector3(0, -0.4f, 0), Vector3.up, th + 0.42f, r0 * 1.25f, 0.02f, 7, bark, false, 0);
            for (int i = 0; i < nr; i++)
            {
                float yw = i * RM.TAU / nr + rnd.Next() * 0.8f;
                float c = Mathf.Cos(yw), s = Mathf.Sin(yw);
                mb.AddCylinder(new Vector3(c * r0 * 0.45f, r0 * 0.8f, s * r0 * 0.45f), new Vector3(c * 0.88f, -0.48f, s * 0.88f).normalized, r0 * 2.8f, r0 * 0.75f, r0 * 0.1f, 5, bark, false, 0);
            }

            int leafStart = mb.VertexCount;
            for (int i = 0; i < nw; i++)
            {
                float t = i / (float)(nw - 1);
                float y = y0 + (th - y0 - 0.45f) * t;
                float Rl = rb * (1f - t * 0.9f) + 0.3f;
                int count = nb - (t > 0.65f ? 1 : 0);
                float off = rnd.Next() * RM.TAU;
                for (int j = 0; j < count; j++)
                {
                    float az = off + j * RM.TAU / count + (rnd.Next() - 0.5f) * 0.5f;
                    Vector3 dir = new Vector3(Mathf.Cos(az), -dr * (1f - t * 0.5f) + (rnd.Next() - 0.5f) * 0.1f, Mathf.Sin(az)).normalized;
                    float len = Rl * (0.9f + rnd.Next() * 0.25f);
                    Vector3 s = new Vector3(Mathf.Cos(az) * 0.04f, y + (rnd.Next() - 0.5f) * 0.12f, Mathf.Sin(az) * 0.04f);
                    mb.AddCylinder(s, dir, len, 0.05f, 0.015f, 4, bark, false, 0);
                    Vector3 tip = s + dir * (len * 0.5f);
                    Color lc = GradientColor(tip.x, tip.y, tip.z, stY, stC) * (1.15f * (0.55f + 0.45f * Mathf.Min(1f, Mathf.Sqrt(tip.x * tip.x + tip.z * tip.z) / (rb * 0.6f + 0.4f))));
                    lc.a = 1f;
                    mb.AddSprig(s, dir, len, len * 0.95f, 0f, lc, 1);
                    mb.AddSprig(s, dir, len, len * 0.85f, 0.6f * ((j & 1) != 0 ? 1f : -1f), lc, 1);
                }
            }
            Color topC = GradientColor(0, th, 0, stY, stC); topC.a = 1f;
            mb.AddSprig(new Vector3(0, th - 0.7f, 0), Vector3.up, 0.95f, 0.9f, 0f, topC, 1);
            mb.AddSprig(new Vector3(0, th - 0.7f, 0), Vector3.up, 0.95f, 0.9f, 1.5708f, topC, 1);
            mb.RadialFoliageNormals(Vector3.zero, true, leafStart);
            return mb.Build(true);
        }

        public static Mesh Cactus(int variant, uint seed)
        {
            RM.Mulberry rnd = new RM.Mulberry(seed * 71 + (uint)variant * 13);
            MeshBuilder mb = new MeshBuilder();
            Color green = RM.Hex(0x4aaa5a), dark = RM.Hex(0x2a7a3a), flower = RM.Hex(0xe8509a), yellow = RM.Hex(0xf4d03f);
            int kind = Mathf.Clamp(variant, 0, 5);
            if (kind == 2 || kind == 4)
            {
                // Barrel cactus with top flower
                mb.AddBlob(new Vector3(0, 0.45f, 0), new Vector3(0.55f, 0.45f, 0.55f), 0.12f, 21 + variant, green);
                if (kind == 4)
                {
                    mb.AddBlob(new Vector3(0.36f, 0.25f, 0.1f), new Vector3(0.24f, 0.24f, 0.24f), 0.12f, 22, dark);
                    mb.AddBlob(new Vector3(-0.3f, 0.22f, -0.2f), new Vector3(0.22f, 0.22f, 0.22f), 0.12f, 23, green);
                }
                mb.AddBlob(new Vector3(0, 0.92f, 0), new Vector3(0.14f, 0.08f, 0.14f), 0.15f, 24, kind == 2 ? flower : yellow);
                return mb.Build();
            }
            if (kind == 1)
            {
                // Clustered organ-pipe cactus
                float[,] cols = { { 0, 0, 2.3f, 0.21f }, { 0.36f, 0.1f, 1.7f, 0.18f }, { -0.32f, 0.08f, 1.35f, 0.16f }, { 0.08f, -0.34f, 1.0f, 0.14f } };
                for (int i = 0; i < 4; i++)
                {
                    mb.AddCylinder(new Vector3(cols[i, 0], 0, cols[i, 1]), Vector3.up, cols[i, 2], cols[i, 3] * 1.15f, cols[i, 3], 8, i % 2 == 0 ? green : dark);
                    mb.AddBlob(new Vector3(cols[i, 0], cols[i, 2], cols[i, 1]), Vector3.one * cols[i, 3] * 0.95f, 0.05f, 30 + i, green);
                }
                return mb.Build();
            }
            // Classic saguaro variants
            float h = kind == 3 ? 2.1f : 2.6f;
            float r = kind == 5 ? 0.2f : 0.28f;
            mb.AddCylinder(Vector3.zero, Vector3.up, h, r, r * 0.85f, 8, green);
            mb.AddBlob(new Vector3(0, h, 0), Vector3.one * (r * 0.85f), 0.05f, 40, green);
            for (int sd = -1; sd <= 1; sd += 2)
            {
                float ay = (sd > 0 ? 0.95f : 1.45f) + rnd.Next() * 0.25f;
                float armLen = 0.5f + rnd.Next() * 0.2f;
                float upLen = 0.75f + rnd.Next() * 0.35f;
                float ar = r * 0.62f;
                mb.AddCylinder(new Vector3(0, ay, 0), new Vector3(sd, 0, 0), armLen, ar, ar, 7, dark);
                mb.AddCylinder(new Vector3(sd * armLen, ay, 0), Vector3.up, upLen, ar, ar * 0.9f, 7, green);
                mb.AddBlob(new Vector3(sd * armLen, ay + upLen, 0), Vector3.one * (ar * 0.9f), 0.05f, 50 + sd, green);
            }
            return mb.Build();
        }

        public static Mesh Rock(bool ore, uint seed)
        {
            MeshBuilder mb = new MeshBuilder();
            Color col = ore ? RM.Hex(0xb59a86) : RM.Hex(0x8d8b99);
            mb.AddBlob(new Vector3(0, 0.45f, 0), new Vector3(0.95f, 0.7f, 0.85f), 0.32f, unchecked((int)seed) + 11, col);
            mb.AddBlob(new Vector3(0.45f, 0.28f, 0.2f), new Vector3(0.5f, 0.4f, 0.55f), 0.28f, unchecked((int)seed) + 22, col * 0.88f);
            if (ore)
            {
                RM.Mulberry rnd = new RM.Mulberry(seed + 99);
                Color oreC = RM.Hex(0xb5602a);
                for (int i = 0; i < 6; i++)
                {
                    float a = i * RM.TAU / 6f + rnd.Next() * 0.4f;
                    mb.AddBlob(new Vector3(Mathf.Cos(a) * 0.62f, 0.32f + rnd.Next() * 0.38f, Mathf.Sin(a) * 0.62f),
                        Vector3.one * (0.14f + rnd.Next() * 0.06f), 0.25f, 70 + i, oreC);
                }
            }
            return mb.Build();
        }

        public static Mesh Bush(uint seed)
        {
            RM.Mulberry rnd = new RM.Mulberry(4242 + seed);
            MeshBuilder mb = new MeshBuilder();
            for (int i = 0; i < 7; i++)
            {
                float yw = i * 0.9f + rnd.Next() * 0.4f, tl = 0.35f + rnd.Next() * 0.35f;
                Vector3 dir = new Vector3(Mathf.Sin(yw) * Mathf.Sin(tl), Mathf.Cos(tl), Mathf.Cos(yw) * Mathf.Sin(tl));
                mb.AddCylinder(Vector3.zero, dir, 0.92f, 0.05f, 0.02f, 5, RM.Hex(0x6b4a2a), false, 0);
            }
            for (int i = 0; i < 8; i++)
            {
                float yw = rnd.Next() * RM.TAU, ph = 0.15f + rnd.Next() * 0.9f, R = 0.66f + rnd.Next() * 0.1f;
                Vector3 c = new Vector3(Mathf.Sin(yw) * R * Mathf.Cos(ph), 0.3f + R * Mathf.Sin(ph), Mathf.Cos(yw) * R * Mathf.Cos(ph));
                int n = 3 + rnd.Range(0, 3);
                for (int j = 0; j < n; j++)
                    mb.AddBlob(c + new Vector3((rnd.Next() - 0.5f) * 0.18f, (rnd.Next() - 0.5f) * 0.16f, (rnd.Next() - 0.5f) * 0.18f),
                        Vector3.one * 0.075f, 0.1f, 80 + i * 5 + j, RM.Hex(0x3f5fa6), 0);
            }
            float[] ys = { 0.15f, 0.6f, 1.15f };
            int[] cols = { 0x1f5a26, 0x3f8f36, 0x6cc04a };
            for (int i = 0; i < 95; i++)
            {
                float yw = rnd.Next() * RM.TAU, ph = 0.05f + rnd.Next() * 1.3f, R = 0.25f + rnd.Next() * 0.6f;
                Vector3 pos = new Vector3(Mathf.Sin(yw) * R * Mathf.Cos(ph), 0.3f + R * Mathf.Sin(ph) * 1.05f, Mathf.Cos(yw) * R * Mathf.Cos(ph));
                Vector3 norm = (pos - new Vector3(0, 0.4f, 0)).normalized;
                Color lc = GradientColor(pos.x, pos.y, pos.z, ys, cols); lc.a = 1f;
                mb.AddCard(pos, norm, rnd.Next() * RM.TAU, 0.45f, 0.56f, lc, 1);
            }
            return mb.Build(true);
        }

        public static Mesh Grass(int variant, uint seed)
        {
            RM.Mulberry rnd = new RM.Mulberry((uint)(901 + variant));
            MeshBuilder mb = new MeshBuilder();
            int nb = variant == 0 ? 52 : variant == 1 ? 38 : 44;
            float Hmin = variant == 1 ? 0.8f : variant == 2 ? 0.35f : 0.5f;
            float Hmax = variant == 1 ? 1.3f : variant == 2 ? 0.7f : 0.95f;
            float rad = 0.32f;
            Color c0 = new Color(0.08f, 0.20f, 0.06f);
            Color c1 = new Color(0.22f, 0.46f, 0.10f);
            Color c2 = new Color(0.55f, 0.72f, 0.22f);

            for (int b = 0; b < nb; b++)
            {
                float a = rnd.Next() * RM.TAU, r = Mathf.Sqrt(rnd.Next()) * rad;
                float bx = Mathf.Cos(a) * r, bz = Mathf.Sin(a) * r;
                float H = Hmin + rnd.Next() * (Hmax - Hmin) * (1f - 0.45f * r / rad);
                float ph = rnd.Next() * RM.TAU;
                float lean = (0.15f + rnd.Next() * 0.55f) * (0.5f + r / rad);
                float w = 0.032f + rnd.Next() * 0.025f;
                float dx = Mathf.Sin(ph), dz = Mathf.Cos(ph), px = Mathf.Cos(ph), pz = -Mathf.Sin(ph);
                float v = 0.85f + rnd.Next() * 0.3f;
                Color ca = c0 * v, cb = c1 * v, cc = c2 * v;
                Vector3 p0 = new Vector3(bx - px * w, 0, bz - pz * w);
                Vector3 p1 = new Vector3(bx + px * w, 0, bz + pz * w);
                Vector3 pm0 = new Vector3(bx + dx * lean * H * 0.25f - px * w * 0.6f, H * 0.5f, bz + dz * lean * H * 0.25f - pz * w * 0.6f);
                Vector3 pm1 = new Vector3(bx + dx * lean * H * 0.25f + px * w * 0.6f, H * 0.5f, bz + dz * lean * H * 0.25f + pz * w * 0.6f);
                Vector3 tip = new Vector3(bx + dx * lean * H, H, bz + dz * lean * H);
                mb.AddTriangle(p0, p1, pm0, ca, ca, cb, 1);
                mb.AddTriangle(p1, pm1, pm0, ca, cb, cb, 1);
                mb.AddTriangle(pm0, pm1, tip, cb, cb, cc, 1);
            }
            return mb.Build(true);
        }
    }

    public static class PlacedMeshes
    {
        public static GameObject BuildBoat(Material hullMat, Material objMat, out Transform wheelTransform)
        {
            GameObject root = new GameObject("Boat");

            // Detailed lofted fishing boat hull matching boatParts in script.js
            const float stern = -3.4f, bow = 4.6f, LL = bow - stern, MB = 1.3f, y0 = 0.55f;
            const int NS = 24, NP = 6;

            System.Func<float, float> beam = u => u < 0.55f
                ? MB * (0.82f + 0.18f * Mathf.Min(1f, u / 0.12f))
                : MB * Mathf.Pow(Mathf.Max(0f, 1f - Mathf.Pow((u - 0.55f) / 0.45f, 2f)), 0.55f);
            System.Func<float, float> hg = u => 1.12f + (u > 0.55f ? 0.55f * Mathf.Pow((u - 0.55f) / 0.45f, 2f) : 0f) + (u < 0.1f ? 0.04f : 0f);
            System.Func<float, float> ky = u => (u < 0.15f ? 0.28f * (1f - u / 0.15f) : 0f) + (u > 0.5f ? 0.85f * Mathf.Pow((u - 0.5f) / 0.5f, 2.2f) : 0f);
            System.Func<float, Color> paint = t => t < 0.3f ? RM.Hex(0x7a2e26) : t < 0.82f ? RM.Hex(0x3f7391) : RM.Hex(0xe6dfc6);

            List<Vector3> ps = new List<Vector3>();
            List<Vector2> uv = new List<Vector2>();
            List<Color> co = new List<Color>();
            List<int> id = new List<int>();

            System.Func<float, float, float, float, float, Color, int> addV = (x, y, z, uu, vv, col) =>
            {
                ps.Add(new Vector3(x, y, z));
                uv.Add(new Vector2(uu, vv));
                co.Add(col);
                return ps.Count - 1;
            };

            System.Func<bool, int[,]> loft = inner =>
            {
                int[,] rows = new int[NS + 1, 2 * NP + 2];
                for (int i = 0; i <= NS; i++)
                {
                    float u = i / (float)NS;
                    float bm = beam(u) * (inner ? 0.9f : 1f);
                    float h = inner ? hg(u) - 0.04f : hg(u);
                    float k = ky(u) + (inner ? 0.1f : 0f);
                    for (int j = 0; j <= 2 * NP + 1; j++)
                    {
                        float sd = j <= NP ? -1f : 1f;
                        float t = j <= NP ? 1f - j / (float)NP : (j - NP - 1) / (float)NP;
                        rows[i, j] = addV(sd * bm * (0.2f + 0.8f * Mathf.Pow(t, 0.7f)), k + (h - k) * t, stern + u * LL,
                            u * LL * 0.32f, t * 2.2f, inner ? RM.Hex(0xc9a06a) : paint(t));
                    }
                }
                for (int i = 0; i < NS; i++)
                    for (int j = 0; j < 2 * NP + 1; j++)
                    {
                        int A = rows[i, j], B = rows[i, j + 1], C = rows[i + 1, j], D = rows[i + 1, j + 1];
                        if (inner) { id.Add(A); id.Add(B); id.Add(C); id.Add(B); id.Add(D); id.Add(C); }
                        else { id.Add(A); id.Add(C); id.Add(B); id.Add(B); id.Add(C); id.Add(D); }
                    }
                return rows;
            };

            int[,] ro = loft(false);
            int[,] ri = loft(true);

            // Gunwale rail connecting outer & inner rim
            int[] railCols = { 0, 2 * NP + 1 };
            for (int rIdx = 0; rIdx < 2; rIdx++)
            {
                int j = railCols[rIdx];
                for (int i = 0; i < NS; i++)
                {
                    int q0 = addV(ps[ro[i, j]].x, ps[ro[i, j]].y, ps[ro[i, j]].z, i * 0.8f, 0, RM.Hex(0xe6dfc6));
                    int q1 = addV(ps[ro[i + 1, j]].x, ps[ro[i + 1, j]].y, ps[ro[i + 1, j]].z, (i + 1) * 0.8f, 0, RM.Hex(0xe6dfc6));
                    int q2 = addV(ps[ri[i, j]].x, ps[ri[i, j]].y, ps[ri[i, j]].z, i * 0.8f, 1, RM.Hex(0xe6dfc6));
                    int q3 = addV(ps[ri[i + 1, j]].x, ps[ri[i + 1, j]].y, ps[ri[i + 1, j]].z, (i + 1) * 0.8f, 1, RM.Hex(0xe6dfc6));
                    if (rIdx == 0) { id.Add(q0); id.Add(q2); id.Add(q1); id.Add(q2); id.Add(q3); id.Add(q1); }
                    else { id.Add(q0); id.Add(q1); id.Add(q2); id.Add(q2); id.Add(q1); id.Add(q3); }
                }
            }

            // Stern transom
            for (int pass = 0; pass < 2; pass++)
            {
                int[,] rw = pass == 0 ? ro : ri;
                Color col = pass == 0 ? RM.Hex(0x3f7391) : RM.Hex(0xb08550);
                float zo = pass == 1 ? 0.04f : 0f;
                float cy = (ps[rw[0, 0]].y + ps[rw[0, NP]].y) * 0.5f;
                int center = addV(0, cy, stern + zo, 0.5f, 0.5f, col);
                int[] vs = new int[2 * NP + 2];
                for (int n = 0; n < vs.Length; n++)
                {
                    Vector3 p = ps[rw[0, n]];
                    vs[n] = addV(p.x, p.y, p.z + zo, n / 18f, p.y * 1.6f, col);
                }
                for (int n = 0; n < vs.Length - 1; n++)
                {
                    if (pass == 0) { id.Add(center); id.Add(vs[n + 1]); id.Add(vs[n]); }
                    else { id.Add(center); id.Add(vs[n]); id.Add(vs[n + 1]); }
                }
            }

            // Deck floor
            int prevL = -1, prevR = -1;
            for (int i = 0; i <= NS; i++)
            {
                float u = i / (float)NS;
                float bm = beam(u) * 0.9f, h = hg(u) - 0.04f, k = ky(u) + 0.1f;
                float yf = Mathf.Max(y0, k + 0.02f);
                float t = RM.Clamp01((yf - k) / Mathf.Max(0.01f, h - k));
                float x = bm * (0.2f + 0.8f * Mathf.Pow(t, 0.7f)), z = stern + u * LL;
                int cL = addV(-x, yf, z, z * 0.35f, -x * 0.9f, RM.Hex(0xb9915f));
                int cR = addV(x, yf, z, z * 0.35f, x * 0.9f, RM.Hex(0xb9915f));
                if (prevL >= 0) { id.Add(prevL); id.Add(cL); id.Add(prevR); id.Add(prevR); id.Add(cL); id.Add(cR); }
                prevL = cL; prevR = cR;
            }

            Mesh hullMesh = new Mesh();
            hullMesh.SetVertices(ps);
            hullMesh.SetUVs(0, uv);
            hullMesh.SetColors(co);
            hullMesh.SetTriangles(id, 0);
            hullMesh.RecalculateNormals();
            hullMesh.RecalculateBounds();

            GameObject hullGo = new GameObject("Hull");
            hullGo.transform.SetParent(root.transform, false);
            hullGo.AddComponent<MeshFilter>().sharedMesh = hullMesh;
            hullGo.AddComponent<MeshRenderer>().sharedMaterial = hullMat;

            // Cabin, mast, boom, fenders, console
            MeshBuilder mb = new MeshBuilder();
            Color wood = RM.Hex(0xc9a06a), dkw = RM.Hex(0x6b4423), wh = RM.Hex(0xe8e2cc), red = RM.Hex(0xa8442f);
            Color dark = RM.Hex(0x2a2a30), metal = RM.Hex(0x7a7a86), rub = RM.Hex(0x1c1c20), rope = RM.Hex(0xc8b078);
            Color glass = RM.Hex(0x8ec8e4);

            System.Action<float, float, float, float, float, float, Color> addB = (w, h, d, x, y, z, col) =>
                mb.AddBox(Matrix4x4.TRS(new Vector3(x, y, z), Quaternion.identity, new Vector3(w, h, d)), col);

            for (int sd = -1; sd <= 1; sd += 2)
            {
                float x = sd * 0.8f;
                addB(0.1f, 0.95f, 2.1f, x, y0 + 0.475f, -1.35f, wh);
                addB(0.1f, 0.12f, 2.1f, x, y0 + 1.98f, -1.35f, wh);
                addB(0.03f, 0.95f, 0.95f, x, y0 + 1.5f, -0.85f, glass);
                addB(0.03f, 0.95f, 0.95f, x, y0 + 1.5f, -1.85f, glass);
                float[] zs = { -2.35f, -1.35f, -0.35f };
                foreach (float z in zs) addB(0.1f, 1.0f, 0.1f, x, y0 + 1.5f, z, wh);
            }
            addB(1.7f, 0.95f, 0.1f, 0, y0 + 0.475f, -0.3f, wh);
            addB(1.7f, 0.95f, 0.04f, 0, y0 + 1.5f, -0.3f, glass);
            addB(0.08f, 0.95f, 0.08f, 0, y0 + 1.5f, -0.3f, wh);
            addB(2.4f, 0.12f, 2.7f, 0, y0 + 2.1f, -1.25f, red);
            addB(1.7f, 0.12f, 0.55f, 0, y0 + 0.95f, -0.55f, wood);
            addB(0.12f, 0.3f, 0.12f, 0, y0 + 1.1f, -0.68f, dark);
            addB(0.3f, 0.18f, 0.2f, 0.5f, y0 + 1.07f, -0.5f, dark);
            addB(0.22f, 0.1f, 0.02f, 0.5f, y0 + 1.1f, -0.4f, RM.Hex(0x66ffcc));

            mb.AddCylinder(new Vector3(0.5f, y0 + 2.2f, -2.0f), Vector3.up, 0.8f, 0.2f, 0.16f, 8, dark);
            mb.AddCylinder(new Vector3(0.5f, y0 + 2.95f, -2.0f), Vector3.up, 0.1f, 0.16f, 0.22f, 8, dark);
            mb.AddCylinder(new Vector3(-0.7f, y0 + 2.1f, -2.0f), Vector3.up, 1.4f, 0.015f, 0.015f, 5, metal);

            // Mast & boom
            mb.AddCylinder(new Vector3(0, y0, 1.6f), Vector3.up, 3.9f, 0.09f, 0.06f, 7, wood);
            addB(1.0f, 0.06f, 0.06f, 0, y0 + 2.9f, 1.6f, wood);
            mb.AddBlob(new Vector3(0, y0 + 3.98f, 1.6f), Vector3.one * 0.12f, 0f, 1, RM.Hex(0xffe9a0));
            Vector3 boomDir = new Vector3(0, Mathf.Cos(1.05f), Mathf.Sin(1.05f));
            mb.AddCylinder(new Vector3(0, y0 + 1.0f, 1.6f), boomDir, 2.6f, 0.05f, 0.04f, 6, wood);
            Vector3 boomTip = new Vector3(0, y0 + 1.0f, 1.6f) + boomDir * 2.6f;
            mb.AddCylinder(new Vector3(0, y0 + 3.8f, 1.6f), boomTip - new Vector3(0, y0 + 3.8f, 1.6f), Vector3.Distance(new Vector3(0, y0 + 3.8f, 1.6f), boomTip), 0.012f, 0.012f, 4, rope);
            mb.AddCylinder(new Vector3(0, y0 + 2.9f, 1.6f), boomTip - new Vector3(0, y0 + 2.9f, 1.6f), Vector3.Distance(new Vector3(0, y0 + 2.9f, 1.6f), boomTip), 0.012f, 0.012f, 4, rope);
            mb.AddBlob(boomTip, Vector3.one * 0.07f, 0f, 2, metal);

            // Port/starboard lights + crate + bollards
            mb.AddBlob(new Vector3(0.85f, 1.58f, 3.3f), Vector3.one * 0.08f, 0f, 3, RM.Hex(0xff3a3a));
            mb.AddBlob(new Vector3(-0.85f, 1.58f, 3.3f), Vector3.one * 0.08f, 0f, 4, RM.Hex(0x3aff6a));
            addB(1.0f, 0.25f, 0.9f, 0, y0 + 0.12f, 0.8f, wood);
            addB(0.9f, 0.05f, 0.8f, 0, y0 + 0.27f, 0.8f, dkw);
            mb.AddCylinder(new Vector3(0, y0, 3.9f), Vector3.up, 0.3f, 0.12f, 0.1f, 6, metal);
            mb.AddCylinder(new Vector3(0, y0, -3.2f), Vector3.up, 0.3f, 0.12f, 0.1f, 6, metal);

            // Side fenders
            for (int sd = -1; sd <= 1; sd += 2)
            {
                float[] fzs = { 0.3f, 1.3f, 2.3f };
                foreach (float z in fzs)
                {
                    float u = (z - stern) / LL;
                    float x = beam(u) * 0.85f + 0.09f;
                    mb.AddBlob(new Vector3(sd * x, 0.9f, z), new Vector3(0.14f, 0.24f, 0.24f), 0.05f, 9, rub);
                }
            }

            GameObject upperGo = new GameObject("CabinAndMast");
            upperGo.transform.SetParent(root.transform, false);
            upperGo.AddComponent<MeshFilter>().sharedMesh = mb.Build();
            upperGo.AddComponent<MeshRenderer>().sharedMaterial = objMat;

            // Separate steering wheel child
            GameObject wg = new GameObject("Wheel");
            wg.transform.SetParent(root.transform, false);
            wg.transform.localPosition = new Vector3(0, y0 + 1.28f, -0.68f);
            MeshBuilder wb = new MeshBuilder();
            Color gold = RM.Hex(0xd4a84a);
            for (int k = 0; k < 8; k++)
            {
                float a0 = k * RM.TAU / 8f, a1 = (k + 1) * RM.TAU / 8f;
                Vector3 p0 = new Vector3(Mathf.Cos(a0) * 0.26f, Mathf.Sin(a0) * 0.26f, 0);
                Vector3 p1 = new Vector3(Mathf.Cos(a1) * 0.26f, Mathf.Sin(a1) * 0.26f, 0);
                wb.AddCylinder(p0, p1 - p0, Vector3.Distance(p0, p1), 0.032f, 0.032f, 6, dkw);
                wb.AddBlob(new Vector3(Mathf.Cos(a0) * 0.31f, Mathf.Sin(a0) * 0.31f, 0), Vector3.one * 0.04f, 0f, k, gold);
                if (k < 4) wb.AddBox(Matrix4x4.TRS(Vector3.zero, Quaternion.Euler(0, 0, k * 45f), new Vector3(0.03f, 0.52f, 0.03f)), dkw);
            }
            wb.AddBlob(Vector3.zero, Vector3.one * 0.06f, 0f, 10, gold);
            wg.AddComponent<MeshFilter>().sharedMesh = wb.Build();
            wg.AddComponent<MeshRenderer>().sharedMaterial = objMat;
            wheelTransform = wg.transform;

            return root;
        }

        public static GameObject BuildTorch(Material objMat, Material flameMat, out List<Material> flameMats)
        {
            flameMats = new List<Material>();
            GameObject root = new GameObject("Torch");
            MeshBuilder mb = new MeshBuilder();
            Color bark = RM.Hex(0x6b4a2a), rope = RM.Hex(0xc8b078), charcoal = RM.Hex(0x281e1a), flint = RM.Hex(0x4b3322);
            mb.AddCylinder(Vector3.zero, new Vector3(0.01f, 1f, 0.01f).normalized, 0.85f, 0.052f, 0.038f, 8, bark);
            mb.AddCylinder(new Vector3(0, 0.72f, 0), Vector3.up, 0.32f, 0.055f, 0.045f, 8, charcoal);
            for (int i = 0; i < 6; i++)
                mb.AddCylinder(new Vector3(0, 0.78f + i * 0.035f, 0), new Vector3(0.15f, 1f, 0.05f).normalized, 0.025f, 0.068f, 0.068f, 10, rope);
            mb.AddBox(Matrix4x4.TRS(new Vector3(-0.07f, 0.94f, 0.02f), Quaternion.Euler(12, 45, 20), new Vector3(0.06f, 0.14f, 0.02f)), flint);
            GameObject body = new GameObject("Body");
            body.transform.SetParent(root.transform, false);
            body.AddComponent<MeshFilter>().sharedMesh = mb.Build();
            body.AddComponent<MeshRenderer>().sharedMaterial = objMat;

            AddFlameStrip(root.transform, flameMat, flameMats, new Vector3(0, 1.04f, 0), 0.42f, 0.74f, 0.3f);
            AddFlameStrip(root.transform, flameMat, flameMats, new Vector3(0, 1.04f, 0), 0.25f, 0.41f, 2.1f);
            return root;
        }

        public static GameObject BuildFire(Material objMat, Material flameMat, out List<Material> flameMats)
        {
            flameMats = new List<Material>();
            GameObject root = new GameObject("Campfire");
            MeshBuilder mb = new MeshBuilder();
            RM.Mulberry rnd = new RM.Mulberry(31);
            Color stone = RM.Hex(0x8d8b99), bark = RM.Hex(0x6b4a2a), coal = RM.Hex(0xff4a10), ash = RM.Hex(0x28201c);
            mb.AddCylinder(new Vector3(0, 0.005f, 0), Vector3.up, 0.02f, 0.65f, 0.65f, 14, ash);
            for (int i = 0; i < 11; i++)
            {
                float a = i / 11f * RM.TAU + (rnd.Next() - 0.5f) * 0.25f;
                float d = 0.58f + rnd.Next() * 0.07f;
                mb.AddBlob(new Vector3(Mathf.Cos(a) * d, 0.06f, Mathf.Sin(a) * d),
                    new Vector3(0.15f + rnd.Next() * 0.08f, 0.1f + rnd.Next() * 0.05f, 0.14f + rnd.Next() * 0.07f), 0.25f, 10 + i, stone * (0.85f + rnd.Next() * 0.25f));
            }
            for (int i = 0; i < 6; i++)
            {
                float a = rnd.Next() * RM.TAU, d = rnd.Next() * 0.18f;
                mb.AddBlob(new Vector3(Mathf.Cos(a) * d, 0.045f, Mathf.Sin(a) * d), new Vector3(0.08f, 0.05f, 0.08f), 0.3f, 50 + i, coal);
            }
            for (int i = 0; i < 7; i++)
            {
                float a = i / 7f * RM.TAU + (rnd.Next() - 0.5f) * 0.35f;
                float len = 0.78f + rnd.Next() * 0.18f, tl = 0.33f + rnd.Next() * 0.08f, rb = 0.28f + rnd.Next() * 0.07f;
                Vector3 dir = new Vector3(-Mathf.Cos(a) * Mathf.Sin(tl), Mathf.Cos(tl), -Mathf.Sin(a) * Mathf.Sin(tl)).normalized;
                mb.AddCylinder(new Vector3(Mathf.Cos(a) * rb, 0.07f, Mathf.Sin(a) * rb), dir, len, 0.055f, 0.042f, 7, bark);
            }
            GameObject body = new GameObject("Body");
            body.transform.SetParent(root.transform, false);
            body.AddComponent<MeshFilter>().sharedMesh = mb.Build();
            body.AddComponent<MeshRenderer>().sharedMaterial = objMat;

            AddFlameStrip(root.transform, flameMat, flameMats, new Vector3(0, 0.12f, 0), 0.95f, 1.45f, 1.3f);
            AddFlameStrip(root.transform, flameMat, flameMats, new Vector3(0.13f, 0.12f, 0.1f), 0.59f, 1.01f, 4.7f);
            AddFlameStrip(root.transform, flameMat, flameMats, new Vector3(-0.12f, 0.12f, -0.13f), 0.52f, 0.90f, 8.1f);
            AddFlameStrip(root.transform, flameMat, flameMats, new Vector3(0, 0.12f, 0), 0.38f, 0.72f, 11.9f);
            return root;
        }

        private static void AddFlameStrip(Transform parent, Material baseMat, List<Material> outMats, Vector3 pos, float w, float h, float seed)
        {
            Mesh m = new Mesh();
            m.vertices = new[] { new Vector3(-0.5f, 0, 0), new Vector3(0.5f, 0, 0), new Vector3(0.5f, 1, 0), new Vector3(-0.5f, 1, 0) };
            m.uv = new[] { Vector2.zero, Vector2.right, Vector2.one, Vector2.up };
            m.triangles = new[] { 0, 2, 1, 0, 3, 2 };
            m.bounds = new Bounds(new Vector3(0, 0.5f, 0), new Vector3(2f, 2f, 2f));
            GameObject fg = new GameObject("FlameStrip");
            fg.transform.SetParent(parent, false);
            fg.transform.localPosition = pos;
            fg.AddComponent<MeshFilter>().sharedMesh = m;
            Material mat = new Material(baseMat);
            mat.SetFloat("_Width", w);
            mat.SetFloat("_Height", h);
            mat.SetFloat("_Seed", seed);
            mat.SetFloat("_Intensity", 1f);
            outMats.Add(mat);
            fg.AddComponent<MeshRenderer>().sharedMaterial = mat;
        }

        public static GameObject BuildTent(Material objMat, out Renderer canvasRenderer)
        {
            GameObject root = new GameObject("Tent");
            const float TS = 1.7f, W = 2.3f, L = 2.3f, Hh = 1.55f, E = 0.4f, hw = W * 0.5f + 0.1f;

            // Tent roof & walls (separate renderer so sleep can make tent translucent)
            MeshBuilder canvas = new MeshBuilder();
            Color olive = RM.Hex(0x4c5838), inner = RM.Hex(0xa89a76), beige = RM.Hex(0xb8aa84);
            for (int sg = -1; sg <= 1; sg += 2)
            {
                Vector3 ridgeA = new Vector3(0, Hh, -L * 0.5f - 0.1f), ridgeB = new Vector3(0, Hh, L * 0.5f + 0.1f);
                Vector3 eaveA = new Vector3(sg * hw, E, -L * 0.5f - 0.1f), eaveB = new Vector3(sg * hw, E, L * 0.5f + 0.1f);
                Vector3 botA = new Vector3(sg * W * 0.5f, 0, -L * 0.5f), botB = new Vector3(sg * W * 0.5f, 0, L * 0.5f);
                Vector3 wallTopA = new Vector3(sg * W * 0.5f, E + 0.08f, -L * 0.5f), wallTopB = new Vector3(sg * W * 0.5f, E + 0.08f, L * 0.5f);
                // Roof outer & inner
                if (sg > 0)
                {
                    canvas.AddTriangle(ridgeA, ridgeB, eaveB, olive, olive, olive);
                    canvas.AddTriangle(ridgeA, eaveB, eaveA, olive, olive, olive);
                    canvas.AddTriangle(ridgeA, eaveB, ridgeB, inner, inner, inner);
                    canvas.AddTriangle(ridgeA, eaveA, eaveB, inner, inner, inner);
                    canvas.AddTriangle(wallTopA, wallTopB, botB, olive, olive, olive);
                    canvas.AddTriangle(wallTopA, botB, botA, olive, olive, olive);
                    canvas.AddTriangle(wallTopA, botB, wallTopB, inner, inner, inner);
                    canvas.AddTriangle(wallTopA, botA, botB, inner, inner, inner);
                }
                else
                {
                    canvas.AddTriangle(ridgeA, eaveB, ridgeB, olive, olive, olive);
                    canvas.AddTriangle(ridgeA, eaveA, eaveB, olive, olive, olive);
                    canvas.AddTriangle(ridgeA, ridgeB, eaveB, inner, inner, inner);
                    canvas.AddTriangle(ridgeA, eaveB, eaveA, inner, inner, inner);
                    canvas.AddTriangle(wallTopA, botB, wallTopB, olive, olive, olive);
                    canvas.AddTriangle(wallTopA, botA, botB, olive, olive, olive);
                    canvas.AddTriangle(wallTopA, wallTopB, botB, inner, inner, inner);
                    canvas.AddTriangle(wallTopA, botB, botA, inner, inner, inner);
                }
            }
            // Back gable triangle + rectangle
            Vector3 gBL = new Vector3(-W * 0.5f + 0.02f, 0, -L * 0.5f), gBR = new Vector3(W * 0.5f - 0.02f, 0, -L * 0.5f);
            Vector3 gEL = new Vector3(-W * 0.5f + 0.02f, E, -L * 0.5f), gER = new Vector3(W * 0.5f - 0.02f, E, -L * 0.5f);
            Vector3 gPeak = new Vector3(0, Hh - 0.02f, -L * 0.5f);
            canvas.AddTriangle(gBL, gEL, gER, olive, olive, olive);
            canvas.AddTriangle(gBL, gER, gBR, olive, olive, olive);
            canvas.AddTriangle(gEL, gPeak, gER, olive, olive, olive);
            canvas.AddTriangle(gBL, gER, gEL, inner, inner, inner);
            canvas.AddTriangle(gBL, gBR, gER, inner, inner, inner);
            canvas.AddTriangle(gEL, gER, gPeak, inner, inner, inner);

            // Front rolled doorway flaps
            for (int sg = -1; sg <= 1; sg += 2)
            {
                Vector3 f0 = new Vector3(sg * (W * 0.5f - 0.02f), 0, L * 0.5f + 0.02f);
                Vector3 f1 = new Vector3(sg * 0.42f, 0, L * 0.5f + 0.04f);
                Vector3 f2 = new Vector3(sg * 0.14f, Hh - 0.1f, L * 0.5f + 0.04f);
                Vector3 f3 = new Vector3(sg * (W * 0.5f - 0.02f), E, L * 0.5f + 0.02f);
                if (sg > 0) { canvas.AddTriangle(f0, f2, f1, beige, beige, beige); canvas.AddTriangle(f0, f3, f2, beige, beige, beige); }
                else { canvas.AddTriangle(f0, f1, f2, beige, beige, beige); canvas.AddTriangle(f0, f2, f3, beige, beige, beige); }
            }

            GameObject canvasGo = new GameObject("Canvas");
            canvasGo.transform.SetParent(root.transform, false);
            canvasGo.AddComponent<MeshFilter>().sharedMesh = canvas.Build();
            MeshRenderer cr = canvasGo.AddComponent<MeshRenderer>();
            cr.sharedMaterial = objMat;
            canvasRenderer = cr;

            // Floor, poles, ropes, and bed inside tent
            MeshBuilder mb = new MeshBuilder();
            Color floorC = RM.Hex(0x807456), poleC = RM.Hex(0xa06a35), ropeC = RM.Hex(0xc8b078), metalC = RM.Hex(0x8a8e92);
            Color quiltC = RM.Hex(0x3e6274), pillowC = RM.Hex(0xd6ceb6);
            mb.AddBox(Matrix4x4.TRS(new Vector3(0, 0.02f, 0), Quaternion.identity, new Vector3(W * 0.94f, 0.04f, L * 0.96f)), floorC);
            mb.AddCylinder(new Vector3(0, 0, L * 0.5f + 0.06f), Vector3.up, Hh + 0.06f, 0.02f, 0.02f, 6, poleC);
            mb.AddCylinder(new Vector3(0, Hh - 0.01f, -L * 0.5f - 0.1f), Vector3.forward, L + 0.2f, 0.018f, 0.018f, 6, poleC);
            for (int sg = -1; sg <= 1; sg += 2)
            {
                float[] rzs = { -0.85f, -0.28f, 0.28f, 0.85f };
                foreach (float z in rzs)
                {
                    Vector3 ee = new Vector3(sg * hw, E, z), px = new Vector3(sg * (hw + 0.22f), -0.03f, z), tt = new Vector3(sg * (hw + 0.28f), 0.14f, z);
                    mb.AddCylinder(ee, tt - ee, Vector3.Distance(ee, tt), 0.006f, 0.006f, 4, ropeC);
                    mb.AddCylinder(px, tt - px, Vector3.Distance(px, tt), 0.009f, 0.009f, 4, metalC);
                }
            }
            // Bed
            mb.AddBox(Matrix4x4.TRS(new Vector3(0, 0.055f, -0.4f), Quaternion.identity, new Vector3(0.9f, 0.05f, 1.42f)), poleC);
            mb.AddBlob(new Vector3(0, 0.155f, -0.4f), new Vector3(0.41f, 0.075f, 0.66f), 0.04f, 61, quiltC);
            mb.AddBlob(new Vector3(0, 0.255f, -0.9f), new Vector3(0.17f, 0.04f, 0.11f), 0.04f, 62, pillowC);

            GameObject baseGo = new GameObject("FrameAndBed");
            baseGo.transform.SetParent(root.transform, false);
            baseGo.AddComponent<MeshFilter>().sharedMesh = mb.Build();
            baseGo.AddComponent<MeshRenderer>().sharedMaterial = objMat;

            root.transform.localScale = Vector3.one * TS;
            return root;
        }
    }
}
