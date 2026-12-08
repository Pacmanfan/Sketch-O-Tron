#!/usr/bin/env python3
"""Reproduction for REQ-CHAT-20261207-001, in a throw-away git repository.

Two requests hold ONE document, both registered --concurrent, and edit
different lines of it. Request A (the reporter's role, REQ-CHAT-20261206-017)
commits only its own lines with --snapshot --from-file, as the report says.
Then, for A:
  step 2: commit_request.py --dry-run    (the report: stages B's lines)
  step 3: claim.py --release-request     (the report: refused, HEAD == A's version)

The real CLIs are driven through AGENT_PROCESS_ROOT, exactly as
scripts/tests/test_process_concurrency.py does. Nothing outside the
throw-away tree is written. Usage:

  python3 repro.py <scripts dir> <scratch dir> [b-first|a-first] [second-commit]

  b-first  B's lines are in the working copy before A registers the document
  a-first  B writes its lines after A registered (and before A's snapshot)
"""
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

SCRIPTS = Path(sys.argv[1]).resolve()
SCRATCH = Path(sys.argv[2]).resolve()
ORDER = sys.argv[3] if len(sys.argv) > 3 else "b-first"
REALLY = len(sys.argv) > 4 and sys.argv[4] == "second-commit"   # make the second commit instead of releasing
TOOLS_LABEL = os.environ.get("REPRO_TOOLS_LABEL", "the scripts directory given")
ROOT = SCRATCH / "repo"

ENV = {k: v for k, v in os.environ.items() if k not in ("AGENT_ID", "AGENT_OWNER_PID")}
ENV["AGENT_PROCESS_ROOT"] = str(ROOT)
ENV["DEVSYS_COORDINATION_AUTOSTART"] = "0"
ENV["PYTHONDONTWRITEBYTECODE"] = "1"

DOC = "docs/guide.md"
BASE = ("# Guide\n\n"
        "## Build\n\nBuild line of the original.\n\n"
        "## Middle\n\nA paragraph nobody changes.\n\n"
        "## Phone\n\nPhone line of the original.\n")
A_LINE = ("Build line of the original.", "Build line as request A wrote it.")
B_LINE = ("Phone line of the original.", "Phone line as request B wrote it (uncommitted).")


def git(*args):
    return subprocess.run(["git", *args], cwd=str(ROOT), capture_output=True, text=True, check=True).stdout


def write(rel, text):
    p = ROOT / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(text, encoding="utf-8")


def neutral(text):
    """The transcript is kept as evidence: no machine paths in it."""
    return text.replace(str(SCRATCH), "<scratch>").replace(str(SCRIPTS), "<scripts>")


def tool(script, *args, agent=None, show=True):
    cmd = [sys.executable, str(SCRIPTS / script), *args]
    if agent:
        cmd += ["--agent-id", agent]
    cp = subprocess.run(cmd, cwd=str(ROOT), env=ENV, capture_output=True, text=True, timeout=120)
    if show:
        shown = " ".join([script, *args] + (["--agent-id", agent] if agent else []))
        print(f"$ {neutral(shown)}")
        for line in (cp.stdout + cp.stderr).rstrip().splitlines():
            print(f"    {neutral(line)}")
        print(f"    [exit {cp.returncode}]")
    return cp


def add_request(rid, slug):
    name = f"2026-12-07-{slug}-{rid.lower()}.md"
    write(f"requests/inbox/{name}", f"# Request: {slug}\n\n**Request ID:** {rid}\n**Status:** inbox\n")
    write(f"requests/inbox/{Path(name).with_suffix('.json')}", json.dumps({"request_id": rid, "status": "inbox"}) + "\n")
    return name


