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
4. Prints price now / average / min / max for manual inspection

### Settings test (`tests/settings_test.cpp`)

1. Verifies the default thresholds (5.0 and 10.0 c/kWh) and default
   resolution (15 min)
2. Verifies that the expensive threshold is clamped to the cheap
   threshold and that negative values are rejected
3. Verifies that only 15 and 60 minute resolutions are accepted
4. Verifies persistence: a fresh instance reads back saved values
   (the test uses its own QSettings scope, not the real app config)

### Running (e.g. Debian + qtbase5-dev)

```bash
cd tests
qmake tests.pro -o Makefile && make && ./pricefetcher_test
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

- PriceFetcher: `27 checks, 0 failures`
- Settings: `33 checks, 0 failures` (incl. widgetEnabled + notificationsEnabled
  default/persist, issues #46/#51, and on-disk assertions for all five keys
  right after save as a #47 regression: save() must sync() synchronously)
- QML levels test: all functions pass
- Exit code 0 (no crash, no assertion failure)

The PriceFetcher test needs a network connection. If the API is down,
the test prints `TIMEOUT` — run it again later.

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
   - [ ] Settings -> "Lisäasetukset" section, TextSwitch
         "Näytä widget" (issue #46): default off; toggling on writes
         `widgetEnabled=true` to
         ~/.config/fi.zesseth/sahkonseuranta/settings.ini and the
         setting survives an app restart; the widget (when registered
         via the Chum companion package) renders nothing and stops
         fetching while off
   - [ ] Price chart scrolling (issue #54): after scrolling left/right,
         the position sticks across a quarter-hour refresh (no snap-back
         to "now"); threshold lines, grid, midnight line, hour labels and
         the pressed-bar readout stay correct at any position; the initial
         view still starts at the "now" bar
   - [ ] Price chart threshold lines (issue #52): solid colored lines
         (green/red) with value labels at the right edge, clearly
         distinguishable from the 5-cent gray grid, also when scrolled
   - [ ] Press/hold a chart bar (issue #53): a two-line label (price
         "13,45 snt/kWh" then day+time "Su 19:30") appears at the top edge
         of the plot, centered on the bar, connected to the bar with a
         white dashed vertical line; the bar gets the same highlight as
         the "now" bar; dragging moves the label with the touched bar
         while the chart can still be flick-scrolled; releasing hides it
   - [ ] **Level-change notification** (issue #51): default off — no
         popup even when the level changes. Enable "Ilmoita
         notifikaatiolla" under "Lisäasetukset" in Settings, then change
         the cheap threshold so
         the current price crosses a boundary -> a system notification
         ("Hinnan taso vaihtui: ...") appears. Restore the threshold ->
         another notification. Notifications also fire on a real level
         change at a quarter-hour boundary while the app is in the
         foreground.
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
   - [ ] Airplane mode: "Päivitä" shows an error instead of crashing
   - [ ] Settings -> "Tietoja" shows the price note: prices include VAT
         (ALV 25.5 %) but not the grid company's transfer fees or electricity
         tax; the main page itself carries no extra note

### Simulating the Jolla Phone (2026) bottom area in the emulator (issue #31)

The emulator's `page.height` matches its visible area exactly, so the
chart-bottom clipping seen on real Jolla Phone hardware (visible area
smaller than `page.height` due to the bottom gesture/corner area) does
not reproduce there, and the emulator image cannot be switched to the
phone's exact 1080x2400 panel. To model the phone in the emulator, the
app has a developer-only env hook that reserves extra bottom inset:

```bash
# inside the emulator shell (or via `sfdk emulator run`):
SAHKONSEURANTA_TEST_BOTTOM_INSET=96 sailfish-qml harbour-sahkonseuranta
```

- [ ] With `SAHKONSEURANTA_TEST_BOTTOM_INSET=96` (roughly the phone's
      bottom gesture strip): the whole chart, x-axis hour labels and
      the highlighted current bar are fully visible above the simulated bottom
      edge — this is the acceptance check for issue #31 in the emulator
- [ ] Sanity check that the hook reproduces the original bug: build
      `main` (before the fix), run with the same env var, and confirm
      the lower half of the x-axis labels is clipped; then rebuild the
      fix branch and confirm they are fully visible
- [ ] Without the env var (normal launch from the launcher): layout
      is unchanged from the plain emulator case — the hook defaults to 0
- [ ] Try a larger inset (e.g. `192`) to confirm the chart simply gets
      shorter and nothing overlaps or breaks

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
- [ ] Memory stays stable across the 30-minute auto-refresh cycle
- [ ] Sailjail: the app requests only the `Internet` permission
- [ ] Settings survive a device reboot (QSettings is written inside
      the sandboxed config directory)
- [ ] No leftover background process after closing via the Home key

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

- **2026-10-14** Events View widget functional testing on the
  SailfishOS-5.1.0.11 SDK emulator (VirtualBox, WSL2 host, SDK 3.13.5):
  - Fresh SFOS 5.1 emulator installed via `sfdk emulator install`
    (a 5.x emulator image became available; the 4.6 emulator still
    cannot run third-party widgets). App + companion RPM installed;
    the widget loads inside Lipstick without a single QML/JS error.
  - Live-data verification: the widget fetched from
    api.porssisahko.net inside the Lipstick process (established
    HTTPS connection observed), rendered the correct level color
    cross-checked against the live API, updated across the
    quarter-hour boundary, and stopped all polling while the Events
    View was closed (zero connections across a boundary).
  - Two real defects found and fixed:
    1. The widget's settings fallback assumed `/home/nemo`; SFOS 5.x
       uses `/home/defaultuser`, and the `/proc/self/environ` read
       fails on the emulator, so the widget ignored the app's
       thresholds. The widget now tries `$HOME`, then
       `/home/defaultuser`, then `/home/nemo`, reading both the
       sandboxed settings file and the legacy QSettings file.
    2. The app's QSettings file (`~/.config/fi.zesseth/sahkonseuranta.conf`)
       is NOT whitelisted by sailjail (only the `sahkonseuranta`
       directory is), so user settings silently vanished in the
       sandbox. Settings now persist at
       `~/.config/fi.zesseth/sahkonseuranta/settings.ini` inside the
       whitelisted directory; unit tests updated accordingly
       (Settings 17 checks, 0 failures). Threshold change verified
       end to end: app UI → settings.ini → widget recolor.
  - Layout per user feedback: the level moved onto the price row and
    the ball enlarged (less vertical space for notifications).
  - Airplane mode (network cut on the emulator): Lipstick stayed
    alive. Improvement made: a failed fetch with stale data now
    replaces the forecast line with "Ei yhteyttä" instead of
    silently showing an old price as current.
  - Store validation re-run after every change: `sfdk check`
    "Validation succeeded" (0 errors).
- **2026-10-14** Second Events View widget review round (branch
  vibe/events-view-widget-2828ea, host build, SDK 3.13.5):
  - Unit tests re-run against the live API: PriceFetcher
    26 checks, 0 failures; Settings 17 checks, 0 failures.
  - Security/efficiency review of the widget found one defect,
    now fixed: a non-numeric `price` value in the API response is
    skipped like an invalid date, so `NaN` can never reach the
    Lipstick UI (the app's C++ side already degraded it to 0.0).
  - After the fix: `sfdk build` OK and `sfdk check` reports
    **Validation succeeded** (0 errors); the Store RPM ships the
    fixed `qml/eventsview/PriceWidget.qml` (sha256-verified).
  - Companion RPM: rpmlint 0 errors (known AGPL tag warning only);
    `sfdk check` on the companion fails on the
    `/usr/share/lipstick/` path, confirming the Store/companion
    split is required.
  - `qmllint` was not runnable on this host (the host wrapper
    points to a missing binary); the QML change is covered by the
    rebuild above.
- **2026-10-14** Events View widget review round (branch
  vibe/events-view-widget-2828ea, WSL2 Debian, SDK 3.13.5):
  - Unit tests re-run against the live API: PriceFetcher
    26 checks, 0 failures; Settings 17 checks, 0 failures.
  - `qmllint` (Ubuntu 22.04 host, Qt 5.15) clean on every QML
    file including `qml/eventsview/PriceWidget.qml`.
  - `sfdk build` OK for SailfishOS-4.6.0.13-armv7hl,
    SailfishOS-4.6.0.13-i486 and SailfishOS-5.1.0.11-i486; the
    RPM ships `qml/eventsview/PriceWidget.qml` under
    `/usr/share/harbour-sahkonseuranta/` (md5-verified against
    the source).
  - `sfdk check` (harbour validator): **Validation succeeded**
    on a release-style build (tagged, Version 1.0.0). Dev
    builds only fail the "version must contain digits and
    periods" rule because sfdk appends a +branch.sha suffix.
  - The companion RPM builds noarch via `sfdk build` in
    `widget/` and contains exactly
    `/usr/share/lipstick/eventswidgets/harbour-sahkonseuranta.json`;
    Requires `harbour-sahkonseuranta >= 1.0.0`; rpmlint: 0
    errors (known AGPL tag warning only).
  - Research findings baked into the code: SFOS 4.6
    lipstick-jolla-home has **no third-party Events View widget
    loader** (`EventsWidgetsModel` exists only in 5.x), the
    active gate is now `visible && eventsViewVisible` with a
    safe fallback, the `/proc/self/environ` HOME match is
    anchored, and the descriptor carries `available_path`.
  - Still open: functional widget verification on a SFOS 5.x
    device (checklist in section 6). The 4.6 emulator cannot
    show third-party widgets and no 5.x emulator image was
    available in this environment.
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
