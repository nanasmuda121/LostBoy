using System.Collections.Generic;
using UnityEngine;

namespace RimbaSunyi
{
    public sealed class Fishing
    {
        public enum State { Idle, Cast, Wait, Bite, Fight, Leap, Show }
        public State state = State.Idle;
        public bool fightActive, grillActive;
        public string infoText = "", fishName = "", directionText = "";
        public float tension, fishStamina, distance;
        public float grillA, grillB, grillRate, grillFlip;
        public string grillName = "";
        public bool grillFlipHint, grillLiftHint;
        public float timeScale = 1f;

        private readonly RimbaGame g;
        private GameObject rodGo, fishGo, bobGo, shadeGo, grillRig;
        private Transform[] rodJoints;
        private Transform rodTip, rodCrank, rodSpool;
        private Transform fishTail;
        private LineRenderer fishLine;
        private readonly Vector3[] linePts = new Vector3[26];
        private Material shadeMat;

        private FishSpecies sp;
        private RodDef rd;
        private string rid;
        private float t, biteT, rodKick, splTimer, reelSoundT;
        private Vector2 bx;
        private float camBlend, shake;

        private sealed class Fight
        {
            public FishSpecies s;
            public float w, F, S, S0, d, a0, a, fd, tn, modeT, bt, lt, jt;
            public float px, pz, pa, pd, vx, vy, vz, vr;
            public string mode;
            public bool big;
        }
        private Fight f;
        private float leapDist, fishScale;
        private Vector3 leapStartPos;
        private float leapStartRy;

        // Cached bone overlay applied in LateUpdate after Quaternius AnimationClip evaluates
        private bool overlayActive, overlayBothHands, overlayLegs;
        private Quaternion olArmR, olForeR, olArmL, olForeL;
        private float olKneeDeg, olE, olYo;
        private bool olLineActive;
        private Vector3 olLineTarget;
        private float olLineSag;

        // Grilling
        private Placed grillFire;
        private GameObject grillSpit;
        private float grillRot, grillRotTarget;
        private readonly List<Renderer> grillRenderers = new List<Renderer>();
        private readonly List<Color> grillBaseCols = new List<Color>();

        public bool Busy() { return state == State.Fight || state == State.Show || state == State.Leap || grillActive; }

        public Fishing(RimbaGame game) { g = game; }

        public void Init()
        {
            // Red/white bobber
            bobGo = new GameObject("Bobber");
            bobGo.transform.SetParent(g.transform, false);
            MeshBuilder bb = new MeshBuilder();
            bb.AddBlob(new Vector3(0, 0.015f, 0), new Vector3(0.06f, 0.06f, 0.06f), 0f, 1, RM.Hex(0xe8302a));
            bb.AddBlob(new Vector3(0, -0.02f, 0), new Vector3(0.058f, 0.05f, 0.058f), 0f, 2, RM.Hex(0xf4f4f4));
            bb.AddCylinder(new Vector3(0, 0.02f, 0), Vector3.up, 0.12f, 0.006f, 0.006f, 6, RM.Hex(0xe8302a));
            bobGo.AddComponent<MeshFilter>().sharedMesh = bb.Build();
            bobGo.AddComponent<MeshRenderer>().sharedMaterial = g.World.objectMat;
            bobGo.SetActive(false);

            // Fish shadow circle on riverbed
            shadeGo = GameObject.CreatePrimitive(PrimitiveType.Cylinder);
            shadeGo.name = "FishShadow";
            Object.Destroy(shadeGo.GetComponent<Collider>());
            shadeGo.transform.SetParent(g.transform, false);
            shadeGo.transform.localScale = new Vector3(0.6f, 0.01f, 1.2f);
            shadeMat = RimbaMaterials.Load("RimbaGhost", "Rimba/Ghost");
            shadeMat.color = new Color(0.02f, 0.06f, 0.10f, 0.35f);
            MeshRenderer smr = shadeGo.GetComponent<MeshRenderer>();
            smr.sharedMaterial = shadeMat;
            smr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            shadeGo.SetActive(false);

            // Fishing line
            GameObject lnGo = new GameObject("FishingLine");
            lnGo.transform.SetParent(g.transform, false);
            fishLine = lnGo.AddComponent<LineRenderer>();
            fishLine.positionCount = linePts.Length;
            fishLine.startWidth = 0.012f;
            fishLine.endWidth = 0.01f;
            Material lnMat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            lnMat.color = new Color(0.96f, 0.96f, 0.96f, 0.8f);
            fishLine.sharedMaterial = lnMat;
            fishLine.enabled = false;
        }

        private GameObject MakeRod(RodDef r)
        {
            GameObject root = new GameObject("Rod_" + r.id);
            Material mat = g.World.objectMat;
            Color blank = RM.Hex(r.color), cork = RM.Hex(0xb07a3a), blk = RM.Hex(0x161616), met = RM.Hex(0x9a9aa8);
            Color accent = r.tier == 3 ? RM.Hex(0xd4a017) : RM.Hex(0x1f8a3a);

            MeshBuilder hb = new MeshBuilder();
            hb.AddCylinder(new Vector3(0, -0.42f, 0), Vector3.up, 0.06f, 0.024f, 0.024f, 8, blk);
            hb.AddCylinder(new Vector3(0, -0.36f, 0), Vector3.up, 0.30f, 0.021f, 0.021f, 8, cork);
            hb.AddCylinder(new Vector3(0, -0.06f, 0), Vector3.up, 0.06f, 0.019f, 0.017f, 8, blk);
            hb.AddCylinder(new Vector3(0, 0f, 0), Vector3.up, 0.16f, 0.019f, 0.019f, 8, cork);
            root.AddComponent<MeshFilter>().sharedMesh = hb.Build();
            root.AddComponent<MeshRenderer>().sharedMaterial = mat;

            // Reel
            GameObject reel = new GameObject("Reel");
            reel.transform.SetParent(root.transform, false);
            reel.transform.localPosition = new Vector3(0f, -0.02f, 0.085f);
            reel.transform.localRotation = Quaternion.Euler(0f, 0f, 90f);
            GameObject spool = new GameObject("Spool");
            spool.transform.SetParent(reel.transform, false);
            MeshBuilder sb = new MeshBuilder();
            sb.AddCylinder(new Vector3(0, -0.025f, 0), Vector3.up, 0.05f, 0.045f, 0.045f, 10, accent);
            sb.AddCylinder(new Vector3(0, 0.024f, 0), Vector3.up, 0.012f, 0.05f, 0.05f, 10, met);
            spool.AddComponent<MeshFilter>().sharedMesh = sb.Build();
            spool.AddComponent<MeshRenderer>().sharedMaterial = mat;
            rodSpool = spool.transform;

            GameObject crank = new GameObject("Crank");
            crank.transform.SetParent(reel.transform, false);
            crank.transform.localPosition = new Vector3(0.04f, 0f, 0f);
            MeshBuilder cb = new MeshBuilder();
            cb.AddBox(Matrix4x4.TRS(new Vector3(0, 0.035f, 0), Quaternion.identity, new Vector3(0.008f, 0.07f, 0.008f)), met);
            cb.AddCylinder(new Vector3(0, 0.07f, 0), Vector3.right, 0.03f, 0.01f, 0.01f, 6, blk);
            crank.AddComponent<MeshFilter>().sharedMesh = cb.Build();
            crank.AddComponent<MeshRenderer>().sharedMaterial = mat;
            rodCrank = crank.transform;

            const int N = 10;
            float sl = r.length / N;
            rodJoints = new Transform[N];
            Transform par = root.transform;
            for (int i = 0; i < N; i++)
            {
                GameObject j = new GameObject("Seg" + i);
                j.transform.SetParent(par, false);
                j.transform.localPosition = new Vector3(0f, i == 0 ? 0.16f : sl, 0f);
                float rad = 0.014f * (1f - i / (float)N) + 0.0025f;
                MeshBuilder jb = new MeshBuilder();
                jb.AddCylinder(Vector3.zero, Vector3.up, sl, rad + 0.0015f, rad, 6, blank);
                if (i % 2 == 1)
                    jb.AddBox(Matrix4x4.TRS(new Vector3(0, sl * 0.5f, rad + 0.014f), Quaternion.identity, new Vector3(0.014f, 0.006f, 0.018f)), met);
                j.AddComponent<MeshFilter>().sharedMesh = jb.Build();
                j.AddComponent<MeshRenderer>().sharedMaterial = mat;
                rodJoints[i] = j.transform;
                par = j.transform;
            }
            GameObject tipObj = new GameObject("Tip");
            tipObj.transform.SetParent(par, false);
            tipObj.transform.localPosition = new Vector3(0f, sl, 0f);
            rodTip = tipObj.transform;
            return root;
        }

