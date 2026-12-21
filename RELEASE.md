# Release process — Sähkönseuranta

Releases are cut from `main` using semver tags (`vX.Y.Z`). Pushing a tag
triggers [.github/workflows/release.yml](.github/workflows/release.yml),
which publishes a GitHub Release with `store/03-recent-changes-en.md` as the
release notes. The Jolla Harbour submission is done manually afterwards —
see [store/harbour-instructions.md](store/harbour-instructions.md).

## Version numbers

The version lives in three places and must be bumped in all of them:

- `CMakeLists.txt` — `project(... VERSION X.Y.Z)`
- `rpm/harbour-sahkonseuranta.spec` — `Version:` and `Release:` (reset to `1`)
- `rpm/harbour-sahkonseuranta.yaml` — `Version:` and `Release:` (reset to `1`)

## Steps

1. Make sure `main` is green (CI unit tests pass) and the work for the
   release is merged.
2. **Release preparation** on a short-lived branch `release/vX.Y.Z`, as a
   normal PR to `main`:
   - bump the version in the three files above,
   - replace the contents of `store/03-recent-changes-fi.md` and
     `store/03-recent-changes-en.md` with the new version's changelog
     (the files hold only the latest version, so the whole file can be
     pasted into the Harbour form and used as GitHub Release notes;
     older versions remain in git history),
   - refresh store descriptions (`store/01-description-*.md`) and
     screenshots if the release changes them,
   - check that [store/harbour-instructions.md](store/harbour-instructions.md)
     still matches reality.
3. The maintainer reviews and approves the PR, then it is merged to `main`.
4. **Tag** the merge commit on `main` and push the tag:

   ```bash
   git tag -a vX.Y.Z -m "vX.Y.Z" origin/main
   git push origin vX.Y.Z
   ```

   The `Release` workflow fires on the tag and creates/updates the GitHub
   Release `vX.Y.Z`.
5. **Build the RPMs locally** with the SailfishOS SDK (see
   [DEVELOPMENT.md](DEVELOPMENT.md)): `sfdk build` for the armv7hl and
   aarch64 targets; the RPMs land in `RPMS/`. Optionally attach them to the
   GitHub Release:

   ```bash
   gh release upload vX.Y.Z RPMS/*.rpm
   ```

6. **Submit to Harbour manually** following
   [store/harbour-instructions.md](store/harbour-instructions.md): upload
   the armv7hl and aarch64 RPMs, copy the FI/EN texts from `store/`, submit
   for QA.

## Tag protection

Tags matching `v*` are protected (`scripts/protect-tags.sh`): only admins
can create, move or delete them, so an external contributor cannot cut or
overwrite a release tag.

## Automation note

Steps 2 and 4 are scripted/mechanical and can be delegated to the AI
assistant on request (prepare the release PR, then tag after merge).
Review/approval (step 3) and the Harbour submission (step 6) always stay
with the maintainer.
