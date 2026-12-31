#!/usr/bin/env python3
# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause
"""Generate sw_registry.md (human view) and sw_registry.spdx.json (SPDX 2.3
projection) from the curated table in sw_registry_data.py.

The curated table is the single source of truth; both generated files are
projections. Usage: gen_sw_registry.py [--check] [--audit] [--selftest] [--strict]
"""
from __future__ import annotations

import hashlib
import json
import os
import re
import sys
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path
from typing import Optional, Tuple
from urllib.parse import quote

EXPECTED_ENTRY_COUNT = 59

# Sanity bound for any extracted version value: versions are short single-line
# tokens, so a longer capture means the rule matched surrounding text (comment,
# changelog body) rather than the version itself. Semver is deliberately NOT
# enforced - vendored trees carry forms like "V10.5.1" or date-based tags.
MAX_VERSION_LEN = 64

ERRORS = 0
WARNINGS = 0


def fail(msg: str) -> None:
    global ERRORS
    ERRORS += 1
    print(f"[error] {msg}", file=sys.stderr)


def warn(msg: str) -> None:
    global WARNINGS
    WARNINGS += 1
    print(f"[warn] {msg}", file=sys.stderr)


def selftest() -> int:
    # filled in per-task; each test is a plain function returning bool
    results = []
    for fn in TESTS:
        try:
            results.append(fn())
        except Exception as exc:
            fail(f"{fn.__name__}: {exc}")
            results.append(False)
    ok = all(results)
    print(f"selftest: {sum(results)}/{len(results)} passed")
    return 0 if ok else 1


TESTS = []


def _test_data_model() -> bool:
    import sw_registry_data as data
    errs = data.validate()
    for e in errs:
        fail(e)
    if len(data.ENTRIES) != EXPECTED_ENTRY_COUNT:
        fail(f"entry count {len(data.ENTRIES)} != expected {EXPECTED_ENTRY_COUNT}")
    return not errs and len(data.ENTRIES) == EXPECTED_ENTRY_COUNT


TESTS.append(_test_data_model)


# ---------------------------------------------------------------------------
# Version extraction: dispatch on the three rule tiers with strict failure
# semantics. Any failure calls fail() (component, absolute path, expected
# shape) and returns None; a wrong or missing version never passes silently.
# ---------------------------------------------------------------------------


def describe(rule) -> str:
    from sw_registry_data import ManualVersion, VersionFileRule

    if isinstance(rule, ManualVersion):
        return "manual curated version"
    if isinstance(rule, VersionFileRule):
        return f"VERSION file ({rule.style})"
    return f"regex {rule.pattern!r} in {rule.file}"


def parse_version_file(text: str, rule) -> "Optional[str]":
    if rule.style == "kconfig":
        # KEY = VALUE lines (cherryusb / SDK root VERSION): join
        # MAJOR.MINOR.PATCHLEVEL[.TWEAK], skipping absent fields.
        fields = {}
        for ln in text.splitlines():
            if "=" in ln:
                key, _, val = ln.partition("=")
                fields[key.strip()] = val.strip()
        parts = [fields[k] for k in ("VERSION_MAJOR", "VERSION_MINOR",
                                     "PATCHLEVEL", "VERSION_TWEAK") if fields.get(k)]
        return ".".join(parts) if parts else None
    for line in text.splitlines():
        line = line.strip()
        if rule.style == "named" and rule.name:
            # "<name>:<token> [annotation]" line; strip a known token prefix.
            # A bare "<name>:" line carries no token and must fall through to
            # the caller's fail() + None path, not crash here.
            if line.startswith(rule.name + ":"):
                tokens = line.split(":", 1)[1].strip().split()
                if not tokens:
                    return None
                tok = tokens[0]
                return tok[len(rule.strip):] if rule.strip and tok.startswith(rule.strip) else tok
        if rule.style == "plain":
            tok = line.split()[0] if line else ""
            if tok and not tok.startswith("#"):
                return tok
    return None


def _valid_version_value(v: str) -> bool:
    return (bool(v)
            and len(v) <= MAX_VERSION_LEN
            and not any(ord(c) < 0x20 or ord(c) == 0x7F for c in v))


def extract_version(entry, sdk_root: "Path") -> "Optional[str]":
    from sw_registry_data import ManualVersion, RegexRule, VersionFileRule

    rule = entry.version
    if isinstance(rule, ManualVersion):
        v = rule.version or None
        if v is None:
            fail(f"{entry.name} [{entry.dir}]: manual version rule has empty version")
            return None
    else:
        path = sdk_root / entry.dir / (getattr(rule, "file", "") or "VERSION")
        abs_path = path.resolve()
        if not path.is_file():
            fail(f"{entry.name} [{entry.dir}]: version source missing: {abs_path} "
                 f"({describe(rule)}) - component moved/renamed? update sw_registry_data.py")
            return None
        text = path.read_text(encoding="utf-8", errors="replace")
        if isinstance(rule, VersionFileRule):
            v = parse_version_file(text, rule)
            if v is None:
                fail(f"{entry.name} [{entry.dir}]: cannot parse {abs_path} as {rule.style} "
                     f"VERSION file - upstream format changed? update sw_registry_data.py")
                return None
        elif isinstance(rule, RegexRule):
            m = re.search(rule.pattern, text)
            if not m:
                fail(f"{entry.name} [{entry.dir}]: no version match in {abs_path}: expected "
                     f"{rule.expect!r} - upstream format changed? update sw_registry_data.py")
                return None
            v = rule.join.join(m.group(int(g)) for g in rule.order)
        else:
            fail(f"{entry.name} [{entry.dir}]: unknown version rule type {type(rule).__name__}")
            return None
    if not _valid_version_value(v):
        fail(f"{entry.name} [{entry.dir}]: extracted version {v!r} fails sanity check "
             f"(non-empty, <= {MAX_VERSION_LEN} chars, no control characters)")
        return None
    return v


