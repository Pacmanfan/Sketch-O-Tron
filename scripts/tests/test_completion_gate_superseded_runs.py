#!/usr/bin/env python3
"""A failed linked test run is superseded by a later full pass
(REQ-DEVOPS-019, ADR-000226, REQ-CHAT-20261206-008).

Before ADR-000226 a linked run classified FAIL failed the completion gate for
good: no later run could clear it and no tool unlinks a run. The rule now:
a linked FAIL run does not fail the gate when a LATER run linked to the same
work record was run with --request for this request, is PASS (not
--allow-stale), is of the same or a higher tier, contains every suite group
the failed run contained, itself ran and passed each group that failed, and
ran on the request's current code (the current fingerprint, covering every
code path the failed run's fingerprint covered). A crash is cleared only
when the request's code also differs between the two runs. The failed run
stays linked and the gate reports the supersession.

``RuleOnRecords`` runs the REAL gate against a throw-away tree with written
run records, one condition per case, including the ways the rule could be
misused (a narrower later run, a cached or flaky pass, a run on other code).
``RuleWithRealRuns`` drives the real tools end to end (request, claim, work,
scripts/run_tests.py, evidence, gate record, completion).

Two cases document the residual risk the rule does not remove, so that it
cannot change unnoticed: a re-run on unchanged code is accepted and flagged,
and a failed case that the later run no longer lists is accepted and named.

Run: python3 -m unittest scripts.tests.test_completion_gate_superseded_runs -v
"""
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

# Not the calling session's agent identity, and no coordination station (see devsys_testlib).
for _name in ("AGENT_ID", "AGENT_OWNER_PID"):
    os.environ.pop(_name, None)
os.environ["DEVSYS_COORDINATION_AUTOSTART"] = "0"

SCRIPTS = Path(__file__).resolve().parents[1]
REPO = SCRIPTS.parent
GATE = SCRIPTS / "completion_gate.py"
sys.path.insert(0, str(SCRIPTS))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_tests  # noqa: E402
from devsys_testlib import Project, fast_config  # noqa: E402

REQUEST = "2026-12-06-example-req-chat-20261206-999.md"
OTHER_REQUEST = "2026-12-06-another-req-chat-20261206-998.md"
BODY = """# WORK-000001

**Status:** active
**Request:** requests/processing/2026-12-06-example-req-chat-20261206-999.md
**Requirements:** `docs/requirements/x.md` REQ-X
**Evidence:** VER-000001
{test_runs}

Tests: unit tests added. Regression impact: none. Documentation updated. Traceability: REQ-X, WORK-000001.
"""
OLD_CODE = "0" * 64          # the fingerprint of a run made before the request's code changed
BOTH = {"check/unit": "PASS", "other/unit": "PASS"}
CHECK_FAILED = {"check/unit": "FAIL", "other/unit": "PASS"}


