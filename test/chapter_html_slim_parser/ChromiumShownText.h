#pragma once
// Generated. The text of these chapters as Chromium 159.0.8154.112 holds it, and the parts it does not show. Never fill
// it from OrbitInk's answers.
#include <cstdint>
#include <utility>
#include <vector>

struct ShownTextChapter {
  const char* name;
  const char* xhtml;
  const char* text;                                   // all of <body>, one text node after the other
  std::vector<std::pair<uint32_t, uint32_t>> hidden;  // [start, end) in characters
};

inline const std::vector<ShownTextChapter> SHOWN_TEXT = {
    {"long French paragraphs",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>t</title></head><body><p>à : dit-il » siècles rien ; n’est : "
     "donc rien « s’éveille ; l’aube dit-il à naît ! ; dit-il s’éveille dit-il ; après, n’est » à n’est » puis après, "
     "aujourd’hui « perdu peut-être donc l’œuvre peut-être : Où — peut-être « s’éveille l’aube ; rien aujourd’hui "
     "après, ! arrière-grand-père sous après, aujourd’hui arrière-grand-père : l’orage » siècles ? Où » ; naît l’aube "
     "perdu sous peut-être n’est — sous puis s’éveille après, : siècles dit-il : sous : à cinq perdu « l’aube rien "
     "perdu ! l’œuvre</p>\n<p>! cinq dit-il : : ? ! n’est naît n’est s’éveille : l’aube — ? donc ; n’est ; donc "
     "siècles arrière-grand-père donc sous » « — sous peut-être sous ? Où rien rien peut-être Où après, ! : cinq "
     "dit-il l’aube puis à Où — « donc ? rien dit-il Où naît sous — rien l’aube » ! Où cinq cinq siècles » après, "
     "après, l’orage puis après, n’est rien perdu dit-il ? rien arrière-grand-père puis l’aube sous n’est aujourd’hui "
     "! à — sous l’aube puis — dit-il cinq</p>\n<p>« arrière-grand-père sous : cinq « après, rien : n’est » Où n’est "
     "n’est cinq l’orage siècles perdu siècles rien ! l’aube aujourd’hui ; « : Où perdu « siècles l’aube n’est l’orage "
     "— : rien cinq l’œuvre siècles l’œuvre cinq peut-être siècles rien l’aube — arrière-grand-père après, ? peut-être "
     "s’éveille « : perdu aujourd’hui » — puis à n’est arrière-grand-père l’aube à cinq l’œuvre perdu sous n’est ! ? ? "
     "rien cinq cinq perdu s’éveille à l’orage arrière-grand-père l’œuvre donc cinq aujourd’hui n’est naît : l’orage "
     "l’aube à arrière-grand-père</p>\n<p>? Où puis naît cinq arrière-grand-père s’éveille s’éveille : l’œuvre l’aube "
     "cinq arrière-grand-père s’éveille n’est donc arrière-grand-père rien siècles : » sous — puis arrière-grand-père "
     "l’aube l’orage siècles n’est sous — sous : sous Où sous » naît « ; s’éveille rien puis sous dit-il ! à Où "
     "aujourd’hui l’orage s’éveille peut-être perdu aujourd’hui puis — dit-il cinq à donc : — ? arrière-grand-père à "
     "Où Où arrière-grand-père ! puis naît sous : Où « ; aujourd’hui ? l’œuvre puis — à perdu « puis dit-il sous Où "
     "rien ?</p>\n<p>cinq » l’aube dit-il ; arrière-grand-père arrière-grand-père Où siècles à naît ? dit-il s’éveille "
     "? l’œuvre à arrière-grand-père l’aube arrière-grand-père » s’éveille « ; n’est : après, Où peut-être l’aube à "
     "l’aube rien puis puis sous Où ; cinq peut-être s’éveille « Où peut-être » Où ? Où donc ; Où ! donc puis puis ; "
     "cinq l’œuvre cinq donc siècles après, n’est après, : — siècles l’aube naît cinq sous ? » dit-il « ! aujourd’hui "
     "après, arrière-grand-père donc : l’œuvre Où siècles l’orage rien n’est arrière-grand-père dit-il "
     "après,</p>\n<p>n’est arrière-grand-père Où rien sous Où siècles n’est ; peut-être ! cinq sous ! sous l’orage « à "
     "naît dit-il l’aube ! : donc arrière-grand-père sous à sous » « cinq siècles dit-il arrière-grand-père l’aube ? "
     "l’orage ! ? s’éveille aujourd’hui perdu puis arrière-grand-père après, perdu ? aujourd’hui cinq : dit-il ? "
     "arrière-grand-père : ! « ; » à peut-être après, Où puis donc : ? perdu après, l’œuvre s’éveille « cinq s’éveille "
     "? « ? perdu ; s’éveille ! — : — arrière-grand-père donc Où peut-être : puis puis</p>\n</body></html>",
     "à : dit-il » siècles rien ; n’est : donc rien « s’éveille ; l’aube dit-il à naît ! ; dit-il s’éveille dit-il ; "
     "après, n’est » à n’est » puis après, aujourd’hui « perdu peut-être donc l’œuvre peut-être : Où — peut-être « "
     "s’éveille l’aube ; rien aujourd’hui après, ! arrière-grand-père sous après, aujourd’hui arrière-grand-père : "
     "l’orage » siècles ? Où » ; naît l’aube perdu sous peut-être n’est — sous puis s’éveille après, : siècles dit-il "
     ": sous : à cinq perdu « l’aube rien perdu ! l’œuvre\n! cinq dit-il : : ? ! n’est naît n’est s’éveille : l’aube — "
     "? donc ; n’est ; donc siècles arrière-grand-père donc sous » « — sous peut-être sous ? Où rien rien peut-être Où "
     "après, ! : cinq dit-il l’aube puis à Où — « donc ? rien dit-il Où naît sous — rien l’aube » ! Où cinq cinq "
     "siècles » après, après, l’orage puis après, n’est rien perdu dit-il ? rien arrière-grand-père puis l’aube sous "
     "n’est aujourd’hui ! à — sous l’aube puis — dit-il cinq\n« arrière-grand-père sous : cinq « après, rien : n’est » "
     "Où n’est n’est cinq l’orage siècles perdu siècles rien ! l’aube aujourd’hui ; « : Où perdu « siècles l’aube "
     "n’est l’orage — : rien cinq l’œuvre siècles l’œuvre cinq peut-être siècles rien l’aube — arrière-grand-père "
     "après, ? peut-être s’éveille « : perdu aujourd’hui » — puis à n’est arrière-grand-père l’aube à cinq l’œuvre "
     "perdu sous n’est ! ? ? rien cinq cinq perdu s’éveille à l’orage arrière-grand-père l’œuvre donc cinq aujourd’hui "
     "n’est naît : l’orage l’aube à arrière-grand-père\n? Où puis naît cinq arrière-grand-père s’éveille s’éveille : "
     "l’œuvre l’aube cinq arrière-grand-père s’éveille n’est donc arrière-grand-père rien siècles : » sous — puis "
     "arrière-grand-père l’aube l’orage siècles n’est sous — sous : sous Où sous » naît « ; s’éveille rien puis sous "
     "dit-il ! à Où aujourd’hui l’orage s’éveille peut-être perdu aujourd’hui puis — dit-il cinq à donc : — ? "
     "arrière-grand-père à Où Où arrière-grand-père ! puis naît sous : Où « ; aujourd’hui ? l’œuvre puis — à perdu « "
     "puis dit-il sous Où rien ?\ncinq » l’aube dit-il ; arrière-grand-père arrière-grand-père Où siècles à naît ? "
     "dit-il s’éveille ? l’œuvre à arrière-grand-père l’aube arrière-grand-père » s’éveille « ; n’est : après, Où "
     "peut-être l’aube à l’aube rien puis puis sous Où ; cinq peut-être s’éveille « Où peut-être » Où ? Où donc ; Où ! "
     "donc puis puis ; cinq l’œuvre cinq donc siècles après, n’est après, : — siècles l’aube naît cinq sous ? » dit-il "
     "« ! aujourd’hui après, arrière-grand-père donc : l’œuvre Où siècles l’orage rien n’est arrière-grand-père dit-il "
     "après,\nn’est arrière-grand-père Où rien sous Où siècles n’est ; peut-être ! cinq sous ! sous l’orage « à naît "
     "dit-il l’aube ! : donc arrière-grand-père sous à sous » « cinq siècles dit-il arrière-grand-père l’aube ? "
     "l’orage ! ? s’éveille aujourd’hui perdu puis arrière-grand-père après, perdu ? aujourd’hui cinq : dit-il ? "
     "arrière-grand-père : ! « ; » à peut-être après, Où puis donc : ? perdu après, l’œuvre s’éveille « cinq s’éveille "
     "? « ? perdu ; s’éveille ! — : — arrière-grand-père donc Où peut-être : puis puis\n",
     {}},
    {"inline elements inside words",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>t</title></head><body><p>in<b>com</b>pré<i>hen<u>si</u></"
     "i>ble, <em>mot</em>. <span>A</span><span>B</span> x<sub>2</sub> "
     "1<sup>er</sup></p>\n<p>in<b>com</b>pré<i>hen<u>si</u></i>ble, <em>mot</em>. <span>A</span><span>B</span> "
     "x<sub>2</sub> 1<sup>er</sup></p>\n<p>in<b>com</b>pré<i>hen<u>si</u></i>ble, <em>mot</em>. "
     "<span>A</span><span>B</span> x<sub>2</sub> 1<sup>er</sup></p>\n<p>in<b>com</b>pré<i>hen<u>si</u></i>ble, "
     "<em>mot</em>. <span>A</span><span>B</span> x<sub>2</sub> 1<sup>er</sup></p>\n</body></html>",
     "incompréhensible, mot. AB x2 1er\nincompréhensible, mot. AB x2 1er\nincompréhensible, mot. AB x2 "
     "1er\nincompréhensible, mot. AB x2 1er\n",
     {}},
    {"entities and special spaces",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>t</title></head><body><p>50&#160;%&#8239;; "
     "&amp;&lt;&gt;&#xE9;&#x1F600; a&#8201;b a&#8194;b a&#8195;b Ko&#173;rea&#173;nisch x&#8203;y "
     "&#8220;z&#8221;</p>\n<p>50&#160;%&#8239;; &amp;&lt;&gt;&#xE9;&#x1F600; a&#8201;b a&#8194;b a&#8195;b "
     "Ko&#173;rea&#173;nisch x&#8203;y &#8220;z&#8221;</p>\n<p>50&#160;%&#8239;; &amp;&lt;&gt;&#xE9;&#x1F600; "
     "a&#8201;b a&#8194;b a&#8195;b Ko&#173;rea&#173;nisch x&#8203;y &#8220;z&#8221;</p>\n<p>50&#160;%&#8239;; "
     "&amp;&lt;&gt;&#xE9;&#x1F600; a&#8201;b a&#8194;b a&#8195;b Ko&#173;rea&#173;nisch x&#8203;y "
     "&#8220;z&#8221;</p>\n<p>50&#160;%&#8239;; &amp;&lt;&gt;&#xE9;&#x1F600; a&#8201;b a&#8194;b a&#8195;b "
     "Ko&#173;rea&#173;nisch x&#8203;y &#8220;z&#8221;</p>\n</body></html>",
     "50\u00A0%\u202F; &<>é😀 a\u2009b a\u2002b a\u2003b Ko\u00ADrea\u00ADnisch x\u200By “z”\n50\u00A0%\u202F; &<>é😀 "
     "a\u2009b a\u2002b a\u2003b Ko\u00ADrea\u00ADnisch x\u200By “z”\n50\u00A0%\u202F; &<>é😀 a\u2009b a\u2002b "
     "a\u2003b Ko\u00ADrea\u00ADnisch x\u200By “z”\n50\u00A0%\u202F; &<>é😀 a\u2009b a\u2002b a\u2003b "
     "Ko\u00ADrea\u00ADnisch x\u200By “z”\n50\u00A0%\u202F; &<>é😀 a\u2009b a\u2002b a\u2003b Ko\u00ADrea\u00ADnisch "
     "x\u200By “z”\n",
     {}},
    {"hidden text",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>t</title></head><body><p>un</p><p "
     "hidden='hidden'>caché</p><p>deux <span style='display:none'>secret</span> trois</p><div "
     "style='display:none'><p>rien</p></div><p>quatre</p><p>un</p><p hidden='hidden'>caché</p><p>deux <span "
     "style='display:none'>secret</span> trois</p><div style='display:none'><p>rien</p></div><p>quatre</p><p>un</p><p "
     "hidden='hidden'>caché</p><p>deux <span style='display:none'>secret</span> trois</p><div "
     "style='display:none'><p>rien</p></div><p>quatre</p><p>un</p><p hidden='hidden'>caché</p><p>deux <span "
     "style='display:none'>secret</span> trois</p><div "
     "style='display:none'><p>rien</p></div><p>quatre</p></body></html>",
     "uncachédeux secret troisrienquatreuncachédeux secret troisrienquatreuncachédeux secret "
     "troisrienquatreuncachédeux secret troisrienquatre",
     {{2, 7},
      {12, 18},
      {24, 28},
      {36, 41},
      {46, 52},
      {58, 62},
      {70, 75},
      {80, 86},
      {92, 96},
      {104, 109},
      {114, 120},
      {126, 130}}},
    {"lists, quotes and line breaks",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>t</title></head><body><h1>Titre de "
     "chapitre</h1><ul><li>un</li><li>deux<ol><li>deux "
     "bis</li></ol></li></ul><blockquote><p>vers<br/>suite<br/>fin</p></blockquote><hr/><pre>a  b\n  "
     "c</pre><dl><dt>mot</dt><dd>sens</dd></dl><h1>Titre de chapitre</h1><ul><li>un</li><li>deux<ol><li>deux "
     "bis</li></ol></li></ul><blockquote><p>vers<br/>suite<br/>fin</p></blockquote><hr/><pre>a  b\n  "
     "c</pre><dl><dt>mot</dt><dd>sens</dd></dl><h1>Titre de chapitre</h1><ul><li>un</li><li>deux<ol><li>deux "
     "bis</li></ol></li></ul><blockquote><p>vers<br/>suite<br/>fin</p></blockquote><hr/><pre>a  b\n  "
     "c</pre><dl><dt>mot</dt><dd>sens</dd></dl></body></html>",
     "Titre de chapitreundeuxdeux bisverssuitefina  b\n  cmotsensTitre de chapitreundeuxdeux bisverssuitefina  b\n  "
     "cmotsensTitre de chapitreundeuxdeux bisverssuitefina  b\n  cmotsens",
     {}},
    {"comments, CDATA and bare text",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>t</title></head><body>nu <!-- rien --> suite<p>a<!-- x -->b "
     "<![CDATA[<c> & d]]> e</p>reste<div>f<p>g</p>h</div>nu <!-- rien --> suite<p>a<!-- x -->b <![CDATA[<c> & d]]> "
     "e</p>reste<div>f<p>g</p>h</div>nu <!-- rien --> suite<p>a<!-- x -->b <![CDATA[<c> & d]]> "
     "e</p>reste<div>f<p>g</p>h</div>nu <!-- rien --> suite<p>a<!-- x -->b <![CDATA[<c> & d]]> "
     "e</p>reste<div>f<p>g</p>h</div></body></html>",
     "nu  suiteab <c> & d erestefghnu  suiteab <c> & d erestefghnu  suiteab <c> & d erestefghnu  suiteab <c> & d "
     "erestefgh",
     {}},
    {"words longer than a line",
     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<html "
     "xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>t</title></"
     "head><body><p>"
     "anticonstitutionnellementanticonstitutionnellementanticonstitutionnellementanticonstitutionnellementanticonstitut"
     "ionnellement fin "
     "漢字仮名交じり文、句読点。漢字仮名交じり文、句読点。漢字仮名交じり文、句読点。漢字仮名交じり文、句読点。漢字仮名"
     "交じり文、句読点。漢字仮名交じり文、句読点。</p></body></html>",
     "anticonstitutionnellementanticonstitutionnellementanticonstitutionnellementanticonstitutionnellementanticonstitut"
     "ionnellement fin "
     "漢字仮名交じり文、句読点。漢字仮名交じり文、句読点。漢字仮名交じり文、句読点。漢字仮名交じり文、句読点。漢字仮名"
     "交じり文、句読点。漢字仮名交じり文、句読点。",
     {}},
};
