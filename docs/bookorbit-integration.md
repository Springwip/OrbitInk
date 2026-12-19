---
title: BookOrbit integration
---

# BookOrbit integration

This guide documents OrbitInk's BookOrbit features. A compatible BookOrbit server and the server's KOReader synchronization credentials are required for connected features. Missing optional server endpoints are skipped where supported. Offline reading does not require a server.

## The BookOrbit Home theme

![The BookOrbit Home theme's three pages (captured on a button reader; the EEGO A4 lays them out for its larger screen): Home with the current book, streak, week, yearly goal and other books being read; Library with the catalog's Discover and Recently Added shelves and what is on the card; Statistics with a year of reading, a finish date, reading moments, totals and a highlight of the day](./images/bookorbit-home/overview.png)

Home is three pages of tiles modeled on BookOrbit's own dashboard:

- **Home** — the current book with its chapter, progress and time left (Confirm resumes it), your streak, this week's reading, your yearly goal, the BookOrbit tile that refreshes everything, and the other books you are reading, on this device or another one.
- **Library** — the catalog's Discover and Recently Added shelves, links to the catalog, its authors and its series, and what is on the card: how many books, how many came from BookOrbit, and how full the card is. A book that is not on the card yet downloads from its cover, and Home comes back once it is done.
- **Statistics** — a year of reading, one square a day, when you will finish the current book, the times and days you read, your all-time totals, the next badge and a highlight of the day.

Left and Right turn pages, Up and Down move between tiles; on touch devices, swipe between pages and tap a tile. Opening Home never waits on the network: Sync on Sleep or the BookOrbit tile bring the server's numbers, reading done on the device counts straight away, and without an account the theme runs on your own numbers.

### Making it yours

![On the reader: a customised Weekend page whose first row holds a 1×1, a 2×1 and a 1×1; Menu → Customize with every page action; and that layout being drawn tile by tile](./images/bookorbit-home/customize.png)

**Menu → Customize** changes the page on screen:

- **Edit this page** — pick one of eleven layouts, or one of your own, and the widget of each slot. All twenty widgets fit every size, from 1×1 to 4×2, and a bigger tile shows more.
- **Shelves** — a shelf lists Discover, Recently added, Want to Read, Next in series, or one of your collections or SmartScopes.
- **Pages** — add, name, move and delete pages, up to five.
- **Layouts** — draw up to five of your own, tile by tile on the 4 × 6 grid.
- **Restore the default pages** — brings the original three back.

![The web portal's Home Screen tab: page tabs, the layouts drawn to choose from, a list per slot, and the reader's own preview of the page](./images/bookorbit-home/portal.png)

The web portal's **Home Screen** tab (**File Transfer** → **Join a Network**) does the same from a computer or phone. The reader draws a preview of the page, with its own data, as you go.

The [BookOrbit Home guide](./bookorbit-home.md) walks through every step, the layouts and the widgets.

_Screenshots taken in the simulator, with invented books, covers and reading data._

---

## Setting up your BookOrbit account

### On your BookOrbit server

The device signs in with your account's **KOReader sync credentials**, not your BookOrbit web login. Create them once, in **Settings → Devices & Sync → KOReader**, with **Create credentials** — each BookOrbit account has a single set, shared by all of its readers. Once they exist, the page's **Setup** panel shows the **Sync server URL**:

