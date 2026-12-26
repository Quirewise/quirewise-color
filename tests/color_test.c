#include "quirewise/color/color.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { \
        failures++; \
        fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); \
    } \
} while (0)

#define NEAR(a, b, eps) (fabs((double)(a) - (double)(b)) <= (double)(eps))

static void put_u16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xffu);
}

static void put_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v & 0xffu);
}

static void put_s15(uint8_t *p, double value) {
    int32_t fixed = (int32_t)(value * 65536.0);
    put_u32(p, (uint32_t)fixed);
}

typedef struct Profile {
    uint8_t data[32768];
    size_t cursor;
    uint32_t count;
} Profile;

static void profile_init(Profile *p) {
    memset(p, 0, sizeof(*p));
    memcpy(p->data, "mntr", 4u);
    p->cursor = 512u;
}

static void profile_add(Profile *p, const char *signature, const uint8_t *tag,
                        size_t length) {
    uint8_t *entry = p->data + 132u + (size_t)p->count * 12u;
    size_t at = (p->cursor + 3u) & ~(size_t)3u;
    CHECK(p->count < 24u);
    CHECK(entry + 12u < p->data + p->cursor);
    CHECK(at + length <= sizeof(p->data));
    memcpy(entry, signature, 4u);
    put_u32(entry + 4u, (uint32_t)at);
    put_u32(entry + 8u, (uint32_t)length);
    memcpy(p->data + at, tag, length);
    p->cursor = at + length;
    p->count++;
}

static size_t profile_finish(Profile *p) {
    put_u32(p->data, (uint32_t)p->cursor);
    put_u32(p->data + 128u, p->count);
    return p->cursor;
}

static size_t xyz_tag(uint8_t out[20], double x, double y, double z) {
    memset(out, 0, 20u);
    memcpy(out, "XYZ ", 4u);
    put_s15(out + 8u, x);
    put_s15(out + 12u, y);
    put_s15(out + 16u, z);
    return 20u;
}

static size_t gamma_curve(uint8_t out[14], double gamma) {
    memset(out, 0, 14u);
    memcpy(out, "curv", 4u);
    put_u32(out + 8u, 1u);
    put_u16(out + 12u, (uint16_t)(gamma * 256.0 + 0.5));
    return 14u;
}

static size_t identity_curve(uint8_t out[12]) {
    memset(out, 0, 12u);
    memcpy(out, "curv", 4u);
    put_u32(out + 8u, 0u);
    return 12u;
}

static size_t make_rgb_profile(Profile *p, double gamma) {
    uint8_t xyz[20];
    uint8_t curve[14];
    profile_init(p);
    profile_add(p, "rXYZ", xyz, xyz_tag(xyz, 1.0, 0.0, 0.0));
    profile_add(p, "gXYZ", xyz, xyz_tag(xyz, 0.0, 1.0, 0.0));
    profile_add(p, "bXYZ", xyz, xyz_tag(xyz, 0.0, 0.0, 1.0));
    if (gamma <= 0.0) {
        profile_add(p, "rTRC", curve, identity_curve(curve));
        profile_add(p, "gTRC", curve, identity_curve(curve));
        profile_add(p, "bTRC", curve, identity_curve(curve));
    } else {
        profile_add(p, "rTRC", curve, gamma_curve(curve, gamma));
        profile_add(p, "gTRC", curve, gamma_curve(curve, gamma));
        profile_add(p, "bTRC", curve, gamma_curve(curve, gamma));
    }
    return profile_finish(p);
}

static size_t make_gray_profile(Profile *p, double gamma) {
    uint8_t curve[14];
    profile_init(p);
    profile_add(p, "kTRC", curve, gamma_curve(curve, gamma));
    return profile_finish(p);
}

