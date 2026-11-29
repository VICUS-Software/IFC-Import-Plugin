#!/usr/bin/env python3
"""IFC -> VICUS conversion test (used by the GitHub workflow, also runnable locally).

Converts every IFC file in a directory with the IFC2BESTest CLI, reads the
IMPORT SUMMARY from the main import log and compares the key numbers with a
checked-in baseline (JSON). Each file is converted in every mode of MODES, i.e.
with the same settings as the scenarios of the SIM-VICUS import dialog:

  - matching:        standard approach and dialog default (medium matching), space
                     boundaries from construction matching
  - spaceboundaries: dialog scenario "use IFC space boundaries"

The test fails if

  - a conversion crashes, times out or does not complete although the
    baseline says it did,
  - a file has no baseline entry,
  - the result gets worse than the baseline: fewer rooms or valid rooms,
    more rooms with errors, more windows/doors not matched to a room
    (each beyond the per-file tolerance, default 0).

Improvements are reported, the baseline must then be updated explicitly
(this also rewrites the result table in README.md):

    conversion_test.py --bin bin/release/IFC2BESTest --update-baseline

Example:
    conversion_test.py --bin bin/release/IFC2BESTest --out /tmp/conversion-test
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

_REPO_DIR = Path(__file__).resolve().parent.parent
_DEFAULT_IFC_DIR = _REPO_DIR / "data" / "conversion-tests"

_README = _REPO_DIR / "README.md"
_README_START = "<!-- conversion-test-table:start -->"
_README_END = "<!-- conversion-test-table:end -->"

# hardcoded in IFCC_Logger.h
_MAIN_LOG = Path("/tmp/ifc-import-main.log")

# conversion modes: extra CLI arguments and environment (mirrors ImportIFCDialog, see IFCImportPlugin::runCLI)
MODES = {
    "matching": {
        "args": ["--no-space-boundaries", "--no-shading"],
        "env": {"IFCC_GUI_DEFAULTS": "1", "IFCC_MATCHING": "first"},
    },
    "spaceboundaries": {
        "args": ["--space-boundaries", "--no-shading"],
        "env": {"IFCC_GUI_DEFAULTS": "1"},
    },
}

# metrics where a lower value is a regression
_HIGHER_IS_BETTER = ("rooms", "valid")
# metrics where a higher value is a regression
_LOWER_IS_BETTER = ("error", "unmatched")

_ROOMS_RE = re.compile(r"^(\d+) rooms: (\d+) valid, (\d+) warning \(open\), (\d+) error", re.M)
_OPENINGS_RE = re.compile(r"^building '.*': (\d+) openings with window/door, (\d+) not matched", re.M)
_TIME_RE = re.compile(r"^total time ([\d.]+) s, peak memory (\d+) MB", re.M)


def parse_summary(log_text: str) -> dict:
    """Extracts the key numbers from the IMPORT SUMMARY of the main log."""
    res: dict = {}
    m = _ROOMS_RE.search(log_text)
    if m:
        res["rooms"], res["valid"], res["warning"], res["error"] = (int(g) for g in m.groups())
    openings = _OPENINGS_RE.findall(log_text)
    if openings:
        res["openings"] = sum(int(o[0]) for o in openings)
        res["unmatched"] = sum(int(o[1]) for o in openings)
    m = _TIME_RE.search(log_text)
    if m:
        res["time_s"] = float(m.group(1))
        res["peak_mb"] = int(m.group(2))
    return res


def convert(binary: Path, ifc: Path, mode: str, out_dir: Path, timeout_s: int) -> dict:
    """Runs one conversion in the given mode, returns the result record."""
    stem = f"{ifc.stem}.{mode}"
    vicus = out_dir / (stem + ".vicus")
    cli_log = out_dir / (stem + ".cli.log")
    main_log = out_dir / (stem + ".main.log")
    if _MAIN_LOG.exists():
        _MAIN_LOG.unlink()
    vicus.unlink(missing_ok=True)

    env = dict(os.environ)
    env.setdefault("QT_QPA_PLATFORM", "offscreen")
    for key in ("IFCC_GUI_DEFAULTS", "IFCC_MATCHING"):
        env.pop(key, None)
    env.update(MODES[mode]["env"])
    t0 = time.monotonic()
    timed_out = False
    with cli_log.open("wb") as lf:
        try:
            rc = subprocess.call([str(binary), *MODES[mode]["args"], "--input", str(ifc), "--output", str(vicus)],
                                 stdout=lf, stderr=subprocess.STDOUT, env=env, timeout=timeout_s)
        except subprocess.TimeoutExpired:
            rc = -1
            timed_out = True
    elapsed = time.monotonic() - t0

    log_text = ""
    if _MAIN_LOG.exists():
        shutil.copy(_MAIN_LOG, main_log)
        log_text = main_log.read_text(encoding="utf-8", errors="replace")
    cli_text = cli_log.read_text(encoding="utf-8", errors="replace")

    res = parse_summary(log_text)
    res["rc"] = rc
    res["completed"] = (rc == 0 and not timed_out and vicus.exists() and vicus.stat().st_size > 0
                        and "convert did not complete" not in cli_text)
    res["status"] = "timeout" if timed_out else ("crash" if rc < 0 or rc > 1 else ("ok" if res["completed"] else "failed"))
    res["elapsed_s"] = round(elapsed, 1)
    return res


def compare(result: dict, base: dict | None) -> tuple[list[str], list[str]]:
    """Returns (regressions, improvements) of result against its baseline entry."""
    if base is None:
        return (["no baseline entry (run with --update-baseline)"], [])
    regressions: list[str] = []
    improvements: list[str] = []
    if base.get("completed") and not result["completed"]:
        regressions.append(f"conversion {result['status']} (rc={result['rc']})")
        return (regressions, improvements)
    if not base.get("completed") and result["completed"]:
        improvements.append("conversion completes now")
    tol = int(base.get("tolerance", 0))
    for key in _HIGHER_IS_BETTER + _LOWER_IS_BETTER:
        if key not in base:
            continue
        old = base[key]
        new = result.get(key)
        if new is None:
            regressions.append(f"{key}: missing in import summary (baseline {old})")
            continue
        worse = new < old - tol if key in _HIGHER_IS_BETTER else new > old + tol
        better = new > old if key in _HIGHER_IS_BETTER else new < old
        if worse:
            regressions.append(f"{key}: {old} -> {new}")
        elif better:
            improvements.append(f"{key}: {old} -> {new}")
    return (regressions, improvements)


def baseline_entry(result: dict, old: dict | None) -> dict:
    entry = {"completed": result["completed"]}
    for key in _HIGHER_IS_BETTER + _LOWER_IS_BETTER:
        if key in result:
            entry[key] = result[key]
    if old and "tolerance" in old:
        entry["tolerance"] = old["tolerance"]
    return entry


def fmt(result: dict, key: str) -> str:
    return str(result[key]) if key in result else "-"


def readme_table(baseline: dict) -> str:
    """Markdown table of the baseline for README.md."""
    lines = ["| File | Mode | Rooms | Valid | Error | Openings without room |",
             "|---|---|---|---|---|---|"]
    for name in sorted(baseline):
        for mode in MODES:
            entry = baseline[name].get(mode)
            if entry is None:
                continue
            if not entry.get("completed"):
                lines.append(f"| {name} | {mode} | conversion fails | | | |")
                continue
            lines.append(f"| {name} | {mode} | {fmt(entry, 'rooms')} | {fmt(entry, 'valid')} | "
                         f"{fmt(entry, 'error')} | {fmt(entry, 'unmatched')} |")
    return "\n".join(lines)


def update_readme(readme: Path, baseline: dict) -> None:
    """Replaces the result table between the marker comments in README.md."""
    if not readme.exists():
        return
    text = readme.read_text(encoding="utf-8")
    start = text.find(_README_START)
    end = text.find(_README_END)
    if start < 0 or end < start:
        print(f"warning: no conversion test table markers in {readme}, not updated")
        return
    text = text[:start + len(_README_START)] + "\n" + readme_table(baseline) + "\n" + text[end:]
    readme.write_text(text, encoding="utf-8")
    print(f"result table updated: {readme}")


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="IFC -> VICUS conversion test")
    parser.add_argument("--bin", required=True, type=Path, help="path to IFC2BESTest binary")
    parser.add_argument("--ifc-dir", type=Path, default=_DEFAULT_IFC_DIR,
                        help="directory with test IFC files (default data/conversion-tests)")
    parser.add_argument("--baseline", type=Path, default=None,
                        help="baseline JSON (default <ifc-dir>/baseline.json)")
    parser.add_argument("--out", type=Path, default=Path("conversion-test-results"),
                        help="output directory for .vicus files and logs")
    parser.add_argument("--timeout", type=int, default=900, help="per-file timeout in seconds")
    parser.add_argument("--mode", choices=sorted(MODES), action="append",
                        help="convert only in this mode (can be repeated, default all modes)")
    parser.add_argument("--update-baseline", action="store_true",
                        help="write the current results as new baseline instead of comparing")
    parser.add_argument("--readme", type=Path, default=_README,
                        help="README with the result table rewritten by --update-baseline (default README.md)")
    args = parser.parse_args(argv)

    if not args.bin.exists():
        print(f"error: binary not found: {args.bin}", file=sys.stderr)
        return 2
    baseline_path = args.baseline or args.ifc_dir / "baseline.json"
    baseline = json.loads(baseline_path.read_text(encoding="utf-8")) if baseline_path.exists() else {}

    ifc_files = sorted(p for p in args.ifc_dir.iterdir() if p.suffix.lower() == ".ifc")
    if not ifc_files:
        print(f"error: no IFC files in {args.ifc_dir}", file=sys.stderr)
        return 2
    args.out.mkdir(parents=True, exist_ok=True)

    modes = args.mode or list(MODES)
    results: dict[str, dict] = {}
    failed = 0
    runs = 0
    rows = []
    for ifc in ifc_files:
        results[ifc.name] = {}
        # convert a copy: the importer writes the .vicifc side-car file next to the IFC file
        ifc_copy = args.out / ifc.name
        shutil.copy(ifc, ifc_copy)
        for mode in modes:
            print(f"converting {ifc.name} [{mode}] ...", flush=True)
            res = convert(args.bin.resolve(), ifc_copy, mode, args.out, args.timeout)
            results[ifc.name][mode] = res
            runs += 1
            regressions, improvements = compare(res, baseline.get(ifc.name, {}).get(mode))
            if args.update_baseline:
                regressions = []
            if regressions:
                failed += 1
            verdict = "FAIL" if regressions else "ok"
            notes = "; ".join(regressions + [f"better: {i}" for i in improvements])
            print(f"  {verdict} status={res['status']} rooms={fmt(res, 'rooms')} valid={fmt(res, 'valid')} "
                  f"error={fmt(res, 'error')} unmatched={fmt(res, 'unmatched')} {res['elapsed_s']} s {notes}",
                  flush=True)
            rows.append(f"| {ifc.name} | {mode} | {verdict} | {res['status']} | {fmt(res, 'rooms')} | "
                        f"{fmt(res, 'valid')} | {fmt(res, 'warning')} | {fmt(res, 'error')} | {fmt(res, 'openings')} | "
                        f"{fmt(res, 'unmatched')} | {res['elapsed_s']} | {notes} |")
        ifc_copy.unlink(missing_ok=True)

    (args.out / "results.json").write_text(json.dumps(results, indent=2), encoding="utf-8")

    summary = ["## IFC conversion test", "",
               "| File | Mode | Result | Status | Rooms | Valid | Warning | Error | Openings | Unmatched | Time [s] | Notes |",
               "|---|---|---|---|---|---|---|---|---|---|---|---|"] + rows
    summary.append("")
    summary.append(f"**{failed} of {runs} conversions failed.**" if failed else f"All {runs} conversions passed.")
    summary_text = "\n".join(summary) + "\n"
    (args.out / "summary.md").write_text(summary_text, encoding="utf-8")
    step_summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if step_summary:
        with open(step_summary, "a", encoding="utf-8") as f:
            f.write(summary_text)

    if args.update_baseline:
        # modes not converted in this run keep their old entries
        new_baseline = {}
        for name, mode_results in results.items():
            old = baseline.get(name, {})
            new_baseline[name] = {mode: old[mode] for mode in MODES if mode in old}
            for mode, res in mode_results.items():
                new_baseline[name][mode] = baseline_entry(res, old.get(mode))
        baseline_path.write_text(json.dumps(new_baseline, indent=2) + "\n", encoding="utf-8")
        print(f"baseline written: {baseline_path}")
        update_readme(args.readme, new_baseline)
        return 0

    print(f"\n{failed} of {runs} conversions failed." if failed else f"\nAll {runs} conversions passed.")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
