#pragma once
#include "rimba_math.hpp"
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>

namespace rimba {

enum class ItemKind { Material, Food, Tool, Put, Cup, Rod, Armor };

struct ItemDef {
    std::string id;
    std::string name;
    ItemKind kind = ItemKind::Material;
    int hunger = 0;
    int thirst = 0;
    std::string tool;
    int power = 0;
};

struct Recipe {
    std::string id;
    int count = 1;
    int gw = 1, gh = 1;
    std::vector<std::string> pattern; // row-major gw*gh ("" = empty)
    std::vector<std::pair<std::string, int>> cost;
};

enum class ObjType { Tree, Birch, AutumnTree, Pine, Cactus, Rock, Ore, Bush, Grass };

struct ObjDef {
    ObjType type;
    int hp;
    std::string tool;
    float radius;
    float height;
    bool tree;
    std::vector<std::string> drops;
    int dropMin, dropMax;
    int variants;
    int need;
};

struct FishSpecies {
    std::string id, name;
    float wMin, wMax, weight;
    uint32_t colorA, colorB, colorC;
    std::string pattern;
    float minDepth, length, height;
    int food;
};

struct RodDef {
    std::string id, name;
    int tier;
    float capacity, reelSpeed, length, castDist;
    uint32_t color;
};

struct Slot {
    std::string id;
    int n = 0;
    bool empty() const { return id.empty() || n <= 0; }
};

class GameData {
public:
    static constexpr float BagCapacity = 150.0f;

    static GameData& Get() {
        static GameData instance;
        return instance;
    }

    std::unordered_map<std::string, ItemDef> items;
    std::vector<std::string> itemOrder;
    std::vector<Recipe> recipes;
    std::unordered_map<int, ObjDef> objects;
    std::unordered_map<int, std::vector<std::pair<ObjType, float>>> spawnTable;
    std::vector<FishSpecies> fish;
    std::unordered_map<std::string, RodDef> rods;
    std::unordered_map<std::string, float> weights;

    static float AmbientTemp(Biome b) {
        switch (b) {
            case Biome::Air: return 22.0f;
            case Biome::Beach: return 27.0f;
            case Biome::Grassland: return 21.0f;
            case Biome::Forest: return 18.0f;
            case Biome::Autumn: return 13.0f;
            case Biome::Desert: return 34.0f;
            case Biome::Snow: return -9.0f;
            case Biome::Mountain: return 3.0f;
        }
        return 20.0f;
    }

    static float TreeHeight(ObjType t) {
        switch (t) {
            case ObjType::Tree: return 9.2f;
            case ObjType::Birch: return 9.6f;
            case ObjType::AutumnTree: return 8.8f;
            case ObjType::Pine: return 10.6f;
            default: return 6.0f;
        }
    }

    static int MaxStack(const std::string& id) {
        if (id == "gelas" || id == "gelasA") return 1;
        const ItemDef* d = Get().FindItem(id);
        if (d && (d->kind == ItemKind::Tool || d->kind == ItemKind::Rod || d->kind == ItemKind::Armor)) return 1;
        return 99;
    }

    float ItemWeight(const std::string& id) const {
        auto wit = weights.find(id);
        if (wit != weights.end()) return wit->second;
        auto iit = items.find(id);
        if (iit != items.end()) {
            if (iit->second.kind == ItemKind::Tool) return 1.8f;
            if (iit->second.kind == ItemKind::Rod) return 1.2f;
            if (iit->second.kind == ItemKind::Armor) return 2.5f;
        }
        return 0.35f;
    }

    static bool IsHeavy(const std::string& id) {
        return id == "batu" || id == "besi" || id == "kapak" || id == "beliung" ||
               id == "pedang" || id == "pedangB" || id == "tombak" || id == "pedang_api" ||
               id == "kapak_perang" || id == "tombak_petir" || id == "crossbow" || id == "lentera" ||
               id == "tenda" || id == "api" || id == "perahu" || id == "meja_kerja" ||
               id == "helm_besi" || id == "baju_besi" || id == "celana_besi" || id == "sepatu_besi";
    }

