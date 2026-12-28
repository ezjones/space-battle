// Choreography: the hero's flight, who attacks when, the swarm around them, the finale and the camera operator.
// Shots, hits, blasts, wreckage, light and camera shake all come from the same event lists.
#include <cstdio>
#include <array>
#include "scene.h"

namespace {
constexpr float LEAD = 4, TAIL = 6, HZ = 120;
const vec3 ALLY_BOLT{.05f, .62f, 1.f}, ENEMY_BOLT{1.f, .055f, .02f};
constexpr float CANYON_IN = 6000, CANYON_END = 8400, HALF_GAP = 130;

float catmull(float a, float b, float c, float d, float t) { return b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a))); }
template <class T> void gaussian(std::vector<T>& a, float sigma) {
    int r = int(sigma * 3 + 1), n = int(a.size()); std::vector<float> w(r + 1); float sum = 0; for (int i = 0; i <= r; i++) { w[i] = std::exp(-.5f * i * i / (sigma * sigma)); sum += w[i] * (i ? 2 : 1); }
    std::vector<T> o(n); for (int i = 0; i < n; i++) { T s = a[i] * w[0]; for (int j = 1; j <= r; j++) s = s + (a[std::max(0, i - j)] + a[std::min(n - 1, i + j)]) * w[j]; o[i] = s * (1 / sum); } a.swap(o);
}
// Monotone cubic through keys {t, v...}: no overshoot.
template <size_t N> float track(const std::vector<std::array<float, N>>& k, int c, float t) {
    size_t K = k.size(); if (t <= k[0][0]) return k[0][c]; if (t >= k[K - 1][0]) return k[K - 1][c]; size_t i = 0; while (t > k[i + 1][0]) i++;
    auto slope = [&](size_t a) { return (k[a + 1][c] - k[a][c]) / (k[a + 1][0] - k[a][0]); };
    auto tan = [&](size_t a) { if (a == 0 || a == K - 1) return 0.f; float l = slope(a - 1), r = slope(a); return l * r <= 0 ? 0.f : 2 * l * r / (l + r); };
    float h = k[i + 1][0] - k[i][0], u = (t - k[i][0]) / h, u2 = u * u, u3 = u2 * u; return (2 * u3 - 3 * u2 + 1) * k[i][c] + (u3 - 2 * u2 + u) * h * tan(i) + (3 * u2 - 2 * u3) * k[i + 1][c] + (u3 - u2) * h * tan(i + 1);
}

// ---------------------------------------------------------------- the script
const std::vector<vec4> PATH = {  // x, y, z, time
    {-90, 330, -1080, -4}, {-40, 240, -520, -2}, {0, 200, 0, 0}, {25, 185, 620, 2.4f}, {60, 160, 1290, 5}, {-30, 145, 1940, 7.5f}, {-150, 60, 2560, 10}, {10, -40, 3120, 12.2f}, {60, -52, 3390, 13.2f}, {190, 10, 3730, 14.6f}, {130, 60, 4290, 16.8f},
    {60, 95, 4720, 18.5f}, {0, 90, 5330, 21}, {-10, 45, 5930, 23.4f}, {-42, -30, 6330, 25}, {38, 12, 6830, 27}, {-30, -36, 7330, 29}, {5, 5, 7830, 31}, {15, 62, 8075, 32}, {30, 255, 8215, 32.95f}, {62, 505, 8180, 33.8f}, {122, 770, 8000, 34.8f}, {200, 1050, 7780, 35.8f}, {310, 1390, 7510, 37}, {680, 2530, 6600, 41}, {1330, 4530, 5010, 48}};
struct Jink { float t, right, up, width; };
const Jink JINKS[] = {{2.95f, 8, -4, .42f}, {4.4f, -9, 5, .75f}, {7.55f, 21, 8, .62f}, {9.6f, -19, 8, .66f}, {11.2f, 17, -10, .62f}, {14.2f, -14, -11, .60f}, {16.2f, 13, 6, .62f}, {18.9f, -15, 6, .42f}, {19.7f, 20, -8, .46f}, {20.6f, -21, 8, .46f}, {21.55f, 20, 9, .46f}, {22.5f, -20, -8, .46f}, {23.45f, 15, -9, .42f}, {24.5f, 15, 8, .58f}, {26.2f, -17, 9, .60f}, {28.1f, 17, -9, .60f}, {29.8f, -12, 6, .58f}};
struct Roll { float t, dur, turns; };
const Roll ROLLS[] = {{7.15f, 1.9f, 1}, {18.9f, 2.1f, -1}, {27.5f, 1.9f, 1}};
struct Strike { float t; vec3 at; };  // shots that hit the hero: place on the hull
const Strike STRIKES[] = {{10.55f, {1.1f, .6f, -2.4f}}, {15.1f, {-3.6f, -.2f, -1.0f}}, {25.35f, {1.4f, .3f, -3.2f}}, {29.25f, {-1.0f, .7f, -1.6f}}};
const std::vector<std::array<float, 2>> PACE  // script time, film speed there
    = {{0, 1}, {2.45f, 1}, {2.66f, .42f}, {2.98f, .42f}, {3.4f, .90f}, {6.9f, .90f}, {7.35f, .50f}, {7.95f, .50f}, {8.5f, .92f}, {12.4f, .92f}, {12.75f, .55f}, {13.3f, .60f}, {13.9f, .92f}, {17.6f, .90f}, {17.85f, .48f}, {18.2f, .50f}, {19.1f, .64f}, {20.2f, .82f}, {21.4f, .92f}, {31.8f, .92f}, {32.45f, .50f}, {33.2f, .55f}, {33.9f, .92f}, {34.95f, .85f}, {35.2f, .50f}, {35.48f, .50f}, {35.72f, .80f}, {35.95f, .36f}, {37.1f, .36f}, {38.1f, .55f}, {39.3f, .75f}, {41.3f, .80f}};
struct Burst { float a, b; }; const Burst HERO_FIRE[] = {{2.9f, 3.5f}, {5.5f, 6.7f}, {15.9f, 17.62f}, {19.1f, 19.6f}, {20.0f, 20.5f}, {21.0f, 21.5f}, {21.9f, 22.4f}, {22.9f, 23.4f}, {24.0f, 24.9f}, {28.2f, 29.2f}};
constexpr float KILL_T = 17.75f, WING_DOWN = 7.35f, SPLIT_T = 12.75f, CORE_HIT = 32.55f, CORE_BLOW = 33.4f;

// Where the camera flies, in metres from the hero: ahead, right, up. Then where the hero sits in the picture (-1..1 across and up), lens and tilt.
//  t, ahead, right, up, screen x, screen y, fov, roll
const std::vector<std::array<float, 8>> CAMERA = {
    {0, 150, 17, -7, .16f, .10f, 38, 3}, {.55f, 74, 15, -7, .10f, .05f, 44, 5}, {1.2f, -14, 14, -5, .04f, 0, 66, -8}, {1.9f, -46, 7, 4, -.20f, .06f, 54, -5}, {2.9f, -27, -11, 6, .36f, -.18f, 54, 7}, {4.0f, -3, -13.5f, 2.2f, .12f, -.05f, 46, 4}, {5.0f, 17, -14, 3, .30f, -.10f, 54, -5}, {6.2f, 32, -5, 6, -.30f, -.16f, 54, -9},
    {7.35f, 33, 9, 5, -.42f, .05f, 56, 8}, {8.6f, 74, 22, 19, -.24f, -.30f, 44, 3}, {9.7f, 25, 19, 3, .40f, .12f, 50, -7}, {10.7f, 1, 16, -3, -.32f, .08f, 48, -4}, {11.9f, -48, 10, -13, -.26f, -.34f, 60, 7}, {12.65f, -41, -2, -12, .06f, -.72f, 70, 4}, {13.3f, -37, -6, -12, .20f, -.74f, 82, 5}, {13.95f, -32, -10, -10, .28f, -.46f, 62, 7}, {14.7f, -30, -9, 3, .34f, -.28f, 55, 6}, {15.5f, -28, -2, 7, .08f, -.28f, 53, 2},
    {16.7f, -28, 8, 6, -.32f, -.26f, 50, -4}, {17.75f, -34, 9, 6, -.36f, -.26f, 52, -3}, {18.9f, -24, 13, 3, -.34f, .10f, 56, 6}, {19.8f, -27, 7, 6, -.26f, -.10f, 54, 3}, {20.7f, -42, -4, 13, -.10f, -.28f, 52, 1}, {21.7f, -57, -8, 21, .16f, -.40f, 50, 2}, {22.8f, -76, 3, 27, .20f, -.42f, 50, 3}, {23.8f, -56, 9, 17, -.04f, -.34f, 56, -2}, {24.7f, -27, 11, 6, -.28f, -.20f, 60, -6}, {25.4f, -1, 14, 1.5f, -.34f, .05f, 56, 5},
    {26.5f, 19, 13, 3, .34f, -.12f, 58, 9}, {27.6f, 52, -5, 11, -.26f, -.22f, 48, 3}, {28.7f, 14, -10, 2.5f, -.28f, .10f, 56, -8}, {29.7f, -3, -15, -2, .36f, .05f, 54, -5}, {30.8f, -18, -9, 4.5f, .40f, -.24f, 58, 4}, {31.8f, -26, -6, 5, .30f, -.20f, 60, 2}, {33.2f, 14, 8, 9, -.12f, 0, 62, 6}, {34.0f, 24, 9, 7, -.12f, .28f, 49, 3}, {34.6f, 24, 9, 7, 0, .27f, 45, 0}, {35.0f, 24, 9, 7, 0, .29f, 45, 0}, {35.28f, 24, 9, 7, 0, .33f, 50, -2}, {35.52f, 24, 9, 7, 0, 0, 62, -4}, {35.95f, 24, 9, 7, 0, 0, 60, -2}, {37.6f, 24, 9, 7, 0, 0, 52, 1}, {39.2f, 24, 9, 7, 0, 0, 48, 3}, {41.9f, 24, 9, 7, 0, 0, 43, 4}, {50, 24, 9, 7, 0, 0, 52, 5}};
// How far the camera moves to put the hero between itself and the reactor, so the torpedo hit stays in frame.
const std::vector<std::array<float, 2>> WATCH_CORE = {{30.9f, 0}, {31.8f, .85f}, {32.75f, .95f}, {33.3f, .35f}, {33.75f, 0}};
// Zooms, as a factor on the lens: in on the hero whenever they get small, out again for the big moments.
const std::vector<std::array<float, 2>> ZOOM = {{0, 1}, {1.0f, 1}, {1.7f, .60f}, {2.3f, .66f}, {2.9f, 1}, {5.6f, 1}, {6.1f, 1.12f}, {6.8f, .95f}, {8.0f, 1}, {8.7f, .66f}, {9.3f, .72f}, {9.8f, 1}, {11.6f, 1}, {12.3f, .90f}, {12.8f, 1.10f}, {13.35f, .96f}, {14.0f, .64f}, {14.6f, .80f}, {15.2f, 1}, {16.4f, 1}, {17.3f, .74f}, {17.75f, .80f}, {18.0f, 1.12f}, {18.9f, 1},
    {20.6f, 1}, {21.6f, .70f}, {22.4f, .58f}, {23.2f, .62f}, {24.4f, 1.05f}, {26.4f, 1}, {27.1f, .66f}, {28.2f, .62f}, {28.9f, 1}, {30.6f, 1}, {31.9f, .86f}, {32.5f, .80f}, {32.75f, 1.10f}, {33.3f, 1}, {50, 1}};
