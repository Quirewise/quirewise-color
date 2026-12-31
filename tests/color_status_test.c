/* Status/whitepoint/ICC regression tests. Reference vectors are synthetic
 * self-authored inputs. */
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

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xffu);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v & 0xffu);
}

static void put_s15(uint8_t *p, double value)
{
    put_u32(p, (uint32_t)(int32_t)(value * 65536.0));
}

typedef struct Profile {
    uint8_t data[4096];
    size_t cursor;
    uint32_t count;
} Profile;

static void profile_init(Profile *p, const char *class_sig,
                         const char *color_space, const char *pcs)
{
    memset(p, 0, sizeof(*p));
    p->data[8] = 2u;
    p->data[9] = 0x10u;
    memcpy(p->data + 12u, class_sig, 4u);
    memcpy(p->data + 16u, color_space, 4u);
    memcpy(p->data + 20u, pcs, 4u);
    memcpy(p->data + 36u, "acsp", 4u);
    p->cursor = 512u;
}

static void profile_add(Profile *p, const char *signature,
                        const uint8_t *tag, size_t length)
{
    uint8_t *entry = p->data + 132u + (size_t)p->count * 12u;
    size_t at = (p->cursor + 3u) & ~(size_t)3u;
    CHECK(p->count < 24u);
    CHECK(entry + 12u <= p->data + p->cursor);
    CHECK(at + length <= sizeof(p->data));
    memcpy(entry, signature, 4u);
    put_u32(entry + 4u, (uint32_t)at);
    put_u32(entry + 8u, (uint32_t)length);
    memcpy(p->data + at, tag, length);
    p->cursor = at + length;
    p->count++;
}

static size_t profile_finish(Profile *p)
{
    put_u32(p->data, (uint32_t)p->cursor);
    put_u32(p->data + 128u, p->count);
    return p->cursor;
}

static void xyz_tag(uint8_t out[20], double x, double y, double z)
{
    memset(out, 0, 20u);
    memcpy(out, "XYZ ", 4u);
    put_s15(out + 8u, x);
    put_s15(out + 12u, y);
    put_s15(out + 16u, z);
}

static size_t gamma_curve(uint8_t out[14], double gamma)
{
    memset(out, 0, 14u);
    memcpy(out, "curv", 4u);
    put_u32(out + 8u, 1u);
    put_u16(out + 12u, (uint16_t)(gamma * 256.0 + 0.5));
    return 14u;
}

static size_t para_curve(uint8_t out[16], uint16_t type, double gamma)
{
    memset(out, 0, 16u);
    memcpy(out, "para", 4u);
    put_u16(out + 8u, type);
    put_s15(out + 12u, gamma);
    return 16u;
}

static size_t para_srgb_curve(uint8_t out[32])
{
    static const double params[5] = {
        2.4, 1.0 / 1.055, 0.055 / 1.055, 1.0 / 12.92, 0.04045
    };
    size_t i;
    memset(out, 0, 32u);
    memcpy(out, "para", 4u);
    put_u16(out + 8u, 3u);
    for (i = 0u; i < 5u; ++i) {
        put_s15(out + 12u + i * 4u, params[i]);
    }
    return 32u;
}

static size_t make_rgb_profile(Profile *p, int mode)
{
    uint8_t xyz[3][20];
    uint8_t curve[3][40];
    size_t lengths[3];
    size_t i;
    profile_init(p, "mntr", "RGB ", "XYZ ");
    if (mode == 4) {
        xyz_tag(xyz[0], 0.4360747, 0.2225045, 0.0139322);
        xyz_tag(xyz[1], 0.3850649, 0.7168786, 0.0971045);
        xyz_tag(xyz[2], 0.1430804, 0.0606169, 0.7141733);
    } else {
        xyz_tag(xyz[0], 1.0, 0.0, 0.0);
        xyz_tag(xyz[1], 0.0, 1.0, 0.0);
        xyz_tag(xyz[2], 0.0, 0.0, 1.0);
    }
    for (i = 0u; i < 3u; ++i) {
        profile_add(p, i == 0u ? "rXYZ" : (i == 1u ? "gXYZ" : "bXYZ"),
                    xyz[i], 20u);
    }
    for (i = 0u; i < 3u; ++i) {
        if (mode == 0) {
            lengths[i] = gamma_curve(curve[i], 2.2);
        } else if (mode == 1) {
            lengths[i] = para_curve(curve[i], 0u, 2.2);
        } else if (mode == 2 && i == 0u) {
            memset(curve[i], 0, 20u);
            memcpy(curve[i], "curv", 4u);
            put_u32(curve[i] + 8u, 256u);
            lengths[i] = 20u;
        } else if (mode == 3 && i == 0u) {
            lengths[i] = para_curve(curve[i], 9u, 2.2);
        } else if (mode == 4) {
            lengths[i] = para_srgb_curve(curve[i]);
        } else {
            lengths[i] = gamma_curve(curve[i], 2.2);
        }
        profile_add(p, i == 0u ? "rTRC" : (i == 1u ? "gTRC" : "bTRC"),
                    curve[i], lengths[i]);
    }
    return profile_finish(p);
}

