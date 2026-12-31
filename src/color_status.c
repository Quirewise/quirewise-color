/*
 * M8-A1 append-only status-returning colour APIs.
 *
 * The legacy entry points in color_icc.c keep their ABI and historical
 * rounding/fallback behaviour.  These new entry points validate their inputs
 * up front and never change caller samples on an error.
 */
#include "quirewise/color/color.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static const double qwc_d50[3] = {0.96422, 1.0, 0.82521};
static const double qwc_d65[3] = {0.95047, 1.0, 1.08883};
static const double qwc_d65_cal[3] = {0.9505, 1.0, 1.089};

/* Inverse of the D50-adapted sRGB matrix and the Bradford cone matrix. */
static const double qwc_to_srgb[9] = {
    3.133856367791652, -1.6168667702911803, -0.4906147727983015,
    -0.9787685631270268, 1.9161415526243253, 0.03345411630253724,
    0.0719451682817343, -0.22899127729888244, 1.4052426741535713
};
static const double qwc_bradford[9] = {
    0.8951, 0.2664, -0.1614,
    -0.7502, 1.7135, 0.0367,
    0.0389, -0.0685, 1.0296
};
static const double qwc_bradford_inv[9] = {
    0.9869929054667123, -0.14705425642099013, 0.15996265166373122,
    0.43230526972339456, 0.5183602715367776, 0.0492912282128556,
    -0.008528664575177328, 0.04004282165408487, 0.9684866957875501
};

static uint32_t qwc_u32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint16_t qwc_u16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static double qwc_s15(const uint8_t *p)
{
    return (double)(int32_t)qwc_u32(p) / 65536.0;
}

static double qwc_clamp01(double v)
{
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

static double qwc_srgb_encode(double linear)
{
    linear = qwc_clamp01(linear);
    if (linear <= 0.0031308) return 12.92 * linear;
    return 1.055 * pow(linear, 1.0 / 2.4) - 0.055;
}

static uint8_t qwc_byte(double linear)
{
    double encoded = qwc_srgb_encode(linear);
    return (uint8_t)floor(encoded * 255.0 + 0.5 + 1e-12);
}

static int qwc_finite3(const double v[3])
{
    return isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2]);
}

static int qwc_positive_white(const double w[3])
{
    return qwc_finite3(w) && w[0] > 0.0 && w[1] > 0.0 && w[2] > 0.0;
}

static void qwc_mat_vec(const double m[9], const double v[3], double out[3])
{
    out[0] = m[0] * v[0] + m[1] * v[1] + m[2] * v[2];
    out[1] = m[3] * v[0] + m[4] * v[1] + m[5] * v[2];
    out[2] = m[6] * v[0] + m[7] * v[1] + m[8] * v[2];
}

static void qwc_mat_mul(const double a[9], const double b[9], double out[9])
{
    size_t r;
    size_t c;
    for (r = 0u; r < 3u; ++r) {
        for (c = 0u; c < 3u; ++c) {
            out[r * 3u + c] = a[r * 3u] * b[c] +
                              a[r * 3u + 1u] * b[3u + c] +
                              a[r * 3u + 2u] * b[6u + c];
        }
    }
}

static int qwc_bradford_adapt(const double xyz[3], const double src[3],
                              double out[3])
{
    double s[3];
    double d[3];
    double t[9];
    double u[9];
    qwc_mat_vec(qwc_bradford, src, s);
    qwc_mat_vec(qwc_bradford, qwc_d50, d);
    if (s[0] == 0.0 || s[1] == 0.0 || s[2] == 0.0) return 0;
    for (size_t r = 0u; r < 3u; ++r) {
        for (size_t c = 0u; c < 3u; ++c) {
            /* A = Binv * diag(d/s) * B: scale the rows of B. */
            t[r * 3u + c] = qwc_bradford[r * 3u + c] * (d[r] / s[r]);
        }
    }
    qwc_mat_mul(qwc_bradford_inv, t, u);
    qwc_mat_vec(u, xyz, out);
    return qwc_finite3(out);
}

