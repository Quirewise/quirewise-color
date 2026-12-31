#ifndef QUIREWISE_COLOR_COLOR_H
#define QUIREWISE_COLOR_COLOR_H

/*
 * Quirewise Color - dependency-free C11 colour transforms and blend math.
 *
 * Version 0.1.0, ABI 1. Pure C11; no allocator, no I/O, no mutable global
 * state and no dependency on PDF, Core, Types, IR, any codec or third-party
 * library. Every function is reentrant and thread-safe. Inputs are borrowed
 * for the call; in-place sample conversion is allowed where explicitly stated.
 *
 * Scope of this extraction:
 * - integer channel quantisation and paint component -> RGB conversion;
 * - separable PDF blend-mode formulas for backdrop/source triples in [0,1];
 * - sRGB transfer/encoding constants, D50-adapted sRGB matrix, Lab -> sRGB;
 * - RGB matrix/TRC ICC profiles, Gray kTRC conversion, CMYK A2B0 through
 *   mBA/mAB/mft1/mft2 lookup tables and RGB A2B0 mAB curves/CLUT/matrix;
 * - CalRGB/CalGray math with caller-supplied white point, matrix and gamma.
 *
 * Resource dictionaries, object parsing, colour-space selection and stream
 * decoding remain format-library responsibilities. The library bundles no ICC
 * profile, font, or third-party table data. See docs/COLOR-DATA.md.
 */

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#  if defined(QUIREWISE_COLOR_SHARED)
#    if defined(QUIREWISE_COLOR_EXPORTS)
#      define QWC_API __declspec(dllexport)
#    else
#      define QWC_API __declspec(dllimport)
#    endif
#  else
#    define QWC_API
#  endif
#elif defined(__GNUC__) && defined(QUIREWISE_COLOR_SHARED)
#  define QWC_API __attribute__((visibility("default")))
#else
#  define QWC_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define QWC_VERSION_MAJOR 0
#define QWC_VERSION_MINOR 1
#define QWC_VERSION_PATCH 0
#define QWC_VERSION_STRING "0.1.0"
#define QWC_ABI_VERSION 1u

/* Separable PDF blend-mode identifiers. Values 0..16 match the existing PDF
 * render/raster contract; values 0 and 16 and all unknown values return the
 * source unchanged. */
typedef enum QwcBlendMode {
    QWC_BLEND_NORMAL = 0,
    QWC_BLEND_MULTIPLY = 1,
    QWC_BLEND_SCREEN = 2,
    QWC_BLEND_OVERLAY = 3,
    QWC_BLEND_DARKEN = 4,
    QWC_BLEND_LIGHTEN = 5,
    QWC_BLEND_COLOR_DODGE = 6,
    QWC_BLEND_COLOR_BURN = 7,
    QWC_BLEND_HARD_LIGHT = 8,
    QWC_BLEND_SOFT_LIGHT = 9,
    QWC_BLEND_DIFFERENCE = 10,
    QWC_BLEND_EXCLUSION = 11,
    QWC_BLEND_HUE = 12,
    QWC_BLEND_SATURATION = 13,
    QWC_BLEND_COLOR = 14,
    QWC_BLEND_LUMINOSITY = 15,
    QWC_BLEND_UNKNOWN = 16
} QwcBlendMode;

QWC_API unsigned int qwc_version_number(void);
QWC_API const char *qwc_version_string(void);
QWC_API uint32_t qwc_abi_version(void);

/* Quantises value * 255 + 0.5 to uint8_t with clamping to [0,255]. */
QWC_API uint8_t qwc_channel_u8(double value);

/* Computes the separable blend result for one RGB triple. backdrop, source
 * and out each address three doubles; out may alias source but must not
 * alias backdrop partially. Inputs outside [0,1] are used as supplied; the
 * standard PDF formulas apply. mode is a QwcBlendMode value; unknown values
 * copy source to out. */
QWC_API void qwc_blend_rgb(int mode, const double backdrop[3],
                           const double source[3], double out[3]);

/* Converts paint components to clamped RGB: 1 component is gray, 3 are RGB,
 * 4 are CMYK with (1-c)*(1-k). NULL/zero or unsupported counts yield black. */
QWC_API void qwc_paint_to_rgb(const double *color, size_t components,
                              double out_rgb[3]);

/* CIE Lab -> sRGB; writes 3 encoded bytes. white (3 values) may be NULL or
 * any pointer: the extracted legacy formula normalises with fixed D50 factors
 * (0.9642, 1.0, 0.8249) and currently ignores this argument. */
QWC_API void qwc_lab_to_rgb(double L, double a, double b,
                            const double white[3], uint8_t out[3]);

/* RGB matrix/TRC ICC profile conversion in place. Supports rXYZ/gXYZ/bXYZ and
 * rTRC/gTRC/bTRC curves; on missing/invalid tags samples stay unchanged. */
QWC_API void qwc_icc_convert_rgb(uint8_t *samples, size_t count,
                                 const uint8_t *profile, size_t size);

/* RGB A2B0 mAB conversion in place. Returns 1 when applied, 0 when the
 * profile/tag is unsupported or invalid (samples then stay unchanged). */
QWC_API int qwc_icc_convert_rgb_mab(uint8_t *rgb, size_t count,
                                    const uint8_t *profile, size_t size);

/* CMYK 4-byte samples -> 3-byte sRGB within the same buffer (caller supplies
 * at least count*4 bytes). Tries A2B0 mBA, mAB, mft1, then mft2. Returns 1
 * when a converter applied, 0 when none is usable. */
QWC_API int qwc_icc_convert_cmyk(uint8_t *cmyk, size_t count,
                                 const uint8_t *profile, size_t size);