struct Shot { float t; const char* name; };
const Shot SHOTS[] = {{0, "FLEET REVEAL"}, {5, "HEAD-ON WAVE"}, {7.2f, "WINGMAN DOWN"}, {8.6f, "HUNTED"}, {11.6f, "CRUISER BREAKS UP"}, {14.6f, "TURNING THE TABLES"}, {17.6f, "THROUGH THE FIRE"}, {19.6f, "MOTHERSHIP"}, {23.4f, "TRENCH RUN"}, {30.9f, "TORPEDOES"}, {32.4f, "PULL UP"}, {33.4f, "BREAKING APART"}, {34.4f, "STRAIGHT AT US"}, {FINAL, "REACTOR"}, {37.4f, "SHOCKWAVE"}};

vec3 randomDir(Rng& r) { for (;;) { vec3 d{r.range(-1, 1), r.range(-1, 1), r.range(-1, 1)}; float l = dot(d, d); if (l < 1 && l > .01f) return d / std::sqrt(l); } }
}  // namespace

vec3 Track::pos(float t) const {
    float x = clampf((t - t0) * hz, 0, float(p.size()) - 1.001f); int i = int(x), n = int(p.size()); x -= i; const vec3 &a = p[std::max(0, i - 1)], &b = p[i], &c = p[i + 1], &d = p[std::min(n - 1, i + 2)];
    return {catmull(a.x, b.x, c.x, d.x, x), catmull(a.y, b.y, c.y, d.y, x), catmull(a.z, b.z, c.z, d.z, x)};
}
Xform Track::at(float t) const { float x = clampf((t - t0) * hz, 0, float(p.size()) - 1.001f); int i = int(x); x -= i; return frame(pos(t), mix(f[i], f[i + 1], x), mix(u[i], u[i + 1], x)); }
void Track::orient(float weight, bool level) {
    int n = int(p.size()); std::vector<vec3> v(n), a(n); f.resize(n); u.resize(n);
    for (int i = 0; i < n; i++) v[i] = (p[std::min(n - 1, i + 1)] - p[std::max(0, i - 1)]) * (hz / float(std::min(n - 1, i + 1) - std::max(0, i - 1)));
    for (int i = 0; i < n; i++) a[i] = (v[std::min(n - 1, i + 1)] - v[std::max(0, i - 1)]) * (hz * .5f);
    gaussian(a, .10f * hz); vec3 up = normalize(vec3(0, 1, 0) - normalize(v[0]) * normalize(v[0]).y);
    for (int i = 0; i < n; i++) {
        vec3 fw = normalize(v[i] + a[i] * .10f); up = normalize(up - fw * dot(up, fw));  // carried along the path; no fixed "up", so vertical flight is fine
        vec3 w = vec3(0, 1, 0) - fw * fw.y; float k = sat((length(w) - .35f) * 2) * .9f / hz; up = normalize(up + (normalize(w) - up) * k);
        vec3 side = a[i] - fw * dot(a[i], fw); f[i] = fw; u[i] = level ? up : normalize(up * weight + side);
    }
    if (!level) { gaussian(u, .07f * hz); for (int i = 0; i < n; i++) u[i] = normalize(u[i] - f[i] * dot(u[i], f[i])); }
}

void Scene::buildHeroPath() {
    Track h; h.t0 = -LEAD; h.hz = HZ; int n = int((LEAD + duration + TAIL) * HZ); h.p.resize(n);
    for (int i = 0; i < n; i++) {
        float t = -LEAD + i / HZ; size_t k = 0; while (k + 2 < PATH.size() && t > PATH[k + 1].w) k++;
        const vec4 &b = PATH[k], &c = PATH[k + 1], &a = PATH[k ? k - 1 : 0], &d = PATH[std::min(PATH.size() - 1, k + 2)]; float s = c.w - b.w, x = (t - b.w) / s;
        auto hermite = [&](float A, float B, float C, float D) { float m0 = k ? (C - A) / (c.w - a.w) : (C - B) / s, m1 = d.w > c.w ? (D - B) / (d.w - b.w) : (C - B) / s, x2 = x * x, x3 = x2 * x; return (2 * x3 - 3 * x2 + 1) * B + (x3 - 2 * x2 + x) * s * m0 + (3 * x2 - 2 * x3) * C + (x3 - x2) * s * m1; };
        h.p[i] = {hermite(a.x, b.x, c.x, d.x), hermite(a.y, b.y, c.y, d.y), hermite(a.z, b.z, c.z, d.z)};
    }
    gaussian(h.p, .36f * HZ); h.orient(1, true); rig_ = h;
    for (int i = 0; i < n; i++) { float t = -LEAD + i / HZ; Xform x = frame(h.p[i], rig_.f[i], rig_.u[i]); vec3 o{}; for (auto& j : JINKS) { float e = (t - j.t) / j.width; o += (x.X * j.right + x.Y * j.up) * std::exp(-.5f * e * e); } o += (x.X * noise1(t * .9f, 3) + x.Y * noise1(t * .8f, 4)) * 2.f; h.p[i] += o; }
    gaussian(h.p, .20f * HZ); h.orient(46, false);
    for (int i = 0; i < n; i++) { float t = -LEAD + i / HZ, a = 0; for (auto& r : ROLLS) a += smoothstep(0, 1, sat((t - r.t) / r.dur)) * r.turns * 2 * PI; h.u[i] = rotateAbout(h.u[i], h.f[i], a); }
    // Mass: the hull follows the pilot's wishes like a heavy body on a spring, so it leans late, overshoots and settles. Hits knock it.
    { vec3 f = h.f[0], u = h.u[0], wf{}, wu{}; const float dt = 1 / HZ, k = 5.6f * 5.6f, c = 2 * .52f * 5.6f; std::vector<vec3> F = h.f, U = h.u; for (int i = 0; i < n; i++) {
        float t = -LEAD + i * dt; int g = std::min(n - 1, i + int(.13f * HZ)); for (auto& s : STRIKES) if (t >= s.t && t < s.t + dt) { vec3 side = cross(u, f); wu += side * (s.at.x > 0 ? -2.6f : 2.6f); wf += u * (s.at.y > 0 ? -.55f : .55f); } if (t >= WING_DOWN + .05f && t < WING_DOWN + .05f + dt) { wf += cross(u, f) * .7f; wu += cross(u, f) * 1.5f; }
        wf += ((F[g] - f) * k - wf * c) * dt; wu += ((U[g] - u) * k - wu * c) * dt; f = normalize(f + wf * dt); u = u + wu * dt; u = normalize(u - f * dot(u, f)); h.f[i] = f; h.u[i] = u; } }
    Actor A; A.model = 0; A.track = std::move(h); A.team = 0; A.lead = true; A.mask = 2; A.gi.seed = 1; A.gi.color = {1.f, .30f, .05f}; actors_.push_back(std::move(A));
}

// Flight path tied to the hero's: keys are {metres ahead, right, up, time}. Distance ahead is taken along the route.
Track Scene::relative(const std::vector<vec4>& k, uint32_t seed, float wobble, float until) const {
    std::vector<std::array<float, 4>> q; for (auto& e : k) q.push_back({e.w, e.x, e.y, e.z}); Track o; o.hz = 60; o.t0 = std::max(-LEAD, k.front().w - .5f); int n = std::max(8, int((std::min(until, duration + 3) - o.t0) * o.hz)); o.p.resize(n);
    for (int i = 0; i < n; i++) { float t = o.t0 + i / o.hz, w = t; for (int s = 0; s < 3; s++) w = t + track(q, 1, t) / std::max(120.f, length(rig_.vel(w))); Xform x = rig_.at(w); o.p[i] = x.point({track(q, 2, t) + wobble * noise1(t * .75f, seed), track(q, 3, t) + wobble * noise1(t * .85f, seed + 1), 0}); }
    gaussian(o.p, .12f * o.hz); o.orient(38, false); return o;
}

void Scene::blast(float t, vec3 p, vec3 v, float R, float life, Rng& r, float heat, float density, int sparks) { blasts_.push_back({t, life, R, p, v, r.below(3), r.range(0, 2 * PI), heat, density, sparks, r.u()}); }
void Scene::scatter(float t, vec3 p, vec3 v, int n, float size, float speed, vec3 color, int team, Rng& r) {
    for (int i = 0; i < n; i++) { Chunk c; c.t0 = t; c.life = r.range(3, 6); vec3 d = randomDir(r); c.p = p + d * size * 1.5f; float k = r.f(); c.v = v + d * speed * r.range(.35f, 1.3f); c.axis = randomDir(r); c.w = r.range(2, 13) * (r.chance(.5f) ? 1 : -1); c.scale = size * (.35f + 1.4f * k * k); c.proto = debrisProto_ + r.below(8); c.gi.seed = r.u() & 0xffff; c.gi.color = color; c.gi.team = team; c.gi.scale = c.scale; c.gi.p2 = t; chunks_.push_back(c); }
}
void Scene::destroy(Actor& a, float t, float R, Rng& r) {
    a.death = t + .05f; vec3 p = a.track.pos(t), v = a.track.vel(t); blast(t, p, v * .38f, R, r.range(3.6f, 4.6f), r, 1.05f, 1, 150); scatter(t, p, v * .45f, 16, 2.2f, 48, a.team ? vec3(.10f, .10f, .115f) : vec3(.6f, .58f, .54f), a.team, r);
}
void Scene::shoot(const Actor& a, float t, vec3 target, float speed, float spread, Rng& r, float life) {
    Xform x = a.track.at(t); auto& g = models_[a.model].guns; if (g.empty()) return; vec3 o = x.point(g[r.below(int(g.size()))]), d = normalize(target - o + randomDir(r) * spread);
    bolts_.push_back({t, life, o, d * speed, 8.f, .11f, a.team ? ENEMY_BOLT : ALLY_BOLT, a.lead});
}

