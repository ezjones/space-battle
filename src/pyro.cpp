#include "pyro.h"
#include <cstdio>
#include <filesystem>
#include "math.h"
#include "parallel.h"

namespace {
constexpr int N = PyroSet::N;
constexpr float H = 2.f / N;  // the box is [-1, 1]^3
using Field = std::vector<float>;
inline int ix(int x, int y, int z) { return (z * N + y) * N + x; }

float sample(const Field& f, float x, float y, float z) {  // in cell units, clamped
    x = clampf(x, 0, N - 1.001f); y = clampf(y, 0, N - 1.001f); z = clampf(z, 0, N - 1.001f);
    int i = int(x), j = int(y), k = int(z); float a = x - i, b = y - j, c = z - k; const float* p = &f[ix(i, j, k)];
    constexpr int Y = N, Z = N * N;
    return mix(mix(mix(p[0], p[1], a), mix(p[Y], p[Y + 1], a), b), mix(mix(p[Z], p[Z + 1], a), mix(p[Z + Y], p[Z + Y + 1], a), b), c);
}

float vnoise(vec3 p, uint32_t seed, int wrap = 1 << 20) {  // smooth value noise in [-1, 1]
    int i = int(std::floor(p.x)), j = int(std::floor(p.y)), k = int(std::floor(p.z)); vec3 f{p.x - i, p.y - j, p.z - k};
    for (int c = 0; c < 3; c++) f[c] = f[c] * f[c] * f[c] * (f[c] * (f[c] * 6 - 15) + 10);
    auto h = [&](int a, int b, int c) { auto w = [&](int v) { return uint32_t(((v % wrap) + wrap) % wrap); }; return (hashu(w(a) + (w(b) << 10) + (w(c) << 20), seed) >> 8) * (2.f / 16777216.f) - 1.f; };
    return mix(mix(mix(h(i, j, k), h(i + 1, j, k), f.x), mix(h(i, j + 1, k), h(i + 1, j + 1, k), f.x), f.y),
               mix(mix(h(i, j, k + 1), h(i + 1, j, k + 1), f.x), mix(h(i, j + 1, k + 1), h(i + 1, j + 1, k + 1), f.x), f.y), f.z);
}

struct Sim {
    Field u, v, w, T, F, D, p, div, tmp, fwd, back, a, b, c; uint32_t seed; float time = 0;

