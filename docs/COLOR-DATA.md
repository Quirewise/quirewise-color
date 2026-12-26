# Color constants and data provenance audit

Scope: `quirewise-color` 0.1.0, extracted from project-authored PDF SDK source
`view/src/pdf_view_color.c` and `raster/src/pdf_raster_color.c` in the
Quirewise PDF SDK. No external source file, library,
generated table, ICC profile, font, or package was copied into this repository.

## Itemized constants and formulas

| Item | Location in extraction | Origin and license assessment |
|---|---|---|
| D50-adapted sRGB inverse matrix `3.1338561, -1.6168667, -0.4906146; -0.9787684, 1.9161415, 0.0334540; 0.0719453, -0.2289914, 1.4052427` | `color_icc.c`, used by RGB/Lab/XYZ paths | Numeric matrix already present in the project's SDK code; standard colorimetric conversion constants. Facts/derived numbers, no creative table expression. Retained unchanged for bit-identical behavior under project Apache-2.0 license. |
| D50 white factors `0.9642, 1.0, 0.8249` and sRGB matrix RGB-to-XYZ | `color_icc.c` | Existing project code constants; derived from sRGB primaries/white point. No external profile data embedded. |
| sRGB transfer values `0.0031308`, `12.92`, `1.055`, `2.4`, `0.055` | `color_icc.c` | Existing project code; standard sRGB encoding formula. |
| Lab thresholds `0.008856`, `16/116`, `7.787`, divisors `500`, `200`, `116` | `color_icc.c` | Existing project code; standard CIE Lab formula constants. |
| Gray/Cal defaults `0.9505, 1.0, 1.089`, D50 `0.9642, 1.0, 0.8249` | `color_icc.c` | Existing project code; standard illuminant values. |
| Brightness/saturation weights `0.3, 0.59, 0.11` | `color_math.c` | Existing project-authored PDF blend helper values; preserved exactly, even though they are rounded display-luminance weights. |
| 16 separable blend mode formulas and clamp rules | `color_math.c` | Existing project-authored C formulas from `pdf_raster_color.c`; no external implementation or table imported. |

## Not included

- No `.icc`/`.icm` profile, LUT file, font, or corpora asset is installed by
  this repository. Callers supply ICC bytes at runtime.
- The PDF package's `assets/sRGB.icc` is now a self-authored Apache-2.0 profile
  (2,612 bytes, SHA-256 `7448a50cb249b617ae92f2c0cff4568c5d917c25b628d363afbe7020e9e724af`),
  documented in `libraries/quirewise-pdf/THIRD_PARTY_NOTICES.md`; the earlier
  HP-copyright profile was removed. It remains outside this extraction and is
  not bundled by Color.
- No third-party dependency is linked by the Color target; Linux links only
  libc/libm.

## Limits of this audit

This is a local provenance and license-boundary check by the implementers, not
an independent legal opinion or ICC conformance certification. The output must
continue to be compared bit-for-bit with the old SDK implementations; any
future added table or profile requires its own source and license entry here.