void Scene::buildMothership() {
    Rng r(2024); auto tiles = uint32_t(protos.size()); for (auto& m : buildHullTiles()) protos.push_back(std::move(m)); auto beam = uint32_t(protos.size()); protos.push_back(buildBeam()); auto core = uint32_t(protos.size()); protos.push_back(buildReactor());
    const vec3 steel{.19f, .195f, .21f}; GpuInst g; g.color = steel; g.team = 1; std::vector<Mesh> hull(PIECES); int cur = 0;
    auto cover = [&](vec3 o, vec3 U, vec3 V, vec3 N, float w, float h, float plain) {  // tile a rectangle, stretching slightly to fit
        int nu = std::max(1, int(std::lround(w / TILE))), nv = std::max(1, int(std::lround(h / TILE))); float su = w / nu / TILE, sv = h / nv / TILE;
        for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) { Placed q; q.proto = tiles + (r.chance(plain) ? r.below(SMOOTH_TILES) : SMOOTH_TILES + r.below(14 - SMOOTH_TILES)); bool fu = r.chance(.5f), fv = r.chance(.5f); q.x.X = U * (fu ? -su : su); q.x.Z = V * (fv ? -sv : sv); q.x.Y = N * r.range(.7f, 1.2f); q.x.T = o + U * ((i + (fu ? 1 : 0)) * TILE * su) + V * ((j + (fv ? 1 : 0)) * TILE * sv); q.gi = g; q.gi.seed = r.u() & 0xffff; q.piece = cur; placed_.push_back(q); }
    };
    auto block = [&](vec3 lo, vec3 hi, int skip, float plain) {  // skip: bit per face -x +x -y +y -z +z
        solids_.push_back({lo, hi}); cur = pieceOf((lo + hi) * .5f); hull[cur].box(lo, hi, M_HULL); vec3 s = hi - lo;
        if (!(skip & 1)) cover(lo, {0, 0, 1}, {0, 1, 0}, {-1, 0, 0}, s.z, s.y, plain); if (!(skip & 2)) cover({hi.x, lo.y, lo.z}, {0, 0, 1}, {0, 1, 0}, {1, 0, 0}, s.z, s.y, plain); if (!(skip & 4)) cover(lo, {1, 0, 0}, {0, 0, 1}, {0, -1, 0}, s.x, s.z, plain);
        if (!(skip & 8)) cover({lo.x, hi.y, lo.z}, {1, 0, 0}, {0, 0, 1}, {0, 1, 0}, s.x, s.z, plain); if (!(skip & 16)) cover(lo, {1, 0, 0}, {0, 1, 0}, {0, 0, -1}, s.x, s.y, plain); if (!(skip & 32)) cover({lo.x, lo.y, hi.z}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, s.x, s.y, plain);
    };
    // Two prongs reaching forward, stepping up in size towards the body.
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 20; i++) {
        float z = CANYON_IN + i * 120.f, k = i / 19.f, w = 110 + 340 * std::pow(k, .8f) + r.range(-18, 18), top = 90 + 235 * std::pow(k, .7f) + r.range(-22, 22), bot = 80 + 230 * std::pow(k, .8f) + r.range(-22, 22), in = HALF_GAP + r.range(0, 16) - 8 * k; if (i == 0) { w *= .55f; top *= .6f; bot *= .6f; }
        block(s > 0 ? vec3(in, -bot, z) : vec3(-in - w, -bot, z), s > 0 ? vec3(in + w, top, z + 120) : vec3(-in, top, z + 120), 32, .45f);
        for (int e = -1; e <= 1; e += 2) if (e > 2) { float a = in + r.range(.15f, .5f) * w, b = a + r.range(30, 90), h = r.range(18, 60); block({s > 0 ? a : -b, e > 0 ? top : -bot - h, z + r.range(5, 40)}, {s > 0 ? b : -a, e > 0 ? top + h : -bot, z + r.range(70, 115)}, e > 0 ? 4 : 8, .5f); }
    }
    // Main body around the reactor mouth.
    float B = CANYON_END; block({-400, -330, B + 40}, {-150, 330, B + 300}, 0, .5f); block({150, -330, B + 40}, {400, 330, B + 300}, 0, .5f); block({-150, 150, B + 60}, {150, 380, B + 700}, 3, .4f); block({-150, -400, B + 60}, {150, -150, B + 700}, 3, .4f); block({-150, -150, B + 290}, {150, 150, B + 640}, 0, .2f);
    
    auto shell = uint32_t(protos.size()); { Mesh whole = buildMotherShell(), spine = buildMotherSpine(); float c[] = {-1e9f, SHELL_CUTS[0], SHELL_CUTS[1], SHELL_CUTS[2], 1e9f}; for (int k = 0; k < 4; k++) protos.push_back(cutMesh(whole, c[k], c[k + 1])); protos.push_back(cutMesh(spine, -1e9f, SPINE_CUT)); protos.push_back(cutMesh(spine, SPINE_CUT, 1e9f)); for (int k = 0; k < 3; k++) for (int e = 0; e < 2; e++) protos.push_back(buildWound(SHELL_CUTS[k], e ? -1.f : 1.f, 7700 + k * 2 + e)); }
    {   // How the ten pieces come apart: outwards, away from each other along the hull, each slowly turning.
        Rng q(909); for (int k = 0; k < PIECES; k++) { Piece p; float s = k < 4 ? -1.f : 1.f; int i = k & 3; static const float ZC[] = {-2380, -1080, 100, 1150}; if (k < 8) { p.pivot = {s * (i == 0 ? 210.f : 480.f), 0, CANYON_END + ZC[i]}; p.v = {s * q.range(32, 46), q.range(-14, 18), (i - 1.6f) * 44.f}; p.v2 = {s * q.range(55, 85), q.range(-34, 42), (i - 1.7f) * 64.f}; p.axis = normalize(vec3(q.range(.3f, 1) * (i & 1 ? 1 : -1), s * (i < 2 ? .9f : -.7f), q.range(-.5f, .5f))); p.w = q.range(.026f, .040f); p.w2 = q.range(.035f, .065f); p.t0 = CORE_BLOW + .25f + .4f * std::fabs(i - 2.f); }
            else { p.pivot = {0, 100, CANYON_END + (k == 8 ? 600.f : 1400.f)}; p.v = {4, k == 8 ? 17.f : 8.f, k == 8 ? 4.f : 42.f}; p.v2 = {10, 60, k == 8 ? 40.f : 110.f}; p.axis = normalize(vec3(1, .2f, .3f)); p.w = k == 8 ? -.012f : .026f; p.w2 = .035f; p.t0 = CORE_BLOW + .5f; } pieces_.push_back(p); } }
    for (int s = -1; s <= 1; s += 2) { for (int k = 0; k < 10; k++) { Placed q; q.x = translate({0, 0, CANYON_END}); if (s < 0) q.x.X = {-1, 0, 0}; q.gi = g; q.gi.seed = 50 + s; int side = s < 0 ? 0 : 4; if (k < 4) { q.proto = shell + k; q.piece = side + k; } else { int c = (k - 4) / 2, e = (k - 4) & 1; q.proto = shell + 6 + (k - 4); q.piece = side + c + e; q.gi.p2 = -1; q.born = std::min(pieces_[side + c].t0, pieces_[side + c + 1].t0); } placed_.push_back(q); } constexpr int K = int(std::size(SHELL_SIZES)); for (int i = 0; i + 1 < K; i++) { auto &a = SHELL_SIZES[i], &b = SHELL_SIZES[i + 1]; float o = std::max(a.out, b.out), t = std::max(a.top, b.top), u = std::max(a.bot, b.bot); shells_.push_back({{s > 0 ? SHELL_IN : -o, -u, B + a.z}, {s > 0 ? o : -SHELL_IN, t, B + b.z}}); } }
    for (int k = 0; k < 2; k++) { Placed q; q.proto = shell + 4 + k; q.x = translate({0, 0, B}); q.gi = g; q.gi.seed = 77; q.piece = 8 + k; placed_.push_back(q); } { shells_.push_back({{-200, 150, B + 60}, {200, 660, B + 1700}}); shells_.push_back({{-120, 640, B + 720}, {120, 900, B + 1070}}); }
    for (int k = 0; k < PIECES; k++) if (!hull[k].mat.empty()) { Placed h; h.proto = uint32_t(protos.size()); h.gi = g; h.piece = k; protos.push_back(std::move(hull[k])); placed_.push_back(h); } Placed c; c.proto = core; c.x = translate({0, 0, B + 130}); c.gi = g; c.gi.color = {1.f, .52f, .16f}; c.death = FINAL + .3f; placed_.push_back(c); solids_.push_back({{-100, -100, B + 60}, {100, 100, B + 230}});
    // Gantries across the canyon, alternately above and below the hero's line.
    int k = 0; for (float z : {6480.f, 6760.f, 6940.f, 7200.f, 7440.f, 7600.f, 7930.f}) {
        float t = 23; while (rig_.pos(t).z < z) t += .02f; float side = k++ & 1 ? -1.f : 1.f, y = rig_.pos(t).y + side * 58, tilt = r.range(-.10f, .10f); GpuInst q = g; q.color = steel * 1.15f;
        for (int i = -7; i <= 7; i++) { Placed b; b.proto = beam; b.x = translate({0, y, z}) * rotZ(tilt) * rotY(r.range(-.02f, .02f)) * translate({i * 20.f, 0, 0}); b.gi = q; b.gi.seed = r.u() & 0xffff; b.gi.color = {1, .2f, .08f}; b.gi.p3 = 1; b.piece = pieceOf({i < 0 ? -125.f : 125.f, y, z}); placed_.push_back(b); } solids_.push_back({{-140, y - 22, z - 10}, {140, y + 22, z + 10}});
    }
    // Floodlights down both walls: light sweeps over the hero as they pass.
    auto lamp = uint32_t(protos.size()); protos.push_back(buildFloodlight()); int f = 0;
    for (float z = CANYON_IN + 40; z < CANYON_END - 60; z += 105) { float t = 22; while (rig_.pos(t).z < z && t < 33) t += .02f; float s = f++ & 1 ? 1.f : -1.f, y = clampf(rig_.pos(t).y + (f & 2 ? 34.f : -20.f), -70, 85); vec3 p{s * 117, y, z}; floods_.push_back(p); Placed q; q.proto = lamp; q.x = frame(p, {0, 0, 1}, {-s, 0, 0}); q.gi = g; q.gi.seed = f; q.piece = pieceOf({s * 125, y, z}); placed_.push_back(q); }
    // Turrets on the inner walls and along the rims.
    for (int i = 0; i < 74; i++) {
        float z = r.range(CANYON_IN + 60, CANYON_END - 120), s = r.chance(.5f) ? 1.f : -1.f; const Box3* w = nullptr; for (auto& b : solids_) if (z > b.lo.z + 8 && z < b.hi.z - 8 && (s > 0 ? b.lo.x > 100 && b.lo.x < 160 : b.hi.x < -100 && b.hi.x > -160)) { w = &b; break; } if (!w) continue;
        bool rim = r.chance(.35f); vec3 p = rim ? vec3(s > 0 ? w->lo.x + 16 : w->hi.x - 16, w->hi.y + 9, z) : vec3(s > 0 ? w->lo.x - 13 : w->hi.x + 13, r.range(-.55f, .7f) * w->hi.y, z); turrets_.push_back({p, rim ? vec3(0, 1, 0) : vec3(-s, 0, 0), r.f()});
    }
}