class RuleOnRecords(unittest.TestCase):
    """One condition of the rule per case, on written run records."""

    def setUp(self):
        base = REPO / "tmp" / "gate-superseded-run-tests"
        base.mkdir(parents=True, exist_ok=True)
        self._tmp = tempfile.TemporaryDirectory(prefix="gate-", dir=str(base))
        self.addCleanup(self._tmp.cleanup)
        self.root = Path(self._tmp.name)
        # Its own repository: claims resolve through agent_process.main_root(),
        # which would otherwise find the enclosing checkout's .agent/state.
        subprocess.run(["git", "init", "-q"], cwd=self.root, check=True)
        for directory in ("work/active", "evidence", ".agent/state/claims", "src", "docs",
                          "requests/processing", "build/Debug/test-results/runs"):
            (self.root / directory).mkdir(parents=True, exist_ok=True)
        (self.root / "evidence/evidence.txt").write_text("VER-000001 | pass | 2026-12-06 | WORK-000001 | e.md\n")
        (self.root / "evidence/VER-000001-e.md").write_text(
            "**Status:** PASS\n**Requirements:** REQ-X\n**Work:** WORK-000001\n**Command:** x\nResult: PASS\n")
        (self.root / "src/code.cpp").write_text("int x = 1;\n")
        (self.root / f"requests/processing/{REQUEST}").write_text(
            "# Request\n\n**Request ID:** REQ-CHAT-20261206-999\n**Status:** processing\n")
        self.lock = self.root / f".agent/state/claims/request-{REQUEST}.lock"
        self.lock.write_text(json.dumps({"kind": "request", "target": REQUEST, "request_id": "REQ-CHAT-20261206-999",
                                         "state": "processing", "files": {"src/code.cpp": {}}}))
        # Isolate the rule under test (the other completion rules: test_lifecycle_hardening.py).
        (self.root / "devsys.json").write_text(json.dumps({"completion": {
            "require_requirement": False, "require_decision_records": False,
            "require_drift_clean": False, "require_doc_integrity_clean": False}}))

    def current(self) -> str:
        return run_tests.request_fingerprint(Path(REQUEST), self.root)[0]

    def run_record(self, minute, classification="PASS", groups=None, tier="t2", request=REQUEST,
                   fingerprint=None, allow_stale=False, cases=None, write=True, code_paths=None) -> str:
        """Write the record of a run that finished at 12:<minute>; returns its id.
        ``groups``: {"suite/group": status}; ``cases``: {"suite/group": ["STATUS seconds name", ...]};
        ``code_paths``: the paths its fingerprint covers (the claim's code paths by default)."""
        run_id = f"20261206T12{minute:02d}00-{4000 + minute}"
        groups = BOTH if groups is None else groups
        cases = cases or {}
        if fingerprint is None and request:
            fingerprint = self.current()
        rows = [{"suite": key.split("/")[0], "group": key.split("/")[1], "shards": 1, "statuses": [status],
                 "status": status, "cases": len(cases.get(key, [])), "flaky": [], "expected": [],
                 "failed": [c.split(" ", 2)[2] for c in cases.get(key, []) if c.split()[0] in ("FAIL", "TIMEOUT", "CRASH")]}
                for key, status in groups.items()]
        record = {"run_id": run_id, "classification": classification, "tier": tier, "scope": "affected",
                  "request": request, "request_fingerprint": fingerprint if request else None,
                  "request_code_paths": (["src/code.cpp"] if code_paths is None else code_paths) if request else [],
                  "started_at": f"2026-12-06T12:{minute:02d}:00+00:00", "allow_stale": allow_stale, "groups": rows,
                  "jobs_detail": [{"label": key, "status": status, "cases": cases.get(key, [])}
                                  for key, status in groups.items()]}
        if groups == {}:
            del record["groups"], record["jobs_detail"]
        if write:
            (self.root / f"build/Debug/test-results/runs/{run_id}.json").write_text(json.dumps(record))
        return run_id

    def gate(self, *run_ids):
        text = BODY.format(test_runs="\n".join(f"**Test-Run:** {rid}" for rid in run_ids))
        (self.root / "work/active/WORK-000001-x.md").write_text(text)
        env = dict(os.environ, AGENT_PROCESS_ROOT=str(self.root))
        r = subprocess.run([sys.executable, str(GATE), "--work", "WORK-000001", "--json"],
                           capture_output=True, text=True, env=env)
        try:
            return r.returncode, json.loads(r.stdout)
        except ValueError:
            raise AssertionError(r.stdout + r.stderr)

    def assertNotSuperseded(self, out, failed, *words):
        fail = [f for f in out["fails"] if failed in f and "a linked run failed" in f]
        self.assertEqual(len(fail), 1, out)
        for word in words:
            self.assertIn(word, fail[0])
        self.assertEqual(out["superseded_test_runs"], [])
        self.assertEqual(out["verdict"], "FAIL")

    # ---- the rule
    def test_a_later_full_pass_on_the_current_code_supersedes_the_failed_run(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE)
        passed = self.run_record(2)
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 0, out)
        self.assertEqual(out["fails"], [])
        self.assertEqual(out["superseded_test_runs"], [{"run": failed, "by": passed, "groups": ["check/unit"]}])
        # Reported, not hidden: a warning names both runs and the group run again.
        warn = [w for w in out["warns"] if failed in w]
        self.assertEqual(len(warn), 1, out["warns"])
        self.assertIn(f"FAIL (tier t2, affected scope) — superseded by later run {passed}", warn[0])
        self.assertIn("ran and passed check/unit", warn[0])
        self.assertIn("stays linked", warn[0])
        self.assertNotIn("same in both runs", warn[0])         # the code changed in between
        # The failed run is still linked, and only the passing run covers the request.
        self.assertIn(failed, (self.root / "work/active/WORK-000001-x.md").read_text())
        self.assertEqual(out["test_runs"], [passed])

    def test_a_failed_run_with_no_later_run_still_fails(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        code, out = self.gate(failed)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "no later linked run")

    def test_a_pass_before_the_failure_does_not_clear_it(self):
        passed = self.run_record(1)
        failed = self.run_record(2, "FAIL", CHECK_FAILED)
        code, out = self.gate(passed, failed)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "no later linked run")

    def test_a_later_pass_that_is_not_linked_does_not_count(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        self.run_record(2)                                      # in the build tree, never linked
        code, out = self.gate(failed)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "no later linked run")

    def test_one_later_pass_supersedes_several_failed_runs(self):
        first = self.run_record(1, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE)
        second = self.run_record(2, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE)
        passed = self.run_record(3)
        code, out = self.gate(first, second, passed)
        self.assertEqual(code, 0, out)
        self.assertEqual([s["run"] for s in out["superseded_test_runs"]], [first, second])
        self.assertEqual({s["by"] for s in out["superseded_test_runs"]}, {passed})

    def test_a_failure_after_the_superseding_pass_fails_the_gate_again(self):
        first = self.run_record(1, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE)
        passed = self.run_record(2)
        again = self.run_record(3, "FAIL", CHECK_FAILED)
        code, out = self.gate(first, passed, again)
        self.assertEqual(code, 1, out)
        self.assertEqual([s["run"] for s in out["superseded_test_runs"]], [first])
        self.assertTrue(any(again in f and "no later linked run" in f for f in out["fails"]), out["fails"])

    def test_a_higher_tier_supersedes(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE)
        passed = self.run_record(2, tier="t3")
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 0, out)

    def test_a_timeout_is_superseded_like_a_failure(self):
        failed = self.run_record(1, "FAIL", {"check/unit": "TIMEOUT", "other/unit": "PASS"}, fingerprint=OLD_CODE)
        passed = self.run_record(2)
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 0, out)
        self.assertEqual(out["superseded_test_runs"][0]["groups"], ["check/unit"])

    # ---- a later run that must NOT clear the failure
    def test_a_later_pass_without_the_suite_that_failed_does_not_clear_it(self):
        # run_tests.py --request <file> --suite other: PASS, t2, request-scoped, but check never ran.
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        narrow = self.run_record(2, groups={"other/unit": "PASS"})
        code, out = self.gate(failed, narrow)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, f"run {narrow} did not contain check/unit")

    def test_a_later_pass_of_only_the_suite_that_failed_does_not_clear_it(self):
        # Not a full run: the failed run also ran other/unit.
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        narrow = self.run_record(2, groups={"check/unit": "PASS"})
        code, out = self.gate(failed, narrow)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, f"run {narrow} did not contain other/unit")

    def test_a_later_run_of_a_lower_tier_does_not_clear_it(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        lower = self.run_record(2, tier="t1")
        code, out = self.gate(failed, lower)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, f"run {lower} is tier t1, which does not include tier t2")

    def test_a_failed_lane_run_is_not_cleared_by_a_tier_run(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED, tier="perf")
        passed = self.run_record(2)
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "does not include tier perf")

    def test_a_later_paths_run_does_not_clear_it(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        paths = self.run_record(2, request=None)                # run_tests.py --paths ...: no request, no fingerprint
        scoped = self.run_record(0)                             # an earlier request-scoped pass exists as well
        code, out = self.gate(scoped, failed, paths)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, f"run {paths} was not scoped to this request")

    def test_a_later_run_of_another_request_does_not_clear_it(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        other = self.run_record(2, request=OTHER_REQUEST, fingerprint=self.current())
        code, out = self.gate(failed, other)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, f"run {other} was not scoped to this request")

    def test_a_cached_pass_of_the_group_that_failed_does_not_clear_it(self):
        # The group passed in some other run and is only CACHED in the linked one.
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        cached = self.run_record(2, groups={"check/unit": "CACHED", "other/unit": "PASS"})
        code, out = self.gate(failed, cached)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "did not itself run and pass check/unit (CACHED)", "--no-cache")

    def test_a_cached_group_that_had_passed_is_accepted(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE)
        passed = self.run_record(2, groups={"check/unit": "PASS", "other/unit": "CACHED"})
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 0, out)

    def test_a_flaky_pass_of_the_group_that_failed_does_not_clear_it(self):
        # It failed under load again and passed only when re-run alone.
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        flaky = self.run_record(2, "PASS (FLAKY cases listed)", {"check/unit": "FLAKY", "other/unit": "PASS"})
        code, out = self.gate(failed, flaky)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "did not itself run and pass check/unit (FLAKY)")

    def test_a_quarantined_failure_does_not_clear_it(self):
        # The case still fails; scripts/test_quarantine.json lists it (EXPECTED).
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        expected = self.run_record(2, "PASS (EXPECTED / PRE-EXISTING failures listed)",
                                   {"check/unit": "EXPECTED", "other/unit": "PASS"})
        code, out = self.gate(failed, expected)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "did not itself run and pass check/unit (EXPECTED)")

    def test_runs_that_prove_nothing_do_not_clear_it(self):
        for classification, status in (("EMPTY", "NO_TESTS"), ("INTERRUPTED", "BLOCKED"), ("BLOCKED", "STALE"),
                                       ("BLOCKED", "ENVIRONMENTAL"), ("BLOCKED", "MISSING"), ("FAIL", "FAIL")):
            with self.subTest(classification=classification, status=status):
                failed = self.run_record(1, "FAIL", CHECK_FAILED)
                later = self.run_record(2, classification, {"check/unit": status, "other/unit": "PASS"})
                code, out = self.gate(failed, later)
                self.assertEqual(code, 1, out)
                fail = [f for f in out["fails"] if f.startswith(f"test run {failed}")]
                self.assertEqual(len(fail), 1, out["fails"])
                self.assertIn(f"run {later} is {classification}", fail[0])
                self.assertEqual(out["superseded_test_runs"], [])

    def test_an_allow_stale_run_does_not_clear_it(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        stale = self.run_record(2, allow_stale=True)
        code, out = self.gate(failed, stale)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, f"run {stale} ran with --allow-stale")

    def test_a_pass_on_other_code_than_the_current_code_does_not_clear_it(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        passed = self.run_record(2)
        (self.root / "src/code.cpp").write_text("int x = 2;   // changed after the passing run\n")
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, f"run {passed} ran on other code than the request's current code")
        # The existing rule is unchanged and reports it as well.
        self.assertTrue(any("changed after test run" in f for f in out["fails"]), out["fails"])

    def test_a_fingerprint_that_covers_less_code_than_the_failed_run_does_not_clear_it(self):
        # A claim released and taken up again registers nothing: its fingerprint
        # (of no file) equals "the current code" whatever the code is.
        failed = self.run_record(1, "FAIL", CHECK_FAILED, code_paths=["src/code.cpp", "src/more.cpp"])
        passed = self.run_record(2)                             # covers src/code.cpp only
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, f"the fingerprint of run {passed} does not cover src/more.cpp",
                                 "claim.py --own")

    def test_a_fingerprint_that_covers_more_code_supersedes(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE)
        passed = self.run_record(2, code_paths=["src/code.cpp", "src/later.cpp"])
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 0, out)

    def test_a_path_still_registered_but_no_longer_counted_as_code_is_not_missing(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE,
                                 code_paths=["src/code.cpp", "notes/guide.txt"])
        passed = self.run_record(2)
        path = self.root / f"build/Debug/test-results/runs/{passed}.json"
        record = json.loads(path.read_text())
        record["changed"] = ["notes/guide.txt", "src/code.cpp"]      # every path the claim registered
        path.write_text(json.dumps(record))
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 0, out)

    def test_without_a_claim_nothing_is_superseded(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE)
        passed = self.run_record(2)
        self.lock.unlink()                                      # released: the current code cannot be compared
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "the request has no claim")

    def test_a_failed_run_whose_record_names_no_group_is_not_superseded(self):
        failed = self.run_record(1, "FAIL", {})
        passed = self.run_record(2)
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "its record does not name the group that failed")

    def test_a_failed_run_whose_record_names_no_tier_is_not_superseded(self):
        # "Same or higher tier" cannot be shown without the failed run's tier:
        # a run of a lower tier that holds the same groups would count.
        failed = self.run_record(1, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE)
        path = self.root / f"build/Debug/test-results/runs/{failed}.json"
        record = json.loads(path.read_text())
        del record["tier"]
        path.write_text(json.dumps(record))
        lower = self.run_record(2, tier="t1")
        code, out = self.gate(failed, lower)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "its record does not name its tier")

    def test_empty_and_interrupted_linked_runs_are_not_superseded(self):
        # Unchanged by ADR-000226: only a run classified FAIL can be superseded.
        for classification, words in (("EMPTY", "executed nothing"), ("INTERRUPTED", "was interrupted")):
            with self.subTest(classification=classification):
                linked = self.run_record(1, classification, {"check/unit": "NO_TESTS", "other/unit": "NO_TESTS"})
                passed = self.run_record(2)
                code, out = self.gate(linked, passed)
                self.assertEqual(code, 1, out)
                self.assertTrue(any(linked in f and words in f for f in out["fails"]), out["fails"])
                self.assertEqual(out["superseded_test_runs"], [])

    # ---- a crash (REQ-DEVOPS-046: a crash is never FLAKY or quarantined)
    CRASHED = {"check/unit": "CRASH", "other/unit": "PASS"}
    CRASH_CASES = {"check/unit": ["PASS 0.010 motion_a", "CRASH 0.000 motion_b"]}

    def test_a_crash_is_not_cleared_by_a_pass_on_the_same_code(self):
        failed = self.run_record(1, "FAIL", self.CRASHED, cases=self.CRASH_CASES)
        passed = self.run_record(2)
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "a case crashed in it (motion_b)", "intermittent, not fixed")

    def test_a_crash_is_cleared_when_the_code_changed_and_the_warning_names_it(self):
        failed = self.run_record(1, "FAIL", self.CRASHED, cases=self.CRASH_CASES, fingerprint=OLD_CODE)
        passed = self.run_record(2, cases={"check/unit": ["PASS 0.010 motion_a", "PASS 0.010 motion_b"]})
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 0, out)
        warn = [w for w in out["warns"] if failed in w][0]
        self.assertIn("a case crashed in the failed run (motion_b)", warn)
        self.assertIn("check that the change fixed it", warn)

    def test_a_crash_in_a_run_without_a_fingerprint_is_not_cleared(self):
        failed = self.run_record(1, "FAIL", self.CRASHED, cases=self.CRASH_CASES, request=None)
        passed = self.run_record(2)
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "a case crashed in it (motion_b)")

    def test_a_crashed_shard_beside_a_failed_one_counts_as_a_crash(self):
        # The group row shows FAIL (the worst status), one shard crashed.
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        path = self.root / f"build/Debug/test-results/runs/{failed}.json"
        record = json.loads(path.read_text())
        record["groups"][0]["statuses"] = ["FAIL", "CRASH"]
        record["jobs_detail"] = [{"label": "check/unit[1/2]", "status": "FAIL", "cases": []},
                                 {"label": "check/unit[2/2]", "status": "CRASH", "cases": []}]
        path.write_text(json.dumps(record))
        passed = self.run_record(2)
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 1, out)
        self.assertNotSuperseded(out, failed, "a case crashed in it (check/unit[2/2])")

    # ---- residual risk, documented (ADR-000226, Consequences)
    def test_a_rerun_on_unchanged_code_is_accepted_and_flagged(self):
        # The gate cannot tell "fixed outside the request" from "re-run until
        # it passed": it accepts the later full pass and says the code is the same.
        failed = self.run_record(1, "FAIL", CHECK_FAILED)
        passed = self.run_record(2)
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 0, out)
        warn = [w for w in out["warns"] if failed in w][0]
        self.assertIn("the request's code is the same in both runs", warn)
        self.assertIn("outside it or is intermittent", warn)

    def test_a_failed_case_the_later_run_does_not_list_is_accepted_and_named(self):
        # A renamed, removed or excluded case: the group passed, the case is
        # not shown to have run. Accepted (case names are not stable in every
        # suite) and named for the reviewer.
        failed = self.run_record(1, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE,
                                 cases={"check/unit": ["PASS 0.010 case_a", "FAIL 0.020 case_b"]})
        passed = self.run_record(2, cases={"check/unit": ["PASS 0.010 case_a"]})
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 0, out)
        warn = [w for w in out["warns"] if failed in w][0]
        self.assertIn("failed case(s) the later run does not list as passed: case_b", warn)

    def test_a_failed_case_that_passed_later_is_not_named(self):
        failed = self.run_record(1, "FAIL", CHECK_FAILED, fingerprint=OLD_CODE,
                                 cases={"check/unit": ["PASS 0.010 case_a", "FAIL 0.020 case_b"]})
        passed = self.run_record(2, cases={"check/unit": ["PASS 0.010 case_a", "PASS 0.015 case_b"]})
        code, out = self.gate(failed, passed)
        self.assertEqual(code, 0, out)
        self.assertNotIn("does not list as passed", [w for w in out["warns"] if failed in w][0])