def _test_extract_version() -> bool:
    import pathlib
    import tempfile

    import sw_registry_data as d

    ok = True
    with tempfile.TemporaryDirectory() as td:
        root = pathlib.Path(td)
        comp = root / "middleware/x"
        (comp / "src").mkdir(parents=True)
        (comp / "src" / "v.h").write_text(
            "#define V_MAJOR 3\n#define V_MINOR 2\n#define V_PATCH 1\n"
        )
        good = d.Entry(
            dir="middleware/x", name="x", originator="o",
            upstream="https://example.com/x",
            license_spdx="MIT", license_location="file", license_file="LICENSE",
            version=d.RegexRule(
                file="src/v.h",
                pattern=r"V_MAJOR (\d+)\n#define V_MINOR (\d+)\n#define V_PATCH (\d+)",
                order=("1", "2", "3"), expect="V_MAJOR 3...",
            ),
        )
        v = extract_version(good, root)
        if v != "3.2.1":
            fail(f"extract good: got {v!r}")
            ok = False
        (comp / "VERSION").write_text("x-comp:V2.0.0 (src)\n")
        named = d.Entry(
            dir="middleware/x", name="x", originator="o",
            upstream="https://example.com/x",
            license_spdx="MIT", license_location="file", license_file="LICENSE",
            version=d.VersionFileRule(style="named", name="x-comp", strip="V"),
        )
        v = extract_version(named, root)
        if v != "2.0.0":
            fail(f"extract named+strip: got {v!r}")
            ok = False
        # failure semantics: missing file / no match must call fail() and return None
        before = ERRORS
        bad = d.Entry(
            dir="middleware/x", name="x", originator="o",
            upstream="https://example.com/x",
            license_spdx="MIT", license_location="file", license_file="LICENSE",
            version=d.RegexRule(
                file="src/absent.h", pattern=r"X (\d+)", order=("1",), expect="X <n>",
            ),
        )
        if extract_version(bad, root) is not None or ERRORS == before:
            fail("missing file must fail() + None")
            ok = False
        # regression: file present but pattern does not match must also take
        # the fail() + None path (not return stale/empty text as a version)
        (comp / "src" / "nomatch.h").write_text("// no version macro here\n")
        before = ERRORS
        nomatch = d.Entry(
            dir="middleware/x", name="x", originator="o",
            upstream="https://example.com/x",
            license_spdx="MIT", license_location="file", license_file="LICENSE",
            version=d.RegexRule(
                file="src/nomatch.h", pattern=r"X (\d+)", order=("1",), expect="X <n>",
            ),
        )
        if extract_version(nomatch, root) is not None or ERRORS == before:
            fail("no regex match must fail() + None")
            ok = False
        # regression: named-style line matching "<name>:" with no token after
        # the colon must return None (feed into fail() + None), not crash
        (comp / "EMPTY").write_text("x-comp:\n")
        before = ERRORS
        empty = d.Entry(
            dir="middleware/x", name="x", originator="o",
            upstream="https://example.com/x",
            license_spdx="MIT", license_location="file", license_file="LICENSE",
            version=d.VersionFileRule(style="named", name="x-comp", file="EMPTY"),
        )
        if extract_version(empty, root) is not None or ERRORS == before:
            fail("named line without token must fail() + None")
            ok = False
        before = ERRORS
        manual = d.Entry(
            dir="middleware/x", name="x", originator="o",
            upstream="https://example.com/x",
            license_spdx="MIT", license_location="file", license_file="LICENSE",
            version=d.ManualVersion(version="", reason="test"),
        )
        if extract_version(manual, root) is not None or ERRORS == before:
            fail("empty manual version must fail() + None")
            ok = False
    return ok


TESTS.append(_test_extract_version)


# ---------------------------------------------------------------------------
# License evidence verification, tiered by evidence location. A missing
# license file breaks the evidence chain (hard error). A keyword miss inside
# a present file is only a warning: with stdlib-only tooling this is a coarse
# substring probe, not a text-level license comparison.
# ---------------------------------------------------------------------------

# Lowercase substrings expected in the license text per well-known short SPDX
# ID. IDs absent from this table (LicenseRef-*, AND/OR expressions, unknown
# IDs) are not probed - the probe is a tripwire, not a license matcher.
# Besides the license name, each entry lists a signature phrase from the
# canonical text: BSD and Zlib texts never name themselves, so the name-only
# probe would false-negative on every well-formed copy.
LICENSE_KEYWORDS = {
    "Apache-2.0": ("apache",),
    "MIT": ("mit license", "permission is hereby granted"),
    "BSD-2-Clause": ("bsd", "redistribution and use in source and binary forms"),
    "BSD-3-Clause": ("bsd", "redistribution and use in source and binary forms"),
    "Zlib": ("zlib", "as-is"),
    "ISC": ("isc",),
    "CC0-1.0": ("creative commons", "cc0"),
    "GPL-2.0-or-later": ("gpl",),
}


def _keyword_probe(spdx: str):
    """Keywords to probe for this SPDX value, or None when probing does not apply."""
    if spdx.startswith("LicenseRef-") or " AND " in spdx or " OR " in spdx:
        return None
    return LICENSE_KEYWORDS.get(spdx)


def verify_license(entry, sdk_root: "Path") -> bool:
    """Check the license evidence chain; True when it holds.

    location "file": missing file is a hard error; keyword miss is a warning.
    location "header": license terms were evidenced at curation time.
    location "override": curated ruling is recorded in notes (load-validated).
    """
    if entry.license_location != "file":
        return True
    path = sdk_root / entry.dir / entry.license_file
    if not path.is_file():
        fail(f"{entry.name} [{entry.dir}]: license file missing: {path.resolve()} "
             f"- component moved/renamed? update sw_registry_data.py")
        return False
    keywords = _keyword_probe(entry.license_spdx)
    if keywords is not None:
        text = path.read_text(encoding="utf-8", errors="replace").lower()
        if not any(k in text for k in keywords):
            warn(f"{entry.name} [{entry.dir}]: no {entry.license_spdx} keyword "
                 f"({', '.join(keywords)}) found in {path.resolve()} - "
                 f"manual review advised")
    return True


# ---------------------------------------------------------------------------
# Markdown rendering. All cell escaping and URL wrapping lives in this one
# function family; the table layout is fixed at six columns.
# ---------------------------------------------------------------------------

MD_TABLE_HEADER = ("| Component | Version | License | Originator | Upstream "
                   "| Path in SDK |")
MD_TABLE_RULE = "|---|---|---|---|---|---|"

# Mirror of the curated table's default modified value: entries carrying it
# need no per-entry note in the md view, only the blanket prologue statement.
# Must stay in sync with the Entry.modified default in sw_registry_data.py.
DEFAULT_MODIFIED = "vendored, may contain adaptations"

REGISTRY_PROLOGUE = """\
# Software Registry (Third-Party Components)

This registry lists the third-party software shipped in this SDK for
downstream CRA (Regulation (EU) 2024/2847) due diligence. It is a
transparency listing, not a legal SBOM attestation; the machine-readable
SPDX 2.3 projection is `sw_registry.spdx.json`.

Only code that ships in end-product firmware is listed; build tooling
is not. HPMicro-authored code is covered by the SDK release version,
not per-component entries. Components with an independent upstream
identity (repo, release history, or CVE record) get their own entry;
single-file derivations fold into their host. All entries are vendored
and may contain HPMicro adaptations unless noted below.

CRA applicability: the SDK is free of charge and not monetized as such,
so under Recital 18 it is not placed on the market as a product. That
assessment must be revisited if the SDK ever becomes monetized or tied
to chargeable support beyond cost recovery.
"""


def render_cell(text: str) -> str:
    return text.replace("|", r"\|")


def _render_upstream(upstream: str) -> str:
    if upstream == "NOASSERTION":
        return upstream
    return f"<{upstream}>"


