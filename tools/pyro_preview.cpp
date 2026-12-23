// Quick look at the baked explosions: one row per variant, brute-force marched on the CPU.
#include "../src/math.h"
#include "../src/pyro.h"
#include <cstdio>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb/stb_image_write.h"
int main(int c, char** v) {
    PyroSet s = loadOrSimulatePyro(c > 1 ? v[1] : "build/pyro.bin"); const int N = PyroSet::N, S = 192; int fr[] = {2, 6, 10, 15, 21, 28, 38}; std::vector<uint8_t> im(size_t(S) * 7 * S * 3 * 3);
    for (int a = 0; a < 3; a++) for (int b = 0; b < 7; b++) { const uint8_t* d = s.frame(a, fr[b]); for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
        vec3 L{}; float T = 1; for (int z = 0; z < N; z++) { const uint8_t* q = d + ((size_t(z) * N + (N - 1 - y * N / S)) * N + x * N / S) * 4; float den = q[0] / 255.f; den *= den * 1.4f; float t = q[1] / 255.f * 1.35f, sun = q[2] / 255.f, g = q[3] / 255.f; g *= g * 2; float al = 1 - std::exp(-den * 26 * 2 / N); vec3 e = vec3(1.f, .34f * t * 1.2f, .10f * t * t) * (t * t * t * 9) + vec3(.10f) * (sun * 2.5f + .15f) + vec3(1, .35f, .08f) * g * .8f; L += e * (T * al); T *= 1 - al; }
        for (int k = 0; k < 3; k++) im[((size_t(a) * S + y) * S * 7 + b * S + x) * 3 + k] = uint8_t(255 * std::pow(sat(1 - std::exp(-L[k])), 1 / 2.2f)); } }
    stbi_write_png(c > 2 ? v[2] : "build/pyro.png", S * 7, S * 3, 3, im.data(), S * 7 * 3);
}
