#include "post.h"
#include <atomic>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <thread>
#ifdef HAVE_OIDN
#include <OpenImageDenoise/oidn.hpp>
#endif

namespace {
using Img = std::vector<vec3>;
void rows(int h, const std::function<void(int)>& f) {
    std::atomic<int> next{0}; int T = std::max(1, int(std::thread::hardware_concurrency()) / 2); std::vector<std::thread> th;
    for (int i = 0; i < T; i++) th.emplace_back([&] { for (int y; (y = next.fetch_add(8)) < h;) for (int k = y; k < std::min(h, y + 8); k++) f(k); });
    for (auto& t : th) t.join();
}
struct Level { int w, h; Img p; vec3 at(int x, int y) const { return p[clampi(y, h) * w + clampi(x, w)]; } static int clampi(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }
    vec3 lin(float x, float y) const { float fx = std::floor(x), fy = std::floor(y); int i = int(fx), j = int(fy); fx = x - fx; fy = y - fy; return mix(mix(at(i, j), at(i + 1, j), fx), mix(at(i, j + 1), at(i + 1, j + 1), fx), fy); } };

struct Proj { const Camera& c; int w, h; bool operator()(vec3 p, vec3& o) const { vec3 d = p - c.pos; float z = dot(d, c.fwd); if (z < .25f) return false; float k = 1 / (z * c.tanHalf), a = float(w) / h; o = {(dot(d, c.right) * k / a * .5f + .5f) * w, (.5f - dot(d, c.up) * k * .5f) * h, z}; return true; } };

float through(const float* veil, float z) {  // share of light that gets past the smoke in front of distance z; slices as in space.glsl
    float x = clampf(std::log2(std::max(z, 1.f) / 24.f) / .6f, 0, float(GBuffer::VEIL)), s = 0; for (int k = 0; k < GBuffer::VEIL && x > k; k++) s += veil[k] * std::min(1.f, x - k); s = sat(1 - s); return s * s;  // squared: lamps are so bright that even thin smoke would leave them glowing
}
void streak(Img& im, const std::vector<float>& depth, int w, int h, vec3 a, vec3 b, float width, vec3 col, bool comet = false, const std::vector<float>* veil = nullptr, bool lamp = false) {  // soft-edged line, depth tested
    float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy); if (len > (comet ? 2600 : 1600) * std::max(1.f, h / 1080.f)) return; if (len < 1) { dx = 0; dy = 1; len = 1; }
    float r = std::max(width * .5f, .5f), en = std::min(1.f, width); int x0 = std::max(0, int(std::min(a.x, a.x + dx) - r - 1)), x1 = std::min(w - 1, int(std::max(a.x, a.x + dx) + r + 1)), y0 = std::max(0, int(std::min(a.y, a.y + dy) - r - 1)), y1 = std::min(h - 1, int(std::max(a.y, a.y + dy) + r + 1));
    float ux = dx / len, uy = dy / len; if (x0 > x1 || y0 > y1) return; bool steep = std::fabs(uy) > std::fabs(ux);
    int m0 = steep ? y0 : x0, m1 = steep ? y1 : x1;
    for (int m = m0; m <= m1; m++) {
        float along = steep ? (m + .5f - a.y) / uy : (m + .5f - a.x) / ux; along = clampf(along, 0, len); float c = steep ? a.x + ux * along : a.y + uy * along, sp = (r + 1) / std::max(.5f, steep ? std::fabs(uy) : std::fabs(ux));
        for (int q = std::max(steep ? x0 : y0, int(c - sp)); q <= std::min(steep ? x1 : y1, int(c + sp)); q++) {
            float px = (steep ? q : m) + .5f - a.x, py = (steep ? m : q) + .5f - a.y, u = clampf(px * ux + py * uy, 0, len), d = std::sqrt((px - ux * u) * (px - ux * u) + (py - uy * u) * (py - uy * u)); float e = u / len; float rr = comet ? std::max(.5f, r * (.12f + .88f * e)) : r, k = sat(rr + .5f - d) * en; if (k <= 0) continue;
            int i = (steep ? m : q) * w + (steep ? q : m); float z = mix(a.z, b.z, u / len); if (z > depth[i]) continue; if (veil && (k *= through(&(*veil)[size_t(i) * GBuffer::VEIL], z)) < .004f) continue; if (lamp) { float c = d / (rr + .5f), soft = std::exp(-4.5f * c * c) * (1 - c * c), core = soft * soft * soft; k *= mix(1.f, 1.25f * smoothstep(0, .42f, std::min(e, 1 - e)), sat((len - 4) / 20)); im[i] += (col * soft + vec3(.75f, 1.f, .82f) * (col.y * .8f * core * smoothstep(1.2f, 4.f, width))) * k; } else if (comet) { float c = 1 - d / (rr + .5f); im[i] += (col * (e * e * (.35f + .9f * c)) + vec3(1.f, .9f, .75f) * (col.x * .5f * std::pow(e, 6.f) * c * c)) * k; } else im[i] += col * (k * (.35f + 2.6f * e * (1 - e)));
        }
    }
}
vec3 aces(vec3 c) {  // Hill's fitted RRT+ODT
    vec3 v{.59719f * c.x + .35458f * c.y + .04823f * c.z, .07600f * c.x + .90834f * c.y + .01566f * c.z, .02840f * c.x + .13383f * c.y + .83777f * c.z};
    auto f = [](float x) { return (x * (x + .0245786f) - .000090537f) / (x * (.983729f * x + .4329510f) + .238081f); }; v = {f(v.x), f(v.y), f(v.z)};
    return {sat(1.60475f * v.x - .53108f * v.y - .07367f * v.z), sat(-.10208f * v.x + 1.10813f * v.y - .00605f * v.z), sat(-.00327f * v.x - .07276f * v.y + 1.07602f * v.z)};
}
}  // namespace

