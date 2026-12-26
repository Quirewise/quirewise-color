/*
 * Channel quantisation, paint component mapping and separable blend formulas.
 * Extracted from the PDF raster colour unit; arithmetic order is preserved so
 * old/new output is bit-identical.
 */
#include "quirewise/color/color.h"

#include <math.h>

uint8_t qwc_channel_u8(double value) {
    double scaled = value * 255.0 + 0.5;
    if (scaled <= 0.0) return 0u;
    if (scaled >= 255.0) return 255u;
    return (uint8_t)scaled;
}

static double qwc_lum(const double c[3]) {
    return 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2];
}

static double qwc_sat(const double c[3]) {
    double max = c[0] > c[1] ? c[0] : c[1];
    double min = c[0] < c[1] ? c[0] : c[1];
    if (c[2] > max) max = c[2];
    if (c[2] < min) min = c[2];
    return max - min;
}

static void qwc_clip_color(double c[3]) {
    double l = qwc_lum(c);
    double n = c[0] < c[1] ? c[0] : c[1];
    double x = c[0] > c[1] ? c[0] : c[1];
    int i;
    if (c[2] < n) n = c[2];
    if (c[2] > x) x = c[2];
    if (n < 0.0) {
        for (i = 0; i < 3; ++i) {
            c[i] = l + ((c[i] - l) * l) / (l - n);
        }
    }
    if (x > 1.0) {
        for (i = 0; i < 3; ++i) {
            c[i] = l + ((c[i] - l) * (1.0 - l)) / (x - l);
        }
    }
}

static void qwc_set_lum(double c[3], double l) {
    double d = l - qwc_lum(c);
    int i;
    for (i = 0; i < 3; ++i) {
        c[i] += d;
    }
    qwc_clip_color(c);
}

static void qwc_set_sat(double c[3], double s) {
    double max = c[0];
    double min = c[0];
    double mid;
    int max_i = 0;
    int min_i = 0;
    int mid_i = 1;
    int i;
    for (i = 1; i < 3; ++i) {
        if (c[i] > max) {
            max = c[i];
            max_i = i;
        }
        if (c[i] < min) {
            min = c[i];
            min_i = i;
        }
    }
    for (i = 0; i < 3; ++i) {
        if (i != max_i && i != min_i) {
            mid_i = i;
        }
    }
    if (max > min) {
        mid = (c[mid_i] - min) * s / (max - min);
    } else {
        mid = 0.0;
    }
    c[max_i] = s;
    c[mid_i] = mid;
    c[min_i] = 0.0;
}