        private GameObject MakeFish(FishSpecies s, float scale, out Transform tailT)
        {
            GameObject go = new GameObject("Fish_" + s.name);
            bool shark = s.pattern == "shark";
            float hg = s.height, wf = shark ? 0.78f : 0.46f;
            Color cT = RM.Hex(s.colorA), cM = RM.Hex(s.colorB), cB = RM.Hex(s.colorC);

            // Sculpted body mesh (lathe rings along Z from -0.5 to +0.5)
            const int N = 18, seg = 14;
            List<Vector3> ps = new List<Vector3>();
            List<Color> cs = new List<Color>();
            List<Vector2> uv = new List<Vector2>();
            List<int> tris = new List<int>();
            for (int i = 0; i <= N; i++)
            {
                float u = i / (float)N;
                float r = hg * 0.5f * (0.1f + 0.9f * Mathf.Pow(Mathf.Sin(RM.PI * Mathf.Pow(u, shark ? 0.6f : 0.72f)), 0.9f));
                if (shark && u > 0.85f) r *= 1f - (u - 0.85f) * 2.5f;
                r = Mathf.Max(r, 0.004f);
                float z = u - 0.5f;
                for (int j = 0; j <= seg; j++)
                {
                    float a = j / (float)seg * RM.TAU;
                    float x = Mathf.Cos(a) * r * wf;
                    float y = Mathf.Sin(a) * r;
                    float yn = y / (hg * 0.5f + 1e-4f);
                    Color col = shark
                        ? Color.Lerp(Color.Lerp(cB, cM, RM.SmoothRange(-0.25f, -0.05f, yn)), cT, RM.SmoothRange(0.1f, 0.6f, yn))
                        : Color.Lerp(Color.Lerp(cB, cM, RM.SmoothRange(-0.35f, 0.1f, yn)), cT, RM.SmoothRange(0.25f, 0.75f, yn));
                    float k = 1f;
                    if (s.pattern == "spot" && Mathf.Abs(yn - 0.05f) < 0.09f && (((z * 13f + 20f) % 1f) < 0.4f) && z < 0.25f) k = 0.35f;
                    if (s.pattern == "stripe" && yn > -0.35f && yn < 0.8f && (((yn * 5.5f + 10f) % 1f) < 0.28f)) k = 0.45f;
                    if (s.pattern == "dot" && yn > -0.1f && RM.Hs(Mathf.RoundToInt(z * 60f), Mathf.RoundToInt(y * 60f), 91) > 0.86f) k = 0.3f;
                    ps.Add(new Vector3(x, y, z));
                    cs.Add(col * k);
                    uv.Add(new Vector2(j / (float)seg, u));
                }
            }
            for (int i = 0; i < N; i++)
                for (int j = 0; j < seg; j++)
                {
                    int a = i * (seg + 1) + j, b = a + 1, c = a + seg + 1, d = c + 1;
                    tris.Add(a); tris.Add(b); tris.Add(c);
                    tris.Add(b); tris.Add(d); tris.Add(c);
                }

            Mesh bodyMesh = new Mesh();
            bodyMesh.SetVertices(ps); bodyMesh.SetColors(cs); bodyMesh.SetUVs(0, uv); bodyMesh.SetTriangles(tris, 0);
            bodyMesh.RecalculateNormals(); bodyMesh.RecalculateBounds();
            go.AddComponent<MeshFilter>().sharedMesh = bodyMesh;
            go.AddComponent<MeshRenderer>().sharedMaterial = g.World.objectMat;

            // Fins + Eyes
            MeshBuilder fb = new MeshBuilder();
            Color finCol = shark ? cT : cM;
            fb.AddTriangle(new Vector3(0, hg * 0.42f, shark ? 0.05f : 0.08f), new Vector3(0, hg * 0.42f + (shark ? 0.24f : 0.12f), -0.04f), new Vector3(0, hg * 0.42f, -0.12f), finCol, finCol, finCol);
            fb.AddTriangle(new Vector3(0, hg * 0.42f, shark ? 0.05f : 0.08f), new Vector3(0, hg * 0.42f, -0.12f), new Vector3(0, hg * 0.42f + (shark ? 0.24f : 0.12f), -0.04f), finCol, finCol, finCol);
            for (int sx = -1; sx <= 1; sx += 2)
            {
                Vector3 p0 = new Vector3(sx * hg * 0.5f * wf * 0.8f, -hg * 0.2f, 0.22f);
                Vector3 p1 = p0 + new Vector3(sx * (shark ? 0.16f : 0.09f), -0.08f, -0.12f);
                Vector3 p2 = p0 + new Vector3(sx * 0.02f, -0.02f, -0.1f);
                fb.AddTriangle(p0, p1, p2, finCol, finCol, finCol);
                fb.AddTriangle(p0, p2, p1, finCol, finCol, finCol);
                fb.AddBlob(new Vector3(sx * hg * 0.5f * wf * (shark ? 0.62f : 0.68f), hg * (shark ? 0.06f : 0.1f), shark ? 0.38f : 0.39f),
                    Vector3.one * (shark ? 0.015f : 0.028f), 0f, 1, shark ? RM.Hex(0x111111) : RM.Hex(0xf2f0e8));
                if (!shark)
                    fb.AddBlob(new Vector3(sx * hg * 0.5f * wf * 0.72f, hg * 0.1f, 0.396f), Vector3.one * 0.015f, 0f, 2, RM.Hex(0x111111));
            }
            GameObject detail = new GameObject("FinsEyes");
            detail.transform.SetParent(go.transform, false);
            detail.AddComponent<MeshFilter>().sharedMesh = fb.Build();
            detail.AddComponent<MeshRenderer>().sharedMaterial = g.World.objectMat;

            // Tail fin
            GameObject tail = new GameObject("Tail");
            tail.transform.SetParent(go.transform, false);
            tail.transform.localPosition = new Vector3(0f, 0f, -0.49f);
            MeshBuilder tb = new MeshBuilder();
            float th = shark ? 0.34f : 0.20f, tl = shark ? 0.24f : 0.22f;
            tb.AddTriangle(new Vector3(0, 0.02f, 0), new Vector3(0, th, -tl), new Vector3(0, 0, -tl * 0.6f), finCol, finCol, finCol);
            tb.AddTriangle(new Vector3(0, 0.02f, 0), new Vector3(0, 0, -tl * 0.6f), new Vector3(0, th, -tl), finCol, finCol, finCol);
            tb.AddTriangle(new Vector3(0, -0.02f, 0), new Vector3(0, 0, -tl * 0.6f), new Vector3(0, -th * (shark ? 0.65f : 1f), -tl), finCol, finCol, finCol);
            tb.AddTriangle(new Vector3(0, -0.02f, 0), new Vector3(0, -th * (shark ? 0.65f : 1f), -tl), new Vector3(0, 0, -tl * 0.6f), finCol, finCol, finCol);
            tail.AddComponent<MeshFilter>().sharedMesh = tb.Build();
            tail.AddComponent<MeshRenderer>().sharedMaterial = g.World.objectMat;
            tailT = tail.transform;

            go.transform.localScale = Vector3.one * scale;
            return go;
        }

