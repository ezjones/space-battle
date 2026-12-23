// The edit: short cutaways laid over the master camera at the same instant, so the action never jumps. Frame numbers are those of the finished film at 24 fps.
#include "scene.h"

namespace {
enum Kind { COCKPIT, RIG, WORLD, ORBIT, PAN, BATTERY };
// COCKPIT: metres from the pilot's head. RIG: metres from the hero's flight path (right, up, ahead). WORLD: fixed coordinates. ORBIT: degrees round, degrees up and metres from the point a0. PAN: a place in the world and a turn from one direction to another. BATTERY: metres from the platform of the cutaway's first big gun (right, up, ahead); follow turns the lens towards the hero.
// Prime lenses only, on a full-frame gate: 24, 35, 50 and 85 mm. No zooms inside a cutaway.
struct Cut { int from, to; Kind kind; float mm; vec3 p0, p1, a0, a1; float shake; const char* name; float follow = 0; };
const Cut CUTS[] = {
    {100, 148, COCKPIT, 24, {.31f, .11f, -.58f}, {.25f, .085f, -.48f}, {-.18f, -.16f, 1.6f}, {-.15f, -.14f, 1.6f}, 1, "OVER THE SHOULDER"},
    {184, 246, COCKPIT, 35, {.36f, .02f, .80f}, {.27f, .005f, .66f}, {-.02f, -.040f, 0}, {-.010f, -.025f, 0}, 1.2f, "PILOT"},
    {284, 336, BATTERY, 24, {-28, 8, 8}, {-25, 6, 10}, {20, 1, 11}, {22, 1.5f, 13}, 1, "CRUISER GUNS"},
    {364, 406, ORBIT, 24, {169, 0, 448}, {152, 11, 420}, {62, 52, 3400}, {62, 56, 3400}, .35f, "CRUISER BREAKS UP"},
    {406, 426, COCKPIT, 35, {-.17f, .02f, .80f}, {-.13f, .01f, .72f}, {.015f, -.035f, 0}, {.010f, -.030f, 0}, 1.2f, "PILOT"},
    {426, 466, COCKPIT, 24, {-.31f, .12f, -.58f}, {-.25f, .095f, -.48f}, {.17f, -.15f, 1.6f}, {.14f, -.13f, 1.6f}, 1, "OVER THE SHOULDER"},
    {466, 528, PAN, 24, {96, -4, 6350}, {90, 8, 6170}, {-1, .06f, .25f}, {-.25f, .13f, -1}, .8f, "SWARM LAUNCH"},
    {546, 582, COCKPIT, 50, {.18f, .012f, .88f}, {.11f, .004f, .74f}, {-.005f, -.020f, 0}, {-.005f, -.015f, 0}, 1.6f, "THROUGH THE FIRE"},
    {600, 644, RIG, 35, {15, 5, 38}, {10, 3, 26}, {0, 0, 0}, {0, 0, 0}, 1, "SWARM"},
    {668, 710, COCKPIT, 24, {.31f, .11f, -.58f}, {.25f, .085f, -.48f}, {-.18f, -.16f, 1.6f}, {-.15f, -.14f, 1.6f}, 1, "OVER THE SHOULDER"},
    {748, 806, BATTERY, 24, {-8, 3, 44}, {-7, 3.4f, 38}, {-14, 11, -6}, {-15, 11.5f, -12}, 1, "TRENCH GUNS"},
    {806, 844, RIG, 24, {-46, 10, -16}, {-42, 12, 2}, {2, 5, -19}, {2, 5, -12}, 1.4f, "TRENCH RUN"},
    {870, 892, COCKPIT, 50, {.02f, -.035f, .86f}, {.01f, -.030f, .74f}, {0, -.018f, 0}, {0, -.012f, 0}, 1, "PILOT"},
    {892, 934, COCKPIT, 24, {.31f, .11f, -.58f}, {.25f, .09f, -.46f}, {-.18f, -.16f, 1.6f}, {-.15f, -.12f, 1.6f}, 1, "TORPEDOES"},
    {990, 1020, COCKPIT, 35, {.18f, .02f, .84f}, {.13f, .01f, .72f}, {-.015f, -.035f, 0}, {-.010f, -.030f, 0}, 1.3f, "PILOT"},
    // Full-length takes, for cutting by hand: not part of the edit. The camera drifts slowly between its two places.
    {0, 1 << 20, COCKPIT, 24, {-.31f, .12f, -.58f}, {-.26f, .10f, -.50f}, {.17f, -.15f, 1.6f}, {.145f, -.135f, 1.6f}, 1, "OVER THE SHOULDER"},
    {0, 1 << 20, COCKPIT, 35, {.17f, .02f, .82f}, {.13f, .01f, .73f}, {-.014f, -.034f, 0}, {-.010f, -.030f, 0}, 1.3f, "PILOT"},
};
vec3 randomDir(Rng& r) { for (;;) { vec3 d{r.range(-1, 1), r.range(-1, 1), r.range(-1, 1)}; float l = dot(d, d); if (l < 1 && l > .01f) return d / std::sqrt(l); } }
constexpr int COUNT = int(std::size(CUTS)) - 2;
}  // namespace

