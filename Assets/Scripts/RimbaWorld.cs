using System.Collections.Generic;
using UnityEngine;

namespace RimbaSunyi
{
    public sealed class WorldObject
    {
        public string key;
        public ObjType type;
        public float x, z, y;
        public float radius, top, scale;
        public int hp;
        public GameObject go;
        public float shakeRot;
    }

    public sealed class Chunk
    {
        public int cx, cz;
        public GameObject terrain;
        public readonly List<WorldObject> objs = new List<WorldObject>();
    }

    public sealed class Placed
    {
        public string id;
        public float x, z, ry;
        public GameObject go;
        public readonly List<Material> flameMats = new List<Material>();
        public readonly List<GameObject> flameObjs = new List<GameObject>();
        public Renderer tentCanvas;
        public Transform boatWheel;
        public float fuel = 1f;
        public bool isOut;
        public float dw, wt;
        public BoatState bs;
    }

    public sealed class Drop
    {
        public string id;
        public int n;
        public Vector3 pos, vel;
        public float age, pd, ph;
        public bool fullNotified;
        public GameObject go;
    }

    public sealed class World
    {
        public const float CS = 32f;
        public readonly Dictionary<string, Chunk> chunks = new Dictionary<string, Chunk>();
        public readonly HashSet<string> removed = new HashSet<string>();
        public readonly List<Placed> placed = new List<Placed>();
        public readonly List<Drop> drops = new List<Drop>();
        public GameObject root;
        public Material terrainMat, objectMat, ghostMat, hullMat, flameBaseMat;
        public Material leafMat, needleMat, bushLeafMat, grassMat;
        public readonly Dictionary<ObjType, Material> barkMats = new Dictionary<ObjType, Material>();
        public GameObject ghost;
        public bool ghostValid;
        public string ghostId;

        private readonly RimbaGame g;
        private readonly Dictionary<string, Mesh> objMeshCache = new Dictionary<string, Mesh>();
        private readonly Dictionary<string, Material> dropMatCache = new Dictionary<string, Material>();
        private readonly List<WorldObject> shaking = new List<WorldObject>();
        private readonly Light[] pointLights = new Light[3];
        private ParticleSystem emberPS, smokePS;
        private ParticleSystem.EmitParams emitP;

        // Placement grid conforming to terrain
        private GameObject gridGo, fpGo;
        private Mesh gridMesh, fpMesh;
        private Material gridMat, fpMat;
        private readonly Vector3[] gridVerts = new Vector3[2 * 9 * 8 * 2];
        private readonly Vector3[] fpVerts = new Vector3[49];
        private string lastGridKey = "";
        private Mesh quadMesh;

        private struct LightCand { public Vector3 pos; public float intensity, distSq; }
        private readonly List<LightCand> lightCands = new List<LightCand>(16);

        public World(RimbaGame game) { g = game; }

        public void Init()
        {
            RimbaTextures.Ensure();
            root = new GameObject("World");
            root.transform.SetParent(g.transform, false);

            terrainMat = RimbaMaterials.Load("RimbaTerrain", "Rimba/Terrain");
            terrainMat.SetTexture("_GrassTex", RimbaTextures.Grass);
            terrainMat.SetTexture("_RockTex", RimbaTextures.Rock);
            terrainMat.SetTexture("_SandTex", RimbaTextures.Sand);
            terrainMat.SetTexture("_SnowTex", RimbaTextures.Snow);
            terrainMat.SetTexture("_MacroTex", RimbaTextures.Macro);
            terrainMat.SetTexture("_WaterTex", RimbaTextures.Water);

            objectMat = RimbaMaterials.Load("RimbaVertexColor", "Rimba/VertexColor");
            objectMat.enableInstancing = true;

            hullMat = RimbaMaterials.Load("RimbaVertexColor", "Rimba/VertexColor");
            hullMat.mainTexture = RimbaTextures.Plank;

            ghostMat = RimbaMaterials.Load("RimbaGhost", "Rimba/Ghost");
            flameBaseMat = RimbaMaterials.Load("RimbaFlame", "Rimba/Flame");

            barkMats[ObjType.Tree] = MakeBarkMat(RimbaTextures.BarkTree);
            barkMats[ObjType.Birch] = MakeBarkMat(RimbaTextures.BarkBirch);
            barkMats[ObjType.AutumnTree] = MakeBarkMat(RimbaTextures.BarkAutumn);
            barkMats[ObjType.Pine] = MakeBarkMat(RimbaTextures.BarkPine);

            leafMat = MakeFoliageMat(RimbaTextures.Leaf, 6f, 0.45f);
            needleMat = MakeFoliageMat(RimbaTextures.Needle, 7f, 0.45f);
            bushLeafMat = MakeFoliageMat(RimbaTextures.BushLeaf, 1.4f, 0.45f);
            grassMat = MakeFoliageMat(Texture2D.whiteTexture, 1.3f, 0.1f);

            BuildGridVisuals();
            BuildDropQuad();
            BuildPointLights();
            BuildFireParticles();
        }

        private static Material MakeBarkMat(Texture2D tex)
        {
            Material m = RimbaMaterials.Load("RimbaVertexColor", "Rimba/VertexColor");
            m.mainTexture = tex;
            m.mainTextureScale = new Vector2(2f, 2f);
            m.enableInstancing = true;
            return m;
        }

        private static Material MakeFoliageMat(Texture2D tex, float swayH, float cutoff)
        {
            Material m = RimbaMaterials.Load("RimbaFoliage", "Rimba/Foliage");
            m.mainTexture = tex;
            m.SetFloat("_SwayHeight", swayH);
            m.SetFloat("_Cutoff", cutoff);
            m.enableInstancing = true;
            return m;
        }

        private void BuildDropQuad()
        {
            quadMesh = new Mesh();
            quadMesh.vertices = new[] { new Vector3(-0.31f, -0.31f, 0), new Vector3(0.31f, -0.31f, 0), new Vector3(0.31f, 0.31f, 0), new Vector3(-0.31f, 0.31f, 0) };
            quadMesh.uv = new[] { Vector2.zero, Vector2.right, Vector2.one, Vector2.up };
            quadMesh.triangles = new[] { 0, 2, 1, 0, 3, 2 };
        }

        private void BuildPointLights()
        {
            for (int i = 0; i < 3; i++)
            {
                GameObject lgo = new GameObject("CampPointLight" + i);
                lgo.transform.SetParent(root.transform, false);
                Light l = lgo.AddComponent<Light>();
                l.type = LightType.Point;
                l.color = RM.Hex(0xff9a40);
                l.range = 16f;
                l.intensity = 0f;
                l.enabled = false;
                pointLights[i] = l;
            }
        }

