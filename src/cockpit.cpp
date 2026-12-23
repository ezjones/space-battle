// The inside of the hero's ship and its pilot. Metres; everything is built around EYE, the middle of the helmet.
#include "ships.h"

namespace {
constexpr float DEG = PI / 180;
// A bent, tapering limb or hose through a few points.
void limb(Mesh& m, std::vector<vec3> p, std::vector<float> r, uint32_t mat, int seg = 20, int sub = 8, float crease = 0) {
    int n = int(p.size()), N = (n - 1) * sub + 1; auto at = [&](float x) { int i = std::min(int(x), n - 2); float t = x - i; auto g = [&](int k) { return p[std::clamp(k, 0, n - 1)]; }; vec3 a = g(i - 1), b = g(i), c = g(i + 1), d = g(i + 2); return b + (c - a + (a * 2 - b * 5 + c * 4 - d + (b * 3 - c * 3 + d - a) * t) * t) * (.5f * t); };
    m.grid(seg, N, true, [&](int i, int j) { float x = j / float(sub), a = 2 * PI * i / seg; vec3 q = at(x), f = normalize(at(std::min(x + .05f, n - 1.f)) - at(std::max(x - .05f, 0.f))), u = std::fabs(f.y) < .9f ? vec3(0, 1, 0) : vec3(0, 0, 1), s = normalize(cross(u, f)), v = cross(f, s); int k = std::min(int(x), n - 2); float R = mix(r[k], r[k + 1], x - k) * (1 + crease * std::sin(x * 9.4f + 2 * std::cos(a))); return q + (s * std::cos(a) + v * std::sin(a)) * R; }, [&](int, int) { return mat; }, [](int, int) { return vec2{}; }, 60);
}
float sgnpow(float v, float e) { return (v < 0 ? -1.f : 1.f) * std::pow(std::fabs(v), e); }

// ---- The canopy. Frame, glass and deck are all cut from the same few surfaces, so everything that should meet does.
struct Hoop { float z, w, top, low, lean; }; const Hoop HOOPS[] = {{.90f, .60f, .40f, -.36f, .22f}, {-.62f, .62f, .42f, -.36f, -.10f}, {-1.52f, .52f, .33f, -.36f, -.16f}};  // windshield bow, bow behind the seat, end of the glass
const float POST = 64 * DEG, WALL = 6 * DEG, SPINE = 81 * DEG;  // where the posts and roof rails sit on a hoop; how far up the solid side goes behind the seat
float wall(float s) { return s < 1 ? mix(4.5f * DEG, WALL, s) : WALL; }  // and beside it
vec3 hoop(const Hoop& h, float a) { float c = sgnpow(std::cos(a), .72f), y = (h.top - h.low) * std::pow(std::max(0.f, std::sin(a)), .72f); return {h.w * c, h.low + y, h.z - h.lean * y}; }
vec3 shell(float a, float s) { int k = s < 1 ? 0 : 1; float t = s - k; vec3 p = mix(hoop(HOOPS[k], a), hoop(HOOPS[k + 1], a), t); float b = 1 + .035f * std::sin(PI * t); return {p.x * b, k ? p.y : (p.y + .36f) * b - .36f, p.z}; }  // a: right sill to left sill over the top; s: 0 bow, 1 behind the seat, 2 end
vec3 rail(float th) { return {.60f * sgnpow(std::cos(th), .60f), -.36f + .045f * std::sin(th), .90f + 1.12f * std::pow(std::max(0.f, std::sin(th)), .80f)}; }  // where the windshield stands on the nose
vec3 shield(float q, float v) {  // q: 0 right sill, 1 right post, 2 left post, 3 left sill; v: 0 nose, 1 bow
    const float TH = 75.6f * DEG; float a = q < 1 ? POST * q : q < 2 ? mix(POST, PI - POST, q - 1) : mix(PI - POST, PI, q - 2), th = q < 1 ? TH * q : q < 2 ? mix(TH, PI - TH, q - 1) : mix(PI - TH, PI, q - 2);
    vec3 A = rail(th), B = hoop(HOOPS[0], a), p = mix(A, B, v); float k = std::sin(PI * v) * std::min(1.f, std::min(q, 3 - q) * 1.5f); return p + vec3(p.x * .10f, .045f, .035f) * k;
}
vec3 outward(const std::function<vec3(float, float)>& f, float u, float v) { const float e = .01f; vec3 n = normalize(cross(f(u + e, v) - f(u - e, v), f(u, v + e) - f(u, v - e))), p = f(u, v); return dot(n, p - vec3(0, -.25f, p.z * .6f)) < 0 ? n * -1.f : n; }
// A machined bar with rounded edges, a rubber seal under the glass and a row of screws on its inner face.
void bar(Mesh& m, int n, const std::function<vec3(float)>& pos, const std::function<vec3(float)>& out, float hw, float hh, bool seal = true, bool screws = true) {
    auto axes = [&](float t) { vec3 f = normalize(pos(std::min(1.f, t + .004f)) - pos(std::max(0.f, t - .004f))), s = normalize(cross(f, out(t))); Xform x; x.X = s; x.Y = cross(s, f); if (dot(x.Y, out(t)) < 0) x.Y = x.Y * -1.f; x.Z = f; x.T = pos(t); return x; };
    auto sweep = [&](float w, float h, float lift, float e, uint32_t mat) { m.grid(28, n, true, [&](int i, int j) { Xform x = axes(j / float(n - 1)); float a = 2 * PI * (i + .5f) / 28; return x.T + x.X * (w * sgnpow(std::cos(a), e)) + x.Y * (h * sgnpow(std::sin(a), e) + lift); }, [mat](int, int) { return mat; }, [](int, int) { return vec2{}; }, 50); };
    sweep(hw, hh, -hh * .5f, .42f, M_FRAME); if (seal) sweep(hw + .009f, .0045f, hh * .35f, .5f, M_PAD);
    if (screws) { float len = 0; for (int i = 0; i < 60; i++) len += length(pos((i + 1) / 60.f) - pos(i / 60.f)); int k = std::max(2, int(len / .105f)); for (int i = 0; i < k; i++) { Xform x = axes((i + .5f) / k); vec3 q = x.T - x.Y * (hh * 1.5f - .001f); m.tube(q, q - x.Y * .0032f, .0052f, M_TRIM, 10); } }
}
// The end of the glasshouse behind the seat: x across (-1..1), y up.
const float STEP = -.20f, CROWN = .325f; vec3 stern(float x, float y) { const Hoop& h = HOOPS[2]; float f = sat((y - h.low) / (h.top - h.low)), a = std::asin(std::min(1.f, std::pow(f, 1 / .72f))); return {h.w * std::pow(std::max(0.f, std::cos(a)), .72f) * x, y, h.z - h.lean * (y - h.low)}; }
// Small instruments: a lit face on a dark housing, looking along the frame's Z.
void face(Mesh& m, const Xform& x, float hw, float hh, float z, uint32_t mat, float id) { vec2 u{id, 1}; m.quad(x.point({-hw, -hh, z}), x.point({hw, -hh, z}), x.point({hw, hh, z}), x.point({-hw, hh, z}), mat, u, u, u, u); }
void readout(Mesh& m, const Xform& x, float hw, float hh, float id) { m.roundBox({0, 0, -.010f}, {hw + .009f, hh + .009f, .014f}, .006f, M_PAD, x); face(m, x, hw, hh, .0045f, M_READOUT, id); }
void leds(Mesh& m, const Xform& x, int n, float gap, float r, const std::vector<float>& ids) { m.roundBox({0, 0, -.004f}, {gap * n * .5f + .004f, r + .006f, .006f}, .003f, M_PAD, x); for (int i = 0; i < n; i++) face(m, x * translate({gap * (i - (n - 1) * .5f), 0, 0}), r, r * .7f, .0026f, M_LED, ids[size_t(i) % ids.size()]); }
}  // namespace

