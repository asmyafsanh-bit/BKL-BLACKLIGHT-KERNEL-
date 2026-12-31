
#include "bkl/glow.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace bkl {

Image::Image(int w, int h)
    : width(w), height(h),
      pixels(static_cast<std::size_t>(w) * h) {}

Pixel& Image::at(int x, int y) {
    return pixels[
        static_cast<std::size_t>(y) * width + x
    ];
}

const Pixel& Image::at(int x, int y) const {
    return pixels[
        static_cast<std::size_t>(y) * width + x
    ];
}

static float luminance(const Pixel& p) {
    return 0.2126f * p.r +
           0.7152f * p.g +
           0.0722f * p.b;
}

static std::vector<float> makeKernel(float radius) {
    int size = std::max(
        1,
        static_cast<int>(std::ceil(radius * 2.0f))
    );

    if (size % 2 == 0) ++size;

    int half = size / 2;
    float sigma = std::max(0.5f, radius * 0.5f);
    float sum = 0.0f;

    std::vector<float> kernel(size);

    for (int i = -half; i <= half; ++i) {
        float value = std::exp(
            -(i * i) / (2.0f * sigma * sigma)
        );

        kernel[i + half] = value;
        sum += value;
    }

    for (float& value : kernel)
        value /= sum;

    return kernel;
}

static Image blur(const Image& input, float radius) {
    if (radius <= 0.0f)
        return input;

    auto kernel = makeKernel(radius);
    int half = static_cast<int>(kernel.size()) / 2;

    Image horizontal(input.width, input.height);
    Image output(input.width, input.height);

    for (int y = 0; y < input.height; ++y) {
        for (int x = 0; x < input.width; ++x) {
            Pixel result{0, 0, 0, 0};

            for (int k = -half; k <= half; ++k) {
                int sx = std::clamp(
                    x + k, 0, input.width - 1
                );

                const Pixel& p = input.at(sx, y);
                float weight = kernel[k + half];

                result.r += p.r * weight;
                result.g += p.g * weight;
                result.b += p.b * weight;
            }

            horizontal.at(x, y) = result;
        }
    }

    for (int y = 0; y < input.height; ++y) {
        for (int x = 0; x < input.width; ++x) {
            Pixel result{0, 0, 0, 0};

            for (int k = -half; k <= half; ++k) {
                int sy = std::clamp(
                    y + k, 0, input.height - 1
                );

                const Pixel& p = horizontal.at(x, sy);
                float weight = kernel[k + half];

                result.r += p.r * weight;
                result.g += p.g * weight;
                result.b += p.b * weight;
            }

            output.at(x, y) = result;
        }
    }

    return output;
}

Image GlowEngine::apply(
    const Image& source,
    const GlowSettings& settings
) {
    if (source.width <= 0 || source.height <= 0)
        return source;

    Image bright(source.width, source.height);

    float threshold = std::clamp(
        settings.threshold, 0.0f, 1.0f
    );

    for (int y = 0; y < source.height; ++y) {
        for (int x = 0; x < source.width; ++x) {
            Pixel p = source.at(x, y);
            float light = luminance(p);

            float contribution = std::clamp(
                (light - threshold) /
                std::max(0.001f, 1.0f - threshold),
                0.0f, 1.0f
            );

            bright.at(x, y) = {
                p.r * contribution,
                p.g * contribution,
                p.b * contribution,
                1.0f
            };
        }
    }

    Image bloom = blur(
        bright,
        std::clamp(settings.radius, 0.0f, 100.0f)
    );

    Image output = source;

    float intensity = std::clamp(
        settings.intensity, 0.0f, 10.0f
    );

    float softness = std::clamp(
        settings.softness, 0.0f, 1.0f
    );

    for (int y = 0; y < source.height; ++y) {
        for (int x = 0; x < source.width; ++x) {
            const Pixel& base = source.at(x, y);
            const Pixel& glow = bloom.at(x, y);

            Pixel result = base;

            float amount = intensity * softness;

            result.r = std::clamp(
                base.r + glow.r * amount, 0.0f, 1.0f
            );

            result.g = std::clamp(
                base.g + glow.g * amount, 0.0f, 1.0f
            );

            result.b = std::clamp(
                base.b + glow.b * amount, 0.0f, 1.0f
            );

            output.at(x, y) = result;
        }
    }

    return output;
}

}
