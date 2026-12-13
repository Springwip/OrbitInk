#pragma once

// How deep the Library looks, in its own header so code that places books on the
// card (catalog downloads) can respect it without pulling in the index builder.

namespace library {

// Directory levels below the scan root that are walked: a book is indexed when at
// most this many folders separate it from the root ("/a/b/c/d/e/book.epub"). The
// measured corpus is two deep (genre/author/book); the cap exists because a
// corrupted FAT can contain a directory that contains itself, and an uncapped walk
// would never return.
inline constexpr int LIBRARY_MAX_DEPTH = 5;

}  // namespace library