def render_md(entries, versions, sdk_version: str) -> str:
    """Render the registry as markdown: prologue, then an exceptions line
    when any entry carries a modified status beyond the default vendored
    copy, then one sorted 6-column table row per entry (Component codepoint
    order)."""
    lines = [
        REGISTRY_PROLOGUE,
        f"Contents correspond to SDK version {sdk_version}.",
    ]
    exceptions = sorted(
        ((e.name, e.modified) for e in entries if e.modified != DEFAULT_MODIFIED),
        key=lambda pair: pair[0],
    )
    if exceptions:
        lines.append("")
        lines.append("Exceptions: "
                     + "; ".join(f"{name} — {status}"
                                 for name, status in exceptions)
                     + ".")
    lines.extend([
        "",
        MD_TABLE_HEADER,
        MD_TABLE_RULE,
    ])
    for e in sorted(entries, key=lambda e: e.name):
        cells = (
            render_cell(e.name),
            render_cell(versions.get(e.dir) or "NOASSERTION"),
            render_cell(e.license_spdx),
            render_cell(e.originator),
            render_cell(_render_upstream(e.upstream)),
            render_cell(e.dir),
        )
        lines.append("| " + " | ".join(cells) + " |")
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------------------
# Default mode: extract versions + verify licenses for every entry, then write
# sw_registry.md at the repo root. Any hard error aborts before writing so a
# broken registry is never emitted.
# ---------------------------------------------------------------------------

REPO_ROOT = Path(__file__).resolve().parent.parent
OUTPUT_NAME = "sw_registry.md"
SDK_VERSION_FIELDS = ("VERSION_MAJOR", "VERSION_MINOR", "PATCHLEVEL")


def read_sdk_version(sdk_root: "Path") -> "Optional[str]":
    path = sdk_root / "VERSION"
    if not path.is_file():
        fail(f"SDK root VERSION file missing: {path.resolve()}")
        return None
    fields = {}
    for ln in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if "=" in ln:
            key, _, val = ln.partition("=")
            fields[key.strip()] = val.strip()
    missing = [k for k in SDK_VERSION_FIELDS if not fields.get(k)]
    if missing:
        fail(f"{path.resolve()}: missing kconfig version fields: {', '.join(missing)}")
        return None
    return ".".join(fields[k] for k in SDK_VERSION_FIELDS)


def _build_outputs(sdk_root: "Path", entries) -> "Optional[Tuple[str, str, str, dict]]":
    """Run the full pipeline in memory; (md text, spdx text, sdk version, spdx
    doc), or None when any curation check failed. Shared by generate (writes
    the texts) and check (compares them against the tracked copies). Error
    accounting is relative to the caller's baseline, for the same selftest
    reason as in build_spdx."""
    base_errors = ERRORS
    sdk_version = read_sdk_version(sdk_root)
    if sdk_version is None:
        return None
    versions = {}
    for entry in entries:
        v = extract_version(entry, sdk_root)
        if v is not None:
            versions[entry.dir] = v
        verify_license(entry, sdk_root)
    if ERRORS > base_errors:
        return None
    doc = build_spdx(entries, versions, sdk_root, sdk_version)
    if doc is None:
        return None
    return render_md(entries, versions, sdk_version), _dump_spdx(doc), sdk_version, doc


def cmd_generate(sdk_root: "Path") -> int:
    from sw_registry_data import ENTRIES

    outputs = _build_outputs(sdk_root, ENTRIES)
    if outputs is None:
        print(f"generate: aborted with {ERRORS} error(s), neither "
              f"{OUTPUT_NAME} nor {SPDX_OUTPUT_NAME} written", file=sys.stderr)
        return 1
    md_text, spdx_text, sdk_version, doc = outputs
    out = sdk_root / OUTPUT_NAME
    with out.open("w", encoding="utf-8", newline="\n") as fh:
        fh.write(md_text)
    spdx_out = sdk_root / SPDX_OUTPUT_NAME
    with spdx_out.open("w", encoding="utf-8", newline="\n") as fh:
        fh.write(spdx_text)
    print(f"generate: wrote {out} ({len(ENTRIES)} components, "
          f"sdk {sdk_version}, {WARNINGS} warning(s))")
    print(f"generate: wrote {spdx_out} ({len(doc['packages'])} packages, "
          f"{len(doc['relationships'])} relationships, "
          f"{len(doc['hasExtractedLicensingInfos'])} extracted licenses)")
    return 0


def _first_line_diff(generated: str, disk: str) -> str:
    """Where the regenerated text and the tracked copy first disagree."""
    gen_lines = generated.splitlines(keepends=True)
    disk_lines = disk.splitlines(keepends=True)
    for i in range(min(len(gen_lines), len(disk_lines))):
        if gen_lines[i] != disk_lines[i]:
            return (f"first difference at line {i + 1}: expected "
                    f"{gen_lines[i].rstrip()!r}, tracked file has "
                    f"{disk_lines[i].rstrip()!r}")
    if len(gen_lines) != len(disk_lines):
        extra = "regeneration" if len(gen_lines) > len(disk_lines) else "tracked file"
        return (f"common lines match but line counts differ "
                f"({len(gen_lines)} vs {len(disk_lines)}); "
                f"extra content in {extra}")
    return "difference is in line endings only"


def cmd_check(sdk_root: "Path", entries=None) -> int:
    """Freshness check: regenerate both outputs in memory and byte-compare
    them against the copies on disk. Exit 0 only when both are identical."""
    if entries is None:
        from sw_registry_data import ENTRIES as entries
    outputs = _build_outputs(sdk_root, entries)
    if outputs is None:
        fail("check: registry data failed to build (errors above); "
             "tracked outputs cannot be validated")
        return 1
    stale = False
    for name, text in ((OUTPUT_NAME, outputs[0]), (SPDX_OUTPUT_NAME, outputs[1])):
        path = sdk_root / name
        if not path.is_file():
            fail(f"check: {path.resolve()} is missing - "
                 f"run gen_sw_registry.py to generate it")
            stale = True
            continue
        disk_bytes = path.read_bytes()
        if disk_bytes != text.encode("utf-8"):
            disk_text = disk_bytes.decode("utf-8", errors="replace")
            fail(f"check: {name} is stale - "
                 f"{_first_line_diff(text, disk_text)} - "
                 f"run gen_sw_registry.py and commit the refreshed output")
            stale = True
    if not stale:
        print(f"check: {OUTPUT_NAME} and {SPDX_OUTPUT_NAME} "
              f"match the curated table")
    return 1 if stale else 0


# ---------------------------------------------------------------------------
# Drift audit: the curated table checked against the tree from four angles.
# Discovery of new third-party code is a shallow tripwire, not a full
# inventory: only the first level of the scan roots plus subdirectories
# carrying a license file inside AUDIT_PROBE_DEPTH levels are enumerated.
# ---------------------------------------------------------------------------

AUDIT_SCAN_ROOTS = ("middleware", "components")
# How many directory levels below each first-level dir are probed for a
# license file: the deepest registered nested unit sits two levels below its
# host (middleware/tflm/third_party/gemmlowp), and one spare level keeps the
# tripwire ahead of same-shape additions. Anything deeper - or a nested unit
# with no license file inside this bound - is invisible to the audit and
# needs the periodic manual inventory instead.
AUDIT_PROBE_DEPTH = 3
LICENSE_FILE_PREFIXES = ("LICENSE", "COPYING")


def _license_file_in(directory: "Path") -> "Optional[str]":
    """First LICENSE*/COPYING* file directly inside directory, if any."""
    try:
        children = sorted(directory.iterdir())
    except OSError:
        return None
    for child in children:
        if child.is_file() and child.name.upper().startswith(LICENSE_FILE_PREFIXES):
            return child.name
    return None