static QwcStatus qwc_adapt_xyz(const double xyz[3], const double white[3],
                               QwcAdaptation adaptation, double out[3])
{
    double w[3];
    double adapted[3];
    if (white == NULL) {
        memcpy(w, qwc_d50, sizeof(w));
    } else {
        if (!qwc_finite3(white) || white[0] <= 0.0 || white[1] <= 0.0 ||
            white[2] <= 0.0) {
            return QWC_E_INVALID_ARGUMENT;
        }
        memcpy(w, white, sizeof(w));
    }
    if (adaptation == QWC_ADAPT_NONE) {
        memcpy(out, xyz, 3u * sizeof(double));
        return QWC_OK;
    }
    if (adaptation == QWC_ADAPT_COMPONENT) {
        adapted[0] = xyz[0] * qwc_d50[0] / w[0];
        adapted[1] = xyz[1] * qwc_d50[1] / w[1];
        adapted[2] = xyz[2] * qwc_d50[2] / w[2];
        if (!qwc_finite3(adapted)) return QWC_E_NONFINITE;
        memcpy(out, adapted, 3u * sizeof(double));
        return QWC_OK;
    }
    if (adaptation == QWC_ADAPT_BRADFORD) {
        if (!qwc_bradford_adapt(xyz, w, adapted)) return QWC_E_NONFINITE;
        memcpy(out, adapted, 3u * sizeof(double));
        return QWC_OK;
    }
    return QWC_E_INVALID_ARGUMENT;
}

static void qwc_xyz_d50_to_bytes(const double xyz[3], uint8_t out[3])
{
    double rgb[3];
    qwc_mat_vec(qwc_to_srgb, xyz, rgb);
    out[0] = qwc_byte(rgb[0]);
    out[1] = qwc_byte(rgb[1]);
    out[2] = qwc_byte(rgb[2]);
}

const char *qwc_status_name(QwcStatus status)
{
    switch (status) {
    case QWC_OK: return "ok";
    case QWC_E_INVALID_ARGUMENT: return "invalid_argument";
    case QWC_E_NONFINITE: return "nonfinite";
    case QWC_E_BAD_HEADER: return "bad_header";
    case QWC_E_BAD_PROFILE: return "bad_profile";
    case QWC_E_MISSING_TAG: return "missing_tag";
    case QWC_E_TRUNCATED_TAG: return "truncated_tag";
    case QWC_E_UNSUPPORTED_PROFILE: return "unsupported_profile";
    case QWC_E_UNSUPPORTED_CURVE: return "unsupported_curve";
    case QWC_E_LIMIT: return "limit";
    default: return "unknown";
    }
}

QwcStatus qwc_lab_to_rgb_ex(double L, double a, double b,
                            const double white[3], QwcAdaptation adaptation,
                            uint8_t out[3])
{
    double xyz[3];
    double d50[3];
    double fy;
    double fx;
    double fz;
    double tx;
    double ty;
    double tz;
    if (out == NULL) return QWC_E_INVALID_ARGUMENT;
    if (!isfinite(L) || !isfinite(a) || !isfinite(b)) return QWC_E_NONFINITE;
    if (white == NULL) {
        memcpy(d50, qwc_d50, sizeof(d50));
    } else {
        if (!qwc_positive_white(white)) return QWC_E_INVALID_ARGUMENT;
        memcpy(d50, white, sizeof(d50));
    }
    if (adaptation != QWC_ADAPT_NONE && adaptation != QWC_ADAPT_COMPONENT &&
        adaptation != QWC_ADAPT_BRADFORD) {
        return QWC_E_INVALID_ARGUMENT;
    }
    fy = (L + 16.0) / 116.0;
    fx = fy + a / 500.0;
    fz = fy - b / 200.0;
    tx = fx * fx * fx;
    ty = fy * fy * fy;
    tz = fz * fz * fz;
    tx = tx > 0.008856451679035631 ? tx : (fx - 4.0 / 29.0) * (108.0 / 841.0);
    ty = ty > 0.008856451679035631 ? ty : (fy - 4.0 / 29.0) * (108.0 / 841.0);
    tz = tz > 0.008856451679035631 ? tz : (fz - 4.0 / 29.0) * (108.0 / 841.0);
    xyz[0] = tx * d50[0];
    xyz[1] = ty * d50[1];
    xyz[2] = tz * d50[2];
    if (adaptation != QWC_ADAPT_NONE) {
        QwcStatus status = qwc_adapt_xyz(xyz, d50, adaptation, xyz);
        if (status != QWC_OK) return status;
    }
    qwc_xyz_d50_to_bytes(xyz, out);
    return QWC_OK;
}

