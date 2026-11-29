// Standalone unit test for SpaceMath.h  (g++ -std=c++17 -I../Source test_math.cpp && ./a.out)
#include "SpaceMath.h"
#include <cstdio>
#include <cstdlib>

using namespace space;

static int failures = 0;
static void check (bool ok, const char* what)
{
    if (! ok) { std::printf ("FAIL: %s\n", what); ++failures; }
}

static float rnd (float a, float b) { return a + (b - a) * (float) std::rand() / (float) RAND_MAX; }

int main()
{
    // 1) spherical round trip
    for (int i = 0; i < 2000; ++i)
    {
        const float az = rnd (-179.0f, 179.0f), el = rnd (-89.0f, 89.0f), d = rnd (0.05f, 1.0f);
        const Vec3 p = fromSpherical (az, el, d);
        const Spherical s = toSpherical (p);
        check (std::abs (s.az - az) < 0.01f && std::abs (s.el - el) < 0.01f && std::abs (s.dist - d) < 1e-4f, "spherical round trip");
    }

    // sanity of the convention
    { Vec3 p = fromSpherical (0, 0, 1);  check (std::abs (p.z - 1) < 1e-5f && std::abs (p.x) < 1e-5f, "front = +z"); }
    { Vec3 p = fromSpherical (90, 0, 1); check (std::abs (p.x - 1) < 1e-5f, "90deg = right"); }
    { Vec3 p = fromSpherical (0, 90, 1); check (std::abs (p.y - 1) < 1e-5f, "el 90 = up"); }

    // 2) project -> rayToPlane round trip for every camera type
    for (int kind = 0; kind < 3; ++kind)
    {
        Camera c;
        c.ortho = kind < 2;
        c.elev = kind == 0 ? pi * 0.5f : (kind == 1 ? 0.0f : 0.5f);
        c.yaw  = kind == 2 ? 0.55f : 0.0f;

        const float S = 210.0f, cx = 400.0f, cy = 300.0f;
        for (int i = 0; i < 2000; ++i)
        {
            const Vec3 p = fromSpherical (rnd (-180, 180), rnd (-80, 80), rnd (0.1f, 1.0f));
            const Projected pr = project (c, p, S, cx, cy);
            check (pr.ok, "projected ok");

            Vec3 q;
            if (kind == 1) // front view: drag in the plane z = const
            {
                check (rayToPlane (c, S, cx, cy, pr.x, pr.y, 2, p.z, q), "ray hit (front)");
                check (std::abs (q.x - p.x) < 1e-3f && std::abs (q.y - p.y) < 1e-3f, "front round trip");
            }
            else           // top / 3D: drag in the plane y = const
            {
                if (! rayToPlane (c, S, cx, cy, pr.x, pr.y, 1, p.y, q)) { check (false, "ray hit (y plane)"); continue; }
                check (std::abs (q.x - p.x) < 2e-3f && std::abs (q.z - p.z) < 2e-3f, kind == 0 ? "top round trip" : "3D round trip");
            }
        }
    }

    // 3) top view: front must point UP on screen, right must point RIGHT
    {
        Camera c; c.ortho = true; c.elev = pi * 0.5f;
        const Projected o = project (c, { 0, 0, 0 }, 200, 0, 0);
        const Projected f = project (c, { 0, 0, 1 }, 200, 0, 0);
        const Projected r = project (c, { 1, 0, 0 }, 200, 0, 0);
        check (f.y < o.y - 100, "top view: front is up");
        check (r.x > o.x + 100, "top view: right is right");
    }

    // 4) 3D view: a point above the floor must be drawn higher on screen
    {
        Camera c; c.elev = 0.5f;
        const Projected a = project (c, { 0, 0, 0 }, 200, 0, 0);
        const Projected b = project (c, { 0, 0.5f, 0 }, 200, 0, 0);
        check (b.y < a.y, "3D view: higher y is higher on screen");
    }

    if (failures == 0) std::printf ("ALL OK\n");
    return failures == 0 ? 0 : 1;
}
