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

## M8-A1 additions (new status APIs only)

| Item | Location | Origin and license assessment |
|---|---|---|
| CIE D50 `(0.96422,1,0.82521)`, D65 `(0.95047,1,1.08883)`, D65 Cal default `(0.9505,1,1.089)` | `color_status.c` | Standard colorimetric constants implemented from published definitions; legacy D50 `(0.9642,1,0.8249)` remains for legacy calls. |
| D50-adapted sRGB RGB-to-XYZ matrix `(0.4360747,0.3850649,0.1430804; 0.2225045,0.7168786,0.0606169; 0.0139322,0.0971045,0.7141733)` and its inverse | `color_status.c` | Standard sRGB/D50 matrix used by the independent reference and published colorimetry; numeric constants, no external file copied. Legacy `color_icc.c` keeps its historical inverse constants. |
| Bradford cone matrix `(0.8951,0.2664,-0.1614; -0.7502,1.7135,0.0367; 0.0389,-0.0685,1.0296)` and its inverse | `color_status.c` | Standard Bradford chromatic-adaptation matrix from published colorimetry; independently checked against the review reference. |
| PQ constants `m1=2610/16384`, `m2=2523/4096*128`, `c1=3424/4096`, `c2=2413/4096*32`, `c3=2392/4096*32` | `color_status.c` | SMPTE ST 2084/BT.2100 transfer-function definition; output normalised to 10000 cd/m2. |
| HLG `a=0.17883277`, `b=1-4a`, `c=0.5-a*ln(4a)` | `color_status.c` | ARIB STD-B67/BT.2100 scene OETF definition; OOTF/display mapping is outside this API. |
| ICC `para` types 0..4 curve formulas | `color_status.c` | Implemented from the ICC.1 parametricCurveType definition; no profile or table is bundled. |

The independent reference values, including invalid-profile negatives and
HDR vectors, are self-authored synthetic test inputs; no third-party code or
profile data was copied into this repository.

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