        private void BuildFireParticles()
        {
            GameObject eg = new GameObject("FireEmbers");
            eg.transform.SetParent(root.transform, false);
            emberPS = eg.AddComponent<ParticleSystem>();
            var em = emberPS.main;
            em.playOnAwake = false; em.loop = false;
            em.simulationSpace = ParticleSystemSimulationSpace.World;
            em.maxParticles = 120;
            em.gravityModifier = -0.15f;
            emberPS.emission.enabled = false;
            var eRen = eg.GetComponent<ParticleSystemRenderer>();
            Material eMat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            eMat.mainTexture = RimbaTextures.CircleSoft;
            eMat.color = new Color(1f, 0.55f, 0.12f, 0.9f);
            eRen.sharedMaterial = eMat;

            GameObject sg = new GameObject("FireSmoke");
            sg.transform.SetParent(root.transform, false);
            smokePS = sg.AddComponent<ParticleSystem>();
            var sm = smokePS.main;
            sm.playOnAwake = false; sm.loop = false;
            sm.simulationSpace = ParticleSystemSimulationSpace.World;
            sm.maxParticles = 60;
            sm.gravityModifier = -0.04f;
            smokePS.emission.enabled = false;
            var sRen = sg.GetComponent<ParticleSystemRenderer>();
            Material sMat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            sMat.mainTexture = RimbaTextures.CircleSoft;
            sMat.color = new Color(0.55f, 0.54f, 0.52f, 0.25f);
            sRen.sharedMaterial = sMat;
        }

        private void BuildGridVisuals()
        {
            gridMat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            gridMat.color = new Color(1f, 1f, 1f, 0.32f);
            gridGo = new GameObject("PlacementGrid");
            gridGo.transform.SetParent(root.transform, false);
            gridMesh = new Mesh();
            gridMesh.MarkDynamic();
            int[] gIdx = new int[gridVerts.Length];
            for (int i = 0; i < gIdx.Length; i++) gIdx[i] = i;
            gridMesh.vertices = gridVerts;
            gridMesh.SetIndices(gIdx, MeshTopology.Lines, 0);
            gridMesh.bounds = new Bounds(Vector3.zero, Vector3.one * 2000f);
            gridGo.AddComponent<MeshFilter>().sharedMesh = gridMesh;
            MeshRenderer gmr = gridGo.AddComponent<MeshRenderer>();
            gmr.sharedMaterial = gridMat;
            gmr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            gridGo.SetActive(false);

            fpMat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
            fpMat.color = new Color(0.27f, 1f, 0.4f, 0.36f);
            fpGo = new GameObject("PlacementFootprint");
            fpGo.transform.SetParent(root.transform, false);
            fpMesh = new Mesh();
            fpMesh.MarkDynamic();
            int[] fTris = new int[6 * 6 * 6];
            int ti = 0;
            for (int j = 0; j < 6; j++)
                for (int i = 0; i < 6; i++)
                {
                    int a = j * 7 + i, b = a + 1, c = a + 7, d = c + 1;
                    fTris[ti++] = a; fTris[ti++] = c; fTris[ti++] = b;
                    fTris[ti++] = b; fTris[ti++] = c; fTris[ti++] = d;
                }
            fpMesh.vertices = fpVerts;
            fpMesh.triangles = fTris;
            fpMesh.bounds = new Bounds(Vector3.zero, Vector3.one * 2000f);
            fpGo.AddComponent<MeshFilter>().sharedMesh = fpMesh;
            MeshRenderer fmr = fpGo.AddComponent<MeshRenderer>();
            fmr.sharedMaterial = fpMat;
            fmr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            fpGo.SetActive(false);
        }

        public void Clear()
        {
            foreach (var c in chunks.Values)
            {
                if (c.terrain != null) Object.Destroy(c.terrain);
                for (int i = 0; i < c.objs.Count; i++) if (c.objs[i].go != null) Object.Destroy(c.objs[i].go);
            }
            chunks.Clear();
            removed.Clear();
            shaking.Clear();
            foreach (var p in placed) if (p.go != null) Object.Destroy(p.go);
            placed.Clear();
            foreach (var d in drops) if (d.go != null) Object.Destroy(d.go);
            drops.Clear();
            if (ghost != null) { Object.Destroy(ghost); ghost = null; }
            if (gridGo != null) gridGo.SetActive(false);
            if (fpGo != null) fpGo.SetActive(false);
            lastGridKey = "";
            for (int i = 0; i < 3; i++) if (pointLights[i] != null) pointLights[i].enabled = false;
        }

        public int Radius
        {
            get
            {
                int v = Mathf.RoundToInt(g.Settings != null ? g.Settings.view : 1f);
                return v <= 0 ? 1 : v == 1 ? 2 : 3;
            }
        }

        public void RebuildAllChunks()
        {
            foreach (var c in chunks.Values)
            {
                if (c.terrain != null) Object.Destroy(c.terrain);
                for (int i = 0; i < c.objs.Count; i++) if (c.objs[i].go != null) Object.Destroy(c.objs[i].go);
            }
            chunks.Clear();
            shaking.Clear();
            UpdateChunks(true);
        }

        public void UpdateChunks(bool all)
        {
            int pc = Mathf.FloorToInt(g.PlayerPos.x / CS), pz = Mathf.FloorToInt(g.PlayerPos.z / CS);
            int built = 0;
            int R = Radius;
            for (int d = 0; d <= R; d++)
                for (int i = -d; i <= d; i++)
                    for (int j = -d; j <= d; j++)
                    {
                        if (Mathf.Max(Mathf.Abs(i), Mathf.Abs(j)) != d) continue;
                        string k = (pc + i) + "," + (pz + j);
                        if (!chunks.ContainsKey(k) && (all || built == 0)) { MakeChunk(pc + i, pz + j); built++; }
                    }
            List<string> kill = null;
            foreach (var kv in chunks)
            {
                int comma = kv.Key.IndexOf(',');
                int x = int.Parse(kv.Key.Substring(0, comma));
                int z = int.Parse(kv.Key.Substring(comma + 1));
                if (Mathf.Max(Mathf.Abs(x - pc), Mathf.Abs(z - pz)) > R + 1)
                {
                    if (kill == null) kill = new List<string>();
                    kill.Add(kv.Key);
                }
            }
            if (kill != null)
            {
                for (int i = 0; i < kill.Count; i++)
                {
                    Chunk ch = chunks[kill[i]];
                    Object.Destroy(ch.terrain);
                    for (int o = 0; o < ch.objs.Count; o++) Object.Destroy(ch.objs[o].go);
                    chunks.Remove(kill[i]);
                }
            }
        }