int Scene::cutAt(float film) const { float f = film * 24 + .01f; for (int i = 0; i < COUNT; i++) if (f >= CUTS[i].from && f < CUTS[i].to) return i; return -1; }
int Scene::take(int n) const { return COUNT + n; }
int Scene::cutDuring(float t) const { for (int i = 0; i < COUNT; i++) if (t >= script((CUTS[i].from - .5f) / 24) && t < script((CUTS[i].to - .5f) / 24)) return i; return -1; }
bool Scene::inside(int cut) const { return cut >= 0 && CUTS[cut].kind == COCKPIT; }
std::string Scene::cutLabel(int cut) const { return std::string(CUTS[cut].name) + "  " + std::to_string(int(CUTS[cut].mm)) + "MM"; }

// The push of the ship's own manoeuvres, in its own axes: loose things inside lean the other way.
vec3 Scene::lean(float t) const { auto& H = actors_[0].track; vec3 a = (H.vel(t + .07f) - H.vel(t - .07f)) / .14f; Xform x = hero(t); vec3 l = vec3(dot(a, x.X), dot(a, x.Y), dot(a, x.Z)) * -.00012f; float n = length(l); return n > .028f ? l * (.028f / n) : l; }
Xform Scene::head(float t) const {
    vec3 l = lean(t); float yaw = .20f * noise1(t * 1.3f, 501) + .06f * noise1(t * 4.1f, 502) - l.x * 7, pitch = .07f * noise1(t * 1.1f, 503) - .02f, roll = .05f * noise1(t * 1.7f, 504) - l.x * 5, a = jolt(t);
    pitch += .05f * a * noise1(t * 15, 505); yaw += .05f * a * noise1(t * 13, 506); return hero(t) * translate(EYE + l * .8f + vec3(0, .004f * a * noise1(t * 17, 507), 0)) * translate({0, -.15f, -.03f}) * rotY(yaw) * rotX(pitch) * rotZ(roll) * translate({0, .15f, .03f});
}
float Scene::jolt(float t) const { float x = clampf((t + 4) * 120, 0, float(jolt_.size()) - 1.001f); int i = int(x); return std::min(2.6f, mix(jolt_[i], jolt_[i + 1], x - i)); }

