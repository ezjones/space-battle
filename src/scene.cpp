// Turns the baked battle into what one frame needs: instances, lights, fireballs, engine plumes, sparks.
#include "scene.h"

static vec4 v4(vec3 a, float w) { return {a.x, a.y, a.z, w}; }

void Scene::buildModels() {
    auto add = [&](Model m) { models_.push_back({uint32_t(protos.size()), m.nozzles, m.guns}); protos.push_back(std::move(m.mesh)); };
    add(buildHero()); add(buildEnemyFighter()); add(buildFriendlyCruiser()); add(buildEnemyCruiser(0)); add(buildEnemyCruiser(1)); torpedoModel_ = uint32_t(models_.size()); add({buildTorpedo(), {{{0, 0, -1.5f}, .22f}}, {}});
    boltProto_ = uint32_t(protos.size()); protos.push_back(buildBolt()); turretProto_ = uint32_t(protos.size()); protos.push_back(buildTurret()); batteryProto_ = uint32_t(protos.size()); for (int k = 0; k < 4; k++) protos.push_back(buildBattery(k)); { openProto_ = uint32_t(protos.size()); Mesh in = buildHero(true).mesh; in.append(buildCockpit(), {}); protos.push_back(std::move(in)); helmetProto_ = uint32_t(protos.size()); protos.push_back(buildHelmet()); glassProto_ = uint32_t(protos.size()); protos.push_back(buildCanopyGlass()); } debrisProto_ = uint32_t(protos.size()); for (auto& m : buildDebris()) protos.push_back(std::move(m));
}

LightGrid buildGrid(const std::vector<GpuLight>& L) {
    LightGrid g; g.offset.assign(size_t(GRID) * GRID * GRID + 1, 0);
    auto each = [&](auto fn) {
        for (uint32_t i = 0; i < L.size(); i++) {
            vec3 h{L[i].c.x, L[i].c.y, L[i].c.z}; float R = L[i].a.w, l = length(h); int parts = std::max(1, int(l * 2 / 40)); (void)parts; int lo[3], hi[3];
            for (int k = 0; k < 3; k++) { float c = (&L[i].a.x)[k] / CELL + GRID / 2, e = (R + std::fabs(h[k])) / CELL; lo[k] = std::max(0, int(std::floor(c - e))); hi[k] = std::min(GRID - 1, int(std::floor(c + e))); }
            for (int z = lo[2]; z <= hi[2]; z++) for (int y = lo[1]; y <= hi[1]; y++) for (int x = lo[0]; x <= hi[0]; x++) { vec3 c{(x - GRID / 2) * CELL, (y - GRID / 2) * CELL, (z - GRID / 2) * CELL}; if (boxDist({c, c + vec3(CELL)}, {L[i].a.x, L[i].a.y, L[i].a.z}) <= R + l) fn((z * GRID + y) * GRID + x, i); }
        }
    };
    each([&](int c, uint32_t) { g.offset[c + 1]++; }); for (size_t i = 1; i < g.offset.size(); i++) g.offset[i] += g.offset[i - 1];
    g.index.resize(g.offset.back()); auto at = g.offset; each([&](int c, uint32_t i) { g.index[at[c]++] = i; }); return g;
}