        private void MakeChunk(int cx, int cz)
        {
            GameObject terrain = new GameObject("Chunk " + cx + "," + cz);
            terrain.transform.SetParent(root.transform, false);
            terrain.transform.position = new Vector3(cx * CS + CS * 0.5f, 0f, cz * CS + CS * 0.5f);
            Mesh mesh = TerrainMesh(cx, cz);
            terrain.AddComponent<MeshFilter>().sharedMesh = mesh;
            MeshRenderer mr = terrain.AddComponent<MeshRenderer>();
            mr.sharedMaterial = terrainMat;
            mr.receiveShadows = g.Shadows;
            mr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;

            Chunk ch = new Chunk { cx = cx, cz = cz, terrain = terrain };
            for (int i = 0; i < 28; i++)
            {
                float x = cx * CS + RM.Hs(cx * 31 + i, cz, unchecked((int)g.Seed) + 50) * CS;
                float z = cz * CS + RM.Hs(cx, cz * 31 + i, unchecked((int)g.Seed) + 51) * CS;
                string key = cx + "," + cz + "," + i;
                if (removed.Contains(key)) continue;
                WorldInfo f = WorldGen.Info(x, z, g.Seed);
                if (f.h < 0.7f) continue;
                ObjType? ty = GameData.Pick(f.b, RM.Hs(i, cx * 7 + cz * 13, unchecked((int)g.Seed) + 52));
                if (!ty.HasValue) continue;
                ObjDef def = GameData.Objects[ty.Value];
                int variant = Mathf.FloorToInt(RM.Hs(i, cx * 5 + cz, unchecked((int)g.Seed) + 55) * def.variantCount);

                GameObject go = new GameObject(def.type.ToString());
                go.transform.SetParent(root.transform, false);
                string mk = ty.Value + "_" + variant;
                Mesh objmesh;
                if (!objMeshCache.TryGetValue(mk, out objmesh))
                {
                    objmesh = MakeObjectMesh(ty.Value, variant, g.Seed);
                    objMeshCache[mk] = objmesh;
                }
                go.AddComponent<MeshFilter>().sharedMesh = objmesh;
                MeshRenderer mren = go.AddComponent<MeshRenderer>();
                AssignObjectMaterials(ty.Value, objmesh, mren);
                mren.castShadows = g.Shadows && ty.Value != ObjType.Grass;
                mren.receiveShadows = g.Shadows;

                float sc = 0.8f + RM.Hs(i, cx + cz, unchecked((int)g.Seed) + 53) * 0.5f;
                go.transform.localScale = Vector3.one * sc;
                go.transform.position = new Vector3(x, f.h, z);
                go.transform.rotation = Quaternion.Euler(0f, RM.Hs(i, cz, unchecked((int)g.Seed) + 54) * 360f, 0f);
                ch.objs.Add(new WorldObject
                {
                    key = key, type = ty.Value, x = x, z = z, y = f.h,
                    hp = def.hp, radius = def.radius * sc, scale = sc,
                    top = f.h + (def.tree ? 99f : def.height) * sc, go = go
                });
            }
            chunks[cx + "," + cz] = ch;
        }

        private void AssignObjectMaterials(ObjType ty, Mesh mesh, MeshRenderer mr)
        {
            if (mesh.subMeshCount > 1)
            {
                Material bark = barkMats.ContainsKey(ty) ? barkMats[ty] : barkMats[ObjType.Tree];
                Material fol = ty == ObjType.Pine ? needleMat : ty == ObjType.Bush ? bushLeafMat : ty == ObjType.Grass ? grassMat : leafMat;
                mr.sharedMaterials = new[] { bark, fol };
            }
            else
            {
                mr.sharedMaterial = ty == ObjType.Grass ? grassMat : objectMat;
            }
        }

        private Mesh TerrainMesh(int cx, int cz)
        {
            const int N = 16;
            Mesh mesh = new Mesh();
            int vc = (N + 1) * (N + 1);
            var verts = new Vector3[vc];
            var norms = new Vector3[vc];
            var cols = new Color[vc];
            var uv0 = new Vector2[vc];
            var uv1 = new Vector2[vc];
            var uv2 = new Vector2[vc];
            var tris = new int[N * N * 6];
            bool smoothNrm = g.Gfx >= 2;
            bool useTex = g.Gfx >= 1;
            float ox = cx * CS + CS * 0.5f;
            float oz = cz * CS + CS * 0.5f;

            for (int j = 0; j <= N; j++)
                for (int i = 0; i <= N; i++)
                {
                    int idx = j * (N + 1) + i;
                    float lx = (i / (float)N - 0.5f) * CS;
                    float lz = (j / (float)N - 0.5f) * CS;
                    float wx = lx + ox, wz = lz + oz;
                    WorldInfo f = WorldGen.Info(wx, wz, g.Seed);
                    verts[idx] = new Vector3(lx, Mathf.Max(f.h, -3f), lz);
                    if (smoothNrm)
                    {
                        float hx = WorldGen.H(wx + 1f, wz, g.Seed);
                        float hz = WorldGen.H(wx, wz + 1f, g.Seed);
                        norms[idx] = new Vector3(f.h - hx, 1f, f.h - hz).normalized;
                    }
                    float v = 0.92f + RM.Hs(wx * 3f, wz * 3f, 7) * 0.16f;
                    if (useTex)
                    {
                        Biome b = f.h > 16f ? Biome.Snow : f.b;
                        float sn = b == Biome.Mountain ? RM.Clamp01((f.h - 11f) / 6f) : 0f;
                        Vector3 tint = WorldGen.BiomeTint(b);
                        cols[idx] = new Color(tint.x * v, tint.y * v, tint.z * v, 1f);
                        float wG = 0f, wR = 0f, wS = 0f, wN = 0f;
                        if (b == Biome.Grassland || b == Biome.Forest || b == Biome.Autumn) wG = 1f;
                        else if (b == Biome.Mountain) { wR = 1f - sn; wN = sn; }
                        else if (b == Biome.Snow) wN = 1f;
                        else wS = 1f;
                        uv1[idx] = new Vector2(wG, wR);
                        uv2[idx] = new Vector2(wS, wN);
                    }
                    else
                    {
                        Color bc = f.h < -0.3f ? RM.Hex(0xc2b280) : f.h > 16f ? Color.white : WorldGen.BiomeColor(f.b);
                        cols[idx] = new Color(bc.r * v, bc.g * v, bc.b * v, 1f);
                    }
                    uv0[idx] = new Vector2(wx, wz);
                }

            int ti = 0;
            for (int j = 0; j < N; j++)
                for (int i = 0; i < N; i++)
                {
                    int a = j * (N + 1) + i, b = a + 1, c = a + N + 1, d = c + 1;
                    tris[ti++] = a; tris[ti++] = c; tris[ti++] = b;
                    tris[ti++] = b; tris[ti++] = c; tris[ti++] = d;
                }
            mesh.vertices = verts;
            mesh.colors = cols;
            mesh.uv = uv0;
            mesh.uv2 = uv1;
            mesh.uv3 = uv2;
            mesh.triangles = tris;
            if (smoothNrm) mesh.normals = norms;
            else mesh.RecalculateNormals();
            mesh.RecalculateBounds();
            return mesh;
        }