        public void Press(string id)
        {
            RodDef r;
            if (!GameData.Rods.TryGetValue(id, out r)) return;
            rd = r; rid = id;
            if (state == State.Idle)
            {
                Vector2 fw = g.Forward;
                float d = r.cast * (0.75f + Random.value * 0.25f);
                bx = g.Player.s.xz + fw * d;
                bool ok = g.World.H(bx.x, bx.y) <= -0.95f;
                if (!ok)
                {
                    for (int k = 1; k <= 10; k++)
                    {
                        float dd = d + (r.cast - d) * k / 10f;
                        Vector2 p = g.Player.s.xz + fw * dd;
                        if (g.World.H(p.x, p.y) <= -0.95f) { bx = p; ok = true; break; }
                    }
                }
                if (!ok) { g.Feed("Hadap ke air yang lebih dalam untuk melempar"); return; }
                state = State.Cast; t = 0f; g.Sfx("cast"); Info("");
                return;
            }
            if (state == State.Wait) { Reset("Pancing ditarik"); return; }
            if (state == State.Bite)
            {
                float dep = -0.35f - g.World.H(bx.x, bx.y);
                FishSpecies s = PickFish(dep);
                if (s == null) { Reset("Ikan kabur"); return; }
                sp = s;
                float w = s.wMin + (s.wMax - s.wMin) * Mathf.Pow(Random.value, 2.4f - r.tier * 0.4f);
                w = Mathf.Round(w * 100f) / 100f;
                float Fp = 3f + Mathf.Pow(w, 0.75f) * 1.2f, S0 = 4f + Mathf.Pow(w, 0.6f) * 3f;
                float d0 = Vector2.Distance(bx, g.Player.s.xz);
                f = new Fight
                {
                    s = s, w = w, F = Fp, S = S0, S0 = S0, d = d0, pd = d0,
                    a0 = Mathf.Atan2(bx.x - g.Player.s.x, bx.y - g.Player.s.z), a = 0f, pa = 0f,
                    fd = 1f, tn = 0.3f, mode = "run", modeT = 1.2f,
                    px = g.Player.s.x, pz = g.Player.s.z,
                    vx = bx.x, vy = g.Water.SurfaceY(bx.x, bx.y) - 0.1f, vz = bx.y, big = w > 15f
                };
                fishGo = MakeFish(s, s.length * Mathf.Pow(w, 1f / 3f), out fishTail);
                state = State.Fight; fightActive = true; bobGo.SetActive(false);
                g.Water?.Splash(bx.x, bx.y, 0.6f + Mathf.Min(1.5f, w / 30f));
                g.Sfx("splash");
                Info(w > 60f ? "IKAN RAKSASA! Tahan!" : "Ikan nyangkut! Gulung!");
                fishName = "???";
            }
        }

        private FishSpecies PickFish(float depth)
        {
            float total = 0f;
            for (int i = 0; i < GameData.Fish.Count; i++) if (depth >= GameData.Fish[i].minDepth) total += GameData.Fish[i].weight;
            if (total <= 0f) return null;
            float r = Random.value * total;
            for (int i = 0; i < GameData.Fish.Count; i++)
                if (depth >= GameData.Fish[i].minDepth && (r -= GameData.Fish[i].weight) < 0f) return GameData.Fish[i];
            return GameData.Fish[0];
        }

        private void DrawLine(Vector3 a, Vector3 b, float sag)
        {
            fishLine.enabled = true;
            for (int i = 0; i < linePts.Length; i++)
            {
                float u = i / (float)(linePts.Length - 1);
                linePts[i] = new Vector3(
                    RM.Lerp(a.x, b.x, u),
                    RM.Lerp(a.y, b.y, u) - sag * 4f * u * (1f - u),
                    RM.Lerp(a.z, b.z, u));
            }
            fishLine.SetPositions(linePts);
        }

        private void UpdateShade(float x, float z, float y, float L, float wy, float rotRad)
        {
            float gh = g.World.H(x, z);
            float hh = Mathf.Max(0f, y - gh);
            float dy = g.SunLight != null ? -g.SunLight.transform.forward.y : 0.7f;
            if (dy < 0.05f) { shadeGo.SetActive(false); return; }
            float dp = wy - gh;
            float clr = RM.Clamp01(1f - (dp - 0.5f) / 5.5f);
            float op = 0.4f * g.Weather.LightLevel * clr * (1f - 0.5f * RM.Clamp01(g.Weather.K)) * (1f - RM.Clamp(hh / 4f, 0f, 0.6f));
            shadeGo.SetActive(op > 0.015f);
            if (!shadeGo.activeSelf) return;
            shadeMat.color = new Color(0.02f, 0.06f, 0.1f, op);
            float sc = 1f + hh * 0.12f;
            shadeGo.transform.position = new Vector3(x, gh + 0.05f, z);
            shadeGo.transform.localScale = new Vector3(L * 0.32f * sc, 0.01f, L * 0.9f * sc);
            shadeGo.transform.rotation = Quaternion.Euler(0f, rotRad * Mathf.Rad2Deg, 0f);
        }

