using System.Collections.Generic;
using UnityEngine;

namespace RimbaSunyi
{
    public static class RimbaBootstrap
    {
        [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
        private static void Boot()
        {
            if (Object.FindObjectOfType<RimbaGame>() == null)
            {
                GameObject go = new GameObject("RimbaGame");
                go.AddComponent<RimbaGame>();
            }
        }
    }

    public sealed class RimbaGame : MonoBehaviour
    {
        public uint Seed;
        public float T = 0.05f;
        public int Day = 1;
        public int Gfx = 1;
        public int Difficulty = 1;
        public bool Shadows { get { return Gfx >= 2; } }
        public bool ShowClouds = true;
        public float Dark = 0.85f;
        public float FogBase = 70f;
        public bool Started, Busy;
        public string WorldName = "Dunia Baru", PlayerName = "Boy";
        public string WorldId;
        public float Yaw, Pitch = 0.45f, ZoomMul = 1f;
        public bool CamDragging;
        public Camera Cam;
        public Light SunLight, AmbientLight;

        public World World;
        public WaterSystem Water;
        public Inventory Inv;
        public Player Player;
        public WeatherSystem Weather;
        public Boats Boats;
        public Fishing Fishing;
        public RimbaUI UI;
        public RimbaAudio Audio;
        public SettingsData Settings;

        public float joyX, joyY;
        public bool actHeld, reelHeld, leftHeld, rightHeld, aimHeld, wheelDown;
        public bool InputReel { get { return reelHeld; } }
        public bool InputActionHeld { get { return actHeld; } }
        public float InputLeft { get { return leftHeld ? 1f : 0f; } }
        public float InputRight { get { return rightHeld ? 1f : 0f; } }

        public Vector3 PlayerPos { get { return new Vector3(Player.s.x, Player.s.y, Player.s.z); } }
        public float PlayerHp { get { return Player.s.hp; } }
        public Placed Boat { get { return Player.s.boat; } }
        public Vector2 Forward { get { return new Vector2(Mathf.Sin(Player.s.ry), Mathf.Cos(Player.s.ry)); } }

        private float actionCd, walkAccum, saveTimer, refreshTimer, zs = 1f;
        private int lastGfx = -1;
        private Vector2 spawn;
        private Vector2? bedSpawn;
        private readonly List<FallingTree> falling = new List<FallingTree>();
        private string lastFeed;
        private float lastFeedT;
        private bool askedFood;
        private float sleepT;
        private Placed sleepTent;
        private Vector3 sleepFrom;
        public float SleepFade;

        public bool Sleeping { get { return Player != null && Player.s.sl > 0f; } }

        private sealed class FallingTree
        {
            public WorldObject o;
            public Vector2 dir;
            public float angle, w, length, yaw, rest, baseY;
            public bool landed, dropped, hurt;
            public string[] drops;
            public Vector2Int dropRange;
        }

        private void Awake()
        {
            Application.targetFrameRate = 60;
            QualitySettings.vSyncCount = 0;
            Screen.sleepTimeout = SleepTimeout.NeverSleep;
            Input.multiTouchEnabled = true;
            Screen.orientation = ScreenOrientation.AutoRotation;
            Screen.autorotateToPortrait = false;
            Screen.autorotateToPortraitUpsideDown = false;
            Screen.autorotateToLandscapeLeft = true;
            Screen.autorotateToLandscapeRight = true;

            Settings = SaveSystem.LoadSettings();

            Cam = Camera.main;
            if (Cam == null)
            {
                GameObject go = new GameObject("Main Camera");
                go.tag = "MainCamera";
                Cam = go.AddComponent<Camera>();
                go.AddComponent<AudioListener>();
            }
            Cam.fieldOfView = 65f;
            Cam.nearClipPlane = 0.1f;
            Cam.farClipPlane = 260f;
            Cam.allowDynamicResolution = true;
            Cam.clearFlags = CameraClearFlags.SolidColor;

            GameObject sunGo = new GameObject("Sun");
            sunGo.transform.SetParent(transform, false);
            SunLight = sunGo.AddComponent<Light>();
            SunLight.type = LightType.Directional;
            SunLight.shadowBias = 0.05f;
            SunLight.shadowNormalBias = 0.4f;

            GameObject ambGo = new GameObject("AmbientFill");
            ambGo.transform.SetParent(transform, false);
            AmbientLight = ambGo.AddComponent<Light>();
            AmbientLight.type = LightType.Directional;
            AmbientLight.intensity = 0f;
            AmbientLight.enabled = false;

            RenderSettings.fog = true;
            RenderSettings.fogMode = FogMode.Linear;
            RenderSettings.fogNear = 20f;
            RenderSettings.fogFar = 70f;
            RenderSettings.ambientMode = UnityEngine.Rendering.AmbientMode.Flat;
            RenderSettings.ambientLight = new Color(0.6f, 0.6f, 0.6f);

            RimbaIcons.Ensure();
            World = new World(this); World.Init();
            Water = new WaterSystem(this); Water.Init();
            Inv = new Inventory(); Inv.OnFeed = Feed;
            Player = new Player(this); Player.Build();
            Weather = new WeatherSystem(this); Weather.Init(SunLight, AmbientLight);
            Boats = new Boats(this);
            Fishing = new Fishing(this); Fishing.Init();
            Audio = new RimbaAudio(this);
            UI = new RimbaUI(this); UI.BuildAll();

            ApplySettings(false);

            Seed = (uint)Random.Range(1, int.MaxValue);
            spawn = WorldGen.FindSpawn(Seed);
            Player.s.x = spawn.x; Player.s.z = spawn.y;
            Player.s.y = World.H(spawn.x, spawn.y);
            T = 0.3f;
            World.UpdateChunks(true);
            Busy = true;
            UI.ShowMainMenu();
        }

        private void OnApplicationPause(bool pause)
        {
            if (pause && Started && Settings != null && Settings.auto) Save();
        }

        private void OnApplicationQuit()
        {
            if (Started) Save();
        }

