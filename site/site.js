{
const $ = id => document.getElementById(id);
const all = (selector, from = document) => [...from.querySelectorAll(selector)];
const lang = document.documentElement.lang === 'fr' ? 'fr' : 'en';
const calm = matchMedia('(prefers-reduced-motion:reduce)');
const TEXT = {
  en: {
    page: (n, of) => `Page ${n} of ${of}`,
    apart: 'Not synced yet: each side keeps its own changes.',
    done: (n, marks) => `Synced. Both sides are on page ${n}, with ${marks} highlight${marks === 1 ? '' : 's'}.`,
    count: (n, of) => `${n} of ${of}`, enlarge: name => `Enlarge: ${name}`, show: name => `Show: ${name}`,
    alt: (name, device) => `${name} on the ${device}`,
    status: { alpha: 'Alpha', beta: 'Beta', rc: 'Release candidate', stable: 'Stable', pre: 'Pre-release' },
    trial: 'Test version. It may contain bugs, and its new features may not have been checked on a reader yet.',
    final: 'Final version.', latest: 'Latest version', forDevice: 'For', date: 'Published', state: 'Status', version: 'Version',
    notes: 'Release notes and known limits', newer: 'A newer test version exists:', needs: 'Needs',
    needsText: 'a memory layout OrbitInk recognises, checked below', download: 'Download', sum: 'SHA-256 checksum', others: 'Other versions',
    offered: v => `The latest one is ${v}.`,
  },
  fr: {
    page: (n, of) => `Page ${n} sur ${of}`,
    apart: 'Pas encore synchronisé : chaque côté garde ses changements.',
    done: (n, marks) => `Synchronisé. Les deux côtés sont à la page ${n}, avec ${marks} surlignage${marks < 2 ? '' : 's'}.`,
    count: (n, of) => `${n} sur ${of}`, enlarge: name => `Agrandir : ${name}`, show: name => `Afficher : ${name}`,
    alt: (name, device) => `${name} sur la ${device}`,
    status: { alpha: 'Alpha', beta: 'Bêta', rc: 'Version candidate', stable: 'Stable', pre: 'Préversion' },
    trial: 'Version d’essai. Elle peut contenir des bugs, et ses nouveautés n’ont pas forcément été vérifiées sur une liseuse.',
    final: 'Version finale.', latest: 'Dernière version', forDevice: 'Pour', date: 'Publiée le', state: 'Statut', version: 'Version',
    notes: 'Notes de version et limites connues (en anglais)', newer: 'Une version d’essai plus récente existe :', needs: 'Prérequis',
    needsText: 'une organisation de la mémoire reconnue par OrbitInk, à vérifier ci-dessous', download: 'Télécharger', sum: 'Empreinte SHA-256', others: 'Autres versions',
    offered: v => `La plus récente est la ${v}.`,
  },
}[lang];

/* Small DOM builder: strings become text, never HTML. */
function el(tag, props = {}, ...children) {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(props)) key in node ? node[key] = value : node.setAttribute(key, value);
  node.append(...children);
  return node;
}

// ---- Menu and language -----------------------------------------------------------------

const burger = $('burger');
const openMenu = open => burger.setAttribute('aria-expanded', open);
burger.addEventListener('click', () => openMenu(burger.getAttribute('aria-expanded') !== 'true'));
$('menu').addEventListener('click', event => { if (event.target.closest('a')) openMenu(false); });
document.addEventListener('click', event => { if (!event.target.closest('.top')) openMenu(false); });
document.addEventListener('keydown', event => {
  if (event.key === 'Escape' && burger.getAttribute('aria-expanded') === 'true') { openMenu(false); burger.focus(); }
});
for (const link of all('[data-lang]')) link.addEventListener('click', () => {
  try { localStorage.setItem('orbitink-lang', link.dataset.lang); } catch {}
  link.hash = location.hash;
});

// ---- Screens ---------------------------------------------------------------------------

const shelves = Object.fromEntries(all('.shelf').map(shelf => [shelf.dataset.device, shelf]));
const names = all('.names button');
let zoomed = false;  // closing the dialog gives the focus back: that must not move the shelf
let device = 'a4', index = 1;  // Home is already in the page header
const strip = () => shelves[device].querySelector('.strip');
const items = () => [...strip().children];

