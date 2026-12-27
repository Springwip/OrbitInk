// Portal languages: English is the pages themselves (reference and fallback); French is one
// shared dictionary of English text -> French, applied to every text node and label, also
// those that page scripts add later. Keys with {} match texts built around a value.
window.portalI18n = (() => {
  const dictUrl = document.currentScript.dataset.dict;
  let dict = null;
  let patterns = [];
  const LABELS = ['placeholder', 'title', 'aria-label', 'alt'];
  const SKIP = new Set(['SCRIPT', 'STYLE', 'TEXTAREA', 'CODE', 'PRE']);
  const compile = key => new RegExp('^' + key.split('{}').map(p => p.replace(/[.*+?^$()|[\]\\]/g, '\\$&')).join('([\\s\\S]+?)') + '$');

  function t(text) {
    if (!dict || typeof text !== 'string') return text;
    const key = text.trim();
    if (!key) return text;
    let out = dict[key];
    if (out === undefined) {
      for (const [re, value] of patterns) {
        const m = key.match(re);
        if (m) {
          let i = 1;
          out = value.replace(/\{\}/g, () => t(m[i++]));
          break;
        }
      }
    }
    if (out === undefined || out === key) return text;
    const at = text.indexOf(key);
    return text.slice(0, at) + out + text.slice(at + key.length);
  }

  // What was last written on each node. The observer reports our own writes too, and some French
  // texts match an English pattern again ("10 pt · 1 Mo" and "{}pt · {}"): translating them
  // a second time would write, and be reported, without end.
  const written = new WeakMap();
  function translated(node, name, value) {
    let last = written.get(node);
    if (last && last[name] === value) return value;
    const out = t(value);
    if (out !== value) {
      if (!last) written.set(node, last = {});
      last[name] = out;
    }
    return out;
  }

  function labels(el) {
    for (const name of LABELS) {
      const value = el.getAttribute(name);
      if (value) {
        const out = translated(el, name, value);
        if (out !== value) el.setAttribute(name, out);
      }
    }
    if (el.tagName === 'INPUT' && (el.type === 'button' || el.type === 'submit') && el.value) {
      el.value = translated(el, 'value', el.value);
    }
  }

  function text(node) {
    const parent = node.parentElement;
    if (parent && (SKIP.has(parent.tagName) || parent.closest('[translate="no"]'))) return;
    const out = translated(node, 'text', node.nodeValue);
    if (out !== node.nodeValue) node.nodeValue = out;
  }

  function tree(root) {
    if (root.nodeType === 3) return text(root);
    if (root.nodeType !== 1 || SKIP.has(root.tagName) || root.closest('[translate="no"]')) return;
    labels(root);
    const walk = document.createTreeWalker(root, NodeFilter.SHOW_ELEMENT | NodeFilter.SHOW_TEXT, {
      acceptNode: n => n.nodeType === 1 && (SKIP.has(n.tagName) || n.getAttribute('translate') === 'no')
        ? NodeFilter.FILTER_REJECT : NodeFilter.FILTER_ACCEPT,
    });
    for (let n = walk.nextNode(); n; n = walk.nextNode()) n.nodeType === 3 ? text(n) : labels(n);
  }

  function reveal() { document.documentElement.classList.remove('i18n-wait'); }

  function apply(lang) {
    document.documentElement.lang = lang;
    document.querySelectorAll('.lang-switch button').forEach(b => b.setAttribute('aria-pressed', b.dataset.lang === lang));
    if (lang !== 'fr') return reveal();
    fetch(dictUrl).then(r => r.ok ? r.json() : Promise.reject(new Error('HTTP ' + r.status)))
      .then(d => {
        dict = d;
        patterns = Object.keys(d).filter(k => k.includes('{}')).map(k => [compile(k), d[k]]);
        new MutationObserver(list => {
          for (const m of list) {
            if (m.type === 'childList') m.addedNodes.forEach(tree);
            else if (m.type === 'characterData') text(m.target);
            else labels(m.target);
          }
        }).observe(document.documentElement, { childList: true, subtree: true, characterData: true,
          attributes: true, attributeFilter: LABELS });
        tree(document.documentElement);
      })
      .catch(error => console.error('French texts unavailable, staying in English:', error))
      .finally(reveal);
  }

  // Native dialogs get the same texts.
  for (const name of ['alert', 'confirm', 'prompt']) {
    const native = window[name].bind(window);
    window[name] = (message, ...rest) => native(t(String(message)), ...rest);
  }

  document.querySelectorAll('.lang-switch button').forEach(b => b.addEventListener('click', () => {
    localStorage.setItem('orbitink_lang', b.dataset.lang);
    document.cookie = 'orbitink_lang=' + b.dataset.lang + '; path=/; max-age=31536000; SameSite=Lax';
    location.reload();
  }));

  const chosen = localStorage.getItem('orbitink_lang');
  if (chosen === 'en' || chosen === 'fr') {
    // The device answers its own texts (settings names...) in the same language.
    document.cookie = 'orbitink_lang=' + chosen + '; path=/; max-age=31536000; SameSite=Lax';
  }
  return { t, apply, chosen };
})();