Camera Scene::camera(float t, int cut) const {
    if (cut < 0) return camera(t);
    const Cut& c = CUTS[cut]; float t0 = script(c.from / 24.f), t1 = script(c.to / 24.f), k = cut < COUNT ? (t - t0) / (t1 - t0) : .5f - .5f * std::cos(t * .42f), th = 10.125f / c.mm, a = jolt(t) * c.shake; vec3 p = mix(c.p0, c.p1, k), at = mix(c.a0, c.a1, k), pos, aim, up{0, 1, 0}; auto n = [&](float f, uint32_t s) { return noise1(t * f, 600 + s + cut * 16); };
    if (c.kind == COCKPIT) {
        Xform h = hero(t); vec3 l = lean(t) * .45f + vec3(n(9, 1), n(8, 2), n(7, 3)) * (.0014f + .0045f * a); pos = h.point(EYE + p + l); aim = h.point(EYE + at); up = h.Y;
    } else if (c.kind == RIG) { Xform r = rig_.at(t); r.T = mix(r.T, hero(t).T, .35f); pos = r.point(p); aim = r.point(at) + (hero(t).T - r.T) * .9f; up = normalize(r.Y + vec3(0, 1, 0)); }
    else if (c.kind == WORLD) { pos = p; aim = at; }
    else if (c.kind == ORBIT) { float y = p.x * PI / 180, h = p.y * PI / 180; pos = at + vec3(std::sin(y) * std::cos(h), std::sin(h), std::cos(y) * std::cos(h)) * p.z; aim = at; }
    else if (c.kind == BATTERY) { const Battery& b = batteries_[lead_[cut]]; Xform x = battery(b, t); a += .55f * (recoil(b, 0, t) + recoil(b, 1, t)); pos = x.point(p + vec3(n(13, 12), n(15, 13), 0) * (.05f * a)); aim = pos + normalize(mix(normalize(x.point(at) - pos), normalize(hero(t).T - pos), c.follow * smoothstep(0, .5f, k))) * 60.f; up = x.Y; }
    else { float e = mix(k, smoothstep(0, 1, k), .5f); auto yaw = [](vec3 v) { return std::atan2(v.x, v.z); }; vec3 d0 = normalize(c.a0), d1 = normalize(c.a1); float y = mix(yaw(d0), yaw(d1), e), h = mix(std::asin(d0.y), std::asin(d1.y), e); pos = p; aim = pos + vec3(std::sin(y) * std::cos(h), std::sin(h), std::cos(y) * std::cos(h)) * 100.f; }
    vec3 f = normalize(aim - pos); Xform x = frame(pos, f, up); float w = c.kind == COCKPIT ? .012f : .045f * th; f = normalize(f + x.X * ((n(1.1f, 4) * .5f + a * (n(8, 5) * .6f + n(17, 6) * .4f)) * w) + x.Y * ((n(.9f, 7) * .5f + a * (n(9, 8) * .6f + n(19, 9) * .4f)) * w));
    x = frame(pos, f, rotateAbout(x.Y, f, (.012f * n(.8f, 10) + .030f * a * n(10, 11)))); return {x.T, x.Z, x.X, x.Y, th};
}
float Scene::aperture(int cut) const { return inside(cut) ? .0045f : APERTURE; }
float Scene::focus(float t, int cut) const {
    if (cut < 0) return focus(t); const Cut& c = CUTS[cut]; Camera q = camera(t, cut); float k = (t - script(c.from / 24.f)) / (script(c.to / 24.f) - script(c.from / 24.f));
    if (c.kind == COCKPIT) return c.p0.z > 0 ? std::max(.2f, length(q.pos - head(t).T) - .13f) : 45.f; if (c.kind == PAN) return 120; if (c.kind == BATTERY) return 26; if (c.kind == ORBIT) return mix(c.p0.z, c.p1.z, k); if (c.kind == WORLD) return length(mix(c.a0, c.a1, k) - c.p0); return length(hero(t).T - q.pos);
}

// Ships for the launch: they burst from bays in both trench walls, swing into line and race out of the mouth, past a lens that hugs the wall.
void Scene::buildLaunch() {
    Rng r(4242); const float T = script(466 / 24.f), END = script(528 / 24.f); const int N = 300;
    for (int i = 0; i < N; i++) {
        Actor e; e.model = 1; e.team = 1; e.gi.team = 1; e.gi.seed = 6000 + i; e.gi.color = {.10f, .10f, .12f}; e.beacon = true; e.track.hz = 60;
        float t0 = T - .75f + (END - T + .45f) * i / N + r.range(-.04f, .04f), s = i % 3 ? 1.f : -1.f, z0 = r.range(6230, 6640), y0 = r.range(-58, 60), a = r.range(0, 2 * PI), R = 34 * std::sqrt(r.f()), v1 = r.range(430, 540); vec2 lane{r.range(-14, 4) + R * std::cos(a) * 1.3f, 6 + R * std::sin(a)}; e.track.t0 = t0;
        for (int k = 0; k < 170; k++) { float q = k / 60.f, w = smoothstep(0, .60f, q), g = 1 + 1.6f * std::pow(std::max(0.f, q - .9f), 2.f); e.track.p.push_back({mix(s * 118, lane.x, w) * g + 4 * noise1(q * 2.2f, 7000 + i), mix(y0, lane.y, w) * g + 30 * (g - 1) + 4 * noise1(q * 2.0f, 7300 + i), z0 - 50 * q - v1 * (q - (1 - std::exp(-3.0f * q)) / 3.0f)}); }
        e.track.orient(30, false); e.born = t0; e.death = std::min(t0 + 2.7f, END + r.range(.45f, 1.30f)); actors_.push_back(std::move(e));
    }
}

