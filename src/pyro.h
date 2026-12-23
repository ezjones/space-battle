// Explosions: a small combustion fluid solver run once on the CPU and baked into animated 3D textures.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct PyroSet {
    static constexpr int N = 128, FRAMES = 40, VARIANTS = 3;
    static constexpr float TIME_POWER = 1.6f;  // frames are packed towards the start: age/life = (frame/(FRAMES-1))^TIME_POWER
    // variant, frame, z, y, x, rgba8: sqrt density, temperature, sunlight reaching the point along +Y, sqrt inner glow
    std::vector<uint8_t> data;
    static constexpr size_t frameBytes() { return size_t(N) * N * N * 4; }
    const uint8_t* frame(int variant, int f) const { return data.data() + (size_t(variant) * FRAMES + f) * frameBytes(); }
};
PyroSet loadOrSimulatePyro(const std::string& cacheFile);

// Tileable RGBA16 noise: r,g smooth fbm, b billowy (cellular), a fine fbm.
constexpr int NOISE_N = 128;
std::vector<uint16_t> buildNoiseTexture();