struct Post::Impl {
    int w, h; bool dn; std::string name = "off";
#ifdef HAVE_OIDN
    oidn::DeviceRef dev; oidn::FilterRef flt; oidn::BufferRef bc, ba, bn;
#endif
    std::vector<float> dirt; int dw = 0, dh = 0;  // smudges and dust on the front element, quarter size
};
Post::Post(int w, int h, bool denoise, bool gpuDenoise) : p(new Impl{w, h, denoise}) {
#ifdef HAVE_OIDN
    if (denoise) {
        for (auto ty : {oidn::DeviceType::HIP, oidn::DeviceType::CPU}) { if (ty == oidn::DeviceType::HIP && !gpuDenoise) continue; p->dev = oidn::newDevice(ty); if (!p->dev) continue; p->dev.commit(); const char* m = nullptr; if (p->dev.getError(m) == oidn::Error::None) { p->name = ty == oidn::DeviceType::HIP ? "Open Image Denoise (GPU)" : "Open Image Denoise (CPU)"; break; } std::printf("denoiser: %s\n", m ? m : "?"); p->dev = nullptr; }
        if (!p->dev) throw std::runtime_error("Open Image Denoise could not start on any device");
        size_t n = size_t(w) * h * 12; p->bc = p->dev.newBuffer(n); p->ba = p->dev.newBuffer(n); p->bn = p->dev.newBuffer(n); p->flt = p->dev.newFilter("RT"); p->flt.setImage("color", p->bc, oidn::Format::Float3, w, h); p->flt.setImage("albedo", p->ba, oidn::Format::Float3, w, h); p->flt.setImage("normal", p->bn, oidn::Format::Float3, w, h); p->flt.setImage("output", p->bc, oidn::Format::Float3, w, h); p->flt.set("hdr", true); p->flt.commit();
        const char* m; if (p->dev.getError(m) != oidn::Error::None) throw std::runtime_error(std::string("denoiser: ") + m);
    }
#endif
}
Post::~Post() = default;
std::string Post::denoiser() const { return p->name; }