        private Mesh MakeObjectMesh(ObjType t, int variant, uint seed)
        {
            switch (t)
            {
                case ObjType.Tree:
                case ObjType.Birch:
                case ObjType.AutumnTree:
                case ObjType.Pine:
                    return ObjectMeshes.Tree(t, variant, seed);
                case ObjType.Cactus: return ObjectMeshes.Cactus(variant, seed);
                case ObjType.Rock: return ObjectMeshes.Rock(false, seed + (uint)variant * 11);
                case ObjType.Ore: return ObjectMeshes.Rock(true, seed + (uint)variant * 11);
                case ObjType.Bush: return ObjectMeshes.Bush(seed + (uint)variant * 13);
                default: return ObjectMeshes.Grass(variant, seed);
            }
        }

        public float H(float x, float z) { return WorldGen.H(x, z, g.Seed); }

        public bool CanOccupy(float x, float z, float y)
        {
            foreach (var ch in chunks.Values)
                for (int i = 0; i < ch.objs.Count; i++)
                {
                    WorldObject o = ch.objs[i];
                    if (o.radius <= 0f || o.top <= y + 0.45f) continue;
                    float dx = o.x - x, dz = o.z - z;
                    float d = Mathf.Sqrt(dx * dx + dz * dz);
                    if (d < o.radius + 0.35f)
                    {
                        float dp = Mathf.Sqrt((o.x - g.PlayerPos.x) * (o.x - g.PlayerPos.x) + (o.z - g.PlayerPos.z) * (o.z - g.PlayerPos.z));
                        if (d < dp + 0.001f) return false;
                    }
                }
            return true;
        }

        public float Ground(float x, float z, float y)
        {
            float b = H(x, z);
            foreach (var ch in chunks.Values)
                for (int i = 0; i < ch.objs.Count; i++)
                {
                    WorldObject o = ch.objs[i];
                    if (o.radius <= 0f || o.top > y + 0.45f || o.top <= b) continue;
                    float dx = o.x - x, dz = o.z - z;
                    if (dx * dx + dz * dz < o.radius * o.radius * 0.81f) b = o.top;
                }
            float deck = BoatDeck(x, z);
            if (deck > -1e8f && deck <= y + 1.75f && deck > b) b = deck;
            return b;
        }

        private float BeamAt(float lz)
        {
            float u = (lz + 3.4f) / 8f;
            if (u < 0f || u > 1f) return 0f;
            float t = (u - 0.55f) / 0.45f;
            return u < 0.55f ? 1.3f * (0.82f + 0.18f * Mathf.Min(1f, u / 0.12f)) : 1.3f * Mathf.Pow(Mathf.Max(0f, 1f - t * t), 0.55f);
        }

        public float BoatDeck(float x, float z)
        {
            float r = -1e9f;
            for (int i = 0; i < placed.Count; i++)
            {
                Placed p = placed[i];
                if (p.id != "perahu" || p == g.Boat) continue;
                float dx = x - p.x, dz = z - p.z;
                if (dx * dx + dz * dz > 36f) continue;
                float s = Mathf.Sin(p.ry), c = Mathf.Cos(p.ry);
                float lz = dx * s + dz * c, lx = dx * c - dz * s;
                if (lz < -3.2f || lz > 4.2f || Mathf.Abs(lx) > BeamAt(lz) * 0.85f) continue;
                float u = (lz + 3.4f) / 8f;
                float ky = u > 0.5f ? 0.85f * Mathf.Pow((u - 0.5f) / 0.5f, 2.2f) : 0f;
                float qp = p.bs != null ? p.bs.pitch : 0f, qr = p.bs != null ? p.bs.roll : 0f;
                float y = p.go.transform.position.y + Mathf.Max(0.55f, ky + 0.02f) - lz * Mathf.Sin(qp) + lx * Mathf.Sin(qr);
                if (r < -1e8f || y > r) r = y;
            }
            return r;
        }

        public WorldObject FindTarget(Vector3 pos, Vector2 forward)
        {
            WorldObject best = null;
            float bd = 9f;
            foreach (var ch in chunks.Values)
                for (int i = 0; i < ch.objs.Count; i++)
                {
                    WorldObject o = ch.objs[i];
                    float dx = o.x - pos.x, dz = o.z - pos.z;
                    float d = Mathf.Sqrt(dx * dx + dz * dz);
                    if (d >= 3.2f) continue;
                    float dot = d < 1.3f ? 1f : (dx * forward.x + dz * forward.y) / d;
                    if (dot <= 0.35f || d >= bd) continue;
                    best = o; bd = d;
                }
            return best;
        }

        public void HitObject(WorldObject o, int damage)
        {
            o.hp -= damage;
            o.shakeRot = 0.15f * Mathf.Rad2Deg;
            if (!shaking.Contains(o)) shaking.Add(o);
            if (o.hp > 0) return;
            removed.Add(o.key);
            shaking.Remove(o);
            foreach (var ch in chunks.Values)
                if (ch.objs.Remove(o)) break;
            ObjDef def = GameData.Objects[o.type];
            if (def.tree) g.StartTreeFall(o, def);
            else
            {
                Object.Destroy(o.go);
                PopDrops(o.x, H(o.x, o.z) + 0.8f, o.z, def, 0.35f);
            }
        }

        public void SpawnDrop(string id, int n, Vector3 pos, Vector3 vel, float pickupDelay = 0.5f)
        {
            if (n <= 0 || !GameData.Items.ContainsKey(id)) return;
            if (drops.Count >= 120)
            {
                Drop old = drops[0]; drops.RemoveAt(0); Object.Destroy(old.go);
            }
            GameObject go = new GameObject("Drop " + id);
            go.transform.SetParent(root.transform, false);
            go.transform.position = pos;
            go.AddComponent<MeshFilter>().sharedMesh = quadMesh;
            Material mat;
            if (!dropMatCache.TryGetValue(id, out mat))
            {
                mat = RimbaMaterials.Load("RimbaUnlit", "Rimba/Unlit");
                mat.mainTexture = RimbaIcons.GetTexture(id);
                mat.color = Color.white;
                dropMatCache[id] = mat;
            }
            MeshRenderer mr = go.AddComponent<MeshRenderer>();
            mr.sharedMaterial = mat;
            mr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            drops.Add(new Drop { id = id, n = n, pos = pos, vel = vel, age = 0f, pd = pickupDelay, ph = Random.value * RM.TAU, go = go });
        }