        private void ApplySettings(bool rebuildChunks)
        {
            int newGfx = Mathf.Clamp(Mathf.RoundToInt(Settings.gfx), 0, 3);
            bool gfxChanged = lastGfx != newGfx;
            lastGfx = newGfx;
            Gfx = newGfx;
            ShowClouds = Settings.cloud;
            Dark = Settings.dark;
            int viewIdx = Mathf.Clamp(Mathf.RoundToInt(Settings.view), 0, 2);
            FogBase = viewIdx == 0 ? 40f : viewIdx == 1 ? 70f : 105f;
            RenderSettings.fogFar = FogBase;
            RenderSettings.fogNear = FogBase * 0.25f;

            QualitySettings.pixelLightCount = Gfx <= 0 ? 0 : Gfx == 1 ? 2 : Gfx == 2 ? 3 : 4;
            QualitySettings.antiAliasing = Gfx >= 3 ? 4 : Gfx >= 2 ? 2 : 0;
            if (SunLight != null)
            {
                SunLight.shadows = Gfx >= 3 ? LightShadows.Soft : Gfx >= 2 ? LightShadows.Hard : LightShadows.None;
                SunLight.shadowResolution = Gfx >= 3 ? UnityEngine.Rendering.LightShadowResolution.High : UnityEngine.Rendering.LightShadowResolution.Medium;
            }
            float resScale = RM.Clamp(Settings.res, 0.5f, 1f);
            ScalableBufferManager.ResizeBuffers(resScale, resScale);

            Audio?.Set(Settings.sfx, Settings.music, Settings.vol);
            if (rebuildChunks && gfxChanged && World != null) World.RebuildAllChunks();
            UI?.ApplyLayoutSettings();
        }

        public void ApplyAndSaveSettings()
        {
            SaveSystem.SaveSettings(Settings);
            ApplySettings(true);
        }

        public void StartNewWorld(string worldName, string playerName, int difficulty, bool dayCycle, bool weatherCycle, string seedText)
        {
            Seed = string.IsNullOrEmpty(seedText) ? (uint)Random.Range(1, int.MaxValue) : RM.StrSeed(seedText);
            WorldName = string.IsNullOrEmpty(worldName) ? "Dunia Baru" : worldName.Substring(0, Mathf.Min(16, worldName.Length));
            PlayerName = string.IsNullOrEmpty(playerName) ? "Boy" : playerName.Substring(0, Mathf.Min(12, playerName.Length));
            Difficulty = Mathf.Clamp(difficulty, 0, 2);
            WorldId = "w" + System.DateTime.UtcNow.Ticks.ToString("x");
            ClearWorldState();
            Settings.dc = dayCycle; Settings.wc = weatherCycle;
            SaveSystem.SaveSettings(Settings);
            Inv = new Inventory(); Inv.OnFeed = Feed;
            Player.s.hp = 100f; Player.s.hu = 100f; Player.s.th = 100f; Player.s.st = 100f; Player.s.tp = 36.6f;
            Day = 1; T = 0.05f;
            spawn = WorldGen.FindSpawn(Seed);
            Player.s.x = spawn.x; Player.s.z = spawn.y;
            Player.s.y = Mathf.Max(World.H(spawn.x, spawn.y), -0.95f);
            bedSpawn = null;
            Weather.Reset(dayCycle, weatherCycle, false, null);
            World.UpdateChunks(true);
            Started = true; Busy = false;
            Feed("Selamat datang, " + PlayerName);
            RegisterWorld();
            Save();
            UI.ShowGame();
        }

        public void ContinueWorld(string id)
        {
            SaveData d = SaveSystem.LoadWorld(id);
            if (d == null) { Feed("Data dunia rusak"); return; }
            WorldId = id;
            ClearWorldState();
            Seed = d.seed;
            if (d.p != null && d.p.Length >= 3)
            {
                Player.s.x = d.p[0]; Player.s.z = d.p[1]; Player.s.hp = d.p[2];
                if (d.p.Length > 3) Player.s.hu = d.p[3];
                if (d.p.Length > 4) Player.s.th = d.p[4];
            }
            T = d.T; Day = Mathf.Max(1, d.day);
            Inv.Deserialize(d.inv);
            Inv.held = d.hd;
            if (d.removed != null) foreach (string k in d.removed) World.removed.Add(k);
            if (d.pl != null)
            {
                foreach (PlacedData pd in d.pl)
                    World.Place(pd.id, new Vector3(pd.x, World.PlY(pd.id, pd.x, pd.z), pd.z), pd.ry, pd.fuel);
            }
            if (d.spawn != null && d.spawn.Length >= 2) spawn = new Vector2(d.spawn[0], d.spawn[1]);
            if (d.bd != null && d.bd.Length >= 2) bedSpawn = new Vector2(d.bd[0], d.bd[1]);
            Difficulty = Mathf.Clamp(d.D, 0, 2);
            PlayerName = string.IsNullOrEmpty(d.n) ? "Boy" : d.n;
            WorldList idx = SaveSystem.LoadIndex();
            WorldEntry e = idx.worlds.Find(w => w.id == id);
            WorldName = e != null ? e.name : "Dunia";
            if (d.q != null && d.q.Length >= 3)
            {
                Player.s.st = d.q[0]; Player.s.tp = d.q[1]; Player.s.wet = d.q[2];
            }
            Settings.dc = d.dc != 0; Settings.wc = d.wc != 0;
            Weather.Reset(d.dc != 0, d.wc != 0, true, d.wx);
            if (d.dr != null)
            {
                foreach (DropData dd in d.dr)
                    if (GameData.Items.ContainsKey(dd.id))
                        World.SpawnDrop(dd.id, dd.n, new Vector3(dd.x, World.H(dd.x, dd.z) + 0.3f, dd.z), Vector3.zero, 0f);
            }
            Player.s.y = Mathf.Max(World.H(Player.s.x, Player.s.z), -0.95f);
            World.UpdateChunks(true);
            Started = true; Busy = false;
            Inv.dirty = true;
            Feed("Selamat datang, " + PlayerName);
            UI.ShowGame();
        }

        private void ClearWorldState()
        {
            World.Clear();
            Water.ResetDepth();
            falling.Clear();
            Player.s = new PlayerState();
            Player.s.hp = 100f;
            Player.SetHeld(null);
            lastGhostId = "--init--";
            Boats.wheelAngle = Boats.throttle = Boats.speed = 0f;
            Boats.anchored = false;
            SleepFade = 0f;
            sleepTent = null;
            actHeld = reelHeld = leftHeld = rightHeld = aimHeld = false;
            Player.ResetAnimState();
        }

        private void RegisterWorld()
        {
            WorldList l = SaveSystem.LoadIndex();
            if (l.worlds.Find(w => w.id == WorldId) == null)
                l.worlds.Add(new WorldEntry { id = WorldId, name = WorldName, day = Day, t = System.DateTime.UtcNow.Ticks, n = PlayerName, D = Difficulty });
            SaveSystem.SaveIndex(l);
        }