        public void Step(float dt)
        {
            if (grillActive) { GrillStep(dt); return; }

            string held = g.Inv.HeldId();
            RodDef activeRod;
            if (held == null || !GameData.Rods.TryGetValue(held, out activeRod) || g.Player.s.sl > 0f || g.Player.s.hp <= 0f || g.Player.s.sw)
            {
                if (rodGo != null) rodGo.SetActive(false);
                overlayActive = false; olLineActive = false;
                if (state != State.Idle) Reset("");
                return;
            }
            if (rid != held || rodGo == null)
            {
                if (rodGo != null) Object.Destroy(rodGo);
                rodGo = MakeRod(activeRod);
                rid = held;
                rd = activeRod;
            }
            rodGo.SetActive(true);

            t += dt;
            float now = Time.time;
            float e = 0.85f, bend = 0.06f, side = 0f, yo = 0f;

            if (g.Busy && state == State.Idle) { Info(""); }
            if (state == State.Cast)
            {
                float k = t / 0.9f;
                e = k < 0.35f ? RM.Lerp(0.85f, 1.45f, RM.Smooth(k / 0.35f)) : RM.Lerp(1.45f, 0.5f, RM.Smooth(RM.Clamp01((k - 0.35f) / 0.3f)));
                bend = k < 0.4f ? -0.25f : 0.35f * (1f - k);
            }
            else if (state == State.Wait || state == State.Bite) e = 0.55f;
            else if (state == State.Fight)
            {
                FightStep(dt, now, ref e, ref bend, ref side, ref yo);
            }
            else if (state == State.Leap)
            {
                StepLeap(dt, now, ref e, ref bend);
            }
            else if (state == State.Show)
            {
                StepShow(dt, ref e, ref bend);
            }

            overlayActive = true;
            overlayBothHands = (state == State.Fight);
            overlayLegs = false;
            olE = e; olYo = yo;
            if (state != State.Leap && state != State.Show)
            {
                float sw = state == State.Idle ? Mathf.Sin(now * 1.7f) * 0.05f + Mathf.Sin(g.Player.s.wk * 0.5f) * 0.14f * Mathf.Min(1f, g.Player.s.mv) : 0f;
                olArmR = Quaternion.Euler((-0.75f - Mathf.Max(0f, e - 0.85f) * 0.6f + sw) * Mathf.Rad2Deg, 0f, -3f);
                olForeR = Quaternion.Euler((-0.85f + sw * 0.6f) * Mathf.Rad2Deg, 0f, 0f);
                g.Player.armR.localRotation = Quaternion.Slerp(g.Player.armR.localRotation, olArmR, Mathf.Min(1f, dt * 10f));
                g.Player.foreR.localRotation = Quaternion.Slerp(g.Player.foreR.localRotation, olForeR, Mathf.Min(1f, dt * 10f));
                if (state == State.Fight)
                {
                    olArmL = Quaternion.Euler(-40f, 0f, 14f);
                    olForeL = Quaternion.Euler(-63f, 0f, 0f);
                    g.Player.armL.localRotation = Quaternion.Slerp(g.Player.armL.localRotation, olArmL, Mathf.Min(1f, dt * 10f));
                    g.Player.foreL.localRotation = Quaternion.Slerp(g.Player.foreL.localRotation, olForeL, Mathf.Min(1f, dt * 10f));
                }
            }

            // Position & bend rod
            rodGo.transform.position = g.Player.handR.position;
            rodGo.transform.rotation = Quaternion.Euler((RM.PI * 0.5f - e) * Mathf.Rad2Deg, (g.Player.s.ry + yo) * Mathf.Rad2Deg, 0f);
            rodKick = Mathf.Max(0f, rodKick - dt * 2.5f);
            float bk = bend - rodKick * Mathf.Sin(now * 40f) * 0.3f;
            int nJ = rodJoints.Length;
            float ws = nJ * (nJ + 1) * 0.5f;
            for (int i = 0; i < nJ; i++)
            {
                float w = (i + 1) / ws * 1.6f * Mathf.Rad2Deg;
                rodJoints[i].localRotation = Quaternion.Euler(bk * w, 0f, side * w);
            }

            Vector3 tip = rodTip.position;
            olLineActive = false;
            if (state == State.Cast)
            {
                float k = Mathf.Min(1f, t / 0.9f), u = RM.Clamp01((k - 0.4f) / 0.6f);
                bool showBob = k > 0.35f;
                bobGo.SetActive(showBob);
                float wy = g.Water.SurfaceY(bx.x, bx.y);
                bobGo.transform.position = new Vector3(RM.Lerp(tip.x, bx.x, u), RM.Lerp(tip.y, wy, u) + Mathf.Sin(u * RM.PI) * 2.2f, RM.Lerp(tip.z, bx.y, u));
                if (showBob) { DrawLine(tip, bobGo.transform.position, 0.05f); olLineActive = true; olLineTarget = bobGo.transform.position; olLineSag = 0.05f; }
                else fishLine.enabled = false;
                if (k >= 1f)
                {
                    state = State.Wait; t = 0f; biteT = 3f + Random.value * 9f;
                    g.Water?.Splash(bx.x, bx.y, 0.2f);
                    Info("Tunggu umpan dimakan...");
                }
            }
            else if (state == State.Wait || state == State.Bite)
            {
                float wy = g.Water.SurfaceY(bx.x, bx.y);
                float dy = Mathf.Sin(now * 2.2f) * 0.02f;
                if (state == State.Wait)
                {
                    if (t > biteT - 1.5f && Mathf.Sin(t * 9f) > 0.85f) dy -= 0.05f;
                    if (t > biteT)
                    {
                        state = State.Bite; t = 0f; g.Sfx("bite");
                        g.Water?.Splash(bx.x, bx.y, 0.3f);
                        Info("SAMBAR! Tekan Aksi!");
                    }
                }
                else
                {
                    dy -= 0.18f;
                    if (t > 1.2f) { Reset("Ikan kabur, umpan dimakan"); return; }
                }
                bobGo.SetActive(true);
                bobGo.transform.position = new Vector3(bx.x, wy + dy, bx.y);
                float sag = state == State.Bite ? 0.05f : 0.35f;
                DrawLine(tip, bobGo.transform.position, sag);
                olLineActive = true; olLineTarget = bobGo.transform.position; olLineSag = sag;
            }
            else if (state == State.Fight && fishGo != null)
            {
                Vector3 hookPos = fishGo.transform.position + fishGo.transform.forward * (fishScale * 0.45f);
                float sag = Mathf.Max(0f, 0.6f - f.tn) * 0.8f;
                DrawLine(tip, hookPos, sag);
                olLineActive = true; olLineTarget = hookPos; olLineSag = sag;
            }
            else if (state == State.Leap && fishGo != null)
            {
                DrawLine(tip, fishGo.transform.position, 0.02f);
                olLineActive = true; olLineTarget = fishGo.transform.position; olLineSag = 0.02f;
            }
            else
            {
                fishLine.enabled = false;
                bobGo.SetActive(false);
            }
        }

