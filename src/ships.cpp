#include "ships.h"

namespace {
struct Section { float z, w, h, y, e; };  // half width, half height, centre height, superellipse exponent

float spow(float v, float p) { return (v < 0 ? -1.f : 1.f) * std::pow(std::fabs(v), p); }
float cubic(float a, float b, float c, float d, float t) { return b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a))); }

// Smooth body through cross sections; `sub` spans between each pair (1 = faceted).
void loft(Mesh& m, const std::vector<Section>& s, int nu, int sub, const std::function<uint32_t(float, float)>& mat, const Xform& x = {}, float crease = 35) {
    int n = int(s.size()), nv = (n - 1) * sub + 1;
    auto sec = [&](int j) {
        int i = std::min(j / sub, n - 2); float t = float(j - i * sub) / sub; auto& a = s[std::max(0, i - 1)]; auto& b = s[i]; auto& c = s[i + 1]; auto& d = s[std::min(n - 1, i + 2)];
        Section r; r.z = mix(b.z, c.z, t); r.w = std::max(.001f, cubic(a.w, b.w, c.w, d.w, t)); r.h = std::max(.001f, cubic(a.h, b.h, c.h, d.h, t)); r.y = cubic(a.y, b.y, c.y, d.y, t); r.e = mix(b.e, c.e, t); return r;
    };
    m.grid(nu, nv, true, [&](int i, int j) { Section q = sec(j); float a = 2 * PI * (i + .5f) / nu; return x.point({q.w * spow(std::cos(a), 2 / q.e), q.y + q.h * spow(std::sin(a), 2 / q.e), q.z}); },
           [&](int i, int j) { return mat(2 * PI * (i + 1) / nu, sec(j).z); }, [](int, int) { return vec2{}; }, crease);
}

// Tapered aerofoil slab between two chords. le = leading edge point, c = chord length along -Z, th = thickness along n.
void wing(Mesh& m, vec3 le0, float c0, float t0, vec3 le1, float c1, float t1, vec3 n, uint32_t mat, uint32_t edge) {
    static const vec2 P[] = {{0, 0}, {.03f, .28f}, {.16f, .5f}, {.62f, .5f}, {1, .10f}, {1, -.10f}, {.62f, -.5f}, {.16f, -.5f}, {.03f, -.28f}}; const int nu = 9;
    m.grid(nu, 6, true, [&](int i, int j) {
        float v = j == 0 ? 0 : j == 5 ? 1 : (j - 1) / 3.f, k = j == 0 || j == 5 ? 0.f : 1.f, c = mix(c0, c1, v), t = mix(t0, t1, v); vec2 q = P[i]; q.x = .5f + (q.x - .5f) * (k > 0 ? 1.f : .96f);
        return mix(le0, le1, v) + vec3(0, 0, -c * q.x) + n * (t * q.y * k); },
        [&](int i, int) { return i == 0 || i == 8 || i == 4 ? edge : mat; }, [](int, int) { return vec2{}; }, 28);
}

// Box standing on a surface: bevelled top, open bottom.
void slab(Mesh& m, vec3 o, vec3 U, vec3 V, vec3 N, float u0, float u1, float v0, float v1, float h, uint32_t mat, float bevel = .12f) {
    float b = std::min(bevel, std::min({u1 - u0, v1 - v0, h * 2}) * .3f); auto P = [&](float u, float v, float k) { return o + U * u + V * v + N * k; };
    vec3 a[4] = {P(u0, v0, 0), P(u1, v0, 0), P(u1, v1, 0), P(u0, v1, 0)}, c[4] = {P(u0, v0, h - b), P(u1, v0, h - b), P(u1, v1, h - b), P(u0, v1, h - b)}, t[4] = {P(u0 + b, v0 + b, h), P(u1 - b, v0 + b, h), P(u1 - b, v1 - b, h), P(u0 + b, v1 - b, h)};
    for (int i = 0; i < 4; i++) { int j = (i + 1) & 3; m.quad(a[i], a[j], c[j], c[i], mat); m.quad(c[i], c[j], t[j], t[i], mat); }
    m.quad(t[0], t[1], t[2], t[3], mat);
}

// Fills a rectangle with recursively subdivided machinery.
void greeble(Mesh& m, Rng& r, vec3 o, vec3 U, vec3 V, vec3 N, float u0, float u1, float v0, float v1, float grain, float maxH, float busy, int depth = 0) {
    float w = u1 - u0, h = v1 - v0;
    if (std::max(w, h) > grain * r.range(.7f, 2.4f) && depth < 9) {
        float f = r.range(.28f, .72f);
        if (w > h * r.range(.7f, 1.4f)) { float c = mix(u0, u1, f); greeble(m, r, o, U, V, N, u0, c, v0, v1, grain, maxH, busy, depth + 1); greeble(m, r, o, U, V, N, c, u1, v0, v1, grain, maxH, busy, depth + 1); }
        else { float c = mix(v0, v1, f); greeble(m, r, o, U, V, N, u0, u1, v0, c, grain, maxH, busy, depth + 1); greeble(m, r, o, U, V, N, u0, u1, c, v1, grain, maxH, busy, depth + 1); }
        return;
    }
    float g = std::min(w, h) * r.range(.02f, .10f); u0 += g; u1 -= g; v0 += g; v1 -= g; w = u1 - u0; h = v1 - v0; float s = std::min(w, h), k = r.f(), H = maxH * r.range(.08f, .45f); auto P = [&](float u, float v, float n) { return o + U * u + V * v + N * n; };
    if (r.f() > busy || s < grain * .08f) { slab(m, o, U, V, N, u0, u1, v0, v1, maxH * r.range(.02f, .12f), M_HULL, .08f * grain * .1f + .02f); return; }
    if (k < .34f) {  // stacked blocks
        slab(m, o, U, V, N, u0, u1, v0, v1, H, r.chance(.75f) ? M_HULL : M_DARK, s * .05f);
        if (r.chance(.6f)) { float a = r.range(.1f, .3f), b = r.range(.1f, .3f); slab(m, P(0, 0, H), U, V, N, u0 + w * a, u1 - w * b, v0 + h * b, v1 - h * a, H * r.range(.3f, 1.1f), r.chance(.6f) ? M_HULL : M_DARK, s * .04f); }
    } else if (k < .50f) {  // vent slats
        slab(m, o, U, V, N, u0, u1, v0, v1, H * .25f, M_DARK, s * .03f); int n = std::clamp(int(std::max(w, h) / (grain * .09f)), 3, 14);
        for (int i = 0; i < n; i++) { float a = (i + .25f) / n, b = (i + .75f) / n; if (w > h) slab(m, o, U, V, N, u0 + w * a, u0 + w * b, v0 + h * .08f, v1 - h * .08f, H * .55f, M_HULL, .03f); else slab(m, o, U, V, N, u0 + w * .08f, u1 - w * .08f, v0 + h * a, v0 + h * b, H * .55f, M_HULL, .03f); }
    } else if (k < .66f) {  // pipe run
        int n = std::clamp(int(s / (grain * .12f)), 1, 5); bool al = w > h; for (int i = 0; i < n; i++) { float c = (i + .5f) / n, q = s / n * r.range(.22f, .42f); vec3 a = al ? P(u0, mix(v0, v1, c), q) : P(mix(u0, u1, c), v0, q), b = al ? P(u1, mix(v0, v1, c), q) : P(mix(u0, u1, c), v1, q); m.tube(a, b, q, r.chance(.7f) ? M_DARK : M_TRIM, 8); }
        for (int i = 0; i < 2; i++) { float c = i ? .8f : .2f; if (al) slab(m, o, U, V, N, u0 + w * (c - .03f), u0 + w * (c + .03f), v0, v1, s / n * .9f, M_HULL, .03f); else slab(m, o, U, V, N, u0, u1, v0 + h * (c - .03f), v0 + h * (c + .03f), s / n * .9f, M_HULL, .03f); }
    } else if (k < .78f) {  // domes and tanks
        float q = s * .38f; vec3 c = P((u0 + u1) * .5f, (v0 + v1) * .5f, 0); m.tube(c, c + N * (q * r.range(.5f, 1.6f)), q, M_HULL, 14); m.tube(c, c + N * (q * r.range(1.7f, 2.4f)), q * .5f, M_DARK, 10);
    } else if (k < .805f) {  // lit block
        slab(m, o, U, V, N, u0, u1, v0, v1, H * 1.5f, M_WINDOW, s * .04f); slab(m, P(0, 0, H * 1.5f), U, V, N, u0 + w * .05f, u1 - w * .05f, v0 + h * .05f, v1 - h * .05f, H * .12f, M_HULL, .05f);
    } else {  // antenna mast
        slab(m, o, U, V, N, u0, u1, v0, v1, H * .5f, M_HULL, s * .05f); vec3 c = P((u0 + u1) * .5f, (v0 + v1) * .5f, H * .4f); m.tube(c, c + N * maxH * r.range(.5f, 1.1f), s * .05f, M_DARK, 6); m.tube(c, c + N * maxH * .4f, s * .10f, M_DARK, 6); if (r.chance(.4f)) m.sphere(c + N * maxH * .5f, vec3(s * .09f), M_LAMP, 8);
    }
}
void greebleRect(Mesh& m, uint32_t seed, vec3 o, vec3 U, vec3 V, float w, float h, float grain, float maxH, float busy = .8f) { Rng r(seed); greeble(m, r, o, U, V, normalize(cross(V, U)), 0, w, 0, h, grain, maxH, busy); }