void Scene::buildCapitals() {
    Rng r(555); struct C { int team; vec3 p; float yaw, pitch, roll, speed; }; const C L[] = {
        {0, {-205, 92, 480}, 2, -1, 4, 26}, {0, {-640, 330, 1650}, 12, 0, -6, 20}, {0, {560, -210, 1250}, -8, 3, 5, 18}, {0, {980, 380, 2700}, 25, -4, -8, 15}, {0, {-1250, -260, 3100}, 30, 2, 9, 15}, {0, {-520, 560, 3950}, 14, 4, 4, 14}, {0, {430, 330, -350}, -4, 0, 0, 24},
        {1, {60, 62, 3400}, 74, 4, 7, 5}, {1, {690, 170, 2350}, 196, 2, -5, 12}, {1, {-780, -120, 2450}, 168, -3, 8, 12}, {1, {1100, -280, 3900}, 205, 0, 4, 10}, {1, {-1000, 420, 4900}, 150, 4, -10, 10}, {1, {640, 520, 5250}, 190, -3, 6, 10}, {1, {-470, -430, 4350}, 175, 5, 3, 10}, {1, {380, -420, 5000}, 182, 0, -4, 8}};
    struct Cap { int team; vec3 p, v; float death; }; std::vector<Cap> cs;
    for (auto& c : L) {
        Xform x = rotY(c.yaw * PI / 180) * rotX(-c.pitch * PI / 180) * rotZ(c.roll * PI / 180); vec3 v = x.Z * c.speed; bool doomed = &c == &L[7]; cs.push_back({c.team, c.p, v, doomed ? SPLIT_T : 1e9f});
        for (int half = 0; half < (c.team ? 2 : 1); half++) {
            Actor a; a.model = c.team ? 3 + half : 2; a.team = c.team; a.gi.team = c.team; a.gi.seed = r.u() & 0xffff; a.gi.color = c.team ? vec3(.115f, .115f, .135f) : vec3(.40f, .42f, .45f); a.track.t0 = -LEAD; a.track.hz = 10; int n = int((LEAD + duration + TAIL) * 10);
            for (int i = 0; i < n; i++) { float t = -LEAD + i * .1f; vec3 p = c.p + v * (t - 13), f = x.Z, u = x.Y; if (doomed && t > SPLIT_T) { float q = t - SPLIT_T, e = q * q / (q + .6f), S = half ? -1.f : 1.f; p += x.Z * (S * 11 * e) + vec3(0, 7.f * e, 0); float ang = S * .055f * e; f = rotateAbout(f, x.X, -ang); u = rotateAbout(u, x.X, -ang); f = rotateAbout(f, vec3(0, 1, 0), ang * .5f); } a.track.p.push_back(p); a.track.f.push_back(f); a.track.u.push_back(u); }
            hulls_.push_back({int(actors_.size()), 52, c.team ? 250.f : 215.f}); actors_.push_back(std::move(a));
        }
    }
    // The doomed cruiser: a chain of blasts running along the hull until it snaps above the hero.
    const Cap& D = cs[7]; vec3 ax = normalize(D.v);
    for (int i = 0; i < 17; i++) { float t = 11.35f + i * .115f + r.range(-.04f, .04f), s = r.range(-190, 170) * (i < 10 ? 1.f : .4f); vec3 p = D.p + D.v * (t - 13) + ax * s + randomDir(r) * 30.f; blast(t, p, D.v + randomDir(r) * 12.f, r.range(36, 74), r.range(1.2f, 2.0f), r, 1.1f, 1, 24); scatter(t, p, D.v, 9, 5, 60, {.10f, .10f, .115f}, 1, r); }
    vec3 mid = D.p + D.v * (SPLIT_T - 13); blast(SPLIT_T, mid + vec3(0, 18, -35), D.v + vec3(0, 0, 120), 165, 5, r, 1.45f, 1, 90); blast(SPLIT_T + .12f, mid + vec3(60, 0, -10), D.v + vec3(0, 0, 100), 115, 4.4f, r, 1.3f, 1, 40); scatter(SPLIT_T, mid, D.v, 90, 6, 85, {.10f, .10f, .115f}, 1, r); kicks_.push_back({SPLIT_T, 1.f});
    for (int i = 0; i < 9; i++) { float t = 13.4f + i * .36f; blast(t, mid + ax * r.range(-200, 200) + vec3(0, 12.f * (t - 13), 0) + randomDir(r) * 28.f, D.v, r.range(35, 70), 3.2f, r, 1.1f, 1, 22); }
    // Broadsides between the fleets.
    for (size_t i = 0; i < cs.size(); i++) for (float t = -2 + r.range(0, .6f); t < duration + 1; t += r.range(.28f, .8f)) {
        if (t > cs[i].death) break; std::vector<int> foes; for (size_t j = 0; j < cs.size(); j++) if (cs[j].team != cs[i].team && length(cs[j].p - cs[i].p) < 2300 && t < cs[j].death) foes.push_back(int(j)); if (foes.empty()) continue; const Cap& F = cs[foes[r.below(int(foes.size()))]];
        vec3 a = cs[i].p + cs[i].v * (t - 13) + normalize(cs[i].v) * r.range(-150, 150), b = F.p + F.v * (t - 13) + normalize(F.v) * r.range(-170, 170) + randomDir(r) * 25.f, d = normalize(b - a); a += d * 70.f; float dist = std::max(100.f, length(b - a) - 40), sp = 1500; int n = 2 + r.below(3); vec3 sd = normalize(cross(d, {0, 1, 0}));
        for (int k = 0; k < n; k++) { vec3 o = a + sd * ((k - n * .5f) * 7.f); float t1 = t + k * .05f; bolts_.push_back({t1, dist / sp, o, d * sp, 34, .75f, cs[i].team ? ENEMY_BOLT : ALLY_BOLT, false}); if (k == 0 || r.chance(.4f)) blast(t1 + dist / sp, o + d * dist, F.v - d * 6.f, r.range(12, 34), r.range(1.0f, 2.0f), r, 1, .8f, 30); }
    }
}

void Scene::buildEscorts() {
    Rng r(808); auto add = [&](int model, int team, const std::vector<vec4>& k, uint32_t seed, float wob, float until) -> size_t { Actor a; a.model = model; a.team = team; a.gi.team = team; a.gi.seed = seed; a.gi.color = team ? vec3(.10f, .10f, .12f) : vec3(.10f, .30f, .85f); a.track = relative(k, seed, wob, until); a.born = k.front().w - .4f; actors_.push_back(std::move(a)); return actors_.size() - 1; };
    auto H = [&](float t) { return actors_[0].track.pos(t); }; auto HV = [&](float t) { return actors_[0].track.vel(t); };
    // Wingmen.
    size_t w1 = add(0, 0, {{24, -30, 8, -3}, {14, -27, 6, 1}, {20, -25, 3, 4}, {8, -30, 4, 6}, {-14, -27, 5, 8}}, 11, 3, 9); destroy(actors_[w1], WING_DOWN, 62, r); kicks_.push_back({WING_DOWN + .01f, 2.4f}); kicks_.push_back({WING_DOWN + .16f, 1.3f});
    size_t w2 = add(0, 0, {{-22, 27, -5, -3}, {-12, 24, -6, 3}, {-30, 34, 9, 6.5f}, {-20, 46, 20, 10}, {-60, 60, 30, 13}, {-26, 40, 14, 17}, {-34, 30, 12, 21}, {-46, 36, 26, 24}, {-52, 30, 24, 30}}, 12, 5, 33); destroy(actors_[w2], 28.35f, 60, r); kicks_.push_back({28.4f, .7f});
    add(0, 0, {{52, 24, 16, -3}, {46, 20, 14, 3}, {60, 44, 26, 6}, {70, 130, 70, 9}, {60, 260, 170, 13}, {80, 220, 230, 24}, {80, 260, 330, 40}}, 13, 6, 44); add(0, 0, {{-50, -46, -16, -3}, {-40, -44, -12, 3}, {-20, -62, -24, 6}, {30, -180, -80, 9}, {60, -260, 60, 14}, {60, -230, 240, 24}, {60, -260, 330, 40}}, 14, 6, 44);
    // A wave of interceptors meets the squadron head-on.
    for (int i = 0; i < 13; i++) {
        float tm = 5.35f + i * .19f + r.range(-.06f, .06f); Xform x = rig_.at(tm); float a = r.range(0, 2 * PI), d = r.range(20, 62); vec3 p = x.point({std::cos(a) * d, std::sin(a) * d * .7f, 0}), dir = normalize(-x.Z + randomDir(r) * .10f); Actor e; e.model = 1; e.team = 1; e.gi.team = 1; e.gi.seed = 300 + i; e.gi.color = {.10f, .10f, .12f}; e.track.hz = 60; e.track.t0 = tm - 5; vec3 c = randomDir(r) * 16.f; for (int k = 0; k < 600; k++) { float q = k / 60.f - 5; e.track.p.push_back(p + dir * (q * 215) + c * (q > 0 ? q * q : .12f * q * q)); } e.track.orient(30, false); e.born = tm - 5;
        for (int b = 0; b < 3; b++) { float t0 = tm - r.range(1.0f, 2.6f); for (int k = 0; k < 4; k++) { float t = t0 + k * .085f; vec3 from = e.track.pos(t); float fl = length(H(t) - from) / 900; shoot(e, t, H(t + fl) + randomDir(r) * r.range(6, 16), 700, 1, r); } }
        if (i == 3 || i == 8) destroy(e, tm - .42f, 50, r); actors_.push_back(std::move(e));
    }
    // A burning interceptor tumbles out of the battle, misses the hero by a few metres and shoots past the lens.
    { const float T = 2.72f; Xform x = rig_.at(T); vec3 hp = H(T), hv = HV(T); auto dir = [&](vec3 v) { return x.X * v.x + x.Y * v.y + x.Z * v.z; }; const vec3 A{-11.5f, 3.5f, -1}, B{-21, 12, -31}; vec3 p0 = hp + dir(A), v = hv + dir((B - A) * (1 / .115f));
      Actor e; e.model = 1; e.team = 1; e.gi.team = 1; e.gi.seed = 777; e.gi.color = {.10f, .10f, .12f}; e.track.hz = 120; e.track.t0 = T - 1.25f; e.born = T - 1.25f; e.death = T + .6f; vec3 ax = normalize(vec3(.5f, .3f, .8f)); for (int k = 0; k < 230; k++) { float q = k / 120.f; e.track.p.push_back(p0 + v * (q - 1.25f)); vec3 f = rotateAbout(normalize(v), ax, q * 9), u = std::fabs(f.y) < .9f ? vec3(0, 1, 0) : vec3(1, 0, 0); u = normalize(u - f * dot(u, f)); e.track.f.push_back(f); e.track.u.push_back(u); } flyby_ = actors_.size(); actors_.push_back(std::move(e));
      auto at = [&](float t) { return p0 + v * (t - T); }; blast(T - 1.22f, at(T - 1.22f), hv * .3f, 46, 2.2f, r, 1.2f, 1, 160); blast(T - 1.1f, at(T - 1.1f), v, 10, 2.6f, r, 1.35f, 1, 19); blast(T - .55f, at(T - .55f), v, 12, 2.2f, r, 1.35f, 1.1f, 19);
      for (float t = T - 1.1f; t < T + .30f; t += .030f) blast(t, at(t) - normalize(v) * 5.f, v * .55f + randomDir(r) * 5.f, r.range(4.5f, 8), r.range(.7f, 1.25f), r, 1.25f, .9f, 15); scatter(T - .3f, at(T - .3f), v * .97f, 26, .5f, 22, {.12f, .12f, .13f}, 1, r); kicks_.push_back({T + .09f, 1.25f}); }
    // Hunters on the hero's tail, each with its own rhythm.
    auto hunt = [&](size_t id, float a, float b, float gap) { for (float t = a; t < b; t += r.range(gap * .7f, gap * 1.5f)) { int n = 3 + r.below(4); for (int k = 0; k < n; k++) { float q = t + k * .075f; if (q > actors_[id].death) return; vec3 from = actors_[id].track.pos(q); float fl = length(H(q) - from) / 620; shoot(actors_[id], q, H(q + fl) + randomDir(r) * r.range(4.5f, 13), 620 + length(HV(q)) * .4f, .5f, r); } } };
    size_t e1 = add(1, 1, {{-330, -30, 40, 7.6f}, {-120, -16, 14, 9}, {-62, 12, 7, 10.4f}, {-52, -13, 9, 11.8f}, {-74, 8, 6, 13.2f}, {-70, 6, 2, 15}}, 21, 5, 16); hunt(e1, 8.4f, 14, .42f); destroy(actors_[e1], 13.75f, 58, r); kicks_.push_back({13.8f, .6f});
    size_t e2 = add(1, 1, {{-420, 40, 60, 8.2f}, {-190, 26, 24, 9.8f}, {-96, -17, 15, 11}, {-78, 20, 12, 12.6f}, {-110, -18, 22, 14.5f}, {-92, 15, 12, 17}, {-66, -11, 9, 19}, {-60, 8, 8, 21}}, 22, 5, 22); hunt(e2, 9.1f, 20.4f, .55f); destroy(actors_[e2], 20.45f, 55, r); kicks_.push_back({20.45f, .5f});
    size_t e3 = add(1, 1, {{420, 80, 60, 13.6f}, {190, 26, 12, 15}, {165, -18, 9, 16}, {150, 14, -7, 17}, {146, 2, 1, 18}}, 23, 3, 19); destroy(actors_[e3], KILL_T, 74, r); blasts_.back().v = actors_[e3].track.vel(KILL_T) * .15f; kicks_.push_back({KILL_T + .55f, 1.2f});
    size_t e4 = add(1, 1, {{-300, 20, 90, 22}, {-110, 15, 18, 24}, {-66, -15, 9, 25.2f}, {-60, 16, 12, 26.6f}, {-66, 8, 24, 28}}, 24, 5, 29); hunt(e4, 23.6f, 27.3f, .42f); destroy(actors_[e4], 27.25f, 62, r); kicks_.push_back({27.25f, .6f});
    size_t e5 = add(1, 1, {{-360, -26, 110, 22.6f}, {-160, -18, 30, 25}, {-92, 17, 14, 27}, {-70, -15, 10, 28.8f}, {-62, 12, 9, 30.4f}, {-80, 6, 14, 33}}, 25, 5, 34); hunt(e5, 24.6f, 30.6f, .5f); destroy(actors_[e5], 30.75f, 58, r);
    for (int i = 0; i < 4; i++) { float s = i & 1 ? 1.f : -1.f, d = .3f * i; size_t e = add(1, 1, {{700 + 60.f * i, 90 * s, 120, 19.4f + d}, {260, 40 * s, 30, 21 + d}, {0, 30 * s, 14.f - 10 * i, 22 + d}, {-420, 90 * s, 90, 23.6f + d}}, 40 + i, 6, 24.5f); hunt(e, 19.8f + d, 21.4f + d, .5f); }
    // The hero's guns.
    size_t victim = e3; int gun = 0; for (auto& b : HERO_FIRE) for (float t = b.a; t < b.b; t += .066f) { Xform x = actors_[0].track.at(t); vec3 o = x.point(models_[0].guns[gun++ & 1]), aim = x.point({0, 0, 420}); if (b.a > 15 && b.a < 17) { float fl = length(actors_[victim].track.pos(t) - o) / 700; aim = actors_[victim].track.pos(t + fl) + randomDir(r) * (t > 17 ? 1.f : 9.f * (17.6f - t)); } bolts_.push_back({t, b.a > 15 && b.a < 17 ? std::max(.02f, std::min(.9f, KILL_T + .02f - t)) : 1.3f, o, normalize(aim - o) * 700.f, 15, .19f, ALLY_BOLT, true}); }
    // Flak along the approach, always just missing.
    for (float t = 8.4f; t < 19; t += r.range(.16f, .5f)) { Xform x = rig_.at(t + r.range(.05f, .5f)); float a = r.range(0, 2 * PI), d = r.range(26, 95); float R = r.range(9, 19); blast(t, x.point({std::cos(a) * d, std::sin(a) * d, r.range(-20, 70)}), rig_.vel(t) * .12f, R, r.range(1.1f, 1.9f), r, 1, 1.3f, 26); }
    // Turret fire in the canyon.
    for (auto& q : turrets_) for (float t = 24.0f + q.phase; t < 32.6f; t += r.range(.55f, 1.2f)) {
        vec3 h = H(t); float d = length(h - q.p); if (d > 720 || d < 45 || q.p.z < h.z - 160 || r.chance(.35f + .42f * smoothstep(27.8f, 29.4f, t))) continue;
        for (int k = 0; k < 3; k++) { float s = t + k * .08f; vec3 aim = turretAim(q, s), o = q.p + aim * 11.f, v = normalize(H(s + d / 640) + randomDir(r) * r.range(6, 17) - o) * 640.f; float life = .9f; if (std::fabs(v.x) > 5) { float lim = ((v.x > 0 ? HALF_GAP - 8 : -HALF_GAP + 8) - o.x) / v.x; if (lim > .05f && lim < life) { vec3 hit = o + v * lim; if (hit.z < CANYON_END && hit.z > CANYON_IN && std::fabs(hit.y) < 90) { life = lim; if (r.chance(.6f)) blast(s + lim, hit, v * -.02f, r.range(6, 13), 1.f, r, 1, .8f, 34); } } } bolts_.push_back({s, life, o, v, 10, .14f, ENEMY_BOLT, false}); }
    }
    // Torpedoes into the core.
    for (int i = 0; i < 4; i++) {
        float t0 = 30.95f + .13f * i, t1 = CORE_HIT + .07f * i, s = i & 1 ? 1.f : -1.f; Xform x = actors_[0].track.at(t0); vec3 p0 = x.point({2.2f * s, -1.3f, 0}), v0 = actors_[0].track.vel(t0) - x.Y * 9.f + x.X * (s * (16 + 7 * i)), p1{r.range(-18, 18), r.range(-18, 18), CANYON_END + 88}; Actor a; a.model = int(torpedoModel_); a.gi.color = {.5f, .8f, 1}; a.gi.seed = 90 + i; a.born = t0; a.death = t1; a.track.hz = 60; a.track.t0 = t0; float T = t1 - t0; vec3 v1 = normalize(p1 - p0) * 560.f; int n = int(T * 60) + 3;
        for (int k = 0; k < n; k++) { float u = k / 60.f / T, u2 = u * u, u3 = u2 * u; a.track.p.push_back(p0 * (2 * u3 - 3 * u2 + 1) + v0 * ((u3 - 2 * u2 + u) * T) + p1 * (3 * u2 - 2 * u3) + v1 * ((u3 - u2) * T)); } a.track.orient(60, false); a.scale = 1.7f; actors_.push_back(std::move(a)); blast(t1, p1 - vec3(0, 0, 10), {0, 0, -26}, 95, 3.4f, r, 1.15f, 1, 220);
    }
    kicks_.push_back({CORE_HIT, .9f});
    // Hits on the hero: a burst on the hull that rides along with the ship, and scraps of plating.
    for (auto& s : STRIKES) { vec3 p = actors_[0].track.at(s.t).point(s.at), v = actors_[0].track.vel(s.t); blast(s.t, p, v * .93f, 6.5f, 1.3f, r, 1.1f, .8f, 60); scatter(s.t, p, v * .9f, 9, .35f, 16, {.6f, .6f, .62f}, 0, r); kicks_.push_back({s.t, 1.0f}); }
}