        private void FightStep(float dt, float now, ref float e, ref float bend, ref float side, ref float yo)
        {
            if (f == null || fishGo == null) return;
            bool run = f.mode == "run";
            f.modeT -= dt;
            if (f.modeT <= 0f)
            {
                if (run) { f.mode = "rest"; f.modeT = 0.7f + Random.value * 1.6f; }
                else
                {
                    f.mode = "run"; f.modeT = 1f + Random.value * 2.2f * (f.big ? 1.4f : 1f);
                    f.fd = Random.value < 0.5f ? -1f : 1f;
                    if (f.s.id != "hiu" && f.d > 4f && Random.value < 0.45f) f.jt = 0.9f;
                }
            }
            float sr = f.S / f.S0;
            float pull = f.F * (run ? 1f : 0.32f) * (0.3f + 0.7f * sr);
            bool reel = g.InputReel || g.InputActionHeld;
            float sd = g.InputRight - g.InputLeft;
            bool ctr = sd != 0f && Mathf.Approximately(sd, -f.fd);
            bool wr = sd != 0f && !ctr;
            float gg = pull * (reel ? 1.3f : 0.5f) * (ctr ? 0.6f : wr ? 1.35f : 1f) / rd.capacity;
            if (rd.tier == 3) gg = Mathf.Min(gg, 0.92f);
            f.tn += (gg - f.tn) * Mathf.Min(1f, dt * (gg > f.tn ? 4f : 2.5f));
            float esc = pull / (pull + rd.capacity * 0.5f) * 3.2f * (run ? 1f : 0.25f);
            f.d += (esc - (reel ? rd.reelSpeed * (1.1f - Mathf.Min(f.tn, 1f) * 0.6f) : 0f)) * dt;
            f.d = Mathf.Max(f.d, 0f);
            f.S = Mathf.Max(0f, f.S - dt * (reel ? 1f : 0.35f) * (ctr ? 1.7f : 1f) * (0.4f + Mathf.Min(f.tn, 1f)) * (rd.tier == 3 ? 1.4f : 1f));
            f.a = RM.Clamp(f.a + f.fd * dt * (run ? 0.3f : 0.07f) * (ctr ? 0.3f : 1f), -1.1f, 1.1f);
            tension = f.tn; fishStamina = sr; distance = f.d;

            if (reel)
            {
                reelSoundT -= dt;
                if (reelSoundT <= 0f) { g.Sfx("reel"); reelSoundT = 0.09f; }
                if (rodCrank != null) rodCrank.Rotate(0f, dt * 1000f, 0f);
                if (rodSpool != null) rodSpool.Rotate(0f, dt * 1000f, 0f);
            }

            if (f.tn > 1f)
            {
                f.bt += dt;
                if (f.bt > 0.7f)
                {
                    rodKick = 1f;
                    Lose(f.s.id == "hiu" && rd.tier < 3 ? "Tali putus! Hiu butuh pancing tingkat 3" : "Tali putus!", true);
                    return;
                }
            }
            else f.bt = Mathf.Max(0f, f.bt - dt);

            if (f.tn < 0.07f)
            {
                f.lt += dt;
                if (f.lt > 2.6f) { Lose("Ikan lepas dari kail...", false); return; }
            }
            else f.lt = 0f;

            if (f.d > rd.cast + 18f) { rodKick = 1f; Lose("Tali habis, putus!", true); return; }

            if (g.Boat == null) { g.Player.s.x = f.px; g.Player.s.z = f.pz; }
            float ang = f.a0 + f.a;
            float fx = g.Player.s.x + Mathf.Sin(ang) * f.d, fz = g.Player.s.z + Mathf.Cos(ang) * f.d;
            fishScale = fishGo.transform.localScale.x;
            float th = (f.s.height * 0.5f + 0.03f) * fishScale;
            float md = th * 1.7f + 0.14f;
            const float w0 = -0.35f;

            if (w0 - g.World.H(fx, fz) < md)
            {
                bool deep = false;
                float dd = Mathf.Sqrt((fx - g.Player.s.x) * (fx - g.Player.s.x) + (fz - g.Player.s.z) * (fz - g.Player.s.z));
                int steps = Mathf.Max(2, Mathf.CeilToInt(dd / 0.5f));
                for (int i = 1; i < steps; i++)
                {
                    float u = i / (float)steps;
                    if (w0 - g.World.H(RM.Lerp(g.Player.s.x, fx, u), RM.Lerp(g.Player.s.z, fz, u)) >= md) { deep = true; break; }
                }
                if (!deep)
                {
                    fishGo.transform.position = new Vector3(f.vx, f.vy, f.vz);
                    fishGo.transform.rotation = Quaternion.Euler(0f, f.vr * Mathf.Rad2Deg, 0f);
                    Land();
                    return;
                }
                f.a = f.pa; f.d = f.pd; f.fd = -f.fd;
                ang = f.a0 + f.a;
                fx = g.Player.s.x + Mathf.Sin(ang) * f.d; fz = g.Player.s.z + Mathf.Cos(ang) * f.d;
            }
            f.pa = f.a; f.pd = f.d;

            g.Player.s.ry += RM.WrapAngle(ang - g.Player.s.ry) * Mathf.Min(1f, dt * 5f);
            float wy = g.Water.SurfaceY(fx, fz);
            bool sf = f.d < 6f || (run && f.s.id == "hiu");
            float y = wy - (sf ? 0.03f + fishScale * 0.04f : 0.12f + fishScale * 0.07f);
            y = Mathf.Max(y, g.World.H(fx, fz) + th * 0.95f);
            if (sf && run && Random.value < dt * 4f) g.Water?.Splash(fx, fz, 0.3f + fishScale * 0.25f);
            UpdateShade(fx, fz, y, fishScale, wy, run ? ang + f.fd * 0.7f : ang + RM.PI);

            if (f.jt > 0f)
            {
                f.jt -= dt;
                float q = 1f - f.jt / 0.9f;
                y = wy + Mathf.Sin(q * RM.PI) * (0.6f + fishScale * 0.8f);
                if (Mathf.Abs(q - 0.05f) < dt || Mathf.Abs(q - 0.95f) < dt * 1.2f) g.Water?.Splash(fx, fz, 0.7f);
            }
            splTimer -= dt;
            if (splTimer <= 0f && run && f.d < 12f)
            {
                g.Water?.Ring(fx, fz, 0.3f, 1.6f + fishScale, 1f, 0.4f);
                splTimer = 0.35f;
                if (Random.value < 0.25f) g.Water?.Splash(fx, fz, 0.25f + fishScale * 0.2f);
            }

            float hd = run ? ang + f.fd * 0.7f : ang + RM.PI;
            fishGo.transform.position = new Vector3(fx, y, fz);
            fishGo.transform.rotation = Quaternion.Euler((f.jt > 0f ? -0.6f * Mathf.Cos((1f - f.jt / 0.9f) * RM.PI) : 0f) * Mathf.Rad2Deg,
                hd * Mathf.Rad2Deg, (f.jt > 0f ? 0.4f : Mathf.Sin(now * 3f) * 0.1f) * Mathf.Rad2Deg);
            if (fishTail != null) fishTail.localRotation = Quaternion.Euler(0f, Mathf.Sin(now * (run ? 18f : 8f)) * (run ? 32f : 18f), 0f);

            f.vx = fx; f.vy = Mathf.Min(y, wy - 0.05f); f.vz = fz; f.vr = hd;
            bend = 0.1f + Mathf.Min(f.tn, 1.15f) * 1.5f * (rd.tier == 1 ? 1.15f : rd.tier == 2 ? 1f : 0.8f);
            side = f.fd * (run ? 0.18f : 0.05f);
            e = 0.95f + Mathf.Min(f.tn, 1f) * 0.25f;
            yo = -f.fd * 0.12f * (run ? 1f : 0f);

            directionText = run ? (f.fd < 0f ? "Ikan lari ke KIRI, tahan ▶" : "Ikan lari ke KANAN, tahan ◀") : "Ikan lelah, GULUNG!";
            if (f.d < 5f) fishName = f.s.name + " ~" + f.w + " kg";
            if (f.d < 1.6f) Land();
        }