        public void Save()
        {
            SaveSystem.SaveSettings(Settings);
            if (!Started || string.IsNullOrEmpty(WorldId)) return;
            WorldList l = SaveSystem.LoadIndex();
            WorldEntry e = l.worlds.Find(w => w.id == WorldId);
            if (e != null) { e.day = Day; e.t = System.DateTime.UtcNow.Ticks; e.name = WorldName; e.n = PlayerName; e.D = Difficulty; }
            SaveSystem.SaveIndex(l);

            var pl = new List<PlacedData>();
            foreach (Placed p in World.placed) pl.Add(new PlacedData(p.id, p.x, p.z, p.ry, p.fuel));
            var dr = new List<DropData>();
            foreach (Drop d in World.drops) if (dr.Count < 60) dr.Add(new DropData { id = d.id, n = d.n, x = d.x, z = d.z });
            var data = new SaveData
            {
                seed = Seed,
                p = new[] { Player.s.x, Player.s.z, Player.s.hp, Player.s.hu, Player.s.th },
                T = T, day = Day, inv = Inv.Serialize(), hd = Inv.held,
                removed = new List<string>(World.removed).ToArray(),
                pl = pl.ToArray(),
                spawn = new[] { spawn.x, spawn.y },
                bd = bedSpawn.HasValue ? new[] { bedSpawn.Value.x, bedSpawn.Value.y } : new float[0],
                D = Difficulty, n = PlayerName,
                dc = Settings.dc ? 1 : 0, wc = Settings.wc ? 1 : 0,
                wx = Weather.Save(),
                q = new[] { Player.s.st, Player.s.tp, Player.s.wet },
                dr = dr.ToArray()
            };
            SaveSystem.SaveWorld(WorldId, data);
        }

        public void DeleteWorld(string id) { SaveSystem.DeleteWorld(id); }

        public void Feed(string msg)
        {
            if (string.IsNullOrEmpty(msg)) return;
            if (msg == lastFeed && Time.unscaledTime - lastFeedT < 1f) return;
            lastFeed = msg; lastFeedT = Time.unscaledTime;
            UI?.ShowFeed(msg);
        }

        public void Sfx(string name, float intensity = 1f) { Audio?.Play(name, intensity); }

        public void Vib(int ms)
        {
            if (Settings == null || !Settings.vib) return;
#if UNITY_ANDROID && !UNITY_EDITOR
            try
            {
                using (var unityPlayer = new AndroidJavaClass("com.unity3d.player.UnityPlayer"))
                using (var activity = unityPlayer.GetStatic<AndroidJavaObject>("currentActivity"))
                using (var vibrator = activity.Call<AndroidJavaObject>("getSystemService", "vibrator"))
                {
                    if (vibrator != null && vibrator.Call<bool>("hasVibrator"))
                        vibrator.Call("vibrate", (long)ms);
                }
            }
            catch { }
#endif
        }

        private void Update()
        {
            float dt = Mathf.Min(0.05f, Time.deltaTime);
            float now = Time.time;
            Audio?.TickMusic(dt, Weather.DayLight() < 0.4f, Weather.K, Weather.wind, Weather.pt == "snow");

            if (!Started)
            {
                MenuCamera(dt, now);
                return;
            }

            float k = Fishing.timeScale;
            float sdt = dt * k;

            Weather.Step(sdt);
            if (Sleeping) { StepSleep(sdt); Player.s.sitA = Mathf.Clamp01(Player.s.sitA); }
            actionCd -= sdt;
            if (!Busy) StepMovement(sdt);
            if (!Busy) StepSurvival(sdt);
            if (!Sleeping) StepPhysics(sdt);
            if (Boat != null && !Busy) Boats.Step(sdt);

            if (aimHeld && !Busy && Boat == null && !Player.s.sit && !Sleeping)
            {
                float df = RM.WrapAngle(Yaw - Player.s.ry);
                Player.s.ry += df * Mathf.Min(1f, sdt * 12f);
            }

            Player.s.at = Mathf.Max(0f, Player.s.at - sdt);
            Player.Animate(sdt, now);
            if (!Busy && actHeld && actionCd <= 0f) DoAction(false);

            StepFalling(sdt);
            World.StepDrops(sdt);
            World.UpdateChunks(false);
            Weather.StepVisuals(sdt);
            World.StepVisuals(sdt, now);
            Water.Step(sdt, now);
            Fishing.Step(sdt);
            UpdateHeld();
            UpdateCamera(dt);
            UI.Tick(dt);

            refreshTimer -= dt;
            if (refreshTimer <= 0f) { refreshTimer = 0.15f; UI.Refresh(); }
            saveTimer += dt;
            if (saveTimer > 30f) { saveTimer = 0f; if (Settings.auto) Save(); }
        }

        private void LateUpdate()
        {
            if (Player == null) return;
            Player.PostAnimate(Mathf.Min(0.05f, Time.deltaTime), Time.time);
        }

        private void MenuCamera(float dt, float now)
        {
            float a = now * 0.08f;
            Vector3 p = PlayerPos;
            Cam.transform.position = new Vector3(p.x + Mathf.Sin(a) * 22f, p.y + 9f, p.z + Mathf.Cos(a) * 22f);
            Cam.transform.LookAt(new Vector3(p.x, p.y + 2f, p.z));
            Player.Animate(dt, now);
            Weather.StepSky(dt);
            World.StepVisuals(dt, now);
            Water.Step(dt, now);
        }

