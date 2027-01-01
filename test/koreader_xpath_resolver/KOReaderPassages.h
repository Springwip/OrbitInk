#pragma once
// Generated. Where KOReader's engine (crengine 1243d33) puts the first letter of these passages, and the end of
// their last one. Never fill it from OrbitInk's answers.
#include <vector>

struct KOReaderPassage {
  const char* text;
  const char* pos0;
  const char* pos1;
};
struct KOReaderPassagesChapter {
  const char* name;
  const char* xhtml;
  std::vector<KOReaderPassage> passages;
};

inline const std::vector<KOReaderPassagesChapter> KOREADER_PASSAGES = {
    {"indented paragraph",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body>\n  <p>\n      One line\n      "
     "wrapped <i>in</i> italics\n  </p>\n</body>\n</html>",
     {{"One line", "/body/DocFragment[1]/body/p[1]/text()[1].1", "/body/DocFragment[1]/body/p[1]/text()[1].9"},
      {"line wrapped", "/body/DocFragment[1]/body/p[1]/text()[1].5", "/body/DocFragment[1]/body/p[1]/text()[1].17"},
      {"italics", "/body/DocFragment[1]/body/p[1]/text()[2].1", "/body/DocFragment[1]/body/p[1]/text()[2].8"}}},
    {"no-break spaces",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body><p>Quoi\u00A0! "
     "«\u00A0Oui\u00A0\u00A0», dit-il\u00A0: non.</p></body>\n</html>",
     {{"Oui", "/body/DocFragment[1]/body/p[1]/text()[1].9", "/body/DocFragment[1]/body/p[1]/text()[1].12"},
      {"dit-il\u00A0: non.", "/body/DocFragment[1]/body/p[1]/text()[1].17",
       "/body/DocFragment[1]/body/p[1]/text()[1].30"}}},
    {"after an inline element",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body><div>\n<p>Alpha <b>bold</b>\n tail "
     "end</p>\n text beside <i>a</i> block</div></body>\n</html>",
     {{"bold tail", "/body/DocFragment[1]/body/div[1]/p[1]/b[1]/text()[1].0",
       "/body/DocFragment[1]/body/div[1]/p[1]/text()[2].5"},
      {"tail end", "/body/DocFragment[1]/body/div[1]/p[1]/text()[2].1",
       "/body/DocFragment[1]/body/div[1]/p[1]/text()[2].9"},
      {"text beside", "/body/DocFragment[1]/body/div[1]/text()[1].1",
       "/body/DocFragment[1]/body/div[1]/text()[1].12"}}},
    {"comments and CDATA",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body><p>before<!--c-->after "
     "<![CDATA[mid part]]> last</p></body>\n</html>",
     {{"after", "/body/DocFragment[1]/body/p[1]/text()[2].0", "/body/DocFragment[1]/body/p[1]/text()[2].5"},
      {"mid", "/body/DocFragment[1]/body/p[1]/text()[3].0", "/body/DocFragment[1]/body/p[1]/text()[3].3"},
      {"last", "/body/DocFragment[1]/body/p[1]/text()[4].1", "/body/DocFragment[1]/body/p[1]/text()[4].5"}}},
    {"preformatted text",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\">\n<head><title>t</title></head>\n<body><pre>\none  two\n  "
     "three</pre></body>\n</html>",
     {{"two", "/body/DocFragment[1]/body/pre[1]/text()[1].5", "/body/DocFragment[1]/body/pre[1]/text()[1].8"},
      {"three", "/body/DocFragment[1]/body/pre[1]/text()[1].11", "/body/DocFragment[1]/body/pre[1]/text()[1].16"}}},
};
