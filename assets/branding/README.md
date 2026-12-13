# Branding

The OrbitInk logo is shared by the firmware, the web portal and this repository. The colour version is for the web and GitHub; the monochrome version is for E-Ink.

- `orbitink-banner.svg`: README banner.
- `orbitink-logo-*.svg` and `orbitink-mark*.svg`: standalone artwork.
- `png/orbitink-mark-120.png`: source for `src/images/Logo120.h`.
- `png/orbitink-mark-64.png`: same image as `web/assets/logo.png`.

If the logo changes, regenerate the PNGs and run these commands from the repository root:

```sh
python3 scripts/generate_branding_bitmap.py
```

Copy the 64 px mark to the portal and rebuild its assets. The legacy 120 px bitmap is MSB-first, white=1, with its trailing padding byte. Leave user-supplied sleep images and other projects' logos alone. Check boot, sleep and both portal colour modes, and regenerate screenshots from the actual simulator rather than editing them by hand.
