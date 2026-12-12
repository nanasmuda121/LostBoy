using System.Collections.Generic;
using UnityEngine;

namespace RimbaSunyi
{
    public sealed class PlayerState
    {
        public float x, z, y, ry, hp = 100f, hu = 100f, th = 100f, st = 100f, tp = 36.6f, wet;
        public float vx, vz, vy, wk, bw, slope;
        public bool run, exh, runNow, moving, sit, air, sw, dk, dwF, wcF, whF;
        public float sitA, lieA, str, sa, wd, mv, slsp, slg = 1f, at, sl, slt;
        public int pn;
        public Placed boat, slp;
        public float cold, hot;
        public Vector2 xz { get { return new Vector2(x, z); } set { x = value.x; z = value.y; } }
    }

    public sealed class Player
    {
        public PlayerState s = new PlayerState();
        public GameObject root;
        public string heldId;
        public Transform hips, torso, head, armL, armR, foreL, foreR, handR, legL, legR, kneeL, kneeR, footL, footR;
        public GameObject heldM;

        private readonly RimbaGame g;
        private readonly List<Material> heldFlameMats = new List<Material>();
        private readonly List<GameObject> zzSprites = new List<GameObject>();
        private Material zzMat;
        private float ph, t, hyc = 0.97f, ld;
        private bool wasAir;

        private Animation animComp;
        private bool hasQuatClips;
        private string curClip;
        private float swingT, hitT, jumpT, sitEnterT, sitExitT;
        private bool actionSwing, actionPickup, restartClip;

        private static readonly string[] QuatClipNames =
        {
            "Idle_Loop", "Idle_Torch_Loop", "Sword_Idle",
            "Walk_Loop", "Jog_Fwd_Loop", "Sprint_Loop",
            "Jump_Start", "Jump_Loop", "Jump_Land",
            "Punch_Jab", "Sword_Attack", "Interact",
            "Swim_Idle_Loop", "Swim_Fwd_Loop",
            "Sitting_Enter", "Sitting_Idle_Loop", "Sitting_Exit",
            "Driving_Loop", "Hit_Chest", "Death01"
        };

        public Player(RimbaGame game) { g = game; }

        private static void AddPart(MeshBuilder mb, Vector3 pos, Vector3 scale, Color col, Quaternion rot = default(Quaternion), bool sphere = false)
        {
            Matrix4x4 m = Matrix4x4.TRS(pos, rot == default(Quaternion) ? Quaternion.identity : rot, scale);
            if (sphere) mb.AddBlob(pos, scale * 0.5f, 0f, 1, col);
            else mb.AddBox(m, col);
        }