// Faceted hull through polygon sections (same point count each), closed at both ends. mat(side, z) picks the material per facet.
struct Ring { float z; std::vector<vec2> p; };
void facets(Mesh& m, std::vector<Ring> s, int sub, const std::function<uint32_t(int, float)>& mat, const Xform& x = {}, float crease = 14) {
    for (bool front : {true, false}) { Ring e = front ? s.front() : s.back(); vec2 c{}; for (auto& q : e.p) c = c + q * (1.f / e.p.size()); for (auto& q : e.p) q = c; if (front) s.insert(s.begin(), e); else s.push_back(e); }
    int nu = int(s[0].p.size()), n = int(s.size()), nv = (n - 3) * sub + 3; auto at = [&](int i, int j) { if (j == 0) return vec3(s[0].p[i].x, s[0].p[i].y, s[0].z); if (j == nv - 1) return vec3(s[n - 1].p[i].x, s[n - 1].p[i].y, s[n - 1].z); j--; int k = std::min(j / sub, n - 4) + 1; float t = float(j - (k - 1) * sub) / sub; auto &a = s[std::max(1, k - 1)], &b = s[k], &c = s[k + 1], &d = s[std::min(n - 2, k + 2)]; return vec3(cubic(a.p[i].x, b.p[i].x, c.p[i].x, d.p[i].x, t), cubic(a.p[i].y, b.p[i].y, c.p[i].y, d.p[i].y, t), mix(b.z, c.z, t)); };
    m.grid(nu, nv, true, [&](int i, int j) { return x.point(at(i, j)); }, [&](int i, int j) { return mat(i, (at(i, j).z + at(i, j + 1).z) * .5f); }, [](int, int) { return vec2{}; }, crease);
}
std::vector<vec2> mirror(const std::vector<vec2>& r) { std::vector<vec2> o = r; for (int i = int(r.size()) - 1; i >= 0; i--) if (r[i].x > 1e-4f) o.push_back({-r[i].x, r[i].y}); return o; }  // right half, top to bottom
// Curved blade along a path: diamond section, `w` across the path in the direction of n, `t` thick. The inner edge carries a light strip.
void blade(Mesh& m, const std::function<vec3(float)>& path, const std::function<vec3(float)>& n, const std::function<vec2(float)>& size, int seg, uint32_t mat, uint32_t edge, uint32_t glow, float g0 = .12f, float g1 = .9f) {
    auto fr = [&](float v, vec3& c, vec3& N, vec3& B) { c = path(v); vec3 d = normalize(path(std::min(1.f, v + .01f)) - path(std::max(0.f, v - .01f))); N = n(v); N = normalize(N - d * dot(N, d)); B = cross(d, N); };
    static const vec2 P[] = {{1, 0}, {.72f, .5f}, {-.55f, .5f}, {-1, .16f}, {-1, -.16f}, {-.55f, -.5f}, {.72f, -.5f}};
    m.grid(7, seg + 1, true, [&](int i, int j) { float v = float(j) / seg; vec3 c, N, B; fr(v, c, N, B); vec2 z = size(v); return c + N * (P[i].x * z.x * .5f) + B * (P[i].y * z.y); }, [&](int i, int j) { float v = (j + .5f) / seg; return i == 3 ? (v > g0 && v < g1 ? glow : M_DARK) : i == 0 || i == 6 ? edge : mat; }, [](int, int) { return vec2{}; }, 20);
}
// Raised armour plate on a curved surface surf(u, v): a lifted patch with side walls. `skew` slants its ends. The tone rides in uv.x and lightens or darkens the paint.
using Surf2 = std::function<vec3(float, float)>;
void plate(Mesh& m, const Surf2& surf, vec2 axis, float u0, float u1, float v0, float v1, float lift, float thick, float skew, uint32_t mat, float tone, int nu = 1, int nv = 2, float bevel = .04f) {
    auto P = [&](float a, float b, float h) {
        float u = mix(u0, u1, a), v = mix(v0, v1, b) + skew * (a - .5f), du = (u1 - u0) * .02f, dv = (v1 - v0) * .02f, um = clampf(u, std::min(u0, u1) + std::fabs(du), std::max(u0, u1) - std::fabs(du)); vec3 p = surf(u, v), n = normalize(cross(surf(um + du, v) - surf(um - du, v), surf(um, v + dv) - surf(um, v - dv))); if (dot(n, vec3(p.x - axis.x, p.y - axis.y, 0)) < 0) n = n * -1.f; return p + n * h; };
    m.grid(nu + 3, nv + 3, false, [&](int i, int j) { bool rim = i == 0 || j == 0 || i == nu + 2 || j == nv + 2; float a = i == 0 ? 0 : i == nu + 2 ? 1 : bevel + (1 - 2 * bevel) * (i - 1) / nu, b = j == 0 ? 0 : j == nv + 2 ? 1 : bevel * .5f + (1 - bevel) * (j - 1) / nv; return P(a, b, rim ? lift - thick : lift); },
           [&](int, int) { return mat; }, [&](int, int) { return vec2{tone, 0}; }, 28);
}
vec3 surfNormal(const Surf2& f, vec2 axis, float u, float v, float du, float dv) { vec3 p = f(u, v), n = normalize(cross(f(u + du, v) - f(u - du, v), f(u, v + dv) - f(u, v - dv))); return dot(n, vec3(p.x - axis.x, p.y - axis.y, 0)) < 0 ? n * -1.f : n; }
// The same kind of plate for close-ups: chamfered, with its rim marked in uv.y so the shader can wear the paint off the edges.
void wornPlate(Mesh& m, const Surf2& f, vec2 axis, float u0, float u1, float v0, float v1, float lift, float thick, float skew, uint32_t mat, float tone, int nv = 3, float rim = .05f) {
    float lu = std::max(.02f, length(f(u1, (v0 + v1) / 2) - f(u0, (v0 + v1) / 2))), lv = std::max(.02f, length(f((u0 + u1) / 2, v1) - f((u0 + u1) / 2, v0))), eu = std::min(.3f, rim / lu), ev = std::min(.3f, rim / lv), cu = eu * .35f, cv = ev * .35f; std::vector<float> A{0, 0, cu, cu + eu, .5f, 1 - cu - eu, 1 - cu, 1, 1}, B{0, 0, cv, cv + ev}; for (int i = 1; i < nv; i++) B.push_back(mix(cv + ev, 1 - cv - ev, float(i) / nv)); for (float x : {1 - cv - ev, 1 - cv, 1.f, 1.f}) B.push_back(x);
    int na = int(A.size()), nb = int(B.size()); auto ring = [](int i, int n) { return std::min(i, n - 1 - i); }; float ch = std::min(.4f * rim, thick * .5f);
    m.grid(na, nb, false, [&](int i, int j) { int k = std::min(ring(i, na), ring(j, nb)); float a = A[i], b = B[j], u = mix(u0, u1, a), v = mix(v0, v1, b) + skew * (a - .5f), uc = clampf(u, std::min(u0, u1) + std::fabs(u1 - u0) * .03f, std::max(u0, u1) - std::fabs(u1 - u0) * .03f); vec3 n = surfNormal(f, axis, uc, v, std::fabs(u1 - u0) * .02f, std::fabs(v1 - v0) * .02f + 1e-3f); return f(u, v) + n * (k == 0 ? lift - thick : k == 1 ? lift - ch : lift); },
           [&](int, int) { return mat; }, [&](int i, int j) { int k = std::min(ring(i, na), ring(j, nb)); return vec2{tone, k <= 2 ? 1.f : 0.f}; }, 24);
}
// Crystal shard between two points, thickest at `peak`.
void shard(Mesh& m, vec3 a, vec3 b, float r, float flat, float peak, int sides, uint32_t mat, uint32_t alt) {
    vec3 d = normalize(b - a), u = std::fabs(d.y) < .9f ? vec3(0, 1, 0) : vec3(1, 0, 0), X = normalize(cross(u, d)), Y = cross(d, X); static const float V[] = {0, .06f, .5f, 1, .55f, .10f, 0};
    m.grid(sides, 7, true, [&](int i, int j) { float an = 2 * PI * (i + .5f) / sides, v = j == 0 ? 0 : j == 1 ? .02f : j == 2 ? peak * .45f : j == 3 ? peak : j == 4 ? mix(peak, 1.f, .5f) : j == 5 ? .97f : 1; return mix(a, b, v) + (X * std::cos(an) + Y * (std::sin(an) * flat)) * (r * V[j]); }, [&](int i, int) { return i % 3 == 1 ? alt : mat; }, [](int, int) { return vec2{}; }, 10);
}
// Wide exhaust slot: a recessed glowing rectangle facing -Z.
void slot(Mesh& m, vec3 c, float w, float h, float deep) {
    m.quad(c + vec3(-w, -h, deep), c + vec3(w, -h, deep), c + vec3(w, h, deep), c + vec3(-w, h, deep), M_ENGINE); float r = h * .35f;
    m.box(c + vec3(-w - r, h, 0), c + vec3(w + r, h + r, deep * 1.3f), M_TRIM); m.box(c + vec3(-w - r, -h - r, 0), c + vec3(w + r, -h, deep * 1.3f), M_TRIM); m.box(c + vec3(-w - r, -h, 0), c + vec3(-w, h, deep * 1.3f), M_TRIM); m.box(c + vec3(w, -h, 0), c + vec3(w + r, h, deep * 1.3f), M_TRIM);
}

void nozzle(Mesh& m, vec3 p, float r, float len, float glow = .8f) {  // opens towards -Z
    Xform x = translate(p);
    m.lathe({{r * .72f, len}, {r * .98f, len * .72f}, {r * 1.04f, len * .35f}, {r, 0}, {r * .90f, -.02f * r}, {r * glow, len * .32f}}, {M_DARK, M_TRIM, M_DARK, M_TRIM, M_DARK}, x, 28);
    m.lathe({{r * glow, len * .32f}, {r * .30f, len * .42f}, {0, len * .36f}}, {M_ENGINE}, x, 28);
    for (int i = 0; i < 12; i++) { float a = 2 * PI * i / 12; vec3 d{std::cos(a), std::sin(a), 0}; m.tube(p + d * (r * 1.02f) + vec3(0, 0, len * .1f), p + d * (r * .92f) + vec3(0, 0, len * .8f), r * .035f, M_DARK, 5); }
}
}  // namespace

