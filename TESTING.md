# Testing Guide — Sähkönseuranta

This document describes how the app is tested before a Jolla Store
release: automated unit tests, SDK build, emulator testing, and device
testing on a Jolla Phone.

## 1. Unit tests (no SDK needed)

`src/pricefetcher.{h,cpp}` and `src/settings.{h,cpp}` are independent of
the Silica UI, so they can be compiled and tested in any Qt5 environment
(Debian, Ubuntu, Windows, macOS).

### PriceFetcher test (`tests/pricefetcher_test.cpp`)

1. Fetches live data from
   `https://api.porssisahko.net/v2/latest-prices.json`
2. At 15 min resolution, verifies that the bars
   - are in ascending chronological order (00:00 -> 23:45)
   - span a single local day
   - the displayed price equals the current spot price
3. Switches to 60 min resolution and verifies
   - there are exactly 24 bars
   - the first bar starts at 00:00
   - the displayed price equals the ongoing hour's average bar
4. Verifies clock-aligned inactive refresh at exact boundaries, retry
   behavior, and single catch-up dispatch on delayed timer delivery. The
   test forces the `QTimer` backend and also exercises the normal Linux
   path, which may fall back to `QTimer` if `timerfd` is unavailable.
   When Linux uses `timerfd`, the test asserts its `CLOCK_BOOTTIME` clock
   ID from `/proc/self/fdinfo`; it reports a skip if the backend or the
   clock ID is unavailable. A simulated request clock verifies that
   activation and delayed background dispatch each replace a 20-second-old
   request but keep a fresh one. Superseded callbacks cannot interfere
   with the replacement. An ordinary boundary at or before the proposed
   retry keeps priority, including when the boundary is already due and
   the request timeout is delivered first. A farther boundary still
   allows one retry.
5. Verifies raw half-open coverage and gaps at hourly chart resolution
   without the network. A live fetch also checks that `lastRefresh` is
   set with inactive refresh off.
6. Prints price now / average / min / max for manual inspection.

### Settings test (`tests/settings_test.cpp`)

1. Verifies the default thresholds (5.0 and 10.0 c/kWh) and default
   resolution (15 min)
2. Verifies that the expensive threshold is clamped to the cheap
   threshold and that negative values are rejected
3. Verifies that only 15 and 60 minute resolutions are accepted
4. Verifies that background refresh is off by default and accepts only
   0, 15, 30 and 60 minutes (a saved 5-minute value loads as off)
5. Verifies persistence: a fresh instance reads back saved values
   (the test uses its own QSettings scope, not the real app config)

### Running (e.g. Debian + qtbase5-dev)

```bash
cd tests
qmake tests.pro -o Makefile && make && ./pricefetcher_test
./pricefetcher_test --offline  # timing, retry and freshness fixtures only
qmake settings_test.pro -o Makefile.settings_test && make -f Makefile.settings_test && ./settings_test
```

### QML unit tests (`tests/qml/`)

`qml/components/Levels.js` (shared price-level logic used by the
level-change notification) is covered by a qmltestrunner test:

```bash
cd tests/qml
QT_QPA_PLATFORM=offscreen qmltestrunner -input .
```

Needs `qtdeclarative5-dev qtdeclarative5-dev-tools` (provides
`qmltestrunner`). Also run in CI (job `qml-tests`).

### qmllint

```bash
find qml -name '*.qml' -exec qmllint {} +
```

Imports not installed on the host (e.g. `Sailfish.Silica`,
`Nemo.Notifications`) produce "not installed" warnings only — syntax
errors are what matter here.

### Acceptance criteria

- PriceFetcher: 0 failures. Check counts vary with backend, clock ID
  availability, and the live API response.
- Settings: `37 checks, 0 failures`, including the on-disk settings flush
  check and the background interval setting
- QML levels test: all functions pass
- Exit code 0 (no crash, no assertion failure)

The full PriceFetcher test needs a network connection. If the API is
unavailable, it prints `TIMEOUT`; run it again later or use `--offline`
for the deterministic checks.

### Test runs on record