    bool PickSpawn(Biome b, float r, ObjType& out) const {
        auto it = spawnTable.find(static_cast<int>(b));
        if (it == spawnTable.end()) return false;
        for (const auto& kv : it->second) {
            if (r < kv.second) { out = kv.first; return true; }
        }
        return false;
    }

    const ItemDef* FindItem(const std::string& id) const {
        auto it = items.find(id);
        return it == items.end() ? nullptr : &it->second;
    }

private:
    GameData() {
        Add("kayu", "Kayu", ItemKind::Material);
        Add("batu", "Batu", ItemKind::Material);
        Add("serat", "Serat", ItemKind::Material);
        Add("besi", "Bijih Besi", ItemKind::Material);
        Add("beri", "Beri Hutan", ItemKind::Food, 9, 3);
        Add("kaktus", "Getah Kaktus", ItemKind::Food, 2, 22);
        Add("dagingM", "Daging Mentah", ItemKind::Food, 10, -2);
        Add("daging", "Daging Panggang", ItemKind::Food, 40, -2);
        Add("wol", "Wol Domba", ItemKind::Material);
        Add("kulit", "Kulit Sapi", ItemKind::Material);
        Add("busuk", "Daging Busuk", ItemKind::Food, -12, -5);
        Add("kapak", "Kapak Batu", ItemKind::Tool, 0, 0, "axe", 3);
        Add("beliung", "Beliung Batu", ItemKind::Tool, 0, 0, "pick", 3);
        Add("pedang", "Pedang Batu", ItemKind::Tool, 0, 0, "sword", 6);
        Add("pedangB", "Pedang Besi", ItemKind::Tool, 0, 0, "sword", 10);
        Add("tombak",  "Tombak Besi", ItemKind::Tool, 0, 0, "sword", 8);
        Add("busur",   "Busur Panah", ItemKind::Tool, 0, 0, "bow", 6);
        Add("pedang_api",   "Pedang Naga Api",      ItemKind::Tool, 0, 0, "sword", 18);
        Add("kapak_perang", "Kapak Perang Titan",   ItemKind::Tool, 0, 0, "axe",   22);
        Add("tombak_petir", "Tombak Petir Ratu",    ItemKind::Tool, 0, 0, "spear", 16);
        Add("crossbow",     "Busur Silang Kristal", ItemKind::Tool, 0, 0, "bow",   15);
        Add("anak_panah", "Anak Panah", ItemKind::Material);
        Add("teropong", "Teropong", ItemKind::Tool, 0, 0, "spyglass", 0);
        Add("peta",    "Peta Pulau", ItemKind::Tool, 0, 0, "map", 0);
        Add("kompas",  "Kompas Rimba", ItemKind::Tool, 0, 0, "compass", 0);
        Add("obor", "Obor", ItemKind::Put);
        Add("lentera", "Lentera Badai", ItemKind::Put);
        Add("api", "Api Unggun", ItemKind::Put);
        Add("tenda", "Tenda", ItemKind::Put);
        Add("perahu", "Kapal Nelayan", ItemKind::Put);
        Add("kapal_camp", "Kapal Camp", ItemKind::Put);
        Add("kargo_kapal", "Kargo Kapal", ItemKind::Put);
        Add("tali", "Tali", ItemKind::Material);
        Add("meja_kerja", "Meja Kerja", ItemKind::Put);
        Add("helm_besi", "Helm Kesatria", ItemKind::Armor, 0, 0, "helm", 3);
        Add("baju_besi", "Zirah Kesatria", ItemKind::Armor, 0, 0, "baju", 6);
        Add("celana_besi", "Pelindung Kaki", ItemKind::Armor, 0, 0, "celana", 5);
        Add("sepatu_besi", "Sepatu Baja", ItemKind::Armor, 0, 0, "sepatu", 3);
        Add("gelas", "Gelas", ItemKind::Cup);
        Add("gelasA", "Gelas Air", ItemKind::Food, 0, 40);

        // Minecraft-style shaped recipes (gw<=2 && gh<=2 craftable in 2x2 Bag; 3x3 needs Meja Kerja)
        AddGrid("meja_kerja", 1, {{"kayu","kayu"}, {"kayu","kayu"}});
        AddGrid("obor",       2, {{"serat"}, {"kayu"}});
        AddGrid("obor",       2, {{"busuk"}, {"kayu"}});
        AddGrid("kulit",      1, {{"busuk","busuk"}, {"kayu","serat"}});
        AddGrid("gelas",      1, {{"kayu","kayu"}, {"serat",""}});
        AddGrid("daging",     1, {{"dagingM"}, {"kayu"}});
        AddGrid("kapak",      1, {{"batu","batu"}, {"batu","kayu"}, {"","kayu"}});
        AddGrid("beliung",    1, {{"batu","batu","batu"}, {"","kayu",""}, {"","kayu",""}});
        AddGrid("pedang",     1, {{"batu"}, {"batu"}, {"kayu"}});
        AddGrid("pedangB",    1, {{"besi"}, {"besi"}, {"kayu"}});
        AddGrid("tombak",     1, {{"besi","",""}, {"","kayu",""}, {"","","kayu"}});
        AddGrid("busur",      1, {{"","kayu","serat"}, {"kayu","","serat"}, {"","kayu","serat"}});
        AddGrid("pedang_api",   1, {{"","besi",""}, {"obor","pedangB","obor"}, {"","kulit",""}});
        AddGrid("kapak_perang", 1, {{"besi","kapak","besi"}, {"besi","kayu","besi"}, {"","kayu",""}});
        AddGrid("tombak_petir", 1, {{"besi","besi","besi"}, {"","tombak",""}, {"","kayu",""}});
        AddGrid("crossbow",     1, {{"besi","busur","besi"}, {"kayu","besi","kayu"}, {"","tali",""}});
        AddGrid("anak_panah", 6, {{"batu"}, {"kayu"}, {"serat"}});
        AddGrid("teropong",   1, {{"besi",""}, {"besi","kayu"}});
        AddGrid("peta",       1, {{"kayu","serat"}, {"serat","kayu"}});
        AddGrid("kompas",     1, {{"","besi",""}, {"besi","batu","besi"}, {"","besi",""}});
        AddGrid("lentera",    1, {{"besi","besi"}, {"besi","obor"}});
        AddGrid("helm_besi",  1, {{"besi","besi","besi"}, {"besi","","besi"}});
        AddGrid("baju_besi",  1, {{"besi","","besi"}, {"besi","besi","besi"}, {"besi","besi","besi"}});
        AddGrid("celana_besi",1, {{"besi","besi","besi"}, {"besi","","besi"}, {"besi","","besi"}});
        AddGrid("sepatu_besi",1, {{"besi","","besi"}, {"besi","","besi"}});
        AddGrid("api",        1, {{"","kayu",""}, {"kayu","serat","kayu"}, {"batu","batu","batu"}});
        AddGrid("tali",       1, {{"serat","serat"}, {"serat",""}});
        AddGrid("tenda",      1, {{"","kayu",""}, {"serat","serat","serat"}, {"kayu","","kayu"}});
        AddGrid("perahu",     1, {{"kayu","serat","kayu"}, {"kayu","kayu","kayu"}});
        AddGrid("kapal_camp", 1, {{"tenda","api","meja_kerja"}, {"kayu","perahu","kayu"}});
        AddGrid("kargo_kapal",1, {{"kayu","tali","kayu"}, {"kayu","besi","kayu"}, {"kayu","kayu","kayu"}});

        objects[int(ObjType::Tree)] = {ObjType::Tree, 6, "axe", 0.6f, 99.0f, true, {"kayu"}, 3, 4, 3, 0};
        objects[int(ObjType::Birch)] = {ObjType::Birch, 5, "axe", 0.4f, 99.0f, true, {"kayu"}, 3, 4, 3, 0};
        objects[int(ObjType::AutumnTree)] = {ObjType::AutumnTree, 6, "axe", 0.6f, 99.0f, true, {"kayu"}, 3, 4, 3, 0};
        objects[int(ObjType::Pine)] = {ObjType::Pine, 6, "axe", 0.5f, 99.0f, true, {"kayu"}, 3, 4, 3, 0};
        objects[int(ObjType::Cactus)] = {ObjType::Cactus, 4, "axe", 0.5f, 99.0f, false, {"kaktus"}, 1, 2, 6, 0};
        objects[int(ObjType::Rock)] = {ObjType::Rock, 6, "pick", 0.8f, 1.0f, false, {"batu"}, 2, 3, 1, 0};
        objects[int(ObjType::Ore)] = {ObjType::Ore, 9, "pick", 0.8f, 1.0f, false, {"besi", "batu"}, 2, 3, 1, 1};
        objects[int(ObjType::Bush)] = {ObjType::Bush, 1, "", 0.7f, 1.0f, false, {"beri"}, 2, 4, 1, 0};
        objects[int(ObjType::Grass)] = {ObjType::Grass, 1, "", 0.0f, 99.0f, false, {"serat"}, 1, 2, 3, 0};

        spawnTable[int(Biome::Forest)] = {{ObjType::Tree, 0.24f}, {ObjType::Birch, 0.36f}, {ObjType::Bush, 0.48f}, {ObjType::Rock, 0.58f}, {ObjType::Grass, 0.78f}};
        spawnTable[int(Biome::Autumn)] = {{ObjType::AutumnTree, 0.24f}, {ObjType::Tree, 0.34f}, {ObjType::Bush, 0.46f}, {ObjType::Rock, 0.58f}, {ObjType::Grass, 0.76f}};
        spawnTable[int(Biome::Grassland)] = {{ObjType::Tree, 0.05f}, {ObjType::Birch, 0.09f}, {ObjType::Bush, 0.20f}, {ObjType::Rock, 0.26f}, {ObjType::Grass, 0.56f}};
        spawnTable[int(Biome::Desert)] = {{ObjType::Cactus, 0.18f}, {ObjType::Rock, 0.28f}};
        spawnTable[int(Biome::Snow)] = {{ObjType::Pine, 0.25f}, {ObjType::Rock, 0.38f}};
        spawnTable[int(Biome::Mountain)] = {{ObjType::Rock, 0.38f}, {ObjType::Ore, 0.49f}, {ObjType::Pine, 0.54f}};

        fish.push_back({"sarden", "Sarden", 0.1f, 0.4f, 30.0f, 0x2b4774, 0x6f88a8, 0xe4e9ef, "spot", 0.0f, 0.33f, 0.22f, 10});
        fish.push_back({"ikanmas", "Ikan Mas", 0.8f, 6.0f, 24.0f, 0x4a3512, 0xb8902e, 0xead79a, "scale", 0.0f, 0.30f, 0.36f, 22});
        fish.push_back({"kakap", "Kakap Perak", 1.0f, 12.0f, 20.0f, 0x3d4852, 0x9aa6b0, 0xe6eaee, "scale", 0.0f, 0.30f, 0.36f, 26});
        fish.push_back({"bass", "Bass Bergaris", 2.0f, 20.0f, 14.0f, 0x3a3a26, 0x9a9466, 0xeeeee0, "stripe", 0.0f, 0.31f, 0.27f, 30});
        fish.push_back({"salmon", "Salmon", 3.0f, 30.0f, 9.0f, 0x24324e, 0x7d8aa0, 0xeef0f2, "dot", 0.0f, 0.32f, 0.24f, 36});
        fish.push_back({"hiu", "Hiu Putih", 150.0f, 450.0f, 1.3f, 0x4c5a66, 0x6f7f8c, 0xf4f4f2, "shark", 5.0f, 0.68f, 0.22f, 80});

        rods["pancing1"] = {"pancing1", "Pancing Bambu (T1)", 1, 6.0f, 2.2f, 2.1f, 9.0f, 0x9b7a3a};
        rods["pancing2"] = {"pancing2", "Pancing Besi (T2)", 2, 24.0f, 3.0f, 2.4f, 12.0f, 0x2a3a5a};
        rods["pancing3"] = {"pancing3", "Pancing Baja (T3)", 3, 220.0f, 4.0f, 2.7f, 15.0f, 0x15151a};

        Add("pancing1", "Pancing Bambu (T1)", ItemKind::Rod);
        Add("pancing2", "Pancing Besi (T2)", ItemKind::Rod);
        Add("pancing3", "Pancing Baja (T3)", ItemKind::Rod);

        for (const auto& f : fish) {
            Add(f.id, f.name, ItemKind::Food, f.food, 4);
            Add("b_" + f.id, f.name + " Bakar", ItemKind::Food, static_cast<int>(std::round(f.food * 2.2f)), 8);
        }
        Add("gosong", "Ikan Gosong", ItemKind::Food, 3, 0);

        AddGrid("pancing1", 1, {{"","","kayu"}, {"","kayu","serat"}, {"kayu","","serat"}});
        AddGrid("pancing2", 1, {{"","","besi"}, {"","besi","serat"}, {"besi","","serat"}});
        AddGrid("pancing3", 1, {{"","","besi"}, {"","besi","kulit"}, {"besi","","wol"}});

        weights["kayu"] = 1.0f; weights["batu"] = 1.6f; weights["besi"] = 2.4f;
        weights["tenda"] = 6.0f; weights["perahu"] = 14.0f; weights["kapal_camp"] = 22.0f; weights["kargo_kapal"] = 10.0f; weights["tali"] = 0.25f; weights["api"] = 3.0f; weights["meja_kerja"] = 3.0f;
        weights["serat"] = 0.2f; weights["beri"] = 0.15f; weights["kaktus"] = 0.4f; weights["obor"] = 0.6f;
        weights["lentera"] = 0.8f; weights["anak_panah"] = 0.08f; weights["peta"] = 0.15f; weights["kompas"] = 0.35f; weights["teropong"] = 0.6f;
        weights["pedang_api"] = 2.4f; weights["kapak_perang"] = 2.8f; weights["tombak_petir"] = 2.2f; weights["crossbow"] = 2.0f;
    }

