# Localization policy

This policy is permanent. It applies to `develop`, the only permanent branch,
and its checks are part of the validation of every OrbitInk change.

## Supported interface languages

| Code | Language | Source | Role |
| --- | --- | --- | --- |
| `EN` | English | `lib/I18n/translations/english.yaml` | Source of truth and fallback |
| `FR` | French (France) | `lib/I18n/translations/french.yaml` | Full translation |

Every change keeps these two complete. `scripts/check_translations.py` refuses any other file
in `lib/I18n/translations/`, including one brought back by an upstream sync. When an
upstream merge modifies a removed translation, resolve the conflict by keeping the
file deleted.

Six more languages can be downloaded from the reader. Their sources are in
`lib/I18n/downloadable/`: German (`DE`), Spanish (`ES`), Italian (`IT`), Dutch (`NL`),
Portuguese of Brazil (`PT`) and of Portugal (`PT2`). They follow English at their own pace: a
text not translated yet, or whose English changed, shows in English. A language can join
them when its translation is good and complete, when it needs only the characters of the
title fonts (Latin-1, `Œ` and `œ`) and when one singular and one plural form are enough
for its grammar.

This covers only the interface. Book languages, dictionaries,
hyphenation, fonts and BookOrbit content keep their multilingual support.

## How the languages reach the reader

- **Built into the firmware.** English and French are compiled into every build
  (`custom_i18n_builtin_langs = en,fr` in `platformio.ini`). They need no download or
  SD card, and each firmware carries the translations that match its own keys. On the
  EEGO A4, French costs about 33 KB of application flash. It uses no RAM, because the
  tables are read from flash.
- **Downloaded, for the other languages.** `scripts/build_languages.py` makes one
  `<code>.lang` file per language and the list `languages.json`, published in the
  `languages/` folder of [OrbitInk-Assets](https://github.com/Springwip/OrbitInk-Assets).
  **Language > Download a language** puts the file in `/.orbitink/languages/` after checking
  its size and SHA-256, then restarts. At boot the file (about 45 KB) is read into PSRAM. If it is
  missing or damaged, the interface starts in English.
- **A text is tied to its English.** A file names each text by a hash of its key and of its
  English text. A file made for another version gives every text the two versions share, and
  the firmware shows the others in English, so a firmware update or a rollback never shows a
  wrong text and never breaks a printf format. The Language list shows **Update** when the
  file online has changed.
- **YAML files are not read from the SD card.** To try a wording, change the source, build
  the files and copy the `.lang` one to the card. The two 64 KB language slots of the resource
  partition, used until December 2026, are no longer written; the partition table is unchanged.
- **Frozen registry.** `lib/I18n/languages.json` keeps every historical language
  identity and its order. Never remove or reorder an entry: saved settings store
  indices and codes and keyboard layouts use the codes. A reader set to a language
  it has no file for starts in English, and uses the file once it is downloaded.

### Why built-in rather than the resource partition

OTA updates write only the application partition. A language stored in the resource
partition would not be updated with the firmware: after each update, its text would
stop matching the new keys, and changed strings would show in English until the pack
was downloaded again. The downloaded languages accept that, on the SD card; built-in tables are always consistent with the firmware,
including after a rollback, and are available with no network. Do not change the
partition table for languages without a technical justification and the maintainer's approval.

## Rules for every change

1. `english.yaml` is the reference. Every new or changed English key is translated in
   French in the same change.
2. A feature, lot or fix is not done until its text is complete in both languages.
   This covers the reader interface, settings, menus and dialogs, error messages,
   notifications, the web portal, BookOrbit features, the diagnostics centre and
   OrbitInk Next work.
3. User-facing text in firmware code goes through `tr(STR_*)`. Logs may stay in English.
4. printf-style strings use a `_FORMAT` suffix and keep the same conversions in every
   language.
5. French follows France's conventions (for example a space before `:`, `;`, `?`
   and `!`, and *liseuse* for the device).
6. Use the terms in [localization-glossary.md](localization-glossary.md). Add a term
   there when a new concept appears.
7. Translations must fit e-ink screens: prefer short wording, and check new or longer
   strings on the EEGO A4 and Metalio simulator profiles.
8. Do not translate technical identifiers: SD paths such as `/.orbitink/...`, file
   names, the BookOrbit/KOReader device identifiers, and product names (OrbitInk,
   BookOrbit, KOReader, Calibre, CrossPoint Sync).