static size_t make_gray_profile(Profile *p, int use_para)
{
    uint8_t curve[16];
    size_t length;
    profile_init(p, "mntr", "GRAY", "XYZ ");
    length = use_para ? para_curve(curve, 0u, 2.2)
                      : gamma_curve(curve, 2.2);
    profile_add(p, "kTRC", curve, length);
    return profile_finish(p);
}

static void test_lab_status(void)
{
    static const double d50[3] = {0.96422, 1.0, 0.82521};
    static const double d65[3] = {0.95047, 1.0, 1.08883};
    static const double custom[3] = {0.7, 0.8, 0.9};
    static const double zero[3] = {0.0, 1.0, 1.0};
    uint8_t out[3] = {9u, 9u, 9u};

    CHECK(strcmp(qwc_status_name(QWC_OK), "ok") == 0);
    CHECK(strcmp(qwc_status_name(QWC_E_BAD_HEADER), "bad_header") == 0);
    CHECK(qwc_lab_to_rgb_ex(50.0, 40.0, -20.0, d50, QWC_ADAPT_BRADFORD, out) == QWC_OK);
    CHECK(out[0] == 171u && out[1] == 90u && out[2] == 154u);
    CHECK(qwc_lab_to_rgb_ex(50.0, 40.0, -20.0, d65, QWC_ADAPT_BRADFORD, out) == QWC_OK);
    CHECK(out[0] == 169u && out[1] == 92u && out[2] == 154u);
    CHECK(qwc_lab_to_rgb_ex(50.0, 40.0, -20.0, custom, QWC_ADAPT_BRADFORD, out) == QWC_OK);
    CHECK(out[0] == 166u && out[1] == 96u && out[2] == 154u);
    CHECK(qwc_lab_to_rgb_ex(50.0, 40.0, -20.0, NULL, QWC_ADAPT_BRADFORD, out) == QWC_OK);
    CHECK(out[0] == 171u && out[1] == 90u && out[2] == 154u);
    out[0] = out[1] = out[2] = 9u;
    CHECK(qwc_lab_to_rgb_ex(50.0, NAN, -20.0, d50, QWC_ADAPT_BRADFORD, out) == QWC_E_NONFINITE);
    CHECK(out[0] == 9u && out[1] == 9u && out[2] == 9u);
    CHECK(qwc_lab_to_rgb_ex(50.0, 40.0, -20.0, zero, QWC_ADAPT_BRADFORD, out) == QWC_E_INVALID_ARGUMENT);
    CHECK(qwc_lab_to_rgb_ex(50.0, 40.0, -20.0, d50, (QwcAdaptation)9, out) == QWC_E_INVALID_ARGUMENT);
    CHECK(qwc_lab_to_rgb_ex(50.0, 40.0, -20.0, d50, QWC_ADAPT_BRADFORD, NULL) == QWC_E_INVALID_ARGUMENT);
    {
        double xyz[3] = {0.96422, 1.0, 0.82521};
        CHECK(qwc_xyz_to_rgb_ex(xyz, d50, QWC_ADAPT_BRADFORD, out) == QWC_OK);
        CHECK(out[0] == 255u && out[1] == 255u && out[2] == 255u);
    }
}

