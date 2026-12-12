using System.Collections.Generic;
using UnityEngine;

namespace RimbaSunyi
{
    public enum ItemKind { Material, Food, Tool, Put, Cup, Rod }

    public sealed class ItemDef
    {
        public string id;
        public string name;
        public ItemKind kind;
        public int hunger;
        public int thirst;
        public string tool;
        public int power;
        public ItemDef(string id, string name, ItemKind kind, int hunger = 0, int thirst = 0, string tool = null, int power = 0)
        {
            this.id = id; this.name = name; this.kind = kind;
            this.hunger = hunger; this.thirst = thirst; this.tool = tool; this.power = power;
        }
    }

    public sealed class Recipe
    {
        public string id;
        public Dictionary<string, int> cost;
        public int count;
        public Recipe(string id, Dictionary<string, int> cost, int count = 1)
        {
            this.id = id; this.cost = cost; this.count = count;
        }
    }

    public enum ObjType { Tree, Birch, AutumnTree, Pine, Cactus, Rock, Ore, Bush, Grass }

    public sealed class ObjDef
    {
        public ObjType type;
        public int hp;
        public string tool;
        public int need;
        public float radius;
        public float height;
        public bool tree;
        public string[] dropIds;
        public Vector2Int dropRange;
        public int variantCount;
        public ObjDef(ObjType type, int hp, string tool, float radius, float height, bool tree, string[] drops, Vector2Int range, int variants, int need = 0)
        {
            this.type = type; this.hp = hp; this.tool = tool; this.radius = radius; this.height = height;
            this.tree = tree; this.dropIds = drops; this.dropRange = range; this.variantCount = variants; this.need = need;
        }
    }

    public sealed class FishSpecies
    {
        public string id, name;
        public float wMin, wMax;
        public float weight;
        public int colorA, colorB, colorC;
        public string pattern;
        public float minDepth;
        public float length;
        public float height;
        public int food;
        public FishSpecies(string id, string name, float wMin, float wMax, float weight, int a, int b, int c,
            string pattern, float minDepth, float len, float height, int food)
        {
            this.id = id; this.name = name; this.wMin = wMin; this.wMax = wMax; this.weight = weight;
            this.colorA = a; this.colorB = b; this.colorC = c; this.pattern = pattern;
            this.minDepth = minDepth; this.length = len; this.height = height; this.food = food;
        }
    }

    public sealed class RodDef
    {
        public string id, name;
        public int tier;
        public float capacity;
        public float reelSpeed;
        public float length;
        public float cast;
        public int color;
        public RodDef(string id, string name, int tier, float cap, float rs, float len, float cast, int color)
        {
            this.id = id; this.name = name; this.tier = tier; this.capacity = cap;
            this.reelSpeed = rs; this.length = len; this.cast = cast; this.color = color;
        }
    }

    public static class GameData
    {
        public static readonly Dictionary<string, ItemDef> Items = new Dictionary<string, ItemDef>();
        public static readonly List<Recipe> Recipes = new List<Recipe>();
        public static readonly Dictionary<ObjType, ObjDef> Objects = new Dictionary<ObjType, ObjDef>();
        public static readonly Dictionary<Biome, List<KeyValuePair<ObjType, float>>> SpawnTable = new Dictionary<Biome, List<KeyValuePair<ObjType, float>>>();
        public static readonly List<FishSpecies> Fish = new List<FishSpecies>();
        public static readonly Dictionary<string, RodDef> Rods = new Dictionary<string, RodDef>();
        public static readonly Dictionary<string, float> ItemWeights = new Dictionary<string, float>();
        public const float BagCapacity = 150f;

        public static readonly Dictionary<Biome, float> Ambient = new Dictionary<Biome, float>
        {
            { Biome.Air, 22 }, { Biome.Beach, 27 }, { Biome.Grassland, 21 }, { Biome.Forest, 18 },
            { Biome.Autumn, 13 }, { Biome.Desert, 34 }, { Biome.Snow, -9 }, { Biome.Mountain, 3 }
        };

        public static readonly Dictionary<ObjType, float> TreeHeight = new Dictionary<ObjType, float>
        {
            { ObjType.Tree, 7f }, { ObjType.Birch, 6.5f }, { ObjType.AutumnTree, 7f }, { ObjType.Pine, 9f }
        };

