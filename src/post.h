// Image finishing on the CPU: denoise, rain, bloom, tone mapping.
#pragma once
#include <memory>
#include "gpu.h"

class Post {
public:
    Post(int w, int h, bool denoise, bool gpuDenoise);
    ~Post();
    void run(const Scene& s, GBuffer& g, float t, float shutter, uint32_t frame, float exposure, std::vector<uint8_t>& rgb, int cut = -1, std::vector<uint16_t>* deep = nullptr);
    // Animation preview: grey image with the frame number, time and shot name burned in.
    void runPreview(const Scene& s, GBuffer& g, float t, int frame, std::vector<uint8_t>& rgb, int cut = -1);
    // Dark strip with the frame number, time and shot name, for review copies.
    void label(const Scene& s, float t, int frame, std::vector<uint8_t>& rgb, int cut = -1);
    std::string denoiser() const;
private:
    struct Impl; std::unique_ptr<Impl> p;
};