// The big guns. Each barrel fires on its own beat; everything about it follows from the time alone.
constexpr float BEAT = .50f, KICK = 6.5f, SHOT = 760;
bool Scene::onCruiser(int cut) const { return cut >= 0 && lead_[cut] >= 0 && batteries_[lead_[cut]].host >= 0; }
vec3 Scene::sun(int cut) const { return onCruiser(cut) ? normalize(vec3(-.14f, .81f, -.60f)) : sunDir; }  // a film-maker's cheat: high side light rakes the plating instead of flattening it
void Scene::launchLights(int cut) { if (cut >= 0 && CUTS[cut].kind == PAN) for (int i = 0; i < 4; i++) bigLights.push_back({vec4{-72 - origin.x, -34 - origin.y, 6110.f + 130 * i - origin.z, 300}, vec4{42000, 25000, 13000, 4}, {}, {}}); }  // floodlights at the foot of the wall
Xform Scene::battery(const Battery& b, float t) const { return b.host < 0 ? b.x : actors_[b.host].track.at(t) * b.x; }
float Scene::recoil(const Battery& b, int barrel, float t) const { float a = t / BEAT + b.phase + barrel * .5f; a = (a - std::floor(a)) * BEAT; return sat(a * 90) * std::exp(-a * KICK * 1.6f); }
Xform Scene::batteryPart(const Battery& b, int part, float t) const {  // 0 platform, 1 house, 2 and 3 the barrels
    if (part > 4) return actors_[b.host + part - 5].track.at(t); Xform x = battery(b, t); if (part == 0 || part == 4) return x; vec3 h = hero(t + length(hero(t).T - x.T) / SHOT).T - x.T, d{dot(h, x.X), dot(h, x.Y) - 2.4f, dot(h, x.Z)}; float yaw = std::atan2(d.x, d.z) + .03f * noise1(t * 1.3f, 71 + int(b.phase * 50)), pitch = clampf(std::atan2(d.y, std::sqrt(d.x * d.x + d.z * d.z)), -.10f, 1.25f);
    x = x * rotY(yaw); if (part == 1) return x; return x * translate({part == 2 ? -1.75f : 1.75f, 2.4f, 4.6f}) * rotX(-pitch) * translate({0, 0, -1.9f * recoil(b, part - 2, t)});
}
void Scene::buildBatteries() {
    lead_.assign(COUNT + 2, -1); Rng r(909); auto cutAtFrame = [&](int f) { for (int c = 0; c < COUNT; c++) if (CUTS[c].from == f) return c; return -1; };
    auto add = [&](int c, int host, Xform x) { if (c < 0) return; Battery b; b.only = c; b.host = host; b.x = x; b.phase = r.f(); b.gi.team = 1; b.gi.seed = 9100 + uint32_t(batteries_.size()); b.gi.color = {.12f, .12f, .14f}; b.gi.p0 = 1.2f; if (lead_[c] < 0) lead_[c] = int(batteries_.size()); batteries_.push_back(b); };
    int doomed = hulls_[7].actor; for (int i = 0; i < 4; i++) add(cutAtFrame(284), doomed, frame({40, 13.5f - .8f * i, 142.f - 36 * i}, {1, 0, 0}, {0, 1, 0}));  // along the shoulder of the cruiser, facing the hero
    dressProto_ = uint32_t(protos.size()); for (int k = 0; k < 2; k++) protos.push_back(dressHull(protos[models_[3 + k].proto], {4, -40, k ? -150.f : 0.f}, {64, 62, k ? 0.f : 235.f}, 6.5f, 77 + k));
    for (auto& s : solids_) if (s.lo.x == -140 && s.lo.z == 6750) add(cutAtFrame(748), -1, frame({-27, (s.lo.y + s.hi.y) / 2 + 37.f, 6760}, {0, 0, -1}, {0, 1, 0}));  // on a tower on a bridge across the trench, just under the hero's line
    for (auto& b : batteries_) {
        float t0 = script(CUTS[b.only].from / 24.f) - .5f, t1 = script(CUTS[b.only].to / 24.f) + .05f;
        for (int k = 0; k < 2; k++) for (float n = std::ceil(t0 / BEAT + b.phase + k * .5f); ; n++) {
            float t = (n - b.phase - k * .5f) * BEAT; if (t > t1) break; Xform x = batteryPart(b, 2 + k, t); vec3 o = x.point({0, 0, 15.f}), d = x.Z, miss = randomDir(r); float far = length(hero(t).T - o); miss = normalize(miss - d * dot(miss, d)) * std::min(r.range(13, 30), .17f * far); d = normalize(d * far + miss);
for (int q = 0; q < 3; q++) bolts_.push_back({t + q * .040f, 1.8f, o, d * SHOT, 20, b.host < 0 ? .40f : .52f, {1.f, .055f, .02f}, false, b.only});
        }
    }
}