const vec3 BEACON{.13f, 1.f, .30f};  // green: the only colour the mothership, the lasers and the fires leave free
void Scene::gather(float t, int cut) {
    const vec3 sunDir = sun(cut);
    now_ = t; cut_ = cut; origin = hero(t).T; Camera cam = camera(t, cut); insts.clear(); protoOf.clear(); masks.clear(); refs_.clear(); bigLights.clear(); lights.clear(); vols.clear(); plumes.clear();
    auto put = [&](Kind k, size_t i, uint32_t proto, const GpuInst& g, uint8_t mask = 1) { refs_.push_back({k, uint32_t(i)}); protoOf.push_back(proto); masks.push_back(mask); insts.push_back(g); };
    struct P { float key; GpuPlume p; }; std::vector<P> pl;
    for (size_t i = 0; i < actors_.size(); i++) {
        auto& a = actors_[i]; if (t < a.born || t >= a.death) continue; Xform x = a.track.at(t); vec3 v = a.track.vel(t); float d = length(x.T - cam.pos); GpuInst g = a.gi; g.scale = a.scale; bool big = a.model >= 2 && a.model != torpedoModel_; g.p0 = big ? 17.f : 1.5f; put(K_ACTOR, i, i == 0 && inside(cut) ? openProto_ : models_[a.model].proto, g, a.mask); if (i == 0 && inside(cut)) { put(K_HEAD, 0, helmetProto_, g, a.mask); put(K_ACTOR, i, glassProto_, g, 8); auto lamp = [&](vec3 at, vec3 c, float R, float r) { lights.push_back({v4(x.point(EYE + at) - origin, R), v4(c, r), {}, v4(v, 0)}); }; lamp({0, -.24f, .62f}, vec3(.35f, .75f, 1.f) * .45f, 4, .05f); lamp({-.50f, -.12f, .62f}, vec3(1.f, .74f, .50f) * .38f, 4, .035f); lamp({.50f, .20f, -.52f}, vec3(.55f, .75f, 1.f) * .45f, 4, .035f); lamp({-.50f, .20f, -.52f}, vec3(.60f, .78f, 1.f) * .34f, 4, .035f); for (int s = -1; s <= 1; s += 2) lamp({s * .40f, -.20f, -.92f}, vec3(1.f, .55f, .22f) * .16f, 3, .05f); }
        if (a.beacon && d < 700) { lights.push_back({v4(x.point({0, 3.f, 11}) - origin, 20), v4(BEACON * 260.f, .5f), {}, v4(v, 0)}); lights.push_back({v4(x.point({0, 0, 0}) + (cam.up * 13.f + normalize(x.T - cam.pos) * 9.f) - origin, 38), v4(vec3(.72f, .88f, 1.f) * 3200.f, 2.f), {}, v4(v, 0)}); }
        bool enemy = a.team == 1; vec3 col = enemy ? vec3(1.f, .26f, .07f) : vec3(.24f, .55f, 1.f); int k = 0;
        float burn = a.mask == 2 ? smoothstep(18.1f, 20.0f, t) * (1 - smoothstep(22.6f, 24.8f, t)) : 0.f;  // the hero opens the throttle for the run-in
        for (auto& n : models_[a.model].nozzles) {
            k++; if (!big && d > 1500) break; float r = n.radius * a.scale * (1 + .22f * burn), len = r * (1 + 1.1f * burn) * (big ? 9.f : a.model == torpedoModel_ ? 34.f : 13.f) * (1 + .12f * noise1(t * 23 + k * 7.7f, uint32_t(i))); vec3 p = x.point(n.pos * a.scale) - origin; if (a.model == torpedoModel_) r *= 1.6f;
            pl.push_back({(big ? r * 6 : r * 4) / std::max(5.f, d), {v4(p, r), v4(x.Z * -len, a.mask == 2 ? 1.f : 0.f), v4(col, float(hashu(uint32_t(i), k) & 255)), v4(v, 0)}});
            if (d < 900 && !big && r > .3f) lights.push_back({v4(p - x.Z * (r * 5), 45), v4(col * (a.model == torpedoModel_ ? 500.f : 130.f), r), v4(x.Z * -(r * 3), 0), v4(v, 0)});
        }
    }
    std::sort(pl.begin(), pl.end(), [](auto& a, auto& b) { return a.key > b.key; }); for (size_t i = 0; i < std::min<size_t>(pl.size(), 96); i++) plumes.push_back(pl[i].p);
    for (size_t i = size_t(std::lower_bound(bolts_.begin(), bolts_.end(), t - 2.f, [](auto& b, float x) { return b.t0 < x; }) - bolts_.begin()); i < bolts_.size() && bolts_[i].t0 < t + .02f; i++) {
        auto& b = bolts_[i]; float age = t - b.t0; if (age > b.life || (b.only >= 0 && b.only != cut)) continue; vec3 p = b.p + b.v * age - origin; float d = length(p + origin - cam.pos); if (d > 6000) continue; GpuInst g; g.color = b.color; g.seed = uint32_t(i); g.p2 = b.r * 540 / (std::max(d, 1.f) * cam.tanHalf); g.p3 = std::max(.45f, std::min(1.f, g.p2 / .8f)); put(K_BOLT, i, boltProto_, g, 1);
        if (length(p) < 1250) { bool big = b.r > .5f; lights.push_back({v4(p, big ? 260.f : 75.f), v4(b.color * (big ? 6000.f : 60.f), b.r), v4(normalize(b.v) * (b.len * .5f), 0), v4(b.v, 0)}); if (age < .045f && age >= 0) lights.push_back({v4(b.p + b.v * .004f - origin, 40), v4(b.color * (b.lead ? 60.f : 200.f), .3f), {}, v4(b.v * .3f, 0)}); }
    }
    for (auto& b : bolts_) if (b.lead && t >= b.t0 && t < b.t0 + .045f && plumes.size() < 100) plumes.push_back({v4(b.p + actors_[0].track.vel(t) * (t - b.t0) - origin, .42f), v4(hero(t).Z * 3.4f, 1), v4(b.color, 0), {}});  // the hero's muzzle flashes
    for (int k = 0; k < 2; k++) { auto& cs = k ? wrecks_ : chunks_; for (size_t i = 0; i < cs.size(); i++) { auto& c = cs[i]; if (t < c.t0) { if (k) continue; break; } float age = t - c.t0; if (age > c.life) continue; vec3 p = c.p + c.v * (k ? t : age); float d = length(p - cam.pos); if (d > c.scale * 900) continue; GpuInst g = c.gi; g.p0 = 1.6f; g.p2 = k ? 0.f : std::exp(-age * .75f); put(K_CHUNK, i | (k ? 0x80000000u : 0), c.proto, g); } }
    float zc = cam.pos.z; if (zc > -4000) for (size_t i = 0; i < placed_.size(); i++) { if (t < placed_[i].born || t > placed_[i].death) continue; GpuInst g = placed_[i].gi; g.p0 = 13; put(K_PLACED, i, placed_[i].proto, g); }
    for (size_t i = 0; i < turrets_.size(); i++) { GpuInst g; g.color = {.13f, .13f, .145f}; g.team = 1; g.seed = uint32_t(i); g.p0 = 2.2f; put(K_TURRET, i, turretProto_, g); }

    // The running lights of the swarm are drawn over the finished picture, where no mirror can see them: for the pilot's visor they also exist as glowing shapes that only reflections meet.
    if (inside(cut)) for (size_t i = 1; i < actors_.size(); i++) if (auto& a = actors_[i]; a.beacon && t >= a.born && t < a.death && length(a.track.pos(t) - origin) < 900) for (int k = 0; k < 3; k++) { if (k != 1 && length(a.track.pos(t) - origin) > 260) continue; GpuInst g; g.color = BEACON * (.42f * beaconLevel(uint32_t(a.gi.seed))); put(K_GLINT, i * 3 + k, boltProto_, g, 4); }
    // The big guns of a cutaway, each with a work light and, for an instant, the flash at its muzzles.
    for (size_t i = 0; i < batteries_.size(); i++) {
        auto& b = batteries_[i]; if (b.only != cut) continue; Xform x = battery(b, t); vec3 v = (battery(b, t + .01f).T - battery(b, t - .01f).T) * 50.f; for (int k = 0; k < 4; k++) put(K_BATTERY, i * 8 + k, batteryProto_ + std::min(k, 2), b.gi); if (b.host < 0) put(K_BATTERY, i * 8 + 4, batteryProto_ + 3, b.gi); else if (int(i) == lead_[cut]) for (int k = 0; k < 2; k++) put(K_BATTERY, i * 8 + 5 + k, dressProto_ + k, b.gi);
        lights.push_back({v4(x.point({-9, 13, -9}) - origin, 38), v4(vec3(.66f, .84f, 1.f) * 900.f, 1.2f), {}, v4(v, 0)}); lights.push_back({v4(x.point({11, 4, -12}) - origin, 30), v4(vec3(1.f, .42f, .20f) * 300.f, .9f), {}, v4(v, 0)});
        if (b.host < 0) { lights.push_back({v4(x.point({-15, 12, 13}) - origin, 45), v4(vec3(.74f, .87f, 1.f) * 2600.f, 1.6f), {}, v4(v, 0)}); lights.push_back({v4(x.point({12, 13, -13}) - origin, 45), v4(vec3(.60f, .80f, 1.f) * 3000.f, 1.4f), {}, v4(v, 0)}); }  // no sun down in the trench
        for (int k = 0; k < 2; k++) if (float f = recoil(b, k, t); f > .25f) { Xform q = batteryPart(b, 2 + k, t); plumes.push_back({v4(q.point({0, 0, 14.2f}) - origin, 1.15f * f), v4(q.Z * (11.f * f), 1), v4({1.f, .10f, .03f}, float(i * 2 + k)), v4(v, 0)}); lights.push_back({v4(batteryPart(b, 2 + k, t).point({0, 0, 17.5f}) - origin, 90), v4(vec3(1.f, .22f, .09f) * (9000.f * f), 1.0f), {}, v4(v, 0)}); }
    }
    // Out in the open: a cool rim from behind and a low warm fill, so the ship stands clear of the black.
    if (float k = smoothstep(.5f, 1.5f, t) * (1 - smoothstep(23.4f, 24.6f, t)); k > 0 && !inside(cut)) {
        vec3 v = actors_[0].track.vel(t), away = normalize(origin - cam.pos);
        lights.push_back({v4(cam.up * 18.f + away * 24.f - cam.right * 14.f, 60), v4(vec3(.62f, .82f, 1.f) * (2500.f * k), 3.f), {}, v4(v, 0)}); lights.push_back({v4(cam.right * 24.f + cam.up * 9.f - away * 8.f, 55), v4(vec3(1.f, .80f, .60f) * (1900.f * k), 3.f), {}, v4(v, 0)});
    }
    // In the dark of the trench a rim light and a soft fill travel with the hero, short enough in reach to leave the walls alone.
    if (float k = smoothstep(23.4f, 24.6f, t) * (1 - smoothstep(34.5f, 34.9f, t)); k > 0 && !inside(cut)) {
        vec3 v = actors_[0].track.vel(t), away = normalize(origin - cam.pos);
        lights.push_back({v4(vec3(0, 11, 0) + away * 9.f, 32), v4(vec3(.66f, .84f, 1.f) * (900.f * k), 1.6f), {}, v4(v, 0)}); lights.push_back({v4(vec3(0, 7, 0) - away * 11.f + cam.right * 6.f, 30), v4(vec3(1.f, .90f, .78f) * (300.f * k * (1 + 2.2f * smoothstep(32, 32.8f, t))), 2.2f), {}, v4(v, 0)});
    }
    // Flying at the lens out of the fire: a light ahead of the nose picks the hull out of the blaze behind it.
    if (float k = smoothstep(34.75f, 35.0f, t) * (1 - smoothstep(PASS - .03f, PASS + .05f, t)); k > 0 && cut < 0) {
        vec3 v = actors_[0].track.vel(t), to = normalize(cam.pos - origin); lights.push_back({v4(to * 15.f + cam.up * 7.f - cam.right * 5.f, 40), v4(vec3(.74f, .87f, 1.f) * (9000.f * k), 1.8f), {}, v4(v, 0)});
    }
    for (auto& f : floods_) { vec3 p = f - origin; if (length(p) < 900) lights.push_back({v4(p - vec3(f.x > 0 ? 3.f : -3.f, 0, 0), 260), v4(vec3(.72f, .87f, 1.f) * (26000.f * (1 - sat((t - 32.6f) * 2))), 1.8f), {}, {}}); }

    // Fireballs, most prominent first.
    const bool hush = onCruiser(cut);
    struct V { float key; GpuVol v; }; std::vector<V> vs; struct L { float key; GpuLight l; }; std::vector<L> ls; const float vis = std::max(cam.tanHalf, .2f);
    for (auto& b : blasts_) {
        if (t < b.t0) break; if (hush && length(b.p - cam.pos) < 150) continue; float age = t - b.t0; if (age >= b.life) continue; float k = age / b.life; vec3 drag = b.v * ((1 - std::exp(-age * .5f)) / .5f), p = b.p + drag - origin; float d = length(p + origin - cam.pos), R = b.R * (.74f + .42f * (1 - std::exp(-2.2f * k))); vec3 v = b.v * std::exp(-age * .5f);
        vec3 ax = std::fabs(sunDir.y) < .9f ? normalize(cross({0, 1, 0}, sunDir)) : vec3(1, 0, 0); ax = rotateAbout(ax, sunDir, b.spin); float fr = std::pow(k, 1 / 1.6f) * 39; Nova nv = nova(t); float swept = nv.op > 0 && b.t0 < FINAL ? 1 - smoothstep(FINAL + .05f, FINAL + .7f, t) : 1; if (swept <= 0) continue;
        if (R / (d * vis) > .004f) vs.push_back({R / std::max(d, R * .5f), {v4(p, R), v4(v, fr), v4(ax, float(b.variant)), {b.heat, b.density * swept * (1 - smoothstep(.55f, 1, k)), float(b.seed & 1023) * .13f, 0}, {}}});
        float e = b.R * b.R * b.heat * (17 * std::exp(-age * 5.f / b.life) + 26 * std::exp(-age * 16)) * (.9f + .1f * noise1(t * 14, b.seed)); e = 1.5e5f * (1 - std::exp(-e / 1.5e5f)); vec3 col = mix(vec3(1.f, .46f, .15f), vec3(1.f, .78f, .52f), std::exp(-age * 6)); float dh = std::min(d, length(p)); ls.push_back({e / (dh * dh + 900), {v4(p, 45 * b.R), v4(col * e, b.R * .5f), {}, v4(v, 0)}});
    }
    std::sort(vs.begin(), vs.end(), [](auto& a, auto& b) { return a.key > b.key; }); for (size_t i = 0; i < std::min<size_t>(vs.size(), 80); i++) vols.push_back(vs[i].v);
    vec3 core = vec3(0, 0, 8530) - origin; float surge = 1 + .5f * sat((t - 32.5f) * 3) + .08f * noise1(t * 9, 4); ls.push_back({1e9f, {v4(core - vec3(0, 0, 40), 5000), v4(vec3(1.f, .50f, .16f) * (120000.f * surge), 40), {}, {}}});
    Nova nv = nova(t); if (nv.R > 0) { float e = 5.0e8f * nv.op * (1 - .72f * smoothstep(FINAL + .6f, FINAL + 3.2f, t)) + 2.2e8f * std::exp(-std::max(0.f, t - FINAL - 1) * .8f); ls.push_back({4e9f, {v4(nv.c - origin, 60000), v4(vec3(1.f, .78f, .52f) * e, nv.R * .6f), {}, {}}}); }
    std::sort(ls.begin(), ls.end(), [](auto& a, auto& b) { return a.key > b.key; }); for (size_t i = 0; i < std::min<size_t>(ls.size(), 40); i++) bigLights.push_back(ls[i].l);
    // Smoke is lit by the fire next to it as well as by the sun: each cloud gets the one light that reaches it strongest, other than its own.
    for (auto& v : vols) { vec3 c{v.a.x, v.a.y, v.a.z}; float best = .08f; for (auto& l : bigLights) { vec3 q{l.a.x, l.a.y, l.a.z}; float d2 = dot(q - c, q - c), R = v.a.w; if (d2 < R * R * .02f) continue; float e = std::max({l.b.x, l.b.y, l.b.z}) / (d2 + l.b.w * l.b.w + R * R * .25f); if (e > best) { best = e; v.e = v4(q, 11.f * (1 - std::exp(-e / 11.f))); } } }
    launchLights(cut);
    globals = {v4(sunDir, t), v4(sunColor * (inside(cut) ? .69f : 1.f), std::cos(.0062f)), v4(planetDir * planetDist, 1), v4(normalize({.25f, .93f, .28f}), t * .002f), uint32_t(bigLights.size()), uint32_t(vols.size()), uint32_t(plumes.size()), 0, v4(planetSun, 0), {aperture(cut), focus(t, cut), inside(cut) ? 1.f : 0.f, 0}, v4(nv.c - origin, nv.R), {nv.op, nv.ring, nv.gain, t}, v4(ringUp_, 13 + .0068f * nv.ring)};
}