        public void PopDrops(float x, float y, float z, ObjDef def, float pd)
        {
            for (int i = 0; i < def.dropIds.Length; i++)
            {
                string id = def.dropIds[i];
                if (i == 1 && def.type == ObjType.Ore)
                {
                    float a2 = Random.value * RM.TAU, s2 = 1f + Random.value * 1.8f;
                    SpawnDrop(id, 1, new Vector3(x, y, z), new Vector3(Mathf.Cos(a2) * s2, 4f + Random.value * 2.2f, Mathf.Sin(a2) * s2), pd);
                    continue;
                }
                int n = def.dropRange.x + Mathf.FloorToInt(Random.value * (def.dropRange.y - def.dropRange.x + 1));
                float a = Random.value * RM.TAU, s = 1f + Random.value * 1.8f;
                SpawnDrop(id, n, new Vector3(x, y, z), new Vector3(Mathf.Cos(a) * s, 4f + Random.value * 2.2f, Mathf.Sin(a) * s), pd);
            }
        }

        public void StepDrops(float dt)
        {
            Vector3 camForward = g.Cam != null ? g.Cam.transform.forward : Vector3.forward;
            Quaternion billRot = Quaternion.LookRotation(camForward, Vector3.up);
            float now = Time.time;

            for (int i = drops.Count - 1; i >= 0; i--)
            {
                Drop d = drops[i];
                d.age += dt;
                if (d.age > 900f) { Object.Destroy(d.go); drops.RemoveAt(i); continue; }
                float gh = H(d.pos.x, d.pos.z);
                bool water = gh < -0.35f;
                bool heavy = GameData.IsHeavy(d.id);
                bool rest = false;
                d.vel.y -= 18f * dt;
                if (water && !heavy)
                {
                    float sf = -0.3f + Mathf.Sin(now * 1.43f + d.ph) * 0.03f;
                    if (d.pos.y <= sf && d.vel.y <= 0f)
                    {
                        d.pos.y = sf; d.vel.y = 0f;
                        d.vel.x += (Mathf.Sin(d.ph + d.age * 0.12f) * 0.35f - d.vel.x) * Mathf.Min(1f, dt * 0.8f);
                        d.vel.z += (Mathf.Cos(d.ph * 1.7f + d.age * 0.1f) * 0.35f + 0.25f - d.vel.z) * Mathf.Min(1f, dt * 0.8f);
                        rest = true;
                    }
                }
                else
                {
                    float fy = gh + 0.16f;
                    if (d.pos.y <= fy && d.vel.y <= 0f)
                    {
                        d.pos.y = fy;
                        if (d.vel.y < -1.6f) { d.vel.y = -d.vel.y * 0.38f; d.vel.x *= 0.65f; d.vel.z *= 0.65f; }
                        else { d.vel.y = 0f; float f = Mathf.Max(0f, 1f - dt * 7f); d.vel.x *= f; d.vel.z *= f; rest = true; }
                    }
                }
                d.pos += d.vel * dt;
                d.go.transform.position = d.pos + Vector3.up * (0.22f + (rest ? Mathf.Sin(now * 2f + d.ph) * 0.04f : 0f));
                d.go.transform.rotation = billRot;

                if (d.age > d.pd && g.Started && !g.Busy && g.PlayerHp > 0f)
                {
                    float dx = g.PlayerPos.x - d.pos.x, dz = g.PlayerPos.z - d.pos.z, dy = g.PlayerPos.y + 0.8f - d.pos.y;
                    float dd = Mathf.Sqrt(dx * dx + dz * dz);
                    if (dd < 2.8f && Mathf.Abs(dy) < 2.6f)
                    {
                        int room = g.Inv.FreeRoom(d.id);
                        if (room <= 0) { if (!d.fullNotified && dd < 1.6f) { d.fullNotified = true; g.Feed("Tas penuh"); } }
                        else if (dd < 1.15f)
                        {
                            int take = Mathf.Min(d.n, room);
                            g.Inv.Add(d.id, take); d.n -= take; g.Sfx("pick");
                            if (d.n <= 0) { Object.Destroy(d.go); drops.RemoveAt(i); continue; }
                        }
                        else if (d.age > 0.9f)
                        {
                            float f = Mathf.Min(1f, dt * 7f);
                            d.pos.x += dx * f; d.pos.z += dz * f; d.pos.y += dy * f * 0.6f;
                            d.vel.y = Mathf.Max(d.vel.y, 0f);
                        }
                    }
                }
            }
        }

        // ---- Placement ---------------------------------------------------
        public static float Footprint(string id) { return id == "tenda" ? 5f : 1f; }

        public float PlY(string id, float x, float z)
        {
            if (id == "perahu") return -0.9f;
            if (id == "tenda")
            {
                float mn = 1e9f;
                float[,] pts = { { 0, 0 }, { -1.9f, -1.9f }, { 1.9f, -1.9f }, { -1.9f, 1.9f }, { 1.9f, 1.9f } };
                for (int i = 0; i < 5; i++) mn = Mathf.Min(mn, H(x + pts[i, 0], z + pts[i, 1]));
                return Mathf.Max(0f, mn) - 0.03f;
            }
            return Mathf.Max(0f, H(x, z));
        }

        public bool ValidPlacement(float x, float z, string id, float ry)
        {
            if (id == "perahu")
            {
                float sy = Mathf.Sin(ry), cy = Mathf.Cos(ry);
                float[] along = { -3.6f, -1.8f, 0f, 1.8f, 3.6f, 4.8f };
                for (int i = 0; i < along.Length; i++) if (H(x + sy * along[i], z + cy * along[i]) > -0.5f) return false;
                float[] side = { -1.4f, 1.4f };
                for (int i = 0; i < side.Length; i++) if (H(x + cy * side[i], z - sy * side[i]) > -0.5f) return false;
                for (int i = 0; i < placed.Count; i++)
                    if ((placed[i].x - x) * (placed[i].x - x) + (placed[i].z - z) * (placed[i].z - z) < 64f) return false;
                return true;
            }
            float n = Footprint(id), hw = n * 0.5f * 0.9f;
            float[,] pts = { { 0, 0 }, { -hw, -hw }, { hw, -hw }, { -hw, hw }, { hw, hw } };
            float min = 1e9f, max = -1e9f;
            for (int i = 0; i < 5; i++)
            {
                float h = H(x + pts[i, 0], z + pts[i, 1]);
                if (h < 0.5f) return false;
                min = Mathf.Min(min, h); max = Mathf.Max(max, h);
            }
            if (max - min > (id == "tenda" ? 1.2f : 0.55f)) return false;
            float r = id == "tenda" ? 2.9f : 0.6f;
            foreach (var ch in chunks.Values)
                for (int i = 0; i < ch.objs.Count; i++)
                {
                    WorldObject o = ch.objs[i];
                    if ((o.x - x) * (o.x - x) + (o.z - z) * (o.z - z) < (r + o.radius) * (r + o.radius)) return false;
                }
            for (int i = 0; i < placed.Count; i++)
            {
                Placed p = placed[i];
                if (p.id == "perahu") continue;
                float mm = (Footprint(p.id) + n) * 0.5f - 0.02f;
                if (Mathf.Abs(p.x - x) < mm && Mathf.Abs(p.z - z) < mm) return false;
            }
            return true;
        }

