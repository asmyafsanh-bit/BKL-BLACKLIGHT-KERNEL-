
#include "bkl/glow.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace bkl;

int main() {
    std::cout << "BLACKLIGHT KERNEL - TEST SUITE\n";
    std::cout << "--------------------------------\n";

    Image source(640, 360);

    // Create a dark background.
    for (int y = 0; y < source.height; ++y) {
        for (int x = 0; x < source.width; ++x) {
            source.at(x, y) = {
                0.02f, 0.02f, 0.02f, 1.0f
            };
        }
    }

    // Create a bright central light.
    for (int y = 145; y < 215; ++y) {
        for (int x = 285; x < 355; ++x) {
            source.at(x, y) = {
                1.0f, 1.0f, 1.0f, 1.0f
            };
        }
    }

    GlowSettings settings;
    settings.threshold = 0.7f;
    settings.intensity = 3.0f;
    settings.radius = 42.0f;
    settings.softness = 1.0f;

    Image output = GlowEngine::apply(
        source,
        settings
    );

    if (output.width != source.width ||
        output.height != source.height) {
        throw std::runtime_error(
            "Image dimensions test failed."
        );
    }

    const Pixel& original = source.at(360, 180);
    const Pixel& result = output.at(360, 180);

    if (!(result.r > original.r)) {
        throw std::runtime_error(
            "Glow effect test failed."
        );
    }

    std::cout << "[PASS] Image dimensions\n";
    std::cout << "[PASS] Glow generation\n";
    std::cout << "[PASS] Brightness enhancement\n";
    std::cout << "\nAll tests passed!\n";

    return 0;
}
