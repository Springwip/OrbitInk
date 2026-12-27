"""
Apply the upstream robustness fixes to the pinned PNGdec, and the bounds upstream still lacks.

PNGdec stays at 1.1.6. The last release, 1.1.7, holds only part of these fixes, and no upstream
commit holds all of them. Both also start storing text chunks, which nothing here reads, and
end a cancelled decode differently. Each entry of PATCHES names the upstream commit it comes
from, or "OrbitInk". Remove the entries a new pin already holds.

test/png_decoder covers them. PngToBmpConverter does not use PNGdec and checks its own input.
"""

import argparse
import os
import sys


# (origin, before, after), all in src/png.inl
PATCHES = (
    (
        "eacac00",
        """        pPage->iHeight = MOTOLONG(&s[20]);
""",
        """        pPage->iHeight = MOTOLONG(&s[20]);
        if (pPage->iWidth <= 0 || pPage->iHeight <= 0 || pPage->iWidth > PNG_MAX_BUFFERED_PIXELS / 4) {
            pPage->iError = PNG_TOO_BIG;
            return pPage->iError;
        }
""",
    ),
    (
        "07fbb65",
        """        // calculate the number of bytes per line of pixels
""",
        """        if (pPage->ucPixelType != PNG_PIXEL_GRAYSCALE && pPage->ucPixelType != PNG_PIXEL_TRUECOLOR &&
            pPage->ucPixelType != PNG_PIXEL_INDEXED && pPage->ucPixelType != PNG_PIXEL_GRAY_ALPHA &&
            pPage->ucPixelType != PNG_PIXEL_TRUECOLOR_ALPHA) {
            pPage->iError = PNG_INVALID_FILE;
            return pPage->iError;
        }
        if (pPage->ucBpp == 0 || pPage->ucBpp == 3 || (pPage->ucBpp >= 5 && pPage->ucBpp <= 7)) {
            pPage->iError = PNG_INVALID_FILE;
            return pPage->iError;
        }
        // calculate the number of bytes per line of pixels
""",
    ),
    (
        "32d0c93, 2855e78, 8be06ba",
        """    if (pPage->iPitch >= PNG_MAX_BUFFERED_PIXELS)
       return PNG_TOO_BIG;
""",
        """    // DecodePNG() keeps two lines, each after up to 15 bytes of alignment. Upstream reserves 32
    // bytes, which would refuse the 2,048 pixel RGBA image PNG_MAX_BUFFERED_PIXELS is set for.
    if ((pPage->iPitch+1)*2 + 30 > PNG_MAX_BUFFERED_PIXELS) {
       pPage->iError = PNG_TOO_BIG;
       return pPage->iError;
    }
""",
    ),
    (
        "981eeb5, 2855e78",
        """                memcpy(pPage->ucPalette, &s[iOffset], iLen);
""",
        """                if (iLen > 0 && iLen <= 768 && iLen <= iBytesRead - iOffset) {
                    memcpy(pPage->ucPalette, &s[iOffset], iLen);
                }
""",
    ),
    (
        "981eeb5, 2855e78",
        """                if (pPage->ucPixelType == PNG_PIXEL_INDEXED) // if palette exists
""",
        """                if (pPage->ucPixelType == PNG_PIXEL_INDEXED && iLen > 0 && iLen <= 256 && iLen <= iBytesRead - iOffset) // if palette exists
""",
    ),
    (
        "OrbitInk",
        """        if (iLen < 0 || iLen + (iFileOffset - iBytesRead) > pPage->PNGFile.iSize) // invalid data
""",
        """        if (iLen < 0 || iLen > pPage->PNGFile.iSize - (iFileOffset - iBytesRead)) // invalid data
""",
    ),
    (
        "OrbitInk",
        """(iLen > PNG_FILE_BUF_SIZE) ? PNG_FILE_BUF_SIZE : iLen);
                        iFileOffset += iBytesRead;
""",
        """(iLen > PNG_FILE_BUF_SIZE) ? PNG_FILE_BUF_SIZE : iLen);
                        if (iBytesRead <= 0) { // no more data
                            pPage->iError = PNG_DECODE_ERROR;
                            return 1;
                        }
                        iFileOffset += iBytesRead;
""",
    ),
    (
        "OrbitInk",
        """                    while (err == Z_OK) {
                        if (d_stream.avail_out == 0) { // reset for next line
""",
        """                    while (err == Z_OK && y < pPage->iHeight) {
                        if (d_stream.avail_out == 0) { // reset for next line
""",
    ),
)


def patch_library(library_path):
    source_path = os.path.join(library_path, "src", "png.inl")
    with open(source_path, "r", encoding="utf-8", newline="") as file:
        original = file.read()
    text = original
    for origin, before, after in PATCHES:
        if after in text:
            continue
        if text.count(before) != 1:
            raise RuntimeError("PNGdec patch (%s) does not match %s: %r" % (origin, source_path, before))
        text = text.replace(before, after, 1)
    if text != original:
        with open(source_path, "w", encoding="utf-8", newline="") as file:
            file.write(text)
        print("Patched PNGdec input checks")
    return True


def patch_pngdec(env, require_found=False):
    library_path = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"), "PNGdec")
    patched = os.path.isdir(library_path) and patch_library(library_path)
    if require_found and not patched:
        sys.stderr.write("ERROR: PNGdec dependency was not found to patch\n")
        raise SystemExit(1)
    return patched


def patch_pngdec_before_link(source, target, env):
    patch_pngdec(env, require_found=True)


if "Import" in globals():
    Import("env")  # noqa: F821 (SCons-injected global)
    patch_pngdec(env)  # noqa: F821
    env.AddPreAction("$BUILD_DIR/${PROGNAME}.elf", patch_pngdec_before_link)  # noqa: F821
elif __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library_path")
    patch_library(parser.parse_args().library_path)