        public void SetGhost(string id)
        {
            if (ghost != null) { Object.Destroy(ghost); ghost = null; }
            ghostId = id;
            bool isPut = id != null && GameData.Items.ContainsKey(id) && GameData.Items[id].kind == ItemKind.Put;
            bool showGrid = isPut && id != "perahu";
            if (gridGo != null) gridGo.SetActive(showGrid);
            if (fpGo != null) fpGo.SetActive(showGrid);
            lastGridKey = "";
            ghostValid = false;
            if (!isPut) return;

            Placed dummy;
            ghost = MakePlacedModel(id, true, out dummy);
            ghost.transform.SetParent(root.transform, false);
        }

        private float GridY(float x, float z) { return Mathf.Max(H(x, z), 0f) + 0.06f; }

        private void UpdateGrid(float x, float z, float n, bool ok, string id)
        {
            fpMat.color = ok ? new Color(0.27f, 1f, 0.4f, 0.36f) : new Color(1f, 0.27f, 0.27f, 0.36f);
            string k = id + "|" + x.ToString("0.0") + "|" + z.ToString("0.0") + "|" + ok;
            if (k == lastGridKey) return;
            lastGridKey = k;

            int ox = Mathf.FloorToInt(x) - 4, oz = Mathf.FloorToInt(z) - 4;
            int q = 0;
            for (int j = 0; j < 9; j++)
                for (int i = 0; i < 8; i++)
                {
                    int a = ox + i, b = oz + j;
                    gridVerts[q++] = new Vector3(a, GridY(a, b), b);
                    gridVerts[q++] = new Vector3(a + 1, GridY(a + 1, b), b);
                }
            for (int i = 0; i < 9; i++)
                for (int j = 0; j < 8; j++)
                {
                    int a = ox + i, b = oz + j;
                    gridVerts[q++] = new Vector3(a, GridY(a, b), b);
                    gridVerts[q++] = new Vector3(a, GridY(a, b + 1), b + 1);
                }
            gridMesh.vertices = gridVerts;

            float half = n * 0.5f;
            for (int j = 0; j <= 6; j++)
                for (int i = 0; i <= 6; i++)
                {
                    float wx = x + (i / 6f - 0.5f) * 2f * half;
                    float wz = z + (j / 6f - 0.5f) * 2f * half;
                    fpVerts[j * 7 + i] = new Vector3(wx, GridY(wx, wz) + 0.02f, wz);
                }
            fpMesh.vertices = fpVerts;
        }

        public void UpdateGhost(Vector3 pos, Vector2 forward, float ry)
        {
            if (ghost == null) return;
            float gx, gz, gy, gry;
            if (ghostId == "perahu")
            {
                gx = pos.x + forward.x * 5.8f; gz = pos.z + forward.y * 5.8f; gy = -0.9f; gry = ry;
                ghostValid = ValidPlacement(gx, gz, ghostId, gry);
            }
            else
            {
                float dd = ghostId == "tenda" ? 4.8f : 2.2f;
                gx = Mathf.Floor(pos.x + forward.x * dd) + 0.5f;
                gz = Mathf.Floor(pos.z + forward.y * dd) + 0.5f;
                gy = PlY(ghostId, gx, gz);
                float q = Mathf.PI * 0.5f;
                gry = Mathf.Round((ghostId == "tenda" ? ry + Mathf.PI : ry) / q) * q;
                ghostValid = ValidPlacement(gx, gz, ghostId, gry);
                UpdateGrid(gx, gz, Footprint(ghostId), ghostValid, ghostId);
            }
            ghost.transform.position = new Vector3(gx, gy, gz);
            ghost.transform.rotation = Quaternion.Euler(0f, gry * Mathf.Rad2Deg, 0f);
            ghostMat.color = ghostValid ? new Color(0.3f, 1f, 0.4f, 0.5f) : new Color(1f, 0.3f, 0.3f, 0.5f);
        }

        public GameObject MakePlacedModel(string id, bool isGhost, out Placed info)
        {
            info = new Placed { id = id, fuel = 1f };
            Material mUse = isGhost ? ghostMat : objectMat;
            Material hUse = isGhost ? ghostMat : hullMat;
            GameObject go;

            if (id == "perahu")
            {
                Transform wheel;
                go = PlacedMeshes.BuildBoat(hUse, mUse, out wheel);
                info.boatWheel = wheel;
            }
            else if (id == "obor")
            {
                List<Material> fm;
                go = PlacedMeshes.BuildTorch(mUse, flameBaseMat, out fm);
                if (!isGhost) RegisterFlames(go, fm, info);
                else DisableFlames(go);
            }
            else if (id == "api")
            {
                List<Material> fm;
                go = PlacedMeshes.BuildFire(mUse, flameBaseMat, out fm);
                if (!isGhost) RegisterFlames(go, fm, info);
                else DisableFlames(go);
            }
            else
            {
                Renderer canvasR;
                go = PlacedMeshes.BuildTent(mUse, out canvasR);
                info.tentCanvas = canvasR;
                if (!isGhost && canvasR != null) canvasR.sharedMaterial = new Material(objectMat);
            }
            info.go = go;
            if (!isGhost)
            {
                foreach (MeshRenderer r in go.GetComponentsInChildren<MeshRenderer>())
                {
                    if (r.sharedMaterial != null && r.sharedMaterial.shader.name == "Rimba/Flame") continue;
                    r.castShadows = g.Shadows;
                    r.receiveShadows = g.Shadows;
                }
            }
            return go;
        }

        private static void RegisterFlames(GameObject go, List<Material> fm, Placed info)
        {
            info.flameMats.AddRange(fm);
            foreach (Transform t in go.GetComponentsInChildren<Transform>())
                if (t.name == "FlameStrip") info.flameObjs.Add(t.gameObject);
        }

        private static void DisableFlames(GameObject go)
        {
            foreach (Transform t in go.GetComponentsInChildren<Transform>())
                if (t.name == "FlameStrip") t.gameObject.SetActive(false);
        }

        private Material tentFadeMat;

        public void SetTentOpacity(Placed p, float alpha)
        {
            if (p == null || p.tentCanvas == null) return;
            if (alpha >= 0.99f)
            {
                p.tentCanvas.sharedMaterial = objectMat;
                return;
            }
            if (tentFadeMat == null) tentFadeMat = RimbaMaterials.Load("RimbaGhost", "Rimba/Ghost");
            tentFadeMat.color = new Color(0.65f, 0.68f, 0.50f, alpha);
            p.tentCanvas.sharedMaterial = tentFadeMat;
        }

        public Placed Place(string id, Vector3 pos, float ry, float fuel = 1f)
        {
            Placed p;
            GameObject go = MakePlacedModel(id, false, out p);
            go.transform.SetParent(root.transform, false);
            go.transform.position = pos;
            go.transform.rotation = Quaternion.Euler(0f, ry * Mathf.Rad2Deg, 0f);
            p.x = pos.x; p.z = pos.z; p.ry = ry; p.fuel = fuel;
            if (p.fuel <= 0f && (id == "api" || id == "obor")) p.isOut = true;
            placed.Add(p);
            return p;
        }