        public void Build()
        {
            root = new GameObject("Player");
            root.transform.SetParent(g.transform, false);

            hips = new GameObject("Hips").transform;
            hips.SetParent(root.transform, false);
            hips.localPosition = new Vector3(0f, 0.97f, 0f);

            torso = new GameObject("Spine").transform;
            torso.SetParent(hips, false);
            torso.localPosition = new Vector3(0f, 0.06f, 0f);

            head = new GameObject("Head").transform;
            head.SetParent(torso, false);
            head.localPosition = new Vector3(0f, 0.64f, 0f);

            Color skin = RM.Hex(0xcf9d80), shirt = RM.Hex(0x3a3d33), vest = RM.Hex(0x272923);
            Color collar = RM.Hex(0x4a392a), pants = RM.Hex(0x3a362b), pack = RM.Hex(0x54442f);
            Color belt = RM.Hex(0x161414), shoe = RM.Hex(0x221c18), hair = RM.Hex(0x17110d), eye = RM.Hex(0x14100d);
            Material mat = g.World.objectMat;

            // Hips mesh
            MeshBuilder hb = new MeshBuilder();
            AddPart(hb, new Vector3(0, 0f, 0), new Vector3(0.40f, 0.22f, 0.25f), pants);
            AddPart(hb, new Vector3(0, 0.05f, 0), new Vector3(0.415f, 0.06f, 0.265f), belt);
            AddPart(hb, new Vector3(0, 0.05f, 0.138f), new Vector3(0.08f, 0.055f, 0.02f), RM.Hex(0x9a8a5a));
            AttachMesh(hips.gameObject, hb.Build(), mat);

            // Torso + collar + vest + backpack
            MeshBuilder tb = new MeshBuilder();
            tb.AddCylinder(new Vector3(0, 0f, 0), Vector3.up, 0.62f, 0.21f, 0.25f, 10, shirt);
            AddPart(tb, new Vector3(0, 0.34f, 0.02f), new Vector3(0.42f, 0.44f, 0.27f), vest);
            AddPart(tb, new Vector3(0, 0.61f, 0f), new Vector3(0.24f, 0.08f, 0.22f), collar);
            AddPart(tb, new Vector3(0, 0.32f, -0.22f), new Vector3(0.32f, 0.44f, 0.19f), pack);
            AddPart(tb, new Vector3(0, 0.56f, -0.22f), new Vector3(0.26f, 0.11f, 0.12f), RM.Hex(0x3a2f23));
            AddPart(tb, new Vector3(0, 0.65f, 0f), new Vector3(0.12f, 0.09f, 0.12f), skin);
            AttachMesh(torso.gameObject, tb.Build(), mat);

            // Head + hair + face features
            MeshBuilder hdb = new MeshBuilder();
            hdb.AddBlob(new Vector3(0, 0.15f, 0f), new Vector3(0.11f, 0.145f, 0.115f), 0f, 1, skin);
            hdb.AddBlob(new Vector3(0, 0.22f, -0.015f), new Vector3(0.118f, 0.105f, 0.122f), 0.05f, 2, hair);
            AddPart(hdb, new Vector3(0, 0.14f, 0.112f), new Vector3(0.03f, 0.04f, 0.035f), RM.Hex(0xb88568));
            AddPart(hdb, new Vector3(-0.042f, 0.175f, 0.104f), new Vector3(0.028f, 0.018f, 0.016f), eye);
            AddPart(hdb, new Vector3(0.042f, 0.175f, 0.104f), new Vector3(0.028f, 0.018f, 0.016f), eye);
            AddPart(hdb, new Vector3(-0.042f, 0.205f, 0.105f), new Vector3(0.042f, 0.012f, 0.014f), hair);
            AddPart(hdb, new Vector3(0.042f, 0.205f, 0.105f), new Vector3(0.042f, 0.012f, 0.014f), hair);
            AttachMesh(head.gameObject, hdb.Build(), mat);

            // Arms (upper + forearm + gloved hand)
            Transform handL;
            BuildArm(-1, out armL, out foreL, out handL, shirt, skin, belt, mat);
            BuildArm(1, out armR, out foreR, out handR, shirt, skin, belt, mat);

            // Legs (thigh + knee/shin + boot)
            BuildLeg(-1, out legL, out kneeL, out footL, pants, shoe, mat);
            BuildLeg(1, out legR, out kneeR, out footR, pants, shoe, mat);

            // Sleeping Zzz sprites
            Texture2D zTex = BuildZTexture();
            zzMat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            zzMat.mainTexture = zTex;
            Mesh qm = new Mesh();
            qm.vertices = new[] { new Vector3(-0.35f, -0.35f, 0), new Vector3(0.35f, -0.35f, 0), new Vector3(0.35f, 0.35f, 0), new Vector3(-0.35f, 0.35f, 0) };
            qm.uv = new[] { Vector2.zero, Vector2.right, Vector2.one, Vector2.up };
            qm.triangles = new[] { 0, 2, 1, 0, 3, 2 };
            for (int i = 0; i < 3; i++)
            {
                GameObject zg = new GameObject("Zzz" + i);
                zg.transform.SetParent(g.transform, false);
                zg.AddComponent<MeshFilter>().sharedMesh = qm;
                MeshRenderer zmr = zg.AddComponent<MeshRenderer>();
                zmr.sharedMaterial = new Material(zzMat);
                zmr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
                zg.SetActive(false);
                zzSprites.Add(zg);
            }

            // Attach Unity Legacy Animation component with selected Quaternius UAL clips
            animComp = root.AddComponent<Animation>();
            animComp.playAutomatically = false;
            animComp.cullingType = AnimationCullingType.AlwaysAnimate;
            int loaded = 0;
            for (int i = 0; i < QuatClipNames.Length; i++)
            {
                string cname = QuatClipNames[i];
                AnimationClip clip = Resources.Load<AnimationClip>("Animations/" + cname);
                if (clip != null)
                {
                    animComp.AddClip(clip, cname);
                    AnimationState st = animComp[cname];
                    if (st != null)
                    {
                        bool isLoop = cname.EndsWith("_Loop") || cname == "Sword_Idle";
                        st.wrapMode = isLoop ? WrapMode.Loop : (cname == "Death01" ? WrapMode.ClampForever : WrapMode.Once);
                    }
                    loaded++;
                }
            }
            hasQuatClips = loaded > 0;
            if (hasQuatClips && animComp["Idle_Loop"] != null)
            {
                curClip = "Idle_Loop";
                animComp.Play("Idle_Loop");
            }
        }

        private void BuildArm(int side, out Transform shoulder, out Transform elbow, out Transform wrist, Color sleeve, Color skin, Color glove, Material mat)
        {
            string tag = side < 0 ? "L" : "R";
            shoulder = new GameObject("Arm" + tag).transform;
            shoulder.SetParent(torso, false);
            shoulder.localPosition = new Vector3(side * 0.26f, 0.56f, 0f);
            MeshBuilder ub = new MeshBuilder();
            ub.AddBlob(Vector3.zero, Vector3.one * 0.068f, 0f, 3, sleeve);
            ub.AddCylinder(Vector3.zero, Vector3.down, 0.27f, 0.068f, 0.056f, 8, sleeve);
            ub.AddCylinder(new Vector3(0, -0.25f, 0), Vector3.down, 0.05f, 0.048f, 0.045f, 8, skin);
            AttachMesh(shoulder.gameObject, ub.Build(), mat);

            elbow = new GameObject("Fore" + tag).transform;
            elbow.SetParent(shoulder, false);
            elbow.localPosition = new Vector3(0f, -0.30f, 0f);
            MeshBuilder fb = new MeshBuilder();
            fb.AddCylinder(Vector3.zero, Vector3.down, 0.21f, 0.047f, 0.036f, 8, skin);
            fb.AddCylinder(new Vector3(0, -0.20f, 0), Vector3.down, 0.08f, 0.048f, 0.042f, 8, glove);
            AttachMesh(elbow.gameObject, fb.Build(), mat);

            wrist = new GameObject("Wrist" + tag).transform;
            wrist.SetParent(elbow, false);
            wrist.localPosition = new Vector3(0f, -0.28f, 0f);
            MeshBuilder wb = new MeshBuilder();
            wb.AddBlob(new Vector3(0, -0.04f, 0), new Vector3(0.04f, 0.05f, 0.03f), 0f, 4, glove);
            AttachMesh(wrist.gameObject, wb.Build(), mat);
        }