    explicit Sim(uint32_t s) : seed(s) {
        for (Field* f : {&u, &v, &w, &T, &F, &D, &p, &div, &tmp, &fwd, &back, &a, &b, &c}) f->assign(size_t(N) * N * N, 0.f);
        // Several fuel pockets of different size: the burst comes out lopsided and lumpy.
        struct Blob { vec3 c; float r; }; std::vector<Blob> bl{{vec3(0), .15f}}; Rng r(seed * 71 + 3);
        for (int i = 0; i < 15; i++) { vec3 d = normalize({r.range(-1, 1), r.range(-1, 1), r.range(-1, 1)}); bl.push_back({d * r.range(.08f, .20f), r.range(.035f, .085f)}); }
        parallelFor(N, 1, [&](int z) {
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
                vec3 q{(x + .5f) * H - 1, (y + .5f) * H - 1, (z + .5f) * H - 1}; if (length(q) > .45f) continue;
                float n = vnoise(q * 14, seed) * .035f + vnoise(q * 29, seed + 1) * .018f, best = -1; for (auto& b : bl) best = std::max(best, b.r - length(q - b.c));
                float f = smoothstep(-.012f, .012f, best + n); int i = ix(x, y, z); F[i] = f * (.75f + .35f * vnoise(q * 20, seed + 2)); T[i] = f * .8f;
                vec3 o = normalize(q) * (f * 1.6f * (1 + .8f * vnoise(q * 9, seed + 3))); u[i] = o.x; v[i] = o.y; w[i] = o.z;
            }
        });
    }
    void advect(Field& f, float dt) {  // MacCormack with clamping
        float k = dt / H;
        parallelFor(N, 1, [&](int z) { for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { int i = ix(x, y, z); fwd[i] = sample(f, x - a[i] * k, y - b[i] * k, z - c[i] * k); } });
        parallelFor(N, 1, [&](int z) { for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { int i = ix(x, y, z); back[i] = sample(fwd, x + a[i] * k, y + b[i] * k, z + c[i] * k); } });
        parallelFor(N, 1, [&](int z) {
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
                int i = ix(x, y, z); float r = fwd[i] + .5f * (f[i] - back[i]);
                float sx = clampf(x - a[i] * k, 0, N - 1.001f), sy = clampf(y - b[i] * k, 0, N - 1.001f), sz = clampf(z - c[i] * k, 0, N - 1.001f);
                const float* q = &f[ix(int(sx), int(sy), int(sz))]; float lo = 1e9f, hi = -1e9f;
                for (int o : {0, 1, N, N + 1, N * N, N * N + 1, N * N + N, N * N + N + 1}) { lo = std::min(lo, q[o]); hi = std::max(hi, q[o]); }
                tmp[i] = clampf(r, lo, hi);
            }
        });
        f.swap(tmp);
    }
    void step(float dt) {
        // Combustion: fuel turns into heat, soot and expansion.
        parallelFor(N, 1, [&](int z) {
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
                int i = ix(x, y, z); float burn = T[i] > .12f ? std::min(F[i], dt * 3.2f * (.25f + F[i])) : 0.f;
                F[i] -= burn; T[i] = std::min(1.35f, T[i] + burn * 1.5f); D[i] = std::min(1.4f, D[i] + burn * 1.25f);
                div[i] = burn / dt * 3.45f; T[i] /= 1 + dt * (.45f + 1.5f * T[i] * T[i] * (time > .35f ? 1 : .3f)); D[i] /= 1 + dt * (.10f + .10f * time);
            }
        });
        // Turbulence driven by the flame, then vorticity confinement to keep the curls crisp.
        Field &cx = fwd, &cy = back, &cz = tmp;
        parallelFor(N, 1, [&](int z) {
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
                int i = ix(x, y, z); if (!x || !y || !z || x == N - 1 || y == N - 1 || z == N - 1) { cx[i] = cy[i] = cz[i] = 0; continue; }
                const float k = .5f / H; cx[i] = (w[i + N] - w[i - N] - v[i + N * N] + v[i - N * N]) * k; cy[i] = (u[i + N * N] - u[i - N * N] - w[i + 1] + w[i - 1]) * k; cz[i] = (v[i + 1] - v[i - 1] - u[i + N] + u[i - N]) * k;
            }
        });
        const float eps = 7.f * H, gust = 16.f * std::exp(-time * 1.3f);
        parallelFor(N, 1, [&](int z) {
            for (int y = 2; y < N - 2; y++) for (int x = 2; x < N - 2; x++) {
                if (z < 2 || z > N - 3) continue; int i = ix(x, y, z); float act = sat(T[i] + D[i] * .5f); if (act < .01f) continue;
                auto m = [&](int j) { return std::sqrt(cx[j] * cx[j] + cy[j] * cy[j] + cz[j] * cz[j]); };
                vec3 g{m(i + 1) - m(i - 1), m(i + N) - m(i - N), m(i + N * N) - m(i - N * N)}; float gl = length(g); vec3 f{};
                if (gl > 1e-4f) f = cross(g / gl, {cx[i], cy[i], cz[i]}) * eps;
                vec3 q{x * H * 5.f + time * 1.7f, y * H * 5.f, z * H * 5.f}; f += vec3(vnoise(q, seed + 10), vnoise(q, seed + 11), vnoise(q, seed + 12)) * (gust * act) + vec3(vnoise(q * 2.7f, seed + 13), vnoise(q * 2.7f, seed + 14), vnoise(q * 2.7f, seed + 15)) * (gust * .8f * act);
                u[i] += f.x * dt; v[i] += f.y * dt; w[i] += f.z * dt;
            }
        });
        // Pressure: make the velocity diverge only where gas is being created.
        parallelFor(N, 1, [&](int z) { for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { int i = ix(x, y, z); if (!x || !y || !z || x == N - 1 || y == N - 1 || z == N - 1) { tmp[i] = 0; continue; } tmp[i] = ((u[i + 1] - u[i - 1] + v[i + N] - v[i - N] + w[i + N * N] - w[i - N * N]) * (.5f / H) - div[i]) * H * H; } });
        for (int it = 0; it < 44; it++) {
            int c = it & 1; float om = it < 6 ? 1.2f : 1.72f;
            parallelFor(N - 2, 4, [&](int zz) { int z = zz + 1; for (int y = 1; y < N - 1; y++) for (int x = 1 + ((y + z + c) & 1); x < N - 1; x += 2) { int i = ix(x, y, z); float s = (p[i - 1] + p[i + 1] + p[i - N] + p[i + N] + p[i - N * N] + p[i + N * N] - tmp[i]) / 6; p[i] += om * (s - p[i]); } });
        }
        parallelFor(N - 2, 1, [&](int zz) { int z = zz + 1; for (int y = 1; y < N - 1; y++) for (int x = 1; x < N - 1; x++) { int i = ix(x, y, z); u[i] -= (p[i + 1] - p[i - 1]) * (.5f / H); v[i] -= (p[i + N] - p[i - N]) * (.5f / H); w[i] -= (p[i + N * N] - p[i - N * N]) * (.5f / H); } });
        a = u; b = v; c = w;
        for (Field* f : {&T, &F, &D, &u, &v, &w}) advect(*f, dt);
        parallelFor(N, 1, [&](int z) { for (int i = z * N * N; i < (z + 1) * N * N; i++) { u[i] *= 1 - .35f * dt; v[i] *= 1 - .35f * dt; w[i] *= 1 - .35f * dt; } });
        time += dt;
    }
    void bake(uint8_t* out) {
        Field d(D.size()), e(D.size()), sun(D.size());
        parallelFor(N, 1, [&](int z) { for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { int i = ix(x, y, z); vec3 q{(x + .5f) * H - 1, (y + .5f) * H - 1, (z + .5f) * H - 1}; float m = 1 - smoothstep(.80f, .97f, length(q)); d[i] = std::max(0.f, D[i] + F[i]) * m; float t = std::max(0.f, T[i]); e[i] = t * t * t * std::min(1.f, d[i] * 3) ; } });
        // Sunlight along +Y, softened a little each layer to mimic scattering.
        parallelFor(N, 1, [&](int z) { for (int x = 0; x < N; x++) sun[ix(x, N - 1, z)] = 1; });
        for (int y = N - 2; y >= 0; y--) parallelFor(N, 8, [&](int z) {
            for (int x = 0; x < N; x++) { auto at = [&](int a, int c) { return sun[ix(std::clamp(a, 0, N - 1), y + 1, std::clamp(c, 0, N - 1))]; }; float s = at(x, z) * .6f + (at(x - 1, z) + at(x + 1, z) + at(x, z - 1) + at(x, z + 1)) * .1f; sun[ix(x, y, z)] = s * std::exp(-d[ix(x, y + 1, z)] * H * 11.f); }
        });
        // Fire light diffusing through the smoke, on a coarse grid.
        constexpr int M = N / 4; std::vector<float> g(M * M * M), s(M * M * M), g2(M * M * M); auto mi = [](int x, int y, int z) { return (z * M + y) * M + x; };
        for (int z = 0; z < N; z++) for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) s[mi(x / 4, y / 4, z / 4)] += e[ix(x, y, z)] / 64;
        g = s; for (int it = 0; it < 14; it++) { for (int z = 0; z < M; z++) for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) { auto at = [&](int a, int b, int c) { return a < 0 || b < 0 || c < 0 || a >= M || b >= M || c >= M ? 0.f : g[mi(a, b, c)]; }; g2[mi(x, y, z)] = s[mi(x, y, z)] * .30f + .158f * (at(x - 1, y, z) + at(x + 1, y, z) + at(x, y - 1, z) + at(x, y + 1, z) + at(x, y, z - 1) + at(x, y, z + 1)); } g.swap(g2); }
        parallelFor(N, 1, [&](int z) {
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
                float fx = clampf((x + .5f) / 4 - .5f, 0, M - 1.001f), fy = clampf((y + .5f) / 4 - .5f, 0, M - 1.001f), fz = clampf((z + .5f) / 4 - .5f, 0, M - 1.001f); int a = int(fx), b = int(fy), c = int(fz); fx -= a; fy -= b; fz -= c;
                float gl = mix(mix(mix(g[mi(a, b, c)], g[mi(a + 1, b, c)], fx), mix(g[mi(a, b + 1, c)], g[mi(a + 1, b + 1, c)], fx), fy), mix(mix(g[mi(a, b, c + 1)], g[mi(a + 1, b, c + 1)], fx), mix(g[mi(a, b + 1, c + 1)], g[mi(a + 1, b + 1, c + 1)], fx), fy), fz);
                auto q = [](float v) { return uint8_t(sat(v) * 255 + .5f); }; int i = ix(x, y, z); uint8_t* o = out + size_t(i) * 4;
                o[0] = q(std::sqrt(d[i] / 1.4f)); o[1] = q(T[i] / 1.35f); o[2] = q(sun[i]); o[3] = q(std::sqrt(gl * .5f));
            }
        });
    }
};
}  // namespace