void Scene::buildFinale() {
    Rng r(31337); const float B = CANYON_END; blast(CORE_HIT + .25f, {0, 10, B + 30}, {0, 12, -60}, 210, 4.5f, r, 1.2f, 1, 400);
    // Fire races up the canyon after the hero while the prongs burst from inside.
    for (int i = 0; i < 26; i++) { float k = i / 25.f, t = CORE_HIT + .35f + k * 3.1f; vec3 p{r.range(-95, 95), r.range(-60, 190), B - 40 - k * 1500 + r.range(-60, 60)}; blast(t, p, {r.range(-8, 8), r.range(20, 60), -30}, r.range(100, 185), r.range(3, 4.5f), r, 1.1f, 1, 120); }
    for (int i = 0; i < 44; i++) { float t = CORE_HIT + .6f + 7 * std::pow(r.f(), .8f); const Box3& b = solids_[r.below(int(solids_.size()))]; vec3 p{mix(b.lo.x, b.hi.x, r.f()), r.chance(.8f) ? b.hi.y + 150 : b.lo.y - 90, mix(b.lo.z, b.hi.z, r.f())}; blast(t, p, {0, p.y > 0 ? 24.f : -24.f, 0}, r.range(70, 190), r.range(3, 5), r, 1, 1, 70); if (i % 3 == 0) scatter(t, p, {0, 60, 0}, 14, 13, 110, {.13f, .14f, .155f}, 1, r); }
    blast(CORE_BLOW, {0, 230, B + 120}, {10, 90, -30}, 230, 2.4f, r, 1.6f, 1, 500); blast(CORE_BLOW + .25f, {-170, 180, B - 160}, {-40, 70, -50}, 170, 2.4f, r, 1.5f, 1, 260); blast(CORE_BLOW + .5f, {200, 190, B - 120}, {50, 70, -30}, 180, 2.4f, r, 1.5f, 1, 260);
    for (int i = 0; i < 14; i++) { float s = i & 1 ? 1.f : -1.f, z = B - 300 - i * 150.f; blast(CORE_BLOW + .35f + i * .13f, {s * r.range(150, 380), r.range(60, 240), z}, {s * 30, 60, -20}, r.range(80, 150), 2.8f, r, 1.35f, 1, 120); }
    // The trench erupts right behind the hero: a wall of fire follows them out and lights the way to the lens.
    for (int i = 0; i < 11; i++) { float t = 33.75f + i * .14f, lag = .58f + .016f * i; vec3 h = actors_[0].track.pos(t - lag), v = actors_[0].track.vel(t - lag); blast(t, h + randomDir(r) * 34.f, v * .60f, r.range(52, 84), 1.3f, r, 1.35f, 1, i % 3 ? 19 : 80); }
    // The last of it lies on the line from the lens through the hero, so they come at us in front of the fire.
    { auto& H = actors_[0].track; vec3 h = H.pos(PASS), f = normalize(H.vel(PASS)), sd = normalize(cross(vec3(0, 1, 0), f)), A = h - cross(f, sd) * 13.f + sd * 9.f;
      for (int i = 0; i < 6; i++) { float t = 34.72f + i * .115f; vec3 q = H.pos(std::min(t + .16f, PASS - .10f)), d = normalize(q - A); blast(t, q + d * (165.f + 12 * i) + randomDir(r) * 22.f, d * -35.f, r.range(80, 104), 1.5f, r, i < 3 ? .92f : 1.15f, 1, 12); } }
    // Fires running along the breaks while the hull comes apart. Small against the ship, which is what makes it look big.
    auto rim = [&](float z, float u, float s) { ShellSize q = SHELL_SIZES[0]; for (size_t i = 0; i + 1 < std::size(SHELL_SIZES); i++) { auto &a = SHELL_SIZES[i], &b = SHELL_SIZES[i + 1]; if (z >= a.z && z <= b.z) { float t = (z - a.z) / (b.z - a.z); q = {z, mix(a.out, b.out, t), mix(a.top, b.top, t), mix(a.bot, b.bot, t)}; } } float a = u * PI, w = q.out - SHELL_IN; return vec3(s * (SHELL_IN + w * (.35f + .62f * std::sin(a))), std::cos(a) > 0 ? q.top * std::cos(a) : q.bot * std::cos(a), CANYON_END + z); };
    for (int i = 0; i < 96; i++) { int c = r.below(3); float s = r.chance(.5f) ? 1.f : -1.f, t = CORE_BLOW + .15f + 5.6f * std::pow(r.f(), .9f); int k = (s < 0 ? 0 : 4) + c + int(r.below(2)); vec3 p = rim(SHELL_CUTS[c] + r.range(-60, 60), r.f() * .9f, s), q = drift(k, translate(p), t).T; vec3 v = (drift(k, translate(p), t + .1f).T - q) * 10.f + vec3(s * 12, p.y > 0 ? 16.f : -16.f, 0); blast(t, q, v, r.range(38, 125), r.range(2.2f, 3.8f), r, 1.25f, 1, 90); if (i % 4 == 0) scatter(t, q, v, 12, 9, 70, {.13f, .14f, .155f}, 1, r); }
    // Plates and girders shed by the breaks, drifting slowly.
    for (int c = 0; c < 3; c++) for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 7; i++) { size_t n0 = chunks_.size(); vec3 p = rim(SHELL_CUTS[c], r.f(), float(s)); float t = CORE_BLOW + .5f + r.range(0, 1.8f); scatter(t, drift((s < 0 ? 0 : 4) + c, translate(p), t).T, {s * 14.f, p.y > 0 ? 12.f : -12.f, 0}, 9, 20, 26, {.13f, .14f, .155f}, 1, r); for (size_t k = n0; k < chunks_.size(); k++) { chunks_[k].life = 12; chunks_[k].w *= .12f; } }
    // The reactor itself. The white ball and the ring are drawn by the shader; these are the fire and wreckage they leave.
    blast(FINAL + .05f, {0, 0, B + 130}, {0, 0, 0}, 420, 2.4f, r, 1.5f, .02f, 1900); for (int i = 0; i < 26; i++) { vec3 d = randomDir(r); blast(FINAL + 1.5f + .10f * i, vec3(0, 0, B + 130) + d * r.range(330, 720), d * r.range(40, 95), r.range(150, 340), r.range(3.4f, 5), r, 1.9f, 1, 240); }
    scatter(FINAL + .1f, {0, 0, B + 130}, {0, 0, 0}, 420, 15, 620, {.13f, .14f, .155f}, 1, r); for (size_t k = chunks_.size() - 420; k < chunks_.size(); k++) chunks_[k].life = 9; kicks_.push_back({FINAL, .9f}); kicks_.push_back({RING_PASS, 1.6f}); kicks_.push_back({PASS + .02f, 1.2f});
    scatter(CORE_BLOW, {0, 200, B + 50}, {30, 150, -40}, 80, 10, 200, {.13f, .14f, .155f}, 1, r); kicks_.push_back({CORE_BLOW, .8f});
    std::stable_sort(blasts_.begin(), blasts_.end(), [](auto& a, auto& b) { return a.t0 < b.t0; }); std::stable_sort(chunks_.begin(), chunks_.end(), [](auto& a, auto& b) { return a.t0 < b.t0; }); std::stable_sort(bolts_.begin(), bolts_.end(), [](auto& a, auto& b) { return a.t0 < b.t0; });
}