    void Add(const std::string& id, const std::string& name, ItemKind k, int h = 0, int th = 0, const std::string& t = "", int p = 0) {
        if (items.find(id) == items.end()) itemOrder.push_back(id);
        items[id] = {id, name, k, h, th, t, p};
    }
    void AddGrid(const std::string& id, int cnt, const std::vector<std::vector<std::string>>& rows) {
        int r0 = 9, r1 = -1, c0 = 9, c1 = -1;
        for (int r = 0; r < int(rows.size()); ++r) {
            for (int c = 0; c < int(rows[r].size()); ++c) {
                if (!rows[r][c].empty()) { r0 = std::min(r0, r); r1 = std::max(r1, r); c0 = std::min(c0, c); c1 = std::max(c1, c); }
            }
        }
        Recipe rec; rec.id = id; rec.count = cnt;
        if (r1 >= r0 && c1 >= c0) {
            rec.gw = c1 - c0 + 1;
            rec.gh = r1 - r0 + 1;
            rec.pattern.resize(size_t(rec.gw * rec.gh));
            std::unordered_map<std::string, int> counts;
            for (int r = r0; r <= r1; ++r) {
                for (int c = c0; c <= c1; ++c) {
                    std::string tok = (c < int(rows[r].size())) ? rows[r][c] : "";
                    rec.pattern[(r - r0) * rec.gw + (c - c0)] = tok;
                    if (!tok.empty()) counts[tok]++;
                }
            }
            for (const auto& kv : counts) rec.cost.push_back(kv);
        }
        recipes.push_back(std::move(rec));
    }
};

class Inventory {
public:
    static constexpr int Size = 36;    // 9 Hotbar + 27 Backpack (Minecraft layout)
    static constexpr int Hotbar = 9;
    Slot slots[Size];
    Slot armor[4];     // 0=helm, 1=baju, 2=celana, 3=sepatu
    Slot craftGrid[9]; // 3x3 (2x2 uses indices 0,1 and 3,4)
    Slot cursor;
    int held = -1;
    bool dirty = true;
    std::string lastToast;