function mark(next) {
  index = next;
  items().forEach((item, n) => {
    item.classList.toggle('on', n === index);
    const title = item.querySelector('h4').textContent;
    item.querySelector('button').setAttribute('aria-label', n === index ? TEXT.enlarge(title) : TEXT.show(title));
  });
  names.forEach((name, n) => n === index ? name.setAttribute('aria-current', 'true') : name.removeAttribute('aria-current'));
  $('count').textContent = TEXT.count(index + 1, names.length);
  $('prev').disabled = index === 0;
  $('next').disabled = index === names.length - 1;
}
function show(next, instant) {
  const row = strip(), item = items()[next];
  if (!item) return;
  row.scrollTo({ left: item.offsetLeft - (row.clientWidth - item.offsetWidth) / 2, behavior: instant || calm.matches ? 'instant' : 'smooth' });
  mark(next);
}
function settled() {
  const row = strip(), middle = row.scrollLeft + row.clientWidth / 2;
  const gaps = items().map(item => Math.abs(item.offsetLeft + item.offsetWidth / 2 - middle));
  const next = gaps.indexOf(Math.min(...gaps));
  if (next !== index) mark(next);
}
function choose(next) {
  device = next;
  for (const [name, shelf] of Object.entries(shelves)) shelf.hidden = name !== device;
  show(index, true);
}
for (const shelf of Object.values(shelves)) {
  const row = shelf.querySelector('.strip');
  let timer;
  row.addEventListener('scroll', () => { clearTimeout(timer); timer = setTimeout(settled, 90); }, { passive: true });
  [...row.children].forEach((item, n) => {
    const button = item.querySelector('button');
    button.addEventListener('click', () => n === index ? enlarge() : show(n));
    button.addEventListener('focus', () => { if (n !== index && !zoomed && button.matches(':focus-visible')) show(n); });
  });
}
names.forEach((name, n) => name.addEventListener('click', () => show(n)));
$('prev').addEventListener('click', () => show(index - 1));
$('next').addEventListener('click', () => show(index + 1));
document.querySelector('.switch').hidden = document.querySelector('.ctrl').hidden = false;
for (const radio of all('[name=device]')) radio.addEventListener('change', () => choose(radio.value));
choose(document.querySelector('[name=device]:checked').value);
let width = innerWidth;
addEventListener('resize', () => { if (innerWidth !== width) { width = innerWidth; show(index, true); } });

// ---- Enlarged screen -------------------------------------------------------------------

const zoom = $('zoom'), view = zoom.querySelector('.zview');
function drawZoom() {
  const shot = items()[index].querySelector('img'), title = items()[index].querySelector('h4').textContent;
  const reader = shelves[device].querySelector('.shelf-name').textContent;
  const ratio = shot.height / shot.width, inline = shot.clientWidth;
  $('zi').src = shot.src;
  $('zi').alt = TEXT.alt(title, reader);
  $('zt').textContent = `${title} · ${reader}`;
  const fit = Math.min(view.clientWidth, view.clientHeight / ratio);
  let wide = fit;
  if (device === 'a4') {
    // Black and white pixels stay sharp only at a whole number of screen pixels each.
    const step = 552 / Math.max(1, Math.round(devicePixelRatio));
    wide = Math.floor(fit / step) * step;
  }
  if (wide < inline * 1.25) wide = 552;  // larger than the window: the view scrolls
  $('zi').style.width = `${wide}px`;
  $('zi').style.aspectRatio = `1 / ${ratio}`;
  view.scrollTo(0, 0);
  $('zp').disabled = index === 0;
  $('zn').disabled = index === names.length - 1;
}
function enlarge() { zoomed = true; zoom.showModal(); drawZoom(); }
const turn = by => { if (items()[index + by]) { show(index + by, true); drawZoom(); } };
$('zp').addEventListener('click', () => turn(-1));
$('zn').addEventListener('click', () => turn(1));
$('zx').addEventListener('click', () => zoom.close());
view.addEventListener('click', event => { if (event.target === view) zoom.close(); });
zoom.addEventListener('keydown', event => {
  if (view.scrollWidth > view.clientWidth && event.target === view) return;  // the arrows scroll the picture
  if (event.key === 'ArrowLeft') turn(-1);
  if (event.key === 'ArrowRight') turn(1);
});
zoom.addEventListener('close', () => { items()[index].querySelector('button').focus({ preventScroll: true }); zoomed = false; });
addEventListener('resize', () => { if (zoom.open) drawZoom(); });

