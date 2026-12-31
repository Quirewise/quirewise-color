# Quirewise Color 0.1 public API

Header: `quirewise/color/color.h`. Target: `Quirewise::Color`. Version
`0.1.0`, ABI `1`.

## General rules

Pure C11 plus libm. No dependency on Core/Types/PDF/SDK/IR/codecs, no I/O,
no mutable global state. Legacy entry points do not allocate; the M8-A1
status ICC conversions may allocate one temporary result buffer. Functions
are reentrant and thread-safe; arrays are caller-owned and borrowed only for
the call.
`qwc_version_number()` is `0x000100`, `qwc_version_string()` is `"0.1.0"`,
`qwc_abi_version()` is `1`.

## Quantization, paint and blend

- `uint8_t qwc_channel_u8(double value)` computes `value*255+0.5`, clamps
  values <=0 to 0 and >=255 to 255, then truncates to `uint8_t`.
- `qwc_paint_to_rgb(color, components, out_rgb)` supports 1 component (gray),
  3 (RGB), and 4 (CMYK: `(1-c)*(1-k)`). Results clamp to `[0,1]`. NULL, zero,
  or unsupported component counts yield black; the legacy undefined read for
  count 2 is not reproduced.
- `qwc_blend_rgb(mode, backdrop, source, out)` accepts triples in `[0,1]`.
  `mode` uses `QwcBlendMode` values 0..16: NORMAL/UNKNOWN (and out-of-range)
  copy source; 1..15 compute Multiply, Screen, Overlay, Darken, Lighten,
  ColorDodge, ColorBurn, HardLight, SoftLight, Difference, Exclusion, Hue,
  Saturation, Color, Luminosity. `out` may alias `source` but not a partial
  backdrop. Inputs outside `[0,1]` are not clamped by this function.

## Lab and CalRGB/CalGray

- `qwc_lab_to_rgb(L,a,b,white,out)` writes three encoded sRGB bytes. The
  extracted formula uses fixed D50 factors (`0.9642,1.0,0.8249`); the `white`
  argument is accepted (including NULL) and currently ignored. This is a
  0.x behavior-preserving extraction, not a general ICC Lab engine.
- `qwc_calrgb_convert(samples,count,white,matrix,gamma)` converts `count` RGB
  triples in place. `matrix` is 9 row-major doubles; `gamma` has 3 entries.
  NULL selects legacy defaults: white `(0.9505,1,1.089)`, identity matrix,
  gamma 1. Non-positive gamma entries become 1.0. White normalization uses
  D50 `(0.9642,1.0,0.8249)` with non-positive white components replaced by
  those defaults. Output is encoded sRGB.
- `qwc_calgray_convert(gray,rgb,count,white,gamma)` reads `count` gray bytes
  and writes `count` RGB triples in place-safe distinct buffers (may `rgb`
  equal `gray`? Not guaranteed: the loop reads `gray[i]` before writing
  `rgb[i*3]`; with overlapping starts later gray reads can be overwritten.
  Provide distinct buffers; NULL white uses the same default, gamma<=0
  becomes 1.0, and white Y<=0 becomes 1.0).

## ICC conversions

All profile inputs are caller-supplied complete big-endian ICC bytes; no
profile files are bundled. Tag tables are bounds-checked by the extracted
subset. Unsupported tags or malformed layout leave samples unchanged.

- `qwc_icc_convert_rgb(samples,count,profile,size)`: in-place RGB8 conversion
  using `rXYZ/gXYZ/bXYZ` and `rTRC/gTRC/bTRC`. Curves support count 0
  identity, count 1 u8Fixed8 gamma, or sampled 16-bit table linear
  interpolation. Missing/invalid tags are a no-op (`void`).
- `qwc_icc_convert_rgb_mab(rgb,count,profile,size)`: returns 1 when A2B0 has
  usable `mAB ` with in=3/out=3, optional A/M/B curves, optional 3x3 matrix
  and 3D CLUT (8- or 16-bit values as accepted by the legacy parser), then
  writes sRGB; returns 0 for unsupported/malformed input.
- `qwc_icc_convert_cmyk(cmyk,count,profile,size)`: returns 1 when a converter
  is applied. Tries A2B0 in order `mBA `, `mAB `, then `mft2`/`mft1` mft
  path (the legacy order calls the mft2 code first then mft1; both are
  evaluated by signature). Input occupies `count*4` bytes; output RGB8 is
  written into the first `count*3` bytes. On 0 return no bytes change.