        private void StepMovement(float dt)
        {
            PlayerState s = Player.s;
            s.mv = 0f;
            if (s.sit && (Busy || s.sl > 0f || Boat != null || s.sw || s.air || s.hp <= 0f)) SetSit(false, true);
            s.sitA = RM.Clamp01(s.sitA + (s.sit ? dt / 0.6f : -dt / 0.4f));
            if (Boat != null) return;

            float mg = Mathf.Min(1f, Mathf.Sqrt(joyX * joyX + joyY * joyY));
            if (s.sit && mg > 0.35f) SetSit(false);
            s.runNow = false; s.moving = false;
            bool move = mg > 0.15f && !s.sit;
            float tvx = 0f, tvz = 0f;

            if (move)
            {
                s.mv = mg; s.moving = true;
                float sy = Mathf.Sin(Yaw), cy = Mathf.Cos(Yaw);
                float vx = sy * -joyY + cy * joyX, vz = cy * -joyY - sy * joyX;
                float n = Mathf.Sqrt(vx * vx + vz * vz);
                if (n < 1e-4f) n = 1f;
                float ux = vx / n, uz = vz / n;
                bool run = s.run && !s.exh && !s.sw && mg > 0.35f && s.st > 0f;
                s.runNow = run;
                float h0 = World.H(s.x, s.z), h1 = World.H(s.x + ux * 0.9f, s.z + uz * 0.9f);
                s.slope = (h1 - h0) / 0.9f;
                float slM = s.slope > 0f ? 1f - RM.Clamp(s.slope * 0.8f, 0f, 0.45f) : 1f + RM.Clamp(-s.slope * 0.25f, 0f, 0.2f);
                float sp = 5f * mg * (1f - 0.85f * s.sitA) * (s.sw ? 0.5f : 1f - 0.45f * s.wd) * slM * (1f - 0.35f * Inv.BagK()) * (1f - 0.25f * s.cold) * (run ? 1.7f : 1f);
                tvx = ux * sp; tvz = uz * sp;
                float ta = Mathf.Atan2(vx, vz);
                s.ry += RM.WrapAngle(ta - s.ry) * Mathf.Min(1f, dt * 12f);
                s.wk += dt * 10f * (run ? 1.45f : 1f);
            }
            else s.wk = 0f;

            float grip = Grip();
            s.vx += (tvx - s.vx) * Mathf.Min(1f, dt * grip);
            s.vz += (tvz - s.vz) * Mathf.Min(1f, dt * grip);
            float spd = Mathf.Sqrt(s.vx * s.vx + s.vz * s.vz);
            if (spd > 0.04f)
            {
                float dx = s.vx * dt, dz = s.vz * dt;
                if (World.CanOccupy(s.x + dx, s.z + dz, s.y)) { s.x += dx; s.z += dz; }
                else if (World.CanOccupy(s.x + dx, s.z, s.y)) { s.x += dx; s.vz = 0f; }
                else if (World.CanOccupy(s.x, s.z + dz, s.y)) { s.z += dz; s.vx = 0f; }
                else { s.vx = s.vz = 0f; }

                if (!s.air && !s.sw && !s.sit)
                {
                    walkAccum += spd * dt;
                    if (walkAccum > (s.runNow ? 2.3f : 1.75f))
                    {
                        walkAccum = 0f;
                        Audio?.StepSound(Weather.bm, s.runNow, s.wd > 0.25f, Weather.wg > 0.5f);
                    }
                }
            }
            else { s.vx = s.vz = 0f; }
        }

        private float Grip()
        {
            float gVal = 16f;
            Biome b = Weather.bm;
            if (b == Biome.Snow) gVal = 4.5f;
            else if (b == Biome.Desert || b == Biome.Beach) gVal = 11f;
            else if (b == Biome.Mountain) gVal = 13f;
            if (Weather.wg > 0.35f && b != Biome.Snow) gVal = Mathf.Min(gVal, 16f - 6f * Weather.wg);
            if (Player.s.wd > 0.3f) gVal = Mathf.Min(gVal, 8f);
            if (Player.s.runNow) gVal *= 0.8f;
            if (Player.s.air) gVal = Mathf.Min(gVal, 3f);
            return gVal;
        }

        private void StepSurvival(float dt)
        {
            PlayerState s = Player.s;
            float DK = Difficulty == 0 ? 0.6f : Difficulty == 2 ? 1.5f : 1f;
            Surv(dt, DK);
            s.hu = Mathf.Max(0f, s.hu - 0.35f * DK * dt * (s.sw ? 1.8f : 1f) * (1f + 0.8f * (s.runNow ? 1f : 0f)));
            s.th = Mathf.Max(0f, s.th - 0.5f * DK * dt * (1f + 1.1f * (s.runNow ? 1f : 0f) + 1.4f * s.hot));
            if (s.hu <= 0f || s.th <= 0f) s.hp -= 1.5f * dt;
            else if (s.hu > 50f && s.th > 50f && s.tp > 35.2f && s.tp < 38.4f) s.hp = Mathf.Min(100f, s.hp + dt);

            float cost = 0f, reg = 0f;
            if (s.sw) cost = (s.moving ? 4f : 1f) * (1f + Inv.BagK());
            else if (s.runNow) cost = 15f * (1f + Inv.BagK() * 1.2f + Mathf.Max(0f, s.slope)) * (1f + 0.6f * s.hot);
            else reg = (s.moving ? 6f : 15f) * (s.hu > 25f ? 1f : 0.4f) * (1f - 0.5f * s.cold) * (1f - 0.25f * s.wet);
            s.st = RM.Clamp(s.st - cost * dt + reg * dt, 0f, 100f);

            if (s.st <= 0f && !s.exh) { s.exh = true; s.run = false; Feed("Kehabisan napas!"); }
            if (s.exh && s.st >= 28f) s.exh = false;
            if (s.sw && s.st <= 0f)
            {
                s.hp -= 5f * dt;
                if (!s.dwF) { s.dwF = true; Feed("Tenagamu habis! Segera ke darat"); }
            }
            else if (s.st > 20f) s.dwF = false;

            if (s.hp <= 0f && !Busy)
            {
                Busy = true;
                Sfx("die");
                UI.ShowDeath();
            }
        }

        private void Surv(float dt, float DK)
        {
            PlayerState s = Player.s;
            float l = Weather.DayLight();
            Biome b = Weather.bm;
            float amp = b == Biome.Desert ? 2.1f : b == Biome.Snow ? 0.6f : 1f;
            float A = (GameData.Ambient.ContainsKey(b) ? GameData.Ambient[b] : 20f) + (l - 0.5f) * 13f * amp;
            A -= Weather.cl * 2.5f + Weather.K * (Weather.pt == "snow" ? 1f : 4f);
            A -= Mathf.Max(0f, s.y - 8f) * 0.55f;
            float ex = 1f - Weather.shel, heat = World.HeatNear(PlayerPos, Inv.HeldId());
            float rw = Weather.K * ex * (Weather.pt == "snow" ? 0.4f : 1f);
            if (s.sw) s.wet = Mathf.Min(1f, s.wet + dt * 0.5f);
            else if (s.wd > 0.3f) s.wet = Mathf.Min(1f, s.wet + dt * 0.12f);
            else if (rw > 0.12f) s.wet = Mathf.Min(1f, s.wet + rw * dt * 0.05f);
            else s.wet = Mathf.Max(0f, s.wet - dt * (0.01f + heat * 0.006f + (l > 0.6f && A > 18f ? 0.012f : 0f)));

            float E = A + heat - 7f * s.wet - Weather.wind * ex * 3f;
            float tg = 36.6f;
            if (E < 14f) tg -= (14f - E) * 0.2f;
            else if (E > 31f) tg += (E - 31f) * 0.17f;
            if (s.runNow) tg += 0.6f;
            tg = RM.Clamp(tg, 30f, 41f);
            s.tp += (tg - s.tp) * Mathf.Min(1f, dt * (tg < s.tp ? 0.016f : 0.02f) * (s.wet > 0.5f ? 1.3f : 1f));
            s.cold = RM.Clamp01((35.4f - s.tp) / 2.2f);
            s.hot = RM.Clamp01((s.tp - 37.6f) / 2f);

            if (s.tp < 33.6f) s.hp -= (33.6f - s.tp) * 0.5f * DK * dt;
            if (s.tp > 39.4f) s.hp -= (s.tp - 39.4f) * 0.6f * DK * dt;
            if (!s.wcF && s.tp < 35.2f) { s.wcF = true; Feed("Kamu kedinginan! Cari api unggun atau tenda"); }
            if (s.tp > 35.8f) s.wcF = false;
            if (!s.whF && s.tp > 38.2f) { s.whF = true; Feed("Tubuh terlalu panas, cari air dan tempat teduh"); }
            if (s.tp < 37.8f) s.whF = false;
        }

