// Planet, sky, fireballs and engine plumes: everything that is not a triangle.
vec4 noiseTex3(vec3 p) { return textureLod(noiseTex, p, 0.0); }
float fbmT(vec3 p) { return noiseTex3(p).r * 0.62 + noiseTex3(p * 3.17 + 0.31).g * 0.26 + noiseTex3(p * 9.3 + 0.17).a * 0.12; }

// Points of light, one at a random place in some of the cells of a lattice.
float lamps(vec3 p, float share) { vec3 c = floor(p), h = hash33(ivec3(c)), k = hash33(ivec3(c) + 911); float d = length(fract(p) - (0.25 + 0.5 * h)); return step(k.x, share) * smoothstep(0.24, 0.05, d) * (0.3 + 1.4 * k.y * k.y); }

// The planet hangs at a fixed place in the sky (its centre is globals.planet, radius 1). Returns coverage in a.
vec4 planet(vec3 d) {
    vec3 C = g.planet.xyz, S = g.planetSun.xyz; float b = dot(d, C), c2 = dot(C, C), h2 = c2 - b * b; if (b < 0.0) return vec4(0);
    float h = sqrt(max(h2, 0.0)); vec3 sun = g.sunColor.rgb * (mix(0.69, 1.0, g.lens.z) / PI);
    if (h >= 1.0) {  // the glowing shell of air beyond the edge
        vec3 n = normalize(d * b - C); float mu = dot(n, S), day = smoothstep(-0.30, 0.30, mu), x = (h - 1.0), fw = pow(max(dot(d, S), 0.0), 6.0);
        vec3 a = vec3(0.22, 0.50, 1.0) * 1.25 * exp(-x / 0.0095) + vec3(0.10, 0.24, 0.66) * 0.34 * exp(-x / 0.032); a = mix(vec3(1.0, 0.42, 0.14) * exp(-x / 0.005) * 0.8, a, smoothstep(-0.05, 0.30, mu)); return vec4(a * sun * day * (0.55 + 2.0 * fw) + vec3(0.012, 0.045, 0.040) * exp(-abs(x - 0.007) / 0.0025) * sun, 0.0);  // plus the thin green airglow of the night side
    }
    vec3 n = d * (b - sqrt(1.0 - h2)) - C, A = g.planetAxis.xyz; float mu = dot(n, S), nv = max(dot(n, -d), 0.0);
    float lat = dot(n, A), sp = g.planetAxis.w * (1.0 + 0.6 * lat * lat); vec3 e1 = normalize(cross(A, vec3(0.3, 0.1, 1.0))), e2 = cross(A, e1); vec3 q = vec3(dot(n, e1), lat, dot(n, e2)); q.xz = mat2(cos(sp), -sin(sp), sin(sp), cos(sp)) * q.xz;
    // Land and sea.
    vec3 w = q * 0.23 + 0.4; vec3 wr = (noiseTex3(w * 1.7).rga - 0.5) * 0.10; float el = fbmT(w + wr) + 0.10 * (noiseTex3(q * 1.9).a - 0.5) + 0.05 * (noiseTex3(q * 5.3).a - 0.5); float land = smoothstep(0.462, 0.472, el), hi = smoothstep(0.55, 0.68, el), dry = smoothstep(0.42, 0.60, noiseTex3(q * 0.35 + 0.7).g + 0.10 * (1.0 - abs(lat) * 2.0));
    vec3 sea = mix(vec3(0.006, 0.030, 0.075), vec3(0.015, 0.10, 0.13), smoothstep(0.47, 0.52, el)), soil = mix(vec3(0.045, 0.075, 0.025), vec3(0.30, 0.19, 0.095), dry); soil = mix(soil, vec3(0.20, 0.165, 0.14), hi) * (0.75 + 0.5 * noiseTex3(q * 4.1).a); float ice = smoothstep(0.80, 0.88, abs(lat) + 0.12 * (el - 0.5)); vec3 alb = mix(mix(sea, soil, land), vec3(0.75, 0.80, 0.85), ice);
    // Clouds: swirling bands, broken cells, and their shadows.
    vec3 cw = q; vec3 sw = (noiseTex3(q * 0.42 + 0.13).rgb - 0.5); cw += cross(q, sw) * 0.36 + (noiseTex3(q * 1.6).rga - 0.5) * 0.10; float band = 0.5 + 0.5 * cos(lat * 11.0 + sw.x * 5.0);
    #define CLOUD(P) smoothstep(0.455 - 0.05 * band, 0.68, fbmT((P) * 0.52 + 0.21) * 0.72 + 0.28 * noiseTex3((P) * 2.3).b + 0.09 * (noiseTex3((P) * 7.1).a - 0.5))
    float cl = CLOUD(cw), sh = CLOUD(cw + (q * 0.0 + vec3(dot(S, e1), dot(S, A), dot(S, e2))) * 0.012);
    float day = smoothstep(-0.02, 0.10, mu) * max(mu, 0.0); vec3 tint = mix(vec3(1.0, 0.36, 0.12), vec3(1.0), smoothstep(0.0, 0.30, mu));
    vec3 H = normalize(S - d); float gl = pow(max(dot(n, H), 0.0), 60.0) * 0.25; vec3 col = (alb + vec3(gl) * (1.0 - land) * (1.0 - ice)) * day * (1.0 - 0.55 * sh); col = mix(col, vec3(0.86, 0.88, 0.90) * day * (0.55 + 0.55 * cl - 0.25 * (sh - cl)), cl); col *= tint;
    // Night: a trace of starlight, then the cities. Bright cores, sprawl around them, and roads strung between.
    float night = smoothstep(0.10, -0.06, mu); col += (alb * 0.5 + vec3(0.10, 0.115, 0.14) * cl * (0.5 + 0.9 * (cl - 0.6 * sh)) + vec3(0.004, 0.008, 0.016)) * vec3(0.10, 0.15, 0.26) * night * 0.9;
    float people = smoothstep(0.34, 0.56, noiseTex3(q * 0.9 + 0.5).r) * (0.45 + 0.9 * smoothstep(0.62, 0.50, el)), live = land * (1.0 - ice);
    float core = pow(smoothstep(0.46, 0.74, noiseTex3(q * 2.1 + 0.2).b), 2.0), town = pow(smoothstep(0.44, 0.74, noiseTex3(q * 7.0 + 0.6).b), 2.0), dots = pow(smoothstep(0.38, 0.74, noiseTex3(q * 23.0).b), 1.6), grid = 0.35 + 1.3 * dots;
    float r1 = 1.0 - abs(noiseTex3(q * 1.35 + 0.33).g * 2.0 - 1.0), r2 = 1.0 - abs(noiseTex3(q * 3.1 + 0.77).r * 2.0 - 1.0); float road = smoothstep(0.945, 0.995, r1) + 0.6 * smoothstep(0.945, 0.995, r2);
    // Light comes from separate points: big towns on a coarse lattice, streets and villages on finer ones.
    float glow = core * 0.9 + town * 0.6 + road * 0.45, p1 = lamps(q * 95.0, 0.25 + 0.75 * clamp(glow, 0.0, 1.0)), p2 = lamps(q * 200.0 + 7.0, 0.10 + 0.85 * clamp(glow, 0.0, 1.0)), p3 = lamps(q * 390.0 + 3.0, 0.05 + 0.90 * clamp(glow, 0.0, 1.0));
    float city = live * (0.25 + 0.75 * people) * (p1 * (0.5 + 2.2 * core) * 1.3 + p2 * (0.35 + 1.8 * glow) * 1.2 + p3 * (0.15 + 1.9 * glow) + glow * glow * 0.022); vec3 lamp = mix(vec3(1.0, 0.46, 0.14), vec3(1.0, 0.82, 0.58), clamp(core * 1.2 + 0.5 * noiseTex3(q * 5.0).g, 0.0, 1.0)); col += lamp * city * night * (1.0 - 0.72 * cl) * 1.9;
    // Lightning inside the storm bands.
    vec3 sc = floor(q * 7.0); vec3 fl = hash33(ivec3(sc) + 40 + int(floor(g.sunDir.w * 5.0)) * 17); float bolt = step(0.985, fl.x) * smoothstep(0.75, 0.0, length(fract(q * 7.0) - 0.5) * 1.7) * step(fract(g.sunDir.w * 5.0), 0.45); col += vec3(0.55, 0.70, 1.0) * bolt * cl * night * (0.3 + noiseTex3(q * 6.0).b) * 0.8;
    float air = pow(1.0 - nv, 3.5), dl = smoothstep(-0.22, 0.35, mu); vec3 haze = mix(vec3(1.0, 0.38, 0.13), vec3(0.17, 0.42, 1.0), smoothstep(-0.02, 0.30, mu)); col = mix(col, haze * dl * 0.75, clamp(air * 0.90 + 0.04, 0.0, 1.0) * dl); col += vec3(0.020, 0.075, 0.060) * pow(1.0 - nv, 5.0) * night;
    return vec4(col * sun, 1.0);
}
vec3 nebula(vec3 d) {
    vec3 ax = normalize(vec3(0.35, 0.80, -0.48)); float bd = dot(d, ax); vec3 q = d * 0.31 + 0.5; vec3 w = (noiseTex3(q * 0.9).rgb - 0.5) * 0.35; float f = fbmT(q + w), f2 = fbmT(q * 1.8 - w + 0.37), milk = exp(-bd * bd * 7.0);
    float dust = smoothstep(0.42, 0.66, f2) * milk; vec3 c = vec3(0.0045, 0.0055, 0.010); c += milk * (0.35 + f) * vec3(0.026, 0.024, 0.034); c += pow(smoothstep(0.44, 0.78, f), 1.6) * vec3(0.030, 0.085, 0.130); c += pow(smoothstep(0.48, 0.80, f2), 1.7) * smoothstep(0.35, 0.65, f) * vec3(0.200, 0.055, 0.080); return c * (1.0 - 0.72 * dust) * 1.5;
}
vec3 sky(vec3 d, out float open) {  // open = share of the ray that reaches the stars
    vec4 p = planet(d); open = 1.0 - p.a; vec3 c = p.rgb; if (p.a < 1.0) c += nebula(d); return c; }

