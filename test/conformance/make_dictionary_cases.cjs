// Writes cases/dictionary.txt: HTML definitions as StarDict files hold them, and the words of each line
// a browser shows for them (Chromium's innerText), never what OrbitInk makes of them.
//
//     npm install playwright && node make_dictionary_cases.cjs
//
// One case a line: the definition, a tab, the expected lines separated by " | ".
const fs = require('fs');
const path = require('path');
const { chromium } = require('playwright');

const WRITTEN = [
  '<b>abbaye</b> <i>n. f.</i><br>Monast&egrave;re dirig&eacute; par un abb&eacute;.',
  '<p>Une &laquo;&nbsp;b&ecirc;te&nbsp;&raquo; &ndash; &frac12; &euro; &OElig;uvre &copy; &alpha;&beta;</p>',
  '<ol><li>premier<li>second<li>troisi&egrave;me</ol>suite',
  '<OL><LI>Premier</LI><LI>Second</LI></OL><P>Fin',
  '<dl><dt>mot</dt><dd>sens un</dd><dd>sens deux</dd><dt>autre</dt><dd>sens</dd></dl>',
  '<table><tr><th>sing.</th><th>plur.</th></tr><tr><td>cheval</td><td>chevaux</td></tr></table>apr&egrave;s',
  '<h1>un</h1>texte<h5>cinq</h5>texte<h6>six</h6>texte',
  '<div>a<div>b</div>c</div>d<section>e</section>f<blockquote>g</blockquote>h',
  '<style>.x { color: red }</style><script>var a = "b";</script><span class="x">visible</span>',
  'H<sub>2</sub>O et E=mc<sup>2</sup>, <font color=red size="2">rouge</font>',
  'AT&T &amp; R&D; &#233;&#xE8; &unknown; 5 &lt; 6 &gt; 4',
  'une image <img src="a.png" alt="x"> puis <a href="bword://chat">chat</a><hr>fin',
  '<center>titre</center>suite<pre>code</pre>suite',
  '<b><i>gras italique</b></i> normal',
  "<!-- note -->avant<!-- l'autre --> apr&egrave;s<br/>ligne",
  '<k>mot</k><tr>[mo]</tr><co>note</co> d&eacute;finition',
  `long<!-- ${"une note d'auteur > la suite ".repeat(40)}-->ue note`,
  `${'mot '.repeat(126)}fin&eacute;e <b>${'x'.repeat(600)}</b>`,
  'prix &euro;5 &mdash; &ldquo;cit&eacute;&rdquo; &lsquo;x&rsquo; &hellip;',
  '<p>un</p><p>deux</p>\u00e9t\u00e9 \u4e2d\u6587 \u0440\u0443\u0441\u0441\u043a\u0438\u0439',
];

// A small seeded generator: the file must come out the same everywhere.
let seed = 20270101;
const random = (n) => (seed = (seed * 48271) % 2147483647) % n;
const pick = (list) => list[random(list.length)];
const INLINE = ['b', 'i', 'em', 'strong', 'u', 'small', 'span', 'sub', 'sup', 'code', 'font', 'cite', 'q', 'mark'];
const BLOCK = ['p', 'div', 'blockquote', 'h1', 'h3', 'h6', 'ul', 'ol', 'dl', 'table', 'section', 'article', 'center'];
const WORDS = ['mot', 'genre', 'n.&nbsp;m.', '&eacute;t&eacute;', '(vx)', '1.', 'l&rsquo;eau', '\u00e0', 'A&amp;B', '&times;', 'lat.', '\u2014'];
const text = () => Array.from({ length: 1 + random(4) }, () => pick(WORDS)).join(' ');
function inline(depth) {
  if (depth === 0 || random(2)) return text();
  const tag = pick(INLINE);
  return `<${tag}>${inline(depth - 1)}</${tag}>`;
}
function block(depth) {
  const tag = pick(BLOCK);
  const inside = () => (depth && random(3) === 0 ? block(depth - 1) : inline(2));
  const many = (make) => Array.from({ length: 1 + random(3) }, make).join('');
  if (tag === 'ul' || tag === 'ol') return `<${tag}>${many(() => `<li>${inside()}</li>`)}</${tag}>`;
  if (tag === 'dl') return `<dl>${many(() => `<dt>${inline(1)}</dt><dd>${inside()}</dd>`)}</dl>`;
  if (tag === 'table') return `<table>${many(() => `<tr>${many(() => `<td>${inline(1)}</td>`)}</tr>`)}</table>`;
  if (tag === 'p' || tag[0] === 'h') return `<${tag}>${inline(2)}</${tag}>`;
  return `<${tag}>${inside()}</${tag}>`;
}

(async () => {
  const browser = await chromium.launch();
  const page = await browser.newPage({ javaScriptEnabled: true });
  const cases = [...WRITTEN];
  while (cases.length < 300) cases.push(Array.from({ length: 1 + random(4) }, () => pick([block, inline])(2)).join(pick(['', ' ', '<br>'])));
  let out = '';
  for (const html of cases) {
    const shown = await page.evaluate((source) => {
      document.body.innerHTML = source;
      return document.body.innerText;
    }, html);
    const lines = shown.split('\n').map((line) => line.split(/[\s\u00a0]+/).filter(Boolean).join(' ')).filter(Boolean);
    out += `${html}\t${lines.join(' | ')}\n`;
  }
  await browser.close();
  fs.writeFileSync(path.join(__dirname, 'cases', 'dictionary.txt'), out);
})();