        private void StepPhysics(float dt)
        {
            PlayerState s = Player.s;
            if (Boat != null)
            {
                s.sw = false; s.air = false; s.vy = 0f; s.sa = 0f; s.wd = 0f;
                s.y = -0.35f + Mathf.Sin(Time.time) * 0.05f + 0.1f + (s.boat.bs != null ? s.boat.bs.y + 1.05f * Mathf.Sin(s.boat.bs.pitch) : 0f);
            }
            else
            {
                float gh = World.H(s.x, s.z), dep = -0.35f - gh;
                float dk = World.BoatDeck(s.x, s.z);
                bool onDeck = dk > -1e8f && s.y + 1.75f >= dk;
                s.dk = onDeck && s.y > dk - 0.3f;
                s.wd = onDeck ? 0f : RM.Clamp01(dep / 1.2f);
                if (!s.sw && dep > 1.4f && !onDeck) { s.sw = true; s.sa = 0f; Sfx("splash"); Vib(25); }
                else if (s.sw && (dep < 1.05f || onDeck)) { s.sw = false; s.air = false; s.vy = 0f; Sfx("splash"); }

                if (s.sw)
                {
                    s.sa += ((s.mv > 0.15f ? 1f : 0f) - s.sa) * Mathf.Min(1f, dt * 3.5f);
                    float fl = Mathf.Max(gh + 0.2f, -1.8f + 0.74f * s.sa + Boats.WaveHeight(s.x, s.z, Boats.waveTime));
                    if (s.air) { s.vy -= 14f * dt; s.y += s.vy * dt; if (s.y <= fl && s.vy <= 0f) { s.y = fl; s.vy = 0f; s.air = false; Sfx("splash"); } }
                    else s.y += (fl - s.y) * Mathf.Min(1f, dt * 4f);
                }
                else
                {
                    s.sa = 0f;
                    float gy = World.Ground(s.x, s.z, s.y);
                    if (s.air)
                    {
                        s.vy -= 22f * dt; s.y += s.vy * dt;
                        if (s.y <= gy && s.vy <= 0f) { FallHit(-s.vy); s.y = gy; s.vy = 0f; s.air = false; }
                    }
                    else if (s.y - gy > 0.6f) { s.air = true; s.vy = 0f; }
                    else s.y += (gy - s.y) * Mathf.Min(1f, dt * 12f);
                }
            }
            if (s.sl > 0f) s.sl = Mathf.Max(0f, s.sl - dt);
        }

        private void FallHit(float v)
        {
            PlayerState s = Player.s;
            if (s.sw) return;
            if (s.wd > 0.3f) v *= 0.4f;
            if (v > 9f) Sfx("hit");
            if (v > 14f)
            {
                int d = Mathf.RoundToInt((v - 14f) * 3.4f);
                Hurt(d); s.st = Mathf.Max(0f, s.st - 20f);
                Feed("Jatuh dari ketinggian! -" + d + " HP");
                Vib(80);
            }
        }

        private void Hurt(int d)
        {
            Player.s.hp -= d;
            Player.TriggerHit();
            Sfx("hurt"); Vib(60);
            UI.FlashDamage();
        }

        public void ActionDown()
        {
            if (Busy || Sleeping) return;
            actHeld = true;
            if (Player.s.sit) SetSit(false);
            DoAction(true);
        }

        public void ActionUp() { actHeld = false; }