        public Placed NearFire(float x, float z, float max)
        {
            Placed best = null; float bd = max;
            for (int i = 0; i < placed.Count; i++)
            {
                Placed p = placed[i];
                if (p.id != "api") continue;
                float d = Mathf.Sqrt((p.x - x) * (p.x - x) + (p.z - z) * (p.z - z));
                if (d < bd) { best = p; bd = d; }
            }
            return best;
        }

        public bool TentNear(float x, float z)
        {
            for (int i = 0; i < placed.Count; i++)
            {
                Placed p = placed[i];
                if (p.id == "tenda" && (p.x - x) * (p.x - x) + (p.z - z) * (p.z - z) < 3.4f * 3.4f) return true;
            }
            return false;
        }

        public bool TentClose(float x, float z)
        {
            for (int i = 0; i < placed.Count; i++)
            {
                Placed p = placed[i];
                if (p.id == "tenda" && (p.x - x) * (p.x - x) + (p.z - z) * (p.z - z) < 1.8f * 1.8f) return true;
            }
            return false;
        }

        public bool TentCover(float x, float z)
        {
            for (int i = 0; i < placed.Count; i++)
            {
                Placed p = placed[i];
                if (p.id != "tenda") continue;
                float dx = x - p.x, dz = z - p.z;
                if (dx * dx + dz * dz > 9f) continue;
                float c = Mathf.Cos(p.ry), s = Mathf.Sin(p.ry);
                float lx = c * dx - s * dz, lz = s * dx + c * dz;
                if (Mathf.Abs(lx) < 1.35f && Mathf.Abs(lz) < 1.3f) return true;
            }
            return false;
        }

        public void FireStep(float dt, float rainX)
        {
            for (int i = 0; i < placed.Count; i++)
            {
                Placed p = placed[i];
                if (p.id != "api" && p.id != "obor") continue;
                float wx = rainX * (TentNear(p.x, p.z) ? 0.2f : 1f);
                bool near = (p.x - g.PlayerPos.x) * (p.x - g.PlayerPos.x) + (p.z - g.PlayerPos.z) * (p.z - g.PlayerPos.z) < 400f;
                if (p.id == "api")
                {
                    float ex = rainX * (TentClose(p.x, p.z) ? 0.3f : 1f);
                    p.dw = RM.Clamp(p.dw + (ex > 0.05f ? dt * ex / 26f : -dt / 45f), 0f, 1.2f);
                    if (!p.isOut)
                    {
                        p.fuel -= dt / 420f * (1f + 4f * ex) + dt / 90f * ex;
                        float lim = 0.55f + 0.45f * Mathf.Min(1f, p.fuel * 2f);
                        if (p.fuel <= 0f || p.dw >= lim)
                        {
                            bool wet = p.dw >= lim && ex > 0.05f;
                            p.fuel = 0f; p.isOut = true;
                            if ((p.x - g.PlayerPos.x) * (p.x - g.PlayerPos.x) + (p.z - g.PlayerPos.z) * (p.z - g.PlayerPos.z) < 196f)
                                g.Sfx("hiss");
                            if (near)
                                g.Feed(wet ? "Api unggun padam diguyur hujan. Nyalakan lagi dengan kayu" : "Api unggun padam. Nyalakan lagi dengan kayu");
                        }
                    }
                }
                else
                {
                    p.wt = RM.Clamp(p.wt + (wx > 0.55f ? dt : -dt * 0.5f), 0f, 20f);
                    if (!p.isOut && p.wt >= 15f) { p.isOut = true; if (near) g.Feed("Obor padam kehujanan"); }
                    else if (p.isOut && p.wt <= 0f) { p.isOut = false; if (near) g.Feed("Obor menyala lagi"); }
                }
            }
        }

        public float HeatNear(Vector3 pos, string held)
        {
            float h = 0f;
            for (int i = 0; i < placed.Count; i++)
            {
                Placed p = placed[i];
                float d = Mathf.Sqrt((p.x - pos.x) * (p.x - pos.x) + (p.z - pos.z) * (p.z - pos.z));
                if (p.id == "api" && !p.isOut && d < 7f) h += 16f * Mathf.Pow(1f - d / 7f, 1.2f);
                else if (p.id == "obor" && !p.isOut && d < 3f) h += 3f * (1f - d / 3f);
                else if (p.id == "tenda" && d < 3.6f) h += 4f;
            }
            if (held == "obor") h += 1.5f;
            return h;
        }

        public Placed NearBoat(Vector3 pos)
        {
            Placed b = null; float bd = 6.5f;
            for (int i = 0; i < placed.Count; i++)
            {
                Placed p = placed[i];
                if (p.id != "perahu") continue;
                float d = Mathf.Sqrt((p.x - pos.x) * (p.x - pos.x) + (p.z - pos.z) * (p.z - pos.z));
                if (d < bd) { b = p; bd = d; }
            }
            return b;
        }