void qwc_blend_rgb(int mode, const double backdrop[3], const double source[3],
                   double out[3]) {
    int i;
    switch (mode) {
    case QWC_BLEND_MULTIPLY:
        for (i = 0; i < 3; ++i) out[i] = backdrop[i] * source[i];
        return;
    case QWC_BLEND_SCREEN:
        for (i = 0; i < 3; ++i) {
            out[i] = backdrop[i] + source[i] - backdrop[i] * source[i];
        }
        return;
    case QWC_BLEND_OVERLAY:
        for (i = 0; i < 3; ++i) {
            out[i] = backdrop[i] <= 0.5
                         ? 2.0 * backdrop[i] * source[i]
                         : 1.0 - 2.0 * (1.0 - backdrop[i]) *
                                     (1.0 - source[i]);
        }
        return;
    case QWC_BLEND_DARKEN:
        for (i = 0; i < 3; ++i) {
            out[i] = backdrop[i] < source[i] ? backdrop[i] : source[i];
        }
        return;
    case QWC_BLEND_LIGHTEN:
        for (i = 0; i < 3; ++i) {
            out[i] = backdrop[i] > source[i] ? backdrop[i] : source[i];
        }
        return;
    case QWC_BLEND_COLOR_DODGE:
        for (i = 0; i < 3; ++i) {
            if (backdrop[i] <= 0.0) {
                out[i] = 0.0;
            } else if (source[i] >= 1.0) {
                out[i] = 1.0;
            } else {
                double v = backdrop[i] / (1.0 - source[i]);
                out[i] = v > 1.0 ? 1.0 : v;
            }
        }
        return;
    case QWC_BLEND_COLOR_BURN:
        for (i = 0; i < 3; ++i) {
            if (backdrop[i] >= 1.0) {
                out[i] = 1.0;
            } else if (source[i] <= 0.0) {
                out[i] = 0.0;
            } else {
                double v = 1.0 - (1.0 - backdrop[i]) / source[i];
                out[i] = v < 0.0 ? 0.0 : v;
            }
        }
        return;
    case QWC_BLEND_HARD_LIGHT:
        for (i = 0; i < 3; ++i) {
            out[i] = source[i] <= 0.5
                         ? 2.0 * backdrop[i] * source[i]
                         : 1.0 - 2.0 * (1.0 - backdrop[i]) *
                                     (1.0 - source[i]);
        }
        return;
    case QWC_BLEND_SOFT_LIGHT:
        for (i = 0; i < 3; ++i) {
            double b = backdrop[i];
            double s = source[i];
            if (s <= 0.5) {
                out[i] = b - (1.0 - 2.0 * s) * b * (1.0 - b);
            } else {
                double d = b <= 0.25
                               ? ((16.0 * b - 12.0) * b + 4.0) * b
                               : sqrt(b);
                out[i] = b + (2.0 * s - 1.0) * (d - b);
            }
        }
        return;
    case QWC_BLEND_DIFFERENCE:
        for (i = 0; i < 3; ++i) {
            out[i] = fabs(backdrop[i] - source[i]);
        }
        return;
    case QWC_BLEND_EXCLUSION:
        for (i = 0; i < 3; ++i) {
            out[i] = backdrop[i] + source[i] -
                     2.0 * backdrop[i] * source[i];
        }
        return;
    case QWC_BLEND_HUE: {
        double tmp[3] = {source[0], source[1], source[2]};
        qwc_set_sat(tmp, qwc_sat(backdrop));
        qwc_set_lum(tmp, qwc_lum(backdrop));
        for (i = 0; i < 3; ++i) out[i] = tmp[i];
        return;
    }
    case QWC_BLEND_SATURATION: {
        double tmp[3] = {backdrop[0], backdrop[1], backdrop[2]};
        qwc_set_sat(tmp, qwc_sat(source));
        qwc_set_lum(tmp, qwc_lum(backdrop));
        for (i = 0; i < 3; ++i) out[i] = tmp[i];
        return;
    }
    case QWC_BLEND_COLOR: {
        double tmp[3] = {source[0], source[1], source[2]};
        qwc_set_lum(tmp, qwc_lum(backdrop));
        for (i = 0; i < 3; ++i) out[i] = tmp[i];
        return;
    }
    case QWC_BLEND_LUMINOSITY: {
        double tmp[3] = {backdrop[0], backdrop[1], backdrop[2]};
        qwc_set_lum(tmp, qwc_lum(source));
        for (i = 0; i < 3; ++i) out[i] = tmp[i];
        return;
    }
    default:
        for (i = 0; i < 3; ++i) out[i] = source[i];
        return;
    }
}

void qwc_paint_to_rgb(const double *color, size_t components,
                      double out_rgb[3]) {
    size_t i;
    if (color == NULL || components == 0u) {
        out_rgb[0] = 0.0;
        out_rgb[1] = 0.0;
        out_rgb[2] = 0.0;
        return;
    }
    if (components == 1u) {
        out_rgb[0] = color[0];
        out_rgb[1] = color[0];
        out_rgb[2] = color[0];
    } else if (components == 3u) {
        out_rgb[0] = color[0];
        out_rgb[1] = color[1];
        out_rgb[2] = color[2];
    } else if (components == 4u) {
        out_rgb[0] = (1.0 - color[0]) * (1.0 - color[3]);
        out_rgb[1] = (1.0 - color[1]) * (1.0 - color[3]);
        out_rgb[2] = (1.0 - color[2]) * (1.0 - color[3]);
    } else {
        /* The legacy implementation treated every other count as CMYK and
         * could read color[3] out of bounds for count 2. Keep the valid
         * counts exact and reject malformed counts safely. */
        out_rgb[0] = 0.0;
        out_rgb[1] = 0.0;
        out_rgb[2] = 0.0;
    }
    for (i = 0u; i < 3u; ++i) {
        if (out_rgb[i] < 0.0) out_rgb[i] = 0.0;
        if (out_rgb[i] > 1.0) out_rgb[i] = 1.0;
    }
}

unsigned int qwc_version_number(void) {
    return (QWC_VERSION_MAJOR << 16) | (QWC_VERSION_MINOR << 8) |
           QWC_VERSION_PATCH;
}

const char *qwc_version_string(void) {
    return QWC_VERSION_STRING;
}

uint32_t qwc_abi_version(void) {
    return QWC_ABI_VERSION;
}