9. The six downloaded languages are not part of a feature: leave them as they are. When
   their texts are brought up to date, run `scripts/build_languages.py --accept`, then build
   the files and publish them in OrbitInk-Assets, the list and what changed in one commit.
   When English drops a key, remove it from their sources too.
10. Keep licences and attributions. The French text comes from the
   CrossPoint Reader and CrossInk community translations (MIT). See
   [NOTICE.md](../../NOTICE.md).

## Automated checks

`python3 scripts/check_translations.py` runs in CI (job **Translations**), together with
its own tests and the language cache and pack generator tests. It fails on:

- a translation file for an unsupported language, or a wrong language identity;
- missing, empty, obsolete or duplicated keys;
- printf conversions, line breaks or SD paths that differ from English;
- invalid UTF-8, non-NFC text, CRLF line endings, a byte order mark or control
  characters;
- in a downloaded language: an unknown key, a printf conversion or SD path that differs, or a
  character the title fonts do not have;
- a value still identical to English that `lib/I18n/same-as-english.json` does not list
  (brand names, units and formats are listed there on purpose);
- a visible "OrbitInk" in any language;
- a built-in table over 64 KiB or a pack over the 64 KiB cache slot;
- text drawn on screen from a string literal instead of `tr(STR_*)`.

Unused English keys, and the texts a downloaded language is still missing, are reported as warnings. Run `python3 scripts/check_translations.py
--report` to see the sizes. Text overflow and truncation are checked by reviewing
labelled simulator screenshots on the EEGO A4 and Metalio profiles for every lot that
adds or changes text.

## Versions, updates and rollbacks

- Built-in translations are generated from the same commit as the firmware, so they
  always match its keys.
- The selected language is saved as a code (`EN`, `FR`, `DE`). It survives updates and
  rollbacks. A firmware without downloads starts in English and keeps the saved code.

## Web portal

The web portal is available in English and French only: with another language on the reader, it
is in English (owner's decision, 12 December 2026,
part of R3).

- **English is the pages themselves.** `web/templates/` and `web/pages/` are written in
  English, which stays the reference and the fallback. The HTML is never duplicated per
  language.
- **One shared French dictionary.** `web/i18n/fr.json` maps each English text to its
  French text. A key containing `{}` is a pattern for a text built around a value (a
  count, a file name, an error); the captured values are translated in turn when the
  dictionary knows them. The generic `{}, {}` pattern must stay last. The build
  (`scripts/build_web.py`) compresses it and the firmware serves it once at
  `/lang/fr.json?v=<hash>`, cached by the browser.
- **One shared runtime.** `web/assets/i18n.js` (served at `/i18n.js`, cached) translates
  every text node, the `placeholder`, `title`, `aria-label` and `alt` labels, button
  values and native dialogs, including the text that page scripts add later (a
  `MutationObserver`). Elements marked `translate="no"` (file and folder names,
  breadcrumbs, the language buttons, the brand line) and `script`, `style`, `textarea`,
  `code` and `pre` are left alone. If `/i18n.js` or the dictionary cannot load, the
  portal stays in English and keeps working.
- **Language choice.** By default the portal follows the reader's language
  (`language` in `/api/status`). The **EN / FR** switch in the sidebar (or the mobile
  menu) stores the choice in the browser (`localStorage` and the `orbitink_lang`
  cookie) without changing the reader's language. A French page stays hidden until
  translated (at most 1.5 s), so English never flashes first.
- **Texts sent by the reader.** Setting names, options and other device texts in API
  answers come from the firmware's own EN/FR tables: the server answers in the page's
  language through `I18n::ScopedLanguage`, which overrides `tr()` for the web server
  task only (thread-local) and never touches the reader's own language.
- **Not translated on purpose.** The brand line ("Your reading. In sync.", English on
  the reader too), file and folder names, technical identifiers (reset reasons, paths,
  versions) and the browser's own file-picker button, which the browser draws in its
  own language.

Checks: `python3 scripts/test_web_i18n.py` fails when a visible HTML text, label or a
literal message passed to the portal's message helpers (dialogs, toasts, status lines,
errors) has no French translation, or when a dictionary entry is malformed. The native
test `I18nScopedLanguageTest` checks the per-request language. Every change to `web/`
adds its French text to `web/i18n/fr.json` in the same commit, and is checked in both
languages on desktop, tablet and mobile widths.

Cost on the EEGO A4: about 14 KB of application flash (dictionary 9.8 KB and runtime
1.3 KB compressed, about 0.4 KB per page for the language switch and the fallback, and
the server code), no static RAM. The dictionary is parsed in the browser, not on the
reader.
