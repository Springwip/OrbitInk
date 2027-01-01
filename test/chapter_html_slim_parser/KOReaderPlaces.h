#pragma once
// Generated. Where KOReader's engine (crengine 1243d33) puts the first letter of these words, and the offset of
// that letter in the text of <body>, counted by Expat. Never fill it from OrbitInk's answers.
#include <cstdint>
#include <vector>

struct KOReaderPlace {
  const char* word;
  const char* xpath;
  uint32_t offset;
};
struct KOReaderPlacesChapter {
  const char* name;
  const char* xhtml;
  std::vector<KOReaderPlace> places;
};

inline const std::vector<KOReaderPlacesChapter> KOREADER_PLACES = {
    {"line breaks before the body",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body>\n<p>Firstword</p>\n<p>Secondone</"
     "p>\n<p>Thirdword</p></body>\n</html>",
     {{"Secondone", "/body/DocFragment[1]/body/p[2]/text()[1].0", 11},
      {"Thirdword", "/body/DocFragment[1]/body/p[3]/text()[1].0", 21}}},
    {"hidden text",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body><p>Firstword</p>\n<div "
     "hidden='hidden'>\n<p>unseen words</p></div>\n<p>Secondone</p><p "
     "style='display:none'>ghost</p><p>Thirdword</p></body>\n</html>",
     {{"Secondone", "/body/DocFragment[1]/body/p[2]/text()[1].0", 24},
      {"Thirdword", "/body/DocFragment[1]/body/p[4]/text()[1].0", 38}}},
    {"missing image with a description",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body><p>Firstword</p><p><img "
     "src='gone.png' alt='Pictureee'/></p><p>Secondone</p></body>\n</html>",
     {{"Secondone", "/body/DocFragment[1]/body/p[3]/text()[1].0", 9}}},
    {"drawing with text",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body><p>Firstword</p><svg "
     "xmlns='http://www.w3.org/2000/svg' width='10' height='10'><text>label "
     "one</text></svg><p>Secondone</p></body>\n</html>",
     {{"Secondone", "/body/DocFragment[1]/body/p[2]/text()[1].0", 18}}},
    {"table inside a table",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body><p>Firstword</"
     "p><table><tr><td>Outercell<table><tr><td>inner "
     "text</td></tr></table></td></tr></table><p>Secondone</p></body>\n</html>",
     {{"Outercell", "/body/DocFragment[1]/body/table[1]/tr[1]/td[1]/text()[1].0", 9},
      {"Secondone", "/body/DocFragment[1]/body/p[2]/text()[1].0", 28}}},
    {"image described in a table",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body><p>Firstword</"
     "p><table><tr><td><img src='gone.png' alt='Pictureee'/> "
     "Outercell</td></tr></table><p>Secondone</p></body>\n</html>",
     {{"Secondone", "/body/DocFragment[1]/body/p[2]/text()[1].0", 19}}},
    {"ruby annotations",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body><p>Firstword</"
     "p><p><ruby>漢字<rp>(</rp><rt>かんじ</rt><rp>)</rp></ruby></p><p>Secondone</p></body>\n</html>",
     {{"漢字", "/body/DocFragment[1]/body/p[2]/ruby[1]/text()[1].0", 9},
      {"Secondone", "/body/DocFragment[1]/body/p[3]/text()[1].0", 11}}},
    {"removed byte order marks",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body><p>Firstword abcd\uFEFFefgh "
     "ij\uFEFFklmnop Secondone</p></body>\n</html>",
     {{"abcd", "/body/DocFragment[1]/body/p[1]/text()[1].10", 10},
      {"ij", "/body/DocFragment[1]/body/p[1]/text()[1].20", 20},
      {"Secondone", "/body/DocFragment[1]/body/p[1]/text()[1].30", 30}}},
};