static void test_cal_status(void)
{
    static const uint8_t rgb_input[21] = {
        0, 0, 0, 255, 255, 255, 128, 64, 200, 255, 0, 0, 0, 255, 0,
        0, 0, 255, 50, 100, 150
    };
    static const uint8_t rgb_product[21] = {
        0, 0, 0, 255, 249, 244, 243, 8, 233, 255, 0, 76, 0, 255, 0,
        0, 44, 255, 0, 199, 196
    };
    static const uint8_t rgb_bradford[21] = {
        0, 0, 0, 255, 255, 255, 223, 59, 241, 255, 0, 65, 0, 255, 0,
        0, 60, 255, 0, 201, 205
    };
    static const uint8_t gray_input[6] = {0, 32, 64, 128, 192, 255};
    static const uint8_t gray_product[18] = {
        0, 0, 0, 48, 48, 48, 91, 91, 91, 162, 162, 162, 225, 225, 225,
        255, 255, 255
    };
    static const uint8_t gray_bradford[18] = {
        0, 0, 0, 43, 43, 43, 81, 81, 81, 146, 146, 146, 203, 203, 203,
        255, 255, 255
    };
    static const double d50[3] = {0.96422, 1.0, 0.82521};
    static const double bad_white[3] = {0.0, 1.0, 1.089};
    static const double white[3] = {0.7, 0.8, 0.9};
    uint8_t buf[21];
    uint8_t gray[18];

    memcpy(buf, rgb_input, sizeof(buf));
    CHECK(qwc_calrgb_convert_ex(buf, 7u, NULL, NULL, NULL, QWC_ADAPT_COMPONENT) == QWC_OK);
    CHECK(memcmp(buf, rgb_product, sizeof(buf)) == 0);
    memcpy(buf, rgb_input, sizeof(buf));
    CHECK(qwc_calrgb_convert_ex(buf, 7u, NULL, NULL, NULL, QWC_ADAPT_BRADFORD) == QWC_OK);
    CHECK(memcmp(buf, rgb_bradford, sizeof(buf)) == 0);
    memcpy(buf, rgb_input, sizeof(buf));
    CHECK(qwc_calrgb_convert_ex(buf, 7u, bad_white, NULL, NULL, QWC_ADAPT_BRADFORD) ==
          QWC_E_INVALID_ARGUMENT);
    CHECK(memcmp(buf, rgb_input, sizeof(buf)) == 0);
    CHECK(qwc_calrgb_convert_ex(buf, 7u, NULL, NULL, NULL, (QwcAdaptation)9) ==
          QWC_E_INVALID_ARGUMENT);

    CHECK(qwc_calgray_convert_ex(gray_input, gray, 6u, white, 1.8,
                                 QWC_ADAPT_COMPONENT) == QWC_OK);
    CHECK(memcmp(gray, gray_product, sizeof(gray)) == 0);
    CHECK(qwc_calgray_convert_ex(gray_input, gray, 6u, white, 1.8,
                                 QWC_ADAPT_BRADFORD) == QWC_OK);
    CHECK(memcmp(gray, gray_bradford, sizeof(gray)) == 0);
    memset(gray, 0xEE, sizeof(gray));
    CHECK(qwc_calgray_convert_ex(gray_input, gray, 6u, bad_white, 1.0,
                                 QWC_ADAPT_BRADFORD) == QWC_E_INVALID_ARGUMENT);
    CHECK(gray[0] == 0xEEu && gray[17] == 0xEEu);
    CHECK(qwc_calgray_convert_ex(gray_input, gray, 6u, d50, 1.0, QWC_ADAPT_NONE) == QWC_OK);
}

