# Changelog

## Latest — in production (`main`)
- New example app, `examples/showcase`: every feature on six pages, for GTK 3 and GTK 4; `--check` tests them and saves the screens.
- GTK 4, fixed: text in a widget that had never been on screen (another notebook tab, a stack page) kept the size of the previous window when it was first opened.
- Passes all 15,347 cases of the AppDimens [conformance kit](https://github.com/bodenberg/appdimens/tree/main/conformance), checked in CI (`tests/conformance`).
- Core, new: `ad_mm_sp/ad_cm_sp/ad_inch_sp`, `ad_cm_px/ad_inch_px`, `ad_radius_from_diameter/_circumference`, `ad_resize_steps/_at/_search`, `ad_input_sanitize/_same`.
- Core, fixed: resize never tries more than 4,096 candidates, and a huge range no longer overflows an integer; fixed-point factors below zero round to the nearest.
- Core, faster: `ad_metrics_init` runs `log` and `pow` once per axis (3 times faster on a PC, 9 times fewer instructions on a Cortex-M0 without libm), with bit-identical tables.
- Custom strategies, fixed: JSON and formulas load when the application's locale has a decimal comma (pt_BR, de_DE…), where even the presets were missing; a blank id is refused; `adc_decode_strategy` no longer leaves a strategy pointing to freed memory; `adc_dp` notices a change of only device type, orientation, smallest width or multi-window in a snapshot rebuilt in place; calls with more than 64 arguments use them all; very deep input and lack of memory are errors, not crashes.
- Custom strategies, lighter: evaluating a formula takes about 0.7 KB of stack instead of 3.6 KB (Cortex-M4); replaced strategies are freed by `adc_reset`.
- Custom scaling strategies: `appdimens_custom.h` (C99 single header, C++ compatible) ports `appdimens-dynamic` library-custom — shared JSON document, text formulas, code factors/formulas, rules, built-ins and presets; `adc_dp/adc_sp/adc_px`; `tests/test_custom.c` reproduces the 540-case cross-platform fixture.

## 3.2.0 — first release
- Portable C99 single-header core `appdimens.h` (float/double, freestanding no-libm, Q16.16 fixed point, C++ compatible).
- `AppDimensScope` GObject for GTK 3.22+ and GTK 4: window size, fractional scale, monitor DPI, text scaling, tiled windows; frame-clock driven updates with oscillation guard.
- Responsive GTK CSS templates (`16sdp` → px), Pango helpers, string expressions.
- Meson (+ GObject Introspection) and CMake builds, pkg-config, CI on Linux/macOS/Windows (core) and GTK 3/4 under ASan/UBSan.
