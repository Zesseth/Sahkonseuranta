# Harbour (Jolla Store) constraints — and what they mean for features

SPDX-License-Identifier: AGPL-3.0-or-later

## Target distribution

This app targets the **official Jolla Store (Harbour) only**. The Store
rules are treated as hard constraints, not obstacles to work around:
there is **no** Chum/OpenRepos companion package, no side-loaded
registration file and no other distribution channel that bypasses them.
Features that cannot ship inside a Store-compliant RPM are removed
rather than rerouted (see the Events View widget case below).

## The rules, and how they are enforced

The official `sdk-harbour-rpmvalidator` allow-lists define what a Store
RPM may contain. This repo enforces them in CI
(`.github/workflows/harbour-compliance.yml`, job `static-checks`) with
`scripts/check_harbour_compliance.py`, regression-tested by
`tests/compliance_test.py`:

1. **QML imports** must be on `allowed_qmlimports.conf`.
2. **Runtime `Requires:`** must be on `allowed_requires.conf`
   (comma-separated values, version constraints and `qml(Module)`
   capabilities included; conf glob patterns are honored).
3. **Installed files** may only land in Harbour-allowed locations:
   `/usr/bin/<app>`, `/usr/share/<app>`, `share/applications/<app>.desktop`
   and `share/icons/hicolor/...`. Anything else — e.g.
   `/usr/share/lipstick/eventswidgets/` — is rejected by the validator.
4. **Sailjail sandbox**: the app may only write inside its whitelisted
   directories, which is why settings persist at
   `~/.config/fi.zesseth/sahkonseuranta/settings.ini`.
5. **No background execution**: a Store app has no service, daemon or
   home-screen plugin. Its process exists only while the user has
   launched it, and this app additionally pauses auto-refresh while the
   application is inactive so a suspended phone is not woken up for
   fetches (`src/main.cpp`, `applicationStateChanged`).

## Case study: level-change notifications (issue #51)

The notification feature shows how these constraints shape a feature.

**Chosen implementation (ships in the Store RPM):**
`Nemo.Notifications 1.0` — an allowed QML import, with the allowed
`Requires: nemo-qml-plugin-notifications-qt5`. A system notification is
published when the price level (Halpa / Keskitaso / Kallis) changes,
gated by the `notificationsEnabled` setting (default off).

**Rejected alternative:** an Events View home-screen widget. Lipstick
loads third-party widgets only from `/usr/share/lipstick/eventswidgets/`,
which the Harbour validator rejects ("Installation not allowed in this
location"). The companion-RPM workaround was removed in PR #45 and the
widget feature itself in PR #30 — the Store target is not circumvented.

**Resulting behavior (foreground-only alerts):**

- The level baseline (`lastNotifiedLevel`) is kept in memory. The
  **first fetch after every app start only sets the baseline** and never
  notifies — opening the app does not spam notifications.
- While the app is **open and active**, fetches run on the quarter-hour
  boundaries and a real level change publishes a notification.
  Editing the price thresholds in Settings does **not** notify — a
  configuration change is not a market event, so it only re-baselines
  the level silently (same for a 15 min <-> 1 h resolution switch).
- While the app is **minimized or the phone is locked**, auto-refresh is
  paused, so nothing is fetched or checked. On the next activation the
  app fetches immediately and publishes **at most one** catch-up
  notification if the level differs from the baseline; changes that
  reverted while inactive are missed.
- While the app is **completely closed**, level changes are not observed
  at all; the next start simply establishes a fresh baseline.
- Notifications are only published when the ongoing price interval is
  present in the fetched data (`nowIndex >= 0`), and switching
  15 min <-> 1 h resolution re-baselines silently instead of notifying.
  Negative prices are valid input and simply fall into the cheap level.

In short: the notifications are **foreground-only alerts**. Background
or lock-screen alerts would require a mechanism the Store does not
allow, so they are explicitly out of scope rather than implemented via
a non-Store channel.

## Developer test hooks

Two env-var hooks exist purely for development testing (documented in
TESTING.md): `SAHKONSEURANTA_TEST_BOTTOM_INSET` (simulates the phone's
bottom gesture area in the emulator) and `SAHKONSEURANTA_TEST_NOTIFY=1`
(publishes one clearly marked TEST notification after the first fetch,
so the notification pipeline can be tested without waiting for a real
level change). Both are read only when explicitly set in the launch
environment — a normal launch from the app grid or a Store install
never has them set — so they cannot activate in production use. They
add no permissions, files or background behavior to the Store RPM.
