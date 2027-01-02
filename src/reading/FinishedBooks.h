#pragma once

#include <cstdint>
#include <string>
#include <vector>

/**
 * Which books are finished, for a pass that asks about every book (the BookOrbit status sync).
 *
 * BookReadingStats::peekCompleted() finds a book's stats by path, and every path starts with a
 * search through /.orbitink, which holds one or two folders per book: a dozen searches per book.
 * read() goes through /.orbitink once and reads each book's stats from the folder it has open.
 * Nothing is kept between two passes, so there is nothing to keep up to date.
 */
class FinishedBooks {
 public:
  void read(bool (*cancelled)());
  // As peekCompleted(), which answers for what the pass could not tell.
  bool contains(const std::string& cachePath) const;

 private:
  struct Book {
    uint64_t key;  // the number in the name of the cache folder
    bool known;
    bool finished;
  };
  std::vector<Book> books;
  bool complete = false;  // every cache folder was seen: one that is not in books is not there
};
