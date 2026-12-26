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

- Every function is reentrant and thread-safe. There is no allocator, global
  state, or I/O; only libc/libm is required.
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
