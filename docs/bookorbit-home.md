# BookOrbit Home

The **BookOrbit** theme turns the Home screen into pages of tiles, modeled on BookOrbit's
own dashboard. It has two fixed pages: **Home** and **Statistics**. The
pages cannot be customised.

- [Turning it on](#turning-it-on)
- [Getting around](#getting-around)
- [The default pages](#the-default-pages)
- [Where the data comes from](#where-the-data-comes-from)
- [Troubleshooting](#troubleshooting)

## Turning it on

Home always uses this layout (OrbitInk's only theme). It works
without a BookOrbit account. The tiles that need the server then use the reading done on
the device. With an account (see
[Setting up your BookOrbit account](./bookorbit-integration.md#setting-up-your-bookorbit-account)),
you also get the catalog's shelves, the yearly goal, the next badge, the highlight of the
day and the reading from your other devices.

## Getting around

| | Buttons | Touch |
| --- | --- | --- |
| Change page | **Left** / **Right** | Swipe left or right |
| Move between tiles | **Up** / **Down** | — |
| Open a tile | **Confirm** | Tap the tile |
| Menu (Settings…) | **Back** | Swipe up |
| Settings | Menu > Settings | Swipe down |

The dots at the top right show which page you are on. On Home, **Confirm** first opens
the current book, so a single press resumes reading.

## The default pages

- **Home** puts the book first: the current book's cover, large and centred, its author and
  title, a slim progress bar with the percentage and the time left, then one line (the last
  BookOrbit sync with an account, otherwise your reading streak or how to resume) and a row
  of the other books you are reading, on this device or another one, with **All (N)** to
  list them. Tap the cover, or press **Confirm**, to resume. The figures (week, streak,
  goal) are on the **Statistics** page.
- **Statistics** shows:
  - a year of reading, one square a day;
  - when you will finish the current book;
  - when and on which days you read;
  - your all-time records;
  - the next badge and the highlight of the day.

  The page is hidden while **Track Reading Stats** is off.

Without reading statistics, Home is the same; only the Statistics page is hidden.

## Where the data comes from

Opening Home never uses the network. It draws from what is on the SD card:

- the books you read;
- the statistics recorded on the device;
- a snapshot of your BookOrbit data.

**Sync on Sleep**, or selecting the BookOrbit tile, refreshes the snapshot: the goal, the
badge, the highlight, the covers, and reading from your other devices.
Reading on the device counts straight away. Once a sync has sent it to BookOrbit, the next
refresh shows the server's own numbers.

A cover the reader has not fetched yet comes with the next sync.

## Troubleshooting

- **The Statistics page is missing.** Turn on **Track Reading Stats**.