        private void BuildLeg(int side, out Transform hip, out Transform knee, out Transform ankle, Color pants, Color boot, Material mat)
        {
            string tag = side < 0 ? "L" : "R";
            hip = new GameObject("Leg" + tag).transform;
            hip.SetParent(hips, false);
            hip.localPosition = new Vector3(side * 0.11f, 0f, 0f);
            MeshBuilder tb = new MeshBuilder();
            tb.AddCylinder(Vector3.zero, Vector3.down, 0.46f, 0.112f, 0.09f, 8, pants);
            AttachMesh(hip.gameObject, tb.Build(), mat);

            knee = new GameObject("Knee" + tag).transform;
            knee.SetParent(hip, false);
            knee.localPosition = new Vector3(0f, -0.46f, 0f);
            MeshBuilder kb = new MeshBuilder();
            kb.AddCylinder(Vector3.zero, Vector3.down, 0.25f, 0.088f, 0.092f, 8, pants);
            kb.AddCylinder(new Vector3(0, -0.24f, 0), Vector3.down, 0.19f, 0.084f, 0.086f, 8, boot);
            AttachMesh(knee.gameObject, kb.Build(), mat);

            ankle = new GameObject("Foot" + tag).transform;
            ankle.SetParent(knee, false);
            ankle.localPosition = new Vector3(0f, -0.43f, 0f);
            MeshBuilder ab = new MeshBuilder();
            AddPart(ab, new Vector3(0, -0.035f, 0.06f), new Vector3(0.11f, 0.09f, 0.24f), boot);
            AddPart(ab, new Vector3(0, -0.075f, 0.06f), new Vector3(0.116f, 0.025f, 0.25f), RM.Hex(0x0f0e0d));
            AttachMesh(ankle.gameObject, ab.Build(), mat);
        }

        private void AttachMesh(GameObject go, Mesh m, Material mat)
        {
            go.AddComponent<MeshFilter>().sharedMesh = m;
            MeshRenderer mr = go.AddComponent<MeshRenderer>();
            mr.sharedMaterial = mat;
            mr.castShadows = g.Shadows;
            mr.receiveShadows = g.Shadows;
        }

        private static Texture2D BuildZTexture()
        {
            const int s = 32;
            Color32[] p = new Color32[s * s];
            for (int y = 6; y <= 25; y++)
            {
                for (int x = 7; x <= 24; x++)
                {
                    bool topBar = y >= 22 && y <= 25;
                    bool botBar = y >= 6 && y <= 9;
                    float diagX = 7f + (y - 6f) / 19f * 17f;
                    bool diag = Mathf.Abs(x - diagX) <= 2.2f;
                    if (topBar || botBar || diag)
                        p[y * s + x] = new Color32(230, 242, 255, 255);
                }
            }
            Texture2D t = new Texture2D(s, s, TextureFormat.RGBA32, false);
            t.filterMode = FilterMode.Bilinear;
            t.SetPixels32(p);
            t.Apply(false, false);
            return t;
        }

