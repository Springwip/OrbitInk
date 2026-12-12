# Localization policy

This policy is permanent. It applies to `main`, `beta` and `develop/orbitink-next`,
and its checks are part of the validation of every OrbitInk change.

## Supported interface languages

| Code | Language | Source | Role |
| --- | --- | --- | --- |
| `EN` | English | `lib/I18n/translations/english.yaml` | Source of truth and fallback |
| `FR` | French (France) | `lib/I18n/translations/french.yaml` | Full translation |

No other interface language is maintained. `scripts/check_translations.py` refuses any
other file in `lib/I18n/translations/`, including one brought back by an upstream sync.
When an upstream merge modifies a removed translation, resolve the conflict by keeping
the file deleted.

This restriction covers only the interface. Book languages, dictionaries,
hyphenation, fonts and BookOrbit content keep their multilingual support.

## How the languages reach the reader

- **Built into the firmware.** English and French are compiled into every build
  (`custom_i18n_builtin_langs = en,fr` in `platformio.ini`). They need no download or
  SD card, and each firmware carries the translations that match its own keys. On the
  EEGO A4, French costs about 33 KB of application flash. It uses no RAM, because the
  tables are read from flash.
- **No SD-card translations.** Since 12 December 2026 (flash study P10) the firmware
  does not read interface translations from the SD card: `ORBITINK_SD_UI_LANGUAGES = 0`
  in `lib/I18n/I18n.h` leaves the installer, its key table and its 3 KB lookup index
  out of the firmware (about 47 KB of flash). A YAML file in `/.crossink/languages/` is
  ignored, and **Language** lists English and French only. To try a wording, change
  the YAML source and rebuild. The installer's code and native tests stay in the
  repository, built with the value 1. The release ZIP `orbitink-languages-<version>.zip`
  still carries the French file and the editor template for translators, and the
  hyphenation packs. The two 64 KB language slots of the resource partition are no
  longer written; the partition table is unchanged.
- **No online language packs.** OrbitInk publishes no language catalog and depends on
  no CrossInk language publication. Online language downloads are turned off at build
  time (`ORBITINK_APP_CAP_LANGUAGE_DOWNLOADS = 0` in `include/AppCapabilities.h`): the
  **Download Languages** row is hidden and What's New never offers a language
  download. Hyphenation pack downloads are a separate feature and are not affected;
  they still come from CrossInk BookOrbit's catalog, and the same packs ship in the
  OrbitInk release ZIP for SD installation. English and French hyphenation are built
  in (French patterns cost about 7 KB of flash), so French books need no pack; the
  French pack in the catalog and ZIP is ignored by OrbitInk.
- **Frozen registry.** `lib/I18n/languages.json` keeps every historical language
  identity and its order. Never remove or reorder an entry: saved settings store
  indices and codes and keyboard layouts use the codes. A reader set to another
  language, such as Portuguese (`PT2`, no longer supported), or one installed from the
  SD card by an earlier firmware, starts in English. The installed copy is not erased:
  rolling back to an earlier firmware finds it again.

### Why built-in rather than the resource partition

OTA updates write only the application partition. A language stored in the resource
partition would not be updated with the firmware: after each update, its text would
stop matching the new keys, and changed strings would show in English until the pack
was downloaded again. Built-in tables are always consistent with the firmware,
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
8. Do not translate technical identifiers: SD paths such as `/.crossink/...`, file
   names, the BookOrbit/KOReader device identifiers, and product names (OrbitInk,
   BookOrbit, KOReader, Calibre, CrossPoint Sync).
9. Keep licences and attributions. The French text comes from the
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
- a value still identical to English that `lib/I18n/same-as-english.json` does not list
  (brand names, units and formats are listed there on purpose);
- a visible "CrossInk" in any language;
- a built-in table over 64 KiB or a pack over the 64 KiB cache slot;
- text drawn on screen from a string literal instead of `tr(STR_*)`.

Unused English keys are reported as warnings. Run `python3 scripts/check_translations.py
--report` to see the sizes. Text overflow and truncation are checked by reviewing
labelled simulator screenshots on the EEGO A4 and Metalio profiles for every lot that
adds or changes text.

## Versions, updates and rollbacks

- Built-in translations are generated from the same commit as the firmware, so they
  always match its keys.
- The selected language is saved as a code (`EN`, `FR`). It survives updates and
  rollbacks, and its built-in table always matches the running firmware.

## Future option: online language packs

The download mechanism is kept in the code. To offer online packs again, OrbitInk would
need its own catalog signing key (public half in `src/network/AssetCatalogSignature.cpp`,
private half in the `ASSET_CATALOG_SIGNING_KEY` secret), a GitHub Pages site for
`gh-pages`, `ASSET_DOWNLOAD_BASE_URL` pointing to it,
`ORBITINK_APP_CAP_LANGUAGE_DOWNLOADS = 1` and `ORBITINK_SD_UI_LANGUAGES = 1` (the
build refuses the first without the second). The manual simulator check
`run_simulator_smoke_test.py --asset-downloads` drives a German pack and must move to
French first. This is not planned while English and French are built in.

## Web portal

The web portal is available in English and French (owner's decision, 12 December 2026,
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
