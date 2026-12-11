# Visual acceptance R2 — definition of done

Each screen: exact commit + build environment, baseline screenshot, target SVG at native size, actual screenshot using identical fixture/locale, annotated difference, pass/fail per criterion, measured flash/RAM and real hardware check status. Use 1:1 PNG capture from existing simulator, not image-generated screenshots. Never mark simulator as physical. Reuse fixtures, include populated normal state (long titles, several books, 64% progress, nonzero metrics) as well as empty, offline, error, loading/unknown states. Fixtures must never be compiled into release. Use actual data semantics; no fake values for fields unsupported by API.

| Gate | Pass rule |
|---|---|
| Native geometry | 552×768 and 684×1216 portrait; actual visible rectangles within bounds; no footer collision; large scale / rotation separately |
| Composition | required regions and reading order present; not just old list with changed borders |
| Metrics | margins and positions within ±4 reference px when fixed and same fixture/font; allow reflow for actual font, safe area or translation; document differences |
| Legibility | no overlaps/clipping, clear title/body/value hierarchy, contrast in one-bit, no essential gray-only info |
| Touch | hit rectangles ≥76 reference px normal actions, exceptions documented and physically tested; no overlaps; all functions reachable |
| Localization | EN FR PT2 complete, long strings, correct accents, plural and date formatting, no unintended fallback |
| Behavior | touch and available physical buttons, focus, back, paging, existing widget/settings and reading state preserved |
| Performance | same baseline/build; aim <=32 KiB incremental UI code/assets; no extra full-screen buffers; investigate repeatable >5% render/wake regression; measure static/peak RAM/PSRAM, largest block, refresh and power on hardware |
| Exceptions | record target, actual, reason supported by code/measurements, alternative, approval status; unresolved = not complete |

Do not use pixel equality between SVG and E-Ink renderer (font hinting, AA, real hardware). Compare region bounds, text baselines, relative hierarchy and action rectangles; optional automated screenshot regression against *approved simulator* captures with deterministic fixtures and masking of clock/battery. Maintain a matrix for each screen × device × language × normal/large scale × relevant states. Audio Metalio only, physical testing pending. Do not claim all combinations tested until evidence exists. A4 physical checks: 1:1 print at nominal physical size or view device, comfortable reading and accurate taps, no excessive ghosting, ordinary reading battery comparison. Metalio physical checks only after device arrives. Existing tests and CI remain required. No merge/main release until normal approval.