![The KOReader Sync page of BookOrbit's settings, with the Sync server URL in its Setup panel](./images/bookorbit/koreader.png)

That URL is what the device asks for below. The preconfigured plugin offered on the same page is for actual KOReader devices — this firmware needs only the URL and the credentials.

### On the device

1. Go to **Settings → System → BookOrbit Sync**.
2. Fill in **Username** and **Password** — the KOReader sync credentials created above — and **Server URL**, the Sync server URL shown on the same page. The URL accepts a bare hostname (`books.example.com`); `https://` is assumed, and a pasted `/api/v1` or `/api/v1/koreader` suffix is stripped for you.
3. Choose **Authenticate**. The device connects to WiFi and validates the credentials against your server. You should see _Successfully authenticated!_

Credentials live on the SD card in `/.orbitink/bookorbit.json`, obfuscated with the device's hardware MAC — the same scheme OrbitInk uses for KOReader credentials.

### Behind Cloudflare Access

If your server is published through a Cloudflare tunnel with an Access policy in front of it, Cloudflare stops the device's requests before they reach BookOrbit. Give the device a [service token](https://developers.cloudflare.com/cloudflare-one/access-controls/service-credentials/service-tokens/) to let it through:

1. In Cloudflare Zero Trust, create a service token and allow it on your BookOrbit application with a policy whose action is **Service Auth**.
2. On the device, start **File Transfer** and open `http://<device-ip>/settings` in a browser.
3. Under **BookOrbit Sync**, fill in **Cloudflare Access Client ID** and **Cloudflare Access Client Secret**, then save. The secret is never shown back; emptying the Client ID removes the token from the device.

The device then presents the token with every BookOrbit request, as the `CF-Access-Client-Id` and `CF-Access-Client-Secret` headers. It does so only when the server URL is `https://`.

> Give the reader a service token of its own, allowed on BookOrbit only. Its secret is kept on the SD card the way your password is — obfuscated, not encrypted. The device checks the server's certificate before sending it (see [Server certificates](#server-certificates)). A token that opens nothing else can be revoked without touching the rest of your setup.

## Server certificates

Every `https://` connection the reader makes (BookOrbit, KOReader sync, statistics upload,
OPDS catalogs, downloads and updates) checks the server's certificate: it must chain to a
known certificate authority, name the address you entered, and be valid today. A refused
certificate stops the request; it is never retried without the check, and there is no
setting to turn the check off.

The known authorities are the ones built into the firmware, the same list ESP-IDF ships.
A server with a public certificate (Let's Encrypt, a Cloudflare tunnel and the like) works
with nothing to configure.

If your server uses a private or self-signed certificate, the sync screen says that the
certificate is not from a known authority. To trust it:

1. Export the **root** certificate of your private authority (or the self-signed
   certificate itself), in PEM (the text file that starts with
   `-----BEGIN CERTIFICATE-----`) or DER.
2. Copy it to `/.orbitink/certs/` on the SD card, with a `.pem`, `.crt`, `.cer` or `.der`
   extension. A PEM file can hold several certificates; use one file per DER certificate
   (16 KB per file, 32 KB and 32 certificates in all).
3. Restart the reader. The folder is read at start-up only. The serial log says, for each
   file, how many certificates were kept; a damaged or expired one is left out without
   affecting the others.

Other messages:

- _The server's certificate is for another address_: the server URL does not match a name
  in the certificate. Use the exact name, or IP address, the certificate was issued for.
- _The server's certificate has expired or is not valid yet_: renew it on the server.
- _The clock is not set_: the reader cannot judge a certificate's dates before its clock is
  set. Connect to Wi-Fi once so it sets the time, or set it by hand, then retry.

## Syncing reading progress

Open a book, then **Menu → Bookmarks tab → BookOrbit Sync**. The device compares the position stored on the server with your local one — chapter, page, percentage and the device name that last uploaded — and offers two choices:

- **Apply remote progress** — jump to the position from your other reader.
- **Upload local progress** — publish your current position to the server.

The option matching the furthest-read position is preselected. If the server has no progress for the book yet, you are offered a straight upload.

### Smart sync

**Settings → System → BookOrbit Sync → Sync Behavior** chooses what a sync does with that screen. **Ask every time**, the default, always shows it. **Smart sync** resolves the clear cases on its own and only asks when asking is genuinely useful:

- If the server is further ahead _and_ has moved since this device last synced the book, the server position is applied and you are back in the book.
- If your local position is further ahead _and_ the server has not moved since this device last synced, your position is uploaded — the screen flashes "Upload successful" and returns on its own.
- Equal positions just say "Already synced" and return.

Anything else still shows the choice screen: the first sync of a book on a device, a server that reports no dates, and above all a genuine conflict — both sides having moved since your last sync, which is exactly the case a human should arbitrate.

A newer date on the server is not enough to say it has moved, because BookOrbit's web reader saves the position a book opens at: opening the book there and closing it gives the server's position a new date without anyone having read a page. What the web reader saves is the start of its own page, so a server position found in the chapter your device last synced in, at or before the page it synced, counts as not having moved, and your further position is still uploaded. A server position further on means someone read elsewhere. One in an earlier chapter means someone went back on purpose, which is also how BookOrbit hands out a progress reset, and it is never overwritten without asking. When you apply a progress reset, the device tells BookOrbit at once that it is back at the start of the book; until a device has done so, BookOrbit keeps what it uploads for that book to itself, and your other readers would never see your new position.

An upload is checked. BookOrbit answers "done" to every position it receives, including one it
records without sharing it: a position dated before the one it already holds, or one sent while
a progress reset waits for this device. So after uploading, the device reads the position back.
Only the position BookOrbit now serves as this reader's counts as synced, and the sync history
keeps BookOrbit's own date for it. If BookOrbit serves something else, the sync ends with
"BookOrbit kept another position", its percentage and the reader it came from, and no history is
written, so the next sync compares both sides again and offers the choice. When you choose
**Upload local progress** over a progress reset made in BookOrbit, the device first tells
BookOrbit it took the reset, then sends your position as reading on from it, so that it is
shared instead of held.

Each device remembers its last sync of each book (the server's date and the position both sides were left at) in a small file next to the book's cache, and every sync updates it whichever mode is active, so the history smart sync relies on is already in place when you enable it. A book last synced with v1.6.1+bookorbit.1 or earlier has the date only, and goes by it until its next sync settles the progress.

BookOrbit identifies books by the binary partial-MD5 hash of the EPUB file (the same "Binary" matching KOReader offers), so the **same EPUB file** has to be present on both readers for positions to pair up. A book downloaded from your BookOrbit catalog is the exact file your server knows about, so it matches automatically.

### Syncing without opening the menu

**Settings → Controls** lets you bind _BookOrbit Sync_ to the power button (short or long press) or to a long press on Menu or Back. The action also works outside the reader: it syncs the book you last had open, or opens the BookOrbit settings if no account is configured yet.

### Syncing when the device goes to sleep

Turn on **Settings → System → BookOrbit Sync → Sync on Sleep** and the device syncs the book you last had open every time it goes to sleep, whether from the power button, the sleep timer or a Quick Lock timeout. The sleep screen goes up first. The device then joins a saved Wi-Fi network (the last one used first, then any other saved network in range), runs a full sync behind that screen, draws the sleep screen again and finishes going to sleep. Nothing else is shown. The second refresh is there because the sleep screen loses some contrast while the sync runs behind it; a Quick Resume screen comes back in plain black and white, without the smoothed text the reader draws.

- **Waking the device cancels the sync.** Press Power the way you would to wake it. The sync stops at its next step and the device wakes as usual. Whatever the sync had already sent is kept, and the rest follows on the next sync.
- **Progress follows the Smart sync rules**, whatever **Sync Behavior** says, because nobody is there to answer the choice screen. When those rules cannot decide (the first sync of a book on this device, or both sides having moved), progress is left alone for your next manual sync. Highlights, bookmarks and reading sessions sync either way.
- **It is skipped** when no book is open, when no Wi-Fi network is saved, and when the battery is below 10% with no charger connected.

Each sync keeps Wi-Fi on for a few seconds, and longer when no saved network answers, so the option is off by default.

### Syncing when a book opens

Turn on **Settings → System → BookOrbit Sync → Sync When Opening a Book** (off by default) and opening a book from Home, the Library, In progress or a book's details first asks BookOrbit where you are. The device restarts into its network mode, joins a saved Wi-Fi network (never the Wi-Fi list), syncs that book with the Smart sync rules whatever **Sync Behavior** says, then opens it. When both sides have moved, the usual choice screen asks you. No saved network in range, a server that does not answer or a failed sync only cost the wait: the book then opens as it is.

It is skipped for books BookOrbit does not know yet (neither downloaded from the catalog nor synced before), when no Wi-Fi network is saved, and when you come back to the book you just left (the reader, Quick Resume and the sync itself never check again). Expect a few seconds before the book opens, like a manual sync.

### Syncing the other books

A sync used to cover one book. A book you read, then left for another without syncing, kept
its reading sessions on the card and its position to itself until you opened and synced it
again. Two syncs now also look at the other books on the reader:

- **the sleep sync**, after the open book's own sync, on the same Wi-Fi connection;
- **Sync** on the BookOrbit page, which needs no open book.

They send:

- **The reading sessions** waiting for any book, as the book's own sync would send them.
- **The position of a recent book** read since its last sync, but only when nothing can be
  lost by it: BookOrbit has no position for the book, or what it holds is still what this
  reader left there at its last sync. The device then reads the position back, and only a
  position BookOrbit kept counts as synced. When another reader moved the book in the
  meantime, or a reset is waiting (made in BookOrbit or with **Reset reading**), the book is
  left to its own sync, which can show the choice screen when you open it. The BookOrbit
  page's summary says how many positions wait like this.

Each pass is bounded: the reading sessions of up to 64 books, and the positions of up to 8 of
the recent books, each loaded once before Wi-Fi to compute where it stands. The rest follows
on the next pass. A book counts only if it came from the catalog or was synced on this reader
before. Highlights and bookmarks still travel with each book's own sync, because placing them
needs the book open.

### Finished, abandoned and rating

The same two syncs also settle the status and the rating of the BookOrbit books on the
reader, in both directions:

- A book marked **read** in BookOrbit (on the web, or by finishing it in KOReader) is marked
  finished here, as **Mark as Finished** would, dated from BookOrbit's change. It is not moved
  to `/Read`. **Abandoned** (or on hold) in BookOrbit marks it abandoned here, and **reading**
  again (a reread started elsewhere) removes the finished mark, without taking the book out of
  the count of finished books.
- A book finished here, abandoned here (book details, **…**, **Mark as Abandoned**), or read
  again with **Reset reading**, is marked read, abandoned or reading in BookOrbit.
- A rating set here (book details, **…**, **Rate**, 1 to 5) goes to BookOrbit, and a rating
  given in BookOrbit shows here, next to the sync time on the book's details.

Each side is compared with what both held at the last sync of the book. The side that changed
since wins. When both changed, the more recent change wins, to the second: BookOrbit sends the
time of its change, and the reader records the time of its own. A change made before this
reader kept those times gives way to BookOrbit's. On the first sync of a book, BookOrbit's
"reading", which it sets by itself as soon as a book is opened anywhere, never overrides a
book finished or abandoned here.

This covers the books BookOrbit knows: catalog downloads and the BookOrbit books that the
device scan recognised, up to 256. Each pass asks BookOrbit about 40 books per request, and
hashes at most 48 books it has not hashed before (a dozen small reads each); the rest follow on
the next pass. Changes made while offline wait for the next sync. The Library's status filter
still sorts an abandoned book by its progress, and the file browser's menu has no abandoned
mark or rating: they are on the book's details.

## Syncing highlights and bookmarks

Every BookOrbit sync of a book also exchanges its highlights and bookmarks with the
server, in both directions:

- **Highlights** made on the device appear in BookOrbit's web reader at their exact
  position in the text, with the book's exact wording; highlights created in the web
  reader come down and are drawn in the book. Deleting one on either side removes it
  from the other at the next sync.
- **Bookmarks** work the same way: a page bookmarked on the device shows up in the web
  reader, and a bookmark placed on the web lands in the book — on the right page when
  the device has already read that chapter, at the chapter start otherwise, refined the
  first time you jump to it.

Nothing to enable: if an account is configured, both ride along with every sync, and
the sync screen reports what each exchange did: highlights received from the server
and sent to it, each counted as added and deleted ("Received: 1 added, 0 removed"). Book matching is the same binary hash as progress sync, so the same EPUB
file has to be on both sides.

Details worth knowing:

- Highlights travel 8 per request — this hardware bounds what fits beside an open TLS
  connection — and a sync sends as many requests as the backlog needs, both ways: one
  sync sends every new highlight and brings down every one added on the web.
- Highlights and bookmarks made before this feature existed gain their sync identity
  progressively as you read, one chapter per visit, and start syncing from there.
- A highlight's stored text is capped at 4 KB; an extremely long web highlight is drawn
  up to where that cap cuts its text.
- The device draws every highlight the same way. Notes, colors and styles added on the
  web stay on the server, and a highlight that came from the server is never sent back.
- BookOrbit 3.5.0 tracks highlights per book file rather than per device, so after the
  server is upgraded, the first sync of each book receives back every highlight it
  already had. They are recognized and nothing is duplicated.
- With BookOrbit 3.5.0 or later, a book that lost all its highlights or bookmarks on the
  device (a wiped card, say) gets them back from the server at its next sync.

## Reading statistics

Every BookOrbit sync of a book also uploads the reading it has recorded since the last
one: one event per page you read, with when you started it and how long you stayed on it.
That is what the official BookOrbit KOReader plugin sends too, so the server's reading
time, streaks, pace and reading-DNA views fill in the same way. It is one-way — BookOrbit
has no API to read stats back — so the device's own Reading Stats screens are unaffected
and keep working offline.

Nothing to enable: if an account is configured, the events ride along with each sync. They
are queued per book on the SD card in the meantime, so nothing is lost if you read offline
for a week.

### How faithful the timestamps are

The EEGO A4 has a battery-backed clock chip, so every page event is stamped with
the real time and lands exactly where it belongs. **Settings → System → Device →
Sync Now** sets that clock from the network.

## Browsing and downloading from the catalog

Reach the catalog from **Settings → System → BookOrbit Sync → Browse Catalog**, or from the **BookOrbit** entry in the home menu (it appears once an account is configured).

The root list contains:

| Entry                                         | What it shows                                                                                                                                       |
| --------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------- |
| Recently added / Continue reading / All books | Your server's own sections                                                                                                                          |
| **Authors** / **Series**                      | Paged lists with a book count per entry; pick one to see its books (series are listed in series order)                                              |
| **Collections**                               | Your server's collections, with a book count per entry; pick one to see its books                                                                   |
| **Want to Read**                              | The books you most recently marked as want to read, when your server offers that shelf                                                             |
| **Next in series**                            | The next unread book of each series you are reading, when your server offers that shelf                                                            |
| **Search**                                    | Free-text search of your library                                                                                                                    |
| **On device**                                 | Everything downloaded from the catalog, wherever it was filed, plus every EPUB in the download folder, the SD card root and `/Read` — works offline |
| **In progress**                               | Recent books you haven't finished yet — works offline                                                                                               |

On a touch reader the catalog opens on a summary page instead: search, four cards for Authors, Series, Collections and SmartScopes, the latest additions (one on the EEGO A4, three on the Metalio) with their covers and a download button, and **All categories**, which shows the list above. A cover is fetched once and kept on the card with BookOrbit Home's covers, so it still shows offline and a book on both is fetched only once; a cover changed on the server is fetched again. Home's cleanup can remove a catalog cover it does not show, which the next visit fetches again. A book without a cover on the server shows a frame with a book icon, without a request. A button press stops a cover transfer, and the screen answers it at once; a touch waits for the transfer to end (the EEGO A4 and Metalio touch panels raise no signal the reader can check without taking the touch), up to about a minute when Wi-Fi is up but the server does not answer. A cover the server could not send is not asked for again until the next visit, and no other cover is asked for during that visit, on the summary page or in any list.

On the OrbitInk theme the catalog's book lists are grids of covers: three a line (two lines on the EEGO A4, three on the Metalio), each cover with its title, its author and a button in its corner. The button downloads the book, or opens it when it is already on the card (it then shows a check). Touching the cover or the title opens the book's actions instead, so a stray touch never starts a download. A swipe turns a whole page, and the buttons move the selection one book at a time. Covers are fetched page by page as above, and a grid has no section headings, whatever the List View. Without a BookOrbit account, the catalog says so and its button opens the BookOrbit settings. An empty list, or one the server could not send, shows the OrbitInk empty screen with an explanation of why it is empty (nothing on the device or in progress, a search or a filter that matched nothing, nothing on the server); a list a filter emptied keeps its sort and filter controls. A list touched with a finger shows no focus frame: the first button press only shows it on the current row.

In a server book list, **Confirm** downloads the book into the download folder configured in the BookOrbit settings (the SD card root by default). A download that gets interrupted resumes automatically on retry, and **Back** cancels it. Books already present on the device are marked with a dot at the end of the line, so you can tell at a glance what is worth downloading.

The file is named by **your server's KOReader file naming template** — BookOrbit's _Settings → Koreader → File Naming_, the same template its own KOReader plugin follows — so a book can land inside a series folder, for instance. BookOrbit resolves the template and tells the device where the file belongs, and any folder it asks for is created under your download folder. BookOrbit can also keep templates for one device: in the device's KOReader settings on the server, a **series** template applies to books in a series and a **standalone** template to the others (they are only offered per device, not for the account). The device's templates win over the account's. If your account has no template, BookOrbit's default applies, which files books under `Series/` and `Standalone/`. To file each series in its own folder and leave other books in the download folder itself, use `<{series}/><{seriesIndex} - >{title}< - {subtitle}>< - {authors}>` as the account template, or that as the device's series template with `{title}< - {authors}>` as its standalone template: a part between `<` and `>` is dropped when a value in it is empty, so volume 2.5 of a series lands at `Series name/02.5 - Title - Author.epub` (BookOrbit pads the volume number to two digits) and a book with no series at `Title - Author.epub`. Keep ` - {authors}` inside `<` and `>`: written bare, a book with no author ends in `Title -.epub`. The Library files a downloaded book under the series and volume BookOrbit gives it, even when its EPUB names none or another one, so a series filed in its own folder stacks with its older volumes elsewhere on the card. Books downloaded before 0.1.0-beta.2 keep their EPUB's series until they are downloaded again or opened from the catalog with Confirm. Books downloaded before this behaviour existed are left where they are. The Library looks five folders deep from the root of the card, so a template that nests deeper than that below your download folder loses its deepest folders (four are left under `/Books`, for instance) and the book stays visible in the Library; a path longer than 180 characters loses folders the same way.

A book that reached the card some other way, sent by another app or copied over USB, has no dot even when it sits exactly where the template files it: only a book's details say where that is. Confirm finds it there, and when the file has the size of your library's, opens it instead of downloading it again and marks it from then on.

A server book list (a root section, the books of an author, series, collection, library or SmartScope, or search results) can be sorted and filtered, as the Library is sorted:

- **Sort** — date added, title, author (by last name), recently read or series. The first row of the picker flips the direction (A-Z or Z-A); a newly picked order starts in its natural direction, newest first for dates.
- **Filter** — all books, or only those that are unread, being read or finished on your BookOrbit account. The header then names the filter, and its count is the number of matching books.

The two buttons at the right of the header open Sort and Filter. Your server does the sorting and filtering, so a long list keeps paging exactly. The choice applies to the list you are in; opening a section again shows it in its own order.

When the Library's **List View** is **Expanded**, a book list is split into sections the way the Library splits its own: by first letter when sorted by title or author (where your server ranks it, by the author's last name), by day when sorted by date added, and by series when sorted by series. The second row of the Sort picker switches the List View between Expanded and Compact without leaving the catalog; it is the Library's setting, so the Library follows.

**Want to Read** lists the books you most recently marked as want to read in BookOrbit: the shelf BookOrbit's own KOReader plugin shows, a dozen books at most, in the order you marked them. It appears after the server's sections when your server offers that shelf. BookOrbit's catalog cannot filter a whole list by that status, so it is a shelf rather than a filter choice.

In **On device** and **In progress**, Confirm opens the book in the reader instead of downloading it. **On device** is sorted by file name on the SD card and read a page at a time, so it lists every book, however many the card holds.

When internal memory is short, the reader restarts briefly before it opens the catalog and before each download, so the secure connection gets the memory it needs; leaving the catalog restarts it once more. A long listing keeps only the pages around the one on screen in memory and reloads the others from the SD card as you scroll back.

> If the catalog reports _"BookOrbit sent an unexpected reply"_, the server answered but not with the catalog API — usually a BookOrbit version without the KOReader catalog endpoints, a wrong server URL, or a reverse proxy/SSO layer intercepting `/api/v1/koreader/plugin/*`.

---

## Clock in the status bar

To show the time, open **Settings → Display → Status Bar** and put `Clock` in the left,
center or right position; to see it while reading, add it to a reader bar under **Settings →
Reader → Status Bars**. `Date` works the same way. Then set **Settings → System → Device →
Time Zone** (summer time then changes by itself; **Manual** with **Clock UTC Offset** keeps a
fixed offset) and **Clock Format**. The EEGO A4 reads its clock chip, so the time
survives sleep without any extra setting. A clock you had turned on with the former **Hide
Clock** setting is carried over.

---