QwcStatus qwc_xyz_to_rgb_ex(const double xyz[3], const double white[3],
                            QwcAdaptation adaptation, uint8_t out[3])
{
    double adapted[3];
    if (xyz == NULL || out == NULL) return QWC_E_INVALID_ARGUMENT;
    if (!qwc_finite3(xyz)) return QWC_E_NONFINITE;
    if (white != NULL && !qwc_positive_white(white)) return QWC_E_INVALID_ARGUMENT;
    if (adaptation != QWC_ADAPT_NONE && adaptation != QWC_ADAPT_COMPONENT &&
        adaptation != QWC_ADAPT_BRADFORD) {
        return QWC_E_INVALID_ARGUMENT;
    }
    {
        QwcStatus status = qwc_adapt_xyz(xyz, white, adaptation, adapted);
        if (status != QWC_OK) return status;
    }
    qwc_xyz_d50_to_bytes(adapted, out);
    return QWC_OK;
}

QwcStatus qwc_calrgb_convert_ex(uint8_t *samples, size_t count,
                                const double white[3], const double matrix[9],
                                const double gamma[3], QwcAdaptation adaptation)
{
    size_t i;
    double w[3];
    double m[9];
    double g[3];
    if (count > 0u && samples == NULL) return QWC_E_INVALID_ARGUMENT;
    if (adaptation == QWC_ADAPT_COMPONENT) {
        qwc_calrgb_convert(samples, count, white, matrix, gamma);
        return QWC_OK;
    }
    if (adaptation != QWC_ADAPT_NONE && adaptation != QWC_ADAPT_BRADFORD) {
        return QWC_E_INVALID_ARGUMENT;
    }
    if (white == NULL) {
        memcpy(w, qwc_d65_cal, sizeof(w));
    } else {
        if (!qwc_finite3(white)) return QWC_E_NONFINITE;
        if (adaptation == QWC_ADAPT_BRADFORD &&
            !qwc_positive_white(white)) {
            return QWC_E_INVALID_ARGUMENT;
        }
        memcpy(w, white, sizeof(w));
    }
    if (matrix == NULL) {
        memset(m, 0, sizeof(m));
        m[0] = m[4] = m[8] = 1.0;
    } else {
        for (i = 0u; i < 9u; ++i) {
            if (!isfinite(matrix[i])) return QWC_E_NONFINITE;
        }
        memcpy(m, matrix, sizeof(m));
    }
    for (i = 0u; i < 3u; ++i) {
        g[i] = gamma == NULL ? 1.0 : gamma[i];
        if (!isfinite(g[i])) return QWC_E_NONFINITE;
        if (g[i] <= 0.0) g[i] = 1.0;
    }
    for (i = 0u; i < count; ++i) {
        uint8_t *pixel = samples + i * 3u;
        double lin[3];
        double xyz[3];
        double abs_xyz[3];
        lin[0] = pow((double)pixel[0] / 255.0, g[0]);
        lin[1] = pow((double)pixel[1] / 255.0, g[1]);
        lin[2] = pow((double)pixel[2] / 255.0, g[2]);
        qwc_mat_vec(m, lin, xyz);
        if (adaptation == QWC_ADAPT_BRADFORD) {
            abs_xyz[0] = xyz[0] * w[0];
            abs_xyz[1] = xyz[1] * w[1];
            abs_xyz[2] = xyz[2] * w[2];
            if (!qwc_bradford_adapt(abs_xyz, w, xyz)) return QWC_E_NONFINITE;
        }
        qwc_xyz_d50_to_bytes(xyz, pixel);
    }
    return QWC_OK;
}

