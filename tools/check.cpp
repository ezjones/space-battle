// Clearances, framing and motion limits of the baked choreography, without a GPU.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include "../src/scene.h"
int main() { Scene s; s.build(41.9f); s.checkCuts(); size_t tri = 0; for (auto& m : s.protos) tri += m.mat.size(); std::printf("%zu models, %.2fM triangles\n%s", s.protos.size(), tri / 1e6, s.check().c_str()); size_t mi = 0, ml = 0, mx = 0; for (float t = 0; t < 41; t += 2.f) { s.gather(t, -1); LightGrid g = buildGrid(s.lights); mi = std::max(mi, s.insts.size()); ml = std::max(ml, s.lights.size()); mx = std::max(mx, g.index.size()); } std::printf("per frame: at most %zu instances, %zu local lights, %zu grid entries\n", mi, ml, mx); 
    // How big the hero is in the picture (length against frame height) and where, over the finished film.
    std::string bad; int from = -1; float least = 9; auto flush = [&](int f) { if (from >= 0) { char b[96]; std::snprintf(b, sizeof b, " %d-%d (%.0f%%)", from, f - 1, least * 100); bad += b; } from = -1; least = 9; };
    int last = int(s.filmLength() * 24); for (int f = 0; f < last; f++) { float t = s.script(f / 24.f); if (t > PASS) { flush(f); break; } Camera c = s.camera(t); vec3 d = s.hero(t).T - c.pos; float z = dot(d, c.fwd), x = dot(d, c.right) / (z * c.tanHalf * 16 / 9), y = dot(d, c.up) / (z * c.tanHalf), size = 20 / (2 * length(d) * c.tanHalf); bool lost = z < 0 || std::fabs(x) > .95f || std::fabs(y) > .95f; if (lost || size < .20f) { if (from < 0) from = f; least = std::min(least, lost ? 0.f : size); } else flush(f); }
    std::printf("hero under 20%% of frame height, or out of frame (0%%):%s\n", bad.c_str()); auto fr = [&](float x) { int f = 0; while (s.script(f / 24.f) < x) f++; return f; }; std::printf("frames: break-up %d, hero passes lens %d, reactor %d, ring passes %d, end %d\n", fr(33.4f), fr(PASS), fr(FINAL), fr(RING_PASS), last); for (float t = 34; t < 36.5f; t += .25f) { Camera c = s.camera(t); vec3 d = s.hero(t).T - c.pos; float z = dot(d, c.fwd); std::printf("  %.2f: %.0f m, x %.2f y %.2f\n", t, length(d), dot(d, c.right) / (z * c.tanHalf * 16 / 9), dot(d, c.up) / (z * c.tanHalf)); }
}