// Local to the helmet, so the head can turn.
Mesh buildHelmet() {
    Mesh m; const float A = 80 * DEG, E0 = 4 * DEG, E1 = 28 * DEG;
    auto shape = [](float a, float e, float grow) { vec3 d{std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)}; vec3 r{.142f, .168f, d.z > 0 ? .172f : .186f}; float jaw = smoothstep(-.10f, -.75f, d.y); r.x *= 1 - .20f * jaw; r.z *= 1 + (d.z > 0 ? .10f : -.18f) * jaw; return vec3(d.x * r.x, d.y * r.y, d.z * r.z) * (1 + grow); };
    // Shell, sunk behind the visor, with a raised crest and a brow.
    m.grid(120, 72, true, [&](int i, int j) {
        float a = 2 * PI * i / 120 - PI, e = mix(-64 * DEG, 90 * DEG, j / 71.f), x = a / A, y = (e - E0) / E1, in = std::pow(x * x * x * x + y * y * y * y, .25f), g = -.055f * (1 - smoothstep(.93f, 1.0f, in)); vec3 p = shape(a, e, 0);
        g += .035f * smoothstep(.026f, .018f, std::fabs(p.x)) * smoothstep(34 * DEG, 42 * DEG, a * a < 1 ? e : 90 * DEG) + .022f * smoothstep(1.32f, 1.22f, in) * smoothstep(1.0f, 1.03f, in); float back = std::fabs(a) > 100 * DEG ? 1.f : 0.f; g += .020f * back * smoothstep(-8 * DEG, -11 * DEG, e) * smoothstep(-46 * DEG, -42 * DEG, e); return shape(a, e, g); },
        [&](int i, int j) { float a = 2 * PI * (i + .5f) / 120 - PI, e = mix(-64 * DEG, 90 * DEG, (j + .5f) / 71.f), x = a / A, y = (e - E0) / E1; return uint32_t(x * x * x * x + y * y * y * y < 1 ? M_PAD : M_HELMET); }, [](int, int) { return vec2{}; }, 38);
    auto rim = [&](float rho, float phi, float grow) { return shape(A * rho * sgnpow(std::cos(phi), .5f), E0 + E1 * rho * sgnpow(std::sin(phi), .5f), grow); };
    m.grid(96, 26, true, [&](int i, int j) { float rho = .975f * (1 - j / 25.f); return rim(rho, 2 * PI * i / 96, .012f * (1 - rho * rho * rho * rho) + .004f); }, [](int, int) { return uint32_t(M_VISOR); }, [](int, int) { return vec2{}; }, 80);
    for (int i = 0; i < 96; i++) m.tube(rim(.985f, 2 * PI * i / 96, .012f), rim(.985f, 2 * PI * (i + 1) / 96, .012f), .0048f, M_PAD, 8);
    // Ear housings with a lit ring, breather and its vents, bolts, a lamp and an aerial.
    for (int s = -1; s <= 1; s += 2) { float S = float(s); Xform x; x.Z = {S, 0, 0}; x.Y = {0, 1, 0}; x.X = cross(x.Y, x.Z); x.T = {S * .132f, -.012f, -.028f}; m.lathe({{.054f, -.01f}, {.054f, .012f}, {.048f, .020f}, {.036f, .021f}, {.034f, .016f}, {.030f, .016f}, {.028f, .024f}, {0, .026f}}, {M_PANEL, M_TRIM, M_HELMET, M_PANEL, M_HUD, M_PANEL, M_TRIM}, x, 40);
        for (int k = 0; k < 6; k++) { float a = k * PI / 3; vec3 q{S * .149f, -.012f + .043f * std::sin(a), -.028f + .043f * std::cos(a)}; m.tube(q, q + vec3(S * .007f, 0, 0), .0032f, M_TRIM, 8); }
        limb(m, {{S * .040f, -.128f, .168f}, {S * .075f, -.150f, .150f}, {S * .098f, -.165f, .090f}, {S * .102f, -.190f, .030f}}, {.0125f, .0135f, .0135f, .0125f}, M_PAD, 14, 8, .05f); m.roundBox({S * .108f, .078f, .078f}, {.012f, .010f, .030f}, .005f, M_PANEL); m.tube({S * .108f, .078f, .108f}, {S * .108f, .078f, .1115f}, .0065f, M_HUD, 14); }
    m.roundBox({0, -.112f, .158f}, {.046f, .026f, .034f}, .012f, M_HELMET); m.roundBox({0, -.114f, .186f}, {.033f, .016f, .010f}, .005f, M_PANEL); for (int k = -3; k <= 3; k++) m.box({k * .0082f - .0022f, -.126f, .194f}, {k * .0082f + .0022f, -.102f, .199f}, M_TRIM);
    m.tube({-.120f, .05f, -.09f}, {-.128f, .165f, -.125f}, .0022f, M_PAD, 6); return m;
}