QwcStatus qwc_calgray_convert_ex(const uint8_t *gray, uint8_t *rgb,
                                 size_t count, const double white[3],
                                 double gamma, QwcAdaptation adaptation)
{
    size_t i;
    double w[3];
    double g;
    if (count > 0u && (gray == NULL || rgb == NULL)) return QWC_E_INVALID_ARGUMENT;
    if (adaptation == QWC_ADAPT_COMPONENT) {
        qwc_calgray_convert(gray, rgb, count, white, gamma);
        return QWC_OK;
    }
    if (adaptation != QWC_ADAPT_NONE && adaptation != QWC_ADAPT_BRADFORD) {
        return QWC_E_INVALID_ARGUMENT;
    }
    if (white == NULL) {
        memcpy(w, qwc_d65_cal, sizeof(w));
    } else {
        if (!qwc_finite3(white)) return QWC_E_NONFINITE;
        if (adaptation == QWC_ADAPT_BRADFORD &&
            !qwc_positive_white(white)) {
            return QWC_E_INVALID_ARGUMENT;
        }
        memcpy(w, white, sizeof(w));
    }
    if (!isfinite(gamma)) return QWC_E_NONFINITE;
    g = gamma > 0.0 ? gamma : 1.0;
    for (i = 0u; i < count; ++i) {
        double y = pow((double)gray[i] / 255.0, g);
        double xyz[3];
        if (adaptation == QWC_ADAPT_BRADFORD) {
            double abs_xyz[3];
            abs_xyz[0] = w[0] * y;
            abs_xyz[1] = w[1] * y;
            abs_xyz[2] = w[2] * y;
            if (!qwc_bradford_adapt(abs_xyz, w, xyz)) return QWC_E_NONFINITE;
        } else {
            xyz[0] = qwc_d50[0] * y;
            xyz[1] = y;
            xyz[2] = qwc_d50[2] * y;
        }
        qwc_xyz_d50_to_bytes(xyz, rgb + i * 3u);
    }
    return QWC_OK;
}

/* ------------------------------------------------------------------------- */
/* ICC status API                                                             */
/* ------------------------------------------------------------------------- */

typedef struct QwcCurve {
    const uint8_t *data;
    size_t size;
} QwcCurve;

static int qwc_class_supported(const uint8_t *p)
{
    return memcmp(p, "scnr", 4u) == 0 || memcmp(p, "mntr", 4u) == 0 ||
           memcmp(p, "prtr", 4u) == 0 || memcmp(p, "spac", 4u) == 0;
}

QwcStatus qwc_icc_validate(const uint8_t *profile, size_t size)
{
    uint32_t count;
    uint32_t i;
    if (profile == NULL) return QWC_E_INVALID_ARGUMENT;
    if (size < 132u) return QWC_E_BAD_HEADER;
    if (qwc_u32(profile) != (uint32_t)size) return QWC_E_BAD_HEADER;
    if (memcmp(profile + 36u, "acsp", 4u) != 0) return QWC_E_BAD_HEADER;
    if (profile[8] != 2u && profile[8] != 4u) return QWC_E_UNSUPPORTED_PROFILE;
    if (!qwc_class_supported(profile + 12u)) return QWC_E_UNSUPPORTED_PROFILE;
    count = qwc_u32(profile + 128u);
    if (count > (size - 132u) / 12u) return QWC_E_TRUNCATED_TAG;
    for (i = 0u; i < count; ++i) {
        const uint8_t *entry = profile + 132u + (size_t)i * 12u;
        uint32_t offset = qwc_u32(entry + 4u);
        uint32_t length = qwc_u32(entry + 8u);
        if (offset < 132u || length == 0u || (size_t)offset > size ||
            (size_t)length > size - (size_t)offset) {
            return QWC_E_BAD_PROFILE;
        }
    }
    return QWC_OK;
}