        private void StepLeap(float dt, float now, ref float e, ref float bend)
        {
            if (f == null || fishGo == null) { Reset(""); return; }
            float D = 0.7f + Mathf.Min(0.5f, Mathf.Max(0f, leapDist - 2.5f) * 0.07f);
            float k = Mathf.Min(1f, t / D), a = RM.Smooth(RM.Clamp01(k / 0.25f)), b = RM.Smooth(RM.Clamp01((k - 0.62f) / 0.38f)), ey = RM.Smooth(k);
            bool big = f.w > 60f, mid = f.w > 12f;
            timeScale = k < 0.14f ? 0.65f : k < 0.8f ? 0.24f : 0.6f;
            e = RM.Lerp(0.95f, 1.55f, a) * (1f - b) + 0.45f * b;
            bend = 1.1f * (1f - b) + 0.15f;

            Vector3 c0 = g.Player.root.transform.TransformPoint(big ? new Vector3(0.2f, 0f, 1.9f) : new Vector3(0f, mid ? 0.82f : 1.05f, mid ? 0.5f : 0.42f));
            if (big) c0.y = Mathf.Max(g.World.Ground(c0.x, c0.z, c0.y), -0.35f) + 0.18f * fishScale;
            float hgt = big ? 1.3f : 2.3f;
            fishGo.transform.position = new Vector3(RM.Lerp(leapStartPos.x, c0.x, ey), RM.Lerp(leapStartPos.y, c0.y, k) + 4f * hgt * k * (1f - k), RM.Lerp(leapStartPos.z, c0.z, ey));
            fishGo.transform.rotation = Quaternion.Euler(RM.Lerp(-1.15f, 0.55f, k) * (1f - b) * Mathf.Rad2Deg,
                RM.Lerp(leapStartRy, g.Player.s.ry + RM.PI * 0.5f, RM.Smooth(RM.Clamp01((k - 0.5f) / 0.5f))) * Mathf.Rad2Deg,
                Mathf.Sin(k * RM.PI * 1.5f) * 1.1f * (1f - b) * Mathf.Rad2Deg);
            if (fishTail != null) fishTail.localRotation = Quaternion.Euler(0f, Mathf.Sin(now * 38f) * (0.9f - 0.4f * b) * Mathf.Rad2Deg, 0f);

            if (g.Cam != null)
            {
                g.Cam.fieldOfView = RM.Lerp(65f, 52f, Mathf.Sin(Mathf.Min(1f, k * 1.8f) * RM.PI * 0.5f) * (1f - b));
            }
            float kn = 0.28f * a * (1f - b) + 0.6f * b;
            PoseArms(RM.Lerp(RM.Lerp(-46f, -123f, a), -72f, b), RM.Lerp(-20f, -40f, b), RM.Lerp(RM.Lerp(-34f, -112f, a), -72f, b), RM.Lerp(-32f, -40f, b));
            PoseLegs(kn * Mathf.Rad2Deg);

            if (k >= 1f)
            {
                state = State.Show; t = 0f; timeScale = 1f;
                if (g.Cam != null) g.Cam.fieldOfView = 65f;
                fishLine.enabled = false;
                g.Water?.Splash(c0.x, c0.z, 0.35f);
                shake = Mathf.Max(shake, big ? 0.9f : mid ? 0.6f : 0.35f);
                g.Sfx("hit");
            }
        }

        private void StepShow(float dt, ref float e, ref float bend)
        {
            if (f == null || fishGo == null) { Reset(""); return; }
            float k = Mathf.Max(0f, 1f - t / 3f), fl = Mathf.Sin(t * 14f) * k;
            bool big = f.w > 60f, mid = f.w > 12f;
            float lift = RM.Smooth(RM.Clamp01(t / 0.45f)), bo = Mathf.Sin(t * 7f) * Mathf.Exp(-t * 2.5f);
            e = 0.3f; bend = 0f;
            if (big)
            {
                Vector3 c0 = g.Player.root.transform.TransformPoint(new Vector3(0.2f, 0f, 1.9f));
                c0.y = Mathf.Max(g.World.Ground(c0.x, c0.z, c0.y), -0.35f) + 0.18f * fishScale;
                fishGo.transform.position = c0;
                fishGo.transform.rotation = Quaternion.Euler(0f, (g.Player.s.ry + RM.PI * 0.5f) * Mathf.Rad2Deg, (RM.PI * 0.5f + fl * 0.18f) * Mathf.Rad2Deg);
                PoseArms(-43f, -20f, -43f, -20f);
                PoseLegs((0.75f - 0.25f * lift) * Mathf.Rad2Deg);
            }
            else
            {
                float up = lift * (mid ? 0.12f : 0.2f) + bo * 0.05f;
                Vector3 c0 = g.Player.root.transform.TransformPoint(new Vector3(0f, (mid ? 0.82f : 1.05f) + up, mid ? 0.5f : 0.45f));
                fishGo.transform.position = c0;
                fishGo.transform.rotation = Quaternion.Euler(fl * 12f, (g.Player.s.ry + RM.PI * 0.5f) * Mathf.Rad2Deg, ((mid ? -0.25f : 0f) + fl * 0.25f) * Mathf.Rad2Deg);
                float ax = ((mid ? -1.15f : -1.3f) - up * 1.6f) * Mathf.Rad2Deg;
                PoseArms(ax, mid ? -29f : -46f, ax, mid ? -29f : -46f);
                PoseLegs((0.45f * Mathf.Exp(-t * 3f) + Mathf.Max(0f, bo) * 0.1f) * Mathf.Rad2Deg);
            }
            if (fishTail != null) fishTail.localRotation = Quaternion.Euler(0f, fl * 40f, 0f);
            if (t > 3.2f) Reset("");
        }

        private void PoseArms(float aR, float eR, float aL, float eL)
        {
            overlayActive = true;
            overlayBothHands = true;
            olArmR = Quaternion.Euler(aR, 0f, -8f);
            olForeR = Quaternion.Euler(eR, 0f, 0f);
            olArmL = Quaternion.Euler(aL, 0f, 8f);
            olForeL = Quaternion.Euler(eL, 0f, 0f);
            g.Player.armR.localRotation = olArmR;
            g.Player.foreR.localRotation = olForeR;
            g.Player.armL.localRotation = olArmL;
            g.Player.foreL.localRotation = olForeL;
        }

        private void PoseLegs(float knDeg)
        {
            overlayLegs = true;
            olKneeDeg = knDeg;
            g.Player.legL.localRotation = Quaternion.Euler(-knDeg * 0.6f, 0f, 2f);
            g.Player.legR.localRotation = Quaternion.Euler(-knDeg * 0.6f, 0f, -2f);
            g.Player.kneeL.localRotation = Quaternion.Euler(knDeg, 0f, 0f);
            g.Player.kneeR.localRotation = Quaternion.Euler(knDeg, 0f, 0f);
        }

