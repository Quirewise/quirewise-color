#include "quirewise/color/color.h"

#include <stdio.h>

int main(void) {
    const double cmyk[4] = {0.0, 1.0, 1.0, 0.0};
    double rgb[3];
    qwc_paint_to_rgb(cmyk, 4u, rgb);
    if (rgb[0] != 1.0 || rgb[1] != 0.0 || rgb[2] != 0.0) {
        return 1;
    }
    printf("consumer-c: ok color %s\n", qwc_version_string());
    return 0;
}