def _probed_dirs(sdk_root: "Path") -> "list[Tuple[str, Optional[str]]]":
    """(dir, license file or None) for every audit-visible directory: each
    first-level dir of the scan roots, plus each deeper dir (within
    AUDIT_PROBE_DEPTH levels) that directly contains a license file."""
    found = []
    for top in AUDIT_SCAN_ROOTS:
        base = sdk_root / top
        if not base.is_dir():
            continue
        for first in sorted(p for p in base.iterdir() if p.is_dir()):
            found.append((f"{top}/{first.name}", _license_file_in(first)))
            pending = [(first, 0)]
            while pending:
                current, depth = pending.pop()
                try:
                    children = sorted(current.iterdir())
                except OSError:
                    continue
                for sub in (c for c in children if c.is_dir()):
                    license_name = _license_file_in(sub)
                    if license_name is not None:
                        found.append((sub.relative_to(sdk_root).as_posix(),
                                      license_name))
                    if depth + 1 < AUDIT_PROBE_DEPTH:
                        pending.append((sub, depth + 1))
    return found


def cmd_audit(sdk_root: "Path", entries=None, skipped=None, strict: bool = False) -> int:
    """Audit the curated table against the tree; prints four lists:
    unregistered components (warning), stale entries (error), broken
    extraction rules (error), stale skip records (warning). Exit 1 on any
    error finding, or on any warning finding under --strict."""
    if entries is None:
        from sw_registry_data import ENTRIES as entries
    if skipped is None:
        from sw_registry_data import SKIPPED as skipped

    # A dir is covered when a registered or skipped unit sits at it, above it
    # (the unit contains the dir), or below it (the dir merely hosts nested
    # registration units, like middleware/erpc).
    covered = {e.dir for e in entries} | {d for d, _ in skipped}

    def is_covered(d: str) -> bool:
        parts = d.split("/")
        if any("/".join(parts[:i]) in covered for i in range(1, len(parts) + 1)):
            return True
        prefix = d + "/"
        return any(c.startswith(prefix) for c in covered)

    unregistered = sorted(
        {f"{d} ({lic})" if lic else d
         for d, lic in _probed_dirs(sdk_root) if not is_covered(d)})
    stale_entries = [e.dir for e in entries if not (sdk_root / e.dir).is_dir()]
    broken = [f"{e.name} [{e.dir}]" for e in entries
              if extract_version(e, sdk_root) is None
              or not verify_license(e, sdk_root)]
    stale_skips = sorted(d for d, _ in skipped if not (sdk_root / d).is_dir())

    for title, items in (("unregistered components (warning)", unregistered),
                         ("stale entries (error)", stale_entries),
                         ("broken extraction rules (error)", broken),
                         ("stale skip records (warning)", stale_skips)):
        print(f"audit: {title}: {len(items)}")
        for item in items:
            print(f"  - {item}")
    print(f"audit: shallow-scan boundary: only first-level dirs of "
          f"{'/'.join(AUDIT_SCAN_ROOTS)} and subdirs up to "
          f"{AUDIT_PROBE_DEPTH} levels below them carrying "
          f"{LICENSE_FILE_PREFIXES[0]}*/{LICENSE_FILE_PREFIXES[1]}* files are "
          f"auto-discovered; nested new third-party code elsewhere (e.g. "
          f"files under middleware/tinyusb/lib/) needs manual inventory "
          f"review")
    errors = bool(stale_entries or broken)
    warnings_found = bool(unregistered or stale_skips)
    return 1 if errors or (strict and warnings_found) else 0


def _test_license_and_render() -> bool:
    import pathlib
    import tempfile

    import sw_registry_data as d

    ok = True
    with tempfile.TemporaryDirectory() as td:
        root = pathlib.Path(td)
        comp = root / "middleware/y"
        comp.mkdir(parents=True)
        (comp / "LICENSE").write_text("Apache License\nVersion 2.0\n")
        e = d.Entry(dir="middleware/y", name="y", originator="o",
                    upstream="https://example.com/y",
                    license_spdx="Apache-2.0", license_location="file",
                    license_file="LICENSE",
                    version=d.ManualVersion(version="1.0", reason="t"))
        if not verify_license(e, root):
            fail("verify_license: present file + keyword hit must pass")
            ok = False
        e2 = d.Entry(dir="middleware/y", name="y", originator="o",
                     upstream="https://example.com/y",
                     license_spdx="MIT", license_location="file",
                     license_file="ABSENT",
                     version=d.ManualVersion(version="1.0", reason="t"))
        before = ERRORS
        if verify_license(e2, root) or ERRORS == before:
            fail("verify_license: missing file must fail() + False")
            ok = False
        # keyword miss is a warning only: the evidence chain (file present)
        # still holds, so the return value stays True and no error is raised
        (comp / "MITISH").write_text("custom terms, no stock MIT wording\n")
        e3 = d.Entry(dir="middleware/y", name="y", originator="o",
                     upstream="https://example.com/y",
                     license_spdx="MIT", license_location="file",
                     license_file="MITISH",
                     version=d.ManualVersion(version="1.0", reason="t"))
        before_e, before_w = ERRORS, WARNINGS
        if not verify_license(e3, root) or ERRORS != before_e or WARNINGS == before_w:
            fail("verify_license: keyword miss must warn() yet return True")
            ok = False
        if render_cell("a|b") != r"a\|b":
            fail("render_cell: pipe must be escaped")
            ok = False
        md = render_md((e,), {"middleware/y": "1.0"}, "1.12.0")
        if "# Software Registry (Third-Party Components)" not in md:
            fail("render_md: prologue title missing")
            ok = False
        if MD_TABLE_HEADER not in md:
            fail("render_md: 6-column table header missing")
            ok = False
        if "<https://example.com/y>" not in md:
            fail("render_md: upstream URL must be wrapped in <...>")
            ok = False
        # multi-token version values must survive cell rendering verbatim
        md2 = render_md((e,), {"middleware/y": "1.0.11 B006"}, "1.12.0")
        if "1.0.11 B006" not in md2:
            fail("render_md: multi-token version must render verbatim")
            ok = False
    return ok


TESTS.append(_test_license_and_render)


# ---------------------------------------------------------------------------
# SPDX 2.3 projection. The curated table maps onto the standard fields only;
# the field with no SPDX 2.3 equivalent (security contact) stays
# curated-table-only. Every package is metadata-level (filesAnalyzed false),
# so no verification code or per-file license info is emitted.
# ---------------------------------------------------------------------------

SPDX_OUTPUT_NAME = "sw_registry.spdx.json"
SPDX_VERSION = "SPDX-2.3"
SPDX_DATA_LICENSE = "CC0-1.0"
SPDX_DOCUMENT_NAME = "hpm-sdk-sw-registry"
SPDX_DOCUMENT_ID = "SPDXRef-DOCUMENT"
SPDX_CREATOR_ORG = "Organization: HPMicro (sdk@hpmicro.com)"
SPDX_CREATOR_TOOL = "Tool: gen-sw-registry-1.0"
SPDX_LICENSE_LIST_VERSION = "3.25"
SPDX_SUPPLIER = "Organization: HPMicro"
SPDX_FALLBACK_CREATED = "1970-01-01T00:00:00Z"
SPDX_NAMESPACE_BASE = "https://github.com/hpmicro/hpm_sdk/spdx/sw-registry"
NOASSERTION = "NOASSERTION"
ACTOR_PERSON = "Person:"
ACTOR_ORGANIZATION = "Organization:"