- **2026-10-11** SDK build + store validation on WSL2 Debian, SailfishOS
  SDK 3.13.5 (Docker build engine), target SailfishOS-4.6.0.13-armv7hl:
  `sfdk build` produces `RPMS/harbour-sahkonseuranta-0.1.0-1.armv7hl.rpm`
  and `sfdk check` reports "Validation succeeded". First-ever successful
  app build; required fixing the build system (CMake pkg-config lookup
  for SailfishApp, missing desktop/icon installs, spectacle yaml
  `Builder`/`PkgConfigBR`/`Requires` setup, X-Nemo-Application-Type,
  172x172 icon, spec %changelog). Remaining rpmlint warnings:
  unstripped binary (keeps symbols for device debugging) and unknown
  unstripped binary (keeps symbols for device debugging). The license
  tag AGPL-3.0-or-later is a standard SPDX identifier.
- **2026-10-11** Debian 13 (trixie), Qt 5.15.15, GCC 14:
  PriceFetcher `11 checks, 0 failures`; Settings `13 checks, 0 failures`
- **2026-10-11** Static checks on the same host: all QML files pass
  `qmllint` (syntax), `shellcheck` clean on `scripts/protect-main.sh`,
  `desktop-file-validate` passes, RPM YAML parses, translation XML is
  well-formed, no secrets in source. Found and fixed one real defect:
  the 86/108/128 px launcher icons were actually 256 px images; they
  are now correctly sized (resized from the 256 px master).
- **2026-10-10** First PriceFetcher run (before thresholds/settings
  existed): found three real bugs, listed in "Test history" below.

## 2. SDK build (Jolla Phone 2026, armv7hl)

The full app (QML included) must be built with the SailfishOS SDK:

```bash
sfdk config target=SailfishOS-4.6.0.13-armv7hl && sfdk build
```

Success criteria:

- `moc` and compilation pass without warnings
- `RPMS/noarch/` (or `RPMS/armv7hl/`) contains
  `harbour-sahkonseuranta-0.1.0-1.*.rpm`
- `rpmlint harbour-sahkonseuranta-*.rpm` reports no errors

## 3. Emulator testing (SailfishOS SDK)

```bash
sfdk emulator --armv7hl   # or the x86 VM
```

1. Install the RPM:
   `sfdk engine exec sb2 -m ... pkcon install-local <rpm>`