        public void SetHeld(string id)
        {
            if (id == heldId) return;
            heldId = id;
            heldFlameMats.Clear();
            if (heldM != null) { Object.Destroy(heldM); heldM = null; }
            if (string.IsNullOrEmpty(id)) return;
            if (id.StartsWith("pancing")) return; // Handled dynamically by Fishing with bendable rod

            GameObject fishHeld = g.Fishing != null ? g.Fishing.HeldModel(id) : null;
            if (fishHeld != null)
            {
                heldM = fishHeld;
                heldM.transform.SetParent(handR, false);
                heldM.transform.localPosition = new Vector3(0f, -0.04f, 0.02f);
                return;
            }

            heldM = new GameObject("Held_" + id);
            heldM.transform.SetParent(handR, false);
            Material mat = g.World.objectMat;

            if (id == "obor")
            {
                List<Material> fm;
                GameObject torch = PlacedMeshes.BuildTorch(mat, g.World.flameBaseMat, out fm);
                torch.transform.SetParent(heldM.transform, false);
                torch.transform.localScale = Vector3.one * 0.42f;
                torch.transform.localPosition = new Vector3(0f, -0.12f, 0f);
                heldFlameMats.AddRange(fm);
                heldM.transform.localRotation = Quaternion.Euler(78f, 0f, 0f);
                heldM.transform.localPosition = new Vector3(0f, -0.03f, 0.02f);
                return;
            }

            MeshBuilder mb = new MeshBuilder();
            bool tool = id == "kapak" || id == "beliung" || id == "pedang" || id == "pedangB";
            if (tool)
            {
                Color wood = RM.Hex(0x8a5a2c), leather = RM.Hex(0x6e3a20), gold = RM.Hex(0xe0b34a);
                Color steel = id == "pedangB" ? RM.Hex(0xc8d8f0) : RM.Hex(0x9a9aa8);
                if (id == "kapak")
                {
                    mb.AddCylinder(new Vector3(0, -0.1f, 0), Vector3.up, 0.7f, 0.03f, 0.026f, 8, wood);
                    mb.AddCylinder(new Vector3(0, -0.06f, 0), Vector3.up, 0.2f, 0.034f, 0.034f, 8, leather);
                    mb.AddBox(Matrix4x4.TRS(new Vector3(0, 0.46f, 0.08f), Quaternion.Euler(-12f, 0f, 0f), new Vector3(0.034f, 0.28f, 0.20f)), steel);
                }
                else if (id == "beliung")
                {
                    mb.AddCylinder(new Vector3(0, -0.1f, 0), Vector3.up, 0.78f, 0.03f, 0.026f, 8, wood);
                    mb.AddBox(Matrix4x4.TRS(new Vector3(0, 0.58f, 0), Quaternion.identity, new Vector3(0.08f, 0.09f, 0.09f)), steel);
                    mb.AddBox(Matrix4x4.TRS(new Vector3(0, 0.56f, 0.16f), Quaternion.Euler(14f, 0f, 0f), new Vector3(0.04f, 0.06f, 0.28f)), steel);
                    mb.AddBox(Matrix4x4.TRS(new Vector3(0, 0.56f, -0.16f), Quaternion.Euler(-14f, 0f, 0f), new Vector3(0.04f, 0.06f, 0.28f)), steel);
                }
                else
                {
                    mb.AddCylinder(new Vector3(0, -0.1f, 0), Vector3.up, 0.18f, 0.025f, 0.025f, 8, leather);
                    mb.AddBox(Matrix4x4.TRS(new Vector3(0, 0.085f, 0), Quaternion.identity, new Vector3(0.22f, 0.04f, 0.05f)), gold);
                    mb.AddBox(Matrix4x4.TRS(new Vector3(0, 0.38f, 0), Quaternion.identity, new Vector3(0.02f, 0.56f, 0.07f)), steel);
                    mb.AddBlob(new Vector3(0, -0.135f, 0), Vector3.one * 0.04f, 0f, 5, RM.Hex(0x3fae5a));
                }
                heldM.transform.localRotation = Quaternion.Euler(95f, 0f, 0f);
                heldM.transform.localPosition = new Vector3(0f, -0.03f, 0.02f);
            }
            else if (id == "gelas" || id == "gelasA")
            {
                Color cer = id == "gelas" ? RM.Hex(0xf4f3ef) : RM.Hex(0xbfe3f5);
                mb.AddCylinder(new Vector3(0, -0.05f, 0), Vector3.up, 0.10f, 0.044f, 0.048f, 12, cer);
                mb.AddBox(Matrix4x4.TRS(new Vector3(0, 0f, -0.055f), Quaternion.identity, new Vector3(0.015f, 0.07f, 0.03f)), cer);
                if (id == "gelasA") mb.AddCylinder(new Vector3(0, -0.03f, 0), Vector3.up, 0.07f, 0.040f, 0.044f, 12, RM.Hex(0x4aa3f0));
                heldM.transform.localPosition = new Vector3(0f, -0.045f, -0.06f);
            }
            else if (id == "beri")
            {
                mb.AddBlob(new Vector3(0.02f, 0, 0), Vector3.one * 0.05f, 0f, 1, RM.Hex(0x34508f));
                mb.AddBlob(new Vector3(-0.03f, 0.03f, 0.02f), Vector3.one * 0.05f, 0f, 2, RM.Hex(0x4d6fb8));
                heldM.transform.localPosition = new Vector3(0f, -0.05f, -0.05f);
            }
            else
            {
                Color c = RM.Hex(0xaaaaaa);
                switch (id)
                {
                    case "kayu": c = RM.Hex(0xa9713a); break;
                    case "batu": c = RM.Hex(0x8d8b99); break;
                    case "besi": c = RM.Hex(0xb5602a); break;
                    case "serat": c = RM.Hex(0x8fb43a); break;
                    case "kaktus": c = RM.Hex(0x4aaa5a); break;
                    case "tenda": c = RM.Hex(0xd65a4a); break;
                    case "api": c = RM.Hex(0x6b4423); break;
                    case "perahu": c = RM.Hex(0x9a6a3a); break;
                }
                if (id == "kayu" || id == "api")
                    mb.AddBox(Matrix4x4.TRS(new Vector3(0, 0.02f, 0), Quaternion.identity, new Vector3(0.07f, 0.07f, 0.30f)), c);
                else
                    mb.AddBlob(new Vector3(0, 0.03f, 0), new Vector3(0.09f, 0.07f, 0.09f), 0.1f, 7, c);
                heldM.transform.localPosition = new Vector3(0f, -0.03f, 0.02f);
            }

            Mesh m = mb.Build();
            AttachMesh(heldM, m, mat);
        }

        public void SetHeldVisible(bool vis)
        {
            if (heldM != null && heldM.activeSelf != vis) heldM.SetActive(vis);
        }

        public void TriggerAction(bool swing, bool pickup)
        {
            swingT = swing ? 0.42f : 0.36f;
            actionSwing = swing;
            actionPickup = pickup;
            restartClip = true;
        }

        public void TriggerHit()
        {
            hitT = 0.34f;
            restartClip = true;
        }

        public void TriggerJump()
        {
            jumpT = 0.28f;
            restartClip = true;
        }

        public void TriggerSit(bool sitting)
        {
            if (sitting) { sitEnterT = 0.45f; sitExitT = 0f; }
            else { sitExitT = 0.38f; sitEnterT = 0f; }
            restartClip = true;
        }

        public void ResetAnimState()
        {
            swingT = hitT = jumpT = sitEnterT = sitExitT = ld = 0f;
            wasAir = false;
            curClip = null;
            if (animComp != null && animComp["Idle_Loop"] != null)
            {
                curClip = "Idle_Loop";
                animComp.Play("Idle_Loop");
            }
        }