// Everyone else: a small dogfight simulation, run once and recorded.
void Scene::buildSwarm() {
    Rng r(4242); struct F { vec3 p, v, home; int team, target; float retarget, reload, speed; bool alive; float death; std::vector<vec3> rec; }; const int N = 640; const float dt = 1 / 30.f; std::vector<F> f(N); const Box3 ship{{-1150, -580, CANYON_IN - 700}, {1150, 640, CANYON_END + 1800}};
    for (int i = 0; i < N; i++) {
        auto& q = f[i]; q.team = i & 1; float z = r.range(-200, 9000), t = 0; while (t < 34 && rig_.pos(t).z < z) t += .2f; vec3 c = rig_.pos(t); c.z = z; float a = r.range(0, 2 * PI), d = 80 + 720 * std::sqrt(r.f()); q.home = c + vec3(std::cos(a) * d * 1.25f, std::sin(a) * d * .75f, 0); if (z > CANYON_IN - 300) { q.home.y = r.range(800, 1700); q.home.x = r.range(-900, 1100); }
        q.p = q.home; q.speed = r.range(150, 235); q.v = normalize(randomDir(r) + vec3(0, 0, q.team ? -1.2f : 1.2f)) * q.speed; q.target = -1; q.retarget = 0; q.reload = r.range(0, 2); q.alive = true; q.death = 1e9f;
    }
    auto proto = [&](int i) { Actor a; a.model = f[i].team; a.team = f[i].team; a.gi.team = a.team; a.gi.seed = 1000 + i; a.gi.color = a.team ? vec3(.10f, .10f, .12f) : i % 6 == 0 ? vec3(.75f, .58f, .06f) : vec3(.10f, .30f, .85f); return a; };
    struct Kill { int who; float t; }; std::vector<Kill> kills; int steps = int((LEAD + duration + 3) / dt);
    for (int s = 0; s < steps; s++) {
        float t = -LEAD + s * dt; vec3 h = actors_[0].track.pos(t); for (auto& k : kills) if (f[k.who].alive && t >= k.t) { f[k.who].alive = false; f[k.who].death = k.t; }
        for (int i = 0; i < N; i++) {
            auto& q = f[i]; if (!q.alive) continue; q.rec.push_back(q.p); vec3 want = normalize(q.v); bool chased = false;
            if (t > q.retarget || q.target < 0 || !f[q.target].alive) { float best = 1e9f; q.target = -1; for (int j = 0; j < N; j++) if (f[j].team != q.team && f[j].alive) { vec3 d = f[j].p - q.p; float l = length(d), c = l * (1.6f - dot(d / l, normalize(q.v))) * r.range(.7f, 1.4f); if (l < 1100 && c < best) { best = c; q.target = j; } } q.retarget = t + r.range(2, 5); }
            if (q.target >= 0) {
                auto& e = f[q.target]; vec3 d = e.p - q.p; float l = length(d); want = normalize(d + e.v * (l / 650) - normalize(e.v) * std::min(60.f, l * .4f)); chased = e.target == i;
                if (t > q.reload && l < 620 && l > 50 && dot(normalize(d), normalize(q.v)) > .965f) {
                    float fl = l / 700; int n = 3 + r.below(4); vec3 fw = normalize(q.v), sd = normalize(cross(fw, {0, 1, 0})); bool kill = r.chance(length(e.p - h) < 700 ? .11f : .05f); for (int k = 0; k < n; k++) { vec3 o = q.p + fw * 7.f + sd * (k & 1 ? 3.5f : -3.5f) + q.v * (k * .07f); vec3 aim = e.p + e.v * (fl + k * .07f) + randomDir(r) * (kill ? 1.f : 9.f); bolts_.push_back({t + k * .07f, kill ? fl : 1.1f, o, normalize(aim - o) * 700.f, 8, .12f, q.team ? ENEMY_BOLT : ALLY_BOLT, false}); }
                    if (kill) kills.push_back({q.target, t + fl}); q.reload = t + r.range(.5f, 1.7f);
                }
            }
            vec3 jink{noise1(t * .9f + i, 50), noise1(t * .8f + i, 51), noise1(t * .7f + i, 52)}; want = want + jink * (chased ? 1.1f : .45f); vec3 hm = q.home - q.p; float hl = length(hm); if (hl > 650) want += hm / hl * ((hl - 650) / 350);
            // Keep clear of the hero, the capital ships and the mothership.
            vec3 dh = q.p - h; float lh = length(dh); if (lh < 85) want += dh / lh * ((85 - lh) / 14);
            for (auto& c : hulls_) { Xform x = actors_[c.actor].track.at(t); vec3 d = q.p - x.T; float a = clampf(dot(d, x.Z), -c.len, c.len); d = d - x.Z * a; float l = length(d); if (l < 190) want += d / l * ((190 - l) / 38); } float bd = boxDist(ship, q.p); if (bd < 170) { vec3 cp{clampf(q.p.x, ship.lo.x, ship.hi.x), clampf(q.p.y, ship.lo.y, ship.hi.y), clampf(q.p.z, ship.lo.z, ship.hi.z)}; want += (bd > 1 ? (q.p - cp) / bd : vec3(0, 1, 0)) * ((170 - bd) / 34); }
            vec3 acc = normalize(want) * q.speed - q.v; float al = length(acc) * 1.6f, mx = 95; acc = acc * (al > mx ? 1.6f * mx / al : 1.6f); q.v += acc * dt; q.p += q.v * dt;
        }
    }
    int lost = 0; for (int i = 0; i < N; i++) { Actor a = proto(i); a.track.t0 = -LEAD; a.track.hz = 30; a.track.p = std::move(f[i].rec); if (a.track.p.size() < 12) continue; gaussian(a.track.p, 2.2f); a.track.orient(34, false); if (f[i].death < 1e8f) { float d = std::min(f[i].death, -LEAD + (a.track.p.size() - 4) / 30.f); destroy(a, d, r.range(34, 60), r); lost++; } actors_.push_back(std::move(a)); }
    std::printf("swarm: %d fighters, %d destroyed, %zu shots\n", N, lost, bolts_.size());
}

// Behind the hero while they line up on the first wave: a cruiser loses its duel with a frigate, and dogfighters cross.
void Scene::buildSkirmish() {
    Rng r(9090); const float BREAK = 4.72f; const vec3 C{600, 250, 1255}, v{-6, 2, -14}; Xform x = rotY(172 * PI / 180) * rotX(-5 * PI / 180) * rotZ(14 * PI / 180);
    for (int half = 0; half < 2; half++) {
        Actor a; a.model = 3 + half; a.team = 1; a.gi.team = 1; a.gi.seed = 4100 + half; a.gi.color = {.115f, .115f, .135f}; a.track.t0 = -LEAD; a.track.hz = 10;
        for (int i = 0, n = int((LEAD + duration + TAIL) * 10); i < n; i++) { float t = -LEAD + i * .1f, q = std::max(0.f, t - BREAK), e = q * q / (q + .5f), S = half ? -1.f : 1.f, ang = S * .07f * e; a.track.p.push_back(C + v * (t - 5) + x.Z * (S * 14 * e) - vec3(0, 5 * e, 0)); a.track.f.push_back(rotateAbout(x.Z, x.X, -ang)); a.track.u.push_back(rotateAbout(x.Y, x.X, -ang)); }
        hulls_.push_back({int(actors_.size()), 52, 250.f}); actors_.push_back(std::move(a));
    }
    auto at = [&](float t) { return C + v * (t - 5); };
    // The duel: heavy bolts both ways, hits walking along the hull.
    const vec3 F{560, -190, 1240};
    for (float t = 2.4f; t < 6.4f; t += r.range(.10f, .22f)) { bool up = t > BREAK - .4f || r.chance(.65f); vec3 a = F + vec3(r.range(-20, 20), 30, r.range(-150, 150)), b = at(t) + x.Z * r.range(-200, 200) + vec3(r.range(-30, 30), -34, 0); if (!up) std::swap(a, b); if (!up && t > BREAK) continue; vec3 d = normalize(b - a); float l = length(b - a), sp = 1500; bolts_.push_back({t, l / sp, a, d * sp, 34, .75f, up ? ALLY_BOLT : ENEMY_BOLT, false}); if (up && r.chance(.55f)) blast(t + l / sp, b, v, r.range(18, 40), r.range(1.1f, 2.f), r, 1, .9f, 12); }
    for (int i = 0; i < 12; i++) { float t = 3.55f + i * .10f + r.range(-.03f, .03f); blast(t, at(t) + x.Z * r.range(-200, 200) + randomDir(r) * 26.f, v + randomDir(r) * 10.f, r.range(40, 85), r.range(2.2f, 3.4f), r, 1.05f, 1, 24); }
    blast(BREAK, at(BREAK) + vec3(-40, 10, 0), v, 210, 4.4f, r, 1.3f, 1, 90); blast(BREAK + .14f, at(BREAK) + x.Z * 95.f, v, 130, 3.8f, r, 1.2f, 1, 40); blast(BREAK + .30f, at(BREAK) - x.Z * 120.f, v, 120, 3.8f, r, 1.2f, 1, 40); scatter(BREAK, at(BREAK), v, 80, 7, 95, {.10f, .10f, .115f}, 1, r); kicks_.push_back({BREAK + .12f, .9f});
    // Dogfighters between the hero and the cruiser: pairs, one chasing the other.
    for (int i = 0; i < 14; i++) {
        float tm = 3.4f + i * .19f, s = i % 4 < 2 ? 1.f : -1.f; vec3 h = actors_[0].track.pos(tm), p = h + vec3(r.range(70, 300), r.range(-45, 95), r.range(-60, 60)), dir = normalize(vec3(r.range(-.35f, .35f), r.range(-.2f, .2f), s)); vec3 bend = randomDir(r) * r.range(25, 60);
        for (int k = 0; k < 2; k++) { Actor e; bool en = (i + k) & 1; e.model = en; e.team = en; e.gi.team = en; e.gi.seed = 4200 + i * 2 + k; e.gi.color = en ? vec3(.10f, .10f, .12f) : vec3(.10f, .30f, .85f); e.track.hz = 60; e.track.t0 = tm - 3; for (int j = 0; j < 360; j++) { float q = j / 60.f - 3 - k * .24f; e.track.p.push_back(p + dir * (q * 205) + bend * (.5f * q * q) + vec3(0, std::sin(q * 2.1f + i) * 9, 0)); } e.track.orient(32, false); e.born = tm - 3;
            if (k) for (int b = 0; b < 2; b++) { float t0 = tm - .9f + b * .8f; for (int j = 0; j < 4; j++) { float t = t0 + j * .08f; shoot(e, t, actors_.back().track.pos(t + .07f) + randomDir(r) * 4.f, 700, .5f, r); } }
            actors_.push_back(std::move(e)); }
    }
    // Two of them go up close by: one behind the hero's nose, one as the wave arrives.
    for (auto& q : {vec4(118, 6, -8, 4.08f), vec4(150, 22, -95, 5.45f)}) { vec3 p = actors_[0].track.pos(q.w) + vec3(q.x, q.y, q.z), w = actors_[0].track.vel(q.w) * .55f; blast(q.w, p, w, 48, 3, r, 1.15f, 1, 60); blast(q.w + .09f, p + randomDir(r) * 18.f, w, 28, 2.4f, r, 1.1f, 1, 12); scatter(q.w, p, w, 18, 2.2f, 48, {.10f, .10f, .115f}, 1, r); kicks_.push_back({q.w + .05f, .8f}); }
}

