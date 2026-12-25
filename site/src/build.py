#!/usr/bin/env python3
"""Write the English and French pages of the OrbitInk website from page.html.

In page.html, [[French||English]] holds both versions of a text, side by side.
Edit page.html or the gallery below, never index.html or fr/index.html.

  python3 site/src/build.py           # writes index.html and fr/index.html
  python3 site/src/build.py --check   # fails if they are not up to date
"""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SITE = HERE.parents[1]
ROOT_URL = "https://springwip.github.io/OrbitInk/"
GITHUB = "https://github.com/Springwip/OrbitInk"

# image name, title (French, English), caption (French, English)
SCREENS = [
    ("home", ("Accueil", "Home"),
     ("Le livre en cours, tes autres lectures et ta semaine.", "Your current book, your other reads and your week.")),
    ("library", ("Bibliothèque", "Library"),
     ("Tes livres par couverture, triés et filtrés comme tu veux.", "Your books by cover, sorted and filtered your way.")),
    ("series", ("Séries", "Series"),
     ("Les tomes d'une même série, réunis sous une seule pile.", "The volumes of a series, gathered in one stack.")),
    ("book", ("Fiche du livre", "Book details"),
     ("Le résumé, la série et ta progression avant d'ouvrir.", "The synopsis, the series and your progress before you open it.")),
    ("reader", ("Lecture", "Reading"),
     ("Le texte, et une ligne d'état discrète.", "The text, and a discreet status line.")),
    ("menu", ("Menu de lecture", "Reading menu"),
     ("Sommaire, texte, signets et annotations sans quitter la page.", "Contents, text, bookmarks and annotations without leaving the page.")),
    ("dictionary", ("Dictionnaire", "Dictionary"),
     ("Garde le doigt sur un mot pour lire sa définition.", "Hold a word to read its definition.")),
    ("stats", ("Mes lectures", "My reading"),
     ("Ton temps de lecture par semaine, par mois ou par année.", "Your reading time by week, month or year.")),
    ("bookorbit", ("BookOrbit", "BookOrbit"),
     ("L'état de la synchronisation et les derniers livres de ton serveur.", "Sync status and the latest books on your server.")),
    ("settings", ("Réglages", "Settings"),
     ("Des réglages rangés par usage.", "Settings grouped by what they are for.")),
]
DEVICES = [
    ("a4", "EEGO Reader A4", 384, None),
    ("4plus", "Metalio E-Ink 4 Plus", 491,
     ("Captures de simulation, non validées sur une vraie liseuse. L'interface est propre à la 4 Plus, encore en développement.",
      "Simulator captures, not validated on a real reader. This interface is specific to the 4 Plus, still in development.")),
]

# Sends a first visit in French to the French page, and keeps the old #fr and #en links working.
HEAD_SCRIPT = {
    "en": "document.documentElement.className='js';{let h=location.hash.slice(1),l=h==='fr'||h==='en'?h:null;"
          "try{if(l)localStorage.setItem('orbitink-lang',l);else l=localStorage.getItem('orbitink-lang')}catch{}"
          "if(l==='fr'||!l&&/^fr/i.test(navigator.language))location.replace('fr/'+(h==='fr'?'':location.hash))}",
    "fr": "document.documentElement.className='js'",
}


def gallery(lang: str) -> str:
    i = 0 if lang == "fr" else 1
    out = []
    for device, name, height, warning in DEVICES:
        out.append(f'  <div class="shelf" data-device="{device}" role="group" aria-label="{name}">')
        out.append(f'    <h3 class="shelf-name">{name}</h3>')
        if warning:
            out.append(f'    <p class="warn">{warning[i]}</p>')
        out.append('    <ul class="strip">')
        for image, title, caption in SCREENS:
            suffix = "" if image == "reader" else f"-{lang}"
            zoom = f"Agrandir : {title[0]}" if i == 0 else f"Enlarge: {title[1]}"
            out.append(f'      <li><button type="button" class="device" aria-label="{zoom}"><img class="shot" loading="lazy" '
                       f'src="{{base}}site/img/{device}-{image}{suffix}.webp" width="276" height="{height}" alt=""></button>'
                       f'<h4>{title[i]}</h4><p>{caption[i]}</p></li>')
        out.append("    </ul>\n  </div>")
    names = "".join(f'<button type="button">{title[i]}</button>' for _, title, _ in SCREENS)
    label = ("Choisir un écran", "Choose a screen")[i]
    before, after = (("Écran précédent", "Écran suivant"), ("Previous screen", "Next screen"))[i]
    out.append(f'  <div class="in ctrl" hidden><div class="arrows"><button type="button" id="prev">←<span class="vh">{before}</span></button>'
               f'<p id="count"></p><button type="button" id="next">→<span class="vh">{after}</span></button></div>'
               f'<div class="names" role="group" aria-label="{label}">{names}</div></div>')
    return "\n".join(out)


def typography(page: str, lang: str) -> str:
    """Curly apostrophes, and no-break spaces before French punctuation, outside tags."""
    parts = re.split(r"(<script.*?</script>|<[^>]*>)", page, flags=re.S)
    for n, part in enumerate(parts):
        if part.startswith("<script"):
            continue
        if part.startswith("<"):
            if not re.search(r'(alt|content|aria-label)="', part):
                continue
        part = part.replace("'", "’").replace("E-Ink", "E\u2011Ink")
        if lang == "fr":
            part = re.sub(r" ([:;!?»%])", "\u00a0\\1", part).replace("« ", "«\u00a0")
        parts[n] = part
    return "".join(parts)


def build(lang: str) -> str:
    page = (HERE / "page.html").read_text(encoding="utf-8")
    page = page.replace("{gallery}", gallery(lang))
    page = re.sub(r"\[\[(.*?)\|\|(.*?)\]\]", r"\1" if lang == "fr" else r"\2", page, flags=re.S)
    current = 'aria-current="true"'
    values = {"lang": lang, "base": "../" if lang == "fr" else "", "root": ROOT_URL, "gh": GITHUB,
              "url": ROOT_URL + ("fr/" if lang == "fr" else ""), "head_script": HEAD_SCRIPT[lang],
              "en_href": "../" if lang == "fr" else "./",
              "fr_current": current if lang == "fr" else "", "en_current": current if lang == "en" else ""}
    for name, value in values.items():
        page = page.replace("{" + name + "}", value)
    page = page.replace("<!DOCTYPE html>", "<!DOCTYPE html>\n<!-- Generated by site/src/build.py: edit site/src/page.html. -->", 1)
    return typography(page, lang)


def main() -> int:
    stale = []
    for lang, path in (("en", SITE / "index.html"), ("fr", SITE / "fr" / "index.html")):
        page = build(lang)
        if "--check" in sys.argv:
            if not path.exists() or path.read_text(encoding="utf-8") != page:
                stale.append(str(path.relative_to(SITE)))
        else:
            path.parent.mkdir(exist_ok=True)
            path.write_text(page, encoding="utf-8")
    for path in stale:
        print(f"{path} is not up to date: run site/src/build.py", file=sys.stderr)
    return 1 if stale else 0


if __name__ == "__main__":
    raise SystemExit(main())