    static int ArmorSlotFor(const std::string& id) {
        const ItemDef* d = GameData::Get().FindItem(id);
        if (!d || d->kind != ItemKind::Armor) return -1;
        if (d->tool == "helm") return 0;
        if (d->tool == "baju") return 1;
        if (d->tool == "celana") return 2;
        if (d->tool == "sepatu") return 3;
        return -1;
    }

    int TotalDefense() const {
        int def = 0;
        for (int i = 0; i < 4; ++i) {
            if (armor[i].empty()) continue;
            const ItemDef* d = GameData::Get().FindItem(armor[i].id);
            if (d && d->kind == ItemKind::Armor) def += d->power;
        }
        return def;
    }

    void Clear() {
        for (int i = 0; i < Size; ++i) slots[i] = Slot{};
        for (int i = 0; i < 4; ++i) armor[i] = Slot{};
        for (int i = 0; i < 9; ++i) craftGrid[i] = Slot{};
        cursor = Slot{};
        held = -1; dirty = true;
    }

    std::string HeldId() const {
        return (held >= 0 && held < Size && !slots[held].empty()) ? slots[held].id : "";
    }

    int Count(const std::string& id) const {
        int c = 0;
        for (int i = 0; i < Size; ++i) if (!slots[i].empty() && slots[i].id == id) c += slots[i].n;
        return c;
    }

