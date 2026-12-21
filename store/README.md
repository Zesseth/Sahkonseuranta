# Jolla Store listing materials

This folder holds the materials needed for the Jolla Store (Harbour)
listing. Keeping them in the repository means the listing stays in
sync with the app and can be reviewed like any other change.

**How to fill the Harbour form: see `harbour-instructions.md`** (field by
field, incl. From OS version, binaries, versioning rules, QA message).

Contents (everything the Harbour form needs, in both languages):

- `01-description-fi.md` / `01-description-en.md` - store description, Finnish
  and English (paste into the Harbour submission form)
- `02-summary-fi.md` / `02-summary-en.md` - the short Summary field (<=200
  chars), Finnish and English
- `03-recent-changes-fi.md` / `03-recent-changes-en.md` - the Recent changes
  field for the current version (latest version only; older versions live
  in git history), Finnish and English
- `08-message-to-qa.md` - the Message to QA text for the Harbour form
  (Finnish)
- `icon-172x172.png` - the Store icon for the Harbour form (172x172,
  copy of `icons/172x172/harbour-sahkonseuranta.png`, kept here so all
  form assets live in one place)
- `screenshots/` - only the final, curated store screenshots at
  1080x2400 belong here (raw emulator/device captures stay outside the
  repo, e.g. in the Pictures folder — never commit those). The Harbour
  form requires at least 1080 px width; the emulator's native 720x1600
  capture is upscaled 1.5x with Lanczos and finished with a light
  unsharp mask so text stays crisp). `cover-1080x540.png` is the
  optional Harbour cover image. Capture over SSH with the lipstick screenshot
  API (needs root on the session bus; VirtualBox's own capture is
  only half resolution - do not use it for the store):

  ```
  ssh -p 2223 root@<emulator-ip> \
    "DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/100000/dbus/user_bus_socket \
     dbus-send --session --print-reply --dest=com.jolla.lipstick \
     /org/nemomobile/lipstick/screenshot \
     org.nemomobile.lipstick.saveScreenshot string:/home/defaultuser/Pictures/shot.png"
  ```

  On a real device, use the system screenshot gesture instead

What does **not** belong here:

- **The built RPM** - build artifacts are not committed. At release
  time run `sfdk build` (armv7hl for the device), attach the RPM to
  the matching GitHub Release, and upload that file to Jolla Harbour.
  The GitHub Release is the archive of "what was shipped".

## Release checklist (issue #4)

1. `sfdk check` passes on the armv7hl build
2. At least 2 screenshots in `screenshots/` (main page + settings),
   each at least 1080 px wide
3. Description text finalized in `01-description-fi.md`
4. `Version` in `rpm/harbour-sahkonseuranta.yaml` in sync with the
   description (first store release is 1.0.0); **set `Release: 1`**
   for the store build - the development counter (bumped for every
   emulator install) is not used in store builds and is left behind
5. Upload to Jolla Harbour:
   - description from `01-description-fi.md`
   - screenshots from `screenshots/`
   - category (Utilities), license "AGPL-3.0"
   - privacy policy URL:
     https://github.com/Zesseth/Sahkonseuranta/blob/main/PRIVACY.md
   - contact details (personal, kept outside this repository)
   - the armv7hl RPM (attached to the matching GitHub Release)
