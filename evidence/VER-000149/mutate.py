#!/usr/bin/env python3
"""Mutation check of the prepared change (REQ-CHAT-20261207-001, ADR-000230).

Each mutant removes or weakens ONE condition of the prepared change in a
scratch copy of the patched tools, runs the commit-boundary tests
(scripts.tests.test_process_concurrency.GitCommitBoundaries) and must make at
least one of them fail. The file is restored after every mutant.

Usage: python3 mutate.py <patched scratch tree>
"""
import os
import subprocess
import sys
from pathlib import Path

TREE = Path(sys.argv[1]).resolve()
ENV = {k: v for k, v in os.environ.items() if k not in ("AGENT_ID", "AGENT_OWNER_PID", "AGENT_PROCESS_ROOT")}
ENV["DEVSYS_COORDINATION_AUTOSTART"] = "0"
ENV["PYTHONDONTWRITEBYTECODE"] = "1"

AP, CL, CR = "scripts/agent_process.py", "scripts/claim.py", "scripts/commit_request.py"
MUTANTS = [
    ("after a commit the baseline stays the committed content (the old rule)", AP,
     '                    f["baseline_blob"] = baseline_blob(root, p)\n                    if recorded',
     '                    if recorded'),
    ("a recorded version is dropped by the commit (the old rule)", AP,
     'if recorded and f["baseline_blob"]:', 'if False:'),
    ("the rule is applied to exclusive paths too", AP,
     'if f.get("mode") in ("shared", "concurrent") and not (top / p).is_symlink():',
     'if not (top / p).is_symlink():'),
    ("the rule is not applied to shared manifests", AP,
     'if f.get("mode") in ("shared", "concurrent") and not (top / p).is_symlink():',
     'if f.get("mode") in ("concurrent",) and not (top / p).is_symlink():'),
    ("release: a delta that is not in HEAD does not count", AP,
     'return True                 # its delta is not (all) in HEAD', 'pass'),
    ("release: an overlap does not count", AP,
     'return True                 # overlaps what was committed since: the commit would refuse too', 'pass'),
    ("release: an uncommitted mode change does not count", AP,
     'return True                 # a mode-only change (chmod) of this path is not committed', 'pass'),
    ("release: a sole holder's file changed after its recorded version does not count", AP,
     'if mine and not held_by_another:', 'if False:'),
    ("release: the co-holder is ignored (a later change always counts)", AP,
     'if mine and not held_by_another:', 'if mine:'),
    ("release: nobody is ever seen as a co-holder", AP,
     "    return {p for c in all_claims(root)\n", "    return {p for c in []\n"),
    ("release: an unreadable recorded version does not count", AP,
     '    except ProcessError:\n        return True\n', '    except ProcessError:\n        return False\n'),
    ("release: concurrent paths are not attributed at all (the old rule)", AP,
     'if (f.get("mode") == "concurrent" and f.get("baseline_blob") is not None',
     'if (False and f.get("baseline_blob") is not None'),
    ("release: every concurrent path that differs from HEAD is let through", AP,
     'if not _own_work_uncommitted(root, p, f, p in held_elsewhere):', 'if True:'),
    ("release: the paths left in place are not recorded in the claim history", AP,
     '        if left:\n            # Not abandoned', '        if False:\n            # Not abandoned'),
    ("release: the paths left in place are not named", CL,
     'for p in d.get("_left_in_place") or []:', 'for p in []:'),
    ("commit: a file left out because it changed after the recorded version is not named", AP,
     'result["unrecorded"].append(p)', 'pass'),
]


def run_tests() -> tuple[bool, str]:
    cp = subprocess.run([sys.executable, "-m", "unittest", "scripts.tests.test_process_concurrency.GitCommitBoundaries"],
                        cwd=str(TREE), env=ENV, capture_output=True, text=True)
    failed = sorted({line.split()[1] for line in cp.stderr.splitlines() if line.startswith(("FAIL:", "ERROR:"))})
    return cp.returncode == 0, ", ".join(failed)


def main() -> int:
    ok, failed = run_tests()
    print(f"unmutated: {'all pass' if ok else 'FAILS: ' + failed}")
    if not ok:
        return 2
    survived = 0
    for i, (what, rel, old, new) in enumerate(MUTANTS, 1):
        path = TREE / rel
        original = path.read_text(encoding="utf-8")
        if original.count(old) != 1:
            print(f"M{i:02d} NOT APPLICABLE ({original.count(old)} matches): {what}")
            survived += 1
            continue
        try:
            path.write_text(original.replace(old, new), encoding="utf-8")
            ok, failed = run_tests()
        finally:
            path.write_text(original, encoding="utf-8")
        print(f"M{i:02d} {'SURVIVED' if ok else 'caught  '} {what}" + ("" if ok else f"  <- {failed}"))
        survived += ok
    print(f"{len(MUTANTS)} mutants, {len(MUTANTS) - survived} caught, {survived} survived")
    return 1 if survived else 0


if __name__ == "__main__":
    sys.exit(main())
