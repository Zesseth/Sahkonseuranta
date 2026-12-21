#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Static Jolla Store (Harbour) compliance check.

Verifies against the OFFICIAL sdk-harbour-rpmvalidator config files that:
  1. every QML import used under qml/ is on the allowed_qmlimports list
  2. every runtime Requires in rpm/*.spec / rpm/*.yaml is on the
     allowed_requires list (comma-separated values, version constraints
     and qml(Module) capabilities handled; conf patterns such as
     "libz.so.1(*)" are matched with validator-style glob semantics)
  3. no files are installed outside the Harbour-allowed locations
     (/usr/bin/<name>, /usr/share/<name>, .desktop, hicolor icons) -- this
     is the guard that keeps the /usr/share/lipstick/eventswidgets/
     mistake from recurring. All DESTINATION arguments of every install()
     are checked, paths are normalized (.. cannot escape), install(FILES)
     basenames are validated per destination, and %files entries have
     known RPM macros expanded before the prefix check.

Usage: check_harbour_compliance.py [validator-repo-dir]
Without an argument the configs are fetched from GitHub master.
"""
import os
import posixpath
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = "harbour-sahkonseuranta"

QML_CONF_URL = ("https://raw.githubusercontent.com/sailfishos/"
                "sdk-harbour-rpmvalidator/master/allowed_qmlimports.conf")
REQ_CONF_URL = ("https://raw.githubusercontent.com/sailfishos/"
                "sdk-harbour-rpmvalidator/master/allowed_requires.conf")


def load_conf(path, url):
    if path and os.path.isfile(path):
        with open(path) as f:
            lines = f.read().splitlines()
    else:
        try:
            out = subprocess.run(["curl", "-fsSL", url],
                                 capture_output=True, text=True, check=True)
            lines = out.stdout.splitlines()
        except Exception as e:
            print(f"FAIL: could not load {os.path.basename(path) or url}: {e}")
            sys.exit(1)
    return {ln.strip() for ln in lines
            if ln.strip() and not ln.lstrip().startswith("#")}


def _translate_glob(pat):
    """Translate one bash-extglob pattern body to regex source (no
    anchors). Supports the constructs used by the official validator
    confs: plain globs (* ? [...]), literal parentheses (libz.so.1(*)
    means literal '(' any ')' — NOT an extglob group), and the extglob
    operators *(...), +(...), ?(...), @(...) and !(...), including
    negated groups inside literal parens such as
    libc.so.6(!(GLIBC_PRIVATE))."""
    out = []
    i = 0
    while i < len(pat):
        c = pat[i]
        if c in "*+?@!" and i + 1 < len(pat) and pat[i + 1] == "(":
            # extglob operator group: find the matching close paren
            depth = 1
            j = i + 2
            while j < len(pat) and depth:
                if pat[j] == "(":
                    depth += 1
                elif pat[j] == ")":
                    depth -= 1
                j += 1
            inner = pat[i + 2:j - 1]
            nxt = pat[j] if j < len(pat) else ""
            if c == "@":
                alts = inner.split("|")
                out.append("(?:" + "|".join(_translate_glob(a) for a in alts) + ")")
            elif c == "*":
                out.append("(?:" + _translate_glob(inner) + ")*")
            elif c == "+":
                out.append("(?:" + _translate_glob(inner) + ")+")
            elif c == "?":
                out.append("(?:" + _translate_glob(inner) + ")?")
            else:  # c == "!": negated group
                inner_re = _translate_glob(inner)
                if nxt == ")":
                    # official conf shape: name(!(X)) — assert X followed
                    # by the literal closing paren does not appear here,
                    # then consume the group content up to that paren
                    out.append("(?!" + inner_re + "\\))[^)]*")
                else:
                    out.append("(?!" + inner_re + "$).*")
            i = j
        elif c == "*":
            out.append(".*")
            i += 1
        elif c == "?":
            out.append(".")
            i += 1
        elif c == "[":
            j = pat.find("]", i)
            if j == -1:
                out.append(re.escape(c))
                i += 1
            else:
                out.append(pat[i:j + 1])
                i = j + 1
        else:
            # includes literal ( and ) when not an extglob operator
            out.append(re.escape(c))
            i += 1
    return "".join(out)


def glob_to_regex(pattern):
    """Compile a validator conf pattern with bash extglob semantics
    (re-review fix: the previous subset accepted libz.so.1-unapproved
    and rejected valid libc.so.6(GLIBC_2.34))."""
    return re.compile("^" + _translate_glob(pattern) + "$")


def make_matcher(allowed):
    regexes = [glob_to_regex(p) for p in sorted(allowed)]

    def matches(value):
        return any(r.match(value) for r in regexes)
    return matches


def iter_install_blocks(cmake):
    """Yield the argument text of every install(...) block (balanced
    parens), so multi-DESTINATION commands are fully covered."""
    for m in re.finditer(r"install\s*\(", cmake):
        depth = 1
        i = m.end()
        while i < len(cmake) and depth:
            if cmake[i] == "(":
                depth += 1
            elif cmake[i] == ")":
                depth -= 1
            i += 1
        yield cmake[m.end():i - 1]


MACROS = {
    "%{_bindir}": "/usr/bin",
    "%{_datadir}": "/usr/share",
    "%{name}": APP,
}


def expand_files_entry(line):
    """Expand known RPM macros and strip %attr/%dir directives.
    Returns (path_or_None, dynamic_bool)."""
    line = re.sub(r"^%attr\([^)]*\)\s*", "", line)
    line = re.sub(r"^%dir\s+", "", line)
    if line.startswith("%defattr"):
        return None, False
    for _ in range(5):  # macros can nest (%{_datadir}/%{name})
        new = line
        for macro, value in MACROS.items():
            new = new.replace(macro, value)
        if new == line:
            break
        line = new
    if "%" in line:
        return None, True  # unknown/dynamic macro: caller logs and skips
    return line, False


def main():
    validator_dir = sys.argv[1] if len(sys.argv) > 1 else None
    if validator_dir:
        qml_allowed = load_conf(os.path.join(validator_dir,
                                             "allowed_qmlimports.conf"), QML_CONF_URL)
        req_allowed = load_conf(os.path.join(validator_dir,
                                             "allowed_requires.conf"), REQ_CONF_URL)
    else:
        qml_allowed = load_conf("", QML_CONF_URL)
        req_allowed = load_conf("", REQ_CONF_URL)
    qml_match = make_matcher(qml_allowed)
    req_match = make_matcher(req_allowed)

    failures = []

    def fail(msg):
        print(f"FAIL: {msg}")
        failures.append(msg)

    # --- 1. QML imports -----------------------------------------------------
    print("== QML imports vs allowed_qmlimports.conf ==")
    used = set()
    for dirpath, _dirs, files in os.walk(os.path.join(ROOT, "qml")):
        for fn in files:
            if not fn.endswith(".qml"):
                continue
            with open(os.path.join(dirpath, fn)) as f:
                for line in f:
                    m = re.match(r"\s*import\s+(\S+)(?:\s+(\S+))?", line)
                    if m:
                        used.add(f"{m.group(1)} {m.group(2) or ''}".strip())
    for imp in sorted(used):
        if imp.startswith('"'):  # local directory import
            continue
        if qml_match(imp):
            print(f"ok:   {imp}")
        else:
            fail(f"QML import not allowed by Harbour: {imp}")

    # --- 2. Runtime Requires -------------------------------------------------
    print("== Requires vs allowed_requires.conf ==")
    reqs = []
    spec = open(os.path.join(ROOT, "rpm", f"{APP}.spec")).read()
    for m in re.finditer(r"^Requires:\s*(.+)$", spec, re.M):
        # comma-separated values are separate requirements
        reqs.extend(p.strip() for p in m.group(1).split(",") if p.strip())
    try:
        import yaml
        y = yaml.safe_load(open(os.path.join(ROOT, "rpm", f"{APP}.yaml")))
        for r in y.get("Requires", []) or []:
            reqs.extend(p.strip() for p in str(r).split(",") if p.strip())
    except ImportError:
        print("WARN: pyyaml not available, yaml Requires not checked")
    for req in sorted(set(reqs)):
        if req.startswith("qml(") and req.endswith(")"):
            # module capability, e.g. qml(Sailfish.WebView) -- matched
            # against the qml(...) entries of allowed_requires.conf
            ok = req_match(req)
        else:
            name = req.split()[0]  # strip version constraint (>= x.y)
            ok = req_match(name)
        if ok:
            print(f"ok:   {req}")
        else:
            fail(f"Requires not on Harbour allowed list: {req}")

    # --- 3. Install paths ----------------------------------------------------
    print("== install paths ==")
    cmake = open(os.path.join(ROOT, "CMakeLists.txt")).read()
    for block in iter_install_blocks(cmake):
        kind = block.strip().split(None, 1)[0] if block.strip() else ""
        dests = re.findall(r"DESTINATION\s+([^\s)]+)", block)
        if not dests:
            continue
        # basenames of install(FILES ...) arguments (before first DESTINATION)
        basenames = []
        if kind == "FILES":
            args = block.strip()[len("FILES"):]
            args = args.split("DESTINATION")[0]
            basenames = [os.path.basename(a) for a in args.split()
                         if a and not a.startswith("#")]
        for dest in dests:
            norm = posixpath.normpath(dest)
            if norm != dest:
                print(f"note: DESTINATION normalized {dest} -> {norm}")
            if norm == "bin" and kind == "TARGETS":
                print(f"ok:   DESTINATION {dest}")
                continue
            if norm == f"share/{APP}":
                print(f"ok:   DESTINATION {dest}")
                continue
            if norm == "share/applications":
                bad = [b for b in basenames if b != f"{APP}.desktop"]
                if bad:
                    fail(f"non-app desktop file(s) into share/applications: "
                         f"{bad} (from {dest})")
                else:
                    print(f"ok:   DESTINATION {dest}")
                continue
            if re.fullmatch(r"share/icons/hicolor/\d+x\d+/apps", norm):
                bad = [b for b in basenames if b != f"{APP}.png"]
                if bad:
                    fail(f"non-app icon file(s) into {norm}: {bad}")
                else:
                    print(f"ok:   DESTINATION {dest}")
                continue
            fail(f"CMake DESTINATION outside allowed locations: {dest}"
                 + (f" (normalized: {norm})" if norm != dest else ""))

    files_sec = spec.split("%files", 1)[1] if "%files" in spec else ""
    files_sec = files_sec.split("%changelog", 1)[0]  # stop at changelog
    allowed_abs = (f"/usr/bin/{APP}", f"/usr/share/{APP}",
                   f"/usr/share/applications/{APP}.desktop",
                   "/usr/share/icons/hicolor/")
    for line in files_sec.splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        path, dynamic = expand_files_entry(line)
        if path is None and not dynamic:
            continue  # %defattr and similar directives
        if dynamic:
            print(f"WARN: %files entry with unknown macro skipped: {line}")
            continue
        norm = posixpath.normpath(path)
        if norm.startswith(allowed_abs):
            print(f"ok:   %files {line}")
        else:
            fail(f"%files entry outside allowed locations: {line}"
                 + (f" (expanded: {norm})" if norm != line else ""))

    if failures:
        print("RESULT: HARBOUR COMPLIANCE CHECK FAILED")
        sys.exit(1)
    print("RESULT: all static Harbour compliance checks passed")


if __name__ == "__main__":
    main()
