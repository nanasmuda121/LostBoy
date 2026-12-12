using UnityEngine;

namespace RimbaSunyi
{
    public sealed class BoatState
    {
        public float y, vy, pitch, vp, roll, vr, sl;
    }

    public sealed class Boats
    {
        public float wheelAngle, throttle, speed, waveTime;
        public bool anchored, wheelDown;
        public bool active { get { return g.Player.s.boat != null; } }
        private readonly RimbaGame g;
        private float bsT, chugT;

        public Boats(RimbaGame game) { g = game; }

        public float WaveHeight(float x, float z, float t)
        {
            return g.Water != null ? g.Water.WaveHeight(x, z, t) : 0f;
        }

        public void Board(Placed b)
        {
            PlayerState s = g.Player.s;
            g.SetSit(false, true);
            s.sitA = 0f;
            s.boat = b;
            s.x = b.x; s.z = b.z; s.ry = b.ry;
            s.sw = false; s.air = false; s.vy = 0f;
            wheelAngle = 0f; throttle = 0f; speed = 0f; anchored = false;
            if (b.bs == null) b.bs = new BoatState();
            g.Sfx("place");
            g.Feed("Naik kapal. Putar roda, tarik tuas gas.");
        }

        public void Dismount()
        {
            Placed b = g.Player.s.boat;
            if (b == null) return;
            float sy = Mathf.Sin(b.ry), cy = Mathf.Cos(b.ry);
            g.Player.s.boat = null;
            g.Player.s.x = b.x - sy * 1.8f;
            g.Player.s.z = b.z - cy * 1.8f;
            float deck = g.World.BoatDeck(g.Player.s.x, g.Player.s.z);
            if (deck > -1e8f) g.Player.s.y = deck;
            g.Player.s.dk = true;
            g.Player.s.sw = false;
            g.Player.s.sa = 0f;
            g.Player.s.vy = 0f;
            g.Player.s.air = false;
            speed = 0f;
            throttle = 0f;
            g.Feed("Turun ke dek kapal");
            g.Sfx("pick");
        }

        public void Pose(Placed b, float dt, bool me)
        {
            float t = waveTime;
            float sy = Mathf.Sin(b.ry), cy = Mathf.Cos(b.ry);
            const float L = 3.6f, W = 1.4f;
            float hb = WaveHeight(b.x + sy * L, b.z + cy * L, t);
            float hs = WaveHeight(b.x - sy * L, b.z - cy * L, t);
            float hr = WaveHeight(b.x + cy * W, b.z - sy * W, t);
            float hl = WaveHeight(b.x - cy * W, b.z + sy * W, t);
            float hc = WaveHeight(b.x, b.z, t);
            if (b.bs == null) b.bs = new BoatState();
            BoatState q = b.bs;
            dt = Mathf.Min(dt, 0.05f);
            float ty = (hb + hs + hr + hl + hc * 2f) / 6f;
            float tp = -Mathf.Atan2(hb - hs, 2f * L) - (me ? RM.Clamp(speed / 11f, -0.5f, 1f) * 0.07f : 0f);
            float tr = Mathf.Atan2(hr - hl, 2f * W) - (me ? (wheelAngle / 2.4f) * 0.14f * Mathf.Abs(speed) / 11f : 0f);
            q.vy += ((ty - q.y) * 16f - q.vy * 4.5f) * dt; q.y += q.vy * dt;
            q.vp += ((tp - q.pitch) * 14f - q.vp * 4f) * dt; q.pitch += q.vp * dt;
            q.vr += ((tr - q.roll) * 12f - q.vr * 3.2f) * dt; q.roll += q.vr * dt;
            q.sl = (hb - hs) / (2f * L);

            b.go.transform.rotation = Quaternion.Euler(q.pitch * Mathf.Rad2Deg, b.ry * Mathf.Rad2Deg, q.roll * Mathf.Rad2Deg);
            b.go.transform.position = new Vector3(b.x, -0.82f + Mathf.Sin(t) * 0.05f + q.y, b.z);
        }

        public void Step(float dt)
        {
            Placed b = g.Player.s.boat;
            if (b == null) return;
            const float MV = 11f;
            float steer = wheelAngle / 2.4f;
            float target = anchored ? 0f : (throttle >= 0f ? throttle * MV : throttle * MV * 0.5f);
            float rate = anchored ? 2.5f : (Mathf.Abs(target) < Mathf.Abs(speed) ? 0.9f : 0.6f);
            speed += (target - speed) * Mathf.Min(1f, dt * rate);

            PlayerState s = g.Player.s;
            if (b.bs != null)
            {
                speed -= b.bs.sl * 5f * dt;
                bsT -= dt;
                if (b.bs.vp > 0.35f && speed > 4f && bsT <= 0f)
                {
                    bsT = 0.45f;
                    float s0 = Mathf.Sin(s.ry), c0 = Mathf.Cos(s.ry);
                    g.Water?.Splash(s.x + s0 * 3.4f, s.z + c0 * 3.4f, RM.Clamp(0.35f + b.bs.vp * 0.3f, 0.35f, 0.9f));
                    g.Vib(15);
                }
            }

            s.ry -= steer * 1.05f * RM.Clamp01(Mathf.Abs(speed) / 3.5f) * (speed < 0f ? -1f : 1f) * dt;
            float sy = Mathf.Sin(s.ry), cy = Mathf.Cos(s.ry);
            float nx = s.x + sy * speed * dt, nz = s.z + cy * speed * dt;
            float pr = speed >= 0f ? 4.6f : -3.5f;
            if (g.World.H(nx + sy * pr, nz + cy * pr) < -0.5f && g.World.H(nx, nz) < -0.5f)
            {
                s.x = nx; s.z = nz;
            }
            else
            {
                if (Mathf.Abs(speed) > 2.5f) { g.Feed("Kandas! Ada daratan"); g.Sfx("hit"); g.Vib(50); }
                speed *= -0.25f;
            }

            s.mv = Mathf.Abs(speed) / MV;
            if (!wheelDown) wheelAngle *= Mathf.Exp(-dt * 5f);
            if (b.boatWheel != null) b.boatWheel.localRotation = Quaternion.Euler(0f, 0f, -wheelAngle * Mathf.Rad2Deg);

            if (!g.CamDragging && Mathf.Abs(speed) > 1f)
            {
                float df = RM.WrapAngle(s.ry - g.Yaw);
                g.Yaw += df * Mathf.Min(1f, dt * 1.4f);
            }

            g.Water?.EmitWake(dt, sy, cy, speed, MV);
            chugT -= dt;
            if (chugT <= 0f && !anchored)
            {
                chugT = 0.5f - 0.28f * Mathf.Abs(speed) / MV;
                g.Sfx("chug", Mathf.Abs(speed) / MV);
            }

            b.x = s.x; b.z = s.z; b.ry = s.ry;
            Pose(b, dt, true);
        }

        public string ThrottleText()
        {
            if (anchored) return "Jangkar";
            if (throttle < -0.05f) return "Mundur";
            if (Mathf.Abs(throttle) < 0.01f) return "Netral";
            return throttle < 0.5f ? "Pelan" : "Cepat";
        }

        public int Knots() { return Mathf.RoundToInt(Mathf.Abs(speed) * 1.94f); }
    }
}