static QwcStatus qwc_icc_find(const uint8_t *profile, size_t size,
                              const char *signature, QwcCurve *out)
{
    uint32_t count = qwc_u32(profile + 128u);
    uint32_t i;
    for (i = 0u; i < count; ++i) {
        const uint8_t *entry = profile + 132u + (size_t)i * 12u;
        if (memcmp(entry, signature, 4u) == 0) {
            uint32_t offset = qwc_u32(entry + 4u);
            uint32_t length = qwc_u32(entry + 8u);
            if (offset < 132u || length == 0u || (size_t)offset > size ||
                (size_t)length > size - (size_t)offset) {
                return QWC_E_BAD_PROFILE;
            }
            out->data = profile + offset;
            out->size = length;
            return QWC_OK;
        }
    }
    return QWC_E_MISSING_TAG;
}

static int qwc_para_count(uint16_t type)
{
    switch (type) {
    case 0: return 1;
    case 1: return 3;
    case 2: return 4;
    case 3: return 5;
    case 4: return 7;
    default: return -1;
    }
}

static QwcStatus qwc_curve_check(const QwcCurve *tag)
{
    if (tag->size < 12u) return QWC_E_TRUNCATED_TAG;
    if (memcmp(tag->data, "curv", 4u) == 0) {
        uint32_t count = qwc_u32(tag->data + 8u);
        if (count == 0u) return QWC_OK;
        if (count == 1u) return tag->size >= 14u ? QWC_OK : QWC_E_TRUNCATED_TAG;
        if ((size_t)count > (tag->size - 12u) / 2u) return QWC_E_TRUNCATED_TAG;
        return QWC_OK;
    }
    if (memcmp(tag->data, "para", 4u) == 0) {
        uint16_t type = qwc_u16(tag->data + 8u);
        int count = qwc_para_count(type);
        size_t i;
        double g;
        if (count < 0) return QWC_E_UNSUPPORTED_CURVE;
        if (tag->size < 12u + (size_t)count * 4u) return QWC_E_TRUNCATED_TAG;
        g = qwc_s15(tag->data + 12u);
        if (!(g > 0.0)) return QWC_E_BAD_PROFILE;
        for (i = 1u; i < (size_t)count; ++i) {
            if (!isfinite(qwc_s15(tag->data + 12u + i * 4u))) {
                return QWC_E_BAD_PROFILE;
            }
        }
        return QWC_OK;
    }
    return QWC_E_UNSUPPORTED_CURVE;
}

static double qwc_curve_eval(const QwcCurve *tag, double input)
{
    double x = qwc_clamp01(input);
    if (memcmp(tag->data, "curv", 4u) == 0) {
        uint32_t count = qwc_u32(tag->data + 8u);
        if (count == 0u) return x;
        if (count == 1u) {
            double gamma = (double)qwc_u16(tag->data + 12u) / 256.0;
            return gamma > 0.0 ? qwc_clamp01(pow(x, gamma)) : x;
        }
        {
            double scaled = x * (double)(count - 1u);
            size_t index = (size_t)scaled;
            double frac = scaled - (double)index;
            double a = (double)qwc_u16(tag->data + 12u + index * 2u) / 65535.0;
            double b;
            if (index + 1u >= count) return qwc_clamp01(a);
            b = (double)qwc_u16(tag->data + 12u + (index + 1u) * 2u) / 65535.0;
            return qwc_clamp01(a + (b - a) * frac);
        }
    }
    {
        uint16_t type = qwc_u16(tag->data + 8u);
        int count = qwc_para_count(type);
        double p[7] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
        int pi;
        double base;
        double threshold;
        for (pi = 0; pi < count; ++pi) {
            p[pi] = qwc_s15(tag->data + 12u + (size_t)pi * 4u);
        }
        switch (type) {
        case 0:
            return qwc_clamp01(pow(x, p[0]));
        case 1:
        case 2:
            threshold = p[1] != 0.0 ? -p[2] / p[1]
                                    : (p[2] >= 0.0 ? -1.0 : 2.0);
            if (x < threshold) return type == 2 ? qwc_clamp01(p[3]) : 0.0;
            base = p[1] * x + p[2];
            return qwc_clamp01(pow(base < 0.0 ? 0.0 : base, p[0]) +
                               (type == 2 ? p[3] : 0.0));
        case 3:
        case 4:
            if (x < p[4]) {
                base = p[3] * x + (type == 4 ? p[6] : 0.0);
                return qwc_clamp01(base);
            }
            base = p[1] * x + p[2];
            return qwc_clamp01(pow(base < 0.0 ? 0.0 : base, p[0]) +
                               (type == 4 ? p[5] : 0.0));
        default:
            return x;
        }
    }
}

