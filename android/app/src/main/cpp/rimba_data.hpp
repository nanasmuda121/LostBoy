#pragma once
#include "rimba_math.hpp"
#include <string>
#include <vector>
#include <unordered_map>

namespace rimba {

enum class ItemKind { Material, Food, Tool, Put, Cup, Rod };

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
            case ObjType::Tree: return 7.0f;
            case ObjType::Birch: return 6.5f;
            case ObjType::AutumnTree: return 7.0f;
            case ObjType::Pine: return 9.0f;
            default: return 6.0f;
        }
    }

    static int MaxStack(const std::string& id) {
        return (id == "gelas" || id == "gelasA") ? 1 : 99;
    }

    float ItemWeight(const std::string& id) const {
        auto wit = weights.find(id);
        if (wit != weights.end()) return wit->second;
        auto iit = items.find(id);
        if (iit != items.end()) {
            if (iit->second.kind == ItemKind::Tool) return 1.8f;
            if (iit->second.kind == ItemKind::Rod) return 1.2f;
        }
        return 0.35f;
    }

    static bool IsHeavy(const std::string& id) {
        return id == "batu" || id == "besi" || id == "kapak" || id == "beliung" ||
               id == "pedang" || id == "pedangB" || id == "tenda" || id == "api" || id == "perahu";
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
        Add("obor", "Obor", ItemKind::Put);
        Add("api", "Api Unggun", ItemKind::Put);
        Add("tenda", "Tenda", ItemKind::Put);
        Add("perahu", "Kapal Nelayan", ItemKind::Put);
        Add("gelas", "Gelas", ItemKind::Cup);
        Add("gelasA", "Gelas Air", ItemKind::Food, 0, 40);

        AddRecipe("kapak", 1, {{"kayu", 3}, {"batu", 2}, {"serat", 2}});
        AddRecipe("beliung", 1, {{"kayu", 3}, {"batu", 3}, {"serat", 2}});
        AddRecipe("pedang", 1, {{"kayu", 2}, {"batu", 3}, {"serat", 2}});
        AddRecipe("pedangB", 1, {{"kayu", 2}, {"besi", 4}, {"serat", 2}});
        AddRecipe("obor", 2, {{"kayu", 1}, {"serat", 1}});
        AddRecipe("api", 1, {{"kayu", 5}, {"batu", 3}});
        AddRecipe("tenda", 1, {{"kayu", 6}, {"serat", 8}});
        AddRecipe("daging", 1, {{"dagingM", 1}, {"kayu", 1}});
        AddRecipe("gelas", 1, {{"kayu", 2}, {"serat", 1}});
        AddRecipe("perahu", 1, {{"kayu", 20}, {"serat", 10}});

        objects[int(ObjType::Tree)] = {ObjType::Tree, 6, "axe", 0.6f, 99.0f, true, {"kayu"}, 3, 4, 3, 0};
        objects[int(ObjType::Birch)] = {ObjType::Birch, 5, "axe", 0.4f, 99.0f, true, {"kayu"}, 3, 4, 3, 0};
        objects[int(ObjType::AutumnTree)] = {ObjType::AutumnTree, 6, "axe", 0.6f, 99.0f, true, {"kayu"}, 3, 4, 3, 0};
        objects[int(ObjType::Pine)] = {ObjType::Pine, 6, "axe", 0.5f, 99.0f, true, {"kayu"}, 3, 4, 3, 0};
        objects[int(ObjType::Cactus)] = {ObjType::Cactus, 4, "axe", 0.5f, 99.0f, false, {"kaktus"}, 1, 2, 6, 0};
        objects[int(ObjType::Rock)] = {ObjType::Rock, 6, "pick", 0.8f, 1.0f, false, {"batu"}, 2, 3, 1, 0};
        objects[int(ObjType::Ore)] = {ObjType::Ore, 9, "pick", 0.8f, 1.0f, false, {"besi", "batu"}, 2, 3, 1, 1};
        objects[int(ObjType::Bush)] = {ObjType::Bush, 1, "", 0.7f, 1.0f, false, {"beri"}, 2, 4, 1, 0};
        objects[int(ObjType::Grass)] = {ObjType::Grass, 1, "", 0.0f, 99.0f, false, {"serat"}, 1, 2, 3, 0};

        spawnTable[int(Biome::Forest)] = {{ObjType::Tree, 0.34f}, {ObjType::Birch, 0.50f}, {ObjType::Bush, 0.62f}, {ObjType::Rock, 0.70f}, {ObjType::Grass, 0.85f}};
        spawnTable[int(Biome::Autumn)] = {{ObjType::AutumnTree, 0.35f}, {ObjType::Tree, 0.45f}, {ObjType::Bush, 0.55f}, {ObjType::Rock, 0.65f}, {ObjType::Grass, 0.80f}};
        spawnTable[int(Biome::Grassland)] = {{ObjType::Tree, 0.06f}, {ObjType::Birch, 0.10f}, {ObjType::Bush, 0.22f}, {ObjType::Rock, 0.27f}, {ObjType::Grass, 0.60f}};
        spawnTable[int(Biome::Desert)] = {{ObjType::Cactus, 0.20f}, {ObjType::Rock, 0.30f}};
        spawnTable[int(Biome::Snow)] = {{ObjType::Pine, 0.35f}, {ObjType::Rock, 0.45f}};
        spawnTable[int(Biome::Mountain)] = {{ObjType::Rock, 0.40f}, {ObjType::Ore, 0.50f}, {ObjType::Pine, 0.55f}};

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

        AddRecipe("pancing1", 1, {{"kayu", 3}, {"serat", 4}});
        AddRecipe("pancing2", 1, {{"kayu", 3}, {"besi", 3}, {"serat", 6}});
        AddRecipe("pancing3", 1, {{"kayu", 2}, {"besi", 8}, {"serat", 10}});

        weights["kayu"] = 1.0f; weights["batu"] = 1.6f; weights["besi"] = 2.4f;
        weights["tenda"] = 6.0f; weights["perahu"] = 14.0f; weights["api"] = 3.0f;
        weights["serat"] = 0.2f; weights["beri"] = 0.15f; weights["kaktus"] = 0.4f; weights["obor"] = 0.6f;
    }

    void Add(const std::string& id, const std::string& name, ItemKind k, int h = 0, int th = 0, const std::string& t = "", int p = 0) {
        items[id] = {id, name, k, h, th, t, p};
    }
    void AddRecipe(const std::string& id, int cnt, std::vector<std::pair<std::string, int>> cost) {
        recipes.push_back({id, cnt, std::move(cost)});
    }
};

class Inventory {
public:
    static constexpr int Size = 24;
    static constexpr int Hotbar = 8;
    Slot slots[Size];
    int held = -1;
    bool dirty = true;
    std::string lastToast;

    void Clear() {
        for (int i = 0; i < Size; ++i) slots[i] = Slot{};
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
};

} // namespace rimba