float Scene::focus(float t) const { float s = 0; for (int i = 0; i < 9; i++) { float q = std::max(0.f, t - i * .05f); s += length(hero(q).T - camera(q).pos); } return mix(s / 9, 1300.f, smoothstep(PASS - .12f, PASS + .15f, t)); }

void Scene::transforms(float t, float (*out)[12]) const {
    Camera cam = camera(t, cut_); float pix = cam.tanHalf / 540;
    for (size_t i = 0; i < refs_.size(); i++) {
        auto r = refs_[i]; Xform x;
        switch (r.kind) {
        case K_ACTOR: { auto& a = actors_[r.i]; x = a.track.at(t); x.X *= a.scale; x.Y *= a.scale; x.Z *= a.scale; break; }
        case K_BOLT: { auto& b = bolts_[r.i]; vec3 p = b.p + b.v * std::max(0.f, t - b.t0);
            // Within the shutter a laser streaks along its own length only: the sideways smear from the camera's own speed is cancelled.
            { vec3 vh = actors_[0].track.vel(now_), ax = normalize(b.v), rel = b.v - vh; p = p - (rel - ax * dot(rel, ax)) * (t - now_); } float w = std::max(b.r, length(p - cam.pos) * pix * .8f), grow = sat((t - b.t0) * 30 + .05f); x = frame(p, b.v, {.1f, 1, .2f}); x.X *= w; x.Y *= w; x.Z *= b.len * .5f * grow; break; }
        case K_CHUNK: { bool k = r.i >> 31; auto& c = (k ? wrecks_ : chunks_)[r.i & 0x7fffffff]; float age = k ? t : t - c.t0, s = c.scale * (k ? 1.f : 1 - smoothstep(c.life - 1.2f, c.life, age)); s = std::max(s, 1e-3f); vec3 u = std::fabs(c.axis.y) < .9f ? vec3(0, 1, 0) : vec3(1, 0, 0), f = normalize(cross(u, c.axis)); x.Z = rotateAbout(f, c.axis, c.w * age); x.Y = c.axis; x.X = cross(x.Y, x.Z); x.X *= s; x.Y *= s; x.Z *= s; x.T = c.p + c.v * age; break; }
        case K_HEAD: x = head(t); break;
        case K_BATTERY: x = batteryPart(batteries_[r.i / 8], r.i & 7, t); break;
        case K_GLINT: { auto& a = actors_[r.i / 3]; Xform q = a.track.at(t); int k = int(r.i % 3) - 1; float w = std::max(.30f, length(q.T - origin) * (k ? .0028f : .0050f)) * (a.doomed ? 1.f : .02f + .98f * smoothstep(0, .40f, a.death - t)); x = frame(q.point({5.f * k, .3f, k ? 0.f : 5.f}), a.track.vel(now_) - actors_[0].track.vel(now_), {.1f, 1, .2f}); x.X *= w; x.Y *= w; x.Z *= w * 4; break; }
        case K_PLACED: x = drift(placed_[r.i].piece, placed_[r.i].x, t); break;
        case K_TURRET: { auto& q = turrets_[r.i]; x = drift(pieceOf(q.p), frame(q.p, turretAim(q, std::min(t, 35.f)), q.up), t); break; }
        }
        x.T = x.T - origin; float* o = out[i]; for (int k = 0; k < 3; k++) { o[k * 4] = x.X[k]; o[k * 4 + 1] = x.Y[k]; o[k * 4 + 2] = x.Z[k]; o[k * 4 + 3] = x.T[k]; }
    }
}

