# Changelog

All notable changes to OrbitInk are documented here. OrbitInk follows
[Semantic Versioning](https://semver.org) with its own numbers: the stable release for the
EEGO A4 is 1.0.0, after release candidates 1.0.0-rc.N, and the stable release with a working
Metalio E-Ink 4 Plus will be 2.0.0. The betas before it took CrossPoint's numbers
(2.1.0-beta.3 to 2.1.0-beta.10) and the first test builds their earlier names (0.1.0-alpha.1,
0.1.0-beta.1, 0.1.0-beta.2); the updater places all of them before 1.0.0-rc.1.

The development line that preceded OrbitInk is archived in
[docs/history/crosspoint-bookorbit-changelog.md](docs/history/crosspoint-bookorbit-changelog.md).

## [Unreleased]

### 1.2.0 (2027-01-02)

BookOrbit syncs no longer restart the EEGO A4, books open in Bitter by default, sleep screens show PNG
and JPEG images, whole lists of missing books download in one run, and reading places and highlights
follow KOReader's. Each book is laid out again once.

#### Added

- **PNG and JPEG sleep screens**: the Custom sleep screen shows PNG and JPEG images as well as BMP, pinned from Files
  or drawn from the sleep folder, and `/sleep.png` or `/sleep.jpg` at the root of the card. JPEG files go up to
  6144 pixels a side and PNG files up to 4096. Interlaced PNG files are not read, and the rotation a phone notes in a
  photo is ignored. The first sleep with a new image takes longer, since the image is prepared once and kept. An image
  that cannot be read is skipped. Pinning an image from a sleep screen that shows none now switches to Custom; a PNG
  used to switch to Page Overlay. Tried in the simulator, not on a reader yet.

#### Changed

- **Reading font**: Bitter replaces Lexend Deca in the firmware and is the default, at 14 pt with 120 % line
  spacing. On the EEGO A4, the default margins are 10 at the top and bottom and 15 on the sides. A reader that
  is already set up keeps its size, spacing and margins. Lexend Deca becomes a download in Download Fonts: until
  it is on the card, a reader set to Lexend Deca shows Bitter, and it comes back once downloaded.
- **EEGO A4 icons**: circles are round again, symmetrical icons are symmetrical, and the strokes of the
  offline sign no longer run together.
- **Downloads**: dictionaries, interface languages, hyphenation packs, fonts and OPDS books show
  their progress on the same page as the BookOrbit Catalog, and sizes follow the interface
  language ("21,0 / 48,3 Mo" in French).
- **Font downloads**: three more families, Libron, NV Garamond and NV Jost, from the
  [ebook-fonts](https://github.com/nicoverbruggen/ebook-fonts) collection. The list is read online, so
  they also show up in 1.0.0-rc.1 and later.
- **End of an update**: the reader shows the OrbitInk start screen and says that it restarts, instead
  of asking to hold the power button. An install from the SD card uses the Update page.
- **Home without a book**: when the card holds no book, Home says so and offers two ways to bring
  one, the BookOrbit Catalog (or its set-up) and File Transfer.
- **Settings in the web portal**: one section at a time, named as on the reader, instead of about a hundred
  rows in one list. Controls has one line per button, with its short and long press, and the tap zones are
  laid out as on the page. Light schedules and the UTC offset are shown as times. Buttons the reader does
  not have are left out. Saved settings do not change. Not tried on a reader yet.
- **BookOrbit sync from Home and Sync on Sleep**: less waiting before the Wi-Fi. The reader looked for the
  statistics of each book one by one on the card. It now reads them in one pass. On an EEGO A4 with 126 books, the
  old way took 3.3 s. The new one was counted on a simulated card, not timed on a reader yet.
- **BookOrbit sync on the EEGO A4**: a sync no longer restarts the reader, neither before nor after, whether it
  starts from a book, when opening one or from Home. It still restarts when memory is short. Sync on Sleep does not
  change. On the Metalio E-Ink 4 Plus, a sync restarts as before. Tried in the simulator, not on a reader yet.
- **Confirmations**: larger text, and two full-width buttons of the same size at the bottom of the page.
- **My reading**: the Month chart has a dot under each day.
- **Battery icon**: the gauge now fills to the exact level instead of three bars, in the menus, the quick settings
  and the reading page. While charging, a bolt stands beside it and the level stays visible. On the Metalio
  E-Ink 4 Plus, the icon of the reading page is as tall as the text.
- **Flash memory on the EEGO A4**: it is read over four data lines instead of two, which should shorten the
  layout of a chapter. The reader checks these reads at each start and goes back to two lines if they are wrong,
  or after a crash. No USB install is needed. Not tried on a reader yet, and the gain is not measured.
- **Memory**: the EEGO A4 has 25 KB more free memory, and the firmware is smaller on both readers.
- **Secure connections** go through a single library, the Mbed TLS that ships with ESP-IDF. wolfSSL, which
  BookOrbit, OPDS, KOReader sync, fonts, dictionaries and the update download used beside it, is gone.
  Certificates are checked as strictly as before, against the same authorities and the roots in
  `/.orbitink/certs/`. A server limited to RSA keys under 2048 bits, to Ed25519 certificates or to key
  exchanges without forward secrecy is now refused.
- **Licenses**: with wolfSSL gone, [NOTICE.md](NOTICE.md) no longer lists a GPL library in the firmware.

#### Security

- The update check and the download of hyphenation packs now refuse an expired certificate. They already
  checked its authority and its name, but not its dates.
- File Transfer now refuses requests made by another website open in a browser on the same network. Open it by the
  IP address of the reader or its `.local` name: a public domain name pointing at it no longer works. Not tried on
  a reader yet.
- **Fonts**: the reader checks fonts more strictly before using them.

#### Fixed

- **BookOrbit downloads on the EEGO A4**: the download screen now opens with a complete refresh. The
  covers of the catalog showed through as darker patches, for the whole run when downloading several
  books. Opening it takes about 0.2 s more. Not tried on a reader yet.
- **Text page of the reading menu on the EEGO A4**: moving through its lines with the buttons no
  longer draws the text sample again. It took two refreshes at each press, and the sample blinked.
  One light refresh of the lines is left. Not tried on a reader yet.
- **Long downloads and updates on the EEGO A4**: the title, the clock and the button turned gray in
  patches during a long download. The screen now takes a complete refresh from time to time, at the
  Refresh Frequency setting, but never more than once in 10 progress updates. This covers books,
  dictionaries, hyphenation, languages, fonts and updates. "Never" keeps the old behavior.
  Not tried on a reader yet.
- **Download missing books** downloads every missing book of the list in one run, instead of 30 at a
  time. A book the server refuses is passed over and counted, a lost Wi-Fi connection is waited for
  up to 30 seconds, and the run ends by itself when the server no longer answers. Tried with 300
  books in the simulator, not on a reader yet.
- **Diagnostics export**: the file said it was anonymized but kept the Wi-Fi name and the address of
  the BookOrbit server in some lines. Both are now removed, from older journals too.
- **Bookmarks**: a sync now sends every bookmark waiting in a book, oldest first, and a book with more
  than 64 bookmarks now tells BookOrbit which ones you deleted (up to 500). Not tried on a reader yet.
- **Wi-Fi**: the reader remembers up to 32 networks instead of 8, and says when one cannot be saved.
  The ninth was forgotten without a word.
- **Reading statistics**: up to 8,000 pages read in a book without a sync now reach BookOrbit. Past
  2,000, the oldest were dropped.
- **Ratings and abandoned marks** are kept for every BookOrbit book. With more than 256 books, rating
  one more erased the first ones.
- **Files**: Select all takes up to 2,000 items instead of 256, and a folder of up to 2,000 entries can
  be moved instead of 512.
- **Full card**: on an exFAT card without any free space, a write is now refused. It could never end, and the
  reader stopped responding. Reproduced and fixed on a computer, not tried on a reader yet.
- **Books with a stray "&"**: a chapter where "&" is written alone ("AT&T") is shown to its end instead of
  stopping there, and the same mistake in the title or the contents no longer keeps the book from opening
  or its contents from showing. Every chapter is laid out again the first time it is opened. A book already
  opened without its contents shows them once its cache is cleared. Not tried on a reader yet.
- **Page Overlay**: PNG drawings saved with 2, 4 or 16 colors are drawn properly.
- **BookOrbit downloads** no longer open a second secure connection for each book. The file comes on the
  connection its details came on, and the next book uses it too. On the EEGO A4 a connection takes over
  2 s to open. Tried in the simulator, not on a reader yet.
- **Metalio E-Ink 4 Plus (never tried on the device)**: the firmware starts from the maker's own settings: SD card at
  20 MHz, sensors and touch bus at 100 kHz, PSRAM at 200 MHz, Wi-Fi at 12 dBm and screen voltage at 1.20 V, no longer
  measured at each start. Settings are saved between two screen refreshes, never during one, and the Wi-Fi power
  chosen in the settings is no longer replaced by a higher one.
- **Metalio E-Ink 4 Plus**: the screen refreshes again while a computer has the USB serial port open. Each refresh
  stopped a third of the way down. Found and measured on the device.
- **Metalio E-Ink 4 Plus**: a tap in a menu draws the screen once, in black and white, and the greys follow when
  you stop. It drew the screen twice each time.
- **Metalio E-Ink 4 Plus**: bigger keys on the keyboard, and one refresh for each key typed instead of three.
- **Metalio E-Ink 4 Plus**: menus clean the whole screen by themselves when you stop after 15 quick refreshes, and
  quick refreshes no longer push black that stays black. They erase the last screen better, for about 0.1 s more.
- **Metalio E-Ink 4 Plus**: the greys of a small change do reach the screen. The part of a cover that a message had
  hidden stayed in black and white.
- **Metalio E-Ink 4 Plus**: the sleep screen turns the whole panel white before it is drawn, so that the last screen
  does not show through.
- **Metalio E-Ink 4 Plus**: a short press on a volume key counts. The keys were read four times a second at rest, and
  about half of the short presses were missed on the device.
- **Metalio E-Ink 4 Plus**: Previous and Next under the screen turn the pages and move in the lists. They did nothing.
- **Metalio E-Ink 4 Plus**: a touch made while the reader is busy is no longer lost. These three changes are
  not tried on the device yet.
- **Metalio E-Ink 4 Plus**: an image that the screen did not take is drawn again within a second, and before the
  reader sleeps. It was taken for shown, and the old screen stayed. Not tried on the device yet.
- **Touch just after a change of screen**: the buttons and rows of a new screen answer as soon as it starts to appear,
  0.2 to 0.9 s earlier. A finger put down on the old screen no longer lands on the new one. Not tried on a reader yet.
- **Home key**: a single press answers 0.1 s sooner. Set its double press to do nothing and it answers at once.
- **Metalio E-Ink 4 Plus**: error messages close with the Confirm key or a tap, since the reader has no Back key, and
  the volume keys change the brightness in the light panel.
- **Metalio E-Ink 4 Plus, reading**: once a page of an EPUB is shown, the next one is drawn ahead in memory, as on the
  EEGO A4. A page with a picture takes one refresh instead of two. The gain is not measured on the device yet.
- **Reading place**: changing the font or turning the screen back and forth no longer moves you back in an EPUB, and
  coming back from a note lands on the same words. A page with only a picture is found again too.
- **BookOrbit sync no longer deletes a different file**: when a book on the card was recognised as one already
  downloaded, its file was removed as a duplicate without a look inside, even an edition of your own. Now only a copy
  identical to the last byte is removed. Not tried on a reader yet.
- **Place received from BookOrbit**: in a chapter with insets or quotes, a place or a bookmark coming from another
  device no longer opens several pages too early. Not tried on a reader yet.
- **Reading place sent to BookOrbit and KOReader**: it was counted a few letters too far in most books, and further
  after hidden text or an image shown by its description. The start of a page is now the same place for KOReader's
  engine, which the tests take as reference. Each book is laid out again once. A place saved after hidden text or such
  an image can move a little the first time. Not tried on a reader yet.
- **Ends of a highlight in KOReader**: in books whose files are indented, a highlight from the reader started a letter
  early in KOReader and missed its last one. Its position now follows KOReader's engine. Those already made keep
  theirs, since BookOrbit knows a highlight by its position. Not tried on a reader yet.
- **Date of a highlight on BookOrbit**: highlights made on the reader showed an hour or two early on BookOrbit, or on
  the day before. They now carry local time, as KOReader's do. Those already made keep their date. Not tried on a
  reader yet.
- **Books that did not open**: an EPUB whose files are listed with a "./" or a folder to skip in their path was refused
  as invalid. It now opens. So do books whose package uses prefixed XML names, holds several packages, or ends with a
  long comment in its ZIP file. Not tried on a reader yet.
- **Table of contents**: the contents of more books show, among them those with two contents files, a file kept in
  another folder or an unnamed list. Not tried on a reader yet.
- **Tables inside tables** no longer lose their text, and a chapter saved in windows-1252 or ISO-8859-1 shows instead of
  staying empty. Each book is laid out again once. Not tried on a reader yet.
- **Hebrew and Arabic**: brackets, numbers, prices and words in another script take the place Unicode gives them. Mixed
  lines could have words in the wrong order. Not tried on a reader yet.
- **Publisher styles**: `!important`, `inherit`, invalid values and the less common units are read as a browser reads
  them. Not tried on a reader yet.
- **Dictionaries**: definitions written in HTML keep their lines, lists, table cells and special characters. Not
  tried on a reader yet.
- **Covers in PNG**: transparent parts are white instead of black, and colors turn into the same grays as in a JPEG.
  Covers already made keep their look. Not tried on a reader yet.
- **Pictures in CMYK JPEG** show an empty frame instead of noise. They are still not supported.
- **File transfer over WebDAV**: a "+" in a file name is kept. "C++.epub" was saved as "C  .epub". Not tried on a
  reader yet.
- **OPDS catalogs**: a book keeps its own identifier when the catalog gives its ISBN too, and a long title is no longer
  cut in the middle of a letter. Not tried on a reader yet.
- **Time zone of Vancouver**: it stays on summer time all year, as British Columbia decided for 2026.
- **Settings backups**: restoring the oldest of the five backups failed and erased it. Not tried on a reader yet.
- **Books read again in one sitting**: BookOrbit did not count such a read unless it was started with "Read again",
  since the reader never said that it opened on the first page. Not tried on a reader yet.
- **Highlights with a BookOrbit account**: the text kept for a highlight was sometimes cut, or ended with stray
  characters. A highlight already damaged stays as it is. Not tried on a reader yet.
- **Reading time of a book**: it no longer restarts from zero when the card fails to answer while the book is opened.
  What you read meanwhile is added to it when you leave the book, if the card answers again. Not tried on a reader yet.
- **Moving a folder into itself**: over WebDAV or USB, a folder moved into one of its own subfolders disappeared with
  its books, and the reader answered that all went well. The move is now refused. Not tried on a reader yet.
- **Menus**: pressing a key or touching the screen while a list of choices was being drawn could corrupt memory and restart
  the reader. The press now waits for the drawing. Not tried on a reader yet.
- **Replaced books**: an EPUB copied over an older one from a computer is indexed again, and keeps your place.
- **Card errors while reading**: a passing read error no longer looks like the end of the book, and a chapter or a
  picture read by half is not kept. These three changes are not tried on a reader yet.
- **Text files**: turning the screen, or changing the font or its size, stays on the text you were reading. It could go
  back up to ten pages.
- **Text files**: a passing card error while a book opens no longer cuts the book short for good.
- **My reading**: a card that failed once to read the minutes of each day, or a clock showing a wrong date, could
  empty the whole year. Such a date now has to be seen on two different days. Not tried on a reader yet.
- **Series from BookOrbit**: if the card failed to read their list, the next download replaced the whole list. It
  is now left alone. Not tried on a reader yet.
- **Settings of a book**: a failed read of the card, or a power cut while saving, could reset the font, the
  margins and the other choices made for one book. Not tried on a reader yet.
- **Saved items**: deleting every highlight of a book now asks first, as for its bookmarks.
- **A book downloaded again**: a failed read of the old copy could lose its bookmarks and highlights. They now
  follow at the next opening. Not tried on a reader yet.
- **Deleting a book**: the other copy of the same file keeps its bookmarks and highlights, and so does a book that
  the card refuses to delete. Not tried on a reader yet.
- **Damaged cache**: a book whose cache is damaged on the card is laid out again. The reader restarted at each
  opening. Not tried on a reader yet.
- **File transfer over WebDAV**: an upload sent in chunks, without its length, no longer empties the file it
  replaces. It is refused. Not tried on a reader yet.
- **Missing chapters**: a failed read of the card while a book was first opened could leave a chapter out for good.
  The book now has to be opened again. Not tried on a reader yet.
- **Screens that wait for a message to appear**: the work could start while an older frame was still on its way,
  before the message itself was drawn. Not tried on a reader yet.
- **Chapters cut short**: running out of memory in the middle of a chapter no longer saves it without its end. Not
  tried on a reader yet.
- **Plain text books**: files made of very long paragraphs no longer take ages to open. Not tried on a reader yet.
- **Reading progress sent to BookOrbit**: the first pages of a very long chapter were reported too far in the book. Not
  tried on a reader yet.
- **Clock**: one wrong date received from the network no longer comes back at every restart; the next time sync removes
  it for good. Not tried on a reader yet.
- **Screens drawn while they change**: a list or a text replaced during a redraw could show wrong characters, or
  restart the reader at worst. Settings, Wi-Fi, OPDS, BookOrbit, highlights, dictionaries, the book sheet, the reader
  menu and the keyboard are covered. Not tried on a reader yet.
- **Lost reading position**: a book opened while the card did not answer starts at the beginning, but leaving it no
  longer saves that place over yours. Not tried on a reader yet.
- **Cut covers**: a reset or a full card while a cover is being prepared no longer leaves half a picture for good, and
  a card error no longer makes the reader give up on a cover that is fine. Not tried on a reader yet.
- **Broken PNG pictures**: a book picture or a sleep picture that is not really a PNG no longer keeps memory until the
  next restart. Not tried on a reader yet.
- **Books read again**: a card error no longer counts a finished read twice nor forgets the earlier ones. The number of
  finished books also goes down when BookOrbit marks a book unfinished. Not tried on a reader yet.
- **Reading place shared with KOReader**: in books whose files are indented or wrapped, KOReader could stay at
  the start of the book or open another passage, and a place from KOReader could open the wrong lines here.
  Both ways now count the text as KOReader's engine does, and are checked against that engine. Windows line
  breaks and texts longer than 8,192 characters are covered too. Partly adapted from CrossInk BookOrbit.
  Not tried on a reader yet.
- **Reading place from BookOrbit**: a place at the top of a page no longer opens the page before, and a ">" in the
  description of a picture no longer loses the place. Not tried on a reader yet.
- **Japanese reading aids (ruby)**: they stay over their word when an earlier word is cut at the end of a line. Not
  tried on a reader yet.
- **Full-page pictures on the 4 Plus**: kept in memory between the passes of their greys instead of being read from the
  card each time. Not tried on a reader yet.
- **BookOrbit sync**: a request that does not fit in memory is put off instead of being sent cut short. Not tried on a
  reader yet.
- **OPDS catalogs**: Back and Home leave a catalog that is slow to answer, and replacing a book keeps its notes and
  place. Not tried on a reader yet.
- **OPDS servers**: deleting one asks for a confirmation first. Not tried on a reader yet.
- **Metalio E-Ink 4 Plus**: every kind of refresh now runs at the speed the panel needs, with the card kept off its
  bus. Not tried on a reader yet.
- **Table of contents**: a book that labels its contents with several types, such as "toc landmarks", shows them
  again. Not tried on a reader yet.
- **Wi-Fi**: a network saved with a password is never joined without it, even when an open one carries the same
  name, and a network that could not be forgotten is reported. Not tried on a reader yet.
- **Fonts from the SD card**: one failed read no longer leaves letters on top of each other. Not tried on a reader yet.
- **Deleting a folder over USB**: it is refused as a whole when something inside is protected, instead of stopping
  halfway. Not tried on a reader yet.
- **Go to a percentage**: landing in an empty chapter no longer moves the next one to its middle. Not tried on a reader yet.
- **Sleep images**: their prepared copies no longer pile up on the card. Not tried on a reader yet.
- **Dictionary updates**: a power cut while one is installed no longer loses the dictionary, and a card without room
  for it is reported before anything is unpacked. Not tried on a reader yet.

### 1.1.0 (2026-12-27)

Six more interface languages download from the reader, BookOrbit syncs start sooner, the Library
comes back sooner from another tab, the battery icon empties at the same levels everywhere, the
French Fonts page of the web portal no longer freezes, and security flaws in how the reader opens
pictures and fonts are fixed.

#### Added

- **Interface languages**: German, Spanish, Italian, Dutch, Portuguese (Brazil) and Portuguese
  (Portugal) can be downloaded in Settings > System > Language and time > Language. English and
  French stay built in. The web portal and the What's New notes are not translated in these six
  languages.

#### Fixed

- **BookOrbit sync** starts up to five seconds sooner, 2.6 on average in the EEGO A4 logs: the reader
  no longer asks for the time again when its clock was set less than six hours ago. It meant to skip
  this step already, but forgot it at every restart, so before every sync.
- **Battery icon**: the menus and the reading page now empty it at the same levels, losing a bar at
  70, 40 and 10 %, so an empty icon means a low battery. The menus kept a bar down to 1 %.
- **Web portal**: the Fonts page in French no longer freezes the browser when a font is installed.

#### Changed

- **Wi-Fi** looks for the network on its last channel first, then on the others. Searching every
  channel took about three seconds at each connection.
- **Library**: going to another tab and back no longer reads the books again. On the EEGO A4 with 127
  books, the card took 1.4 s of each 2.3 to 2.7 s return.

#### Security

- **Pictures**: the reader checks pictures more strictly before drawing them, in books, covers and
  sleep screens. A damaged picture is skipped instead of risking a crash. 1.0.0 is affected too.
- **Fonts**: the reader checks fonts more strictly before using them. 1.0.0 is affected too.

### 1.0.0 (2026-12-27)

The stable version for the EEGO A4. It ships the code of 1.0.0-rc.3 unchanged, after that
candidate was tried on the reader.

### 1.0.0-rc.3 (2026-12-26)

The third release candidate for 1.0: the last display defects before the stable version. Long
titles keep one line on every page, lists opened with a finger no longer gray their first row, and
the Library keeps apart authors whose names start alike. No entry was tried on a reader before
publication.

#### Fixed

- **Library**: two authors whose names start alike, such as Christopher Paolini and Christopher
  Priest, no longer share one name. Adapted from CrossInk.
- **Long page titles**: a title too long for its line now takes the smaller size on every page. Some
  pages shrank it and others wrapped it on two lines, over the tabs of the contents page on the
  Metalio 4 Plus.
- **Lists opened with a finger** no longer show their first row in gray: Keyboard Layouts, OPDS
  servers and catalogs, fonts, font downloads and rendering, dictionaries, looked-up words, footnotes,
  saved items, button controls and the end-of-book suggestions. The mark comes back at the first
  button press, which only shows it.
- **Contents**: chapter names start at the page margin, under the tabs' rule.
- **Calibre and file transfer**: these screens keep to the same margins as the other pages.
- **Metalio 4 Plus**: Hebrew letters are drawn instead of diamonds, in Keyboard Layouts for example.

### 1.0.0-rc.2 (2026-12-26)

The second release candidate for 1.0. Downloads write to the SD card in larger blocks, the EEGO A4
cleans its menus at the chosen refresh frequency, and titles, icons, lists and margins line up the
same way on every page. No entry was tried on a reader before publication.

#### Changed

- **Refresh Frequency on the EEGO A4** now covers the menus too. They only used fast refreshes, so
  pages opened before showed through until a book was opened. The screen is now cleaned after as
  many menu screens as the pages chosen in that setting (15 by default), which adds about 0.2 s and
  one flash each time. Not tried on a reader yet.

#### Fixed

- **Header icons**: the "…", the search icon and the back arrow sit at the same height on every
  page. On the Library and BookOrbit pages of the EEGO A4 they were 3 px lower than on Home.
- **Page titles**: they all share Home's line. On the EEGO A4 "Library" and "BookOrbit" sat 3 px
  lower than "Home", and "Settings" 3 px higher.
- **Lists and margins**: Wi-Fi, BookOrbit account, Transfers, OPDS servers, Files, fonts, status bar,
  About and similar pages start their rows at the same height as the menus and keep to the same
  side margins, buttons included. Settings labels have one size, and the Transfers icons too.
- **BookOrbit sign-in**: a long error message wraps instead of running off both edges.
- **In progress, Metalio 4 Plus**: a long book title no longer covers the lines around it.
- **Downloads**: updates, books, fonts and dictionaries are written to the SD card in blocks of
  16 KB, no longer after every 2 KB received. Counted on a computer for a 5.4 MB update: about
  1,000 write commands instead of 5,600 to 10,800. The journal now gives the time of each large
  download and the part spent on the card. The gain on a reader is not measured yet.

### 1.0.0-rc.1 (2026-12-26)

The release candidate for 1.0, the stable version for the EEGO A4. Fonts, dictionaries and
hyphenation packs now download from a single place, OrbitInk-Assets, and Bitter installs from the
reader with nothing to copy by hand. From this candidate on, only fixes come in until 1.0.0. No
entry was tried on a reader before publication.

#### Changed

- **Font downloads**: Download Fonts now takes its 24 families from the new
  [OrbitInk-Assets](https://github.com/Springwip/OrbitInk-Assets) repository, no longer from the
  CrossInk project. They are outline files (`.ttf`, `.otf`), like the built-in Lexend
  Deca: every size from 8 to 22 pt, and 23 MB for all of them instead of 150. A font downloaded
  before keeps working and shows an update; the update replaces its files, the text may look
  slightly different and open books are laid out again. Not tried on a reader yet.
- **Dictionary downloads**: the list now comes from OrbitInk-Assets with the files, so a dictionary
  can be added or replaced there without a new version. It opens after the Wi-Fi connection. A
  dictionary replaced since you downloaded it shows "Update"; one installed by an older version
  shows "Installed", and downloading it again replaces it.
- **Hyphenation downloads**: the same files, now from OrbitInk-Assets too. What is already installed
  does not change, and older versions keep their own address.

#### Removed

- **Download Font Size Range**: one download now gives every size, so this setting had no effect. The
  reading size does not change.

#### Fixed

- **Bitter**: Download Fonts downloaded it in a format that never showed in the font list. It now
  installs the files the reader opens, with nothing to copy to the SD card. Deleting it goes back
  to Lexend Deca.
- **Italics**: an outline font whose italic files only say so in their name, such as OpenDyslexic,
  now gets its italics.

### 2.1.0-beta.10 (2026-12-25)

The last beta before the 1.0 release candidate: plugins, copy-protected books and the interface
fallback font are removed, Settings downloads six dictionaries from a list, Home keeps a single
page, and the SD card gets a rest before deep sleep. No entry was tried on a reader before
publication: this beta is the device test.

#### Added

- **Dictionaries**: Settings > Reading > Dictionaries > Download a dictionary opens a list. Besides
  the two French ones, it offers Portuguese, English, Portuguese explained in French and English
  explained in French, with the size of each and those already installed. The English one keeps the
  definitions only. A word that is also a form of another one, such as "went", points to it. Not
  tried on a reader yet.

#### Changed

- **Home**: one page only. The second page, reached with a swipe, repeated most of "My reading",
  which "Details" still opens; its year calendar, pages per session and highlight of the day are
  gone. The two page dots and the side swipe go with it. No reading data is removed.
- **Home**: "My reading" keeps one place near the bottom of the screen, and "Other books" always
  keeps the room of two books, even with one or none.
- **BookOrbit page**: the Catalog and History buttons stay just above the navigation bar, whatever
  the page shows.
- **Status line (EEGO A4)**: the time and the battery sit 4 px lower, away from the edge of the
  screen. The rule and the pages under it do not move.
- **BookOrbit > Account and sync**: each row opens its own page: account and server, sync policy,
  download folder. The "BookOrbit hub" row, which only went back, is removed.
- **Version numbers**: the next release is 1.0.0-rc.1, then the stable 1.0.0. The updater offers it
  to a reader on 2.1.0-beta.10, although its number is smaller; a reader on an older beta first
  receives 2.1.0-beta.10.
- **BookOrbit device page**: the reader reports the version of the KOReader plugin that the
  server ships, followed by its own (for example `2.7.0-oi.2.1.0`), so BookOrbit no longer shows
  it as needing an update. The plugin version is read once per start and kept on the card.

#### Fixed

- **SD card**: the reader leaves the card a short rest before deep sleep cuts its power, and the
  EEGO A4 now checks its exchanges with the card with checksums. This targets rare lost writes
  seen in the logs; their cause is not proven, and the effect on a reader is not verified yet.
- **Library covers**: the first display of books never opened is faster. A cover no longer waits for
  the whole book index, which is built at the first opening instead, and it is copied from the book
  in larger blocks. The journal now gives the time of each copy. The gain on a reader is not
  measured yet.
- **Dictionary and hyphenation downloads on the EEGO A4**: during a long download the title and
  the button turned gray, and the final message kept a trace of the Cancel button. Progress now
  redraws only what changes, and the result takes a complete refresh. Not tried on a reader yet.
- **Settings**: a row that follows another setting, such as the clock's UTC offset with a time zone
  chosen, no longer loses its bold label. Its value says that it is automatic or off.

#### Removed

Nothing is deleted from the SD card: plugin folders and everything plugins installed stay there.

- **Plugins**: the Plugin Hub, the catalogs on the reader, the plugin pages of the web portal with
  their endpoints (`/api/plugins`, `/api/relay`, `/api/fetch`, `/api/crypto`...), and the events
  sent to plugins while reading or going to sleep. Dictionaries installed by a plugin keep working.
  Settings downloads the most useful ones; any other StarDict dictionary can be copied to
  the dictionaries folder, by File Transfer or on a computer.
- **Copy-protected books** (Adobe ADEPT and Readium LCP): opening them needed a plugin. The reader
  now says that the book is protected instead of asking to unlock it, even for a book unlocked
  before. The book, its key file and its reading progress stay on the card. Books that only
  protect their embedded fonts open as before.
- **UI Fallback Font** (Settings > Language and time): the setting and its loading code. No font
  came with it, so its list was empty unless you copied one to the card. Titles in a script the
  interface fonts lack, such as Chinese, Japanese or Arabic, show a replacement sign in lists and
  menus. Reading fonts are a separate setting and do not change. An old choice is ignored; your
  other settings are kept.

### 2.1.0-beta.9 (2026-12-25)

The lighter beta, before the stable 2.1.0: Nearby, the KOReader Sync screen and Remap Buttons are
removed, the French dictionary downloads from Settings without a plugin, and fixes from the code
audit keep settings and reading statistics safe. No entry was tried on a reader before
publication: this beta is the device test.

#### Added

- **French dictionary**: Settings > Reading > Dictionaries downloads the French Wiktionnaire over
  Wi-Fi, unpacks it on the card and selects it, without a plugin. Two sizes: complete (51 MB), or
  light (27 MB) without proper nouns, examples and etymologies. The first lookup needs no
  indexing. An interrupted download resumes.

#### Changed

- **Licenses**: [NOTICE.md](NOTICE.md) names wolfSSL (GPL) and WebSockets (LGPL), which are part of
  the published firmware.

#### Removed

Nothing is deleted from the SD card, and BookOrbit keeps working as before, KOReader on another
device included.

- **Nearby**: sending books, positions and statistics straight to another reader.
- **KOReader Sync screen**: sync with a CrossPoint Sync server or a second KOReader server, with
  its bulk syncs, clipping exchange and Inky progress over USB. File transfer over USB stays.
- **Remap Buttons**: the front buttons keep their normal places. A saved custom layout is
  ignored. Long-press actions and side-button choices stay.
- A shortcut or quick action set to the KOReader sync now starts the BookOrbit sync; one set to
  Nearby goes back to its default.

#### Fixed

- **Settings after an SD card error**: when the settings, the reading state or another small
  settings file could not be read at start-up, the next save replaced it with default values. The
  reader now tries again, and never writes over a file it could not read. A damaged file is kept
  beside the new one with the ending `.damaged`. Covered by automated tests, not tried on a
  reader yet.
- **Today's minutes and BookOrbit statistics**: the minutes of the day and the reading events for
  BookOrbit were stored only when the book was closed. A power cut, or the restart after a file
  transfer, could lose them. They are now stored during reading, with the rest of the session.
  Covered by automated tests, not tried on a reader yet.
- **Rescue mode**: Up and Power now open it after a Reset or a crash as well, not only from sleep.
  After three crashes in a row at start-up the reader opens it by itself, so you can pick a
  working firmware from the SD card. It never changes the firmware on its own. Not tried on a
  reader yet.
- **Metalio E-Ink 4 Plus, Home**: with a wide screen calibration, the sync line could run into the
  page dots. It is now shorter in that case. Seen and checked on the simulator only.
- **Web portal**: the BookOrbit account file can no longer be read or replaced through the portal,
  WebDAV or a plugin, and the portal no longer lets pages of other web sites read the card through
  your browser. The portal still has no password: open it only on a network you trust.

### 2.1.0-beta.8 (2026-12-25)

The interface beta: every main screen is redrawn after the accepted mockup, chapters that stopped
at their first special character are shown in full, and fixes from the upstream watch make Wi-Fi,
OPDS catalogs, PNG covers and SD card read errors more reliable. No entry was tried on a reader
before publication: this beta is the device test.

#### Changed

- **New interface**: Home, Library, In progress, the book sheet, BookOrbit, My reading, Settings,
  the update page, the sync history, the quick settings drawer and the reader's panels are
  redrawn, with clearer groups, tabs and labelled buttons. The "…" menus, the choices and the
  confirmations are full pages, "More actions" in a book included. No function is removed. Covers
  are prepared again at their new sizes the first time they are shown. Checked on the simulator,
  not on a reader yet.
- **EEGO A4**: Settings has three tabs (Reading, Connections, System) and the Library keeps four
  books per page.
- **Metalio E-Ink 4 Plus (never tried on the device)**: its own style, with large covers and two
  new typefaces (Instrument Sans and Newsreader), six books per Library page and Settings as one
  scrolling list. The interface, the covers and the text use the 16 grey levels of the panel:
  soft light behind the current cover, grey shelves and rules, smooth letters.
- **Missing volumes**: an open series shows a row for each number it skips and offers to look for
  it in the catalog. A finished series says so.
- **Sleep screen**: the book cover, when it is fitted and not cropped, sits framed on the page
  over "Asleep".

#### Fixed

- **PNG covers**: a PNG cover cut at the top and bottom to fill its place (Home, Library, sleep
  screen set to crop) no longer shows a scrambled band at the top. EPUB covers are prepared
  again the first time they are shown. Seen and checked on the simulator, not on a reader yet.
- **OPDS catalogs**: a catalog section that also offers its own search opens the section, not the
  search. Covered by an automated test, not tried on a reader yet.
- **Wi-Fi on the first try**: the first automatic connection to a saved network waits up to 15 s,
  as a manual one does, instead of 7 s. A scan the radio refuses right after a failed connection
  is asked again up to three times, on the Wi-Fi screen and in the background sync, instead of
  showing an empty list or skipping the sync. The refusals come from EEGO A4 logs; the fix is
  covered by automated tests, not tried on a reader yet.
- **Bookmarks and page QR code while a page is being drawn**: adding or removing a bookmark and
  showing the QR code of a page now wait until the reader has finished with the chapter. Before,
  they could read a chapter being replaced or written. Found by reading the code and covered by
  an automated test, never seen on a reader.
- **Chapter layout after an SD card read error**: one failed read no longer erases the pages
  already prepared, which made the reader lay the chapter out again. A page that cannot be read
  is asked for once more before its chapter is prepared again, and the book stays on the page
  being read. Covered by automated tests with simulated read errors, not tried on a reader yet.
- **Lighting drawer after a sync from Home**: closing the book after a sync started from the
  drawer on Home no longer opens the drawer again. Reproduced and checked on the simulator, not
  on a reader yet.
- **JPEG pictures**: enlarging a JPEG no longer reads just outside the block being decoded, which
  could put wrong dots at block edges. Covered by an automated test, not tried on a reader yet.
- **Chapters cut short**: a chapter with no DOCTYPE, or only the short HTML5 one, stopped at its
  first special character written as an HTML name (`&nbsp;`, `&mdash;`) and ended on the
  "chapter incomplete" page. It is now shown in full. Each chapter is laid out again once, the
  first time it is opened. Covered by automated tests, not tried on a reader yet.
- **Sync positions after special characters**: in books that write characters such as the
  non-breaking space or the dash as HTML names (`&nbsp;`, `&mdash;`), the position sent to
  KOReader and BookOrbit was late by one character for each, and could not be sent at all from
  some chapters. Highlights with such characters are now found too. Covered by automated tests,
  not tried on a reader yet.
- **Memory after opening a book**: a few small blocks that stayed allocated while a book was open,
  and split the free memory, are released or allocated earlier. The gain is not measured on a
  reader yet.
- **Home key**: when its double tap is set to Ignore, a single tap acts at once instead of waiting
  0.3 s for a second one. Checked on the simulator, not on a reader yet.
- **Metalio E-Ink 4 Plus downloads (never tried on the device)**: blocks from 1 KB up go to the
  large external memory, instead of 4 KB, which leaves more internal memory to secure
  connections. The EEGO A4 keeps its setting. A download that is tried again now logs the free
  internal memory, on both readers.

### 2.1.0-beta.7 (2026-12-23)

The first beta that is its own test: pages with pictures come sooner on the EEGO A4, a book marked
finished from its sheet reaches BookOrbit at 100 %, the Updates screen is simpler and the notes
built into the reader describe this version again. The FreeInk SDK moves to dae6a49. No entry
was tried on a reader before publication: every entry is covered by automated tests, and this
beta is the device test.

#### Added

- **Release notes from the installed version**: in Settings > Update, a tap on the installed
  version opens its release notes.

#### Changed

- **Illustrated pages on the EEGO A4**: the gray levels of a page with pictures are drawn while
  the screen runs its cleaning refresh, instead of after it, so the finished page comes sooner.
  The screen receives the same refreshes as before. The gain is not measured on a reader yet.
- **FreeInk SDK updated** (f588436 to dae6a49). The EEGO A4's screen driver is the same in both
  versions, so this update does not change its display. In the interface, a long value beside
  a setting is shortened instead of running over its name.
- **Metalio E-Ink 4 Plus (never tried on the device)**: the screen, touch and board support now
  come from the SDK, which reports them checked on a real unit with CrossPoint, instead of
  OrbitInk's own port. The panel's VCOM is measured at each start and the SD card runs in
  4-bit mode. Pages stay in black and white until grays have been tried on the device. Sleep
  now cuts the power, and the power button starts the reader again, also with USB plugged in.
- **One Updates screen**: the button at the top right of Settings > Update, which opened a
  second list with the same actions and another "Update" row, is gone. Every action is on the
  screen itself, and the physical buttons now move from one to the next.
- **Update icons**: the update icon (Settings > Update, the channel row and the check button)
  and the icon of the button that goes back to the previous version are now matching circled up
  and down arrows.

#### Fixed

- **Release notes on the reader**: the notes built into the firmware describe this version. They
  had stayed those of 0.1.0-beta.2 under each new version number, and "What's New" no longer
  opened after an update. A release whose notes were not rewritten is now refused.
- **A book marked finished from its sheet reaches BookOrbit at 100 %**: a book marked finished
  without being opened (from its sheet or the Library) was marked read in BookOrbit, but kept
  the position it had there. The next BookOrbit sync now also sends the end of the book, over a
  position another reader sent before the finish. The book keeps its page on the reader, so
  "Resume" opens where reading stopped.

### 2.1.0-beta.6 (2026-12-22)

The pictures beta: illustrations and covers are sharper, illustrated pages need fewer screen
refreshes on the EEGO A4, and a BookOrbit sync that failed at every sleep is fixed. Entries marked
"Checked on the EEGO A4" were tried on a reader before publication; every other entry is
covered by automated tests.

#### Added

- **Installation check** (`scripts/a4_install_check.py`): before a first install, it reads
  the reader's partition table and update selector over USB, without writing, and says
  whether OrbitInk can be installed. The installation guide now separates the paths from
  the EEGO factory firmware (not supported: its 5 MiB slots are too small), from CrossPoint
  BookOrbit or another build on the same table, and from OrbitInk.

#### Changed

- **Page turns on the EEGO A4**: while the screen finishes a text page, the reader prepares the
  next page in the direction of reading, so the following turn can skip drawing it. Pages with
  images, publisher page numbers or highlights, and footnote previews, are drawn as before. On
  the reader, half to two thirds of the turns used a prepared page, composed in about 30 ms
  instead of about 140 ms.
- **Pictures in books**: JPEG and PNG illustrations are reduced by averaging every source pixel
  they cover, then spread over the screen's gray levels with a light error diffusion (Sierra
  Lite) instead of a fixed pattern. Large JPEGs are decoded at the scale their size on the page
  needs (1/2, 1/4 or 1/8) rather than always in full or at 1/8, and progressive JPEGs, until
  now always shown from their 1/8 preview and therefore blurred, are decoded at that scale too
  when the memory allows it. Near-white paper stays white. Pictures already prepared by an
  earlier version are prepared again once. Covers on Home and in the Library are unchanged.
  Checked on the EEGO A4.
- **Illustrated pages on the EEGO A4**: a page with pictures no longer goes through a blank
  screen, nor shows the same black and white image twice, before its gray levels. That is one
  or two screen refreshes fewer per page. The cleaning refresh is kept. Checked on the EEGO A4.
- **Covers on Home and in the Library**: a cover saved as a progressive JPEG, until now
  enlarged from its 1/8 preview and therefore blurred (titles hard to read), is decoded at the
  scale the cover's size needs when the memory allows it. Covers stay in black and white and
  are shown in a single refresh, as before. Small covers are prepared again once. Checked on
  the EEGO A4.

#### Fixed

- **A finished book counts as 100 %**: the end-of-book prompt comes at 99 % of the book, and
  accepting it left the book at 99 % in the reader, on Home, in the Library and in BookOrbit.
  Marking a book finished in the reader now moves it to its last page, which sync sends as the
  book's end, and a finished book shows 100 % wherever a percentage is shown. "Read again" and
  "Reset reading" still start over from the beginning.
- **Sync of a book BookOrbit holds as another copy**: when the file on the reader is an older
  or different copy of the server's (BookOrbit then keeps only its percentage), every upload
  of that book was read back as refused. After "Reset reading" the sync tried again at each
  sleep and ended in "Sleep sync failed" without refreshing Home. The upload now counts as
  kept when the server serves this reader's own percentage back. Checked on the EEGO A4.
- **End-of-book menu**: a power, side-button or chord shortcut set to clipping, word lookup,
  footnotes or bookmark no longer acts on the last page hidden behind the menu of next books.
  The same shortcut works again once the menu is gone.
- **Next books at the end of a book**: for a book at the root of the card, "My Clippings.txt"
  and "crash_report.txt" are no longer offered as the next book to read.
- **Series in the Library**: "Continue the series" offers "Start volume N" when that volume has
  never been opened, instead of "Resume volume N".
- **Pictures in gray on the EEGO A4**: the menu, Home or Settings screen shown after a book
  picture no longer keeps the picture's light areas faintly printed. That screen now takes a
  complete refresh, with a short flash, instead of a fast one; book pages are unchanged. With
  two-tone text anti-aliasing on, leaving any book page for a menu also takes it. Checked on
  the EEGO A4.
- **Firmware updates on the EEGO A4 (SD card and Wi-Fi)**: the update screen no longer leaves its
  title printed on the panel, visible in the next pictures shown in gray. Its progress bar is now
  redrawn at most every 2 seconds instead of at every percent, and each progress frame holds the
  unchanged black of the screen instead of driving it again. The screen still gets a complete
  refresh when it changes. Checked on the EEGO A4.
- **Footnotes and other links**: a link to an id carried by a `<span>`, or to an id past a
  chapter's first 1,024 ids, now opens the right page instead of the chapter start.
- **Chapter layout cache**: a card read error no longer deletes a chapter's layout cache and
  its backup; only a truncated file is rebuilt.
- **Firmware updates (card and over the air)**: after writing the new firmware, the reader
  reads it back and checks it is exactly the file that passed the checks before writing. If
  not, the update stops with "Firmware write failed" and the reader keeps starting on the current
  version, with its data untouched. Before, the new firmware was selected right after the
  last write.
- **Release builds**: an EEGO A4 release image that leaves less than the 300,000-byte update
  reserve in its slot now fails the build, and the published file is checked again before
  release. Before, only an image larger than the slot was refused.

### 2.1.0-beta.5 (2026-12-20)

The reliability beta: no feature added or removed. Every fix below has an automated test that
failed before it; none has been checked on a reader yet.

#### Added

- **Diagnostics counters** (Settings > System > Diagnostics, and the exported report): memory
  refusals and fallbacks, open files and their peak, read-ahead pages used or thrown away, and
  silent restarts since the last power-on.

#### Fixed

- **BookOrbit book recognition** (the device scan): a book that cannot be read no longer
  stops the scan or gets skipped for good after one failure; it is tried again on the next
  passes. The list of books BookOrbit did not recognise is saved atomically, and an error
  while reading it no longer shortens it.
- **Highlights and bookmarks synced with BookOrbit**: the positions kept for them are saved
  atomically, and a file the card fails to read is no longer replaced. Before, a full card, a
  power cut during a save or a read error could lose them, and the highlights came back twice
  on the server.
- **Download index**: when the card fails to read it, the next download no longer replaces it
  with that single book.
- **Settings, language, state, recent books and Wi-Fi files from older versions**: a damaged
  or unreadable file is refused instead of half applied, a corrupted length can no longer
  crash the reader at start-up, and an old file is archived only once its replacement is saved.
- **Reading statistics**: a refused write to the BookOrbit stats queue no longer loses or
  duplicates reading events.
- **Plugins**: an unreadable card is no longer taken for a card without plugins.
- **Last chapters of a book**: the reading position is no longer rewritten on every page
  while those chapters are being laid out.
- **Per-book settings**: a damaged file keeps the global dictionary font.
- The web portal and the idle font preparation no longer abort or mix up pages when memory or
  addresses are reused.

### 2.1.0-beta.4 (2026-12-20)

#### Added

- **Syncing the other books** (sleep sync, and Sync on the BookOrbit page): the reading
  sessions waiting for any book, and the position of a recent book read since its last sync,
  now reach BookOrbit without opening that book. A position is sent only when BookOrbit still
  holds what this reader left there, then read back; a book read elsewhere in the meantime is
  left to its own sync. Each pass is bounded (64 books' sessions, 8 positions).
- **Sync When Opening a Book** (BookOrbit Sync settings, off by default): opening a book that
  BookOrbit knows first syncs it on a saved Wi-Fi network with the Smart sync rules, then
  opens it at the position the sync settled on. No network or no answer only costs the wait.
- **Next in series**: a shelf of the BookOrbit Home and a row of the catalog that list the next
  unread book of each series being read, as BookOrbit's own dashboard does.
- **Finished, abandoned and rating, shared with BookOrbit** (sleep sync, and Sync on the
  BookOrbit page): a book marked read in BookOrbit is now marked finished on the reader, and a
  book finished, abandoned or read again here is marked so in BookOrbit. Books can be marked
  abandoned and rated from 1 to 5 in their details ("…"); the rating goes both ways too. When
  both sides changed since the last sync, the more recent change wins.
- **Reset reading** (book details, "…"; also in the file browser): starts a book again from
  the beginning. It forgets the saved position, the percentage shown and the book's place in
  recents; an unfinished book keeps its reading time and sessions. The next BookOrbit sync of the
  book sends the new position instead of offering the old one back, unless the book was read
  further on another reader after the reset. Before, clearing the cache or the statistics
  kept the position (a second copy follows the book through moves), so a book opened once
  stayed at 1 %. "Read again" on a finished book now does the same reset, then opens
  the book at its beginning.
- **Second reads, as in BookOrbit**: starting a finished book again ("Read again", or "Reset
  reading") begins a new read. The finished read is kept apart (dates, reading time, sessions,
  pages), the book's statistics then count the new read, and its details say "Read 2". The
  finished-book count keeps the first read. BookOrbit opens its own second read when the
  device sends the start of the book, so the sessions read from then on belong to it.
  stayed at 1 %.
- **Tap zones** (Settings > Controls > Taps & Gestures > Tap Zones): the page is cut into
  three rows of three, and each part can turn back, turn forward, open the reading menu or
  do nothing. "Default", the setting of every part to start with, keeps the page turn of
  the Next/Previous Page settings, so nothing changes until a part is set. TXT books have no
  reading menu: that choice does nothing there. Idea from CrossMux (MIT).
- **Recent pages** (reading menu, More): the last five places read in the book, newest
  first, each with its chapter, page and when it was read; choosing one goes back there.
  Turning pages moves the newest place along, a jump (chapter, Go to %, link, sync) starts a
  new one, and a place only passed through in under ten seconds is not kept. Kept with the
  book's cache across sessions. From Matcha Reader (MIT).
- **Chapters on the progress bar**: when the reader's progress bar follows the book, it is
  cut where each chapter starts, over a light track for the part still to read. Adapted
  from Kaft (MIT).
- **French dictionary forms**: with a French dictionary, a word not found as written is
  looked up again in its base form: conjugated verbs ("parlaient" → parler, "éteignit" →
  éteindre), feminines and plurals ("heureuse" → heureux, "journaux" → journal), adverbs
  ("lentement" → lent) and elided words ("jusqu'ici" → ici). The rules come from Matcha
  Reader (MIT). Other dictionaries keep the English forms as before.
- **Agenda sleep screen** (Settings > Display > Sleep Screen > Wallpaper): a light page with
  today's date in large type, the book you are reading with its cover, title, progress and
  time left, and how to wake the reader. Its cover is converted once per book, then reused.

- **New interface** on both readers, from the maintainer's own mockups: serif titles, one
  bottom bar (Home, Books, BookOrbit, Settings) and the same components everywhere.
- **Book-first Home**, as in the interface reference: "Last read" with the cover, author,
  title, progress, Resume and a detail button; the other books being read (two rows on the
  EEGO A4, up to four on the Metalio) with their own play button, and "View all"; "Reading
  stats" with this week's reading time; the sync line, which opens the sync history; "…" for
  customization and the other Home actions. Page dots only appear when Home has more than
  one page.
- **In progress**: every book being read, the card's first, then those the last BookOrbit
  sync listed as being read elsewhere, filtered by All or On reader. A book on the card
  resumes in one tap; one only on the server opens its catalog page to download it; a row
  opens the book's sheet. Works offline, and says how old the BookOrbit list is.
- **Book details**: choosing a book in the Library, Home or In progress opens its details
  first, as in the interface reference: cover, author, title, the series link (which opens
  the series in the Library), progress and one action (Start, Resume or Read again), then
  four lines of synopsis with "Read full synopsis" when it is longer, the book's reading
  figures and the next volume further down. "…" opens the book's actions, from the Library,
  Home and In progress alike.
- **BookOrbit book details**: choosing a book of the BookOrbit catalog that is not on the
  reader opens the same details, with its BookOrbit synopsis and progress, and two actions:
  "Download and read" or "Download without opening" (which then shows the book's details on
  the reader). Holding a row still opens the actions menu. The synopses of the last 16 books
  opened this way are kept on the card (4 KB each), so a downloaded book shows the server's
  synopsis, also offline.
- **Reading menu as in the interface reference**: a sheet at the foot of the page with the
  book, its chapter and position, sync, light (on readers that have one), "…" and close, then
  Contents, Text, Bookmarks, Annotations, Dictionary and **Go to…**, **Switch book** and Exit
  book. Switch book saves the position and opens In progress over the page, without the open
  book; choosing another book closes this one, and Back returns to the same page.
- **Sync line on book details**: under the main button, "Synced · 14:28" says when the book's
  reading position was last settled with BookOrbit (the day and month when not today).
- **My reading**: reading time per week, month or year, picked directly from a segmented
  bar, with the all-time totals of this reader.
- **BookOrbit page** (BookOrbit tab): account and Sync, recent additions on the server that
  are not on the card yet (marked when they come from the cache), progress, sync history and
  the catalog. Back from the catalog returns to this page.
- **Reading menu**: Contents, Text, Bookmark, Dictionary, Notes and Exit, with every other
  reader option behind "…". The Text pane sets size, line spacing, side margins, text
  darkness, weight (SD TrueType fonts only), font and justification with a live preview.
  Contents shows chapters, bookmarks and notes in one place. This is the menu as it stands;
  the beta.4 reference still adds Go to and Switch book.
- Dictionary in the reading menu explains how to add one when the card has none.

#### Changed

- The selected row in menus and lists (Settings, option lists, the reading menu, book details)
  is shown by a light grey band under its text instead of a black frame. A filled button keeps
  a white outline, and a cover in the BookOrbit catalogue keeps its frame.
- **Book covers** (Home, other books, In progress, Library, book details, statistics,
  BookOrbit catalog, agenda sleep screen) keep a thin frame that now follows the picture's own
  edge: a cover narrower than its place no longer shows white bands inside its frame. A
  missing cover keeps its outline.
- **Small covers keep their shades**: soft gradients such as a face or a cloth cover no
  longer break up into scattered black and white dots (the dithering now passes on all of
  each pixel's error, as CrossInk does for its cover grid). Existing small covers are
  converted again the first time they are shown, and the old files are removed.

- A failed sync now says why: the SD card could not be read, this book's saved position is
  unreadable, the synced position is not in this edition of the EPUB, the server's reply
  was unusable, or memory ran out, instead of only "Sync failed". Adapted from CrossInk
  (MIT).
- The EEGO A4 no longer writes an error about its missing motion sensor at every start.
- The support export (Settings > About > Export) is now saved as `/orbitink-support.json`.
  The build settings, macros and scripts no longer carry the CrossInk name; data already on the
  card (folders, statistics files, the BookOrbit device id) keeps its names.
- The Library's list view shows how far you are in each book you have started ("42 %"),
  read once per page from the small progress record, never from the book.
- Library: segmented tabs (All, Books, Series), sort and status menus, grid or list view;
  Search and "…" in the header, and the cover grid laid out as in the interface reference
  (two rows of covers on the EEGO A4, three on the Metalio). The list view uses the same book
  rows as Home, and a series opens on its reading order: each volume with its state and a
  Resume (or detail) button, then "Continue the series" with the first volume not finished.
- Library status: All, To read, In progress or Finished, from what this reader knows (the
  finished mark, then a saved reading position). A book whose state it cannot know (TXT,
  Markdown, XTC) only appears under All. An earlier "unfinished" choice becomes In progress.
- Settings: fourteen categories in three groups (Reading experience, Connections, System),
  laid out as in the interface reference. Reading opens Text, Page, Dictionaries and Reading
  information; Transfers gathers the web portal, Calibre, hotspot, USB, OPDS and nearby
  transfers; Language and time holds the language, keyboards, fallback font and clock;
  Services and extensions groups KOReader sync, OPDS servers and plugins; Device keeps the
  Wi-Fi transmit power for now and Storage the settings backups. The touch lock moved to
  Controls. No setting was removed.
- One look on every screen: 1 px rules and frames, a 2 px outline for the focus instead of
  an inverted band, the same header (title, back arrow, action) and the same empty and
  error page everywhere. Book titles use ChareInk7.
- BookOrbit catalog: the connection to the server stays open 20 s after the last request
  (was 3 s), so moving between catalog screens no longer pays a new secure handshake each
  time.
- A stats upload started without a sync server account says to set one up, without
  recording a stopped sync in the history or an error in the log.
- Cancelling the Library index is logged as a cancellation, not as an error.
- Interface text is sharper and lighter on both readers: the built-in UI fonts are now hinted
  to the pixel grid, with a finer black-and-white cutoff, and the small text of the EEGO A4
  uses Inter Medium. Every icon is fitted to the pixel grid of each size, so strokes have the
  same width everywhere. Reading fonts are unchanged.

- Update channels: Stable and Beta. Installing a file from the SD card is its own button in
  Settings > Update ("Install from SD card"), whatever the channel. A reader left on the
  retired Alpha or "From the SD card" channel moves to Beta at its next start.
- Home, In progress, recents and the Library leave out the files the firmware writes: a
  text file in a hidden or system folder (such as `/.orbitink/migration.txt` or a
  diagnostics report), the crash report and the clippings export at the card's root. One
  opened by mistake in the text reader no longer appears under "Other reading", and one
  already listed there goes at the next start.
- Settings > About opens the build and device information directly. The update entries are
  in Settings > Update only, instead of in both.
- After the first A4 test: Home gives the current cover more room and closes the gap under
  "Continue reading"; the streak is labelled "Days in a Row". The Library header is shorter
  and its covers larger, with a margin above the navigation. Settings rows are taller and the
  list scrolls (swipe or buttons) instead of squeezing every row onto one screen.
- The BookOrbit tab lists the newest server books not on the reader right after a sync, not
  only after a visit to the catalog, and says why the list is empty: no account, no list
  until the next sync, or every new book already on the reader.
- Turning back a page keeps the neighbouring EPUB page ready when memory allows, as turning
  forward already did. SD fonts use less memory per page of glyphs, the Library reads folder
  lengths in batches, and idle settings screens let the processor rest.
- A long series shows one more volume above "Continue the series" when it fits.

#### Removed

- **Home customization**: the Customize menu, the page and layout editors and the web portal's
  Home Screen tab are gone. Home always shows its three fixed pages (Home, Library, Statistics);
  pages saved by an earlier build in `/.orbitink/bookorbit_home_pages.bin` are ignored.
  BookOrbit Sync > Home (Refresh lists), which only fed the shelf choices, is gone with it.
- **Home's Library page**: Home now has two pages, Home and Statistics. The catalog, its
  shelves and the books on the card stay in the Books and BookOrbit tabs.

#### Fixed

- End of a book in a series: "Next in series" opened Home when the tap landed a little low;
  the suggestions now have full-height rows.
- Library: the selected cover, row or button is shown with the grey band of the lists instead
  of an outline that overlapped the row below.
- A finished or abandoned book shows its status (Complete, Abandoned) instead of a progress bar
  in the Library, its details and on Home, and leaves "Other reading".
- Two expected states are no longer logged as errors: a section cache rebuilt after a layout
  change, and the touch row of the Controls settings on touch readers.

- Home, "Other reading": a book the server lists as read elsewhere that is already on the
  card now shows its play button, as tapping it already opened the copy on the card; only a
  book off the card shows the download button. Each row also shows the author in small type
  between the title and the progress.
- **Settings > BookOrbit** now scrolls with a finger swipe on the EEGO A4, where its rows go
  past the screen; the buttons still move the focus row by row.
- **Browse Files** no longer offers Select inside hidden and system folders such as
  `.orbitink`, where nothing can be ticked (settings, credentials, sync data and caches are
  protected from batch moves and deletes). A line above the path says why.
- **A BookOrbit upload is checked.** BookOrbit answers "done" even to a position it keeps to
  itself (older than the one it holds, or sent while a reset waits for this reader). The
  device now reads the position back: only a position BookOrbit serves counts as synced,
  otherwise the sync says which position BookOrbit kept and the next sync offers the choice
  again. Keeping this reader's position over a reset made in BookOrbit used to be held back
  silently; the device now takes the reset first, then sends its position.
- Reading sessions waiting for BookOrbit are no longer lost when the card fails a read: a
  queue the card cannot read is kept for the next sync instead of being deleted, and an
  upload stops before clearing the queue if any batch comes back incomplete. Trimming a full
  queue no longer risks it on a power cut: the previous queue is kept until the new one is
  written, copied a block at a time instead of being read whole into memory. A session saved
  after one that a power cut interrupted no longer mixes two events into one: the queue is
  rebuilt from its complete events first. A server that answers that it has no statistics
  endpoint (HTTP 404, 405 or 501) no longer makes the reader delete the queue: it is kept
  for the next sync.
- A progress reset made on BookOrbit Web is no longer overwritten by the automatic sync of a
  reader still in the first chapter: the reader moves to the start when it is there, and asks
  otherwise.
- The BookOrbit sync history of a book survives a power cut during its save: the previous one
  is kept until the new one is fully written.
- Update checks: a rate limit or a server error (HTTP 403, 429, 5xx) is reported as a failed
  check instead of an unreadable release, and the Beta channel looks through the last ten
  releases instead of five, so a beta behind other pre-releases is still found.
- The BookOrbit device scan no longer hashes books it downloaded itself when the download
  index cannot be read: the pass stops and the next one starts over.
- Metalio E-Ink 4 Plus: a display that cannot get its framebuffers at start-up is reported
  as not ready instead of crashing on the first refresh.
- Library grid: a book's progress bar and percentage are centred under its cover, like its
  title.
- BookOrbit is fast again over https. Since 2.1.0-beta.3 checks the server's certificate,
  each new connection costs seconds on the reader, and the catalog, its covers and the Home
  refresh opened one per request. The catalog now keeps one connection for the visit and the
  Home refresh one for the whole sync. P-384 keys (Let's Encrypt's ECDSA certificates) are
  checked with the fast code path too. The certificate is still verified on every new
  connection. Cover thumbnails, which the server sends in pieces ("chunked"), no longer close
  that connection: the SDK now reads such a reply to its true end before keeping it.
- Each new https connection writes one line to the log with its time, the keys of the
  server's certificate chain and whether it is kept for the next request (or why not), to
  follow connection times on the reader.
- A position read back from BookOrbit no longer lands one page early when the page starts
  in the middle of a paragraph: the reader now uses the exact character the other device
  sent, as the KOReader sync already did. Some pages that start just after bold or italic
  words can still come back one page early. It also reads the right layout cache when the
  book uses the Balanced or Light render mode.
- Waking the reader with Power during a sleep sync now logs how long the sync made it wait.
- A book short of its last page no longer reads "100 %" (99.6 % showed as 100 %): 100 %
  now always means the end, which the finished-books count follows once the book is marked
  finished.

### 2.1.0-beta.3

Work in progress on `develop`.

#### Changed

- Font, update and hyphenation-pack downloads redraw their progress screen at most every
  2 seconds (first and last frames at once) instead of every 0.75 seconds or every
  chunk, so the e-ink panel flashes far less during a download.
- Downloaded hyphenation packs now come from OrbitInk's own site, in a catalog signed with
  OrbitInk's key, instead of CrossInk BookOrbit's site. Packs already installed stay as they
  are.
- **One data folder, `/.orbitink`.** At its first start the reader renames `/.crosspoint`
  to `/.orbitink` (nothing is copied, it takes milliseconds) and moves the sync journal,
  BookOrbit server note, hyphenation packs and language fonts from `/.crossink`, and the
  statistics backups from `/.crossink-stats-backup` (now `/.orbitink/stats-backup`), into
  it. Settings, BookOrbit account, progress, statistics, caches and the sync queue are the
  same files; no book is indexed again. A power cut during the move is finished at the next
  start. Before an older firmware is installed (Updates screen, SD card update, rescue
  mode), the reader puts the old folders back by itself; before a USB flash of an older
  firmware, use **Prepare an older firmware (USB flash)** in Diagnostics. New SD hyphenation
  and language packs install into `/.orbitink`. If the card is full or write-protected, the
  reader says so and changes nothing. Should the move ever stop the reader twice in a row,
  the third start shows that message instead of trying again, and the rescue mode (Up held
  while pressing Power) never runs the move.
- **Reader name sent to BookOrbit.** A reader that still sends the old default name
  "Crossink EEGO A4" now sends "OrbitInk EEGO A4". A name you chose is never changed.
  BookOrbit recognises the reader by its technical identifier, which stays the same, so
  statistics, sessions, highlights and bookmarks are not affected. For each book synced
  before, BookOrbit keeps the old "Crossink EEGO A4" progress row beside the new one: nothing
  is lost or counted twice, and the most recent position is the one used. Tip: name the
  reader in BookOrbit (Settings > KOReader > devices > Rename) to see one name everywhere.
- **Scroll bar in the Library cover view.** Like the list view, the cover view now shows
  a scroll bar on the right when the shelf has more than one page, with the same look.

- **Metalio E-Ink 4 Plus, before its first start.** The SD card runs in 1-bit mode at
  20 MHz (4-bit writes failed on this model elsewhere), the shared I²C bus at 100 kHz, the
  board start-up is retried as a whole, the frontlight stays under the maker's ceiling, and
  Wi-Fi uses 802.11 b/g/n at 15 dBm at most with modem power saving off. Nothing changes on
  the EEGO A4.

#### Added

- **Calibrate Screen (VCOM)** (EEGO A4, Settings > System > Diagnostics > Actions): takes three
  fresh measurements in about 30 seconds and keeps their median, for a screen that stays
  fuzzy or whose measurements at sleep never completed. The screen flickers meanwhile; if a
  measurement fails, the previous value stays. Diagnostics now shows the value in force (the
  median) once three measurements exist.
- **Back to Factory VCOM** (EEGO A4, same menu): forgets every saved measurement, so the
  screen runs on its factory value (0x32) from the next start; the measurements at sleep
  then start again from zero. A power cut during the reset keeps either the old value or
  the factory one, never a mix.
- **Publisher fonts protected with the EPUB 3 method.** Books whose embedded fonts are
  obfuscated the IDPF way (the EPUB standard, used by many publishers and by Calibre or
  Sigil) now show those fonts, like the Adobe ones already did, instead of falling back to
  the reader's font. Books that use them are laid out again once.
- **Touch screen not detected (Metalio E-Ink 4 Plus).** When the touch controller does not
  answer at start-up, the reader looks for it a second time, then says "Touch screen not
  detected" and keeps working with the buttons, instead of failing on an unrelated error.
  The boot log names the controller that answered.
- **Time Zone** (Settings > System > Device): the clock changes to and from summer time
  by itself. Choose a region (Central Europe for Paris, Zurich and Berlin, Western and
  Eastern Europe, North America, Australia, New Zealand and a few others); **Manual** keeps a
  fixed UTC offset as before. A reader updated from an earlier version gets the zone its
  offset stands for on the day of the update (UTC+1 in winter or UTC+2 in summer: Central
  Europe); an offset of 0 (UTC, the factory setting) or one no zone explains stays
  **Manual**. While a zone is chosen, the UTC offset row shows the offset in
  force and cannot be edited; dates in the sync history and backups use the offset of their
  own day.
- Diagnostics has a **Detailed Trace** (Settings > System > Diagnostics), off by default.
  While it is on, the reader notes each touch and button, each screen and popup opened or
  closed, and for each display how long it took after the touch or button, with where the
  time went: the screen's opening, drawing, the e-ink refresh, the SD card, cover conversion
  and the network. It goes to `/.orbitink/diagnostics/trace.log` (two 512 KB files that
  take turns) and to the USB serial port, and is part of the portal's **Download all
  diagnostics**. It never notes book text, titles, file names, typed text or passwords: while the keyboard
  is on screen it notes no touch or button at all. It
  switches itself off after 30 minutes of use by default (15 minutes, 1 hour or 2 hours in
  **Trace Stops After**).

#### Security

- **Server certificates are checked.** BookOrbit, KOReader sync, statistics upload, OPDS
  catalogs, plugins and downloads over `https://` used to accept any certificate (firmware
  updates were already checked). The reader now checks that the certificate chains to a
  known authority (the list built into the firmware), names the server you entered (name or
  IP address) and is in date; MD5 and SHA-1 signatures are refused. A refused certificate
  stops the request with a message that says why. For a server with a private or
  self-signed certificate, copy its root certificate (PEM or DER) to `/.orbitink/certs/` on
  the SD card and restart. There is no switch to turn the check off. After a lost clock, the
  reader now sets its time at the next Wi-Fi connection, so certificates can be checked.

#### Fixed

- BookOrbit no longer lists the reader as an outdated KOReader plugin needing a manual update
  with version "crossink-bo-1": the reader now reports its own firmware version, for
  example "2.1.0-orbitink". Its BookOrbit device identity is unchanged, so its reading
  sessions, progress and statistics stay attached to the same device, with no duplicate.
- **Series at the end of a book and in the Library search.** The end-of-book screen now
  offers the next volume of the series even when it sits in another folder. It skips other
  editions of the volume just read, tells a series apart from another one of the same name
  by its author, follows decimal volumes (2.5 after 2), and when a volume is missing from
  the card it still offers the next one and says which volume is missing. Searching the
  Library, Recently opened included, now also finds a book by its series name.
- **Drop caps in books with trimmed publisher fonts.** A book whose embedded font holds only
  the letters it uses (as Calibre leaves them) could draw its opening letter many lines tall
  and off the top of the page. The drop cap is now sized from its own letter and never rises
  above the lines it spans. Chapters are laid out again once.
- **Illustrations in books use the EEGO A4's real grays.** Pictures inside books were
  dithered as if the screen's four grays were evenly spaced, which pushed light grays to
  white and dark grays to black. They are now dithered to the grays the A4 panel really
  shows, as covers and sleep images already were, so their shading matches the original;
  near-white page backgrounds stay clean white. Each picture is converted again once.
- **A tap stops a BookOrbit cover download right away.** While the BookOrbit catalog
  fetches the covers of "Recently added", a button press already interrupted the download,
  but a touch did not on the EEGO A4 and the Metalio 4 Plus: their touch controllers raise
  no signal the download could see, so the tap waited for the cover to finish. The
  download now asks the touch controller directly (at most every 20 ms) and gives way.
- **Taps during a redraw are no longer lost.** On list and settings screens (Settings
  pages, Files, the reader menu, chapters, footnotes, dictionary screens, Wi-Fi, File
  Transfer, Nearby, the BookOrbit catalog, OPDS, the light panel, option lists and sliders;
  not yet Screen Calibration or the bookmark list), a tap made while the screen was still
  being drawn used to do nothing, so you had to tap again. It is now kept and carried out
  as soon as the drawing ends, but only if the new screen shows the same control under your
  finger; otherwise it is dropped rather than pressing something you never saw.
  Two taps on the same control during one redraw count once, so a toggle tapped twice
  while e-ink is still drawing flips only once. A tap made before a new screen first
  appears is still ignored, because it was aimed at the previous screen.
- **Screen calibration wider than the default.** When Screen Calibration hides more than the
  device's default border (for example 20 px at the top and bottom), every screen now moves
  into the visible area as a whole: the OrbitInk status band, headers, tabs, cards, the
  navigation bar and touch targets keep the layout they have at the default calibration,
  just inside the calibrated edges, and nothing is drawn in the hidden border. Touches on the
  hidden border answer as the nearest visible edge. At the default calibration nothing
  changes, pixel for pixel. The calibration screen itself still uses the whole panel.
- **Files: the first button press shows the book's row.** On a touch screen the Files list
  shows no focus ring until a button is pressed; when the current book was below the visible
  rows (for example after leaving a book), that first press now scrolls to it, so the next
  press never opens a book you cannot see.
- **Unknown battery level.** On an EEGO A4 whose SD card is powered by GPIO6, the battery
  has no voltage reading to fall back on when the gauge stays silent. The level is then
  shown as a dash instead of 0 % (status band, reader status bar and Diagnostics), and it no
  longer stops the BookOrbit sync before sleep or the sleep plugins.
- **EEGO A4 display (FreeInk SDK f588436, the version CrossPoint 2.1 uses).** Display waits
  are bounded on units whose busy line never answers (this was a local patch in beta.2);
  the saved VCOM measurements survive a power cut during their update. At start, the reader
  asks the battery gauge up to five times, then the factory setting, before deciding that
  GPIO6 powers the SD card, so a gauge that answers late no longer cuts the card; the boot
  log line is now "EEGO A4: GPIO6 = ..." (it no longer says whether the gauge answered).
  In menus, black pixels that do not change are no longer pulsed again and a fast refresh of
  an unchanged screen is skipped; reader pages are not affected. Needs checking on the A4:
  cold start, dithered covers on Home and in the Library after menu changes, wake, manual
  calibration.
- **Plugin downloads to the card.** When a download in several parts reached a server that
  ignores resume requests, it failed with "range unsupported"; the reader now takes the
  whole file again in that request (CrossPoint 2.1).
- **Justified text around quotation marks.** A word space before a German opening quote
  (» or ›) did not stretch with the others, and a nonbreaking space (before a French « : »,
  for instance) stretched as if it were a word space. Real word spaces now all stretch
  evenly and nonbreaking spaces keep their width (CrossInk). Justified books, or books
  shown with their own style, are laid out again once.
- **A finished book synced as finished.** On the last page of a book whose last chapter fits
  on one page, a sync (BookOrbit or KOReader, by hand or on sleep) sent that page as the
  chapter's start, so the server saw the book at about 80 %. The book's last page is now
  sent as its end: 100 % and the end of the last chapter (Matcha). The status bar shows
  100 % on that page, and no longer a few pages early in a long book (it stops at 99 %,
  99.9 % or 99.99 % until the last page). A book that ends with an empty chapter or a blank
  page ends on the last page with text, and a sync from that empty page no longer fails.
  While a long last chapter is still being prepared, its last prepared page is never taken
  for the end.
- **Section cache files.** A footnote link wrote up to 127 bytes of leftover memory into the
  book's cache on the card after each link; they are now zeros (CrossPoint 2.1).
- **Power cut while saving.** Settings, progress, statistics, the sync queue and the
  reader's other files are saved through a temporary file. A power cut at the wrong moment
  of a save could leave a deleted or rewritten file still pointing at card space marked
  free; the next file written then took that space and two files shared the same data
  (silent damage). Files are now deleted and emptied entry first and space still used by
  another entry is never freed, so a cut can only lose a little free space, which a card
  check on a computer gives back. On exFAT cards, a cut while a file was renamed could also
  leave an empty copy that a later start took for the previous version, or hide a file so
  that it could no longer be saved, or leave a nameless entry holding the renamed file's
  space (a card check then saw that space used twice); all three are fixed. Moving many books of a series into one
  folder at once can no longer fail to find a free short name.
  A file marked read-only on a computer is still never deleted, as before.
- **Clearing the cache of a big book is fast again.** The safe delete above checked every
  file against the whole folder, so emptying a folder of a thousand files read the card
  more than 300,000 times. A folder is now emptied in one pass (about 7,500 reads for a
  thousand files, fewer than before the safe delete).
- **Reading times sent to BookOrbit.** Page events now carry the time of the RTC chip to
  the second instead of the minute. Pages follow KOReader's rule: a page shown less than
  5 seconds is not sent and a page left open is counted 120 seconds at most (its start
  stays the moment it really appeared). The page on screen when the book is closed or
  synced is sent too.
- **"Finished" filter of the Library.** Showing or hiding finished books read every
  book's statistics again, up to half a minute on a large library. Books never opened are
  now skipped, the light completion check is used, and each book is read once per visit.
- **Clock drift in the diagnostics journal.** The drift logged after a time sync counted
  the length of the network request; it now shows the real correction.
- **Faster BookOrbit syncs on the EEGO A4.** A sync no longer asks a time server again when
  the RTC chip was set from one less than 6 hours ago (2 to 3 seconds of Wi-Fi saved per
  sync, sleep syncs included).
- **Quieter diagnostics journal.** Files that are simply not there yet (statistics of a
  book never read, reading percent, book cache, BookOrbit bookmarks and highlights) are no
  longer logged as errors; they filled more than half of the journal. Each progress sync
  now logs the decision taken (already synced, server applied, position sent, or asked)
  with both positions, so a reported conflict can be analysed.
- **Wi-Fi.** When the last network used is not around (a phone hotspot switched off), the
  quick first attempt stops after two "not found" answers and 3 seconds instead of waiting
  7 seconds; the scan that follows then shows whether the network is really gone, and tries
  it once more if it is there. A network the scan saw, typed by hand or hidden keeps the
  full wait. An empty scan right after a failed connection is run once more before the
  network list shows.

### 2.1.0-beta.2 (2026-12-15, published as 0.1.0-beta.2)

Second beta for the EEGO Reader A4: the fixes and requests from the 0.1.0-beta.1 tests,
with the OrbitInk look on every screen.

#### Added

- The BookOrbit page's book lists (Recently added, All books, an author, a series...) are a
  grid of covers on the OrbitInk theme: three a line, the covers fetched from the server
  page by page. Touching a cover opens the book's actions; its corner button downloads the
  book, or opens it once it is on the card (a check). Before, touching a row downloaded the
  book at once and a small dot marked the books already on the card. A cover transfer that
  fails ends the covers for the rest of the visit, so a silent server costs one wait, not one
  per page.
- Files can select several files and folders at once (the check mark in the heading, or
  **Select** in an item's menu), then move them to a chosen folder or delete them after a
  confirmation. Books keep their reading position, statistics, bookmarks, BookOrbit link and
  series when moved; a folder moves book by book, so an interrupted move loses nothing and
  finishes when run again. Hidden and system items are never touched.
- The Library takes a book's series and volume from BookOrbit when it is downloaded, before
  the EPUB's own, so a series stacks even when its files carry no series. With a naming template that files each series in its own folder, its
  volumes still stack with the older ones at the root.
- **Download all diagnostics** on the web portal's home page: one text file with a new
  report, the three journal files oldest first, the power and benchmark logs, always
  anonymized.
- Library tabs All, Books and Series. All and Series show each series as one stack with
  its first volume's cover, the series name, the author and "N volumes · M read"; All
  also lists the books outside any series. Tapping a stack opens the series page, with
  its volumes in series order. Books keeps every book with the sort choices. A status
  chip to the right of the sort row filters on any status, not finished or finished.
- Library covers are drawn for every EPUB, including books never opened on this reader.
- The BookOrbit page's Recently added rows show each book's cover from the server, fetched
  once and kept on the card with Home's covers, instead of an empty frame.
- Library: a one-volume series shows as a single book, the status chip reads "Status"
  until a filter is on, and the grid rows keep a gap under each progress track.
- The navigation bar labels share one size on every screen.
- Each Library tab remembers grid or list on its own, the cover grid by default. Stacks
  show their author with the volume counts when the line fits. A series page shows each
  volume's title, then its number ("Volume 2") where a book shows its author.
- Settings > Display > Swap Library/Files, formerly a Minimal theme option, now works
  with OrbitInk: the navigation bar's Library tab becomes Files and opens the file
  browser, which then keeps the navigation bar with Files marked; the Menu offers the
  Library in place of Browse Files, as a page with a back arrow. The bar's labels keep
  the same size whichever way the switch is set.

#### Changed

- On the OrbitInk theme with touch, a word the dictionary does not have opens the same full
  screen as a definition: the word, "This word is not in the dictionary.", **Create clipping**
  and **Change source**, the back arrow to return to the page. Before, it kept the old
  pop-up style.

- The diagnostics journal now records each time a book's whole cache is cleared, its index
  (book.bin) is missing and rebuilt or found unreadable, and its cover thumbnail is built, with
  the book's path. A failed progress mapping during a BookOrbit sync also says why the book did
  not load. These rebuilds were only in debug logs, which a release does not write, so a book
  re-indexed after a restart could not be explained from the journal.

- Wi-Fi Networks says under each network whether it is saved and secured ("Saved, secured",
  "Open network"...) instead of the "* = Encrypted | + = Saved" legend. Opened with a finger, the
  list shows no focus frame; the first button press shows it on the first network without
  connecting, and the next touch hides it again.
- A beta firmware starts on the **Beta** update channel, and a final release on Stable. A reader
  updated from 0.1.0-beta.1 or earlier that was on Stable moves to Beta once, since Stable cannot
  deliver anything before the first final release; Alpha and Manual are kept, and Stable chosen
  afterwards stays. On Stable, while no final release exists, the update check says "No final
  release published yet" and suggests the Beta channel, instead of reporting an error.
- Dates follow the interface language by default ("13 déc. 2026" in French, "Dec 13, 2026" in
  English) with the new **By language** date format. A reader still on the old default moves to
  it once; any other chosen format is kept.
- Settings > System no longer repeats Diagnostics, BookOrbit Sync and the firmware update rows,
  which already have their own categories, and its subtitle names what it holds.
- The reader's status bar shows the book title on the cover and other pages outside a chapter,
  instead of "Untitled". Images > Placeholder now reads "Reserve space".
- A fresh installation names the reader "OrbitInk EEGO A4" ("OrbitInk Metalio" on the Metalio)
  by default. A reader that never set a name keeps "Crossink EEGO A4", the name BookOrbit
  already knows it by; Settings > Device > Device Name changes it.
- Interface wording: "Wi-Fi" is now spelled the same way everywhere, in English and French. In French the Home screen addresses the reader formally like the rest of the interface, and the Images setting reads "Afficher" instead of "Affichage".
- Files uses the OrbitInk icons in its heading, and a touch screen no longer shows a gray
  focused row until a button moves the focus, as in the Library.
- EEGO A4: dark gray now looks like dark gray instead of black. Book covers, sleep images and
  pictures opened from Files are dithered to the grays the screen really shows. Cached covers
  are converted again once, and the copy converted before is deleted instead of staying on the
  card (FreeInk SDK 9582f66, after CrossPoint 326ab3e).
- What's New shows once more after updating from beta.1 and describes beta.2: the Library by
  series, one look everywhere, clearer statistics, the BookOrbit and KOReader sync changes and the main fixes.
- Releases are built by GitHub Actions from the exact commit they are tagged on, with a
  SHA-256 file and the debug files (ELF and link map) for each firmware. Updates over the
  air are unchanged: they read the releases, whatever branch they were built from.

- The Menu shows Statistics when reading statistics are enabled.
- The navigation bar uses the small font for a label that does not fit, the same on
  every screen ("Bibliothèque" in French).
- BookOrbit page rows that open a screen end in a chevron; Authenticate and Browse
  catalog read "Set credentials first" until credentials are saved.
- French texts use the straight apostrophe throughout; "Lecture" sub-page description
  reads "Police, mise en page, dictionnaire".
- The Menu is a list of rows (Files, Plugins, Statistics, Saved, File transfer, Customize
  Home), each with a one-line description, above the navigation bar.
- The theme is named OrbitInk in Settings.
- The clock and battery sit further from the screen corners.
- Durations read the same on every screen: "< 1 min", "45 min", "3 h", "5 h 08",
  including the reader status bar and the book statistics.
- Statistics labels are written in full ("7-day average", "Average session"); the
  daily average is labelled as such.
- The Home statistics records row is this reader's own throughout, best streak included,
  and its time is labelled "this reader".
- Statistics: "0 h" instead of a bare "0" or "-" when nothing was read, decimals with a
  comma in French ("0,0 pages/min"), pages per session instead of a second "days read",
  and the Year figures sit a full line above their labels on the Metalio.
- Statistics, Year in reading on the Metalio: the grid's cells grow with the type and fill
  the row, the month names stand above it and the day initials line up with their rows.
- Settings sub-pages are titled with their own name (Frontlight, not Display), open
  with no highlighted row after a tap, and every row that opens another screen ends in
  a chevron. French labels: "Calibrage", "Début", "Thème de l'interface", "Échelle de
  l'interface".
- BookOrbit page: labels on two lines, "Sync on sleep" as a switch, "Home lists" row.
- Display settings hide the status bar row under the OrbitInk theme, which draws its own.
- Home custom pages leave room for the page dots; small tiles show their value above the
  detail.
- KOReader sync has no default server any more: a new account needs a server URL. An
  account saved by an earlier version keeps the server it was using.
- Settings > System > KOReader Sync (was "Sync Server"): full two-line labels, no
  bracketed values, a chevron on Sign up and Authenticate once credentials are saved, no
  highlighted row after a tap, and when the server is BookOrbit's, a line under the
  server row says why KOReader sync is off and Sign up and Authenticate read "Unavailable".
- Settings sub-pages show the focused row with the same rounded outline as the Settings
  root and the Menu, instead of a grey band.
- Unavailable rows in OrbitInk lists have a regular-weight label among the bold ones, so
  they no longer look tappable. On the KOReader Sync page and in the Settings and Controls
  lists, the buttons skip them and taps on them are ignored.
- Calibre wireless transfer has the back arrow of the other transfer screens, its
  instructions in the body size, in plain French ("Installez le plugin…", « Envoyer vers
  l'appareil ») and says it is waiting for a book instead of leaving Status empty.
- Receiving a file from a nearby reader, opened with a finger, no longer frames "Start
  receiving": the first button press only shows the focus, as in the other lists.

#### Fixed

- The web portal's Diagnostics entry opens its own page (device health, system report,
  downloads) instead of the Overview, which keeps the battery, library, BookOrbit,
  activity and device cards.
- The portal's BookOrbit card no longer says "Never synced" after BookOrbit syncs: those
  syncs now write the sync log, as KOReader and statistics syncs already did, so they also
  appear in Recent activity and the device's Sync History. A reader whose log holds no sync
  yet shows its last server check.
- The clock no longer runs up to half an hour ahead after a sleep or a restart on a reader
  with a clock chip (seen on the EEGO A4): the chip now corrects the processor's own clock,
  which drifts while the reader sleeps, instead of the later of the two being kept. Every
  network time sync now also sets the chip and logs how far off it was; the boot log also
  says whether the chip answered.
- In the portal's Library / files, names are at full contrast (they were grey in the dark
  theme); the items shown only because of Show Hidden Files are greyed.
- Hotspot mode: on the Metalio, the two web addresses beside the QR code overlapped. They are
  now centered on the code from their fonts' line heights.
- The nearby receive screen is titled "Receive File", like the row that opens it; its old
  title was cut on the Metalio.
- Statistics: the "Per session" average uses Home's formatting (nearest minute, "< 1 min" under
  a minute), so the two screens no longer show 23 min and 24 min for the same reading.
- Home no longer loads a book again, with the "Loading" popup, at every start when the
  book's cover cannot be turned into a thumbnail (a damaged or unsupported image). The
  first failure is remembered in the book's cache; deleting that cache tries the cover
  again. Only a fault of the image itself (damaged, unsupported, too large; JPEG, PNG or GIF)
  is remembered: a lack of memory or a failed write to the card is retried at the next visit.
- A book's actions menu (a long press in Files or the Library, a cover on the BookOrbit
  page) and Quick Actions no longer open with their first row highlighted when opened with
  a finger: no row is marked until a button is pressed, and that first press only shows the
  focus on the first row. The French labels that ran out of the menu are shorter
  ("Suivi des statistiques", "Effacer les statistiques du livre", "Envoyer à un appareil
  proche"), and so is the publisher fonts value that cut its row's name in the Metalio reader
  menu ("Hors corps du texte").
- French text keeps a no-break space before ":", ";", "!" and "?", so the sign never starts
  a line on its own.
- The Library's empty Series tab says there is no series and shows the Books tab, instead of
  "No books found" with a button to the catalog.
- The Library and Updates options sit under the sliders the Files screen uses, instead of a
  pale "···" that did not say what it was.
- The BookOrbit page without an account says so and its button opens the BookOrbit
  settings. Before, it showed "BookOrbit offline" with a Retry that could never work.
- An empty BookOrbit list or a list the server could not send now shows the OrbitInk empty
  screen (picture, title and a short explanation) instead of a lone line of text, and a
  touched list no longer keeps a focus frame on its first row.
- More settings lists opened with a finger (Status bars, OPDS servers, Settings backups and the
  option pickers) no longer frame their first row; the first button press shows the frame
  without acting, so Confirm never opens a row you cannot see.
- In the BookOrbit catalog's lists and cover grid, the first button press after a touch
  shows the focus on the current row instead of moving it (Continue reading was skipped),
  as on the catalog's first page and in Settings.
- An empty BookOrbit list says why: nothing downloaded or in progress on the device, a
  search or a filter that matched nothing, or nothing on the server. A list a filter emptied
  keeps its sort and filter controls, so the filter can be undone.
- French screens put a space before ":" and "?" everywhere ("Chapitre : 1/1 pages",
  "Vouliez-vous dire ?"), including labels built from two texts, and "30 pages" no longer
  reads "30pages".
- Settings backups no longer mark "Back up now" as "Selected", the note under Updates uses the
  page's full width, and the French "Sync behavior" row reads "Mode de synchro" instead of a
  cut-off label on the Metalio.
- EEGO A4: the display no longer waits forever on units whose BUSY line never signals; power
  and refresh waits are now bounded (backport of FreeInk SDK 6143da0, by Justin Mitchell).
- A clock that went back to 2000 (a clock chip that lost its time) no longer adds the
  reading time of that day to the minutes kept for a later year, and the BookOrbit Home's
  year window stays inside its data on such a date (from CrossInk BookOrbit, by Alexis
  Gosez). 0.1.0-beta.1 could crash when opening Home with its clock in 2000.
- Metalio: the Medium and Large status bar text sizes get a lane tall enough for the
  Metalio's larger fonts (the lane was sized for the EEGO A4's).
- Highlights of a book marked finished and moved to `/Read` stay in Saved items: they
  disappeared from the list until the book was opened again.
- Reading time no longer loses up to 10 seconds when a session crosses the hour: 2 minutes
  read from 20:59:25 counted 1 minute in the day's total.
- Counts of books read right for 0, 1 and many: the Catalog, On card, BookOrbit and Goal
  tiles say "1 book" (and "0 livre" in French), the Catalog tile "1 collection", the
  Statistics figures "1 page", "1 session" and "1 finished", and the
  "download missing" summaries and the Diagnostics sync queue use labels such as
  "Downloaded: 1 of 1".
- BookOrbit Home's Recently added, Want to Read, collection and SmartScope shelves show a cover
  changed on the server: their cover files carry the book's update date, as the other
  covers did.
- Statistics agree everywhere: the week tiles of every Home page count the calendar week,
  Monday to today, with its daily average over the days so far, as the Home card and the
  Statistics screen do (they used to show the last seven days under "This week"). Those
  tiles, and the streak tiles, now open the Statistics screen too.
- The Statistics screen puts its finished books and pages under an "All time" heading: they
  are totals and do not follow the Week, Month or Year buttons.
- Settings > Display > Frontlight: Start and End are greyed out and skipped while Schedule
  is off, since they do nothing then.
- Frontlight Start and End, and their time picker, follow the clock format: "20:00" with
  the 24-hour clock instead of "8:00 PM".
- The week tiles no longer highlight Sunday when the date is unknown; their daily average
  then counts the whole week.
- Home and Statistics use the same words for finished books and the best streak, and the
  Metalio Statistics screen no longer cuts "Per session" or "Daily average". The finished
  books card and Home tile no longer read "1 books".
- Sync Book from the file browser on a book never opened ended on "Sync failed" before
  Wi-Fi. The book's details are now read first, and the sync fetches the position saved by
  your other readers. When no reader has a position for the book yet, KOReader Sync now says
  "Nothing to sync yet" instead of "Sync failed".
- The Streak tile's footer reads "Best streak: 5 days" (it read "5 best streak"), and the
  Year and Streak tiles say "1 day read" for a single day.
- After a book's progress was reset in BookOrbit and the reset applied on the device, its
  later positions stayed on the server unseen by your other readers. Applying the reset now
  tells BookOrbit the device is back at the start, so they are shared again.
- Hyphenation languages: tapping English or French (both built in) closed the list and
  left a blank screen that no key could leave. Both rows now stay inert and the list
  stays open. Since French hyphenation was built in, only one built-in row was inert.
- A BookOrbit naming template that nests books more than five folders deep from the root
  of the card no longer hides them from the Library: the deepest folders are left out, as
  for an overlong path.
- A power cut while a file was being written could make two files on the card share the
  same data (a progress file holding another file's contents). The card's allocation table
  is now written before the folder entry, so a cut can only leave unused space behind
  (SdFat patch from CrossPoint Reader #4150, MIT).
- A card read error while opening an EPUB chapter, its preview or a TXT page is now
  reported as an error. It was taken for a huge length, so the parser could read past its
  buffer (fix from Matcha Reader 419e92b1, MIT). A TXT page read cut short is refused
  too, instead of showing the end of the previous page.
- KOReader sync refuses to send to the BookOrbit server's host, which already receives
  progress through BookOrbit sync, so one position is never sent twice to the same server.
  With such a server, Sync in the reader runs BookOrbit sync, the KOReader Sync page and
  the sync screens say why KOReader sync is off, and a USB companion upload to that host
  is refused. An account saved that way stops syncing through KOReader after the update.
- On a touch reader, the Menu and the BookOrbit page show their highlighted row as soon
  as a button is pressed, and keep it until the next tap; opened with a button, the
  BookOrbit page shows it at once.
- The active tab of the navigation bar stays bold when French labels use the smaller size.
- Library stacks show the author on one line and the volume counts under it, on every
  device and in every language; the grid lines follow the font size, so nothing overlaps
  on the Metalio.
- A half volume reads "Tome 2,5" in French; the title order is called "Alphabetical order"
  on every tab and in the sort list.
- Year in reading: the grid is centred on its card and the month names no longer touch
  its first row. The reader-only total time reads "on device" in English.
- The simulators build the KOReader Sync screens like the device firmware, so the reading
  sync checks cover the book menu's Sync Book again.
- The Library "All" view was empty when no book had been opened on this reader: it now
  falls back to sorting by title, and its empty state offers "Show all books".
- The update screen centers the versions and shows the whole version number.

#### Removed

- The translation key table and source hashes that only online interface-language packs
  used: about 32 KB of flash on the EEGO A4 and 34 KB on the Metalio.
- Leftovers of the Picco reader that never ran on the EEGO A4 or the Metalio: the app-wide
  touchscreen lock with its recovery override and hint, and the Picco cover tone profile. Two
  simulator checks that nothing could start went with them.
- The Journal Level and Journal Size settings. The SD journal keeps every line the
  firmware writes (errors and information) in 4 MB over three files, about 42 hours of
  use; a level or size saved by an older version is ignored.
- Source code for button-only readers and for bitmap-only font builds, which no OrbitInk
  reader uses (about 2,200 lines). The EEGO A4 and Metalio E-Ink 4 Plus firmware behave
  the same; their images are 32 and 16 bytes smaller.
- The "Download Languages" list and the What's New "Install Languages", "Update" and "Later"
  buttons, which no OrbitInk firmware could reach: English and French are built in and
  language downloads are off. What's New now shows a single OK button. EEGO A4 image
  2,880 bytes smaller, Metalio E-Ink 4 Plus 3,040 bytes smaller.
- The engine that installed interface languages from the SD card or a download
  (`lib/LanguageCache`, about 3,700 lines with its tests), which OrbitInk had already
  switched off: English and French stay built in and Language lists only them. The
  scripts `test_sd_language_boot.py` and `test_inky_language_export.py`, and the smoke
  test options for language packs, went with it. Hyphenation pack downloads are
  unchanged. EEGO A4 image 8,412 bytes smaller (232 bytes less RAM), Metalio E-Ink 4
  Plus 11,066 bytes smaller (240 bytes less RAM).
- Code left over from Xteink readers: the X3 battery capacity check at start-up, the
  Sunlight Fading Fix setting (hidden on every OrbitInk reader) and the X4 Pro "Never"
  refresh choice, which no OrbitInk reader offered. Nothing changes on the EEGO A4 or the
  Metalio E-Ink 4 Plus, apart from a smaller image: EEGO A4 2,224 bytes smaller (8 bytes
  less RAM), Metalio E-Ink 4 Plus 1,628 bytes smaller.
- The publication of interface language packs, which no OrbitInk firmware reads: releases
  no longer carry `orbitink-languages-<version>.zip` or the translator template, and the
  scripts that built and published them (`package_languages.py`,
  `publish_language_assets.py`, `export_github_language_assets.py`,
  `prepare_release_downloads.py`, `generate_language_template.py`, the
  `publish-language-assets.yml` workflow) are gone with their tests. Releases carry
  `orbitink-hyphenation-<version>.zip` instead, and the signed hyphenation download
  publication is unchanged.
- The Classic, Lyra and Minimal themes from Settings > Display: OrbitInk is the only
  theme. A reader on one of them switches to OrbitInk at its next start and keeps every
  other setting. The Minimal and Dashboard sleep screens stay.
- Development files: 39 unused screenshots and the scripts `release.sh`,
  `script_profile_mem.sh` and `register_unit_tests_target.py`, which nothing used.
- The script test `test_reader_drawer.py`: the landscape drawer layout it checked no
  longer exists (a tap above the reading drawer now closes it). The 27 other script
  tests in `scripts/`, which no automated check ran and 7 of which no longer passed, are
  repaired and now run in continuous integration.

### 2.1.0-beta.1 (2026-12-13, published as 0.1.0-beta.1)

First beta for the EEGO Reader A4, installed over the air from 0.1.0-alpha.1. It brings
the OrbitInk Next line (below) and the fixes from the first alpha tests on the device.

#### Changed

- One look across the firmware: with the OrbitInk theme on touch, every screen uses the
  same status band (clock and battery at one size, no Wi-Fi mark on the EEGO A4, which
  joins Wi-Fi only for a task), the same page and sub-page headings, list rows,
  dialogs, option lists and Confirm/Cancel buttons. The Home Menu grid uses OrbitInk
  cards and its Reading stats tile opens the Statistics page.
- The reader menu opens on its original tabs again.
- Update channels are Stable (final releases), Beta (betas, release candidates and
  finals), Alpha (every test release) and Manual (a file on the SD card), each with a
  one-line explanation. A reader on the former "release candidates" channel is on Alpha.
- The Updates page shows the whole version and no longer shows the slot check row; the
  Previous version dialog explains what the other slot holds.
- French setting labels are written in full.
- The BookOrbit page can download every book missing from the card.

#### Fixed

- The Library navigation bar did nothing: the Library had more touch handlers than its
  screen could hold. A test now checks every screen's capacity.
- Recently added showed a download icon for books already on the card.
- Settings opened from the quick menu had no navigation bar.
- Bitter was offered before its font pack was on the card.
- What's New offered language packs, which cannot be downloaded.
- The Home sync line showed the time in UTC and "Offline" on the EEGO A4.
- Opening a book without reading started a reading streak: a streak day now needs a
  minute of reading.
- The power journal recorded the firmware's own restarts as unknown wakes and missed
  the sleep before a sleep sync.

### 2.1.0-alpha.1 (built as 0.1.0-alpha.1, never published)

First OrbitInk build for the EEGO Reader A4. Reading, BookOrbit synchronization,
statistics and EEGO A4 optimizations are unchanged from the last CrossPoint BookOrbit
build.

#### Added

- OrbitInk identity: the OrbitInk mark and name on the boot and sleep screens, the
  signature "Your reading. In sync." on the sleep screen, and the OrbitInk web portal
  header, footer and page titles.
- The vector logo and its monochrome variants in `assets/branding/`.
- An EEGO Reader A4 simulator profile (`eego-a4-simulator`: 768 × 552 panel, touch and
  Home key, frontlight, clock, USB Drive, the A4's screen insets). The BookOrbit
  integration tests, the smoke test and CI now run on it instead of the Xteink X4
  profiles.
- French is built into the firmware next to English: it needs no download and always
  matches the installed version.
- French hyphenation is built in, so French books hyphenate without a pack download.
  With Hyphenation on, their pages are laid out again once when first opened.

#### Changed

- Check for Updates reads OrbitInk's public releases and installs only files named
  `orbitink-<device>*.bin`, so no firmware from another project can replace OrbitInk.
- Version numbers follow SemVer from `0.1.0-alpha.1`. Alpha, beta and release-candidate
  builds are published as pre-releases and are offered only when Include Release
  Candidates is on.
- The setup hotspot is named `OrbitInk`, the portal answers at `http://orbitink.local/`,
  and routers list the reader as `OrbitInk-<MAC>`.
- An SD-card translation that lacks a text now shows the built-in French before
  falling back to English.

#### Removed

- Online language downloads (Download Languages, and the What's New offer to update a
  language): English and French are built in. Hyphenation pack downloads are unchanged.
- Interface languages other than English and French. Book languages, dictionaries,
  hyphenation and fonts are unchanged. A reader set to another language keeps its
  installed pack while it matches the firmware, and otherwise shows English.
- The read token compiled into update-capable builds: OrbitInk's releases are public.
- Firmware for the Xteink X3/X4 is no longer built or released, so an X3 or X4 stops
  receiving updates. The build configurations for the X4 Pro, X4 Classic, Seeed
  reTerminal Sticky and BOOX Picco are removed as well, and so is the code compiled only
  for those devices and for the X4 and X4 Pro, with the `simulator` and
  `x4-pro-simulator` environments: the tests now run on the EEGO A4 simulator profile.
  OrbitInk targets the EEGO Reader A4, with the Metalio E-Ink 4 Plus in preparation.
- Repository material OrbitInk does not use: the community funding and issue templates,
  the unpublished documentation website (`site/`), the Nix development shell, the
  font-release workflow that published to another project's storage, a duplicate copy
  of the Noto Sans Symbols 2 source font, and unreferenced documentation images. The
  user documentation now describes the EEGO A4 only.

#### Fixed

- EEGO A4: the screen's VCOM voltage is now the median of three measurements taken
  as the reader goes to sleep (FreeInk SDK). Until three are recorded, the first sleeps
  take about 9 seconds longer, behind the "Entering sleep" message; afterwards wakes and
  sleeps never wait for a measurement. Before, a single reading taken at the first wake
  was kept for good, and a failed one left the panel on the stock value that blurs
  static pages on some panel batches.
- Reading: closing a dictionary definition no longer re-indexes the chapter when the
  reader's font sizes can be restored (CrossInk #1001).
- File Transfer: uploads fall back to the regular route when an HTTPS proxy blocks the
  WebSocket, and **Optimize & Upload** repairs common malformed EPUB markup that stops a
  book from indexing (CrossPoint #4684, #4686 via CrossInk).
- Plugins: network requests before sleep are capped, failed requests and sign-in retries
  included, so remaining events wait for the next connection instead of delaying sleep
  (CrossPoint #3908 via CrossInk).
- Dictionary: a word that starts with an accented, Greek or Cyrillic capital (`Été`,
  `Être` at the start of a sentence) is now found under its lowercase headword
  (CrossPoint #4724).
- Dictionary: the first lookup in a large dictionary that ships without prepared index
  files no longer restarts the reader (task watchdog) while it indexes the dictionary.
- Clock: a BookOrbit or KOReader sync now also sets the reader's clock chip, so the time
  no longer jumps ahead again after a restart.
- Plugin catalog: a failed reinstall of a dictionary or other bundle logs the step that
  failed; the installed copy is still left untouched.

#### Installing over CrossPoint BookOrbit

CrossPoint BookOrbit 2.0.0.x compares as newer than 0.1.0-alpha.1 and looks for updates
in its own repository, so the first OrbitInk install is a USB or SD-card flash. Settings,
BookOrbit credentials, books, reading progress, annotations, bookmarks, statistics and
pending reading sessions stay where they are: OrbitInk reads the same folders and
identifiers. See [Installation](docs/installation.md).

### Metalio E-Ink 4 Plus (in development)

Work in progress on `develop` (started on the former `beta` branch). These builds are not part of
0.1.0-alpha.1 and must not be flashed on a device yet.

#### Added

- A first firmware build for the Metalio E-Ink 4 Plus (ESP32-S31), compiled on its own
  toolchain (Arduino-ESP32 4.0 / ESP-IDF 6.1) so the EEGO A4 build is unchanged. It
  carries a Metalio E-Ink 4 Plus board profile and the device maker's EPDiy screen
  driver (black and white for now). It has not run on a device yet.
- The interface is sized for the 297 ppi screen. Menu and Home text is about a third
  larger, and the BookOrbit Home tiles get matching margins and spacing. Book images no
  longer come out cut and doubled on this larger screen. Checked in the simulator only.

#### Changed

- The Metalio E-Ink 4 Plus simulator now runs on the EEGO A4 simulator profile (touch
  with Home key, warm and cold frontlight, clock, battery gauge) instead of the X4 Pro
  profile, which main no longer has. The 1216x684 screen gallery renders all nine screens
  as before. Checked in the simulator only.

### OrbitInk Next (develop)

Functional development line on `develop` (named `develop/orbitink-next` until 13 December 2026, started from `beta`), for both the EEGO A4 and the Metalio
E-Ink 4 Plus. Nothing here ships until it is merged.

#### Added

- OrbitInk Diagnostics, under Settings > System > Diagnostics. An optional SD card
  journal (off by default) keeps boot, system, display, VCOM, sync, network, power,
  reader and performance log lines in `/.crosspoint/diagnostics/`, with a chosen level
  (errors, information, or debug in debug builds), a total size of 256 KB, 1 MB or
  4 MB over three rotating files, writes grouped in RAM, and anonymization on by
  default. The journal also records each start and sleep with the battery reading.
- The Diagnostics Center shows the journal state, internal RAM and PSRAM, firmware
  space, SD card, VCOM calibration state, battery, BookOrbit sync state (books waiting,
  parked positions, last request), the last start and the last benchmark. Its Actions
  menu runs a reproducible benchmark (SD write/read, CPU, PSRAM copy, full and fast
  screen refresh, saved to `bench.csv`), exports an anonymized report
  (`report.txt`) and deletes the diagnostics files.
- The web portal home page shows the same diagnostics, generates the report and
  downloads the report and the journal.
- Download missing books, in the sort menu of every BookOrbit catalog list (collection,
  SmartScope, series, author, shelf, search): the reader fetches the list's books that are
  not on the card yet, up to 30 per run, one after another, then reports how many it got.
  A book already at the server's path is recorded instead of downloaded again, and the run
  stops when the card is full.
- Sync History, under Settings > System > Diagnostics: the last 60 BookOrbit requests,
  newest first, with what was synced, the outcome, the local time and the HTTP code, read
  from the existing `/.crossink/sync.log`.
- Reading continuity: right after a BookOrbit catalog download, the reader asks the sync
  server where the book was left on another reader and offers that position on the first
  open ("Continue from 42% (Boox Go Color 7)?"). A book tapped on the BookOrbit Home that
  has such a position opens straight away once downloaded. Books downloaded from BookOrbit
  are now offered kept positions even outside a fully synced folder.
- Battery use in the Diagnostics Center, the report and the web portal: how many
  percentage points the battery loses per hour awake and per day asleep, computed from the
  power journal (needs the SD journal on, and at least an hour awake or a day asleep).
- The end-of-book screen offers the next volume of the book's series first ("Next in
  series: ..."), found on the card through the Library index wherever it is filed.
- Sleep timer in the EPUB reader menu: put the reader to sleep after 15 to 90 minutes or
  at the end of the current chapter. It lives in RAM only and waits for a running
  download or sync.
- BookOrbit server compatibility in the Diagnostics Center, the report and the web portal:
  the server version and whether it supports everything this firmware uses, kept on the
  card from the server's answer at the last sync.
- Settings Backups, under Settings > System: the settings files (preferences, Wi-Fi,
  OPDS, KOReader and BookOrbit accounts) are copied before every firmware update, over the
  air or from the SD card, and on demand; any of the last five copies can be restored, which
  restarts the reader. The settings in place are copied first, so a restore can be undone.
- Previous Version, under Settings > System: go back to the firmware kept in the other
  update slot, after checking its image like an update file and backing up the settings.
  Every image now carries its OrbitInk version so the other slot can be named.
- Dictionary indexing you can see and stop: a dictionary that has no index yet shows a
  progress bar during its first lookup, and Back stops it (the next lookup starts over).
  Choosing a dictionary in the settings or for one book, or installing one from the plugin
  catalog, now builds its index right away with a progress bar, so the first lookup in a
  book is fast. Lookups and the index files are unchanged.
- Caches of Removed Books, under Settings > System > Files & Cache: finds the reading
  caches of books that are no longer on the card, shows how much space they take, and
  frees it on request. Reading progress, statistics and sync state are kept, so a book
  copied back opens at the same place.
- Update Channel, under Settings > System, replaces Include Release Candidates: Stable
  releases (default), Release candidates, or Manual (SD card), where Check for Updates opens
  the SD card firmware picker and never goes online.
- What's New now describes OrbitInk's own features, and each item can be limited to the
  EEGO A4 or the Metalio E-Ink 4 Plus build.
- Check Sync Data, under Settings > System > Diagnostics: shows whether each BookOrbit sync
  file is intact, running on its backup or unreadable, counts damaged entries, books no
  longer on the card and unreadable book records, and repairs what can be repaired without
  losing readable data. The diagnostic report carries the same check.
- Session summary: after closing a book, Home shows once what the session brought (reading
  time, pages read, progress from start to end, time left in the book). Any button or a tap
  closes it. Settings > System > Reading Stats > Session Summary turns it off.
- French translations of every OrbitInk Next string.

#### Changed

- With the BookOrbit theme on touch, Settings > About opens an R3 Updates screen: installed
  version and build, update channel, previous version, and Check for update and Previous
  version buttons. A failed check says that no firmware was installed and offers Retry; the
  header's More button opens the full firmware list.
- With the BookOrbit theme on touch, the Diagnostics Center opens on one R3 summary:
  battery, firmware slot, free RAM and PSRAM figures, VCOM and BookOrbit state, and Export
  and Tests buttons. After a failed sync the summary says so and opens the sync history;
  otherwise it opens the full list.
- With the BookOrbit theme on touch, Settings opens on seven categories (R3): Display,
  Reading, Controls, BookOrbit, System, Diagnostics and About (firmware and updates), with
  the navigation bar. Each opens its existing list under its own title, and Back returns to
  the categories. Every setting stays where it was; other themes keep the four tabs.
- With the BookOrbit theme on touch, bookmarks and clippings share one R3 Annotations screen
  with a tab for each: chapter, position and text on each row, a tap opens the book there,
  a long press deletes, and Return to book goes straight back to the page.
- With the BookOrbit theme on touch, a dictionary definition fills the screen (R3): the
  dictionary's name and page, the word, the definition, and History (the book's lookup
  history) and Change source buttons; creating a clipping moves to the highlighter icon by
  the title. Indexing a newly chosen dictionary shows a large percentage, a progress track
  and Cancel.
- With the BookOrbit theme, the EPUB reader's menu opens on the R3 reading panel over the
  lower page: Font, Layout, Brightness, Refresh, Chapters, Bookmarks, Dictionary and Sync,
  the position in the book, and a More button for every other menu tab. Back from a tab
  returns to the panel.
- With the BookOrbit theme, Home's week and streak cards open the new Statistics screen:
  reading time and daily average for this week, month or year, a chart on a real scale,
  finished books and pages read (all time) and the annual goal. Home's "This week" now
  counts the calendar week, Monday to today, like the Statistics screen.
- New OrbitInk logo on the boot and sleep screens and in the web portal. With the
  BookOrbit theme, boot and the default sleep screen follow the R3 brand screen: a large
  mark, the ORBITINK wordmark and the tagline, and "Starting…" while booting.
- With the BookOrbit theme, the BookOrbit catalog opens on the validated R3 screen: a
  search box, four category cards with their book counts, the latest additions with a
  download button, a link to all categories, a clear offline state with Retry, and the
  navigation bar. After a Wi-Fi session the reader restarts and lands directly on the
  Library or Settings chosen from the bar. Deeper catalog lists are unchanged.
- With the BookOrbit theme, the Library follows the validated R3 design: a two-column cover
  grid with each book's title, author and progress, the All / Unfinished / Finished
  filters, the sort and a grid or list switch, and the navigation bar. The cover grid now
  works in every sort. The More button keeps search, Library settings and rescanning; the
  sort direction sits at the top of the sort list. An empty Library offers to browse the
  BookOrbit catalog, and an empty filter offers to reset it.
- The BookOrbit Home follows the validated R3 design. A status band at the top shows the
  time, Wi-Fi, the exact battery percentage, a three-segment battery and a separate
  charging mark. Under "My reading" and the greeting, a dark card resumes the current book
  in one tap, with its cover, title, author, progress and time left. Outlined cards follow
  for this week (with its seven days charted), the streak (the last seven days as dots)
  and the annual goal. The Metalio lists two other books being read. The foot shows the
  last sync, or that the reader is offline. The sync button sits in the heading. The
  navigation bar now leads to Home, Library, BookOrbit and Settings; statistics open from
  the cards. Without a book, the Home offers to open the library. Customized pages and the
  other layouts are kept.
- The BookOrbit Home follows the new OrbitInk design system (first screen): a compact
  default Home page, the "Essentials" layout, with the book being read, this week and the
  streak side by side, the yearly goal, the other books being read and the sync status at
  the foot. Tiles open with a thin rule instead of a rounded box, the current book sits on
  a light card, and big numbers use Inter Bold tabular figures. The previous grid stays available
  as the "Home" layout, and customized pages are kept as they are.
- The Diagnostics Center opens with a summary of four tiles in the same style: battery
  level, firmware slot use, free RAM and free PSRAM, each with a big figure; the detailed
  list stays below.
- The default Statistics page of the BookOrbit Home starts with this week in big figures
  and its seven days charted, followed by the records, the year and the highlight of the
  day. The badge, forecast, moments and weekdays tiles remain available to customized pages.
- The web portal's Home opens with an overview: battery, number of books in the Library and
  BookOrbit status cards, then the recent sync activity with the same wording as the
  device's Sync History.
- The BookOrbit catalog opens with Search at the top and its sections grouped under Books,
  Browse (authors, series, collections, smart scopes, libraries) and On this device, each
  with its count right-aligned. Confirm on entry still opens the first section.
- The Library has All, Not finished and Finished tabs under the sort row. They work with
  every sort and with search, and the choice is kept. An earlier firmware reads the new
  Finished-only choice as All.
- The built-in Lexend Deca reading font and the Inter interface fonts are stored
  compressed (lossless) and unpacked into PSRAM: Lexend when a book first needs it, Inter
  at start-up. Text looks exactly the same. This frees about 190 KB of firmware space on
  the EEGO A4 and 250 KB on the Metalio 4 Plus.
- Only the built-in reading family in use stays in PSRAM: switching between Lexend Deca
  and Bitter, or to an SD-card font, releases the other one.
- The firmware links one text-formatting engine and one number-reading engine instead of
  five. Logs, dates, the clock and Diagnostics read exactly as before. This frees about
  33 KB on the EEGO A4 and 27 KB on the Metalio 4 Plus.
- With the BookOrbit theme on touch, the on-screen keyboard follows R3: the status bar, a
  back arrow and the title in the display font, an outlined text field, larger outlined keys
  at the bottom of the screen and a black Done key. Digits move to the ?123 page; Shift,
  accents on long press, the symbol pages, passwords, URLs and button navigation are
  unchanged.
- With the BookOrbit theme on touch, an SD card that is missing or cannot be read at
  start-up shows the OrbitInk brand screen with "SD card error" and the existing
  explanation of what to do, instead of plain text.
- The web portal follows R3: an ink sidebar (Overview, Library / files, Home screen,
  Fonts, Diagnostics, Settings) with the connected device at the bottom, a header with a
  menu button below 900 px, and an Overview with battery, library and BookOrbit cards,
  recent sync activity with icons, device status and an Export system report button. Every
  page, route and existing action is kept.
- The web portal is in English and French. It opens in the reader's language, an EN / FR
  switch in the sidebar changes the portal only (remembered by the browser), and every
  menu, page, button, setting, error message and notification is translated, including
  the setting names sent by the reader. English stays the fallback: if the French texts
  cannot load, the portal keeps working in English.
- The BookOrbit catalog names its sections (Authors, Series, Collections, Libraries,
  Continue reading, All books, Recently added) in the reader's language instead of the
  server's English titles; a section the reader does not know keeps the server's title.
- KOReader Sync is back on the EEGO A4 and the Metalio 4 Plus: Settings > System > Sync
  Server, the Sync Progress quick action and the reader's sync entries sync progress with a
  KOReader-compatible server, so the reader keeps working alongside KOReader devices.

#### Removed

- Interface translations are no longer read from the SD card: **Language** offers English
  and French, both built in, and a YAML file in `/.crossink/languages/` is ignored. A
  reader set to a language installed from the SD card by an earlier firmware starts in
  English; the installed copy and the saved choice are kept, so going back to that
  firmware restores it. This frees about 47 KB of firmware space and 3 KB of memory.
  Hyphenation packs, dictionaries and book languages are not affected.
- The Bitter reading font is no longer built into the firmware: it is read from a resource
  pack on the SD card (`/fonts/Bitter/`, made by `scripts/build_bitter_pack.py` with its
  OFL licence). This frees about 420 KB of firmware space. A saved Bitter choice is kept;
  without the pack, or with a damaged one, books use Lexend Deca and the font list shows
  "Bitter (SD pack missing)". A custom SD family named Bitter becomes the built-in choice.
  Books in Bitter rebuild their page layout once.
- XTC books (`.xtc`, `.xtch`) are no longer supported on the EEGO A4 or the Metalio 4 Plus:
  the XTC reader, its parser, its menus, the XTC status-bar option, the Library and
  file-browser filters and the XTC paths in Home, sleep covers, sync and the web portal
  are removed (about 60 KB of firmware space in total). XTC files on the card are never
  deleted: they no longer appear in the Library or the file browser, are dropped from
  recents, and sync ignores them. Settings and caches saved by an earlier version stay
  readable, so going back to the previous version still opens them.
- The Lyra 3 Covers (Lyra Extended), Lyra Carousel, Cover Grid, RoundedRaff and Dashboard
  themes are removed, which frees about 47 KB of firmware space. Classic, Lyra, Minimal and
  BookOrbit remain, as does the Library's grid view and the Dashboard sleep screen. A device
  that used a removed theme switches to the BookOrbit (OrbitInk) theme at its next start,
  keeps every other setting, and deletes the Lyra Carousel's cover snapshots once. New
  installs now start on the BookOrbit theme instead of Lyra. Going back to the previous
  version keeps BookOrbit.