# ---------------------------------------------------------------- real runs
A, B = "agent-test-a", "agent-test-b"
# check passes when the request's code says "good"; env fails while a file
# outside the request's code exists (an environmental failure).
CHECK = {"id": "check", "kind": "command", "results": "exit", "inputs": ["src/**"],
         "command": ["python3", "-c", "import pathlib, sys; "
                     "sys.exit(0 if 'good' in pathlib.Path('src/app.txt').read_text() else 1)"],
         "groups": {"unit": {"tiers": ["t0"]}}}
ENV = {"id": "env", "kind": "command", "results": "exit", "inputs": ["src/**"],
       "command": ["python3", "-c", "import pathlib, sys; sys.exit(1 if pathlib.Path('env-broken').exists() else 0)"],
       "groups": {"unit": {"tiers": ["t0"]}}}


class RuleWithRealRuns(unittest.TestCase):
    """The real tools end to end: scripts/run_tests.py writes the records."""

    def setUp(self):
        self.p = Project(fast_config())
        self.addCleanup(self.p.close)
        self.p.suites([CHECK, ENV])
        self.p.write(".gitignore", self.p.read(".gitignore") + "env-broken\n")
        self.p.commit_all("suites")
        self.name = self.p.request("Add an omega option to the demo")
        self.path = self.p.claim(self.name, A)
        self.work = self.p.work(self.name, A)
        self.p.ok("claim.py", "--own", self.path, "--paths", "src/app.txt", agent=A)

    def run_tests(self, *extra, scoped=True, agent=A) -> tuple:
        """(run id, classification) of a real t0 run."""
        scope = ["--request", self.path] if scoped else []
        cp = self.p.run("run_tests.py", "--tier", "t0", *scope, *extra, agent=agent)
        run_id = self.p.run_id(cp.stdout)
        record = json.loads(next(self.p.root.glob(f"build/*/test-results/runs/{run_id}.json")).read_text())
        return run_id, record["classification"]

    def test_fix_rerun_and_complete_with_the_failed_run_still_linked(self):
        self.p.write("src/app.txt", "hello omega, bad\n")
        failed, classification = self.run_tests()
        self.assertEqual(classification, "FAIL")
        self.p.evidence(self.work, A, [failed], status="pre-existing")
        rc, gate = self.p.gate(self.work, A)
        self.assertEqual(gate["verdict"], "FAIL")
        self.assertTrue(any("a linked run failed (not superseded: no later linked run)" in f for f in gate["fails"]),
                        gate["fails"])
        # The fix, a full request-scoped re-run, and the new run linked beside the old one.
        self.p.write("src/app.txt", "hello omega, good\n")
        passed, classification = self.run_tests()
        self.assertEqual(classification, "PASS")
        self.p.evidence(self.work, A, [passed])
        rc, gate = self.p.gate(self.work, A)
        self.assertEqual(gate["verdict"], "PASS", gate)
        self.assertEqual(gate["superseded_test_runs"], [{"run": failed, "by": passed, "groups": ["check/unit"]}])
        entry = json.loads((self.p.root / f"evidence/gates/{self.work}.json").read_text())["runs"][-1]
        self.assertEqual((entry["verdict"], entry["gate_version"]), ("PASS", 4))
        self.assertEqual(entry["superseded_test_runs"], gate["superseded_test_runs"])
        self.assertTrue(any(failed in w and "superseded by later run" in w for w in entry["warns"]), entry["warns"])
        # The completion path accepts that record; the failed run is still linked.
        self.p.ok("work.py", "transition", self.work, "--to", "completed", agent=A)
        self.p.ok("claim.py", "--complete-request", self.path, agent=A)
        record = next((self.p.root / "work/completed").glob(f"{self.work}-*.md")).read_text()
        self.assertIn(failed, record)
        self.assertIn(passed, record)

    def test_a_rerun_narrowed_with_suite_does_not_clear_the_failure(self):
        self.p.write("src/app.txt", "hello omega, bad\n")
        failed, _ = self.run_tests()
        self.p.write("src/app.txt", "hello omega, good\n")
        narrow, classification = self.run_tests("--suite", "check")
        self.assertEqual(classification, "PASS")
        self.p.evidence(self.work, A, [failed, narrow])
        rc, gate = self.p.gate(self.work, A)
        self.assertEqual(gate["verdict"], "FAIL")
        self.assertTrue(any(f"run {narrow} did not contain env/unit" in f for f in gate["fails"]), gate["fails"])
        full, _ = self.run_tests("--no-cache")
        self.p.evidence(self.work, A, [full])
        rc, gate = self.p.gate(self.work, A)
        self.assertEqual(gate["verdict"], "PASS", gate)
        self.assertEqual(gate["superseded_test_runs"][0]["by"], full)

    def test_a_pass_taken_from_the_cache_needs_a_real_rerun(self):
        # An environmental failure: the request's code is right and unchanged.
        self.p.write("src/app.txt", "hello omega, good\n")
        self.p.write("env-broken", "")
        failed, classification = self.run_tests()
        self.assertEqual(classification, "FAIL")
        (self.p.root / "env-broken").unlink()
        self.run_tests()                                        # passes; never linked; fills the cache
        cached, classification = self.run_tests()
        self.assertEqual(classification, "PASS")
        self.p.evidence(self.work, A, [failed, cached])
        rc, gate = self.p.gate(self.work, A)
        self.assertEqual(gate["verdict"], "FAIL")
        self.assertTrue(any("did not itself run and pass env/unit (CACHED)" in f and "--no-cache" in f
                            for f in gate["fails"]), gate["fails"])
        rerun, _ = self.run_tests("--no-cache")
        self.p.evidence(self.work, A, [rerun])
        rc, gate = self.p.gate(self.work, A)
        self.assertEqual(gate["verdict"], "PASS", gate)
        self.assertEqual(gate["superseded_test_runs"], [{"run": failed, "by": rerun, "groups": ["env/unit"]}])
        # Unchanged code: the warning says the cause was outside it or is intermittent.
        self.assertTrue(any(failed in w and "the request's code is the same in both runs" in w
                            for w in gate["warns"]), gate["warns"])

    def test_a_resumed_request_must_register_its_code_again(self):
        # The shape of a ticket parked in needs-review and released: its claim
        # is gone, and the claim that resumes it starts with no registered path.
        self.p.write("src/app.txt", "hello omega, good\n")
        self.p.write("env-broken", "")
        failed, classification = self.run_tests()
        self.assertEqual(classification, "FAIL")
        self.p.evidence(self.work, A, [failed], status="pre-existing")
        self.p.ok("claim.py", "--needs-review-request", self.path, "--reason", "environmental failure", agent=A)
        parked = f"requests/needs-review/{self.name}"
        self.p.ok("commit_request.py", "--request", parked, "-m", "parked", agent=A)
        self.p.ok("claim.py", "--release-request", parked, agent=A)
        (self.p.root / "env-broken").unlink()                   # the environment is repaired
        self.path = self.p.claim(self.name, B)                  # resumed by another session
        rerun, classification = self.run_tests("--no-cache", agent=B)
        self.assertEqual(classification, "PASS")
        self.p.evidence(self.work, B, [rerun])
        rc, gate = self.p.gate(self.work, B)
        self.assertEqual(gate["verdict"], "FAIL", gate)
        self.assertTrue(any(f"the fingerprint of run {rerun} does not cover src/app.txt" in f
                            for f in gate["fails"]), gate["fails"])
        self.p.ok("claim.py", "--own", self.path, "--paths", "src/app.txt", agent=B)
        again, _ = self.run_tests("--no-cache", agent=B)
        self.p.evidence(self.work, B, [again])
        rc, gate = self.p.gate(self.work, B)
        self.assertEqual(gate["verdict"], "PASS", gate)
        self.assertEqual(gate["superseded_test_runs"], [{"run": failed, "by": again, "groups": ["env/unit"]}])

    def test_a_paths_rerun_does_not_clear_the_failure(self):
        self.p.write("src/app.txt", "hello omega, bad\n")
        failed, _ = self.run_tests()
        self.p.write("src/app.txt", "hello omega, good\n")
        scoped, _ = self.run_tests("--suite", "env")            # request-scoped, so the fingerprint check passes
        paths, classification = self.run_tests("--paths", "src/app.txt", "--no-cache", scoped=False)
        self.assertEqual(classification, "PASS")
        self.p.evidence(self.work, A, [failed, scoped, paths])
        rc, gate = self.p.gate(self.work, A)
        self.assertEqual(gate["verdict"], "FAIL")
        self.assertTrue(any(f"run {paths} was not scoped to this request" in f for f in gate["fails"]), gate["fails"])


if __name__ == "__main__":
    unittest.main()