static QwcStatus qwc_xyz_tag(const QwcCurve *tag, double out[3])
{
    if (tag->size < 20u || memcmp(tag->data, "XYZ ", 4u) != 0) {
        return QWC_E_BAD_PROFILE;
    }
    out[0] = qwc_s15(tag->data + 8u);
    out[1] = qwc_s15(tag->data + 12u);
    out[2] = qwc_s15(tag->data + 16u);
    return qwc_finite3(out) ? QWC_OK : QWC_E_BAD_PROFILE;
}

static QwcStatus qwc_icc_rgb_find_curves(const uint8_t *profile, size_t size,
                                         QwcCurve curves[3], double m[9])
{
    static const char *const xyz_names[3] = {"rXYZ", "gXYZ", "bXYZ"};
    static const char *const trc_names[3] = {"rTRC", "gTRC", "bTRC"};
    double xyz[3];
    QwcStatus status;
    size_t i;
    for (i = 0u; i < 3u; ++i) {
        QwcCurve tag;
        status = qwc_icc_find(profile, size, xyz_names[i], &tag);
        if (status != QWC_OK) return status;
        status = qwc_xyz_tag(&tag, xyz);
        if (status != QWC_OK) return status;
        m[i] = xyz[0];
        m[3u + i] = xyz[1];
        m[6u + i] = xyz[2];
    }
    for (i = 0u; i < 3u; ++i) {
        status = qwc_icc_find(profile, size, trc_names[i], &curves[i]);
        if (status != QWC_OK) return status;
        status = qwc_curve_check(&curves[i]);
        if (status != QWC_OK) return status;
    }
    return QWC_OK;
}

QwcStatus qwc_icc_convert_rgb_ex(uint8_t *samples, size_t count,
                                 const uint8_t *profile, size_t size)
{
    QwcCurve curves[3];
    double m[9];
    QwcStatus status;
    uint8_t *tmp;
    size_t i;
    if (profile == NULL || (count > 0u && samples == NULL)) {
        return QWC_E_INVALID_ARGUMENT;
    }
    status = qwc_icc_validate(profile, size);
    if (status != QWC_OK) return status;
    if (memcmp(profile + 16u, "RGB ", 4u) != 0 ||
        memcmp(profile + 20u, "XYZ ", 4u) != 0) {
        return QWC_E_UNSUPPORTED_PROFILE;
    }
    status = qwc_icc_rgb_find_curves(profile, size, curves, m);
    if (status == QWC_E_MISSING_TAG) {
        QwcCurve a2b0;
        status = qwc_icc_find(profile, size, "A2B0", &a2b0);
        if (status != QWC_OK) return status;
        if (a2b0.size < 4u || memcmp(a2b0.data, "mAB ", 4u) != 0) {
            return QWC_E_UNSUPPORTED_PROFILE;
        }
        if (count == 0u) return QWC_OK;
        if (count > SIZE_MAX / 3u) return QWC_E_LIMIT;
        tmp = (uint8_t *)malloc(count * 3u);
        if (tmp == NULL) return QWC_E_LIMIT;
        memcpy(tmp, samples, count * 3u);
        if (!qwc_icc_convert_rgb_mab(tmp, count, profile, size)) {
            free(tmp);
            return QWC_E_BAD_PROFILE;
        }
        memcpy(samples, tmp, count * 3u);
        free(tmp);
        return QWC_OK;
    }
    if (status != QWC_OK) return status;
    if (count == 0u) return QWC_OK;
    if (count > SIZE_MAX / 3u) return QWC_E_LIMIT;
    tmp = (uint8_t *)malloc(count * 3u);
    if (tmp == NULL) return QWC_E_LIMIT;
    for (i = 0u; i < count; ++i) {
        const uint8_t *pixel = samples + i * 3u;
        double lin[3];
        double xyz[3];
        double rgb[3];
        lin[0] = qwc_curve_eval(&curves[0], (double)pixel[0] / 255.0);
        lin[1] = qwc_curve_eval(&curves[1], (double)pixel[1] / 255.0);
        lin[2] = qwc_curve_eval(&curves[2], (double)pixel[2] / 255.0);
        qwc_mat_vec(m, lin, xyz);
        qwc_mat_vec(qwc_to_srgb, xyz, rgb);
        if (!qwc_finite3(rgb)) {
            free(tmp);
            return QWC_E_NONFINITE;
        }
        tmp[i * 3u] = qwc_byte(rgb[0]);
        tmp[i * 3u + 1u] = qwc_byte(rgb[1]);
        tmp[i * 3u + 2u] = qwc_byte(rgb[2]);
    }
    memcpy(samples, tmp, count * 3u);
    free(tmp);
    return QWC_OK;
}