        static GameData()
        {
            Add("kayu", "Kayu", ItemKind.Material);
            Add("batu", "Batu", ItemKind.Material);
            Add("serat", "Serat", ItemKind.Material);
            Add("besi", "Bijih Besi", ItemKind.Material);
            Add("beri", "Beri Hutan", ItemKind.Food, 9, 3);
            Add("kaktus", "Getah Kaktus", ItemKind.Food, 2, 22);
            Add("kapak", "Kapak Batu", ItemKind.Tool, tool: "axe", power: 3);
            Add("beliung", "Beliung Batu", ItemKind.Tool, tool: "pick", power: 3);
            Add("pedang", "Pedang Batu", ItemKind.Tool, tool: "sword", power: 6);
            Add("pedangB", "Pedang Besi", ItemKind.Tool, tool: "sword", power: 10);
            Add("obor", "Obor", ItemKind.Put);
            Add("api", "Api Unggun", ItemKind.Put);
            Add("tenda", "Tenda", ItemKind.Put);
            Add("perahu", "Kapal Nelayan", ItemKind.Put);
            Add("gelas", "Gelas", ItemKind.Cup);
            Add("gelasA", "Gelas Air", ItemKind.Food, 0, 40);

            AddRecipe("kapak", 1, "kayu", 3, "batu", 2, "serat", 2);
            AddRecipe("beliung", 1, "kayu", 3, "batu", 3, "serat", 2);
            AddRecipe("pedang", 1, "kayu", 2, "batu", 3, "serat", 2);
            AddRecipe("pedangB", 1, "kayu", 2, "besi", 4, "serat", 2);
            AddRecipe("obor", 2, "kayu", 1, "serat", 1);
            AddRecipe("api", 1, "kayu", 5, "batu", 3);
            AddRecipe("tenda", 1, "kayu", 6, "serat", 8);
            AddRecipe("gelas", 1, "kayu", 2, "serat", 1);
            AddRecipe("perahu", 1, "kayu", 20, "serat", 10);

            Objects[ObjType.Tree] = new ObjDef(ObjType.Tree, 6, "axe", 0.6f, 99f, true, new[] { "kayu" }, new Vector2Int(3, 4), 3);
            Objects[ObjType.Birch] = new ObjDef(ObjType.Birch, 5, "axe", 0.4f, 99f, true, new[] { "kayu" }, new Vector2Int(3, 4), 3);
            Objects[ObjType.AutumnTree] = new ObjDef(ObjType.AutumnTree, 6, "axe", 0.6f, 99f, true, new[] { "kayu" }, new Vector2Int(3, 4), 3);
            Objects[ObjType.Pine] = new ObjDef(ObjType.Pine, 6, "axe", 0.5f, 99f, true, new[] { "kayu" }, new Vector2Int(3, 4), 3);
            Objects[ObjType.Cactus] = new ObjDef(ObjType.Cactus, 4, "axe", 0.5f, 99f, false, new[] { "kaktus" }, new Vector2Int(1, 2), 6);
            Objects[ObjType.Rock] = new ObjDef(ObjType.Rock, 6, "pick", 0.8f, 1f, false, new[] { "batu" }, new Vector2Int(2, 3), 1);
            Objects[ObjType.Ore] = new ObjDef(ObjType.Ore, 9, "pick", 0.8f, 1f, false, new[] { "besi", "batu" }, new Vector2Int(2, 3), 1, 1);
            Objects[ObjType.Bush] = new ObjDef(ObjType.Bush, 1, null, 0.7f, 1f, false, new[] { "beri" }, new Vector2Int(2, 4), 1);
            Objects[ObjType.Grass] = new ObjDef(ObjType.Grass, 1, null, 0f, 99f, false, new[] { "serat" }, new Vector2Int(1, 2), 3);

            Table(Biome.Forest, ObjType.Tree, 0.34f, ObjType.Birch, 0.50f, ObjType.Bush, 0.62f, ObjType.Rock, 0.70f, ObjType.Grass, 0.85f);
            Table(Biome.Autumn, ObjType.AutumnTree, 0.35f, ObjType.Tree, 0.45f, ObjType.Bush, 0.55f, ObjType.Rock, 0.65f, ObjType.Grass, 0.80f);
            Table(Biome.Grassland, ObjType.Tree, 0.06f, ObjType.Birch, 0.10f, ObjType.Bush, 0.22f, ObjType.Rock, 0.27f, ObjType.Grass, 0.60f);
            Table(Biome.Desert, ObjType.Cactus, 0.20f, ObjType.Rock, 0.30f);
            Table(Biome.Snow, ObjType.Pine, 0.35f, ObjType.Rock, 0.45f);
            Table(Biome.Mountain, ObjType.Rock, 0.40f, ObjType.Ore, 0.50f, ObjType.Pine, 0.55f);

            Fish.Add(new FishSpecies("sarden", "Sarden", 0.1f, 0.4f, 30f, 0x2b4774, 0x6f88a8, 0xe4e9ef, "spot", 0f, 0.33f, 0.22f, 10));
            Fish.Add(new FishSpecies("ikanmas", "Ikan Mas", 0.8f, 6f, 24f, 0x4a3512, 0xb8902e, 0xead79a, "scale", 0f, 0.30f, 0.36f, 22));
            Fish.Add(new FishSpecies("kakap", "Kakap Perak", 1f, 12f, 20f, 0x3d4852, 0x9aa6b0, 0xe6eaee, "scale", 0f, 0.30f, 0.36f, 26));
            Fish.Add(new FishSpecies("bass", "Bass Bergaris", 2f, 20f, 14f, 0x3a3a26, 0x9a9466, 0xeeeee0, "stripe", 0f, 0.31f, 0.27f, 30));
            Fish.Add(new FishSpecies("salmon", "Salmon", 3f, 30f, 9f, 0x24324e, 0x7d8aa0, 0xeef0f2, "dot", 0f, 0.32f, 0.24f, 36));
            Fish.Add(new FishSpecies("hiu", "Hiu Putih", 150f, 450f, 1.3f, 0x4c5a66, 0x6f7f8c, 0xf4f4f2, "shark", 5f, 0.68f, 0.22f, 80));

            Rods["pancing1"] = new RodDef("pancing1", "Pancing Bambu (T1)", 1, 6f, 2.2f, 2.1f, 9f, 0x9b7a3a);
            Rods["pancing2"] = new RodDef("pancing2", "Pancing Besi (T2)", 2, 24f, 3f, 2.4f, 12f, 0x2a3a5a);
            Rods["pancing3"] = new RodDef("pancing3", "Pancing Baja (T3)", 3, 220f, 4f, 2.7f, 15f, 0x15151a);

            Add("pancing1", "Pancing Bambu (T1)", ItemKind.Rod);
            Add("pancing2", "Pancing Besi (T2)", ItemKind.Rod);
            Add("pancing3", "Pancing Baja (T3)", ItemKind.Rod);

            foreach (var f in Fish)
            {
                Add(f.id, f.name, ItemKind.Food, f.food, 4);
                Add("b_" + f.id, f.name + " Bakar", ItemKind.Food, Mathf.RoundToInt(f.food * 2.2f), 8);
            }
            Add("gosong", "Ikan Gosong", ItemKind.Food, 3, 0);

            AddRecipe("pancing1", 1, "kayu", 3, "serat", 4);
            AddRecipe("pancing2", 1, "kayu", 3, "besi", 3, "serat", 6);
            AddRecipe("pancing3", 1, "kayu", 2, "besi", 8, "serat", 10);

            ItemWeights["kayu"] = 1f;
            ItemWeights["batu"] = 1.6f;
            ItemWeights["besi"] = 2.4f;
            ItemWeights["tenda"] = 6f;
            ItemWeights["perahu"] = 14f;
            ItemWeights["api"] = 3f;
            ItemWeights["serat"] = 0.2f;
            ItemWeights["beri"] = 0.15f;
            ItemWeights["kaktus"] = 0.4f;
            ItemWeights["obor"] = 0.6f;
        }