// The mothership empties its hangars: seven packs of small fighters pour out of the trench straight at the hero, who breaks away from each in turn.
void Scene::buildWaves() {
    Rng r(7171); struct W { float t, right, up; int n; }; const W L[] = {{18.9f, -15, 6, 22}, {19.7f, 20, -8, 24}, {20.6f, -21, 8, 24}, {21.55f, 20, 9, 26}, {22.5f, -20, -8, 24}, {23.45f, 15, -9, 22}, {24.4f, 15, 8, 16}}; int id = 0;
    for (auto& w : L) for (int i = 0; i < w.n; i++, id++) {
        float tm = w.t + r.range(-.46f, .46f), a = r.range(0, 2 * PI), d = 46 * std::sqrt(r.f()); Xform x = rig_.at(tm); vec3 q = actors_[0].track.pos(tm) - x.T; vec2 h{dot(q, x.X), dot(q, x.Y)}, o{-w.right * .35f + std::cos(a) * d * 1.25f, -w.up * .35f + std::sin(a) * d * .8f};
        vec2 g{o.x - h.x, o.y - h.y}; float l = std::max(.5f, std::sqrt(g.x * g.x + g.y * g.y)); if (l < 19) { o.x = h.x + g.x / l * 19; o.y = h.y + g.y / l * 19; }
        // Inside the trench they keep between the walls and the gantries.
        auto fit = [&](float ahead, float rt, float up, float t) { float z = x.T.z + ahead; if (z > CANYON_IN - 120) { rt = clampf(rt, -78, 78); up = clampf(up, -36, 36); } return vec4(ahead, rt, up, t); };
        float sp = r.range(470, 560), k = r.range(.5f, 1.7f), m = r.range(.9f, 1.8f); std::vector<vec4> key{fit(-1.7f * -sp, o.x * k, o.y * k, tm - 1.7f), fit(.7f * sp, o.x * (.5f + .5f * k) + r.range(-14, 14), o.y + r.range(-10, 10), tm - .7f), fit(0, o.x, o.y, tm), fit(-.9f * sp, o.x * m, o.y * m, tm + .9f)};
        Actor e; e.model = 1; e.team = 1; e.gi.team = 1; e.gi.seed = 5000 + id; e.gi.color = {.10f, .10f, .12f}; e.track = relative(key, 5000 + id * 2, 3, tm + 1.1f); e.born = tm - 1.6f; e.death = tm + .85f; e.beacon = true;
        if (l > 30 && i % 4 != 0) e.doomed = true; if (i % 9 == 4) kicks_.push_back({tm, .3f});
        actors_.push_back(std::move(e));
    }
    // The swarm itself is the danger here: nobody else shoots at the hero until the packs thin out.
    std::erase_if(bolts_, [&](const Bolt& b) { return !b.lead && b.color.x > .5f && b.t0 + b.life > 18.8f && b.t0 < 24.0f && b.t0 > 17.6f && length(b.p - actors_[0].track.pos(b.t0)) < 1100; });
    std::printf("waves: %d fighters\n", id);
}

void Scene::buildWrecks() {  // drifting wreckage along the route: the strongest cue for speed
    Rng r(606); for (int i = 0; i < 2600; i++) { float t = r.range(-1, 23.5f); Xform x = rig_.at(t); float a = r.range(0, 2 * PI), d = 17 + 230 * std::pow(r.f(), 1.5f); Chunk c; c.t0 = -100; c.life = 1e6f; c.p = x.point({std::cos(a) * d, std::sin(a) * d, 0}); c.v = randomDir(r) * r.range(0, 3); c.axis = randomDir(r); c.w = r.range(.1f, 1.6f); c.scale = std::min(9.f, .35f + d * .02f * (.3f + r.f() * r.f() * 3)); c.proto = debrisProto_ + r.below(8); bool en = r.chance(.6f); c.gi.seed = r.u() & 0xffff; c.gi.team = en; c.gi.color = en ? vec3(.10f, .10f, .115f) : vec3(.5f, .5f, .48f); c.gi.scale = c.scale; c.gi.p2 = -100; wrecks_.push_back(c); }
}

// Some of the swarm go up in flames, but only where the fireball will never drift over the lens or in front of the hero.
void Scene::cullSwarm() {
    Rng r(3131); int n = 0; std::vector<float> used; for (auto& a : actors_) if (a.doomed) {
        float R = r.range(28, 40), end = a.death; for (float t = end - 1.55f; t < end - 1.05f; t += .05f) {
            bool crowded = false; for (float u : used) crowded |= std::fabs(u - t) < .55f; if (crowded) continue; Camera cm = camera(t + .15f); vec3 e = a.track.pos(t + .15f) - cm.pos; float z = dot(e, cm.fwd); if (z < 80 || std::fabs(dot(e, cm.right)) > z * cm.tanHalf * 1.4f || std::fabs(dot(e, cm.up)) > z * cm.tanHalf * .8f) continue;
            vec3 p = a.track.pos(t), v = a.track.vel(t) * .38f; bool clear = true;
            for (float q = 0; q < 4.6f && clear; q += .03f) { vec3 c = camera(t + q).pos, h = hero(t + q).T, b = p + v * ((1 - std::exp(-q * .5f)) / .5f), d = h - c; float k = sat(dot(b - c, d) / dot(d, d)); clear = length(b - c - d * k) > R * 1.16f + 14; }
            if (!clear) continue; destroy(a, t, R, r); blasts_.back().sparks = 40; used.push_back(t); n++; break;
        }
    }
    auto early = [](auto& a, auto& b) { return a.t0 < b.t0; }; std::stable_sort(blasts_.begin(), blasts_.end(), early); std::stable_sort(chunks_.begin(), chunks_.end(), early);  // drawing stops at the first one still to come
    std::printf("swarm explosions: %d\n", n);
}

// Shots that would smear across the lens are taken out.
void Scene::clearLens() {
    std::erase_if(bolts_, [&](const Bolt& b) { if (b.only >= 0) return false; for (float a = 0; a < b.life; a += .004f) { float t = b.t0 + a; if (t < 0 || t > duration) continue; if (length(b.p + b.v * a - camera(t).pos) < 9 + b.r * 12) return true; } return false; });
    // Ships that would brush the lens are eased aside, so they sweep past close but never through it.
    for (size_t i = 1; i < actors_.size(); i++) { auto& a = actors_[i]; if (a.model > 1 || i == flyby_) continue; auto& p = a.track.p; const float room = 17; for (int pass = 0; pass < 4; pass++) {
        std::vector<vec3> d(p.size()); bool any = false; for (size_t k = 0; k < p.size(); k++) { float t = a.track.t0 + k / a.track.hz; if (t < 0 || t > duration || t > a.death + .3f) continue; vec3 q = p[k] - camera(t).pos; float l = length(q); if (l < room) d[k] = q * ((room - l) / std::max(l, .5f) * 2.2f), any = true; }
        if (!any) break; gaussian(d, .16f * a.track.hz); for (size_t k = 0; k < p.size(); k++) p[k] += d[k]; } }
    // Swarm ships that still cut it too fine are left out.
    for (auto& a : actors_) if (a.beacon) for (float t = std::max(0.f, a.born); t < a.death; t += .01f) if (length(a.track.pos(t) - camera(t).pos) < 13) { a.born = 1e9f; break; }
}
void Scene::buildPace() {  // integrates the film speed: warp_[i] is the script time shown at film time i / 240
    warp_.assign(1, 0.f); while (warp_.back() < duration) warp_.push_back(warp_.back() + track(PACE, 1, warp_.back()) / 240);
}
float Scene::script(float film) const { float x = film * 240; if (x <= 0) return x / 240; int n = int(warp_.size()) - 1; if (x >= n) return warp_[n] + (x - n) / 240 * .85f; int i = int(x); return mix(warp_[i], warp_[i + 1], x - i); }

