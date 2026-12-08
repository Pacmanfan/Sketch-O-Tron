#!/usr/bin/env python3
"""Two adjacent cases, in throw-away repositories (uses the test fixture's Repo):
 1. shared manifest: after A committed its row, does a second commit of A take B's uncommitted row?
 2. exclusive path: after A's commit merged onto a foreign commit that is not in the working copy,
    does a second commit of A revert the foreign commit?
Usage: python3 probe_adjacent.py <repository root holding scripts/>"""
import os, sys, subprocess, time
from pathlib import Path
root = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(root / "scripts" / "tests"))
sys.path.insert(0, str(root / "scripts"))
os.environ["DEVSYS_COORDINATION_AUTOSTART"] = "0"
import test_process_concurrency as t   # noqa: E402

def setup():
    r = t.Repo()
    a = r.add_request("inbox", f"REQ-CHAT-{t.TODAY}-050", "req-a")
    b = r.add_request("inbox", f"REQ-CHAT-{t.TODAY}-051", "req-b")
    assert r.run("claim.py", "--claim-request", a, agent="agent-a").returncode == 0
    assert r.run("claim.py", "--claim-request", b, agent="agent-b").returncode == 0
    return r, a, b

# 1 ------------------------------------------------------------------ shared manifest
r, a, b = setup()
for req, agent, tok in ((a, "agent-a", "WORK-000901"), (b, "agent-b", "WORK-000902")):
    assert r.run("claim.py", "--own", req, "--paths", "work/work.txt", "--shared", agent=agent).returncode == 0
    assert r.run("claim.py", "--token", req, "--tokens", tok, agent=agent).returncode == 0
r.write("work/work.txt", "# Work manifest\nWORK-000901 | active | A's row\nWORK-000902 | active | B's row (uncommitted)\n")
cp = r.run("commit_request.py", "--request", a, "-m", "A: row", "--paths", "work/work.txt", agent="agent-a")
print("1. first commit of A exit", cp.returncode, "| HEAD has B's row:", "WORK-000902" in r.git("show", "HEAD:work/work.txt"))
cp = r.run("commit_request.py", "--request", a, "-m", "A: again", "--paths", "work/work.txt", "--dry-run", agent="agent-a")
print("1. dry run of a second commit of A: exit", cp.returncode, "|", (cp.stdout + cp.stderr).strip().splitlines()[-3:])
cp = r.run("commit_request.py", "--request", a, "-m", "A: again", "--paths", "work/work.txt", agent="agent-a")
print("1. second commit of A: exit", cp.returncode, "| HEAD has B's row:", "WORK-000902" in r.git("show", "HEAD:work/work.txt"))
r.close()

# 2 ------------------------------------------------------------------ exclusive, foreign commit not in the working copy
r, a, b = setup()
assert r.run("claim.py", "--own", a, "--paths", "src/a.cpp", agent="agent-a").returncode == 0
r.write("src/a.cpp", "int a = 1;\nint added_by_a_request = 1;\n")
index = r.base / "foreign-index"
env = dict(os.environ, GIT_INDEX_FILE=str(index))
run = lambda *args, **kw: subprocess.run(["git", *args], cwd=str(r.root), env=env, capture_output=True, text=True, check=True, **kw)
blob = run("hash-object", "-w", "--stdin", input="// header added by someone else\nint a = 1;\n").stdout.strip()
run("read-tree", "HEAD"); run("update-index", "--add", "--cacheinfo", f"100644,{blob},src/a.cpp")
tree = run("write-tree").stdout.strip(); head = run("rev-parse", "HEAD").stdout.strip()
commit = run("commit-tree", tree, "-p", head, "-m", "foreign").stdout.strip(); run("update-ref", "HEAD", commit, head)
cp = r.run("commit_request.py", "--request", a, "-m", "A: line", "--paths", "src/a.cpp", agent="agent-a")
print("2. first commit of A exit", cp.returncode, "| HEAD has the foreign header:", "// header" in r.git("show", "HEAD:src/a.cpp"))
cp = r.run("commit_request.py", "--request", a, "-m", "A: again", "--paths", "src/a.cpp", agent="agent-a")
print("2. second commit of A: exit", cp.returncode, "| HEAD still has the foreign header:", "// header" in r.git("show", "HEAD:src/a.cpp"))
r.close()