// ---- fireballs: baked fluid simulation, marched with a random offset per sample ----
vec3 fireColor(float t) { t = clamp(t, 0.0, 1.8); return vec3(1.0, 0.07 + 0.29 * t * t / (0.55 + 0.45 * t), 0.008 + 0.13 * t * t * t * t / (1.0 + t)); }  // deep red, orange, then yellow-white
float fireGlow(float t) { float q = t * t; q *= q * t; return 3.4 * q / (1.0 + 0.16 * q); }  // steep, so cracks and cores stand far above the soot
vec4 volTexel(Vol v, vec3 q) { int i = int(v.c.w) * 40 + int(v.b.w); float f = fract(v.b.w); vec3 u = q * 0.5 + 0.5; vec4 a = textureLod(pyro[nonuniformEXT(i)], u, 0.0); return mix(a, textureLod(pyro[nonuniformEXT(min(i + 1, int(v.c.w) * 40 + 39))], u, 0.0), f); }
void volAxes(Vol v, out mat3 W) { vec3 Y = g.sunDir.xyz, X = v.c.xyz; W = mat3(X, Y, cross(X, Y)); }
const float SIGMA = 25.0;
// Close-up detail for the camera ray: the simulated cloud is pushed out into rounded lobes at three sizes, which leaves creases between them.
struct Puff { float den, h, crease, thread, heat, sun, glow; };
Puff puff(Vol v, vec3 q, float age, float grow, bool full) {
    float sd = v.d.z, r = length(q); vec3 dir = q / max(r, 1e-3), p = q / grow; Puff o; float reach = (noiseTex3(dir * 0.30 + sd).r - 0.5) * 0.55;
    vec4 n1 = noiseTex3(p * 0.40 + sd + age * 0.06), n2 = noiseTex3(p * 0.98 + (n1.rga - 0.5) * 0.07 + sd * 1.3), n3 = noiseTex3(p * 2.70 + (n2.rga - 0.5) * 0.06 + sd * 0.7);
    float b1 = clamp((n1.b - 0.26) / 0.42, 0.0, 1.0), b2 = clamp((n2.b - 0.26) / 0.42, 0.0, 1.0), b3 = clamp((n3.b - 0.26) / 0.42, 0.0, 1.0); o.h = 0.52 * b1 + 0.31 * b2 + 0.17 * b3;
    vec3 u = q * (1.0 - reach * smoothstep(0.05, 0.5, r)) - dir * ((o.h - 0.46) * 0.46 * grow * smoothstep(0.0, 0.25, r)); vec4 a = volTexel(v, u); float lo = 0.17 + 0.34 * smoothstep(0.45, 1.0, age);
    o.den = smoothstep(lo, lo + 0.17, a.r * (1.0 - smoothstep(0.70, 0.96, r + 0.16 * (0.5 - o.h)))); o.heat = a.g * 1.35; o.sun = a.b; o.glow = a.a; o.crease = 0.0; o.thread = 0.0; if (!full) return o;
    o.crease = 1.0 - (0.50 * b1 + 0.36 * b2 + 0.14 * b3); vec2 ln = vec2(1.0) - min(abs(vec2(n2.g, n3.r) - 0.5) / vec2(0.055, 0.075), 1.0); o.thread = max(ln.x * ln.x, 0.8 * ln.y * ln.y); return o;
}
// How much of the camera ray each stretch of distance swallows, so that sparks and lamps drawn later can sit behind smoke. Must match post.cpp.
const int VEIL = 12; const float VEIL_NEAR = 24.0, VEIL_STEP = 0.6; float gVeil[VEIL];
// Adds emission and scattering to L, multiplies T; `cover` is the opacity seen by the camera ray.
void march(vec3 o, vec3 d, float tmax, bool primary, inout vec3 L, inout vec3 T, out float cover, out vec3 tone) {
    const int K = 8; int id[K]; float t0[K], t1[K]; int n = 0; cover = 0.0; tone = vec3(0); float T0 = max(lum(T), 1e-6);
    for (int i = 0; i < int(g.vols); i++) {
        vec3 c = vols[i].a.xyz + vols[i].b.xyz * gTau - o; float R = vols[i].a.w * 0.97, b = dot(c, d), q = b * b - dot(c, c) + R * R; if (q <= 0.0) continue; q = sqrt(q); float a = max(b - q, 0.0), e = min(b + q, tmax); if (e <= a) continue;
        int k = min(n, K - 1); if (n == K && a >= t0[k]) continue; if (n < K) n++; while (k > 0 && t0[k - 1] > a) { t0[k] = t0[k - 1]; t1[k] = t1[k - 1]; id[k] = id[k - 1]; k--; } t0[k] = a; t1[k] = e; id[k] = i;
    }
    vec3 S = g.sunDir.xyz; float cs = dot(d, S), ph = 0.075 + 0.10 * pow(max(cs, 0.0), 5.0);
    for (int k = 0; k < n; k++) {
        Vol v = vols[id[k]]; mat3 W; volAxes(v, W); float R = v.a.w; vec3 C = v.a.xyz + v.b.xyz * gTau; float seen = clamp(R / max(length(C - o), R * 0.5) * 3.0, 0.0, 1.0), chord = (t1[k] - t0[k]) / R; int N = primary ? clamp(int(chord * mix(14.0, 34.0, seen) * (n > 2 ? (n > 4 ? 0.45 : 0.65) : 1.0)) + 4, 6, 68) : 9; float dt = (t1[k] - t0[k]) / float(N), j = rnd();
        float age = pow(v.b.w / 39.0, 1.6), grow = mix(0.36, 1.0, 1.0 - exp(-5.0 * age)), crust = smoothstep(0.004, 0.075, age) * mix(1.0, 0.45, smoothstep(1.15, 1.40, v.d.x));  // detail is carried outwards with the gas; the fire skins over with soot
        for (int s = 0; s < N; s++) {
            vec3 q = (o + d * (t0[k] + (float(s) + j) * dt) - C) * W / R, e; float al;
            if (primary) {
                if (dot(q, q) > 0.94 || max(volTexel(v, q * 0.78).r, volTexel(v, q).r) < 0.02) continue; Puff f = puff(v, q, age, grow, true); f.den *= smoothstep(2.0, 34.0, t0[k] + (float(s) + j) * dt); if (g.nova.w > 0.0) f.den *= smoothstep(1.0, 1.35, length(o + d * (t0[k] + (float(s) + j) * dt) - g.nova.xyz) / g.nova.w); if (f.den < 0.004) continue;
                al = 1.0 - exp(-52.0 * f.den * v.d.y * dt / R); if (al <= 0.0) continue;
                // Shadow of the neighbouring lobes, then of the whole cloud.
                bool nearTap = rnd() < 0.5; float sh = al * lum(T) / T0 < 0.03 ? 1.0 : puff(v, q + vec3(0.0, nearTap ? 0.050 : 0.135, 0.0) * grow, age, grow, false).den * (nearTap ? 1.8 : 2.6), key = exp(-sh) * mix(0.10, 1.0, f.sun) * (0.85 + 1.8 * pow(max(cs, 0.0), 4.0)), ao = mix(0.22, 1.25, smoothstep(0.25, 0.78, f.h));
                float open = mix(0.02, 0.43, crust) + 0.30 * smoothstep(0.10, 0.60, age), hot = smoothstep(open, open + 0.13, f.crease), near = smoothstep(open - 0.16, open + 0.10, f.crease), life = exp(-1.9 * age), t = (0.62 + 0.70 * sqrt(f.heat)) * life * hot * mix(1.0, 0.58 + 0.90 * f.thread, crust);
                vec3 smoke = mix(vec3(0.270, 0.215, 0.190), vec3(0.180, 0.170, 0.170), smoothstep(0.1, 0.7, age)) * mix(0.75, 1.2, f.h);
                float G = fireGlow(t * 1.18) * 2.2 * v.d.x; G = 13.0 * (1.0 - exp(-pow(G / 8.5, 1.40)));  // film holds the texture of the hottest gas
                vec3 near2 = vec3(0); if (v.e.w > 0.0 && age > 0.12) { vec3 wl = normalize(v.e.xyz - C), ql = wl * W; float s2 = al * lum(T) / T0 < 0.03 ? 1.0 : puff(v, q + ql * (nearTap ? 0.055 : 0.15) * grow, age, grow, false).den * (nearTap ? 2.0 : 3.2); near2 = vec3(1.0, 0.58, 0.27) * v.e.w * smoothstep(0.12, 0.45, age) * exp(-s2) * mix(0.03, 1.0, smoothstep(-0.35, 0.80, dot(normalize(q), ql))) * (0.8 + 2.0 * pow(max(dot(d, wl), 0.0), 4.0)) * 0.22; }  // the fire next to it
                e = fireColor(t * 1.18) * vec3(1.0, mix(0.66, 1.0, smoothstep(1.0, 9.0, G)), mix(0.5, 1.0, smoothstep(3.0, 12.0, G))) * G + smoke * (g.sunColor.rgb * key * 0.105 + near2 + ao * vec3(0.036, 0.040, 0.052) + vec3(1.0, 0.27, 0.055) * (v.d.x * life * (1.9 * near * near * near + 0.28 * f.glow * f.glow * ao)));
            } else {
                vec4 a = volTexel(v, q); float den = a.r * a.r * 1.4 * v.d.y, t = a.g * 1.35 * 0.72; if (den < 0.002) continue; al = 1.0 - exp(-SIGMA * den * dt / R);
                e = fireColor(t) * (fireGlow(t) * v.d.x) + vec3(1.0, 0.24, 0.045) * (a.a * a.a * 0.7 * v.d.x) + vec3(0.27, 0.25, 0.235) * (g.sunColor.rgb * a.b * a.b * ph * 1.7 + vec3(0.018, 0.026, 0.040));
            }
            if (primary) gVeil[clamp(int(floor(log2(max(t0[k] + (float(s) + j) * dt, 1.0) / VEIL_NEAR) / VEIL_STEP)), 0, VEIL - 1)] += lum(T) / T0 * al;
            L += T * e * al; tone += lum(T) / T0 * al * e; T *= 1.0 - al; if (lum(T) < 0.012 * T0) { T = vec3(0); break; }
        }
        if (T == vec3(0)) break;
    }
    cover = 1.0 - lum(T) / T0;
}
float smokeShadow(vec3 o, vec3 d) {  // how much light gets through the fireballs
    float od = 0.0; for (int i = 0; i < int(g.vols); i++) {
        Vol v = vols[i]; vec3 c = v.a.xyz + v.b.xyz * gTau - o; float R = v.a.w * 0.95, b = dot(c, d), q = b * b - dot(c, c) + R * R; if (q <= 0.0 || b + sqrt(q) <= 0.0) continue; q = sqrt(q); float a = max(b - q, 0.0), dt = (b + q - a) / 6.0; mat3 W; volAxes(v, W);
        for (int s = 0; s < 6; s++) { vec4 x = volTexel(v, (d * (a + (float(s) + rnd()) * dt) - c) * W / v.a.w); od += x.r * x.r * 1.4 * v.d.y * dt / v.a.w; } if (od * SIGMA > 5.0) return 0.0;
    } return exp(-SIGMA * 0.7 * od);
}
// Engine exhaust: glow integrated along the ray's closest approach to the jet axis.
vec3 exhaust(vec3 o, vec3 d, float tmax, vec3 oc, vec3 dc) {
    vec3 L = vec3(0); for (int i = 0; i < int(g.plumes); i++) {
        Plume p = plumes[i]; bool co = p.b.w > 0.5; vec3 ro = co ? oc : o, rd = co ? dc : d, A = p.a.xyz + (co ? vec3(0) : p.d.xyz * gTau) - ro; float len = length(p.b.xyz), r = p.a.w; vec3 D = p.b.xyz / len;
        float m = dot(A + D * len * 0.5, rd); vec3 cc = A + D * len * 0.5 - rd * m; if (dot(cc, cc) > (len * 0.5 + r * 3.0) * (len * 0.5 + r * 3.0) || m < -len) continue;
        float dd = dot(D, rd), den = max(1.0 - dd * dd, 0.02), s = clamp((dot(A, rd) * dd - dot(A, D)) / den, 0.0, len), t = dot(A + D * s, rd); if (t < 0.05 || t > tmax) continue; float u = s / len, w = r * (0.86 - 0.62 * u), x = length(A + D * s - rd * t) / w; if (x > 3.0) continue;
        float core = exp(-x * x * 3.2), halo = exp(-x * x * 0.75), f = (1.0 - u) * (1.0 - u), dia = 0.62 + 0.55 * pow(0.5 + 0.5 * cos(u * 31.0 - 0.6), 3.0) * (1.0 - u), path = min(1.0 / sqrt(den), 3.0); L += (mix(p.c.rgb, vec3(1.0), 0.72) * core * dia * 15.0 + p.c.rgb * halo * 3.2) * f * path;
    } return L;
}