        public void Animate(float dt, float now)
        {
            if (root == null) return;

            for (int i = 0; i < heldFlameMats.Count; i++)
                heldFlameMats[i].SetFloat("_TimeVal", now);

            Placed b = s.boat;
            float boatPitch = b != null && b.bs != null ? b.bs.pitch : 0f;
            float boatRoll = b != null && b.bs != null ? b.bs.roll : 0f;
            float px = s.x + (b != null ? Mathf.Sin(s.ry) * -1.05f : 0f);
            float py = s.y + (s.sw ? Mathf.Sin(now * 2.38f) * 0.05f * (1f - 0.5f * s.sa) : 0f);
            float pz = s.z + (b != null ? Mathf.Cos(s.ry) * -1.05f : 0f);
            root.transform.position = new Vector3(px, py, pz);
            root.transform.rotation = Quaternion.Euler(boatPitch * Mathf.Rad2Deg, s.ry * Mathf.Rad2Deg, boatRoll * Mathf.Rad2Deg);

            if (swingT > 0f) swingT = Mathf.Max(0f, swingT - dt);
            if (hitT > 0f) hitT = Mathf.Max(0f, hitT - dt);
            if (jumpT > 0f) jumpT = Mathf.Max(0f, jumpT - dt);
            if (sitEnterT > 0f) sitEnterT = Mathf.Max(0f, sitEnterT - dt);
            if (sitExitT > 0f) sitExitT = Mathf.Max(0f, sitExitT - dt);

            if (!s.sw && b == null)
            {
                if (wasAir && !s.air) ld = 0.24f;
                wasAir = s.air;
                if (ld > 0f) ld = Mathf.Max(0f, ld - dt);
            }
            else wasAir = false;

            if (hasQuatClips && animComp != null)
            {
                SelectQuaterniusClip();
                return;
            }

            if (g.Fishing != null && (g.Fishing.state == Fishing.State.Leap || g.Fishing.state == Fishing.State.Show))
                return;

            t += dt;
            float sp = s.sl > 0f ? s.slsp : (g.Busy || s.sit) ? 0f : s.mv;
            float rate = 4.6f + 6f * sp;
            ph += dt * rate;
            float rn = RM.Smooth(RM.Clamp01((sp - 0.32f) / 0.4f));
            float wk = RM.Smooth(RM.Clamp01(sp / 0.22f));
            float sA = RM.Smooth(RM.Clamp01(s.sitA));
            float lyA = RM.Smooth(RM.Clamp01(s.lieA));
            float str = RM.Smooth(RM.Clamp01(s.str));
            float br = Mathf.Sin(t * 1.8f);
            float idle = 1f - Mathf.Min(1f, sp * 3f);
            float sn = Mathf.Sin(ph), cs = Mathf.Cos(ph);
            bool hold = !string.IsNullOrEmpty(heldId);

            float A = RM.Clamp(9.5f * sp / rate, 0f, 0.92f);
            float hL = (sn * A * wk) * Mathf.Rad2Deg;
            float hR = (-sn * A * wk) * Mathf.Rad2Deg;
            float kL = (Mathf.Max(0f, -cs) * wk * RM.Lerp(1.05f, 1.55f, rn) + s.wd * 0.55f * sp) * Mathf.Rad2Deg;
            float kR = (Mathf.Max(0f, cs) * wk * RM.Lerp(1.05f, 1.55f, rn) + s.wd * 0.55f * sp) * Mathf.Rad2Deg;
            float fL = -(hL + kL) * 0.55f;
            float fR = -(hR + kR) * 0.55f;

            float spX = (0.05f * wk + 0.12f * rn + br * 0.012f * idle) * Mathf.Rad2Deg;
            float spY = (-sn * 0.24f * wk * (1f + 0.4f * rn)) * Mathf.Rad2Deg;
            float hdX = -spX * 0.6f, hdY = -spY * 0.9f;

            float Aa = (0.2f + 0.7f * A) * wk;
            float aLx = -sn * Aa * Mathf.Rad2Deg + br * 1.2f * idle;
            float aRx = sn * Aa * Mathf.Rad2Deg;
            float eLx = RM.Lerp(-7f, -RM.Lerp(12f, 75f, rn), wk);
            float eRx = RM.Lerp(-7f, -RM.Lerp(12f, 75f, rn), wk);
            float aLz = -RM.Lerp(4.5f, 11f, wk), aRz = -aLz;
            float hipY = 0.97f + rn * 0.07f * (1f - Mathf.Abs(cs)) * wk + br * 0.006f * idle;
            float hipX = 0f;

            if (hold)
            {
                aRx = (-0.3f + sn * Aa * 0.55f) * Mathf.Rad2Deg + Mathf.Sin(t * 1.7f) * 2.2f;
                eRx = (-60f - 9f * wk + Mathf.Sin(t * 1.7f + 0.6f) * 3.5f);
            }

            if (!s.sw && b == null)
            {
                if (wasAir && !s.air) ld = 0.24f;
                wasAir = s.air;
                if (s.air)
                {
                    float f = RM.Smooth(RM.Clamp01(s.vy / 16f + 0.5f));
                    hL = RM.Lerp(-26f, -63f, f); hR = RM.Lerp(14f, 20f, f);
                    kL = RM.Lerp(32f, 86f, f); kR = RM.Lerp(20f, 52f, f);
                    aLx = aRx = RM.Lerp(-68f, -145f, f);
                    aLz = -RM.Lerp(54f, 26f, f); aRz = -aLz;
                }
                else if (ld > 0f)
                {
                    ld -= dt;
                    float q = Mathf.Sin(ld / 0.24f * RM.PI);
                    hL = -32f * q; hR = -26f * q; kL = 57f * q; kR = 52f * q;
                    spX += 22f * q;
                }
            }
            else wasAir = false;

            if (s.at > 0f && s.sl <= 0f)
            {
                float p = 1f - s.at / 0.38f;
                if (hold)
                {
                    float swA = p < 0.35f ? RM.Lerp(-28f, -148f, RM.Smooth(p / 0.35f)) :
                                p < 0.60f ? RM.Lerp(-148f, -17f, RM.Smooth((p - 0.35f) / 0.25f)) :
                                RM.Lerp(-17f, -28f, RM.Smooth((p - 0.6f) / 0.4f));
                    aRx = swA;
                    eRx = -46f - Mathf.Sin(p * RM.PI) * 22f;
                    spY = RM.Lerp(28f, -32f, RM.Smooth(RM.Clamp01(p / 0.6f)));
                }
                else
                {
                    bool cr = (s.pn & 1) == 0;
                    float punch = Mathf.Sin(p * RM.PI);
                    if (cr) { aRx = RM.Lerp(aRx, -88f, punch); eRx = RM.Lerp(eRx, -5f, punch); spY = 20f * punch; }
                    else { aLx = RM.Lerp(aLx, -88f, punch); eLx = RM.Lerp(eLx, -5f, punch); spY = -15f * punch; }
                }
            }

            if (s.sw)
            {
                float sa = s.sa, th = t * 5.2f, thR = th + RM.PI, k9 = Mathf.Sin(t * 9f);
                hipY = RM.Lerp(0.97f, 0.62f, sa);
                hipX = RM.Lerp(0f, 79f, sa);
                spX = RM.Lerp(9f, 3.5f, sa);
                hdX = RM.Lerp(0f, -49f, sa);
                aLx = RM.Lerp(-23f, (-1.2f - 1.7f * Mathf.Cos(th)) * Mathf.Rad2Deg, sa);
                aRx = RM.Lerp(-23f, (-1.2f - 1.7f * Mathf.Cos(thR)) * Mathf.Rad2Deg, sa);
                hL = k9 * 23f * sa; hR = -k9 * 23f * sa;
                kL = (7f + Mathf.Max(0f, k9) * 32f) * sa;
                kR = (7f + Mathf.Max(0f, -k9) * 32f) * sa;
            }

            if (b != null)
            {
                float sr = g.Boats.wheelAngle / 2.4f;
                hL = -2f; hR = 3.5f; kL = 6f; kR = 7f;
                hipY = 0.95f; spX = 6f; spY = -sr * 7f; hdY = -sr * 14f;
                aLx = -46f + sr * 23f; aRx = -46f - sr * 23f; eLx = -57f; eRx = -57f;
            }

            if (sA > 0.001f && !s.sw && b == null)
            {
                hL = RM.Lerp(hL, -100f, sA); hR = RM.Lerp(hR, -123f, sA);
                kL = RM.Lerp(kL, 32f, sA); kR = RM.Lerp(kR, 84f, sA);
                fL = RM.Lerp(fL, 68f, sA); fR = RM.Lerp(fR, 39f, sA);
                spX = RM.Lerp(spX, 11.5f + br * 0.7f, sA);
                hdX = RM.Lerp(hdX, -11.5f, sA);
                hdY = RM.Lerp(hdY, Mathf.Sin(t * 0.5f) * 18f, sA);
                aLx = RM.Lerp(aLx, -6f, sA); eLx = RM.Lerp(eLx, -74f, sA);
                aRx = RM.Lerp(aRx, -12f, sA); eRx = RM.Lerp(eRx, -108f, sA);
                hipY = Mathf.Max(hipY * (1f - sA) + 0.165f * sA, 0.165f);
            }

            if (lyA > 0.001f && sA > 0.001f && !s.sw && b == null)
            {
                hL = RM.Lerp(hL, -86f, lyA); hR = RM.Lerp(hR, -89f, lyA);
                kL = RM.Lerp(kL, 3f, lyA); kR = RM.Lerp(kR, 5f, lyA);
                spX = RM.Lerp(spX, -86f, lyA);
                hdX = RM.Lerp(hdX, 6f, lyA);
                aLx = RM.Lerp(aLx, 3f, lyA); eLx = RM.Lerp(eLx, -20f, lyA);
                aRx = RM.Lerp(aRx, 3f, lyA); eRx = RM.Lerp(eRx, -20f, lyA);
            }

            if (str > 0.001f && sA > 0.001f)
            {
                aLx = RM.Lerp(aLx, -172f, str); aRx = RM.Lerp(aRx, -172f, str);
                eLx = RM.Lerp(eLx, -7f, str); eRx = RM.Lerp(eRx, -7f, str);
                spX = RM.Lerp(spX, -8f, str); hdX = RM.Lerp(hdX, -17f, str);
            }

            float kSmooth = 1f - Mathf.Exp(-dt * (s.at > 0f ? 28f : 20f));
            hips.localRotation = Quaternion.Slerp(hips.localRotation, Quaternion.Euler(hipX, 0f, 0f), kSmooth);
            hyc = RM.Lerp(hyc, hipY, 1f - Mathf.Exp(-dt * 24f));
            hips.localPosition = new Vector3(0f, hyc, 0f);
            torso.localRotation = Quaternion.Slerp(torso.localRotation, Quaternion.Euler(spX, spY, 0f), kSmooth);
            head.localRotation = Quaternion.Slerp(head.localRotation, Quaternion.Euler(hdX, hdY, 0f), kSmooth);
            armL.localRotation = Quaternion.Slerp(armL.localRotation, Quaternion.Euler(aLx, 0f, aLz), kSmooth);
            armR.localRotation = Quaternion.Slerp(armR.localRotation, Quaternion.Euler(aRx, 0f, aRz), kSmooth);
            foreL.localRotation = Quaternion.Slerp(foreL.localRotation, Quaternion.Euler(eLx, 0f, 0f), kSmooth);
            foreR.localRotation = Quaternion.Slerp(foreR.localRotation, Quaternion.Euler(eRx, 0f, 0f), kSmooth);
            legL.localRotation = Quaternion.Slerp(legL.localRotation, Quaternion.Euler(hL, 0f, 1.8f), kSmooth);
            legR.localRotation = Quaternion.Slerp(legR.localRotation, Quaternion.Euler(hR, 0f, -1.8f), kSmooth);
            kneeL.localRotation = Quaternion.Slerp(kneeL.localRotation, Quaternion.Euler(kL, 0f, 0f), kSmooth);
            kneeR.localRotation = Quaternion.Slerp(kneeR.localRotation, Quaternion.Euler(kR, 0f, 0f), kSmooth);
            footL.localRotation = Quaternion.Slerp(footL.localRotation, Quaternion.Euler(fL, 0f, 0f), kSmooth);
            footR.localRotation = Quaternion.Slerp(footR.localRotation, Quaternion.Euler(fR, 0f, 0f), kSmooth);

            UpdateSleepZzz(now);
        }