        public void PostAnimate()
        {
            if (!overlayActive || rodGo == null || !rodGo.activeSelf || g.Player.root == null) return;
            if (g.Player.armR != null) g.Player.armR.localRotation = olArmR;
            if (g.Player.foreR != null) g.Player.foreR.localRotation = olForeR;
            if (overlayBothHands)
            {
                if (g.Player.armL != null) g.Player.armL.localRotation = olArmL;
                if (g.Player.foreL != null) g.Player.foreL.localRotation = olForeL;
            }
            if (overlayLegs)
            {
                g.Player.legL.localRotation = Quaternion.Euler(-olKneeDeg * 0.6f, 0f, 2f);
                g.Player.legR.localRotation = Quaternion.Euler(-olKneeDeg * 0.6f, 0f, -2f);
                g.Player.kneeL.localRotation = Quaternion.Euler(olKneeDeg, 0f, 0f);
                g.Player.kneeR.localRotation = Quaternion.Euler(olKneeDeg, 0f, 0f);
            }
            rodGo.transform.position = g.Player.handR.position;
            rodGo.transform.rotation = Quaternion.Euler((RM.PI * 0.5f - olE) * Mathf.Rad2Deg, (g.Player.s.ry + olYo) * Mathf.Rad2Deg, 0f);
            if (olLineActive && rodTip != null) DrawLine(rodTip.position, olLineTarget, olLineSag);
        }

        public void ApplyCameraFx(float dt)
        {
            float rdt = dt / Mathf.Max(0.1f, timeScale);
            bool on = state == State.Leap || state == State.Show;
            camBlend = RM.Clamp01(camBlend + (on ? rdt / 0.5f : -rdt / 0.6f));
            if (camBlend > 0f && g.Cam != null && fishGo != null)
            {
                float q = RM.Smooth(camBlend);
                float fx = Mathf.Sin(g.Player.s.ry), fz = Mathf.Cos(g.Player.s.ry);
                bool big = f != null && f.w > 60f;
                Vector3 tgtLook = Vector3.Lerp(g.PlayerPos + Vector3.up * 1.1f, fishGo.transform.position, state == State.Leap ? 0.55f : 0.45f);
                Vector3 dstPos = new Vector3(g.Player.s.x + fz * 3.1f + fx * (big ? 2.4f : 1.6f), 0f, g.Player.s.z - fx * 3.1f + fz * (big ? 2.4f : 1.6f));
                dstPos.y = Mathf.Max(g.Player.s.y + 1.75f, g.World.Ground(dstPos.x, dstPos.z, dstPos.y) + 1f, 0.25f);
                g.Cam.transform.position = Vector3.Lerp(g.Cam.transform.position, dstPos, q);
                Vector3 curLook = g.Cam.transform.position + g.Cam.transform.forward * 10f;
                g.Cam.transform.LookAt(Vector3.Lerp(curLook, tgtLook, q));
            }
            if (shake > 0f && g.Cam != null)
            {
                shake = Mathf.Max(0f, shake - rdt * 1.8f);
                float a = shake * shake, now = Time.time;
                g.Cam.transform.position += new Vector3((Mathf.Sin(now * 61f) + Mathf.Sin(now * 37.3f)) * a * 0.06f,
                    (Mathf.Sin(now * 53.7f) + Mathf.Sin(now * 29.1f)) * a * 0.07f, Mathf.Sin(now * 47.9f) * a * 0.06f);
            }
        }

        private void Lose(string msg, bool snap)
        {
            g.Sfx(snap ? "snap" : "splash");
            Reset(msg);
        }

        private void Land()
        {
            leapDist = f.d;
            fishScale = fishGo.transform.localScale.x;
            leapStartPos = fishGo.transform.position;
            leapStartRy = fishGo.transform.rotation.eulerAngles.y * Mathf.Deg2Rad;
            state = State.Leap; t = 0f; fightActive = false;
            bobGo.SetActive(false); shadeGo.SetActive(false);
            shake = 0.3f;
            fishName = f.s.name + " " + f.w + " kg";
            bool ok = g.Inv.FreeRoom(f.s.id) > 0;
            if (ok) g.Inv.Add(f.s.id, 1);
            Info((ok ? "Dapat " : "Tas penuh, dilepas: ") + f.s.name + " " + f.w + " kg" + (f.s.id == "hiu" ? " (LANGKA!)" : ""));
            if (f.s.id == "hiu" || f.w >= f.s.wMin + (f.s.wMax - f.s.wMin) * 0.8f) g.Feed("Rekor! " + f.s.name + " besar");
            g.Water?.Splash(leapStartPos.x, leapStartPos.z, 0.9f + Mathf.Min(1.2f, f.w / 40f));
            g.Sfx("catch");
        }

        private void Reset(string msg)
        {
            state = State.Idle; fightActive = false; timeScale = 1f;
            if (g.Cam != null && Mathf.Abs(g.Cam.fieldOfView - 65f) > 0.1f) g.Cam.fieldOfView = 65f;
            if (fishGo != null) { Object.Destroy(fishGo); fishGo = null; fishTail = null; }
            f = null;
            if (bobGo != null) bobGo.SetActive(false);
            if (shadeGo != null) shadeGo.SetActive(false);
            if (fishLine != null) fishLine.enabled = false;
            Info(msg);
        }

        private void Info(string s)
        {
            infoText = s;
            if (!string.IsNullOrEmpty(s)) g.Feed(s);
        }