Model buildHero(bool open) {
    // A low, broad strike fighter: an arrowhead of layered plates between two square engine blocks, with cranked wings and rail guns.
    Model o; Mesh& m = o.mesh; Rng r(71);
    struct K { float z, w, t, b, sw; }; static const K T[] = {{7.0f, .62f, .20f, .20f, .30f}, {6.6f, .74f, .28f, .25f, .34f}, {5.6f, .98f, .42f, .31f, .40f}, {4.0f, 1.30f, .64f, .40f, .50f}, {2.0f, 1.62f, .92f, .50f, .58f}, {0, 1.95f, .98f, .58f, .64f}, {-2.6f, 2.15f, .88f, .60f, .66f}, {-4.8f, 1.95f, .62f, .48f, .56f}, {-5.9f, 1.70f, .44f, .36f, .48f}}; const int N = int(std::size(T));
    auto key = [&](float z) { int i = 0; while (i < N - 2 && z < T[i + 1].z) i++; float t = sat((z - T[i].z) / (T[i + 1].z - T[i].z)); auto &a = T[std::max(0, i - 1)], &b = T[i], &c = T[i + 1], &d = T[std::min(N - 1, i + 2)]; return K{z, cubic(a.w, b.w, c.w, d.w, t), cubic(a.t, b.t, c.t, d.t, t), cubic(a.b, b.b, c.b, d.b, t), cubic(a.sw, b.sw, c.sw, d.sw, t)}; };
    auto half = [&](float z) { K k = key(z); return std::vector<vec2>{{0, k.t}, {k.sw, k.t * .90f}, {k.w * .74f, k.t * .36f}, {k.w, -.02f}, {k.w * .66f, -k.b * .82f}, {0, -k.b}}; };
    { std::vector<Ring> q; for (int i = 0; i <= 44; i++) { float z = mix(7.0f, -5.9f, i / 44.f); q.push_back({z, mirror(half(z))}); } facets(m, q, 1, [](int, float) { return uint32_t(M_DARK); }, {}, 24); }
    // Machinery seated on a surface.
    auto works = [&](const Surf2& f, vec2 ax, float u, float z, float w, float hgt, float lift, float grain, float tall) { vec3 p = f(u, z), U = normalize(f(u, z + .05f) - f(u, z - .05f)), N = surfNormal(f, ax, u, z, .02f, .02f), V = cross(U, N); size_t t0 = m.mat.size(), v0 = m.v.size(); greeble(m, r, p - U * (w / 2) - V * (hgt / 2) + N * lift, U, V, N, 0, w, 0, hgt, grain, tall, .92f);
        for (size_t i = v0; i < m.v.size(); i++) m.v[i].uv = {-.25f, .45f}; for (size_t i = t0; i < m.mat.size(); i++) { uint32_t& q = m.mat[i]; if (q == M_HULL) q = hashu(uint32_t(i / 18), 5) % 5 < 2 ? M_TRIM : M_SHELL; else if (q == M_WINDOW || q == M_LAMP) q = M_DARK; } };
    // Everything that breaks up a plain plate: stepped sub-panels, gasketed hatches, louvres, conduits, bolts.
    auto dress = [&](const Surf2& f, vec2 ax, float u0, float u1, float z0, float z1, float lift, int n, bool light) {
        float zl = std::min(z0, z1), zh = std::max(z0, z1), L = zh - zl; float W = length(f(u1, (zl + zh) / 2) - f(u0, (zl + zh) / 2)); if (W < .12f) return;
        for (int i = 0; i < n; i++) { float zc = zl + L * (i + r.range(.25f, .75f)) / n, len = std::min(L / n * .82f, r.range(.35f, 1.1f)), uw = (u1 - u0) * r.range(.28f, .62f), uc = mix(u0 + uw * .58f, u1 - uw * .58f, r.f()), k = r.f(), a = uc - uw / 2, b = uc + uw / 2, c = zc - len / 2, d = zc + len / 2; uint32_t pm = light ? (r.chance(.75f) ? M_HERO : M_SHELL) : (r.chance(.8f) ? M_SHELL : M_DARK); float tone = r.range(-.22f, .16f), sk = r.chance(.4f) ? r.range(-.2f, .2f) : 0;
            if (k < .36f) { wornPlate(m, f, ax, a, b, c, d, lift + r.range(.022f, .05f), .06f, sk, pm, tone, 2, .03f); if (r.chance(.5f)) wornPlate(m, f, ax, mix(a, b, .2f), mix(a, b, .7f), mix(c, d, .2f), mix(c, d, .75f), lift + .072f, .05f, sk, pm, tone - .12f, 1, .025f); }
            else if (k < .56f) { float g = uw * .05f; wornPlate(m, f, ax, a - g, b + g, c - .02f, d + .02f, lift + .008f, .03f, 0, M_DARK, 0, 1, .02f); wornPlate(m, f, ax, a, b, c, d, lift + .024f, .03f, 0, pm, tone, 1, .025f); vec3 q = f(uc, zc), N = surfNormal(f, ax, uc, zc, .02f, .02f); m.tube(q + N * lift, q + N * (lift + .05f), .035f, M_TRIM, 10); }
            else if (k < .72f) { wornPlate(m, f, ax, a, b, c, d, lift + .010f, .03f, 0, M_DARK, 0, 1, .02f); int q = std::clamp(int(len / .085f), 3, 11); for (int e = 0; e < q; e++) wornPlate(m, f, ax, mix(a, b, .06f), mix(a, b, .94f), mix(c, d, (e + .22f) / q), mix(c, d, (e + .70f) / q), lift + .042f, .05f, 0, M_SHELL, .2f, 1, .012f); }
            else if (k < .88f) works(f, ax, uc, zc, len, W * uw / (u1 - u0), lift + .004f, .17f, .085f);
            else { int seg = 5; float R = r.range(.018f, .034f); for (int t = 0; t < 2; t++) { float uu = uc + t * R * 3 * (u1 - u0) / W; for (int q = 0; q < seg; q++) { auto at = [&](float zz) { return f(uu, zz) + surfNormal(f, ax, uu, zz, .02f, .02f) * (lift + R); }; vec3 A = at(mix(c, d, q / float(seg))), B = at(mix(c, d, (q + 1) / float(seg))); m.tube(A, B, R, t ? M_TRIM : M_DARK, 7); if (!t && q % 2 == 0) m.tube(mix(A, B, .4f), mix(A, B, .6f), R * 1.6f, M_TRIM, 7); } } } }
        for (float e : {.055f, .945f}) for (float z = zl + .12f; z < zh - .1f; z += .21f) { float u = mix(u0, u1, e); vec3 q = f(u, z), N = surfNormal(f, ax, u, z, .02f, .02f); m.tube(q + N * (lift - .01f), q + N * (lift + .013f), .017f, M_TRIM, 6); } };
    // Skin panels for a flat lifting surface, on both faces.
    auto skin = [&](vec3 le0, float c0, float t0, vec3 le1, float c1, float t1, vec3 n, int span, bool light) { for (int e = -1; e <= 1; e += 2) { vec3 N = n * float(e); Surf2 f = [=](float q, float v) { return mix(le0, le1, v) + vec3(0, 0, -mix(c0, c1, v) * q) + N * (mix(t0, t1, v) * .5f); }; vec3 mid = f(.4f, .5f); vec2 ax{mid.x - N.x * 9, mid.y - N.y * 9}; for (int k = 0; k < span; k++) { float a = (k + .03f) / span, b = (k + .97f) / span, cut = r.range(.34f, .46f); wornPlate(m, f, ax, .175f, cut - .006f, a, b, .018f, .03f, 0, light ? M_HERO : M_SHELL, r.range(-.12f, .10f), 1, .035f); wornPlate(m, f, ax, cut + .006f, .61f, a, b, .018f, .03f, 0, light && r.chance(.7f) ? M_HERO : M_SHELL, r.range(-.15f, .15f), 1, .035f);
        if (r.chance(.8f)) { float q = r.range(.24f, .5f), v = mix(a, b, .5f); wornPlate(m, f, ax, q - .05f, q + .06f, mix(a, b, .25f), mix(a, b, .72f), .042f, .04f, 0, M_SHELL, r.range(-.1f, .3f), 1, .02f); } if (k) { vec3 A = f(.12f, float(k) / span), B = f(.96f, float(k) / span) - N * (mix(t0, t1, float(k) / span) * .36f); m.tube(A, B, .022f, M_DARK, 6); } } } };
    for (int s = -1; s <= 1; s += 2) {
        float S = float(s); Surf2 hull = [&, S](float u, float z) { auto h = half(clampf(z, -5.9f, 7.0f)); int i = std::clamp(int(u), 0, 4); vec2 p = h[i] + (h[i + 1] - h[i]) * (u - i); return vec3(p.x * S, p.y, z); };
        auto put = [&](float u0, float u1, float z0, float z1, uint32_t mat, float tone, float skew = 0, float lift = .055f) { wornPlate(m, hull, {0, 0}, u0, u1, z0, z1, lift, .10f, skew, mat, tone, 6); };
        // Skin: long plates with slanted joints and dark gaps between them.
        put(.03f, .97f, 6.95f, 5.75f, M_HERO, .04f); put(1.03f, 1.97f, 6.95f, 5.9f, M_HERO, .02f, -.2f); put(2.03f, 2.98f, 6.95f, 5.9f, M_SHELL, .3f, -.2f);
        put(1.02f, 1.98f, 5.84f, 1.35f, M_HERO, .05f, -.45f); put(1.02f, 1.98f, 1.29f, -1.36f, M_HERO, .02f, -.45f); put(1.04f, 1.50f, -1.44f, -4.9f, M_HERO, .0f, -.2f); put(1.54f, 1.96f, -1.44f, -2.9f, M_SHELL, .5f, -.2f);
        put(2.03f, 2.98f, 5.82f, .3f, M_SHELL, .35f, -.35f); put(.06f, .94f, .55f, -1.0f, M_HERO, .03f); put(.10f, .60f, -1.15f, -3.3f, M_SHELL, .3f, .15f, .10f); put(.06f, .94f, -3.5f, -5.6f, M_HERO, -.02f, .2f);
        put(3.03f, 3.97f, 6.9f, 5.0f, M_SHELL, .9f, .3f); put(3.03f, 3.97f, 4.85f, 1.2f, M_SHELL, .7f, .3f); put(3.03f, 3.97f, 1.05f, -5.4f, M_SHELL, .8f, .3f); put(4.03f, 4.97f, 6.9f, 4.2f, M_SHELL, .8f); put(4.03f, 4.97f, 4.05f, -.6f, M_SHELL, .6f); put(4.03f, 4.97f, -.75f, -5.5f, M_SHELL, .9f);
        dress(hull, {0, 0}, 1.08f, 1.92f, 5.5f, 1.5f, .055f, 6, true); dress(hull, {0, 0}, 1.08f, 1.92f, 1.1f, -1.2f, .055f, 4, true); dress(hull, {0, 0}, 1.06f, 1.46f, -1.6f, -4.7f, .055f, 5, true); dress(hull, {0, 0}, 2.10f, 2.92f, 5.5f, .5f, .055f, 8, false); dress(hull, {0, 0}, .10f, .90f, -3.7f, -5.5f, .055f, 3, true); dress(hull, {0, 0}, .12f, .88f, 6.8f, 5.9f, .055f, 1, true);
        for (int k = 3; k < 5; k++) { dress(hull, {0, 0}, k + .08f, k + .92f, 4.7f, 1.4f, .055f, 5, false); dress(hull, {0, 0}, k + .08f, k + .92f, .8f, -5.2f, .055f, 9, false); }
        for (int i = 0; i < 6; i++) { works(hull, {0, 0}, 2.42f, -.35f - .92f * i, .88f, .62f, .0f, .26f, .20f); works(hull, {0, 0}, 1.76f, -3.35f - .42f * i, .40f, .34f, .0f, .16f, .12f); }
        for (int i = 0; i < 4; i++) { vec3 A = hull(1.95f, .2f - 1.3f * i), B = hull(1.9f, -1.0f - 1.3f * i); m.tube(A + vec3(.10f * S, .12f, 0), B + vec3(.10f * S, .13f, 0), .045f, i & 1 ? M_TRIM : M_DARK, 9); m.tube(B + vec3(.10f * S, .13f, .1f), B + vec3(.10f * S, .13f, -.1f), .07f, M_TRIM, 9); }
        for (int i = 0; i < 7; i++) { vec3 p = hull(.78f, -1.35f - .27f * i); m.boxC(p + vec3(0, .06f, 0), {.13f, .035f, .07f}, M_DARK); }  // heat vents
        { vec3 a = hull(3, 5.6f), b = hull(3, 2.7f); m.tube(a + vec3(.02f * S, 0, 0), b + vec3(.02f * S, 0, 0), .022f, M_GLOW, 6); }
        // Forked bow: two armoured prongs run forward from the shoulders, lit along their inner faces.
        { std::vector<Ring> pr; struct Q { float z, x, y, w, h; }; for (Q q : {Q{2.6f, 1.62f, .02f, .22f, .20f}, Q{4.6f, 1.66f, .00f, .34f, .27f}, Q{6.8f, 1.46f, -.05f, .32f, .24f}, Q{9.0f, 1.14f, -.12f, .22f, .16f}, Q{10.7f, .84f, -.18f, .07f, .05f}}) { float x = q.x * S; pr.push_back({q.z, {{x + q.w * S, q.y}, {x + q.w * .45f * S, q.y + q.h}, {x - q.w * .55f * S, q.y + q.h * .9f}, {x - q.w * S, q.y + q.h * .35f}, {x - q.w * S, q.y - q.h * .35f}, {x - q.w * .4f * S, q.y - q.h}, {x + q.w * .5f * S, q.y - q.h}}}); }
          facets(m, pr, 6, [](int i, float z) { return uint32_t(i == 3 ? (z > 5.2f && z < 9.6f ? M_GLOW : M_DARK) : i == 0 || i == 1 ? (z > 9.0f && z < 9.7f ? M_ACCENT : M_HERO) : i == 2 ? M_HERO : M_SHELL); }, {}, 20); Surf2 ps = [pr](float u, float z) { z = clampf(z, 2.6f, 10.7f); int k = 0; while (k < 3 && z > pr[k + 1].z) k++; float t = (z - pr[k].z) / (pr[k + 1].z - pr[k].z); auto at = [&](int q) { q = (q % 7 + 7) % 7; return pr[k].p[q] + (pr[k + 1].p[q] - pr[k].p[q]) * t; }; int i = int(std::floor(u)); vec2 p = at(i) + (at(i + 1) - at(i)) * (u - i); return vec3(p.x, p.y, z); }; vec2 pa{1.35f * S, -.05f};
          float cuts[] = {2.75f, 4.15f, 5.7f, 7.1f, 8.35f, 9.4f}; for (int k = 0; k < 5; k++) for (int q : {0, 1, 2, 4, 5}) { wornPlate(m, ps, pa, q + .07f, q + .93f, cuts[k] + .03f, cuts[k + 1] - .03f, .034f, .05f, .10f * (k & 1 ? 1 : -1), q > 3 ? M_SHELL : k == 4 && q < 2 ? M_ACCENT : M_HERO, r.range(-.12f, .12f), 3, .035f); if (k < 4) dress(ps, pa, q + .14f, q + .86f, cuts[k] + .15f, cuts[k + 1] - .15f, .034f, 2, q < 3); }
          m.boxC({1.30f * S, -.02f, 6.0f}, {.36f, .07f, .30f}, M_DARK); }
        // Engine block: chamfered box, armoured top and side, gaping intake, square exhaust with vanes.
        const float cx = 2.45f * S, cy = .16f; auto oct = [&](float z, float w, float h, float c, float dy = 0) { return Ring{z, {{cx + w, cy + dy + h - c}, {cx + w - c, cy + dy + h}, {cx - w + c, cy + dy + h}, {cx - w, cy + dy + h - c}, {cx - w, cy + dy - h + c}, {cx - w + c, cy + dy - h}, {cx + w - c, cy + dy - h}, {cx + w, cy + dy - h + c}}}; };
        std::vector<Ring> eng{oct(2.5f, .64f, .40f, .16f, -.03f), oct(1.4f, .74f, .52f, .20f), oct(-1.2f, .84f, .64f, .24f), oct(-4.4f, .86f, .64f, .24f), oct(-6.1f, .76f, .52f, .18f)}; facets(m, eng, 6, [](int, float) { return uint32_t(M_DARK); }, {}, 20);
        Surf2 es = [&](float u, float z) { z = clampf(z, -6.1f, 2.5f); int k = 0; while (k < 3 && z < eng[k + 1].z) k++; float t = (z - eng[k].z) / (eng[k + 1].z - eng[k].z); int i = int(std::floor(u)); float f = u - i; auto at = [&](int q) { q = (q + 8) % 8; return eng[k].p[q] + (eng[k + 1].p[q] - eng[k].p[q]) * t; }; vec2 p = at(i) + (at(i + 1) - at(i)) * f; return vec3(p.x, p.y, z); };
        auto eput = [&](float u0, float u1, float z0, float z1, uint32_t mat, float tone, float skew = 0, float lift = .06f) { wornPlate(m, es, {cx, cy}, u0, u1, z0, z1, lift, .11f, skew, mat, tone, 6); };
        eput(1.03f, 1.97f, 2.35f, -.55f, M_HERO, .04f, -.25f * S); eput(1.03f, 1.97f, -.70f, -2.0f, M_SHELL, .6f, -.25f * S); eput(1.03f, 1.97f, -2.15f, -5.9f, M_HERO, -.02f, -.25f * S, .09f); eput(1.30f, 1.70f, -2.9f, -5.0f, M_ACCENT, 0, 0, .125f);
        for (int e : {0, 2}) { eput(e + .08f, e + .92f, 2.2f, -1.6f, M_HERO, -.06f); eput(e + .08f, e + .92f, -1.8f, -5.8f, M_HERO, .02f); } int side = s > 0 ? 7 : 3, in = s > 0 ? 3 : 7; eput(side + .05f, side + .95f, 2.1f, -.4f, M_HERO, .0f, .3f); eput(side + .05f, side + .95f, -3.7f, -5.9f, M_HERO, .05f, .3f); eput(in + .05f, in + .95f, 1.9f, -5.8f, M_SHELL, .5f);
        eput(5.05f, 5.95f, 2.2f, -5.8f, M_SHELL, .7f); { vec3 a = es(side + .5f, -.75f), b = es(side + .5f, -3.4f); vec3 o{.17f * S, 0, 0}; m.tube(a + o * .7f, b + o * .7f, .085f, M_DARK, 8); m.tube(a + o, b + o, .05f, M_GLOW, 6); }
        { // Raked cowl with a bright lip, dark throat and guide vanes.
          static const float SC[] = {1.05f, 1.10f, 1.02f, .84f, .78f}; auto& f0 = eng[0].p; m.grid(8, 5, true, [&](int i, int j) { vec2 q{cx + (f0[i].x - cx) * SC[j], cy - .03f + (f0[i].y - cy + .03f) * SC[j]}; float lip = 2.95f + .75f * (q.y - cy) + .10f * (q.x - cx) * S; return vec3(q.x, q.y, j == 0 ? 1.95f : j == 1 ? lip - .10f : j == 2 ? lip : j == 3 ? lip - .10f : 2.35f); }, [](int, int j) { return uint32_t(j == 0 ? M_HERO : j < 3 ? M_TRIM : M_DARK); }, [](int, int j) { return vec2{0, j == 1 || j == 2 ? .8f : 0.f}; }, 20);
          m.quad({cx - .5f, cy - .32f, 2.51f}, {cx + .5f, cy - .32f, 2.51f}, {cx + .5f, cy + .28f, 2.51f}, {cx - .5f, cy + .28f, 2.51f}, M_DARK); for (int k = -2; k <= 2; k++) m.box({cx + .19f * k - .014f, cy - .34f, 2.4f}, {cx + .19f * k + .014f, cy + .30f, 2.80f}, M_TRIM); m.box({cx - .50f, cy - .045f, 2.4f}, {cx + .50f, cy - .015f, 2.74f}, M_TRIM); }
        dress(es, {cx, cy}, 1.08f, 1.92f, 2.1f, -.4f, .06f, 4, true); dress(es, {cx, cy}, 1.06f, 1.26f, -2.4f, -5.7f, .09f, 5, true); dress(es, {cx, cy}, 1.74f, 1.94f, -2.4f, -5.7f, .09f, 5, true); works(es, {cx, cy}, 1.5f, -1.35f, 1.15f, 1.05f, .05f, .24f, .11f);
        dress(es, {cx, cy}, side + .10f, side + .90f, 1.9f, -.3f, .06f, 4, true); dress(es, {cx, cy}, side + .10f, side + .90f, -3.8f, -5.8f, .06f, 3, true); for (int k = 0; k < 3; k++) works(es, {cx, cy}, side + .5f, -1.2f - .85f * k, .8f, .72f, .0f, .20f, .07f); dress(es, {cx, cy}, 5.10f, 5.90f, 2.0f, -5.6f, .06f, 9, false); dress(es, {cx, cy}, in + .1f, in + .9f, 1.7f, -5.6f, .06f, 8, false);
        for (int e : {0, 2}) { dress(es, {cx, cy}, e + .14f, e + .86f, 2.0f, -1.5f, .06f, 5, true); dress(es, {cx, cy}, e + .14f, e + .86f, -2.0f, -5.7f, .06f, 5, true); }
        slot(m, {cx, cy, -6.75f}, .56f, .33f, .62f); for (int k = -1; k <= 1; k++) m.box({cx - .56f, cy + .17f * k - .018f, -6.70f}, {cx + .56f, cy + .17f * k + .018f, -6.35f}, M_DARK);
        for (int e = -1; e <= 1; e += 2) { vec3 a{cx, cy + .52f * e, -6.0f}; for (int k = -1; k <= 1; k++) m.box({-.20f, -.03f, -1.15f}, {.20f, .03f, 0}, M_SHELL, translate(a + vec3(.44f * k, 0, 0)) * rotX(.13f * e)); }
        for (float x : {-.28f, .28f}) o.nozzles.push_back({{cx + x, cy, -6.78f}, .33f});
        // Cranked wing in two pieces with separate flaps and a lit hinge.
        vec3 n1 = normalize(vec3(.09f * S, 1, 0)), n2 = normalize(vec3(.40f * S, 1, 0)); wing(m, {3.05f * S, .02f, 1.5f}, 4.3f, .34f, {5.05f * S, -.16f, -1.3f}, 2.6f, .20f, n1, M_HERO, M_DARK); wing(m, {3.10f * S, .01f, -2.95f}, 1.35f, .16f, {5.0f * S, -.17f, -4.05f}, .85f, .10f, n1, M_SHELL, M_DARK); m.tube({5.14f * S, -.16f, -1.5f}, {5.14f * S, -.16f, -3.7f}, .035f, M_GLOW, 6);
        wing(m, {5.22f * S, -.16f, -1.0f}, 3.0f, .20f, {6.75f * S, -.80f, -4.9f}, 1.3f, .06f, n2, M_SHELL, M_DARK); wing(m, {5.25f * S, -.15f, -4.1f}, .9f, .09f, {6.6f * S, -.74f, -6.2f}, .5f, .04f, n2, M_HERO, M_DARK);
        plate(m, [S](float u, float v) { return vec3(S * mix(3.4f, 4.8f, u), mix(.13f, -.04f, u), mix(.4f, -1.6f, u) + v); }, {S * 4, -9}, 0, 1, -.2f, -1.7f, .045f, .08f, 0, M_HERO, .06f); m.tube({6.75f * S, -.80f, -4.6f}, {6.75f * S, -.80f, -6.6f}, .045f, M_DARK, 6);
        skin({3.05f * S, .02f, 1.5f}, 4.3f, .34f, {5.05f * S, -.16f, -1.3f}, 2.6f, .20f, n1, 3, true); skin({5.22f * S, -.16f, -1.0f}, 3.0f, .20f, {6.75f * S, -.80f, -4.9f}, 1.3f, .06f, n2, 3, false);
        for (float v : {.25f, .75f}) { vec3 q = mix(vec3(3.07f * S, .02f, -2.0f), vec3(5.0f * S, -.17f, -3.7f), v); m.tube(q + vec3(0, .10f, .55f), q + vec3(0, .07f, -.75f), .055f, M_TRIM, 9); m.box(q + vec3(-.09f, -.02f, .35f), q + vec3(.09f, .17f, .75f), M_SHELL); }
        // Four slanted foils around the engine blocks, long and low, swept hard back: an X seen from behind.
        for (int e = -1; e <= 1; e += 2) { vec3 a{cx + .62f * S, cy + .48f * e, -1.7f}, b{cx + (e > 0 ? 2.9f : 2.2f) * S, cy + (e > 0 ? 1.75f : -1.55f), -6.3f}, d = b - a, nn = normalize(vec3(d.y, -d.x, 0)); if (nn.y < 0) nn = nn * -1.f; wing(m, a, 3.6f, .26f, b, 1.5f, .07f, nn, e > 0 ? M_HERO : M_SHELL, M_DARK); skin(a, 3.6f, .26f, b, 1.5f, .07f, nn, 4, e > 0); wing(m, mix(a, b, .80f) + nn * .004f, 1.86f, .135f, mix(a, b, .93f) + nn * .002f, 1.62f, .10f, nn, M_ACCENT, M_ACCENT); vec3 q0 = mix(a, b, .15f) - vec3(0, 0, 3.32f), q1 = mix(a, b, .95f) - vec3(0, 0, 1.64f); m.tube(q0, q1, .030f, M_GLOW, 6); }
        // Rail gun under the wing root: two rails with light between them.
        const float gx = 3.55f * S, gy = -.42f; m.box({gx - .26f, gy - .20f, -2.2f}, {gx + .26f, gy + .22f, 1.0f}, M_SHELL); m.box({gx - .20f, gy - .26f, -1.6f}, {gx + .20f, gy + .27f, .4f}, M_DARK); for (int e = -1; e <= 1; e += 2) m.box({gx - .07f, gy + .11f * e - .045f, .9f}, {gx + .07f, gy + .11f * e + .045f, 5.3f}, M_DARK); m.box({gx - .025f, gy - .05f, 1.0f}, {gx + .025f, gy + .05f, 4.7f}, M_GLOW); for (float z : {1.6f, 3.0f, 4.4f}) m.box({gx - .11f, gy - .19f, z}, {gx + .11f, gy + .19f, z + .22f}, M_TRIM); for (int q = 0; q < 4; q++) m.tube({gx - .30f, gy - .12f + .08f * q, -1.9f + .1f * q}, {gx + .30f, gy - .12f + .08f * q, -1.9f + .1f * q}, .03f, M_TRIM, 7); for (int q = 0; q < 9; q++) m.box({gx - .235f, gy - .215f, -1.3f + .19f * q}, {gx + .235f, gy + .245f, -1.22f + .19f * q}, M_TRIM); m.tube({gx + .17f * S, gy + .19f, .8f}, {gx + .10f * S, gy + .17f, 4.4f}, .022f, M_TRIM, 6); o.guns.push_back({gx, gy, 5.5f});
        m.box({S > 0 ? .06f : -.42f, -.05f, 6.95f}, {S > 0 ? .42f : -.06f, .03f, 7.06f}, M_GLOW);  // bow sensors
    }
    if (open) return o;
    // Cockpit: no bubble, just a low wedge of black glass sunk between armour rails, with a lit slit across its front.
    auto can = [&](float z, float a, float h) { float b = key(z).t; return Ring{z, mirror({{0, b + h}, {a * .80f, b + h * .92f}, {a, b * .93f - .05f}})}; }; facets(m, {can(5.65f, .30f, .015f), can(5.0f, .40f, .11f), can(3.2f, .50f, .17f), can(1.2f, .46f, .12f), can(.5f, .40f, .02f)}, 5, [](int, float) { return uint32_t(M_GLASS); }, {}, 20);
    m.box({-.34f, key(5.2f).t + .055f, 5.16f}, {.34f, key(5.2f).t + .095f, 5.32f}, M_GLOW); for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 10; i++) { auto w = [&](float k) { float z = mix(5.8f, .3f, k); return vec3(s * mix(.40f, .54f, std::sin(PI * std::min(1.f, k * 1.1f))), key(z).t * .95f + .05f, z); }; m.tube(w(i / 10.f), w((i + 1) / 10.f), .06f, M_HERO, 6); }
    m.box({-.05f, 1.0f, -1.0f}, {.05f, 1.16f, -3.2f}, M_DARK); m.sphere({0, 1.12f, -.9f}, {.07f, .07f, .12f}, M_TRIM, 10); return o;
}