        private void SelectQuaterniusClip()
        {
            string target = "Idle_Loop";
            float speed = 1f;
            float fade = 0.14f;
            float sp = s.sl > 0f ? s.slsp : (g.Busy || s.sit) ? 0f : s.mv;
            bool isTool = heldId == "kapak" || heldId == "beliung" || heldId == "pedang" || heldId == "pedangB";

            if (s.hp <= 0f)
            {
                target = "Death01"; speed = 1f; fade = 0.12f;
            }
            else if (g.Fishing != null && (g.Fishing.state == Fishing.State.Leap || g.Fishing.state == Fishing.State.Show))
            {
                target = "Idle_Loop"; speed = 0.4f; fade = 0.1f;
            }
            else if (s.sl > 0f || s.sit)
            {
                target = sitEnterT > 0f ? "Sitting_Enter" : "Sitting_Idle_Loop";
                speed = sitEnterT > 0f ? 2.2f : 0.9f;
                fade = 0.16f;
            }
            else if (sitExitT > 0f && s.mv < 0.2f && s.boat == null)
            {
                target = "Sitting_Exit"; speed = 2.2f; fade = 0.12f;
            }
            else if (s.boat != null)
            {
                target = "Driving_Loop"; speed = 1f; fade = 0.16f;
            }
            else if (s.sw)
            {
                target = s.mv > 0.15f ? "Swim_Fwd_Loop" : "Swim_Idle_Loop";
                speed = s.mv > 0.15f ? RM.Clamp(0.8f + s.mv * 0.55f, 0.75f, 1.45f) : 1f;
                fade = 0.18f;
            }
            else if (hitT > 0f)
            {
                target = "Hit_Chest"; speed = 1.15f; fade = 0.06f;
            }
            else if (swingT > 0f || s.at > 0f)
            {
                if (actionPickup) { target = "Interact"; speed = 2.6f; }
                else if (actionSwing || isTool) { target = "Sword_Attack"; speed = 2.5f; }
                else { target = "Punch_Jab"; speed = 2.1f; }
                fade = 0.08f;
            }
            else if (s.air)
            {
                target = jumpT > 0f ? "Jump_Start" : "Jump_Loop";
                speed = jumpT > 0f ? 2.4f : 1f;
                fade = 0.08f;
            }
            else if (ld > 0f && s.mv < 0.25f)
            {
                target = "Jump_Land"; speed = 2.4f; fade = 0.08f;
            }
            else if (sp > 0.12f)
            {
                if (s.runNow)
                {
                    if (sp >= 0.7f) { target = "Sprint_Loop"; speed = RM.Clamp(sp * 1.12f, 0.9f, 1.4f); }
                    else { target = "Jog_Fwd_Loop"; speed = RM.Clamp(sp * 1.25f, 0.85f, 1.35f); }
                }
                else
                {
                    target = "Walk_Loop"; speed = RM.Clamp(0.65f + s.mv * 0.85f, 0.6f, 1.45f);
                }
                fade = 0.14f;
            }
            else
            {
                if (isTool) target = "Sword_Idle";
                else if (!string.IsNullOrEmpty(heldId)) target = "Idle_Torch_Loop";
                else target = "Idle_Loop";
                speed = 1f; fade = 0.18f;
            }

            if (animComp[target] == null) target = "Idle_Loop";
            AnimationState st = animComp[target];
            if (st == null) return;
            st.speed = speed;

            if (target != curClip || restartClip)
            {
                if (restartClip && target == curClip) animComp.Rewind(target);
                animComp.CrossFade(target, fade, PlayMode.StopAll);
                curClip = target;
                restartClip = false;
            }
        }

