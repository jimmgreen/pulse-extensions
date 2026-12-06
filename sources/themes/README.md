# Official visual package sources

The manifest, SVGs, and wallpaper images under `pulse.themes.official/` are the exact bytes in the signed `pulse.themes.official-2.0.0.pulse-ext` release archive.

Version 2.0.0 consolidates and replaces the six earlier standalone packs with three redesigned dual-look themes imported from Pulse `examples/themes`:

- `tide` (雾潮: 晨雾 / 夜潮) — `wall/mist.jpg` + `wall/tide.jpg`, frosted panels (`panelTransparency: 45`, `wallpaperBlur: 18`), `tide` layout, `tide-files` icons
- `oat` (燕麦: 燕麦 / 可可) — `wall/paper.jpg` + `wall/cocoa.jpg`, solid warm paper aesthetic, `oat` layout, `oat-files` icons
- `aurora` (极光: 晨曦 / 极夜) — `wall/aurora-dawn.jpg` + `wall/aurora-night.jpg`, acrylic with cool aurora wallpapers, `aurora` layout, `aurora-files` icons

These sources are licensed under the accompanying Apache License 2.0 (`LICENSE` in this directory).

Use a matching Pulse SDK/host (`1.0.63+` with dual-look accents & bundled wallpaper support):

    python tools/extensions/pulse_ext.py --pulse <compatible-pulse.exe> --json pack <source>/manifest.json --output <id>-<version>.pulse-ext

Before signing, inspect the ZIP to verify it contains only `manifest.json`, `package.json`, the 12 declared `icons/*.svg` files, and the 6 declared `wall/*.jpg` wallpapers, and verify with `tools/catalog.py` and `tools/visual_package.py`.