Model buildEnemyFighter() {
    // A burning eye held inside two hooked crescents.
    Model o; Mesh& m = o.mesh; auto sec = [](float z, float w, float h) { return Ring{z, mirror({{0, h}, {w * .55f, h * .72f}, {w, 0}, {w * .55f, -h * .72f}, {0, -h}})}; };
    facets(m, {sec(2.7f, .10f, .05f), sec(1.8f, .72f, .36f), sec(.2f, 1.12f, .66f), sec(-1.8f, .86f, .52f), sec(-3.4f, .30f, .20f)}, 3, [](int i, float) { return uint32_t(i % 4 == 1 ? M_DARK : M_SHELL); }); m.sphere({0, .20f, 1.45f}, {.50f, .30f, .80f}, M_EYE, 20);
    for (int s = -1; s <= 1; s += 2) {
        float S = float(s); auto arc = [S](float v) { float a = mix(.10f, 2.62f, v), R = 4.5f + .9f * v; return vec3(S * R * std::sin(a), .55f * std::sin(v * PI) - .35f * v, .3f - R * std::cos(a)); };
        blade(m, arc, [arc](float v) { return normalize(arc(v) - vec3(0, 0, .3f)); }, [](float v) { float e = std::pow(1 - v, .6f) * std::min(1.f, .35f + v * 3); return vec2{.10f + 1.9f * e, .03f + .40f * e}; }, 34, M_SHELL, M_TRIM, M_GLOW, .10f, .80f);
        auto low = [S](float v) { float a = mix(.2f, 2.2f, v), R = 2.9f + .5f * v; return vec3(S * R * std::sin(a) * .62f, -R * std::sin(a) * .62f, .1f - R * std::cos(a)); }; blade(m, low, [low](float v) { return normalize(low(v)); }, [](float v) { return vec2{.08f + 1.05f * (1 - v), .03f + .22f * (1 - v)}; }, 22, M_SHELL, M_TRIM, M_GLOW, .2f, .7f);
        blade(m, [S](float k) { return vec3(S * (.7f + 3.4f * k), .1f + .35f * k, -.6f - 1.0f * k); }, [](float) { return vec3(0, 0, 1); }, [](float) { return vec2{.8f, .2f}; }, 6, M_DARK, M_TRIM, M_GLOW, .2f, .9f); o.guns.push_back(arc(1) + vec3(0, 0, .3f)); slot(m, {.42f * S, 0, -3.5f}, .22f, .13f, .3f); o.nozzles.push_back({{.42f * S, 0, -3.55f}, .30f});
    } return o;
}

Model buildFriendlyCruiser() {
    // Two long armour shells around a lit core, threaded through a great ring.
    Model o; Mesh& m = o.mesh; auto up = [](float z, float w, float h) { return Ring{z, mirror({{0, 3.5f + h}, {w * .38f, 3.5f + h * .90f}, {w * .86f, 3.5f + h * .30f}, {w, 3.5f}, {w * .5f, 3.4f}, {0, 3.4f}})}; }; auto fl = translate({0, 0, 0}) * scaleX({1, -1, 1});
    std::vector<Ring> top{up(238, 1.5f, .6f), up(190, 14, 5), up(110, 28, 13), up(0, 40, 21), up(-110, 47, 25), up(-190, 40, 19), up(-226, 32, 12)}, bot{up(206, 1.5f, .6f), up(160, 13, 4), up(80, 25, 9), up(-20, 35, 14), up(-120, 42, 18), up(-200, 36, 13), up(-218, 30, 9)}; auto mt = [](int i, float z) { return uint32_t((i == 1 || i == 8) && std::fmod(z + 1000, 74) < 9 ? M_ACCENT : M_SHELL); }; facets(m, top, 4, mt); facets(m, bot, 4, mt, fl);
    facets(m, {{196, mirror({{0, 3.6f}, {9, 3.6f}, {10, 0}, {9, -3.6f}, {0, -3.6f}})}, {0, mirror({{0, 3.6f}, {31, 3.6f}, {33, 0}, {31, -3.6f}, {0, -3.6f}})}, {-215, mirror({{0, 3.6f}, {30, 3.6f}, {31, 0}, {30, -3.6f}, {0, -3.6f}})}}, 4, [](int i, float) { return uint32_t(i == 1 || i == 2 || i == 5 || i == 6 ? M_WINDOW : M_DARK); });
    facets(m, {{-60, mirror({{0, 27.5f}, {2, 27}, {4, 22}})}, {-95, mirror({{0, 44}, {5, 42}, {11, 24}})}, {-140, mirror({{0, 48}, {7, 45}, {13, 24}})}, {-168, mirror({{0, 40}, {4, 38}, {8, 22}})}}, 3, [](int i, float z) { return uint32_t((i == 1 || i == 3) && z < -92 && z > -140 ? M_WINDOW : M_SHELL); });
    const int R = 96; m.grid(8, R + 1, true, [&](int i, int j) { float a = 2 * PI * j / R; vec3 n{std::cos(a), std::sin(a), 0}; static const vec2 P[] = {{4.5f, 9}, {4.5f, -11}, {1, -17}, {-3, -15}, {-4.5f, -6}, {-4.5f, 4}, {-3, 12}, {1, 14}}; return n * (88 + P[i].x) + vec3(0, 0, -70 + P[i].y); }, [&](int i, int j) { return uint32_t(i == 4 ? M_GLOW : i == 0 && j % 12 < 4 ? M_WINDOW : i == 0 && j % 12 == 7 ? M_ACCENT : i == 2 || i == 6 ? M_DARK : M_SHELL); }, [](int, int) { return vec2{}; }, 25);
    for (int k = 0; k < 4; k++) { float a = PI / 4 + k * PI / 2; vec3 d{std::cos(a), std::sin(a), 0}; blade(m, [&](float v) { return d * mix(20.f, 85.f, v) + vec3(0, 0, -92 + 20 * v); }, [](float) { return vec3(0, 0, 1); }, [](float v) { return vec2{26 - 12 * v, 3.4f - 1.4f * v}; }, 6, M_SHELL, M_TRIM, M_GLOW, .15f, .95f); }
    for (int s = -1; s <= 1; s += 2) { float S = float(s); m.tube({26 * S, 21, 40}, {33 * S, 21.5f, -150}, .8f, M_GLOW, 6); slot(m, {17 * S, 9, -227}, 12, 3.6f, 9); slot(m, {17 * S, -8, -220}, 11, 3, 9); for (float x : {10.f, 24.f}) { o.nozzles.push_back({{x * S, 9, -228}, 5.2f}); } o.nozzles.push_back({{17 * S, -8, -221}, 5}); greebleRect(m, 70 + s, {S * 6 + (s > 0 ? 7.f : -7.f), 25.f, -55}, {0, 0, 1}, {-1, 0, 0}, 70, 9, 7, 2.6f, .6f); }
    return o;
}