        public void StepVisuals(float dt, float now)
        {
            // Sync shaders with fog/time/wind
            Color fc = RenderSettings.fogColor;
            float fn = RenderSettings.fogStartDistance, ff = RenderSettings.fogEndDistance;
            float dl = g.Weather.LightLevel;
            float windAmp = g.Gfx >= 3 ? 1f + 1.8f * g.Weather.wind : 0f;
            float wetDark = 1f - 0.3f * g.Weather.wg;

            terrainMat.SetColor("_Color", new Color(wetDark, wetDark, wetDark, 1f));
            terrainMat.SetFloat("_UseTextures", g.Gfx >= 1 ? 1f : 0f);
            terrainMat.SetFloat("_TimeVal", now);
            terrainMat.SetFloat("_DayLevel", dl);
            terrainMat.SetColor("_FogColor", fc);
            terrainMat.SetFloat("_FogNear", fn);
            terrainMat.SetFloat("_FogFar", ff);

            SyncFogMat(objectMat, fc, fn, ff);
            SyncFogMat(hullMat, fc, fn, ff);
            foreach (var bm in barkMats.Values) SyncFogMat(bm, fc, fn, ff);
            SyncFoliageMat(leafMat, fc, fn, ff, windAmp, now);
            SyncFoliageMat(needleMat, fc, fn, ff, windAmp * 0.8f, now);
            SyncFoliageMat(bushLeafMat, fc, fn, ff, windAmp * 0.7f, now);
            SyncFoliageMat(grassMat, fc, fn, ff, windAmp, now);

            // Hit shake recovery
            for (int i = shaking.Count - 1; i >= 0; i--)
            {
                WorldObject o = shaking[i];
                o.shakeRot *= 0.8f;
                if (o.go != null)
                {
                    Vector3 e = o.go.transform.eulerAngles;
                    o.go.transform.rotation = Quaternion.Euler(0f, e.y, o.shakeRot);
                }
                if (Mathf.Abs(o.shakeRot) < 0.5f)
                {
                    if (o.go != null) o.go.transform.rotation = Quaternion.Euler(0f, o.go.transform.eulerAngles.y, 0f);
                    shaking.RemoveAt(i);
                }
            }

            // Placed lights, flames, embers, and boat bobbing
            lightCands.Clear();
            float rainX = g.Weather.RainX();
            for (int i = 0; i < placed.Count; i++)
            {
                Placed p = placed[i];
                if (p.id == "perahu" && p != g.Boat) g.Boats.Pose(p, dt, false);

                float k = p.isOut ? 0f :
                    p.id == "api" ? (0.35f + 0.65f * Mathf.Min(1f, p.fuel * 3f)) * (1f - 0.5f * RM.Clamp01(p.dw)) :
                    p.id == "obor" ? 1f - 0.45f * rainX : 1f;

                if (p.flameObjs.Count > 0)
                {
                    bool vis = !p.isOut;
                    float fScale = 0.85f + 0.2f * Mathf.Sin(now * 14f + p.x);
                    if (p.id == "api") fScale *= (0.45f + 0.55f * Mathf.Min(1f, p.fuel * 3f)) * (1f - 0.45f * RM.Clamp01(p.dw));
                    for (int f = 0; f < p.flameObjs.Count; f++)
                    {
                        if (p.flameObjs[f].activeSelf != vis) p.flameObjs[f].SetActive(vis);
                        p.flameObjs[f].transform.localScale = Vector3.one * fScale;
                    }
                    for (int f = 0; f < p.flameMats.Count; f++)
                    {
                        p.flameMats[f].SetFloat("_TimeVal", now);
                        p.flameMats[f].SetFloat("_Intensity", vis ? 1f : 0f);
                    }
                    if (vis)
                    {
                        float dSq = (p.x - g.PlayerPos.x) * (p.x - g.PlayerPos.x) + (p.z - g.PlayerPos.z) * (p.z - g.PlayerPos.z);
                        if (dSq < 1600f)
                        {
                            float py = p.go.transform.position.y;
                            if (p.id == "api")
                            {
                                EmitEmbers(dt * 14f, p.x, py + 0.55f, p.z, 0.28f, 0.9f, 0.5f, 0.05f);
                                EmitSmoke(dt * 2f, p.x, py + 1.15f, p.z, 0.12f, 0.5f, 2.8f, 0.25f);
                            }
                            else EmitEmbers(dt * 3f, p.x, py + 1.15f, p.z, 0.08f, 0.8f, 0.4f, 0.05f);
                        }
                    }
                }

                if (k > 0.02f)
                {
                    float ly = p.go.transform.position.y + (p.id == "api" ? 1f : p.id == "perahu" ? 3.4f : p.id == "tenda" ? 2.2f : 1.5f);
                    float li = (p.id == "api" ? 2.2f : p.id == "perahu" ? 1.1f : p.id == "tenda" ? 1.9f : 1.4f) * k;
                    float dx = p.x - g.PlayerPos.x, dz = p.z - g.PlayerPos.z;
                    lightCands.Add(new LightCand { pos = new Vector3(p.x, ly, p.z), intensity = li, distSq = dx * dx + dz * dz });
                }
            }

            if (g.Inv.HeldId() == "obor")
            {
                Vector2 fw = g.Forward;
                float li = 1.4f * (1f - 0.55f * rainX);
                lightCands.Add(new LightCand { pos = new Vector3(g.PlayerPos.x + fw.x * 0.6f, g.PlayerPos.y + 1.6f, g.PlayerPos.z + fw.y * 0.6f), intensity = li, distSq = 0.5f });
            }

            lightCands.Sort((a, b) => a.distSq.CompareTo(b.distSq));
            for (int i = 0; i < 3; i++)
            {
                if (i < lightCands.Count)
                {
                    float flick = 0.82f + 0.1f * Mathf.Sin(now * 11f + i * 2.1f) + 0.06f * Mathf.Sin(now * 23.7f + i) + 0.04f * Mathf.Sin(now * 41f + i * 3.3f);
                    pointLights[i].enabled = true;
                    pointLights[i].transform.position = lightCands[i].pos;
                    pointLights[i].intensity = lightCands[i].intensity * flick;
                }
                else pointLights[i].enabled = false;
            }
        }

        private static void SyncFogMat(Material m, Color fc, float fn, float ff)
        {
            if (m == null) return;
            m.SetColor("_FogColor", fc);
            m.SetFloat("_FogNear", fn);
            m.SetFloat("_FogFar", ff);
        }

        private static void SyncFoliageMat(Material m, Color fc, float fn, float ff, float windAmp, float now)
        {
            if (m == null) return;
            SyncFogMat(m, fc, fn, ff);
            m.SetFloat("_WindAmp", windAmp);
            m.SetFloat("_WindTime", now);
        }

        private void EmitEmbers(float rate, float x, float y, float z, float sp, float vy, float life, float sz)
        {
            if (emberPS == null) return;
            int cnt = Mathf.FloorToInt(rate);
            if (Random.value < rate - cnt) cnt++;
            for (int i = 0; i < cnt; i++)
            {
                emitP.position = new Vector3(x + (Random.value - 0.5f) * sp, y, z + (Random.value - 0.5f) * sp);
                emitP.velocity = new Vector3((Random.value - 0.5f) * sp * 1.6f, vy * (0.6f + 0.8f * Random.value), (Random.value - 0.5f) * sp * 1.6f);
                emitP.startLifetime = life * (0.6f + 0.8f * Random.value);
                emitP.startSize = sz * (0.7f + 0.6f * Random.value);
                emberPS.Emit(emitP, 1);
            }
        }

        private void EmitSmoke(float rate, float x, float y, float z, float sp, float vy, float life, float sz)
        {
            if (smokePS == null) return;
            int cnt = Mathf.FloorToInt(rate);
            if (Random.value < rate - cnt) cnt++;
            float wdx = 0.55f * g.Weather.wind, wdz = 0.3f * g.Weather.wind;
            for (int i = 0; i < cnt; i++)
            {
                emitP.position = new Vector3(x + (Random.value - 0.5f) * sp, y, z + (Random.value - 0.5f) * sp);
                emitP.velocity = new Vector3((Random.value - 0.5f) * sp * 1.6f + wdx * 1.6f, vy * (0.6f + 0.8f * Random.value), (Random.value - 0.5f) * sp * 1.6f + wdz * 1.6f);
                emitP.startLifetime = life * (0.6f + 0.8f * Random.value);
                emitP.startSize = sz * (0.7f + 0.6f * Random.value);
                smokePS.Emit(emitP, 1);
            }
        }
    }
}