// ---- BookOrbit demonstration -------------------------------------------------------------

// Sample book, one [before, highlight, after] per page.
const PAGES = {
  en: [
    ['The lamp at Carrow Point had not missed a night in sixty-one years, and ', 'Ines Albarran did not intend to be the keeper who broke the run.', ''],
    ['She climbed the spiral stair at dusk, counting the steps the way her grandmother had taught her: ', 'one hundred and twelve, and a small one at the top that nobody ever counted.', ''],
    ['From the gallery the whole bay lay open beneath her. The fishing boats were already threading their way home, ', 'each one a slow lantern on the dark water.', ''],
    ['She knew most of them by the rhythm of their engines. ', 'The Marguerite coughed twice before every wave;', ' the Saint Brendan never coughed at all.'],
  ],
  fr: [
    ['La lampe de Carrow Point n’avait pas manqué une nuit en soixante et un ans, et ', 'Ines Albarran ne comptait pas être la gardienne qui romprait la série.', ''],
    ['Au crépuscule, elle monta l’escalier en colimaçon en comptant les marches comme sa grand-mère le lui avait appris : ', 'cent douze, et une petite tout en haut que personne ne comptait jamais.', ''],
    ['Depuis la galerie, toute la baie s’ouvrait à ses pieds. Les bateaux de pêche se faufilaient déjà vers le port, ', 'chacun une lente lanterne sur l’eau sombre.', ''],
    ['Elle les reconnaissait presque tous au rythme de leur moteur. ', 'Le Marguerite toussait deux fois avant chaque vague ;', ' le Saint Brendan ne toussait jamais.'],
  ],
}[lang];
let sides;
const start = () => { sides = { r: { page: 2, marks: new Set([2]) }, w: { page: 0, marks: new Set() } }; drawDemo(); };
/* A button that becomes disabled would drop the keyboard focus: aria-disabled keeps it. */
const allow = (id, yes) => $(id).setAttribute('aria-disabled', !yes);
const allowed = id => $(id).getAttribute('aria-disabled') !== 'true';

function drawDemo() {
  for (const k of ['r', 'w']) {
    const { page, marks } = sides[k], [before, passage, after] = PAGES[page];
    $('p' + k).replaceChildren(el('p', {}, before, el(marks.has(page) ? 'mark' : 'span', {}, passage), after));
    $('f' + k).textContent = TEXT.page(page + 1, PAGES.length);
    allow('b' + k, page > 0);
    allow('n' + k, page < PAGES.length - 1);
    allow('h' + k, !marks.has(page));
  }
  const { r, w } = sides, same = r.page === w.page && [...r.marks].sort().join() === [...w.marks].sort().join();
  allow('go', !same);
  $('msg').textContent = same ? TEXT.done(r.page + 1, r.marks.size) : TEXT.apart;
  $('msg').className = same ? 'ok' : 'wait';
}
const act = (id, change) => $(id).addEventListener('click', () => { if (allowed(id)) { change(); drawDemo(); } });
for (const k of ['r', 'w']) {
  act('b' + k, () => sides[k].page--);
  act('n' + k, () => sides[k].page++);
  act('h' + k, () => sides[k].marks.add(sides[k].page));
}
// The furthest position wins; highlights go both ways.
act('go', () => {
  const page = Math.max(sides.r.page, sides.w.page), marks = [...sides.r.marks, ...sides.w.marks];
  for (const k of ['r', 'w']) sides[k] = { page, marks: new Set(marks) };
});
$('reset').addEventListener('click', start);
start();
$('demo').hidden = false;

// ---- Installation path -------------------------------------------------------------------

const path = $('path');
function drawPath() {
  const model = path.querySelector('[name=model]:checked')?.value, fw = path.querySelector('[name=fw]:checked')?.value;
  const verdict = model === 'a4' ? { orbitink: 'update', cross: 'first', factory: 'factory', unknown: 'unknown' }[fw] ?? 'none' : model ?? 'none';
  for (const step of all('[data-when]', path)) step.hidden = Boolean(model) && step.dataset.when !== model;
  for (const answer of all('[data-v]', path)) answer.hidden = answer.dataset.v !== verdict;
  for (const step of all('[data-path]', path)) step.hidden = !step.dataset.path.split(' ').includes(verdict);
}
path.addEventListener('change', drawPath);
drawPath();