void Scene::sparks(float t, float shutter, std::vector<Spark>& out, int cut) const {
    Camera cam = camera(t, cut); float a0 = t - shutter / 2, a1 = t + shutter / 2; auto rd = [](Rng& r) { vec3 d{r.range(-1, 1), r.range(-1, 1), r.range(-1, 1)}; return normalize(d); };
    const vec3 WHITE{1.f, .86f, .62f}, AMBER{1.f, .50f, .14f}, RED{1.f, .20f, .035f}; auto cool = [&](float c) { return c < .35f ? mix(WHITE, AMBER, c / .35f) : mix(AMBER, RED, sat((c - .35f) / .5f)); };
    const bool hush = onCruiser(cut);
    for (auto& b : blasts_) {
        if (t < b.t0) break; if (hush && length(b.p - cam.pos) < 150) continue; float age = t - b.t0, len = std::min(b.life, 3.2f); if (age > len || !b.sparks) continue; float d = length(b.p - cam.pos); if (d > b.R * 55) continue; float near = sat(b.R * 14 / d); Rng r(b.seed);
        auto where = [&](vec3 dir, float sp, float k, float x) { float g = std::max(0.f, x - b.t0); return b.p + b.v * g + dir * (sp * (1 - std::exp(-k * g)) / k); };
        // Embers: a dense spray of small ones.
        for (int i = 0, n = int(b.sparks * 1.0f * near); i < n; i++) { vec3 dir = rd(r); float sp = b.R * (.6f + 4.2f * r.f() * r.f()), life = len * r.range(.2f, .95f), sz = .35f + 1.1f * std::pow(r.f(), 3.f), k = r.range(.8f, 1.9f), ph = r.range(0, 40); if (age > life) continue; float c = age / life; out.push_back({where(dir, sp, k, a0), where(dir, sp, k, a1), cool(c) * (17.f * (1 - c) * (1 - c) * (.65f + .5f * noise1(t * 21 + ph, b.seed))), sz * std::sqrt(b.R / 45)}); }
        if (b.sparks < 20) continue;
        // Streamers: big burning pieces thrown far out in uneven sheaves, dragging tails and shedding sparks.
        vec3 fan[5]; for (auto& f : fan) f = rd(r); int m = int(std::min(34.f, 3 + b.sparks * .09f) * std::min(1.f, near * 1.3f));
        for (int i = 0; i < m; i++) {
            vec3 dir = normalize(r.chance(.62f) ? fan[r.below(5)] + rd(r) * r.range(.12f, .55f) : rd(r)); float sp = b.R * r.range(2.2f, 7.5f), life = std::min(len, r.range(.55f, 2.3f)), k = r.range(.9f, 2.0f), sz = (1.1f + 2.6f * std::pow(r.f(), 3.f)) * std::pow(b.R / 45, .6f), tail = r.range(.05f, .15f); uint32_t kid = r.u(); if (age > life * 1.5f) continue;
            float c = age / life; if (c < 1) out.push_back({where(dir, sp, k, a0 - tail * sat(age * 6)), where(dir, sp, k, a1), cool(c * .85f) * (30.f * std::pow(1 - c, 1.3f) * (.75f + .35f * noise1(t * 17 + i, b.seed))), sz, 7.f, true});
            if (near < .35f) continue; Rng q(kid); for (int j = 0; j < 4; j++) { float born = life * q.range(.04f, .8f), l2 = q.range(.18f, .6f), g = age - born; vec3 side = rd(q) * (b.R * q.range(.15f, .75f)); if (g < 0 || g > l2) continue; vec3 p0 = where(dir, sp, k, b.t0 + born), vel = b.v + dir * (sp * std::exp(-k * born) * .45f) + side; auto at = [&](float x) { return p0 + vel * std::max(0.f, x - b.t0 - born); }; float e = g / l2; out.push_back({at(a0 - .012f), at(a1), cool(.25f + .75f * e) * (15.f * (1 - e) * (1 - e)), sz * .30f}); }
        }
    }
    for (auto& a : actors_) if (a.beacon && t >= a.born && t < a.death) {  // the swarm's running lights: a small lamp on the nose and a fainter one on each wing, smeared only by real movement
        Xform x0 = a.track.at(a0), x1 = a.track.at(a1); float in = smoothstep(0, .25f, t - a.born) * (a.doomed ? 1.f : smoothstep(0, .40f, a.death - t)), d = length(x1.T - cam.pos), far = mix(1.f, .85f, smoothstep(250, 900, d)); in *= beaconLevel(uint32_t(a.gi.seed));
        out.push_back({x0.point({0, 0, 6.5f}), x1.point({0, 0, 6.5f}), BEACON * (15.f * in * far), 9.f, 8.f, false, true});
        if (d < 380) for (float s : {-1.f, 1.f}) out.push_back({x0.point({5.f * s, .4f, 1}), x1.point({5.f * s, .4f, 1}), BEACON * (5.f * in * (1 - smoothstep(180, 380, d))), 4.f, 5.f, false, true});
    }
    for (auto& a : actors_) if (a.model < 2 && t >= a.born && t < a.death && a.mask != 2) {  // distant engines
        Xform x = a.track.at(t); float d = length(x.T - cam.pos); if (d < 260 || d > 5500) continue; vec3 col = a.team ? vec3(1.f, .30f, .09f) : vec3(.30f, .60f, 1.f); out.push_back({x.point({0, 0, -5}), x.point({0, 0, -5.f - 13}), col * (9.f * smoothstep(260, 420, d)), 1.5f});
    }
}

