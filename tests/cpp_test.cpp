#include "quirewise/color/color.h"

#include <cstdio>

int main() {
    const double backdrop[3] = {0.5, 0.25, 1.0};
    const double source[3] = {0.5, 0.5, 0.2};
    double out[3];
    qwc_blend_rgb(QWC_BLEND_MULTIPLY, backdrop, source, out);
    if (out[0] != 0.25 || out[1] != 0.125 || out[2] != 0.2 ||
        qwc_abi_version() != QWC_ABI_VERSION) {
        return 1;
    }
    std::printf("color_cpp_test: ok\n");
    return 0;
}