# The curated table stores bare originator entity names, but the SPDX actor
# syntax requires a Person:/Organization: prefix per entity, and a wrong kind
# is a wrong legal statement. Entity kinds are therefore fully curated in two
# sets: an entity absent from both fails generation instead of being guessed.
# A " AND " group keeps one prefix only when all members share the same kind -
# keep both sets in sync when the curated table gains entries.
ORGANIZATION_ORIGINATORS = frozenset({
    "Amazon.com, Inc.", "Amazon.com, Inc. or its affiliates", "Ampak",
    "Andes Technology Corporation", "Arm Limited", "EEMBC",
    "Espressif Systems",
    "Fraunhofer Institute for Photonic Microsystems (IPMS)",
    "Freescale Semiconductor", "Google", "Google Inc.", "Google LLC",
    "Intel Corporation", "LVGL Kft", "Mentor Graphics",
    "Microsoft Corporation", "MIT HAN Lab", "NXP", "NXP Semiconductors",
    "Percepio AB", "Rockwell Automation, Inc.",
    "RT-Thread Development Team", "SEGGER Microcontroller GmbH",
    "Silicon Labs", "STMicroelectronics",
    "Swedish Institute of Computer Science (Adam Dunkels)",
    "Vivante Corporation", "Weston Embedded", "Xilinx",
})
PERSON_ORIGINATORS = frozenset({
    "ChaN", "D. R. Commander", "Dave Benson and the protobuf-c authors",
    "Egahp", "Fabrice Bellard", "Gael Mace", "hathach (tinyusb.org)",
    "Janez Paternoster", "Jan Breuer", "Kendall Correll",
    "Lode Vandevenne", "Ma Longwei", "Mark Borgerding",
    "Alexandre Van Kempen", "Aidan Williams", "Charlie Gordon",
    "lieff", "sakumisu", "Sviatoslav Kokurin (funbiscuit)",
})
SDK_PACKAGE_NAME = "hpm-sdk"
SDK_PACKAGE_ID = "SPDXRef-Package-hpm-sdk"
SDK_DOWNLOAD_LOCATION = "https://github.com/hpmicro/hpm_sdk"
SDK_LICENSE = "BSD-3-Clause"
SDK_COPYRIGHT = "Copyright (c) 2026 HPMicro"
PURPOSE_FRAMEWORK = "FRAMEWORK"
PURPOSE_LIBRARY = "LIBRARY"
PURL_CATEGORY = "PACKAGE-MANAGER"
PURL_TYPE = "purl"

# The idstring alphabet of SPDXRef-/LicenseRef- identifiers (SPDX 2.3 Annex D
# ABNF): letters, digits, "." and "-" only - no underscores, no slashes.
REF_RE = re.compile(r"(?:SPDXRef|LicenseRef)-[A-Za-z0-9.-]+")
LICENSE_REF_TOKEN_RE = re.compile(r"LicenseRef-[A-Za-z0-9.-]+")


def slugify(component_dir: str) -> str:
    """Map an SDK-relative component dir to a package SPDXID.

    The top-level namespace segment (middleware/, components/) is dropped and
    every remaining separator ("_", "/") becomes "-"; letter case is kept
    (SPDX element names are case sensitive). Normalization is not injective -
    dirs differing only in "_" vs "-" collide - so build_spdx asserts
    uniqueness across the document.
    """
    segments = component_dir.split("/")[1:]
    return "SPDXRef-Package-" + "-".join(segments).replace("_", "-")


def is_valid_ref(ref: str) -> bool:
    return REF_RE.fullmatch(ref) is not None


def fill_purl(template: "Optional[str]", version: "Optional[str]") -> "Optional[str]":
    """Instantiate a pkg: template's {v} placeholder; None when not possible.

    Percent-encoding keeps the locator free of spaces as the externalRef
    locator syntax requires. A template without a usable version (absent or
    curated NOASSERTION) cannot name a package version, so it yields None
    rather than a dangling placeholder or a sentinel-in-purl.
    """
    if not template:
        return None
    if not version or version == NOASSERTION:
        return None
    return template.replace("{v}", quote(version, safe=""))


def license_ref_ids(license_expr: str) -> set:
    """All LicenseRef-* tokens in a license expression (AND/OR members included)."""
    return set(LICENSE_REF_TOKEN_RE.findall(license_expr))


def _download_location(entry) -> str:
    """Upstream URL, or a git+ locator pinning the curated baseline commit."""
    if entry.upstream == NOASSERTION:
        return entry.upstream
    if entry.baseline:
        base = entry.upstream[:-len(".git")] if entry.upstream.endswith(".git") else entry.upstream
        return f"git+{base}@{entry.baseline}"
    return entry.upstream


def _originator_actor(originator: str) -> str:
    """Render an originator in the SPDX actor syntax (Person:/Organization:)."""
    if originator == NOASSERTION:
        return NOASSERTION
    members = originator.split(" AND ")
    kinds = set()
    for m in members:
        if m in ORGANIZATION_ORIGINATORS:
            kinds.add(ACTOR_ORGANIZATION)
        elif m in PERSON_ORIGINATORS:
            kinds.add(ACTOR_PERSON)
        else:
            fail(f"originator entity {m!r} is curated in neither "
                 f"ORGANIZATION_ORIGINATORS nor PERSON_ORIGINATORS - curate "
                 f"the entity kind instead of guessing the actor prefix")
            return originator
    if len(kinds) > 1:
        fail(f"mixed person/organization originator group {originator!r} "
             f"cannot carry a single actor prefix - curate the entity kinds")
        return originator
    return f"{kinds.pop()} {originator}"


