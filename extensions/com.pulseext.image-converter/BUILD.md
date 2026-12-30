# com.pulseext.image-converter — build instructions

The catalog folder only carries the entry and the licence; the extension is a native
Pulse plugin built from the C++ sources listed below. This document is the reproducible
build path, so reviewers can rebuild the exact `1.0.0` package.

## Sources

| Path | Role |
| --- | --- |
| `plugin.cpp` | `PulsePluginEntryV1` entry, command registration, dialogs, task/staging wiring |
| `src/image_codec.{h,cpp}` | WIC / libwebp / lunasvg decode and encode, ICO multi-size packing |
| `src/external_decoders.{h,cpp}` | Job Object + pipe drivers for FFmpeg, modern image pack, RAW pack |
| `src/hdr_tonemap.{h,cpp}` | HDR/EXR tonemapping helpers |
| `src/image_types.h` | Shared pixel and option types |
| `strings.tsv` → `strings.gen.hpp` | Localised UI strings (`pulse_ext.py strings`) |
| `tests/image_converter_test.cpp` | Standalone codec self-test |
| `CMakeLists.txt` | Static libwebp + lunasvg, core static lib, plugin DLL, self-test |

Third-party code is vendored, not committed here:

- libwebp `v1.5.0` — `a4d7a715337ded4451fec90ff8ce79728e04126c` (BSD-3-Clause)
- lunasvg `v2.4.1` — `4166d0cccfc059b39d5ecfc372524375e59448f9` (MIT)

## Requirements

- Windows 10 1607 or later, x64
- Visual Studio 2022 or newer with the x64 C++ toolset (C++20, `/permissive-`)
- CMake 3.25 or newer, Ninja
- Python 3.8 or newer
- Pulse Native SDK, `PULSE_SDK_PREVIEW == 3` (host `1.0.61` or newer)

## 1. Vendor the third-party libraries

```bat
git clone https://chromium.googlesource.com/webm/libwebp third_party/libwebp
git -C third_party/libwebp checkout a4d7a715337ded4451fec90ff8ce79728e04126c
git clone https://github.com/sammycage/lunasvg third_party/lunasvg
git -C third_party/lunasvg checkout 4166d0cccfc059b39d5ecfc372524375e59448f9
```

`CMakeLists.txt` builds both as static libraries (`BUILD_SHARED_LIBS=OFF`,
`LUNASVG_BUILD_STATIC`, every webp CLI target off) and links the static CRT
(`MultiThreaded`), so the shipped DLL has no external dependency.

## 2. Compile

Run from an x64 Visual Studio developer prompt:

```bat
python <sdk>\tools\extensions\pulse_ext.py --json build <project> --config Release --sdk-root <sdk>
```

`PULSE_SDK_INCLUDE` defaults to the SDK path in `CMakeLists.txt`; pass
`-DPULSE_SDK_INCLUDE=<sdk>\sdk\native\include` to override it.

## 3. Test

```bat
build\image_converter_test.exe
python <sdk>\tools\extensions\pulse_ext.py --json test <project> --smoke-commands --strict-resources
python <sdk>\tools\extensions\pulse_ext.py --json test <project> --omit-experimental-ui
```

## 4. Manifest, package, signature

```bat
python <sdk>\tools\extensions\pulse_ext.py --json native-manifest manifest.json ^
    --library build\Release\com_pulseext_image_converter.dll --output dist\manifest.json
python <sdk>\tools\extensions\pulse_ext.py --json pack dist\manifest.json ^
    --output out\com.pulseext.image-converter.pulse-ext
python <sdk>\tools\pulse_sign.py sign-manifest dist\manifest.json ^
    --private-key <publisher.private.blob> ^
    --output out\com.pulseext.image-converter.pulse-ext.sig.json
```

The signature covers the raw bytes of the packaged `manifest.json`; regenerating the
manifest invalidates it. The private key never leaves the publisher machine and is not
in any repository.

## 5. Verify the release assets

```bat
python tools/catalog.py validate --download --only com.pulseext.image-converter
```

## Licences and third-party notices

- This plugin: Apache License 2.0 — see `LICENSE` in this folder.
- libwebp 1.5.0: BSD-3-Clause, Copyright (c) 2010 Google Inc. — full text in
  `third_party/libwebp/COPYING` of the build tree.
- lunasvg 2.4.1: MIT, Copyright (c) 2020 Nwutobo Samuel Ugochukwu — full text in
  `third_party/lunasvg/LICENSE` of the build tree.

HEIC/HEIF/AVIF/JXL/EXR/HDR/QOI, camera RAW and remaining container formats are decoded
by the Pulse modern image pack, the Pulse RAW pack or a detected FFmpeg build. Those
components are not redistributed with this package; the plugin only invokes them when
the user has them installed.