    int FreeRoom(const std::string& id) const {
        int mx = GameData::MaxStack(id), f = 0;
        for (int i = 0; i < Size; ++i) {
            if (slots[i].empty()) f += mx;
            else if (slots[i].id == id) f += std::max(0, mx - slots[i].n);
        }
        return f;
    }

    int Add(const std::string& id, int n, std::string* feedOut = nullptr) {
        int mx = GameData::MaxStack(id), left = n;
        for (int i = 0; i < Size && left > 0; ++i) {
            if (!slots[i].empty() && slots[i].id == id && slots[i].n < mx) {
                int a = std::min(left, mx - slots[i].n);
                slots[i].n += a; left -= a;
            }
        }
        for (int i = 0; i < Size && left > 0; ++i) {
            if (slots[i].empty()) {
                int a = std::min(left, mx);
                slots[i] = {id, a};
                left -= a;
            }
        }
        dirty = true;
        if (feedOut) {
            if (n - left > 0) {
                const ItemDef* d = GameData::Get().FindItem(id);
                *feedOut = "+" + std::to_string(n - left) + " " + (d ? d->name : id);
            } else if (left > 0) {
                *feedOut = "Tas penuh!";
            }
        }
        return left;
    }

    void Remove(const std::string& id, int n) {
        for (int i = 0; i < Size && n > 0; ++i) {
            if (!slots[i].empty() && slots[i].id == id) {
                int a = std::min(n, slots[i].n);
                slots[i].n -= a; n -= a;
                if (slots[i].n <= 0) {
                    slots[i] = Slot{};
                    if (held == i) held = -1;
                }
            }
        }
        dirty = true;
    }