Mesh buildCockpit() {
    Mesh o, m; Rng r(515);
    // ---- the pilot, from the neck down
    m.lathe({{.080f, -.012f}, {.104f, -.008f}, {.112f, .010f}, {.108f, .024f}, {.086f, .028f}}, {M_TRIM, M_PANEL, M_TRIM, M_PANEL}, translate({0, -.170f, -.012f}) * rotX(-PI / 2), 48); m.lathe({{.104f, -.03f}, {.098f, .0f}, {.092f, .035f}}, {M_PAD, M_PAD}, translate({0, -.165f, -.012f}) * rotX(-PI / 2), 40);
    struct T { float y, w, d, z; }; const T TS[] = {{-.185f, .085f, .080f, -.010f}, {-.215f, .150f, .098f, -.012f}, {-.250f, .205f, .118f, -.010f}, {-.320f, .222f, .142f, .000f}, {-.420f, .205f, .146f, .008f}, {-.560f, .172f, .126f, .004f}, {-.720f, .180f, .135f, .010f}, {-.86f, .19f, .16f, .03f}};
    m.grid(56, 57, true, [&](int i, int j) { float x = j / 8.f; int k = std::min(int(x), 6); float t = x - k; t = t * t * (3 - 2 * t); auto &a = TS[k], &b = TS[k + 1]; float th = 2 * PI * i / 56, w = mix(a.w, b.w, t), d = mix(a.d, b.d, t); return vec3(w * sgnpow(std::cos(th), .85f), mix(a.y, b.y, x - k) + .010f * std::cos(2 * th), mix(a.z, b.z, t) + d * sgnpow(std::sin(th), .85f)); }, [](int, int) { return uint32_t(M_SUIT); }, [](int, int) { return vec2{}; }, 60);
    for (int s = -1; s <= 1; s += 2) { float S = float(s);
        limb(m, {{S * .165f, -.262f, -.008f}, {S * .238f, -.330f, .020f}, {S * .286f, -.490f, .085f}, {S * .270f, -.535f, .235f}, {S * .248f, -.520f, .345f}}, {.080f, .074f, .056f, .049f, .040f}, M_SUIT, 28, 12, .035f);
        m.grid(28, 14, false, [&](int i, int j) { float a = mix(-1.25f, 1.45f, i / 27.f), b = mix(-1.15f, 1.15f, j / 13.f); return vec3(S * (.196f + .086f * std::cos(a) * std::cos(b) - .010f), -.268f + .086f * std::sin(a), .004f + .100f * std::sin(b)); }, [](int, int) { return uint32_t(M_HELMET); }, [](int, int) { return vec2{}; }, 50);  // shoulder plates
        m.lathe({{.047f, -.02f}, {.054f, -.012f}, {.054f, .022f}, {.046f, .03f}}, {M_PANEL, M_PAD, M_PANEL}, frame({S * .252f, -.522f, .325f}, {S * -.08f, .06f, 1}, {0, 1, 0}), 28);
        // Glove around a grip.
        m.roundBox({S * .240f, -.512f, .392f}, {.036f, .026f, .046f}, .018f, M_PAD, {}, 5); for (int k = 0; k < 4; k++) { float y = -.490f - .020f * k; limb(m, {{S * .262f, y, .415f}, {S * .252f, y, .452f}, {S * .222f, y - .002f, .456f}, {S * .206f, y - .002f, .430f}}, {.0115f, .0115f, .011f, .0095f}, M_PAD, 12, 5); } limb(m, {{S * .212f, -.492f, .385f}, {S * .198f, -.474f, .418f}, {S * .214f, -.466f, .446f}}, {.013f, .012f, .010f}, M_PAD, 12, 5);
        m.tube({S * .232f, -.60f, .428f}, {S * .230f, -.446f, .434f}, .017f, M_PANEL, 18); m.roundBox({S * .230f, -.437f, .436f}, {.021f, .013f, .021f}, .007f, M_PANEL); m.tube({S * .230f, -.424f, .440f}, {S * .230f, -.418f, .441f}, .006f, M_HUD, 12);
        // Harness over the chest.
        std::vector<vec3> h{{S * .088f, -.196f, -.085f}, {S * .100f, -.200f, .010f}, {S * .104f, -.244f, .108f}, {S * .088f, -.330f, .150f}, {S * .058f, -.440f, .160f}}; for (int k = 0; k < 24; k++) { auto at = [&](float x) { int i = std::min(int(x), 3); float t = x - i; auto g = [&](int q) { return h[std::clamp(q, 0, 4)]; }; vec3 a = g(i - 1), b = g(i), c = g(i + 1), d = g(i + 2); return b + (c - a + (a * 2 - b * 5 + c * 4 - d + (b * 3 - c * 3 + d - a) * t) * t) * (.5f * t); }; vec3 a = at(k / 6.f), b = at((k + 1) / 6.f), f = b - a, out = normalize(a - vec3(0, -.33f, 0)); Xform x = frame((a + b) * .5f, f, out); m.boxC({}, {.021f, .0042f, length(f) * .54f}, M_PAD, x); if (k == 11) m.roundBox({0, .004f, 0}, {.026f, .007f, .016f}, .003f, M_TRIM, x); } }
    m.lathe({{.034f, -.006f}, {.036f, .010f}, {.026f, .014f}, {.012f, .012f}, {0, .012f}}, {M_TRIM, M_TRIM, M_PANEL, M_HUD}, frame({0, -.452f, .158f}, {0, .15f, 1}, {0, 1, 0}), 32); m.roundBox({0, -.335f, .150f}, {.040f, .030f, .016f}, .006f, M_PANEL); for (int k = 0; k < 3; k++) m.boxC({-.022f + .022f * k, -.328f, .167f}, {.006f, .006f, .002f}, k == 1 ? M_HUD : M_TRIM);
    // ---- the seat
    m.roundBox({0, -.52f, -.215f}, {.235f, .34f, .055f}, .035f, M_PAD, {}, 5); m.roundBox({0, -.55f, -.275f}, {.275f, .40f, .035f}, .02f, M_PANEL); for (int s = -1; s <= 1; s += 2) { m.roundBox({s * .235f, -.44f, -.165f}, {.035f, .22f, .065f}, .025f, M_PAD, {}, 5); m.tube({s * .10f, -.20f, -.27f}, {s * .10f, -.03f, -.262f}, .011f, M_TRIM, 14); } m.roundBox({0, -.060f, -.245f}, {.125f, .050f, .028f}, .022f, M_PAD, {}, 5);
    // ---- the canopy frame
    auto over = [](float a, float s) { return outward(shell, a, s); }; auto front = [](float q, float v) { return outward(shield, q, v); };
    for (int k = 0; k < 3; k++) bar(m, 73, [k](float t) { return hoop(HOOPS[k], PI * t); }, [k](float t) { vec3 p = hoop(HOOPS[k], PI * t); return normalize(vec3(p.x, (p.y + .30f) * 1.1f, 0)); }, k ? .030f : .036f, k ? .020f : .024f);
    // Sills and nose rail: one unbroken bar from behind the seat, round the nose, and back.
    auto sill = [](float t) { float x = t * 5; return x < 2 ? shell(0, 2 - x) : x < 3 ? rail(PI * (x - 2)) : shell(PI, x - 3); }; bar(m, 201, [&](float t) { vec3 p = sill(t); return p + vec3(0, .008f, 0); }, [](float) { return vec3(0, 1, 0); }, .040f, .026f, false);
    for (int s = 0; s < 2; s++) { float q = 1.f + s, a = s ? PI - POST : POST, w = s ? PI - WALL : WALL, S = s ? -1.f : 1.f;
        bar(m, 33, [=](float t) { return shield(q, t); }, [=](float t) { return front(q, clampf(t, .02f, .98f)); }, .024f, .022f); bar(m, 41, [=](float t) { return shell(a, 2 * t); }, [=](float t) { return over(a, clampf(2 * t, .02f, 1.98f)); }, .026f, .020f); auto edge = [s](float x) { return s ? PI - wall(x) : wall(x); }; bar(m, 41, [=](float t) { return shell(edge(2 * t), 2 * t); }, [=](float t) { float x = clampf(2 * t, .02f, 1.98f); return over(edge(x), x); }, .020f, .018f);
        bar(m, 25, [=](float t) { return shell(mix(w, a, t), 1.5f); }, [=](float t) { return over(mix(w, a, t), 1.5f); }, .014f, .014f, true, false);
        // Cast fittings where the bars meet.
        auto joint = [&](vec3 p, vec3 n, vec3 h) { Xform x = frame(p - n * .014f, {0, 0, 1}, n); m.roundBox({}, h, .010f, M_FRAME, x); for (int k = 0; k < 4; k++) { vec3 c{(k & 1 ? 1 : -1) * h.x * .62f, -h.y, (k & 2 ? 1 : -1) * h.z * .62f}; m.tube(x.point(c), x.point(c - vec3(0, .004f, 0)), .0065f, M_TRIM, 12); } };
        joint(shell(a, .01f), over(a, .05f), {.050f, .022f, .052f}); joint(shell(a, 1), over(a, 1.02f), {.046f, .020f, .046f}); joint(rail(s ? PI - 75.6f * DEG : 75.6f * DEG) + vec3(0, .020f, -.012f), {0, 1, 0}, {.046f, .024f, .046f}); m.roundBox({S * .597f, -.335f, .895f}, {.036f, .055f, .062f}, .014f, M_FRAME); m.roundBox({S * .617f, -.340f, -.615f}, {.034f, .050f, .055f}, .014f, M_FRAME);
        // Solid side behind the seat: a panel up to the glass, with a light along its edge, a stowage box and hoses.
        m.grid(9, 49, false, [=](int i, int j) { float x = j / 24.f; return shell(mix(s ? PI : 0.f, edge(x), i / 8.f), x) * vec3(.985f, 1, 1); }, [](int, int) { return uint32_t(M_PANEL); }, [](int, int) { return vec2{}; }, 60);
        for (int k = 0; k < 12; k++) { auto e = [&](float t) { return shell(w, 1.06f + .88f * t) * vec3(.955f, 1, 1) - vec3(0, .030f, 0); }; m.tube(e(k / 12.f), e((k + .9f) / 12.f), .0013f, M_HUD, 6); }
        m.roundBox({S * .44f, -.315f, -.98f}, {.095f, .075f, .19f}, .018f, M_PANEL); m.roundBox({S * .44f, -.236f, -.98f}, {.080f, .008f, .17f}, .006f, M_PAD);
        for (int k = 0; k < 9; k++) { float z = -.5f + .16f * k; m.tube({S * .575f, -.350f, z}, {S * .560f, -.340f, z}, .008f, M_TRIM, 10); }
        m.box({S > 0 ? .44f : -.62f, -1.0f, .72f}, {S > 0 ? .62f : -.44f, -.345f, .97f}, M_PANEL); }  // closes the gap beside the dash
    // Behind the seat: glass all round between slim bars, a low wall, a spine along the roof and a shelf of equipment.
    m.grid(9, 25, false, [](int i, int j) { return shell(mix(SPINE, PI - SPINE, i / 8.f), 1 + j / 24.f) - vec3(0, .010f, 0); }, [](int, int) { return uint32_t(M_PANEL); }, [](int, int) { return vec2{}; }, 60); for (int s = 0; s < 2; s++) bar(m, 25, [s](float t) { return shell(s ? PI - SPINE : SPINE, 1 + t); }, [](float) { return vec3(0, 1, 0); }, .013f, .013f, true, false);
    m.grid(33, 5, false, [](int i, int j) { return stern(i / 16.f - 1, mix(-.36f, STEP, j / 4.f)); }, [](int, int) { return uint32_t(M_PANEL); }, [](int, int) { return vec2{}; }, 60); bar(m, 33, [](float t) { return stern(t * 2 - 1, STEP); }, [](float) { return vec3(0, 0, -1); }, .018f, .016f); bar(m, 25, [](float t) { return stern(0, mix(STEP, CROWN, t)); }, [](float) { return vec3(0, 0, -1); }, .018f, .016f);
    m.box({-.60f, -.44f, -1.58f}, {.60f, -.385f, -.60f}, M_PANEL); m.roundBox({0, -.30f, -1.10f}, {.20f, .09f, .30f}, .03f, M_PANEL);
    for (int s = -1; s <= 1; s += 2) { float S = float(s); int o = s > 0 ? 0 : 3; const vec3 fwd{0, 0, 1}, up{0, 1, 0};
        // On the shelf: a rack with a display, a ringed gauge, and a strapped bottle.
        m.roundBox({S * .315f, -.305f, -1.32f}, {.085f, .085f, .10f}, .012f, M_PANEL); readout(m, frame({S * .315f, -.275f, -1.212f}, fwd, up), .060f, .030f, 6.f + o); leds(m, frame({S * .315f, -.335f, -1.214f}, fwd, up), 5, .022f, .0055f, {0, 2, 4, 2, 5}); for (int k = 0; k < 7; k++) m.boxC({S * .315f + (k - 3) * .022f, -.217f, -1.32f}, {.004f, .006f, .080f}, M_TRIM);
        m.lathe({{.030f, -.13f}, {.040f, -.11f}, {.040f, .09f}, {.026f, .115f}, {.014f, .120f}, {.014f, .145f}, {0, .147f}}, {M_FRAME, M_FRAME, M_FRAME, M_TRIM, M_TRIM, M_PAD}, translate({S * .16f, -.345f, -.86f}), 28); for (float z : {-.93f, -.80f}) m.lathe({{.0425f, -.008f}, {.0425f, .008f}}, {M_PAD}, translate({S * .16f, -.345f, z}), 28);
        // The stowage box beside the seat carries a display and a row of keys on top.
        readout(m, frame({S * .44f, -.300f, -.781f}, fwd, up), .055f, .026f, 7.f + o); leds(m, frame({S * .44f, -.352f, -.784f}, fwd, up), 4, .024f, .006f, {s > 0 ? 1.f : 0.f, 6, 2, 0});
        // Pods on the bow behind the seat, turned towards the pilot, and a light at each end of the bars.
        for (int k = 0; k < 2; k++) { float a = (k ? 47 : 24) * DEG; vec3 p = hoop(HOOPS[1], s > 0 ? a : PI - a), in = normalize(vec3(-p.x, -.25f * p.y, 0)); vec3 c = p + in * .052f + vec3(0, 0, .034f); if (k) leds(m, frame(c, normalize(vec3(-S * .30f, 0, 1)), up), 3, .020f, .0055f, {0, 5, 2}); else { m.tube(p, c, .008f, M_FRAME, 10); readout(m, frame(c, normalize(vec3(-S * .35f, 0, 1)), up), .034f, .024f, 8.f + o); } }
        for (float t : {.18f, .40f, .62f, .84f}) { float a = mix(WALL, SPINE, t); vec3 p = hoop(HOOPS[2], s > 0 ? a : PI - a); face(m, frame(p + normalize(vec3(-p.x, -p.y, 0)) * .030f + vec3(0, 0, .034f), fwd, up), .0045f, .0045f, 0, M_LED, t < .3f ? 1.f : t > .8f ? 7.f : 0.f); }
        // Along the walls beside the pilot: displays, breakers and lights.
        const vec3 in{-S, .42f, 0}; for (int k = 0; k < 2; k++) { float z = k ? .46f : -.34f; readout(m, frame({S * .576f, -.306f, z}, in, up), .075f, .026f, float((k ? 9 : 10) + o)); leds(m, frame({S * .578f, -.306f, z + .15f}, in, up), 4, .022f, .0055f, {2, 0, 5, 2}); for (int i = 0; i < 6; i++) { vec3 b{S * .582f, -.306f, z + .225f + .024f * i}; m.tube(b, b + normalize(in) * .012f, .0065f, M_FRAME, 12); m.tube(b + normalize(in) * .010f, b + normalize(in) * .026f + vec3(0, i % 3 ? .006f : -.006f, 0), .0028f, M_TRIM, 8); } }
        // Lit corners of the headrest and the shoulders of the seat.
        for (int i = 0; i < 3; i++) face(m, frame({S * (.165f + .022f * i), -.196f, -.1575f}, fwd, up), .0042f, .0022f, 0, M_LED, i == 1 ? 4.f : 0.f); }
    // Overhead spine with a small switch panel.
    bar(m, 41, [](float t) { return shell(PI / 2, t); }, [](float) { return vec3(0, 1, 0); }, .030f, .018f); m.roundBox({0, .372f, .20f}, {.085f, .020f, .15f}, .010f, M_PANEL); for (int i = 0; i < 5; i++) for (int k = -1; k <= 1; k++) { vec3 p{.048f * k, .352f, .10f + .05f * i}; if ((i + k + 1) % 3 == 0) face(m, frame(p, {0, -1, 0}, {0, 0, 1}), .012f, .008f, .003f, M_LED, float(i % 3 == 2 ? 6 : i % 3)); else m.tube(p, p - vec3(0, .014f, .004f), .0045f, M_TRIM, 8); }
    // The deck under the windshield, dull black against glare, with demister slots along the glass, and the nose tub below it.
    m.grid(65, 17, false, [](int i, int j) { vec3 R = rail(PI * i / 64.f); float v = j / 16.f; vec3 A{R.x * .98f, -.322f, .82f}; vec3 p = mix(A, R, v); p.y += .020f * std::sin(PI * v) * (1 - std::fabs(R.x) / .62f); return p; }, [](int, int) { return uint32_t(M_PAD); }, [](int, int) { return vec2{}; }, 60);
    m.grid(65, 5, false, [](int i, int j) { vec3 R = rail(PI * i / 64.f); return vec3(R.x, mix(R.y, -1.02f, j / 4.f), R.z); }, [](int, int) { return uint32_t(M_PANEL); }, [](int, int) { return vec2{}; }, 60);
    for (int i = 0; i < 22; i++) { float t = mix(.16f, .84f, i / 21.f) * PI; vec3 c{0, -.31f, 1.05f}, a = rail(t - .045f), b = rail(t + .045f); a = mix(a, c, .10f); b = mix(b, c, .10f); a.y = b.y = std::max(a.y, b.y) + .004f; m.tube(a, b, .0055f, M_TRIM, 8); }
    // Sight glass for the aiming marks, on two arms above its projector.
    m.roundBox({0, -.300f, 1.25f}, {.135f, .030f, .12f}, .014f, M_PANEL); m.roundBox({0, -.268f, 1.24f}, {.100f, .005f, .075f}, .004f, M_VISOR); for (int s = -1; s <= 1; s += 2) { float S = float(s); vec3 a{S * .150f, -.31f, 1.29f}, b{S * .182f, -.150f, 1.303f}, c{S * .176f, .085f, 1.303f}; m.tube(a, b, .0085f, M_FRAME, 14); m.tube(b, c, .0055f, M_FRAME, 14); m.sphere(b, vec3(.0095f), M_FRAME, 12); m.sphere(c, vec3(.0055f), M_FRAME, 10); } m.tube({-.182f, -.150f, 1.303f}, {.182f, -.150f, 1.303f}, .0055f, M_FRAME, 14); m.tube({-.176f, .085f, 1.303f}, {.176f, .085f, 1.303f}, .0045f, M_FRAME, 14);
    // ---- consoles, dash and screens
    for (int s = -1; s <= 1; s += 2) { float S = float(s); m.box({S > 0 ? .33f : -.60f, -.95f, -.5f}, {S > 0 ? .60f : -.33f, -.60f, .80f}, M_PANEL); m.box({S > 0 ? .57f : -.66f, -.95f, -1.2f}, {S > 0 ? .66f : -.57f, -.37f, .92f}, M_PANEL);
        for (int i = 0; i < 9; i++) for (int k = 0; k < 4; k++) { vec3 p{S * (.375f + .055f * k), -.597f, -.42f + .125f * i}; float q = r.f(); if (q < .30f) m.roundBox(p, {.018f, .008f, .030f}, .004f, M_PAD); else if (q < .52f) { m.tube(p, p + vec3(0, .018f, 0), .013f, M_TRIM, 14); } else if (q < .72f) m.boxC(p, {.014f, .005f, .014f}, r.chance(.6f) ? M_HUD : M_LAMP); else { m.tube(p, p + vec3(.004f, .030f, .006f), .0042f, M_TRIM, 8); } } }
    { // a hooded panel, leaning back
        const vec3 c{0, -.42f, .80f}; Xform x = translate(c) * rotX(.42f); m.roundBox({0, 0, .05f}, {.46f, .115f, .05f}, .02f, M_PANEL, x); m.roundBox({0, .125f, -.005f}, {.47f, .014f, .115f}, .010f, M_PAD, x); for (int k = -1; k <= 1; k++) { m.roundBox({.27f * k, 0, -.002f}, {.118f, .086f, .012f}, .006f, M_PAD, x); m.boxC({.27f * k, 0, -.0155f}, {.108f, .076f, .001f}, M_SCREEN, x); }
        for (int k = 0; k < 2; k++) for (int i = 0; i < 6; i++) m.boxC({(k ? .135f : -.135f), -.068f + .027f * i, -.004f}, {.0085f, .0075f, .006f}, i % 3 == k ? M_HUD : M_TRIM, x); m.box({-.46f, -1.0f, .86f}, {.46f, -.50f, .96f}, M_PANEL); }
    // Aiming marks floating beyond the dash.
    { const float z = 1.30f, y = -.02f; for (int i = 0; i < 48; i++) { if (i % 12 > 8) continue; float a = 2 * PI * i / 48 + .32f, b = a + 2 * PI / 48; m.tube({.070f * std::cos(a), y + .070f * std::sin(a), z}, {.070f * std::cos(b), y + .070f * std::sin(b), z}, .0011f, M_HUD, 5); } for (int s = -1; s <= 1; s += 2) { m.tube({s * .012f, y, z}, {s * .034f, y, z}, .0011f, M_HUD, 5); m.tube({s * .13f, y - .075f, z}, {s * .13f, y + .075f, z}, .0011f, M_HUD, 5); for (int k = -3; k <= 3; k++) m.tube({s * .13f, y + .025f * k, z}, {s * (k ? .140f : .152f), y + .025f * k, z}, .0011f, M_HUD, 5); } m.sphere({0, y, z}, {.0022f, .0022f, .0022f}, M_HUD, 8); }
    m.box({-.62f, -1.02f, -1.3f}, {.62f, -.97f, 1.0f}, M_PANEL); m.box({-.60f, -1.0f, -.80f}, {.60f, -.42f, -.68f}, M_PANEL);
    o.append(m, translate(EYE)); return o;
}