PyroSet loadOrSimulatePyro(const std::string& file) {
    PyroSet s; s.data.resize(size_t(PyroSet::VARIANTS) * PyroSet::FRAMES * PyroSet::frameBytes());
    if (FILE* f = std::fopen(file.c_str(), "rb")) { size_t n = std::fread(s.data.data(), 1, s.data.size(), f); std::fclose(f); if (n == s.data.size()) return s; }
    std::printf("simulating %d explosions (first run only)\n", PyroSet::VARIANTS);
    const float total = 4.f;
    for (int v = 0; v < PyroSet::VARIANTS; v++) {
        Sim sim(uint32_t(v) * 131 + 17);
        for (int f = 0; f < PyroSet::FRAMES; f++) {
            float target = total * std::pow(float(f) / (PyroSet::FRAMES - 1), PyroSet::TIME_POWER);
            while (sim.time < target - 1e-5f) sim.step(std::min(target - sim.time, sim.time < .5f ? .014f : .03f));
            sim.bake(s.data.data() + (size_t(v) * PyroSet::FRAMES + f) * PyroSet::frameBytes());
        }
        std::printf("  explosion %d of %d done\n", v + 1, PyroSet::VARIANTS);
    }
    std::string part = file + ".part"; if (FILE* f = std::fopen(part.c_str(), "wb")) { size_t n = std::fwrite(s.data.data(), 1, s.data.size(), f); std::fclose(f); std::error_code ec; if (n == s.data.size()) std::filesystem::rename(part, file, ec); }
    return s;
}