void Post::run(const Scene& s, GBuffer& g, float t, float shutter, uint32_t frame, float exposure, std::vector<uint8_t>& rgb, int cut, std::vector<uint16_t>* deep) {
    const int w = p->w, h = p->h, N = w * h; if (deep) deep->resize(size_t(N) * 3);
#ifdef HAVE_OIDN
    if (p->dn) { size_t n = size_t(N) * 12; p->bc.write(0, n, g.color.data()); p->ba.write(0, n, g.albedo.data()); p->bn.write(0, n, g.normal.data()); p->flt.execute(); const char* m; if (p->dev.getError(m) != oidn::Error::None) throw std::runtime_error(std::string("denoiser: ") + m); p->bc.read(0, n, g.color.data()); }
#endif
    const int up = std::max(0, int(std::lround(std::log2(h / 1080.f))));  // glows are built from coarser levels at 4K, so they cover the same share of the picture
    std::vector<Level> L(1); L[0] = {w, h, Img(N)}; std::memcpy(L[0].p.data(), g.color.data(), size_t(N) * 12);
    auto pyramid = [&] {
        L.resize(1); while (L.back().w > 12 && L.back().h > 12 && L.size() < size_t(8 + up)) {
            const Level& a = L.back(); Level b{a.w / 2, a.h / 2, Img(size_t(a.w / 2) * (a.h / 2))};
            rows(b.h, [&](int y) { for (int x = 0; x < b.w; x++) { vec3 c{}; float wt = 0; static const float K[4] = {1, 3, 3, 1}; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { vec3 q = a.at(2 * x - 1 + i, 2 * y - 1 + j); float k = K[i] * K[j]; if (&a == &L[0]) k /= 1 + std::max({q.x, q.y, q.z}) * .04f; c += q * k; wt += k; } b.p[y * b.w + x] = c / wt; } });
            L.push_back(std::move(b));
        }
    };
    pyramid();
    float px = h / 1080.f; Img& im = L[0].p; Camera c0 = s.camera(t - shutter / 2, cut), c1 = s.camera(t + shutter / 2, cut), cm = s.camera(t, cut); const bool in = s.inside(cut); const float lens = s.aperture(cut); Proj P0{c0, w, h}, P1{c1, w, h};
    // Out-of-focus width in pixels at distance z, matching the lens in the path tracer.
    const float foc = s.focus(t, cut); auto coc = [&](float z) { return std::min(26 * px, 2 * lens * std::fabs(1 / std::max(z, .5f) - 1 / foc) * h / (2 * cm.tanHalf)); };
    // Stars: drawn after denoising so they stay pin sharp, and trailed by the camera's rotation.
    {
        std::vector<float> gate(N); for (int i = 0; i < N; i++) gate[i] = g.open[i] > .02f ? 1e9f : -1.f; Img sky(N); Rng r(77);
        for (int i = 0; i < 26000; i++) {
            vec3 d; do d = {r.range(-1, 1), r.range(-1, 1), r.range(-1, 1)}; while (dot(d, d) > 1 || dot(d, d) < .01f); d = normalize(d); vec3 ax = normalize({.35f, .80f, -.48f}); float bd = dot(d, ax), u = r.f(), tint = r.f(), keep = r.f(); if (keep > .30f + .70f * std::exp(-bd * bd * 9)) continue;
            vec3 a, b; if (!P0(c0.pos + d * 1e4f, a) || !P1(c1.pos + d * 1e4f, b)) continue; float mag = .05f / std::pow(u + .004f, .85f), len = length(vec2{b.x - a.x, b.y - a.y}) / px; { float k = std::min(.4f, 9.f / std::max(len, 1.f)) * .5f; vec3 m = (a + b) * .5f, e = (b - a) * k; a = m - e; b = m + e; }  /* a short smear, or a fast pan turns them into rain */ a.z = b.z = 1; vec3 col = tint < .3f ? vec3(1.f, .80f, .60f) : tint < .75f ? vec3(1.f, .97f, .93f) : vec3(.68f, .82f, 1.f);
            float w0 = (1.0f + .55f * std::min(1.5f, mag)) * px, w1 = w0 + coc(1e5f) * .7f; streak(sky, gate, w, h, a, b, w1, col * (std::min(mag, 5.f) * 1.7f / (1 + len * .16f) * std::pow(w0 / w1, 1.5f)));
        }
        rows(h, [&](int y) { for (int x = 0; x < w; x++) { int i = y * w + x; im[i] += sky[i] * g.open[i]; } });
    }
    std::vector<Spark> sp; s.sparks(t, shutter, sp, cut);
    for (auto& q : sp) { vec3 a, b; if (!P0(q.a, a) || !P1(q.b, b) || (in && a.z < 6)) continue; float len = length(vec2{b.x - a.x, b.y - a.y}) / px; float w0 = clampf(h * .07f * q.size / (a.z * c0.tanHalf), .85f * px, q.cap * px), w1 = w0 + coc(a.z) * .8f, dim = q.lamp ? mix(.30f, 1.f, std::min(1.f, h * .07f * q.size / (a.z * c0.tanHalf) / w0)) * 1.4f / std::sqrt(1 + .10f * len) * (1 + .11f * len) / (1 + .02f * len) : q.comet ? 1.f : mix(.35f, 1.f, std::min(1.f, h * .07f * q.size / (a.z * c0.tanHalf) / w0)); streak(im, g.depth, w, h, a, b, w1, q.color * (dim * std::pow(w0 / w1, 1.35f) * 2.0f / (1.4f + std::sqrt(len) * (q.comet ? .16f : .45f))), q.comet, &g.veil, q.lamp); }
    pyramid();
    // What the glass does with bright light, taken before the bloom is built: horizontal streaks, mirrored ghosts, and the red halo of film.
    auto hot = [&](const Level& a, float thr, float cap) { Level o{a.w, a.h, Img(a.p.size())}; for (size_t i = 0; i < a.p.size(); i++) { vec3 c = a.p[i]; float m = std::max({c.x, c.y, c.z}), k = std::max(0.f, m - thr); o.p[i] = m > 0 ? c * (std::min(k, cap) / m) : vec3(0); } return o; };
    Level edge = L[1], st = hot(L[2 + up], 7.f, 22), gh = hot(L[std::min<size_t>(4 + up, L.size() - 1)], 2.4f, 12), hal = hot(L[2 + up], 1.4f, 9), hal2 = hot(L[3 + up], 1.4f, 9); const float s2 = .25f / (1 << up), s3 = s2 * .5f;
    { float a1 = std::pow(.5f, 1 / (st.w * .022f)), a2 = std::pow(.5f, 1 / (st.w * .008f)); rows(st.h, [&](int y) { vec3* q = &st.p[size_t(y) * st.w]; std::vector<vec3> o(st.w); for (int dir = 0; dir < 2; dir++) { vec3 s1{}, s2{}; for (int i = 0; i < st.w; i++) { int x = dir ? st.w - 1 - i : i; s1 = s1 * a1 + q[x] * (1 - a1); s2 = s2 * a2 + q[x] * (1 - a2); o[x] += s1 * .7f + s2 * .3f; } } for (int x = 0; x < st.w; x++) q[x] = o[x]; }); }
    if (p->dirt.empty()) {
        p->dw = w / 4; p->dh = h / 4; p->dirt.assign(size_t(p->dw) * p->dh, .10f); Rng r(4711); auto disc = [&](float cx, float cy, float R, float v, float ring) { for (int y = std::max(0, int(cy - R)); y < std::min(p->dh, int(cy + R + 1)); y++) for (int x = std::max(0, int(cx - R)); x < std::min(p->dw, int(cx + R + 1)); x++) { float q = std::sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy)) / R; if (q < 1) p->dirt[size_t(y) * p->dw + x] += v * ((1 - ring) * (1 - q * q) + ring * smoothstep(.55f, .92f, q) * (1 - smoothstep(.94f, 1, q))); } };
        float H = float(p->dh); for (int i = 0; i < 260; i++) disc(r.f() * p->dw, r.f() * H, H * r.range(.004f, .022f), r.range(.1f, .6f), r.f() * .7f); for (int i = 0; i < 26; i++) disc(r.f() * p->dw, r.f() * H, H * r.range(.05f, .20f), r.range(.05f, .22f), .3f);
        for (int i = 0; i < 9; i++) { float x = r.f() * p->dw, y = r.f() * H, a = r.range(0, 2 * PI), b = r.range(-.02f, .02f); for (int k = 0; k < 90; k++) { disc(x, y, H * .006f, .05f, 0); x += std::cos(a) * H * .004f; y += std::sin(a) * H * .004f; a += b; } }
    }
    Level dirt{p->dw, p->dh, {}}; auto dirtAt = [&](float x, float y) { return p->dirt[size_t(std::clamp(int(y), 0, p->dh - 1)) * p->dw + std::clamp(int(x), 0, p->dw - 1)]; };
    for (int k = int(L.size()) - 2; k >= 1; k--) { Level& a = L[k]; const Level& b = L[k + 1]; rows(a.h, [&](int y) { for (int x = 0; x < a.w; x++) { vec3 q = b.lin(x * .5f - .25f, y * .5f - .25f); a.p[y * a.w + x] = k <= up ? q : a.p[y * a.w + x] * .55f + q * .62f; } }); }
    // Sun flare: a wide glow and a few ghosts, dimmed when something covers the sun.
    vec3 sunPx; float flare = 0; if (P0(cm.pos + vec3(s.globals.sunDir.x, s.globals.sunDir.y, s.globals.sunDir.z) * 1e4f, sunPx)) { int vis = 0, tot = 0; for (int y = -6; y <= 6; y += 2) for (int x = -6; x <= 6; x += 2) { int X = int(sunPx.x + x * px), Y = int(sunPx.y + y * px); tot++; if (X >= 0 && Y >= 0 && X < w && Y < h && g.open[Y * w + X] > .5f) vis++; } flare = float(vis) / tot; }
    float burst = s.flash(t), fade = s.fade(t); exposure *= .62f;
    { float after = 0; for (int i = 1; i <= 10; i++) after += s.flash(std::max(0.f, t - .05f * i)) * .1f; exposure /= 1 + .55f * std::min(after, 1.5f); }  // the iris closes after a flash and opens again
    // Shooting straight into the reactor: the whole lens fills with light, warm at the edges, with rays, streaks, ghosts and a halo.
    Nova nv = s.nova(t); vec3 np{}; float glow = 0, nr = 0; if (nv.R > 0 && P0(nv.c, np)) { nr = nv.R / (np.z * cm.tanHalf) * .5f; glow = nv.op * smoothstep(0, .14f, nr) + .25f * nv.gain * (1 - nv.op); if (in) { int vis = 0; for (int j = 0; j < 9; j++) for (int i = 0; i < 9; i++) { int x = int(np.x + (i - 4) * .25f * nr * h), y = int(np.y + (j - 4) * .25f * nr * h); vis += x >= 0 && y >= 0 && x < w && y < h && g.depth[size_t(y) * w + x] > 3; } glow *= std::sqrt(vis / 81.f); } }  // hidden behind the pilot, it glares less
    const float nt = t; Level near{w / 4, h / 4, {}};  // the cockpit itself, softened: it stands in front of the glare
    if (in && glow > 0) { near.p.resize(size_t(near.w) * near.h); rows(near.h, [&](int y) { for (int x = 0; x < near.w; x++) { float k = 0; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) k += g.depth[size_t(y * 4 + j) * w + x * 4 + i] < 6; near.p[size_t(y) * near.w + x] = vec3(k / 16); } }); }
    exposure *= 1 + .012f * noise1(frame * .9f, 61); const float wx = noise1(frame * .31f, 62) * .8f * px, wy = noise1(frame * .37f, 63) * .9f * px;  // film moving in the gate
    const float asp = float(w) / h, KD = .055f, RM = (asp * asp + 1) * .25f;
    rgb.resize(size_t(N) * 3); const Level& B = L[1]; const Level& S = L[0];
    rows(h, [&](int y) {
        for (int x = 0; x < w; x++) {
            float u = (x + .5f) / w - .5f, v = (y + .5f) / h - .5f, r2 = u * u + v * v * .6f, ca = .0034f * r2; vec3 c;
            float rr = u * u * asp * asp + v * v, kd = (1 + KD * rr) / (1 + KD * RM), X = (u * kd + .5f) * w - .5f + wx, Y = (v * kd + .5f) * h - .5f + wy, un = u * kd, vn = v * kd;  // slight barrel distortion
            c.x = S.lin(X + u * w * ca * 2, Y + v * h * ca * 2).x; c.y = S.lin(X, Y).y; c.z = S.lin(X - u * w * ca * 2, Y - v * h * ca * 2).z; c = mix(c, edge.lin(X * .5f - .25f, Y * .5f - .25f), .28f * smoothstep(.16f, .42f, r2));
            vec3 bl = B.lin(X * .5f - .25f, Y * .5f - .25f); c = c * .90f + bl * .135f;
            { vec3 sk = st.lin((X + .5f) * s2 - .5f, (Y + .5f) * s2 - .5f); float e = dot(sk, {.3f, .5f, .2f}), hi = std::max({sk.x, sk.y, sk.z, 1e-6f}), lo = std::min({sk.x, sk.y, sk.z}); c += mix(vec3(.16f, .42f, 1.f), sk / hi, .85f * smoothstep(.45f, .80f, 1 - lo / hi) * (sk.z < hi)) * (e * .10f) + sk * .022f; }  // blue, as anamorphic glass does, but a red or green light keeps its own colour
            { vec3 a = hal.lin((X + .5f) * s2 - .5f, (Y + .5f) * s2 - .5f), b = hal2.lin((X + .5f) * s3 - .5f, (Y + .5f) * s3 - .5f); c += vec3(1.f, .30f, .09f) * (dot(a, {.4f, .5f, .1f}) * .030f + dot(b, {.4f, .5f, .1f}) * .045f); }
            { static const float KS[] = {-.55f, -1.35f, .42f, -2.2f}; static const vec3 KT[] = {{.45f, .75f, 1.f}, {1.f, .55f, .30f}, {.40f, .62f, 1.f}, {.70f, .45f, 1.f}}; for (int k = 0; k < 4; k++) { float gu = un * KS[k], gv = vn * KS[k]; if (std::fabs(gu) > .5f || std::fabs(gv) > .5f) continue; float e = 1 - smoothstep(.12f, .5f, std::max(std::fabs(gu), std::fabs(gv))); c += gh.lin((gu + .5f) * gh.w - .5f, (gv + .5f) * gh.h - .5f) * KT[k] * (e * .007f); } }
            c += bl * (dirtAt((u + .5f) * p->dw, (v + .5f) * p->dh) * .032f);
            if (flare > 0) { float dx = (x - sunPx.x) / h, dy = (y - sunPx.y) / h, r = std::sqrt(dx * dx + dy * dy); c += vec3(1.f, .86f, .68f) * (flare * (.05f / (r + .02f) * std::exp(-r * 3.2f) + .5f * std::exp(-std::fabs(dy) * 260) * std::exp(-std::fabs(dx) * 3.f))); for (int k = 0; k < 4; k++) { float q = -.35f - .42f * k, gx = (x - w * .5f - (sunPx.x - w * .5f) * q) / h, gy = (y - h * .5f - (sunPx.y - h * .5f) * q) / h, gr = .035f + .03f * ((k * 7) % 3); c += (k & 1 ? vec3(.25f, .6f, 1.f) : vec3(1.f, .55f, .25f)) * (flare * .035f * (1 - smoothstep(gr * .86f, gr, std::sqrt(gx * gx + gy * gy)))); } }
            if (const float all = glow; all > 0) {
                const float glow = in ? all * mix(1.f, .16f, near.lin((X + .5f) * .25f - .5f, (Y + .5f) * .25f - .5f).x) : all;
                float dx = (x - np.x) / h, dy = (y - np.y) / h, q = std::sqrt(dx * dx + dy * dy), e = std::max(0.f, q - nr), rim = .60f + .40f * smoothstep(nr * .80f, nr * 1.06f, q), in = near.p.empty() ? rim : 1.f, an = std::atan2(dy, dx), ray = 1 + .55f * noise1(an * 9 + 40, 311) + .35f * noise1(an * 27 + 90 + nt * .6f, 312);
                c += (vec3(1.f, .50f, .16f) * (1.5f * std::exp(-e * 6.5f) * ray) + vec3(1.f, .36f, .10f) * (.46f * std::exp(-e * 2.0f) * (.7f + .3f * ray)) + vec3(1.f, .60f, .32f) * .045f) * (glow * in);
                c += (vec3(1.f, .70f, .36f) * (1.05f * std::exp(-std::fabs(dy) * 85)) + vec3(1.f, .52f, .20f) * (.30f * std::exp(-std::fabs(dy) * 16) + .14f * std::exp(-std::fabs(dy - .19f) * 90)) + vec3(.45f, .42f, 1.f) * (.16f * std::exp(-std::fabs(dy + .11f + dx * .16f) * 110) * smoothstep(.1f, .5f, std::fabs(dx)))) * (glow * in * std::exp(-std::fabs(dx) * 1.25f));
                for (int k = 0; k < 3; k++) { float hr = (e - .30f - .012f * k) / .016f; c[k] += glow * .09f * std::exp(-hr * hr) * (.6f + .4f * ray); }  // halo, split into colours
                static const float GP[] = {-.45f, -.85f, -1.3f, .55f, 1.5f, -1.9f}, GR[] = {.055f, .10f, .16f, .045f, .12f, .24f}; static const vec3 GC[] = {{1.f, .62f, .25f}, {1.f, .42f, .16f}, {.9f, .55f, .30f}, {.55f, .60f, 1.f}, {1.f, .50f, .22f}, {.65f, .35f, .55f}};
                float ox = np.x - w * .5f - w * .11f, oy = np.y - h * .5f + h * .07f; for (int k = 0; k < 6; k++) { float gx = (x - w * .5f - ox * GP[k] * 2.6f) / h, gy = (y - h * .5f - oy * GP[k] * 2.6f) / h, gq = std::max(std::fabs(gx) * .866f + std::fabs(gy) * .5f, std::fabs(gy)) / GR[k]; if (gq < 1) c += GC[k] * (glow * .030f * (.45f + .55f * smoothstep(.6f, .97f, gq)) * (1 - smoothstep(.96f, 1, gq))); }
                c += vec3(1.f, .62f, .30f) * (glow * 1.2f * dirtAt((u + .5f) * p->dw, (v + .5f) * p->dh) * .10f * std::exp(-e * 1.4f));
            }
            c += mix(vec3(1.f, .74f, .48f), vec3(1.f, .93f, .80f), sat(burst - .8f)) * (burst * (.35f + bl.x * .35f)); c *= exposure * (1 - 1.05f * r2 * (.55f + r2)); float l = dot(c, {.2126f, .7152f, .0722f}); c = mix(c, c * vec3(.86f, 1.0f, 1.16f), .5f * std::exp(-l * 5)); c = mix(vec3(l), c, 1.10f) * fade;
            c = aces({std::max(c.x, 0.f), std::max(c.y, 0.f), std::max(c.z, 0.f)}); auto hn = [&](int i, int j) { uint32_t q = hashu(uint32_t((y + j) * (w + 2) + x + i), frame); return ((q & 0xffff) + (q >> 16)) / 65535.f - 1; }; float gr = hn(0, 0) * .62f + (hn(1, 0) + hn(-1, 0) + hn(0, 1) + hn(0, -1)) * .30f, dl = c.x * .3f + c.y * .6f + c.z * .1f;
            for (int k = 0; k < 3; k++) { float q = c[k] <= .0031308f ? c[k] * 12.92f : 1.055f * std::pow(c[k], 1 / 2.4f) - .055f; q += gr * (.012f + .030f * std::sqrt(std::max(dl, 0.f)) * (1 - dl)); rgb[(size_t(y) * w + x) * 3 + k] = uint8_t(clampf(q * 255 + .5f, 0, 255)); if (deep) (*deep)[(size_t(y) * w + x) * 3 + k] = uint16_t(clampf(q * 65535 + .5f, 0, 65535)); }
        }
    });
}