        private void DoAction(bool first)
        {
            PlayerState s = Player.s;
            string id = Inv.HeldId();
            ItemDef it = id != null && GameData.Items.ContainsKey(id) ? GameData.Items[id] : null;

            if (it != null && it.kind == ItemKind.Rod)
            {
                if (first) Fishing.Press(id);
                return;
            }
            if (Fishing.Busy()) return;

            if (id == "kayu")
            {
                Placed f = World.NearFire(s.x, s.z, 2.8f);
                if (f != null) { if (first) AddFuel(f); return; }
            }
            if (id == "gelas")
            {
                if (first)
                {
                    Vector2 fw = Forward;
                    bool wat = s.sw || s.boat != null || World.H(s.x + fw.x * 1.7f, s.z + fw.y * 1.7f) < -0.3f;
                    bool rain = Weather.K > 0.25f && Weather.pt == "rain" && Weather.shel < 0.5f;
                    if (wat || rain) FillCup();
                    else Feed("Hadap air atau berdiri di bawah hujan untuk mengisi gelas");
                }
                return;
            }
            if (id == "gelasA") { if (first) Eat(id); return; }
            if (it != null && it.kind == ItemKind.Food && first && Fishing.Grill(id)) return;
            if (Boat != null) { s.th = Mathf.Min(100f, s.th + 15f); Feed("+Air minum"); Sfx("drink"); return; }
            if (it != null && it.kind == ItemKind.Food)
            {
                if (first && !askedFood) { askedFood = true; UI.AskEat(it.name, () => { askedFood = false; Eat(id); }, () => askedFood = false); }
                return;
            }
            if (it != null && it.kind == ItemKind.Put)
            {
                if (first)
                {
                    Placed bt = !World.ghostValid ? World.NearBoat(PlayerPos) : null;
                    if (bt != null) Boats.Board(bt);
                    else Place(id);
                }
                return;
            }

            actionCd = 0.4f;
            s.at = 0.38f; s.pn++;
            bool isTool = it != null && it.kind == ItemKind.Tool;
            Player.TriggerAction(isTool, false);

            if (first)
            {
                Placed pp = null; float pd = 1e9f;
                Vector2 fw = Forward;
                foreach (Placed p in World.placed)
                {
                    if (p.id == "perahu") continue;
                    float dx = p.x - s.x, dz = p.z - s.z, d = Mathf.Sqrt(dx * dx + dz * dz);
                    float range = p.id == "tenda" ? 4.8f : 2.4f;
                    if (d < range && (d < 0.9f || (dx * fw.x + dz * fw.y) / d > 0.4f) && d < pd) { pp = p; pd = d; }
                }
                bool axe = it != null && it.tool == "axe";
                if (pp != null && (axe || (id == null && pp.id != "tenda")))
                {
                    if (Inv.FreeRoom(pp.id) < 1) { Feed("Tas penuh"); return; }
                    Object.Destroy(pp.go);
                    World.placed.Remove(pp);
                    if (pp.id == "tenda" && bedSpawn.HasValue && Mathf.Abs(bedSpawn.Value.x - pp.x) < 0.01f && Mathf.Abs(bedSpawn.Value.y - pp.z) < 0.01f)
                    {
                        bedSpawn = null;
                        Feed("Titik spawn tenda dihapus");
                    }
                    Inv.Add(pp.id, 1);
                    Player.TriggerAction(false, true);
                    Feed(GameData.Items[pp.id].name + " diambil");
                    Sfx("pick");
                    return;
                }
            }

            foreach (Placed p in World.placed)
                if (p.id == "tenda" && (p.x - s.x) * (p.x - s.x) + (p.z - s.z) * (p.z - s.z) < 4.6f * 4.6f)
                {
                    if (Weather.DayLight() < 0.45f || !Weather.dc) StartSleep(p, 0f);
                    else Feed("Belum mengantuk. Tidur hanya malam hari.");
                    return;
                }

            WorldObject best = World.FindTarget(PlayerPos, Forward);
            if (best != null)
            {
                ObjDef def = GameData.Objects[best.type];
                if (def.need > 0 && (it == null || it.tool != "pick")) { Feed("Butuh beliung untuk ini"); Sfx("hit"); return; }
                int dmg = it != null && it.tool == def.tool ? it.power : 1;
                World.HitObject(best, dmg);
                Sfx(def.tool == "axe" ? "chop" : def.tool == "pick" ? "mine" : "pick");
                return;
            }

            if (first)
            {
                Placed bt = World.NearBoat(PlayerPos);
                if (bt != null) { Boats.Board(bt); return; }
            }
            if (s.sw || World.H(s.x + Forward.x * 1.7f, s.z + Forward.y * 1.7f) < -0.3f)
            {
                s.th = Mathf.Min(100f, s.th + 15f);
                Feed("+Air minum");
                Sfx("drink");
            }
        }

        private void Place(string id)
        {
            if (!World.ghostValid || World.ghost == null) { Feed("Tidak bisa diletakkan di sini"); return; }
            Vector3 p = World.ghost.transform.position;
            float ry = World.ghost.transform.rotation.eulerAngles.y * Mathf.Deg2Rad;
            World.Place(id, p, ry, 1f);
            Inv.Remove(id, 1);
            Player.TriggerAction(false, true);
            Feed(GameData.Items[id].name + " diletakkan");
            Sfx("place");
        }

        private void AddFuel(Placed f)
        {
            bool hard = f.isOut && Weather.RainX() * (World.TentClose(f.x, f.z) ? 0.3f : 1f) > 0.5f;
            int need = hard ? 2 : 1;
            if (!f.isOut && f.fuel > 0.95f) { Feed("Api sudah penuh"); return; }
            if (Inv.Count("kayu") < need)
            {
                Feed(need > 1 ? "Hujan deras, butuh 2 kayu untuk menyalakan api" : "Tidak ada kayu");
                return;
            }
            Inv.Remove("kayu", need);
            f.fuel = Mathf.Min(1f, f.fuel + 0.35f);
            if (f.isOut) { f.isOut = false; f.dw = Mathf.Min(f.dw, 0.3f); Feed("Api menyala lagi"); }
            else { f.dw = Mathf.Max(0f, f.dw - 0.1f); Feed("Kayu ditambahkan"); }
            Sfx("place");
        }

        public void Eat(string id)
        {
            if (Inv.Count(id) <= 0) return;
            ItemDef it = GameData.Items[id];
            Player.s.hu = Mathf.Min(100f, Player.s.hu + it.hunger);
            Player.s.th = Mathf.Min(100f, Player.s.th + it.thirst);
            if (id == "gelasA")
            {
                for (int i = 0; i < Inv.slots.Length; i++)
                    if (!Inv.slots[i].empty && Inv.slots[i].id == "gelasA")
                    {
                        if (Inv.slots[i].n == 1) { Inv.slots[i] = new Slot { id = "gelas", n = 1 }; Inv.dirty = true; }
                        else { Inv.Remove(id, 1); Inv.Add("gelas", 1); }
                        break;
                    }
                Feed("Minum air, gelas kosong kembali"); Sfx("drink");
            }
            else { Inv.Remove(id, 1); Feed(it.name + " dimakan"); Sfx("eat"); }
        }

        private void FillCup()
        {
            int slot = Inv.held;
            if (slot < 0 || Inv.slots[slot].id != "gelas") return;
            Slot s = Inv.slots[slot];
            if (s.n == 1) { Inv.slots[slot] = new Slot { id = "gelasA", n = 1 }; Inv.dirty = true; }
            else
            {
                if (Inv.FreeRoom("gelasA") < 1) { Feed("Tas penuh"); return; }
                s.n--; Inv.slots[slot] = s; Inv.Add("gelasA", 1);
            }
            Feed("Gelas terisi air"); Sfx("drink");
        }

        public void SetSit(bool v, bool quiet = false)
        {
            PlayerState s = Player.s;
            if (s.sit == v) return;
            if (v && (Busy || s.sl > 0f || Boat != null || s.sw || s.air || Mathf.Sqrt(joyX * joyX + joyY * joyY) > 0.2f)) return;
            s.sit = v;
            Player.TriggerSit(v);
            if (!quiet) Sfx("pick");
        }

        public void Jump()
        {
            PlayerState s = Player.s;
            if (s.sit) { SetSit(false); return; }
            if (Busy || Sleeping) return;
            if (Boat != null) { Boats.Dismount(); return; }
            if (!s.air)
            {
                if (s.st < 6f && !s.sw) { Feed("Tenaga habis"); return; }
                s.st = Mathf.Max(0f, s.st - 6f);
                s.air = true; s.vy = s.sw ? 5.5f : 8f;
                Player.TriggerJump();
                Sfx(s.sw ? "splash" : "pick");
            }
        }

