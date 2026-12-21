#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Regression tests for scripts/check_harbour_compliance.py.

Builds a temporary copy of the project (qml/, rpm/, CMakeLists.txt,
scripts/) and runs the checker against it with local validator confs.
Each fixture mutates the copy and asserts the expected result, covering
the review hardening items: comma-separated Requires, qml(Module)
capabilities, glob patterns, every DESTINATION, install(FILES)
basenames, .. normalization and %files macro expansion.

Usage: python3 tests/compliance_test.py [validator-conf-dir]
The conf dir must contain allowed_qmlimports.conf and
allowed_requires.conf; without an argument they are downloaded once.
"""
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = "harbour-sahkonseuranta"
CONF_URLS = {
    "allowed_qmlimports.conf": ("https://raw.githubusercontent.com/sailfishos/"
                                "sdk-harbour-rpmvalidator/master/allowed_qmlimports.conf"),
    "allowed_requires.conf": ("https://raw.githubusercontent.com/sailfishos/"
                              "sdk-harbour-rpmvalidator/master/allowed_requires.conf"),
}

g_checks = 0
g_failures = 0


def check(ok, what):
    global g_checks, g_failures
    g_checks += 1
    if ok:
        print(f"ok  : {what}")
    else:
        g_failures += 1
        print(f"FAIL: {what}")


def ensure_confs(dest):
    os.makedirs(dest, exist_ok=True)
    for name, url in CONF_URLS.items():
        path = os.path.join(dest, name)
        if not os.path.isfile(path):
            subprocess.run(["curl", "-fsSL", url, "-o", path], check=True)
    return dest


def make_project(base):
    proj = os.path.join(base, "proj")
    os.makedirs(proj)
    for d in ("qml", "rpm"):
        shutil.copytree(os.path.join(ROOT, d), os.path.join(proj, d))
    shutil.copy(os.path.join(ROOT, "CMakeLists.txt"), proj)
    os.makedirs(os.path.join(proj, "scripts"))
    shutil.copy(os.path.join(ROOT, "scripts", "check_harbour_compliance.py"),
                os.path.join(proj, "scripts"))
    return proj


def run_checker(proj, confdir):
    return subprocess.run(
        [sys.executable, os.path.join(proj, "scripts",
                                      "check_harbour_compliance.py"), confdir],
        capture_output=True, text=True)


def expect(proj, confdir, want_fail, what, needle=None):
    r = run_checker(proj, confdir)
    if want_fail:
        ok = r.returncode != 0 and (needle is None or needle in r.stdout)
        check(ok, what + f" (rc={r.returncode})")
        if not ok:
            print(r.stdout[-800:])
    else:
        ok = r.returncode == 0
        check(ok, what + f" (rc={r.returncode})")
        if not ok:
            print(r.stdout[-800:])


def edit(path, old, new):
    with open(path) as f:
        text = f.read()
    assert old in text, f"fixture anchor not found in {path}: {old[:60]}"
    with open(path, "w") as f:
        f.write(text.replace(old, new, 1))


def main():
    confdir = sys.argv[1] if len(sys.argv) > 1 else None
    tmp = tempfile.mkdtemp(prefix="compliance-test-")
    if confdir is None:
        confdir = ensure_confs(os.path.join(tmp, "confs"))
    proj = make_project(tmp)
    spec = os.path.join(proj, "rpm", f"{APP}.spec")
    cmake = os.path.join(proj, "CMakeLists.txt")

    # 1. baseline project must pass
    expect(proj, confdir, False, "baseline project passes")

    # 2. comma-separated Requires: every package is validated
    edit(spec, "Requires:   sailfishsilica-qt5 >= 0.10.9",
         "Requires:   sailfishsilica-qt5 >= 0.10.9, totally-evil-package")
    expect(proj, confdir, True, "comma-separated Requires validates every package",
           "totally-evil-package")
    edit(spec, "sailfishsilica-qt5 >= 0.10.9, totally-evil-package",
         "sailfishsilica-qt5 >= 0.10.9")

    # 3. qml(Module) capability: allowed one passes, unknown one fails
    edit(spec, "Requires:   sailfishsilica-qt5 >= 0.10.9",
         "Requires:   sailfishsilica-qt5 >= 0.10.9\nRequires:       qml(Sailfish.WebView)")
    expect(proj, confdir, False, "allowed qml(Module) capability passes")
    edit(spec, "Requires:       qml(Sailfish.WebView)",
         "Requires:       qml(Totally.Evil.Module)")
    expect(proj, confdir, True, "unknown qml(Module) capability fails",
           "qml(Totally.Evil.Module)")
    edit(spec, "\nRequires:       qml(Totally.Evil.Module)", "")

    # 4. validator extglob semantics (re-review fix): libz.so.1(*) needs
    #    literal parens; libc.so.6(!(GLIBC_PRIVATE)) is a negated group
    edit(spec, "Requires:   sailfishsilica-qt5 >= 0.10.9",
         "Requires:   sailfishsilica-qt5 >= 0.10.9\nRequires:       libz.so.1")
    expect(proj, confdir, True, "bare libz.so.1 fails: (*) requires literal parens",
           "libz.so.1")
    edit(spec, "\nRequires:       libz.so.1", "")
    edit(spec, "Requires:   sailfishsilica-qt5 >= 0.10.9",
         "Requires:   sailfishsilica-qt5 >= 0.10.9\nRequires:       libz.so.1(GLIBC_2.31)")
    expect(proj, confdir, False, "libz.so.1(GLIBC_2.31) matches libz.so.1(*)")
    edit(spec, "\nRequires:       libz.so.1(GLIBC_2.31)", "")
    edit(spec, "Requires:   sailfishsilica-qt5 >= 0.10.9",
         "Requires:   sailfishsilica-qt5 >= 0.10.9\nRequires:       libz.so.1-unapproved")
    expect(proj, confdir, True, "libz.so.1-unapproved is rejected (no literal parens)",
           "libz.so.1-unapproved")
    edit(spec, "\nRequires:       libz.so.1-unapproved", "")
    edit(spec, "Requires:   sailfishsilica-qt5 >= 0.10.9",
         "Requires:   sailfishsilica-qt5 >= 0.10.9\nRequires:       libc.so.6(GLIBC_2.34)")
    expect(proj, confdir, False, "libc.so.6(GLIBC_2.34) passes the negated group")
    edit(spec, "\nRequires:       libc.so.6(GLIBC_2.34)", "")
    edit(spec, "Requires:   sailfishsilica-qt5 >= 0.10.9",
         "Requires:   sailfishsilica-qt5 >= 0.10.9\nRequires:       libc.so.6(GLIBC_PRIVATE)")
    expect(proj, confdir, True, "libc.so.6(GLIBC_PRIVATE) is rejected by !(GLIBC_PRIVATE)",
           "GLIBC_PRIVATE")
    edit(spec, "\nRequires:       libc.so.6(GLIBC_PRIVATE)", "")

    # 5. every DESTINATION of an install() is checked, not just the first
    edit(cmake, "install(TARGETS harbour-sahkonseuranta DESTINATION bin)",
         "install(TARGETS harbour-sahkonseuranta\n"
         "    RUNTIME DESTINATION bin\n"
         "    LIBRARY DESTINATION lib)")
    expect(proj, confdir, True, "second DESTINATION (lib) is caught", "DESTINATION")
    edit(cmake, "install(TARGETS harbour-sahkonseuranta\n"
                "    RUNTIME DESTINATION bin\n"
                "    LIBRARY DESTINATION lib)",
         "install(TARGETS harbour-sahkonseuranta DESTINATION bin)")

    # 6. install(FILES) basenames are validated per destination
    edit(cmake, "install(FILES harbour-sahkonseuranta.desktop DESTINATION share/applications)",
         "install(FILES evil.desktop DESTINATION share/applications)")
    expect(proj, confdir, True, "foreign .desktop basename rejected",
           "evil.desktop")
    edit(cmake, "install(FILES evil.desktop DESTINATION share/applications)",
         "install(FILES harbour-sahkonseuranta.desktop DESTINATION share/applications)")
    edit(cmake, "DESTINATION share/icons/hicolor/86x86/apps)",
         "DESTINATION share/icons/hicolor/86x86/apps)\n"
         "install(FILES icons/86x86/evil.png DESTINATION share/icons/hicolor/86x86/apps)")
    expect(proj, confdir, True, "foreign icon basename rejected", "evil.png")
    edit(cmake, "\ninstall(FILES icons/86x86/evil.png DESTINATION share/icons/hicolor/86x86/apps)", "")

    # 7. .. cannot escape the allowed prefixes
    edit(cmake, "install(FILES LICENSE DESTINATION share/harbour-sahkonseuranta)",
         "install(FILES LICENSE DESTINATION share/icons/../lipstick/eventswidgets)")
    expect(proj, confdir, True, ".. path escape rejected", "lipstick")
    edit(cmake, "install(FILES LICENSE DESTINATION share/icons/../lipstick/eventswidgets)",
         "install(FILES LICENSE DESTINATION share/harbour-sahkonseuranta)")

    # 8. %files entries: known macros expanded, forbidden paths caught
    edit(spec, "%{_datadir}/icons/hicolor/*/apps/%{name}.png",
         "%{_datadir}/icons/hicolor/*/apps/%{name}.png\n"
         "%{_datadir}/lipstick/eventswidgets/evil.json")
    expect(proj, confdir, True, "%files lipstick path caught after macro expansion",
           "lipstick")
    edit(spec, "\n%{_datadir}/lipstick/eventswidgets/evil.json", "")

    # 9. unknown macros are skipped with a warning, not silently (partial)
    edit(spec, "%{_datadir}/icons/hicolor/*/apps/%{name}.png",
         "%{_datadir}/icons/hicolor/*/apps/%{name}.png\n%{dynamic}/something")
    r = run_checker(proj, confdir)
    check(r.returncode == 0 and "WARN" in r.stdout and "dynamic" in r.stdout,
          f"unknown %files macro warns and skips (rc={r.returncode})")
    edit(spec, "\n%{dynamic}/something", "")

    # 10. baseline still passes after all fixtures are reverted
    expect(proj, confdir, False, "baseline passes again after fixtures")

    shutil.rmtree(tmp, ignore_errors=True)
    print(f"\n{g_checks} checks, {g_failures} failures")
    return 0 if g_failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
