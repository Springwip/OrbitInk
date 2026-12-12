# OrbitInk branding assets

The colored official identity uses the violet–rose–coral orbit, ivory pages and charcoal background. The monochrome mark is used on E-Ink and in the local portal, which already inverts its mark for dark mode.

| Consumer | Source |
| --- | --- |
| GitHub README | orbitink-banner.svg |
| Standalone color and monochrome logos | orbitink-logo-*.svg, orbitink-mark*.svg |
| Built-in boot and default sleep logo | png/orbitink-mark-120.png → src/images/Logo120.h |
| R3 boot and default sleep (BookOrbit theme), 184 px A4 / 228 px Metalio | orbitink-mark.svg → src/images/LogoR3.h (`python3 scripts/generate_r3_logo.py`) |
| Local web portal | png/orbitink-mark-64.png → web/assets/logo.png (identical PNG bytes) |

After changing the canonical mark, refresh all PNG variants and run `python3 scripts/generate_branding_bitmap.py` from the repository root. Pillow is already listed in scripts/requirements.txt. Copy the 64px monochrome mark to web/assets/logo.png; the normal web build generates the embedded header and updates the cache-busting hash.

The firmware bitmap is 120x120, MSB-first, white=1, with the existing trailing padding byte. Keep custom boot/sleep images, non-brand icons, and external project logos unchanged. The standalone full-screen boot SVGs are design assets; the existing firmware continues to render its own text and version information.

Regenerate documentation screenshots with the existing simulator/gallery scripts after the relevant firmware build; do not paint over old captures or present mockups as actual screenshots. Confirm boot, default sleep, portal light/dark and firmware builds on the applicable branch before releasing.