Model buildEnemyCruiser(int half) {
    // A cluster of black crystal blades with fire in the gaps. The two halves meet at z = 0.
    Model o; Mesh& m = o.mesh; Rng r(400 + half); auto S6 = [](float z, float w, float h) { return Ring{z, mirror({{0, h}, {w * .70f, h * .45f}, {w, -h * .05f}, {w * .62f, -h * .55f}, {0, -h}})}; }; auto mt = [](int i, float) { return uint32_t(i == 2 || i == 5 ? M_DARK : M_SHELL); };
    if (half == 0) {
        facets(m, {S6(268, 1, 1), S6(200, 10, 13), S6(110, 24, 27), S6(40, 32, 34), S6(0, 33, 34)}, 3, mt); m.box({-24, -24, -8}, {24, 24, 2}, M_SCORCHED);
        for (int s = -1; s <= 1; s += 2) { float S = float(s); shard(m, {24 * S, 4, -4}, {60 * S, 14, 300}, 17, .42f, .35f, 6, M_SHELL, M_DARK); shard(m, {14 * S, -20, 6}, {30 * S, -44, 215}, 12, .5f, .3f, 6, M_SHELL, M_DARK); shard(m, {8 * S, 26, 10}, {20 * S, 62, 190}, 11, .5f, .3f, 6, M_SHELL, M_DARK); m.tube({33 * S, 3, 30}, {38 * S, 7, 180}, 1.3f, M_GLOW, 6); m.tube({15 * S, -29, 20}, {16 * S, -25, 130}, 1.0f, M_GLOW, 6); }
        m.sphere({0, 9, 178}, {8, 7, 26}, M_EYE, 20);
    } else {
        facets(m, {S6(0, 33, 34), S6(-60, 40, 40), S6(-140, 38, 36), S6(-215, 22, 20), S6(-240, 12, 10)}, 3, mt); m.box({-24, -24, -2}, {24, 24, 8}, M_SCORCHED);
        for (int s = -1; s <= 1; s += 2) { float S = float(s); shard(m, {28 * S, 10, 6}, {128 * S, 58, -300}, 20, .36f, .4f, 6, M_SHELL, M_DARK); shard(m, {26 * S, -14, -10}, {92 * S, -56, -285}, 16, .4f, .4f, 6, M_SHELL, M_DARK); shard(m, {10 * S, 30, -20}, {36 * S, 108, -262}, 13, .4f, .38f, 6, M_SHELL, M_DARK); m.tube({39 * S, 8, -20}, {70 * S, 25, -170}, 1.5f, M_GLOW, 6); m.tube({37 * S, -12, -30}, {55 * S, -32, -170}, 1.2f, M_GLOW, 6); slot(m, {9 * S, 0, -243}, 6, 7, 10); o.nozzles.push_back({{9 * S, 0, -244}, 7}); }
        m.tube({0, 41, -20}, {0, 37, -150}, 1.4f, M_GLOW, 6);
    } return o;
}

Mesh dressHull(const Mesh& hull, vec3 lo, vec3 hi, float cell, uint32_t seed) {
    Mesh m; Rng r(seed); auto cast = [&](vec3 o, vec3 d, vec3& p) { float best = 1e9f; for (size_t i = 0; i + 2 < hull.idx.size(); i += 3) { vec3 a = hull.v[hull.idx[i]].p, e1 = hull.v[hull.idx[i + 1]].p - a, e2 = hull.v[hull.idx[i + 2]].p - a, h = cross(d, e2); float q = dot(e1, h); if (std::fabs(q) < 1e-7f) continue; q = 1 / q; vec3 s = o - a; float u = q * dot(s, h); if (u < 0 || u > 1) continue; vec3 w = cross(s, e1); float v = q * dot(d, w); if (v < 0 || u + v > 1) continue; float t = q * dot(e2, w); if (t > 0 && t < best) best = t; } p = o + d * best; return best < 1e8f; };
    for (int face = 0; face < 2; face++) {
        vec3 d = face ? vec3(0, -1, 0) : vec3(-1, 0, 0); float a0 = face ? lo.x : lo.y, a1 = face ? hi.x : hi.y;
        for (float z = lo.z; z < hi.z; z += cell) for (float a = a0; a < a1; a += cell) {
            auto at = [&](float u, float v, vec3& p) { float zz = z + cell * u, aa = a + cell * v; return cast(face ? vec3(aa, 200, zz) : vec3(200, aa, zz), d, p); };
            vec3 A, B, C, D, E; if (!at(.02f, .02f, A) || !at(.98f, .02f, B) || !at(.02f, .98f, C) || !at(.98f, .98f, D) || !at(.5f, .5f, E)) continue;
            vec3 N = normalize(cross(B - A, C - A)); if (dot(N, d) > 0) N = N * -1.f; if (face ? N.y < std::fabs(N.x) : N.x <= std::fabs(N.y)) continue; if (std::fabs(dot(D - A, N)) > .45f || std::fabs(dot(E - A, N)) > .3f || length(C - A) > cell * 2.2f) continue;
            vec3 U = normalize(B - A), V = cross(U, N), o = A; float w = length(B - A), h = dot(C - A, V); if (h < 0) { o = A + V * h; h = -h; } float k = r.f();
            if (k < .50f) greebleRect(m, r.u(), o, U, V, w, h, cell * .30f, cell * .16f, .88f);
            else if (k < .84f) {  // stepped armour with a worked-over top
                float t = cell * r.range(.03f, .08f); slab(m, o, U, V, N, .1f, w - .1f, .1f, h - .1f, t, r.chance(.7f) ? M_SHELL : M_HULL, .14f); float x0 = r.range(.08f, .4f), x1 = r.range(.6f, .92f), y0 = r.range(.08f, .4f), y1 = r.range(.6f, .92f);
                slab(m, o + N * t, U, V, N, w * x0, w * x1, h * y0, h * y1, t * .8f, r.chance(.5f) ? M_SHELL : M_DARK, .10f); if (r.chance(.6f)) greebleRect(m, r.u(), o + N * (t * 1.8f) + U * (w * (x0 + .05f)) + V * (h * (y0 + .05f)), U, V, w * (x1 - x0 - .1f), h * (y1 - y0 - .1f), cell * .16f, cell * .07f, .9f);
                for (int e = 0; e < 4; e++) { vec3 q = o + U * (e & 1 ? w - .45f : .45f) + V * (e & 2 ? h - .45f : .45f) + N * t; m.tube(q, q + N * .10f, .13f, M_TRIM, 8); }
            } else if (k < .93f) { float H = cell * r.range(.22f, .42f); slab(m, o, U, V, N, w * .1f, w * .9f, h * .12f, h * .88f, H, M_SHELL, .3f); slab(m, o, U, V, N, w * .07f, w * .93f, h * .3f, h * .36f, H * .7f, M_DARK, .05f); slab(m, o, U, V, N, w * .06f, w * .94f, h * .55f, h * .58f, H * .62f, M_GLOW, .02f); greebleRect(m, r.u(), o + N * H + U * (w * .14f) + V * (h * .16f), U, V, w * .72f, h * .68f, cell * .18f, cell * .10f, .9f); }
            else { slab(m, o, U, V, N, .05f, w - .05f, .05f, h - .05f, .12f, M_DARK, .05f); for (int e = 0; e < 5; e++) { float y = h * (.14f + .18f * e), R = h * r.range(.035f, .075f); m.tube(o + V * y + N * (R + .1f), o + V * y + U * w + N * (R + .1f), R, e & 1 ? M_TRIM : M_DARK, 10); } for (float x : {.2f, .8f}) slab(m, o, U, V, N, w * x - .2f, w * x + .2f, h * .06f, h * .94f, h * .19f, M_HULL, .06f); }
        }
    }
    return m;
}
Mesh buildBattery(int part) {
    Mesh m; const vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1}; Rng r(4400 + part); auto up = [](float y) { return frame({0, y, 0}, {0, 1, 0}, {0, 0, 1}); };
    if (part == 0) {
        m.box({-11.6f, -11, -11.6f}, {11.6f, -1.2f, 11.6f}, M_DARK); greebleRect(m, 41, {-11.6f, -1.2f, -11.6f}, X, Z, 23.2f, 23.2f, 1.9f, 1.25f, .88f);
        for (int k = 0; k < 4; k++) {  // skirts: armour over machinery
            Xform q = rotY(k * PI / 2); vec3 U = q.X, N = q.Z, V = Y; vec3 o = N * 11.6f - U * 11.6f - Y * 11; greebleRect(m, 60 + k, o, V, U, 9.6f, 23.2f, 2.0f, 1.0f, .9f);
            for (float a = .3f; a < 22;) { float w = r.range(2.2f, 5.0f); if (a + w > 22.9f) w = 22.9f - a; if (r.chance(.68f)) { float y0 = r.range(2.5f, 5.5f); slab(m, o + N * .9f, U, V, N, a, a + w - .25f, y0, 9.5f, r.range(.35f, .7f), M_SHELL, .16f); slab(m, o + N * 1.2f, U, V, N, a + .3f, a + w - .55f, y0 + .4f, y0 + 1.1f, .45f, M_DARK, .06f); if (r.chance(.5f)) m.boxC(o + U * (a + w * .5f) + V * 8.6f + N * 1.66f, k & 1 ? vec3(.06f, .07f, w * .28f) : vec3(w * .28f, .07f, .06f), M_GLOW); } a += w; }
        }
        m.lathe({{8.4f, -1.2f}, {8.4f, -.3f}, {8.0f, .1f}, {7.3f, .1f}, {7.3f, -.15f}, {6.9f, -.15f}, {6.9f, .35f}, {6.2f, .5f}, {0, .5f}}, {M_SHELL, M_TRIM, M_SHELL, M_DARK, M_GLOW, M_DARK, M_TRIM, M_DARK}, up(0), 96);
        for (int i = 0; i < 48; i++) { float a = 2 * PI * i / 48; vec3 d{std::cos(a), 0, std::sin(a)}; m.tube(d * 7.65f + Y * .05f, d * 7.65f + Y * .26f, .13f, M_TRIM, 8); if (i % 4 == 0) { vec3 t{-d.z, 0, d.x}; slab(m, d * 8.35f - Y * .95f, t, Y, d, -.34f, .34f, 0, .75f, .5f, M_HULL, .06f); } }
        for (int s = -1; s <= 1; s += 2) for (int e = -1; e <= 1; e += 2) { vec3 c{9.7f * s, -1.0f, 9.7f * e}; m.roundBox(c + Y * .7f, {1.45f, .8f, 1.45f}, .2f, M_SHELL); greebleRect(m, 80 + s + 2 * e, c + vec3(-1.2f, 1.5f, -1.2f), X, Z, 2.4f, 2.4f, .7f, .35f, .9f); m.boxC(c + Y * .8f, {1.5f, .07f, .9f}, M_GLOW); m.tube(c + vec3(0, 1.4f, 0), c + vec3(0, 4.2f, 0), .05f, M_TRIM, 6); }
        for (int s = -1; s <= 1; s += 2) for (int q = 0; q < 3; q++) m.tube({(9.0f + q * .42f) * s, -.55f, -8.2f}, {(9.0f + q * .42f) * s, -.55f, 8.2f}, .16f, q == 1 ? M_TRIM : M_DARK, 10);
    } else if (part == 1) {
        auto P = [](float w, float h) { return std::vector<vec2>{{0, .5f + 4.6f * h}, {2.5f * w, .5f + 4.6f * h}, {4.2f * w, .5f + 3.6f * h}, {5.1f * w, .5f + 2.0f * h}, {4.9f * w, .5f + .9f * h}, {4.2f * w, .45f}}; };
        std::vector<Ring> hr{{-6.8f, P(.62f, .72f)}, {-5.8f, P(.86f, .95f)}, {-2.4f, P(1, 1)}, {1.6f, P(1, 1)}, {4.0f, P(.88f, .80f)}, {5.5f, P(.72f, .56f)}}; std::vector<Ring> full = hr; for (auto& q : full) q.p = mirror(q.p); facets(m, full, 1, [](int, float) { return uint32_t(M_DARK); }, {}, 14);
        for (int s = -1; s <= 1; s += 2) {
            float S = float(s); Surf2 f = [&hr, S](float u, float z) { z = clampf(z, -6.8f, 5.5f); size_t k = 0; while (k + 2 < hr.size() && z > hr[k + 1].z) k++; float t = (z - hr[k].z) / (hr[k + 1].z - hr[k].z); int i = std::clamp(int(u), 0, 4); auto mix = [](vec2 a, vec2 b, float t) { return a + (b - a) * t; }; vec2 a = mix(hr[k].p[i], hr[k + 1].p[i], t), b = mix(hr[k].p[i + 1], hr[k + 1].p[i + 1], t), p = mix(a, b, u - i); return vec3(p.x * S, p.y, z); }; const vec2 ax{0, 2.4f};
            for (int i = 0; i < 5; i++) for (float z = -6.6f; z < 5.2f;) {
                float len = r.range(.9f, 2.3f); if (z + len > 4.9f) len = 5.45f - z; for (float k : {-5.8f, -2.4f, 1.6f, 4.0f}) if (z < k - .05f && z + len > k) len = k - z; float a = z + .04f, b = z + len - .04f, u0 = i + (i ? .05f : .02f), u1 = i + .95f;
                if (len > .35f) { float q = r.f(), lift = r.range(.10f, .20f), tone = r.range(-.28f, .20f); if (q < .66f) { wornPlate(m, f, ax, u0, u1, a, b, lift, .26f, 0, M_SHELL, tone, 2, .07f); float g = r.range(.12f, .3f); if (r.chance(.65f)) wornPlate(m, f, ax, mix(u0, u1, g), mix(u0, u1, 1 - g * .7f), mix(a, b, .15f), mix(a, b, r.range(.55f, .85f)), lift + .11f, .14f, 0, r.chance(.75f) ? M_SHELL : M_DARK, tone - .12f, 1, .05f); for (float e : {.08f, .92f}) for (float c : {.08f, .92f}) { float uu = mix(u0, u1, e), zz = mix(a, b, c); vec3 p = f(uu, zz), N = surfNormal(f, ax, mix(u0, u1, .5f), zz, .02f, .02f); m.tube(p + N * lift, p + N * (lift + .05f), .06f, M_TRIM, 8); } }
                    else { vec3 A = f(u0, a), B = f(u0, b), C = f(u1, a), U = normalize(B - A), N = surfNormal(f, ax, (u0 + u1) / 2, (a + b) / 2, .02f, .02f), V = cross(U, N); float h = dot(C - A, V); vec3 o = h < 0 ? A + V * h : A; greebleRect(m, r.u(), o, U, V, length(B - A), std::fabs(h), .62f, .42f, .92f); } }
                z += len;
            }
            m.roundBox({6.0f * S, 4.4f, -3.2f}, {.8f, .62f, 1.3f}, .16f, M_SHELL); m.tube({5.0f * S, 4.0f, -3.2f}, {5.6f * S, 4.3f, -3.2f}, .30f, M_TRIM, 12); m.tube({6.0f * S, 4.4f, -1.95f}, {6.0f * S, 4.4f, -1.6f}, .46f, M_DARK, 20); m.tube({6.0f * S, 4.4f, -1.62f}, {6.0f * S, 4.4f, -1.52f}, .34f, M_EYE, 20); greebleRect(m, 90 + s, {6.0f * S - .6f, 5.0f, -4.3f}, X, Z, 1.2f, 2.0f, .5f, .22f, .9f);
            m.boxC({5.40f * S, 2.75f, -.4f}, {.05f, .07f, 1.5f}, M_GLOW); m.tube({3.0f * S, 4.9f, -5.2f}, {3.2f * S, 8.4f, -5.6f}, .06f, M_TRIM, 6); m.tube({3.0f * S, 4.9f, -5.2f}, {3.08f * S, 6.2f, -5.35f}, .11f, M_DARK, 8);
            for (int q = 0; q < 3; q++) { vec3 a{(3.2f + .35f * q) * S, 1.1f, 4.9f}, b{(2.9f + .3f * q) * S, .75f, 6.3f}, c{(2.5f + .18f * q) * S, 1.5f, 7.3f}; m.tube(a, b, .11f, M_DARK, 8); m.tube(b, c, .11f, M_DARK, 8); m.sphere(b, vec3(.13f), M_DARK, 8); }  // hoses to the guns
            for (int q = 0; q < 6; q++) m.tube({5.3f * S, 1.0f + q * .42f, -4.9f}, {5.3f * S, 1.0f + q * .42f, -4.3f}, .035f, M_TRIM, 6); for (float z : {-4.9f, -4.3f}) m.tube({5.3f * S, .8f, z}, {5.3f * S, 3.3f, z}, .045f, M_TRIM, 6);
        }
        m.boxC({0, 2.3f, 5.3f}, {3.5f, 1.35f, .35f}, M_DARK); for (float x : {-3.45f, 0.f, 3.45f}) m.roundBox({x, 2.35f, 5.7f}, {.32f, 1.45f, .55f}, .1f, M_SHELL); m.roundBox({0, 3.85f, 5.55f}, {3.75f, .28f, .6f}, .1f, M_SHELL); m.boxC({0, 3.87f, 6.17f}, {1.2f, .07f, .04f}, M_EYE);
        m.lathe({{1.25f, 4.9f}, {1.25f, 5.6f}, {1.0f, 5.9f}, {1.0f, 6.1f}, {.7f, 6.3f}, {0, 6.35f}}, {M_SHELL, M_TRIM, M_DARK, M_SHELL, M_TRIM}, frame({0, 0, -1.2f}, Y, Z), 32); for (int k = 0; k < 8; k++) { float a = 2 * PI * k / 8; m.boxC({1.22f * std::cos(a), 5.3f, -1.2f + 1.22f * std::sin(a)}, vec3(.13f), M_EYE); }
    } else if (part == 2) {  // a beam cannon: glowing coils in a cage, four prongs round the emitter
        m.roundBox({0, 0, .2f}, {1.35f, 1.25f, 1.4f}, .22f, M_SHELL); m.tube({-1.5f, 0, 0}, {1.5f, 0, 0}, .62f, M_TRIM, 20); m.tube({0, 0, 1}, {0, 0, 13.0f}, .50f, M_DARK, 24);
        for (int i = 0; i < 13; i++) { float z = 1.9f + i * .82f, R = 1.02f - .022f * i; m.lathe({{.5f, z}, {R - .08f, z}, {R, z + .07f}, {R, z + .37f}, {R - .08f, z + .44f}, {.5f, z + .44f}}, {M_DARK, M_TRIM, i % 4 == 3 ? M_SHELL : M_HULL, M_TRIM, M_DARK}, {}, 40); m.tube({0, 0, z + .50f}, {0, 0, z + .72f}, R * .74f, M_GLOW, 28, false); }
        for (int k = 0; k < 4; k++) { float a = PI / 4 + k * PI / 2; vec3 d{std::cos(a), std::sin(a), 0}, t{-d.y, d.x, 0}; for (int i = 0; i < 4; i++) { float z = 1.5f + i * 2.85f; slab(m, d * (1.0f - .05f * i), t, Z, d, -.27f, .27f, z, z + 2.7f, .24f, M_SHELL, .07f); slab(m, d * (1.22f - .05f * i), t, Z, d, -.14f, .14f, z + .3f, z + 1.6f, .10f, M_DARK, .03f); vec3 q = d * (1.22f - .05f * i) + Z * (z + 2.2f); m.tube(q, q + d * .07f, .09f, M_TRIM, 8); }
            vec3 b0 = d * .85f + Z * 12.8f, b1 = d * 1.12f + Z * 14.6f, b2 = d * .62f + Z * 17.0f; m.tube(b0, b1, .25f, M_SHELL, 6); m.tube(b1, b2, .20f, M_SHELL, 6); m.sphere(b1, vec3(.27f), M_TRIM, 10); m.tube(d * .80f + Z * 13.3f, d * .95f + Z * 14.5f, .07f, M_GLOW, 6); }
        for (float z : {5.0f, 9.1f, 12.7f}) m.lathe({{.9f, z}, {1.36f, z}, {1.42f, z + .08f}, {1.42f, z + .42f}, {1.36f, z + .5f}, {.9f, z + .5f}}, {M_DARK, M_TRIM, M_SHELL, M_TRIM, M_DARK}, {}, 40);
        m.lathe({{.5f, 13.0f}, {.66f, 13.2f}, {.66f, 13.6f}, {.42f, 13.9f}, {0, 14.0f}}, {M_TRIM, M_TRIM, M_EYE, M_EYE}, {}, 28); m.tube({0, 1.55f, -.6f}, {0, 1.45f, 4.6f}, .24f, M_DARK, 12); m.tube({0, 1.45f, 3.0f}, {0, 1.42f, 6.4f}, .15f, M_TRIM, 12);
    } else {
        for (int k = 0; k < 4; k++) { Xform q = rotY(k * PI / 2); vec3 c = q.X * 6 + q.Z * 6; m.box(c + vec3(-1.1f, -40, -1.1f), c + vec3(1.1f, -10.5f, 1.1f), M_SHELL); greebleRect(m, 70 + k, q.Z * 5.4f - q.X * 5 - Y * 40, Y, q.X, 29, 10, 2.4f, 1.1f, .9f); for (int i = 0; i < 3; i++) m.tube(q.X * -6 + q.Z * 6.6f - Y * (39.f - 9 * i), q.X * 6 + q.Z * 6.6f - Y * (30.f - 9 * i), .35f, M_TRIM, 8); }
        m.box({-5.4f, -40, -5.4f}, {5.4f, -10, 5.4f}, M_DARK);
    }
    return m;
}
Mesh buildTurret() {
    Mesh m; m.tube({0, -4, 0}, {0, -1.2f, 0}, 3.6f, M_DARK, 20); m.roundBox({0, 0, -.6f}, {2.6f, 1.6f, 3.2f}, .5f, M_HULL); m.roundBox({0, 1.7f, -1.4f}, {1.3f, .4f, 1.4f}, .2f, M_DARK);
    for (float x : {-1.3f, 1.3f}) { m.tube({x, .1f, 2}, {x, .1f, 10}, .34f, M_DARK, 12); m.tube({x, .1f, 2}, {x, .1f, 5}, .58f, M_HULL, 12); m.tube({x, .1f, 9.2f}, {x, .1f, 10.4f}, .5f, M_TRIM, 12); } m.boxC({0, .2f, 2.7f}, {.6f, .2f, .1f}, M_EYE); return m;
}
Mesh buildTorpedo() { Mesh m; m.lathe({{0, 1.6f}, {.16f, 1.4f}, {.24f, 1.0f}, {.24f, -1.2f}, {.17f, -1.5f}}, {M_TRIM, M_TRIM, M_HULL, M_DARK}, {}, 16); m.lathe({{.17f, -1.5f}, {0, -1.4f}}, {M_ENGINE}, {}, 16); return m; }