    float BagWeight() const {
        float w = 0.0f;
        const GameData& gd = GameData::Get();
        for (int i = 0; i < Size; ++i) if (!slots[i].empty()) w += slots[i].n * gd.ItemWeight(slots[i].id);
        return w;
    }

    float BagK() const {
        return std::max(0.0f, (BagWeight() / GameData::BagCapacity - 0.5f) * 2.0f);
    }

    void MoveSlot(int a, int b) {
        if (a == b || a < 0 || b < 0 || a >= Size || b >= Size || slots[a].empty()) return;
        Slot& A = slots[a];
        Slot& B = slots[b];
        int mx = GameData::MaxStack(A.id);
        if (!B.empty() && B.id == A.id && B.n < mx) {
            int t = std::min(A.n, mx - B.n);
            if (t > 0) {
                B.n += t; A.n -= t;
                if (A.n <= 0) { A = Slot{}; if (held == a) held = b; }
                dirty = true;
                return;
            }
        }
        std::swap(A, B);
        if (held == a) held = b;
        else if (held == b) held = a;
        dirty = true;
    }

    bool CanCraft(const Recipe& r) const {
        for (const auto& kv : r.cost) if (Count(kv.first) < kv.second) return false;
        return true;
    }

    int CraftCount(const Recipe& r) const {
        int n = 999999;
        for (const auto& kv : r.cost) n = std::min(n, Count(kv.first) / kv.second);
        return n;
    }