        public void PostAnimate(float dt, float now)
        {
            if (root == null) return;

            if (hasQuatClips)
            {
                // Overlay boat steering wheel tracking onto arms after Driving_Loop
                if (s.boat != null && armL != null && armR != null)
                {
                    float sr = g.Boats.wheelAngle / 2.4f;
                    armL.localRotation = Quaternion.Euler(-46f + sr * 23f, 0f, 4f);
                    armR.localRotation = Quaternion.Euler(-46f - sr * 23f, 0f, -4f);
                    foreL.localRotation = Quaternion.Euler(-57f, 0f, 0f);
                    foreR.localRotation = Quaternion.Euler(-57f, 0f, 0f);
                }

                // Overlay sleeping lie-down & stretch blend inside tent
                if (s.sl > 0f && s.lieA > 0.001f)
                {
                    float ly = RM.Smooth(RM.Clamp01(s.lieA));
                    float st = RM.Smooth(RM.Clamp01(s.str));
                    hips.localPosition = Vector3.Lerp(hips.localPosition, new Vector3(0f, 0.18f, 0f), ly);
                    torso.localRotation = Quaternion.Slerp(torso.localRotation, Quaternion.Euler(st > 0.01f ? -8f : -86f, 0f, 0f), ly);
                    head.localRotation = Quaternion.Slerp(head.localRotation, Quaternion.Euler(st > 0.01f ? -17f : 6f, 0f, 0f), ly);
                    legL.localRotation = Quaternion.Slerp(legL.localRotation, Quaternion.Euler(-86f, 0f, 1.8f), ly);
                    legR.localRotation = Quaternion.Slerp(legR.localRotation, Quaternion.Euler(-89f, 0f, -1.8f), ly);
                    kneeL.localRotation = Quaternion.Slerp(kneeL.localRotation, Quaternion.Euler(3f, 0f, 0f), ly);
                    kneeR.localRotation = Quaternion.Slerp(kneeR.localRotation, Quaternion.Euler(5f, 0f, 0f), ly);
                    float aLx = RM.Lerp(3f, -172f, st);
                    armL.localRotation = Quaternion.Slerp(armL.localRotation, Quaternion.Euler(aLx, 0f, 4f), ly);
                    armR.localRotation = Quaternion.Slerp(armR.localRotation, Quaternion.Euler(aLx, 0f, -4f), ly);
                    foreL.localRotation = Quaternion.Slerp(foreL.localRotation, Quaternion.Euler(RM.Lerp(-20f, -7f, st), 0f, 0f), ly);
                    foreR.localRotation = Quaternion.Slerp(foreR.localRotation, Quaternion.Euler(RM.Lerp(-20f, -7f, st), 0f, 0f), ly);
                }
            }

            g.Fishing?.PostAnimate();
            UpdateSleepZzz(now);
        }

