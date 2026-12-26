#include "quirewise/color/color.h"

#include <stdio.h>

int main(void) {
    const double backdrop[3] = {0.5, 0.25, 1.0};
    const double source[3] = {0.5, 0.5, 0.2};
    double blended[3];
    double cmyk[4] = {0.2, 0.4, 0.6, 0.5};
    qwc_blend_rgb(QWC_BLEND_MULTIPLY, backdrop, source, blended);
    printf("quirewise-color %s: multiply=(%.2f,%.2f,%.2f), channel(0.5)=%u\n",
           qwc_version_string(), blended[0], blended[1], blended[2],
           (unsigned)qwc_channel_u8(0.5));
    qwc_paint_to_rgb(cmyk, 4u, blended);
    printf("cmyk->rgb=(%.2f,%.2f,%.2f)\n", blended[0], blended[1], blended[2]);
    return 0;
}