    bool Craft(const Recipe& r, bool max, std::string* feedOut = nullptr) {
        int per = std::max(1, r.count);
        int n = max ? CraftCount(r) : 1;
        n = std::min(n, FreeRoom(r.id) / per);
        if (n < 1) { if (feedOut) *feedOut = "Tas penuh!"; return false; }
        for (const auto& kv : r.cost) Remove(kv.first, kv.second * n);
        Add(r.id, per * n, feedOut);
        return true;
    }

    const Recipe* MatchCraft(bool is3x3) const {
        int c0 = 9, c1 = -1, r0 = 9, r1 = -1;
        int dim = is3x3 ? 3 : 2;
        for (int r = 0; r < dim; ++r) {
            for (int c = 0; c < dim; ++c) {
                if (!craftGrid[r * 3 + c].empty()) {
                    r0 = std::min(r0, r); r1 = std::max(r1, r);
                    c0 = std::min(c0, c); c1 = std::max(c1, c);
                }
            }
        }
        if (r1 < r0 || c1 < c0) return nullptr;
        int gw = c1 - c0 + 1, gh = r1 - r0 + 1;
        for (const auto& rec : GameData::Get().recipes) {
            if (!is3x3 && (rec.gw > 2 || rec.gh > 2)) continue;
            if (rec.gw != gw || rec.gh != gh) continue;
            bool matchNormal = true, matchMirror = true;
            for (int r = 0; r < gh; ++r) {
                for (int c = 0; c < gw; ++c) {
                    const std::string& gId = craftGrid[(r0 + r) * 3 + (c0 + c)].id;
                    if (gId != rec.pattern[r * gw + c]) matchNormal = false;
                    if (gId != rec.pattern[r * gw + (gw - 1 - c)]) matchMirror = false;
                }
            }
            if (matchNormal || matchMirror) return &rec;
        }
        return nullptr;
    }

    bool AutoFillCraft(const Recipe& r, bool is3x3, std::string* feedOut = nullptr) {
        ReturnCraftGrid();
        if (!is3x3 && (r.gw > 2 || r.gh > 2)) {
            if (feedOut) *feedOut = "Butuh Meja Kerja (3x3)!";
            return false;
        }
        if (!CanCraft(r)) {
            if (feedOut) *feedOut = "Bahan belum cukup!";
            return false;
        }
        for (int row = 0; row < r.gh; ++row) {
            for (int col = 0; col < r.gw; ++col) {
                const std::string& need = r.pattern[row * r.gw + col];
                if (need.empty()) continue;
                Remove(need, 1);
                craftGrid[row * 3 + col] = {need, 1};
            }
        }
        dirty = true;
        return true;
    }

    bool TakeCraftOutput(bool is3x3, bool takeAll, std::string* feedOut = nullptr) {
        const Recipe* rec = MatchCraft(is3x3);
        if (!rec) return false;
        int maxBatches = 999999;
        int dim = is3x3 ? 3 : 2;
        for (int r = 0; r < dim; ++r) for (int c = 0; c < dim; ++c) {
            const Slot& s = craftGrid[r * 3 + c];
            if (!s.empty()) maxBatches = std::min(maxBatches, s.n);
        }
        if (maxBatches <= 0 || maxBatches > 99) maxBatches = 1;
        int per = std::max(1, rec->count);
        int batches = takeAll ? maxBatches : 1;
        int outMax = GameData::MaxStack(rec->id);
        int freeSlots = (takeAll ? FreeRoom(rec->id) / per : (cursor.empty() ? 1 : (cursor.id == rec->id ? std::max(0, (outMax - cursor.n) / per) : FreeRoom(rec->id) / per)));
        batches = std::min(batches, freeSlots);
        if (batches < 1) { if (feedOut) *feedOut = "Tas/tangan penuh!"; return false; }

        for (int r = 0; r < dim; ++r) for (int c = 0; c < dim; ++c) {
            Slot& s = craftGrid[r * 3 + c];
            if (!s.empty()) {
                s.n -= batches;
                if (s.n <= 0) s = Slot{};
            }
        }
        int totalOut = batches * per;
        if (!takeAll && (cursor.empty() || (cursor.id == rec->id && cursor.n + totalOut <= outMax))) {
            cursor.id = rec->id;
            cursor.n += totalOut;
        } else {
            Add(rec->id, totalOut, feedOut);
        }
        dirty = true;
        if (feedOut && feedOut->empty()) {
            const ItemDef* d = GameData::Get().FindItem(rec->id);
            *feedOut = "Dibuat " + std::to_string(totalOut) + " " + (d ? d->name : rec->id);
        }
        return true;
    }