// The reactor going up: an opaque white ball with a ragged corona, and a thin shock ring spreading in one plane.
bool novaRay(vec3 o, vec3 d, inout float tmax, out vec3 E) {
    E = vec3(0); vec3 c = g.nova.xyz - o; float R = g.nova.w, op = g.novaB.x, b = dot(c, d), cc = dot(c, c), h2 = max(cc - b * b, 0.0), h = sqrt(h2); bool solid = false; vec3 n = g.ringN.xyz;
    if (op > 0.0 && b > 0.0) {
        vec3 rim = normalize(d * b - c); float na = noiseTex3(rim * 0.55 + g.novaB.w * 0.05).r, nb = noiseTex3(rim * 2.3 - g.novaB.w * 0.08).a, Re = R * (1.0 + 0.10 * (na - 0.5) + 0.05 * (nb - 0.5));
        if (h < Re) { float s = b - sqrt(Re * Re - h2); if (s > 0.0 && s < tmax && rnd() < op * (1.0 - smoothstep(0.84, 1.0, h / Re))) { solid = true; tmax = s; } }
        if (!solid && b < tmax + R) { float x = max(h - Re, 0.0) / R, ray = 0.35 + 1.9 * smoothstep(0.42, 0.72, nb * 0.5 + na * 0.5); E += op * (vec3(1.0, 0.62, 0.22) * 16.0 * exp(-x * 15.0) + vec3(1.0, 0.42, 0.12) * 3.2 * ray * exp(-x * 4.2) + vec3(1.0, 0.30, 0.08) * 0.55 * exp(-x * 1.5)); }
    }
    float Rr = g.novaB.y, H = g.ringN.w; if (g.novaB.z > 0.001 && Rr > 10.0 && h < Rr * 1.01) {
        float q = sqrt(Rr * Rr * 1.02 - h2), s0 = max(b - q, 0.0), s1 = min(b + q, tmax), dn = dot(d, n), h0 = -dot(c, n); if (abs(dn) > 1e-5) { float a = (-3.2 * H - h0) / dn, e = (3.2 * H - h0) / dn; s0 = max(s0, min(a, e)); s1 = min(s1, max(a, e)); } else if (abs(h0) > 3.2 * H) s1 = s0;
        if (s1 > s0) { const int N = 16; float ds = (s1 - s0) / float(N), j = rnd(); for (int i = 0; i < N; i++) {
            vec3 p = d * (s0 + (float(i) + j) * ds) - c; float y = dot(p, n); vec3 pl = p - n * y; float r = length(pl), f = (Rr - r) / (0.24 * Rr); if (f < 0.0 || f > 1.0) continue; vec3 a = pl / r; float w = noiseTex3(a * 0.9 + 0.3).r, k = noiseTex3(vec3(a.x * 3.0, a.y * 3.0 + r / Rr * 0.7, a.z * 3.0)).r, yy = (y - H * 1.6 * (w - 0.5)) / (H * (0.60 + 0.65 * k) * mix(1.0, 0.45, f)), den = exp(-yy * yy) * smoothstep(0.0, 0.03, f) * (1.0 - f) * (1.0 - f) * (0.42 + 1.25 * smoothstep(0.34, 0.66, k));
            E += mix(vec3(0.80, 0.88, 1.0) * 1.3, vec3(1.0, 0.45, 0.17), smoothstep(0.02, 0.36, f)) * (den * ds / 95.0 * 2.7 * mix(0.45, 1.0, smoothstep(0.05, 0.45, abs(dn))) * g.novaB.z); } E = min(E, vec3(26.0)); }
    }
    return solid;
}
