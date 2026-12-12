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
- **SD-card translations.** A YAML file in `/.crossink/languages/`, selected in
  **Language**, is installed in the resource partition (`spiffs`, 2 x 64 KB slots) and
  overrides the built-in text. A key that it lacks falls back to the built-in
  translation, then to English. This lets you test a fix or a custom wording without
  reflashing. The release ZIP `orbitink-languages-<version>.zip` carries the French
  file generated from the same commit as the firmware.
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
  language, such as Portuguese (`PT2`, no longer supported), keeps
  its installed pack while that pack matches the firmware's keys, and otherwise shows
  English.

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

- Built-in translations are generated from the same commit as the firmware. A
  translation file is validated against the firmware's English source and key set
  before it is installed, so a reader never installs one made for other keys.
- The selected language is saved as a code (`EN`, `FR`). It survives updates and
  rollbacks, and its built-in table always matches the running firmware.

## Future option: online language packs

The download mechanism is kept in the code. To offer online packs again, OrbitInk would
need its own catalog signing key (public half in `src/network/AssetCatalogSignature.cpp`,
private half in the `ASSET_CATALOG_SIGNING_KEY` secret), a GitHub Pages site for
`gh-pages`, `ASSET_DOWNLOAD_BASE_URL` pointing to it, and
`ORBITINK_APP_CAP_LANGUAGE_DOWNLOADS = 1`. The manual simulator check
`run_simulator_smoke_test.py --asset-downloads` drives a German pack and must move to
French first. This is not planned while English and French are built in.

## Web portal

The web portal is not translated yet. Planned approach: mark its text in `web/`
sources, serve one compressed dictionary per language, and pick the reader's current
language. The estimated cost is 15 to 25 KB of flash for English and French. Until
then, the portal is English only and this is a known limitation.