2. Launch the app from the launcher
3. Check:
   - [ ] Current price appears within a few seconds
   - [ ] The ball next to the price is green/yellow/red according to
         the configured thresholds
   - [ ] Bar chart renders with threshold colors, ascending time order
   - [ ] PullDownMenu -> "Asetukset" opens the settings page
   - [ ] Changing the green/red thresholds immediately recolors the
         ball and the chart bars
   - [ ] Setting resolution to "1 tunti" collapses the chart to 24
         bars; "15 min" restores 96 bars
   - [ ] Settings: the "Versio X.Y.Z - GitHub" link is pinned to the
         very bottom edge of the screen (design decision); when the
         page content grows the page scrolls and the link stays the
         last item at the bottom
   - [ ] Price chart scrolling (issue #54): after scrolling left/right,
         the position sticks across a quarter-hour refresh (no snap-back
         to "now"); threshold lines, grid, midnight line, hour labels and
         the pressed-bar readout stay correct at any position; the initial
         view still starts at the "now" bar
   - [ ] Price chart threshold lines (issue #52): solid colored lines
         (green/red) with a Theme.primaryColor casing underlay (model A)
         so they stay visible over same-colored bars and on any ambience,
         with value labels at the right edge, clearly distinguishable
         from the 5-cent gray grid, also when scrolled; the threshold
         values are shown on the Y axis column at the line height (bold,
         level color, same tiny font as the grid values — no bars behind
         the text);
         with thresholds 1 cent apart the two axis values do not overlap
         (the lower one moves below its line); a threshold above the data
         max still gets its line and axis value (thresholds are included
         in the value range), the top of the scale has exactly the
         headroom the axis label needs in pixels (dynamic, not a fixed
         grid step) so a value on the top tick is not clamped against
         the edge, and a grid tick that coincides with a threshold is
         hidden so the two numbers never overlap
   - [ ] Press/hold a chart bar (issue #53): a two-line label (price
         "13,45 snt/kWh" then day+time "Su 19:30") appears at the top edge
         of the plot, centered on the bar, connected to the bar with a
         theme-colored dashed vertical line (readable on light and dark
         ambiences); the bar gets the same highlight as
         the "now" bar; dragging moves the label with the touched bar
         while the chart can still be flick-scrolled; releasing hides it
   - [ ] **Level-change notification** (issue #51): default off — no
         popup even when the level changes. Enable "Ilmoita
         notifikaatiolla" under "Lisäasetukset" in Settings, then wait
         for a real level change at a quarter-hour boundary while the
         app is open in the foreground -> a system notification
         ("Hinnan taso vaihtui: ...") appears. Editing the price
         thresholds or switching 15 min <-> 1 h resolution must NOT
         notify — both re-baseline silently (configuration changes are
         not market events). No notification is published while the
         ongoing interval is missing from the data, and alerts are
         foreground-only (see HARBOUR.md).
   - [ ] At 1 h resolution every x-axis hour label stays centered on its
         own bar across the whole scrollable width (no pile-up at the
         right edge); the midnight label ("00 Su"/"Su") and the vertical
         day-change line are visible, and next-day hours are reachable
         by scrolling (issue #37)
   - [ ] The settings persist after restarting the app
   - [ ] With 1 h resolution, the displayed price is the ongoing
         hour's average (not the quarter-hour spot price)
   - [ ] PullDownMenu -> "Päivitä" refreshes the data
   - [ ] The chart shows the full ~48 h window the API returns and
         scrolls sideways; tomorrow's bars are reachable by scrolling
   - [ ] Cover shows the ball and the current price while the app is in
         the background
   - [ ] Cover shows the date and time of the last fetch with a current
         price in its bottom-right corner (also with background refresh off)
   - [ ] Settings -> "Taustapäivitys" -> "Päivitysväli" defaults to
         "Pois käytöstä" and persists after restarting the app
   - [ ] With "15 min", leave the app inactive while the emulator is
         awake: the cover should update just after a quarter-hour boundary.
         Check that inactive refresh does not generate price-level alerts.
   - [ ] Airplane mode: "Päivitä" shows an error instead of crashing
   - [ ] Settings -> "Tietoja" shows the price note: prices include VAT
         (ALV 25.5 %) but not the grid company's transfer fees or electricity
         tax; the main page itself carries no extra note

### Emulator UI checks specific to the strict Silica rework (PR #28)

The custom card rectangles were replaced with native Silica sections
(`SectionHeader` + plain columns/rows, `Theme` margins and colors) on the
main and settings pages, and the chart axis sizes now derive from
`Theme` font metrics. Beyond the generic checklist above, verify:

- [ ] Main page shows the section headers ("Hinta on nyt klo …",
      "Vartin hinnat c/kWh" / "Tunnin keskiarvot c/kWh") with the
      min/average/max stat row directly below the level section and
      no card backgrounds or rounded boxes
- [ ] The level ball, level name and forecast rows are aligned and
      readable on both small (720p) and large (2160p) screens
- [ ] Chart x/y axis labels are not clipped and do not overlap the
      bars at the default font size, and axis size follows the system
      font size setting
- [ ] With no data (fresh install before the first fetch, or offline):
      the loading / "Ei tietoja" label is shown near the top and the
      page below it is compact — there must be no large empty
      scrollable area
- [ ] With no data and a failed fetch: the error text appears below
      the placeholder label (highlight color while loading, error
      color after failure)
- [ ] Settings page: thresholds and resolution are grouped under
      "Hintarajat" / "Graafin tarkkuus" / "Tietoja" section headers;
      no pinned About box at the bottom
- [ ] Settings persist when navigating back (thresholds apply on page
      deactivation, not only on app exit): edit a threshold, navigate
      back, kill the app from the recents view, relaunch — the value
      is still there
- [ ] Threshold change recolors the ball and chart bars on the main
      page after returning to it
- [ ] The GitHub link in the "Tietoja" section opens the browser at
      https://github.com/Zesseth/Sahkonseuranta
- [ ] PullDownMenu -> "Päivitä" and "Asetukset" still work with the
      new section layout

## 4. Device testing (Jolla Phone 2026)

```bash
sfdk device           # or scp + pkcon install-local
```

Additionally on hardware:

- [ ] Launcher icon renders correctly (86x86)
- [ ] Chart is readable in direct sunlight (Ambience colors)
- [ ] Mobile data: fetching survives a slow network
- [ ] Memory stays stable across multiple quarter-hour auto-refresh cycles
- [ ] Sailjail: the app requests only the `Internet` permission
- [ ] Settings survive a device reboot (QSettings is written inside
      the sandboxed config directory)
- [ ] No leftover background process after closing the app from its cover

### Inactive refresh across hardware suspend

1. Enable the 15-minute interval. With networking available, wait for a
   successful fetch and minimize the app so its cover is visible.
2. Lock the phone and leave it suspended for longer than the interval
   (ideally across multiple quarter-hour boundaries). Do not reopen the app.
3. Wake and unlock to the cover view, without activating the app. Check that
   the cover timestamp updates once and, using a request trace, verify one
   catch-up fetch after wake, not one fetch per missed boundary. If the first
   request fails while networking returns, expect at most one retry after
   about a minute, unless the next ordinary boundary falls at or before
   the retry. Verify ordinary fetches stay aligned to quarter-hour boundaries
   and that an inactive fetch does not generate a level notification.
4. Repeat with the setting off: there should be no catch-up while the app
   stays inactive, and a fetch should start when the app is activated.

If possible, repeat with a deliberately stalled request in flight before
suspension. Check that the first background dispatch or app activation
replaces it without waiting for its old Qt timeout, and that activating
while a new catch-up is still in flight does not start a duplicate.

#### Result on a Jolla phone (Sailfish 5.2, aarch64), commit 3a97e34

- Locked phone, 15-minute interval: every boundary fetched once, about
  5 s after the quarter-hour, with no retries or duplicates. The phone
  never slept through a boundary: it suspends in many short naps and was
  awake whenever the timer came due, so step 3's missed-boundary case did
  not occur naturally on this device.
- Missed boundaries were forced by stopping only the app process:
  `kill -STOP <pid>` right after a successful fetch, wait across three
  boundaries, then `kill -CONT <pid>`. The `CLOCK_BOOTTIME` timerfd keeps
  counting while the process is stopped, as it does during suspend.
  Result: one timer wake, exactly one catch-up fetch immediately after
  resume, the next fetch armed on the following quarter-hour, and normal
  fetches afterwards. Missed boundaries were not replayed.

This covers the catch-up logic, not the kernel keeping `CLOCK_BOOTTIME`
running through real suspend; the automated tests assert the timerfd
clock id instead. Not yet checked on hardware: a failing first request
after wake (retry), level notifications while inactive, the setting-off
case (step 4), and a stalled request in flight before suspension.

## 5. Before a Jolla Store release

Store checklist (harbour rules):

- [ ] Name starts with `harbour-` (yes)
- [ ] No openrepo or third-party dependencies (yes)
- [ ] At least 2 screenshots (capture from the emulator)
- [ ] Description and version number in sync with `rpm/*.yaml`
- [ ] RPM `Release:` set to `1` and `Version` bumped per the README
      versioning scheme
- [ ] `sfdk check` / store validation passes

## Test history

- **2026-10-11** Re-ran the full unit test suite under WSL2 Debian
  after the price-ball/settings rework: PriceFetcher 11 checks, 0
  failures (including new displayPrice checks); Settings 13 checks,
  0 failures.
- **2026-10-10** The first PriceFetcher test run exposed three real
  bugs: 1) `setLoading`/`setErrorString` were missing from the header
  (compile error); 2) 60 min aggregation hit a `QList::replace`
  assertion (a map copy was not in the list), fixed with index-based
  grouping; 3) bars were in reverse time order (the API returns newest
  first), fixed with a `std::sort`.