static void test_version_channel_paint_blend(void) {
    double out[3];
    size_t i;
    CHECK(qwc_version_number() == 0x000100u);
    CHECK(strcmp(qwc_version_string(), "0.1.0") == 0);
    CHECK(qwc_abi_version() == 1u);
    CHECK(qwc_channel_u8(-1.0) == 0u);
    CHECK(qwc_channel_u8(0.0) == 0u);
    CHECK(qwc_channel_u8(0.1) == 26u);
    CHECK(qwc_channel_u8(0.5) == 128u);
    CHECK(qwc_channel_u8(1.0) == 255u);
    CHECK(qwc_channel_u8(2.0) == 255u);

    qwc_paint_to_rgb(NULL, 1u, out);
    CHECK(out[0] == 0.0 && out[1] == 0.0 && out[2] == 0.0);
    {
        const double gray[1] = {0.25};
        qwc_paint_to_rgb(gray, 1u, out);
        CHECK(out[0] == 0.25 && out[1] == 0.25 && out[2] == 0.25);
    }
    {
        const double rgb[3] = {0.2, 1.4, -0.3};
        qwc_paint_to_rgb(rgb, 3u, out);
        CHECK(out[0] == 0.2 && out[1] == 1.0 && out[2] == 0.0);
    }
    {
        const double cmyk[4] = {0.2, 0.4, 0.6, 0.5};
        qwc_paint_to_rgb(cmyk, 4u, out);
        CHECK(NEAR(out[0], 0.4, 1e-15) && NEAR(out[1], 0.3, 1e-15) &&
              NEAR(out[2], 0.2, 1e-15));
    }
    {
        const double bad[2] = {0.5, 0.5};
        qwc_paint_to_rgb(bad, 2u, out);
        CHECK(out[0] == 0.0 && out[1] == 0.0 && out[2] == 0.0);
    }

    {
        const double backdrop[3] = {0.5, 0.25, 1.0};
        const double source[3] = {0.5, 0.5, 0.2};
        qwc_blend_rgb(QWC_BLEND_MULTIPLY, backdrop, source, out);
        CHECK(out[0] == 0.25 && out[1] == 0.125 && out[2] == 0.2);
        qwc_blend_rgb(QWC_BLEND_SCREEN, backdrop, source, out);
        CHECK(out[0] == 0.75 && out[1] == 0.625 && out[2] == 1.0);
        qwc_blend_rgb(QWC_BLEND_DARKEN, backdrop, source, out);
        CHECK(out[0] == 0.5 && out[1] == 0.25 && out[2] == 0.2);
        qwc_blend_rgb(QWC_BLEND_LIGHTEN, backdrop, source, out);
        CHECK(out[0] == 0.5 && out[1] == 0.5 && out[2] == 1.0);
        qwc_blend_rgb(QWC_BLEND_DIFFERENCE, backdrop, source, out);
        CHECK(out[0] == 0.0 && out[1] == 0.25 && NEAR(out[2], 0.8, 1e-15));
        qwc_blend_rgb(QWC_BLEND_EXCLUSION, backdrop, source, out);
        CHECK(NEAR(out[0], 0.5, 1e-15) && NEAR(out[1], 0.5, 1e-15) &&
              NEAR(out[2], 0.8, 1e-15));
        {
            const double endpoint_backdrop[3] = {0.0, 0.0, 1.0};
            const double endpoint_source[3] = {1.0, 1.0, 0.0};
            qwc_blend_rgb(QWC_BLEND_COLOR_DODGE, endpoint_backdrop,
                          endpoint_source, out);
            CHECK(out[0] == 0.0 && out[1] == 0.0 && out[2] == 1.0);
            qwc_blend_rgb(QWC_BLEND_COLOR_BURN, endpoint_backdrop,
                          endpoint_source, out);
            CHECK(out[0] == 0.0 && out[1] == 0.0 && out[2] == 1.0);
            {
                const double mid_backdrop[3] = {0.5, 0.25, 0.75};
                const double mid_source[3] = {0.5, 0.5, 0.5};
                qwc_blend_rgb(QWC_BLEND_COLOR_DODGE, mid_backdrop,
                              mid_source, out);
                CHECK(out[0] == 1.0 && out[1] == 0.5 && out[2] == 1.0);
                qwc_blend_rgb(QWC_BLEND_COLOR_BURN, mid_backdrop,
                              mid_source, out);
                CHECK(out[0] == 0.0 && out[1] == 0.0 && out[2] == 0.5);
            }
        }
        {
            const double red[3] = {1.0, 0.0, 0.0};
            const double green[3] = {0.0, 1.0, 0.0};
            const double hue_green = 0.3 + 0.41 * 0.3 / 0.59;
            qwc_blend_rgb(QWC_BLEND_HUE, red, green, out);
            CHECK(out[0] == 0.0 && NEAR(out[1], hue_green, 1e-12) &&
                  out[2] == 0.0);
            qwc_blend_rgb(QWC_BLEND_SATURATION, red, green, out);
            CHECK(out[0] == 1.0 && out[1] == 0.0 && out[2] == 0.0);
            qwc_blend_rgb(QWC_BLEND_COLOR, red, green, out);
            CHECK(out[0] == 0.0 && NEAR(out[1], hue_green, 1e-12) &&
                  out[2] == 0.0);
            qwc_blend_rgb(QWC_BLEND_LUMINOSITY, red, green, out);
            CHECK(out[0] == 1.0 && NEAR(out[1], 0.59 - 0.3 * 0.41 / 0.7,
                                         1e-12) &&
                  NEAR(out[2], out[1], 1e-12));
        }
        {
            static const double expected[16][3] = {
                {0.1, 0.7, 0.6}, {0.08, 0.28, 0.12},
                {0.82, 0.82, 0.68}, {0.64, 0.56, 0.24},
                {0.1, 0.4, 0.2}, {0.8, 0.7, 0.6},
                {0.8888888888888888, 1.0, 0.5},
                {0.0, 0.14285714285714285, 0.0},
                {0.16, 0.64, 0.36}, {0.672, 0.4929822129215013, 0.2496},
                {0.7, 0.3, 0.4}, {0.74, 0.54, 0.56},
                {0.089, 0.689, 0.589}, {0.8, 0.4, 0.2},
                {0.089, 0.689, 0.589}, {0.811, 0.411, 0.211}
            };
            const double mid_backdrop[3] = {0.8, 0.4, 0.2};
            const double mid_source[3] = {0.1, 0.7, 0.6};
            int m;
            for (m = 0; m < 16; ++m) {
                qwc_blend_rgb(m, mid_backdrop, mid_source, out);
                CHECK(NEAR(out[0], expected[m][0], 1e-9) &&
                      NEAR(out[1], expected[m][1], 1e-9) &&
                      NEAR(out[2], expected[m][2], 1e-9));
            }
        }
        qwc_blend_rgb(QWC_BLEND_NORMAL, backdrop, source, out);
        CHECK(out[0] == 0.5 && out[1] == 0.5 && out[2] == 0.2);
        qwc_blend_rgb(QWC_BLEND_UNKNOWN, backdrop, source, out);
        CHECK(out[0] == 0.5 && out[1] == 0.5 && out[2] == 0.2);
        qwc_blend_rgb(999, backdrop, source, out);
        CHECK(out[0] == 0.5 && out[1] == 0.5 && out[2] == 0.2);
    }
    {
        const double vals[] = {0.0, 0.25, 0.5, 0.75, 1.0};
        size_t m;
        size_t bi;
        size_t si;
        for (m = 0u; m <= (size_t)QWC_BLEND_UNKNOWN; m++) {
            for (bi = 0u; bi < 5u; bi++) {
                for (si = 0u; si < 5u; si++) {
                    const double backdrop[3] = {vals[bi], vals[(bi + si) % 5u], vals[si]};
                    const double source[3] = {vals[si], vals[(si + 2u) % 5u], vals[bi]};
                    int c;
                    qwc_blend_rgb((int)m, backdrop, source, out);
                    for (c = 0; c < 3; c++) {
                        CHECK(isfinite(out[c]) && out[c] >= -1e-12 && out[c] <= 1.0 + 1e-12);
                    }
                }
            }
        }
    }
    for (i = 0u; i < 1u; i++) { (void)i; }
}

