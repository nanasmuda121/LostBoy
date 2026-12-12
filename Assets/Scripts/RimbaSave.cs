using System;
using System.Collections.Generic;
using System.IO;
using UnityEngine;

namespace RimbaSunyi
{
    [Serializable] public class WorldEntry { public string id; public string name; public int day; public long t; public string n; public int D; }
    [Serializable] public class WorldList { public List<WorldEntry> worlds = new List<WorldEntry>(); }

    [Serializable]
    public class PlacedData
    {
        public string id;
        public float x, z, ry, fuel;
        public PlacedData(string id, float x, float z, float ry, float fuel)
        {
            this.id = id; this.x = x; this.z = z; this.ry = ry; this.fuel = fuel;
        }
    }

    [Serializable] public class DropData { public string id; public int n; public float x, z; }

    [Serializable]
    public class SaveData
    {
        public uint seed;
        public float[] p;
        public float T;
        public int day;
        public Slot[] inv;
        public int hd;
        public string[] removed;
        public PlacedData[] pl;
        public float[] spawn;
        public float[] bd;
        public int D;
        public string n;
        public int dc, wc;
        public float[] wx;
        public float[] q;
        public DropData[] dr;
    }

    [Serializable]
    public class SettingsData
    {
        public bool music = true, sfx = true, vib = true, cloud = true, fps = false, left = false, auto = true, clk = true, dc = true, wc = true;
        public float vol = 0.7f, gfx = 1f, res = 1f, sens = 1f, joy = 1f, zoom = 1f, dark = 0.85f, view = 1f;
    }

    public static class SaveSystem
    {
        private static string Dir { get { return Application.persistentDataPath; } }
        private static string WorldPath(string id) { return Path.Combine(Dir, "rs3d_w_" + id + ".json"); }
        private static string IndexPath { get { return Path.Combine(Dir, "rs3d_worlds.json"); } }
        public static string SettingsPath { get { return Path.Combine(Dir, "rs3d_settings.json"); } }

        public static WorldList LoadIndex()
        {
            try
            {
                if (!File.Exists(IndexPath)) return new WorldList();
                return JsonUtility.FromJson<WorldList>(File.ReadAllText(IndexPath)) ?? new WorldList();
            }
            catch (Exception) { return new WorldList(); }
        }

        public static void SaveIndex(WorldList l)
        {
            try { File.WriteAllText(IndexPath, JsonUtility.ToJson(l)); }
            catch (Exception e) { Debug.LogWarning(e.Message); }
        }

        public static SaveData LoadWorld(string id)
        {
            try
            {
                if (!File.Exists(WorldPath(id))) return null;
                return JsonUtility.FromJson<SaveData>(File.ReadAllText(WorldPath(id)));
            }
            catch (Exception) { return null; }
        }

        public static void SaveWorld(string id, SaveData d)
        {
            try { File.WriteAllText(WorldPath(id), JsonUtility.ToJson(d)); }
            catch (Exception e) { Debug.LogWarning(e.Message); }
        }

        public static void DeleteWorld(string id)
        {
            try { if (File.Exists(WorldPath(id))) File.Delete(WorldPath(id)); } catch (Exception) { }
            WorldList l = LoadIndex();
            l.worlds.RemoveAll(w => w.id == id);
            SaveIndex(l);
        }

        public static SettingsData LoadSettings()
        {
            try
            {
                if (!File.Exists(SettingsPath)) return new SettingsData();
                return JsonUtility.FromJson<SettingsData>(File.ReadAllText(SettingsPath)) ?? new SettingsData();
            }
            catch (Exception) { return new SettingsData(); }
        }

        public static void SaveSettings(SettingsData s)
        {
            try { File.WriteAllText(SettingsPath, JsonUtility.ToJson(s)); } catch (Exception) { }
        }
    }
}