        private static void Add(string id, string name, ItemKind kind, int hunger = 0, int thirst = 0, string tool = null, int power = 0)
        {
            Items[id] = new ItemDef(id, name, kind, hunger, thirst, tool, power);
        }

        private static void AddRecipe(string id, int count, params object[] pairs)
        {
            var d = new Dictionary<string, int>();
            for (int i = 0; i < pairs.Length; i += 2) d[(string)pairs[i]] = (int)pairs[i + 1];
            Recipes.Add(new Recipe(id, d, count));
        }

        private static void Table(Biome b, params object[] pairs)
        {
            var list = new List<KeyValuePair<ObjType, float>>();
            for (int i = 0; i < pairs.Length; i += 2) list.Add(new KeyValuePair<ObjType, float>((ObjType)pairs[i], (float)pairs[i + 1]));
            SpawnTable[b] = list;
        }

        public static ObjType? Pick(Biome b, float r)
        {
            List<KeyValuePair<ObjType, float>> t;
            if (!SpawnTable.TryGetValue(b, out t)) return null;
            for (int i = 0; i < t.Count; i++) if (r < t[i].Value) return t[i].Key;
            return null;
        }

        public static int MaxStack(string id) { return id == "gelas" || id == "gelasA" ? 1 : 99; }

        public static float ItemWeight(string id)
        {
            float w;
            if (ItemWeights.TryGetValue(id, out w)) return w;
            ItemDef it;
            if (Items.TryGetValue(id, out it))
            {
                if (it.kind == ItemKind.Tool) return 1.8f;
                if (it.kind == ItemKind.Rod) return 1.2f;
            }
            return 0.35f;
        }

        public static bool IsHeavy(string id)
        {
            return id == "batu" || id == "besi" || id == "kapak" || id == "beliung" ||
                   id == "pedang" || id == "pedangB" || id == "tenda" || id == "api" || id == "perahu";
        }
    }
}
