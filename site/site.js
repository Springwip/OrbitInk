{
const $ = id => document.getElementById(id);
const root = document.documentElement;

// Sample book, one [before, highlight, after] per page.
const BOOK = {
  en: [
    ['The lamp at Carrow Point had not missed a night in sixty-one years, and ', 'Ines Albarran did not intend to be the keeper who broke the run.', ''],
    ['She climbed the spiral stair at dusk, counting the steps the way her grandmother had taught her: ', 'one hundred and twelve, and a small one at the top that nobody ever counted.', ''],
    ['From the gallery the whole bay lay open beneath her. The fishing boats were already threading their way home, ', 'each one a slow lantern on the dark water.', ''],
    ['She knew most of them by the rhythm of their engines. ', 'The Marguerite coughed twice before every wave;', ' the Saint Brendan never coughed at all.'],
  ],
  fr: [
    ['La lampe de Carrow Point n’avait pas manqué une nuit en soixante et un ans, et ', 'Ines Albarran ne comptait pas être la gardienne qui romprait la série.', ''],
    ['Au crépuscule, elle monta l’escalier en colimaçon en comptant les marches comme sa grand-mère le lui avait appris : ', 'cent douze, et une petite tout en haut que personne ne comptait jamais.', ''],
    ['Depuis la galerie, toute la baie s’ouvrait à ses pieds. Les bateaux de pêche se faufilaient déjà vers le port, ', 'chacun une lente lanterne sur l’eau sombre.', ''],
    ['Elle les reconnaissait presque tous au rythme de leur moteur. ', 'Le Marguerite toussait deux fois avant chaque vague ;', ' le Saint Brendan ne toussait jamais.'],
  ],
};
const TEXT = {
  en: { r: n => `Reader, page ${n}`, w: n => `Web, page ${n}`, apart: 'The two sides have not talked to each other yet.', done: n => `Both sides are on page ${n}, with the same highlights.` },
  fr: { r: n => `Liseuse, page ${n}`, w: n => `Web, page ${n}`, apart: 'Les deux côtés ne se sont pas encore parlé.', done: n => `Les deux côtés sont à la page ${n}, avec les mêmes surlignages.` },
};
const LAST = BOOK.en.length - 1;
const side = { r: { page: 2, marks: new Set([2]) }, w: { page: 0, marks: new Set() } };

function draw() {
  const lang = root.lang, t = TEXT[lang];
  for (const k of ['r', 'w']) {
    const { page, marks } = side[k];
    const [before, mark, after] = BOOK[lang][page];
    const p = document.createElement('p');
    const m = document.createElement(marks.has(page) ? 'mark' : 'span');
    m.textContent = mark;
    p.append(before, m, after);
    $('p' + k).replaceChildren(p);
    $('n' + k).disabled = page === LAST;
    $('h' + k).disabled = marks.has(page);
    const x = page / LAST * 100;
    $('i' + k).style.left = x + '%';
    $('b' + k).style.left = x + '%';
    $('b' + k).style.transform = `translateX(-${x}%)`;
    $('b' + k).textContent = t[k](page + 1);
  }
  const same = side.r.page === side.w.page && [...side.r.marks].sort().join() === [...side.w.marks].sort().join();
  $('go').disabled = same;
  $('msg').textContent = same ? t.done(side.r.page + 1) : t.apart;
}
for (const k of ['r', 'w']) {
  $('n' + k).addEventListener('click', () => { side[k].page++; draw(); });
  $('h' + k).addEventListener('click', () => { side[k].marks.add(side[k].page); draw(); });
}
// The furthest position wins; highlights go both ways.
$('go').addEventListener('click', () => {
  const page = Math.max(side.r.page, side.w.page), marks = [...side.r.marks, ...side.w.marks];
  for (const k of ['r', 'w']) side[k] = { page, marks: new Set(marks) };
  draw();
});

function setLang(lang) {
  root.lang = lang;
  for (const l of ['fr', 'en']) $('l-' + l).setAttribute('aria-pressed', l === lang);
  $('prev').ariaLabel = lang === 'fr' ? 'Écran précédent' : 'Previous screen';
  $('next').ariaLabel = lang === 'fr' ? 'Écran suivant' : 'Next screen';
  draw();
}
for (const l of ['fr', 'en']) $('l-' + l).addEventListener('click', () => {
  try { localStorage.setItem('orbitink-lang', l); } catch {}
  setLang(l);
});
addEventListener('hashchange', () => { const l = location.hash.slice(1); if (l === 'fr' || l === 'en') setLang(l); });

const strip = $('strip');
const move = d => strip.scrollBy({ left: d * (strip.children[1].offsetLeft - strip.children[0].offsetLeft), behavior: matchMedia('(prefers-reduced-motion:reduce)').matches ? 'auto' : 'smooth' });
$('prev').addEventListener('click', () => move(-1));
$('next').addEventListener('click', () => move(1));

setLang(root.lang);
}
