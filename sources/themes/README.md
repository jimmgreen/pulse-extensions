# Official visual package sources

The manifests and SVGs in these directories are the exact bytes in the signed release archives. The original standalone sources originate in Pulse's examples/themes (source tree d50ed98; official package IDs assigned here). The active store listing is the combined pulse.themes.official package: five color themes, their layouts and icons, and the separately selectable Line icons. The six standalone source directories and their historical release assets remain available. These sources are licensed under the accompanying Apache License 2.0. This license applies to this source subtree.

Use the matching Pulse SDK and a host with theme/layout/iconTheme manifest support:

    python tools/extensions/pulse_ext.py --pulse <compatible-pulse.exe> --json pack <source>/manifest.json --output <id>-<version>.pulse-ext

Inspect the output before signing: the ZIP must contain only manifest.json, package.json, and the declared SVGs. The SDK writes timestamps into ZIP members, so a new build may have a different container hash. Compare the exact manifest and SVG bytes to these checked-in files and the metadata hashes before producing a new release. Sign the raw manifest using the existing release process. The signed store catalog separately binds the exact archive and detached signature bytes.