def _created_timestamp() -> str:
    """Document creation time from SOURCE_DATE_EPOCH (UTC, SPDX 6.9 format)."""
    raw = os.environ.get("SOURCE_DATE_EPOCH")
    if raw is None:
        return SPDX_FALLBACK_CREATED
    try:
        seconds = int(raw)
    except ValueError:
        fail(f"SOURCE_DATE_EPOCH={raw!r} is not an integer number of seconds")
        return SPDX_FALLBACK_CREATED
    return datetime.fromtimestamp(seconds, tz=timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


# Header-licensed components whose in-package files carry copyright notices
# only, with no license grant anywhere in the tree; their licenseDeclared
# stays NOASSERTION (SPDX 7.15 excludes externally-sourced information) while
# licenseConcluded carries the curated ruling.
NO_IN_PACKAGE_LICENSE_DIRS = frozenset({
    "middleware/tsn",
})

# licenseDeclared for override-ruled entries: the coexisting in-package
# statements as a conjunctive expression (the curated ruling remains the
# concluded value). A new override entry without a mapping fails the build
# instead of guessing a declared term.
OVERRIDE_DECLARED = {
    "middleware/eclipse_threadx/guix": "MIT AND LicenseRef-azure-rtos-distribution",
}


def _license_declared(entry) -> "Tuple[Optional[str], Optional[str]]":
    """Map one entry to (licenseDeclared, licenseComments); None comments when
    declared equals concluded and no gap needs explaining."""
    if entry.license_location == "override":
        declared = OVERRIDE_DECLARED.get(entry.dir)
        if declared is None:
            fail(f"{entry.name} [{entry.dir}]: override location has no "
                 f"declared-license mapping in OVERRIDE_DECLARED")
            return None, None
        comment = ("in-package statements conflict: declared lists them "
                   "conjunctively, concluded carries the curated ruling. "
                   + entry.notes)
        return declared, comment
    if entry.dir in NO_IN_PACKAGE_LICENSE_DIRS:
        return NOASSERTION, ("no license statement in the package (copyright "
                             "notices only); the concluded value reflects "
                             "this registry's curation and stays NOASSERTION "
                             "while the upstream license is unverified. "
                             + entry.notes)
    # "file" and "header" locations: the curated value is evidenced inside
    # the package itself, so declared repeats it verbatim.
    return entry.license_spdx, None


def _source_info(entry) -> str:
    """Vendoring status plus where the version value came from."""
    from sw_registry_data import ManualVersion

    text = f"{entry.modified}; version from {describe(entry.version)}"
    if isinstance(entry.version, ManualVersion):
        text += f": {entry.version.reason}"
    return text


@dataclass(frozen=True)
class ExtractedLicense:
    """Where the verbatim text of one LicenseRef comes from.

    start/end None: the whole source file is the license text. Otherwise the
    excerpt runs from the first line containing start to the next line
    containing end (both inclusive) - the license block inside a source
    header comment.
    """

    license_id: str
    name: str
    source: str                  # SDK-root-relative file
    start: Optional[str]
    end: Optional[str]
    see_also: Tuple[str, ...]


# Every LicenseRef-* used in a license field must have an entry here: the
# extracted-licensing-info obligation (SPDX 10.2) makes the verbatim text
# mandatory, so an unlisted ref fails the build rather than emitting a
# dangling identifier.
EXTRACTED_LICENSE_SPECS: "Tuple[ExtractedLicense, ...]" = (
    ExtractedLicense(
        license_id="LicenseRef-fatfs-chan",
        name="FatFs license",
        source="middleware/fatfs/src/common/ff.c",
        start="FatFs - Generic FAT Filesystem Module",
        end="by use of this software.",
        see_also=("https://elm-chan.org/fsw/ff/en/appnote.html",),
    ),
    ExtractedLicense(
        license_id="LicenseRef-opener-odva",
        name="Rockwell adapted BSD with ODVA EtherNet/IP trademark terms",
        source="middleware/opener/license.txt",
        start=None, end=None,
        see_also=("https://github.com/EIPStackGroup/OpENer/blob/master/license.txt",),
    ),
    ExtractedLicense(
        license_id="LicenseRef-segger-rtt-friendly",
        name="SEGGER friendly license (RTT)",
        source="middleware/segger_rtt/LICENSE.md",
        start=None, end=None,
        see_also=("https://www.segger.com/",),
    ),
    ExtractedLicense(
        license_id="LicenseRef-segger-sysview-friendly",
        name="SEGGER friendly license (SystemView)",
        source="middleware/segger_sysview/SYSVIEW/SEGGER_SYSVIEW.h",
        start="SEGGER Microcontroller GmbH",
        end="DAMAGE.",
        see_also=("https://www.segger.com/",),
    ),
    ExtractedLicense(
        license_id="LicenseRef-silabs-msla",
        name="Silicon Labs Master Software License Agreement notice",
        source="middleware/CMSIS/RTOS2/MicriumOS/include/rtos_utils_priv.h",
        start="The licensor of this software is Silicon Laboratories Inc.",
        end="sections of the MSLA applicable to Source Code.",
        see_also=("https://www.silabs.com/about-us/legal/master-software-license-agreement",),
    ),
    ExtractedLicense(
        license_id="LicenseRef-azure-rtos-distribution",
        name="Microsoft Azure RTOS distribution license terms",
        source="middleware/eclipse_threadx/guix/guix/LICENSE.txt",
        start=None, end=None,
        see_also=("https://github.com/eclipse-threadx/guix",),
    ),
)


def _extract_license_text(spec: ExtractedLicense, sdk_root: "Path") -> "Optional[str]":
    """Verbatim text for one extracted-licensing-info entry; None on failure."""
    path = sdk_root / spec.source
    if not path.is_file():
        fail(f"extracted licensing info source missing for {spec.license_id}: "
             f"{path.resolve()} - component moved/renamed? update sw_registry_data.py")
        return None
    text = path.read_text(encoding="utf-8", errors="replace")
    if spec.start is None or spec.end is None:
        if (spec.start is None) != (spec.end is None):
            fail(f"extracted licensing spec {spec.license_id}: start and end "
                 f"markers must be both set or both None - a half-initialized "
                 f"spec would either carve nothing or pass the whole source file "
                 f"off as the license text")
            return None
        return text.strip()
    lines = text.splitlines()
    start_idx = next((i for i, ln in enumerate(lines) if spec.start in ln), None)
    end_idx = (None if start_idx is None else
               next((i for i in range(start_idx, len(lines)) if spec.end in lines[i]), None))
    if start_idx is None or end_idx is None:
        fail(f"extracted licensing info markers for {spec.license_id} not found "
             f"in {path.resolve()} - upstream header changed? update "
             f"EXTRACTED_LICENSE_SPECS")
        return None
    return "\n".join(lines[start_idx:end_idx + 1]).strip()


def _sdk_package(sdk_version: str) -> dict:
    """The SDK itself: the single described package all others hang off."""
    return {
        "SPDXID": SDK_PACKAGE_ID,
        "name": SDK_PACKAGE_NAME,
        "versionInfo": sdk_version,
        "supplier": SPDX_SUPPLIER,
        "downloadLocation": SDK_DOWNLOAD_LOCATION,
        "filesAnalyzed": False,
        "licenseConcluded": SDK_LICENSE,
        "licenseDeclared": SDK_LICENSE,
        "copyrightText": SDK_COPYRIGHT,
        "primaryPackagePurpose": PURPOSE_FRAMEWORK,
    }


def _component_package(entry, version: "Optional[str]") -> "Optional[dict]":
    """SPDX package dict for one registry entry; None when mapping failed."""
    spdx_id = slugify(entry.dir)
    if not is_valid_ref(spdx_id):
        fail(f"{entry.name} [{entry.dir}]: package id {spdx_id!r} contains "
             f"characters outside the SPDX idstring alphabet")
        return None
    declared, comments = _license_declared(entry)
    if declared is None:
        return None
    pkg = {
        "SPDXID": spdx_id,
        "name": entry.name,
        "supplier": SPDX_SUPPLIER,
        "originator": _originator_actor(entry.originator),
        "downloadLocation": _download_location(entry),
        "filesAnalyzed": False,
        "licenseConcluded": entry.license_spdx,
        "licenseDeclared": declared,
        "copyrightText": (NOASSERTION if entry.originator == NOASSERTION
                          else f"Copyright (c) {entry.originator}"),
        "packageFileName": "./" + entry.dir,
        "sourceInfo": _source_info(entry),
        "primaryPackagePurpose": PURPOSE_LIBRARY,
    }
    if version and version != NOASSERTION:
        pkg["versionInfo"] = version
    if comments:
        pkg["licenseComments"] = comments
    purl = fill_purl(entry.purl, version)
    if purl:
        pkg["externalRefs"] = [{
            "referenceCategory": PURL_CATEGORY,
            "referenceType": PURL_TYPE,
            "referenceLocator": purl,
        }]
    return pkg


def _document_namespace(doc_without_ns: dict, sdk_version: str) -> str:
    """Content-derived namespace: same content + version -> same URI (SPDX 6.5
    requires a new URI per document version, deterministic on regeneration)."""
    payload = json.dumps(doc_without_ns, sort_keys=True,
                         separators=(",", ":")).encode("utf-8")
    digest = hashlib.sha1(payload).hexdigest()[:8]
    return f"{SPDX_NAMESPACE_BASE}-{sdk_version}-{digest}"


def build_spdx(entries, versions, sdk_root: "Path", sdk_version: str) -> "Optional[dict]":
    """Assemble the SPDX 2.3 document; None when any part failed validation.

    Failure is measured against the caller's error baseline so the function
    stays usable inside the selftest suite, where earlier tests deliberately
    accumulate global errors.
    """
    base_errors = ERRORS
    packages = [_sdk_package(sdk_version)]
    relationships = []
    seen_ids = {SDK_PACKAGE_ID}
    refs_needed = set()
    by_dir = {e.dir: e for e in entries}
    for entry in sorted(entries, key=lambda e: e.dir):
        pkg = _component_package(entry, versions.get(entry.dir))
        if pkg is None:
            continue
        if pkg["SPDXID"] in seen_ids:
            fail(f"{entry.name} [{entry.dir}]: package id {pkg['SPDXID']} "
                 f"already used - dirs differing only in '_' vs '-' normalize "
                 f"identically, disambiguate the entry dirs")
        seen_ids.add(pkg["SPDXID"])
        packages.append(pkg)
        refs_needed |= license_ref_ids(pkg["licenseConcluded"])
        refs_needed |= license_ref_ids(pkg["licenseDeclared"])
        if entry.parent is None:
            container = SDK_PACKAGE_ID
        elif entry.parent in by_dir:
            container = slugify(entry.parent)
        else:
            fail(f"{entry.name} [{entry.dir}]: parent {entry.parent!r} is not "
                 f"a registered entry dir")
            container = None
        if container is not None:
            relationships.append({
                "spdxElementId": container,
                "relationshipType": "CONTAINS",
                "relatedSpdxElement": pkg["SPDXID"],
            })
    specs = {s.license_id: s for s in EXTRACTED_LICENSE_SPECS}
    extracted = []
    for ref in sorted(refs_needed):
        if not is_valid_ref(ref):
            fail(f"LicenseRef {ref!r} contains characters outside the SPDX "
                 f"idstring alphabet")
            continue
        spec = specs.get(ref)
        if spec is None:
            fail(f"LicenseRef {ref} is used in a license field but has no "
                 f"entry in EXTRACTED_LICENSE_SPECS (extracted text is "
                 f"mandatory per SPDX 10.2)")
            continue
        text = _extract_license_text(spec, sdk_root)
        if text is None:
            continue
        comment = (f"full text extracted verbatim from {spec.source}"
                   if spec.start is None else
                   f"license terms extracted verbatim from the source header "
                   f"of {spec.source}")
        extracted.append({
            "licenseId": ref,
            "extractedText": text,
            "name": spec.name,
            "seeAlsos": list(spec.see_also),
            "comment": comment,
        })
    if ERRORS > base_errors:
        return None
    doc = {
        "spdxVersion": SPDX_VERSION,
        "dataLicense": SPDX_DATA_LICENSE,
        "SPDXID": SPDX_DOCUMENT_ID,
        "name": SPDX_DOCUMENT_NAME,
        "creationInfo": {
            "licenseListVersion": SPDX_LICENSE_LIST_VERSION,
            "creators": [SPDX_CREATOR_ORG, SPDX_CREATOR_TOOL],
            "created": _created_timestamp(),
        },
        "documentDescribes": [SDK_PACKAGE_ID],
        "packages": packages,
        "relationships": relationships,
        "hasExtractedLicensingInfos": extracted,
    }
    doc["documentNamespace"] = _document_namespace(doc, sdk_version)
    return doc


def _dump_spdx(doc: dict) -> str:
    return json.dumps(doc, sort_keys=True, separators=(",", ":")) + "\n"


def _test_spdx_building() -> bool:
    ok = True
    if slugify("middleware/segger_rtt") != "SPDXRef-Package-segger-rtt":
        fail("slugify: underscore must map to hyphen")
        ok = False
    if slugify("middleware/FreeRTOS") != "SPDXRef-Package-FreeRTOS":
        fail("slugify: original letter case must be preserved")
        ok = False
    if slugify("middleware/eclipse_threadx/threadx") != "SPDXRef-Package-eclipse-threadx-threadx":
        fail("slugify: path separator must map to hyphen")
        ok = False
    # normalization is not injective ('_' and '-' collapse), which is why
    # build_spdx asserts uniqueness across the document
    if slugify("middleware/segger_rtt") != slugify("middleware/segger-rtt"):
        fail("slugify: '_'/'-' dirs must normalize identically (collision case)")
        ok = False
    if fill_purl("pkg:github/FreeRTOS/FreeRTOS-Kernel@{v}", "V10.5.1") != \
            "pkg:github/FreeRTOS/FreeRTOS-Kernel@V10.5.1":
        fail("fill_purl: plain version must substitute verbatim")
        ok = False
    if fill_purl("pkg:generic/x@{v}", "1.0.11 B006") != "pkg:generic/x@1.0.11%20B006":
        fail("fill_purl: spaces must percent-encode")
        ok = False
    if fill_purl("pkg:generic/x@{v}", NOASSERTION) is not None:
        fail("fill_purl: NOASSERTION version must yield None")
        ok = False
    if fill_purl(None, "1.0") is not None:
        fail("fill_purl: absent template must yield None")
        ok = False
    if not is_valid_ref("SPDXRef-Package-ok1.2-x"):
        fail("is_valid_ref: idstring-alphabet SPDXRef must validate")
        ok = False
    if not is_valid_ref("LicenseRef-opener-odva"):
        fail("is_valid_ref: idstring-alphabet LicenseRef must validate")
        ok = False
    if is_valid_ref("SPDXRef-Package-bad_ref") or is_valid_ref("LicenseRef-bad_ref"):
        fail("is_valid_ref: underscore must be rejected")
        ok = False
    if license_ref_ids("LicenseRef-silabs-msla AND Apache-2.0 AND Zlib") != \
            {"LicenseRef-silabs-msla"}:
        fail("license_ref_ids: AND-expression member must be collected")
        ok = False
    if _originator_actor("SEGGER Microcontroller GmbH") != \
            "Organization: SEGGER Microcontroller GmbH":
        fail("_originator_actor: curated organization must carry the prefix")
        ok = False
    if _originator_actor("ChaN") != "Person: ChaN":
        fail("_originator_actor: unlisted entity defaults to Person")
        ok = False
    if _originator_actor("Kendall Correll AND Aidan Williams AND Jan Breuer") != \
            "Person: Kendall Correll AND Aidan Williams AND Jan Breuer":
        fail("_originator_actor: same-kind AND group keeps one prefix")
        ok = False
    before = ERRORS
    if _originator_actor("Arm Limited AND ChaN") != "Arm Limited AND ChaN" or ERRORS == before:
        fail("_originator_actor: mixed-kind group must fail() unmodified")
        ok = False
    before = ERRORS
    if _originator_actor("Mystery Entity") != "Mystery Entity" or ERRORS == before:
        fail("_originator_actor: uncatalogued entity must fail() unmodified")
        ok = False
    return ok


TESTS.append(_test_spdx_building)


def _test_extracted_license_guard() -> bool:
    import pathlib
    import tempfile

    ok = True
    with tempfile.TemporaryDirectory() as td:
        root = pathlib.Path(td)
        src = root / "middleware/z/h"
        src.parent.mkdir(parents=True)
        src.write_text("header\nlicense text\nfooter\n")

        def spec(license_id, start, end):
            return ExtractedLicense(license_id=license_id, name="t",
                                    source="middleware/z/h", start=start,
                                    end=end, see_also=())

        if _extract_license_text(spec("LicenseRef-paired", "header", "license"),
                                 root) != "header\nlicense text":
            fail("extract license: paired markers must carve the excerpt")
            ok = False
        if _extract_license_text(spec("LicenseRef-whole", None, None),
                                 root) != "header\nlicense text\nfooter":
            fail("extract license: both-None markers must yield the whole file")
            ok = False
        # half-initialized markers: start without end used to raise TypeError;
        # end without start used to silently return the whole source file as
        # the license text. Both must take the fail() + None path.
        before = ERRORS
        if _extract_license_text(spec("LicenseRef-no-end", "header", None),
                                 root) is not None or ERRORS == before:
            fail("extract license: start-without-end must fail() + None")
            ok = False
        before = ERRORS
        if _extract_license_text(spec("LicenseRef-no-start", None, "license"),
                                 root) is not None or ERRORS == before:
            fail("extract license: end-without-start must fail() + None")
            ok = False
    return ok


TESTS.append(_test_extracted_license_guard)


def _test_check_mode() -> bool:
    import pathlib
    import tempfile

    import sw_registry_data as d

    def synth_entry(dir_):
        return d.Entry(dir=dir_, name="x", originator="NOASSERTION",
                       upstream="NOASSERTION",
                       license_spdx="MIT", license_location="header",
                       license_file=None,
                       version=d.ManualVersion(version="1.0", reason="t"))

    ok = True
    with tempfile.TemporaryDirectory() as td:
        root = pathlib.Path(td)
        (root / "VERSION").write_text(
            "VERSION_MAJOR = 1\nVERSION_MINOR = 2\nPATCHLEVEL = 3\n")
        (root / "middleware/x").mkdir(parents=True)
        entry = synth_entry("middleware/x")
        # no outputs on disk yet: both tracked files missing must fail
        if cmd_check(root, entries=(entry,)) != 1:
            fail("cmd_check: missing tracked outputs must exit 1")
            ok = False
        outputs = _build_outputs(root, (entry,))
        if outputs is None:
            fail("cmd_check: synthetic repo must build cleanly")
            return False
        (root / OUTPUT_NAME).write_bytes(outputs[0].encode("utf-8"))
        (root / SPDX_OUTPUT_NAME).write_bytes(outputs[1].encode("utf-8"))
        if cmd_check(root, entries=(entry,)) != 0:
            fail("cmd_check: freshly written outputs must match")
            ok = False
        # one byte of drift in the tracked md must be caught and named
        original = outputs[0]
        mid = len(original) // 2
        flipped = ("X" if original[mid] != "X" else "Y")
        (root / OUTPUT_NAME).write_bytes(
            (original[:mid] + flipped + original[mid + 1:]).encode("utf-8"))
        if cmd_check(root, entries=(entry,)) != 1:
            fail("cmd_check: one-byte drift must exit 1")
            ok = False
    return ok


TESTS.append(_test_check_mode)


def _test_audit_mode() -> bool:
    import pathlib
    import tempfile

    import sw_registry_data as d

    def synth_entry(dir_, version):
        return d.Entry(dir=dir_, name="x", originator="NOASSERTION",
                       upstream="NOASSERTION",
                       license_spdx="MIT", license_location="header",
                       license_file=None, version=version)

    ok = True
    with tempfile.TemporaryDirectory() as td:
        root = pathlib.Path(td)
        for sub in ("middleware/x", "middleware/y", "middleware/rogue"):
            (root / sub).mkdir(parents=True)
        (root / "middleware/rogue/LICENSE").write_text("MIT license\n")
        good = synth_entry("middleware/x", d.ManualVersion(version="1.0", reason="t"))
        # dir does not exist on disk -> stale entry
        gone = synth_entry("middleware/gone", d.ManualVersion(version="1.0", reason="t"))
        # dir exists but the version source is absent -> broken rule
        broken = synth_entry("middleware/y", d.RegexRule(
            file="absent.h", pattern=r"V (\d+)", order=("1",), expect="V <n>"))
        skipped = (("middleware/void", "reviewed away"),)
        if cmd_audit(root, entries=(good, gone, broken), skipped=skipped) != 1:
            fail("cmd_audit: stale entry + broken rule must exit 1")
            ok = False
        # warning-only findings (unregistered rogue dir, stale skip record)
        # must not fail without --strict but must fail with it
        if cmd_audit(root, entries=(good,), skipped=skipped) != 0:
            fail("cmd_audit: warning-only findings must exit 0 without --strict")
            ok = False
        if cmd_audit(root, entries=(good,), skipped=skipped, strict=True) != 1:
            fail("cmd_audit: --strict must upgrade warnings to exit 1")
            ok = False
    return ok


TESTS.append(_test_audit_mode)


def main(argv: "list[str]") -> int:
    args = set(argv[1:])
    if "--selftest" in args:
        return selftest()
    # --strict upgrades audit warnings to exit failures and is only valid
    # alongside --audit or --check; standalone use is rejected because the
    # empty remaining args would otherwise fall into generate mode, which
    # writes output files.
    strict = "--strict" in args
    args.discard("--strict")
    if strict and not args:
        fail("--strict must accompany --audit or --check; alone it would "
             "silently fall into generate mode, which writes output files")
        return 1
    if not args:
        return cmd_generate(REPO_ROOT)
    if args == {"--check"}:
        return cmd_check(REPO_ROOT)
    if args == {"--audit"}:
        return cmd_audit(REPO_ROOT, strict=strict)
    fail(f"unrecognized options: {' '.join(sorted(args))}")
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