/* Gray kTRC -> sRGB. Returns 0 when no usable kTRC curv tag exists. */
QWC_API int qwc_icc_convert_gray(uint8_t *gray, size_t count,
                                 const uint8_t *profile, size_t size);

/* CalRGB: linearise each sample with gamma[c], multiply by row-major matrix,
 * normalise against D50 using white, then encode to sRGB. NULL white/matrix/
 * gamma select the documented defaults. Non-positive gamma becomes 1.0;
 * non-positive white components use defaults. */
QWC_API void qwc_calrgb_convert(uint8_t *samples, size_t count,
                                const double white[3],
                                const double matrix[9],
                                const double gamma[3]);

/* CalGray: linearise gray with gamma, derive X/Y/Z from the Y luminance and
 * D50 white, then encode to sRGB. NULL white uses the default; non-positive
 * gamma becomes 1.0; a non-positive white Y uses 1.0. */
QWC_API void qwc_calgray_convert(const uint8_t *gray, uint8_t *rgb,
                                 size_t count, const double white[3],
                                 double gamma);

/* ------------------------------------------------------------------------- */
/* M8-A1 append-only status APIs (ABI 1; existing calls above stay legacy)   */
/* ------------------------------------------------------------------------- */

typedef enum QwcStatus {
    QWC_OK = 0,
    QWC_E_INVALID_ARGUMENT = 1,
    QWC_E_NONFINITE = 2,
    QWC_E_BAD_HEADER = 3,
    QWC_E_BAD_PROFILE = 4,
    QWC_E_MISSING_TAG = 5,
    QWC_E_TRUNCATED_TAG = 6,
    QWC_E_UNSUPPORTED_PROFILE = 7,
    QWC_E_UNSUPPORTED_CURVE = 8,
    QWC_E_LIMIT = 9
} QwcStatus;

QWC_API const char *qwc_status_name(QwcStatus status);

/* How a colour expressed relative to 'white' is adapted to the D50 PCS:
 *   QWC_ADAPT_NONE      no chromatic adaptation; XYZ is interpreted as D50;
 *   QWC_ADAPT_COMPONENT per-component scaling D50/white (legacy Cal semantics);
 *   QWC_ADAPT_BRADFORD  Bradford cone-response adaptation to D50. */
typedef enum QwcAdaptation {
    QWC_ADAPT_NONE = 0,
    QWC_ADAPT_COMPONENT = 1,
    QWC_ADAPT_BRADFORD = 2
} QwcAdaptation;

/* New Lab/XYZ conversion with an explicit white point (NULL means D50) and
 * adaptation. Unlike legacy qwc_lab_to_rgb(), the white argument is honoured.
 * out is written only on QWC_OK; non-finite input returns QWC_E_NONFINITE. */
QWC_API QwcStatus qwc_lab_to_rgb_ex(double L, double a, double b,
                                    const double white[3],
                                    QwcAdaptation adaptation,
                                    uint8_t out[3]);
QWC_API QwcStatus qwc_xyz_to_rgb_ex(const double xyz[3],
                                    const double white[3],
                                    QwcAdaptation adaptation,
                                    uint8_t out[3]);

/* CalRGB/CalGray with explicit adaptation. white/matrix/gamma NULL select the
 * legacy defaults ([0.9505,1,1.089], identity, 1). COMPONENT reproduces the
 * legacy product semantics byte-for-byte; BRADFORD uses a positive finite
 * white point and adapts absolute XYZ to D50. */
QWC_API QwcStatus qwc_calrgb_convert_ex(uint8_t *samples, size_t count,
                                        const double white[3],
                                        const double matrix[9],
                                        const double gamma[3],
                                        QwcAdaptation adaptation);
QWC_API QwcStatus qwc_calgray_convert_ex(const uint8_t *gray, uint8_t *rgb,
                                         size_t count, const double white[3],
                                         double gamma,
                                         QwcAdaptation adaptation);

/* ICC validation and status-returning conversions. Header size/signature,
 * tag table bounds, colour space/PCS, and every curve used by matrix/TRC are
 * validated before samples are changed. 'para' curve types 0..4 and 'curv'
 * count 0/1/table are supported by the RGB and Gray entry points. A failure
 * leaves samples unchanged. count==0 still validates the profile. */
QWC_API QwcStatus qwc_icc_validate(const uint8_t *profile, size_t size);
QWC_API QwcStatus qwc_icc_convert_rgb_ex(uint8_t *samples, size_t count,
                                         const uint8_t *profile, size_t size);
QWC_API QwcStatus qwc_icc_convert_gray_ex(uint8_t *gray, size_t count,
                                          const uint8_t *profile, size_t size);
QWC_API QwcStatus qwc_icc_convert_cmyk_ex(uint8_t *cmyk, size_t count,
                                          const uint8_t *profile, size_t size);

/* Transfer-function primitives. Inputs/outputs are finite normalized values in
 * [0,1]; out is written only on QWC_OK. PQ is normalized to 10000 cd/m2 as in
 * B's independent HDR reference; HLG is the ARIB STD-B67/BT.2100 scene OETF
 * and its inverse (no OOTF or display tone mapping is implied). */
QWC_API QwcStatus qwc_transfer_srgb_decode(double encoded, double *linear);
QWC_API QwcStatus qwc_transfer_srgb_encode(double linear, double *encoded);
QWC_API QwcStatus qwc_transfer_pq_eotf(double code, double *linear);
QWC_API QwcStatus qwc_transfer_pq_oetf(double linear, double *code);
QWC_API QwcStatus qwc_transfer_hlg_oetf(double linear, double *encoded);
QWC_API QwcStatus qwc_transfer_hlg_inverse_oetf(double encoded, double *linear);

#ifdef __cplusplus
}
#endif

#endif /* QUIREWISE_COLOR_COLOR_H */