std::vector<Mesh> buildDebris() {
    std::vector<Mesh> o; Rng r(99);
    for (int k = 0; k < 8; k++) {
        Mesh m; vec3 h{r.range(.25f, .6f), r.range(.04f, .22f), r.range(.45f, .6f)}; uint32_t sd = r.u();
        // Bent plate with ragged edges.
        const int n = 9; for (int s = -1; s <= 1; s += 2) m.grid(n, n, false, [&](int i, int j) { float u = 2.f * i / (n - 1) - 1, v = 2.f * j / (n - 1) - 1; bool e = i == 0 || j == 0 || i == n - 1 || j == n - 1; float a = noise1(u * 2.1f + v * 3.3f, sd), b = noise1(v * 2.7f - u * 1.9f, sd + 1); float q = e ? 1 + .35f * noise1(float(i * 7 + j * 13), sd + 2) : 1; return vec3(u * h.x * q, s * h.y * (e ? .25f : 1.f) + a * .16f + u * u * .1f, v * h.z * q + b * .06f); }, [&](int i, int j) { return i == 0 || j == 0 || i == n - 2 || j == n - 2 ? M_SCORCHED : M_HULL; }, [](int, int) { return vec2{}; }, 30);
        for (int i = 0; i < 5; i++) { vec3 a{r.range(-h.x, h.x), r.range(-.1f, .1f), r.range(-h.z, h.z)}; m.tube(a, a + vec3(r.range(-.4f, .4f), r.range(-.3f, .3f), r.range(-.4f, .4f)), r.range(.012f, .03f), M_SCORCHED, 6); }
        o.push_back(std::move(m));
    }
    return o;
}
std::vector<Mesh> buildHullTiles() {
    std::vector<Mesh> o; for (int k = 0; k < 14; k++) { Mesh m; bool sm = k < SMOOTH_TILES; m.quad({0, 0, 0}, {TILE, 0, 0}, {TILE, 0, TILE}, {0, 0, TILE}, M_HULL); greebleRect(m, 200 + k, {0, 0, 0}, {1, 0, 0}, {0, 0, 1}, TILE, TILE, sm ? 15.f : 9.f + (k % 3) * 1.5f, sm ? 5.f : 11.f + (k % 4) * 2.f, sm ? .35f : .85f); o.push_back(std::move(m)); }
    return o;
}
Mesh buildBeam() {  // 20 m long, 16 m deep truss segment
    Mesh m; Rng r(5); for (float y : {-6.f, 6.f}) for (float z : {-6.f, 6.f}) m.box({-10, y - 1.6f, z - 1.6f}, {10, y + 1.6f, z + 1.6f}, M_HULL);
    m.box({-10, -4, -4}, {10, 4, 4}, M_DARK); for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 2; i++) { float x = -10.f + 10 * i; m.tube({x, -6, 6.f * s}, {x + 10, 6, 6.f * s}, .7f, M_DARK, 8); m.tube({x, 6.f * s, -6}, {x + 10, 6.f * s, 6}, .7f, M_DARK, 8); }
    for (int i = 0; i < 6; i++) { float x = r.range(-9, 7); m.box({x, 7.6f, r.range(-5, 0)}, {x + 2.2f, r.range(8.2f, 10), r.range(1, 5)}, M_HULL); } m.sphere({0, 8, 6}, vec3(.7f), M_LAMP, 10); m.sphere({0, -8, -6}, vec3(.7f), M_LAMP, 10); return m;
}
// One of the mothership's two great armour shells, in canyon coordinates (z = 0 at the reactor mouth). Mirrored for the other side.
Mesh buildMotherShell() {
    Mesh m; auto sec = [](const ShellSize& q) { float w = q.out - SHELL_IN; return Ring{q.z, {{SHELL_IN, q.top * .80f}, {SHELL_IN + w * .22f, q.top}, {SHELL_IN + w * .62f, q.top * .78f}, {SHELL_IN + w * .90f, q.top * .28f}, {q.out, -q.bot * .04f}, {SHELL_IN + w * .66f, -q.bot * .74f}, {SHELL_IN + w * .22f, -q.bot}, {SHELL_IN, -q.bot * .80f}}}; }; std::vector<Ring> r; for (auto& q : SHELL_SIZES) r.push_back(sec(q));
    std::vector<Ring> base = r;
    auto lip = [&](float z, int k) { size_t i = 0; while (i + 2 < r.size() && z > r[i + 1].z) i++; float t = (z - r[i].z) / (r[i + 1].z - r[i].z); return vec3(mix(r[i].p[k].x, r[i + 1].p[k].x, t), mix(r[i].p[k].y, r[i + 1].p[k].y, t), z); };
    // Smooth hull under thousands of separate plates: big ones, smaller ones on top, and machinery where one is missing.
    auto rnd = Rng(515); Surf2 sf = [&](float u, float z) { z = clampf(z, -3049, 1679); u = clampf(u, 0, 7); int i = std::min(6, int(u)); float t = u - i; vec3 a = lip(z, std::max(0, i - 1)), b = lip(z, i), c = lip(z, i + 1), d = lip(z, std::min(7, i + 2)); vec3 p{cubic(a.x, b.x, c.x, d.x, t), cubic(a.y, b.y, c.y, d.y, t), z}; return vec3(std::max(SHELL_IN, SHELL_IN + (p.x - SHELL_IN) * .955f), p.y * .955f, z); };
    m.grid(71, 96, false, [&](int i, int j) { return sf(i * .1f, mix(-3049.f, 1679.f, j / 95.f)); }, [](int, int) { return uint32_t(M_DARK); }, [](int, int) { return vec2{}; }, 40);
    auto width = [&](float z) { return lip(z, 4).x - SHELL_IN; }; auto axis = [&](float z) { return vec2{SHELL_IN + width(z) * .4f, 0}; };
    auto tower = [&](float u, float z, float w, float d, float h, uint32_t mat) { vec3 p = sf(u, z), U{0, 0, 1}, V = normalize(sf(u + .05f, z) - sf(u - .05f, z)), N = normalize(cross(V, U)); if (dot(N, vec3(p.x - axis(z).x, p.y, 0)) < 0) N = N * -1.f; slab(m, p, U, V, N, -w / 2, w / 2, -d / 2, d / 2, h, mat, 1.5f); return p + N * h; };
    int band = 0; for (float z = -3040; z < 1640; band++) {
        float L = rnd.range(70, 175) * (z < -2300 ? .7f : 1.f), z1 = std::min(1668.f, z + L), grow = clampf(width((z + z1) / 2) / 500, .25f, 1.3f);
        for (float u = .04f; u < 6.9f;) {
            float du = rnd.range(.28f, .95f) / std::max(.55f, grow), u1 = std::min(6.96f, u + du); if (6.96f - u1 < .15f) u1 = 6.96f; float gap = 3.2f, gu = .012f / grow, zz0 = z + gap, zz1 = z1 - gap, lift = rnd.range(5, 17) * std::min(1.f, grow + .2f), tone = rnd.range(-.34f, .26f); int nu = std::max(2, int((u1 - u) * 7));
            if (rnd.f() < .10f && grow > .5f) { vec3 p = sf((u + u1) / 2, (z + z1) / 2), V = normalize(sf(u1, (z + z1) / 2) - sf(u, (z + z1) / 2)), U{0, 0, 1}, N = normalize(cross(V, U)); if (dot(N, vec3(p.x - axis(z).x, p.y, 0)) < 0) N = N * -1.f; float h = length(sf(u1, z) - sf(u, z)) * .92f; greeble(m, rnd, p - U * (L * .46f) - V * (h * .5f) + N * 2.f, U, V, N, 0, L * .92f, 0, h, 26, 26, .9f); u = u1; continue; }
            float split = rnd.f(); if (split < .45f) { float zm = mix(zz0, zz1, rnd.range(.35f, .65f)); plate(m, sf, axis(z), u + gu, u1 - gu, zz0, zm - 1.5f, lift, 26, 0, M_SHELL, tone, nu, 2, .02f); plate(m, sf, axis(z), u + gu, u1 - gu, zm + 1.5f, zz1, lift * rnd.range(.6f, 1.1f), 26, 0, M_SHELL, tone + rnd.range(-.15f, .15f), nu, 2, .02f); } else plate(m, sf, axis(z), u + gu, u1 - gu, zz0, zz1, lift, 26, rnd.chance(.25f) ? L * .10f : 0, M_SHELL, tone, nu, 2, .02f);
            for (int k = rnd.below(4); k > 0 && grow > .35f; k--) { float a = rnd.range(.05f, .6f), b = a + rnd.range(.12f, .36f), c = rnd.range(.06f, .55f), d = c + rnd.range(.15f, .4f); plate(m, sf, axis(z), mix(u, u1, a), mix(u, u1, b), mix(zz0, zz1, c), mix(zz0, zz1, d), lift + rnd.range(3, 11), 14, 0, rnd.chance(.8f) ? M_SHELL : M_DARK, tone + rnd.range(-.25f, .2f), 2, 1, .05f); }
            u = u1;
        }
        // Every third joint is a glowing trench round the hull.
        if (band % 4 == 1) for (float u = .5f; u < 6.4f; u += .62f) if (rnd.chance(.72f)) plate(m, sf, axis(z), u, u + .52f, z1 - 1.7f, z1 + 1.7f, 4.5f, 8, 0, M_GLOW, 0, 5, 1, .02f);
        z = z1;
    }
    // Superstructure: stepped towers along the crest and the flank, thicker towards the stern, and lit docking bays.
    for (int i = 0; i < 210; i++) { float z = mix(-2300.f, 1450.f, std::pow(rnd.f(), .7f)), u = rnd.chance(.6f) ? rnd.range(.6f, 2.2f) : rnd.range(2.3f, 6.3f), k = clampf(width(z) / 700, .3f, 1.1f), w = rnd.range(22, 74) * k, d = rnd.range(16, 48) * k, h = (14 + rnd.range(10, 62) * (u < 2.3f ? 1.f : .45f)) * k; tower(u, z, w, d, h, M_HULL); tower(u, z + w * rnd.range(-.15f, .15f), w * .62f, d * .62f, h * 1.45f, rnd.chance(.14f) ? M_WINDOW : M_HULL); if (h > 34 && rnd.chance(.25f)) { vec3 p = tower(u, z, w * .2f, d * .2f, h * 1.8f, M_DARK); m.tube(p, p + vec3(0, u < 3 ? h * 1.1f : -h * .8f, 0), 1.1f, M_DARK, 6); m.sphere(p + vec3(0, u < 3 ? h * 1.1f : -h * .8f, 0), vec3(2.2f), M_LAMP, 8); } }
    for (int i = 0; i < 11; i++) { float z = -1750 + 300.f * i, u = i & 1 ? 3.35f : 4.3f; plate(m, sf, axis(z), u, u + .10f, z, z + 95, 21, 30, 0, M_BAY, 0, 1, 2, .01f); plate(m, sf, axis(z), u - .05f, u - .01f, z - 8, z + 103, 34, 44, 0, M_SHELL, -.2f, 1, 2, .02f); plate(m, sf, axis(z), u + .11f, u + .15f, z - 8, z + 103, 34, 44, 0, M_SHELL, -.2f, 1, 2, .02f); }
    // Machinery on a patch of any surface, seated on its tangent plane and tinted as one piece.
    auto patch = [&](const Surf2& f, vec3 out, float u, float z, float w, float h, float lift, float grain, float tall, float busy) {
        vec3 p = f(u, z), U = normalize(f(u, z + 8) - f(u, z - 8)), V = normalize(f(u + .02f, z) - f(u - .02f, z)), N = normalize(cross(V, U)); if (dot(N, out) < 0) N = N * -1.f; V = cross(U, N); size_t v0 = m.v.size(), t0 = m.mat.size(); float tone = rnd.range(-.42f, .20f);
        greeble(m, rnd, p - U * (w / 2) - V * (h / 2) + N * lift, U, V, N, 0, w, 0, h, grain, tall, busy); for (size_t i = v0; i < m.v.size(); i++) m.v[i].uv.x = tone; for (size_t i = t0; i < m.mat.size(); i++) if (m.mat[i] == M_HULL) m.mat[i] = M_SHELL; };
    auto outOf = [&](float u, float z) { vec3 p = sf(u, z); return vec3(p.x - axis(z).x, p.y, 0); }; auto arc = [&](float u, float z) { return length(sf(u + .05f, z) - sf(u - .05f, z)) * 10; };  // metres per unit of u
    // Outside: blocks of machinery in three sizes cover about half the armour.
    for (float z = -2990; z < 1600; z += 58) { float g = clampf(width(z) / 600, .22f, 1.f); for (float u = .35f; u < 6.75f;) { float len = std::max(20.f, arc(u, z)), h = rnd.range(34, 70) * std::sqrt(g), du = h / len; if (rnd.chance(.50f)) patch(sf, outOf(u + du / 2, z), u + du / 2, z + 28, rnd.range(34, 55), h * .9f, 11, rnd.range(9, 17), rnd.range(12, 27) * std::sqrt(g), .86f); u += du * rnd.range(1.0f, 1.35f); } }
    // Great ribs round the hull with stepped shoulders, and keels along it.
    for (float z = -2900; z < 1560; z += 218) { float g = clampf(width(z) / 420, .28f, 1.f); for (float u = .25f; u < 6.7f; u += .54f) { float u1 = std::min(6.8f, u + .50f); plate(m, sf, axis(z), u, u1, z, z + 25 * g, 33 * g, 44, 0, M_SHELL, -.22f, 5, 1, .05f); plate(m, sf, axis(z), u + .10f, u1 - .10f, z - 9 * g, z + 34 * g, 22 * g, 34, 0, M_DARK, 0, 4, 1, .04f); plate(m, sf, axis(z), u + .17f, u1 - .17f, z + 5 * g, z + 20 * g, 45 * g, 16, 0, M_SHELL, .12f, 3, 1, .05f); } }
    for (float u : {1.15f, 2.55f, 3.95f, 5.35f}) for (float z = -2860; z < 1500;) { float L = rnd.range(90, 330), g = clampf(width(z) / 500, .25f, 1.f), hw = 9 * g / std::max(20.f, arc(u, z)); if (rnd.chance(.74f)) { plate(m, sf, axis(z), u - hw * 1.9f, u + hw * 1.9f, z, z + L, 24 * g, 34, 0, M_DARK, 0, 1, 8, .02f); plate(m, sf, axis(z), u - hw, u + hw, z + 6, z + L - 6, 40 * g, 26, 0, M_SHELL, rnd.range(-.2f, .2f), 1, 8, .03f); } z += L + rnd.range(18, 70); }
    // Pipes and conduits that follow the curve, held by clamps.
    for (int i = 0; i < 150; i++) { float u = rnd.range(.4f, 6.6f), z = rnd.range(-2850, 1250), L = rnd.range(90, 380), R = rnd.range(1.6f, 4.8f), len = std::max(20.f, arc(u, z)); int n = 2 + rnd.below(4); for (int k = 0; k < n; k++) { float uu = u + k * R * 2.7f / len; auto at = [&](float zz) { vec3 p = sf(uu, zz), N = normalize(outOf(uu, zz)); return p + N * (19 + R); }; int seg = std::max(2, int(L / 40)); for (int q = 0; q < seg; q++) { vec3 A = at(z + L * q / seg), B = at(z + L * (q + 1) / seg); m.tube(A, B, R, k & 1 ? M_TRIM : M_DARK, 7); if (k == 0) m.tube(mix(A, B, .45f), mix(A, B, .55f), R * 1.7f, M_DARK, 7); } } }
    // Gun batteries: a drum, a turret house and twin barrels.
    for (int i = 0; i < 70; i++) { float z = rnd.range(-2800, 1300), u = rnd.range(.6f, 6.2f), k = rnd.range(8, 15) * clampf(width(z) / 450, .5f, 1.f); vec3 p = sf(u, z), N = normalize(outOf(u, z)), F = normalize(vec3(rnd.range(-.45f, .45f), rnd.range(-.3f, .3f), -1)); F = normalize(F - N * dot(F, N)); Xform x = frame(p + N * 14.f, F, N); m.tube(x.T - N * 6.f, x.T + N * (k * .7f), k * 1.25f, M_DARK, 18); m.box({-k, k * .7f, -k * 1.1f}, {k, k * 1.6f, k}, M_SHELL, x); m.box({-k * .7f, k * 1.6f, -k * .9f}, {k * .7f, k * 1.95f, k * .4f}, M_SHELL, x); for (int e = -1; e <= 1; e += 2) { m.tube(x.point({e * k * .45f, k * 1.2f, k * .8f}), x.point({e * k * .45f, k * 1.35f, k * 4.2f}), k * .16f, M_DARK, 8); m.tube(x.point({e * k * .45f, k * 1.33f, k * 3.7f}), x.point({e * k * .45f, k * 1.36f, k * 4.4f}), k * .24f, M_TRIM, 8); } }
    // The inside of the prongs ahead of the trench: machinery between deep buttresses, crossed by catwalks.
    Surf2 inner = [&](float u, float z) { vec3 a = lip(z, 0), b = lip(z, 7); return vec3(SHELL_IN - 1, mix(a.y, b.y, u), z); }; m.grid(2, 40, false, [&](int i, int j) { return inner(float(i), mix(-3049.f, 1679.f, j / 39.f)); }, [](int, int) { return uint32_t(M_DARK); }, [](int, int) { return vec2{}; }, 40);
    for (float z = -3036; z < -2290; z += 46) { float H = lip(z, 0).y - lip(z, 7).y; int n = std::max(1, int(H / 40)); for (int k = 0; k < n; k++) patch(inner, {-1, 0, 0}, (k + .5f) / n, z + 23, 43, H / n * .94f, 1, rnd.range(6, 13), rnd.range(8, 17), .9f); }
    int bt = 0; for (float z = -2990; z < -2290; z += 74, bt++) { float top = lip(z, 0).y, bot = lip(z, 7).y, d = bt & 1 ? 13.f : 20.f; m.box({SHELL_IN - d, bot * .98f, z}, {SHELL_IN + 4, top * .98f, z + 11}, M_SHELL); m.box({SHELL_IN - d - 4, bot * .55f, z - 3}, {SHELL_IN + 2, top * .55f, z + 14}, M_SHELL); if (bt % 3 == 1) for (int q = 0; q < 5; q++) m.box({SHELL_IN - d - 4.6f, mix(bot, top, .28f + .09f * q), z + 4.8f}, {SHELL_IN - d - 3.4f, mix(bot, top, .34f + .09f * q), z + 6.2f}, M_GLOW); }
    // Above and below the trench walls the shell's inner face is bare: more machinery and ribs there.
    for (float z = -2290; z < 1500; z += 58) { float k = sat((z + 2400) / 2280), a = 80 + 235 * std::pow(k, .7f), b = lip(z, 0).y, H = b - lip(z, 7).y; for (int e = 0; e < 2; e++) { float lo = e ? 70 + 230 * std::pow(k, .8f) : a, hi = e ? -lip(z, 7).y : b; if (hi - lo < 24) continue; int n = std::max(1, int((hi - lo) / 50)); for (int q = 0; q < n; q++) { float y = mix(lo, hi, (q + .5f) / n), u = (b - (e ? -y : y)) / H; patch(inner, {-1, 0, 0}, u, z + 29, 55, (hi - lo) / n * .95f, 1, rnd.range(8, 15), rnd.range(8, 20), .88f); } if (int(z + 2290) / 58 % 2 == 0) m.box({SHELL_IN - 22, e ? -hi * .985f : lo, z}, {SHELL_IN + 4, e ? -lo : hi * .985f, z + 12}, M_SHELL); } }
    for (float f : {.62f, .30f, -.08f, -.45f, -.75f}) for (float z = -2950; z < -2300; z += 74) { float y = (f > 0 ? lip(z, 0).y : -lip(z, 7).y) * f; m.box({SHELL_IN - 11, y - 2, z + 11}, {SHELL_IN, y + 2, z + 74}, M_DARK); m.box({SHELL_IN - 12, y + 2, z + 11}, {SHELL_IN - 10.6f, y + 5, z + 74}, M_TRIM); }
    // Three swept fins a side, stacked like feathers, plated and edge-lit.
    for (int k = 0; k < 3; k++) { float y = 150 - 170.f * k, z0 = -250 + 330.f * k, len = 900 - 170.f * k, rise = 300 - 330.f * k; Surf2 top = [=](float u, float v) { float c = mix(640.f - 90 * k, 90.f, std::pow(v, .8f)); return vec3(820 + len * v, y + rise * v * v + 15 * (1 - v) * std::sin(PI * sat(u)), z0 + 1150 * v * (.6f + .4f * v) + c * u); }; auto low = [=](float u, float v) { vec3 p = top(u, v); p.y -= 44 * (1 - v) + 8; return p; };
        for (int f = 0; f < 2; f++) { Surf2 sfc = f ? Surf2(low) : top; vec2 ax{1200, f ? 9000.f : -9000.f}; m.grid(9, 21, false, [&](int i, int j) { return sfc(i / 8.f, j / 20.f); }, [](int, int) { return uint32_t(M_DARK); }, [](int, int) { return vec2{}; }, 40); for (int j = 0; j < 9; j++) for (float u = .01f; u < .97f;) { float u1 = std::min(.99f, u + rnd.range(.14f, .40f)); plate(m, sfc, ax, u + .006f, u1 - .006f, (j + .03f) / 9, (j + .97f) / 9, rnd.range(3, 9), 12, 0, M_SHELL, rnd.range(-.3f, .22f), 2, 2, .03f); u = u1; } }
        m.grid(2, 21, false, [&](int i, int j) { vec3 p = i ? low(0, j / 20.f) : top(0, j / 20.f); p.z -= 2; return p; }, [](int, int j) { return uint32_t(j % 5 == 4 ? M_DARK : M_GLOW); }, [](int, int) { return vec2{}; }, 40); }
    return m;
}
float cutJag(vec3 p) { return 85 * noise1(p.x * .011f + p.y * .004f, 901) + 70 * noise1(p.y * .013f - p.x * .003f, 902) + 28 * noise1((p.x + p.y) * .045f, 903); }
Mesh cutMesh(const Mesh& m, float z0, float z1) {
    Mesh o; std::vector<uint32_t> map(m.v.size(), ~0u); for (size_t t = 0; t < m.mat.size(); t++) { vec3 c = (m.v[m.idx[t * 3]].p + m.v[m.idx[t * 3 + 1]].p + m.v[m.idx[t * 3 + 2]].p) / 3.f; float z = c.z - cutJag(c); if (z < z0 || z >= z1) continue; for (int k = 0; k < 3; k++) { uint32_t i = m.idx[t * 3 + k]; if (map[i] == ~0u) { map[i] = uint32_t(o.v.size()); o.v.push_back(m.v[i]); } o.idx.push_back(map[i]); } o.mat.push_back(m.mat[t]); }
    return o;
}
Mesh buildWound(float z, float dir, uint32_t seed) {
    Mesh m; Rng r(seed); ShellSize q = SHELL_SIZES[0]; for (size_t i = 0; i + 1 < std::size(SHELL_SIZES); i++) { auto &a = SHELL_SIZES[i], &b = SHELL_SIZES[i + 1]; if (z >= a.z && z <= b.z) { float t = (z - a.z) / (b.z - a.z); q = {z, mix(a.out, b.out, t), mix(a.top, b.top, t), mix(a.bot, b.bot, t)}; } }
    float w = q.out - SHELL_IN; std::vector<vec2> ring{{SHELL_IN, q.top * .80f}, {SHELL_IN + w * .22f, q.top}, {SHELL_IN + w * .62f, q.top * .78f}, {SHELL_IN + w * .90f, q.top * .28f}, {q.out, -q.bot * .04f}, {SHELL_IN + w * .66f, -q.bot * .74f}, {SHELL_IN + w * .22f, -q.bot}, {SHELL_IN, -q.bot * .80f}}; vec2 mid{SHELL_IN + w * .42f, 0};
    auto edge = [&](float u) { u = u - std::floor(u); float x = u * 8; int i = int(x) & 7; float f = x - int(x); vec2 a = ring[i], b = ring[(i + 1) & 7]; return vec2{mix(a.x, b.x, f), mix(a.y, b.y, f)}; };
    auto at = [&](float u, float k) { vec2 e = edge(u); vec3 p{mix(mid.x, e.x, k), mix(mid.y, e.y, k), 0}; p.z = z + cutJag(p) - dir * 34 * (1 - k * k); return p; };
    // The back of the hole: dark, with patches still burning.
    m.grid(97, 14, true, [&](int i, int j) { vec3 p = at(i / 96.f, j / 13.f * .97f); if (j < 13) p.z += dir * 16 * noise1(p.x * .05f + p.y * .08f, seed); return p; }, [&](int i, int j) { return uint32_t(hashu(uint32_t(i / 3 + j / 2 * 40), seed) % 5 < 2 ? M_SCORCHED : M_DARK); }, [](int, int) { return vec2{}; }, 20);
    auto inside = [&](float x, float y) { bool in = false; for (int i = 0, j = 7; i < 8; j = i++) { vec2 a = ring[i], b = ring[j]; if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x) in = !in; } return in; };
    auto mat = [&] { float k = r.f(); return uint32_t(k < .16f ? M_SCORCHED : k < .62f ? M_DARK : k < .88f ? M_SHELL : M_TRIM); };
    // Decks and bulkheads snapped off at different lengths, then girders and pipes sticking out.
    for (float y = -q.bot; y < q.top; y += 30) for (float x = SHELL_IN; x < q.out; x += 46) { float cx = x + 23, len = r.range(4, 74); if (!inside(cx, y) || r.chance(.22f)) continue; float c = z + cutJag({cx, y, 0}); m.box({x, y - 2.5f, std::min(c - dir * 45, c + dir * (len - 34))}, {x + 45, y + 2.5f, std::max(c - dir * 45, c + dir * (len - 34))}, mat()); if (r.chance(.45f)) { float l2 = r.range(0, 46) - 34; m.box({x - 2, y, std::min(c - dir * 45, c + dir * l2)}, {x + 2, y + 30, std::max(c - dir * 45, c + dir * l2)}, mat()); } }
    for (int i = 0; i < 420; i++) { float x = r.range(SHELL_IN, q.out), y = r.range(-q.bot, q.top); if (!inside(x, y)) continue; float c = z + cutJag({x, y, 0}); vec3 a{x, y, c - dir * 40}, b = a + vec3(r.range(-22, 22), r.range(-22, 22), dir * r.range(35, 125)); m.tube(a, b, r.range(1.2f, 4.5f), mat(), 6); }
    return m;
}
Mesh buildMotherSpine() {
    Mesh m; auto sec = [](float z, float w, float t, float b) { return Ring{z, mirror({{0, t}, {w * .45f, t * .93f}, {w, t * .70f}, {w, -b * .70f}, {w * .45f, -b * .93f}, {0, -b}})}; };
    // The spine proper starts behind the reactor. In front of that only its upper and lower ridges reach forward, so the mouth stays open.
    auto ridge = [](float z, float w, float a, float b) { return Ring{z, mirror({{0, b}, {w * .45f, b * .96f}, {w, mix(a, b, .55f)}, {w * .9f, a}, {0, a}})}; }; auto shellMat = [](int, float) { return uint32_t(M_SHELL); };
    facets(m, {ridge(66, 120, 165, 330), ridge(200, 160, 165, 470), ridge(350, 180, 165, 600)}, 4, shellMat); facets(m, {ridge(66, 120, 165, 320), ridge(200, 160, 165, 440), ridge(350, 180, 165, 520)}, 4, shellMat, scaleX({1, -1, 1}));
    facets(m, {sec(340, 180, 600, 520), sec(460, 185, 640, 540), sec(1000, 200, 600, 520), sec(1700, 90, 260, 260)}, 6, [](int i, float) { return uint32_t(i == 0 || i == 9 ? M_DARK : M_SHELL); });
// Command tower: stepped decks with lit bands, and a crown of masts.
    float y = 600; Rng q(99); for (int k = 0; k < 6; k++) { float w = 120 - 15.f * k, l = 330 - 42.f * k, h = 34 + 5.f * (k & 1), z = 900 + 14.f * k; m.box({-w, y, z - l / 2}, {w, y + h, z + l / 2}, M_SHELL); m.box({-w + 5, y + h, z - l / 2 + 6}, {w - 5, y + h + 9, z + l / 2 - 6}, k > 1 ? M_WINDOW : M_DARK); greebleRect(m, 700 + k, {-w, y + h * .1f, z - l / 2 - .5f}, {1, 0, 0}, {0, 1, 0}, w * 2, h * .8f, 16, 9, .8f); y += h + 9; }
    for (int k = 0; k < 9; k++) { float x = q.range(-40, 40), z = q.range(830, 1060), h = q.range(50, 190); m.tube({x, y - 10, z}, {x, y + h, z}, 2.2f, M_DARK, 6); m.sphere({x, y + h, z}, vec3(3.2f), M_LAMP, 8); }
    Surf2 deck = [&](float u, float z) { return vec3(mix(-185.f, 185.f, u), 640 - 60 * std::fabs(u * 2 - 1) - std::max(0.f, z - 1000) * .45f, z); }; for (float z = 420; z < 1600; z += 78) for (int k = 0; k < 5; k++) plate(m, deck, {0, 0}, (k + .03f) / 5, (k + .97f) / 5, z + 2, z + 75, q.range(4, 14), 26, 0, M_SHELL, q.range(-.3f, .22f), 1, 1, .03f); return m;
}
Mesh buildReactor() {
    Mesh m; m.sphere({0, 0, 0}, vec3(46), M_REACTOR, 48);
    for (float z : {-34.f, 0.f, 34.f}) { float R = z == 0 ? 74.f : 66.f; m.lathe({{R - 9, z - 5}, {R, z - 7}, {R + 6, z}, {R, z + 7}, {R - 9, z + 5}, {R - 9, z - 5}}, {M_DARK, M_HULL, M_HULL, M_DARK, M_TRIM}, {}, 56); }
    for (int i = 0; i < 10; i++) { float a = 2 * PI * i / 10; vec3 d{std::cos(a), std::sin(a), 0}; m.tube(d * 62.f + vec3(0, 0, -52), d * 70.f + vec3(0, 0, 60), 3.2f, M_DARK, 10); m.tube(d * 50.f + vec3(0, 0, -8), d * 100.f + vec3(0, 0, 6), 4.f, M_HULL, 10); m.tube(d * 58.f + vec3(0, 0, -58), d * 64.f + vec3(0, 0, -40), 5.f, M_HULL, 10); } return m;
}
Mesh buildFloodlight() { Mesh m; m.box({-3.4f, -2.2f, -1.9f}, {3.4f, .3f, 1.9f}, M_DARK); m.box({-3, .1f, -1.5f}, {3, .5f, 1.5f}, M_BAY); for (float x : {-3.6f, 3.6f}) m.box({x - .3f, -4, -.5f}, {x + .3f, 1.1f, .5f}, M_HULL); return m; }
Mesh buildBolt() { Mesh m; m.lathe({{0, -1}, {.40f, -.985f}, {.75f, -.94f}, {1, -.84f}, {1, .90f}, {.80f, .96f}, {.45f, .99f}, {0, 1}}, {M_BOLT}, {}, 14); return m; }