// Stroke font for the preview overlay: each glyph is a list of segments on a 4x6 grid.
constexpr int GLYPHS = 40, GLYPH_SEGS = 14;
static std::vector<vec4> buildFont() {
    static const char* G[GLYPHS] = {
        "0004264440 0242", "00063645443303 3342413000", "4536160501103041", "00062644422000", "46060040 0333", "460600 0333", "45361605011030414323", "0006 4046 0343", "1030 2026 1636",
        "4641301001", "0006 460340", "060040", "0006234640", "00064046", "100105163645413010", "00063645443303", "100105163645413010 2240", "00063645443303 2340", "453616050413334241301001",
        "0646 2620", "060110304146", "062046", "0610233046", "0046 0640", "062346 2320", "06460040",
        "100105163645413010 1145", "152620 1030", "05163645440040", "0516364544332342413010", "30360242", "46060434434130100 1", "4536160501103041423303", "064610", "13040516364544331302011030414233", "0110304145361605041343",
        "1333", "", "2023 2526", "0343 2125"};
    std::vector<vec4> f(GLYPHS * GLYPH_SEGS, {-9, -9, -9, -9});
    for (int g = 0; g < GLYPHS; g++) { int n = 0; float px = 0, py = 0; bool pen = false; for (const char* c = G[g]; *c;) { if (*c == ' ' || !c[1] || c[1] == ' ') { pen = false; c++; continue; } float x = float(c[0] - '0'), y = float(c[1] - '0'); if (pen && n < GLYPH_SEGS) f[g * GLYPH_SEGS + n++] = {px, py, x, y}; px = x; py = y; pen = true; c += 2; } }
    return f;
}
static void drawText(std::vector<uint8_t>& rgb, int w, int h, const std::string& text, float x, float y, float size) {  // y is the top edge
    static const std::vector<vec4> segs = buildFont(); float u = size / 6, adv = 5.8f * u; for (size_t c = 0; c < text.size(); c++, x += adv) {
        char ch = text[c]; int g = ch >= 'A' && ch <= 'Z' ? ch - 'A' : ch >= '0' && ch <= '9' ? 26 + ch - '0' : ch == '-' ? 36 : ch == '.' ? 38 : -1; if (g < 0) continue;
        for (int py = std::max(0, int(y - u)); py < std::min(h, int(y + size + u + 1)); py++) for (int px = std::max(0, int(x - u)); px < std::min(w, int(x + 5 * u + 1)); px++) {
            float gx = (px + .5f - x) / u, gy = 6 - (py + .5f - y) / u, d = 9;
            for (int k = 0; k < GLYPH_SEGS; k++) { vec4 q = segs[g * GLYPH_SEGS + k]; if (q.x < -1) break; if (ch == '.') { q.y = 0; q.w = .1f; } float bx = q.z - q.x, by = q.w - q.y, ax = gx - q.x, ay = gy - q.y, e = sat((ax * bx + ay * by) / std::max(1e-5f, bx * bx + by * by)); d = std::min(d, std::sqrt((ax - bx * e) * (ax - bx * e) + (ay - by * e) * (ay - by * e))); }
            float a = sat((.52f - d) * u + .5f); for (int k = 0; k < 3; k++) { auto& o = rgb[(size_t(py) * w + px) * 3 + k]; o = uint8_t(o + (255 - o) * a); }
        }
    }
}
void Post::runPreview(const Scene& s, GBuffer& g, float t, int frame, std::vector<uint8_t>& rgb, int cut) {
    const int w = p->w, h = p->h; const size_t N = size_t(w) * h;
#ifdef HAVE_OIDN
    if (p->dn) { p->bc.write(0, N * 12, g.color.data()); p->ba.write(0, N * 12, g.albedo.data()); p->bn.write(0, N * 12, g.normal.data()); p->flt.execute(); const char* m; if (p->dev.getError(m) != oidn::Error::None) throw std::runtime_error(std::string("denoiser: ") + m); p->bc.read(0, N * 12, g.color.data()); }
#endif
    rgb.resize(N * 3); for (size_t i = 0; i < N; i++) { uint8_t v = uint8_t(255 * std::pow(sat(g.color[i * 3] * 1.08f), 1 / 2.2f) + .5f); rgb[i * 3] = rgb[i * 3 + 1] = rgb[i * 3 + 2] = v; }
    std::vector<Spark> sp; const float sh = .5f / 24; s.sparks(t, sh, sp, cut);
    if (!sp.empty()) {  // sparks as plain white streaks, to judge timing and direction
        Img im(N); Camera c0 = s.camera(t, cut); Proj P{c0, w, h}; float px = h / 1080.f;
        for (auto& q : sp) { vec3 a, b; if (P(q.a, a) && P(q.b, b)) streak(im, g.depth, w, h, a, b, (q.comet ? std::min(q.cap, 1.6f + q.size) : 1.6f) * px, vec3(sat(q.color.x * .10f)), q.comet); }
        for (size_t i = 0; i < N; i++) if (im[i].x > 0) for (int k = 0; k < 3; k++) rgb[i * 3 + k] = uint8_t(mix(rgb[i * 3 + k], 255.f, sat(im[i].x)));
    }
    label(s, t, frame, rgb);
}
void Post::label(const Scene& s, float t, int frame, std::vector<uint8_t>& rgb, int cut) {
    const int w = p->w, h = p->h;
    float z = h / 720.f; int bar = int(62 * z); for (int y = 0; y < bar; y++) for (int x = 0; x < w; x++) for (int k = 0; k < 3; k++) { auto& o = rgb[(size_t(y) * w + x) * 3 + k]; o = uint8_t(o * .22f); }
    char b[64]; std::snprintf(b, sizeof b, "FRAME %04d", frame); drawText(rgb, w, h, b, 20 * z, 14 * z, 34 * z); std::snprintf(b, sizeof b, "%05.2f S", frame / 24.f); drawText(rgb, w, h, b, 395 * z, 22 * z, 20 * z); drawText(rgb, w, h, cut >= 0 ? s.cutLabel(cut) : s.shotLabel(t), 560 * z, 22 * z, 20 * z);
}