void Scene::buildCamera() {
    const int n = int((LEAD + duration + TAIL) * HZ); const float dt = 1 / HZ; auto& H = actors_[0].track; std::vector<vec3> soft = H.p, pos(n), aim(n); gaussian(soft, .40f * HZ); std::vector<vec3> rf = rig_.f, ru = rig_.u; gaussian(rf, .32f * HZ); gaussian(ru, .32f * HZ); std::vector<std::array<float, 8>> q(n);
    const vec3 core{0, 0, CANYON_END + 130};
    for (int i = 0; i < n; i++) {
        float t = -LEAD + i * dt; for (int c = 1; c < 8; c++) q[i][c] = track(CAMERA, c, t); float k = track(WATCH_CORE, 1, t); Xform x = frame(mix(H.p[i], soft[i], .85f), rf[i], ru[i]); pos[i] = x.point({q[i][2], q[i][3], q[i][1]}); aim[i] = H.p[i];
        if (k > 0) { vec3 away = normalize(x.T - core), up = normalize(vec3(0, 1, 0) - away * away.y), side = cross(up, away); pos[i] = mix(pos[i], x.T + away * 25.f + up * 8.f + side * 13.f, k); aim[i] = mix(aim[i], x.T - away * 70.f + side * 3.f, k); q[i][4] *= 1 - k; q[i][5] *= 1 - k; }
    }
    {   // The way out: the camera flies ahead of the hero through the climb and only ever loses ground, first slowly, then fast, until they pass over it. Then it brakes, drifts back and watches the reactor.
        const float FROM = 34.35f, GAP = 36; auto H0 = H.vel(PASS); vec3 h = H.pos(PASS), f = normalize(H0), sd = normalize(cross(vec3(0, 1, 0), f)), up = cross(f, sd), A = h - up * 13.f + sd * 9.f, away = normalize(A - core), V = H0 - f * (GAP * 2.4f / (PASS - FROM));
        for (int i = 0; i < n; i++) {
            float t = -LEAD + i * dt, w = smoothstep(33.3f, 34.5f, t); if (w <= 0) continue; vec3 mark;
            if (t < PASS) { vec3 fi = rf[i], si = normalize(cross(vec3(0, 1, 0), fi)); mark = H.p[i] + fi * (GAP * (1 - std::pow(sat((t - FROM) / (PASS - FROM)), 2.4f))) - cross(fi, si) * 13.f + si * 9.f; }
            else { float s = t - PASS; mark = mix(A + V * (.08f * (1 - std::exp(-s / .08f))) + away * (26.f * s), vec3(1120, 2200, 6980) + away * (30.f * s), smoothstep(.24f, 2.6f, s)); }
            pos[i] = mix(pos[i], mark, w); aim[i] = mix(aim[i], core + vec3(0, 40, 0), smoothstep(PASS - .10f, PASS + .38f, t));
        }
    }
    gaussian(pos, .13f * HZ);
    // The camera is a heavy thing too: it chases its mark on a soft spring, so it falls behind when the hero surges and swings past when it arrives.
    // It rides along with the hero's smoothed velocity; only the relative motion is sprung.
    { std::vector<vec3> rel(n); for (int i = 0; i < n; i++) rel[i] = pos[i] - soft[i]; vec3 p = rel[0], v{}; const float w = 6.5f, c = 2 * .72f * w; for (int i = 0; i < n; i++) { int g = std::min(n - 1, i + int(.12f * HZ)); v += ((rel[g] - p) * (w * w) - v * c) * dt; p += v * dt; pos[i] = soft[i] + p; } }
    // Close-ups stay outside the hero's own blades and ring.
    for (int pass = 0; pass < 4; pass++) { std::vector<vec3> d(n); for (int i = 0; i < n; i++) { vec3 q = pos[i] - H.p[i]; float l = length(q); if (l < 17.5f) d[i] = q * ((17.5f - l) / std::max(l, 1.f) * 1.5f); } gaussian(d, .15f * HZ); for (int i = 0; i < n; i++) pos[i] += d[i]; }
    // Keep it off the hulls.
    for (int pass = 0; pass < 5; pass++) { std::vector<vec3> d(n); bool any = false; for (int i = 0; i < n; i++) { float t = -LEAD + i * dt, c = clearance(pos[i], t); if (c > 18 || t < 0) continue; vec3 e{clearance(pos[i] + vec3(2, 0, 0), t) - clearance(pos[i] - vec3(2, 0, 0), t), clearance(pos[i] + vec3(0, 2, 0), t) - clearance(pos[i] - vec3(0, 2, 0), t), clearance(pos[i] + vec3(0, 0, 2), t) - clearance(pos[i] - vec3(0, 0, 2), t)}; if (length(e) > .01f) d[i] = normalize(e) * ((18 - c) * 1.6f), any = true; }
        if (!any) break; gaussian(d, .12f * HZ); for (int i = 0; i < n; i++) pos[i] += d[i]; }

    // Concussion: every blast shoves the camera away from it and rattles it, by size and distance. Near misses and hits do too.
    std::vector<float> amp(n, .09f); std::vector<vec3> push(n); auto at = [&](float t) { return std::clamp(int((t + LEAD) * HZ), 0, n - 1); };
    auto rattle = [&](float t0, float a, float fall) { for (int i = at(t0); i < n; i++) { float d = -LEAD + i * dt - t0; if (d < 0) continue; if (d > 2.2f) break; amp[i] += a * std::exp(-d * fall) * sat(d * 60); } };
    for (auto& b : blasts_) { if (b.t0 < -1 || b.t0 > duration || b.sparks < 20) continue; vec3 d = pos[at(b.t0)] - b.p; float l = length(d), a = std::min(1.6f, 1.25f * std::pow(b.R / std::max(l, 10.f), 1.25f)); if (a < .06f) continue; float t0 = b.t0 + std::min(.35f, l / 1800); rattle(t0, a, 3.0f); push[at(t0)] += normalize(d) * std::min(a, 1.3f); }
    for (auto& k : kicks_) { rattle(k.t, k.amp, 2.6f); push[at(k.t)] += normalize(vec3(noise1(k.t * 9, 1), .6f, noise1(k.t * 9, 2))) * k.amp; }
    for (auto& b : bolts_) if (b.only < 0 && b.t0 > 0 && b.t0 < duration) { float best = 1e9f, bt = 0; for (float a = 0; a < std::min(b.life, 1.4f); a += .02f) { float l = length(b.p + b.v * a - pos[at(b.t0 + a)]); if (l < best) best = l, bt = b.t0 + a; } if (best < 26 && best > 9) rattle(bt, .22f * (1 - best / 26) + .05f, 7); }
    std::vector<vec3> sway(n); { vec3 p{}, v{}; const float w = 2 * PI * 1.9f, c = 2 * .30f * w; for (int i = 0; i < n; i++) { v += push[i] * 15.f; float l = length(v); if (l > 26) v = v * (26 / l); v += (p * -(w * w) - v * c) * dt; p += v * dt; sway[i] = p; } }

    // Aim: hold the hero at the chosen place in the picture, with an operator who reacts a moment late.
    cam_.resize(n); vec3 look = normalize(aim[0] - pos[0]), spin{};
    jolt_ = amp;
    for (int i = 0; i < n; i++) {
        float t = -LEAD + i * dt, k = track(WATCH_CORE, 1, t), th = std::tan(q[i][6] * PI / 360) * track(ZOOM, 1, t), a = std::min(amp[i], 2.6f);
        // The pull-up turns the hero's own "up" over, so the picture's up is handed across through world up while the camera watches the core.
        vec3 u = normalize(ru[i] * ((1 - k) * (1 - 2 * smoothstep(32.55f, 32.95f, t))) + vec3(0, 1, 0) * k); u = normalize(mix(u, vec3(0, 1, 0), smoothstep(34.2f, 35.4f, t))); Xform x = frame(pos[i], aim[i] - pos[i], u); vec3 want = normalize(x.Z - x.X * (q[i][4] * th * 16 / 9) - x.Y * (q[i][5] * th));
        const float w = 13, c = 2 * .78f * w; spin += ((want - look) * (w * w) - spin * c) * dt; look = normalize(look + spin * dt); x = frame(pos[i], look, u);
        auto s = [&](uint32_t c) { return noise1(t * 7.5f, 70 + c) * .6f + noise1(t * 17, 80 + c) * .4f; }; vec3 f = normalize(look + x.X * (s(0) * .026f * a + noise1(t * 1.1f, 90) * .008f + dot(sway[i], x.X) * .030f) + x.Y * (s(1) * .026f * a + noise1(t * .9f, 91) * .008f + dot(sway[i], x.Y) * .030f));
        x = frame(pos[i] + sway[i] * .9f + (x.X * s(3) + x.Y * s(4)) * (.20f * a), f, rotateAbout(u, f, q[i][7] * PI / 180 + s(2) * .034f * a + dot(sway[i], x.X) * .035f)); cam_[i] = {x.T, x.Z, x.X, x.Y, th * (1 + .02f * a * s(5))};
    }
}
Camera Scene::camera(float t) const { float x = clampf((t + LEAD) * HZ, 0, float(cam_.size()) - 1.001f); int i = int(x); x -= i; auto &a = cam_[i], &b = cam_[i + 1]; Xform q = frame(mix(a.pos, b.pos, x), mix(a.fwd, b.fwd, x), mix(a.up, b.up, x)); return {q.T, q.Z, q.X, q.Y, mix(a.tanHalf, b.tanHalf, x)}; }

float Scene::flash(float t) const { auto f = [&](float t0, float a, float k) { return t < t0 ? 0.f : a * std::exp(-(t - t0) * k); }; float w = (t - RING_PASS) / .20f; return f(FINAL, 34.f, 11.f) + .35f * std::exp(-w * w) + f(CORE_HIT, .30f, 9) + f(SPLIT_T, .25f, 8); }
float Scene::fade(float t) const { return smoothstep(0, .35f, t + .05f) * (1 - smoothstep(duration - .9f, duration - .08f, t)); }
std::string Scene::shotLabel(float t) const { const char* n = ""; for (auto& s : SHOTS) if (t >= s.t) n = s.name; return n; }

float Scene::clearance(vec3 p, float t) const {
    float d = 1e9f; for (auto& b : solids_) d = std::min(d, boxDist(b, p)); for (auto& b : shells_) d = std::min(d, boxDist(b, p));
    for (auto& c : hulls_) { Xform x = actors_[c.actor].track.at(t); vec3 q = p - x.T; float a = clampf(dot(q, x.Z), -c.len, c.len); d = std::min(d, length(q - x.Z * a) - c.r); } return d;
}
std::string Scene::check() const {
    std::string o; char b[512]; float cs = 1e9f, cts = 0, mh = 1e9f, th = 0, mc = 1e9f, tc = 0, worst = 0, tw = 0, mn = 1e9f, tn = 0, mxv = 0, mnv = 1e9f, mg = 0, tg = 0, spin = 0, ts = 0; int out = 0, near = 0; size_t vmax = 0;
    for (float t = 0; t < duration; t += 1 / 48.f) {
        Xform h = hero(t); Camera c = camera(t), c2 = camera(t + 1 / 24.f); float d = clearance(h.T, t); if (d < mh) mh = d, th = t; d = clearance(c.pos, t); if (d < mc) mc = d, tc = t; if (d < 14) near++;
        vec3 q = h.T - c.pos; { float l = length(q); if (l < cs) cs = l, cts = t; } float z = dot(q, c.fwd), sx = dot(q, c.right) / (z * c.tanHalf * 16 / 9), sy = dot(q, c.up) / (z * c.tanHalf), s = z < 1 ? 9 : std::max(std::fabs(sx), std::fabs(sy)); if (s > .9f) { out++; if (o.size() < 1500) { std::snprintf(b, sizeof b, "%.2f ", t); o += b; } } if (s > worst) worst = s, tw = t;
        float v = length(actors_[0].track.vel(t)); mxv = std::max(mxv, v); mnv = std::min(mnv, v); float g = length(actors_[0].track.vel(t + .05f) - actors_[0].track.vel(t - .05f)) * 10; if (g > mg) mg = g, tg = t; float a = std::acos(clampf(dot(c.fwd, c2.fwd), -1, 1)) * 180 / PI; if (a > spin) spin = a, ts = t;
        for (size_t i = 1; i < actors_.size(); i++) { auto& a = actors_[i]; if (a.model > 1 || t < a.born || t > a.death) continue; float e = length(a.track.pos(t) - h.T); if (e < mn) mn = e, tn = t; float k = length(a.track.pos(t) - c.pos); if (k < 9) { std::snprintf(b, sizeof b, "  ship %zu passes %.1f m from the lens at %.2f s\n", i, k, t); if (o.size() < 1500) o += b; } }
        size_t n = 0; for (auto& e : blasts_) n += t >= e.t0 && t < e.t0 + e.life; vmax = std::max(vmax, n);
    }
    std::snprintf(b, sizeof b, "hero: %.0f-%.0f m/s, peak turn %.0f m/s2 at %.2f s, closest hull %.0f m at %.2f s, closest ship %.1f m at %.2f s\n", mnv, mxv, mg, tg, mh, th, mn, tn); o += b;
    std::snprintf(b, sizeof b, "\nfilm length %.1f s, camera comes within %.1f m of the hero at %.2f s\n", filmLength(), cs, cts); o += b;
    std::snprintf(b, sizeof b, "camera: closest hull %.0f m at %.2f s (%d samples under 14 m), hero furthest from centre %.2f at %.2f s (%d samples past 0.9), fastest turn %.1f deg/frame at %.2f s\nblasts: %zu, at most %zu at once; chunks %zu, bolts %zu, placed %zu, turrets %zu\n", mc, tc, near, worst, tw, out, spin, ts, blasts_.size(), vmax, chunks_.size(), bolts_.size(), placed_.size(), turrets_.size()); return o + b;
}

vec3 Scene::turretAim(const Turret& q, float t) const { vec3 h = actors_[0].track.pos(t + .35f), d = normalize(h - q.p); float up = dot(d, q.up); if (up < .06f) d = normalize(d + q.up * (.06f - up)); return d; }

void Scene::build(float seconds) {
    duration = seconds; sunDir = normalize({.80f, .46f, -.16f}); planetSun = normalize({.34f, .42f, .84f}); sunColor = vec3(1.f, .92f, .81f) * 16.f; planetDir = normalize({-.50f, -.17f, .85f}); planetDist = 1.72f;
    buildPace(); buildModels(); buildHeroPath(); buildMothership(); buildCapitals(); buildEscorts(); buildSwarm(); buildSkirmish(); buildWaves(); buildLaunch(); buildBatteries(); buildFinale(); buildWrecks(); buildCamera(); cullSwarm(); clearLens(); clearCuts();
    { Camera c = camera(RING_PASS - .1f); std::printf("ending: lens %.0f m from the reactor, ring at %.0f m when it should pass\n", length(nova(RING_PASS).c - c.pos), nova(RING_PASS).ring); vec3 d = normalize(nova(RING_PASS).c - c.pos), u = normalize(c.up - d * dot(c.up, d)), s = cross(u, d); ringUp_ = normalize(u * std::cos(.075f) - d * std::sin(.075f) + s * .10f); }  // the shock ring passes just under the lens, a little off level
}
