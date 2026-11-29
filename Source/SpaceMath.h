#pragma once
// Pure C++ math for 3D SPACE (no JUCE dependency, so it can be unit-tested anywhere).
//
// World convention (listener at the origin, looking towards +Z):
//   +X = right, +Y = up, +Z = front.
//   Azimuth   : 0 = front, +90 = right, -90 = left, +-180 = back (degrees)
//   Elevation : -90 (below) .. +90 (above)                       (degrees)
//   Distance  : 0 (on the listener) .. 1 (edge of the sphere)

#include <algorithm>
#include <cmath>

namespace space
{
constexpr float pi = 3.14159265358979323846f;

inline float deg2rad (float d) noexcept { return d * pi / 180.0f; }
inline float rad2deg (float r) noexcept { return r * 180.0f / pi; }

struct Vec3
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

inline Vec3 operator+ (Vec3 a, Vec3 b) noexcept { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec3 operator* (Vec3 a, float s) noexcept { return { a.x * s, a.y * s, a.z * s }; }

inline Vec3 fromSpherical (float azDeg, float elDeg, float dist) noexcept
{
    const float az = deg2rad (azDeg), el = deg2rad (elDeg), ce = std::cos (el);
    return { dist * std::sin (az) * ce, dist * std::sin (el), dist * std::cos (az) * ce };
}

struct Spherical
{
    float az = 0.0f, el = 0.0f, dist = 0.0f;
};

// fallbackAz is used when the point is (almost) straight above/below the listener.
inline Spherical toSpherical (Vec3 p, float fallbackAz = 0.0f) noexcept
{
    const float r   = std::sqrt (p.x * p.x + p.y * p.y + p.z * p.z);
    const float rho = std::sqrt (p.x * p.x + p.z * p.z);
    Spherical s;
    s.az   = rho < 1.0e-4f ? fallbackAz : rad2deg (std::atan2 (p.x, p.z));
    s.el   = r < 1.0e-4f ? 0.0f : rad2deg (std::atan2 (p.y, rho));
    s.dist = std::min (r, 1.0f);
    return s;
}

//==============================================================================
struct Camera
{
    float yaw = 0.0f;       // radians, orbit around the vertical axis
    float elev = 0.5f;      // radians, 0 = level (front view), pi/2 = top view
    float zoom = 1.0f;
    bool  ortho = false;    // true for the flat 2D views
    float camDist = 3.2f;   // perspective camera distance
};

struct Projected
{
    float x = 0.0f, y = 0.0f;   // screen position
    float depth = 1.0f;         // larger = further from the camera
    float scale = 1.0f;         // perspective scale (1 in ortho)
    bool  ok = false;
};

inline Vec3 toView (const Camera& c, Vec3 p) noexcept
{
    const float cy = std::cos (c.yaw), sy = std::sin (c.yaw);
    const float x1 = p.x * cy - p.z * sy;
    const float z1 = p.x * sy + p.z * cy;
    const float ce = std::cos (c.elev), se = std::sin (c.elev);
    return { x1, p.y * ce + z1 * se, -p.y * se + z1 * ce };
}

inline Vec3 fromView (const Camera& c, Vec3 v) noexcept
{
    const float ce = std::cos (c.elev), se = std::sin (c.elev);
    const float y1 = v.y * ce - v.z * se;
    const float z1 = v.y * se + v.z * ce;
    const float cy = std::cos (c.yaw), sy = std::sin (c.yaw);
    return { v.x * cy + z1 * sy, y1, -v.x * sy + z1 * cy };
}

// S = pixels per world unit, (cx, cy) = screen centre of the world origin.
inline Projected project (const Camera& c, Vec3 p, float S, float cx, float cy) noexcept
{
    const Vec3 v = toView (c, p);
    Projected r;
    r.depth = v.z + c.camDist;

    if (c.ortho)
    {
        r.scale = 1.0f;
    }
    else
    {
        if (r.depth < 0.15f)
            return r; // behind the camera
        r.scale = c.camDist / r.depth;
    }

    r.x  = cx + v.x * S * r.scale;
    r.y  = cy - v.y * S * r.scale;
    r.ok = true;
    return r;
}

// Intersects the ray under screen point (sx, sy) with an axis-aligned plane.
// axis: 0 -> x = value, 1 -> y = value, 2 -> z = value.
inline bool rayToPlane (const Camera& c, float S, float cx, float cy, float sx, float sy,
                        int axis, float value, Vec3& out) noexcept
{
    const float px = (sx - cx) / S;
    const float py = -(sy - cy) / S;

    Vec3 ov, dv;
    if (c.ortho) { ov = { px, py, -c.camDist }; dv = { 0.0f, 0.0f, 1.0f }; }
    else         { ov = { 0.0f, 0.0f, -c.camDist }; dv = { px, py, c.camDist }; }

    const Vec3 o = fromView (c, ov), d = fromView (c, dv);
    const float oa = axis == 0 ? o.x : (axis == 1 ? o.y : o.z);
    const float da = axis == 0 ? d.x : (axis == 1 ? d.y : d.z);

    if (std::abs (da) < 1.0e-4f)
        return false;

    const float t = (value - oa) / da;
    if (! c.ortho && t <= 0.0f)
        return false;

    out = o + d * t;
    return true;
}

//==============================================================================
inline float linToDb (float x) noexcept { return 20.0f * std::log10 (std::max (x, 1.0e-6f)); }
inline float dbToNorm (float db) noexcept { return std::min (1.0f, std::max (0.0f, (db + 60.0f) / 66.0f)); }

} // namespace space