        // ---- Grilling -----------------------------------------------------
        public bool Grill(string id)
        {
            FishSpecies s = null;
            for (int i = 0; i < GameData.Fish.Count; i++) if (GameData.Fish[i].id == id) { s = GameData.Fish[i]; break; }
            if (s == null) return false;
            Placed fire = g.World.NearFire(g.Player.s.x, g.Player.s.z, 2.6f);
            if (fire == null || fire.isOut) return false;
            if (state != State.Idle || grillActive) return true;

            g.Inv.Remove(id, 1);
            float L = Mathf.Min(0.75f, s.length * Mathf.Pow((s.wMin + s.wMax) * 0.5f, 1f / 3f));
            Transform dummyTail;
            fishGo = MakeFish(s, L, out dummyTail);

            grillRig = new GameObject("GrillRig");
            grillRig.transform.SetParent(fire.go.transform, false);
            grillRig.transform.localPosition = new Vector3(0f, 0.95f, 0f);
            grillRig.transform.rotation = Quaternion.Euler(0f, Mathf.Atan2(g.Player.s.x - fire.x, g.Player.s.z - fire.z) * Mathf.Rad2Deg + 90f, 0f);

            grillSpit = new GameObject("Spit");
            grillSpit.transform.SetParent(grillRig.transform, false);
            fishGo.transform.SetParent(grillSpit.transform, false);

            // Wooden spit & forked supports
            float r = Mathf.Max(0.011f, L * 0.022f), zf = L * 0.5f + 0.16f, zb = -(L * 0.74f + 0.5f);
            MeshBuilder sb = new MeshBuilder();
            sb.AddCylinder(new Vector3(0, 0, zb), Vector3.forward, zf - zb, r, r, 8, RM.Hex(0x8a5a2c));
            GameObject stickGo = new GameObject("Stick");
            stickGo.transform.SetParent(grillSpit.transform, false);
            stickGo.AddComponent<MeshFilter>().sharedMesh = sb.Build();
            stickGo.AddComponent<MeshRenderer>().sharedMaterial = g.World.objectMat;

            MeshBuilder pb = new MeshBuilder();
            float[] zs = { zf - 0.04f, -(L * 0.5f + 0.12f) };
            foreach (float z in zs) pb.AddCylinder(new Vector3(0, -1f, z), Vector3.up, 1f - r, 0.022f, 0.018f, 6, RM.Hex(0x5e3d1e));
            GameObject polesGo = new GameObject("Supports");
            polesGo.transform.SetParent(grillRig.transform, false);
            polesGo.AddComponent<MeshFilter>().sharedMesh = pb.Build();
            polesGo.AddComponent<MeshRenderer>().sharedMaterial = g.World.objectMat;

            grillRenderers.Clear();
            grillBaseCols.Clear();
            foreach (MeshRenderer mr in fishGo.GetComponentsInChildren<MeshRenderer>())
            {
                mr.sharedMaterial = new Material(g.World.objectMat);
                grillRenderers.Add(mr);
                grillBaseCols.Add(Color.white);
            }

            grillA = 0f; grillB = 0f;
            grillRate = 1f / (5.5f + Random.value * 2f);
            grillFlip = 0f; grillRot = 0f; grillRotTarget = 0f;
            grillName = s.name; grillActive = true; grillFire = fire;
            g.Player.s.ry = Mathf.Atan2(fire.x - g.Player.s.x, fire.z - g.Player.s.z);
            g.Sfx("place");
            return true;
        }

        public void Flip()
        {
            if (!grillActive || grillFlip > 0f) return;
            grillFlip = 0.45f;
            grillRotTarget += 180f;
            float tmp = grillA; grillA = grillB; grillB = tmp;
            g.Sfx("pick");
        }

        public void Lift()
        {
            if (!grillActive) return;
            float lo = Mathf.Min(grillA, grillB), hi = Mathf.Max(grillA, grillB);
            if (hi > 1.08f) { g.Sfx("hit"); GrillEnd("Gosong! Dapat Ikan Gosong", "gosong"); }
            else if (lo < 0.46f) { g.Feed("Masih mentah, ikan dikembalikan"); GrillEnd("", FishId()); }
            else if (lo >= 0.65f && hi <= 0.92f) { g.Sfx("catch"); g.Player.s.hp = Mathf.Min(100f, g.Player.s.hp + 8f); GrillEnd("Matang sempurna! " + grillName + " Bakar (+8 nyawa)", "b_" + FishId()); }
            else GrillEnd("Agak " + (lo < 0.65f ? "kurang matang" : "kering") + ": " + grillName + " Bakar", "b_" + FishId());
        }

        private string FishId()
        {
            for (int i = 0; i < GameData.Fish.Count; i++) if (GameData.Fish[i].name == grillName) return GameData.Fish[i].id;
            return "kakap";
        }

        private void GrillStep(float dt)
        {
            if (grillRig == null || grillFire == null || !g.World.placed.Contains(grillFire))
            {
                GrillEnd("Api unggun hilang", FishId());
                return;
            }
            float now = Time.time;
            grillA += grillRate * dt * (0.85f + 0.3f * Mathf.Sin(now * 3f));
            grillB += grillRate * dt * 0.12f;
            if (Random.value < dt * 3f) g.Sfx("reel");
            if (Mathf.Max(grillA, grillB) > 1.25f) { g.Sfx("hit"); GrillEnd("Terbakar habis jadi arang!", "gosong"); return; }

            grillFlip = Mathf.Max(0f, grillFlip - dt);
            float k = grillFlip > 0f ? RM.Smooth(1f - grillFlip / 0.45f) : 1f;
            grillRot = grillRotTarget - 180f + 180f * k;
            if (grillSpit != null) grillSpit.transform.localRotation = Quaternion.Euler(0f, 0f, grillRot);

            float d = (grillA + grillB) * 0.5f;
            float ka = RM.Clamp01(d / 0.85f), kb = RM.Clamp01((d - 0.9f) / 0.35f);
            Color tint = Color.Lerp(Color.Lerp(Color.white, new Color(0.62f, 0.36f, 0.16f), ka), new Color(0.15f, 0.10f, 0.08f), kb);
            Color em = new Color(0.25f * Mathf.Max(0f, Mathf.Sin(now * 9f)) * RM.Clamp01(grillA), 0.08f * RM.Clamp01(grillA), 0f, 0f);
            for (int i = 0; i < grillRenderers.Count; i++)
            {
                grillRenderers[i].sharedMaterial.SetColor("_Color", tint);
                grillRenderers[i].sharedMaterial.SetColor("_Emission", em);
            }

            grillFlipHint = grillA > 0.65f && grillB < 0.46f;
            grillLiftHint = grillA >= 0.65f && grillB >= 0.65f && Mathf.Max(grillA, grillB) <= 0.92f;
        }

        private void GrillEnd(string msg, string item)
        {
            if (!string.IsNullOrEmpty(item))
                if (g.Inv.FreeRoom(item) > 0) g.Inv.Add(item, 1); else g.Feed("Tas penuh");
            if (fishGo != null) { Object.Destroy(fishGo); fishGo = null; }
            if (grillRig != null) { Object.Destroy(grillRig); grillRig = null; grillSpit = null; }
            grillRenderers.Clear();
            grillActive = false; grillFlipHint = false; grillLiftHint = false;
            Info(msg);
        }

        public GameObject HeldModel(string id)
        {
            bool cook = id.StartsWith("b_") || id == "gosong";
            string fishId = id == "gosong" ? "kakap" : cook ? id.Substring(2) : null;
            if (fishId == null)
            {
                for (int i = 0; i < GameData.Fish.Count; i++)
                    if (GameData.Fish[i].id == id) { fishId = id; break; }
            }
            if (fishId == null) return null;

            for (int i = 0; i < GameData.Fish.Count; i++)
                if (GameData.Fish[i].id == fishId)
                {
                    FishSpecies s = GameData.Fish[i];
                    float L = Mathf.Min(0.34f, s.length * Mathf.Pow((s.wMin + s.wMax) / 3f, 1f / 3f));
                    Transform tTail;
                    GameObject m = MakeFish(s, L, out tTail);
                    if (cook)
                    {
                        Color tint = id == "gosong" ? RM.Hex(0x2a1a12) : RM.Hex(0xa8642c);
                        foreach (MeshRenderer mr in m.GetComponentsInChildren<MeshRenderer>())
                        {
                            mr.sharedMaterial = new Material(g.World.objectMat);
                            mr.sharedMaterial.SetColor("_Color", tint);
                        }
                    }
                    m.transform.localRotation = Quaternion.Euler(0f, 90f, 90f);
                    return m;
                }
            return null;
        }
    }
}
