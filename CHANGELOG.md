# Quirewise Color changelog

## Unreleased — M8-A1 status APIs (ABI 1)

Append-only status-returning Lab/XYZ/CalRGB/CalGray conversions with explicit
white points and adaptation, strict ICC header/curve validation with parametric
`curv`/`para` support, status-returning RGB/Gray/CMYK ICC conversions that
leave samples unchanged on failure, and sRGB/PQ/HLG transfer primitives.
Legacy entry points and their ABI behavior are unchanged. RGB A2B0 mAB and
CMYK A2B0 mBA/mAB/mft1/mft2 support are exposed through the checked APIs (RGB
A2B0 mBA returns explicit unsupported); rendering intent,
black-point/rendering-intent conformance and display tone mapping remain out
of scope.

## 0.1.0

Convert Lab, calibrated colors and the documented Gray, RGB and CMYK ICC profile subsets. Apply separable blend modes and channel quantization. See [the data provenance notes](docs/COLOR-DATA.md) for the constants and formulas.

This first release exposes library ABI 1. See the [API reference](docs/API.md) for the supported operations and limits.
