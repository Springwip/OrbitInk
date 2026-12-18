# IBM Plex Sans Hebrew (Regular, Bold)

Hebrew fallback of the built-in UI fonts (`inter_8/10/12`, U+05D0-05EA), see
`lib/EpdFont/scripts/convert-builtin-fonts.sh`.

- Version 1.2, unmodified static TTFs as served by Google Fonts
  (`fonts.gstatic.com/s/ibmplexsanshebrew/v12/`).
- Converting the committed `inter_10_regular.h` again with these files and the
  historical converter settings gives a byte-identical header, so they are the files
  the existing Hebrew glyphs came from.
- Licence: SIL Open Font License 1.1 (`OFL.txt`), upstream project
  https://github.com/IBM/plex.