static void test_lab_cal(void) {
    static const double d50[3] = {0.9642, 1.0, 0.8249};
    static const double identity[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    static const double gamma1[3] = {1.0, 1.0, 1.0};
    static const double bad_gamma[3] = {0.0, -2.0, -0.5};
    uint8_t lab[3];
    uint8_t rgb1[6] = {255, 255, 255, 0, 0, 0};
    uint8_t rgb2[6] = {255, 255, 255, 0, 0, 0};
    uint8_t gray[3] = {255, 128, 0};
    uint8_t converted1[9];
    uint8_t converted2[9];

    qwc_lab_to_rgb(100.0, 0.0, 0.0, d50, lab);
    CHECK(lab[0] > 240u && lab[1] > 240u && lab[2] > 240u);
    qwc_lab_to_rgb(0.0, 0.0, 0.0, NULL, lab);
    CHECK(lab[0] == 0u && lab[1] == 0u && lab[2] == 0u);

    qwc_calrgb_convert(rgb1, 2u, d50, identity, gamma1);
    qwc_calrgb_convert(rgb2, 2u, d50, identity, bad_gamma);
    CHECK(memcmp(rgb1, rgb2, sizeof(rgb1)) == 0);
    CHECK(rgb1[0] >= 250u && rgb1[1] >= 250u && rgb1[2] >= 250u);
    CHECK(rgb1[3] == 0u && rgb1[4] == 0u && rgb1[5] == 0u);
    {
        uint8_t fallback[6] = {255, 0, 128, 64, 32, 200};
        uint8_t explicit_gamma[6];
        memcpy(explicit_gamma, fallback, sizeof(fallback));
        qwc_calrgb_convert(fallback, 2u, NULL, NULL, NULL);
        qwc_calrgb_convert(explicit_gamma, 2u, NULL, NULL, gamma1);
        CHECK(memcmp(fallback, explicit_gamma, sizeof(fallback)) == 0);
    }

    qwc_calgray_convert(gray, converted1, 3u, d50, 1.0);
    qwc_calgray_convert(gray, converted2, 3u, d50, 0.0);
    CHECK(memcmp(converted1, converted2, sizeof(converted1)) == 0);
    CHECK(converted1[0] >= 250u && converted1[1] >= 250u && converted1[2] >= 250u);
    CHECK(converted1[3] > 170u && converted1[3] < 200u);
    CHECK(converted1[6] == 0u && converted1[7] == 0u && converted1[8] == 0u);
    qwc_calgray_convert(gray, converted2, 3u, NULL, 1.0);
    CHECK(memcmp(converted1, converted2, sizeof(converted1)) == 0);
}

static void test_rgb_icc(void) {
    Profile p;
    size_t size;
    uint8_t samples[12] = {0, 0, 0, 255, 255, 255, 255, 0, 0, 64, 128, 255};
    uint8_t untouched[12];
    uint8_t converted[12];
    memcpy(untouched, samples, sizeof(samples));
    size = make_rgb_profile(&p, 2.0);
    qwc_icc_convert_rgb(samples, 4u, p.data, size);
    CHECK(samples[0] == 0u && samples[1] == 0u && samples[2] == 0u);
    CHECK(samples[3] >= 250u && samples[4] >= 240u && samples[5] >= 250u);
    CHECK(memcmp(samples, untouched, sizeof(samples)) != 0);

    memcpy(converted, samples, sizeof(samples));
    qwc_icc_convert_rgb(converted, 4u, p.data, 100u);
    CHECK(memcmp(converted, samples, sizeof(samples)) == 0);
    memcpy(converted, untouched, sizeof(samples));
    qwc_icc_convert_rgb(converted, 0u, p.data, size);
    CHECK(memcmp(converted, untouched, sizeof(samples)) == 0);
}

static void test_gray_icc(void) {
    Profile p;
    uint8_t samples[4] = {0, 64, 128, 255};
    uint8_t bad[4] = {1, 2, 3, 4};
    size_t size = make_gray_profile(&p, 2.0);
    CHECK(qwc_icc_convert_gray(samples, 4u, p.data, size) == 1);
    CHECK(samples[0] == 0u);
    CHECK(samples[1] >= 68u && samples[1] <= 76u);
    CHECK(samples[2] >= 132u && samples[2] <= 142u);
    CHECK(samples[3] == 255u);
    CHECK(qwc_icc_convert_gray(bad, 4u, p.data, 20u) == 0);
    CHECK(bad[0] == 1u && bad[3] == 4u);
}

static size_t make_cmyk_mft(Profile *p, const char *type) {
    uint8_t tag[768];
    size_t header = strcmp(type, "mft1") == 0 ? 48u : 52u;
    size_t clut_values = 16u * 3u;
    size_t i;
    memset(tag, 0, sizeof(tag));
    memcpy(tag, type, 4u);
    tag[8] = 4u;
    tag[9] = 3u;
    tag[10] = 2u;
    if (header == 52u) {
        put_u16(tag + 48u, 2u);
        put_u16(tag + 50u, 2u);
        for (i = 0u; i < 4u; i++) {
            put_u16(tag + 52u + i * 4u, 0u);
            put_u16(tag + 52u + i * 4u + 2u, 65535u);
        }
        for (i = 0u; i < clut_values; i++) {
            put_u16(tag + header + 16u + i * 2u, 32768u);
        }
        for (i = 0u; i < 3u; i++) {
            size_t base = header + 16u + clut_values * 2u + i * 4u;
            put_u16(tag + base, 0u);
            put_u16(tag + base + 2u, 65535u);
        }
        profile_init(p);
        profile_add(p, "A2B0", tag, header + 16u + clut_values * 2u + 12u);
    } else {
        for (i = 0u; i < clut_values; i++) {
            tag[header + i] = 128u;
        }
        profile_init(p);
        profile_add(p, "A2B0", tag, header + clut_values);
    }
    return profile_finish(p);
}

static size_t make_cmyk_mab_or_mba(Profile *p, int mba) {
    uint8_t tag[256];
    size_t clut_offset = 32u;
    size_t values = 16u * 3u;
    size_t i;
    memset(tag, 0, sizeof(tag));
    memcpy(tag, mba ? "mBA " : "mAB ", 4u);
    tag[8] = 4u;
    tag[9] = 3u;
    put_u32(tag + 12u, 0u);
    put_u32(tag + 16u, 0u);
    put_u32(tag + 20u, 0u);
    put_u32(tag + 24u, (uint32_t)clut_offset);
    put_u32(tag + 28u, 0u);
    tag[clut_offset] = 2u;
    tag[clut_offset + 1u] = 2u;
    tag[clut_offset + 2u] = 2u;
    tag[clut_offset + 3u] = 2u;
    tag[clut_offset + 4u] = mba ? 0u : 2u;
    if (mba) {
        for (i = 0u; i < values; i++) {
            tag[clut_offset + 5u + i] = 128u;
        }
        profile_init(p);
        profile_add(p, "A2B0", tag, clut_offset + 5u + values);
    } else {
        for (i = 0u; i < values; i++) {
            put_u16(tag + clut_offset + 5u + i * 2u, 32768u);
        }
        profile_init(p);
        profile_add(p, "A2B0", tag, clut_offset + 5u + values * 2u);
    }
    return profile_finish(p);
}

static void test_cmyk_icc(void) {
    Profile p;
    size_t size;
    uint8_t original[16];
    uint8_t samples[16];
    size_t i;
    for (i = 0u; i < sizeof(original); i++) original[i] = (uint8_t)(i * 17u);

    memcpy(samples, original, sizeof(samples));
    size = make_cmyk_mab_or_mba(&p, 1);
    CHECK(qwc_icc_convert_cmyk(samples, 4u, p.data, size) == 1);
    CHECK(samples[0] >= 185u && samples[0] <= 191u);
    CHECK(samples[1] >= 180u && samples[1] <= 192u);
    CHECK(samples[2] >= 202u && samples[2] <= 214u);

    memcpy(samples, original, sizeof(samples));
    size = make_cmyk_mab_or_mba(&p, 0);
    CHECK(qwc_icc_convert_cmyk(samples, 4u, p.data, size) == 1);
    CHECK(samples[0] >= 185u && samples[0] <= 191u);
    CHECK(samples[1] >= 180u && samples[1] <= 192u);
    CHECK(samples[2] >= 202u && samples[2] <= 214u);

    memcpy(samples, original, sizeof(samples));
    size = make_cmyk_mft(&p, "mft1");
    CHECK(qwc_icc_convert_cmyk(samples, 4u, p.data, size) == 1);
    CHECK(samples[0] >= 183u && samples[0] <= 196u);

    memcpy(samples, original, sizeof(samples));
    size = make_cmyk_mft(&p, "mft2");
    CHECK(qwc_icc_convert_cmyk(samples, 4u, p.data, size) == 1);
    CHECK(samples[0] >= 183u && samples[0] <= 196u);

    memcpy(samples, original, sizeof(samples));
    size = make_gray_profile(&p, 2.0);
    CHECK(qwc_icc_convert_cmyk(samples, 4u, p.data, size) == 0);
    CHECK(memcmp(samples, original, sizeof(samples)) == 0);
}

static void test_rgb_mab(void) {
    Profile p;
    uint8_t tag[256];
    uint8_t samples[6] = {0, 0, 0, 255, 128, 64};
    uint8_t untouched[6] = {10, 20, 30, 40, 50, 60};
    uint8_t bad[6];
    size_t i;
    size_t size;
    memset(tag, 0, sizeof(tag));
    memcpy(tag, "mAB ", 4u);
    tag[8] = 3u;
    tag[9] = 3u;
    put_u32(tag + 12u, 0u);
    put_u32(tag + 16u, 0u);
    put_u32(tag + 20u, 0u);
    put_u32(tag + 24u, 32u);
    put_u32(tag + 28u, 0u);
    tag[32] = 2u;
    tag[33] = 2u;
    tag[34] = 2u;
    tag[35] = 2u;
    for (i = 0u; i < 8u * 3u; i++) {
        put_u16(tag + 36u + i * 2u, 16384u);
    }
    profile_init(&p);
    profile_add(&p, "A2B0", tag, 36u + 8u * 3u * 2u);
    size = profile_finish(&p);
    CHECK(qwc_icc_convert_rgb_mab(samples, 2u, p.data, size) == 1);
    CHECK(samples[0] == samples[3] && samples[1] == samples[4] &&
          samples[2] == samples[5]);
    CHECK(samples[0] != untouched[0]);
    memcpy(bad, untouched, sizeof(bad));
    CHECK(qwc_icc_convert_rgb_mab(bad, 2u, p.data, 20u) == 0);
    CHECK(memcmp(bad, untouched, sizeof(bad)) == 0);
    CHECK(qwc_icc_convert_rgb_mab(NULL, 2u, p.data, size) == 0);
    profile_init(&p);
    profile_add(&p, "A2B0", (const uint8_t *)"xxxx", 4u);
    size = profile_finish(&p);
    memcpy(bad, untouched, sizeof(bad));
    CHECK(qwc_icc_convert_rgb_mab(bad, 2u, p.data, size) == 0);
    CHECK(memcmp(bad, untouched, sizeof(bad)) == 0);
}

int main(void) {
    test_version_channel_paint_blend();
    test_lab_cal();
    test_rgb_icc();
    test_gray_icc();
    test_cmyk_icc();
    test_rgb_mab();
    if (failures != 0) {
        fprintf(stderr, "color_test: %d failures out of %d checks\n", failures, checks);
        return 1;
    }
    printf("color_test: %d checks passed\n", checks);
    return 0;
}
