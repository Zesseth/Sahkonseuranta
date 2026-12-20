# Contributing to Sähkönseuranta

Thanks for your interest in contributing. Sähkönseuranta is a SailfishOS
electricity spot price tracker distributed through Jolla Store (Harbour).
The codebase and documentation are in English; the app UI is in Finnish.

## Issues first

The [issues](https://github.com/Zesseth/Sahkonseuranta/issues) are the
single source of truth for planned work. Check the open issues before
starting; if none fits, open one describing the problem or feature. Link
your pull request to it (`Fixes #47`).

## Development workflow

The project uses trunk-based development: `main` is always buildable and
releasable, and **all changes go to `main` through pull requests** —
including maintainers' own work. Direct pushes, force pushes and branch
deletion on `main` are blocked by branch protection
(`scripts/protect-main.sh`).

1. Fork the repository and create a branch from `main`:
   `git checkout -b fix/short-description origin/main`
2. Make your changes (see style rules below).
3. Run the unit tests locally and, for UI changes, test on a device —
   see [TESTING.md](TESTING.md).
4. Open a pull request against `main` with a description of what and why,
   how you tested it, and a `Fixes #N` link when applicable. Keep PRs
   small and focused.

## Review and merge

Every pull request is reviewed and approved by the maintainer before it is
merged to `main`. The branch protection rule does not require an approving
review count (so a solo maintainer can merge their own PRs), but external
contributions are always reviewed first. CI must be green and all
conversation threads resolved before merging.

## CI

[.github/workflows/ci.yml](.github/workflows/ci.yml) runs the Qt5 unit
tests on every pull request and on `main` (read-only token, so fork PRs
never see secrets). The same tests must pass locally before opening a PR:

```bash
cd tests
qmake settings_test.pro -o Makefile.settings_test && make -f Makefile.settings_test && ./settings_test
qmake tests.pro -o Makefile && make && ./pricefetcher_test
```

The PriceFetcher test fetches live data from the porssisahko.net API and
needs network access. Expected result: `N checks, 0 failures` (see
[TESTING.md](TESTING.md) for the acceptance criteria). The full app build
requires the SailfishOS SDK — see [DEVELOPMENT.md](DEVELOPMENT.md).

## Code style

- C++17 / Qt5, QML for the UI. Match the existing code style.
- Every new source file starts with
  `SPDX-License-Identifier: AGPL-3.0-or-later` (or `/* ... */` in C/C++,
  `# ...` in QML/shell/YAML).
- The app is licensed AGPL-3.0-or-later; contributions are accepted
  under the same license.

## AI usage

The use of AI tools, and the decision whether to use them at all, is left
to each developer. The developer is always responsible for the code they
contribute and for everything that ends up in the project, including
reviewing and verifying any AI-assisted work before it is merged.

## Store listing

User-visible changes that affect the store listing (features, screenshots,
descriptions) should update the materials under [store/](store/) in the same
PR. Harbour submission instructions: [store/harbour-instructions.md](store/harbour-instructions.md).

## Releases

Releases are cut from `main` with semver tags (`vX.Y.Z`) by the maintainer —
see [RELEASE.md](RELEASE.md). Contributors do not create tags.