- `qwc_icc_convert_gray(gray,count,profile,size)`: returns 1 when kTRC is a
  usable `curv` tag (identity, gamma, or sampled table) and converts to
  encoded sRGB; returns 0 otherwise.

The fallback order, table interpolation, clipping, fixed D50-to-sRGB matrix
and output rounding are behavior-preserving extractions. Unsupported ICC
features are explicit limits, not silently approximated beyond legacy
behavior.

## Versioning

No public structs; enum values are stable in ABI 1. New functions/enums may
be appended; incompatible behavior or signature changes require a version and
migration note. Prototype 0.x releases make no long-term compatibility
promise.

## M8-A1 status and transfer APIs (appended, ABI 1)

`qwc_status_name(status)` names every `QwcStatus` value. The status-returning
functions write their output only on `QWC_OK`; `QWC_E_INVALID_ARGUMENT`,
`QWC_E_NONFINITE`, `QWC_E_BAD_HEADER`, `QWC_E_BAD_PROFILE`,
`QWC_E_MISSING_TAG`, `QWC_E_TRUNCATED_TAG`, `QWC_E_UNSUPPORTED_PROFILE`,
`QWC_E_UNSUPPORTED_CURVE`, and `QWC_E_LIMIT` distinguish failure classes.

- `qwc_lab_to_rgb_ex(L,a,b,white,adaptation,out)` and
  `qwc_xyz_to_rgb_ex(xyz,white,adaptation,out)` honour a non-NULL finite
  positive white point (NULL means D50) and adapt to the D50 PCS with
  `QWC_ADAPT_NONE`, `QWC_ADAPT_COMPONENT`, or `QWC_ADAPT_BRADFORD`. The legacy
  `qwc_lab_to_rgb` remains unchanged: it ignores `white` and uses the
  historical D50 constants. New APIs use the standard CIE Lab inverse and
  independent-reference D50 sRGB matrix.
- `qwc_calrgb_convert_ex`/`qwc_calgray_convert_ex` add an adaptation argument
  to CalRGB/CalGray. `QWC_ADAPT_COMPONENT` reproduces the legacy product bytes;
  `QWC_ADAPT_BRADFORD` interprets the matrix/white as an absolute colour space
  and adapts to D50, requiring a positive finite white. `count` for CalRGB is
  the number of RGB triples; for CalGray it is the number of gray bytes.
- `qwc_icc_validate(profile,size)` checks the exact profile size field, `acsp`
  signature, ICC major version 2 or 4, standard device class, and tag table
  bounds. It does not claim that every tag type is supported.
- `qwc_icc_convert_rgb_ex`, `qwc_icc_convert_gray_ex` and
  `qwc_icc_convert_cmyk_ex` validate the profile, colour space and PCS, then
  validate every used tag/curve before conversion. RGB accepts matrix/TRC
  (`curv` or `para` types 0..4) and A2B0 `mAB` LUT profiles; RGB A2B0 `mBA`
  returns explicit `QWC_E_UNSUPPORTED_PROFILE`; Gray
  accepts `kTRC` `curv`/`para`; CMYK accepts the existing A2B0
  `mBA`/`mAB`/`mft1`/`mft2` subset. A missing tag, bad header, truncated
  table/curve, unsupported para type, or malformed profile returns the
  corresponding status and leaves caller samples untouched. Temporary buffers
  use the C heap; allocation/overflow failure returns `QWC_E_LIMIT`.
- `qwc_transfer_srgb_encode/decode` implement IEC 61966-2-1 sRGB.
  `qwc_transfer_pq_eotf/oetf` implement SMPTE ST 2084/BT.2100 with the
  EOTF result normalised to 10000 cd/m2. `qwc_transfer_hlg_oetf/inverse_oetf`
  implement the ARIB STD-B67/BT.2100 scene OETF and inverse; HLG OOTF, tone
  mapping and display adaptation are outside this API. All these primitives
  require finite inputs in `[0,1]`; HLG inverse signal 1 may produce
  1.0000000269 scene-linear and the OETF then rejects that out-of-domain
  input.

Limits: ICC rendering intent, black-point compensation, full profile
conformance, RGB A2B0 mBA, valid profiles with A/M/B curves plus matrix beyond
the existing LUT subset, named P3/Adobe RGB primaries without a caller profile, and HDR
tone mapping are not implemented by this ABI. Callers supply complete ICC
profiles under their own licence. The old void/int entry points remain legacy
compatibility behavior; new production consumers must use the status APIs.