Nova Scene::nova(float t) const {
    Nova n; n.c = {0, 0, 8530}; float q = t - FINAL; if (q <= 0) return n; n.R = (560 * (1 - std::exp(-q * 3.4f)) + 34 * q) * (1 - .80f * smoothstep(1.7f, 4.4f, q)); n.op = 1 - .25f * smoothstep(4.4f, 6.f, q);
    float s = std::max(0.f, q - .30f); n.ring = 1240 * s; n.gain = sat(s * 5) * std::exp(-std::max(0.f, q - 3.2f) * .9f); return n;
}
int Scene::pieceOf(vec3 p) { float z = p.z - 8400; if (std::fabs(p.x) < 100 || (z > 30 && std::fabs(p.x) < 160)) return z > SPINE_CUT ? 9 : z > -60 ? 8 : (p.x < 0 ? 0 : 4) + (z < SHELL_CUTS[0] ? 0 : z < SHELL_CUTS[1] ? 1 : 2); return (p.x < 0 ? 0 : 4) + (z < SHELL_CUTS[0] ? 0 : z < SHELL_CUTS[1] ? 1 : z < SHELL_CUTS[2] ? 2 : 3); }
Xform Scene::drift(int i, const Xform& x, float t) const {  // a slow, heavy start; the reactor adds a second shove
    if (i < 0 || pieces_.empty()) return x; auto& q = pieces_[i]; float a = t - q.t0; if (a <= 0) return x; float b = std::max(0.f, t - FINAL - .1f), e = a * a / (a + 2.0f), e2 = b * b / (b + .7f), ang = q.w * e + q.w2 * e2; Xform o;
    o.X = rotateAbout(x.X, q.axis, ang); o.Y = rotateAbout(x.Y, q.axis, ang); o.Z = rotateAbout(x.Z, q.axis, ang); o.T = q.pivot + rotateAbout(x.T - q.pivot, q.axis, ang) + q.v * e + q.v2 * e2; return o;
}
