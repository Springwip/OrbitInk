---
title: Getting Started
parent: Development
nav_order: 1
---

# Getting Started

This guide helps you build and run OrbitInk locally.

## Prerequisites

- PlatformIO Core (`pio`) or VS Code + PlatformIO IDE
- Python 3.8+
- `clang-format` 21+ in your `PATH` (CI uses clang-format 21)
- USB-C cable
- EEGO Reader A4 for hardware testing

If `./bin/clang-format-fix` fails with either of these errors, install clang-format 21:

- `clang-format: No such file or directory`
- `.clang-format: error: unknown key 'AlignFunctionDeclarations'`

Examples:

```sh
# Debian/Ubuntu (try this first)
sudo apt-get update && sudo apt-get install -y clang-format-21

# If the package is unavailable, add LLVM apt repo and retry
wget https://apt.llvm.org/llvm.sh
chmod +x llvm.sh
sudo ./llvm.sh 21
sudo apt-get update
sudo apt-get install -y clang-format-21

# macOS (Homebrew)
brew install clang-format
```

Then verify:

```sh
clang-format-21 --version
```

The reported major version must be 21 or newer.

## Clone and initialize

```sh
git clone --recursive https://github.com/Springwip/OrbitInk
cd OrbitInk
```

If you already cloned without submodules:

```sh
git submodule update --init --recursive
```

## Build

```sh
pio run -e eego-a4-simulator -j1
pio run -e eego_a4 -j1
```

Always select one environment and use `-j1`. EEGO A4 uses `eego_a4`
for production builds and `eego_a4-debug` for development with serial logs.
Both are included in PR build validation; stable and RC workflows publish
`orbitink-eego_a4-*.bin`. See [EEGO A4](./eego-a4-hardware.md) for flashing and
hardware checks.

S3 debug builds log errors and info by default. To include verbose debug logs,
set `s3_debug_log_level = 2` under `[orbitink]` in `platformio.local.ini`.

### Font download hosting

Font downloads accept a `ORBITINK_FONT_BASE_URL` build environment
variable to use a custom host. When it is unset, font downloads use
`https://springwip.github.io/OrbitInk-Assets/fonts/`. `scripts/build_font_catalog.py`
makes that folder: the catalog, the outline files (`.ttf`, `.otf`) and their
licences. Put it online before the firmware that needs it.

Use an HTTP or HTTPS URL ending in `/`. The firmware reads
`fonts.json` there; the font files, outlines or `.cpfont`, sit beside it.

For GitHub release and release-candidate builds, add `ORBITINK_FONT_BASE_URL`
under **Settings → Secrets and variables → Actions → Variables**. For local
builds, export the same environment variable before running PlatformIO.
The separate `ORBITINK_ASSET_BASE_URL` setting controls language and hyphenation
downloads.

HTTP remains supported for public font hosting. HTTPS font downloads use the
streaming wolfSSL transport already used by other network features, avoiding
the esp_http_client path, which has stalled on constrained devices. Downloaded font
files are validated by CRC before installation.

### Language and hyphenation download hosting

Hyphenation packs are served by the `hyphenation/` folder of the
[OrbitInk-Assets](https://github.com/Springwip/OrbitInk-Assets) repository. The
release workflow makes them again with `scripts/export_pages_language_assets.py`,
which signs every catalog with the `ASSET_CATALOG_SIGNING_KEY` repository secret (a PEM
P-256 private key), and stops when the packs online are not the same. After a change
to the packs, add the files of its `hyphenation-downloads` artifact to OrbitInk-Assets,
then run the release again. The firmware refuses an unsigned catalog. The EEGO A4
downloads these assets over a certificate-checked connection, and the
signature and the SHA-256 digests the catalog lists authenticate them as well.

To serve packs from another host, build with `ORBITINK_ASSET_BASE_URL` set to
that host and `ORBITINK_ASSET_CATALOG_KEY` set to the public half of your own
key, as an uncompressed point in lowercase hex:

```sh
openssl ecparam -name prime256v1 -genkey -noout -out catalog-key.pem
openssl ec -in catalog-key.pem -pubout -conv_form uncompressed -outform DER | tail -c 65 | xxd -p -c 65
```

Then export with `--signing-key catalog-key.pem` and the same
`ORBITINK_ASSET_CATALOG_KEY` in the environment; the script refuses a key the
firmware would not trust.

## Flash

```sh
pio run -e eego_a4 --target upload            # EEGO A4
pio run -e metalio_eink4plus --target upload  # Metalio 4 Plus
```

## Validation

```sh
./bin/clang-format-fix
pio check -e eego_a4 --fail-on-defect low --fail-on-defect medium --fail-on-defect high
pio run -e eego_a4 -j1
pio run -e metalio_eink4plus -j1
```

## What to read next

- [Architecture Overview](../project/ARCHITECTURE.md)
- [Testing and Debugging](./testing-debugging.md)
