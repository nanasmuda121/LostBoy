using System;
using UnityEngine;

namespace RimbaSunyi
{
    [Serializable]
    public struct Slot
    {
        public string id;
        public int n;
        public bool empty { get { return string.IsNullOrEmpty(id) || n <= 0; } }
    }

    public sealed class Inventory
    {
        public const int Size = 24;
        public const int Hotbar = 8;
        public Slot[] slots = new Slot[Size];
        public int held = -1;
        public bool dirty = true;
        public Action<string> OnFeed;

        public Inventory()
        {
            for (int i = 0; i < Size; i++) slots[i] = new Slot();
        }

        public string HeldId()
        {
            return held >= 0 && held < Size && !slots[held].empty ? slots[held].id : null;
        }

        public int Count(string id)
        {
            int c = 0;
            for (int i = 0; i < Size; i++) if (!slots[i].empty && slots[i].id == id) c += slots[i].n;
            return c;
        }

        public int FreeRoom(string id)
        {
            int max = GameData.MaxStack(id), f = 0;
            for (int i = 0; i < Size; i++)
            {
                if (slots[i].empty) f += max;
                else if (slots[i].id == id) f += Mathf.Max(0, max - slots[i].n);
            }
            return f;
        }

        public void Normalize()
        {
            for (int i = 0; i < Size; i++)
            {
                Slot s = slots[i];
                if (s.empty) continue;
                int max = GameData.MaxStack(s.id);
                while (s.n > max)
                {
                    int k = -1;
                    for (int q = 0; q < Size; q++) if (slots[q].empty) { k = q; break; }
                    if (k < 0) break;
                    int a = Mathf.Min(max, s.n - max);
                    slots[k] = new Slot { id = s.id, n = a };
                    s.n -= a;
                }
                slots[i] = s;
            }
            dirty = true;
        }

        public int Add(string id, int n)
        {
            int max = GameData.MaxStack(id), left = n;
            for (int i = 0; i < Size && left > 0; i++)
            {
                Slot s = slots[i];
                if (!s.empty && s.id == id && s.n < max)
                {
                    int a = Mathf.Min(left, max - s.n);
                    s.n += a; left -= a; slots[i] = s;
                }
            }
            for (int i = 0; i < Size && left > 0; i++)
            {
                if (slots[i].empty)
                {
                    int a = Mathf.Min(left, max);
                    slots[i] = new Slot { id = id, n = a };
                    left -= a;
                }
            }
            dirty = true;
            if (n - left > 0 && OnFeed != null)
            {
                ItemDef d;
                string nm = GameData.Items.TryGetValue(id, out d) ? d.name : id;
                OnFeed("+" + (n - left) + " " + nm);
            }
            if (left > 0 && OnFeed != null) OnFeed("Tas penuh!");
            return left;
        }

        public void Remove(string id, int n)
        {
            for (int i = 0; i < Size && n > 0; i++)
            {
                Slot s = slots[i];
                if (!s.empty && s.id == id)
                {
                    int a = Mathf.Min(n, s.n);
                    s.n -= a; n -= a;
                    if (s.n <= 0)
                    {
                        slots[i] = new Slot();
                        if (held == i) held = -1;
                    }
                    else slots[i] = s;
                }
            }
            dirty = true;
        }

        public float BagWeight()
        {
            float w = 0f;
            for (int i = 0; i < Size; i++) if (!slots[i].empty) w += slots[i].n * GameData.ItemWeight(slots[i].id);
            return w;
        }

        public float BagK()
        {
            return Mathf.Max(0f, (BagWeight() / GameData.BagCapacity - 0.5f) * 2f);
        }

        public void MoveSlot(int a, int b)
        {
            if (a == b || a < 0 || b < 0 || a >= Size || b >= Size) return;
            Slot A = slots[a];
            if (A.empty) return;
            Slot B = slots[b];
            bool merged = false;
            if (!B.empty && B.id == A.id && B.n < GameData.MaxStack(A.id))
            {
                int t = Mathf.Min(A.n, GameData.MaxStack(A.id) - B.n);
                if (t > 0)
                {
                    B.n += t; A.n -= t; merged = true;
                    if (A.n <= 0) { slots[a] = new Slot(); if (held == a) held = b; }
                    else slots[a] = A;
                }
                slots[b] = B;
            }
            if (!merged)
            {
                slots[a] = B; slots[b] = A;
                if (held == a) held = b;
                else if (held == b) held = a;
            }
            dirty = true;
        }

        public bool CanCraft(Recipe r)
        {
            foreach (var kv in r.cost) if (Count(kv.Key) < kv.Value) return false;
            return true;
        }

        public int CraftCount(Recipe r)
        {
            int n = int.MaxValue;
            foreach (var kv in r.cost) n = Mathf.Min(n, Count(kv.Key) / kv.Value);
            return n;
        }

        public bool Craft(Recipe r, bool max)
        {
            int per = Mathf.Max(1, r.count);
            int n = max ? CraftCount(r) : 1;
            n = Mathf.Min(n, FreeRoom(r.id) / per);
            if (n < 1) { if (OnFeed != null) OnFeed("Tas penuh!"); return false; }
            foreach (var kv in r.cost) Remove(kv.Key, kv.Value * n);
            Add(r.id, per * n);
            return true;
        }

        public Slot[] Serialize() { return (Slot[])slots.Clone(); }
        public void Deserialize(Slot[] data)
        {
            if (data == null || data.Length != Size) return;
            slots = (Slot[])data.Clone();
            Normalize();
        }
    }
}