        private void UpdateSleepZzz(float now)
        {
            bool zOn = s.sl > 0f && s.lieA > 0.9f && (s.slt < 4.7f || (s.slt > 6.0f && s.slt < 6.8f)) && s.slp != null;
            Vector3 camDir = g.Cam != null ? g.Cam.transform.forward : Vector3.forward;
            Quaternion rot = Quaternion.LookRotation(camDir, Vector3.up);
            for (int i = 0; i < zzSprites.Count; i++)
            {
                GameObject zg = zzSprites[i];
                zg.SetActive(zOn);
                if (!zOn) continue;
                float k = (now * 0.32f + i / 3f) % 1f;
                float hx = s.slp.x + Mathf.Sin(s.slp.ry) * -1.54f;
                float hz = s.slp.z + Mathf.Cos(s.slp.ry) * -1.54f;
                float yb = s.slp.go.transform.position.y + 0.38f;
                zg.transform.position = new Vector3(hx + Mathf.Sin(k * 5f + i) * 0.12f, yb + 0.55f + k * 0.95f, hz);
                zg.transform.rotation = rot;
                zg.transform.localScale = Vector3.one * (0.25f + 0.35f * k);
                zg.GetComponent<MeshRenderer>().sharedMaterial.color = new Color(1f, 1f, 1f, Mathf.Sin(RM.PI * k) * 0.9f);
            }
        }

        public void UpdateCamera(Camera cam, float yaw, float pitch, float zoomDist, bool firstPerson)
        {
            float ty = s.y + 1.6f - 0.78f * RM.Smooth(s.sitA) - 0.55f * RM.Smooth(s.lieA) + (s.boat != null ? 0.9f : 0f);
            if (firstPerson)
            {
                float cp = Mathf.Cos(pitch);
                Vector3 pos = new Vector3(s.x + Mathf.Sin(yaw) * 0.12f, ty, s.z + Mathf.Cos(yaw) * 0.12f);
                pos.y = Mathf.Max(pos.y, Mathf.Max(g.World.H(pos.x, pos.z), -0.3f) + 0.4f);
                cam.transform.position = pos;
                cam.transform.LookAt(pos + new Vector3(Mathf.Sin(yaw) * cp, -Mathf.Sin(pitch), Mathf.Cos(yaw) * cp));
            }
            else
            {
                float d = RM.Clamp(zoomDist, 1.2f, 24f);
                float pc = Mathf.Max(pitch, 0.08f), cp = Mathf.Cos(pc);
                Vector3 pos = new Vector3(s.x - Mathf.Sin(yaw) * cp * d, ty + Mathf.Sin(pc) * d, s.z - Mathf.Cos(yaw) * cp * d);
                pos.y = Mathf.Max(pos.y, Mathf.Max(g.World.H(pos.x, pos.z), -0.3f) + 1f);
                cam.transform.position = pos;
                cam.transform.LookAt(new Vector3(s.x, ty + (pitch < 0.08f ? (0.08f - pitch) * 14f : 0f), s.z));
            }
        }
    }
}