// ---- Published releases ------------------------------------------------------------------

/* Read from GitHub in the visitor's browser, so no version is written in this site.
   When GitHub does not answer, the links to the releases page stay in place. */
const FILE = /^orbitink-eego_a4-v[\w.-]+(?<!-debug)\.bin$/;
const kind = r => /-(alpha|beta|rc)\b/.exec(r.tag_name)?.[1] ?? (r.prerelease ? 'pre' : 'stable');
const number = r => r.tag_name.replace(/^v/, '');
const day = r => new Intl.DateTimeFormat(lang === 'fr' ? 'fr' : 'en-GB', { dateStyle: 'long' }).format(new Date(r.published_at)).replaceAll(' ', '\u00a0');
const badge = r => el('span', { className: `badge ${kind(r)}` }, TEXT.status[kind(r)]);
const link = (href, ...text) => el('a', { href }, ...text);

async function releases() {
  const key = 'orbitink-releases';
  try {
    const kept = JSON.parse(sessionStorage.getItem(key));
    if (kept && Date.now() - kept.at < 6e5) return kept.list;
  } catch {}
  const answer = await fetch('https://api.github.com/repos/Springwip/OrbitInk/releases?per_page=30');
  if (!answer.ok) throw new Error(`GitHub answered ${answer.status}`);
  const list = (await answer.json()).filter(r => !r.draft && r.assets.some(a => FILE.test(a.name)))
    .map(({ tag_name, prerelease, published_at, html_url, assets }) => ({ tag_name, prerelease, published_at, html_url,
      assets: assets.map(({ name, size, browser_download_url }) => ({ name, size, browser_download_url })) }))
    .sort((a, b) => b.published_at.localeCompare(a.published_at));
  try { sessionStorage.setItem(key, JSON.stringify({ at: Date.now(), list })); } catch {}
  return list;
}

function drawReleases(list) {
  const newest = list[0], main = list.find(r => kind(r) === 'stable') ?? newest;
  if (!main) return;
  const file = main.assets.find(a => FILE.test(a.name)), sum = main.assets.find(a => a.name === `${file.name}.sha256`);
  const row = (name, ...value) => el('div', {}, el('dt', {}, name), el('dd', {}, ...value));

  document.querySelector('[data-release-line]').replaceChildren(`${TEXT.latest} : `.replace(' :', lang === 'fr' ? '\u00a0:' : ':'),
    link(main.html_url, number(main)), ' ', badge(main), ` ${day(main)}, EEGO Reader A4`);
  document.querySelector('[data-release-state]').replaceChildren(badge(main), ' ', link(main.html_url, number(main)), `, ${day(main)}`);

  const card = document.querySelector('[data-release-card]');
  card.replaceChildren(el('dl', {}, row(TEXT.version, number(main)), row(TEXT.state, badge(main)), row(TEXT.date, day(main)),
    row(TEXT.forDevice, 'EEGO Reader A4'), row(TEXT.needs, TEXT.needsText)),
    el('p', { className: 'note' }, kind(main) === 'stable' ? TEXT.final : TEXT.trial), el('p', {}, link(main.html_url, TEXT.notes)));
  if (newest !== main) card.append(el('p', {}, `${TEXT.newer} `, link(newest.html_url, number(newest)), ' ', badge(newest)));

  const size = new Intl.NumberFormat(lang, { maximumFractionDigits: 1 }).format(file.size / 1e6);
  document.querySelector('[data-release-file]').replaceChildren(
    el('p', {}, el('a', { className: 'btn dark', href: file.browser_download_url }, `${TEXT.download} ${number(main)}`), ' ', badge(main)),
    el('p', { className: 'note' }, el('code', {}, file.name), `, ${size} ${lang === 'fr' ? 'Mo' : 'MB'}. `,
      ...(sum ? [link(sum.browser_download_url, TEXT.sum), '. '] : []), link(`${main.html_url.split('/tag/')[0]}`, TEXT.others)));
  document.querySelector('[data-release-bin]').textContent = file.name;
  document.querySelector('[data-release-notes]').replaceChildren(`${TEXT.offered(number(newest))} `, link(newest.html_url, TEXT.notes));
  for (const note of all('[data-until]')) note.hidden = note.dataset.until !== newest.tag_name;
}
releases().then(drawReleases).catch(() => {});
}