def main():
    if SCRATCH.exists():
        shutil.rmtree(SCRATCH)
    ROOT.mkdir(parents=True)
    git("init", "-q", "-b", "main")
    git("config", "user.email", "repro@example.com")
    git("config", "user.name", "Repro")
    for s in ("inbox", "processing", "completed", "rejected", "needs-review"):
        write(f"requests/{s}/README.md", f"# {s}\n")
    for d in ("work/active", "work/completed", "work/cancelled"):
        write(f"{d}/README.md", "#\n")
    write("work/work.txt", "# Work manifest\n")
    write("evidence/evidence.txt", "# Evidence manifest\n")
    write("docs/decisions/decisions.txt", "# Decisions\n")
    write(".gitignore", ".agent/state/claims/\n.agent/state/runtime/\n")
    # The gate is not what is examined here (it has its own tests).
    write("devsys.json", json.dumps({"completion": {"enforce_on_transition": False}}) + "\n")
    write(DOC, BASE)
    req_a = add_request("REQ-CHAT-20261207-901", "req-a")
    req_b = add_request("REQ-CHAT-20261207-902", "req-b")
    git("add", "-A")
    git("commit", "-q", "-m", "initial")

    print(f"=== tools: {TOOLS_LABEL}")
    print(f"=== order: {ORDER}")
    tool("claim.py", "--claim-request", req_a, agent="agent-a", show=False)
    tool("claim.py", "--claim-request", req_b, agent="agent-b", show=False)

    print("\n--- both requests register the document --concurrent; B's lines are uncommitted in the working copy")
    tool("claim.py", "--own", req_b, "--paths", DOC, "--concurrent", agent="agent-b")
    if ORDER == "b-first":
        write(DOC, BASE.replace(*B_LINE))
        tool("claim.py", "--own", req_a, "--paths", DOC, "--concurrent", agent="agent-a")
        write(DOC, BASE.replace(*B_LINE).replace(*A_LINE))
    else:
        tool("claim.py", "--own", req_a, "--paths", DOC, "--concurrent", agent="agent-a")
        write(DOC, BASE.replace(*A_LINE))
        write(DOC, BASE.replace(*A_LINE).replace(*B_LINE))

    print("\n--- step 1: A records its own version from a prepared file and commits (request completed first)")
    prepared = SCRATCH / "a-version.md"
    prepared.write_text(BASE.replace(*A_LINE), encoding="utf-8")
    tool("claim.py", "--snapshot", req_a, "--paths", DOC, "--from-file", str(prepared), agent="agent-a")
    tool("claim.py", "--complete-request", req_a, agent="agent-a")
    cp1 = tool("commit_request.py", "--request", req_a, "-m", "A: the build line", agent="agent-a")
    head_doc = git("show", f"HEAD:{DOC}")
    committed_only_a = (A_LINE[1] in head_doc) and (B_LINE[1] not in head_doc)
    head_equals_recorded = head_doc == prepared.read_text(encoding="utf-8")
    print(f"    HEAD:{DOC} holds A's line: {A_LINE[1] in head_doc}; holds B's line: {B_LINE[1] in head_doc}")
    print(f"    HEAD:{DOC} == the version A recorded with --from-file, byte for byte: {head_equals_recorded}")
    print("    git diff HEAD -- " + DOC + " (what is still uncommitted in the working copy):")
    for line in git("diff", "HEAD", "--", DOC).splitlines():
        if line[:1] in "+-" and line[:3] not in ("+++", "---"):
            print(f"      {line}")

    print("\n--- step 2: a dry run of a further commit for A (A has changed nothing since its commit)")
    cp2 = tool("commit_request.py", "--request", req_a, "-m", "A: again", "--dry-run", agent="agent-a")
    stages_b = cp2.returncode == 0 and DOC in cp2.stdout.split("Staged for this request only:")[-1]

    if REALLY:
        print("\n--- step 2b: the same commit made for real: what lands in HEAD under A's request id")
        cpr = tool("commit_request.py", "--request", req_a, "-m", "A: again", agent="agent-a")
        if cpr.returncode == 0:
            for line in git("show", "--format=%h %s%n%b", "HEAD", "--", DOC).splitlines():
                if line.startswith(("Request-Id", "+", "-")) or "A: again" in line:
                    print(f"      {line}")
        print(f"    HEAD now holds B's line, committed as A's: {B_LINE[1] in git('show', f'HEAD:{DOC}')}")
        return 1 if B_LINE[1] in git("show", f"HEAD:{DOC}") else 0

    print("\n--- step 3: A releases its claim")
    cp3 = tool("claim.py", "--release-request", req_a, agent="agent-a")
    lock = ROOT / ".agent/state/claims" / f"request-{req_a}.lock"

    print("\n=== RESULT")
    print(f"step 1 commit took only A's lines:            {committed_only_a} (exit {cp1.returncode})")
    print(f"step 2 dry run would stage B's lines as A's:  {stages_b} (exit {cp2.returncode})")
    print(f"step 3 release refused although HEAD == A's:  {cp3.returncode != 0 and head_equals_recorded} (exit {cp3.returncode})")
    print(f"claim of A still present:                     {lock.exists()}")
    print(f"B's line still in the working copy:           {B_LINE[1] in (ROOT / DOC).read_text(encoding='utf-8')}")
    reproduced = stages_b or cp3.returncode != 0
    print("DEFECT REPRODUCED" if reproduced else "NOT REPRODUCED")
    return 1 if reproduced else 0


if __name__ == "__main__":
    sys.exit(main())