// The panes, kept apart from the rest: only the camera's own rays look at them. The second texture coordinate is the distance to the edge in metres.
Mesh buildCanopyGlass() {
    Mesh o, m; const int N = 28; auto pane = [&](const std::function<vec3(float, float)>& f, float u0, float u1, float v0, float v1) {
        auto at = [&](int i, int j) { return f(mix(u0, u1, i / float(N)), mix(v0, v1, j / float(N))); };
        m.grid(N + 1, N + 1, false, at, [](int, int) { return uint32_t(M_GLASS); }, [&](int i, int j) { vec3 p = at(i, j); return vec2{0, std::min({length(p - at(0, j)), length(p - at(N, j)), length(p - at(i, 0)), length(p - at(i, N))})}; }, 80); };
    for (int k = 0; k < 3; k++) pane(shield, float(k), float(k + 1), 0, 1);
    for (int k = 0; k < 2; k++) pane([k](float u, float v) { float a = mix(wall(v), POST, u); return shell(k ? PI - a : a, v); }, 0, 1, 0, 1); pane(shell, POST, PI / 2, 0, 1); pane(shell, PI / 2, PI - POST, 0, 1); for (int k = 0; k < 2; k++) { pane(shell, WALL, POST, 1 + .5f * k, 1.5f + .5f * k); pane(shell, PI - POST, PI - WALL, 1 + .5f * k, 1.5f + .5f * k); }
    pane(shell, POST, SPINE, 1, 2); pane(shell, PI - SPINE, PI - POST, 1, 2); for (int s = -1; s <= 1; s += 2) pane([s](float u, float v) { return stern(u * s, v); }, 0, 1, STEP, CROWN);
    m.quad({-.180f, -.150f, 1.303f}, {.180f, -.150f, 1.303f}, {.176f, .085f, 1.303f}, {-.176f, .085f, 1.303f}, M_GLASS, {0, 1}, {0, 1}, {0, 1}, {0, 1});
    o.append(m, translate(EYE)); return o;
}