QwcStatus qwc_icc_convert_gray_ex(uint8_t *gray, size_t count,
                                  const uint8_t *profile, size_t size)
{
    QwcCurve tag;
    QwcStatus status;
    uint8_t *tmp;
    size_t i;
    if (profile == NULL || (count > 0u && gray == NULL)) {
        return QWC_E_INVALID_ARGUMENT;
    }
    status = qwc_icc_validate(profile, size);
    if (status != QWC_OK) return status;
    if (memcmp(profile + 16u, "GRAY", 4u) != 0 ||
        memcmp(profile + 20u, "XYZ ", 4u) != 0) {
        return QWC_E_UNSUPPORTED_PROFILE;
    }
    status = qwc_icc_find(profile, size, "kTRC", &tag);
    if (status != QWC_OK) return status;
    status = qwc_curve_check(&tag);
    if (status != QWC_OK) return status;
    if (count == 0u) return QWC_OK;
    tmp = (uint8_t *)malloc(count);
    if (tmp == NULL) return QWC_E_LIMIT;
    for (i = 0u; i < count; ++i) {
        tmp[i] = qwc_byte(qwc_curve_eval(&tag, (double)gray[i] / 255.0));
    }
    memcpy(gray, tmp, count);
    free(tmp);
    return QWC_OK;
}

QwcStatus qwc_icc_convert_cmyk_ex(uint8_t *cmyk, size_t count,
                                  const uint8_t *profile, size_t size)
{
    QwcCurve tag;
    QwcStatus status;
    uint8_t *tmp;
    if (profile == NULL || (count > 0u && cmyk == NULL)) {
        return QWC_E_INVALID_ARGUMENT;
    }
    status = qwc_icc_validate(profile, size);
    if (status != QWC_OK) return status;
    if (memcmp(profile + 16u, "CMYK", 4u) != 0 ||
        (memcmp(profile + 20u, "XYZ ", 4u) != 0 &&
         memcmp(profile + 20u, "Lab ", 4u) != 0)) {
        return QWC_E_UNSUPPORTED_PROFILE;
    }
    status = qwc_icc_find(profile, size, "A2B0", &tag);
    if (status != QWC_OK) return status;
    if (tag.size < 4u ||
        (memcmp(tag.data, "mft1", 4u) != 0 &&
         memcmp(tag.data, "mft2", 4u) != 0 &&
         memcmp(tag.data, "mAB ", 4u) != 0 &&
         memcmp(tag.data, "mBA ", 4u) != 0)) {
        return QWC_E_UNSUPPORTED_PROFILE;
    }
    if (count == 0u) return QWC_OK;
    if (count > SIZE_MAX / 4u) return QWC_E_LIMIT;
    tmp = (uint8_t *)malloc(count * 4u);
    if (tmp == NULL) return QWC_E_LIMIT;
    memcpy(tmp, cmyk, count * 4u);
    if (!qwc_icc_convert_cmyk(tmp, count, profile, size)) {
        free(tmp);
        return QWC_E_BAD_PROFILE;
    }
    memcpy(cmyk, tmp, count * 4u);
    free(tmp);
    return QWC_OK;
}