        public void ToggleRun()
        {
            PlayerState s = Player.s;
            if (Busy || Boat != null || Sleeping) return;
            if (s.exh) { Feed("Masih kehabisan napas"); return; }
            s.run = !s.run;
            Feed(s.run ? "Lari aktif" : "Jalan biasa");
        }

        public void SetWheel(float a) { Boats.wheelAngle = RM.Clamp(a, -2.4f, 2.4f); Boats.wheelDown = true; }
        public void ReleaseWheel() { Boats.wheelDown = false; }
        public void SetThrottle(float f) { Boats.throttle = RM.Clamp(f, -0.4f, 1f); }
        public void ToggleAnchor() { Boats.anchored = !Boats.anchored; Feed(Boats.anchored ? "Jangkar diturunkan" : "Jangkar diangkat"); }
        public void Horn() { Sfx("horn"); }
        public void Dismount() { Boats.Dismount(); }

        public void StartTreeFall(WorldObject o, ObjDef def)
        {
            Vector2 d = new Vector2(o.x - Player.s.x, o.z - Player.s.z);
            if (d.magnitude < 0.05f) d = Forward;
            d.Normalize();
            falling.Add(new FallingTree
            {
                o = o, dir = d, angle = 0.04f, w = 0.2f,
                length = (GameData.TreeHeight.ContainsKey(o.type) ? GameData.TreeHeight[o.type] : 6f) * o.scale,
                yaw = o.go.transform.rotation.eulerAngles.y * Mathf.Deg2Rad,
                drops = def.dropIds, dropRange = def.dropRange,
                baseY = o.go.transform.position.y
            });
            Sfx("hit");
        }

        private void StepFalling(float dt)
        {
            for (int i = falling.Count - 1; i >= 0; i--)
            {
                FallingTree f = falling[i];
                if (!f.landed)
                {
                    f.w += (3.3f * Mathf.Sin(f.angle) + 0.45f) * dt * (f.angle > 1.1f ? 1.2f : 1f);
                    f.angle += f.w * dt;
                    if (f.angle >= 1.5f)
                    {
                        f.angle = 1.5f;
                        if (f.w > 0.9f) { f.w = -f.w * 0.24f; Sfx("hit"); Vib(35); if (!f.dropped) DropTree(f); }
                        else { f.landed = true; if (!f.dropped) DropTree(f); }
                    }
                }
                else f.rest += dt;

                Vector3 axis = new Vector3(f.dir.y, 0f, -f.dir.x);
                f.o.go.transform.rotation = Quaternion.AngleAxis(f.angle * Mathf.Rad2Deg, axis) * Quaternion.Euler(0f, f.yaw * Mathf.Rad2Deg, 0f);

                if (!f.hurt && f.angle > 0.45f && f.angle < 1.45f && Boat == null)
                {
                    float[] frac = { 0.5f, 0.8f, 1f };
                    for (int s = 0; s < 3; s++)
                    {
                        float t = frac[s];
                        Vector3 p = new Vector3(f.o.x + f.dir.x * f.length * t * Mathf.Sin(f.angle),
                            f.baseY + f.length * t * Mathf.Cos(f.angle),
                            f.o.z + f.dir.y * f.length * t * Mathf.Sin(f.angle));
                        if ((p.x - Player.s.x) * (p.x - Player.s.x) + (p.z - Player.s.z) * (p.z - Player.s.z) < 1.21f && Mathf.Abs(p.y - (Player.s.y + 1f)) < 1.5f)
                        {
                            f.hurt = true; Hurt(16); Feed("Tertimpa pohon! -16 HP"); break;
                        }
                    }
                }
                if (f.rest > 1.2f) f.o.go.transform.position = new Vector3(f.o.go.transform.position.x, f.baseY - (f.rest - 1.2f) * 0.6f, f.o.go.transform.position.z);
                if (f.rest > 2.2f) { Object.Destroy(f.o.go); falling.RemoveAt(i); }
            }
        }

        private void DropTree(FallingTree f)
        {
            f.dropped = true;
            foreach (string id in f.drops)
            {
                int n = Random.Range(f.dropRange.x, f.dropRange.y + 1);
                float s = 0.3f + Random.value * 0.6f;
                float x = f.o.x + f.dir.x * f.length * s, z = f.o.z + f.dir.y * f.length * s;
                World.SpawnDrop(id, n, new Vector3(x, World.H(x, z) + 0.6f, z),
                    new Vector3((Random.value - 0.5f) * 1.2f, 2.5f + Random.value * 1.5f, (Random.value - 0.5f) * 1.2f), 0.6f);
            }
            if (Random.value < 0.3f)
            {
                float s = 0.3f + Random.value * 0.6f;
                float x = f.o.x + f.dir.x * f.length * s, z = f.o.z + f.dir.y * f.length * s;
                World.SpawnDrop("serat", 1, new Vector3(x, World.H(x, z) + 0.6f, z),
                    new Vector3((Random.value - 0.5f) * 1.2f, 2.5f + Random.value * 1.5f, (Random.value - 0.5f) * 1.2f), 0.6f);
            }
        }

        private void StartSleep(Placed tent, float from)
        {
            PlayerState s = Player.s;
            sleepTent = tent; sleepT = from; s.sl = 1f; Busy = true;
            sleepFrom = new Vector3(s.x, s.y, s.z);
            s.slsp = 0f; s.str = 0f; s.sit = false;
            if (from > 0f)
            {
                float[] bed = BedAt(tent, -0.69f);
                s.x = bed[0]; s.z = bed[1]; s.y = tent.go.transform.position.y + 0.38f; s.ry = tent.ry;
                s.sitA = 1f; s.lieA = 1f; s.slg = 0.16f;
                SleepFade = 1f;
            }
            else
            {
                s.lieA = 0f; s.slg = 1f;
            }
            Player.SetHeldVisible(false);
        }

        private static float[] BedAt(Placed p, float u)
        {
            return new[] { p.x + Mathf.Sin(p.ry) * u, p.z + Mathf.Cos(p.ry) * u };
        }

