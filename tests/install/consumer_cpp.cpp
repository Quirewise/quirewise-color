#include "quirewise/color/color.h"

#include <cstdio>

int main() {
    const double backdrop[3] = {0.5, 0.5, 0.5};
    const double source[3] = {1.0, 0.0, 0.5};
    double out[3];
    qwc_blend_rgb(QWC_BLEND_SCREEN, backdrop, source, out);
    if (out[0] != 1.0 || out[1] != 0.5 || out[2] != 0.75) {
        return 1;
    }
    std::printf("consumer-cpp: ok color %s\n", qwc_version_string());
    return 0;
}