std::vector<uint16_t> buildNoiseTexture() {
    constexpr int M = NOISE_N; std::vector<uint16_t> o(size_t(M) * M * M * 4);
    auto fbm = [](vec3 p, int f0, int oct, uint32_t s) { float a = .5f, r = 0, n = 0; int f = f0; for (int i = 0; i < oct; i++) { r += a * vnoise(p * float(f), s + i, f); n += a; f *= 2; a *= .5f; } return r / n; };
    auto cell = [](vec3 p, int f, uint32_t s) { p = p * float(f); int i = int(p.x), j = int(p.y), k = int(p.z); float d = 9; for (int c = -1; c <= 1; c++) for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) { auto w = [&](int v) { return uint32_t((v + f) % f); }; uint32_t h = hashu(w(i + a) + (w(j + b) << 10) + (w(k + c) << 20), s); vec3 q{i + a + (h & 1023) / 1023.f, j + b + (h >> 10 & 1023) / 1023.f, k + c + (h >> 20 & 1023) / 1023.f}; d = std::min(d, length(q - p)); } return d; };
    parallelFor(M, 1, [&](int z) {
        for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) {
            vec3 p{(x + .5f) / M, (y + .5f) / M, (z + .5f) / M}; float bl = 1 - (cell(p, 6, 5) * .55f + cell(p, 12, 6) * .3f + cell(p, 24, 7) * .15f); auto q = [](float v) { return uint16_t(sat(v) * 65535 + .5f); }; uint16_t* d = &o[((size_t(z) * M + y) * M + x) * 4];
            d[0] = q(fbm(p, 4, 5, 100) * .85f + .5f); d[1] = q(fbm(p, 4, 5, 200) * .85f + .5f); d[2] = q(bl); d[3] = q(fbm(p, 16, 3, 300) * .8f + .5f);
        }
    });
    return o;
}
