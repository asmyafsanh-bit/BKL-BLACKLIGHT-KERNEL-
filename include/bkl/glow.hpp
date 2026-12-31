
#pragma once

#include <vector>
#include <cstdint>

namespace bkl {

struct Pixel {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

struct Image {
    int width = 0;
    int height = 0;
    std::vector<Pixel> pixels;

    Image() = default;
    Image(int w, int h);

    Pixel& at(int x, int y);
    const Pixel& at(int x, int y) const;
};

struct GlowSettings {
    float threshold = 0.75f;
    float intensity = 1.5f;
    float radius = 18.0f;
    float softness = 0.85f;
};

class GlowEngine {
public:
    static Image apply(
        const Image& source,
        const GlowSettings& settings
    );
};

}