    void ReturnCraftGrid(const std::function<void(const std::string&, int)>& dropFn = nullptr) {
        auto putBack = [&](Slot& s) {
            if (s.empty()) return;
            int left = Add(s.id, s.n);
            if (left > 0 && dropFn) dropFn(s.id, left);
            s = Slot{};
        };
        for (int i = 0; i < 9; ++i) putBack(craftGrid[i]);
        putBack(cursor);
    }

    void ClickSlot(Slot& target, int splitMode, const std::string& onlyArmorKind = "") {
        auto allowed = [&](const std::string& id) {
            if (onlyArmorKind.empty()) return true;
            const ItemDef* d = GameData::Get().FindItem(id);
            return d && d->kind == ItemKind::Armor && d->tool == onlyArmorKind;
        };
        if (splitMode == 1) { // Split ÷2 pickup / place 1
            if (cursor.empty() && !target.empty()) {
                int take = (target.n + 1) / 2;
                cursor = {target.id, take};
                target.n -= take;
                if (target.n <= 0) target = Slot{};
            } else if (!cursor.empty() && allowed(cursor.id)) {
                int mx = GameData::MaxStack(cursor.id);
                if (target.empty()) {
                    target = {cursor.id, 1};
                    cursor.n -= 1;
                } else if (target.id == cursor.id && target.n < mx) {
                    target.n += 1;
                    cursor.n -= 1;
                }
                if (cursor.n <= 0) cursor = Slot{};
            }
            dirty = true;
            return;
        }
        if (splitMode == 2) { // 1-per-tap mode
            if (cursor.empty() && !target.empty()) {
                cursor = {target.id, 1};
                target.n -= 1;
                if (target.n <= 0) target = Slot{};
            } else if (!cursor.empty() && allowed(cursor.id)) {
                int mx = GameData::MaxStack(cursor.id);
                if (target.empty()) {
                    target = {cursor.id, 1};
                    cursor.n -= 1;
                } else if (target.id == cursor.id && target.n < mx) {
                    target.n += 1;
                    cursor.n -= 1;
                }
                if (cursor.n <= 0) cursor = Slot{};
            }
            dirty = true;
            return;
        }
        // Normal Minecraft Left-Click
        if (cursor.empty()) {
            if (!target.empty()) { cursor = target; target = Slot{}; }
        } else if (allowed(cursor.id)) {
            int mx = GameData::MaxStack(cursor.id);
            if (target.empty()) {
                target = cursor;
                cursor = Slot{};
            } else if (target.id == cursor.id && target.n < mx) {
                int put = std::min(cursor.n, mx - target.n);
                target.n += put;
                cursor.n -= put;
                if (cursor.n <= 0) cursor = Slot{};
            } else {
                std::swap(target, cursor);
            }
        }
        dirty = true;
    }

    void QuickEquipOrMove(int slotIdx) {
        if (slotIdx < 0 || slotIdx >= Size || slots[slotIdx].empty()) return;
        int as = ArmorSlotFor(slots[slotIdx].id);
        if (as >= 0) {
            std::swap(armor[as], slots[slotIdx]);
            if (held == slotIdx) held = -1;
            dirty = true;
            return;
        }
        int lo = (slotIdx < Hotbar) ? Hotbar : 0;
        int hi = (slotIdx < Hotbar) ? Size : Hotbar;
        for (int q = lo; q < hi; ++q) {
            if (!slots[q].empty() && slots[q].id == slots[slotIdx].id && slots[q].n < GameData::MaxStack(slots[q].id)) {
                MoveSlot(slotIdx, q);
                if (slots[slotIdx].empty()) return;
            }
        }
        for (int q = lo; q < hi; ++q) {
            if (slots[q].empty()) { MoveSlot(slotIdx, q); return; }
        }
    }
};

} // namespace rimba