        private void StepSleep(float dt)
        {
            PlayerState s = Player.s;
            if (sleepTent == null || !World.placed.Contains(sleepTent)) { EndSleep(); return; }
            const float walk = 1.3f, turn = 1.7f, sit = 2.4f, lie = 3.6f, fo = 3.7f, sleep = 5.0f, fi = 6.0f, up0 = 6.3f, up1 = 7.5f, st1 = 8.6f, sd1 = 9.3f, outT = 10.1f;
            float pt = sleepT, t = pt + dt;
            sleepT = t; s.slt = t;
            float yb = sleepTent.go.transform.position.y + 0.38f;
            float[] bed = BedAt(sleepTent, -0.69f), exit = BedAt(sleepTent, 2.6f);

            s.slg += ((t >= 0.5f && t < outT - 0.4f ? 0.16f : 1f) - s.slg) * Mathf.Min(1f, dt * 5f);
            World.SetTentOpacity(sleepTent, s.slg);

            if (t < walk)
            {
                float a = RM.Smooth(RM.Clamp01(t / walk));
                float dx = bed[0] - sleepFrom.x, dz = bed[1] - sleepFrom.z, d = Mathf.Sqrt(dx * dx + dz * dz);
                s.x = RM.Lerp(sleepFrom.x, bed[0], a); s.z = RM.Lerp(sleepFrom.z, bed[1], a);
                s.y = RM.Lerp(sleepFrom.y, yb, RM.Smooth(RM.Clamp01((t - walk * 0.55f) / (walk * 0.45f))));
                if (d > 0.4f) s.ry += RM.WrapAngle(Mathf.Atan2(dx, dz) - s.ry) * Mathf.Min(1f, dt * 10f);
                s.slsp = d > 0.4f ? Mathf.Min(0.8f, 0.25f + Mathf.Sin(a * RM.PI) * 1.3f) : 0f;
            }
            else if (t < sd1)
            {
                s.x = bed[0]; s.z = bed[1]; s.y = yb; s.slsp = 0f;
                if (t < turn) s.ry += RM.WrapAngle(sleepTent.ry - s.ry) * Mathf.Min(1f, dt * 9f);
                else s.ry = sleepTent.ry;
            }
            else
            {
                float a = RM.Smooth(RM.Clamp01((t - sd1) / (outT - sd1)));
                s.x = RM.Lerp(bed[0], exit[0], a); s.z = RM.Lerp(bed[1], exit[1], a);
                s.y = RM.Lerp(yb, World.Ground(exit[0], exit[1], s.y), RM.Smooth(RM.Clamp01((t - sd1 - 0.1f) / (outT - sd1 - 0.1f))));
                s.ry = sleepTent.ry;
                s.slsp = 0.6f * Mathf.Sin(a * RM.PI) + 0.1f;
            }

            s.sitA = t < turn ? 0f : t < sit ? RM.Smooth(RM.Clamp01((t - turn) / (sit - turn))) : t < st1 ? 1f : 1f - RM.Smooth(RM.Clamp01((t - st1) / (sd1 - st1)));
            s.lieA = t < sit ? 0f : t < lie ? RM.Smooth(RM.Clamp01((t - sit) / (lie - sit))) : t < up0 ? 1f : 1f - RM.Smooth(RM.Clamp01((t - up0) / (up1 - up0)));
            s.str = t < up1 ? 0f : t < st1 ? Mathf.Sin(RM.PI * (t - up1) / (st1 - up1)) : 0f;

            if (pt < fo && t >= fo) { SleepFade = 1f; Feed("Zzz..."); }
            if (pt < sleep && t >= sleep)
            {
                T = 0.02f; s.st = 100f; s.tp = 36.6f + (s.tp - 36.6f) * 0.3f; s.wet = 0f; s.exh = false;
                Day++; s.hp = Mathf.Min(100f, s.hp + 25f); bedSpawn = new Vector2(sleepTent.x, sleepTent.z);
                Save(); Feed("Titik spawn disimpan di tenda ini");
            }
            if (pt < fi && t >= fi) { SleepFade = 0f; Feed("Hari ke-" + Day + " · Selamat pagi!"); }
            if (t >= outT) EndSleep();
        }

        private void EndSleep()
        {
            if (sleepTent != null) World.SetTentOpacity(sleepTent, 1f);
            Player.s.sl = 0f; Player.s.sitA = 0f; Player.s.lieA = 0f; Player.s.str = 0f; Player.s.slsp = 0f; Player.s.slg = 1f;
            SleepFade = 0f; Busy = false; sleepTent = null;
            Player.SetHeldVisible(true);
        }

        public void Respawn()
        {
            PlayerState s = Player.s;
            s.sit = false; s.sitA = 0f; s.boat = null; Boats.Dismount();
            s.hp = 100f; s.hu = 80f; s.th = 80f; s.st = 100f; s.tp = 36.6f; s.wet = 0f;
            s.vx = s.vz = 0f; s.run = false; s.exh = false;
            Player.ResetAnimState();
            if (bedSpawn.HasValue)
            {
                Placed tent = World.placed.Find(p => p.id == "tenda" && Mathf.Abs(p.x - bedSpawn.Value.x) < 0.01f && Mathf.Abs(p.z - bedSpawn.Value.y) < 0.01f);
                if (tent != null)
                {
                    float[] b = BedAt(tent, -0.69f);
                    s.x = b[0]; s.z = b[1]; s.y = tent.go.transform.position.y + 0.38f;
                    Busy = false;
                    World.UpdateChunks(true);
                    StartSleep(tent, 5.999f);
                    return;
                }
            }
            s.x = spawn.x; s.z = spawn.y;
            s.y = Mathf.Max(World.H(s.x, s.z), -0.95f);
            Busy = false;
            World.UpdateChunks(true);
        }

        private void UpdateCamera(float dt)
        {
            zs += (ZoomMul - zs) * Mathf.Min(1f, dt * 12f);
            int zoomIdx = Mathf.Clamp(Mathf.RoundToInt(Settings.zoom), 0, 2);
            float baseDist = zoomIdx == 0 ? 10f : zoomIdx == 1 ? 7f : 4.5f;
            float d0 = baseDist * zs * (Boat != null ? 1.7f : 1f);
            bool fpv = d0 < 1f;
            if (Player.root.activeSelf == fpv) Player.root.SetActive(!fpv);
            Player.UpdateCamera(Cam, Yaw, Pitch, d0, fpv);
            Fishing?.ApplyCameraFx(dt);
        }

        private string lastGhostId = "--init--";
        private void UpdateHeld()
        {
            if (Player == null) return;
            string id = Inv.HeldId();
            if (Boat != null) id = null;
            if (Player.heldId != id) Player.SetHeld(id);
            if (lastGhostId != id) { lastGhostId = id; World.SetGhost(id); }
            if (World.ghost != null) World.UpdateGhost(PlayerPos, Forward, Player.s.ry);
        }
    }
}