static void test_icc_rgb_status(void)
{
    static const uint8_t input[9] = {0, 0, 0, 255, 255, 255, 128, 64, 200};
    static const uint8_t expected[9] = {0, 0, 0, 255, 252, 255, 154, 0, 235};
    Profile p;
    uint8_t buf[9];
    uint8_t bad[9];
    size_t size;
    size_t i;

    size = make_rgb_profile(&p, 0);
    CHECK(qwc_icc_validate(p.data, size) == QWC_OK);
    memcpy(buf, input, sizeof(buf));
    CHECK(qwc_icc_convert_rgb_ex(buf, 3u, p.data, size) == QWC_OK);
    CHECK(memcmp(buf, expected, sizeof(buf)) == 0);
    CHECK(qwc_icc_convert_rgb_ex(NULL, 0u, p.data, size) == QWC_OK);

    size = make_rgb_profile(&p, 1);
    memcpy(buf, input, sizeof(buf));
    CHECK(qwc_icc_convert_rgb_ex(buf, 3u, p.data, size) == QWC_OK);
    CHECK(memcmp(buf, expected, sizeof(buf)) == 0);

    size = make_rgb_profile(&p, 4);
    buf[0] = 0u; buf[1] = 128u; buf[2] = 255u;
    CHECK(qwc_icc_convert_rgb_ex(buf, 1u, p.data, size) == QWC_OK);
    CHECK(buf[0] == 0u && buf[1] == 128u && buf[2] == 255u);

    size = make_rgb_profile(&p, 2);
    memset(buf, 0xA5, sizeof(buf));
    memcpy(bad, buf, sizeof(buf));
    CHECK(qwc_icc_convert_rgb_ex(buf, 3u, p.data, size) == QWC_E_TRUNCATED_TAG);
    CHECK(memcmp(buf, bad, sizeof(buf)) == 0);

    size = make_rgb_profile(&p, 3);
    memcpy(buf, input, sizeof(buf));
    memcpy(bad, buf, sizeof(buf));
    CHECK(qwc_icc_convert_rgb_ex(buf, 3u, p.data, size) == QWC_E_UNSUPPORTED_CURVE);
    CHECK(memcmp(buf, bad, sizeof(buf)) == 0);

    size = make_rgb_profile(&p, 0);
    p.data[36] = 0u;
    memcpy(buf, input, sizeof(buf));
    memcpy(bad, buf, sizeof(buf));
    CHECK(qwc_icc_validate(p.data, size) == QWC_E_BAD_HEADER);
    CHECK(qwc_icc_convert_rgb_ex(buf, 3u, p.data, size) == QWC_E_BAD_HEADER);
    CHECK(memcmp(buf, bad, sizeof(buf)) == 0);
    size = make_rgb_profile(&p, 0);
    put_u32(p.data, (uint32_t)size - 1u);
    CHECK(qwc_icc_validate(p.data, size) == QWC_E_BAD_HEADER);
    CHECK(qwc_icc_validate(p.data, 100u) == QWC_E_BAD_HEADER);
    CHECK(qwc_icc_validate(NULL, size) == QWC_E_INVALID_ARGUMENT);
    size = make_rgb_profile(&p, 0);
    put_u32(p.data + 128u, 0xFFFFFFFFu);
    CHECK(qwc_icc_validate(p.data, size) == QWC_E_TRUNCATED_TAG);

    profile_init(&p, "mntr", "CMYK", "XYZ ");
    {
        uint8_t xyz[20];
        uint8_t curve[14];
        size_t lengths[3];
        xyz_tag(xyz, 1.0, 0.0, 0.0);
        profile_add(&p, "rXYZ", xyz, 20u);
        xyz_tag(xyz, 0.0, 1.0, 0.0);
        profile_add(&p, "gXYZ", xyz, 20u);
        xyz_tag(xyz, 0.0, 0.0, 1.0);
        profile_add(&p, "bXYZ", xyz, 20u);
        for (i = 0u; i < 3u; ++i) {
            lengths[i] = gamma_curve(curve, 2.2);
            profile_add(&p, i == 0u ? "rTRC" : (i == 1u ? "gTRC" : "bTRC"),
                        curve, lengths[i]);
        }
        size = profile_finish(&p);
        CHECK(qwc_icc_validate(p.data, size) == QWC_OK);
        memcpy(buf, input, sizeof(buf));
        CHECK(qwc_icc_convert_rgb_ex(buf, 3u, p.data, size) == QWC_E_UNSUPPORTED_PROFILE);
    }
}

static void test_icc_gray_and_cmyk_status(void)
{
    static const uint8_t gray_input[6] = {0, 32, 64, 128, 192, 255};
    static const uint8_t gray_expected[6] = {0, 26, 62, 129, 193, 255};
    Profile p;
    uint8_t buf[6];
    uint8_t bad[6];
    size_t size;

    size = make_gray_profile(&p, 0);
    memcpy(buf, gray_input, sizeof(buf));
    CHECK(qwc_icc_convert_gray_ex(buf, 6u, p.data, size) == QWC_OK);
    CHECK(memcmp(buf, gray_expected, sizeof(buf)) == 0);
    size = make_gray_profile(&p, 1);
    memcpy(buf, gray_input, sizeof(buf));
    CHECK(qwc_icc_convert_gray_ex(buf, 6u, p.data, size) == QWC_OK);
    CHECK(memcmp(buf, gray_expected, sizeof(buf)) == 0);
    {
        static const double type4[7] = {1.5, 1.0, 0.0, 0.5972, 0.2, 0.05, 0.02};
        static const uint8_t type4_expected[6] = {39, 87, 116, 171, 218, 255};
        uint8_t curve[40];
        size_t j;
        memset(curve, 0, sizeof(curve));
        memcpy(curve, "para", 4u);
        put_u16(curve + 8u, 4u);
        for (j = 0u; j < 7u; ++j) {
            put_s15(curve + 12u + j * 4u, type4[j]);
        }
        profile_init(&p, "mntr", "GRAY", "XYZ ");
        profile_add(&p, "kTRC", curve, sizeof(curve));
        size = profile_finish(&p);
        memcpy(buf, gray_input, sizeof(buf));
        CHECK(qwc_icc_convert_gray_ex(buf, 6u, p.data, size) == QWC_OK);
        CHECK(memcmp(buf, type4_expected, sizeof(buf)) == 0);
    }
    size = make_gray_profile(&p, 0);
    p.data[36] = 0u;
    memcpy(buf, gray_input, sizeof(buf));
    memcpy(bad, buf, sizeof(buf));
    CHECK(qwc_icc_convert_gray_ex(buf, 6u, p.data, size) == QWC_E_BAD_HEADER);
    CHECK(memcmp(buf, bad, sizeof(buf)) == 0);
    {
        profile_init(&p, "mntr", "GRAY", "XYZ ");
        size = profile_finish(&p);
        memcpy(buf, gray_input, sizeof(buf));
        memcpy(bad, buf, sizeof(buf));
        CHECK(qwc_icc_convert_gray_ex(buf, 6u, p.data, size) == QWC_E_MISSING_TAG);
        CHECK(memcmp(buf, bad, sizeof(buf)) == 0);
    }
    {
        uint8_t a2b0[4] = {'x', 'x', 'x', 'x'};
        profile_init(&p, "prtr", "CMYK", "XYZ ");
        profile_add(&p, "A2B0", a2b0, sizeof(a2b0));
        size = profile_finish(&p);
        memcpy(buf, gray_input, sizeof(buf));
        memcpy(bad, buf, sizeof(buf));
        CHECK(qwc_icc_convert_cmyk_ex(buf, 1u, p.data, size) == QWC_E_UNSUPPORTED_PROFILE);
        CHECK(memcmp(buf, bad, sizeof(buf)) == 0);
        profile_init(&p, "prtr", "CMYK", "XYZ ");
        size = profile_finish(&p);
        CHECK(qwc_icc_convert_cmyk_ex(buf, 1u, p.data, size) == QWC_E_MISSING_TAG);
    }
}

