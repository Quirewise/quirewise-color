# Quirewise Color

Quirewise Color is the dependency-free C11 color-math package of the Quirewise
document stack. It extracts the pure RGB/Gray/CMYK ICC and Lab conversions,
CalRGB/CalGray math, paint component mapping, channel quantization and
separable blend-mode formulas used by the PDF SDK.

**Version** `0.1.0`, ABI `1`, Apache-2.0 License. Resource dictionary
parsing, color-space selection and image decoding remain in format libraries;
this package bundles no ICC profile, font, or third-party table.

## Quick start

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix /some/empty/prefix
```

Use `-DQUIREWISE_COLOR_BUILD_SHARED=ON` for a shared library. Consumers use:

```cmake
find_package(QuirewiseColor CONFIG REQUIRED)
target_link_libraries(app PRIVATE Quirewise::Color)
```

```c
#include "quirewise/color/color.h"

double out[3];
qwc_blend_rgb(QWC_BLEND_MULTIPLY, backdrop, source, out);
uint8_t rgb[3];
qwc_lab_to_rgb(100.0, 0.0, 0.0, NULL, rgb);
```

## Contract summary

- Every function is reentrant and thread-safe; there is no global state or I/O
  and only libc/libm is required. Legacy entry points (all calls listed above)
  do not allocate. The M8-A1 status-returning ICC conversions may allocate one
  bounded temporary buffer so a failure leaves caller samples unchanged.
- Array arguments are caller-owned and borrowed for the call. In-place ICC
  sample conversion is explicitly supported. Outputs are unchanged when a
  converter reports unsupported/invalid input.
- ICC conversions intentionally implement the existing documented subset
  (matrix/TRC RGB, Gray kTRC, CMYK A2B0 mBA/mAB/mft1/mft2, RGB A2B0 mAB) with
  the same fallback order and arithmetic as the SDK implementation. This is
  not a general ICC conformance engine.
- Blend modes 0..15 follow the extracted separable formulas; normal, unknown
  and out-of-range modes copy source to output.
- Numeric constants and data provenance are itemized in
  [docs/COLOR-DATA.md](docs/COLOR-DATA.md).

See [docs/API.md](docs/API.md) and [CHANGELOG.md](CHANGELOG.md).

## M8-A1 status APIs (append-only, ABI 1)

`qwc_lab_to_rgb_ex`, `qwc_xyz_to_rgb_ex`, `qwc_calrgb_convert_ex` and
`qwc_calgray_convert_ex` accept an explicit white point and a `QwcAdaptation`
(`NONE`, `COMPONENT`, or `BRADFORD`) and return `QwcStatus`; the legacy
functions above keep their documented historical behavior. `qwc_icc_validate`,
`qwc_icc_convert_rgb_ex`, `qwc_icc_convert_gray_ex` and
`qwc_icc_convert_cmyk_ex` validate the ICC header, colour space/PCS and every
used curve/tag before changing samples. RGB and Gray curves accept `curv`
(count 0/1/table) and parametric `para` types 0..4; unsupported, truncated,
missing, or bad-header inputs return a distinguishable status and leave samples
unchanged. RGB profiles may use matrix/TRC or an A2B0 `mAB` LUT; RGB A2B0
`mBA` is explicitly unsupported (returned as `QWC_E_UNSUPPORTED_PROFILE`);
CMYK uses the existing A2B0 `mBA`/`mAB`/`mft1`/`mft2` subset. P3 and Adobe RGB are supported through
caller-supplied, licensed ICC profiles (the package bundles none).

`qwc_transfer_srgb_encode/decode`, `qwc_transfer_pq_eotf/oetf` (normalised to
10000 cd/m2) and `qwc_transfer_hlg_oetf/inverse_oetf` provide explicit
transfer-function primitives. HLG OOTF, display tone mapping, rendering
intent/black-point adaptation and named P3/Adobe RGB profiles are not implied;
all inputs to the new transfer APIs must be finite values in `[0,1]`.

## Tests

The C suite synthesizes tiny in-memory ICC profiles (RGB matrix/TRC, Gray
kTRC, CMYK mft1/mft2/mAB/mBA and RGB mAB), checks valid conversions and
invalid-profile preservation, exercises Lab/CalRGB/CalGray, all blend modes
over a grid, and channel/paint edge cases. The C++ smoke test and fresh-prefix
install-consumer test build external C11/C++11 consumers without unrelated
Quirewise libraries.

## Attribution

Quirewise Color is licensed under [Apache-2.0](LICENSE). Earlier Quirewise code retains the following notice.

```text
MIT License

Copyright (c) 2026 Quirewise contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
