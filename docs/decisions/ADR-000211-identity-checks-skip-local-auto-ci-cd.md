# ADR-000211: The identity checks skip the git-ignored local auto_ci_cd/ folder

**Status:** ACCEPTED
**Date:** 2026-12-03
**Type:** process-change (verification)
**Requirements:** `docs/requirements/worker_orchestration.md` WORKER-012 (amended)
**Request:** REQ-CHAT-20261203-012

## Context

Two checks in `scripts/tests/test_workers.py` (`Identity`) enforce
WORKER-012: `test_no_vendor_identity_outside_the_documented_exception` (no
agent vendor or product named in the system's files) and
`test_no_machine_specific_paths` (no absolute path into a user's home directory). They walk
the whole directory tree, skipping only `.git`, `tmp`, `build`,
`__pycache__`, `node_modules`, the run and claim state and the record
directories.

The owner's working copy holds `auto_ci_cd/`, a git-ignored local copy of
development-system files with its own runtime state (agent records with
machine paths and agent names). It is not part of the repository and is
never committed, but the checks scan it, so `scripts/unit` fails on every
run that selects it. The failures are not caused by the change under test:
requests REQ-CHAT-20261128-002, REQ-CHAT-20261129-002 and
REQ-CHAT-20261203-008 each recorded them as pre-existing, and the last
needed the owner's gate waiver.

The owner asked to remove the checks; offered the choice, the owner chose to
keep both checks and have them skip `auto_ci_cd/` (2026-12-03).

## Decision

1. `Identity.files()` skips a top-level `auto_ci_cd/` directory, as it skips
   `tmp/` and `build/`. Everything else is scanned as before.
2. WORKER-012 says so: the local, git-ignored `auto_ci_cd/` folder is not
   the system and is outside the vendor-name and machine-path rules.

## Consequences

* `scripts/unit` passes again in this working copy; both checks still guard
  every file of the repository.
* Should `auto_ci_cd/` ever be committed, it would no longer be checked by
  these two tests; it is git-ignored (`.gitignore`), so a commit of it would
  be deliberate.

## Rejected

* Deleting both checks (the owner's first wording): it would drop the guard
  for the repository's own files as well.
* Skipping every git-ignored path: broader than the owner's choice, and the
  checks would then depend on `git` being available where they run.