static void test_transfer_primitives(void)
{
    double value = 1.0;
    CHECK(qwc_transfer_srgb_decode(0.5, &value) == QWC_OK);
    CHECK(fabs(value - 0.21404114048223255) < 1e-12);
    CHECK(qwc_transfer_srgb_encode(0.5, &value) == QWC_OK);
    CHECK(fabs(value - 0.7353569830524495) < 1e-12);
    CHECK(qwc_transfer_srgb_decode(-0.1, &value) == QWC_E_INVALID_ARGUMENT);
    CHECK(qwc_transfer_srgb_decode(NAN, &value) == QWC_E_NONFINITE);
    CHECK(qwc_transfer_srgb_decode(0.5, NULL) == QWC_E_INVALID_ARGUMENT);

    CHECK(qwc_transfer_pq_eotf(0.0, &value) == QWC_OK && value == 0.0);
    CHECK(qwc_transfer_pq_eotf(0.5, &value) == QWC_OK);
    CHECK(fabs(value - 0.009224570899406526) < 1e-12);
    CHECK(qwc_transfer_pq_oetf(value, &value) == QWC_OK);
    CHECK(fabs(value - 0.5) < 1e-9);
    CHECK(qwc_transfer_pq_eotf(1.0, &value) == QWC_OK);
    CHECK(fabs(value - 1.0) < 1e-12);
    CHECK(qwc_transfer_pq_eotf(1.1, &value) == QWC_E_INVALID_ARGUMENT);

    CHECK(qwc_transfer_hlg_oetf(0.0, &value) == QWC_OK && value == 0.0);
    CHECK(qwc_transfer_hlg_inverse_oetf(0.0, &value) == QWC_OK && value == 0.0);
    CHECK(qwc_transfer_hlg_inverse_oetf(0.6, &value) == QWC_OK);
    CHECK(fabs(value - 0.12799624479311988) < 1e-12);
    CHECK(qwc_transfer_hlg_oetf(value, &value) == QWC_OK);
    CHECK(fabs(value - 0.6) < 1e-12);
    CHECK(qwc_transfer_hlg_inverse_oetf(1.0, &value) == QWC_OK);
    CHECK(fabs(value - 1.0000000269348075) < 1e-12);
    CHECK(qwc_transfer_hlg_oetf(-0.1, &value) == QWC_E_INVALID_ARGUMENT);
    CHECK(qwc_transfer_hlg_inverse_oetf(NAN, &value) == QWC_E_NONFINITE);
}

int main(void)
{
    test_lab_status();
    test_cal_status();
    test_icc_rgb_status();
    test_icc_gray_and_cmyk_status();
    test_transfer_primitives();
    if (failures != 0) {
        fprintf(stderr, "color_status_test: %d failures out of %d checks\n",
                failures, checks);
        return 1;
    }
    printf("color_status_test: %d checks passed\n", checks);
    return 0;
}