/* ------------------------------------------------------------------------- */
/* Transfer-function primitives                                                */
/* ------------------------------------------------------------------------- */

static QwcStatus qwc_unit_value(double value, const double *out)
{
    if (out == NULL) return QWC_E_INVALID_ARGUMENT;
    if (!isfinite(value)) return QWC_E_NONFINITE;
    if (value < 0.0 || value > 1.0) return QWC_E_INVALID_ARGUMENT;
    return QWC_OK;
}

QwcStatus qwc_transfer_srgb_decode(double encoded, double *linear)
{
    double value;
    QwcStatus status = qwc_unit_value(encoded, linear);
    if (status != QWC_OK) return status;
    value = encoded <= 0.04045 ? encoded / 12.92
                               : pow((encoded + 0.055) / 1.055, 2.4);
    *linear = value;
    return QWC_OK;
}

QwcStatus qwc_transfer_srgb_encode(double linear, double *encoded)
{
    QwcStatus status = qwc_unit_value(linear, encoded);
    if (status != QWC_OK) return status;
    *encoded = qwc_srgb_encode(linear);
    return QWC_OK;
}

QwcStatus qwc_transfer_pq_eotf(double code, double *linear)
{
    const double m1 = 2610.0 / 16384.0;
    const double m2 = (2523.0 / 4096.0) * 128.0;
    const double c1 = 3424.0 / 4096.0;
    const double c2 = (2413.0 / 4096.0) * 32.0;
    const double c3 = (2392.0 / 4096.0) * 32.0;
    double e;
    double numerator;
    double denominator;
    QwcStatus status = qwc_unit_value(code, linear);
    if (status != QWC_OK) return status;
    e = pow(code, 1.0 / m2);
    numerator = e - c1;
    if (numerator < 0.0) numerator = 0.0;
    denominator = c2 - c3 * e;
    if (!(denominator > 0.0)) return QWC_E_INVALID_ARGUMENT;
    *linear = pow(numerator / denominator, 1.0 / m1);
    return QWC_OK;
}

QwcStatus qwc_transfer_pq_oetf(double linear, double *code)
{
    const double m1 = 2610.0 / 16384.0;
    const double m2 = (2523.0 / 4096.0) * 128.0;
    const double c1 = 3424.0 / 4096.0;
    const double c2 = (2413.0 / 4096.0) * 32.0;
    const double c3 = (2392.0 / 4096.0) * 32.0;
    double p;
    QwcStatus status = qwc_unit_value(linear, code);
    if (status != QWC_OK) return status;
    p = pow(linear, m1);
    *code = pow((c1 + c2 * p) / (1.0 + c3 * p), m2);
    return QWC_OK;
}

QwcStatus qwc_transfer_hlg_oetf(double linear, double *encoded)
{
    const double a = 0.17883277;
    const double b = 1.0 - 4.0 * a;
    const double c = 0.5 - a * log(4.0 * a);
    QwcStatus status = qwc_unit_value(linear, encoded);
    if (status != QWC_OK) return status;
    if (linear <= 1.0 / 12.0) {
        *encoded = sqrt(3.0 * linear);
    } else {
        *encoded = a * log(12.0 * linear - b) + c;
    }
    return QWC_OK;
}

QwcStatus qwc_transfer_hlg_inverse_oetf(double encoded, double *linear)
{
    const double a = 0.17883277;
    const double b = 1.0 - 4.0 * a;
    const double c = 0.5 - a * log(4.0 * a);
    QwcStatus status = qwc_unit_value(encoded, linear);
    if (status != QWC_OK) return status;
    if (encoded <= 0.5) {
        *linear = encoded * encoded / 3.0;
    } else {
        *linear = (exp((encoded - c) / a) + b) / 12.0;
    }
    return QWC_OK;
}