// Nothing may smear across a cutaway's lens either.
void Scene::clearCuts() {
    std::erase_if(bolts_, [&](const Bolt& b) { if (b.lead) return false; if (b.only >= 0) return false; for (float a = 0; a < b.life; a += .004f) { float t = b.t0 + a; int c = cutDuring(t); if (c < 0) continue; if (length(b.p + b.v * a - camera(t, c).pos) < (inside(c) ? 4.f : 8.f) + b.r * 12) return true; } return false; });
    for (size_t i = 1; i < actors_.size(); i++) { auto& a = actors_[i]; if (a.model > 1) continue; for (int c = 0; c < COUNT; c++) { float room = inside(c) ? 14.f : 13.f, t0 = script((CUTS[c].from - .5f) / 24), t1 = script((CUTS[c].to - .5f) / 24); for (float t = std::max(t0, a.born); t < std::min(t1, a.death); t += .008f) if (length(a.track.pos(t) - camera(t, c).pos) < room) { if (a.beacon) a.born = 1e9f; else std::printf("cut %d: ship %zu passes %.0f m from the lens at %.2f\n", CUTS[c].from, i, length(a.track.pos(t) - camera(t, c).pos), t); break; } } }
}
// The same for a full-length take. It changes the scene, so only the run that renders that take may call it.
void Scene::clearTake(int cut) {
    size_t shots = std::erase_if(bolts_, [&](const Bolt& b) { if (b.lead || b.only >= 0) return false; for (float a = 0; a < b.life; a += .004f) if (length(b.p + b.v * a - camera(b.t0 + a, cut).pos) < 4 + b.r * 12) return true; return false; }); int ships = 0;
    for (size_t i = 1; i < actors_.size(); i++) { auto& a = actors_[i]; if (a.model > 1) continue; for (float t = std::max(0.f, a.born); t < std::min(duration, a.death); t += .008f) if (float d = length(a.track.pos(t) - camera(t, cut).pos); d < 14) { if (a.beacon) { a.born = 1e9f; ships++; } else std::printf("take: ship %zu passes %.0f m from the lens at %.2f\n", i, d, t); break; } }
    std::printf("take: %zu shots and %d swarm ships kept away from the lens\n", shots, ships);
}
void Scene::checkCuts() const {
    for (int c = 0; c < COUNT; c++) { if (inside(c)) continue; float lo = 1e9f, sz = 0; for (int f = CUTS[c].from; f < CUTS[c].to; f++) { float t = script(f / 24.f); Camera q = camera(t, c); lo = std::min(lo, clearance(q.pos, t)); vec3 d = hero(t).T - q.pos; float z = dot(d, q.fwd); if (z > 0) sz = std::max(sz, 7.5f / (z * q.tanHalf)); } std::printf("cut %4d-%4d %-18s %2.0f mm: nearest hull %.0f m, hero up to %.0f%% of the height\n", CUTS[c].from, CUTS[c].to - 1, CUTS[c].name, CUTS[c].mm, lo, sz * 100); }
}
